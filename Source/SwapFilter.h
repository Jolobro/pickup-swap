#pragma once

// The swap filter: one biquad that divides out the source pickup's resonance
// and applies the target's.
//
//   pickup:  H(s) = w0^2 / (s^2 + (w0/Q) s + w0^2)
//   swap:    C(s) = H_t / H_s = (wt^2/ws^2) * (s^2 + (ws/Qs) s + ws^2)
//                                           / (s^2 + (wt/Qt) s + wt^2)
//
// Discretised with the bilinear transform, both resonances pre-warped so they
// land exactly where the analog prototype puts them.

#include <cmath>

namespace pickupswap
{

inline constexpr double kPi = 3.14159265358979323846;

struct Resonance
{
    double f0Hz;
    double q;
};

struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;  // numerator
    double a1 = 0.0, a2 = 0.0;            // denominator, a0 normalised to 1
};

// |C(j*2*pi*f)| of the analog prototype. Reference for tests.
inline double analogSwapMagnitude (Resonance src, Resonance tgt, double fHz)
{
    const double w  = 2.0 * kPi * fHz;
    const double ws = 2.0 * kPi * src.f0Hz;
    const double wt = 2.0 * kPi * tgt.f0Hz;

    // |s^2 + (w0/Q)s + w0^2| at s = jw
    auto sectionMag = [w] (double w0, double q)
    {
        const double re = w0 * w0 - w * w;
        const double im = w0 * w / q;
        return std::sqrt (re * re + im * im);
    };

    return (wt * wt) / (ws * ws) * sectionMag (ws, src.q) / sectionMag (wt, tgt.q);
}

// |H(e^jw)| of a digital biquad. Used by tests.
inline double digitalMagnitude (const BiquadCoeffs& c, double fHz, double sampleRate)
{
    const double w = 2.0 * kPi * fHz / sampleRate;
    const double c1 = std::cos (w), s1 = std::sin (w);
    const double c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);

    const double nr = c.b0 + c.b1 * c1 + c.b2 * c2;
    const double ni = -(c.b1 * s1 + c.b2 * s2);
    const double dr = 1.0 + c.a1 * c1 + c.a2 * c2;
    const double di = -(c.a1 * s1 + c.a2 * s2);

    return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
}

// Highest f0 we allow at a given sample rate. Trims can push a target past
// 6 kHz; pre-warping blows up as f0 approaches Nyquist, so keep a margin.
inline double maxResonanceHz (double sampleRate)
{
    return std::fmin (20000.0, 0.45 * sampleRate);
}

// Pre-warping puts the peak's centre in the right place, but the bilinear
// transform still squeezes the upper half of a broad peak toward Nyquist.
// Pre-warp the bandwidth as well: express Q as a bandwidth in octaves and
// widen it by w0/sin(w0) (the RBJ cookbook's bandwidth form).
inline double prewarpQ (double q, double f0Hz, double sampleRate)
{
    const double w0 = 2.0 * kPi * f0Hz / sampleRate;
    const double ln2 = std::log (2.0);
    const double octaves = 2.0 / ln2 * std::asinh (1.0 / (2.0 * q));
    return 1.0 / (2.0 * std::sinh (ln2 / 2.0 * octaves * w0 / std::sin (w0)));
}

inline BiquadCoeffs designSwap (Resonance src, Resonance tgt, double sampleRate)
{
    const double K = 2.0 * sampleRate;
    auto prewarp = [sampleRate, K] (double fHz) { return K * std::tan (kPi * fHz / sampleRate); };

    const double ws = prewarp (src.f0Hz);
    const double wt = prewarp (tgt.f0Hz);
    src.q = prewarpQ (src.q, src.f0Hz, sampleRate);
    tgt.q = prewarpQ (tgt.q, tgt.f0Hz, sampleRate);

    // Bilinear transform of an analog section s^2 + a1 s + a0.
    struct Section { double c0, c1, c2; };
    auto bilinear = [K] (double a1, double a0)
    {
        return Section { K * K + a1 * K + a0,
                         2.0 * (a0 - K * K),
                         K * K - a1 * K + a0 };
    };

    const Section num = bilinear (ws / src.q, ws * ws);
    const Section den = bilinear (wt / tgt.q, wt * wt);
    const double gain = (wt * wt) / (ws * ws);

    BiquadCoeffs c;
    c.b0 = gain * num.c0 / den.c0;
    c.b1 = gain * num.c1 / den.c0;
    c.b2 = gain * num.c2 / den.c0;
    c.a1 = den.c1 / den.c0;
    c.a2 = den.c2 / den.c0;
    return c;
}

// Transposed Direct Form II, double precision.
class Biquad
{
public:
    void setCoeffs (const BiquadCoeffs& newCoeffs) noexcept { c = newCoeffs; }
    void reset() noexcept { z1 = z2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    // The next output, apart from what the next input adds to it (b0 x).
    double held() const noexcept { return z1; }

    // Keep the state out of denormal range during long silences, independent
    // of the CPU's flush-to-zero setting.
    void flushDenormals() noexcept
    {
        constexpr double tiny = 1.0e-30;
        if (std::fabs (z1) < tiny) z1 = 0.0;
        if (std::fabs (z2) < tiny) z2 = 0.0;
    }

private:
    BiquadCoeffs c;
    double z1 = 0.0, z2 = 0.0;
};

} // namespace pickupswap
