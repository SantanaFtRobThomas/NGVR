#include "Camera.h"
#include "Forever.h"
#include "Block.h"
#include "ArmorSpeed.h"
#include "Input.h"
#include "Hands.h"
#include "Workshop.h"
#include "QuestMarkers.h"
#include "Stealth.h"
#include "Holotape.h"
#include "Vats.h"
#include "Grab.h"
#include "Reload.h"
#include "Melee.h"
#include "SoftBody.h"
#include "Aggression.h"
#include "PlayerSize.h"
#include "HeldWalk.h"
#include "GetUp.h"
#include "Physics.h"
#include "CallSite.h"
#include "TreeGuard.h"
#include "Config.h"
#include "Throw.h"
#include "MathLogic.h"
#include "SeatLogic.h"
#include "Panel.h"
#include "MenuRef.h"
#include "Holsters.h"
#include "SlowWork.h"
#include "Actions.h"
#include "FirstPersonCull.h"

#include <chrono>

namespace ngvr
{
    namespace
    {
        // [Scope] fUnstickFirstPersonSeconds: the first person's root culled for this long in plain play, the camera in first person, a
        // weapon drawn and no scope menu up, is shown again, here on the game's thread. Twice the user's hands and gun went for good with
        // that cull set and nothing clearing it, each time with a recon scope on the gun pointing at the floor ("first person: hidden at
        // world render 50349; camera state 0, weapon state 3", 2026-11-17 23:38:34; again at 2026-11-22 23:08:39 with
        // bHideFirstPersonBySwitch on, so not the scope render's own cull). Who sets it is unknown.
        void UnstickFirstPerson()
        {
            const float seconds = GetSettings().scopeUnstickFirstPersonSeconds;
            static std::chrono::steady_clock::time_point s_since{};
            static bool s_counting = false;
            static int s_times = 0;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const fp = player ? player->firstPerson3D.get() : nullptr;
            auto* const cam = RE::PlayerCamera::GetSingleton();
            const int state = cam && cam->currentState ? static_cast<int>(cam->currentState->id.get()) : -1;
            auto* const ui = RE::UI::GetSingleton();
            const bool stuck = seconds > 0 && fp && fp->GetAppCulled() && state == 0 && static_cast<int>(player->weaponState) == 3 && actions::InPlay() &&
                !(ui && menus::IsOpen(ui, RE::BSFixedString("ScopeMenu")));
            if (!stuck) { s_counting = false; return; }
            const auto now = std::chrono::steady_clock::now();
            if (!s_counting) { s_counting = true; s_since = now; return; }
            if (now - s_since < std::chrono::duration<float>(seconds)) return;
            fp->SetAppCulled(false);
            s_counting = false;
            if (++s_times <= 50)
                REX::WARN("first person: its root was culled {:.1f} s in play with a weapon drawn: shown again ([Scope] fUnstickFirstPersonSeconds), {} times now", seconds, s_times);
        }

        // [Camera] fDeathGreySeconds: the player's death, watched on the game's thread for the eyes' pass. The user died to their own
        // grenade in a test and didn't see it: NGVR keeps the view in first person through the death camera (state 11), and the game
        // went to its main menu with no save to load (2026-11-22, 23:20:47). They asked for the game to go black and white.
        std::atomic<float> g_deathGrey{ 0.0f };
        void WatchDeath()
        {
            const auto& s = GetSettings();
            static std::chrono::steady_clock::time_point s_since{};
            static bool s_dead = false;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const bool dead = s.deathGreySeconds > 0 && player && player->IsDead(false);
            const auto now = std::chrono::steady_clock::now();
            if (dead != s_dead) {
                s_dead = dead;
                s_since = now;
                REX::INFO("camera: the player {} ([Camera] fDeathGreySeconds)", dead ? "died: the eyes go grey" : "lives: the eyes in colour");
            }
            const float t = dead ? std::chrono::duration<float>(now - s_since).count() / s.deathGreySeconds : 0.0f;
            g_deathGrey = std::clamp(t, 0.0f, 1.0f) * s.deathGreyAmount;
        }

        std::mutex g_poseMutex;
        float      g_headsetRoot[3]{};        // under g_poseMutex: HeadsetRootOffPlayer
        bool       g_headsetRootKnown = false;
        Frame      g_frame;

        // NiMatrix3 keeps the local axes as its rows (row-vector convention: world = local * M), seen in the game on
        // 2026-11-04: the camera root's rows were (right, forward, up) and the NiCamera's (forward, up, right). MathLogic
        // works with column vectors, so the stored matrix is transposed on the way in and out.
        math::Mat3 ToMat(const RE::NiMatrix3& m)
        {
            math::Mat3 r;
            for (int i = 0; i < 3; ++i) { r.m[0][i] = m.entry[i].x; r.m[1][i] = m.entry[i].y; r.m[2][i] = m.entry[i].z; }
            return r;
        }
        void FromMat(const math::Mat3& r, RE::NiMatrix3& m)
        {
            for (int i = 0; i < 3; ++i) { m.entry[i].x = r.m[0][i]; m.entry[i].y = r.m[1][i]; m.entry[i].z = r.m[2][i]; }
        }
        std::string Row(const RE::NiMatrix3& m, int i) { return std::format("[{:+.3f} {:+.3f} {:+.3f}]", m.entry[i].x, m.entry[i].y, m.entry[i].z); }
        std::string Mat(const RE::NiMatrix3& m) { return Row(m, 0) + Row(m, 1) + Row(m, 2); }

        void LogCameraTree(RE::PlayerCamera* a_cam)
        {
            auto* root = a_cam->cameraRoot.get();
            auto* worldCam = RE::Main::WorldRootCamera();
            REX::INFO("camera: root {:p} '{}' parent {:p}; world camera {:p} '{}' parent {:p}; state {}",
                static_cast<void*>(root), root ? root->name.c_str() : "-", root ? static_cast<void*>(root->parent) : nullptr,
                static_cast<void*>(worldCam), worldCam ? worldCam->name.c_str() : "-", worldCam ? static_cast<void*>(worldCam->parent) : nullptr,
                a_cam->currentState ? static_cast<int>(a_cam->currentState->id.get()) : -1);
            if (root) {
                for (const auto& c : root->children)
                    REX::INFO("camera:   child {:p} '{}'", static_cast<void*>(c.get()), c ? c->name.c_str() : "-");
                REX::INFO("camera: root local rot {} trans ({:.1f} {:.1f} {:.1f}); world rot {} trans ({:.1f} {:.1f} {:.1f})",
                    Mat(root->local.rotate), root->local.translate.x, root->local.translate.y, root->local.translate.z,
                    Mat(root->world.rotate), root->world.translate.x, root->world.translate.y, root->world.translate.z);
            }
            if (worldCam) {
                REX::INFO("camera: world camera world rot {} trans ({:.1f} {:.1f} {:.1f}); frustum l {:.3f} r {:.3f} t {:.3f} b {:.3f} n {:.1f} f {:.0f}",
                    Mat(worldCam->world.rotate), worldCam->world.translate.x, worldCam->world.translate.y, worldCam->world.translate.z,
                    worldCam->viewFrustum.left, worldCam->viewFrustum.right, worldCam->viewFrustum.top, worldCam->viewFrustum.bottom,
                    worldCam->viewFrustum.near, worldCam->viewFrustum.far);
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                const auto& a = player->data.angle;
                REX::INFO("camera: player angle ({:.3f} {:.3f} {:.3f}) rad, heading {:.1f} deg", a.x, a.y, a.z, math::Deg(a.z));
            }
        }

        // Snap turn: a push of the turning stick ([Input] sRightStick=Turn by default) past fSnapTurnThreshold, further across than up or
        // down, turns the player by iSnapTurnDegrees once; the stick has to come back under the threshold before the next. The camera
        // follows through the heading below.
        bool g_snapArmed = true;
        void SnapTurn(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            if (s.snapTurnDegrees <= 0) return;
            // The stick rotates what's held in workshop mode ([Workshop] bStickRotates), and must come back before it turns again.
            if (workshop::StickRotates() || workshop::StickBrowses()) { g_snapArmed = false; return; }
            const auto turn = input::StickWith(a_frame, input::StickRole::Turn);
            const float x = turn.x;
            if (input::StepSnap(g_snapArmed, turn.x, turn.y, s.snapTurnThreshold) == 0) return;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) return;
            // The engine's heading is clockwise from north; stick right turns right (clockwise).
            player->data.angle.z += math::Rad(static_cast<float>(s.snapTurnDegrees)) * (x > 0 ? 1.0f : -1.0f);
            while (player->data.angle.z > math::kPi) player->data.angle.z -= 2 * math::kPi;
            while (player->data.angle.z < -math::kPi) player->data.angle.z += 2 * math::kPi;
            REX::DEBUG("camera: snap turn {} to heading {:.1f}", x > 0 ? "right" : "left", math::Deg(player->data.angle.z));
        }

