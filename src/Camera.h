#pragma once
#include "Headset.h"

namespace ngvr
{
    bool InstallCameraHook();
    // from the render thread, for the game thread
    void  SetLatestFrame(const Frame& a_frame);
    // keeps the frame's serial and buttons so once-a-frame events keyed on the serial don't fire twice
    void  SetLatestPoses(const Frame& a_poses);
    void  TakeLatestPoses(Frame& a_frame);
    Frame GetLatestFrame();
    std::uint64_t CameraFrameSerial();
    std::uint64_t CameraUpdateCount();
    // render thread, before the eyes: the game's update placed the camera from the previous pose, the compositor expects the newest
    void PlaceCameraFromNewestPose();
    inline Pose GetLatestPose() { return GetLatestFrame().head; }
    void LogSteps(const char* a_where);

    // a load's recentre waits for the headset to be worn (bRecentreWhenWorn); a chord's or the menu's is immediate
    void RequestRecentre(bool a_whenWorn = false);
    // a recentre means the player stands as they mean to play, for anything measured from that
    int Recentres();
    float PlayYaw();
    // clockwise from north, in radians, as of the last camera update
    float PlayHeading();
    // safe from any thread
    bool LooksHeld();
    // render thread only
    void WatchRenderCamera(RE::NiAVObject* a_root);
    // code in the camera update before the headset places it finds the game's own root, not this
    bool HeadsetRootOffPlayer(float a_out[3]);

    float DeathGrey();
    // safe from any thread
    float SeatFadeAlpha();
    // a list's names are editor ids or hexadecimal form ids, commas between
    bool FurnitureHasListedKeyword(const RE::BGSKeywordForm* a_keywords, const std::string& a_list);
    // safe from any thread
    bool SeatWayInBlack();
}
