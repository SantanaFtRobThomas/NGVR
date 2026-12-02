#include "Lockpick.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Forever.h"
#include "Config.h"
#include "Debug.h"
#include "Headset.h"
#include "LockpickLogic.h"
#include "MenuRef.h"
#include "Rays.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

namespace ngvr::lockpick
{
    namespace
    {
        // The menu's fields (0x14106b200 and the handlers it calls).
        constexpr std::ptrdiff_t kPick = 0x188;      // the pick's angle, degrees, 0 straight up, + to the left
        constexpr std::ptrdiff_t kLock = 0x18c;      // the lock's turn, degrees, 0 at rest
        constexpr std::ptrdiff_t kTurning = 0x1b2;   // the lock turned this frame (TurnLock sets it, AdvanceMovie's end clears it)
        constexpr std::ptrdiff_t kSweet = 0x1a0;         // the pick's sweet spot, degrees; then its reach and the part-turn band (TurnLock)
        constexpr std::ptrdiff_t kStrainSound = 0x198;   // the strain's BSSoundHandle (TurnLock with 0 stops it, 0x14106d836)

        constexpr std::uintptr_t kThumbstick = 0x106b3d0;   // the menu's input handler, OnThumbstickEvent (its input vtable's slot 4)
        constexpr std::uintptr_t kRumble = 0x166dea0;       // the game's rumble channel setter (handle, value)
        constexpr std::uintptr_t kLockRumbleCall = 0x106d602;    // the lock turning: channel 0x142f3ac68 to a constant
        constexpr std::uintptr_t kStrainRumbleCall = 0x106cda1;  // the pick's strain: channel 0x142f3ac6c to 1 - its health