        // Smooth turn: the right stick turns the player at up to fSmoothTurnSpeed, by the real time since the last update, so it's the same
        // speed whatever the frame rate. Not while a menu pauses the game: the stick is the menu's then. The camera follows through the
        // heading, as with a snap.
        std::chrono::steady_clock::time_point g_turnLast{};
        void SmoothTurn(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            const auto now = std::chrono::steady_clock::now();
            const float seconds = g_turnLast == std::chrono::steady_clock::time_point{} ? 0.0f : std::chrono::duration<float>(now - g_turnLast).count();
            g_turnLast = now;
            if (auto* const ui = RE::UI::GetSingleton(); !ui || ui->GameIsPaused()) return;
            if (workshop::StickRotates() || workshop::StickBrowses()) return;   // the stick rotates what's held, or steps the menu, in workshop mode
            constexpr float kLongestStep = 0.05f;   // seconds: below 20 frames a second, slower rather than in jumps
            const float step = math::SmoothTurnStep(input::StickWith(a_frame, input::StickRole::Turn).x, s.stickDeadzone, s.smoothTurnSpeed, seconds, kLongestStep);
            if (step == 0.0f) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!player) return;
            player->data.angle.z = math::WrapPi(player->data.angle.z + step);
        }

        // The play space (MathLogic.h). The yaw follows the head while bHeadingFollowsHead turns the player with it.
        math::PlayAnchor  g_anchor;
        bool              g_anchorSet = false;
        std::atomic<bool> g_recentre{ false };
        std::atomic<bool> g_recentreWhenWorn{ false };   // the one asked for may wait for the headset to be worn: a load's, not yours
        std::atomic<int>   g_recentres{ 0 };
        std::atomic<float> g_playYaw{ 0 };
        std::atomic<float> g_playHeading{ 0 };

        // Both stick clicks held: recentre. Once per hold.
        void RecentreChord(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            static std::chrono::steady_clock::time_point s_since{};
            static bool s_down = false, s_fired = false;
            const bool both = (a_frame.hand[0].buttons & kStickClick) && (a_frame.hand[1].buttons & kStickClick);
            if (s.recentreHoldSeconds <= 0 || !both) { s_down = false; s_fired = false; return; }
            const auto now = std::chrono::steady_clock::now();
            if (!s_down) { s_down = true; s_since = now; }
            if (!s_fired && std::chrono::duration<float>(now - s_since).count() >= s.recentreHoldSeconds) { s_fired = true; g_recentreWhenWorn = false; g_recentre = true; }
        }

        std::atomic<std::uint64_t> g_cameraSerial{ 0 };   // the frame the camera was last placed from
        std::atomic<std::uint64_t> g_poseGeneration{ 0 };   // [VR] bLatePoseWait: SetLatestPoses' count
        std::uint64_t              g_cameraPoseGeneration = 0;   // the count PlaceCameraFromNewestPose last placed the camera at
        std::atomic<std::uint64_t> g_cameraUpdates{ 0 };
        float g_updateHeading = 0;   // the heading the last update left, with this frame's turn of the head in it
        // [VATS] bKeepHeading. VATS turns the player to face its target (21.3 to 25.3 degrees in vx0) while the game has the camera
        // disabled, so no update follows; with [VATS] bLeaveView the view stays where it was through VATS. The first update after, the
        // game's first-person camera takes up the new heading and the view jumped by the turn (vx0: 31 px in the still as VATS closed).
        // Set while the camera's updates are skipped in VATS; the first update after puts the heading and pitch back as the view had them.
        std::atomic<bool> g_vatsHeld{ false };
        float g_updatePitch = 0;     // the player's pitch at the last update, for the same
        // [Camera] bUnwrittenRootKeepsHeading: the camera root's turn as NGVR last wrote it, from either thread, to tell whether the game has
        // written its own since.
        std::mutex       g_rootWroteMutex;
        RE::NiMatrix3    g_rootWrote;
        bool             g_rootWroteSet = false;

        void PlaceCamera(RE::PlayerCamera* a_cam, const Frame& a_frame, float a_heading, bool a_fromUpdate);

        // [Camera] sFirstPersonStates: where the view's held, taken as a listed state begins: the player's place and the heading the last
        // update left. Fixed, not followed: at a death the body's flung (dth3: 286 units and from 134 to 357 degrees in 2 s), and the
        // view went with it. Written on the update's thread before g_heldOn.
        struct HeldPlace { float x = 0, y = 0, z = 0, heading = 0; };
        HeldPlace         g_held;
        std::atomic<bool> g_heldOn{ false };
        // [Camera] sFollowStates: the place and the body's head as the state began; the view goes as far as the head has since.
        HeldPlace    g_followFrom;
        RE::NiPoint3 g_followHead;
        bool         g_followHeadSeen = false;

        // [Terminal] bKeepPlace. Activating a terminal puts the player in it as furniture: in the one frame the sit state leaves 0 the game
        // has moved the player onto the terminal's spot and turned them to it (run tmd5: 400 -1560 heading 0 to 343 -1433 heading 60, the
        // sit state 1 then 2, 3 as TerminalMenu comes up 0.7 s later), and it stays 1 to 4 until the way out ends at 0, the player left
        // there. So the place is the one from the update before. All on the camera update's thread.
        struct TerminalHold
        {
            HeldPlace          view;            // where the view's kept and the heading it keeps
            float              angle = 0;       // the player's own heading then, to put back
            RE::TESObjectCELL* cell = nullptr;  // the cell then
        };
        TerminalHold      g_free;              // the last update out of a terminal
        bool              g_freeSeen = false;
        TerminalHold      g_term;              // the one kept
        std::atomic<bool> g_termOn{ false };
        RE::NiPoint3      g_written{};   // [Debug] bLogCamera: where PlaceCamera last put the root (WatchRenderCamera)
        math::Vec3        g_lean{};      // and the head's lean it added
        std::atomic<std::int64_t> g_keepEndedMs{ 0 };   // [Debug] bLogCameraAtKeep: when the last keep ended
        std::atomic<std::uint32_t> g_keepVisits{ 0 };   // and how many have begun
        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }
        bool              g_termRestoring = false;
        // [Terminal] bKeepBeforeWalk: the game's walking the player, perhaps to a terminal or bench: the view's kept, not yet known for one.
        bool              g_termPending = false;
        bool              g_pendingWalkEnded = false;
        bool              g_walkLetGo = false;   // a walk's keep let go while the game still walks the player: not kept again till it stops
        std::chrono::steady_clock::time_point g_pendingAt{}, g_walkEndedAt{};
        std::chrono::steady_clock::time_point g_termRestoreAt{};
        int               g_termLogUpdates = 0;   // [Debug] bLogCamera: updates after the release still to log the view's yaw for

        // The furniture the player's in whose place NGVR keeps, from the way in to the end of the way out: 1 a terminal ([Terminal]
        // bKeepPlace), 2 a workbench other than the power armor station ([UI] bBenchKeepPlace: TESFurniture's bench type, set for every
        // bench, none for a chair or a bed), 3 any other furniture but a power armor frame (its keyword FurnitureTypePowerArmor, 0x3430B,
        // as ArmorSpeed reads it) or the power armor station ([Camera] bKeepPlaceInFurniture): Vault 118's door console, whose Pip-Boy plug
        // animation moved the view 12 units into it (the user's play test of 30 November, F10 22:17:30), a chair, a bed. 0 for none.
        int KeptFurniture(RE::PlayerCharacter* a_player)
        {
            if (a_player->DoGetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal) return 0;
            auto* const middle = a_player->currentProcess ? a_player->currentProcess->middleHigh : nullptr;
            const auto furniture = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
            auto* const base = furniture ? furniture->GetObjectReference() : nullptr;
            if (!base) return 0;
            if (base->GetFormType() == RE::ENUM_FORM_ID::kTERM) return 1;
            if (base->GetFormType() != RE::ENUM_FORM_ID::kFURN) return 0;
            const auto type = static_cast<RE::TESFurniture*>(base)->wbData.type.get();
            if (type == RE::WorkbenchData::Type::kPowerArmor) return 0;
            if (type != RE::WorkbenchData::Type::kNone) return 2;
            constexpr RE::TESFormID kFurnitureTypePowerArmor = 0x3430B;
            auto* const keywords = base->As<RE::BGSKeywordForm>();
            return keywords && keywords->HasKeywordID(kFurnitureTypePowerArmor) ? 0 : 3;
        }
        int g_termKind = 1;   // the kept furniture's, for the logs

        bool Keeps(int a_kind)
        {
            const auto& s = GetSettings();
            return a_kind == 1 ? s.terminalKeepPlace : a_kind == 2 ? s.benchKeepPlace : a_kind == 3 && s.furnitureKeepPlace;
        }
        const char* KeptKey(int a_kind) { return a_kind == 2 ? "[UI] bBenchKeepPlace" : a_kind == 3 ? "[Camera] bKeepPlaceInFurniture" : "[Terminal] bKeepPlace"; }
        const char* KeptName(int a_kind) { return a_kind == 2 ? "bench" : a_kind == 3 ? "furniture" : "terminal"; }

        // [Camera] bSeatMovesView: the player is sitting, getting into or out of a seat: kind 3 furniture whose base has any of
        // [Camera] sSeatKeywords, keyword editor ids or form ids in hex. Fallout4.esm marks 155 of its furniture (chairs, stools,
        // couches, benches, picnic tables) FurnitureClassRelaxation, and two more chairs only AnimFurnChairSitAnims. Vault 118's door console (NPCPipBoyPlugin:
        // AnimFurnPipBoyPlugin, FurnitureForce1stPerson) and the beds (IsSleepFurniture) have neither, so those stay kept.
        bool IsSeat(RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            if (!s.seatMovesView) return false;
            const auto state = a_player->DoGetSitSleepState();
            if (state == RE::SIT_SLEEP_STATE::kNormal || state >= RE::SIT_SLEEP_STATE::kWantToSleep) return false;
            if (KeptFurniture(a_player) != 3) return false;
            auto* const middle = a_player->currentProcess ? a_player->currentProcess->middleHigh : nullptr;
            const auto furniture = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
            auto* const base = furniture ? furniture->GetObjectReference() : nullptr;
            auto* const keywords = base ? base->As<RE::BGSKeywordForm>() : nullptr;
            if (!keywords) return false;
            for (std::size_t at = 0; at <= s.seatKeywords.size();) {
                auto end = s.seatKeywords.find(',', at);
                if (end == std::string::npos) end = s.seatKeywords.size();
                std::string name = s.seatKeywords.substr(at, end - at);
                at = end + 1;
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                if (name.empty()) continue;
                if (keywords->HasKeywordString(name)) return true;
                char* stop = nullptr;
                const auto id = std::strtoul(name.c_str(), &stop, 16);
                if (stop && *stop == 0 && id != 0 && keywords->HasKeywordID(static_cast<RE::TESFormID>(id))) return true;
            }
            return false;
        }
        // [Camera] bKeepPlaceInFurniture: furniture that carries the player off (a vertibird's seat) lets the view go once it has moved them
        // this far from where it sat them, and isn't kept again till they're out of it.
        constexpr float kFurnitureRideUnits = 50.0f;
        RE::NiPoint3 g_seatedAt{};
        bool g_seatedSeen = false;
        bool g_rideLetGo = false;

        // [Terminal] bKeepPlace and [UI] bBenchKeepPlace, once an update before the view's placed. A bench puts the player at its spot on the
        // way in as a terminal does, and its way out stands them up and moves them after about half a second with the controls locked
        // (the user's play test of 2026-11-21: "the player physically moves... That shouldn't happen").
        void KeepPlaceAtTerminal(RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            const auto& at = a_player->data.location;
            const int kind = KeptFurniture(a_player);
            const bool in = kind != 0;
            if (!in) g_rideLetGo = false;
            if (!in && !g_termOn) {
                // [Debug] bLogCameraAtKeep: the player moved, out of any kept furniture: how the game has them then, so a way in that moves
                // them before the keep is seen (tkk3: from 29 units away the player slid to the terminal before it). 40 lines a keep.
                static int s_movedLines = 0;
                static std::uint32_t s_movedLinesVisit = 0;   // a new keep, a new 40
                // Only the game's moves: its pathing, or seated. The player's own walking isn't logged (it spent the 40, tkk6).
                const bool gamesMove = g_freeSeen && s.logCameraAtKeep && s_movedLines < 40 &&
                                       (a_player->IsPathing() || a_player->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal);
                if (gamesMove) {
                    const float mx = at.x - g_free.view.x, my = at.y - g_free.view.y;
                    if (std::sqrt(mx * mx + my * my) > 0.2f) {
                        ++s_movedLines;
                        auto* const middle = a_player->currentProcess ? a_player->currentProcess->middleHigh : nullptr;
                        const auto furniture = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
                        REX::INFO("camera: the player moved {:.1f} units, out of furniture, to ({:.1f} {:.1f}) heading {:.1f}: sit state {}, furniture {:08X}, pathing {} "
                                  "([Debug] bLogCameraAtKeep)",
                            std::sqrt(mx * mx + my * my), at.x, at.y, math::Deg(a_player->data.angle.z), static_cast<int>(a_player->DoGetSitSleepState()),
                            furniture ? furniture->GetFormID() : 0u, a_player->IsPathing() ? 1 : 0);
                    }
                }
                if (g_keepVisits.load() != s_movedLinesVisit) { s_movedLinesVisit = g_keepVisits.load(); s_movedLines = 0; }
                // [Terminal] bKeepBeforeWalk: the game walking the player (its pathing; the player's own stick never is, tkk6): kept from
                // where they stood, before the walk's first step moves the view.
                const bool pathing = a_player->IsPathing();
                if (!pathing) g_walkLetGo = false;
                // bKeepPlace's alone: only a terminal's way in is such a walk (a bench's, a chair's and power armor's weren't: bnq, chr, pak),
                // and with bKeepPlace off a terminal's view is the game's, which a hold let go at its way in would break.
                if (s.terminalKeepBeforeWalk && s.terminalKeepPlace && g_freeSeen && a_player->parentCell == g_free.cell &&
                    pathing && !g_walkLetGo) {
                    g_term = g_free;
                    g_termKind = 0;
                    g_termOn = true;
                    g_termPending = true;
                    g_pendingWalkEnded = false;
                    g_pendingAt = std::chrono::steady_clock::now();
                    ++g_keepVisits;
                    g_termRestoring = false;
                    REX::INFO("camera: [Terminal] bKeepBeforeWalk: the game walks the player from ({:.1f} {:.1f} {:.1f}) heading {:.1f}: the view kept there "
                              "till it's known where to", g_term.view.x, g_term.view.y, g_term.view.z, math::Deg(g_term.view.heading));
                    return;
                }
                g_free = { { at.x, at.y, at.z, g_updateHeading }, a_player->data.angle.z, a_player->parentCell };
                g_freeSeen = true;
                return;
            }
            if (g_termPending) {
                const auto now = std::chrono::steady_clock::now();
                const auto release = [&](const std::string& a_why) {
                    g_termOn = false;
                    g_termPending = false;
                    g_walkLetGo = a_player->IsPathing();
                    g_free = { { at.x, at.y, at.z, g_updateHeading }, a_player->data.angle.z, a_player->parentCell };
                    g_keepEndedMs = NowMs();
                    const float rx = at.x - g_term.view.x, ry = at.y - g_term.view.y;
                    REX::INFO("camera: [Terminal] bKeepBeforeWalk: {}: the view the game's again, the player {:.0f} units from where they stood", a_why,
                        std::sqrt(rx * rx + ry * ry));
                };
                if (in) {
                    if (!Keeps(kind) || g_rideLetGo) { release("the walk was to furniture not kept"); return; }
                    if (kind == 3 && IsSeat(a_player)) { release("the walk was to a seat ([Camera] bSeatMovesView)"); return; }
                    g_termPending = false;
                    g_termKind = kind;
                    REX::INFO("camera: {}: the view kept at ({:.1f} {:.1f} {:.1f}) heading {:.1f}, from before the game's walk, as the {}'s way in moved the "
                              "player to ({:.1f} {:.1f} {:.1f}) heading {:.1f} ([Terminal] bKeepBeforeWalk)", KeptKey(kind), g_term.view.x, g_term.view.y,
                        g_term.view.z, math::Deg(g_term.view.heading), KeptName(kind), at.x, at.y, at.z, math::Deg(a_player->data.angle.z));
                    return;
                }
                if (a_player->parentCell != g_term.cell) { release("the player's in another cell"); return; }
                if (a_player->IsPathing()) {
                    if (now - g_pendingAt > std::chrono::duration<float>(s.terminalWalkMostSeconds))
                        release(std::format("the game walked the player for {:.1f} seconds ([Terminal] fWalkMostSeconds): not a way in", s.terminalWalkMostSeconds));
                    return;
                }
                if (!g_pendingWalkEnded) { g_pendingWalkEnded = true; g_walkEndedAt = now; }
                // Sitting in something not kept (a chair, a bed, power armor): released at once, not a second on.
                if (a_player->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) { release("the walk was to furniture not kept"); return; }
                if (now - g_walkEndedAt > std::chrono::duration<float>(s.terminalWalkEndSeconds))
                    release(std::format("the walk ended {:.1f} s ago in no terminal or bench ([Terminal] fWalkEndSeconds)", s.terminalWalkEndSeconds));
                return;
            }
            if (in && !g_termOn) {
                if (!Keeps(kind) || g_rideLetGo || !g_freeSeen || a_player->parentCell != g_free.cell) return;
                if (kind == 3 && IsSeat(a_player)) return;   // [Camera] bSeatMovesView: the seat view has it (UpdateSeat)
                g_term = g_free;
                g_termKind = kind;
                g_termOn = true;
                ++g_keepVisits;
                g_termRestoring = false;
                REX::INFO("camera: {}: the view kept at ({:.1f} {:.1f} {:.1f}) heading {:.1f} as the {}'s way in moved the player to ({:.1f} {:.1f} {:.1f}) heading {:.1f}",
                    KeptKey(kind), g_term.view.x, g_term.view.y, g_term.view.z, math::Deg(g_term.view.heading), KeptName(kind), at.x, at.y, at.z, math::Deg(a_player->data.angle.z));
                return;
            }
            const float dx = at.x - g_term.view.x, dy = at.y - g_term.view.y, dz = at.z - g_term.view.z;
            const float off = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (!in) g_seatedSeen = false;
            if (in && g_termOn && g_termKind == 3 && !g_termRestoring) {
                if (!g_seatedSeen) { g_seatedAt = at; g_seatedSeen = true; }
                const float rx = at.x - g_seatedAt.x, ry = at.y - g_seatedAt.y, rz = at.z - g_seatedAt.z;
                if (const float ride = std::sqrt(rx * rx + ry * ry + rz * rz); ride > kFurnitureRideUnits) {
                    g_termOn = false;
                    g_rideLetGo = true;
                    g_seatedSeen = false;
                    g_keepEndedMs = NowMs();
                    REX::INFO("camera: {}: the furniture carried the player {:.0f} units from where it sat them, a ride: the view the game's till they're out of it",
                        KeptKey(3), ride);
                }
                return;
            }
            if (!in && !g_termRestoring) {
                // Out of it: put the player back where the view is, facing as they faced, by the console's setpos and setangle (as the
                // harness places the player in every run), on the game's thread after this update. Not from another cell or from further
                // than fKeepPlaceMostUnits: then the view's the game's again where the player is.
                if (a_player->parentCell != g_term.cell || off > s.terminalKeepPlaceMostUnits) {
                    g_termOn = false;
                    g_keepEndedMs = NowMs();
                    REX::INFO("camera: {}: out of the {} {:.0f} units from the kept place{}, so not put back", KeptKey(g_termKind), KeptName(g_termKind), off,
                        a_player->parentCell != g_term.cell ? " in another cell" : "");
                    return;
                }
                const auto t = g_term;
                if (auto* task = F4SE::GetTaskInterface()) {
                    task->AddTask([t] {
                        float deg = std::fmod(math::Deg(t.angle), 360.0f);
                        if (deg < 0) deg += 360.0f;
                        RE::Console::ExecuteCommand(std::format("player.setpos x {:.2f}", t.view.x).c_str());
                        RE::Console::ExecuteCommand(std::format("player.setpos y {:.2f}", t.view.y).c_str());
                        RE::Console::ExecuteCommand(std::format("player.setpos z {:.2f}", t.view.z).c_str());
                        RE::Console::ExecuteCommand(std::format("player.setangle z {:.2f}", deg).c_str());
                    });
                }
                g_termRestoring = true;
                g_termRestoreAt = std::chrono::steady_clock::now();
                REX::INFO("camera: {}: out of the {} at ({:.1f} {:.1f} {:.1f}) heading {:.1f}, {:.0f} units from the kept place: putting the player back, heading {:.1f}",
                    KeptKey(g_termKind), KeptName(g_termKind), at.x, at.y, at.z, math::Deg(a_player->data.angle.z), off, math::Deg(g_term.angle));
                return;
            }
            if (g_termRestoring) {
                // The view stays until the player's back and facing as before, or a second on.
                const bool back = off < 2.0f && std::fabs(math::WrapPi(a_player->data.angle.z - g_term.angle)) < math::Rad(1.0f);
                if (back || std::chrono::steady_clock::now() - g_termRestoreAt > std::chrono::seconds(1)) {
                    g_termOn = false;
                    g_keepEndedMs = NowMs();
                    g_termRestoring = false;
                    g_termLogUpdates = 10;
                    REX::INFO("camera: {}: {}: the player at ({:.1f} {:.1f} {:.1f}) heading {:.1f}", KeptKey(g_termKind), back ? "put back" : "not back after a second",
                        at.x, at.y, at.z, math::Deg(a_player->data.angle.z));
                }
            }
        }

        // [Camera] sHideInFurniture: while the view's kept (a terminal, a bench, furniture), the game's animation objects named there are
        // hidden. They hang from the game's animated body, no longer where the view is: Vault 118's door console hangs its Pip-Boy cable,
        // NiNode 'AnimObjects\pipboyPlugAnimObject.nif', straight on the first-person root for the plug (vpc1 against vpc2, batch-1928),
        // and it crossed the view (the user's play test of 30 November, F10 22:17:30). On both roots; hidden till the game takes it off.
        void HideInFurniture(RE::PlayerCharacter* a_player)
        {
            static std::string s_list = "\x01";
            static std::vector<std::string> s_names;
            if (const auto& list = GetSettings().hideInFurniture; list != s_list) {
                s_list = list;
                s_names.clear();
                for (std::size_t at = 0; at <= list.size();) {
                    auto end = list.find(',', at);
                    if (end == std::string::npos) end = list.size();
                    std::string name = list.substr(at, end - at);
                    name.erase(0, name.find_first_not_of(" \t"));
                    name.erase(name.find_last_not_of(" \t") + 1);
                    std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    if (!name.empty()) s_names.push_back(std::move(name));
                    at = end + 1;
                }
            }
            static std::vector<const RE::NiAVObject*> s_hidden;   // what this hid: addresses, only compared with what's found, never followed
            if (s_names.empty() && s_hidden.empty()) return;
            const auto listed = [](const char* a_name) {
                const std::string_view n = a_name ? a_name : "";
                return std::ranges::any_of(s_names, [&](const std::string& w) {
                    return n.size() == w.size() && std::ranges::equal(n, w, [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == b; });
                });
            };
            const bool hide = g_termOn.load();
            std::vector<const RE::NiAVObject*> still;
            for (const bool first : { true, false }) {
                auto* const root = a_player->Get3D(first);
                auto* const node = root ? root->IsNode() : nullptr;
                if (!node) continue;
                for (auto& c : node->children) {
                    auto* const o = c.get();
                    if (!o) continue;
                    const bool mine = std::ranges::find(s_hidden, o) != s_hidden.end();
                    if (!listed(o->name.c_str())) {
                        if (mine && o->GetAppCulled()) {   // the list changed in the menu
                            o->SetAppCulled(false);
                            REX::INFO("camera: [Camera] sHideInFurniture: '{}' on the {} root shown again, not listed now", o->name.c_str(), first ? "first-person" : "body");
                        }
                        continue;
                    }
                    if (hide && !o->GetAppCulled()) {
                        o->SetAppCulled(true);
                        REX::INFO("camera: [Camera] sHideInFurniture: '{}' on the {} root hidden while the view's kept", o->name.c_str(), first ? "first-person" : "body");
                        still.push_back(o);
                    } else if (mine) {
                        // Kept hidden till the game takes it off: the way out ends the keep while the plug's still hung (vph1: shown
                        // again at the put-back, the anim object still there). The game hangs it culled and shows it a moment later
                        // (vph3's tree at 9.5 s), so a show of its own after this one is undone too.
                        if (!o->GetAppCulled()) o->SetAppCulled(true);
                        still.push_back(o);
                    }
                }
            }
            s_hidden = std::move(still);
        }

        // [UI] bBenchQuickStand. A bench's menu closed leaves the player in its way out, the camera "animated" (state 7) and the controls
        // locked, for about a second (the user's play log of 2026-11-21, 10:36:50.45 to 51.45: "I'm still prevented from moving for about a
        // second"). As its menu closes, the game's own quick stop of the furniture (Actor::StopInteractingQuick, 0x140cdbfa0, ID 2231227,
        // which the game uses for an actor whose chair unloads) ends it at once: sit state 0, so [UI] bBenchKeepPlace puts the player back
        // the same update. Its second argument, which moves the actor to the furniture's way out, is off: the put-back places them.
        void QuickStand(RE::PlayerCharacter* a_player)
        {
            static bool s_wasOpen = false;
            static const RE::BSFixedString& examine = Forever<RE::BSFixedString>("ExamineMenu");
            static const RE::BSFixedString& cooking = Forever<RE::BSFixedString>("CookingMenu");
            auto* const ui = RE::UI::GetSingleton();
            const bool open = ui && (menus::IsOpen(ui, examine) || menus::IsOpen(ui, cooking));
            const bool closed = s_wasOpen && !open;
            s_wasOpen = open;
            if (!closed || !GetSettings().benchQuickStand || KeptFurniture(a_player) != 2) return;
            auto* const task = F4SE::GetTaskInterface();
            if (!task) return;
            const int before = static_cast<int>(a_player->DoGetSitSleepState());
            task->AddTask([before] {
                auto* const p = RE::PlayerCharacter::GetSingleton();
                if (!p || p->DoGetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal) return;
                const int was = static_cast<int>(p->DoGetSitSleepState());
                p->StopInteractingQuick(true, false, true);
                REX::INFO("camera: [UI] bBenchQuickStand: the bench's menu closed at sit state {} ({} as the stop ran): stopped at once, sit state now {}", before, was,
                    static_cast<int>(p->DoGetSitSleepState()));
            });
        }

        struct SeatView
        {
            bool       on = false;
            float      standHeight = 145.0f;   // the head over the feet as the seat began
            seat::Glide glide;
            math::Vec3 shown{};                // the feet shown
            bool       latched = false;        // the way in's last feet, against the player's place, for the seated time
            math::Vec3 latch{};
            bool       seated = false;         // seated in first person once: the way out's state 9 is after it
            bool       turned = false;         // bSeatTurnsView done
            int        fade = 0;               // bFadeIntoSitting: 0 none, 1 out into the seat, 2 back in, 3 out of it, 4 back in
            std::chrono::steady_clock::time_point fadeAt{}, lastAt{};
        };
        SeatView           g_seatView;
        HeldPlace          g_seat;             // the feet and heading PlaceCamera takes while g_seatOn; written before it
        std::atomic<bool>  g_seatOn{ false };
        std::atomic<float> g_seatFade{ 0 };
        std::atomic<bool>  g_seatWayInBlack{ false };   // fade 1 or 3: SeatWayInBlack
        // [Camera] bFadeIntoSitting with [Looks] bThirdPerson: the looks menu closed in the seat it opened from (Doc Crocker's chair), the
        // seat's way out asked to fade, and the menu's view held till it's black.
        std::atomic<bool>  g_looksSeatFadeAsked{ false };
        bool               g_looksFadeHeld = false;
        std::chrono::steady_clock::time_point g_looksFadeHeldAt{};

        bool BodyHeadAt(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out);
        // [Looks] bThirdPerson: while LooksMenu is up (the mirror, the barber, the surgeon, showlooksmenu), the game's third-person
        // camera, which draws the head as it should (in first person the flat game draws it as a bald pointed skull, the play test of
        // 2026-11-20, item 4), and the view in front of the player facing them, as FO4VR's Game.PlaceHMDCharGen puts it (48 units ahead
        // of the player's furniture, turned round). The user's answer to Q2 of 2026-11-21: "Go with option a". The camera update's thread.
        HeldPlace         g_looks;
        std::atomic<bool> g_looksOn{ false };
        bool              g_looksForced = false;   // the menu found the camera in first person: put back to it as it closes
        // [Looks] fSettleSeconds: the player's place and heading g_looks was last placed from, when they last moved, and how often the
        // view has followed them since the menu came up.
        RE::NiPoint3      g_looksFrom;
        float             g_looksFromHeading = 0;
        std::chrono::steady_clock::time_point g_looksMovedAt{};
        int               g_looksFollowed = 0;
        bool              g_looksSettleSaid = false;

        // The view in front of the player facing them. Seated ([Camera] bSeatMovesView), at the seat's feet, the body's head less its height
        // over the feet as the seat began, which put your eyes at the seated head: at the player's, the view was at a standing head over the
        // seated one in Doc Crocker's chair (the user's play test of 6 December). The seat's own view may not be there yet in
        // bFadeIntoSitting's black.
        void PlaceLooks(RE::PlayerCharacter* a_player)
        {
            const auto& at = a_player->data.location;
            const float h = a_player->data.angle.z;   // the game's forward is (sin, cos) of the heading
            RE::NiPoint3 head;
            const float feet = !g_seatOn ? at.z : BodyHeadAt(a_player, head) ? head.z - g_seatView.standHeight : g_seat.z;
            const float ahead = GetSettings().looksAheadUnits;
            g_looks = { at.x + std::sin(h) * ahead, at.y + std::cos(h) * ahead, feet, math::WrapPi(h + math::kPi) };
            g_looksFrom = at;
            g_looksFromHeading = h;
        }

        // [Looks] fSettleSeconds, with [Camera] bFadeIntoSitting: the looks view has had the player still that long.
        bool LooksSettled()
        {
            const float settle = GetSettings().looksSettleSeconds;
            return settle <= 0 || std::chrono::duration<float>(std::chrono::steady_clock::now() - g_looksMovedAt).count() >= settle;
        }

        void LooksPlace(RE::PlayerCamera* a_cam, RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            static const RE::BSFixedString& name = Forever<RE::BSFixedString>("LooksMenu");
            auto* const ui = RE::UI::GetSingleton();
            const bool up = s.looksThirdPerson && ui && menus::IsOpen(ui, name);
            auto* const task = F4SE::GetTaskInterface();
            const bool first = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
            // The menu gone with the camera forced: the view stays in front of the character till the game's camera is first person
            // again (lkt3: one update in third person after the close held the view at the player facing the Looks view's way, 180
            // degrees off), at most a second.
            static bool s_leaving = false;
            static std::chrono::steady_clock::time_point s_leftAt{};
            if (up && s_leaving) {
                s_leaving = false;
                if (first && task) task->AddTask([] { RE::Console::ExecuteCommand("cgf \"Game.ForceThirdPerson\""); });
                REX::INFO("camera: [Looks] bThirdPerson: LooksMenu up again before first person was back: third person again");
                return;
            }
            if (!up && g_looksOn && g_looksForced) {
                const auto now = std::chrono::steady_clock::now();
                if (!s_leaving) {
                    s_leaving = true;
                    s_leftAt = now;
                    if (task) task->AddTask([] { RE::Console::ExecuteCommand("cgf \"Game.ForceFirstPerson\""); });
                    REX::INFO("camera: [Looks] bThirdPerson: LooksMenu gone: the game's camera back to first person, the view held till it is");
                }
                if (!first && now - s_leftAt < std::chrono::seconds(1)) return;
                s_leaving = false;
                g_looksOn = false;
                g_looksForced = false;
                REX::INFO("camera: [Looks] bThirdPerson: the view's the player's again, {} ms after the menu went{}",
                    std::chrono::duration_cast<std::chrono::milliseconds>(now - s_leftAt).count(), first ? "" : ", still not in first person");
                return;
            }
            // Held for the seat's fade: let go once it's black, out of the seat, or after fSitFadeMostSeconds.
            if (g_looksFadeHeld) {
                const float held = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_looksFadeHeldAt).count();
                if (up) { g_looksFadeHeld = false; return; }
                if (g_seatFade.load() >= 0.999f || !g_seatOn || held >= s.sitFadeMostSeconds) {
                    g_looksFadeHeld = false;
                    g_looksOn = false;
                    REX::INFO("camera: [Looks] bThirdPerson: the view's the seat's again after {:.2f} s, {} ([Camera] bFadeIntoSitting)", held,
                        g_seatFade.load() >= 0.999f ? "in the black" : !g_seatOn ? "out of the seat" : "at fSitFadeMostSeconds");
                }
                return;
            }
            // [Looks] fSettleSeconds: the menu up, the view follows the player while the game still moves them. Doc Crocker's chair opens
            // the menu mid-sit: the view was placed from (1076.5 -707.0) heading 118.3, and the player sat at (1104.9 -673.9) heading
            // 147.3 0.6 s later, so the view looked at the chair 48 degrees off its own way (the user's play test of 6 December, F10 19:43).
            // Only till they've been still that long: after that the menu's own turning of the character leaves the view where it is.
            if (up && g_looksOn && s.looksSettleSeconds > 0 && !g_looksSettleSaid) {
                const auto& at = a_player->data.location;
                const float dx = at.x - g_looksFrom.x, dy = at.y - g_looksFrom.y, dz = at.z - g_looksFrom.z;
                const float turned = std::fabs(math::WrapPi(a_player->data.angle.z - g_looksFromHeading));
                const auto now = std::chrono::steady_clock::now();
                RE::NiPoint3 head;   // seated, the head going down into the seat moves the view's height too
                const float sunk = g_seatOn && BodyHeadAt(a_player, head) ? std::fabs(head.z - g_seatView.standHeight - g_looks.z) : 0.0f;
                if (dx * dx + dy * dy + dz * dz > 1.0f || turned > math::Rad(1.0f) || sunk > 3.0f) {
                    const float moved = std::sqrt(dx * dx + dy * dy + dz * dz);
                    PlaceLooks(a_player);
                    g_looksMovedAt = now;
                    if (g_looksFollowed++ < 6)
                        REX::INFO("camera: [Looks] bThirdPerson: the player moved {:.1f} units and turned {:.1f} degrees: the view at ({:.1f} {:.1f} {:.1f}) "
                                  "heading {:.1f} now ([Looks] fSettleSeconds)", moved, math::Deg(turned), g_looks.x, g_looks.y, g_looks.z, math::Deg(g_looks.heading));
                } else if (LooksSettled()) {
                    g_looksSettleSaid = true;
                    REX::INFO("camera: [Looks] bThirdPerson: the player still {:.2f} s: the view stays at ({:.1f} {:.1f} {:.1f}) heading {:.1f}, after following "
                              "them {} times; it stays there now ([Looks] fSettleSeconds)", s.looksSettleSeconds, g_looks.x, g_looks.y, g_looks.z, math::Deg(g_looks.heading), g_looksFollowed);
                }
                return;
            }
            if (up == g_looksOn) return;
            if (!up && g_seatOn && s.fadeIntoSitting) {
                g_looksSeatFadeAsked = true;
                g_looksFadeHeld = true;
                g_looksFadeHeldAt = std::chrono::steady_clock::now();
                REX::INFO("camera: [Looks] bThirdPerson: LooksMenu gone in its seat: the view held in front of the body till the way out's black ([Camera] bFadeIntoSitting)");
                return;
            }
            if (up) {
                const auto& at = a_player->data.location;
                const float h = a_player->data.angle.z;
                PlaceLooks(a_player);
                const float feet = g_looks.z;
                g_looksMovedAt = std::chrono::steady_clock::now();
                g_looksFollowed = 0;
                g_looksSettleSaid = false;
                g_looksForced = first;
                g_looksOn = true;
                if (g_looksForced && task) task->AddTask([] { RE::Console::ExecuteCommand("cgf \"Game.ForceThirdPerson\""); });
                REX::INFO("camera: [Looks] bThirdPerson: LooksMenu up: the view at ({:.1f} {:.1f} {:.1f}), {:.0f} units ahead of the player at ({:.1f} {:.1f} {:.1f}) "
                          "heading {:.1f}, turned to face them{}{}", g_looks.x, g_looks.y, g_looks.z, s.looksAheadUnits, at.x, at.y, at.z, math::Deg(h),
                    g_looksForced ? "; the game's camera to third person" : "", g_seatOn ? std::format("; seated: the feet {:.1f} under the player's", at.z - feet) : std::string{});
                return;
            }
            g_looksOn = false;   // the camera wasn't forced: nothing to wait for
            REX::INFO("camera: [Looks] bThirdPerson: LooksMenu gone: the view's the player's again");
        }

        // [Camera] sFollowStates: the game's camera is in a state listed there, other than first person.
        bool FollowsBody(const RE::PlayerCamera* a_cam)
        {
            const auto& s = GetSettings();
            if (g_looksOn) return false;   // [Looks] bThirdPerson
            if (armorspeed::Active()) return false;   // [Camera] fPowerArmorTransitionSpeed: held, as a sped-up follow lurches
            if (s.followStates.empty() || !a_cam->currentState) return false;
            const auto state = a_cam->currentState->id.get();
            return state != RE::CameraState::kFirstPerson && math::CameraStateListed(s.followStates, static_cast<int>(state));
        }

        // The third-person model's head bone, where the animation has it.
        bool BodyHeadAt(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out)
        {
            static const RE::BSFixedString& s_head = Forever<RE::BSFixedString>("Head");
            auto* third = a_player ? a_player->Get3D(false) : nullptr;
            auto* head = third ? third->GetObjectByName(s_head) : nullptr;
            if (!head) return false;
            a_out = head->world.translate;
            return true;
        }

        // [Camera] bSeatMovesView: in a seat (IsSeat) the view goes where the body's head goes. The way in walks the body from where the
        // game put it, turns it and sits it (camera state 9; fur0: the head from 145 units over the feet to 104.6 in 3.4 s), and the way
        // out stands it up. The feet under the view are the head's place less the head's height over the feet as the seat began. Seated,
        // in first person, the third-person head isn't updated (fur0: left 38 units from the seat), so the feet the way in ended on are
        // kept against the player's place. The game's jumps (the way in's first frame moved the player and body 48 units at once, the way
        // out's first frame had the stale head) go into an offset eased out at fSeatGlideUnitsPerSecond (SeatLogic.h), and so does the
        // step back to the player's own place once out. bSeatTurnsView: seated, the view faces the way the seat does, turned at once
        // as a snap turn is. bFadeIntoSitting: still while it fades out, moved in the black, faded back in; the same standing up.

        void UpdateSeat(const RE::PlayerCamera* a_cam, RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            auto& v = g_seatView;
            const auto now = std::chrono::steady_clock::now();
            const bool isSeat = IsSeat(a_player);
            const auto sit = a_player->DoGetSitSleepState();
            const bool first = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
            const auto& at = a_player->data.location;
            const math::Vec3 here{ at.x, at.y, at.z };
            if (isSeat && !v.on && !g_looksOn) {
                v = {};
                v.on = true;
                v.lastAt = now;
                // Where the view was: the last update out of furniture, as the way in's first frame has already moved the player.
                v.shown = g_freeSeen ? math::Vec3{ g_free.view.x, g_free.view.y, g_free.view.z } : here;
                g_seat.heading = g_freeSeen ? g_free.view.heading : g_updateHeading;
                if (RE::NiPoint3 head; BodyHeadAt(a_player, head) && head.z - at.z > 60.0f && head.z - at.z < 250.0f) v.standHeight = head.z - at.z;
                v.fade = s.fadeIntoSitting ? 1 : 0;
                v.fadeAt = now;
                REX::INFO("camera: a seat ([Camera] bSeatMovesView): the view from ({:.1f} {:.1f} {:.1f}) heading {:.1f}, the head {:.1f} over the feet{}", v.shown.x, v.shown.y,
                    v.shown.z, math::Deg(g_seat.heading), v.standHeight, v.fade ? "; fading out ([Camera] bFadeIntoSitting)" : "");
            }
            if (!v.on) {
                g_seatOn = false;
                g_seatFade = 0;
                g_seatWayInBlack = false;
                return;
            }
            const float dt = std::min(0.1f, std::chrono::duration<float>(now - v.lastAt).count());
            v.lastAt = now;
            // The feet the body gives: its head's, outside first person; seated in first person, the way in's last, with the player.
            math::Vec3 target = here;
            RE::NiPoint3 head;
            if (isSeat && !first && BodyHeadAt(a_player, head)) {
                target = { head.x, head.y, head.z - v.standHeight };
                if (!v.seated) { v.latch = math::Sub(target, here); v.latched = true; }
            } else if (isSeat && v.latched) {
                target = math::Add(here, v.latch);
            }
            const bool seatedNow = isSeat && first && sit == RE::SIT_SLEEP_STATE::kIsSitting;
            if (seatedNow && !v.seated) {
                v.seated = true;
                REX::INFO("camera: seated ([Camera] bSeatMovesView): the feet at ({:.1f} {:.1f} {:.1f}), {:.1f} under the player's", target.x, target.y, target.z, here.z - target.z);
            }
            // bSeatTurnsView: once seated, the way the game sits the player (at once, or in the black of bFadeIntoSitting).
            const auto turn = [&] {
                if (!s.seatTurnsView || v.turned || !v.seated) return;
                v.turned = true;
                REX::INFO("camera: seated: the view turned {:.1f} degrees to face the way the seat does ([Camera] bSeatTurnsView)", math::Deg(math::WrapPi(a_player->data.angle.z - g_seat.heading)));
                g_seat.heading = a_player->data.angle.z;
            };
            bool jumped = false;
            const math::Vec3 glided = seat::Step(v.glide, target, v.shown, dt, s.seatGlideUnitsPerSecond, &jumped);
            // The looks menu gone in this seat (LooksPlace): the way out fades from here, timed from now.
            if (g_looksSeatFadeAsked.exchange(false) && v.fade != 1 && v.fade != 3) {
                v.fade = 3;
                v.fadeAt = now;
                REX::INFO("camera: the way out of the seat, the looks menu gone: fading out ([Camera] bFadeIntoSitting)");
            }
            const float fadeFor = std::chrono::duration<float>(now - v.fadeAt).count();
            const auto phase = [&](int a_to) { v.fade = a_to; v.fadeAt = now; };
            switch (v.fade) {
            case 1:   // into the seat: still till black and seated, then there at once
                if (!isSeat) { v.glide = {}; seat::Step(v.glide, here, here, 0, 1); v.shown = here; phase(4); break; }
                if (fadeFor >= s.sitFadeSeconds && v.seated) {
                    v.glide = {};
                    v.shown = seat::Step(v.glide, target, target, 0, 1);
                    turn();
                    phase(2);
                    REX::INFO("camera: seated in the black: the view moved there, fading back in ([Camera] bFadeIntoSitting)");
                } else if ((g_looksOn && LooksSettled()) || fadeFor >= s.sitFadeMostSeconds) {
                    // Never seated in first person: Doc Crocker's chair opens the looks menu in camera state 9 (the user's play test of
                    // 5 December, black till they left). The menu's view once the player's still in it ([Looks] fSettleSeconds: the sit
                    // still moved them 0.6 s after the menu came up, 6 December), or the seat's at the time limit.
                    v.glide = {};
                    v.shown = seat::Step(v.glide, target, target, 0, 1);
                    phase(2);
                    REX::INFO("camera: {} in the black, sit state {}: fading back in ([Camera] bFadeIntoSitting{})", g_looksOn ? "the looks menu has the view" : "not seated",
                        static_cast<int>(sit), g_looksOn ? "" : ", fSitFadeMostSeconds");
                }
                break;
            case 3:   // out of the seat: still till black and out, then at the player's place
                if (fadeFor >= s.sitFadeSeconds && !isSeat) {
                    v.glide = {};
                    v.shown = seat::Step(v.glide, here, here, 0, 1);
                    phase(4);
                    REX::INFO("camera: out of the seat in the black: the view at the player's place, fading back in ([Camera] bFadeIntoSitting)");
                } else if (fadeFor >= s.sitFadeMostSeconds) {
                    v.glide = {};
                    v.shown = seat::Step(v.glide, here, here, 0, 1);
                    phase(4);
                    REX::INFO("camera: still in the seat in the black, sit state {}: the view at the player's place, fading back in ([Camera] fSitFadeMostSeconds)", static_cast<int>(sit));
                }
                break;
            default:
                v.shown = glided;
                if (jumped) REX::INFO("camera: the seat's feet jumped to ({:.1f} {:.1f} {:.1f}): eased out at {:.0f} units a second ([Camera] fSeatGlideUnitsPerSecond)",
                    target.x, target.y, target.z, s.seatGlideUnitsPerSecond);
                turn();
                // bFadeIntoSitting: the way out begins (the camera leaves first person, or the sit state moves on): fade out where seated.
                if (s.fadeIntoSitting && v.seated && v.fade != 4 && (!first || !isSeat || sit != RE::SIT_SLEEP_STATE::kIsSitting)) {
                    phase(3);
                    REX::INFO("camera: the way out of the seat: fading out ([Camera] bFadeIntoSitting)");
                }
                if (v.fade == 2 && fadeFor >= s.sitFadeSeconds) v.fade = 0;
                break;
            }
            const float inPhase = std::chrono::duration<float>(now - v.fadeAt).count();   // since a phase set above, if one was
            if (v.fade == 4 && inPhase >= s.sitFadeSeconds) v.fade = 0;
            g_seatFade = seat::FadeAlpha(v.fade, inPhase, s.sitFadeSeconds);
            g_seatWayInBlack = v.fade == 1 || v.fade == 3;
            // Out of the seat, eased back to the player's place and not fading: over. The player's heading is the view's, so it doesn't turn.
            if (!isSeat && v.fade == 0 && math::Length(v.glide.offset) == 0) {
                v.on = false;
                g_seatOn = false;
                g_seatWayInBlack = false;
                REX::INFO("camera: out of the seat ([Camera] bSeatMovesView): the view at the player's place, the player's heading {:.1f} to the view's {:.1f}",
                    math::Deg(a_player->data.angle.z), math::Deg(g_seat.heading));
                a_player->data.angle.z = g_seat.heading;
                return;
            }
            g_seat.x = v.shown.x;
            g_seat.y = v.shown.y;
            g_seat.z = v.shown.z;
            g_seatOn = true;
            static auto s_logAt = std::chrono::steady_clock::time_point{};
            if (now >= s_logAt) {
                s_logAt = now + std::chrono::milliseconds(250);
                REX::INFO("camera: the seat's view: feet ({:.1f} {:.1f} {:.1f}), the target ({:.1f} {:.1f} {:.1f}), {:.1f} still to ease; sit state {}, {}, fade {} {:.2f}",
                    v.shown.x, v.shown.y, v.shown.z, target.x, target.y, target.z, math::Length(v.glide.offset), static_cast<int>(sit), first ? "first person" : "camera state 9 or other",
                    v.fade, g_seatFade.load());
            }
        }

        // [Camera] sFirstPersonStates: the game's camera is in a state listed there, other than first person; or in sFollowStates.
        bool HeldOverPlayer(const RE::PlayerCamera* a_cam)
        {
            const auto& s = GetSettings();
            if (g_looksOn) return false;   // [Looks] bThirdPerson: the body shown, the view in front of it
            // [Camera] bSeatMovesView: the view's at the body's head, so the body isn't drawn but in first person
            if (g_seatOn && a_cam->currentState && a_cam->currentState->id.get() != RE::CameraState::kFirstPerson) return true;
            if (FollowsBody(a_cam) || armorspeed::Active()) return true;
            if (s.firstPersonStates.empty() || !a_cam->currentState) return false;
            const auto state = a_cam->currentState->id.get();
            return state != RE::CameraState::kFirstPerson && math::CameraStateListed(s.firstPersonStates, static_cast<int>(state));
        }

        void ApplyHeadset(RE::PlayerCamera* a_cam)
        {
            ++g_cameraUpdates;
            armorspeed::Update(a_cam);   // [Camera] fPowerArmorTransitionSpeed, before the hold below reads Active()
            {   // each change of the game's camera state, for the logs
                static int s_state = -2;
                const int state = a_cam->currentState ? static_cast<int>(a_cam->currentState->id.get()) : -1;
                if (state != s_state) {
                    REX::INFO("camera: the game's camera state is now {} ({})", state, state >= 0 && state < 13 ? math::kCameraStateNames[state] : "none");
                    s_state = state;
                }
            }
            {   // Furniture, for the logs: each change of the player's sit or sleep state, or of the camera's while in furniture, then every
                // quarter second for 6 s: the furniture, where the player and the body's head are, and whether the body is culled.
                static int s_sit = 0, s_cam = -2;
                static std::chrono::steady_clock::time_point s_until{}, s_next{};
                if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                    const int sit = static_cast<int>(player->DoGetSitSleepState());
                    const int cam = a_cam->currentState ? static_cast<int>(a_cam->currentState->id.get()) : -1;
                    const auto now = std::chrono::steady_clock::now();
                    if (sit != s_sit || (cam != s_cam && (sit != 0 || s_sit != 0))) {
                        s_until = now + std::chrono::seconds(6);
                        s_next = now;
                    }
                    s_sit = sit;
                    s_cam = cam;
                    if (now < s_until && now >= s_next) {
                        s_next = now + std::chrono::milliseconds(250);
                        auto* const middle = player->currentProcess ? player->currentProcess->middleHigh : nullptr;
                        const auto furniture = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
                        auto* const base = furniture ? furniture->GetObjectReference() : nullptr;
                        auto* const third = player->Get3D(false);
                        RE::NiPoint3 head{};
                        const bool seen = BodyHeadAt(player, head);
                        const auto& at = player->data.location;
                        REX::INFO("camera: furniture: sit state {}, camera state {}; {}; the player at ({:.1f} {:.1f} {:.1f}) heading {:.1f}; the body's head {}{}", sit, cam,
                            base ? std::format("in {:08X} (base {:08X}, kind {})", furniture->GetFormID(), base->GetFormID(), KeptFurniture(player)) : std::string("no furniture"),
                            at.x, at.y, at.z, math::Deg(player->data.angle.z),
                            seen ? std::format("at ({:.1f} {:.1f} {:.1f}), {:.1f} above the player", head.x, head.y, head.z, head.z - at.z) : std::string("not found"),
                            third && third->GetAppCulled() ? ", the body culled" : "");
                    }
                }
            }
            const auto& s = GetSettings();
            if (!s.headTracking) return;
            if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                QuickStand(player);
                KeepPlaceAtTerminal(player);
                HideInFurniture(player);   // [Camera] sHideInFurniture
                UpdateSeat(a_cam, player);   // [Camera] bSeatMovesView
                LooksPlace(a_cam, player);
            }
            {   // [Camera] sFirstPersonStates: in those states the view's held over the player (PlaceCamera), so the player's own body isn't
                // drawn, as in first person: the game shows it outside first person, a body seen from 230 units at a death (run dth2).
                static bool s_hidden = false;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const third = player ? player->Get3D(false) : nullptr;
                const bool held = HeldOverPlayer(a_cam);
                const bool follows = held && FollowsBody(a_cam);
                if (held && !g_heldOn && player) {
                    g_held = { player->data.location.x, player->data.location.y, player->data.location.z, g_updateHeading };
                    g_followFrom = g_held;
                    g_followHeadSeen = follows && BodyHeadAt(player, g_followHead);
                    g_heldOn = true;
                } else if (!held && g_heldOn) {
                    g_heldOn = false;
                }
                // [Camera] sFollowStates: the view goes as far as the body's head has since the state began, in all three; the heading
                // stays, turned only by your own head. The player's place doesn't move through the way into power armor: the game
                // snaps it about (the user's log of 16:54:03: 300 units off, then where the armor is at the end) while the body's
                // animation carries the head.
                if (follows && g_heldOn && player) {
                    RE::NiPoint3 head;
                    if (BodyHeadAt(player, head)) {
                        if (!g_followHeadSeen) { g_followHead = head; g_followHeadSeen = true; }
                        g_held.x = g_followFrom.x + (head.x - g_followHead.x);
                        g_held.y = g_followFrom.y + (head.y - g_followHead.y);
                        g_held.z = g_followFrom.z + (head.z - g_followHead.z);
                    }
                    static auto s_logAt = std::chrono::steady_clock::time_point{};
                    if (const auto now = std::chrono::steady_clock::now(); now >= s_logAt) {
                        s_logAt = now + std::chrono::milliseconds(250);
                        REX::INFO("camera: following the body's head (sFollowStates): the view ({:.0f} {:.0f} {:.0f}) from ({:.0f} {:.0f} {:.0f}); the head at ({:.0f} {:.0f} {:.0f}), the player at ({:.0f} {:.0f} {:.0f}) heading {:.0f}",
                            g_held.x, g_held.y, g_held.z, g_followFrom.x, g_followFrom.y, g_followFrom.z, head.x, head.y, head.z,
                            player->data.location.x, player->data.location.y, player->data.location.z, math::Deg(player->data.angle.z));
                    }
                }
                if (held && third) {
                    if (!third->GetAppCulled()) third->SetAppCulled(true);
                    if (!s_hidden) REX::INFO("camera: the view's held at ({:.0f} {:.0f} {:.0f}), heading {:.0f}, in camera state {} ({}), the body hidden",
                        g_held.x, g_held.y, g_held.z, math::Deg(g_held.heading), static_cast<int>(a_cam->currentState->id.get()),
                        FollowsBody(a_cam) ? "sFollowStates" : "sFirstPersonStates");
                    s_hidden = true;
                } else if (s_hidden && !held) {
                    s_hidden = false;
                    const bool first = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
                    if (third && !first) third->SetAppCulled(false);   // first person hides it itself
                    REX::INFO("camera: the view's the game's again, the body {}", first ? "left to first person" : "shown");
                }
            }
            const Frame frame = GetLatestFrame();
            // In adjust mode the sticks move the grip (Hands.cpp), not the player; nor with [Laser] bHandStickSteps while the laser works a
            // menu, when the laser hand's stick steps the menu, even one that doesn't pause the game. The stick has to come back before a snap.
            if (hands::Adjusting()) g_turnLast = {};
            else if (panel::StickHand() >= 0) { g_turnLast = {}; g_snapArmed = false; }
            else if (s.smoothTurn) SmoothTurn(frame);
            else SnapTurn(frame);
            RecentreChord(frame);
            const Pose pose = frame.head;
            if (!pose.valid) return;
            auto* root = a_cam->cameraRoot.get();
            if (!root) return;

            math::Mat3 hmd;
            std::memcpy(hmd.m, pose.rot, sizeof hmd.m);
            // [Camera] bRecentreWhenWorn: a recentre asked for while the runtime says the headset isn't worn waits until it is. The 28 Nov
            // play: a load recentred on the headset in standby, 0.9 m from where it was then worn and turned 34 degrees, and a held turn
            // swung the view round a point "0.5m off my right".
            static bool s_recentreWaitSaid = false;
            const bool waitForWorn = s.recentreWhenWorn && frame.headsetOff && g_anchorSet && g_recentre.load() && g_recentreWhenWorn.load();
            if (waitForWorn && !s_recentreWaitSaid) {
                s_recentreWaitSaid = true;
                REX::INFO("camera: a recentre waits until the headset is worn ([Camera] bRecentreWhenWorn)");
            }
            if (!g_anchorSet || (!waitForWorn && g_recentre.exchange(false))) {
                // The first anchor can't wait: there's none to draw by. Taken with the headset off, it's taken again once it's worn.
                // The user's 17:37 load set its first anchor during the load with the headset in standby (no earlier one).
                const bool provisional = !g_anchorSet && s.recentreWhenWorn && frame.headsetOff;
                g_anchor = math::AnchorAt(pose.pos[0], pose.pos[2], hmd);
                g_anchorSet = true;
                ++g_recentres;
                REX::INFO("camera: recentred at ({:.2f} {:.2f}) in the room, facing {:.0f} degrees{}", g_anchor.x, g_anchor.z, math::Deg(g_anchor.yaw),
                    provisional ? ", the headset off: again when it's worn ([Camera] bRecentreWhenWorn)" : s_recentreWaitSaid ? ", the headset worn now" : "");
                s_recentreWaitSaid = provisional;
                if (provisional) { g_recentreWhenWorn = true; g_recentre = true; }
            }

            const math::CameraAxes axes{ s.cameraForwardAxis, s.cameraUpAxis, s.cameraRightAxis };
            bool keptFromVats = false;
            if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                if (g_vatsHeld.exchange(false) && s.vatsKeepHeading && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn) {
                    REX::INFO("camera: VATS turned the player {:.1f} degrees and pitched {:.1f}; both put back, heading {:.1f}, as the view kept them ([VATS] bKeepHeading)",
                        math::Deg(math::WrapPi(player->data.angle.z - g_updateHeading)), math::Deg(player->data.angle.x - g_updatePitch), math::Deg(g_updateHeading));
                    player->data.angle.z = g_updateHeading;
                    player->data.angle.x = g_updatePitch;
                    keptFromVats = true;
                }
                g_updatePitch = player->data.angle.x;
            }
            // The game's own look direction this frame gives the heading the headset's forward is laid onto.
            const math::Mat3 gameRot = ToMat(root->world.rotate);
            float gameHeading = keptFromVats ? g_updateHeading : math::HeadingOf(math::Mul(gameRot, math::AxisVec(axes.forward)));
            // [Debug] bLogCamera: how far the game's root is turned off the player's own heading, as it changes, with the weapon's
            // state: a draw's or a reload's animation turning the first-person camera shows here (play-test item 6, 2026-11-20).
            if (s.logCamera) {
                if (auto* const player = RE::PlayerCharacter::GetSingleton(); player && a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson) {
                    static float s_off = 0;
                    const float off = math::Deg(math::WrapPi(gameHeading - player->data.angle.z));
                    if (std::fabs(off - s_off) > 0.05f) {
                        REX::INFO("camera: the game's root heading {:.2f} degrees off the player's, weapon state {}", off, static_cast<int>(player->weaponState));
                        s_off = off;
                    }
                }
            }
            // [Camera] bHeadingFromPlayer: in first person, the player's own heading, the root's turn off it taken out up to
            // fHeadingFromPlayerMaxDegrees: a draw's or a reload's animation turns the first-person camera a little off the player (0.15
            // degrees and back over 0.6 s for the 10mm, wsd1), and that turn came into the view. A turn past that still turns the view, less
            // those degrees, so nothing jumps where it crosses them.
            if (s.headingFromPlayer && !keptFromVats && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn) {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                if (player && a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson) {
                    const float off = math::WrapPi(gameHeading - player->data.angle.z);
                    const float most = math::Rad(s.headingFromPlayerMax);
                    gameHeading = math::WrapPi(gameHeading - std::clamp(off, -most, most));
                    static float s_most = 0;
                    static int s_frames = 0;
                    if (std::fabs(off) > math::Rad(0.01f)) { s_most = std::max(s_most, std::fabs(off)); ++s_frames; }
                    else if (s_frames > 0) {
                        // [Debug] bLogCamera only: with a rifle drawn the root sways a few hundredths of a degree all the time (cam2)
                        if (s.logCamera) REX::INFO("camera: the game's root turned up to {:.2f} degrees off the player's for {} updates (weapon state {}): the view kept the player's heading{} "
                                  "([Camera] bHeadingFromPlayer)", math::Deg(s_most), s_frames, static_cast<int>(player->weaponState),
                                  s_most > most ? std::format(" but for the {:.2f} past fHeadingFromPlayerMaxDegrees", math::Deg(s_most - most)) : std::string());
                        s_most = 0;
                        s_frames = 0;
                    }
                }
            }
            // [Camera] bUnwrittenRootKeepsHeading: on an update where the game hasn't turned the root itself, its turn is still the one NGVR
            // wrote, with the head's turn off the anchor in it. While the heading doesn't follow the head (a menu's open) the anchor stays,
            // so reading that back as the game's adds the head's turn again each such update: as a locker's menu opened with the head
            // turning, frames swung up to 78 degrees and back (lkrf, play-test item 27). The heading the last update used is the game's.
            if (s.unwrittenRootKeepsHeading && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn) {
                bool unwritten;
                { std::scoped_lock l(g_rootWroteMutex); unwritten = g_rootWroteSet && std::memcmp(&g_rootWrote, &root->local.rotate, sizeof g_rootWrote) == 0; }
                static int s_kept = 0, s_moved = 0, s_updates = 0;
                static float s_most = 0;
                static auto s_since = std::chrono::steady_clock::now();
                ++s_updates;
                if (unwritten) {
                    const float off = std::fabs(math::WrapPi(gameHeading - g_updateHeading));
                    ++s_kept;
                    if (off > 0.001f) { ++s_moved; s_most = std::max(s_most, off); }
                    gameHeading = g_updateHeading;
                }
                if (const auto now = std::chrono::steady_clock::now(); now - s_since >= std::chrono::seconds(1)) {
                    if (s_kept > 0)
                        REX::INFO("camera: in {} of the last {} updates the game left the camera's root turned as NGVR had it; {} of them would have turned the view, by up to {:.1f} degrees, so the heading stayed the last update's ([Camera] bUnwrittenRootKeepsHeading)",
                            s_kept, s_updates, s_moved, math::Deg(s_most));
                    s_kept = 0; s_moved = 0; s_updates = 0; s_most = 0; s_since = now;
                }
            }
            PlaceCamera(a_cam, frame, g_looksOn ? g_looks.heading : g_seatOn ? g_seat.heading : g_termOn ? g_term.view.heading : g_heldOn ? g_held.heading : gameHeading, true);
            // [Debug] bLogCamera, [Terminal] bKeepPlace: the view's yaw in the world (the heading with the head's turn off the anchor)
            // and the player's heading, while the player's being put back and for ten updates after: the hand back from the kept heading.
            if (s.logCamera && (g_termRestoring || g_termLogUpdates > 0)) {
                if (g_termLogUpdates > 0) --g_termLogUpdates;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const float viewYaw = math::WrapPi(g_updateHeading + math::WrapPi(math::TrackingYaw(hmd) - g_anchor.yaw));
                REX::INFO("camera: [Terminal] bKeepPlace: {}: the view's yaw {:.1f}, the player's heading {:.1f}", g_termRestoring ? "putting back" : "after",
                    math::Deg(viewYaw), player ? math::Deg(player->data.angle.z) : 0.0f);
            }
        }

        // Puts the head on the camera. From the game's update, a turn of the head also turns the player and the anchor, and that's kept. From the
        // render thread it's only for this picture, and the next update takes up the same turn itself.
        void PlaceCamera(RE::PlayerCamera* a_cam, const Frame& a_frame, float a_heading, bool a_fromUpdate)
        {
            const auto& s = GetSettings();
            const Pose pose = a_frame.head;
            auto* root = a_cam->cameraRoot.get();
            if (!pose.valid || !root) return;
            g_cameraSerial = a_frame.serial;
            math::Mat3 hmd;
            std::memcpy(hmd.m, pose.rot, sizeof hmd.m);
            const math::CameraAxes axes{ s.cameraForwardAxis, s.cameraUpAxis, s.cameraRightAxis };
            float heading = a_heading;
            math::PlayAnchor anchor = g_anchor;

            // Turning the head turns the player, and the anchor turns with it, so the view doesn't move for it: the game's forward is
            // where you look. Only walking around in first person: a menu or a scene has the heading to itself.
            auto* player = RE::PlayerCharacter::GetSingleton();
            const bool firstPerson = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
            // [Terminal] bKeepPlace, [UI] bBenchKeepPlace, [Looks] bThirdPerson: the kept heading stays, turned only by your own head, as in
            // a menu.
            const bool kept = g_termOn || g_looksOn;
            const HeldPlace& keptView = g_looksOn ? g_looks : g_term.view;
            // [Camera] bSeatMovesView: the seat's feet and heading, the heading turned only by your own head, as kept.
            const bool seated = g_seatOn && !kept;
            if (s.headingFollowsHead && player && firstPerson && !panel::HoldsPlayer() && !kept && !seated) {
                const float headYaw = math::TrackingYaw(hmd);
                const float delta = math::WrapPi(headYaw - anchor.yaw);
                anchor.yaw = headYaw;
                heading += delta;
                if (a_fromUpdate) {
                    player->data.angle.z = math::WrapPi(player->data.angle.z + delta);
                    g_anchor.yaw = headYaw;
                }
            }
            if (a_fromUpdate) g_updateHeading = heading;   // goes with the anchor as it now stands
            g_playYaw = anchor.yaw;
            g_playHeading = heading;

            math::Gaze gz = math::GazeOf(math::Mul(math::RotY(anchor.yaw), hmd));
            const math::Mat3 turn = math::RotZ(-heading);
            gz.forward = math::Mul(turn, gz.forward);
            gz.up = math::Mul(turn, gz.up);
            gz.right = math::Mul(turn, gz.right);
            const math::Mat3 world = math::CameraRotation(gz, axes);

            // world = parentWorld * local
            math::Mat3 local = world;
            if (root->parent) local = math::Mul(math::Transpose(ToMat(root->parent->world.rotate)), world);
            FromMat(local, root->local.rotate);
            { std::scoped_lock l(g_rootWroteMutex); g_rootWrote = root->local.rotate; g_rootWroteSet = true; }
            // Height: the headset's height above the floor plus fHeightOffset, over the player's feet (the game's own
            // eye height otherwise). The root's parent has no offset here (its world equals its local).
            const float units = math::kUnitsPerMetre * s.worldScale;
            if (s.heightFromHeadset && player) {
                const float armorNow = s.powerArmorHeightOffset != 0 && RE::PowerArmor::ActorInPowerArmor(*player) ? s.powerArmorHeightOffset : 0.0f;
                // [Camera] bPowerArmorHeightHeld: a held view keeps the armor's height from as its hold began. The way out of the armor
                // has the player out of it on the frame the camera goes to state 9, or one before, so the height seen in the last 0.3 s
                // is the one taken.
                float armor = armorNow;
                {
                    static float s_armorSeen = 0, s_armorHeld = 0;
                    static bool s_wasHeld = false;
                    static auto s_armorSeenAt = std::chrono::steady_clock::time_point{};
                    const auto armorAt = std::chrono::steady_clock::now();
                    const bool heldNow = s.powerArmorHeightHeld && g_heldOn && HeldOverPlayer(a_cam);
                    if (heldNow && !s_wasHeld) {
                        s_armorHeld = armorNow == 0 && armorAt - s_armorSeenAt < std::chrono::milliseconds(300) ? s_armorSeen : armorNow;
                        REX::INFO("camera: the held view keeps {:.2f} m of power armor height ([Camera] bPowerArmorHeightHeld; {:.2f} m now)", s_armorHeld, armorNow);
                    } else if (!heldNow && s_wasHeld) {
                        REX::INFO("camera: the hold's over: {:.2f} m of power armor height ([Camera] bPowerArmorHeightHeld)", armorNow);
                    }
                    if (heldNow) armor = s_armorHeld;
                    s_wasHeld = heldNow;
                    if (armorNow != 0) { s_armorSeen = armorNow; s_armorSeenAt = armorAt; }
                }
                // [Camera] fSneakDropCm: lowered while sneaking, eased in and out over about a fifth of a second. Actor::IsSneaking
                // (2207655, 0x140666050) reads the actor state's stance, [actor+0x134] & 0x3800 == 0x800, as CommonLibF4's ActorState
                // has it (stance at +0x0C bit 11, the state at +0x128).
                static float s_drop = 0;
                static auto s_dropAt = std::chrono::steady_clock::now();
                const auto dropNow = std::chrono::steady_clock::now();
                const float dropDt = std::min(0.1f, std::chrono::duration<float>(dropNow - s_dropAt).count());
                s_dropAt = dropNow;
                const float dropWant = s.sneakDropCm > 0 && player->IsSneaking() ? s.sneakDropCm / 100.0f : 0.0f;
                s_drop += (dropWant - s_drop) * std::min(1.0f, dropDt / 0.2f);
                if (static bool s_sneakWas = false; (dropWant > 0) != s_sneakWas) {
                    s_sneakWas = dropWant > 0;
                    REX::INFO("camera: {} sneaking: the view {:.0f} cm under the headset's height", s_sneakWas ? "started" : "stopped", s_sneakWas ? s.sneakDropCm : 0.0f);
                }
                const float feet = seated ? g_seat.z : kept ? keptView.z : g_heldOn && HeldOverPlayer(a_cam) ? g_held.z : player->data.location.z;
                root->local.translate.z = feet + (pose.pos[1] + s.heightOffset + armor - s_drop) * units;
                // A lift changed while playing (the Calibrate page's steps): the eyes' new height over the feet, as written.
                static float s_lift = s.heightOffset;
                if (s.heightOffset != s_lift) {
                    s_lift = s.heightOffset;
                    REX::INFO("camera: fHeightOffset {:.2f}: the eyes {:.2f} m over the feet", s.heightOffset, (root->local.translate.z - player->data.location.z) / units);
                }
            }
            // Leaning: the head's offset from the anchor. If the game hasn't set the root's position since we last did, the old offset is
            // still in it, so it comes off first.
            if (s.positionalTracking) {
                static RE::NiPoint3 s_written;
                static math::Vec3 s_applied;
                auto& at = root->local.translate;
                if (at.x == s_written.x && at.y == s_written.y) { at.x -= s_applied.x; at.y -= s_applied.y; }
                // Walking, the game has the root some way behind the player (23 units at a run in 1.11.240), and swaying with its animation:
                // fine on a flat screen, but the view has to be over the body. In a scene or VATS, the game's place stands, unless
                // [Camera] sFirstPersonStates holds that state over the player too.
                if (seated) { at.x = g_seat.x; at.y = g_seat.y; }   // [Camera] bSeatMovesView
                else if (kept) { at.x = keptView.x; at.y = keptView.y; }   // [Terminal] bKeepPlace, [Looks] bThirdPerson
                else if (player && firstPerson) { at.x = player->data.location.x; at.y = player->data.location.y; }
                else if (g_heldOn && HeldOverPlayer(a_cam)) { at.x = g_held.x; at.y = g_held.y; }
                s_applied = math::OffsetInWorld(anchor, pose.pos[0], pose.pos[2], heading, units);
                at.x += s_applied.x; at.y += s_applied.y;
                s_written = at;
                g_written = { at.x, at.y, root->local.translate.z };
                g_lean = s_applied;
            }
            if (s.skipCameraUpdatePass) return;
            RE::NiUpdateData data;
            root->UpdateDownwardPass(data, 0);
            // The render camera may not hang off the root: set it as well.
            if (auto* worldCam = RE::Main::WorldRootCamera(); worldCam && worldCam->parent != root) {
                FromMat(world, worldCam->world.rotate);
                worldCam->UpdateWorldData(&data);
            }
        }

        REL::THookVFT<void(RE::PlayerCamera*)>* g_updateHook = nullptr;
        REL::THook<void(RE::PlayerCamera*)>*    g_callHookA = nullptr;
        REL::THook<void(RE::PlayerCamera*)>*    g_callHookB = nullptr;
        std::uint32_t g_frames = 0, g_viaVft = 0, g_viaA = 0, g_viaB = 0;

        void AfterUpdate(RE::PlayerCamera* a_cam)
        {
            slowwork::Timed whole("the camera update's work, all of it");
            slowwork::Run("physics::Update", [] { physics::Update(); });
            slowwork::Run("physics::KeepCasingsFromShots", [] { physics::KeepCasingsFromShots(); });
            // [Camera] bTreeEditsBetweenRenders: Throw and Reload change the first-person tree, so not while the world's drawn; Grab with
            // them, as Throw decides first whether a grip is a grab.
            if (treeguard::BeginEdit(GetSettings().treeEditsBetweenRenders)) {
                slowwork::Run("throwing::Update", [] { throwing::Update(); });   // before Grab's: a grip behind the back, or on a throwable, isn't a grab
                slowwork::Run("grab::Update", [] { grab::Update(); });     // reads last frame's reload::OwnsOffHand, which is fine: the reload wants the grip from where the hand is, before any press
                slowwork::Run("reload::Update", [] { reload::Update(); });
            }
            treeguard::EndEdit();
            slowwork::Run("melee::Update", [] { melee::Update(); });
            slowwork::Run("block::Update", [] { block::Update(); });
            slowwork::Run("softbody::Update", [] { softbody::Update(); });
            slowwork::Run("aggression::Update", [] { aggression::Update(); });
            slowwork::Run("heldwalk::Update", [] { heldwalk::Update(); });
            slowwork::Run("getup::Update", [] { getup::Update(); });
            slowwork::Run("playersize::Update", [] { playersize::Update(); });
            slowwork::Run("workshop::Update", [] { workshop::Update(); });
            slowwork::Run("questmarkers::Update", [] { questmarkers::Update(); });
            slowwork::Run("stealth::Update", [] { stealth::Update(); });
            slowwork::Run("holotape::Update", [] { holotape::Update(); });
            fpcull::Update();   // [Game] bGuardFirstPersonCull, [Debug] bLogFirstPersonCull: the root taken up, its SetAppCulled hooked
            UnstickFirstPerson();
            WatchDeath();
            slowwork::Run("vats::Update", [] { vats::Update(); });
            slowwork::Run("holsters::Update", [] { holsters::Update(); });
            ++g_frames;
            if (g_frames == 1 || g_frames % 1200 == 0)
                REX::INFO("camera: update {} (via vtable {}, call site A {}, call site B {})", g_frames, g_viaVft, g_viaA, g_viaB);
            if (auto* root = a_cam->cameraRoot.get(); root && (GetSettings().logCamera || g_frames % 600 == 0)) {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    REX::INFO("camera: the game has the root ({:.1f} {:.1f}) off the player at ({:.1f} {:.1f}), heading {:.1f}", root->local.translate.x - p->data.location.x,
                        root->local.translate.y - p->data.location.y, p->data.location.x, p->data.location.y, math::Deg(p->data.angle.z));
                }
            }
            // [Debug] bLogCamera: the player's furniture as it changes (its sit state, the reference it occupies and that one's form type,
            // its interacting state), with the place and heading: a terminal's way in moves the player onto its spot 0.65 s before
            // TerminalMenu comes up (run trm4).
            if (GetSettings().logCamera) {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    auto* const middle = p->currentProcess ? p->currentProcess->middleHigh : nullptr;
                    const auto furniture = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
                    auto* const base = furniture ? furniture->GetObjectReference() : nullptr;
                    const int sit = static_cast<int>(p->DoGetSitSleepState());
                    const int interacting = static_cast<int>(p->interactingState);
                    const std::uint32_t id = furniture ? furniture->GetFormID() : 0;
                    static int s_sit = -1, s_interacting = -1;
                    static std::uint32_t s_id = 0xFFFFFFFF;
                    if (sit != s_sit || interacting != s_interacting || id != s_id) {
                        s_sit = sit; s_interacting = interacting; s_id = id;
                        REX::INFO("camera: the player's sit state {}, furniture {:08X} (form type {}), interacting {}; at ({:.1f} {:.1f} {:.1f}) heading {:.1f}",
                            sit, id, base ? static_cast<int>(base->GetFormType()) : -1, interacting, p->data.location.x, p->data.location.y,
                            p->data.location.z, math::Deg(p->data.angle.z));
                    }
                }
            }
            const bool logFrame = GetSettings().logCamera && (g_frames == 1 || g_frames == 120 || g_frames % 1200 == 0);
            if (logFrame) { REX::INFO("camera: frame {} before", g_frames); LogCameraTree(a_cam); }
            slowwork::Run("ApplyHeadset", [a_cam] { ApplyHeadset(a_cam); });
            if (logFrame) { REX::INFO("camera: frame {} after", g_frames); LogCameraTree(a_cam); }
            if (auto* root = a_cam->cameraRoot.get()) {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    std::scoped_lock l(g_poseMutex);
                    g_headsetRoot[0] = root->world.translate.x - p->data.location.x;
                    g_headsetRoot[1] = root->world.translate.y - p->data.location.y;
                    g_headsetRoot[2] = root->world.translate.z - p->data.location.z;
                    g_headsetRootKnown = true;
                }
            }
            physics::LogHandsAgainstDrawn();
        }

        void HookedUpdate(RE::PlayerCamera* a_cam) { (*g_updateHook)(a_cam); ++g_viaVft; AfterUpdate(a_cam); }
        void HookedCallA(RE::PlayerCamera* a_cam) { (*g_callHookA)(a_cam); ++g_viaA; AfterUpdate(a_cam); }
        void HookedCallB(RE::PlayerCamera* a_cam) { (*g_callHookB)(a_cam); ++g_viaB; AfterUpdate(a_cam); }

        // [VATS] bKeepUpdating. In VATS the game disables the player's camera (TESCamera::enabled, +0x30), so its per-frame update
        // (ID 2248327, 0x141025e20, which holds call site A) returns at once, and AfterUpdate with it. The player's camera step (ID 2232922,
        // 0x140d5a670) still calls it each frame, at +0xc9, on the thread AfterUpdate runs on in play (ven7: 120 to 143 calls a second in
        // VATS, each one returning early, the camera's disabled). That call is hooked: when the update it makes doesn't reach
        // AfterUpdate, the hands' work runs there instead.
        REL::THook<void(RE::PlayerCamera*)>* g_stepUpdateHook = nullptr;
        std::atomic<std::uint32_t> g_stepUpdateCalls{ 0 }, g_skippedSteps{ 0 };

        void SkippedStep(const RE::PlayerCamera* a_cam)
        {
            const auto skipped = ++g_skippedSteps;
            const auto& s = GetSettings();
            if (s.vatsKeepHeading && a_cam && !a_cam->enabled) {
                static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
                if (auto* const ui = RE::UI::GetSingleton(); ui && menus::IsOpen(ui, kVats)) g_vatsHeld = true;
            }
            // Only while the trigger fires in VATS ([VATS] bFire): the flat VATS's playback is another case, not looked at.
            const bool run = s.vatsKeepUpdating && vats::TriggerFires();
            if (s.vatsLog && (skipped == 1 || skipped % 600 == 0))
                REX::INFO("camera: the camera's update returned early ({}): {} so far, {} updates; the hands' work {}",
                    a_cam && !a_cam->enabled ? "the camera's disabled" : "its target didn't resolve", skipped, g_frames, run ? "run here" : "not run");
            if (!run) return;
            // AfterUpdate's, in its order, but for melee (a hit by hand in VATS takes no AP, so it would be a free hit in slow time) and the
            // workshop (not in VATS). The camera itself is placed from the headset at the render, as it is whenever this update is late.
            physics::Update();
            physics::KeepCasingsFromShots();
            if (treeguard::BeginEdit(s.treeEditsBetweenRenders)) {
                throwing::Update();
                grab::Update();
                reload::Update();
            }
            treeguard::EndEdit();
            softbody::Update();
            questmarkers::Update();
            stealth::Update();
            vats::Update();
        }

        void HookedStepUpdate(RE::PlayerCamera* a_cam)
        {
            ++g_stepUpdateCalls;
            const auto before = g_frames;
            (*g_stepUpdateHook)(a_cam);
            if (g_frames == before) SkippedStep(a_cam);
        }

        void InstallVatsSteps()
        {
            const auto& s = GetSettings();
            if (!s.vatsKeepUpdating && !s.vatsLog) return;
            if (!callsite::CallsTo(2232922, 0xc9, 2248327)) {
                REX::WARN("camera: the camera step's call of the camera's update isn't as expected; [VATS] bKeepUpdating is off");
                return;
            }
            static REL::THook<void(RE::PlayerCamera*)> update{ "camera step, the camera's update", REL::ID{ 2232922 }, 0xc9, &HookedStepUpdate };
            g_stepUpdateHook = &update;
            update.Init();
            REX::INFO("camera: the camera step's call of the camera's update hooked: {}", update.Enable() ? "installed" : "FAILED");
        }

        // The game's vanity camera orbits the player in third person, after two minutes with no input (a moving headset isn't
        // input) or whenever bForceAutoVanityMode is set. It's off for good, not a setting: the user's decision.
        void RefuseVanityCamera(RE::PlayerCamera*)
        {
            static std::atomic_flag logged;
            if (!logged.test_and_set()) REX::INFO("camera: refused the vanity camera");
        }
    }

    // [Debug] bLogCamera: the left eye's camera as each frame renders it (Stereo.cpp CameraPlaced), against the frame before: a move of
    // more than 0.4 units or 0.5 degrees in one frame is logged, with where NGVR last put the root and whether a terminal or bench keeps
    // the view. For the lurch the user saw entering and leaving terminals (the play test of 2026-11-21, item 8): the stills, every half
    // second, can't show a few frames' move. A slower drift (the game's turn toward a terminal, under half a degree a frame: tka0) is
    // logged once it adds up to 2 units or 2 degrees since the last line, with how many frames it took.
    void WatchRenderCamera(RE::NiAVObject* a_root)
    {
        const auto& settings = GetSettings();
        if (!a_root || (!settings.logCamera && !settings.logCameraAtKeep)) return;
        static RE::NiPoint3 s_was{}, s_driftFrom{};
        static float s_yawWas = 0, s_driftYaw = 0;
        static bool s_seen = false;
        static int s_said = 0, s_driftFrames = 0;
        // Every frame's move and turn, logged or not, so a jump as a keep begins is seen: the last second's (bLogCameraAtKeep).
        struct Step { std::int64_t at; float moved, turned; };
        static Step s_steps[256]{};
        static int s_next = 0;
        const auto now = NowMs();
        const auto& p = a_root->world.translate;
        const auto& r = a_root->world.rotate;
        // The root's forward (its y axis, as the camera axes have it by default) on the ground: its heading.
        const float yaw = math::Deg(std::atan2(r.entry[0][1], r.entry[1][1]));
        float moved = 0, turned = 0, dx = 0, dy = 0, dz = 0;
        if (s_seen) {
            dx = p.x - s_was.x; dy = p.y - s_was.y; dz = p.z - s_was.z;
            moved = std::sqrt(dx * dx + dy * dy + dz * dz);
            turned = std::fabs(yaw - s_yawWas);
            if (turned > 180) turned = 360 - turned;
            s_steps[s_next] = { now, moved, turned };
            s_next = (s_next + 1) % 256;
        }
        s_was = p;
        s_yawWas = yaw;
        const bool wasSeen = s_seen;
        s_seen = true;
        // [Debug] bLogCameraAtKeep: logged only while a terminal or bench keeps the view and a second after, its own lines each visit, the
        // second after its own too; each watch ends with the most it moved and turned in a frame, kept and after, logged or not.
        static std::uint32_t s_visit = 0;
        static bool s_wasWatching = false;
        static float s_keptMoved = 0, s_keptTurned = 0, s_afterMoved = 0, s_afterTurned = 0;
        static int s_unsaid = 0, s_saidAfter = 0;
        bool atKeep = false;
        const bool kept = g_termOn.load();
        if (!settings.logCamera) {
            atKeep = kept || now - g_keepEndedMs.load() < 1000;
            if (!atKeep) {
                if (s_wasWatching)
                    REX::INFO("camera: the watch of visit {} ended: the most the left eye's camera moved in a frame while kept {:.1f} units, turned {:.1f} degrees; "
                              "in the second after, {:.1f} units, {:.1f} degrees; {} lines over the cap not logged ([Debug] bLogCameraAtKeep)",
                        s_visit, s_keptMoved, s_keptTurned, s_afterMoved, s_afterTurned, s_unsaid);
                s_wasWatching = false;
                return;
            }
        }
        if (atKeep && !s_wasWatching) {
            if (const auto visit = g_keepVisits.load(); visit != s_visit) { s_visit = visit; s_said = 0; s_saidAfter = 0; }
            s_keptMoved = s_keptTurned = s_afterMoved = s_afterTurned = 0;
            s_unsaid = 0;
            float mostMoved = 0, mostTurned = 0;
            for (const auto& st : s_steps)
                if (st.at && now - st.at <= 1000 && st.at != now) { mostMoved = std::max(mostMoved, st.moved); mostTurned = std::max(mostTurned, st.turned); }
            REX::INFO("camera: watching the left eye's camera while the view's kept, visit {} ([Debug] bLogCameraAtKeep); NGVR's place less the head's lean "
                      "({:.1f} {:.1f}), the kept place ({:.1f} {:.1f}) heading {:.1f}; the most it moved in a frame in the second before, {:.1f} units, and "
                      "turned, {:.1f} degrees", g_keepVisits.load(), g_written.x - g_lean.x, g_written.y - g_lean.y, g_term.view.x, g_term.view.y,
                math::Deg(g_term.view.heading), mostMoved, mostTurned);
            s_driftFrom = p; s_driftYaw = yaw; s_driftFrames = 0;
        }
        s_wasWatching = atKeep;
        if (atKeep && wasSeen) {
            float& mostMoved = kept ? s_keptMoved : s_afterMoved;
            float& mostTurned = kept ? s_keptTurned : s_afterTurned;
            mostMoved = std::max(mostMoved, moved);
            mostTurned = std::max(mostTurned, turned);
        }
        // While kept, 120 lines a visit; the second after, 60 of its own; bLogCamera alone, 300.
        int& said = atKeep && !kept ? s_saidAfter : s_said;
        const int cap = atKeep ? (kept ? 120 : 60) : 300;
        if (wasSeen && said >= cap && (moved > 0.4f || turned > 0.5f)) ++s_unsaid;
        if (wasSeen && said < cap) {
            if (moved > 0.4f || turned > 0.5f) {
                ++said;
                auto* player = RE::PlayerCharacter::GetSingleton();
                REX::INFO("camera: the left eye's camera moved {:.1f} units ({:.1f} {:.1f} {:.1f}) and turned {:.1f} degrees in a frame, to ({:.1f} {:.1f} {:.1f}) heading {:.1f}; "
                          "NGVR last put the root at ({:.1f} {:.1f} {:.1f}), less the head's lean ({:.1f} {:.1f}); the player at ({:.1f} {:.1f} {:.1f}); the view {}kept",
                    moved, dx, dy, dz, turned, p.x, p.y, p.z, yaw, g_written.x, g_written.y, g_written.z, g_written.x - g_lean.x, g_written.y - g_lean.y,
                    player ? player->data.location.x : 0.0f, player ? player->data.location.y : 0.0f, player ? player->data.location.z : 0.0f, g_termOn ? "" : "not ");
            }
            ++s_driftFrames;
            const float ex = p.x - s_driftFrom.x, ey = p.y - s_driftFrom.y, ez = p.z - s_driftFrom.z;
            const float drift = std::sqrt(ex * ex + ey * ey + ez * ez);
            float drifted = std::fabs(yaw - s_driftYaw);
            if (drifted > 180) drifted = 360 - drifted;
            if ((drift > 2.0f || drifted > 2.0f) && said < cap) {
                ++said;
                auto* player = RE::PlayerCharacter::GetSingleton();
                REX::INFO("camera: the left eye's camera drifted {:.1f} units ({:.1f} {:.1f} {:.1f}) and {:.1f} degrees over {} frames, to ({:.1f} {:.1f} {:.1f}) heading {:.1f}; "
                          "the player's heading {:.1f}; the view {}kept",
                    drift, ex, ey, ez, drifted, s_driftFrames, p.x, p.y, p.z, yaw, player ? math::Deg(player->data.angle.z) : 0.0f, g_termOn ? "" : "not ");
                s_driftFrom = p; s_driftYaw = yaw; s_driftFrames = 0;
            }
        } else if (!wasSeen) {
            s_driftFrom = p; s_driftYaw = yaw; s_driftFrames = 0;
        }
    }

    void LogSteps(const char* a_where)
    {
        REX::INFO("camera: {}: the camera step called the camera's update {} times, {} returned early; {} updates", a_where,
            g_stepUpdateCalls.load(), g_skippedSteps.load(), g_frames);
    }

    void RequestRecentre(bool a_whenWorn) { g_recentreWhenWorn = a_whenWorn; g_recentre = true; }
    int Recentres() { return g_recentres; }
    float PlayYaw() { return g_playYaw; }
    float PlayHeading() { return g_playHeading; }

    void SetLatestFrame(const Frame& a_frame) { std::scoped_lock l(g_poseMutex); const auto n = g_frame.serial + 1; g_frame = a_frame; g_frame.serial = n; }
    void SetLatestPoses(const Frame& a_poses)
    {
        std::scoped_lock l(g_poseMutex);
        g_frame.head = a_poses.head;
        for (int i = 0; i < 2; ++i) {
            auto& h = g_frame.hand[i];
            h.tracked = a_poses.hand[i].tracked;
            h.pose = a_poses.hand[i].pose;
            std::memcpy(h.rawPos, a_poses.hand[i].rawPos, sizeof h.rawPos);
        }
        g_poseGeneration.fetch_add(1, std::memory_order_relaxed);
    }
    void TakeLatestPoses(Frame& a_frame)
    {
        std::scoped_lock l(g_poseMutex);
        a_frame.head = g_frame.head;
        for (int i = 0; i < 2; ++i) {
            auto& h = a_frame.hand[i];
            h.tracked = g_frame.hand[i].tracked;
            h.pose = g_frame.hand[i].pose;
            std::memcpy(h.rawPos, g_frame.hand[i].rawPos, sizeof h.rawPos);
        }
    }
    std::uint64_t CameraFrameSerial() { return g_cameraSerial.load(); }
    bool LooksHeld() { return g_looksOn.load(); }
    std::uint64_t CameraUpdateCount() { return g_cameraUpdates.load(); }
    void PlaceCameraFromNewestPose()
    {
        const auto& s = GetSettings();
        auto* cam = RE::PlayerCamera::GetSingleton();
        if (!s.headTracking || !s.lateHeadPose || !g_anchorSet || !cam) return;
        const Frame frame = GetLatestFrame();
        const auto generation = g_poseGeneration.load(std::memory_order_relaxed);
        if (frame.serial != g_cameraSerial || generation != g_cameraPoseGeneration) {
            g_cameraPoseGeneration = generation;   // [VR] bLatePoseWait: SetLatestPoses' newer poses, the serial unchanged
            PlaceCamera(cam, frame, g_updateHeading, false);
        }
    }
    Frame GetLatestFrame() { std::scoped_lock l(g_poseMutex); return g_frame; }
    float DeathGrey() { return g_deathGrey.load(); }
    float SeatFadeAlpha() { return g_seatFade.load(); }
    bool SeatWayInBlack() { return g_seatWayInBlack.load(); }

    bool HeadsetRootOffPlayer(float a_out[3])
    {
        std::scoped_lock l(g_poseMutex);
        if (!g_headsetRootKnown) return false;
        std::copy_n(g_headsetRoot, 3, a_out);
        return true;
    }

    bool InstallCameraHook()
    {
        // TESCamera's virtual table: 0 dtor, 1 SetCameraRoot, 2 SetEnabled, 3 Update (RE/T/TESCamera.h).
        static REL::THookVFT<void(RE::PlayerCamera*)> hook{ "PlayerCamera::Update", REL::Offset{ RE::VTABLE::PlayerCamera[0].offset() }, 3, &HookedUpdate };
        g_updateHook = &hook;
        hook.Init();
        bool ok = hook.Enable();
        REX::INFO("camera: PlayerCamera::Update vtable hook {}", ok ? "installed" : "FAILED");
        // The game also calls PlayerCamera::Update (0x140827c80 in 1.11.240, the vtable's slot 3) directly, bypassing the
        // vtable, from two places in PlayerCamera's own code: re/text.asm `call 0x140827c80` at 0x141026035 and 0x1410273a6.
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static REL::THook<void(RE::PlayerCamera*)> callA{ "PlayerCamera::Update call A", REL::Offset{ 0x1026035 }, 0, &HookedCallA };
            static REL::THook<void(RE::PlayerCamera*)> callB{ "PlayerCamera::Update call B", REL::Offset{ 0x10273a6 }, 0, &HookedCallB };
            g_callHookA = &callA;
            g_callHookB = &callB;
            callA.Init();
            callB.Init();
            const bool a = callA.Enable(), b = callB.Enable();
            REX::INFO("camera: direct call hooks A {} B {}", a ? "installed" : "FAILED", b ? "installed" : "FAILED");
            ok = ok && a && b;
            // 0x14102b4a0 sets CameraStates::kAutoVanity. It has these two callers (re/text.asm, Ghidra's references): the camera's
            // idle-input event, whose flag allowAutoVanityMode comes from the save, and PlayerCamera's update, on bForceAutoVanityMode.
            static REL::THook<void(RE::PlayerCamera*)> vanityIdle{ "vanity camera, idle input", REL::Offset{ 0x1026554 }, 0, &RefuseVanityCamera };
            static REL::THook<void(RE::PlayerCamera*)> vanityForced{ "vanity camera, forced", REL::Offset{ 0x1025ec8 }, 0, &RefuseVanityCamera };
            vanityIdle.Init();
            vanityForced.Init();
            const bool c = vanityIdle.Enable(), d = vanityForced.Enable();
            REX::INFO("camera: vanity camera hooks {} {}", c ? "installed" : "FAILED", d ? "installed" : "FAILED");
            ok = ok && c && d;
            InstallVatsSteps();
        } else {
            REX::WARN("camera: direct call sites of PlayerCamera::Update are only known for 1.11.240; head tracking may not apply");
        }
        return ok;
    }
}
