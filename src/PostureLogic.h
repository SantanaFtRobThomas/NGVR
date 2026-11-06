#pragma once
// PostureLogic.h - [Body] bFrikPosture: the body bends forward at the hips as the head comes down, FRIK's way, instead of only crouching
// straight down. No game types, so it's tested.
//
// Ported from FRIK, Fallout 4 VR Body (https://github.com/rollingrock/Fallout-4-VR-Body), src/skeleton/Skeleton.cpp,
// Skeleton::getBodyPitch and Skeleton::setBodyPosture, at commit 0a2a61d (2026-10-29).
// Copyright (C) 2021 Jason Pharis and FRIK's contributors; FRIK credits the algorithm to prog's VRIK for Skyrim VR.
// FRIK is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the rest of NGVR.
//
// What's ported: how far the torso pitches for a head below standing height (FRIK's 105.3 degrees for the whole height, 0.1 more for each
// degree the head looks down, and divided by 1.2 out of power armor), and that the hips go back for it while the neck stays under the
// head: FRIK moves the hips back by tan(pitch) times the torso and puts them a torso's length from the neck, which pitches the torso
// about the neck. Here that pivot is the bone NGVR's lean turns (SPINE1), so the lean that follows puts the neck where it was wanted.
// Not ported: FRIK's hips then go to two thirds of the height that gives (a half more in power armor), and it moves the body by the
// head's pitch, in its own frame and offsets for placing the body under the headset; NGVR's placement does that here.
#include "MathLogic.h"
#include <algorithm>
#include <cmath>

namespace ngvr::posture
{
    struct Settings
    {
        float degrees = 105.3f;          // the torso's pitch for a head all the way down, scaled by the share of the height it's down
        float lookDownShare = 0.1f;      // and this many degrees more for each degree the head looks down
        float outsidePowerArmor = 1.2f;  // out of power armor the pitch is divided by this
    };

    // How far the torso pitches forward, in radians, for a head a_drop below a_standing (both in units), looking a_lookDown radians below
    // level. A head above standing doesn't pitch it (FRIK's takes the drop's size, so standing taller than set bends it too).
    inline float BodyPitch(float a_drop, float a_standing, float a_lookDown, bool a_powerArmor, const Settings& a_s)
    {
        if (a_standing <= 0) return 0;
        const float share = std::clamp(a_drop / a_standing, 0.0f, 1.0f);
        const float degrees = std::max(share * (a_s.degrees + a_s.lookDownShare * math::Deg(a_lookDown)), 0.0f);
        return math::Rad(degrees) / (a_powerArmor ? 1.0f : std::max(a_s.outsidePowerArmor, 0.1f));
    }

    // Where the hips go for that pitch, against where they'd be standing as they were: back behind and down below, for a head a_drop down
    // and the torso from the pivot to the neck a_forward ahead and a_up above, at rest. The torso turns a_pitch forward about the neck: an
    // upright one puts the pivot back by its length times sin(pitch), and up by its length times (1 - cos(pitch)) from a plain drop. A
    // torso leaning back at rest, as the game's does, puts the pivot a little lower again.
    struct Hips
    {
        float back = 0, down = 0;
    };
    inline Hips HipsFor(float a_pitch, float a_drop, float a_forward, float a_up)
    {
        const float s = std::sin(a_pitch), c = std::cos(a_pitch);
        return { a_up * s - a_forward * (1 - c), std::max(a_drop, 0.0f) - a_up * (1 - c) - a_forward * s };
    }
}
