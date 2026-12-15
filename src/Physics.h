// Physics.h - bodies in the game's physics world that follow your hands.
#pragma once

#include "HandLogic.h"

#include <cstddef>
#include <cstdint>

namespace RE { class hknpBSWorld; class hknpWorld; class hknpShape; }

namespace ngvr::physics
{
    // Each frame, on the game's update thread.
    void Update();

    // What of NGVR's a body of the player's world is, for a log: "the right hand's body", "a part of the weapon in hand"; null if none of
    // them. Never waits: null too while the bodies are being updated.
    const char* NameOfOurs(std::uint32_t a_body);

    // [Throw] fPastHandsSeconds: for that long, from a throw's launch, the bodies of both hands and of the weapon in hand touch nothing, so
    // the throwable leaves without striking them. On the game's update thread, before the launch.
    void LetThrowPast(float a_seconds);

    // [Hands] bCasingsPassShots: for kCasingFrames after each of the player's shots, a body near the player on the projectile layer with no
    // reference, named as a spent case (sCasingNames, or the file its ammo names: '308Casing'), goes onto the shell casing layer. Each
    // frame, on the game's update thread, whether or not [Physics] is on.
    void KeepCasingsFromShots();

    // [Physics] bLog: each hand's body against where the hand is drawn, every 30th frame. Called once the headset has placed the camera,
    // when hands::WorldHand gives where the arms are drawn whatever bHandsAtView is.
    void LogHandsAgainstDrawn();

    // [Physics] bLog: every trigger volume's event, and what the scripts are told entered and left, logged; and bHandsSetOffTraps's check of the
    // game's trigger code. At GameDataReady, with the settings read.
    void InstallHooks();

    // A load empties the worlds behind our back, so the bodies go first and none come back until it's over.
    void OnLoadStarting();
    void OnLoadDone();

    // ---- For a constraint to hang from ([Grab] bBodies) ----
    //
    // A keyframed body of NGVR's own that touches nothing (bit 14 of its filter), driven to the hand as the hand bodies are. Whoever makes one
    // owns it and its world: no locks here. HIGGS holds a ragdoll by a constraint from its hand body; this is that body, kept apart from the
    // hand capsules above so neither's life depends on the other's.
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

    // The game's hkpBallAndSocketConstraintData, in storage the caller keeps for as long as the constraint lives. Havok neither counts nor frees it
    // (its memory size is 0, as a packfile object's is).
    struct BallSocket
    {
        alignas(16) std::byte data[0x70]{};
    };
    // A ball-and-socket constraint joining a point on body A to a point on body B, each in its body's own frame, in Havok's metres. The constraint's
    // id, or 0x7FFFFFFF if the game's functions weren't as expected (logged once).
    std::uint32_t Join(RE::hknpWorld* a_world, BallSocket& a_data, std::uint32_t a_bodyA, const math::Vec3& a_pivotA, std::uint32_t a_bodyB, const math::Vec3& a_pivotB);
    // Whether the world's slot a_constraint still joins these two bodies with this data. The game's destroyBodies leaves a body's constraints in
    // place, and a destroyed id is handed out again, so this is checked before the constraint is destroyed and each frame it's held.
    bool          StillJoined(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);
    // Destroys it only if it's still ours.
    void          Unjoin(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB);
}
