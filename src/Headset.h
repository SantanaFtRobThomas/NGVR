#pragma once
// Headset.h - the headset runtime behind one interface: poses in, eye textures out. OpenVR is the first backend
// (SteamVR, proven through Proton on this host); OpenXR is planned. Everything here is in metres, y up, OpenVR's
// tracking space: the game-side conversion lives in Camera.cpp.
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
        float rot[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };  // rows: the headset's x, y, z axes in tracking space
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
        // Blocks until the runtime wants the next frame; the pose returned is the one to render with.
        virtual Pose            WaitPose() = 0;
        virtual bool            Submit(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, bool a_linear) = 0;  // linear: float texture, not gamma-encoded
        virtual const char*     Name() const = 0;
    };

    // The chosen backend, from [VR] sBackend. Null until Init succeeds.
    Headset* GetHeadset();
    bool     InitHeadset();   // reads settings, opens the runtime; logs and returns false on failure
    void     ShutdownHeadset();
}
