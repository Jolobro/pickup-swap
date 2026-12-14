#pragma once

// Artist presets. A preset sets the target pickup and the trims; it never
// changes the source, because the source is the user's own guitar.

#include "PickupTable.h"

namespace pickupswap
{

struct Preset
{
    std::string_view name;
    std::string_view targetId;
    std::string_view position;   // which pickup to select on the Les Paul
    double resonanceTrimOct = 0.0;
    double qTrim = 1.0;
    double cablePf = 500.0;
};

inline constexpr std::array kPresets {
    Preset { "Init (Les Paul -> Jazzmaster)",   "jazzmaster",      "bridge" },
    Preset { "Greenwood - Tele Plus bridge",    "lace_red_dually", "bridge" },
    Preset { "Greenwood - Tele Plus neck",      "lace_blue",       "neck" },
    Preset { "Yorke - Tele Deluxe",             "wide_range",      "bridge" },
    Preset { "Harrison - Rickenbacker 12",      "rick_toaster",    "bridge" },
    Preset { "Lennon - Casino",                 "p90",             "bridge" },
    Preset { "Harrison - Gretsch",              "filtertron",      "neck" },
    Preset { "Corgan - Lace Strat (Siamese)",   "lace_red",        "bridge" },
    Preset { "Corgan - Jaguar \"sad guitar\"",  "jaguar",          "neck" },
    Preset { "Corgan - Signature Strat",        "dimarzio_corgan", "bridge" },
    Preset { "Shields - Jazzmaster",            "jazzmaster",      "bridge (or both)" },
    Preset { "DeLeo - '70s Les Paul",           "lp70s_hb",        "bridge" },
    Preset { "DeLeo - Les Paul TV Special",     "p90",             "bridge" },
};

inline constexpr int kNumPresets = static_cast<int> (kPresets.size());

constexpr bool presetsAreValid()
{
    for (const auto& p : kPresets)
        if (pickupIndex (p.targetId) < 0)
            return false;
    return true;
}

static_assert (presetsAreValid(), "A preset names a pickup id that is not in the table");

} // namespace pickupswap
