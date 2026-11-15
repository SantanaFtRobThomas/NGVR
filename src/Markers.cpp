// Markers.cpp - the HUD's floating quest markers, projected so the overlay shows each over its target.
//
// Once a frame, before the world's render, the main render function (0x140c33250) hands the world camera (Main::WorldRootCamera,
// 0x1432dd338 + 0x140) to 0x140a37b20, which copies its worldToCam (+0x120) and port (+0x184) for the HUD; its one caller is
// re/text.asm `call 0x140a37b20` at 0x140c33365, the only reference Ghidra finds. HUDMenuUtils::WorldPtToScreenPt3 (CommonLibF4
// 2222464, 0x140a37c90) projects through that copy, for the floating markers alone (its one caller, 0x1409cc840, from the markers'
// update 0x1409c82c0, maps x and y over the movie's visible frame). The camera holds the whole view of both eyes then, so the markers
// came out squeezed towards the middle of the overlay, which shows the HUD at fHudScale of the eye's width. Here the copy gets the
// camera with the overlay's frustum instead (MarkersLogic.h). The markers sit at the overlay's depth, fHudDepth, not at their targets'.
#include "Markers.h"
#include "MarkersLogic.h"
#include "CallSite.h"
#include "Config.h"
#include "Headset.h"

#include <atomic>
#include <cstring>

namespace ngvr::markers
{
    namespace
    {
        REL::THook<std::uint64_t(RE::NiCamera*)>* g_hook = nullptr;
        std::atomic<float> g_eyeW{ 0 }, g_eyeH{ 0 }, g_stageW{ 0 }, g_stageH{ 0 };

        // The overlay's frustum, both eyes' average, for the overlay as Stereo.cpp last drew it; false while that isn't known.
        bool OverlayFrustumNow(Frustum& a_to)
        {
            const auto& s = GetSettings();
            auto* hs = GetHeadset();
            const float ew = g_eyeW, eh = g_eyeH, sw = g_stageW, sh = g_stageH;
            if (!s.hudInEyes || !hs || ew <= 0 || eh <= 0 || sw <= 0 || sh <= 0) return false;
            const auto& l = hs->Eye(0);
            const auto& r = hs->Eye(1);
            a_to = Average(OverlayFrustum(math::EyeTangentsFromRaw(l.left, l.right, l.top, l.bottom), ew, eh, s.hudScale, s.hudOffsetX, s.hudOffsetY, sw, sh),
                           OverlayFrustum(math::EyeTangentsFromRaw(r.left, r.right, r.top, r.bottom), ew, eh, s.hudScale, s.hudOffsetX, s.hudOffsetY, sw, sh));
            return true;
        }

        std::uint64_t HookedCopyCamera(RE::NiCamera* a_cam)
        {
            const auto& s = GetSettings();
            Frustum to;
            if (!s.markersOnOverlay || !a_cam || a_cam->viewFrustum.ortho || !OverlayFrustumNow(to)) return (*g_hook)(a_cam);
            const float ew = g_eyeW, eh = g_eyeH, sw = g_stageW, sh = g_stageH;
            const auto& f = a_cam->viewFrustum;
            const Frustum from{ f.left, f.right, f.top, f.bottom };
            // The remix needs the matrix to have been built from the frustum the camera holds: its right, up and forward rows square.
            float axes[6];
            Axes(a_cam->worldToCam, from, axes);
            if (!AxesSquare(axes, 0.01f)) {
                static int s_warned = 0;
                if (s_warned++ < 5)
                    REX::WARN("markers: the camera's matrix doesn't fit its frustum (|right| {:.4f} |up| {:.4f} |forward| {:.4f}, dots {:.4f} {:.4f} {:.4f}); left as the game has it",
                        axes[0], axes[1], axes[2], axes[3], axes[4], axes[5]);
                return (*g_hook)(a_cam);
            }
            if (static bool s_logged = false; !s_logged) {
                s_logged = true;
                const auto* screen = reinterpret_cast<const std::uint32_t*>(REL::Offset{ 0x3d87218 }.address());   // what 0x1409cc840 reads; 2:1 or wider changes its x
                REX::INFO("markers: camera's frustum ({:.3f} {:.3f} {:.3f} {:.3f}), rows square (|right| {:.4f} |up| {:.4f} |forward| {:.4f}, dots {:.4f} {:.4f} {:.4f}); "
                          "the overlay's ({:.3f} {:.3f} {:.3f} {:.3f}) for an eye {}x{} and a stage {}x{}; port ({} {} {} {}); the marker placer's screen {}x{}",
                    from.left, from.right, from.top, from.bottom, axes[0], axes[1], axes[2], axes[3], axes[4], axes[5], to.left, to.right, to.top, to.bottom,
                    ew, eh, sw, sh, a_cam->port.left, a_cam->port.right, a_cam->port.top, a_cam->port.bottom, screen[0], screen[1]);
            }
            // 0x140a37b20 reads only the matrix and the port.
            alignas(16) static std::byte s_copy[sizeof(RE::NiCamera)]{};
            auto* copy = reinterpret_cast<RE::NiCamera*>(s_copy);
            Refrustum(a_cam->worldToCam, from, to, copy->worldToCam);
            copy->port = a_cam->port;
            return (*g_hook)(copy);
        }
    }

    void Install()
    {
        if (!GetSettings().markersOnOverlay) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("markers: the HUD camera's copy is only known for 1.11.240; floating markers stay as the game places them");
            return;
        }
        // In 2228913 at +0x115 (0x140c33365), its call to 2222463 (0x140a37b20).
        if (!callsite::CallsTo(2228913, 0x115, 2222463)) {
            REX::WARN("markers: the HUD camera's copy isn't where expected; floating markers stay as the game places them");
            return;
        }
        static REL::THook<std::uint64_t(RE::NiCamera*)> hook{ "HUD markers' camera copy", REL::ID{ 2228913 }, 0x115, &HookedCopyCamera };
        g_hook = &hook;
        hook.Init();
        REX::INFO("markers: HUD camera copy hook {}", hook.Enable() ? "installed" : "FAILED");
    }

    bool OverlayCamera(const RE::NiCamera* a_cam, RE::NiCamera* a_out)
    {
        Frustum to;
        if (!a_cam || !a_out || !OverlayFrustumNow(to)) return false;
        // A copy first: the camera may be placed for an eye on the render's thread while this runs on another. The check that its
        // matrix fits its frustum catches a copy taken half way through.
        const auto f = a_cam->viewFrustum;
        if (f.ortho) return false;
        float m[4][4];
        std::memcpy(m, a_cam->worldToCam, sizeof m);
        const Frustum from{ f.left, f.right, f.top, f.bottom };
        float axes[6];
        Axes(m, from, axes);
        if (!AxesSquare(axes, 0.01f)) return false;
        Refrustum(m, from, to, a_out->worldToCam);
        a_out->port = a_cam->port;
        return true;
    }

    void SetOverlaySizes(float a_eyeW, float a_eyeH, float a_stageW, float a_stageH)
    {
        g_eyeW = a_eyeW;
        g_eyeH = a_eyeH;
        g_stageW = a_stageW;
        g_stageH = a_stageH;
    }
}
