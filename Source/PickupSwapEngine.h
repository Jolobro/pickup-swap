#pragma once

// The whole effect, without any plugin framework: settings in, audio out.
// Parameter changes glide (f0 in log space, Q, gains) and the biquad is
// redesigned every kSubBlock samples from the smoothed values. We smooth the
// physical parameters, never the coefficients.

#include "BodyEffect.h"
#include "PickupTable.h"
#include "PositionShift.h"
#include "SwapFilter.h"
#include "ToneControl.h"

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

    bool positionShift = false;     // off = the v1 sound, exactly
    double sourcePosition = kBridgePosition;  // fraction of scale length from the bridge
    double targetPosition = kNeckPosition;

    bool secondPickup = false;      // the target is two pickups switched on together
    int secondIndex = kDefaultSecondIndex;
    double secondPosition = kMiddlePosition;

    int sourceBodyIndex = 0;        // the body of the guitar being played
    int bodyIndex = 0;              // the body it should have; the same = no change
    double bodyStrength = 1.0;      // 0..1.5

    bool sourceTbx = false;         // the guitar being played has a TBX tone knob...
    double sourceTbxKnob = kTbxDetent; // ...at 5..10. Below the detent the treble is gone: nothing to bring back
    bool targetTbx = false;         // the same for the guitar it should sound like
    double targetTbxKnob = kTbxDetent; // 0..10
};

// Two pickups wired in parallel, as the one pickup that comes closest.
// With f0 measured on the same cable, inductance L ~ 1/f0^2, so:
//   - the inductances combine, which adds up f0^2: the peak moves up
//   - each pickup's voltage counts in proportion to 1/L, so to its f0^2
// For low notes the blend really is one pickup at the weighted position. The notches
// of a real blend ("quack") are left out: they differ per string, and averaging over
// the strings wipes them out (tools/BlendTest.cpp). The Q is a guess.
struct CombinedPickup
{
    double f0Hz, q, levelDb, position;
};

inline CombinedPickup combine (const PickupModel& a, double positionA, const PickupModel& b, double positionB)
{
    const double wa = a.f0Hz * a.f0Hz, wb = b.f0Hz * b.f0Hz;
    const double va = wa * std::pow (10.0, a.levelDb / 20.0), vb = wb * std::pow (10.0, b.levelDb / 20.0);
    return { std::sqrt (wa + wb), std::sqrt (a.q * b.q), 20.0 * std::log10 ((va + vb) / (wa + wb)),
             (va * positionA + vb * positionB) / (va + vb) };
}

// What a set of settings means for the filter, before smoothing.
struct ResolvedSwap
{
    Resonance source;
    Resonance target;
    double wetGainDb;   // level-match part, applied to the wet signal only
    double outputDb;
    double amount;
    double targetPosition;
    bool bass;          // playing a bass: position shift uses its strings
    Shelf shelf;        // the target's TBX knob below its detent, otherwise does nothing
};

