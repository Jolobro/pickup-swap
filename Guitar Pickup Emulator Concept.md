# Pickup Swap — guitar pickup emulator plugin

## What this plugin does
Makes one guitar pickup sound roughly like another. Example: a Les Paul with stock
humbuckers → a Fender Jazzmaster single coil.

**Goal: about 90% of the way there, built on EQ.** We are not trying to model pickups
physically. If it sounds convincing on a real guitar, it's done. Keep the DSP simple
and spend the effort on good pickup values and tuning by ear.

## Project setup
- Framework: JUCE 8.0.15 (in `libs/JUCE`), CMake, Xcode generator
- Formats: AU (for Logic Pro) + Standalone on the Mac, VST3 + Standalone on Windows
- Generate project: `cmake -B build -G Xcode` (then open `build/PickupSwap.xcodeproj` if you like)
- Build command: `cmake --build build --config Release`; the AU is copied to
  `~/Library/Audio/Plug-Ins/Components/Pickup Swap.component`
- Tests: `ctest --test-dir build -C Release -j 6 --output-on-failure`
- Validate the AU: `auval -v aufx Pswp Pksw`
- **Windows** (needs Visual Studio with C++, and CMake): `cmake -B build`, then the same build
  and test commands. Copy `build/PickupSwap_artefacts/Release/VST3/Pickup Swap.vst3` to
  `C:\Program Files\Common Files\VST3`. Without a PC: `.github/workflows/windows.yml` builds, tests
  and validates it on GitHub; the plugin is under the run's Artifacts, next to pictures of the GUI
- The window shrinks to fit when a Windows screen is too low for it
- Test DAW / host: Logic Pro (plus the Standalone app for quick checks)
- Code map: pickup table `Source/PickupTable.h`,
  filter `Source/SwapFilter.h`, position shift `Source/PositionShift.h`, body `Source/BodyEffect.h`, TBX knob `Source/ToneControl.h`, smoothing/mixing `Source/PickupSwapEngine.h`,
  tests `tests/DspTests.cpp`, pickup drawings `Source/PickupArt.h/.cpp`
- Check the GUI without a DAW: build target `GuiSnapshot`, then run it with an output
  folder; it renders the window and every pickup drawing to PNG. Add `Verdana` to see the text as on Windows
- The user's guitar (default source): Gibson Les Paul, stock humbuckers
  <!-- add model/year if known, e.g. Burstbucker, 490R/498T, '57 Classic -->

## Core DSP idea
A passive pickup plus its pots and cable behaves, to a first approximation, like a
**2nd-order resonant low-pass filter**: flat lows, a resonant peak somewhere between
2 and 6 kHz, then a 12 dB/oct roll-off. The peak frequency (f0) and its sharpness (Q)
explain most of the audible difference between pickups.

Each pickup model is therefore just three numbers:
- `f0` — loaded resonant frequency (Hz)
- `Q` — peak sharpness
- `levelDb` — output relative to a PAF-style humbucker (0 dB)

### The swap filter is a single biquad
Pickup response:  H(s) = w0² / (s² + (w0/Q)·s + w0²)

To turn the source into the target, divide the source response out and apply the target:

    C(s) = H_target(s) / H_source(s)
         = (wt²/ws²) · (s² + (ws/Qs)·s + ws²) / (s² + (wt/Qt)·s + wt²)

That's **one biquad**: its zeros cancel the source peak and its poles add the target
peak. The source's poles are always stable, so the zeros are minimum-phase and the
filter is stable and well-behaved. It's flat at DC and ends up at a fixed shelf
(wt²/ws²) at high frequencies, so it never boosts without limit.

Then apply the gain `10^((levelTarget − levelSource)/20)`, scaled by an Output Level Match amount.

### Digital implementation
- Pre-warp both corner frequencies: `w' = 2·fs·tan(w/(2·fs))`, then use the
  bilinear transform with `K = 2·fs`.
