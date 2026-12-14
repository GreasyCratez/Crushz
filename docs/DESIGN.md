# Crushz: design notes

## What it recreates

CamelCrusher (Camel Audio, free, discontinued 2015). Sources, read 2026-12-12:

- The manual (SlideShare copy): module list, controls, signal order, PHAT, RANDOMIZE works on active modules.
- audiopluginsforfree.com (product page and guide), github.com/slushiimusic/CamelCrusherBridge (parameter list), gearanking.
- The panel screenshot, `briefs/Crushz-ref/photo_front.jpg` (reference only, never shipped).
- The factory bank: downloaded with the user's OK inside `CamelCrusherNative-1.0.4.pkg` and read as data only. Nothing in it
  was run. From it: 20 patches' knob and switch positions, their order and names, and the panel's parameter order. No code
  or artwork was taken, and the package was deleted afterwards.
- TONE3000 checked 2026-12-12 in the browser ("camelcrusher", "camel crusher"): no tones found.

None of them gives a range, a curve or a time constant. **Every number below is our reading, not a measurement.**

## Engine (src/crushz_engine.h)

In order: INPUT > Distortion > Filter > Compressor > WIDTH > VOLUME > soft ceiling (0.60 to 0.88) > MIX > LEVEL.

- **Distortion**, 4x oversampled (49-tap Kaiser, 12 samples round trip). TUBE 0..20 dB into `u / sqrt(1 + u^2)` with a bias
  that grows with the knob (even harmonics); MECH 0..36 dB into a hard knee that folds back. Headroom grows at low settings,
  so 0 is clean. Part of the drive is taken back after it (9 dB for TUBE, 6 dB for MECH at full). DC blocked.
- **LOW KEEP** (ours): a 24 dB / octave crossover near 150 Hz; the kept lows go round the clippers. A version that added
  the lows back after the clipper raised distortion instead of lowering it.
- **Filter**: 2-pole low-pass, `40 * 500^v` Hz, Q 0.7 to 7.
- **Compressor**: up to 18 dB of push into a ceiling at 0.45. PHAT: faster times, a detector that mostly ignores the lows, a
  low shelf and a soft clip.
- **VOLUME** `0.75 v^1.1`, so the patches' own volume settings land within a few dB of each other.

## Levels

VOLUME, push, ceiling and TUBE gain were fitted once, over all 20 original patches together, so that their untouched knob
positions fall inside the house window (-5..+4 dB, peaks at or under about 0.9). No original patch was edited to fit.

### Measured (tests/, level_check)

- THD and alias figures: see the README. CUTOFF 50 % = 894 Hz: -3.0 dB there, -37.4 dB three octaves up. RES 100 %: +17 dB.
- AMOUNT 80 %: in -30 / -10 / -1 dBFS gives out -21.9 / -11.5 / -11.0 dB rms. PHAT adds 5.6 dB below 120 Hz on drums.
- Aliasing: both knobs full on a 5 kHz tone, -33 dB at 13 kHz, -80 dB at 8 kHz.

## The patch window

Patch, Patch Prev, Patch Next and Randomize are parameters, so Q-Links and touch can reach them. Patch applies after it has
stood still for 1024 samples, so a turn of the knob does not flicker through every patch. The three keys clear themselves.
After a load every parameter is reported to the host once (`src/gc_preset_report.h`). State loads never reapply a patch.

## The face

| The real panel | Crushz |
|---|---|
| Golden body, violet-grey rails, four corner screws | kept, as hardware: brushed gold plate, black steel chassis and rails, hex-socket screws |
| Name plate, thin + heavy wordmark, version, line drawing, URL | same layout: "Greasy" + "Crushz", our lettered "Greasy" (from the Greasy.wtf mark) + "Crushz", REV GC-72; no crate (0.1.2, user) |
| Patch window, two arrows, RANDOMIZE | kept (live text, so the MPC's own font) |
| Four modules, ON keys, knobs in rings of growing beads | kept; the bead ring stands slightly further out for touch. Modules are black anodised plates in milled pockets; knobs are machined (knurled grip, gold chamfer, spun top, ivory pointer) |
| PHAT MODE, a small lit P in a recess | kept, the key enlarged for touch |

The seven face knobs sit in pairs, which cannot make columns of four, so the Q-Links live on the deck at the right.

## BENT (REV GC-72, khaki, an anvil hammering a record)

See the header of `tools/bent_spec.py` for each bend and where it sits on the board.

## Reviews

2026-12-12: look-and-fix rounds against `briefs/Crushz-ref/compare.png` (knob and bead size, gold margins, module titles, knob
groove, key edges; BENT parts moved clear of the anvil). A second agent then reviewed every page from the images: no serious
defects; its two cosmetic notes (air under the crate, a brighter unlit P) were applied.

2026-12-12, 0.1.1: the user asked for the same layout drawn "almost real, like a real rack effect": gold-plated metal for the
gold, another studio-rack metal inside, realistic knobs. `tools/rack_art.py` draws the materials (one light, top left; no
photos or textures). Geometry, widgets, Q-Links and the BENT board are untouched. Checked in the previews and the desktop
snapshot; not seen on the MPC screen.

2026-12-12, 0.1.2: the user asked for every generic GreasyCratez logo to become the Greasy.wtf mark, Crushz first as the test.
`tools/gc_mark.py` + `tools/brand/` hold it. Checked in the previews and the desktop snapshot; not seen on the MPC screen.
