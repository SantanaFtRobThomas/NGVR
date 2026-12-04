#pragma once
// Camera.h - the headset drives the game's camera: PlayerCamera::Update is hooked and, after the game has placed the
// camera for the frame, the node is turned to where the headset looks. Phase 1: rotation only.
#include "Headset.h"

namespace ngvr
{
    bool InstallCameraHook();
    // The frame (head and controllers) the render thread last got from the runtime, for the game thread.
    void  SetLatestFrame(const Frame& a_frame);
    // [VR] bLatePoseWait: newer head and hand poses (and the hands' raw places) put into the latest frame, its serial and buttons kept, so
    // what goes once a frame by the serial (Actions' events) doesn't go twice; PlaceCameraFromNewestPose places the camera again.
    void  SetLatestPoses(const Frame& a_poses);
    // The latest frame's head and hand poses into a_frame (a frame handed over without a wait).
    void  TakeLatestPoses(Frame& a_frame);
    Frame GetLatestFrame();
    std::uint64_t CameraFrameSerial();
    std::uint64_t CameraUpdateCount();   // how many times the game's update has placed the camera
    // On a real headset the game's update runs during the wait for the next pose, so it places the camera from the one before, and the compositor
    // warps as if the picture had the newest. Call on the render thread, ahead of the eyes, to draw from the newest.
    void PlaceCameraFromNewestPose();
    inline Pose GetLatestPose() { return GetLatestFrame().head; }
    // Makes where the head is and the way it faces the player's, at the next camera update.
    // How often the player's camera step called the camera's update, how many of those returned early (the camera disabled, as in
    // VATS), and the updates that ran, logged with where from: [VATS] bLog, while VATS is up.
    void LogSteps(const char* a_where);

    // a_whenWorn: with [Camera] bRecentreWhenWorn it waits while the headset isn't worn (a load's); a chord's or the menu's is at once.
    void RequestRecentre(bool a_whenWorn = false);
    // The way the player faces in tracking space (clockwise from -z, radians), for turning the stick.
    // How many times the view has been recentred: a load, the chord. You're standing as you mean to play, for anything measured from that.
    int Recentres();
    float PlayYaw();
    // The heading the headset's forward was laid onto at the last camera update (clockwise from north, radians).
    float PlayHeading();
    // [Looks] bThirdPerson: the view's in front of the player, facing them, while LooksMenu is up. Any thread.
    bool LooksHeld();
    // [Debug] bLogCamera: the left eye's camera's moves of more than 0.4 units or 0.5 degrees in one frame, logged. Render thread.
    void WatchRenderCamera(RE::NiAVObject* a_root);
    // Where the camera's root was against the player's location once the headset had placed it, at the last camera update: what the arms
    // and the gun are drawn from. What's called from that update before the headset places the camera (physics, grab, reload, melee,
    // workshop) finds the game's own root there instead. False before the first update.
    bool HeadsetRootOffPlayer(float a_out[3]);

    // [Camera] fDeathGreySeconds: how far the eyes have gone to grey since the player died, 0 to 1; 0 while alive or with it 0.
    float DeathGrey();
    // [Camera] bFadeIntoSitting: how black the eyes are now, 0 to 1, fading into or out of a seat. Any thread.
    float SeatFadeAlpha();
    // [Camera] bFadeIntoSitting: the way into or out of a seat is under way behind the fade (fading out, or black till the game has you
    // seated or standing), for fSitTransitionSpeed. Any thread.
    bool SeatWayInBlack();
}
