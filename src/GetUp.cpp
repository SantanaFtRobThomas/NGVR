// GetUp.cpp - [Melee] bGetUpOnGround. See GetUp.h and GetUpLogic.h.
//
// kgu1 (batch-1891, Sanctuary's road, the game's own pushactoraway): the root followed the ragdoll 13 units over the road while it lay
// (knock state 1); the frame the state went to 5 it dropped 68 units, 55 under the road, and stayed there through 5 (0.5 s), then climbed
// back as 6 played (2.5 s): the body out of sight, then rising out of the road (the window stills kgs3, and kgs5 with no plugin ticked).
// On the test cell's thin floor it stayed under for seconds (kgs2). Here, in 5, 6 and 8 a root more than 2 units under the ground under
// it is put on the ground, by the actor's own SetPosition with its character controller, so the game's climb has nothing left to do.
// Why it's under (kgu4): in state 5 the game puts the character controller's centre, 64 units over its foot, where the ragdoll lies
// (7.7 units up), every frame; the root is the controller's foot, so 56 under. From state 6 the controller is its own and stays where
// it was last put.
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
            bool          lain = false;       // seen lying in this knock
            float         lay = 0;            // the root's height the last frame it lay
            float         normalSince = -1;   // back to knock state 0 at, or -1
            int           lifts = 0;          // frames it was put on the ground in this knock
            float         most = 0;           // the most it was under the ground when put on it
        };

        std::unordered_map<std::uint32_t, Watched> g_watched;
        constexpr float kAfterSeconds = 1.0f;      // forgotten this long after it's back to normal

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
                    // In state 5 the game sets the root again each frame, after its 3D's update; SetPosition moves the 3D's local but
                    // not its world (kgu4: the world stayed 56 under), so the body would be drawn there for that frame. Its world and the
                    // skeleton's under it are made again from the locals (kgu5: adding the lift to the local as well put it 56 over).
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
                w = Watched{ knock };   // knocked again
            }
        }
    }

    void OnLoadStarting()
    {
        g_watched.clear();
    }
}
