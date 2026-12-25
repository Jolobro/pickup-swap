#pragma once

// Body: makes the guitar fade and resonate more like one with another kind of body.
//
// Through a magnetic pickup the body mostly changes how the string dies away: a
// light top takes energy out of it faster. Damping adds up, so a body is a number of
// extra dB per second, counted from the last pluck, plus a few resonances. Going from
// one body to another takes the first one's resonances off, applies the difference in
// fade, and puts the second one's resonances on:
//
//   ring(x) = x + m(t) (sum of resonators)
//   out     = ring_to (gLow(t) low + gHigh(t) high)   of   ring_from^-1 (in)
//
// The plugin can't tell the strings apart, so one fade is shared by all of them. A
// new pluck brings it back only as far as the share of the sound that is new:
//
//   g^2 = share + (1 - share) g_before^2
//
// Zero latency: nothing is delayed, and plucks are found from past samples only.
// tools/BodyTest.cpp compares this with damping every note on its own.

#include "SwapFilter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace pickupswap
{

struct BodyMode { double hz, q, boostDb; };

struct BodyRing
{
    double thunk = 0;  // how much stronger the resonances are just after a pluck
    std::array<BodyMode, 3> modes { { { 110.0, 5.0, 0.0 }, { 210.0, 5.0, 0.0 }, { 400.0, 3.0, 0.0 } } };
};

struct BodyFade
{
    double low = 0, high = 0;            // dB per second, below and above the crossover; negative = rings longer
    double lowLimit = 0, highLimit = 0;  // the most it may add up to, in dB, with the same sign
};

struct BodyModel
{
    std::string_view id, name;
    BodyFade fade;  // compared with a solid body
    BodyRing ring;
};

// Starting guesses, to be tuned by ear. DAW sessions save the index: append only.
inline constexpr std::array kBodies {
    BodyModel { "solid",    "Solid",       {}, {} },
    BodyModel { "semi",     "Semi-hollow", {  3.5,  4.5,  9.0,  9.0 }, { 1.5, { { { 140.0, 5.0, 1.5 }, { 240.0, 5.0, 1.5 }, { 430.0, 3.0, 1.0 } } } } },
    BodyModel { "hollow",   "Hollow",      { 10.0, 13.0, 18.0, 20.0 }, { 2.0, { { { 110.0, 5.0, 2.5 }, { 210.0, 5.0, 3.0 }, { 400.0, 3.0, 2.0 } } } } },
    BodyModel { "aluminum", "Aluminum",    { -1.0, -8.0, -3.0, -8.0 }, {} },
};

inline constexpr int kNumBodies = static_cast<int> (kBodies.size());
inline constexpr double kMaxBodyStrength = 1.5;
inline constexpr double kBodyCrossoverHz = 1000.0;
inline constexpr double kMaxBodyLiftDb = 10.0;  // turning a fading note up brings up hiss and hum too

// Everything it takes to get from one body to another. All zeros (apart from the
// modes' hz and q) = no change.
struct BodyChange
{
    BodyFade fade;
    BodyRing remove, add;

    double size() const
    {
        double sum = std::fabs (fade.low) + std::fabs (fade.high) + std::fabs (fade.lowLimit) + std::fabs (fade.highLimit);
        for (const auto* ring : { &remove, &add })
        {
            sum += std::fabs (ring->thunk);
            for (const auto& m : ring->modes)
                sum += std::fabs (m.boostDb);
        }
        return sum;
    }

    void glideTowards (const BodyChange& goal, double a)
    {
        auto step = [a] (double& v, double g) { v += (g - v) * a; };
        auto stepRing = [&step] (BodyRing& ring, const BodyRing& g)
        {
            step (ring.thunk, g.thunk);
            for (size_t i = 0; i < ring.modes.size(); ++i)
            {
                step (ring.modes[i].hz, g.modes[i].hz);
                step (ring.modes[i].q, g.modes[i].q);
                step (ring.modes[i].boostDb, g.modes[i].boostDb);
            }
        };
        step (fade.low, goal.fade.low);            step (fade.high, goal.fade.high);
        step (fade.lowLimit, goal.fade.lowLimit);  step (fade.highLimit, goal.fade.highLimit);
        stepRing (remove, goal.remove);
        stepRing (add, goal.add);

        // Arrive, so that "no change" is a true bypass.
        if (goal.size() == 0.0 && size() < 1.0e-6)
            *this = goal;
    }
};

inline BodyChange changeBody (int from, int to, double strength)
{
    if (from == to || strength <= 0.0)
        return {};

    const auto& a = kBodies[(size_t) from];
    const auto& b = kBodies[(size_t) to];
    auto limit = [] (double db) { return std::max (db, -kMaxBodyLiftDb); };

    BodyChange c { { b.fade.low - a.fade.low, b.fade.high - a.fade.high,
                     limit (b.fade.lowLimit - a.fade.lowLimit), limit (b.fade.highLimit - a.fade.highLimit) },
                   a.ring, b.ring };
    for (double* v : { &c.fade.low, &c.fade.high, &c.fade.lowLimit, &c.fade.highLimit, &c.remove.thunk, &c.add.thunk })
        *v *= strength;
    for (auto* ring : { &c.remove, &c.add })
        for (auto& m : ring->modes)
            m.boostDb *= strength;
    return c;
}

// A change turned into numbers for the audio loop.
struct RingCoeffs
{
    double thunk = 0.0;
    std::array<double, 3> boosts {};
    std::array<BiquadCoeffs, 3> resonators;
};

struct BodyCoeffs
{
    double lowStep = 1.0, highStep = 1.0;  // gain change per sample while fading
    double lowEnd = 1.0, highEnd = 1.0;    // where the fade stops
    RingCoeffs remove, add;
};

inline RingCoeffs designRing (const BodyRing& ring, double sampleRate)
{
    RingCoeffs c;
    c.thunk = ring.thunk;
    for (size_t i = 0; i < ring.modes.size(); ++i)
    {
        // Band-pass with unity gain and no phase shift at the centre: adding it is a clean boost.
        const auto& m = ring.modes[i];
        const double w = 2.0 * kPi * m.hz / sampleRate;
        const double alpha = std::sin (w) / (2.0 * m.q), a0 = 1.0 + alpha;
        c.resonators[i] = { alpha / a0, 0.0, -alpha / a0, -2.0 * std::cos (w) / a0, (1.0 - alpha) / a0 };
        c.boosts[i] = std::pow (10.0, m.boostDb / 20.0) - 1.0;
    }
    return c;
}

inline BodyCoeffs designBody (const BodyChange& change, double sampleRate)
{
    auto gain = [] (double db) { return std::pow (10.0, db / 20.0); };
    return { gain (-change.fade.low / sampleRate), gain (-change.fade.high / sampleRate),
             gain (-change.fade.lowLimit), gain (-change.fade.highLimit),
             designRing (change.remove, sampleRate), designRing (change.add, sampleRate) };
}

// Finds plucks. Listens to the top end only, where a note starts bright: strings that
// ring on together also swell, but they have lost their top end by then.
class PluckDetector
{
public:
    void prepare (double sampleRate)
    {
        const double w = 2.0 * kPi * std::min (kListenHz, 0.4 * sampleRate) / sampleRate, c = std::cos (w);
        const double alpha = std::sin (w) / std::sqrt (2.0), a0 = 1.0 + alpha;
        highpass.setCoeffs ({ (1.0 + c) / 2.0 / a0, -(1.0 + c) / a0, (1.0 + c) / 2.0 / a0,
                              -2.0 * c / a0, (1.0 - alpha) / a0 });
        blockLength = std::max (1, (int) std::lround (sampleRate * 0.001));
        reset();
    }

    void reset() noexcept
    {
        highpass.reset();
        blocks.fill (0.0);
        recent = before = after = 0.0;
        count = head = 0;
        sincePluck = kHold;
    }

    // The window must be longer than one cycle of the lowest string.
    void setBass (bool bass) noexcept { window = bass ? kBassWindow : kGuitarWindow; }

    // True on the sample where a new pluck is found.
    bool process (double x) noexcept
    {
        const double top = std::fabs (highpass.process (x));
        blocks[(size_t) head] = std::max (blocks[(size_t) head], top);

        bool found = false;
        if (sincePluck < kHold)
            after = std::max (after, top);  // the pluck is still building up
        else if (top > kRise * recent + kQuiet)
        {
            before = recent;
            after = top;
            sincePluck = 0;
            found = true;
        }

        if (++count >= blockLength)
        {
            count = 0;
            head = (head + 1) % kBassWindow;
            blocks[(size_t) head] = 0.0;
            recent = 0.0;
            for (int i = 0; i < window; ++i)
                recent = std::max (recent, blocks[(size_t) ((head + kBassWindow - i) % kBassWindow)]);
            sincePluck = std::min (sincePluck + 1, kHold);
        }
        return found;
    }

    bool settling() const noexcept { return sincePluck < kHold; }

    // How much of the sound belongs to the new pluck, by power.
    double share() const noexcept
    {
        const double r = after > 0.0 ? std::min (1.0, before / after) : 1.0;
        return 1.0 - r * r;
    }

    void flushDenormals() noexcept { highpass.flushDenormals(); }

private:
    static constexpr int kGuitarWindow = 17;  // ms: down to a low B (62 Hz)
    static constexpr int kBassWindow = 34;    // ms: down to a 5-string's low B (31 Hz)
    static constexpr int kHold = 20;          // ms before the next pluck can be found
    static constexpr double kRise = 1.54;     // a pluck rises at least 3.75 dB over the last window
    static constexpr double kQuiet = 0.0003;  // -70 dBFS: don't react to faint noise
    static constexpr double kListenHz = 4000.0;

    Biquad highpass;
    std::array<double, kBassWindow> blocks {};
    double recent = 0.0, before = 0.0, after = 0.0;
    int window = kGuitarWindow, blockLength = 48, count = 0, head = 0, sincePluck = kHold;
};

// The resonances of one body. remove() exactly undoes add(), without any delay.
class Ringer
{
public:
    void setCoeffs (const RingCoeffs& newCoeffs) noexcept
    {
        c = newCoeffs;
        for (size_t i = 0; i < resonators.size(); ++i)
            resonators[i].setCoeffs (c.resonators[i]);
    }

    void reset() noexcept
    {
        for (auto& r : resonators)
            r.reset();
        boosts.fill (0.0);
        thunk = 0.0;
    }

    // Once per sample, before add or remove. strike is 1 at a pluck, then dies away.
    void glide (double strike, double amount) noexcept
    {
        thunk += (c.thunk * strike - thunk) * amount;
        for (size_t i = 0; i < boosts.size(); ++i)
            boosts[i] += (c.boosts[i] - boosts[i]) * amount;
    }

    double add (double x) noexcept
    {
        double ring = 0.0;
        for (size_t i = 0; i < resonators.size(); ++i)
            ring += boosts[i] * resonators[i].process (x);
        return x + (1.0 + thunk) * ring;
    }

    // Solves y = add (x) for x. Each resonator's output is b0 x plus what it already holds.
    double remove (double y) noexcept
    {
        double held = 0.0, direct = 0.0;
        for (size_t i = 0; i < resonators.size(); ++i)
        {
            held += boosts[i] * resonators[i].held();
            direct += boosts[i] * c.resonators[i].b0;
        }
        const double x = (y - (1.0 + thunk) * held) / (1.0 + (1.0 + thunk) * direct);
        for (auto& r : resonators)
            r.process (x);
        return x;
    }

    void flushDenormals() noexcept
    {
        for (auto& r : resonators)
            r.flushDenormals();
        if (thunk < 1.0e-30) thunk = 0.0;
    }

private:
    RingCoeffs c;
    std::array<Biquad, 3> resonators;
    std::array<double, 3> boosts {};
    double thunk = 0.0;
};

// One channel of the effect.
class BodyEffect
{
public:
    void prepare (double sampleRate)
    {
        glide = 1.0 - std::exp (-1.0 / (0.001 * sampleRate));
        letGo = 1.0 - std::exp (-1.0 / (0.0001 * sampleRate));
        strikeStep = std::exp (-1.0 / (0.07 * sampleRate));
        crossover = 1.0 - std::exp (-2.0 * kPi * std::min (kBodyCrossoverHz, 0.4 * sampleRate) / sampleRate);
        detector.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        detector.reset();
        from.reset();
        to.reset();
        low = strike = 0.0;
        lowGoal = highGoal = lowBefore = highBefore = lowGain = highGain = 1.0;
    }

    void setBass (bool bass) noexcept { detector.setBass (bass); }

    void setCoeffs (const BodyCoeffs& newCoeffs) noexcept
    {
        c = newCoeffs;
        from.setCoeffs (c.remove);
        to.setCoeffs (c.add);
    }

    double process (double in) noexcept
    {
        if (detector.process (in))
        {
            lowBefore = lowGoal;
            highBefore = highGoal;
        }
        if (detector.settling())
        {
            const double share = detector.share();
            auto mix = [share] (double g) { return std::sqrt (share + (1.0 - share) * g * g); };
            lowGoal = mix (lowBefore);
            highGoal = mix (highBefore);
            strike = std::max (strike, share);
        }
        else
        {
            lowGoal *= c.lowStep;
            highGoal *= c.highStep;
            strike *= strikeStep;
        }
        // Also pulls the gain back in when a different body is chosen.
        lowGoal = std::clamp (lowGoal, std::min (1.0, c.lowEnd), std::max (1.0, c.lowEnd));
        highGoal = std::clamp (highGoal, std::min (1.0, c.highEnd), std::max (1.0, c.highEnd));

        // A lift must be gone before the new pluck gets loud, or it adds a spike to it.
        auto follow = [this] (double& gain, double goal)
        { gain += (goal - gain) * (detector.settling() && goal < gain ? letGo : glide); };
        follow (lowGain, lowGoal);
        follow (highGain, highGoal);
        from.glide (strike, glide);
        to.glide (strike, glide);

        const double x = from.remove (in);
        low += (x - low) * crossover;
        return to.add (highGain * x + (lowGain - highGain) * low);
    }

    void flushDenormals() noexcept
    {
        detector.flushDenormals();
        from.flushDenormals();
        to.flushDenormals();
        if (std::fabs (low) < 1.0e-30) low = 0.0;
        if (strike < 1.0e-30) strike = 0.0;
    }

private:
    BodyCoeffs c;
    PluckDetector detector;
    Ringer from, to;
    double glide = 1.0, letGo = 1.0, strikeStep = 1.0, crossover = 1.0;
    double lowGoal = 1.0, highGoal = 1.0, lowBefore = 1.0, highBefore = 1.0;
    double lowGain = 1.0, highGain = 1.0, low = 0.0;
    double strike = 0.0;  // 1 at a pluck, then dies away
};

} // namespace pickupswap