        // The bobby pins the player carries (form 0000000A).
        std::uint32_t PinsCarried()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* pin = RE::TESForm::GetFormByID(0x0000000A);
            if (!player || !player->inventoryList || !pin) return 0;
            std::uint64_t count = 0;
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                if (entry.object != pin) continue;
                int stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= 64; stack = stack->nextStack.get()) count += stack->GetCount();
            }
            return static_cast<std::uint32_t>(std::min<std::uint64_t>(count, UINT32_MAX));
        }

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        bool               g_installed = false;
        std::atomic<std::int64_t> g_lastAdvance{ 0 };   // the menu's last frame: open while it's recent
        std::atomic<float> g_lockRumble{ 0 }, g_strainRumble{ 0 };
        std::atomic<std::int64_t> g_lockRumbleAt{ 0 }, g_strainRumbleAt{ 0 };
        bool  g_gripDown[2]{};
        bool  g_gripSeen[2]{};
        float g_loggedPick = 1e9f, g_loggedLock = 1e9f;
        int   g_loggedTurning = -1;
        int   g_loggedSound = -1;
        bool  g_turned = false;   // NGVR turned the lock on an earlier frame and hasn't let it go since
        // [Lockpick] bWrists: each hand's turn as the menu opened (or as it was first tracked after), the eased pick and turn, the rolls
        // last read (bLog), and the menu's last frame's time
        float g_wristRef[2][3][3]{};
        bool  g_wristRefSet[2]{ false, false };
        float g_wristPick = 0, g_wristTurn = 0, g_twist[2]{ 0, 0 };
        std::int64_t g_wristAt = 0;
        std::uint32_t g_lastPins = 0;   // the bobby pins carried, last seen: they fall by one as a pin breaks
        bool  g_wristWait = false; // [Lockpick] bWristsWaitAfterBreak: a pin broke and the lock hand hasn't rolled back since
        bool  g_pressWait = false; // the same for the trigger or stick: a pin broke while it turned the lock, and it hasn't been let go since
        int   g_pinsBroken = 0;
        std::atomic<bool> g_boxUp{ false };   // a message box over the lock, as its last frame saw

        REL::THookVFT<void(void*, const RE::ThumbstickEvent*)>* g_thumbstick = nullptr;

        // [Lockpick] bWorld: the copies, the game's nodes they follow, and where the menu's scene stands in the world. The game's thread.
        constexpr std::ptrdiff_t kLockModel = 0x168, kPickModel = 0x170, kModelNode = 0x20;
        struct WorldPiece
        {
            RE::NiPointer<RE::NiAVObject> copy;
            RE::NiPointer<RE::NiAVObject> from;   // the game's, held so it can be shown again as the copy goes
            bool                          logged = false;
            std::int64_t                  madeAt = 0;
        };
        WorldPiece                g_worldLock, g_worldPick;
        RE::NiPointer<RE::NiNode> g_worldParent;
        hands::Xform              g_scene;            // the menu's scene in the world
        bool                      g_scenePlaced = false;
        std::atomic<bool>         g_worldShown{ false };
        std::atomic<bool>         g_worldFailed{ false };   // the world's cull never reached a copy: the lock's on the panel
        bool                      g_clearedBG = false, g_clearedPause = false;   // the menu's freeze flags this took off
        // [Lockpick] bSkip: the game's lock and pick culled while a skipped menu was up, and that menu's last frame
        RE::NiPointer<RE::NiAVObject> g_skipHidden[2];
        std::atomic<std::int64_t>     g_lastSkipFrame{ 0 };

        // The flat game stops drawing the world behind this menu (its freeze-frame flags: lkw1's world renders stayed at 2210 the whole
        // time it was up). The flags off, and the UI's counts of menus with them taken back by one, as its close would: the close then
        // finds them off and takes nothing. Each only while it's on, so a second call takes nothing.
        void ClearFreezeFlags(RE::IMenu* a_menu)
        {
            auto* const ui = RE::UI::GetSingleton();
            if (!ui) return;
            if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFrameBackground) && ui->freezeFrameMenuBG > 0) {
                a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFrameBackground);
                --ui->freezeFrameMenuBG;
                g_clearedBG = true;
            }
            if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFramePause) && ui->freezeFramePause > 0) {
                a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFramePause);
                --ui->freezeFramePause;
                g_clearedPause = true;
            }
        }

        RE::NiAVObject* MenuModel(RE::IMenu* a_menu, std::ptrdiff_t a_at)
        {
            auto* const entry = *reinterpret_cast<std::byte**>(reinterpret_cast<std::byte*>(a_menu) + a_at);
            return entry ? *reinterpret_cast<RE::NiAVObject**>(entry + kModelNode) : nullptr;
        }

        // The game's tree's transforms and hidden flags onto the copy's, node for node (the copy is its clone, the same shape). The roots'
        // hidden flags aren't: the game's root is hidden by NGVR, the copy's always shown.
        void Match(const RE::NiAVObject* a_from, RE::NiAVObject* a_to, bool a_root = false)
        {
            if (!a_from || !a_to) return;
            a_to->local = a_from->local;
            if (!a_root && a_to->GetAppCulled() != a_from->GetAppCulled()) a_to->SetAppCulled(a_from->GetAppCulled());
            // The copy's fade as the menu's: the lock's copy was made at fade 0 and the world never brought it up, so nothing of it drew
            // but the pick (lkx1, lkx4: the lock's fade node 0.00, the pick's 1.00, the menu's 1.00).
            if (auto* const ff = const_cast<RE::NiAVObject*>(a_from)->IsFadeNode()) {
                if (auto* const tf = a_to->IsFadeNode()) {
                    tf->currentFade = ff->currentFade;
                    tf->currentDecalFade = ff->currentDecalFade;
                }
            }
            const auto* const f = const_cast<RE::NiAVObject*>(a_from)->IsNode();
            auto* const t = a_to->IsNode();
            if (!f || !t) return;
            const auto n = std::min(f->children.size(), t->children.size());
            for (decltype(f->children.size()) i = 0; i < n; ++i) Match(f->children[i].get(), t->children[i].get());
        }

        bool Under(const RE::NiAVObject* a_root, const RE::NiAVObject* a_obj)
        {
            for (auto* o = a_obj; o; o = o->parent) if (o == a_root) return true;
            return false;
        }

        // [Lockpick] bLog: each mesh of a copy, once: where it's drawn, its bound, hidden or not, and its skin's bones (in the copy, or
        // still the game's in the menu's scene).
        void LogCopy(const RE::NiAVObject* a_root, const RE::NiAVObject* a_obj, int a_depth = 0)
        {
            if (!a_obj || a_depth > 12) return;
            auto* const obj = const_cast<RE::NiAVObject*>(a_obj);
            if (auto* const geo = obj->IsGeometry()) {
                std::string skin = "no skin";
                if (auto* const inst = geo->skinInstance.get()) {
                    int ours = 0, theirs = 0;
                    std::string first;
                    for (auto* bone : inst->bones) {
                        if (!bone) continue;
                        (Under(a_root, bone) ? ours : theirs)++;
                        if (first.empty()) first = std::format("'{}' at ({:.1f} {:.1f} {:.1f})", bone->name.c_str(), bone->world.translate.x, bone->world.translate.y, bone->world.translate.z);
                    }
                    skin = std::format("skin: {} bones in the copy, {} not; the first {}; root {}", ours, theirs, first, inst->rootNode ? (Under(a_root, inst->rootNode) ? "in the copy" : "not in the copy") : "none");
                }
                auto rtti = [](RE::NiObject* a_o) { return a_o ? (a_o->GetRTTI() ? a_o->GetRTTI()->GetName() : "?") : "none"; };
                auto* const shader = static_cast<RE::BSShaderProperty*>(geo->properties[1].get());
                REX::INFO("lockpick: copy mesh '{}' ({}) at ({:.1f} {:.1f} {:.1f}), bound ({:.1f} {:.1f} {:.1f}) r {:.1f}, model bound r {:.1f}{}; {}; alpha {}, shader {}; "
                          "flags {:#x}, renderer data {}; shader flags {:#x} alpha {:.2f} fade node {}{}",
                    obj->name.c_str(), rtti(obj), obj->world.translate.x, obj->world.translate.y, obj->world.translate.z, obj->worldBound.center.x, obj->worldBound.center.y,
                    obj->worldBound.center.z, obj->worldBound.fRadius, geo->modelBound.fRadius, obj->GetAppCulled() ? ", hidden" : "", skin,
                    rtti(geo->properties[0].get()), rtti(geo->properties[1].get()), obj->flags.flags, geo->rendererData ? "yes" : "no",
                    shader ? shader->flags.underlying() : 0ull, shader ? shader->alpha : -1.0f, shader && shader->fadeNode ? shader->fadeNode->name.c_str() : "none",
                    shader && shader->fadeNode ? std::format(" (its fade {:.2f})", shader->fadeNode->currentFade) : std::string());
            }
            if (auto* const node = obj->IsNode())
                for (auto& child : node->children) LogCopy(a_root, child.get(), a_depth + 1);
        }

        // A copy out of the world and the game's own shown again (hidden while the copy stood in for it), in case its menu keeps it
        // for the next lock.
        void PutBack(WorldPiece& a_piece)
        {
            if (a_piece.copy && g_worldParent) g_worldParent->DetachChild(a_piece.copy.get());
            a_piece.copy.reset();
            if (a_piece.from && a_piece.from->GetAppCulled()) a_piece.from->SetAppCulled(false);
            a_piece.from.reset();
            a_piece.logged = false;
        }

        void DropWorld(const char* a_why)
        {
            PutBack(g_worldLock);
            PutBack(g_worldPick);
            g_worldParent.reset();
            g_scenePlaced = false;
            g_worldFailed = false;
            g_clearedBG = g_clearedPause = false;
            if (g_worldShown.exchange(false)) REX::INFO("lockpick: the lock in the world taken away: {} ([Lockpick] bWorld)", a_why);
        }

        // The lock's face, 6 units nearer than its root in the menu's scene once the intro's played (lkx5, 3 s in: 'lock:0' at y 64.1,
        // the root at 70, the pick's node at 64.3; lkw10's 87.2 was the menu's first frame, the lock still flying in).
        constexpr float kFaceBeyondRoot = -5.9f;

        // The menu's scene placed as FO4VR places its lock model (its fLockpickModelX/Y/Z:VRUI 0, 55, -2, under the headset, at
        // fLockModelScale/fLockpickingScale 0.7, with the lock at its fLockPositionY:Interface -10 in it): the scene's origin
        // fWorldAhead ahead of the eyes and fWorldDown below them along where they face (level), its +y away from them and +z up, at
        // fWorldScale, the lock's root moved to fWorldLockDepth along +y in it. The flat game puts the lock at fLockPositionYWide
        // (70) on a wide screen, and the pick and the screwdriver with it (the same root place).
        void PlaceScene(const RE::NiAVObject* a_lock)
        {
            const auto& s = GetSettings();
            auto* const cam = RE::PlayerCamera::GetSingleton();
            auto* const root = cam ? cam->cameraRoot.get() : nullptr;
            if (!root || !a_lock) return;
            // Where the eyes look, level: the heading the headset's forward was laid onto, with the head's turn off that forward (in a
            // menu the heading stays put and the head turns alone).
            float h = ngvr::PlayHeading();
            if (const Frame frame = GetLatestFrame(); frame.head.valid) {
                math::Mat3 hmd;
                std::memcpy(hmd.m, frame.head.rot, sizeof hmd.m);
                h = math::WrapPi(h + math::WrapPi(math::TrackingYaw(hmd) - PlayYaw()));
            }
            const math::Vec3 forward{ std::sin(h), std::cos(h), 0 }, right{ std::cos(h), -std::sin(h), 0 }, up{ 0, 0, 1 };
            const math::Vec3 eyes{ root->world.translate.x, root->world.translate.y, root->world.translate.z };
            const float scale = s.lockpickWorldScale;
            const math::Vec3 lock{ a_lock->local.translate.x, a_lock->local.translate.y, a_lock->local.translate.z };
            // How far past the scene's origin the lock's face stands, along where you face.
            const float faceBeyond = scale * (s.lockpickWorldLockDepth + kFaceBeyondRoot);
            // [Lockpick] fWorldClearance: nearer when what's being picked is closer than the lock's face (lkw7, lkw8: the face 72 units
            // ahead, behind a barricade nearer than that). Rays from the eyes past the face, at its middle and four points round it,
            // the nearest hit taken.
            float ahead = s.lockpickWorldAhead;
            float met = -1;
            if (s.lockpickWorldClearance >= 0) {
                const math::Vec3 level = math::Add(eyes, math::Scale(up, -s.lockpickWorldDown + scale * lock.z));
                const float reach = ahead + faceBeyond + s.lockpickWorldClearance + 5;
                const float side = 8 * scale / 0.7f;   // round the lock's face
                const math::Vec3 offsets[5]{ {}, math::Scale(right, side), math::Scale(right, -side), math::Scale(up, side), math::Scale(up, -side) };
                for (const auto& o : offsets) {
                    const auto hit = rays::Cast(eyes, math::Add(math::Add(level, o), math::Scale(forward, reach)), rays::kSight);
                    if (!hit.hit) continue;
                    const float d = math::Dot(math::Sub(hit.point, eyes), forward);
                    if (d > 0 && (met < 0 || d < met)) met = d;
                }
                if (met >= 0 && met - s.lockpickWorldClearance < ahead + faceBeyond)
                    ahead = std::max(s.lockpickWorldNearest, met - s.lockpickWorldClearance) - faceBeyond;
            }
            const math::Vec3 origin = math::Add(eyes, math::Add(math::Scale(forward, ahead), math::Scale(up, -s.lockpickWorldDown)));
            g_scene.r = math::Mul(math::FromColumns(right, forward, up), hands::FromEulerDegrees(s.lockpickWorldTurn[0], s.lockpickWorldTurn[1], s.lockpickWorldTurn[2]));
            g_scene.s = scale;
            // world(p) = origin + r * scale * (p + shift): the lock's root, and the pick's with it, at fWorldLockDepth along +y.
            const math::Vec3 shift{ 0, s.lockpickWorldLockDepth - lock.y, 0 };
            g_scene.t = math::Add(origin, math::Mul(g_scene.r, math::Scale(shift, scale)));
            g_scenePlaced = true;
            const math::Vec3 face = math::Add(origin, math::Mul(g_scene.r, math::Scale(math::Vec3{ lock.x, s.lockpickWorldLockDepth + kFaceBeyondRoot, lock.z }, scale)));
            REX::INFO("lockpick: the lock's face in the world at ({:.1f} {:.1f} {:.1f}), {:.0f} units ahead of the eyes at ({:.1f} {:.1f} {:.1f}) heading {:.1f}{}; "
                      "the scene {:.0f} ahead, {:.1f} down, scale {:.2f}, the lock's root at depth {:.0f} in it (the game's {:.0f}) ([Lockpick] bWorld)",
                face.x, face.y, face.z, ahead + faceBeyond, eyes.x, eyes.y, eyes.z, math::Deg(h),
                met >= 0 ? std::format(" (something {:.0f} units ahead: fWorldClearance)", met) : std::string(), ahead, s.lockpickWorldDown, scale,
                s.lockpickWorldLockDepth, lock.y);
        }

        void ShowPiece(WorldPiece& a_piece, RE::NiAVObject* a_from, const char* a_what)
        {
            if (!a_from) return;
            if (a_piece.from.get() != a_from || !a_piece.copy) {
                if (a_piece.copy && g_worldParent) g_worldParent->DetachChild(a_piece.copy.get());
                auto* const copy = static_cast<RE::NiAVObject*>(a_from->Clone());
                a_piece.copy = RE::NiPointer<RE::NiAVObject>(copy);
                if (a_piece.from && a_piece.from->GetAppCulled()) a_piece.from->SetAppCulled(false);
                a_piece.from = RE::NiPointer<RE::NiAVObject>(a_from);
                a_piece.madeAt = NowMs();
                if (!copy) { REX::WARN("lockpick: the {} wouldn't copy ([Lockpick] bWorld)", a_what); return; }
                g_worldParent->AttachChild(copy, false);
                REX::INFO("lockpick: the {} '{}' copied into the world: in the menu's scene at ({:.1f} {:.1f} {:.1f}) scale {:.2f}, its bound {:.1f} units across ([Lockpick] bWorld)",
                    a_what, a_from->name.c_str(), a_from->local.translate.x, a_from->local.translate.y, a_from->local.translate.z, a_from->local.scale,
                    a_from->worldBound.fRadius * 2);
            }
            // [Lockpick] bLog: the trees once the menu's intro has played (its first frame has the pick and the screwdriver where they fly
            // in from: lkw10's tree log at the open had the pick 22 units ahead, the stills' disparity had it at the lock).
            const bool fresh = a_piece.from.get() == a_from && !a_piece.logged && NowMs() - a_piece.madeAt > 3000;
            if (fresh && GetSettings().lockpickLog) {
                // What the world left on the copy's root since the last frame, before it's matched again.
                auto root = [](const char* a_which, RE::NiAVObject* a_o) {
                    auto* const fade = a_o->IsFadeNode();
                    REX::INFO("lockpick: {} root '{}' flags {:#x}{}", a_which, a_o->name.c_str(), a_o->flags.flags,
                        fade ? std::format(", fade {:.2f} decal {:.2f}, near {:.0f} far {:.0f} (squared), bound {:.1f}, since update {:.2f}, frame {}, max alpha {:.2f}",
                                   fade->currentFade, fade->currentDecalFade, fade->nearDistSqr, fade->farDistSqr, fade->boundRadius, fade->timeSinceUpdate,
                                   fade->frameCounter, fade->previousMaxA) : std::string());
                };
                root("the copy's", a_piece.copy.get());
                root("the game's", a_from);
            }
            Match(a_from, a_piece.copy.get(), true);
            if (a_piece.copy->GetAppCulled()) a_piece.copy->SetAppCulled(false);
            // The menu draws its own lock into the UI's layer, which goes over the world with the HUD while the panel's away: the same
            // picture in both eyes, at no depth (lkw6: the lock's pixels the same in each eye with [Stereo] bBorrowRightEye off, the sky
            // 92 px apart). Hidden in the menu's scene, so only the world's copy shows. If the world's cull hasn't reached the copy half
            // a second on (its fade node's frame count still 0, as lkx6's never drawn copy had), the lock goes back on the panel, as
            // without bWorld, so there's always a lock (AfterAdvance).
            if (!g_worldFailed && NowMs() - a_piece.madeAt > 500) {
                if (auto* const fade = a_piece.copy->IsFadeNode(); fade && fade->frameCounter == 0) {
                    g_worldFailed = true;
                    REX::WARN("lockpick: the world never drew the {}'s copy: the lock back on the panel ([Lockpick] bWorld)", a_what);
                }
            }
            if (!a_from->GetAppCulled()) a_from->SetAppCulled(true);
            // Its place in the world: the menu's scene placed, then where the game has it in that scene.
            const hands::Xform parentWorld = hands::ToXform(g_worldParent->world);
            const hands::Xform world = hands::Compose(g_scene, hands::ToXform(a_from->local));
            hands::FromXform(hands::Compose(hands::Inverse(parentWorld), world), a_piece.copy->local);
            RE::NiUpdateData data;
            a_piece.copy->UpdateDownwardPass(data, 0);
            if (fresh && GetSettings().lockpickLog) {
                a_piece.logged = true;
                LogCopy(a_piece.copy.get(), a_piece.copy.get());
                REX::INFO("lockpick: the game's {} in the menu's scene:", a_what);
                LogCopy(a_from, a_from);
                for (auto* o = static_cast<RE::NiAVObject*>(a_from); o; o = o->parent) {
                    const auto& r = o->local.rotate.entry;
                    REX::INFO("lockpick:   up the tree '{}' ({}): local ({:.1f} {:.1f} {:.1f}) scale {:.2f} rows ({:.2f} {:.2f} {:.2f})({:.2f} {:.2f} {:.2f})({:.2f} {:.2f} {:.2f}); world ({:.1f} {:.1f} {:.1f})",
                        o->name.c_str(), o->GetRTTI() ? o->GetRTTI()->GetName() : "?", o->local.translate.x, o->local.translate.y, o->local.translate.z, o->local.scale,
                        r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], r[2][0], r[2][1], r[2][2], o->world.translate.x, o->world.translate.y, o->world.translate.z);
                    if (auto* const node = o->IsNode(); node && o != a_from)
                        for (auto& c : node->children)
                            if (c && c.get() != a_from) REX::INFO("lockpick:     beside: '{}' ({}) world ({:.1f} {:.1f} {:.1f})", c->name.c_str(), c->GetRTTI() ? c->GetRTTI()->GetName() : "?",
                                c->world.translate.x, c->world.translate.y, c->world.translate.z);
                }
            }
        }
        REL::THook<void(std::uint32_t, float)>* g_lockRumbleHook = nullptr;
        REL::THook<void(std::uint32_t, float)>* g_strainRumbleHook = nullptr;

        float& Field(RE::IMenu* a_menu, std::ptrdiff_t a_at) { return *reinterpret_cast<float*>(reinterpret_cast<std::byte*>(a_menu) + a_at); }

        int PickHand(const Settings& s) { return s.lockpickPickInGunHand ? s.gunHand : 1 - s.gunHand; }

        // bVR: the pad's sticks don't turn the pick or the lock; the hands do (OnAdvance). Taken as the game takes them (+0x24 = 2).
        void HookedThumbstick(void* a_user, const RE::ThumbstickEvent* a_event)
        {
            if (GetSettings().lockpickVR && a_event) {
                *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_event) + 0x24) = 2;
                return;
            }
            (*g_thumbstick)(a_user, a_event);
        }

        void HookedLockRumble(std::uint32_t a_handle, float a_value)
        {
            g_lockRumble = a_value;
            g_lockRumbleAt = NowMs();
            (*g_lockRumbleHook)(a_handle, a_value);
        }
        void HookedStrainRumble(std::uint32_t a_handle, float a_value)
        {
            g_strainRumble = a_value;
            g_strainRumbleAt = NowMs();
            (*g_strainRumbleHook)(a_handle, a_value);
        }

        bool Calls(std::uintptr_t a_site, std::uintptr_t a_target)
        {
            const auto at = REL::Offset{ a_site }.address();
            const auto* p = reinterpret_cast<const std::uint8_t*>(at);
            if (p[0] != 0xE8) return false;
            std::int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            return at + 5 + rel == REL::Offset{ a_target }.address();
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.lockpickVR) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("lockpick: only known for 1.11.240: [Lockpick] bVR does nothing");
            return;
        }
        const auto vtable = RE::VTABLE::LockpickingMenu[1].address();
        const auto slot = *reinterpret_cast<const std::uintptr_t*>(vtable + 4 * sizeof(void*)) - REX::FModule::GetExecutingModule().GetBaseAddress();
        if (slot != kThumbstick || !Calls(kLockRumbleCall, kRumble) || !Calls(kStrainRumbleCall, kRumble)) {
            REX::WARN("lockpick: the menu's thumbstick handler ({:#x}) or its rumble calls aren't as known: [Lockpick] bVR does nothing", slot);
            return;
        }
        static REL::THookVFT<void(void*, const RE::ThumbstickEvent*)> thumbstick{ "LockpickingMenu: OnThumbstickEvent", RE::VTABLE::LockpickingMenu[1], 4, &HookedThumbstick };
        static REL::THook<void(std::uint32_t, float)> lockRumble{ "LockpickingMenu: the lock's rumble", REL::Offset{ kLockRumbleCall }, 0, &HookedLockRumble };
        static REL::THook<void(std::uint32_t, float)> strainRumble{ "LockpickingMenu: the pick's strain", REL::Offset{ kStrainRumbleCall }, 0, &HookedStrainRumble };
        g_thumbstick = &thumbstick;
        g_lockRumbleHook = &lockRumble;
        g_strainRumbleHook = &strainRumble;
        g_installed = thumbstick.Init() && lockRumble.Init() && strainRumble.Init() && thumbstick.Enable() && lockRumble.Enable() && strainRumble.Enable();
        REX::INFO("lockpick: the hands work the lock ([Lockpick] bVR): the pick on the {} hand's stick, the lock on the {} hand's trigger or stick; {}",
            PickHand(s) == 0 ? "left" : "right", PickHand(s) == 0 ? "right" : "left", g_installed ? "hooked" : "FAILED");
    }

    bool Active() { return g_installed && NowMs() - g_lastAdvance.load() < 250; }
    int  LockHand() { return 1 - PickHand(GetSettings()); }
    bool BoxUp() { return Active() && g_boxUp.load(); }

    std::string TutorialText()
    {
        const auto& s = GetSettings();
        const int ph = PickHand(s), lh = 1 - ph;
        const char* const pick = ph == 0 ? "left" : "right";
        const char* const lock = lh == 0 ? "left" : "right";
        // As long as the game's own (DLSTRINGS 0x33ac8): the box is sized for it, and a longer text ran under its OK (lkb1).
        std::string t = "LOCKPICKING\n";
        if (s.lockpickWrists && s.lockpickWristTurnsLock)
            t += std::format("Roll your {} wrist to turn the bobby pin.\n\nRoll your {} wrist {}, or press its trigger, to turn the screwdriver.\n\n", pick, lock,
                s.lockpickLockFullDegrees < 0 ? "anticlockwise" : "clockwise");
        else if (s.lockpickWrists)
            t += std::format("Roll your {} wrist to turn the bobby pin.\n\nPress your {} trigger to turn the screwdriver.\n\n", pick, lock);
        else
            t += std::format("Point the bobby pin with your {} stick.\n\nTurn the screwdriver with your {} trigger.\n\n", pick, lock);
        t += "Where the pin's right, the lock turns all the way and opens.\n\nIf it sticks, let go and try the pin somewhere else.";
        return t;
    }

    void OnAdvance(RE::IMenu* a_menu)
    {
        const auto& s = GetSettings();
        if (!a_menu) return;
        const Frame f = GetLatestFrame();
        // A menu just opened (no frame of one for a quarter second): a grip already held as it opens isn't a squeeze in it.
        if (const auto now = NowMs(); now - g_lastAdvance.exchange(now) > 250) {
            for (int h = 0; h < 2; ++h) {
                g_gripDown[h] = (f.hand[h].buttons & kGrip) != 0;
                g_gripSeen[h] = false;
            }
            g_loggedPick = g_loggedLock = 1e9f;
            g_loggedTurning = -1;
            g_turned = false;
            g_wristRefSet[0] = g_wristRefSet[1] = false;
            g_wristPick = Field(a_menu, kPick);
            g_wristTurn = 0;
            g_wristAt = 0;
            g_lastPins = PinsCarried();
            g_wristWait = false;
            g_pressWait = false;
            g_pinsBroken = 0;
        }
        float& pick = Field(a_menu, kPick);
        const float lock = Field(a_menu, kLock);
        // A message box over the lock, its tutorial the first time: the hands leave the lock alone while it's read (the laser's back for it).
        static const RE::BSFixedString& kBox = Forever<RE::BSFixedString>("MessageBoxMenu");
        const bool box = s.lockpickTutorialText && menus::IsOpen(RE::UI::GetSingleton(), kBox);   // [Lockpick] bTutorialText
        if (g_boxUp.exchange(box) != box)
            REX::INFO("lockpick: a message box {} the lock{}", box ? "over" : "gone from", box ? ": the hands leave the lock alone, the laser's back" : "");
        if (g_installed && !box) {
            static REL::Relocation<void (*)(RE::IMenu*, float)> rotatePick{ REL::ID{ 2249276 } };
            static REL::Relocation<void (*)(RE::IMenu*, float)> turnLock{ REL::ID{ 2249280 } };
            const int ph = PickHand(s), lh = 1 - ph;
            float turn = LockTurn(f.hand[lh].stickX, f.hand[lh].trigger, s.lockpickTurnDeadzone);
            float a = 0;
            bool pickWanted = false;
            // A pin broke: the bobby pins carried fall by one. (The strain the game rumbles falls at a new turn too, lws0: not a break.)
            if (const auto pins = PinsCarried(); pins < g_lastPins) {
                ++g_pinsBroken;
                // bWristsWaitAfterBreak: whichever was turning the lock waits to be let go. The trigger or stick only with bWrists, the
                // roll only with bWristTurnsLock.
                const bool waits = s.lockpickWrists && s.lockpickWristsWaitAfterBreak;
                const bool rollWait = waits && s.lockpickWristTurnsLock && g_wristTurn >= s.lockpickTurnDeadzone;
                const bool pressWait = waits && turn > 0;
                if (rollWait) { g_wristWait = true; g_wristTurn = 0; }   // at once, not eased: the new pin isn't turned meanwhile (lws2: to 0.22 eased)
                if (pressWait) g_pressWait = true;
                if (s.lockpickLog)
                    REX::INFO("lockpick: a pin broke ({} this lock, {} left){}{}", g_pinsBroken, pins,
                        rollWait ? ": the lock hand's roll won't turn the lock till it's rolled back ([Lockpick] bWristsWaitAfterBreak)" : "",
                        pressWait ? ": the trigger or stick won't turn the lock till it's let go ([Lockpick] bWristsWaitAfterBreak)" : "");
                g_lastPins = pins;
            } else {
                g_lastPins = pins;
            }
            if (s.lockpickWrists) {
                // [Lockpick] bWrists: each hand's roll since the menu opened, eased; the pick hand's points the pick, the lock hand's turns
                // the lock (the trigger and stick still do too).
                const auto now = NowMs();
                const float dt = g_wristAt ? static_cast<float>(now - g_wristAt) / 1000.0f : 0.0f;
                g_wristAt = now;
                for (int h = 0; h < 2; ++h) {
                    if (!f.hand[h].tracked) continue;
                    if (!g_wristRefSet[h]) {
                        std::memcpy(g_wristRef[h], f.hand[h].pose.rot, sizeof g_wristRef[h]);
                        g_wristRefSet[h] = true;
                    }
                    g_twist[h] = TwistDegrees(g_wristRef[h], f.hand[h].pose.rot, s.lockpickWristAxisPitch);
                }
                // The trigger or stick let go since a pin broke under it: it turns the lock again.
                if (g_pressWait) {
                    if (turn > 0) turn = 0;
                    else {
                        g_pressWait = false;
                        if (s.lockpickLog) REX::INFO("lockpick: the trigger or stick let go after the pin broke: it turns the lock again");
                    }
                }
                // bWristTurnsLock: the lock hand's roll turns the lock too. 0: only its trigger (or stick), the user's play test of
                // 2026-11-22: "only the left wrist rolling is active, and the trigger turns the lock. It feels wrong on the right hand."
                if (!s.lockpickWristTurnsLock) {
                    g_wristTurn = 0;
                    g_wristWait = false;
                } else if (g_wristRefSet[lh] && f.hand[lh].tracked) {
                    const float wanted = TurnFromRoll(g_twist[lh], s.lockpickLockFullDegrees);
                    if (g_wristWait && wanted < s.lockpickTurnDeadzone) {
                        g_wristWait = false;
                        if (s.lockpickLog) REX::INFO("lockpick: the lock hand rolled back after the pin broke: its roll turns the lock again");
                    }
                    g_wristTurn = Ease(g_wristTurn, g_wristWait ? 0.0f : wanted, dt, s.lockpickWristSeconds);
                }
                if (g_wristTurn >= s.lockpickTurnDeadzone) turn = std::max(turn, g_wristTurn);
                if (g_wristRefSet[ph] && f.hand[ph].tracked) {
                    g_wristPick = Ease(g_wristPick, PickFromRoll(g_twist[ph], s.lockpickPickGain), dt, s.lockpickWristSeconds);
                    a = g_wristPick;
                    pickWanted = true;
                }
            } else {
                pickWanted = PickAngle(f.hand[ph].stickX, f.hand[ph].stickY, a);
            }
            // The pick held still while the lock turns, as the game's own handler has it.
            if (turn == 0 && pickWanted && std::abs(pick - a) > 0.25f) rotatePick(a_menu, pick - a);
            if (turn > 0) turnLock(a_menu, turn);
            // [Lockpick] bReleaseTurn: as the turn stops, the lock let go as the game's own trigger lets it go, TurnLock with 0
            // (0x14106d836): the strain's sound stopped (its handle at +0x198), its rumble 0, the turning flag cleared, so the lock goes
            // back. NGVR called it only while turning, and the user's lock stayed turned with the strain sounding on (play test of
            // 2026-11-20, item 6 b and c).
            if (turn == 0 && g_turned && s.lockpickReleaseTurn) {
                turnLock(a_menu, 0.0f);
                if (s.lockpickLog) REX::INFO("lockpick: the turn let go: the lock released ([Lockpick] bReleaseTurn)");
            }
            g_turned = turn > 0;
            // bGripLeaves: a grip squeezed while the menu is up, and let go.
            if (s.lockpickGripLeaves)
                for (int h = 0; h < 2; ++h) {
                    const bool down = (f.hand[h].buttons & kGrip) != 0;
                    if (down && !g_gripDown[h]) g_gripSeen[h] = true;
                    if (!down && g_gripDown[h] && g_gripSeen[h]) {
                        g_gripSeen[h] = false;
                        const bool queued = QueueMenuMessage("LockpickingMenu", static_cast<int>(RE::UI_MESSAGE_TYPE::kHide));
                        if (s.lockpickLog) REX::INFO("lockpick: the {} grip let go: the lock left ([Lockpick] bGripLeaves){}", h == 0 ? "left" : "right", queued ? "" : ": NOT QUEUED");
                    }
                    g_gripDown[h] = down;
                }
            // The game's rumble, as its pad would have it: the lock turning in the lock's hand, the pick's strain in both. Each call holds
            // for a frame or so; the game calls them every frame they're on.
            if (s.lockpickHapticStrength > 0)
                if (auto* const headset = GetHeadset()) {
                    const auto now = NowMs();
                    const float strain = now - g_strainRumbleAt.load() < 60 ? g_strainRumble.load() : 0.0f;
                    const float lockShake = now - g_lockRumbleAt.load() < 60 ? g_lockRumble.load() : 0.0f;
                    const float onLock = std::clamp(std::max(strain, lockShake) * s.lockpickHapticStrength, 0.0f, 1.0f);
                    const float onPick = std::clamp(strain * s.lockpickHapticStrength, 0.0f, 1.0f);
                    if (onLock > 0) headset->Haptic(lh, 0.02f, onLock);
                    if (onPick > 0) headset->Haptic(ph, 0.02f, onPick);
                }
        }
        if (s.lockpickLog) {
            const int turning = *(reinterpret_cast<const std::uint8_t*>(a_menu) + kTurning);
            // The strain's sound (BSSoundHandle at +0x198, which TurnLock with 0 stops): its id and state (1 playing).
            const auto* sound = reinterpret_cast<const std::uint8_t*>(a_menu) + kStrainSound;
            std::uint32_t soundId = 0;
            std::memcpy(&soundId, sound, 4);
            const int soundState = sound[5];
            if (std::abs(pick - g_loggedPick) >= 1 || std::abs(lock - g_loggedLock) >= 1 || turning != g_loggedTurning || soundState != g_loggedSound) {
                REX::INFO("lockpick: the pick at {:.1f} degrees, the lock at {:.1f}, turning {}; the left stick ({:.2f} {:.2f}) trigger {:.2f}, the right ({:.2f} {:.2f}) "
                          "trigger {:.2f}; rumble lock {:.2f} strain {:.2f}; the strain's sound {:08X} state {} (0 made, 1 playing, 2 stopped); "
                          "the sweet spot at {:.1f} ({:.1f} {:.1f}){} ([Lockpick] bLog)",
                    pick, lock, turning, f.hand[0].stickX, f.hand[0].stickY, f.hand[0].trigger, f.hand[1].stickX, f.hand[1].stickY, f.hand[1].trigger,
                    g_lockRumble.load(), g_strainRumble.load(), soundId, soundState, Field(a_menu, kSweet), Field(a_menu, kSweet + 4), Field(a_menu, kSweet + 8),
                    s.lockpickWrists ? std::format("; the wrists rolled left {:.1f} right {:.1f} degrees, the pick eased to {:.1f}, the turn {:.2f}", g_twist[0], g_twist[1], g_wristPick, g_wristTurn) : std::string());
                g_loggedPick = pick;
                g_loggedLock = lock;
                g_loggedTurning = turning;
                g_loggedSound = soundState;
            }
        }
    }

    void AfterAdvance(RE::IMenu* a_menu)
    {
        const auto& s = GetSettings();
        if (!s.lockpickWorld || !a_menu) return;
        auto* const lock = MenuModel(a_menu, kLockModel);
        auto* const pick = MenuModel(a_menu, kPickModel);
        if (!lock) return;   // its 3D not set up yet
        if (!g_worldParent) {
            // Hung where the player's body hangs, a world node the cull visits each frame. Not the shadow scene node: its cull visits one
            // more child past its own (slot 7; lkx6 the lock in its empty slot 4 never drew, lkx7 and lkx8 the pick in slot 8 never drew).
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const body = player ? player->Get3D(false) : nullptr;
            auto* const parent = body ? body->parent : nullptr;
            if (!parent) { REX::WARN("lockpick: no node for the lock in the world: the player's body isn't in it ([Lockpick] bWorld)"); return; }
            g_worldParent = RE::NiPointer<RE::NiNode>(parent);
            if (GetSettings().lockpickLog) {
                std::string chain;
                for (auto* o = static_cast<RE::NiAVObject*>(parent); o; o = o->parent)
                    chain += std::format(" '{}' ({})", o->name.c_str(), o->GetRTTI() ? o->GetRTTI()->GetName() : "?");
                REX::INFO("lockpick: the lock and the pick hung under{} ([Lockpick] bWorld)", chain);
            }
        }
        if (!g_scenePlaced) {
            // The world drawn behind the menu, or a lock in the world would never be drawn (ClearFreezeFlags).
            auto* const ui = RE::UI::GetSingleton();
            const auto before = a_menu->menuFlags.underlying();
            ClearFreezeFlags(a_menu);
            const std::uint32_t bg = ui ? ui->freezeFrameMenuBG : 0, pause = ui ? ui->freezeFramePause : 0;
            REX::INFO("lockpick: the menu's flags {:#x} now {:#x}: the world drawn behind it (the UI's freeze counts now {} and {}) ([Lockpick] bWorld)",
                static_cast<std::uint32_t>(before), static_cast<std::uint32_t>(a_menu->menuFlags.underlying()), bg, pause);
            PlaceScene(lock);
        }
        if (!g_scenePlaced) return;
        if (g_worldFailed) {   // the panel has it now (WorldShown), till the menu goes
            if (g_worldLock.copy || g_worldPick.copy) {
                PutBack(g_worldLock);
                PutBack(g_worldPick);
                // The freeze flags back as the menu had them, and the UI's counts with them: without them the game draws its lock
                // over the eyes' pictures, not on the panel (lkx22: the panel back, the lock still over everything).
                if (auto* const ui = RE::UI::GetSingleton()) {
                    if (g_clearedBG) { a_menu->menuFlags.set(RE::UI_MENU_FLAGS::kFreezeFrameBackground); ++ui->freezeFrameMenuBG; }
                    if (g_clearedPause) { a_menu->menuFlags.set(RE::UI_MENU_FLAGS::kFreezeFramePause); ++ui->freezeFramePause; }
                    REX::INFO("lockpick: the menu's flags back to {:#x} (the UI's freeze counts {} and {}): its lock on the panel ([Lockpick] bWorld)",
                        static_cast<std::uint32_t>(a_menu->menuFlags.underlying()), ui->freezeFrameMenuBG, ui->freezeFramePause);
                }
                g_clearedBG = g_clearedPause = false;
            }
            return;
        }
        ShowPiece(g_worldLock, lock, "lock");
        ShowPiece(g_worldPick, pick, "pick");
        g_worldShown = true;
    }

    void HideForSkip(RE::IMenu* a_menu)
    {
        if (!a_menu) return;
        g_lastSkipFrame = NowMs();
        // Its movie (the hint bar, the lock's backdrop): with the panel away (Terminal.cpp WorldMenus) it would go over the eyes with the
        // HUD. On the menu's own advance, the movie's thread; the movie goes with the menu, so nothing is put back.
        if (auto* const movie = a_menu->uiMovie.get()) {
            Scaleform::GFx::Value root, off(false);
            if (movie->GetVariable(&root, "root") && root.IsObject()) root.SetMember("visible", off);
        }
        ClearFreezeFlags(a_menu);   // the world drawn behind it: frozen, the eyes went black with the panel (skl1)
        // Its lock and pick, culled as bWorld culls them for its copies (ShowPiece). Not there till its 3D is set up (the game's first
        // advance on the main thread), and gone once the success has torn it down (0x14106bd20 clears +0x168 and +0x170).
        RE::NiAVObject* const models[2]{ MenuModel(a_menu, kLockModel), MenuModel(a_menu, kPickModel) };
        for (int i = 0; i < 2; ++i) {
            if (!models[i] || models[i]->GetAppCulled()) continue;
            models[i]->SetAppCulled(true);
            g_skipHidden[i] = RE::NiPointer<RE::NiAVObject>(models[i]);
        }
    }

    void ShowAfterSkip(RE::IMenu* a_menu)
    {
        if (auto* const movie = a_menu ? a_menu->uiMovie.get() : nullptr) {
            Scaleform::GFx::Value root, on(true);
            if (movie->GetVariable(&root, "root") && root.IsObject()) root.SetMember("visible", on);
        }
        for (auto& node : g_skipHidden) {
            if (node && node->GetAppCulled()) node->SetAppCulled(false);
            node.reset();
        }
    }

    void WorldTick()
    {
        if (g_worldShown && NowMs() - g_lastAdvance.load() > 250) DropWorld("its menu's gone");
        // [Lockpick] bSkip: the game's lock and pick shown again once the skipped menu's gone, in case the next menu is given them.
        if ((g_skipHidden[0] || g_skipHidden[1]) && NowMs() - g_lastSkipFrame.load() > 250) {
            for (auto& node : g_skipHidden) {
                if (node && node->GetAppCulled()) node->SetAppCulled(false);
                node.reset();
            }
            g_clearedBG = g_clearedPause = false;
        }
    }

    bool WorldShown() { return g_worldShown.load() && !g_worldFailed.load(); }
}