- Pre-warp both Qs as well (convert Q to a bandwidth in octaves, widen it by
  `w0/sin(w0)`, convert back; the RBJ cookbook's bandwidth form). Without this, broad
  high peaks (f0 5 kHz, Q 1.0) missed the analog curve by 0.76 dB at 44.1 kHz;
  with it the worst case is 0.34 dB.
- For an analog section `s² + a1·s + a0`: `c0 = K² + a1·K + a0`,
  `c1 = 2·(a0 − K²)`, `c2 = K² − a1·K + a0`. Do this for the numerator (b) and the
  denominator (a), then normalize everything by `a.c0`.
- Use Transposed Direct Form II in double precision. Smooth parameter changes by
  interpolating f0/Q/level per block and recomputing coefficients. Don't interpolate
  the coefficients themselves.
- No oversampling needed: every f0 is under 6 kHz.
- Zero latency. Process mono and stereo the same way.

### Position shift (v2, off by default)
Makes the pickup sound as if it sat elsewhere on the string. A pickup at fraction `p`
of the scale length hears each wave again `p / f_open` seconds later, after it reflects
off the bridge: a comb filter whose timing depends on the string, not the fret. The
plugin can't tell the strings apart, so it averages the six echoes (standard tuning):

    M_p = mean over strings of z^-(p / f_open)
    C   = (1 − 0.8·M_target) / (1 − 0.8·M_source)

- **Zero latency is the top priority, ahead of accuracy.** The direct signal is never
  delayed; only the echoes are. Don't add anything here that needs lookahead.
- Within 0.8 dB RMS of the true six-string average. A single comb was tried and was
  worse than no shift for middle → neck. Separating the strings is out of scope.
- A makeup gain keeps loudness about the same. The shift runs before the swap biquad,
  and Amount blends both.
- Off is bit-identical to v1, and v1 sessions load with it off.
- **Bass:** when the source is a bass pickup, the user is playing a bass, so the average
  runs over the four bass strings (E A D G) instead. There is no switch for it.

### Second pickup (v3, off by default)
Makes the target two pickups switched on together, wired in parallel (e.g. Red Lace at
the bridge + Silver in the middle). No new filter: the pair is turned into the one
pickup that comes closest, then goes through the swap biquad and position shift.

    f0       = √(f1² + f2²)                         (the inductances combine)
    position = average, weighted by f0² · level     (lower inductance counts more)
    level    = average, weighted by f0²
    Q        = √(Q1 · Q2)                           (a guess; tune by ear)

- The position only applies while Position shift is on.
- **No quack.** The notches of a real blend differ per string, and averaging over the
  strings removes them. A dedicated blend filter was tried in `tools/BlendTest.cpp`
  and wasn't worth it.

### Body (v4, off by default)
Makes a guitar with one kind of body fade and resonate more like one with another:
solid, semi-hollow, hollow or aluminum. A magnetic pickup mostly hears the body in *how the string dies away*, so EQ alone can't
do it. It runs first: string → body → position shift → swap biquad.

- **Fade:** extra dB per second since the last pluck, below and above 1 kHz, up to a
  limit. Hollow fades faster; aluminum rings longer, mostly in the highs.
- **Resonances:** three gentle low-mid peaks, stronger for a moment after each pluck.
- **From body to body.** Every body is described compared with a solid one. The effect
  takes off the resonances of "Your body" (an exact inverse, also without latency),
  applies the *difference* in fade, and adds the resonances of the new body.
- **Adding sustain is limited to 10 dB** (at 100% strength), because it brings up hiss and
  hum too. From hollow to solid that lasts about the first second of a note.
- **One fade for all strings.** A new pluck brings the level back only by its share of
  the sound: `g² = share + (1 − share)·g²`. Against damping each note on its own, that is
  within 0.5 dB for chords and single notes and 2 dB for a ringing arpeggio.
- **Plucks** are found above 4 kHz, where a new note is bright and ringing strings
  aren't. Zero latency: no lookahead.
- **The same body twice = no change**, bit-identical to v3.
- **The numbers in `kBodies` are guesses, not measurements, and have not been ear-tested.**
  Tune them with `tools/BodyTest.cpp`, which runs a recording through every body.

### TBX tone knob (v5, off by default)
Fender's stacked tone pot with a click in the middle, for the guitar being played ("Your
instrument") and the one it should sound like, each with its own switch and knob.

    signal --[ 1M section ]--+--[ 82k ]-------------------- ground
                             +--[ 250k section ]--[ 22 nF ]-- ground   (open from 5 up)

- **0 to 5** is an ordinary tone control. At the click (5) the 82k still loads the pickup: duller
  and quieter than an ordinary tone pot at 10. **5 to 10** fades that load out.
- **At 10** the load is ~1.08M, so the peak is sharper than with an ordinary tone pot: about
  +2 dB at 1.6 kHz on the Red-Red Dually. It boosts nothing, it only loads less.
- The table's f0 and Q are turned back into a circuit (~620 pF, 2 kΩ of wire per henry, and an
  ordinary 500k tone pot in a 200k load). That pot is swapped for the TBX, which gives a new
  f0, Q and level. Below the click the capacitor adds one shelf after the swap biquad.
