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
        // workaround: the first-person root has stayed culled for good with nothing clearing it; who culls it is unknown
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

        // first person stays through the death camera (state 11), so without the grey a death goes unseen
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

        // the game's NiMatrix3 holds local axes as rows (world = local * M); MathLogic uses columns, hence the transpose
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

        math::PlayAnchor  g_anchor;
        // aboard a vertibird; written on the update's thread before PlaceCamera, which the render thread runs too
        std::atomic<bool> g_rideOn{ false };
        // a vertibird rewrites the player's heading every frame, so aboard the play space turns instead
        void TurnBy(RE::PlayerCharacter* a_player, float a_step)
        {
            if (g_rideOn) g_anchor.yaw = math::WrapPi(g_anchor.yaw - a_step);
            else a_player->data.angle.z = math::WrapPi(a_player->data.angle.z + a_step);
        }

        bool g_snapArmed = true;
        void SnapTurn(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            if (s.snapTurnDegrees <= 0) return;
            // in workshop mode the stick rotates what's held, so it must come back before it turns again
            if (workshop::StickRotates() || workshop::StickBrowses()) { g_snapArmed = false; return; }
            const auto turn = input::StickWith(a_frame, input::StickRole::Turn);
            const float x = turn.x;
            if (input::StepSnap(g_snapArmed, turn.x, turn.y, s.snapTurnThreshold) == 0) return;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) return;
            // the engine's heading is clockwise from north; stick right turns right
            TurnBy(player, math::Rad(static_cast<float>(s.snapTurnDegrees)) * (x > 0 ? 1.0f : -1.0f));
            REX::DEBUG("camera: snap turn {} to heading {:.1f}", x > 0 ? "right" : "left", math::Deg(player->data.angle.z));
        }

        // real time, not frames, so the speed holds at any frame rate; a pausing menu owns the stick
        std::chrono::steady_clock::time_point g_turnLast{};
        void SmoothTurn(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            const auto now = std::chrono::steady_clock::now();
            const float seconds = g_turnLast == std::chrono::steady_clock::time_point{} ? 0.0f : std::chrono::duration<float>(now - g_turnLast).count();
            g_turnLast = now;
            if (auto* const ui = RE::UI::GetSingleton(); !ui || ui->GameIsPaused()) return;
            if (workshop::StickRotates() || workshop::StickBrowses()) return;
            constexpr float kLongestStep = 0.05f;   // seconds: below 20 frames a second, slower rather than in jumps
            const float step = math::SmoothTurnStep(input::StickWith(a_frame, input::StickRole::Turn).x, s.stickDeadzone, s.smoothTurnSpeed, seconds, kLongestStep);
            if (step == 0.0f) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!player) return;
            TurnBy(player, step);
        }

        bool              g_anchorSet = false;
        std::atomic<bool> g_recentre{ false };
        std::atomic<bool> g_recentreWhenWorn{ false };   // the one asked for may wait for the headset to be worn: a load's, not yours
        std::atomic<int>   g_recentres{ 0 };
        std::atomic<float> g_playYaw{ 0 };
        std::atomic<float> g_playHeading{ 0 };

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

        std::atomic<std::uint64_t> g_cameraSerial{ 0 };
        std::atomic<std::uint64_t> g_poseGeneration{ 0 };
        std::uint64_t              g_cameraPoseGeneration = 0;
        std::atomic<std::uint64_t> g_cameraUpdates{ 0 };
        float g_updateHeading = 0;
        // in VATS the game turns the player with the camera disabled, so the next update jumps the view
        std::atomic<bool> g_vatsHeld{ false };
        float g_updatePitch = 0;
        // written from either thread; compared to tell whether the game has turned the root itself since
        std::mutex       g_rootWroteMutex;
        RE::NiMatrix3    g_rootWrote;
        bool             g_rootWroteSet = false;

        void PlaceCamera(RE::PlayerCamera* a_cam, const Frame& a_frame, float a_heading, bool a_fromUpdate);

        // fixed, not followed: a death flings the body; written on the update's thread before g_heldOn
        struct HeldPlace { float x = 0, y = 0, z = 0, heading = 0; };
        HeldPlace         g_held;
        std::atomic<bool> g_heldOn{ false };
        HeldPlace    g_followFrom;
        RE::NiPoint3 g_followHead;
        bool         g_followHeadSeen = false;

        // the sit state's first frame has already moved the player onto the terminal, so the update before's place is kept
        struct TerminalHold
        {
            HeldPlace          view;
            float              angle = 0;
            RE::TESObjectCELL* cell = nullptr;
        };
        TerminalHold      g_free;
        bool              g_freeSeen = false;
        TerminalHold      g_term;
        std::atomic<bool> g_termOn{ false };
        RE::NiPoint3      g_written{};
        math::Vec3        g_lean{};
        std::atomic<std::int64_t> g_keepEndedMs{ 0 };
        std::atomic<std::uint32_t> g_keepVisits{ 0 };
        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }
        bool              g_termRestoring = false;
        bool              g_termPending = false;
        bool              g_pendingWalkEnded = false;
        bool              g_walkLetGo = false;
        std::chrono::steady_clock::time_point g_pendingAt{}, g_walkEndedAt{};
        std::chrono::steady_clock::time_point g_termRestoreAt{};
        int               g_termLogUpdates = 0;

        // a list's names are editor ids or hexadecimal form ids
        bool HasListedKeyword(const RE::BGSKeywordForm* a_keywords, const std::string& a_list)
        {
            for (std::size_t at = 0; at <= a_list.size();) {
                auto end = a_list.find(',', at);
                if (end == std::string::npos) end = a_list.size();
                std::string name = a_list.substr(at, end - at);
                at = end + 1;
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                if (name.empty()) continue;
                if (a_keywords->HasKeywordString(name)) return true;
                char* stop = nullptr;
                const auto id = std::strtoul(name.c_str(), &stop, 16);
                if (stop && *stop == 0 && id != 0 && a_keywords->HasKeywordID(static_cast<RE::TESFormID>(id))) return true;
            }
            return false;
        }

        // power armor keyword 0x3430B as ArmorSpeed reads it; bench type is set for every bench, none for chairs or beds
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
            if (!keywords) return 3;
            // [Camera] sFurnitureFollowKeywords: the cryo pod turns the player to face out, and the kept view faced its back wall
            if (keywords->HasKeywordID(kFurnitureTypePowerArmor) || HasListedKeyword(keywords, GetSettings().furnitureFollowKeywords)) return 0;
            return 3;
        }
        int g_termKind = 1;

        bool Keeps(int a_kind)
        {
            const auto& s = GetSettings();
            return a_kind == 1 ? s.terminalKeepPlace : a_kind == 2 ? s.benchKeepPlace : a_kind == 3 && s.furnitureKeepPlace;
        }
        const char* KeptKey(int a_kind) { return a_kind == 2 ? "[UI] bBenchKeepPlace" : a_kind == 3 ? "[Camera] bKeepPlaceInFurniture" : "[Terminal] bKeepPlace"; }
        const char* KeptName(int a_kind) { return a_kind == 2 ? "bench" : a_kind == 3 ? "furniture" : "terminal"; }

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
            return keywords && HasListedKeyword(keywords, s.seatKeywords);
        }
        // a vertibird is an actor, not furniture, so KeptFurniture and IsSeat never see it
        bool RidesActor(RE::PlayerCharacter* a_player)
        {
            const auto state = a_player->DoGetSitSleepState();
            if (state == RE::SIT_SLEEP_STATE::kNormal || state >= RE::SIT_SLEEP_STATE::kWantToSleep) return false;
            auto* const middle = a_player->currentProcess ? a_player->currentProcess->middleHigh : nullptr;
            const auto mount = middle ? middle->occupiedFurniture.get() : RE::NiPointer<RE::TESObjectREFR>{};
            return mount && mount->GetFormType() == RE::ENUM_FORM_ID::kACHR;
        }
        // a vertibird's seat carries the player off: past this from where it sat them, the view's let go
        constexpr float kFurnitureRideUnits = 50.0f;
        RE::NiPoint3 g_seatedAt{};
        bool g_seatedSeen = false;
        bool g_rideLetGo = false;

        // once an update, before the view's placed
        void KeepPlaceAtTerminal(RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            const auto& at = a_player->data.location;
            const int kind = KeptFurniture(a_player);
            const bool in = kind != 0;
            if (!in) g_rideLetGo = false;
            if (!in && !g_termOn) {
                static int s_movedLines = 0;
                static std::uint32_t s_movedLinesVisit = 0;
                // only the game's moves: the player's own walking spent the 40 lines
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
                // the player's own stick never counts as pathing, so it's the game walking them
                const bool pathing = a_player->IsPathing();
                if (!pathing) g_walkLetGo = false;
                // only a terminal's way in walks the player; with bKeepPlace off a hold let go would break the game's view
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
                // put back by console setpos and setangle, the way the harness places the player in every run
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

        // these anim objects hang from the animated body, not where the kept view is, so they can cross it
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
                        // hidden till taken off: the keep ends while it's hung, and the game shows it a moment after hanging it
                        if (!o->GetAppCulled()) o->SetAppCulled(true);
                        still.push_back(o);
                    }
                }
            }
            s_hidden = std::move(still);
        }

        // id 2231227 at 0x140cdbfa0; its second argument, the move to the way out, is off: the put-back places them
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
            float      standHeight = 145.0f;
            seat::Glide glide;
            math::Vec3 shown{};
            bool       latched = false;
            math::Vec3 latch{};
            bool       seated = false;         // set once seated in first person: the way out's state 9 comes after it
            bool       turned = false;
            int        fade = 0;
            std::chrono::steady_clock::time_point fadeAt{}, lastAt{};
        };
        SeatView           g_seatView;
        HeldPlace          g_seat;             // the feet and heading PlaceCamera takes while g_seatOn; written before it
        std::atomic<bool>  g_seatOn{ false };
        std::atomic<float> g_seatFade{ 0 };
        std::atomic<bool>  g_seatWayInBlack{ false };
        std::atomic<bool>  g_looksSeatFadeAsked{ false };
        bool               g_looksFadeHeld = false;
        std::chrono::steady_clock::time_point g_looksFadeHeldAt{};

        bool BodyHeadAt(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out);
        // in first person the flat game draws the head as a bald pointed skull; camera update's thread only
        HeldPlace         g_looks;
        std::atomic<bool> g_looksOn{ false };
        bool              g_looksForced = false;
        RE::NiPoint3      g_looksFrom;
        float             g_looksFromHeading = 0;
        std::chrono::steady_clock::time_point g_looksMovedAt{};
        int               g_looksFollowed = 0;
        bool              g_looksSettleSaid = false;

        // seated, from the seat's feet: the player's place put the view at a standing head over the seated one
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
            // the view waits in front till first person returns: a third-person update after the close faced it 180 degrees off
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
            // a chair opens the menu mid-sit and moves the player after; once still, the menu's turning mustn't move the view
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

        bool FollowsBody(const RE::PlayerCamera* a_cam)
        {
            const auto& s = GetSettings();
            if (g_looksOn) return false;
            if (armorspeed::Active()) return false;   // [Camera] fPowerArmorTransitionSpeed: held, as a sped-up follow lurches
            if (s.followStates.empty() || !a_cam->currentState) return false;
            const auto state = a_cam->currentState->id.get();
            return state != RE::CameraState::kFirstPerson && math::CameraStateListed(s.followStates, static_cast<int>(state));
        }

        bool BodyHeadAt(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out)
        {
            static const RE::BSFixedString& s_head = Forever<RE::BSFixedString>("Head");
            auto* third = a_player ? a_player->Get3D(false) : nullptr;
            auto* head = third ? third->GetObjectByName(s_head) : nullptr;
            if (!head) return false;
            a_out = head->world.translate;
            return true;
        }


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
                // the way in's first frame has already moved the player, so start from the last update out of furniture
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
            // seated in first person the third-person head isn't updated, so the way in's last feet are kept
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
            const auto turn = [&] {
                if (!s.seatTurnsView || v.turned || !v.seated) return;
                v.turned = true;
                REX::INFO("camera: seated: the view turned {:.1f} degrees to face the way the seat does ([Camera] bSeatTurnsView)", math::Deg(math::WrapPi(a_player->data.angle.z - g_seat.heading)));
                g_seat.heading = a_player->data.angle.z;
            };
            bool jumped = false;
            const math::Vec3 glided = seat::Step(v.glide, target, v.shown, dt, s.seatGlideUnitsPerSecond, &jumped);
            if (g_looksSeatFadeAsked.exchange(false) && v.fade != 1 && v.fade != 3) {
                v.fade = 3;
                v.fadeAt = now;
                REX::INFO("camera: the way out of the seat, the looks menu gone: fading out ([Camera] bFadeIntoSitting)");
            }
            const float fadeFor = std::chrono::duration<float>(now - v.fadeAt).count();
            const auto phase = [&](int a_to) { v.fade = a_to; v.fadeAt = now; };
            switch (v.fade) {
            case 1:
                if (!isSeat) { v.glide = {}; seat::Step(v.glide, here, here, 0, 1); v.shown = here; phase(4); break; }
                if (fadeFor >= s.sitFadeSeconds && v.seated) {
                    v.glide = {};
                    v.shown = seat::Step(v.glide, target, target, 0, 1);
                    turn();
                    phase(2);
                    REX::INFO("camera: seated in the black: the view moved there, fading back in ([Camera] bFadeIntoSitting)");
                } else if ((g_looksOn && LooksSettled()) || fadeFor >= s.sitFadeMostSeconds) {
                    // never seated in first person: a chair opening the looks menu in camera state 9 stayed black till left
                    v.glide = {};
                    v.shown = seat::Step(v.glide, target, target, 0, 1);
                    phase(2);
                    REX::INFO("camera: {} in the black, sit state {}: fading back in ([Camera] bFadeIntoSitting{})", g_looksOn ? "the looks menu has the view" : "not seated",
                        static_cast<int>(sit), g_looksOn ? "" : ", fSitFadeMostSeconds");
                }
                break;
            case 3:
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
                if (s.fadeIntoSitting && v.seated && v.fade != 4 && (!first || !isSeat || sit != RE::SIT_SLEEP_STATE::kIsSitting)) {
                    phase(3);
                    REX::INFO("camera: the way out of the seat: fading out ([Camera] bFadeIntoSitting)");
                }
                if (v.fade == 2 && fadeFor >= s.sitFadeSeconds) v.fade = 0;
                break;
            }
            const float inPhase = std::chrono::duration<float>(now - v.fadeAt).count();
            if (v.fade == 4 && inPhase >= s.sitFadeSeconds) v.fade = 0;
            g_seatFade = seat::FadeAlpha(v.fade, inPhase, s.sitFadeSeconds);
            g_seatWayInBlack = v.fade == 1 || v.fade == 3;
            // the player takes the view's heading, so the view doesn't turn as the seat ends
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

        // a save made in third person loads that way: the view held, the hands hidden, the player walking off
        void BackToFirstPerson(const RE::PlayerCamera* a_cam, RE::PlayerCharacter* a_player)
        {
            static std::chrono::steady_clock::time_point s_since{}, s_next{};
            static int s_tries = 0;
            const auto now = std::chrono::steady_clock::now();
            static const RE::BSFixedString& loading = Forever<RE::BSFixedString>("LoadingMenu");
            auto* const ui = RE::UI::GetSingleton();
            auto* const controls = RE::PlayerControls::GetSingleton();
            const bool third = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::k3rdPerson;
            if (!third) {
                if (s_tries) REX::INFO("camera: out of third person after {} tries ([Camera] bFirstPersonOnFoot)", s_tries);
                s_tries = 0;
            }
            const bool stuck = third && GetSettings().firstPersonOnFoot && !g_looksOn && !g_seatOn && !g_termOn && !armorspeed::Active() && controls && !controls->blockPlayerInput
                && ui && !menus::IsOpen(ui, loading) && static_cast<int>(a_player->DoGetSitSleepState()) == 0 && !a_player->IsDead(true);
            if (!stuck) { s_since = {}; return; }
            if (s_since == std::chrono::steady_clock::time_point{}) s_since = now;
            // scripts and benches pass through third person in well under this
            if (now - s_since < std::chrono::milliseconds(500) || now < s_next || s_tries >= 5) return;
            s_next = now + std::chrono::seconds(2);
            ++s_tries;
            if (auto* const task = F4SE::GetTaskInterface()) task->AddTask([] { RE::Console::ExecuteCommand("cgf \"Game.ForceFirstPerson\""); });
            REX::INFO("camera: third person on foot: first person asked for, try {} ([Camera] bFirstPersonOnFoot)", s_tries);
        }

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

        void UpdateRide(const RE::PlayerCamera* a_cam, const Frame& a_frame)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const bool first = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
            const bool on = GetSettings().rideHeadTurnsView && player && first && !g_looksOn && !g_seatOn && !g_termOn && !g_heldOn && RidesActor(player);
            const bool was = g_rideOn.exchange(on);
            if (!on && !was) return;
            static auto s_logAt = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (on == was && now < s_logAt) return;
            s_logAt = now + std::chrono::seconds(5);
            math::Mat3 hmd;
            std::memcpy(hmd.m, a_frame.head.rot, sizeof hmd.m);
            const float heading = player ? player->data.angle.z : 0.0f;
            const float look = a_frame.head.valid ? math::WrapPi(math::TrackingYaw(hmd) - g_anchor.yaw) : 0.0f;
            REX::INFO("camera: {} ([Camera] bRideHeadTurnsView): the game has the player at heading {:.1f}, the head {:.1f} degrees off it, the view at {:.1f}",
                on == was ? "aboard" : on ? "getting aboard" : "off the ride", math::Deg(heading), math::Deg(look), math::Deg(math::WrapPi(heading + look)));
        }

        void ApplyHeadset(RE::PlayerCamera* a_cam)
        {
            ++g_cameraUpdates;
            armorspeed::Update(a_cam);   // [Camera] fPowerArmorTransitionSpeed, before the hold below reads Active()
            {
                static int s_state = -2;
                const int state = a_cam->currentState ? static_cast<int>(a_cam->currentState->id.get()) : -1;
                if (state != s_state) {
                    REX::INFO("camera: the game's camera state is now {} ({})", state, state >= 0 && state < 13 ? math::kCameraStateNames[state] : "none");
                    s_state = state;
                }
            }
            {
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
                HideInFurniture(player);
                UpdateSeat(a_cam, player);
                LooksPlace(a_cam, player);
                BackToFirstPerson(a_cam, player);
            }
            {
                // the view's held over the player, but the game shows the body outside first person, so it's hidden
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
                // the view goes by the body's head, not the player's place, which the game snaps about entering power armor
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
            UpdateRide(a_cam, frame);
            // in adjust mode or a laser-worked menu the stick isn't the player's; it must come back before a snap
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
            // a recentre waits till the headset's worn: one in standby anchored 0.9 m and 34 degrees off
            static bool s_recentreWaitSaid = false;
            const bool waitForWorn = s.recentreWhenWorn && frame.headsetOff && g_anchorSet && g_recentre.load() && g_recentreWhenWorn.load();
            if (waitForWorn && !s_recentreWaitSaid) {
                s_recentreWaitSaid = true;
                REX::INFO("camera: a recentre waits until the headset is worn ([Camera] bRecentreWhenWorn)");
            }
            if (!g_anchorSet || (!waitForWorn && g_recentre.exchange(false))) {
                // the first anchor can't wait, there's none to draw by; one taken with the headset off is retaken once worn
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
            const math::Mat3 gameRot = ToMat(root->world.rotate);
            float gameHeading = keptFromVats ? g_updateHeading : math::HeadingOf(math::Mul(gameRot, math::AxisVec(axes.forward)));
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
            // draw and reload animations turn the root off the player; past the cap only the excess turns the view
            if (s.headingFromPlayer && !keptFromVats && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn && !g_rideOn) {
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
            // an unwritten root holds NGVR's own turn, head included; taken as the game's, it adds the head's turn again
            if (s.unwrittenRootKeepsHeading && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn && !g_rideOn) {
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
            // aboard, the root can still hold the head's turn from the last update, so the player's own heading is read
            if (auto* const player = RE::PlayerCharacter::GetSingleton(); player && g_rideOn) gameHeading = player->data.angle.z;
            PlaceCamera(a_cam, frame, g_looksOn ? g_looks.heading : g_seatOn ? g_seat.heading : g_termOn ? g_term.view.heading : g_heldOn ? g_held.heading : gameHeading, true);
            if (s.logCamera && (g_termRestoring || g_termLogUpdates > 0)) {
                if (g_termLogUpdates > 0) --g_termLogUpdates;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const float viewYaw = math::WrapPi(g_updateHeading + math::WrapPi(math::TrackingYaw(hmd) - g_anchor.yaw));
                REX::INFO("camera: [Terminal] bKeepPlace: {}: the view's yaw {:.1f}, the player's heading {:.1f}", g_termRestoring ? "putting back" : "after",
                    math::Deg(viewYaw), player ? math::Deg(player->data.angle.z) : 0.0f);
            }
        }

        // from the render thread only this picture turns; the next update takes up the same head turn itself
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

            // a head turn turns the player and the anchor with it, so the game's forward is where you look
            auto* player = RE::PlayerCharacter::GetSingleton();
            const bool firstPerson = a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFirstPerson;
            const bool kept = g_termOn || g_looksOn;
            const HeldPlace& keptView = g_looksOn ? g_looks : g_term.view;
            const bool seated = g_seatOn && !kept;
            if (s.headingFollowsHead && player && firstPerson && !panel::HoldsPlayer() && !kept && !seated && !g_rideOn) {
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

            // as world = parentWorld * local
            math::Mat3 local = world;
            if (root->parent) local = math::Mul(math::Transpose(ToMat(root->parent->world.rotate)), world);
            FromMat(local, root->local.rotate);
            { std::scoped_lock l(g_rootWroteMutex); g_rootWrote = root->local.rotate; g_rootWroteSet = true; }
            // the root's parent has no offset here: its world equals its local
            const float units = math::kUnitsPerMetre * s.worldScale;
            if (s.heightFromHeadset && player) {
                const float armorNow = s.powerArmorHeightOffset != 0 && RE::PowerArmor::ActorInPowerArmor(*player) ? s.powerArmorHeightOffset : 0.0f;
                // out of armor by camera state 9 or a frame earlier, so the height comes from the last 0.3 s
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
                static float s_drop = 0;
                static auto s_dropAt = std::chrono::steady_clock::now();
                const auto dropNow = std::chrono::steady_clock::now();
                const float dropDt = std::min(0.1f, std::chrono::duration<float>(dropNow - s_dropAt).count());
                s_dropAt = dropNow;
                // id 2207655 at 0x140666050, Actor::IsSneaking: [actor+0x134] & 0x3800 == 0x800, as CommonLibF4's ActorState has it
                const float dropWant = s.sneakDropCm > 0 && player->IsSneaking() ? s.sneakDropCm / 100.0f : 0.0f;
                s_drop += (dropWant - s_drop) * std::min(1.0f, dropDt / 0.2f);
                if (static bool s_sneakWas = false; (dropWant > 0) != s_sneakWas) {
                    s_sneakWas = dropWant > 0;
                    REX::INFO("camera: {} sneaking: the view {:.0f} cm under the headset's height", s_sneakWas ? "started" : "stopped", s_sneakWas ? s.sneakDropCm : 0.0f);
                }
                const float feet = seated ? g_seat.z : kept ? keptView.z : g_heldOn && HeldOverPlayer(a_cam) ? g_held.z : player->data.location.z;
                root->local.translate.z = feet + (pose.pos[1] + s.heightOffset + armor - s_drop) * units;
                static float s_lift = s.heightOffset;
                if (s.heightOffset != s_lift) {
                    s_lift = s.heightOffset;
                    REX::INFO("camera: fHeightOffset {:.2f}: the eyes {:.2f} m over the feet", s.heightOffset, (root->local.translate.z - player->data.location.z) / units);
                }
            }
            // unless the game set the root since, NGVR's old lean is still in it, so it comes off first
            if (s.positionalTracking) {
                static RE::NiPoint3 s_written;
                static math::Vec3 s_applied;
                auto& at = root->local.translate;
                if (at.x == s_written.x && at.y == s_written.y) { at.x -= s_applied.x; at.y -= s_applied.y; }
                // the game's root trails the player (23 units at a run) and sways; the view must be over the body
                if (seated) { at.x = g_seat.x; at.y = g_seat.y; }
                else if (kept) { at.x = keptView.x; at.y = keptView.y; }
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
            // the render camera may not hang off the root, so it's set as well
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
            // throw and reload change the first-person tree, so not while the world's drawn; grab runs with them
            if (treeguard::BeginEdit(GetSettings().treeEditsBetweenRenders)) {
                slowwork::Run("throwing::Update", [] { throwing::Update(); });   // before Grab's: a grip behind the back, or on a throwable, isn't a grab
                // reads last frame's reload::OwnsOffHand, which is fine: the reload wants the grip from where the hand is, before any press
                slowwork::Run("grab::Update", [] { grab::Update(); });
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
            fpcull::Update();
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

        // update id 2248327 (0x141025e20) returns early in VATS; step id 2232922 (0x140d5a670) still calls it, on AfterUpdate's thread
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
            // only while the trigger fires in VATS: the flat VATS playback is another case, not looked at
            const bool run = s.vatsKeepUpdating && vats::TriggerFires();
            if (s.vatsLog && (skipped == 1 || skipped % 600 == 0))
                REX::INFO("camera: the camera's update returned early ({}): {} so far, {} updates; the hands' work {}",
                    a_cam && !a_cam->enabled ? "the camera's disabled" : "its target didn't resolve", skipped, g_frames, run ? "run here" : "not run");
            if (!run) return;
            // the parts of AfterUpdate that work in VATS; a blow there takes AP as a shot does
            physics::Update();
            physics::KeepCasingsFromShots();
            if (treeguard::BeginEdit(s.treeEditsBetweenRenders)) {
                throwing::Update();
                grab::Update();
                reload::Update();
            }
            treeguard::EndEdit();
            if (s.vatsMelee) melee::Update();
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

        // off for good, not a setting, by the user's decision: a moving headset isn't input to its idle timer
        void RefuseVanityCamera(RE::PlayerCamera*)
        {
            static std::atomic_flag logged;
            if (!logged.test_and_set()) REX::INFO("camera: refused the vanity camera");
        }
    }

    void WatchRenderCamera(RE::NiAVObject* a_root)
    {
        const auto& settings = GetSettings();
        if (!a_root || (!settings.logCamera && !settings.logCameraAtKeep)) return;
        static RE::NiPoint3 s_was{}, s_driftFrom{};
        static float s_yawWas = 0, s_driftYaw = 0;
        static bool s_seen = false;
        static int s_said = 0, s_driftFrames = 0;
        // kept for every frame, logged or not, so a jump as a keep begins can be seen
        struct Step { std::int64_t at; float moved, turned; };
        static Step s_steps[256]{};
        static int s_next = 0;
        const auto now = NowMs();
        const auto& p = a_root->world.translate;
        const auto& r = a_root->world.rotate;
        // the root's forward is its y axis, as the camera axes have it by default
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
    bool FurnitureHasListedKeyword(const RE::BGSKeywordForm* a_keywords, const std::string& a_list) { return a_keywords && HasListedKeyword(a_keywords, a_list); }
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
        // slot 3 is Update, per RE/T/TESCamera.h (0 dtor, 1 SetCameraRoot, 2 SetEnabled)
        static REL::THookVFT<void(RE::PlayerCamera*)> hook{ "PlayerCamera::Update", REL::Offset{ RE::VTABLE::PlayerCamera[0].offset() }, 3, &HookedUpdate };
        g_updateHook = &hook;
        hook.Init();
        bool ok = hook.Enable();
        REX::INFO("camera: PlayerCamera::Update vtable hook {}", ok ? "installed" : "FAILED");
        // in 1.11.240 the game also calls Update (0x140827c80) directly, bypassing the vtable, from 0x141026035 and 0x1410273a6 (re/text.asm)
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
            // 0x14102b4a0 sets kAutoVanity; its two callers (re/text.asm, Ghidra) are the idle-input event and the update on bForceAutoVanityMode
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
