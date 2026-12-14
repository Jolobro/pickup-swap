// DSP tests from the "Testing" section of the concept doc.
// Plain C++, no framework: prints each check and exits non-zero on failure.

#include "PickupSwapEngine.h"
#include "Presets.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace pickupswap;

namespace
{
int failures = 0;

void check (bool ok, const std::string& what)
{
    if (! ok)
    {
        ++failures;
        std::printf ("  FAIL: %s\n", what.c_str());
    }
}

std::string name (int i) { return std::string (kPickups[(size_t) i].id); }

constexpr double kSampleRates[] = { 44100.0, 48000.0, 96000.0 };

std::vector<double> logSweep (double lo, double hi, int points)
{
    std::vector<double> f;
    for (int i = 0; i < points; ++i)
        f.push_back (lo * std::pow (hi / lo, i / double (points - 1)));
    return f;
}

double db (double gain) { return 20.0 * std::log10 (gain); }

// ---------------------------------------------------------------------------
void testIdentity()
{
    std::printf ("Identity: source == target is flat within +/-0.01 dB, 20 Hz - 20 kHz\n");
    double worst = 0.0;

    for (double fs : kSampleRates)
        for (int p = 0; p < kNumPickups; ++p)
        {
            const auto r = resolve ({ .sourceIndex = p, .targetIndex = p }, fs);
            const auto c = designSwap (r.source, r.target, fs);
            for (double f : logSweep (20.0, std::fmin (20000.0, 0.499 * fs), 400))
            {
                const double err = std::fabs (db (digitalMagnitude (c, f, fs)));
                worst = std::fmax (worst, err);
                if (err > 0.01)
                {
                    check (false, name (p) + " at " + std::to_string (fs) + " Hz: "
                                    + std::to_string (err) + " dB at " + std::to_string (f) + " Hz");
                    break;
                }
            }
        }

    // Through the whole engine as well: output must equal input.
    PickupSwapEngine engine;
    engine.prepare (48000.0);
    engine.setSettings ({ .sourceIndex = 3, .targetIndex = 3 });
    engine.reset();
    std::vector<float> buf (4800);
    unsigned seed = 1;
    for (auto& x : buf) { seed = seed * 1664525u + 1013904223u; x = (float) ((seed >> 8) / 8388608.0 - 1.0); }
    const auto in = buf;
    float* chans[] = { buf.data() };
    engine.process (chans, 1, (int) buf.size());
    double maxDiff = 0.0;
    for (size_t i = 0; i < buf.size(); ++i)
        maxDiff = std::fmax (maxDiff, std::fabs (buf[i] - in[i]));
    check (maxDiff < 1.0e-6, "engine identity differs from input by " + std::to_string (maxDiff));

    std::printf ("  worst deviation %.6f dB, engine max diff %.2e\n", worst, maxDiff);
}

// ---------------------------------------------------------------------------
void testResponse()
{
    std::printf ("Response: digital within +/-0.5 dB of analog below 10 kHz (all pairs)\n");
    double worst = 0.0;
    std::string worstWhere;

    for (double fs : kSampleRates)
        for (int s = 0; s < kNumPickups; ++s)
            for (int t = 0; t < kNumPickups; ++t)
            {
                const auto r = resolve ({ .sourceIndex = s, .targetIndex = t }, fs);
                const auto c = designSwap (r.source, r.target, fs);
                for (double f : logSweep (20.0, 10000.0, 300))
                {
                    const double err = std::fabs (db (digitalMagnitude (c, f, fs))
                                                - db (analogSwapMagnitude (r.source, r.target, f)));
                    if (err > worst)
                    {
                        worst = err;
                        worstWhere = name (s) + " -> " + name (t) + " @ " + std::to_string ((int) fs)
                                   + " Hz, f = " + std::to_string ((int) f) + " Hz";
                    }
                }
            }

    check (worst <= 0.5, "worst error " + std::to_string (worst) + " dB (" + worstWhere + ")");
    std::printf ("  worst error %.3f dB (%s)\n", worst, worstWhere.c_str());
}

// ---------------------------------------------------------------------------
void testStability()
{
    std::printf ("Stability: every pair x trim extremes, 0 dBFS sine sweep, then silence\n");

    int runs = 0;
    double worstRatio = 0.0;

    for (double fs : kSampleRates)
    {
        // 0.25 s exponential sine sweep 20 Hz -> 20 kHz at 0 dBFS, then 0.25 s of silence.
        const int sweepLen = (int) (0.25 * fs);
        std::vector<float> input ((size_t) sweepLen * 2, 0.0f);
        const double f1 = 20.0, f2 = std::fmin (20000.0, 0.45 * fs);
        const double k = std::log (f2 / f1);
        for (int i = 0; i < sweepLen; ++i)
        {
            const double t = i / fs, T = sweepLen / fs;
            input[(size_t) i] = (float) std::sin (2.0 * kPi * f1 * T / k * (std::exp (t / T * k) - 1.0));
        }

        for (int s = 0; s < kNumPickups; ++s)
            for (int t = 0; t < kNumPickups; ++t)
                for (double res : { -1.0, 1.0 })
                    for (double q : { 0.5, 2.0 })
                        for (double cable : { 300.0, 1500.0 })
                        {
                            const SwapSettings settings { .sourceIndex = s, .targetIndex = t,
                                                          .resonanceTrimOct = res, .qTrim = q, .cablePf = cable,
                                                          .levelMatch = 1.0, .outputDb = 12.0 };

                            // Bound: steady-state peak gain of the filter x gains, with room for transients.
                            const auto r = resolve (settings, fs);
                            const auto c = designSwap (r.source, r.target, fs);
                            double peak = 0.0;
                            for (double f : logSweep (20.0, 0.499 * fs, 2000))
                                peak = std::fmax (peak, digitalMagnitude (c, f, fs));
                            const double bound = 2.0 * peak * std::pow (10.0, (r.wetGainDb + r.outputDb) / 20.0);

                            PickupSwapEngine engine;
                            engine.prepare (fs);
                            engine.setSettings (settings);
                            engine.reset();

                            auto buf = input;
                            float* chans[] = { buf.data() };
                            engine.process (chans, 1, (int) buf.size());
                            ++runs;

                            double maxAbs = 0.0;
                            bool bad = false;
                            for (size_t i = 0; i < buf.size(); ++i)
                            {
                                const float y = buf[i];
                                if (! std::isfinite (y) || std::fpclassify (y) == FP_SUBNORMAL)
                                    bad = true;
                                maxAbs = std::fmax (maxAbs, std::fabs (y));
                            }
                            worstRatio = std::fmax (worstRatio, maxAbs / bound);

                            if (bad || maxAbs > bound)
                            {
                                check (false, name (s) + " -> " + name (t) + " res " + std::to_string (res)
                                                + " q " + std::to_string (q) + " cable " + std::to_string (cable)
                                                + " @ " + std::to_string ((int) fs)
                                                + (bad ? ": NaN/Inf/denormal" : ": output exceeds bound"));
                                return;
                            }
                        }
    }

    std::printf ("  %d runs, peak output at most %.2f of bound\n", runs, worstRatio);
}

// ---------------------------------------------------------------------------
// Click detector: the second difference of a low sine is tiny and smooth; a
// click or zipper step shows up as a spike in it.
double maxSecondDifference (const std::vector<float>& y, size_t skip)
{
    double m = 0.0;
    for (size_t i = skip + 2; i < y.size(); ++i)
        m = std::fmax (m, std::fabs ((double) y[i] - 2.0 * y[i - 1] + y[i - 2]));
    return m;
}

void testAutomation()
{
    std::printf ("Automation: fast parameter sweeps under audio, no clicks or zipper noise\n");

    const double fs = 48000.0;
    const int len = (int) fs;   // 1 s
    std::vector<float> sine ((size_t) len);
    for (int i = 0; i < len; ++i)
        sine[(size_t) i] = (float) (0.25 * std::sin (2.0 * kPi * 110.0 * i / fs));

    // Reference: the loudest static setting the sweeps can reach.
    auto runStatic = [&] (SwapSettings s)
    {
        PickupSwapEngine e;
        e.prepare (fs);
        e.setSettings (s);
        e.reset();
        auto buf = sine;
        float* chans[] = { buf.data() };
        e.process (chans, 1, len);
        return maxSecondDifference (buf, 0);
    };

    double reference = 0.0;
    for (int t = 0; t < kNumPickups; ++t)
        reference = std::fmax (reference, runStatic ({ .targetIndex = t, .resonanceTrimOct = 1.0, .qTrim = 2.0,
                                                       .cablePf = 300.0, .levelMatch = 1.0, .outputDb = 12.0 }));

    struct Sweep { const char* what; void (*apply) (SwapSettings&, double phase); };
    const Sweep sweeps[] = {
        { "target pickup (switch every 10 ms)", [] (SwapSettings& s, double ph) { s.targetIndex = (int) (ph * 100) % kNumPickups; } },
        { "source pickup (switch every 10 ms)", [] (SwapSettings& s, double ph) { s.sourceIndex = (int) (ph * 100) % kNumPickups; } },
        { "amount",         [] (SwapSettings& s, double ph) { s.amount = 0.5 + 0.5 * std::sin (2 * kPi * 10 * ph); } },
        { "resonance trim", [] (SwapSettings& s, double ph) { s.resonanceTrimOct = std::sin (2 * kPi * 10 * ph); } },
        { "Q trim",         [] (SwapSettings& s, double ph) { s.qTrim = std::pow (2.0, std::sin (2 * kPi * 10 * ph)); } },
        { "cable",          [] (SwapSettings& s, double ph) { s.cablePf = 900 + 600 * std::sin (2 * kPi * 10 * ph); } },
        { "level match",    [] (SwapSettings& s, double ph) { s.levelMatch = 0.5 + 0.5 * std::sin (2 * kPi * 10 * ph); } },
        { "output",         [] (SwapSettings& s, double ph) { s.outputDb = 12.0 * std::sin (2 * kPi * 10 * ph); } },
    };

    for (const auto& sweep : sweeps)
    {
        PickupSwapEngine e;
        e.prepare (fs);
        SwapSettings s { .targetIndex = pickupIndex ("lace_blue"), .levelMatch = 1.0, .outputDb = 12.0 };
        e.setSettings (s);
        e.reset();

        auto buf = sine;
        const int block = 64;   // host block size; parameters change every block
        for (int start = 0; start < len; start += block)
        {
            sweep.apply (s, start / fs);
            e.setSettings (s);
            float* chans[] = { buf.data() + start };
            e.process (chans, 1, std::min (block, len - start));
        }

        const double d2 = maxSecondDifference (buf, 0);
        const double ratio = d2 / reference;
        std::printf ("  %-36s %.2fx static\n", sweep.what, ratio);
        check (ratio <= 2.0, std::string ("click/zipper while sweeping ") + sweep.what);
    }
}

// ---------------------------------------------------------------------------
void testTables()
{
    std::printf ("Tables: pickups and presets are well formed\n");
    for (int i = 0; i < kNumPickups; ++i)
    {
        const auto& p = kPickups[(size_t) i];
        check (p.f0Hz > 1000 && p.f0Hz < 6000, name (i) + " f0 outside 1-6 kHz");
        check (p.q > 0.3 && p.q < 6, name (i) + " Q out of range");
        for (int j = 0; j < i; ++j)
            check (kPickups[(size_t) j].id != p.id, "duplicate id " + name (i));
    }
    check (kNumPresets > 0, "no presets");
}
} // namespace

int main()
{
    testTables();
    testIdentity();
    testResponse();
    testStability();
    testAutomation();

    if (failures == 0)
        std::printf ("\nAll tests passed.\n");
    else
        std::printf ("\n%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
