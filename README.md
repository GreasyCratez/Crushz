# Crushz

![Crushz](docs/screenshots/crushz.png)

A four-module crusher for Akai MPC standalones, recreating the panel, behaviour and factory patches of a much-loved free
distortion plugin of the 2000s (CamelCrusher). A GreasyCratez recreation: our own code and our own drawing, no brand, logo or
artwork of the original in the plugin, and not connected with its makers.

Distortion (TUBE, MECH) > Filter (CUTOFF, RES) > Compressor (AMOUNT, PHAT) > Master (VOLUME, MIX).

- uid `Crsz`, version 0.1.2, effect (stereo in / stereo out), BENT rev GC-72 (khaki board, an anvil in the copper).
- Needs MPC OS 3.10.1 or later with External Plugin Support on (Preferences > Enhancements (Beta)). On the MPC Sample it
  runs as Knob FX (see below). Effects only: there is no MIDI in or out.

## Controls

The box's own (on the face, all touchable):

- **TUBE** soft, uneven clipping, 0 to +20 dB: even and odd harmonics. **MECH** hard clipping that folds back, 0 to +36 dB:
  odd harmonics only.
- **CUTOFF** a 12 dB / octave low-pass, 40 Hz to 20 kHz. **RES** up to +17 dB at the cutoff.
- **AMOUNT** one-knob compression: pushes up to 18 dB into a fixed ceiling, so quiet parts come up. **PHAT MODE** faster, with
  more low end and a little colour.
- **VOLUME** and **MIX** (dry / wet). Each module has its own **ON** key; the Master's ON is the whole box (off = bit-exact dry).
- **Patch window**: the arrows step through the 29 patches. **RANDOMIZE** rolls new values for the modules that are on, leaves
  the ones that are off alone, and turns VOLUME down as the drive goes up.

Ours, on the deck: **INPUT** (drive into the box), **LOW KEEP** (keeps the lows below about 150 Hz out of the clippers),
**WIDTH**, **LEVEL** (parameter 0). Two small screens draw the TUBE and MECH clip curves as you turn them.

## Pages and Q-Links (MPC Key 61)

Function keys: **PANEL**, **PATCH**, **BENT**. Q-Links are vertical columns of four, read top to bottom:

| Page | Q-Links 13, 9, 5, 1 | 14, 10, 6, 2 | 15, 11, 7, 3 |
|---|---|---|---|
| PANEL | Tube, Mech, Cutoff, Res | Amount, Volume, Mix, Phat | Input, Low Keep, Width, Level |
| PATCH | Patch, Volume, Mix, Level | | |
| BENT | Fold, Sputter, Squeal, Rattle | Gravel, Hum, Order, BEND | |

PATCH has every patch as a touch key. Program Mode Q-Links: the PANEL columns, plus the four ON keys on 16, 12, 8, 4.

Patches load from the PATCH page, the arrows or the Patch knob (it loads once the knob rests), and from the MPC's own PRESET
menu. A loaded patch moves every knob. Opening a saved project never reloads the patch over your edits.

## Patches (29)

- **00** Init, ours.
- **01-20** the original's factory bank with the same knob and switch positions, in its order: Annihilate, American Crunch,
  American HiGain, British Clean, British Crunch, British HiGain, Bass Maker, Clean Rainbow, Tube Warmth, Dark Crunch,
  Destroyer, Ultra Phat, Distort, Dream, More Beef, Sustain Row, Fuzz Filter, Subtle Master, You Were Warned, Turn It To 11.
  "Sustain Row" has a new name because the original's contains an artist's name.
- **21-28** ours: Drum Glue, 808 Growl, Lofi Loop, Wide Smash, Bent: Origami, Bent: Dying Cap, Bent: Tin Roof, Bent: Kettle.

The knob positions are the original's. What each position does is our reading (below), so the patches have the same recipe
and the same character, not an identical sound.

## BENT (REV GC-72)

