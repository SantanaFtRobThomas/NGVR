#pragma once
// HiggsLogic.h - what NGVR takes from HIGGS as code: plain formulas with no game or Havok types, so they're tested.
//
// Ported from HIGGS (https://github.com/adamhynek/higgs), Skyrim VR's hands, at commit 93bf67b (2026-05-15).
// Copyright (C) Adam Hynek and HIGGS's contributors.
// HIGGS is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the rest of NGVR.
// Keep NGVR's own code out of it.
//
// What's here, and where it is in HIGGS:
//   PullSeconds: src/hand.cpp Hand::SetPulledDuration, and its constants pullDurationA/B/C in include/config.h.

#include <cmath>

namespace ngvr::higgs
{
    // How long a pull takes from a_metres away: a_a + a_b * e^(-a_c * a_metres). HIGGS's own are 0.715619, -0.415619 and 0.656256, so a
    // pull from the hand takes 0.3 s and a long one tends to 0.716 s.
    inline float PullSeconds(float a_metres, float a_a, float a_b, float a_c)
    {
        return a_a + a_b * std::exp(-a_c * a_metres);
    }
}
