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
#include "CallSite.h"
#include "PoseMath.h"
#include "Config.h"
#include "Hands.h"
#include "Panel.h"
#include "QuestMarkersLogic.h"

#include <d3d11.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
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
        // The chevron, bEnemyDiamond's diamond, and the marker you set on the map's chevron with its own stroke
        // ([QuestMarkers] fPlayerMarkerStroke).
        // [QuestMarkers] bUserShapes: the user's own drawings (MarkerShapes.h) for the quest markers and the one you set on the map.
        enum Kind { kChevron, kDiamond, kPlayerChevron, kFilledShape, kHollowShape, kKinds };
        ID3D11Texture2D*    g_picture[kKinds]{};
        bool                g_pictureFailed[kKinds]{};
        // The label shown (Choose's, on the render thread), [QuestMarkers] bPlayerMarkerLabel's for the marker you set (Update's), and
        // bQuestLabels' names of the quest markers' targets (Update's), by marker key.
        Label               g_label;
        bool                g_labelOn = false;
        Label               g_playerLabel;
        bool                g_playerLabelOn = false;
        struct Named
        {
            std::uint64_t key = 0;
            std::string   name;
        };
        std::vector<Named>  g_named;
        std::unordered_map<std::uint64_t, std::uint32_t> g_targets;   // a HUD marker's key, its target's handle (none for no target)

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
                if (handle) g_targets[key] = handle;
                it->type = type;
                it->distanceSq = a_marker->distanceToPlayerSq;
                it->seen = now;
            }
            return s.questMarkersHideGame ? false : onShow;
        }

        // The marker's picture with its mips, each level drawn from Chevron (kDiamond: Diamond) at its own size, so it stays clean small.
        // White: the colour comes as a tint. kPlayerChevron's stroke is [QuestMarkers] fPlayerMarkerStroke, as first drawn.
        ID3D11Texture2D* Picture(ID3D11DeviceContext* a_ctx, Kind a_kind)
        {
            auto*& picture = g_picture[a_kind];
            bool& failed = g_pictureFailed[a_kind];
            const bool diamond = a_kind == kDiamond;
            const float stroke = a_kind == kPlayerChevron ? GetSettings().questMarkerPlayerStroke : 0.14f;
            if (picture || failed) return picture;
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) { failed = true; return nullptr; }
            std::vector<std::vector<std::uint32_t>> levels;
            std::vector<D3D11_SUBRESOURCE_DATA> data;
            for (std::uint32_t size = kPictureSize; size >= 1; size /= 2) {
                auto& px = levels.emplace_back(static_cast<std::size_t>(size) * size);
                const float soft = 1.5f / static_cast<float>(size);
                for (std::uint32_t y = 0; y < size; ++y)
                    for (std::uint32_t x = 0; x < size; ++x) {
                        const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(size), v = (static_cast<float>(y) + 0.5f) / static_cast<float>(size);
                        const float a = a_kind == kFilledShape ? Shape(markers::kFilledMarkerPoints.data(), markers::kFilledMarkerContours.data(), static_cast<int>(markers::kFilledMarkerContours.size()), u, v, soft)
                                        // The hollow drawing's own outline, 1 unit in 36, is under a pixel at 2 degrees (mku1): its outer
                                        // edge with a band fPlayerMarkerStroke wide inside it, as the chevron's.
                                        : a_kind == kHollowShape ? Shape(markers::kHollowMarkerPoints.data(), markers::kHollowMarkerContours.data(), 1, u, v, soft, GetSettings().questMarkerPlayerStroke)
                                        : diamond ? Diamond(u, v, stroke, soft) : Chevron(u, v, stroke, soft);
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
            if (FAILED(device->CreateTexture2D(&d, data.data(), &picture))) { picture = nullptr; failed = true; REX::WARN("quest markers: can't make the marker's picture"); }
            device->Release();
            return picture;
        }

    }

    namespace
    {
        // [QuestMarkers] bQuestLabels, on the game's side: the names of the targets of the markers of sQuestLabelTypes the HUD hands over
        // (a quest's target: Codsworth at Sanctuary's start, hnm1), each looked up once, as the reference's display name. A target
        // without one (an X marker) has none and no label.
        void NameTargets(const Settings& a_s)
        {
            static std::unordered_map<std::uint64_t, std::string> s_names;
            static std::string s_typesFrom;
            static std::vector<int> s_types;
            if (!a_s.questMarkerQuestLabels) {
                std::scoped_lock l(g_mutex);
                g_named.clear();
                return;
            }
            if (s_typesFrom != a_s.questMarkerQuestLabelTypes) { s_typesFrom = a_s.questMarkerQuestLabelTypes; s_types = TypesOf(s_typesFrom); }
            std::vector<std::pair<std::uint64_t, std::uint32_t>> live;
            {
                std::scoped_lock l(g_mutex);
                const auto now = std::chrono::steady_clock::now();
                for (const auto& m : g_markers) {
                    if (!Drawn(m.type, s_types) || std::chrono::duration<float>(now - m.seen).count() > kSecondsKept) continue;
                    const auto t = g_targets.find(m.key);
                    if (t != g_targets.end()) live.emplace_back(m.key, t->second);
                }
                std::erase_if(g_targets, [&](const auto& a_t) { return std::ranges::none_of(g_markers, [&](const Marker& a_m) { return a_m.key == a_t.first; }); });
            }
            static int s_said = 0;
            std::vector<Named> named;
            for (const auto& [key, handle] : live) {
                auto it = s_names.find(key);
                if (it == s_names.end()) {
                    RE::ObjectRefHandle h;
                    static_assert(sizeof h == sizeof handle);
                    std::memcpy(&h, &handle, sizeof handle);
                    const auto ref = h.get();
                    const char* full = ref ? ref->GetDisplayFullName() : nullptr;
                    it = s_names.emplace(key, full ? std::string(full) : std::string()).first;
                    if (s_said++ < 40)
                        REX::INFO("quest markers: a type {} marker's target {:08X}{} ([QuestMarkers] bQuestLabels)", key & 0xFF, ref ? ref->GetFormID() : 0u,
                            it->second.empty() ? std::string(" has no name: no label") : std::format(" is '{}'", it->second));
                }
                if (!it->second.empty()) named.push_back({ key, it->second });
            }
            std::erase_if(s_names, [&](const auto& a_n) { return std::ranges::none_of(live, [&](const auto& a_l) { return a_l.first == a_n.first; }); });
            std::scoped_lock l(g_mutex);
            g_named = std::move(named);
        }

        // Render thread, once a frame: which label shows. The named quest marker nearest the view's middle, within fQuestLabelDegrees;
        // else the marker you set on the map's, while it has one.
        void Choose(const Settings& a_s, const math::Vec3& a_headPos, const math::Mat3& a_headRot, const std::vector<Marker>& a_markers)
        {
            std::vector<Named> named;
            Label player;
            bool playerOn = false;
            {
                std::scoped_lock l(g_mutex);
                named = g_named;
                player = g_playerLabel;
                playerOn = g_playerLabelOn;
            }
            Label pick;
            bool on = false;
            float best = a_s.questMarkerQuestLabelDegrees;
            for (const auto& n : named) {
                const auto it = std::ranges::find(a_markers, n.key, &Marker::key);
                math::Vec3 track;
                if (it == a_markers.end() || !hands::TrackFromWorld(math::Add(it->at, math::Vec3{ 0, 0, a_s.questMarkerRaise }), track)) continue;
                const float off = GazeDegrees(a_headPos, a_headRot, track);
                if (!(off <= best)) continue;
                best = off;
                pick = Label{};
                pick.name = n.name;
                pick.key = n.key;
                if (a_s.questMarkerQuestLabelDistance) pick.distance = DistanceText(std::sqrt(std::max(it->distanceSq, 0.0f)) / math::kUnitsPerMetre);
                on = true;
            }
            if (!on && playerOn && std::ranges::find(a_markers, player.key, &Marker::key) != a_markers.end()) {
                pick = player;
                on = true;
            }
            std::scoped_lock l(g_mutex);
            if (on && (!g_labelOn || pick.key != g_label.key || pick.name != g_label.name || pick.distance != g_label.distance)) {
                static int s_said = 0;
                if ((!g_labelOn || pick.key != g_label.key || pick.name != g_label.name) && s_said++ < 60)
                    REX::INFO("quest markers: the label now '{}' {}, under the {} ([QuestMarkers] {})", pick.name, pick.distance,
                        (pick.key & 0xFF) == 3 && pick.key == player.key ? "marker you set on the map" : std::format("type {} marker looked at, {:.1f} degrees off", pick.key & 0xFF, best),
                        pick.key == player.key ? "bPlayerMarkerLabel" : "bQuestLabels");
                pick.serial = g_label.serial + 1;
                g_label = std::move(pick);
            }
            g_labelOn = on;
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
        if (!callsite::Is(site, target)) {
            REX::WARN("quest markers: the markers' call isn't where expected ({:#x} calls {:#x}, not {:#x}); the HUD keeps its own", site, callsite::Target(site), target);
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
    // [QuestMarkers] bPlayerMarkerPlace: the place a marker at a_at in a_world is at, as the map names places: the nearest map marker the
    // map shows (visible, not hidden), on the ground (the marker's height is the map's 0), within fPlayerMarkerPlaceMetres; its name
    // the map's. Map markers are persistent, in the worldspace's persistent cell, so every one is there wherever the player is. Not
    // the locations' own world markers: most aren't persistent, and only those near the player were loaded (mkp6: 2 of 238 in the
    // Commonwealth). Not a_skip, the player's own marker. Empty for none. a_nearest says the nearest at any distance, for the log.
    // FO4VR names it no better: its exe only registers sPlayerSetMarkerName ("Custom Destination", 0x1437573e8 in 1.2.72) and never
    // reads it by its address.
    std::string PlaceName(const RE::TESWorldSpace* a_world, const RE::NiPoint3& a_at, float a_metres, const RE::TESObjectREFR* a_skip, std::string& a_nearest)
    {
        a_nearest.clear();
        auto* const cell = a_world ? a_world->persistentCell : nullptr;
        if (!cell) return {};
        // How many get past each test, and the three nearest, for the log.
        int refs = 0, markers = 0, shown = 0;
        std::vector<std::pair<float, std::string>> found;
        cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
            ++refs;
            if (!a_ref || a_ref == a_skip || !a_ref->extraList) return RE::BSContainer::ForEachResult::kContinue;
            const auto* const extra = a_ref->extraList->GetByType<RE::ExtraMapMarker>();
            const auto* const data = extra ? extra->mapMarkerData : nullptr;
            if (!data) return RE::BSContainer::ForEachResult::kContinue;
            ++markers;
            const char* const name = data->fullName.c_str();
            if (!data->IsVisible() || data->IsHidden() || !name || !*name) return RE::BSContainer::ForEachResult::kContinue;
            ++shown;
            found.emplace_back(FlatMetres(a_at.x, a_at.y, a_ref->data.location.x, a_ref->data.location.y, math::kUnitsPerMetre), std::string(name));
            return RE::BSContainer::ForEachResult::kContinue;
        });
        std::ranges::sort(found, {}, &std::pair<float, std::string>::first);
        std::string three;
        for (std::size_t i = 0; i < found.size() && i < 3; ++i) three += std::format("{}{} {:.0f} m", i ? ", " : "", found[i].second, found[i].first);
        REX::INFO("quest markers: places for ({:.0f} {:.0f}): {} persistent references, {} map markers, {} on the map with a name; nearest {} ([QuestMarkers] bPlayerMarkerPlace)",
            a_at.x, a_at.y, refs, markers, shown, three.empty() ? "none" : three);
        if (found.empty()) return {};
        a_nearest = std::format("{} {:.0f} m off", found.front().second, found.front().first);
        return found.front().first <= a_metres ? found.front().second : std::string();
    }

    void Update()
    {
        const auto& s = GetSettings();
        NameTargets(s);
        const auto labelOff = [] { std::scoped_lock l(g_mutex); g_playerLabelOn = false; };
        if (!s.questMarkersEnabled || !s.questMarkerPlayer || !g_hook || !Drawn(3, g_types)) { labelOff(); return; }
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!player) { labelOff(); return; }
        std::uint32_t handle = *reinterpret_cast<const std::uint32_t*>(&player->playerMapMarker);
        // [Debug] sFakePlayerMarker: with none set on the map, one taken to be at that point, where the player is.
        float fake[2]{ 0, 0 };
        const bool faked = !handle && !s.fakePlayerMarker.empty() && std::sscanf(s.fakePlayerMarker.c_str(), "%f , %f", &fake[0], &fake[1]) == 2;
        if (faked) handle = 0xFFFFFFu;
        static std::uint32_t s_handleWas = 0;
        static int s_said = 0;
        const bool changed = handle != s_handleWas;
        s_handleWas = handle;
        if (!handle) { labelOff(); if (changed && s_said++ < 40) REX::INFO("quest markers: your map marker is cleared"); return; }
        const auto ref = faked ? RE::NiPointer<RE::TESObjectREFR>{} : player->playerMapMarker.get();
        if (!ref && !faked) { labelOff(); if (changed && s_said++ < 40) REX::INFO("quest markers: your map marker's handle {:08X} has no reference", handle); return; }
        const auto* const at = ref ? ref->GetParentCell() : nullptr;
        const auto* const here = player->GetParentCell();
        const bool sameWorld = faked || (at && here && at->IsExterior() && here->IsExterior() && at->worldSpace == here->worldSpace);
        const RE::NiPoint3 p = faked ? RE::NiPoint3{ fake[0], fake[1], 0 } : ref->data.location;
        if (changed && s_said++ < 40)
            REX::INFO("quest markers: your map marker {:08X}{} at ({:.0f} {:.0f} {:.0f}), the player at ({:.0f} {:.0f} {:.0f}), {:.1f} m off{}", ref ? ref->GetFormID() : 0u,
                faked ? " ([Debug] sFakePlayerMarker)" : "", p.x, p.y, p.z, player->data.location.x, player->data.location.y, player->data.location.z,
                p.GetDistance(player->data.location) / math::kUnitsPerMetre, sameWorld ? "" : ": not in the player's worldspace, so not drawn");
        if (!sameWorld) { labelOff(); return; }
        float level = player->data.location.z;
        if (auto* const camera = RE::PlayerCamera::GetSingleton(); camera && camera->cameraRoot) level = camera->cameraRoot->world.translate.z;
        if (changed && s_said < 40) REX::INFO("quest markers: your map marker drawn level, at the camera's height {:.0f}", level);
        // The place again when the marker moves too: the game moves its one marker ref about, so the handle may stay the same.
        static std::string s_place;
        static RE::NiPoint3 s_placeAt{};
        if (changed || std::abs(p.x - s_placeAt.x) > 1.0f || std::abs(p.y - s_placeAt.y) > 1.0f) {
            s_placeAt = p;
            std::string nearest;
            const auto* const world = faked ? (here ? here->worldSpace : nullptr) : (at ? at->worldSpace : nullptr);
            s_place = s.questMarkerPlayerPlace ? PlaceName(world, p, s.questMarkerPlayerPlaceMetres, ref.get(), nearest) : std::string();
            if (s.questMarkerPlayerPlace && s_said++ < 40)
                REX::INFO("quest markers: your map marker at ({:.0f} {:.0f}){}: place '{}'{}, the nearest named place {} ([QuestMarkers] bPlayerMarkerPlace)", p.x, p.y,
                    changed ? "" : ", moved", s_place, s_place.empty() ? ": none near, so sPlayerMarkerName" : "", nearest.empty() ? "none" : nearest);
        }
        std::scoped_lock l(g_mutex);
        const std::uint64_t key = static_cast<std::uint64_t>(handle) << 8 | 3;
        auto it = std::ranges::find(g_markers, key, &Marker::key);
        if (it == g_markers.end()) { g_markers.push_back({ key, {}, 3, 0, {} }); it = std::prev(g_markers.end()); }
        it->at = { p.x, p.y, level };
        it->type = 3;
        it->distanceSq = p.GetSquaredDistance(player->data.location);
        it->seen = std::chrono::steady_clock::now();
        // [QuestMarkers] bPlayerMarkerLabel: the name, and how far on the ground (the marker has no height), in steps. With
        // bPlayerMarkerPlaceOnly, none unless it's on a named place.
        if (s.questMarkerPlayerLabel && !(s.questMarkerPlayerPlaceOnly && s_place.empty())) {
            Label now;
            now.name = s_place.empty() ? s.questMarkerPlayerName : s_place;
            now.key = key;
            if (s.questMarkerPlayerDistance) now.distance = DistanceText(FlatMetres(player->data.location.x, player->data.location.y, p.x, p.y, math::kUnitsPerMetre));
            if (!g_playerLabelOn || now.name != g_playerLabel.name || now.distance != g_playerLabel.distance) {
                now.serial = g_playerLabel.serial + 1;
                if (!g_playerLabelOn || now.name != g_playerLabel.name)
                    REX::INFO("quest markers: your map marker's label '{}' {} ([QuestMarkers] bPlayerMarkerLabel)", now.name, now.distance);
                g_playerLabel = std::move(now);
            }
            g_playerLabelOn = true;
        } else {
            static bool s_offSaid = false;
            if (s.questMarkerPlayerLabel && !s_offSaid && g_playerLabelOn) {
                s_offSaid = true;
                REX::INFO("quest markers: your map marker isn't on a named place: no label ([QuestMarkers] bPlayerMarkerPlaceOnly)");
            }
            g_playerLabelOn = false;
        }
    }

    bool CurrentLabel(Label& a_out)
    {
        std::scoped_lock l(g_mutex);
        if (!g_labelOn) return false;
        const auto now = std::chrono::steady_clock::now();
        const auto it = std::ranges::find(g_markers, g_label.key, &Marker::key);
        if (it == g_markers.end() || std::chrono::duration<float>(now - it->seen).count() > kSecondsKept) return false;
        a_out = g_label;
        return true;
    }

    bool LabelPose(const Frame& a_frame, float a_aspect, float a_lines, ui::PanelPose& a_out)
    {
        const auto& s = GetSettings();
        if (!s.questMarkersEnabled || !g_hook || !a_frame.head.valid || !(a_aspect > 0) || !(a_lines > 0)) return false;
        math::Vec3 at;
        {
            std::scoped_lock l(g_mutex);
            if (!g_labelOn) return false;
            const auto it = std::ranges::find(g_markers, g_label.key, &Marker::key);
            if (it == g_markers.end()) return false;
            at = it->at;
        }
        math::Vec3 track;
        if (!hands::TrackFromWorld(math::Add(at, math::Vec3{ 0, 0, s.questMarkerRaise }), track)) return false;
        ui::PanelPose marker;
        if (!Billboard(PosOf(a_frame.head), track, s.questMarkerMaxMetres, s.questMarkerDegrees, marker)) return false;
        // The name's line fLabelDegrees high as the eye sees it, at the marker's distance.
        const float shown = math::Length(math::Sub(marker.centre, PosOf(a_frame.head)));
        const float line = 2.0f * shown * std::tan(s.questMarkerLabelDegrees * 0.5f * 3.14159265f / 180.0f);
        a_out = LabelUnder(marker, line * a_lines, a_aspect);
        return std::isfinite(a_out.width) && a_out.width > 0;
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
        const math::Vec3 headPos = PosOf(a_frame.head);
        const math::Mat3 headRot = MatOf(a_frame.head);
        if (a_eyeIndex == 0) Choose(s, headPos, headRot, markers);
        if (markers.empty()) return;
        const auto& e = hs->Eye(a_eyeIndex);
        const float* hudTint = panel::HudShows();
        const float enemyTint[4]{ s.questMarkerEnemyColour[0], s.questMarkerEnemyColour[1], s.questMarkerEnemyColour[2], 1.0f };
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
            const bool enemy = EnemyType(marker.type);
            // The marker you set on the map (Update's, keyed by its handle) has its own stroke: hollow, as the game's own custom marker.
            const bool own = marker.type == 3 && (marker.key & 0xFF) == 3 && (marker.key >> 8) != 0;
            const bool shapes = s.questMarkerUserShapes;   // [QuestMarkers] bUserShapes
            auto* picture = Picture(a_ctx, enemy && s.questMarkerEnemyDiamond ? kDiamond : own ? (shapes ? kHollowShape : kPlayerChevron) : shapes ? kFilledShape : kChevron);
            if (!picture) continue;
            const float* tint = enemy && s.questMarkerEnemyColourSet ? enemyTint : hudTint;
            if (blit::DrawQuad(a_ctx, picture, a_eye, clip, true, false, nullptr, s.questMarkerAlpha, false, tint)) ++drawn;
        }
        if (a_eyeIndex == 0 && drawn != s_drawnWas) {
            s_drawnWas = drawn;
            static int s_said = 0;
            if (s_said++ < 40) REX::INFO("quest markers: {} drawn", drawn);
        }
    }
}