All inert while BEND is down (bit-identical, tested). Fold: the clipper's diodes swapped for a wave folder. Sputter: a tired
coupling cap that chokes on every hit. Squeal: the filter fed back into itself. Rattle: a loose panel screw. Gravel: a
scratchy bias pot. Hum: mains ripple on the compressor. Order: Stock, Comp 1st, Filt 1st.

## MPC Sample (Knob FX)

shortName `CRUSHZ`. On the MPC Sample there is no screen: these six are the whole plugin; everything else stays at Init.

| Knob | Normal | SHIFT |
|---|---|---|
| 1 | Tube | Mech |
| 2 | Amount | Cutoff |
| 3 | Mix | Phat |

## How it works, and what is measured

See `docs/DESIGN.md`. Measured offline by `tests/dsp_test.cpp` and `tests/patch_test.cpp` (all pass): Master off bit-exact;
Bend Off bit-identical; THD at 440 Hz (-10 dBFS) 0.3 / 3.9 / 13.8 / 25.9 % at TUBE 10 / 30 / 60 / 100 and 0.0 / 2.6 / 38.6 /
49.9 % for MECH; the distortion is 4x oversampled, with aliases 33 dB down on a 5 kHz tone with both knobs full.

Levels (house level check, plucked saw and pad against bypass): Init +1.0 / +0.1 dB; all 29 patches between -4.8 and +3.9 dB,
peaks at most 0.88.

## CPU and memory

About 1.5 % of one core of this PC, 1.9 % with every bend on; the MPC is slower and has not been measured. Nothing is
allocated, locked, logged or read from disk in `process()`; no threads. The oversampler delays the wet path by 12 samples
(the dry path of MIX is delayed to match; bypass is not delayed).

## Not implemented / our reading

- The original was never run or measured for this: every range, curve and the compressor's timing are our reading of its
  manual, guides and screenshots. Only the panel, the signal order, the RANDOMIZE rule and the patch settings are its own.
- No output meter, no user patch saving inside the plugin (save with your MPC project).

## Look

Our drawing of the golden box as a real rack unit (0.1.1, `tools/rack_art.py`): a gold-plated, brushed front in a black
steel chassis with hex-socket screws, modules of black anodised aluminium set into pockets in the gold, lit lavender ON
keys, machined knobs (knurled grip, gold chamfer, spun top, ivory pointer) and rings of gold studs that grow towards full. Our spin: our hand-lettered "Greasy" (from the
Greasy.wtf mark) and "Crushz" as polished gold badges. The deck, PATCH and BENT pages are ours.

## Status

0.1.0 (2026-12-12): built and tested offline only (`python tools/build_all.py`: DSP and patch tests, validator 0 errors /
0 warnings, native + arm32 + arm64, host_sim PASS; desktop build and snapshots on Windows). **Not yet installed, heard or
seen on an MPC.**

0.1.1 (2026-12-12): skin only (PANEL and PATCH redrawn as rack hardware; layout, Q-Links, parameters and BENT unchanged).
Same checks, all clean; desktop snapshot clean. Installed on an MPC Key 61 the same day; not yet seen or heard there.

0.1.2 (2026-12-12): skin only (name plate and BENT mark); built and checked offline 2026-12-14 (build_all clean, host_sim PASS, preset report PASS); no device test recorded for this version.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence

MIT licence. Copyright (c) 2026 GreasyCratez. No third-party DSP code; Barlow Semi Condensed, Montserrat, Archivo Black and
Sedgwick Ave (OFL, licences in `tools/fonts/`) are used for the skin art.

## Changes

* **0.1.2** (2026-12-12): Skin only: the name plate reads our hand-lettered "Greasy" + "Crushz" (crate drawing gone); the Greasy.wtf mark replaces the crate icon on BENT.
* **0.1.1** (2026-12-12): Skin only: PANEL and PATCH drawn as a real rack unit (brushed gold plate, black anodised modules,
  machined knobs). Same layout, Q-Links and parameters.
* **0.1.0** (2026-12-12): First build.
