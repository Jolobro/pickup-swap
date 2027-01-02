# Pickup sources

Where each value in `Source/PickupTable.h` comes from. All v1 values are approximate
starting points from the concept doc, not measurements. When a measured value
replaces one, note the source here.

| ID | Value changed | Source |
|---|---|---|
| `lace_blue` | f0 5000 → 2100 → 2400, Q 1.0 → 1.35, level −4 → −2 dB | Measured on GuitarNutz 2 (thread 9564): 6.85 H, 12.75 kΩ; loaded with 200 kΩ and 470 pF, peak 2.03 kHz, 3.3 dB high. f0 and Q set to give that peak. The published 2100 Hz (6.58 H) implies ~870 pF of load, more than the ~620 pF used for the other pickups. Level estimated: between Gold and Red, as its inductance is. |
| `lace_red` | f0 3200 → 1850 → 2150, Q 1.0 → 1.3 | Measured on GuitarNutz 2 (thread 9564): 8.76 H, 14.9 kΩ; loaded with 200 kΩ and 470 pF, peak 1.79 kHz, 3.0 dB high. f0 and Q set to give that peak. The published 1850 Hz (8.12 H) implies ~910 pF of load. |
| `lace_red_dually` | f0 2700 → 1450 → 1650, Q 1.0 → 1.2 | f0 calculated from 14.8 H with ~620 pF total load (Reverb listing: ~30.5 kΩ, 14.8 H, 1.45 kHz, which implies ~810 pF). Q is a guess: a little below the single Red. Other retailers list 1850 Hz / 14.5 kΩ / 8.12 H, which are the single Red's figures. |
| `jb_jr` | new: f0 2300, Q 1.4, +3 dB | Estimate. Published bridge specs: 16.09 kΩ, 3.6 kHz peak (retailer spec sheets, unloaded); lowered for cable load. |
| `texas_special` | new: f0 3950, Q 2.1, −2 dB | f0 calculated from Fender's published middle-pickup inductance (2.62 H) with ~620 pF total load. Q and level estimated. |
| `lace_gold` | new: f0 3600 → 4100, Q 1.0 → 1.7, −3 dB | f0 calculated from the published 2.4 H with ~620 pF total load (the published 3600 Hz implies ~810 pF). No measurement read for the Gold: Q copied from the Silver. Level estimated. |
| `lipstick` | new: f0 5200, Q 1.6, −4 dB | Estimate, no measurement found. Low output and low DC resistance (~4.9 kΩ for a Kent Armstrong replacement). |
| `lace_silver` | new: f0 3000 → 3350, Q 1.0 → 1.7, −2.5 dB | Measured on GuitarNutz 2 (thread 9564): 3.63 H, 7.4 kΩ; loaded with 200 kΩ and 470 pF, peak 3.03 kHz, 5.0 dB high. f0 and Q set to give that peak. Level estimated: between Gold and Blue, as its inductance is. |
| `gold_foil` | new: f0 3250, Q 1.8, −2 dB | f0 calculated from ~3.9 H with ~620 pF total load. 3.9 H is the middle of one TDPRI forum post on DeArmond gold foils (4.5 H bridge, 3.2 H neck). Q and level estimated. Teisco gold foils are a different pickup: no inductance found. |
| `charlie_christian` | new: f0 3100, Q 1.0, −1 dB | A modern Lollar, not a 1930s original. Measured by a GuitarNutz 2 user (thread 9562): 4.26-4.41 H; loaded with 200 kΩ and 470 pF, peak 2.45-2.66 kHz, only 0.6-1.6 dB high. f0 calculated from the inductance with ~620 pF; Q set for a similar low peak. Level estimated. |
| `rick_horseshoe` | new: f0 3500, Q 1.8, −1 dB | Estimate, no inductance or peak found. DC resistance varies widely: ~1.7-2 kΩ for some 1930s units, 6.7 kΩ for Lollar's. |
| `alumitone` | new: f0 2350, Q 1.0, −1 dB | f0 is the published peak (retailer listings: 3.4 kΩ, 2343 Hz; load not stated). Published inductance is unreliable (1.4 to 16.7 H). Q is a guess: it was copied from the Lace Sensors' old value (1.0), since raised; level estimated. |
| `emg_81` | new: f0 1630, Q 1.2, +4 dB | f0 is EMG's published peak (1.63 kHz). Q and level estimated. Its preamp hides the cable from the coils, so the plugin's cable setting is not realistic for it. |
| `firebird` | new: f0 4500, Q 2.0, −2 dB | From a Q Pickups replica of the vintage design, measured on GuitarNutz 2 (thread 9978): 1.99 H; loaded with 200 kΩ and 470 pF, peak 4.36 kHz, 6.3 dB high. f0 adjusted to ~620 pF. Level estimated. |
| `dynasonic` | new: f0 3000, Q 2.4, 0 dB | f0 calculated from ~4.5 H with ~620 pF total load. Seller figures: 3.9 H neck and 5 H bridge (current DeArmond), 3.38 H and 4.56 H (TV Jones T-Armond). Q and level estimated. |
| `p_bass` | new: f0 2600, Q 1.8, 0 dB | f0 calculated from Fender's published inductance (Original Precision Bass, 5.9 H) with ~620 pF total load. Q and level estimated. |
| `jazz_bass` | new: f0 3550, Q 2.0, −2 dB | f0 calculated from Fender's published inductance (Pure Vintage '62: 3.2 H neck, 3.35 H bridge) with ~620 pF. Q and level estimated. |
| `stingray` | new: f0 3800, Q 1.4, +2 dB | Rough. Forum figures: ~0.7 H with the coils in parallel, into a preamp with a 2.2 nF input capacitor. Q and level estimated. The preamp's EQ is not modelled, and the cable setting is not realistic for it. |
| `mudbucker` | new: f0 900, Q 1.2, +4 dB | Estimate, no measurement found. Set very low because of its reputation and very large coils. |
| `rick_bass` | new: f0 3300, Q 2.2, −1 dB | Estimate, no measurement found. |
| `hofner_bass` | new: f0 2800, Q 1.3, −3 dB | Estimate, no measurement found. |
| `thunderbird` | new: f0 2400, Q 1.6, +2 dB | Estimate, no measurement found. |
| `rick_higain` | new: f0 3500, Q 2.5, −1 dB | f0 calculated from ~3.35 H with ~620 pF total load. 3.35 H is the middle of one Rick Resource forum figure (3.2-3.5 H; the same post gives 1.7-2.4 H for toasters). DC resistance varies widely: ~5 kΩ for a 1974 unit, 11-12 kΩ for later ones. Q and level estimated: a little less sharp and hotter than the toaster. |
| `mustang` | new: f0 3950, Q 2.2, −3 dB | f0 calculated from ~2.6 H with ~620 pF total load. 2.6 H is the middle of Northern Pickups' vintage-spec replica set (2.5 H neck, 2.7 H bridge; 6.5 and 6.8 kΩ), not an original. Q and level estimated: as for the vintage Strat. Modern Squier (Duncan Designed) ones are darker: 2.75 H neck, 3.59 H bridge, both peaking at ~2.9 kHz loaded with 200 kΩ and 470 pF (GuitarNutz 2, thread 8217). |
| `mustang_bass` | new: f0 3950, Q 1.9, −2 dB | f0 calculated from 2.6 H with ~620 pF total load. 2.6 H is Northern Pickups' vintage-spec replica (7.35 kΩ), not an original; the page does not say whether that is one half or both, and we assume both. If it is one half, f0 would be ~2800. Their modern version is 4.3 H, and other replicas are hotter (Lollar 8.1-9.3 kΩ, Seymour Duncan 9.5 kΩ), so they would be darker. Q and level estimated. |
| `rockfield_mafia` | new: f0 2450, Q 1.8, +2.5 dB | Estimate, no inductance or peak found. An Audiofanzine reviewer gives 10.9 kΩ bridge, 10.3 kΩ neck, ceramic magnets, and describes thick lows, strong mids and good top-end clarity. Set for the bridge: darker and hotter than the Gibson modern humbucker. |
| `rockfield_fat_ass` | new: f0 2250, Q 1.6, +3 dB | Retired 2026-12-24 at the user's request: not in the menus, kept for old sessions. Estimate, no inductance or peak found. Musician's Friend listing: 12.43 kΩ bridge, 11.19 kΩ neck, Alnico V. Set for the bridge: the darkest and hottest of the four, as its resistance is the highest. |
| `rockfield_swc` | new: f0 2550, Q 1.8, +1 dB | Estimate, no inductance or peak found. Musician's Friend listing: 9.15 kΩ bridge, slightly overwound, vintage-style. Set a little darker and hotter than the Gibson modern humbucker. |
| `rockfield_swv` | new: f0 2850, Q 1.9, −0.5 dB | Estimate, no inductance or peak found. Pro Music Australia listing: 7.43 kΩ neck, Alnico II, PAF-style. Set close to `paf`. No bridge figures found. |
| `tele_neck` | new: f0 4100, Q 1.5, −3 dB | f0 calculated from Fender's published neck inductance (2.4 H for the Pure Vintage '52, 2.45 H for the Original Vintage) with ~620 pF total load. Q estimated: low, because the metal cover damps the peak. Level estimated. |
| `duncan_jb` | new: f0 2250, Q 1.2, +3 dB | Measured on GuitarNutz 2 (thread 8032): 8.06 H, 16.8 kΩ; loaded with 200 kΩ and 470 pF, peak 1.96 kHz, only 1.6 dB high. f0 calculated from the inductance with ~620 pF; Q set for a similarly low peak. Retailers' 5.5 kHz is unloaded. Level estimated. |
| `super_distortion` | new: f0 2500, Q 1.5, +3 dB | f0 calculated from 6.57 H with ~620 pF total load. Measured on GuitarNutz 2 (thread 7737): 6.57 H, 14.6 kΩ; loaded peak 2.38 kHz with 200 kΩ and 470 pF. Other units measure 6.3-6.7 H, older ones 7.3-7.4 H (darker). Q and level estimated; the same thread guesses at least 40% more output than a PAF. |
| `gibson_mini` | new: f0 3600, Q 1.9, −1 dB | Estimate, no inductance or peak found. Guitar World says its inductance is lower than a full-size humbucker's and higher than a Firebird's, so f0 is set between `paf` and `firebird`. Gibson lists 6.2 kΩ, Alnico 2. Q and level estimated. |
| `tri_sonic` | new: f0 4350, Q 1.8, −2.5 dB | f0 calculated from ~2.15 H with ~620 pF total load. 2.15 H is the middle of a replica builder's target for the Red Special's pickups (2.0-2.3 H, 7.0-7.4 kΩ; theFretBoard), not a measured original. Premier Guitar gives ~1.9 H for the Mini Tri-Sonic. Q and level estimated. This is one pickup alone: the Red Special wires its pickups in series, which is darker and louder and is not modelled. |
| `emg_40dc` | new: f0 4300, Q 1.2, +3 dB | f0 is a retailer's listed resonant frequency (Guitar Center: 4.3 kHz; Music Store lists 4.55); EMG's own page could not be read. Q and level estimated. Its preamp hides the cable from the coils, so the plugin's cable setting is not realistic for it. |
| `p_bass_51` | new: f0 3500, Q 2.1, −1 dB | f0 calculated from 3.3 H with ~620 pF total load. 3.3 H and 7.7 kΩ are from a Reverb listing for a Fender '51 P-Bass pickup, not an original; a TalkBass post gives roughly 2.5-3 H for a '56 original, which would be brighter. Q and level estimated. |
| `teisco_top20` | new: f0 4200, Q 1.8, −3 dB | Estimate, no inductance or peak found. One Reverb seller measured ~5.28 kΩ on a pickup from a Teisco-made guitar, sold as the same type Smith used; f0, Q and level are guessed from that low resistance. Drawn from that listing's photos. |
| `quarter_pound` | new: f0 2400, Q 1.7, +1 dB | SSL-4, full (untapped) winding. f0 calculated from ~7.0 H with ~620 pF total load. Three units measured on GuitarNutz 2 (thread 7739): 7.11, 6.74 and 7.24 H. Q and level estimated. The brighter tapped setting (~2 H, loaded peak 3.4 kHz) is not modelled. |
| `invader` | new: f0 2200, Q 1.2, +4 dB | Bridge model. f0 calculated from 8.51 H with ~620 pF total load (measured by Darth Phineas: 8.507 H, 16.1 kΩ). Duncan's 5 kHz is unloaded. Q assumed equal to `duncan_jb`; level estimated. In this model it is almost the same as the JB, only louder. |
| `lollar_special_s` | new: f0 3200, Q 2.0, −1.5 dB | Bridge model. f0 calculated from 4.035 H with ~620 pF total load (measured on GuitarNutz 2, thread 7740: 4.035 H, 7.98 kΩ). Q and level estimated. |
| `lollar_imperial_hw` | new: f0 2550, Q 1.6, +1 dB | Bridge model. f0 calculated from 6.26 H with ~620 pF total load (measured by Tone Journey: 6.26 H, 10.1 kΩ). Q and level estimated. Very close to `rockfield_swc`. |
| `fralin_vintage_hot` | new: f0 3750, Q 2.0, −2.5 dB | Bridge model. Measured on GuitarNutz 2 (thread 7814): 2.917 H, 6.81 kΩ; loaded with 200 kΩ and 470 pF, peak 3.64 kHz, 6.1 dB high. f0 calculated from the inductance with ~620 pF; Q set for that peak height. Level estimated. |
| `fralin_hc_p90` | new: f0 2850, Q 2.0, 0 dB | Alnico version. f0 calculated from 5.09 H with ~620 pF total load (GuitarNutz 2, thread 8482, 100 Hz). Q and level estimated: a little smoother than `p90`. |
| `off_kiltertron` | new: f0 4000, Q 1.8, −2 dB | A guess, no electrical data found: Alameda's site gives none. f0, Q and level are set near `filtertron`, only because of the cover and the bright-leaning design. It is a six-voice pickup (rod-magnet coil plus bar-magnet coil); this is one generic entry, not any particular voice. Drawn from the product photo. Ask Alameda for the inductance, or tune by ear. |
| `lollar_blademaster` | new: f0 2600, Q 1.9, +1 dB | Bridge model. Estimate, no inductance or peak found. Lollar's page gives 10.0 kΩ (neck 7.4 kΩ), 250 kΩ pots, and says it is louder, warmer and fatter than a standard Jazzmaster pickup, so f0 and Q are set below `jazzmaster` and the level above it. Drawn from Lollar's product photo. |
| `lollar_regal` | new: f0 2900, Q 1.8, +1 dB | Bridge model. Estimate, no Regal inductance found. f0 calculated from 4.85 H with ~620 pF total load: that is the original Fender Wide Range's figure (MusicRadar), used because Lollar's remake has nearly the same resistance (10.7 kΩ; original ~10.6 kΩ). Q and level copied from `wide_range`. `wide_range` itself is still at 3500 Hz, a v1 starting value that this figure does not support; kept on purpose (user's decision, 2026-12-24). The brighter Low Wind neck (8.9 kΩ) is not modelled. Drawn from Lollar's product photo. |
| `lollar_mini` | new: f0 3250, Q 1.9, −1 dB | Bridge model. f0 calculated from 3.83 H with ~620 pF total load (Lollar spec chart PDF, copy on Music Electronics Forum: 7.2 kΩ, 3.83 H, Alnico 5; the neck is 6.6 kΩ, 3.36 H). Lollar's page gives the same resistances and says it has less output and less low end than their Imperial. Q and level copied from `gibson_mini`. Drawn from Lollar's product photo. |
| `antiquity2_mini` | new: f0 3050, Q 1.8, −0.5 dB | Adjustable model, bridge. f0 calculated from 4.37 H with ~620 pF total load (Guitar Center listing: 8.1 kΩ, 4.37 H; neck 6.7 kΩ, 3.22 H). The listed Q of 2.01 has no test conditions, so it is not used. Q and level estimated: a little darker and hotter than `lollar_mini`. Drawing not checked against a photo. |
| `duncan_sm3` | new: f0 2600, Q 1.6, +1.5 dB | SM-3 bridge. Rough estimate, no inductance found. Listed (Reverb): 11.6 kΩ, Alnico 5, unloaded peak 4.8 kHz, against 7.57 kΩ and 6 kHz for the vintage-style SM-1 bridge. If the SM-1 is ~3.8 H like Lollar's and both coils have the same capacitance, that makes the SM-3 ~6.0 H; f0 calculated from that with ~620 pF. Q and level estimated. Drawn from Duncan's product photo. |
| `duncan_sm2` | new: f0 2200, Q 1.4, +2.5 dB | SM-2 bridge. Rough estimate, no inductance found. Duncan's page: 16.7 kΩ, ceramic. Unloaded peak 4 kHz (Reverb), which by the same reasoning as `duncan_sm3` gives ~8.6 H. That is near the measured `duncan_jb` (8.06 H, 16.8 kΩ), but Duncan describes "top-end zing", so it may be too dark: tune by ear. Q and level estimated. Drawn from Duncan's product photo. |

The four Rockfield values are ranked by DC resistance, which is only a rough guide (it depends on
wire gauge too). Their drawings are a generic black open-coil humbucker, not checked against photos.

TBX tone knob (`Source/ToneControl.h`):
- Parts: 250k audio + 1M stacked pot, 82 kΩ, 0.022 µF (Fender's TBX kit; Premier Guitar, Mod Garage, Sep and Oct 2010).
- Circuit: put together from descriptions, then checked against the wiring picture in Premier Guitar's part 1, which
  shows the same connections (signal to the 1M wiper; its end lug to the 82k and the 250k wiper; 250k to the capacitor).
  So a stock TBX at 5 is duller than an ordinary tone pot at 10. With the 82k changed to 220k (a common mod, not
  modelled) the two would be about equal. GuitarNutz 2 thread 7187 (JohnH): the 1M section is
  under 1 kΩ from 0 to 5, then rises linearly to ~1M; the 250k section is ~25 kΩ at 2.5 and open at 5; the 82k sits past
  the 1M section, across the capacitor. Thread 8890 (Phostenix): 82 kΩ load at the click, 1M + 82k at 10.
  Phostenix calls the 1M section closer to an audio taper, so settings between 5 and 10 are less certain than the ends.
- Estimates: 2 kΩ of winding per henry (the measured pickups above have 1.7-2.1), and that the table's 200 kΩ load
  stands for 500k volume, 500k tone and a 1M amp. Not checked against a real TBX or by ear.

Who used what:
- Corgan: Gish/Siamese Dream-era Strat with Lace Sensors, Blue neck, Silver middle, Red bridge
  (edroman.com Billy Corgan page).
- O'Brien: Fender's EOB Sustainer Stratocaster spec (JB Jr. bridge, Texas Special middle,
  Fernandes Sustainer neck). Before that, modified Eric Clapton Strats with Lace Sensors.
  The Sustainer neck unit is not modelled: no data found.
- Robert Smith: had the pickup from his Woolworths Top 20 (made by Teisco) fitted to his Jazzmaster as a
  third pickup, and says he played all of Three Imaginary Boys through it (Guitar Player interview).
- DeLeo: '56/'57 Strats (MusicRadar 2010 interview, UberProAudio); no pickup model is
  stated, so they use `strat_vintage`. Danelectro with lipsticks: same 2010 interview.
