# Pickup Swap — guitar pickup emulator plugin

## What this plugin does
Makes one guitar pickup sound roughly like another. Example: a Les Paul with stock
humbuckers → a Fender Jazzmaster single coil.

**Goal: about 90% of the way there, built on EQ.** We are not trying to model pickups
physically. If it sounds convincing on a real guitar, it's done. Keep the DSP simple
and spend the effort on good pickup values and tuning by ear.

## Project setup
- Framework: JUCE 8.0.15 (in `libs/JUCE`), CMake, Xcode generator
- Formats: AU (for Logic Pro) + Standalone
- Generate project: `cmake -B build -G Xcode` (then open `build/PickupSwap.xcodeproj` if you like)
- Build command: `cmake --build build --config Release`; the AU is copied to
  `~/Library/Audio/Plug-Ins/Components/Pickup Swap.component`
- Tests: `ctest --test-dir build -C Release --output-on-failure`
- Validate the AU: `auval -v aufx Pswp Pksw`
- Test DAW / host: Logic Pro (plus the Standalone app for quick checks)
- Code map: pickup table `Source/PickupTable.h`,
  filter `Source/SwapFilter.h`, position shift `Source/PositionShift.h`, smoothing/mixing `Source/PickupSwapEngine.h`,
  tests `tests/DspTests.cpp`, pickup drawings `Source/PickupArt.h/.cpp`
- Check the GUI without a DAW: build target `GuiSnapshot`, then run it with an output
  folder; it renders the window and every pickup drawing to PNG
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

Position buttons (typical values, not measured): bridge 7%, middle 15%, neck 25%.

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
| `lace_blue` | Lace Sensor Blue (single) | 2100 | 1.0 | −2 | Greenwood Tele Plus neck; Corgan Strat neck |
| `lace_red` | Lace Sensor Red (single) | 1850 | 1.0 | −1 | Corgan Strat bridge |
| `lace_red_dually` | Lace Sensor Red-Red Dually (humbucker) | 1450 | 1.0 | +2 | **Greenwood Tele Plus bridge** |
| `wide_range` | Fender Wide Range humbucker | 3500 | 1.8 | +1 | Thom Yorke (Tele Deluxe) |
| `dimarzio_corgan` | DiMarzio Billy Corgan single-size humbucker | 3000 | 1.6 | +3 | Corgan signature Strat (2008) |
| `jb_jr` | Seymour Duncan JB Jr. (single-size humbucker) | 2300 | 1.4 | +3 | O'Brien EOB Strat bridge |
| `texas_special` | Fender Texas Special Strat | 3950 | 2.1 | −2 | O'Brien EOB Strat middle |
| `lace_gold` | Lace Sensor Gold (single) | 3600 | 1.0 | −3 | O'Brien's Clapton Strats |
| `lipstick` | Danelectro lipstick | 5200 | 1.6 | −4 | DeLeo's Danelectro (STP, 2010) |
| `lace_silver` | Lace Sensor Silver (single) | 3000 | 1.0 | −2.5 | Corgan Strat middle |

Notes on the table:
- **Lace Sensors** have unusually low Q (a broad, flat peak). That's a big part of why
  Greenwood's and early Corgan's guitars sound "flat but hot" rather than glassy.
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
  position, not the exact notches of each string, and it assumes standard tuning. Two
  pickups together get the right overall tone, but not the hollow notches ("quack").
- **Humbucker vs single coil.** A humbucker's two coils sense two points on the
  string, which adds a mild upper-mid dip. Not modelled in v1; if needed, try a gentle
  peaking cut around 1.5–3 kHz on the single-coil targets.
- Not modelled: magnetic string pull, sustain, hum and noise, dynamics or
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