- **Your own knob only goes from 5 to 10.** Below the click the treble is gone; bringing it back
  would take 30 dB or more and mostly bring up hiss.
- The same TBX on both sides cancels out. Off is the same as v4.
- **Assumes a 500k volume pot.** With 250k the real peak is lower, with or without a TBX.
- With a second pickup, the target's TBX works on the pair together.

### Parameters
| Param | Range | Notes |
|---|---|---|
| Source pickup | list | Default: Gibson modern humbucker |
| Target pickup | list | |
| Amount | 0–100% | Dry/wet blend |
| Resonance trim | ±1 octave | Moves the target f0 for tuning by ear |
| Q trim | ×0.5 – ×2 | Multiplies the target Q |
| Cable | 300–1500 pF | Shifts the target f0 by √(500/C) (reference 500 pF) |
| Level match | 0–100% | How much of the level difference to apply |
| Output | ±12 dB | |
| Position shift | on/off | Default off (= v1) |
| Current position | 4–28% | Where the user's pickup is, % of scale length from the bridge. Default bridge |
| New position | 4–28% | Where it should sound like it is. Default neck |
| Second pickup on | on/off | Default off (= v2) |
| Second pickup | list | Default Lace Sensor Silver |
| Second pickup position | 4–28% | Default middle |
| Your body | Solid, Semi-hollow, Hollow, Aluminum | The guitar being played. Default Solid |
| Body | same list | What it should sound like. Default Solid (= v3) |
| Body strength | 0–150% | Scales the difference between the two |
| Your TBX on | on/off | Default off (= v4) |
| Your TBX knob | 5–10 | Default 5 (the click) |
| Target TBX on | on/off | Default off (= v4) |
| Target TBX knob | 0–10 | Default 5 (the click) |

Position buttons (typical values, not measured): bridge 7%, middle 15%, neck 25%.
On a bass, a Precision pickup sits near the middle spot.

## Pickup table (starting values — tune by ear)
These are **approximate loaded values** (typical pots, ~500 pF cable), meant as
starting points, not measurements. When a better measurement turns up, replace the
number and note the source in `docs/pickup-sources.md`.

