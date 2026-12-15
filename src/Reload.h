#pragma once
#include "HandLogic.h"

#include <string>

namespace RE { class NiAVObject; }

namespace ngvr::reload
{
    // call before the game's first frame
    void InstallHooks();

    // each frame, on the game's update thread
    void Update();

    // render thread, once the hands are placed; a bone's own node still follows the animation, which holds a pistol two-handed
    void PoseParts(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode, const hands::Xform& a_leftHand, const hands::Xform& a_rightHand);

    // any thread; while true the game, the two-handed grip and grabbing leave the off hand's grip alone
    bool OwnsOffHand();
    bool OwnsOffTrigger();
    // input's thread; decided as the press goes down, as Update arms the eject
    bool OwnsEjectPress(int a_hand, std::uint32_t a_bit, bool a_down);

    // any thread; as the render thread last drew it
    bool HoldingMagazine();

    // any thread; as the render thread last drew it
    bool HoldingRound();

    // any thread
    float LeverStroke();

    // any thread
    bool BoltHeld(hands::Xform& a_boltInGun);

    // any thread
    bool WithholdsTrigger();

    // any thread
    bool HandWorksAction();
    // any thread
    bool HammerGunInHand();

    // graph event thread; also marks the shot and cycle end; bolt events are held, the hand's bolt work plays them
    bool HoldsGraphEvent(std::string_view a_tag, std::string_view a_payload);

    // any thread; lapses if Update hasn't said so lately
    bool HammerThumbable();
    // any thread; lapses if Update hasn't said so lately
    bool HammerDownByHand();
    // any thread
    bool HammerFireThumbHeld();
    // any thread; only recorded while the player's graph events are hooked (bHammerThumbStill with fHammerThumbStillSeconds, or [Reload] bLog)
    float SinceHammerGunFired();
    // any thread
    float SinceHammerFell();
    // any thread; the next Update cocks it
    void ThumbHammerAsked();
    // any thread; as last drawn
    bool ThumbStrokeNow(float& a_thumb, math::Vec3& a_spurOnGun);

    // any thread; an earlier copy's kept load isn't the new copy's, and the next Update forgets it
    void ForgetKept(std::uint32_t a_form);

    // any thread; the change itself is made from F4SE's task queue
    int QueueGunMod(std::uint32_t a_gun, std::uint32_t a_mod, bool a_attach, std::string& a_said);
    // any thread
    std::uint32_t QueuedGunMod(std::uint32_t a_gun);

    // nothing is held across a load, and what guns held is the save's to say
    void OnLoadStarting();
    void OnLoadDone();

    // game thread only
    std::string GunGraphState();
}
