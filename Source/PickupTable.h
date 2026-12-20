#pragma once

// The pickup table: the ONLY place pickup data lives.
// Adding or retuning a pickup never touches DSP code.
//
// Values are approximate *loaded* responses (typical pots, ~500 pF cable),
// starting points to be tuned by ear. When a value changes after an ear test,
// log why in docs/tuning-log.md; cite measured sources in docs/pickup-sources.md.
//
// IMPORTANT: the order here is the order of the Source/Target choice lists, and
// DAW sessions save the *index*. Append new pickups at the end; never reorder or
// delete entries, or saved sessions will load the wrong pickup.

#include <array>
#include <string_view>

namespace pickupswap
{

// The folders in the pickup menus, in menu order.
enum class PickupType { humbucker, miniHumbucker, singleCoil, laceSensor };

struct PickupFolder
{
    PickupType type;
    std::string_view name;
};

inline constexpr std::array kPickupFolders {
    PickupFolder { PickupType::humbucker,     "Humbuckers" },
    PickupFolder { PickupType::miniHumbucker, "Single-coil-size humbuckers" },
    PickupFolder { PickupType::singleCoil,    "Single coils" },
    PickupFolder { PickupType::laceSensor,    "Lace Sensors" },
};

struct PickupModel
{
    std::string_view id;
    PickupType type;
    std::string_view name;
    double f0Hz;     // loaded resonant frequency
    double q;        // peak sharpness
    double levelDb;  // output relative to a PAF-style humbucker
    std::string_view usedBy;
};

inline constexpr std::array kPickups {
    PickupModel { "gibson_hb_modern", PickupType::humbucker,     "Gibson modern humbucker",          2600.0, 1.8,  0.0, "Les Paul stock (default source)" },
    PickupModel { "paf",              PickupType::humbucker,     "Gibson PAF / '57 humbucker",       2800.0, 1.9,  0.0, "Harrison's \"Lucy\" Les Paul" },
    PickupModel { "lp70s_hb",         PickupType::humbucker,     "'70s Les Paul humbucker",          3000.0, 1.9,  0.0, "Dean DeLeo (STP)" },
    PickupModel { "p90",              PickupType::singleCoil,    "Gibson P-90",                      3000.0, 2.4,  1.0, "Epiphone Casino; Les Paul Special/TV" },
    PickupModel { "strat_vintage",    PickupType::singleCoil,    "Fender Strat vintage single coil", 4200.0, 2.2, -3.0, "Harrison, Lennon, DeLeo; Gish-era Corgan" },
    PickupModel { "tele_bridge",      PickupType::singleCoil,    "Fender Tele bridge",               3800.0, 2.5, -2.0, "DeLeo (\"Vasoline\" Tele), Iha" },
    PickupModel { "jazzmaster",       PickupType::singleCoil,    "Fender Jazzmaster",                3100.0, 2.6, -1.0, "Kevin Shields (MBV)" },
    PickupModel { "jaguar",           PickupType::singleCoil,    "Fender Jaguar",                    4800.0, 2.4, -4.0, "Corgan (\"sad guitar\"), Shields" },
    PickupModel { "rick_toaster",     PickupType::singleCoil,    "Rickenbacker \"toaster\"",         4500.0, 2.8, -3.0, "Lennon 325, Harrison 360/12" },
    PickupModel { "filtertron",       PickupType::humbucker,     "Gretsch Filter'Tron",              4800.0, 2.0, -3.0, "Harrison (Duo Jet / Country Gent)" },
    PickupModel { "lace_blue",        PickupType::laceSensor,    "Lace Sensor Blue",                 2100.0, 1.0, -2.0, "Greenwood Tele Plus neck; Corgan Strat neck" },
    PickupModel { "lace_red",         PickupType::laceSensor,    "Lace Sensor Red",                  1850.0, 1.0, -1.0, "Corgan Strat bridge" },
    PickupModel { "lace_red_dually",  PickupType::laceSensor,    "Lace Sensor Red-Red Dually",       1450.0, 1.0,  2.0, "Greenwood Tele Plus bridge" },
    PickupModel { "wide_range",       PickupType::humbucker,     "Fender Wide Range humbucker",      3500.0, 1.8,  1.0, "Thom Yorke (Tele Deluxe)" },
    PickupModel { "dimarzio_corgan",  PickupType::miniHumbucker, "DiMarzio Billy Corgan humbucker",  3000.0, 1.6,  3.0, "Corgan signature Strat (2008)" },
    PickupModel { "jb_jr",            PickupType::miniHumbucker, "Seymour Duncan JB Jr.",            2300.0, 1.4,  3.0, "O'Brien EOB Strat bridge" },
    PickupModel { "texas_special",    PickupType::singleCoil,    "Fender Texas Special Strat",       3950.0, 2.1, -2.0, "O'Brien EOB Strat middle" },
    PickupModel { "lace_gold",        PickupType::laceSensor,    "Lace Sensor Gold",                 3600.0, 1.0, -3.0, "O'Brien's Clapton Strats" },
    PickupModel { "lipstick",         PickupType::singleCoil,    "Danelectro lipstick",              5200.0, 1.6, -4.0, "DeLeo's Danelectro (STP, 2010)" },
    PickupModel { "lace_silver",      PickupType::laceSensor,    "Lace Sensor Silver",               3000.0, 1.0, -2.5, "Corgan Strat middle" },
};

inline constexpr int kNumPickups = static_cast<int> (kPickups.size());

constexpr int pickupIndex (std::string_view id)
{
    for (int i = 0; i < kNumPickups; ++i)
        if (kPickups[(size_t) i].id == id)
            return i;
    return -1;
}

inline constexpr int kDefaultSourceIndex = pickupIndex ("gibson_hb_modern");
inline constexpr int kDefaultTargetIndex = pickupIndex ("jazzmaster");
inline constexpr int kDefaultSecondIndex = pickupIndex ("lace_silver");

static_assert (kDefaultSourceIndex >= 0 && kDefaultTargetIndex >= 0 && kDefaultSecondIndex >= 0);

} // namespace pickupswap