inline ResolvedSwap resolve (const SwapSettings& s, double sampleRate)
{
    const auto& src = kPickups[(size_t) std::clamp (s.sourceIndex, 0, kNumPickups - 1)];
    const auto& first = kPickups[(size_t) std::clamp (s.targetIndex, 0, kNumPickups - 1)];
    const auto& second = kPickups[(size_t) std::clamp (s.secondIndex, 0, kNumPickups - 1)];
    const CombinedPickup tgt = s.secondPickup
        ? combine (first, s.targetPosition, second, s.secondPosition)
        : CombinedPickup { first.f0Hz, first.q, first.levelDb, s.targetPosition };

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

    double sourceLevel = src.levelDb, targetLevel = tgt.levelDb;
    if (s.sourceTbx)
    {
        const auto toned = applyTbx (r.source, std::clamp (s.sourceTbxKnob, kTbxDetent, kTbxMax), 500.0);
        r.source = toned.resonance;
        sourceLevel += toned.levelDb;
    }
    if (s.targetTbx)
    {
        const auto toned = applyTbx (r.target, s.targetTbxKnob, cable);
        r.target = { std::fmin (toned.resonance.f0Hz, maxF), toned.resonance.q };
        r.shelf = { std::fmin (toned.shelf.zeroHz, maxF), std::fmin (toned.shelf.poleHz, maxF) };
        targetLevel += toned.levelDb;
    }

    r.wetGainDb = (targetLevel - sourceLevel) * std::clamp (s.levelMatch, 0.0, 1.0);
    r.outputDb  = std::clamp (s.outputDb, -12.0, 12.0);
    r.amount    = std::clamp (s.amount, 0.0, 1.0);
    r.targetPosition = tgt.position;
    r.bass = isBass (src);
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
        for (auto& p : shifters)
            p.prepare (sampleRate);
        for (auto& b : bodies)
            b.prepare (sampleRate);
        reset();
    }

    void setSettings (const SwapSettings& s) noexcept
    {
        settings = s;
        settings.sourcePosition = std::clamp (s.sourcePosition, kMinPosition, kMaxPosition);
        settings.targetPosition = std::clamp (s.targetPosition, kMinPosition, kMaxPosition);
        settings.secondPosition = std::clamp (s.secondPosition, kMinPosition, kMaxPosition);
    }

    // Jump straight to the current settings and clear the filter state.
    void reset() noexcept
    {
        current = targetState();
        for (auto& p : shifters)
            p.reset();
        for (auto& b : bodies)
            b.reset();
        for (auto& f : filters)
        {
            f.reset();
            f.setCoeffs (designSwap (current.source(), current.target(), sampleRate));
        }
        for (auto& f : shelves)
            f.reset();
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
            const bool shifting = prev.depth > 0.0 || current.depth > 0.0;

            // First in line, as on the guitar: the body shapes the string, the pickup hears it.
            const bool hasBody = current.body.size() > 0.0;
            if (hasBody)
            {
                const auto body = designBody (current.body, sampleRate);
                for (auto& b : bodies)
                {
                    b.setCoeffs (body);
                    b.setBass (goal.bass > 0.5);
                }
            }
            else if (prev.body.size() > 0.0)
                for (auto& b : bodies)
                    b.reset();

            const auto coeffs = designSwap (current.source(), current.target(), sampleRate);
            for (int ch = 0; ch < numChannels; ++ch)
                filters[(size_t) ch].setCoeffs (coeffs);

            const bool shelving = current.hasShelf();
            if (shelving)
            {
                const auto shelf = designShelf (current.shelf(), sampleRate);
                for (auto& f : shelves)
                    f.setCoeffs (shelf);
            }
            else if (prev.hasShelf())
                for (auto& f : shelves)
                    f.reset();

            // Gains ramp linearly across the sub-block so they never step.
            const double wet0 = prev.wetGain(),    wet1 = current.wetGain();
            const double dry0 = prev.dryGain(),    dry1 = current.dryGain();

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* x = channels[ch] + start;
                auto& f = filters[(size_t) ch];
                auto& tone = shelves[(size_t) ch];
                auto& p = shifters[(size_t) ch];
                auto& b = bodies[(size_t) ch];

                for (int i = 0; i < n; ++i)
                {
                    const double t = (i + 1) / (double) n;
                    const double in = x[i];
                    const double played = hasBody ? b.process (in) : in;
                    double moved = played;
                    if (shifting)
                        moved = p.process (played, prev.sourcePos + (current.sourcePos - prev.sourcePos) * t,
                                               prev.targetPos + (current.targetPos - prev.targetPos) * t,
                                               prev.depth + (current.depth - prev.depth) * t,
                                               prev.bass + (current.bass - prev.bass) * t);
                    else
                        p.push (played);

                    double wet = f.process (moved);
                    if (shelving)
                        wet = tone.process (wet);
                    if (std::fabs (wet) < 1.0e-30)
                        wet = 0.0;  // the tail's last samples would be denormal floats
                    x[i] = (float) (in  * (dry0 + (dry1 - dry0) * t)
                                  + wet * (wet0 + (wet1 - wet0) * t));
                }
                f.flushDenormals();
                tone.flushDenormals();
                b.flushDenormals();
            }
        }
    }

