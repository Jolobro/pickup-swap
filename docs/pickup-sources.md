# Pickup sources

Where each value in `Source/PickupTable.h` comes from. All v1 values are approximate
starting points from the concept doc, not measurements. When a measured value
replaces one, note the source here.

| ID | Value changed | Source |
|---|---|---|
| `lace_blue` | f0 5000 → 2100, level −4 → −2 dB | f0 is the published peak (retailer spec sheets: 12.8 kΩ, 6.58 H, 2100 Hz). Level estimated: between Gold and Red, as its inductance is. |
| `lace_red` | f0 3200 → 1850 | f0 is the published peak (retailer spec sheets: 14.5 kΩ, 8.12 H, 1850 Hz). |
| `lace_red_dually` | f0 2700 → 1450 | f0 from a Reverb listing (~30.5 kΩ, 14.8 H, 1.45 kHz). Other retailers list 1850 Hz / 14.5 kΩ / 8.12 H, which are the single Red's figures. |
| `jb_jr` | new: f0 2300, Q 1.4, +3 dB | Estimate. Published bridge specs: 16.09 kΩ, 3.6 kHz peak (retailer spec sheets, unloaded); lowered for cable load. |
| `texas_special` | new: f0 3950, Q 2.1, −2 dB | f0 calculated from Fender's published middle-pickup inductance (2.62 H) with ~620 pF total load. Q and level estimated. |
| `lace_gold` | new: f0 3600, Q 1.0, −3 dB | f0 is the published peak (retailer spec sheets: 5.8 kΩ, 2.4 H, 3600 Hz). Q as for the other Lace Sensors; level estimated. |
| `lipstick` | new: f0 5200, Q 1.6, −4 dB | Estimate, no measurement found. Low output and low DC resistance (~4.9 kΩ for a Kent Armstrong replacement). |
| `lace_silver` | new: f0 3000, Q 1.0, −2.5 dB | f0 is the published peak (retailer spec sheets: 7.1 kΩ, 3.38 H, 3000 Hz). Q as for the other Lace Sensors; level estimated: between Gold and Blue, as its inductance is. |

Who used what:
- Corgan: Gish/Siamese Dream-era Strat with Lace Sensors, Blue neck, Silver middle, Red bridge
  (edroman.com Billy Corgan page).
- O'Brien: Fender's EOB Sustainer Stratocaster spec (JB Jr. bridge, Texas Special middle,
  Fernandes Sustainer neck). Before that, modified Eric Clapton Strats with Lace Sensors.
  The Sustainer neck unit is not modelled: no data found.
- DeLeo: '56/'57 Strats (MusicRadar 2010 interview, UberProAudio); no pickup model is
  stated, so they use `strat_vintage`. Danelectro with lipsticks: same 2010 interview.
