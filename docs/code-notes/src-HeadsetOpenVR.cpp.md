# Comments from src/HeadsetOpenVR.cpp

Every comment taken out of `src/HeadsetOpenVR.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Headset.h"`:

HeadsetOpenVR.cpp - the OpenVR (SteamVR) backend. openvr_api.dll must be next to Fallout4.exe (build.sh --install puts
Valve's own copy there, BSD-3). Under Proton the loader reaches SteamVR through Proton's vrclient bridge.

**Line 52**, before `void ApplyFakeInput(Frame& a_f)`:

[Debug] sFakeInput: every entry whose time has passed is applied in order, so the latest state wins.

**Line 76**, before `const auto comma = what.find(',');`:

Hy<degrees>[,<degrees>[,<degrees>]]: the head turned this far right of straight ahead, this far up, and rolled this far to the right.

**Line 86**, before `a_f.headsetOff = what[2] == '1';`:

Ho1: the headset reads as taken off, as its activity level would; Ho0: worn again.

**Line 89**, before `const auto c1 = what.find(','), c2 = what.find(',', c1 == std::string_view::npos ? 0 : c1 + 1);`:

Hp<x>,<y>,<z>: the head this far from where it starts, in metres, in the room.

**Line 96**, before `auto spec = what.substr(2);`:

RM<label>[@<u>,<v>]: the controller is tracked, beside and below the head, and aims at the middle of the item with that
label on NGVR's menu, as the menu logs it, with _ for each space, moved u and v of the picture's width and height right and
down. Each frame, so it follows the item as a page scrolls. Nothing while the menu is shut or the item isn't on show.

**Line 111**, before `const auto spec = what.substr(2);`:

RG<u>,<v>: the controller is tracked, beside and below the head as RM's, and aims at the point of a terminal's monitor
whose picture is at u, v (0 to 1 from its top left), while [Terminal] bLaserOnMonitor has the terminal on its monitor.
Each frame; nothing otherwise. RQ<u>,<v>: the same at the point u, v of the panel (the Pip-Boy's, a menu's) while it's up.

**Line 122**, before `auto spec = what.substr(2);`:

RP<label>[@<depth>]: the poking hand's controller is tracked and placed so its fingertip ([Workshop] sPaletteTip) is depth
metres (0.03 if not given; below 0 is behind) in front of the middle of [Workshop] bPalette's button with that label or
switch key, _ for each space, pointing straight in. The poking hand is [Laser] iHand's, whichever of L and R is written.
With no such button there, [GunPalette]'s with that label, poked by the hand off the gun, from the gun hand.
From the off hand as it is by then in the entries, so an LA or RA for it goes first.

**Line 146**, before `float values[6]{ 0, 0, 1e9f, 0, 0, 0 };`:

RA<yaw>,<pitch>[,<right>,<up>,<back>[,<roll>]]: the controller is tracked and aims this many degrees left and up of the
head, rolled this many to the right about where it aims; it's beside and below the head unless given a place in metres in
the head's axes. RW is the same in the room's axes: its aim and place keep still in the room as the head turns (the place
still counts from the head's position).

**Line 173**, before `auto& h = a_f.hand[what[0] == 'L' ? 0 : 1];`:

RU: the controller isn't tracked from then, as one put down or out of view (an RA after tracks it again).

**Line 190**, before `void HoldHeadWhenOff(Frame& a_f)`:

[VR] bHoldHeadWhenOff: while the headset is off, the head's pose is the last one read while it was worn. After the fake input.

**Line 213**, before `struct KeyboardBox`:

[Input] bKeyboard's state between the game's thread, which asks, and the frame's, which shows the keyboard and reads its events.

**Line 220**, after `int           result = 0;`: Headset::KeyboardResult's

**Line 285**, before `void Shutdown() override`:

Closed while other threads may be in a call: each call that reaches the runtime holds m_live shared, so the session ends
between calls, and those after find no compositor.

**Line 311**, before `void Haptic(int a_hand, float a_seconds, float a_strength) override`:

Legacy controller state (no action manifest yet): SteamVR maps every controller type onto these buttons
and axes. Oculus Touch: A/X -> k_EButton_A, B/Y -> ApplicationMenu, grip -> Grip, trigger -> Axis1,
stick -> Axis0 (click = pressed, rest = touched); axis 0 = stick, 1 = trigger, 2 = grip.
The runtime takes a pulse of up to 3999 microseconds at a time, so a longer one goes out a piece each frame.

**Line 332**, before `void ReadControllerType(std::uint32_t a_index)`:

[Prompts] sController=auto: the controllers' type as the runtime names it, read again when the hand's device changes.

**Line 381**, before `void ReadEyes()`:

The driver can change these at any time: ALVR sets them from what the headset tells it, after a session has started. The compositor warps
what it's given by the ones it has now, so an eye rendered by old ones comes out stretched.

**Line 404**, before `const bool late = GetSettings().latePoseWait && std::exchange(m_worldSeen, false) && m_havePoses;`:

[VR] bLatePoseWait: a frame whose world was drawn has its next wait made as the next world's render starts
(WaitBeforeEyes); the compositor's told it may start now. A frame with no world (a loading screen) waits here.

**Line 408**, before `if (GetSettings().lateHandoff) {`:

[VR] bLateHandoff: the handoff, timed, as it may block (the late wait's gain goes if it does).

**Line 444**, before `void PumpKeyboard(const vr::TrackedDevicePose_t& a_head)`:

[Input] bKeyboard, on the frame's thread, so every OpenVR call is made there: SteamVR's keyboard shown or taken down as asked,
and the events read. NGVR reads no other events. A scene application's keyboard sends KeyboardDone when Done is pressed and
KeyboardClosed_Global (for the invalid overlay handle, the scene application) when it goes, both to IVRSystem::PollNextEvent
(openvr.h's comments on the two).

**Line 475**, before `const auto& s = GetSettings();`:

[Input] fKeyboardDistance: a scene application's keyboard goes where SteamVR puts it, which the user's play test of
2026-11-20 18:37 never saw (the controllers came up, the keyboard didn't): in front of the head instead, in the
compositor's tracking space, which the poses are in.

**Line 501**, before `REX::INFO("openvr: SteamVR's keyboard closed without Done (event {}, overlay {:#x})", ev.eventType, ev.data.keyboard.overlayHandle);`:

Any close while ours is up: it's modal, and a close missed would keep the controllers from the game. The
handle is logged; a scene app's keyboard has none (k_ulOverlayHandleInvalid).

**Line 541**, before `if (m_owed) {   // [VR] bLatePoseWait: a frame handed over drew no world, so no wait was made for it: one now, as Submit wants`:

8-bit textures carry gamma-encoded colour; float ones (the game's R11G11B10 world) are linear.

**Line 542**, after `if (m_owed) {`: [VR] bLatePoseWait: a frame handed over drew no world, so no wait was made for it: one now, as Submit wants

**Line 549**, after `if (GetSettings().logHeadPoses || OwnHeadOn()) {`: [VR] bLogHeadPoses: the head as the frame's handed over; a sample for bOwnHeadPrediction

**Line 558**, after `if (GetSettings().markSubmittedPose) submitPose.m[0][3] += 1e-5f;`: [VR] bMarkSubmittedPose (dev)

**Line 560**, before `vr::VRTextureWithPose_t left{}, right{};`:

[VR] bWaitAtGBuffer: drawn from poses predicted before the wait, so the compositor's told which (openvr.h: "Allows
specifying pose used to render provided scene texture (if different from value returned by WaitGetPoses)")

**Line 589**, after `if (std::exchange(m_predicted, false)) { ++m_gBufferWaits; LearnFromWait(poses); }`: [VR] bWaitAtGBuffer

**Line 594**, before `bool PredictBeforeWait(Frame& a_poses) override`:

[VR] bWaitAtGBuffer: the frame's poses, predicted for when it's shown, before its wait (made at the left eye's G-buffer). The
horizon is the wait's lead (how much sooner than the wait's return this is) and the runtime's own (how far ahead its wait
predicts), both learned from the waits; until the headset has moved enough to learn it, a frame and the panel's lag.

**Line 630**, before `m_submitPosePending = s.waitSite == 0 && hmd.bPoseIsValid && !a_poses.headsetOff;`:

drawn from the predicted head only at iWaitSite 0 (1 places the camera again from the wait's); a held head isn't it either

**Line 653**, before `void LearnFromWait(const vr::TrackedDevicePose_t* a_waited)`:

[VR] bWaitAtGBuffer, as the wait returns: the lead and the runtime's horizon learned, and how far the predicted poses were
from the waited ones (and, as the control, how far the poses unpredicted at the prediction were).

**Line 687**, before `void CheckSubmittedPose(const vr::HmdMatrix34_t& a_submitted)`:

[VR] bWaitAtGBuffer: whether the compositor took the pose submitted with the frame. Its newest frame's pose (the frame
timing's m_HmdPose, "pose used by app to render this frame") against this frame's and the last frame's submitted and
waited poses. Only a frame whose two differ tells: one whose two are the same (a still head) is counted apart.

**Line 695**, after `m_pairWaited[0] = m_waitedHmd[0];`: this frame's wait, made at its left eye's G-buffer

**Line 699**, before `void ClassifyFramePose(int (&a_counts)[5])`:

The compositor's newest frame pose into a_counts: the submitted, the waited, the two the same, neither, unread. Read again
as the next frame's poses are predicted (m_poseCheckLater), in case the read just after the submit beats its arrival.

**Line 717**, before `static bool OwnHeadOn()`:

[VR] bOwnHeadPrediction: on only where its prediction is used, the G-buffer wait's site 0 (site 1 draws from the wait's head).

**Line 724**, before `void OwnHeadSample(const vr::TrackedDevicePose_t& a_pose)`:

A look at the head with no horizon, kept as a sample when it's new. A runtime that gives the head a velocity samples nothing.

**Line 731**, before `void TellHeadAhead(vr::TrackedDevicePose_t& a_drawn, const vr::TrackedDevicePose_t& a_now)`:

The frame's head (a_drawn, the runtime's prediction) turned to where the wait should find it, when the runtime gives no
angular velocity (a_now's, the head with no horizon) and so predicted nothing. Its place is kept.

**Line 747**, before `void LogHeadPose(char a_kind, const vr::TrackedDevicePose_t& a_pose)`:

[VR] bLogHeadPoses (dev): the head's pose with no horizon at each predict (P), wait (W) and submit (S), one line each in
NGVR-HeadPoses-date-time.csv beside the plugin: microseconds since the first, the kind, the 3x4 matrix by rows, the velocity and the
angular velocity. For working out offline how well the head could be told ahead from its own past, when the runtime
gives it no velocity (ALVR).

**Line 776**, before `vr::EVRCompositorError Wait(vr::TrackedDevicePose_t* a_poses, const char* a_where)`:

WaitGetPoses, its poses kept for a frame handed over without a wait. a_where names the place for the log.

**Line 797**, before `void CountWaits()`:

Every 3600 frames with [VR] bLatePoseWait: where the waits were made, so a log shows the order held.

**Line 834**, after `double m_handoffMs = 0;`: PostPresentHandoff's time over CountWaits' frames

**Line 837**, before `bool m_predicted = false, m_submitPosePending = false;`:

[VR] bWaitAtGBuffer

**Line 844**, after `std::ofstream m_poseLog;`: [VR] bLogHeadPoses

**Line 849**, after `predict::OwnHead m_ownHead;`: [VR] bOwnHeadPrediction

**Line 867**, before `class FakeHeadset final : public Headset`:

[Debug] bFakeHeadset=1: no runtime, a fixed pose and a made-up eye, so the whole path runs unattended.

**Line 873**, before `m_eye[0] = EyeInfo{ -1.1503683f, 1.0f, -1.1917536f, 1.1106125f, { { 1, 0, 0, -0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };`:

The Quest 2's own projection as SteamVR reported it on 2026-11-04 (left eye; the right mirrors it), so the
fake runs exercise the same asymmetric frustum as the real headset.

**Line 883**, after `float RefreshHz() const override { return GetSettings().fakePaceHz > 0.0f ? GetSettings().fakePaceHz : 72.0f; }`: [Debug] fFakePaceHz

**Line 885**, before `void Haptic(int a_hand, float a_seconds, float a_strength) override`:

No controllers to pulse: each pulse asked for is logged instead, so a harness run can see a haptic cue land. The short ticks
(under 0.1 s) only the first 30 times; the longer ones the first 200.

**Line 896**, before `bool ShowKeyboard(const std::string& a_description, const std::string& a_text, std::uint32_t a_max) override`:

[Debug] sFakeKeyboard stands in for SteamVR's keyboard (KeyboardLogic.h ParseFake): no answer set, no keyboard, as with a
runtime that has none.

**Line 934**, before `const bool late = GetSettings().latePoseWait && std::exchange(m_worldSeen, false);`:

[VR] bLatePoseWait as OpenVRHeadset makes it: a frame whose world was drawn has its paced wait in WaitBeforeEyes.

**Line 958**, after `h.pose.pos[0] += i == 0 ? -0.2f : 0.2f;`: a hand either side, 40 cm below the head

**Line 980**, before `const float yaw[3][3]{ { c, 0, s }, { 0, 1, 0 }, { -s, 0, c } };`:

yaw about y (+a turns the headset's forward, -z, towards -x: its left), then pitch about x (+b looks up)

**Line 987**, before `bool Submit(ID3D11Texture2D* a_left, ID3D11Texture2D*, bool) override`:

[Debug] fFakePaceHz: the frame is paced as SteamVR with ALVR paces it, so a harness run's frame time is the headset's: the
wait returns once the GPU has finished the frame just submitted (an event query at Submit), fFakePaceAfterGpuMs after it
(the compositor's and the stream's turn), and never sooner than a period after the last return. The headset's logs show
late frames as longer frames (16 ms, none shown twice), not a missed vsync, so there is no vsync grid here.

**Line 993**, after `if (m_owed) { m_owed = false; Pace(); ++m_submitWaits; m_predicted = false; }`: [VR] bLatePoseWait: a frame handed over that drew no world

**Line 1017**, after `if (std::exchange(m_predicted, false)) {`: [VR] bWaitAtGBuffer: the frame's poses were taken before it, this long

**Line 1032**, after `if (const float err = GetSettings().fakePredictErrorDegrees; err != 0.0f && a_poses.head.valid) {`: [Debug] fFakePredictErrorDegrees

**Line 1047**, before `const bool sleep = st.fakePaceSleep;`:

Spun, with a yield, not slept: a sleep here overshot by about half a millisecond (14.39 ms frames at 72 Hz, plx1).
[Debug] bFakePaceSleep: slept, as a runtime's blocking wait lets the CPU idle, overshoot and all (cfq0-3: the eyes 5.47 ms
on the render thread against 5.20 spun; the fastest cores' clocks the same).

**Line 1082**, after `bool m_owed = false, m_worldSeen = false, m_predicted = false;`: [VR] bLatePoseWait, as OpenVRHeadset's; bWaitAtGBuffer

**Line 1090**, before `void WatchForQuit(Headset* a_headset)`:

[VR] bShutdownOnQuit: a thread of its own looks at the game's Main::quitGame every 20 ms and closes the headset's session once
it's set, while the game still runs: the frame that sets it may present no more. The headset stays g_headset, so nothing
reads a pointer taken away; its calls that reach the runtime then find no session (OpenVRHeadset::Shutdown).
[Game] bQuickExit: then the process ends there, before the game's teardown, which crashed in TESObjectCELL::GetMusicType
(0x1404cb273, the global at 0x1430eb310 already null) 2.3 s after the quit began, with SteamVR's -203 after it (the user's
play test, 2026-11-18 00:10:35), and raised R6025 at other quits. The log flushes each line as it's written.
