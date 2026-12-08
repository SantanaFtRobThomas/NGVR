#pragma once
#include "MathLogic.h"

struct ID3D11ShaderResourceView;

// [Scope]: a scoped gun's picture through its eyepiece, NGVR's own, with or without See-Through Scopes. HANDOFF's plan, steps 1 and 2:
// what the gun's scope is, logged (bLog), and where its eyepiece is each frame, for Stereo.cpp's third render (bRender). Nothing shows
// the picture yet.
namespace ngvr::scope
{
    // Render thread, each frame, after the hands are placed: a_held is the drawn gun's model (null with none), a_weaponNode the gun's frame.
    void Update(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode);

    // The scope's camera this frame in first-person space, as the gun is drawn: the eyepiece's middle, the barrel's way and the gun's up,
    // the tangent of half the picture's angle, and the eyepiece's radius in units. False with no scoped gun drawn, or bRender off. Taken
    // once: a second call in the same frame is false.
    struct View
    {
        math::Vec3 at, forward, up;
        float      tanHalf = 0;
        float      radius = 0;
        bool       screen = false;                     // [Scope] sScreenShapes: a recon scope's screen, the picture filling it
        float      halfWidth = 0, halfHeight = 0;      // its half sizes, in the world's units
        bool       nightVision = false;   // [Scope] bNightVision and the zoom data's modifier on sNightVisionModifiers
        bool       window = false;        // [Scope] sEyepieces' five numbers: a sight's window, halfWidth by halfHeight, the picture filling it
        // [Scope] sReticleShapes: the scope's own reticle, up to two of its shapes, the furthest first: the game's view of its texture, its
        // half sizes and how far in front of the eyepiece in the world's units, and its material's colour times its scale, alpha in a.
        struct Reticle
        {
            ID3D11ShaderResourceView* texture = nullptr;
            float halfX = 0, halfY = 0, ahead = 0;
            float colour[4]{ 1, 1, 1, 1 };
        };
        Reticle    reticles[2];
        int        reticleCount = 0;
        int        gameFrame = -1;        // [Scope] bGameReticle: the game's scope overlay's frame drawn in the picture, -1 none (GameReticle.h)
    };
    bool ViewThisFrame(View& a_out);

    // Render thread: the scope's picture was drawn on an eye this frame, the eye being behind the eyepiece (Stereo.cpp DrawScopeOnEye).
    void NoteLookedThrough();
    // Any thread: an eye looked through the scope within the last quarter of a second.
    bool LookedThrough();

    // [Scope] bSightedForScripts: Papyrus's Actor.IsInIronSights also true for the player while LookedThrough, so the scripts that wait for
    // the flat game's sighted view (the recon scope's AliasTargetingScopeScript) work with NGVR's. F4SE's Papyrus registration callback.
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // [Debug] bLogAim: the drawn gun's eyepiece middle on the gun's frame (the weapon node's), as Update last found it, with bRender or
    // bLogAim on. False with no scoped gun drawn. Any thread.
    bool EyepieceOnGun(math::Vec3& a_out);

    // The mods on a_gun's equipped stack in a_player's inventory, each as plugin|id. Takes the inventory's lock.
    std::vector<std::string> ModKeysOf(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun);
}
