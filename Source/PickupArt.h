#pragma once

// Vector drawings of the pickups. Stylised, drawn in code: no image files.
// To give a new pickup a picture, add one line to kPickupArt.

#include <juce_gui_basics/juce_gui_basics.h>

#include "PickupTable.h"

namespace pickupswap
{

enum class PickupShape
{
    coveredHumbucker, openHumbucker, wideRange, filtertron, toaster,
    soapbar, jazzmaster, strat, teleBridge, jaguar,
    lace, laceDual, rails, miniHumbucker, lipstick
};

struct PickupArt
{
    std::string_view id;
    PickupShape shape;
    juce::uint32 body;    // cover or bobbin colour
    juce::uint32 accent;  // mounting ring, or colour mark on a Lace Sensor
};

inline constexpr std::array kPickupArt {
    PickupArt { "gibson_hb_modern", PickupShape::coveredHumbucker, 0xffc9ced3, 0xff1b1b1d },
    PickupArt { "paf",              PickupShape::coveredHumbucker, 0xffc8bfa6, 0xffe6d3a3 },
    PickupArt { "lp70s_hb",         PickupShape::openHumbucker,    0xff1d1d20, 0xffe6d3a3 },
    PickupArt { "p90",              PickupShape::soapbar,          0xffead9ad, 0 },
    PickupArt { "strat_vintage",    PickupShape::strat,            0xfff1eee4, 0 },
    PickupArt { "tele_bridge",      PickupShape::teleBridge,       0xff1d1d20, 0xffc3c8cd },
    PickupArt { "jazzmaster",       PickupShape::jazzmaster,       0xfff0ead8, 0 },
    PickupArt { "jaguar",           PickupShape::jaguar,           0xfff1eee4, 0xffc3c8cd },
    PickupArt { "rick_toaster",     PickupShape::toaster,          0xffcfd4d8, 0 },
    PickupArt { "filtertron",       PickupShape::filtertron,       0xffcfd4d8, 0 },
    PickupArt { "lace_blue",        PickupShape::lace,             0xfff1eee4, 0xff2f6fd0 },
    PickupArt { "lace_red",         PickupShape::lace,             0xfff1eee4, 0xffcf3030 },
    PickupArt { "lace_red_dually",  PickupShape::laceDual,         0xff232326, 0xffcf3030 },
    PickupArt { "wide_range",       PickupShape::wideRange,        0xffcfd4d8, 0 },
    PickupArt { "dimarzio_corgan",  PickupShape::rails,            0xfff1eee4, 0 },
    PickupArt { "jb_jr",            PickupShape::miniHumbucker,    0xfff1eee4, 0 },
    PickupArt { "texas_special",    PickupShape::strat,            0xfff4ead0, 0 },
    PickupArt { "lace_gold",        PickupShape::lace,             0xfff1eee4, 0xffd2a02c },
    PickupArt { "lipstick",         PickupShape::lipstick,         0xffcfd4d8, 0 },
    PickupArt { "lace_silver",      PickupShape::lace,             0xfff1eee4, 0xff9aa0a6 },
};

constexpr const PickupArt* findPickupArt (std::string_view id)
{
    for (const auto& a : kPickupArt)
        if (a.id == id)
            return &a;
    return nullptr;
}

constexpr bool everyPickupHasArt()
{
    for (const auto& p : kPickups)
        if (findPickupArt (p.id) == nullptr)
            return false;
    return true;
}

static_assert (everyPickupHasArt(), "Add a line to kPickupArt for the new pickup");

// Draws the pickup centred in the area, keeping its proportions.
void drawPickup (juce::Graphics&, juce::Rectangle<float> area, int pickupIndex);

} // namespace pickupswap
