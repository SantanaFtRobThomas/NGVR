#pragma once
// ArmorSpeed.h - [Camera] fPowerArmorTransitionSpeed: the way into and out of power armor played faster.
namespace ngvr::armorspeed
{
    // Each camera update (Camera.cpp): starts and ends the faster clock with camera state 9 in a power armor frame.
    void Update(const RE::PlayerCamera* a_cam);
    // The player is on the way into or out of power armor and it's being played faster: the camera holds the view where the player
    // stood rather than following the body (Camera.cpp), as a sped-up follow would lurch.
    bool Active();
    // [Camera] fPowerArmorFadeSeconds: how black the eyes are now, 0 to 1, for the way into or out of power armor. Any thread.
    float FadeAlpha();
    // [Camera] fPowerArmorFadeHoldSeconds: Activate is held to the game in power armor, in play, this poll (Input.cpp). Any thread.
    void NoteActivateHeld(bool a_held);
    // [Hands] fEquipAnimationSpeed: a draw begins (a_on) or is done; a_why for the log. The player's animation that much faster in
    // between, at most a second of real time. Any thread.
    void DrawFaster(bool a_on, const char* a_why);
}
