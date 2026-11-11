// QuestMarkers.cpp - see QuestMarkers.h.
//
// Where the game puts its floating markers: the HUD markers' update (Address Library 2220476, 0x1409c82c0 in 1.11.240) walks the
// markers it would float and hands each to 0x1409cc840 (2220506) at +0x51a, which projects the marker's point to the movie and says
// whether it's on show (quest and quest-door markers only within a set distance). Its argument is a HUDMarkerData: the point at +0x04,
// the distance squared at +0x1c, the icon type at +0x24, as in CommonLibF4's HUDMarkerData.h and as 0x1409cc840 reads them
// (re/text.asm: [rcx+0x24], sqrtss [rcx+0x1c], then rcx+0x4 to WorldPtToScreenPt3). The hook keeps each marker's point; returning false
// for a marker NGVR draws leaves the HUD's flat one out.
#include "QuestMarkers.h"
#include "Blit.h"
#include "Config.h"
#include "Hands.h"
#include "Panel.h"
#include "QuestMarkersLogic.h"

#include <d3d11.h>

#include <chrono>
#include <cstring>
#include <mutex>
#include <vector>

namespace ngvr::questmarkers
{
    namespace
    {
        constexpr float kSecondsKept = 0.5f;   // a marker the update stops handing over goes after this
        constexpr std::uint32_t kPictureSize = 128;

        struct Marker
        {
            std::uint64_t key = 0;       // its target's handle and its type: the update hands over a fresh HUDMarkerData each time
            math::Vec3  at{};            // the game's world
            int         type = 0;
            float       distanceSq = 0;
            std::chrono::steady_clock::time_point seen{};
        };
        std::mutex          g_mutex;
        std::vector<Marker> g_markers;
        std::vector<int>    g_types;
        ID3D11Texture2D*    g_picture = nullptr;
        bool                g_pictureFailed = false;

        using ProjectFn = bool(RE::HUDMarkerData*, void*);
        REL::THook<ProjectFn>* g_hook = nullptr;

        bool HookedProject(RE::HUDMarkerData* a_marker, void* a_frame)
        {
            const bool onShow = (*g_hook)(a_marker, a_frame);
            if (!a_marker) return onShow;
            const auto& s = GetSettings();
            const int type = static_cast<int>(a_marker->markerIconType);
            if (!Drawn(type, g_types)) return onShow;
            {
                std::scoped_lock l(g_mutex);
                const auto now = std::chrono::steady_clock::now();
                std::uint32_t handle = 0;
                std::memcpy(&handle, a_marker, sizeof handle);   // marketTarget, +0x00
                // No target (the player's own marker): its place, to the 10 units, keys it.
                const std::uint64_t place = handle ? 0 : (static_cast<std::uint64_t>(std::lround(a_marker->markerLocation.x / 10)) & 0xFFFFF) << 20 |
                    (static_cast<std::uint64_t>(std::lround(a_marker->markerLocation.y / 10)) & 0xFFFFF);
                const std::uint64_t key = (static_cast<std::uint64_t>(handle) << 8 | static_cast<std::uint64_t>(type & 0xFF)) ^ (place << 24);
                auto it = std::ranges::find(g_markers, key, &Marker::key);
                if (it == g_markers.end()) {
                    g_markers.push_back({ key, {}, type, 0, now });
                    it = std::prev(g_markers.end());
                    static int s_said = 0;
                    if (s_said++ < 20) REX::INFO("quest markers: a type {} marker at ({:.1f} {:.1f} {:.1f}), {:.1f} m off", type, a_marker->markerLocation.x, a_marker->markerLocation.y,
                        a_marker->markerLocation.z, std::sqrt(std::max(a_marker->distanceToPlayerSq, 0.0f)) / math::kUnitsPerMetre);
                }
                it->at = { a_marker->markerLocation.x, a_marker->markerLocation.y, a_marker->markerLocation.z };
                it->type = type;
                it->distanceSq = a_marker->distanceToPlayerSq;
                it->seen = now;
            }
            return s.questMarkersHideGame ? false : onShow;
        }

