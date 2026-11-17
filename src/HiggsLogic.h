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
    // How long a pull takes from a_metres away: a_a + a_b * e^(-a_c * a_metres). HIGGS's own are 0.715619, -0.415619 and 0.656256, so a
    // pull from the hand takes 0.3 s and a long one tends to 0.716 s.
    inline float PullSeconds(float a_metres, float a_a, float a_b, float a_c)
    {
        return a_a + a_b * std::exp(-a_c * a_metres);
    }

    // The velocity that flies a pulled thing from a_from to a_to in a_seconds, with a_gravity pulling it down the third axis: across, the
    // distance over the time; up, the climb over the time and what gravity takes back over it, half of g t. HIGGS sets it each frame for
    // its pullApplyVelocityTime (0.2 s) after the pull, with what's left of the pull's time, and the thing flies on its own after.
    inline void PullVelocity(const float a_from[3], const float a_to[3], float a_seconds, float a_gravity, float a_out[3])
    {
        const float t = std::max(a_seconds, 1e-3f);
        a_out[0] = (a_to[0] - a_from[0]) / t;
        a_out[1] = (a_to[1] - a_from[1]) / t;
        a_out[2] = 0.5f * a_gravity * t + (a_to[2] - a_from[2]) / t;
    }

    // How much slower a_kg held makes you, in percent of your speed: a_perKg * a_kg^a_exponent, up to a_most. HIGGS's own are 0.675, 1 and
    // 75, so 10 kg is 6.75 % and 111 kg or more is 75 %.
    inline float HeavySlowPercent(float a_kg, float a_perKg, float a_exponent, float a_most)
    {
        if (!(a_kg > 0)) return 0;
        return std::min(a_most, std::pow(a_kg, a_exponent) * a_perKg);
    }

    // Once nothing's held, the slowing a_start fades to nothing in a straight line over a_fade seconds (HIGGS's 5).
    inline float FadedSlow(float a_start, float a_elapsed, float a_fade)
    {
        if (!(a_fade > 0) || a_elapsed >= a_fade) return 0;
        return a_start * (1 - std::max(a_elapsed, 0.0f) / a_fade);
    }

    // How hard the pulse is when a_kg is picked up: a_base + a_perKg * a_kg^a_exponent, up to 1. HIGGS's own are 0.25, 0.06 and 0.6, so a
    // 1 kg can is 0.31, 10 kg 0.49 and 40 kg 0.80.
    inline float GrabHapticStrength(float a_kg, float a_base, float a_perKg, float a_exponent)
    {
        return std::min(1.0f, a_base + a_perKg * std::max(0.0f, a_kg > 0 ? std::pow(a_kg, a_exponent) : 0.0f));
    }

    // The noise a dropped thing makes when it lands, by its mass: the game's sound levels, 0 silent, 50 normal, 100 loud, 200 very loud.
    // Under a_silent kg it's silent, under a_normal normal, under a_loud loud, and very loud from there. HIGGS's own are 5, 10 and 50.
    inline int SoundLevelByMass(float a_kg, float a_silent, float a_normal, float a_loud)
    {
        if (a_kg < a_silent) return 0;
        if (a_kg < a_normal) return 50;
        if (a_kg < a_loud) return 100;
        return 200;
    }

    // How much of a held thing's spin, a_spin rad/s, a throw keeps: a_scale of it, and less if then its centre of mass, a_distance metres
    // off the spin's axis through the palm, would go round faster than a_most m/s (0: no limit). HIGGS's own are 0.6 and 5
    // (angularVelocityMultiplier, tangentialVelocityLimit); it takes the controller's spin, NGVR the held thing's.
    inline float ThrowSpinShare(float a_spin, float a_distance, float a_scale, float a_most)
    {
        if (a_most > 0 && a_distance > 0 && a_spin > 0 && a_spin * a_scale * a_distance > a_most) return a_most / (a_distance * a_spin);
        return a_scale;
    }

    // What a dropped thing lands on is damaged only if the dropped one is at least as heavy, so a bottle on a bottle breaks both.
    inline bool DamagesWhatItHits(float a_droppedKg, float a_hitKg)
    {
        return a_droppedKg >= a_hitKg;
    }
}
