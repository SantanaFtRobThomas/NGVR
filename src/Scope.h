#pragma once
#include "MathLogic.h"

struct ID3D11ShaderResourceView;

namespace ngvr::scope
{
    // render thread, each frame, after the hands are placed
    void Update(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode);

    // in first-person space; ViewThisFrame takes it once, so a second call in the same frame is false
    struct View
    {
        math::Vec3 at, forward, up;
        float      tanHalf = 0;
        float      radius = 0;
        bool       screen = false;
        float      halfWidth = 0, halfHeight = 0;      // in the world's units
        bool       nightVision = false;
        bool       window = false;
        // up to two of the reticle's shapes, furthest first; sizes and distance in the world's units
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

    // render thread, from Stereo.cpp DrawScopeOnEye while an eye is behind the eyepiece
    void NoteLookedThrough();
    // any thread; an eye looked through within the last quarter of a second
    bool LookedThrough();

    // makes Actor.IsInIronSights true while LookedThrough so scripts waiting for the sighted view (AliasTargetingScopeScript) work
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // in the weapon node's frame, as Update last found it; any thread
    bool EyepieceOnGun(math::Vec3& a_out);

    // takes the inventory's lock
    std::vector<std::string> ModKeysOf(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun);
}
