# Comments from src/Camera.h

Every comment taken out of `src/Camera.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Camera.h - the headset drives the game's camera: PlayerCamera::Update is hooked and, after the game has placed the
camera for the frame, the node is turned to where the headset looks. Phase 1: rotation only.

**Line 9**, before `void  SetLatestFrame(const Frame& a_frame);`:

The frame (head and controllers) the render thread last got from the runtime, for the game thread.

**Line 11**, before `void  SetLatestPoses(const Frame& a_poses);`:

[VR] bLatePoseWait: newer head and hand poses (and the hands' raw places) put into the latest frame, its serial and buttons kept, so
what goes once a frame by the serial (Actions' events) doesn't go twice; PlaceCameraFromNewestPose places the camera again.

**Line 14**, before `void  TakeLatestPoses(Frame& a_frame);`:

The latest frame's head and hand poses into a_frame (a frame handed over without a wait).

**Line 18**, after `std::uint64_t CameraUpdateCount();`: how many times the game's update has placed the camera

**Line 19**, before `void PlaceCameraFromNewestPose();`:

On a real headset the game's update runs during the wait for the next pose, so it places the camera from the one before, and the compositor
warps as if the picture had the newest. Call on the render thread, ahead of the eyes, to draw from the newest.

**Line 23**, before `void LogSteps(const char* a_where);`:

Makes where the head is and the way it faces the player's, at the next camera update.
How often the player's camera step called the camera's update, how many of those returned early (the camera disabled, as in
VATS), and the updates that ran, logged with where from: [VATS] bLog, while VATS is up.

**Line 28**, before `void RequestRecentre(bool a_whenWorn = false);`:

a_whenWorn: with [Camera] bRecentreWhenWorn it waits while the headset isn't worn (a load's); a chord's or the menu's is at once.

**Line 30**, before `int Recentres();`:

The way the player faces in tracking space (clockwise from -z, radians), for turning the stick.
How many times the view has been recentred: a load, the chord. You're standing as you mean to play, for anything measured from that.

**Line 34**, before `float PlayHeading();`:

The heading the headset's forward was laid onto at the last camera update (clockwise from north, radians).

**Line 36**, before `bool LooksHeld();`:

[Looks] bThirdPerson: the view's in front of the player, facing them, while LooksMenu is up. Any thread.

**Line 38**, before `void WatchRenderCamera(RE::NiAVObject* a_root);`:

[Debug] bLogCamera: the left eye's camera's moves of more than 0.4 units or 0.5 degrees in one frame, logged. Render thread.

**Line 40**, before `bool HeadsetRootOffPlayer(float a_out[3]);`:

Where the camera's root was against the player's location once the headset had placed it, at the last camera update: what the arms
and the gun are drawn from. What's called from that update before the headset places the camera (physics, grab, reload, melee,
workshop) finds the game's own root there instead. False before the first update.

**Line 45**, before `float DeathGrey();`:

[Camera] fDeathGreySeconds: how far the eyes have gone to grey since the player died, 0 to 1; 0 while alive or with it 0.

**Line 47**, before `float SeatFadeAlpha();`:

[Camera] bFadeIntoSitting: how black the eyes are now, 0 to 1, fading into or out of a seat. Any thread.

**Line 49**, before `bool SeatWayInBlack();`:

[Camera] bFadeIntoSitting: the way into or out of a seat is under way behind the fade (fading out, or black till the game has you
seated or standing), for fSitTransitionSpeed. Any thread.
