#pragma once

// Position shift: makes a pickup sound as if it sat somewhere else on the string.
//
// A pickup at fraction p of the scale length (0 = bridge saddle) hears each wave
// twice: on its way to the bridge and again after reflecting, p / f_open seconds
// later. That is a comb, 1 - z^-(p / f_open). It does not depend on the fret,
// only on the string, and the plugin hears all six strings at once. So we average
// the six echoes:
//
//   M_p(z) = mean over strings of z^-(p / f_open)
//   shift:   C(z) = (1 - d M_target) / (1 - d M_source)
//
// With d = 0.8 this is within 0.8 dB RMS (80 Hz - 6 kHz) of the true average
// change over the six strings. The taps add up to less than 1, so the feedback
// is always stable. d = 0 is an exact bypass. Equal positions cancel exactly.
//
// On a bass the same thing happens with the four bass strings. `bass` goes from 0
// (guitar) to 1 (bass) and blends the two averages, so switching never clicks.
//
// Zero latency: the direct signal is never delayed, only the echoes are.

#include "SwapFilter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pickupswap
{

// Positions are fractions of the scale length, measured from the bridge saddle
// to the middle of the pickup, so they work for any scale length.
inline constexpr double kMinPosition    = 0.04;
inline constexpr double kMaxPosition    = 0.28;
inline constexpr double kBridgePosition = 0.07;
inline constexpr double kMiddlePosition = 0.15;
inline constexpr double kNeckPosition   = 0.25;

inline constexpr double kPositionDepth = 0.8;

// Standard tuning, low E to high E.
inline constexpr std::array kOpenStringsHz { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
inline constexpr std::array kBassStringsHz { 41.20, 55.0, 73.42, 98.0 };

// |1 - depth * M_p| at one frequency.
inline double positionMagnitude (double position, double depth, double fHz, bool bass = false)
{
    double re = 0.0, im = 0.0;
    auto add = [&] (const auto& strings)
    {
        for (double open : strings)
        {
            const double w = 2.0 * kPi * fHz * position / open;
            re += std::cos (w) / (double) strings.size();
            im -= std::sin (w) / (double) strings.size();
        }
    };
    if (bass) add (kBassStringsHz); else add (kOpenStringsHz);
    const double g = depth;
    return std::hypot (1.0 - g * re, g * im);
}

inline double positionShiftMagnitude (double source, double target, double depth, double fHz, bool bass = false)
{
    return positionMagnitude (target, depth, fHz, bass) / positionMagnitude (source, depth, fHz, bass);
}

// Gain that keeps the loudness about the same after a shift. A neck pickup really
// does hear more string movement, but guitars set it lower to balance that out.
inline double positionMakeupDb (double source, double target, bool bass = false)
{
    constexpr int points = 32;
    const double lo = bass ? 40.0 : 80.0, hi = bass ? 1250.0 : 2500.0;  // a bass is an octave lower
    double power = 0.0;
    for (int i = 0; i < points; ++i)
    {
        const double m = positionShiftMagnitude (source, target, kPositionDepth,
                                                 lo * std::pow (hi / lo, i / double (points - 1)), bass);
        power += m * m;
    }
    return -10.0 * std::log10 (power / points);
}

// One channel of the filter. Delay times and depth may change every sample.
class PositionShifter
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        size_t size = 16;
        while ((double) size < kMaxPosition / kBassStringsHz[0] * sampleRate + 4.0)
            size *= 2;
        dry.assign (size, 0.0);
        shifted.assign (size, 0.0);
        reset();
    }

    void reset() noexcept
    {
        std::fill (dry.begin(), dry.end(), 0.0);
        std::fill (shifted.begin(), shifted.end(), 0.0);
        pos = 0;
    }

    // While off: just keep the history so that switching on is smooth.
    void push (double x) noexcept { write (x, x); }

    double process (double x, double source, double target, double depth, double bass = 0.0) noexcept
    {
        double echoes = 0.0;
        if (bass < 1.0)
            echoes += (1.0 - bass) * averageEcho (kOpenStringsHz, source, target);
        if (bass > 0.0)
            echoes += bass * averageEcho (kBassStringsHz, source, target);

        const double y = x + depth * echoes;
        write (x, std::fabs (y) < 1.0e-20 ? 0.0 : y);  // -400 dB: no denormals in the feedback
        return y;
    }

private:
    template <typename Strings>
    double averageEcho (const Strings& strings, double source, double target) const noexcept
    {
        double sum = 0.0;
        for (double open : strings)
            sum += read (shifted, source / open) - read (dry, target / open);
        return sum / (double) strings.size();
    }

    void write (double x, double y) noexcept
    {
        dry[pos] = x;
        shifted[pos] = y;
        pos = (pos + 1) & (dry.size() - 1);
    }

    // Linear interpolation. `pos` is the sample being computed, so 1 is the shortest delay.
    double read (const std::vector<double>& line, double seconds) const noexcept
    {
        const double delay = std::max (1.0, seconds * sampleRate);
        const auto whole = (size_t) delay;
        const double frac = delay - (double) whole;
        const size_t mask = line.size() - 1;
        const double a = line[(pos - whole) & mask];
        const double b = line[(pos - whole - 1) & mask];
        return a + (b - a) * frac;
    }

    std::vector<double> dry, shifted;
    size_t pos = 0;
    double sampleRate = 48000.0;
};

} // namespace pickupswap
