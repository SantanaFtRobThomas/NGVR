# Comments from src/Headset.h

The comments taken out of `src/Headset.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <array>`:

Headset.h - the headset runtime behind one interface: poses in, eye textures out. OpenVR is the first backend
(SteamVR, proven through Proton on this host); OpenXR the second ([VR] sBackend=openxr, HeadsetOpenXR.cpp), built and not yet run
on a headset. Everything here is in metres, y up, OpenVR's tracking space: the game-side conversion lives in Camera.cpp.

**Line 20**, before `enum VrButton : std::uint32_t`:

One motion controller as read this frame. Buttons are NGVR's own bits, the same for every controller type.

**Line 26**, before `inline constexpr std::uint32_t kPressBits = kA | kB | kGrip | kTrigger | kStickClick | kMenu;`:

The bits that are a press. The touch bits are only a finger resting on a control, which on Touch controllers is most of the time.

**Line 28**, before `inline bool AnyPressed(std::uint32_t a_left, std::uint32_t a_right) { return ((a_left | a_right) & kPressBits) != 0; }`:

Any press on either controller.

**Line 34**, after `std::uint32_t buttons = 0;`: VrButton bits

**Line 38**, before `std::uint32_t clickAs = kStickClick;`:

[Input] sPadRegions (Pad.cpp): what the stick's click is, kStickClick but for a pad's region that's the same hand's A, B or menu
button (kA, kB, kMenu, which Pad.cpp also sets in buttons once the click passes), or 0 for a push or nothing. The click's own
bit stays in buttons, for the two-stick hold; Input.cpp passes it to the game only when this is kStickClick.

**Line 67**, before `virtual Frame           WaitFrame() = 0;`:

Blocks until the runtime wants the next frame; the poses returned are the ones to render with.

**Line 69**, before `virtual bool            WaitBeforeEyes(Frame& a_poses) { (void)a_poses; return false; }`:

[VR] bLatePoseWait: the wait made as the world's render starts, "at the last moment before needing to start rendering"
(openvr.h's WaitGetPoses), with the game's update before it running while the GPU finishes the frame before. True with the
newest head and hand poses in a_poses (poses only: the buttons are WaitFrame's); false when this backend doesn't wait there
or this frame's wait was already made. WaitFrame then hands the compositor the frame (PostPresentHandoff) without waiting.

**Line 74**, before `virtual bool            PredictBeforeWait(Frame& a_poses) { (void)a_poses; return false; }`:

[VR] bWaitAtGBuffer: instead of WaitBeforeEyes at the world's render, the poses this frame will be shown at, predicted before
its wait, which the caller then makes with WaitBeforeEyes at the left eye's G-buffer (its poses unused). True with them in
a_poses; false when this backend can't, or this frame's wait was already made (then WaitBeforeEyes as before).

**Line 81**, before `virtual std::string     ControllerType() const { return {}; }`:

What the runtime calls the controllers (OpenVR's Prop_ControllerType_String, OpenXR's interaction profile for the right
hand); empty until it says, or with no runtime. Any thread.

**Line 84**, before `struct FrameTiming`:

The last frame as the runtime timed it (OpenVR's Compositor_FrameTiming); false when it can't say.

**Line 97**, before `virtual void            Haptic(int /*a_hand*/, float /*a_seconds*/, float /*a_strength*/) {}`:

A pulse in a controller (0 left, 1 right), over the next a_seconds; a_strength 0 to 1.

**Line 99**, before `virtual bool            ShowKeyboard(const std::string& /*a_description*/, const std::string& /*a_text*/, std::uint32_t /*a_max*/) { return false; }`:

[Input] bKeyboard: the runtime's own keyboard, for text the game asks for (Keyboard.cpp). ShowKeyboard: false when the runtime
has none; it comes up at the next WaitFrame. KeyboardResult: once, 1 when its Done was pressed (a_text then the text), 2 when
it went without (closed, or it couldn't come up); 0 till then. HideKeyboard takes it down with no result. Any thread.

**Line 107**, before `namespace headset`:

What every backend does to a frame it has read (HeadsetOpenVR.cpp).

**Line 110**, before `void ApplyFakeInput(Frame& a_f);`:

[Debug] sFakeInput: every entry whose time has passed applied in order, so the latest state wins.

**Line 112**, before `void HoldHeadWhenOff(Frame& a_f);`:

[VR] bHoldHeadWhenOff: while the headset is off, the head's pose is the last one read while it was worn. After the fake input.

**Line 116**, before `Headset* GetHeadset();`:

The chosen backend, from [VR] sBackend. Null until Init succeeds.

**Line 118**, before `Headset* OpenXRHeadset();`:

The OpenXR backend ([VR] sBackend=openxr, HeadsetOpenXR.cpp); InitHeadset picks it. Nothing of it runs until its Init.
