#pragma once
// everything here is metres, y up, in OpenVR's tracking space; the game-side conversion lives in Camera.cpp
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

    // bits are NGVR's own, the same for every controller type
    enum VrButton : std::uint32_t
    {
        kA = 1 << 0, kB = 1 << 1, kGrip = 1 << 2, kTrigger = 1 << 3, kStickClick = 1 << 4, kMenu = 1 << 5,
        kStickTouch = 1 << 6, kTriggerTouch = 1 << 7, kATouch = 1 << 8, kBTouch = 1 << 9,
    };
    // touch bits are left out: a finger resting on a control, which on Touch controllers is most of the time
    inline constexpr std::uint32_t kPressBits = kA | kB | kGrip | kTrigger | kStickClick | kMenu;
    inline bool AnyPressed(std::uint32_t a_left, std::uint32_t a_right) { return ((a_left | a_right) & kPressBits) != 0; }
    struct Controller
    {
        bool          tracked = false;
        Pose          pose;
        std::uint32_t buttons = 0;       // bits of VrButton
        float         stickX = 0, stickY = 0;  // -1..1, up and right positive
        float         trigger = 0, grip = 0;   // 0..1
        float         rawPos[3]{};       // the controller's place before [Hands] bHandDamping steadied pose (SteadyHands); pose's when it's off
        // [Input] sPadRegions sets this; the click's bit stays in buttons for the two-stick hold, passed on only as kStickClick
        std::uint32_t clickAs = kStickClick;
    };
    struct Frame
    {
        Pose       head;
        bool       headsetOff = false;   // the runtime's activity level says it isn't worn ([Debug] sFakeInput's Ho1 fakes it)
        Controller hand[2];   // 0 left, 1 right
        std::uint64_t serial = 0;   // counts the frames handed over, so a user of one can tell how old it is
        bool       late = false;    // [VR] bLatePoseWait: nothing waited for these poses; they're the last the world was drawn from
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
        // blocks until the runtime wants the next frame; render with the poses it returns
        virtual Frame           WaitFrame() = 0;
        // [VR] bLatePoseWait, as the world's render starts: poses only, buttons stay WaitFrame's; false when unsupported or already waited
        virtual bool            WaitBeforeEyes(Frame& a_poses) { (void)a_poses; return false; }
        // [VR] bWaitAtGBuffer: shown-at poses predicted before the caller's wait at the left eye's G-buffer; false if unsupported or already waited
        virtual bool            PredictBeforeWait(Frame& a_poses) { (void)a_poses; return false; }
        virtual bool            Submit(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, bool a_linear) = 0;  // linear: float texture, not gamma-encoded
        virtual const char*     Name() const = 0;
        // from OpenVR's Prop_ControllerType_String or OpenXR's right-hand interaction profile; empty until known; any thread
        virtual std::string     ControllerType() const { return {}; }
        // the last frame as the runtime timed it (OpenVR's Compositor_FrameTiming)
        struct FrameTiming
        {
            std::uint32_t index = 0;
            float appGpuMs = 0;             // the game's GPU work for it, before and after its Submit
            float compositorGpuMs = 0;      // the compositor's own GPU work for it: distortion, overlays, the headset's copy
            float totalGpuMs = 0;           // from the compositor's present until the game's GPU work for it was done
            float submitMs = 0;             // the game's thread in Submit
            std::uint32_t presents = 0;     // times it was shown: more than 1, shown again, reprojected
            std::uint32_t misPresented = 0; // times shown at a vsync other than the one meant
            std::uint32_t dropped = 0;      // times the frame before it was shown again for want of this one
        };
        virtual bool            LastFrameTiming(FrameTiming& /*a_out*/) { return false; }
        // hands 0 left, 1 right; a_strength 0 to 1, over the next a_seconds
        virtual void            Haptic(int /*a_hand*/, float /*a_seconds*/, float /*a_strength*/) {}
        // any thread; it comes up at the next WaitFrame; KeyboardResult 1 on Done, 2 gone without, 0 till then
        virtual bool            ShowKeyboard(const std::string& /*a_description*/, const std::string& /*a_text*/, std::uint32_t /*a_max*/) { return false; }
        virtual int             KeyboardResult(std::string& /*a_text*/) { return 0; }
        virtual void            HideKeyboard() {}
    };

    // every backend calls these on a frame it has read (HeadsetOpenVR.cpp)
    namespace headset
    {
        void ApplyFakeInput(Frame& a_f);
        // after the fake input
        void HoldHeadWhenOff(Frame& a_f);
    }

    // null until Init succeeds
    Headset* GetHeadset();
    // picked by InitHeadset; nothing of it runs until its Init
    Headset* OpenXRHeadset();
    bool     InitHeadset();
}
