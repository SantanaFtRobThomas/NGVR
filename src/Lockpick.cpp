#include "Lockpick.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Forever.h"
#include "Config.h"
#include "Debug.h"
#include "Headset.h"
#include "LockpickLogic.h"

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

        REL::THookVFT<void(void*, const RE::ThumbstickEvent*)>* g_thumbstick = nullptr;

        // [Lockpick] bWorld: the copies, the game's nodes they follow, and where the menu's scene stands in the world. The game's thread.
        constexpr std::ptrdiff_t kLockModel = 0x168, kPickModel = 0x170, kModelNode = 0x20;
        struct WorldPiece
        {
            RE::NiPointer<RE::NiAVObject> copy;
            RE::NiAVObject*               from = nullptr;   // the game's, not held: read only while its menu's frame runs
        };
        WorldPiece                g_worldLock, g_worldPick;
        RE::NiPointer<RE::NiNode> g_worldParent;
        hands::Xform              g_scene;            // the menu's scene in the world
        bool                      g_scenePlaced = false;
        std::atomic<bool>         g_worldShown{ false };

        RE::NiAVObject* MenuModel(RE::IMenu* a_menu, std::ptrdiff_t a_at)
        {
            auto* const entry = *reinterpret_cast<std::byte**>(reinterpret_cast<std::byte*>(a_menu) + a_at);
            return entry ? *reinterpret_cast<RE::NiAVObject**>(entry + kModelNode) : nullptr;
        }

        // The game's tree's transforms and hidden flags onto the copy's, node for node (the copy is its clone, the same shape).
        void Match(const RE::NiAVObject* a_from, RE::NiAVObject* a_to)
        {
            if (!a_from || !a_to) return;
            a_to->local = a_from->local;
            if (a_to->GetAppCulled() != a_from->GetAppCulled()) a_to->SetAppCulled(a_from->GetAppCulled());
            const auto* const f = const_cast<RE::NiAVObject*>(a_from)->IsNode();
            auto* const t = a_to->IsNode();
            if (!f || !t) return;
            const auto n = std::min(f->children.size(), t->children.size());
            for (decltype(f->children.size()) i = 0; i < n; ++i) Match(f->children[i].get(), t->children[i].get());
        }

        void DropWorld(const char* a_why)
        {
            for (auto* piece : { &g_worldLock, &g_worldPick }) {
                if (piece->copy && g_worldParent) g_worldParent->DetachChild(piece->copy.get());
                piece->copy.reset();
                piece->from = nullptr;
            }
            g_worldParent.reset();
            g_scenePlaced = false;
            if (g_worldShown.exchange(false)) REX::INFO("lockpick: the lock in the world taken away: {} ([Lockpick] bWorld)", a_why);
        }

        // The menu's scene placed so the lock, where it is now, stands fWorldAhead ahead of the eyes and fWorldDown below them, along
        // where they face (level), its +y away from them and +z up, as the menu's camera has it (fLockPositionY is its depth).
        void PlaceScene(const RE::NiAVObject* a_lock)
        {
            const auto& s = GetSettings();
            auto* const cam = RE::PlayerCamera::GetSingleton();
            auto* const root = cam ? cam->cameraRoot.get() : nullptr;
            if (!root || !a_lock) return;
            const float h = ngvr::PlayHeading();
            const math::Vec3 forward{ std::sin(h), std::cos(h), 0 }, right{ std::cos(h), -std::sin(h), 0 }, up{ 0, 0, 1 };
            const math::Vec3 eyes{ root->world.translate.x, root->world.translate.y, root->world.translate.z };
            const math::Vec3 at = math::Add(eyes, math::Add(math::Scale(forward, s.lockpickWorldAhead), math::Scale(up, -s.lockpickWorldDown)));
            g_scene.r = math::Mul(math::FromColumns(right, forward, up), hands::FromEulerDegrees(s.lockpickWorldTurn[0], s.lockpickWorldTurn[1], s.lockpickWorldTurn[2]));
            g_scene.s = s.lockpickWorldScale;
            const math::Vec3 lock{ a_lock->local.translate.x, a_lock->local.translate.y, a_lock->local.translate.z };
            g_scene.t = math::Sub(at, math::Mul(g_scene.r, math::Scale(lock, g_scene.s)));
            g_scenePlaced = true;
            REX::INFO("lockpick: the lock in the world at ({:.1f} {:.1f} {:.1f}), {:.0f} units ahead of the eyes at ({:.1f} {:.1f} {:.1f}) heading {:.1f}, "
                      "{:.0f} down, scale {:.2f}; in the menu's scene it's at ({:.1f} {:.1f} {:.1f}) ([Lockpick] bWorld)",
                at.x, at.y, at.z, s.lockpickWorldAhead, eyes.x, eyes.y, eyes.z, math::Deg(h), s.lockpickWorldDown, g_scene.s, lock.x, lock.y, lock.z);
        }

        void ShowPiece(WorldPiece& a_piece, RE::NiAVObject* a_from, const char* a_what)
        {
            if (!a_from) return;
            if (a_piece.from != a_from || !a_piece.copy) {
                if (a_piece.copy && g_worldParent) g_worldParent->DetachChild(a_piece.copy.get());
                auto* const copy = static_cast<RE::NiAVObject*>(a_from->Clone());
                a_piece.copy = RE::NiPointer<RE::NiAVObject>(copy);
                a_piece.from = a_from;
                if (!copy) { REX::WARN("lockpick: the {} wouldn't copy ([Lockpick] bWorld)", a_what); return; }
                g_worldParent->AttachChild(copy, true);
                REX::INFO("lockpick: the {} '{}' copied into the world: in the menu's scene at ({:.1f} {:.1f} {:.1f}) scale {:.2f}, its bound {:.1f} units across ([Lockpick] bWorld)",
                    a_what, a_from->name.c_str(), a_from->local.translate.x, a_from->local.translate.y, a_from->local.translate.z, a_from->local.scale,
                    a_from->worldBound.fRadius * 2);
            }
            Match(a_from, a_piece.copy.get());
            // Its place in the world: the menu's scene placed, then where the game has it in that scene.
            const hands::Xform parentWorld = hands::ToXform(g_worldParent->world);
            const hands::Xform world = hands::Compose(g_scene, hands::ToXform(a_from->local));
            hands::FromXform(hands::Compose(hands::Inverse(parentWorld), world), a_piece.copy->local);
            RE::NiUpdateData data;
            a_piece.copy->UpdateDownwardPass(data, 0);
        }
        REL::THook<void(std::uint32_t, float)>* g_lockRumbleHook = nullptr;
        REL::THook<void(std::uint32_t, float)>* g_strainRumbleHook = nullptr;

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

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
        }
        float& pick = Field(a_menu, kPick);
        const float lock = Field(a_menu, kLock);
        if (g_installed) {
            static REL::Relocation<void (*)(RE::IMenu*, float)> rotatePick{ REL::ID{ 2249276 } };
            static REL::Relocation<void (*)(RE::IMenu*, float)> turnLock{ REL::ID{ 2249280 } };
            const int ph = PickHand(s), lh = 1 - ph;
            const float turn = LockTurn(f.hand[lh].stickX, f.hand[lh].trigger, s.lockpickTurnDeadzone);
            float a = 0;
            // The pick held still while the lock turns, as the game's own handler has it.
            if (turn == 0 && PickAngle(f.hand[ph].stickX, f.hand[ph].stickY, a) && std::abs(pick - a) > 0.25f) rotatePick(a_menu, pick - a);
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
                          "the sweet spot at {:.1f} ({:.1f} {:.1f}) ([Lockpick] bLog)",
                    pick, lock, turning, f.hand[0].stickX, f.hand[0].stickY, f.hand[0].trigger, f.hand[1].stickX, f.hand[1].stickY, f.hand[1].trigger,
                    g_lockRumble.load(), g_strainRumble.load(), soundId, soundState, Field(a_menu, kSweet), Field(a_menu, kSweet + 4), Field(a_menu, kSweet + 8));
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
            auto* const state = RE::BSShaderManager::State::GetSingleton();
            auto* const scene = state ? reinterpret_cast<RE::NiNode*>(state->GetShadowSceneNode(0)) : nullptr;
            if (!scene) { REX::WARN("lockpick: no shadow scene node to put the lock in ([Lockpick] bWorld)"); return; }
            g_worldParent = RE::NiPointer<RE::NiNode>(scene);
        }
        if (!g_scenePlaced) {
            // The flat game stops drawing the world behind this menu (its freeze-frame flags: lkw1's world renders stayed at 2210 the
            // whole time it was up), so a lock in the world would never be drawn. The flags off, and the UI's counts of menus with them
            // taken back by one, as its close would: the close then finds them off and takes nothing.
            auto* const ui = RE::UI::GetSingleton();
            const auto before = a_menu->menuFlags.underlying();
            std::uint32_t bg = 0, pause = 0;
            if (ui) {
                if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFrameBackground) && ui->freezeFrameMenuBG > 0) {
                    a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFrameBackground);
                    --ui->freezeFrameMenuBG;
                }
                if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFramePause) && ui->freezeFramePause > 0) {
                    a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFramePause);
                    --ui->freezeFramePause;
                }
                bg = ui->freezeFrameMenuBG;
                pause = ui->freezeFramePause;
            }
            REX::INFO("lockpick: the menu's flags {:#x} now {:#x}: the world drawn behind it (the UI's freeze counts now {} and {}) ([Lockpick] bWorld)",
                static_cast<std::uint32_t>(before), static_cast<std::uint32_t>(a_menu->menuFlags.underlying()), bg, pause);
            PlaceScene(lock);
        }
        if (!g_scenePlaced) return;
        ShowPiece(g_worldLock, lock, "lock");
        ShowPiece(g_worldPick, pick, "pick");
        g_worldShown = true;
    }

    void WorldTick()
    {
        if (g_worldShown && NowMs() - g_lastAdvance.load() > 250) DropWorld("its menu's gone");
    }

    bool WorldShown() { return g_worldShown.load(); }
}
