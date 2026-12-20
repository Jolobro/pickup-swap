// DSP tests from the "Testing" section of the concept doc.
// Plain C++, no framework: prints each check and exits non-zero on failure.

#include "PickupSwapEngine.h"
#include "PickupTable.h"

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
        { "position shift on/off (every 50 ms)", [] (SwapSettings& s, double ph) { s.positionShift = (int) (ph * 20) % 2 == 0; } },
        { "current position", [] (SwapSettings& s, double ph) { s.positionShift = true; s.sourcePosition = 0.16 + 0.12 * std::sin (2 * kPi * 10 * ph); } },
        { "new position",     [] (SwapSettings& s, double ph) { s.positionShift = true; s.targetPosition = 0.16 + 0.12 * std::sin (2 * kPi * 10 * ph); } },
        { "second pickup on/off (every 50 ms)", [] (SwapSettings& s, double ph) { s.positionShift = true; s.secondPickup = (int) (ph * 20) % 2 == 0; } },
        { "second pickup (switch every 10 ms)", [] (SwapSettings& s, double ph) { s.secondPickup = true; s.secondIndex = (int) (ph * 100) % kNumPickups; } },
        { "second position",  [] (SwapSettings& s, double ph) { s.positionShift = s.secondPickup = true; s.secondPosition = 0.16 + 0.12 * std::sin (2 * kPi * 10 * ph); } },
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
std::vector<float> noise (int n)
{
    std::vector<float> buf ((size_t) n);
    unsigned seed = 1;
    for (auto& x : buf) { seed = seed * 1664525u + 1013904223u; x = (float) ((seed >> 8) / 8388608.0 - 1.0); }
    return buf;
}

