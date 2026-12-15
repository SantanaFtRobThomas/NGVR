#pragma once
// a frame's hands stay 0 left, 1 right; a hand by its job, the gun's being 1, goes through Physical
#include "HandLogic.h"

namespace ngvr::hands
{
    inline int Physical(int a_role, bool a_leftHanded) { return a_leftHanded ? 1 - a_role : a_role; }

    inline int OnHand(int a_hand, bool a_swaps, bool a_leftHanded) { return a_swaps && a_leftHanded ? 1 - a_hand : a_hand; }

    // in Settings::map's order ([Input] sRightTrigger to sLeftMenu), each control's hand when right-handed
    inline constexpr int kControlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };
    inline constexpr int kControlTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };

    // the bone's z reverses too, as the left arm's bones run against the right's (the skeleton's collarbones show it)
    inline Xform MirrorHandOnGun(const Xform& a_handInGun)
    {
        Xform out = a_handInGun;
        out.t.x = -out.t.x;
        const auto mirror = [](const Vec3& v) { return Vec3{ -v.x, v.y, v.z }; };
        out.r = math::FromColumns(mirror(math::Column(a_handInGun.r, 0)), mirror(math::Column(a_handInGun.r, 1)), math::Scale(mirror(math::Column(a_handInGun.r, 2)), -1));
        return out;
    }

    // a mirror across the controller's right reverses turns about its up and back; a turn about the right stays
    inline Grip MirrorGrip(Grip a_g)
    {
        a_g.right = -a_g.right;
        a_g.yaw = -a_g.yaw;
        a_g.roll = -a_g.roll;
        return a_g;
    }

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
