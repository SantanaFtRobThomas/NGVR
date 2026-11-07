#pragma once
// SideLogic.h - [Hands] bLeftHanded: the gun in the left hand. A frame's hands stay as the headset has them, 0 left and 1 right; what
// the code means by the gun's hand, 1 right-handed, is Physical(1). Each control, and each setting that names a hand, has its own switch
// for whether it changes hands with the gun ([Input] bRightTriggerSwaps and the rest): OnHand(). Things put on one hand go on the other
// mirrored. No game types; tested in tests/SideTests.cpp.
#include "HandLogic.h"

namespace ngvr::hands
{
    // The controller, and the arm's bones, for a hand by its job: 1 right, 0 left.
    inline int Physical(int a_role, bool a_leftHanded) { return a_leftHanded ? 1 - a_role : a_role; }

    // The hand a control, or a setting that names one, is on: as given right-handed, the other left-handed if its switch says it swaps.
    inline int OnHand(int a_hand, bool a_swaps, bool a_leftHanded) { return a_swaps && a_leftHanded ? 1 - a_hand : a_hand; }

    // The twelve VR controls in the order of Settings::map ([Input] sRightTrigger to sLeftMenu), by the hand each is on right-handed.
    inline constexpr int kControlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
    // The other hand's control of the same kind: right trigger and left trigger, right A and left A.
    inline constexpr int kControlTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };

    // A hand bone's place on a gun's frame for the other hand: mirrored across the gun's own right, and the bone's z reversed as well, as the
    // left arm's bones run against the right's (the skeleton's collarbones show it). Its own inverse.
    inline Xform MirrorHandOnGun(const Xform& a_handInGun)
    {
        Xform out = a_handInGun;
        out.t.x = -out.t.x;
        const auto mirror = [](const Vec3& v) { return Vec3{ -v.x, v.y, v.z }; };
        out.r = math::FromColumns(mirror(math::Column(a_handInGun.r, 0)), mirror(math::Column(a_handInGun.r, 1)), math::Scale(mirror(math::Column(a_handInGun.r, 2)), -1));
        return out;
    }

    // A grip, or a hold, for the other controller: across the controller's right, which reverses the move to the right and the turns about
    // its up and its back. A turn about the right stays.
    inline Grip MirrorGrip(Grip a_g)
    {
        a_g.right = -a_g.right;
        a_g.yaw = -a_g.yaw;
        a_g.roll = -a_g.roll;
        return a_g;
    }

    // A panel's place on a controller, for the other controller, the same way.
    struct Mount3
    {
        Vec3  offset;
        float pitch = 0, yaw = 0, roll = 0;
    };
    inline Mount3 MirrorMount(Mount3 a_m)
    {
        a_m.offset.x = -a_m.offset.x;
        a_m.yaw = -a_m.yaw;
        a_m.roll = -a_m.roll;
        return a_m;
    }
}
