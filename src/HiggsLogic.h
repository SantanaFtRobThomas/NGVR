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
//   HeavySlowPercent, FadedSlow: src/main.cpp UpdateSpeedReduction, and slowMovementMassProportion/MassExponent/MaxReduction/FadeOutTime
//   in include/config.h.
//   GrabHapticStrength: src/hand.cpp, the grab's haptic event (Hand::TransitionHeld), and grabBaseHapticStrength,
//   grabProportionalHapticStrength and grabHapticMassExponent in include/config.h.
//   SoundLevelByMass: src/physics.cpp GetSoundLevelByMass, and droppedObjDetectionMassSilent/Normal/Loud in include/config.h.
//   DamagesWhatItHits: src/physics.cpp HeldObjectCollisionListener::contactPointCallback, the mass test before the damage.
//   ThrowSpinShare: src/hand.cpp, the throw on letting go (inheritTangentialVelocity), and angularVelocityMultiplier and
//   tangentialVelocityLimit in include/config.h.
//   PullVelocity: src/hand.cpp Hand::Update, State::Pulled: the velocity set each frame for pullApplyVelocityTime.

#include <algorithm>
#include <cmath>

namespace ngvr::higgs
{
    inline float PullSeconds(float a_metres, float a_a, float a_b, float a_c)
    {
        return a_a + a_b * std::exp(-a_c * a_metres);
    }

    // half g t up is what gravity takes back over the time; HIGGS sets this each frame for 0.2 s
    inline void PullVelocity(const float a_from[3], const float a_to[3], float a_seconds, float a_gravity, float a_out[3])
    {
        const float t = std::max(a_seconds, 1e-3f);
        a_out[0] = (a_to[0] - a_from[0]) / t;
        a_out[1] = (a_to[1] - a_from[1]) / t;
        a_out[2] = 0.5f * a_gravity * t + (a_to[2] - a_from[2]) / t;
    }

    inline float HeavySlowPercent(float a_kg, float a_perKg, float a_exponent, float a_most)
    {
        if (!(a_kg > 0)) return 0;
        return std::min(a_most, std::pow(a_kg, a_exponent) * a_perKg);
    }

    inline float FadedSlow(float a_start, float a_elapsed, float a_fade)
    {
        if (!(a_fade > 0) || a_elapsed >= a_fade) return 0;
        return a_start * (1 - std::max(a_elapsed, 0.0f) / a_fade);
    }

    inline float GrabHapticStrength(float a_kg, float a_base, float a_perKg, float a_exponent)
    {
        return std::min(1.0f, a_base + a_perKg * std::max(0.0f, a_kg > 0 ? std::pow(a_kg, a_exponent) : 0.0f));
    }

    // the game's sound levels: 0 silent, 50 normal, 100 loud, 200 very loud
    inline int SoundLevelByMass(float a_kg, float a_silent, float a_normal, float a_loud)
    {
        if (a_kg < a_silent) return 0;
        if (a_kg < a_normal) return 50;
        if (a_kg < a_loud) return 100;
        return 200;
    }

    // no limit at a_most 0; HIGGS takes the controller's spin, NGVR the held thing's
    inline float ThrowSpinShare(float a_spin, float a_distance, float a_scale, float a_most)
    {
        if (a_most > 0 && a_distance > 0 && a_spin > 0 && a_spin * a_scale * a_distance > a_most) return a_most / (a_distance * a_spin);
        return a_scale;
    }

    // at least as heavy, so a bottle on a bottle breaks both
    inline bool DamagesWhatItHits(float a_droppedKg, float a_hitKg)
    {
        return a_droppedKg >= a_hitKg;
    }
}
