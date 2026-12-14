// crushz_params.h - Crushz parameter list.
//
// SPDX-License-Identifier: MIT
//
// PARAMETER ORDER IS FROZEN once released (saved projects, the skin, the Q-Links and the MPC Sample Knob FX mapping
// depend on it). Only ever append.
//
// The original's twelve controls come first, module by module as they sit on its panel: DISTORTION (Tube, Mech, On),
// FILTER (Cutoff, Res, On), COMPRESSOR (Amount, Phat, On), MASTER (Volume, Mix, On). Knobs run 0..100 %, the same
// scale the original stores its patches in, so its factory patches are exact numbers here (crushz_map.h).

#pragma once

namespace crz {

enum P
{
    kLevel,                                     // ours: output trim, +-12 dB. Parameter 0 is nudged by the host on load.
    // --- the original panel ----------------------------------------------------------------------------------------
    kTube, kMech, kDistOn,                      // DISTORTION: two distortions in a row, each with its own amount
    kCutoff, kRes, kFiltOn,                     // FILTER: resonant low-pass
    kAmount, kPhat, kCompOn,                    // COMPRESSOR: one knob, and the PHAT switch
    kVolume, kMix, kMaster,                     // MASTER: volume, dry / wet, and the master switch (off = bypass)
    // --- ours --------------------------------------------------------------------------------------------------------
    kInput,                                     // gain into the first module, +-12 dB
    kLowKeep,                                   // sends the lows (below ~150 Hz) round the distortion, so they stay clean
    kWidth,                                     // stereo width of the wet signal, 100 % = as it is
    // --- the patch window and the RANDOMIZE button of the panel ------------------------------------------------------
    kPatch,                                     // which factory patch is loaded; moving it loads that patch
    kPrev, kNext, kRandom,                      // one-shot keys: the plugin does the job and lets the key go itself
    // --- BENT page: circuit bends, all inert while Bend is down ------------------------------------------------------
    kBFold, kBSputter, kBSqueal, kBRattle, kBGravel, kBHum, kBOrder, kBend,
    kNumParams
};

}  // namespace crz
