#pragma once

#include "HandLogic.h"

#include <cstddef>
#include <cstdint>

namespace RE { class hknpBSWorld; class hknpWorld; class hknpShape; }

namespace ngvr::physics
{
    // once a frame, on the game's update thread
    void Update();

    // never waits, so it also returns null while the bodies are being updated
    const char* NameOfOurs(std::uint32_t a_body);

    // on the game's update thread, before the launch, so the throwable leaves without striking the hands or weapon
    void LetThrowPast(float a_seconds);

    // each frame on the game's update thread, whether or not [Physics] is on
    void KeepCasingsFromShots();

    // call after the headset has placed the camera, when hands::WorldHand gives where the arms are drawn
    void LogHandsAgainstDrawn();

    // at GameDataReady, with the settings read
    void InstallHooks();

    // a load empties the worlds behind our back, so the bodies go first and none come back until it's over
    void OnLoadStarting();
    void OnLoadDone();

    // no locks here: whoever makes one owns it and its world
    struct Anchor
    {
        std::uint32_t  id = 0x7FFFFFFF;
        RE::hknpShape* shape = nullptr;   // our own reference, so its address can't come back as another shape's
        std::uint32_t  filter = 0;
        bool Valid() const { return id != 0x7FFFFFFF; }
    };
    Anchor MakeAnchor(RE::hknpBSWorld* a_world, const hands::Xform& a_at);
    bool   AnchorStillOurs(RE::hknpWorld* a_world, const Anchor& a_anchor);
    void   DriveAnchor(RE::hknpBSWorld* a_world, const Anchor& a_anchor, const hands::Xform& a_to, float a_dt);
    void   DropAnchor(RE::hknpWorld* a_world, Anchor& a_anchor);

    // the game's hkpBallAndSocketConstraintData, kept by the caller while the constraint lives: Havok neither counts nor frees it
    struct BallSocket
    {
        alignas(16) std::byte data[0x70]{};
    };
    // pivots in each body's own frame, in Havok's metres; 0x7FFFFFFF if the game's functions weren't as expected
    std::uint32_t Join(RE::hknpWorld* a_world, BallSocket& a_data, std::uint32_t a_bodyA, const math::Vec3& a_pivotA, std::uint32_t a_bodyB, const math::Vec3& a_pivotB);
    // the game's destroyBodies leaves a body's constraints in place and ids are reused, so check before destroying and each frame
    bool          StillJoined(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);
    void          Unjoin(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);
}
