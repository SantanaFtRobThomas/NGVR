#include "WetAo.h"
#include "Config.h"

#include <d3d11.h>
#undef ERROR

namespace ngvr::wetao
{
    namespace
    {
        // The half-size picture the effect's last pass writes (its set-up, 0x14220c0f0, texture 17) and the composite reads; slot 28 as a rule.
        constexpr auto kAoTarget = static_cast<std::size_t>(RE::BSGraphics::RenderTargetID::kAmbientOcclusionHalf);
        bool g_watch = false;
        bool g_blank = false;   // it's wet and the effect isn't to draw

        // The world's scene node, which the weather's update writes the wetness into (0x1406b7a30) and the composite reads (0x1421f82a0).
        float Wetness()
        {
            static REL::Relocation<const std::byte**> scene{ REL::Offset{ 0x3e5df60 } };
            const auto* const p = *scene;
            return p ? *reinterpret_cast<const float*>(p + 0x2f8) : 0.0f;
        }
    }

    void Watch() { g_watch = true; }

    void BeforeWorld(bool a_rightEye)
    {
        if (!g_watch) return;
        auto* const manager = RE::ImageSpaceManager::GetSingleton();
        auto* const sao = manager ? static_cast<RE::ImageSpaceEffectScalableAmbientObscuranceCS*>(manager->GetEffect(RE::ImageSpaceManager::ImageSpaceEffectEnum::EFFECT_SAO_CS)) : nullptr;
        if (!sao) return;
        const float wetness = Wetness();
        const bool wet = wetness > 0;   // the composite's own test
        sao->saoToggleState = wet;   // what the composite asks
        sao->isActive = wet;         // what the effect's stage asks
        g_blank = wet && !GetSettings().aoRunsInWet;
        static int s_was = -1, s_lines = 0;
        const int now = wet ? (g_blank ? 1 : 2) : 0;
        if (now != s_was && s_lines < 12) {
            ++s_lines;
            REX::INFO("wet ao: wetness {:.5f} before the {} eye: {} ([Stereo] bAoForRain)", wetness, a_rightEye ? "right" : "left",
                now == 0 ? "dry, ambient occlusion off" : now == 1 ? "wet, a blank ambient occlusion picture" : "wet, ambient occlusion on");
        }
        s_was = now;
    }

    bool DrawBlank(ID3D11DeviceContext* a_ctx)
    {
        if (!g_blank) return false;
        auto* const rd = RE::BSGraphics::GetRendererData();
        auto* const manager = RE::BSGraphics::RenderTargetManager::GetSingleton();
        const auto slot = rd && manager ? manager->GetRenderTargetPlatformID(kAoTarget) : ~0u;
        auto* const uav = rd && slot < std::size(rd->renderTargets) ? reinterpret_cast<ID3D11UnorderedAccessView*>(rd->renderTargets[slot].uaView) : nullptr;
        static int s_said = -1;
        if (s_said != (uav != nullptr)) {
            s_said = uav != nullptr;
            REX::INFO("wet ao: the picture is target {}{}", static_cast<int>(slot), uav ? ", cleared each eye" : ", which can't be cleared: the effect draws it");
        }
        if (!uav) return false;
        constexpr float kOpen[4]{ 1, 1, 1, 1 };
        a_ctx->ClearUnorderedAccessViewFloat(uav, kOpen);
        return true;
    }
}