void testPositionShift()
{
    std::printf ("Position shift: off = v1, equal positions flat, zero latency, right response, no clicks, stable\n");

    auto run = [] (PickupSwapEngine& e, std::vector<float> buf)
    {
        float* chans[] = { buf.data() };
        e.process (chans, 1, (int) buf.size());
        return buf;
    };
    auto makeEngine = [] (double fs, const SwapSettings& s)
    {
        PickupSwapEngine e;
        e.prepare (fs);
        e.setSettings (s);
        e.reset();
        return e;
    };
    auto maxDifference = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        double m = 0.0;
        for (size_t i = 0; i < a.size(); ++i)
            m = std::fmax (m, std::fabs ((double) a[i] - b[i]));
        return m;
    };

    // Off must be v1, bit for bit: just the swap biquad and the level gain.
    {
        const auto in = noise (48000);
        const SwapSettings off { .sourcePosition = 0.2, .targetPosition = 0.05 };
        auto engine = makeEngine (48000.0, off);
        const auto out = run (engine, in);

        const auto r = resolve (off, 48000.0);
        Resonance src { std::exp2 (std::log2 (r.source.f0Hz)), r.source.q };
        Resonance tgt { std::exp2 (std::log2 (r.target.f0Hz)), r.target.q };
        Biquad v1;
        v1.setCoeffs (designSwap (src, tgt, 48000.0));
        const double gain = std::pow (10.0, r.wetGainDb / 20.0);
        auto expected = in;
        for (auto& x : expected)
            x = (float) (x * 0.0 + v1.process (x) * gain);
        check (out == expected, "off is not identical to v1");

        // Also after it has been on, once the fade-out has finished.
        auto toggled = makeEngine (48000.0, off);
        auto on = off;
        on.positionShift = true;
        toggled.setSettings (on);
        run (toggled, in);
        toggled.setSettings (off);
        run (toggled, std::vector<float> (48000, 0.0f));
        check (maxDifference (run (toggled, in), expected) < 1.0e-6, "switching off does not return to v1");
    }

    // Equal positions and pickups: output is the input.
    for (double p : { kMinPosition, kBridgePosition, 0.1234, kMaxPosition })
    {
        const auto in = noise (9600);
        auto e = makeEngine (44100.0, { .sourceIndex = 3, .targetIndex = 3, .positionShift = true,
                                        .sourcePosition = p, .targetPosition = p });
        check (maxDifference (run (e, in), in) < 1.0e-6, "equal positions are not flat");
    }

    // The measured response matches the formula, and the formula matches the real
    // average over the strings (each string hears |sin (pi f p / f_open)|).
    const std::pair<double, double> moves[] = {
        { kBridgePosition, kNeckPosition }, { kNeckPosition, kBridgePosition },
        { kBridgePosition, kMiddlePosition }, { kMiddlePosition, kNeckPosition } };
    double worstFormula = 0.0, worstAverage = 0.0;
    for (const auto& [from, to] : moves)
    {
        for (double fs : kSampleRates)
        {
            auto e = makeEngine (fs, { .sourceIndex = 0, .targetIndex = 0, .positionShift = true,
                                       .sourcePosition = from, .targetPosition = to });
            std::vector<float> impulse ((size_t) (fs / 4), 0.0f);
            impulse[0] = 1.0f;
            const auto h = run (e, impulse);
            for (double f : logSweep (40.0, 5000.0, 60))
            {
                double re = 0.0, im = 0.0;
                for (size_t i = 0; i < h.size(); ++i)
                {
                    const double w = 2.0 * kPi * f * (double) i / fs;
                    re += h[i] * std::cos (w);
                    im -= h[i] * std::sin (w);
                }
                const double expected = db (positionShiftMagnitude (from, to, kPositionDepth, f)) + positionMakeupDb (from, to);
                worstFormula = std::fmax (worstFormula, std::fabs (db (std::hypot (re, im)) - expected));
            }
        }

        auto stringPower = [] (double p, double f)
        {
            double sum = 0.0;
            for (double open : kOpenStringsHz)
                sum += std::pow (std::sin (kPi * f * p / open), 2.0);
            return sum;
        };
        std::vector<double> errors;
        double mean = 0.0;
        for (double f : logSweep (80.0, 6000.0, 200))
        {
            errors.push_back (db (positionShiftMagnitude (from, to, kPositionDepth, f))
                              - 10.0 * std::log10 (stringPower (to, f) / stringPower (from, f)));
            mean += errors.back() / 200.0;
        }
        double sq = 0.0;
        for (double x : errors)
            sq += (x - mean) * (x - mean) / 200.0;
        worstAverage = std::fmax (worstAverage, std::sqrt (sq));
    }
    std::printf ("  engine vs formula: worst %.3f dB; formula vs six-string average: worst %.2f dB RMS\n",
                 worstFormula, worstAverage);
    check (worstFormula <= 0.5, "response is off by " + std::to_string (worstFormula) + " dB");
    check (worstAverage <= 1.0, "string average is off by " + std::to_string (worstAverage) + " dB RMS");

    // Zero latency: a click comes out on the very sample it went in, as the largest
    // peak, and the shift changes that first sample by the makeup gain only.
    for (double fs : kSampleRates)
        for (double from : { kMinPosition, 0.07, 0.15, 0.25, kMaxPosition })
            for (double to : { kMinPosition, 0.07, 0.15, 0.25, kMaxPosition })
                for (bool on : { false, true })
                {
                    auto e = makeEngine (fs, { .sourceIndex = 0, .targetIndex = 0, .positionShift = on,
                                               .sourcePosition = from, .targetPosition = to });
                    std::vector<float> click (4096, 0.0f);
                    click[100] = 1.0f;
                    const auto h = run (e, click);
                    size_t first = 0, loudest = 0;
                    while (first < h.size() - 1 && h[first] == 0.0f)
                        ++first;
                    for (size_t i = 0; i < h.size(); ++i)
                        if (std::fabs (h[i]) > std::fabs (h[loudest]))
                            loudest = i;
                    const double direct = on ? std::pow (10.0, positionMakeupDb (from, to) / 20.0) : 1.0;
                    check (first == 100 && loudest == 100 && std::fabs (h[100] - direct) < 1.0e-5,
                           "latency moving " + std::to_string (from) + " -> " + std::to_string (to));
                }

    // No clicks: with neutral pickups and gains, so nothing hides one. The reference
    // is the same sine at the loudest fixed position.
    {
        std::vector<float> sine (48000);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = (float) (0.25 * std::sin (2.0 * kPi * 110.0 * (double) i / 48000.0));
        const SwapSettings base { .sourceIndex = 0, .targetIndex = 0, .positionShift = true };
        constexpr size_t settle = 4800;

        double reference = 0.0;
        for (double from : { kMinPosition, 0.16, kMaxPosition })
            for (double to : { kMinPosition, 0.16, kMaxPosition })
            {
                auto s = base;
                s.sourcePosition = from;
                s.targetPosition = to;
                auto e = makeEngine (48000.0, s);
                reference = std::fmax (reference, maxSecondDifference (run (e, sine), settle));
            }

        struct Move { const char* what; void (*apply) (SwapSettings&, int n); };
        const Move switches[] = {
            { "on/off",   [] (SwapSettings& s, int n) { s.positionShift = n % 2 == 0; } },
            { "current position", [] (SwapSettings& s, int n) { s.sourcePosition = n % 2 == 0 ? kBridgePosition : kNeckPosition; } },
            { "new position",     [] (SwapSettings& s, int n) { s.targetPosition = n % 2 == 0 ? kBridgePosition : kNeckPosition; } },
        };
        for (const auto& move : switches)
        {
            auto s = base;
            auto e = makeEngine (48000.0, s);
            auto buf = sine;
            for (int start = 0; start < (int) buf.size(); start += 64)
            {
                move.apply (s, start / 2400);  // switch every 50 ms
                e.setSettings (s);
                float* chans[] = { buf.data() + start };
                e.process (chans, 1, 64);
            }
            const double ratio = maxSecondDifference (buf, settle) / reference;
            std::printf ("  switching %-17s %.2fx static\n", move.what, ratio);
            check (ratio <= 2.0, std::string ("click when switching ") + move.what);
        }
    }

    // Loud noise, then silence: bounded, and dies away with no NaN or denormals.
    for (double fs : { 8000.0, 44100.0, 96000.0, 192000.0 })
        for (double from : { kMinPosition, 0.07, 0.15, kMaxPosition })
            for (double to : { kMinPosition, 0.07, 0.15, kMaxPosition })
            {
                auto e = makeEngine (fs, { .sourceIndex = 0, .targetIndex = 0, .positionShift = true,
                                           .sourcePosition = from, .targetPosition = to });
                auto in = noise ((int) fs);
                std::fill (in.begin() + (long) in.size() / 2, in.end(), 0.0f);
                const auto out = run (e, in);
                const double bound = (1.0 + kPositionDepth) / (1.0 - kPositionDepth)
                                   * std::pow (10.0, positionMakeupDb (from, to) / 20.0);
                bool ok = std::fabs (out.back()) < 1.0e-5;
                for (float y : out)
                    ok = ok && std::isfinite (y) && std::fpclassify (y) != FP_SUBNORMAL && std::fabs (y) <= bound;
                check (ok, "unstable moving " + std::to_string (from) + " -> " + std::to_string (to)
                               + " @ " + std::to_string ((int) fs) + " Hz");
            }
}

