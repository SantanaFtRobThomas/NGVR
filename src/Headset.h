#pragma once
// Headset.h - the headset runtime behind one interface: poses in, eye textures out. OpenVR is the first backend
// (SteamVR, proven through Proton on this host); OpenXR the second ([VR] sBackend=openxr, HeadsetOpenXR.cpp), built and not yet run
// on a headset. Everything here is in metres, y up, OpenVR's tracking space: the game-side conversion lives in Camera.cpp.
#include <array>
#include <cstdint>
#include <string>

struct ID3D11Texture2D;

namespace ngvr
{
    struct Pose
    {
        bool  valid = false;
        float pos[3]{};        // metres, tracking origin, y up
        float rot[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };  // columns: the device's x, y, z axes in tracking space
    };

    // One motion controller as read this frame. Buttons are NGVR's own bits, the same for every controller type.
    enum VrButton : std::uint32_t
    {
        kA = 1 << 0, kB = 1 << 1, kGrip = 1 << 2, kTrigger = 1 << 3, kStickClick = 1 << 4, kMenu = 1 << 5,
        kStickTouch = 1 << 6, kTriggerTouch = 1 << 7, kATouch = 1 << 8, kBTouch = 1 << 9,
    };
    // The bits that are a press. The touch bits are only a finger resting on a control, which on Touch controllers is most of the time.
    inline constexpr std::uint32_t kPressBits = kA | kB | kGrip | kTrigger | kStickClick | kMenu;
    // Any press on either controller.
    inline bool AnyPressed(std::uint32_t a_left, std::uint32_t a_right) { return ((a_left | a_right) & kPressBits) != 0; }
    struct Controller
    {
        bool          tracked = false;   // the device is present and its pose valid this frame
        Pose          pose;
        std::uint32_t buttons = 0;       // VrButton bits
        float         stickX = 0, stickY = 0;  // -1..1, up and right positive
        float         trigger = 0, grip = 0;   // 0..1
        float         rawPos[3]{};       // the controller's place before [Hands] bHandDamping steadied pose (SteadyHands); pose's when it's off
    };
    struct Frame
    {
        Pose       head;
        bool       headsetOff = false;   // the runtime's activity level says it isn't worn ([Debug] sFakeInput's Ho1 fakes it)
        Controller hand[2];   // 0 left, 1 right
        std::uint64_t serial = 0;   // counts the frames handed over, so a user of one can tell how old it is
    };

    struct EyeInfo
    {
        float left, right, top, bottom;  // tangents of the half angles, OpenVR convention (left/bottom negative)
        float toHead[3][4];              // eye-to-head transform
    };

    class Headset
    {
    public:
        virtual ~Headset() = default;
        virtual bool            Init(std::string& a_error) = 0;
        virtual void            Shutdown() = 0;
        virtual void            RecommendedSize(std::uint32_t& a_w, std::uint32_t& a_h) const = 0;
        virtual const EyeInfo&  Eye(int a_index) const = 0;        // 0 left, 1 right
        virtual float           RefreshHz() const = 0;
        // Blocks until the runtime wants the next frame; the poses returned are the ones to render with.
        virtual Frame           WaitFrame() = 0;
        Pose                    WaitPose() { return WaitFrame().head; }
        virtual bool            Submit(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, bool a_linear) = 0;  // linear: float texture, not gamma-encoded
        virtual const char*     Name() const = 0;
        // The game's GPU time for the last frame as the runtime measured it, in ms; negative when it can't say.
        virtual float           LastAppGpuMs() { return -1.0f; }
        // A pulse in a controller (0 left, 1 right), over the next a_seconds; a_strength 0 to 1.
        virtual void            Haptic(int /*a_hand*/, float /*a_seconds*/, float /*a_strength*/) {}
    };

    // What every backend does to a frame it has read (HeadsetOpenVR.cpp).
    namespace headset
    {
        // [Debug] sFakeInput: every entry whose time has passed applied in order, so the latest state wins.
        void ApplyFakeInput(Frame& a_f);
        // [VR] bHoldHeadWhenOff: while the headset is off, the head's pose is the last one read while it was worn. After the fake input.
        void HoldHeadWhenOff(Frame& a_f);
    }

    // The chosen backend, from [VR] sBackend. Null until Init succeeds.
    Headset* GetHeadset();
    // The OpenXR backend ([VR] sBackend=openxr, HeadsetOpenXR.cpp); InitHeadset picks it. Nothing of it runs until its Init.
    Headset* OpenXRHeadset();
    bool     InitHeadset();   // reads settings, opens the runtime; logs and returns false on failure
    void     ShutdownHeadset();
}
