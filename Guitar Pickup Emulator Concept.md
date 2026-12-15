# Pickup Swap — guitar pickup emulator plugin

## What this plugin does
Makes one guitar pickup sound roughly like another. Example: a Les Paul with stock
humbuckers → a Fender Jazzmaster single coil.

**Goal: about 90% of the way there, built on EQ.** We are not trying to model pickups
physically. If it sounds convincing on a real guitar, it's done. Keep the DSP simple
and spend the effort on good presets and tuning by ear.

## Project setup
- Framework: JUCE 8.0.15 (in `libs/JUCE`), CMake, Xcode generator
- Formats: AU (for Logic Pro) + Standalone
- Generate project: `cmake -B build -G Xcode` (then open `build/PickupSwap.xcodeproj` if you like)
- Build command: `cmake --build build --config Release`; the AU is copied to
  `~/Library/Audio/Plug-Ins/Components/Pickup Swap.component`
- Tests: `ctest --test-dir build -C Release --output-on-failure`
- Validate the AU: `auval -v aufx Pswp Pksw`
- Test DAW / host: Logic Pro (plus the Standalone app for quick checks)
- Code map: pickup table `Source/PickupTable.h`, presets `Source/Presets.h`,
  filter `Source/SwapFilter.h`, smoothing/mixing `Source/PickupSwapEngine.h`,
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
  high peaks (Lace Blue at 5 kHz, Q 1.0) missed the analog curve by 0.76 dB at 44.1 kHz;
  with it the worst case is 0.34 dB.
- For an analog section `s² + a1·s + a0`: `c0 = K² + a1·K + a0`,
  `c1 = 2·(a0 − K²)`, `c2 = K² − a1·K + a0`. Do this for the numerator (b) and the
  denominator (a), then normalize everything by `a.c0`.
- Use Transposed Direct Form II in double precision. Smooth parameter changes by
  interpolating f0/Q/level per block and recomputing coefficients. Don't interpolate
  the coefficients themselves.
- No oversampling needed: every f0 is under 6 kHz.
- Zero latency. Process mono and stereo the same way.

### Parameters (v1)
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
| `strat_vintage` | Fender Strat vintage single coil | 4200 | 2.2 | −3 | Harrison/Lennon Strats; Gish-era Corgan |
| `tele_bridge` | Fender Tele bridge single coil | 3800 | 2.5 | −2 | DeLeo ("Vasoline" Tele), Iha |
| `jazzmaster` | Fender Jazzmaster | 3100 | 2.6 | −1 | Kevin Shields (MBV) |
| `jaguar` | Fender Jaguar | 4800 | 2.4 | −4 | Corgan (Siamese Dream "sad guitar"), Shields |
| `rick_toaster` | Rickenbacker "toaster" | 4500 | 2.8 | −3 | Lennon 325, Harrison 360/12 |
| `filtertron` | Gretsch Filter'Tron | 4800 | 2.0 | −3 | Harrison (Gretsch Duo Jet / Country Gent) |
| `lace_blue` | Lace Sensor Blue (single) | 5000 | 1.0 | −4 | Greenwood Tele Plus neck; Corgan Strat neck |
| `lace_red` | Lace Sensor Red (single) | 3200 | 1.0 | −1 | Corgan Strat bridge |
| `lace_red_dually` | Lace Sensor Red-Red Dually (humbucker) | 2700 | 1.0 | +2 | **Greenwood Tele Plus bridge** |
| `wide_range` | Fender Wide Range humbucker | 3500 | 1.8 | +1 | Thom Yorke (Tele Deluxe) |
| `dimarzio_corgan` | DiMarzio Billy Corgan single-size humbucker | 3000 | 1.6 | +3 | Corgan signature Strat (2008) |

Notes on the table:
- **Lace Sensors** have unusually low Q (a broad, flat peak). That's a big part of why
  Greenwood's and early Corgan's guitars sound "flat but hot" rather than glassy.
- **Jazzmaster ≠ P-90.** Both are wide "soapbar"-looking pickups, but the Jazzmaster
  is a flat, wide single coil: smoother and less mid-heavy than a P-90, warmer than a
  Strat. Its 1 MΩ pots keep the peak fairly sharp.
- Rickenbacker and Jazzmaster circuits often use 1 MΩ pots, which is why their Q is
  higher.

## Artist presets
Each preset is source → target plus trims. Default source is the user's Les Paul.

| Preset | Target | Pickup position to use on the Les Paul |
|---|---|---|
| Greenwood — Tele Plus bridge | `lace_red_dually` | bridge |
| Greenwood — Tele Plus neck | `lace_blue` | neck |
| Yorke — Tele Deluxe | `wide_range` | bridge |
| Harrison — Rickenbacker 12 | `rick_toaster` | bridge |
| Lennon — Casino | `p90` | bridge |
| Harrison — Gretsch | `filtertron` | neck |
| Corgan — Lace Strat (Siamese) | `lace_red` | bridge |
| Corgan — Jaguar "sad guitar" | `jaguar` | neck |
| Corgan — Signature Strat | `dimarzio_corgan` | bridge |
| Shields — Jazzmaster | `jazzmaster` | bridge (or both) |
| DeLeo — '70s Les Paul | `lp70s_hb` | bridge |
| DeLeo — Les Paul TV Special | `p90` | bridge |

## Known limitations (accepted for v1)
- **Pickup position matters as much as pickup type.** Where a pickup sits along the
  string sets which harmonics it hears (comb-filter effect). EQ can't move a pickup,
  so presets tell the user which position to select. Possible v2: a short comb filter
  for "position shift."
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
- **Automation:** sweep each parameter quickly under audio. There must be no clicks
  or zipper noise.
- **Ear test (user):** play the same riff through each preset and A/B against
  reference recordings. Write tuning notes to `docs/tuning-log.md`.

## Working style
- Keep the DSP readable and small. Choose a simple filter that sounds right over a
  clever model.
- Put the pickup table in one data file (e.g. `pickups.json` or a single header) so
  adding a pickup never touches DSP code.
- When the user changes a pickup value after an ear test, update the table **and** log
  why in `docs/tuning-log.md`.