// ---------------------------------------------------------------------------
void testSecondPickup()
{
    std::printf ("Second pickup: off changes nothing, right combination, order does not matter, stable\n");

    auto run = [] (const SwapSettings& s, double fs)
    {
        PickupSwapEngine e;
        e.prepare (fs);
        e.setSettings (s);
        e.reset();
        auto buf = noise ((int) fs / 4);
        std::fill (buf.begin() + (long) buf.size() / 2, buf.end(), 0.0f);
        float* chans[] = { buf.data() };
        e.process (chans, 1, (int) buf.size());
        return buf;
    };

    // While it is off, its other settings must not matter.
    const SwapSettings plain { .positionShift = true };
    auto unused = plain;
    unused.secondIndex = pickupIndex ("lipstick");
    unused.secondPosition = kMaxPosition;
    check (run (plain, 48000.0) == run (unused, 48000.0), "settings leak through while off");

    // Two of the same pickup in one spot: same level, Q and place, peak up by sqrt 2.
    for (const auto& p : kPickups)
    {
        const auto c = combine (p, 0.1, p, 0.1);
        check (std::fabs (c.f0Hz / p.f0Hz - std::sqrt (2.0)) < 1.0e-9 && std::fabs (c.q - p.q) < 1.0e-9
                   && std::fabs (c.levelDb - p.levelDb) < 1.0e-9 && std::fabs (c.position - 0.1) < 1.0e-9,
               "doubling " + std::string (p.id));
    }

    // Red Lace at the bridge with Silver in the middle.
    const int red = pickupIndex ("lace_red"), silver = pickupIndex ("lace_silver");
    const auto both = combine (kPickups[(size_t) red], kBridgePosition, kPickups[(size_t) silver], kMiddlePosition);
    std::printf ("  Red bridge + Silver middle: %.0f Hz, Q %.2f, %.1f dB, at %.1f%%\n",
                 both.f0Hz, both.q, both.levelDb, both.position * 100.0);
    check (std::fabs (both.f0Hz - 3524.6) < 1.0 && std::fabs (both.position - 0.125) < 0.001, "Red + Silver");

    double worst = 0.0;
    for (double fs : kSampleRates)
        for (int a = 0; a < kNumPickups; ++a)
            for (int b = 0; b < kNumPickups; ++b)
            {
                SwapSettings s { .targetIndex = a, .positionShift = true, .targetPosition = kBridgePosition,
                                 .secondPickup = true, .secondIndex = b, .secondPosition = kNeckPosition };
                const SwapSettings swapped { .targetIndex = b, .positionShift = true, .targetPosition = kNeckPosition,
                                             .secondPickup = true, .secondIndex = a, .secondPosition = kBridgePosition };
                const auto r = resolve (s, fs), r2 = resolve (swapped, fs);
                check (std::fabs (r.target.f0Hz - r2.target.f0Hz) < 1.0e-6 && std::fabs (r.target.q - r2.target.q) < 1.0e-9
                           && std::fabs (r.wetGainDb - r2.wetGainDb) < 1.0e-9
                           && std::fabs (r.targetPosition - r2.targetPosition) < 1.0e-9,
                       "order matters for " + name (a) + " + " + name (b));
                check (r.targetPosition > kBridgePosition && r.targetPosition < kNeckPosition, "position not in between");

                const auto c = designSwap (r.source, r.target, fs);
                for (double f : logSweep (20.0, 10000.0, 100))
                    worst = std::fmax (worst, std::fabs (db (digitalMagnitude (c, f, fs))
                                                         - db (analogSwapMagnitude (r.source, r.target, f))));

                // The highest peak the controls can reach.
                s.resonanceTrimOct = 1.0;
                s.qTrim = 2.0;
                s.cablePf = 300.0;
                bool ok = true;
                for (float y : run (s, fs))
                    ok = ok && std::isfinite (y) && std::fpclassify (y) != FP_SUBNORMAL && std::fabs (y) < 1000.0f;
                check (ok, "unstable: " + name (a) + " + " + name (b));
            }
    std::printf ("  worst response error %.3f dB below 10 kHz\n", worst);
    check (worst <= 0.5, "response error " + std::to_string (worst) + " dB");
}

// ---------------------------------------------------------------------------
void testTables()
{
    std::printf ("Tables: pickups are well formed\n");
    for (int i = 0; i < kNumPickups; ++i)
    {
        const auto& p = kPickups[(size_t) i];
        check (p.f0Hz > 1000 && p.f0Hz < 6000, name (i) + " f0 outside 1-6 kHz");
        check (p.q > 0.3 && p.q < 6, name (i) + " Q out of range");
        for (int j = 0; j < i; ++j)
            check (kPickups[(size_t) j].id != p.id, "duplicate id " + name (i));
    }
}
} // namespace

int main()
{
    testTables();
    testIdentity();
    testResponse();
    testStability();
    testPositionShift();
    testSecondPickup();
    testAutomation();

    if (failures == 0)
        std::printf ("\nAll tests passed.\n");
    else
        std::printf ("\n%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
