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
    lace, laceDual, rails, miniHumbucker, lipstick,
    goldFoil, barPickup, horseshoe, alumitone, active, firebird, dynasonic,
    splitCoil, jazzBass, stingray, mudbucker, horseshoeBass, staple, thunderbird,
    hiGain, plainCover, splitOval,
    metalCover, gibsonMini, triSonic, bassSoapbar, bassSingle, chromeFrame,
    bigPoleStrat, domePoles, offKilter, bladeJazzmaster, regal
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
    PickupArt { "gold_foil",        PickupShape::goldFoil,         0xffcfd4d8, 0xffc99a35 },
    PickupArt { "charlie_christian", PickupShape::barPickup,       0xff1d1d20, 0xffead9ad },
    PickupArt { "rick_horseshoe",   PickupShape::horseshoe,        0xffc3c8cd, 0 },
    PickupArt { "alumitone",        PickupShape::alumitone,        0xffc9ced3, 0 },
    PickupArt { "emg_81",           PickupShape::active,           0xff1d1d20, 0 },
    PickupArt { "firebird",         PickupShape::firebird,         0xffcfd4d8, 0 },
    PickupArt { "dynasonic",        PickupShape::dynasonic,        0xff1d1d20, 0xffcfd4d8 },
    PickupArt { "p_bass",           PickupShape::splitCoil,        0xff1d1d20, 0 },
    PickupArt { "jazz_bass",        PickupShape::jazzBass,         0xff1d1d20, 0 },
    PickupArt { "stingray",         PickupShape::stingray,         0xff1d1d20, 0 },
    PickupArt { "mudbucker",        PickupShape::mudbucker,        0xffcfd4d8, 0 },
    PickupArt { "rick_bass",        PickupShape::horseshoeBass,    0xffc3c8cd, 0 },
    PickupArt { "hofner_bass",      PickupShape::staple,           0xffcfd4d8, 0 },
    PickupArt { "thunderbird",      PickupShape::thunderbird,      0xffcfd4d8, 0 },
    PickupArt { "rick_higain",      PickupShape::hiGain,           0xff1d1d20, 0xffcfd4d8 },
    PickupArt { "mustang",          PickupShape::plainCover,       0xfff1eee4, 0 },
    PickupArt { "mustang_bass",     PickupShape::splitOval,        0xff1d1d20, 0 },
    PickupArt { "rockfield_mafia",  PickupShape::openHumbucker,    0xff1d1d20, 0xff1b1b1d },
    PickupArt { "rockfield_fat_ass", PickupShape::openHumbucker,    0xff1d1d20, 0xff1b1b1d },
    PickupArt { "rockfield_swc",    PickupShape::openHumbucker,    0xff1d1d20, 0xff1b1b1d },
    PickupArt { "rockfield_swv",    PickupShape::openHumbucker,    0xff1d1d20, 0xff1b1b1d },
    PickupArt { "tele_neck",        PickupShape::metalCover,       0xffcfd4d8, 0 },
    PickupArt { "duncan_jb",        PickupShape::openHumbucker,    0xff1d1d20, 0xff1b1b1d },
    PickupArt { "super_distortion", PickupShape::openHumbucker,    0xffead9ad, 0xff1b1b1d },
    PickupArt { "gibson_mini",      PickupShape::gibsonMini,       0xffcfd4d8, 0xffead9ad },
    PickupArt { "tri_sonic",        PickupShape::triSonic,         0xffcfd4d8, 0 },
    PickupArt { "emg_40dc",         PickupShape::bassSoapbar,      0xff1d1d20, 0 },
    PickupArt { "p_bass_51",        PickupShape::bassSingle,       0xff1d1d20, 0 },
    PickupArt { "teisco_top20",     PickupShape::chromeFrame,      0xffcfd4d8, 0xfff1eee4 },
    PickupArt { "quarter_pound",    PickupShape::bigPoleStrat,     0xfff1eee4, 0 },
    PickupArt { "invader",          PickupShape::domePoles,        0xff1d1d20, 0xff1b1b1d },
    PickupArt { "lollar_special_s", PickupShape::strat,            0xfff4ead0, 0 },
    PickupArt { "lollar_imperial_hw", PickupShape::coveredHumbucker, 0xffc8bfa6, 0xff1b1b1d },
    PickupArt { "fralin_vintage_hot", PickupShape::strat,            0xfff1eee4, 0 },
    PickupArt { "fralin_hc_p90",    PickupShape::soapbar,          0xff1d1d20, 0 },
    PickupArt { "off_kiltertron",   PickupShape::offKilter,        0xffcfd4d8, 0 },
    PickupArt { "lollar_blademaster", PickupShape::bladeJazzmaster, 0xffead9ad, 0 },
    PickupArt { "lollar_regal",     PickupShape::regal,            0xffc8bfa6, 0 },
    PickupArt { "lollar_mini",      PickupShape::gibsonMini,       0xffcfd4d8, 0xff1d1d20 },
    PickupArt { "antiquity2_mini",  PickupShape::gibsonMini,       0xffc8bfa6, 0xffead9ad },
    PickupArt { "duncan_sm3",       PickupShape::firebird,         0xffcfd4d8, 0 },
    PickupArt { "duncan_sm2",       PickupShape::firebird,         0xffcfd4d8, 0 },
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