        // The marker's picture with its mips, each level drawn from Chevron at its own size, so it stays clean small. White: the HUD's colour
        // comes as a tint.
        ID3D11Texture2D* Picture(ID3D11DeviceContext* a_ctx)
        {
            if (g_picture || g_pictureFailed) return g_picture;
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) { g_pictureFailed = true; return nullptr; }
            std::vector<std::vector<std::uint32_t>> levels;
            std::vector<D3D11_SUBRESOURCE_DATA> data;
            for (std::uint32_t size = kPictureSize; size >= 1; size /= 2) {
                auto& px = levels.emplace_back(static_cast<std::size_t>(size) * size);
                const float soft = 1.5f / static_cast<float>(size);
                for (std::uint32_t y = 0; y < size; ++y)
                    for (std::uint32_t x = 0; x < size; ++x) {
                        const float a = Chevron((static_cast<float>(x) + 0.5f) / static_cast<float>(size), (static_cast<float>(y) + 0.5f) / static_cast<float>(size), 0.14f, soft);
                        px[static_cast<std::size_t>(y) * size + x] = 0x00FFFFFFu | (static_cast<std::uint32_t>(std::lround(std::clamp(a, 0.0f, 1.0f) * 255.0f)) << 24);
                    }
                if (size == 1) break;
            }
            for (std::size_t i = 0; i < levels.size(); ++i) data.push_back({ levels[i].data(), static_cast<UINT>((kPictureSize >> i) * 4), 0 });
            D3D11_TEXTURE2D_DESC d{};
            d.Width = d.Height = kPictureSize;
            d.MipLevels = static_cast<UINT>(levels.size());
            d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_IMMUTABLE;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(device->CreateTexture2D(&d, data.data(), &g_picture))) { g_picture = nullptr; g_pictureFailed = true; REX::WARN("quest markers: can't make the marker's picture"); }
            device->Release();
            return g_picture;
        }

        // The HUD's colour as the game's Display settings have it, 0 to 1.
        const float* HudColour()
        {
            static float colour[4]{ 18 / 255.0f, 1.0f, 21 / 255.0f, 1.0f };   // the game's defaults, if a setting isn't found
            static RE::Setting* const rgb[3]{ RE::GetINISetting("iHUDColorR:Interface"), RE::GetINISetting("iHUDColorG:Interface"), RE::GetINISetting("iHUDColorB:Interface") };
            for (int i = 0; i < 3; ++i)
                if (rgb[i] && rgb[i]->GetType() == RE::Setting::SETTING_TYPE::kInt) colour[i] = std::clamp(static_cast<float>(rgb[i]->GetInt()) / 255.0f, 0.0f, 1.0f);
            return colour;
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.questMarkersEnabled) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("quest markers: the HUD markers' update is only known for 1.11.240; the HUD keeps its own floating markers");
            return;
        }
        g_types = TypesOf(s.questMarkerTypes);
        const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2220476 } }.address() + 0x51a;
        const auto target = REL::Relocation<std::uintptr_t>{ REL::ID{ 2220506 } }.address();
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(site);
        const auto called = site + 5 + *reinterpret_cast<const std::int32_t*>(bytes + 1);
        if (bytes[0] != 0xE8 || called != target) {
            REX::WARN("quest markers: the markers' call isn't where expected ({:#x} calls {:#x}, not {:#x}); the HUD keeps its own", site, called, target);
            return;
        }
        static REL::THook<ProjectFn> hook{ "HUD markers' placing", REL::ID{ 2220476 }, 0x51a, &HookedProject };
        g_hook = &hook;
        hook.Init();
        REX::INFO("quest markers: in the world, types {}, {} degrees, at most {} m, the HUD's own {}: {}", s.questMarkerTypes, s.questMarkerDegrees, s.questMarkerMaxMetres,
            s.questMarkersHideGame ? "left out" : "kept", hook.Enable() ? "installed" : "FAILED");
    }

    // The HUD's update hands over type 1 and 2 only: the marker you set on the map never comes (run mkr1), as it floats only on the
    // compass. Its reference is the player's (CommonLibF4's PlayerCharacter::playerMapMarker, +0xBC4), the handle the Pip-Boy's map
    // reads for HasSetPlayerMarker (0x140ad8674 compares [player+0xBC4] with the invalid handle) and the compass's update 2225553
    // resolves. Kept as the HUD's own type 3 would be, keyed by its handle, while its cell's worldspace is the player's; from an interior
    // the way out to it (the TeleportPath at +0xBC8) isn't followed yet. Its height is the map's, 0 (mkr2: 7784 under the player in
    // Sanctuary, so it floated 18 degrees down), so it's drawn level at the camera's height, a bearing as the compass has it.
    void Update()
    {
        const auto& s = GetSettings();
        if (!s.questMarkersEnabled || !s.questMarkerPlayer || !g_hook || !Drawn(3, g_types)) return;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!player) return;
        const std::uint32_t handle = *reinterpret_cast<const std::uint32_t*>(&player->playerMapMarker);
        static std::uint32_t s_handleWas = 0;
        static int s_said = 0;
        const bool changed = handle != s_handleWas;
        s_handleWas = handle;
        if (!handle) { if (changed && s_said++ < 40) REX::INFO("quest markers: your map marker is cleared"); return; }
        const auto ref = player->playerMapMarker.get();
        if (!ref) { if (changed && s_said++ < 40) REX::INFO("quest markers: your map marker's handle {:08X} has no reference", handle); return; }
        const auto* const at = ref->GetParentCell();
        const auto* const here = player->GetParentCell();
        const bool sameWorld = at && here && at->IsExterior() && here->IsExterior() && at->worldSpace == here->worldSpace;
        const RE::NiPoint3 p = ref->data.location;
        if (changed && s_said++ < 40)
            REX::INFO("quest markers: your map marker {:08X} at ({:.0f} {:.0f} {:.0f}), the player at ({:.0f} {:.0f} {:.0f}), {:.1f} m off{}", ref->GetFormID(), p.x, p.y, p.z,
                player->data.location.x, player->data.location.y, player->data.location.z, p.GetDistance(player->data.location) / math::kUnitsPerMetre,
                sameWorld ? "" : ": not in the player's worldspace, so not drawn");
        if (!sameWorld) return;
        float level = player->data.location.z;
        if (auto* const camera = RE::PlayerCamera::GetSingleton(); camera && camera->cameraRoot) level = camera->cameraRoot->world.translate.z;
        if (changed && s_said < 40) REX::INFO("quest markers: your map marker drawn level, at the camera's height {:.0f}", level);
        std::scoped_lock l(g_mutex);
        const std::uint64_t key = static_cast<std::uint64_t>(handle) << 8 | 3;
        auto it = std::ranges::find(g_markers, key, &Marker::key);
        if (it == g_markers.end()) { g_markers.push_back({ key, {}, 3, 0, {} }); it = std::prev(g_markers.end()); }
        it->at = { p.x, p.y, level };
        it->type = 3;
        it->distanceSq = p.GetSquaredDistance(player->data.location);
        it->seen = std::chrono::steady_clock::now();
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        const auto& s = GetSettings();
        auto* hs = GetHeadset();
        if (!s.questMarkersEnabled || !g_hook || !hs || !a_ctx || !a_eye || !a_frame.head.valid) return;
        std::vector<Marker> markers;
        {
            std::scoped_lock l(g_mutex);
            const auto now = std::chrono::steady_clock::now();
            std::erase_if(g_markers, [&](const Marker& a_m) { return std::chrono::duration<float>(now - a_m.seen).count() > kSecondsKept; });
            markers = g_markers;
        }
        if (markers.empty()) return;
        auto* picture = Picture(a_ctx);
        if (!picture) return;
        const auto& e = hs->Eye(a_eyeIndex);
        const math::Vec3 headPos{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
        math::Mat3 headRot;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) headRot.m[r][c] = a_frame.head.rot[r][c];
        const float* tint = HudColour();
        static std::size_t s_drawnWas = 99;
        std::size_t drawn = 0;
        for (const auto& marker : markers) {
            math::Vec3 track;
            if (!hands::TrackFromWorld(math::Add(marker.at, math::Vec3{ 0, 0, s.questMarkerRaise }), track)) continue;
            ui::PanelPose pose;
            if (!Billboard(headPos, track, s.questMarkerMaxMetres, s.questMarkerDegrees, pose)) continue;
            math::Vec3 corners[4];
            float clip[4][4];
            ui::PanelCorners(pose, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            if (blit::DrawQuad(a_ctx, picture, a_eye, clip, true, false, nullptr, s.questMarkerAlpha, false, tint)) ++drawn;
        }
        if (a_eyeIndex == 0 && drawn != s_drawnWas) {
            s_drawnWas = drawn;
            static int s_said = 0;
            if (s_said++ < 40) REX::INFO("quest markers: {} drawn", drawn);
        }
    }
}
