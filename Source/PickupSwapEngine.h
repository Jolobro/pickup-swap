#pragma once

// The whole effect, without any plugin framework: settings in, audio out.
// Parameter changes glide (f0 in log space, Q, gains) and the biquad is
// redesigned every kSubBlock samples from the smoothed values. We smooth the
// physical parameters, never the coefficients.

#include "PickupTable.h"
#include "SwapFilter.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace pickupswap
{

struct SwapSettings
{
    int sourceIndex = kDefaultSourceIndex;
    int targetIndex = kDefaultTargetIndex;
    double amount = 1.0;            // 0..1 dry/wet
    double resonanceTrimOct = 0.0;  // -1..+1 octave on target f0
    double qTrim = 1.0;             // x0.5..x2 on target Q
    double cablePf = 500.0;         // 300..1500 pF, target f0 *= sqrt(500/C)
    double levelMatch = 1.0;        // 0..1 of the level difference applied
    double outputDb = 0.0;          // -12..+12
};

// What a set of settings means for the filter, before smoothing.
struct ResolvedSwap
{
    Resonance source;
    Resonance target;
    double wetGainDb;   // level-match part, applied to the wet signal only
    double outputDb;
    double amount;
};

inline ResolvedSwap resolve (const SwapSettings& s, double sampleRate)
{
    const auto& src = kPickups[(size_t) std::clamp (s.sourceIndex, 0, kNumPickups - 1)];
    const auto& tgt = kPickups[(size_t) std::clamp (s.targetIndex, 0, kNumPickups - 1)];

    const double maxF = maxResonanceHz (sampleRate);
    auto clampF = [maxF] (double f) { return std::clamp (f, 100.0, maxF); };
    auto clampQ = [] (double q) { return std::clamp (q, 0.25, 12.0); };

    const double cable = std::clamp (s.cablePf, 300.0, 1500.0);
    const double targetF0 = tgt.f0Hz
                          * std::pow (2.0, std::clamp (s.resonanceTrimOct, -1.0, 1.0))
                          * std::sqrt (500.0 / cable);

    ResolvedSwap r;
    r.source    = { clampF (src.f0Hz), clampQ (src.q) };
    r.target    = { clampF (targetF0), clampQ (tgt.q * std::clamp (s.qTrim, 0.5, 2.0)) };
    r.wetGainDb = (tgt.levelDb - src.levelDb) * std::clamp (s.levelMatch, 0.0, 1.0);
    r.outputDb  = std::clamp (s.outputDb, -12.0, 12.0);
    r.amount    = std::clamp (s.amount, 0.0, 1.0);
    return r;
}

class PickupSwapEngine
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kSubBlock = 16;
    static constexpr double kSmoothingSeconds = 0.03;

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        alpha = 1.0 - std::exp (-kSubBlock / (kSmoothingSeconds * sampleRate));
        reset();
    }

    void setSettings (const SwapSettings& s) noexcept { settings = s; }

    // Jump straight to the current settings and clear the filter state.
    void reset() noexcept
    {
        current = targetState();
        for (auto& f : filters)
        {
            f.reset();
            f.setCoeffs (designSwap (current.source(), current.target(), sampleRate));
        }
    }

    void process (float* const* channels, int numChannels, int numSamples) noexcept
    {
        numChannels = std::min (numChannels, kMaxChannels);
        const State goal = targetState();

        for (int start = 0; start < numSamples; start += kSubBlock)
        {
            const int n = std::min (kSubBlock, numSamples - start);

            const State prev = current;
            current.glideTowards (goal, alpha);

            const auto coeffs = designSwap (current.source(), current.target(), sampleRate);
            for (int ch = 0; ch < numChannels; ++ch)
                filters[(size_t) ch].setCoeffs (coeffs);

            // Gains ramp linearly across the sub-block so they never step.
            const double wet0 = prev.wetGain(),    wet1 = current.wetGain();
            const double dry0 = prev.dryGain(),    dry1 = current.dryGain();

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* x = channels[ch] + start;
                auto& f = filters[(size_t) ch];

                for (int i = 0; i < n; ++i)
                {
                    const double t = (i + 1) / (double) n;
                    const double in = x[i];
                    const double wet = f.process (in);
                    x[i] = (float) (in  * (dry0 + (dry1 - dry0) * t)
                                  + wet * (wet0 + (wet1 - wet0) * t));
                }
                f.flushDenormals();
            }
        }
    }

private:
    // Everything that glides. f0s are kept as log2(Hz) so glides are even in pitch.
    struct State
    {
        double logF0s = 0, qs = 1, logF0t = 0, qt = 1;
        double wetGainDb = 0, outputDb = 0, amount = 1;

        Resonance source() const { return { std::exp2 (logF0s), qs }; }
        Resonance target() const { return { std::exp2 (logF0t), qt }; }

        static double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
        double wetGain() const { return amount * dbToGain (wetGainDb + outputDb); }
        double dryGain() const { return (1.0 - amount) * dbToGain (outputDb); }

        void glideTowards (const State& g, double a)
        {
            auto step = [a] (double& v, double goal) { v += (goal - v) * a; };
            step (logF0s, g.logF0s);  step (qs, g.qs);
            step (logF0t, g.logF0t);  step (qt, g.qt);
            step (wetGainDb, g.wetGainDb);
            step (outputDb, g.outputDb);
            step (amount, g.amount);
        }
    };

    State targetState() const noexcept
    {
        const auto r = resolve (settings, sampleRate);
        State s;
        s.logF0s = std::log2 (r.source.f0Hz);  s.qs = r.source.q;
        s.logF0t = std::log2 (r.target.f0Hz);  s.qt = r.target.q;
        s.wetGainDb = r.wetGainDb;
        s.outputDb = r.outputDb;
        s.amount = r.amount;
        return s;
    }

    SwapSettings settings;
    State current;
    double sampleRate = 48000.0;
    double alpha = 1.0;
    std::array<Biquad, kMaxChannels> filters;
};

} // namespace pickupswap