| ID | Pickup | f0 (Hz) | Q | Level dB | Used by |
|---|---|---|---|---|---|
| `gibson_hb_modern` | Gibson modern humbucker (Les Paul stock) | 2600 | 1.8 | 0 | **Default source** |
| `paf` | Gibson PAF / '57-style humbucker | 2800 | 1.9 | 0 | Harrison's "Lucy" Les Paul |
| `lp70s_hb` | '70s Les Paul humbucker (≈ SD Jazz) | 3000 | 1.9 | 0 | Dean DeLeo (STP) |
| `p90` | Gibson P-90 | 3000 | 2.4 | +1 | Epiphone Casino (Beatles); Les Paul Special/TV (DeLeo) |
| `strat_vintage` | Fender Strat vintage single coil | 4200 | 2.2 | −3 | Harrison/Lennon/DeLeo Strats; Gish-era Corgan |
| `tele_bridge` | Fender Tele bridge single coil | 3800 | 2.5 | −2 | DeLeo ("Vasoline" Tele), Iha |
| `jazzmaster` | Fender Jazzmaster | 3100 | 2.6 | −1 | Kevin Shields (MBV) |
| `jaguar` | Fender Jaguar | 4800 | 2.4 | −4 | Corgan (Siamese Dream "sad guitar"), Shields |
| `rick_toaster` | Rickenbacker "toaster" | 4500 | 2.8 | −3 | Lennon 325, Harrison 360/12 |
| `filtertron` | Gretsch Filter'Tron | 4800 | 2.0 | −3 | Harrison (Gretsch Duo Jet / Country Gent) |
| `lace_blue` | Lace Sensor Blue (single) | 2400 | 1.35 | −2 | Greenwood Tele Plus neck; Corgan Strat neck |
| `lace_red` | Lace Sensor Red (single) | 2150 | 1.3 | −1 | Corgan Strat bridge |
| `lace_red_dually` | Lace Sensor Red-Red Dually (humbucker) | 1650 | 1.2 | +2 | **Greenwood Tele Plus bridge** |
| `wide_range` | Fender Wide Range humbucker | 3500 | 1.8 | +1 | Thom Yorke (Tele Deluxe) |
| `dimarzio_corgan` | DiMarzio Billy Corgan single-size humbucker | 3000 | 1.6 | +3 | Corgan signature Strat (2008) |
| `jb_jr` | Seymour Duncan JB Jr. (single-size humbucker) | 2300 | 1.4 | +3 | O'Brien EOB Strat bridge |
| `texas_special` | Fender Texas Special Strat | 3950 | 2.1 | −2 | O'Brien EOB Strat middle |
| `lace_gold` | Lace Sensor Gold (single) | 4100 | 1.7 | −3 | O'Brien's Clapton Strats |
| `lipstick` | Danelectro lipstick | 5200 | 1.6 | −4 | DeLeo's Danelectro (STP, 2010) |
| `lace_silver` | Lace Sensor Silver (single) | 3350 | 1.7 | −2.5 | Corgan Strat middle |
| `gold_foil` | DeArmond gold foil | 3250 | 1.8 | −2 | '60s Harmony and Silvertone guitars |
| `charlie_christian` | Charlie Christian bar pickup | 3100 | 1.0 | −1 | Charlie Christian (Gibson ES-150) |
| `rick_horseshoe` | Rickenbacker horseshoe | 3500 | 1.8 | −1 | "Frying Pan" and '30s lap steels |
| `alumitone` | Lace Alumitone humbucker | 2350 | 1.0 | −1 | Modern aluminum-frame design |
| `emg_81` | EMG 81 (active) | 1630 | 1.2 | +4 | Metallica, Zakk Wylde |
| `firebird` | Gibson Firebird humbucker | 4500 | 2.0 | −2 | Johnny Winter |
| `dynasonic` | DeArmond DynaSonic | 3000 | 2.4 | 0 | Duane Eddy, Cliff Gallup (Gretsch) |
| `p_bass` | Fender Precision Bass split-coil | 2600 | 1.8 | 0 | James Jamerson, Steve Harris |
| `jazz_bass` | Fender Jazz Bass | 3550 | 2.0 | −2 | Jaco Pastorius, Geddy Lee |
| `stingray` | Music Man StingRay (active) | 3800 | 1.4 | +2 | Flea, Bernard Edwards |
| `mudbucker` | Gibson EB-0 "mudbucker" | 900 | 1.2 | +4 | Jack Bruce (EB-3) |
| `rick_bass` | Rickenbacker 4001 bass | 3300 | 2.2 | −1 | Chris Squire, Paul McCartney |
| `hofner_bass` | Hofner 500/1 violin bass | 2800 | 1.3 | −3 | Paul McCartney |
| `thunderbird` | Gibson Thunderbird bass | 2400 | 1.6 | +2 | John Entwistle, Nikki Sixx |
| `rick_higain` | Rickenbacker Hi-Gain | 3500 | 2.5 | −1 | Peter Buck 360, Paul Weller 330 |
| `mustang` | Fender Mustang vintage single coil | 3950 | 2.2 | −3 | Kurt Cobain; '60s Mustang and Duo-Sonic |
| `mustang_bass` | Fender Mustang Bass split-coil | 3950 | 1.9 | −2 | Tina Weymouth (Talking Heads) |
| `rockfield_mafia` | Rockfield Mafia humbucker | 2450 | 1.8 | +2.5 | B.C. Rich guitars; Zoltan Bathory |
| `rockfield_fat_ass` | Rockfield Fat Ass humbucker | 2250 | 1.6 | +3 | **Retired**: not in the menus, kept for old sessions |
| `rockfield_swc` | Rockfield SWC humbucker | 2550 | 1.8 | +1 | Slightly overwound bridge model |
| `rockfield_swv` | Rockfield SWV humbucker | 2850 | 1.9 | −0.5 | PAF-style neck model |
| `tele_neck` | Fender Tele neck | 4100 | 1.5 | −3 | Vintage-style Telecasters |
| `duncan_jb` | Seymour Duncan JB | 2250 | 1.2 | +3 | Made for Jeff Beck; '80s hard rock |
| `super_distortion` | DiMarzio Super Distortion | 2500 | 1.5 | +3 | Ace Frehley, Al Di Meola |
| `gibson_mini` | Gibson mini-humbucker | 3600 | 1.9 | −1 | Pete Townshend (Les Paul Deluxe) |
| `tri_sonic` | Burns Tri-Sonic | 4350 | 1.8 | −2.5 | Brian May (Red Special) |
| `emg_40dc` | EMG 40DC soapbar (active) | 4300 | 1.2 | +3 | Modern 5-string basses |
| `p_bass_51` | '51 Precision Bass single coil | 3500 | 2.1 | −1 | Early-'50s P-Basses; Sting |
| `teisco_top20` | Teisco Top 20 | 4200 | 1.8 | −3 | Robert Smith (The Cure), in his Jazzmaster |
| `quarter_pound` | Seymour Duncan Quarter Pound | 2400 | 1.7 | +1 | High-output Strat replacement (SSL-4) |
| `invader` | Seymour Duncan Invader | 2200 | 1.2 | +4 | Tom DeLonge (Blink-182) |
| `lollar_special_s` | Lollar Special S bridge | 3200 | 2.0 | −1.5 | Overwound Strat bridge model |
| `lollar_imperial_hw` | Lollar High Wind Imperial | 2550 | 1.6 | +1 | Hotter PAF-style bridge model |
| `fralin_vintage_hot` | Lindy Fralin Vintage Hot | 3750 | 2.0 | −2.5 | Slightly overwound Strat bridge model |
| `fralin_hc_p90` | Lindy Fralin hum-canceling P-90 | 2850 | 2.0 | 0 | Noiseless P-90 replacement |
| `off_kiltertron` | Alameda Off-Kiltertron | 4000 | 1.8 | −2 | Alameda Clam Shack, Beatnik Baron |
| `lollar_blademaster` | Lollar Blademaster bridge | 2600 | 1.9 | +1 | High-output Jazzmaster replacement |
| `lollar_regal` | Lollar Regal bridge | 2900 | 1.8 | +1 | Remake of the '70s Fender Wide Range |
| `lollar_mini` | Lollar mini-humbucker | 3250 | 1.9 | −1 | Bridge model, '70s Les Paul Deluxe style |
| `antiquity2_mini` | Seymour Duncan Antiquity II mini-humbucker | 3050 | 1.8 | −0.5 | Bridge model, vintage style |
| `duncan_sm3` | Seymour Duncan Seymourized mini-humbucker (SM-3) | 2600 | 1.6 | +1.5 | Bridge model, hotter Firebird style |
| `duncan_sm2` | Seymour Duncan Custom mini-humbucker (SM-2) | 2200 | 1.4 | +2.5 | Bridge model, high output |

