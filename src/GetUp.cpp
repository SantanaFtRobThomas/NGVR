// in state 5 the game puts the controller's centre, 64 over its foot, on the ragdoll: the root sinks under
#include "GetUp.h"
#include "Config.h"
#include "GetUpLogic.h"
#include "Rays.h"

#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>

namespace ngvr::getup
{
    namespace
    {
        struct Watched
        {
            std::uint32_t knock = 0;
            bool          lain = false;
            float         lay = 0;
            float         normalSince = -1;
            int           lifts = 0;
            float         most = 0;
        };

        std::unordered_map<std::uint32_t, Watched> g_watched;
        constexpr float kAfterSeconds = 1.0f;

        float Now()
        {
            static const auto start = std::chrono::steady_clock::now();
            return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.getUpOnGround && !s.meleeLog) {
            g_watched.clear();
            return;
        }
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const lists = RE::ProcessLists::GetSingleton();
        if (!player || !lists) return;
        const float now = Now();
        for (const auto& h : lists->highActorHandles) {
            const auto ptr = h.get();
            auto* const actor = ptr.get();
            if (!actor || actor == player || actor->IsDead(false)) continue;
            const auto form = actor->GetFormID();
            const std::uint32_t knock = static_cast<std::uint32_t>(actor->knockState);
            auto it = g_watched.find(form);
            if (it == g_watched.end()) {
                if (knock == 0) continue;
                it = g_watched.emplace(form, Watched{}).first;
            }
            auto& w = it->second;
            const auto at = actor->data.location;
            if (knock != w.knock && s.meleeLog)
                REX::INFO("get up: {:08X} knock state {} to {}, its root at ({:.0f} {:.0f} {:.1f})", form, w.knock, knock, at.x, at.y, at.z);
            w.knock = knock;
            if (Lying(knock)) {
                w.lain = true;
                w.lay = at.z;
            } else if (GettingUp(knock)) {
                const auto hit = rays::Cast({ at.x, at.y, RayFrom(at.z, w.lain, w.lay) }, { at.x, at.y, at.z - 100.0f }, rays::kPath);
                if (hit.hit && Lifts(knock, at.z, hit.point.z) && s.getUpOnGround) {
                    const float under = hit.point.z - at.z;
                    if (s.meleeLog && w.lifts == 0)
                        REX::INFO("get up: {:08X} in knock state {} has its root {:.1f} units under the ground (layer {}): put on it ([Melee] bGetUpOnGround)",
                            form, knock, under, hit.layer);
                    w.most = std::max(w.most, under);
                    ++w.lifts;
                    const auto Controller = [&] {
                        auto* const mh = actor->currentProcess ? actor->currentProcess->middleHigh : nullptr;
                        auto* const cc = mh ? mh->charController.get() : nullptr;
                        if (!cc) return std::string("none");
                        RE::hkVector4f p;
                        cc->GetPositionImpl(p, false);
                        return std::format("{:.1f}", p.z / 0.0142875f);
                    };
                    const auto* const root3d = actor->Get3D();
                    const std::string before = s.meleeLog && w.lifts == 1
                        ? std::format("root {:.1f}, 3D {:.1f}, controller {}", at.z, root3d ? root3d->world.translate.z : 0.0f, Controller()) : std::string();
                    actor->SetPosition(RE::NiPoint3{ at.x, at.y, hit.point.z }, true);
                    // the game's SetPosition moves the 3D's local, not its world; lifting the local too put the body 56 over
                    if (auto* const root = actor->Get3D(); root && std::abs(hit.point.z - root->world.translate.z) > 0.5f) {
                        RE::NiUpdateData data;
                        root->UpdateDownwardPass(data, 0);
                    }
                    if (!before.empty())
                        REX::INFO("get up: {:08X} lift {} in state {}: before {}; after root {:.1f}, 3D {:.1f}, controller {}", form, w.lifts, knock, before,
                            actor->data.location.z, root3d ? root3d->world.translate.z : 0.0f, Controller());
                } else if (hit.hit && Lifts(knock, at.z, hit.point.z) && s.meleeLog && w.lifts == 0) {
                    REX::INFO("get up: {:08X} in knock state {} has its root {:.1f} units under the ground (layer {}); bGetUpOnGround is off", form, knock,
                        hit.point.z - at.z, hit.layer);
                    w.lifts = -1;
                }
            }
            if (knock == 0) {
                if (w.normalSince < 0) {
                    w.normalSince = now;
                    if (s.meleeLog && w.lifts > 0)
                        REX::INFO("get up: {:08X} up: put on the ground in {} frames, {:.1f} units under it at most", form, w.lifts, w.most);
                } else if (now - w.normalSince > kAfterSeconds) {
                    g_watched.erase(it);
                }
            } else if (w.normalSince >= 0) {
                w = Watched{ knock };
            }
        }
    }

    void OnLoadStarting()
    {
        g_watched.clear();
    }
}