private:
    // Everything that glides. f0s are kept as log2(Hz) so glides are even in pitch.
    struct State
    {
        double logF0s = 0, qs = 1, logF0t = 0, qt = 1;
        double wetGainDb = 0, outputDb = 0, amount = 1;
        double sourcePos = kBridgePosition, targetPos = kNeckPosition, depth = 0, makeupDb = 0;
        double bass = 0;  // 0 = guitar strings, 1 = bass strings
        double logZero = 0, logPole = 0;  // the TBX shelf; equal = off
        BodyChange body;

        Resonance source() const { return { std::exp2 (logF0s), qs }; }
        Resonance target() const { return { std::exp2 (logF0t), qt }; }

        Shelf shelf() const { return { std::exp2 (logZero), std::exp2 (logPole) }; }
        bool hasShelf() const { return std::fabs (logZero - logPole) > 0.0; }

        static double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
        double wetGain() const { return amount * dbToGain (wetGainDb + makeupDb + outputDb); }
        double dryGain() const { return (1.0 - amount) * dbToGain (outputDb); }

        void glideTowards (const State& g, double a)
        {
            auto step = [a] (double& v, double goal) { v += (goal - v) * a; };
            step (logF0s, g.logF0s);  step (qs, g.qs);
            step (logF0t, g.logF0t);  step (qt, g.qt);
            step (wetGainDb, g.wetGainDb);
            step (outputDb, g.outputDb);
            step (amount, g.amount);
            step (sourcePos, g.sourcePos);
            step (targetPos, g.targetPos);
            step (depth, g.depth);
            step (makeupDb, g.makeupDb);
            step (bass, g.bass);
            step (logZero, g.logZero);
            step (logPole, g.logPole);
            if (! g.hasShelf() && std::fabs (logZero - logPole) < 1.0e-6)
                logZero = logPole = g.logZero;  // arrive, so "off" is a true bypass
            body.glideTowards (g.body, a);
            if (std::fabs (bass - g.bass) < 1.0e-6)
                bass = g.bass;  // arrive, so only one set of strings is computed

            // Finish the fade-out, so that "off" is a true bypass.
            if (g.depth == 0.0 && depth < 1.0e-6)
                depth = makeupDb = 0.0;
        }
    };

    State targetState() const noexcept
    {
        const auto r = resolve (settings, sampleRate);
        State s;
        s.logF0s = std::log2 (r.source.f0Hz);  s.qs = r.source.q;
        s.logF0t = std::log2 (r.target.f0Hz);  s.qt = r.target.q;
        s.logZero = std::log2 (r.shelf.zeroHz);
        s.logPole = std::log2 (r.shelf.poleHz);
        s.wetGainDb = r.wetGainDb;
        s.outputDb = r.outputDb;
        s.amount = r.amount;
        s.sourcePos = settings.sourcePosition;
        s.targetPos = r.targetPosition;
        s.bass = r.bass ? 1.0 : 0.0;
        s.body = changeBody (std::clamp (settings.sourceBodyIndex, 0, kNumBodies - 1),
                             std::clamp (settings.bodyIndex, 0, kNumBodies - 1),
                             std::clamp (settings.bodyStrength, 0.0, kMaxBodyStrength));
        if (settings.positionShift)
        {
            s.depth = kPositionDepth;
            s.makeupDb = positionMakeupDb (s.sourcePos, s.targetPos, r.bass);
        }
        return s;
    }

    SwapSettings settings;
    State current;
    double sampleRate = 48000.0;
    double alpha = 1.0;
    std::array<Biquad, kMaxChannels> filters;
    std::array<Biquad, kMaxChannels> shelves;
    std::array<PositionShifter, kMaxChannels> shifters;
    std::array<BodyEffect, kMaxChannels> bodies;
};

} // namespace pickupswap