Notes on the table:
- **Removing a pickup** means marking it `retired`, never deleting its row: sessions save the
  row number. It leaves the menus, but an old session that uses it still loads and sounds the same.
- **Lace Sensors** differ a lot by colour. Red, Blue and the Dually are dark, like hot
  humbuckers; Gold and Silver are much closer to ordinary Fender single coils. Their Q was
  once set to 1.0, but measured ones have sharper peaks than that.
- **Jazzmaster ≠ P-90.** Both are wide "soapbar"-looking pickups, but the Jazzmaster
  is a flat, wide single coil: smoother and less mid-heavy than a P-90, warmer than a
  Strat. Its 1 MΩ pots keep the peak fairly sharp.
- Rickenbacker and Jazzmaster circuits often use 1 MΩ pots, which is why their Q is
  higher.

## Presets
The plugin has no built-in presets. The user makes their own with the host's preset
menu (in Logic, the menu in the plugin window's header).

## Known limitations (accepted)
- **Position shift is an average over the strings.** It gets the overall tone of a
  position, not the exact notches of each string, and it assumes standard tuning
  (on a bass, four strings). Two
  pickups together get the right overall tone, but not the hollow notches ("quack").
- **Bass pickups on a guitar** give a guitar with that pickup's tone curve, not a bass sound.
- **Humbucker vs single coil.** A humbucker's two coils sense two points on the
  string, which adds a mild upper-mid dip. Not modelled in v1; if needed, try a gentle
  peaking cut around 1.5–3 kHz on the single-coil targets.
- **Body is one fade for the whole guitar.** A new note over a ringing chord lifts the
  chord a little too. Going to a body that rings longer (hollow to solid, or anything to
  aluminum) also raises hiss and hum as notes fade. Feedback from a loud amp is neither
  added nor removed.
- **TBX on active pickups** (EMG, StingRay) isn't realistic: their preamp hides the knob from the coils.
- Not modelled: magnetic string pull, hum and noise, dynamics or
  compression, and treble loss from the volume knob.

## Testing
- **Identity test:** source == target must be flat within ±0.01 dB from 20 Hz to 20 kHz.
- **Response test:** the digital magnitude must match the analog formula within
  ±0.5 dB below 10 kHz at 44.1, 48 and 96 kHz.
- **Stability:** sweep every source/target pair plus all trim extremes. There must be
  no NaN or Inf values and no denormals, and output must stay bounded on a 0 dBFS
  sine sweep.
- **Position shift:** off must match v1 exactly, equal positions must be flat, a click
  must come out on the same sample it went in, and switching must not click.
- **Second pickup:** off must change nothing, the order of the pair must not matter, and
  every pair must be stable.
- **Body:** the same body twice must change nothing, a click must come out on the same
  sample it went in, the fade must match the table and end at the next pluck, going to
  another body and back must return the original, and switching must not click.
- **TBX:** off must change nothing, the response must match the circuit (±0.5 dB from 5 to 10, ±1 dB
  below 5 kHz when turned down further), the same knob on both sides must be flat, and it must be stable.
- **Automation:** sweep each parameter quickly under audio. There must be no clicks
  or zipper noise.
- **Ear test (user):** play the same riff through each target pickup and A/B against
  reference recordings. Write tuning notes to `docs/tuning-log.md`.

## Working style
- Keep the DSP readable and small. Choose a simple filter that sounds right over a
  clever model.
- Put the pickup table in one data file (e.g. `pickups.json` or a single header) so
  adding a pickup never touches DSP code.
- When the user changes a pickup value after an ear test, update the table **and** log
  why in `docs/tuning-log.md`.
