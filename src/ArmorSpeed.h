#pragma once
namespace ngvr::armorspeed
{
    void Update(const RE::PlayerCamera* a_cam);
    // the camera holds the view where the player stood while this is true, as a sped-up follow would lurch
    bool Active();
    // safe on any thread
    float FadeAlpha();
    // safe on any thread
    void NoteActivateHeld(bool a_held);
    // any thread; the speed-up lasts at most a second of real time
    void DrawFaster(bool a_on, const char* a_why);
}
