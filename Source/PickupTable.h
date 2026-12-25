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
// delete entries, or saved sessions will load the wrong pickup. To remove a pickup,
// mark it retired: it leaves the menus, and old sessions that use it still work.

#include <array>
#include <string_view>

namespace pickupswap
{

// The folders in the pickup menus, in menu order.
enum class PickupType { humbucker, miniHumbucker, singleCoil, laceSensor, bass };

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
    PickupFolder { PickupType::bass,          "Bass" },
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
    bool retired = false;  // not in the menus any more, see above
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
    PickupModel { "lace_blue",        PickupType::laceSensor,    "Lace Sensor Blue",                 2400.0, 1.35, -2.0, "Greenwood Tele Plus neck; Corgan Strat neck" },
    PickupModel { "lace_red",         PickupType::laceSensor,    "Lace Sensor Red",                  2150.0, 1.3, -1.0, "Corgan Strat bridge" },
    PickupModel { "lace_red_dually",  PickupType::laceSensor,    "Lace Sensor Red-Red Dually",       1650.0, 1.2,  2.0, "Greenwood Tele Plus bridge" },
    PickupModel { "wide_range",       PickupType::humbucker,     "Fender Wide Range humbucker",      3500.0, 1.8,  1.0, "Thom Yorke (Tele Deluxe)" },
    PickupModel { "dimarzio_corgan",  PickupType::miniHumbucker, "DiMarzio Billy Corgan humbucker",  3000.0, 1.6,  3.0, "Corgan signature Strat (2008)" },
    PickupModel { "jb_jr",            PickupType::miniHumbucker, "Seymour Duncan JB Jr.",            2300.0, 1.4,  3.0, "O'Brien EOB Strat bridge" },
    PickupModel { "texas_special",    PickupType::singleCoil,    "Fender Texas Special Strat",       3950.0, 2.1, -2.0, "O'Brien EOB Strat middle" },
    PickupModel { "lace_gold",        PickupType::laceSensor,    "Lace Sensor Gold",                 4100.0, 1.7, -3.0, "O'Brien's Clapton Strats" },
    PickupModel { "lipstick",         PickupType::singleCoil,    "Danelectro lipstick",              5200.0, 1.6, -4.0, "DeLeo's Danelectro (STP, 2010)" },
    PickupModel { "lace_silver",      PickupType::laceSensor,    "Lace Sensor Silver",               3350.0, 1.7, -2.5, "Corgan Strat middle" },
    PickupModel { "gold_foil",        PickupType::singleCoil,    "DeArmond gold foil",               3250.0, 1.8, -2.0, "'60s Harmony and Silvertone guitars" },
    PickupModel { "charlie_christian", PickupType::singleCoil,   "Charlie Christian bar pickup",     3100.0, 1.0, -1.0, "Charlie Christian (Gibson ES-150)" },
    PickupModel { "rick_horseshoe",   PickupType::singleCoil,    "Rickenbacker horseshoe",           3500.0, 1.8, -1.0, "\"Frying Pan\" and '30s lap steels" },
    PickupModel { "alumitone",        PickupType::humbucker,     "Lace Alumitone humbucker",         2350.0, 1.0, -1.0, "Modern aluminum-frame design" },
    PickupModel { "emg_81",           PickupType::humbucker,     "EMG 81 (active)",                  1630.0, 1.2,  4.0, "Metallica, Zakk Wylde" },
    PickupModel { "firebird",         PickupType::humbucker,     "Gibson Firebird humbucker",        4500.0, 2.0, -2.0, "Johnny Winter" },
    PickupModel { "dynasonic",        PickupType::singleCoil,    "DeArmond DynaSonic",               3000.0, 2.4,  0.0, "Duane Eddy, Cliff Gallup (Gretsch)" },
    PickupModel { "p_bass",           PickupType::bass,          "Fender Precision Bass split-coil", 2600.0, 1.8,  0.0, "James Jamerson, Steve Harris" },
    PickupModel { "jazz_bass",        PickupType::bass,          "Fender Jazz Bass",                 3550.0, 2.0, -2.0, "Jaco Pastorius, Geddy Lee" },
    PickupModel { "stingray",         PickupType::bass,          "Music Man StingRay (active)",      3800.0, 1.4,  2.0, "Flea, Bernard Edwards" },
    PickupModel { "mudbucker",        PickupType::bass,          "Gibson EB-0 \"mudbucker\"",        900.0, 1.2,  4.0, "Jack Bruce (EB-3)" },
    PickupModel { "rick_bass",        PickupType::bass,          "Rickenbacker 4001 bass",           3300.0, 2.2, -1.0, "Chris Squire, Paul McCartney" },
    PickupModel { "hofner_bass",      PickupType::bass,          "Hofner 500/1 violin bass",         2800.0, 1.3, -3.0, "Paul McCartney" },
    PickupModel { "thunderbird",      PickupType::bass,          "Gibson Thunderbird bass",          2400.0, 1.6,  2.0, "John Entwistle, Nikki Sixx" },
    PickupModel { "rick_higain",      PickupType::singleCoil,    "Rickenbacker Hi-Gain",             3500.0, 2.5, -1.0, "Peter Buck 360, Paul Weller 330" },
    PickupModel { "mustang",          PickupType::singleCoil,    "Fender Mustang vintage single coil", 3950.0, 2.2, -3.0, "Kurt Cobain; '60s Mustang and Duo-Sonic" },
    PickupModel { "mustang_bass",     PickupType::bass,          "Fender Mustang Bass split-coil",   3950.0, 1.9, -2.0, "Tina Weymouth (Talking Heads)" },
    PickupModel { "rockfield_mafia",  PickupType::humbucker,     "Rockfield Mafia",                 2450.0, 1.8,  2.5, "B.C. Rich guitars; Zoltan Bathory" },
    PickupModel { "rockfield_fat_ass", PickupType::humbucker,     "Rockfield Fat Ass",               2250.0, 1.6,  3.0, "High-output bridge model", true },
    PickupModel { "rockfield_swc",    PickupType::humbucker,     "Rockfield SWC",                   2550.0, 1.8,  1.0, "Slightly overwound bridge model" },
    PickupModel { "rockfield_swv",    PickupType::humbucker,     "Rockfield SWV",                   2850.0, 1.9, -0.5, "PAF-style neck model" },
    PickupModel { "tele_neck",        PickupType::singleCoil,    "Fender Tele neck",                  4100.0, 1.5, -3.0, "Vintage-style Telecasters" },
    PickupModel { "duncan_jb",        PickupType::humbucker,     "Seymour Duncan JB",                 2250.0, 1.2,  3.0, "Made for Jeff Beck; '80s hard rock" },
    PickupModel { "super_distortion", PickupType::humbucker,     "DiMarzio Super Distortion",         2500.0, 1.5,  3.0, "Ace Frehley, Al Di Meola" },
    PickupModel { "gibson_mini",      PickupType::humbucker,     "Gibson mini-humbucker",             3600.0, 1.9, -1.0, "Pete Townshend (Les Paul Deluxe)" },
    PickupModel { "tri_sonic",        PickupType::singleCoil,    "Burns Tri-Sonic",                   4350.0, 1.8, -2.5, "Brian May (Red Special)" },
    PickupModel { "emg_40dc",         PickupType::bass,          "EMG 40DC soapbar (active)",         4300.0, 1.2,  3.0, "Modern 5-string basses" },
    PickupModel { "p_bass_51",        PickupType::bass,          "'51 Precision Bass single coil",    3500.0, 2.1, -1.0, "Early-'50s P-Basses; Sting" },
    PickupModel { "teisco_top20",     PickupType::singleCoil,    "Teisco Top 20",                     4200.0, 1.8, -3.0, "Robert Smith (The Cure), in his Jazzmaster" },
    PickupModel { "quarter_pound",    PickupType::singleCoil,    "Seymour Duncan Quarter Pound",      2400.0, 1.7,  1.0, "High-output Strat replacement (SSL-4)" },
    PickupModel { "invader",          PickupType::humbucker,     "Seymour Duncan Invader",            2200.0, 1.2,  4.0, "Tom DeLonge (Blink-182)" },
    PickupModel { "lollar_special_s", PickupType::singleCoil,    "Lollar Special S bridge",           3200.0, 2.0, -1.5, "Overwound Strat bridge model" },
    PickupModel { "lollar_imperial_hw", PickupType::humbucker,     "Lollar High Wind Imperial",         2550.0, 1.6,  1.0, "Hotter PAF-style bridge model" },
    PickupModel { "fralin_vintage_hot", PickupType::singleCoil,    "Lindy Fralin Vintage Hot",          3750.0, 2.0, -2.5, "Slightly overwound Strat bridge model" },
    PickupModel { "fralin_hc_p90",    PickupType::singleCoil,    "Lindy Fralin hum-canceling P-90",   2850.0, 2.0,  0.0, "Noiseless P-90 replacement" },
    PickupModel { "off_kiltertron",   PickupType::humbucker,     "Alameda Off-Kiltertron",            4000.0, 1.8, -2.0, "Alameda Clam Shack, Beatnik Baron" },
    PickupModel { "lollar_blademaster", PickupType::singleCoil,  "Lollar Blademaster bridge",         2600.0, 1.9,  1.0, "High-output Jazzmaster replacement" },
    PickupModel { "lollar_regal",     PickupType::humbucker,     "Lollar Regal bridge",               2900.0, 1.8,  1.0, "Remake of the '70s Fender Wide Range" },
    PickupModel { "lollar_mini",      PickupType::humbucker,     "Lollar mini-humbucker",             3250.0, 1.9, -1.0, "Bridge model, '70s Les Paul Deluxe style" },
    PickupModel { "antiquity2_mini",  PickupType::humbucker,     "Duncan Antiquity II mini-humbucker", 3050.0, 1.8, -0.5, "Bridge model, vintage style" },
    PickupModel { "duncan_sm3",       PickupType::humbucker,     "Duncan Seymourized mini-humbucker", 2600.0, 1.6,  1.5, "Bridge model, hotter Firebird style" },
    PickupModel { "duncan_sm2",       PickupType::humbucker,     "Duncan Custom mini-humbucker",      2200.0, 1.4,  2.5, "Bridge model, high output" },
};

inline constexpr int kNumPickups = static_cast<int> (kPickups.size());

constexpr int pickupIndex (std::string_view id)
{
    for (int i = 0; i < kNumPickups; ++i)
        if (kPickups[(size_t) i].id == id)
            return i;
    return -1;
}

// The user's own pickup tells us what they are playing.
constexpr bool isBass (const PickupModel& p) { return p.type == PickupType::bass; }

inline constexpr int kDefaultSourceIndex = pickupIndex ("gibson_hb_modern");
inline constexpr int kDefaultTargetIndex = pickupIndex ("jazzmaster");
inline constexpr int kDefaultSecondIndex = pickupIndex ("lace_silver");

static_assert (kDefaultSourceIndex >= 0 && kDefaultTargetIndex >= 0 && kDefaultSecondIndex >= 0);

} // namespace pickupswap
