#pragma once

// The Fender TBX tone knob: what it does to a pickup's resonance.
//
// A stacked pot with a click in the middle (5). In the circuit:
//
//   signal --[ 1M section ]--+--[ 82k ]------------------- ground
//                            +--[ 250k section ]--[ 22 nF ]-- ground
//
//   0 to 5:   an ordinary tone control. The 1M section is almost a short (~1k).
//   5 to 10:  the 250k section is open. The 1M section fades out the 82k load.
//   10:       ~1.08M, much less load than an ordinary tone pot, so a sharper peak.
//
// The pickup table assumes an ordinary tone pot, so that one is taken out first.
// Only the load changes: coil and cable stay the same. Sources: docs/pickup-sources.md.

#include "SwapFilter.h"

#include <algorithm>
#include <cmath>

namespace pickupswap
{

inline constexpr double kTbxDetent = 5.0, kTbxMax = 10.0;

// (1 + s/wz) / (1 + s/wp), flat at DC. Equal frequencies = does nothing.
struct Shelf
{
    double zeroHz = 1000.0;
    double poleHz = 1000.0;
};

struct TonedPickup
{
    Resonance resonance;
    double levelDb = 0.0;  // change in level from the different load
    Shelf shelf;           // only does something below the detent
};

// The values that turn a pickup's f0 and Q back into a circuit.
struct PickupCircuit
{
    static constexpr double kCapacitance = 620.0e-12;     // cable, pickup and wiring, with a 500 pF cable
    static constexpr double kOhmsPerHenry = 2000.0;       // winding resistance: 1.7-2.1k per henry for the measured ones
    static constexpr double kTonePot = 1.0 / 500.0e3;     // the ordinary tone pot in the table's 200k load (500k || 500k || 1M amp)
    static constexpr double kLeastLoad = 1.0 / 2.0e6;

    double c, l, r;
    double load;      // conductance to ground, with the ordinary tone pot
    double loadLeft;  // the same without it

    PickupCircuit (Resonance p, double cablePf)
    {
        const double w = 2.0 * kPi * p.f0Hz, damping = w / p.q;
        const double rPerL = std::fmin (kOhmsPerHenry, 0.5 * damping);
        c = kCapacitance * cablePf / 500.0;
        load = c * (damping - rPerL);
        l = 1.0 / (c * std::fmax (w * w - rPerL * load / c, 0.1 * w * w));
        r = rPerL * l;
        loadLeft = std::fmin (load, std::fmax (load - kTonePot, kLeastLoad));
    }
};

struct TbxParts
{
    static constexpr double kResistor = 82.0e3, kCap = 22.0e-9;

    double upper;  // 1M section
    double lower;  // 250k section, only connected below the detent
    bool hasCap;

    explicit TbxParts (double knob)
    {
        knob = std::clamp (knob, 0.0, kTbxMax);
        upper = 1.0e3 + (1.0e6 - 1.0e3) * std::fmax (0.0, knob - kTbxDetent) / (kTbxMax - kTbxDetent);
        lower = 250.0e3 * std::pow (knob / kTbxDetent, 3.32);  // audio taper: a tenth of the way at half the travel
        hasCap = knob < kTbxDetent;
    }
};

inline TonedPickup applyTbx (Resonance pickup, double knob, double cablePf)
{
    const PickupCircuit p (pickup, cablePf);
    const TbxParts t (knob);

    // Pickup and load without the TBX: p2 s^2 + p1 s + p0.
    const double p2 = p.l * p.c, p1 = p.r * p.c + p.l * p.loadLeft, p0 = 1.0 + p.r * p.loadLeft;
    const double dcLoad = p0 + p.r / (t.upper + TbxParts::kResistor);

    TonedPickup out;
    out.levelDb = 20.0 * std::log10 ((1.0 + p.r * p.load) / dcLoad);

    if (! t.hasCap)
    {
        // Just a resistor: still one resonance.
        const double w = std::sqrt (dcLoad / p2);
        out.resonance = { w / (2.0 * kPi), w * p2 / (p1 + p.l / (t.upper + TbxParts::kResistor)) };
        return out;
    }

    // The TBX conducts (1 + b s) / (c + d s). With it the pickup's denominator becomes a
    // cubic: one real pole, which goes to the shelf, and a resonance.
    const double b = TbxParts::kCap * (t.lower + TbxParts::kResistor);
    const double c = t.upper + TbxParts::kResistor;
    const double d = t.upper * b + TbxParts::kResistor * t.lower * TbxParts::kCap;
    const double d3 = p2 * d;
    const double d2 = p2 * c + p1 * d + p.l * b;
    const double d1 = p1 * c + p0 * d + p.r * b + p.l;
    const double d0 = p0 * c + p.r;

    // All coefficients are positive, so there is a pole -x with x between 0 and d2/d3.
    double lo = 0.0, hi = d2 / d3;
    for (int i = 0; i < 60; ++i)
    {
        const double x = 0.5 * (lo + hi);
        (d0 - x * (d1 - x * (d2 - x * d3)) > 0.0 ? lo : hi) = x;
    }
    const double pole = 0.5 * (lo + hi);
    const double w = std::sqrt (d0 / (d3 * pole));

    out.resonance = { w / (2.0 * kPi), w / (d2 / d3 - pole) };
    out.shelf = { c / d / (2.0 * kPi), pole / (2.0 * kPi) };
    return out;
}

inline BiquadCoeffs designShelf (Shelf s, double sampleRate)
{
    // Bilinear transform with both corners pre-warped: 1/tan is K/w.
    const double z = 1.0 / std::tan (kPi * s.zeroHz / sampleRate);
    const double p = 1.0 / std::tan (kPi * s.poleHz / sampleRate);
    BiquadCoeffs c;
    c.b0 = (1.0 + z) / (1.0 + p);
    c.b1 = (1.0 - z) / (1.0 + p);
    c.a1 = (1.0 - p) / (1.0 + p);
    return c;
}

} // namespace pickupswap
