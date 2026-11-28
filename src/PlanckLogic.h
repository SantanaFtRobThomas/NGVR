#pragma once
// PlanckLogic.h - what NGVR takes from PLANCK as code: plain formulas with no game or Havok types, so they're tested.
//
// Ported from PLANCK (https://github.com/adamhynek/activeragdoll), Skyrim VR's active ragdoll and physical melee, at commit e5f62cc.
// Copyright (C) Adam Hynek and PLANCK's contributors.
// PLANCK is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the rest of NGVR.
// Keep NGVR's own code out of it.
//
// What's here, and where it is in PLANCK:
//   YankSpeedChange: src/main.cpp CalculateYankImpulse and ApplyYankImpulse (the decay by yankImpulseDecayExponent for each joint from
//   the part held, up to yankImpulseBoneRadius joints), and yankImpulseHorizontalMultiplier, yankImpulseUpwardsMultiplier and
//   yankImpulseDownwardsMultiplier in include/config.h. PLANCK's impulse is the hand's velocity times the body's mass, so the change of
//   velocity it makes is the hand's velocity, scaled; that's what's returned.
//   IsYank: src/main.cpp GetDesiredGrabbedActorAction, the let-go case: the hand let go faster than yankRequiredHandSpeedRoomspace.

#include <cmath>

namespace ngvr::planck
{
    struct Vec { float x = 0, y = 0, z = 0; };

    // The change of velocity a yank gives a body a_joints joints from the part held, from the hand's velocity at the let-go. PLANCK's are
    // 0.45 across, 0.35 up and down, 0.9 a joint, 8 joints at most. Past a_mostJoints, none.
    inline Vec YankSpeedChange(const Vec& a_hand, int a_joints, float a_across, float a_up, float a_down, float a_decay, int a_mostJoints)
    {
        if (a_joints < 0 || a_joints > a_mostJoints) return {};
        const float fade = std::pow(a_decay, static_cast<float>(a_joints));
        return { a_hand.x * a_across * fade, a_hand.y * a_across * fade, a_hand.z * (a_hand.z >= 0 ? a_up : a_down) * fade };
    }

    // A let-go is a yank when the hand was going faster than a_least (PLANCK's 4 metres a second, in the room).
    inline bool IsYank(float a_handSpeed, float a_least) { return a_handSpeed > a_least; }
}
