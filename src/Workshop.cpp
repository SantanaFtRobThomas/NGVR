#include "Workshop.h"
#include "Config.h"
#include "Camera.h"
#include "Hands.h"
#include "MathLogic.h"
#include "WorkshopLogic.h"

#include "RE/W/Workshop.h"
#include "RE/W/WorkshopMenu.h"

#include <cstring>
#include <mutex>

namespace ngvr::workshop
{
    namespace
    {
        void InstallNoObjectLimit()
        {
            if (!GetSettings().workshopNoObjectLimit) { REX::INFO("workshop: [Workshop] bNoObjectLimit=0, settlements keep the game's object limit"); return; }
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: the object limit is only known for 1.11.240; settlements keep it");
                return;
            }
            // How full a settlement's budget is: max(draws / max draws, triangles / max triangles), capped at 1.0 (Address Library 2194881,
            // 0x14037d6c0 in 1.11.240; no name in CommonLibF4). Its only six callers are WorkshopMenu's (re/text.asm): the menu's input at
            // 0x140b2d771, 0x140b2d811 and 0x140b2d8a3, CheckAndSetItemForPlacement (2224991) at 0x140b2e98f, UpdateButtonText (2224992) at
            // 0x140b2ed39, each comparing it with 1.0, and 0x140b336d4, whose result goes to WorkshopMenu::lastBudget (+0x420), the meter.
            // Answering 0 passes every gate and empties the meter, while the game still counts what's built.
            const auto at = REL::Relocation<std::uintptr_t>{ REL::ID{ 2194881 } }.address();
            const std::uint8_t expected[]{ 0x8B, 0x05 };   // mov eax,[rip+...], the draw count
            if (std::memcmp(reinterpret_cast<const void*>(at), expected, sizeof expected) != 0) {
                REX::WARN("workshop: the budget function isn't where expected ({:#x}); settlements keep the object limit", at);
                return;
            }
            const std::uint8_t empty[]{ 0x0F, 0x57, 0xC0, 0xC3 };   // xorps xmm0,xmm0; ret
            if (!REL::WriteSafe(at, empty, sizeof empty)) { REX::WARN("workshop: couldn't write the budget function at {:#x}", at); return; }
            REX::INFO("workshop: no settlement object limit, the budget reads empty, at {:#x}", at);
        }

        std::mutex g_workshopMutex;
        RE::ObjectRefHandle g_workshop;

        const char* NameOf(RE::TESObjectREFR* a_ref)
        {
            auto* base = a_ref ? a_ref->GetObjectReference() : nullptr;
            const char* name = base ? RE::TESFullName::GetFullName(*base).data() : nullptr;
            return name && *name ? name : "(no name)";
        }

        struct PlacedLog final : RE::BSTEventSink<RE::Workshop::ItemPlacedEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::Workshop::ItemPlacedEvent& a_event, RE::BSTEventSource<RE::Workshop::ItemPlacedEvent>*) override
            {
                auto* item = a_event.placedItem.get();
                REX::INFO("workshop: placed {} ({:08X}, base {:08X}) at {:.0f} {:.0f} {:.0f}", NameOf(item), item ? item->GetFormID() : 0,
                    item && item->GetObjectReference() ? item->GetObjectReference()->GetFormID() : 0, item ? item->data.location.x : 0.0f,
                    item ? item->data.location.y : 0.0f, item ? item->data.location.z : 0.0f);
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        std::atomic<bool> g_inMode{ false };
        std::atomic<bool> g_holding{ false };   // something's held to place, as of the last Update

        // Workshop mode starting and ending: for InMode, and the log's workshop.
        struct ModeLog final : RE::BSTEventSink<RE::Workshop::WorkshopModeEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::Workshop::WorkshopModeEvent& a_event, RE::BSTEventSource<RE::Workshop::WorkshopModeEvent>*) override
            {
                auto* w = a_event.workshop.get();
                g_inMode = a_event.start;
                REX::INFO("workshop: mode {} on {:08X}", a_event.start ? "started" : "ended", w ? w->GetFormID() : 0);
                std::scoped_lock l(g_workshopMutex);
                g_workshop = a_event.start && w ? w->GetHandle() : RE::ObjectRefHandle{};
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // For the log: the workshop's own menu sounds, which say whether a press placed something (PutDown) or was refused (PutDownFail).
        REL::THook<void*(const char*)>* g_soundHook = nullptr;
        void* HookedSoundLookup(const char* a_name)
        {
            if (a_name && std::strncmp(a_name, "UIWorkshop", 10) == 0) REX::INFO("workshop: sound {}", a_name);
            return (*g_soundHook)(a_name);
        }

        // ---- What workshop mode points with ([Workshop] sPointer) ----
        //
        // Workshop::ContextData's constructor (0x1403897f0 in 1.11.240, no Address Library name) fills where the player looks:
        // lookPos at +0 and lookDir at +0xC, from the player's virtual at +0x738 (GetEyeVector). Its code matches CommonLibF4's inline
        // ContextData field for field: zAngle at +0x18 from the actor's +0xC8, parentCell at +0x20 from +0xB8, the worldspace at +0x28,
        // then GetEyeVector(lookPos, lookDir, false) (re/text.asm 0x1403897f0 to 0x14038989a). Its 17 callers (Ghidra's references) are
        // the placement solver's (0x140bd56ac, 0x1403a1a5e), WorkshopMenu's input, placing and scrapping (0x140b2...), and the rest of
        // the workshop's: so hooking every call, and not the virtual, moves placing, picking and scrapping together without moving
        // activation or line of sight. After the original, in workshop mode, the line becomes the chosen hand's.
        using ContextCtor = RE::Workshop::ContextData*(RE::Workshop::ContextData*, RE::Actor*);
        constexpr std::uintptr_t kContextCtor = 0x3897f0;
        constexpr std::uintptr_t kContextCalls[]{ 0x37d102, 0x37d39c, 0x37d66b, 0x3a1a5e, 0x3b8308, 0x3c1c05, 0xb2e9ad, 0xb2b8e5, 0xb2c1b5,
            0xb2e425, 0xb2e889, 0xb2ded4, 0xb2e103, 0xbd56ac, 0xbd5999, 0x115eaa2, 0xa09ff4 };
        ContextCtor*               g_contextCtor = nullptr;
        std::atomic<std::uint32_t> g_pointed{ 0 };   // contexts given the hand's line, for the log

        // [Workshop] fSmoothSeconds: the hand's line, averaged (WorkshopLogic.h), for every caller alike.
        std::mutex   g_smoothMutex;
        LineSmoother g_smoother;

        double NowSeconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // How far off what's held is: Address Library 4797254, 0x1430f76e4 in 1.11.240, which StartWorkshop sets to 300 and the
        // solver holds the item at along the look line (docs/BASE-BUILDING.md; its push and pull below writes it too).
        float HoldDistance()
        {
            const float d = *REL::Relocation<float*>{ REL::ID{ 4797254 } }.get();
            return std::isfinite(d) && d > 0 ? d : 300.0f;
        }

        RE::Workshop::ContextData* HookedContext(RE::Workshop::ContextData* a_this, RE::Actor* a_actor)
        {
            auto* out = g_contextCtor(a_this, a_actor);
            const int hand = GetSettings().workshopPointerHand;
            if (hand < 0 || !g_inMode || !a_this || !a_actor || a_actor != RE::PlayerCharacter::GetSingleton()) return out;
            math::Vec3 from, along;
            if (!hands::WorldPointing(hand, from, along)) return out;
            if (const auto& s = GetSettings(); s.workshopSmoothSeconds > 0) {
                std::scoped_lock l(g_smoothMutex);
                g_smoother.Step(GetLatestFrame().serial, from, along, HoldDistance(), NowSeconds(), s.workshopSmoothSeconds, s.workshopSmoothResetUnits);
                from = g_smoother.outFrom;
                along = g_smoother.outAlong;
            }
            a_this->lookPos = { from.x, from.y, from.z };
            a_this->lookDir = { along.x, along.y, along.z };
            ++g_pointed;
            return out;
        }

        void InstallPointer()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: where it points is only known for 1.11.240; [Workshop] sPointer does nothing");
                return;
            }
            const auto ctor = REL::Offset{ kContextCtor }.address();
            const std::uint8_t start[]{ 0x48, 0x89, 0x5C, 0x24, 0x08 };   // mov [rsp+8],rbx, as re/text.asm has it
            if (std::memcmp(reinterpret_cast<const void*>(ctor), start, sizeof start) != 0) { REX::WARN("workshop: ContextData's constructor isn't at {:#x}; sPointer does nothing", ctor); return; }
            g_contextCtor = reinterpret_cast<ContextCtor*>(ctor);
            int hooked = 0;
            for (const auto rva : kContextCalls) {
                const auto at = REL::Offset{ rva }.address();
                const auto* op = reinterpret_cast<const std::uint8_t*>(at);
                std::int32_t rel = 0;
                std::memcpy(&rel, op + 1, sizeof rel);
                if (op[0] != 0xE8 || at + 5 + rel != ctor) { REX::WARN("workshop: {:#x} isn't a call to ContextData's constructor; left alone", at); continue; }
                auto* hook = new REL::THook<ContextCtor>("workshop pointer", REL::Offset{ rva }, 0, &HookedContext);   // kept for good
                if (hook->Init() && hook->Enable()) ++hooked;
            }
            REX::INFO("workshop: {} of {} of ContextData's callers take [Workshop] sPointer's line", hooked, std::size(kContextCalls));
        }

        // ---- Place in red ([Workshop] bPlaceInRed, sPlaceInRedReasons) ----
        //
        // Two gates refuse a red spot, and both are passed for the reasons let through (docs/BASE-BUILDING.md, "Red or green").
        //
        // 1. The placement solver (Address Library 2194908, 0x14037e6a0 in 1.11.240) writes its status byte (Address Library 4797145,
        //    0x1430f6ee6) at a few sites from 0x140381bc8 to 0x140381d9e, then at 0x140381fef copies it to the published status
        //    (0x1430f6ee7) and sends PlacementStatusEvent if it changed. PlaceCurrentReference places only with the published status 1,
        //    and the menu asks the same of it. Between the two, at solver+0x386b (0x140381f0b), is a call to a local array's destructor
        //    (Address Library 2195421) on every path that has an item: the only jump past it, at 0x14037eb64, is taken with no item, and
        //    the solver's one return is after the publish. Hooked there, the status is set to Valid after the solver's last write, so the
        //    menu and the event see a good spot. The highlight was chosen before (0x140381da5), so it stays red.
        // 2. PlaceCurrentReference (Address Library 2195155, CommonLibF4's ID for it) asks its own test (Address Library 2195129,
        //    0x140394930) at +0x298 (0x140398f48). The test writes 7, 4 or 5 when the spot is outside the build area, terrain only or
        //    water, and for the item being placed says no when the solver's floating or intersecting flag is up (its last clause, which
        //    reads 0x1430f6ee0 and 0x1430f6ee1, the flags the solver sets as it chooses 2 and 3 at 0x140381c78 and 0x140381c49). If it
        //    says no for a reason let through, the hook says yes.
        using SolverTail = void(void*);
        using PlaceTest = bool(RE::TESObjectREFR*);
        SolverTail*            g_solverTail = nullptr;
        PlaceTest*             g_placeTest = nullptr;
        std::int8_t*           g_status = nullptr;
        std::atomic<int>       g_solverStatus{ -1 };   // the solver's status this frame, before the override
        std::atomic<std::uint32_t> g_letThrough{ 0 };  // frames given Valid, for the log

        void HookedSolverTail(void* a_array)
        {
            g_solverTail(a_array);
            const auto& s = GetSettings();
            const int status = *g_status;
            g_solverStatus = status;
            const int after = StatusAfterSolver(status, s.workshopPlaceInRed && g_inMode, s.workshopPlaceInRedMask);
            if (after == status) return;
            *g_status = static_cast<std::int8_t>(after);
            ++g_letThrough;
            if (!s.workshopLog) return;
            static int s_last = -1;
            static auto s_next = std::chrono::steady_clock::time_point{};
            if (const auto now = std::chrono::steady_clock::now(); status != s_last || now >= s_next) {
                REX::INFO("workshop: place in red: status {} {}, given as Valid ({} frames so far)", status, StatusName(status), g_letThrough.load());
                s_last = status;
                s_next = now + std::chrono::seconds(2);
            }
        }

        bool HookedPlaceTest(RE::TESObjectREFR* a_ref)
        {
            const int before = *g_status;
            const bool yes = g_placeTest(a_ref);
            const int after = *g_status;
            const auto& s = GetSettings();
            if (yes) {
                if (s.workshopLog) REX::INFO("workshop: placing: the game's test says yes (status {})", after);
                return true;
            }
            const int reason = TestRefusal(before, after, g_solverStatus);
            const bool let = s.workshopPlaceInRed && Lets(s.workshopPlaceInRedMask, reason);
            if (s.workshopLog)
                REX::INFO("workshop: placing: the game's test says no, status {} to {}, the solver's {}: {} {}, {}", before, after, g_solverStatus.load(),
                    reason, StatusName(reason), let ? "let through" : "refused");
            if (!let) return false;
            *g_status = static_cast<std::int8_t>(before);   // the solver starts its next frame from this, as from any good spot
            return true;
        }

        // The function a_function+a_offset calls, if it's an E8 call to a_target's Address Library address; 0, with a warning, if not.
        std::uintptr_t CallTarget(REL::ID a_function, std::ptrdiff_t a_offset, REL::ID a_target, const char* a_what)
        {
            const auto at = a_function.address() + a_offset;
            const auto* op = reinterpret_cast<const std::uint8_t*>(at);
            std::int32_t rel = 0;
            std::memcpy(&rel, op + 1, sizeof rel);
            if (op[0] != 0xE8 || at + 5 + rel != a_target.address()) { REX::WARN("workshop: {:#x} isn't the call to {}; left alone", at, a_what); return 0; }
            return a_target.address();
        }

        void InstallPlaceInRed()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: the placement status is only known for 1.11.240; [Workshop] bPlaceInRed does nothing");
                return;
            }
            const auto tail = CallTarget(REL::ID{ 2194908 }, 0x386b, REL::ID{ 2195421 }, "the solver's last destructor");
            const auto test = CallTarget(REL::ID{ 2195155 }, 0x298, REL::ID{ 2195129 }, "PlaceCurrentReference's test");
            if (!tail || !test) return;
            g_status = REL::Relocation<std::int8_t*>{ REL::ID{ 4797145 } }.get();
            g_solverTail = reinterpret_cast<SolverTail*>(tail);
            g_placeTest = reinterpret_cast<PlaceTest*>(test);
            static REL::THook<SolverTail> tailHook{ "workshop place in red: solver", REL::ID{ 2194908 }, 0x386b, &HookedSolverTail };
            static REL::THook<PlaceTest> testHook{ "workshop place in red: test", REL::ID{ 2195155 }, 0x298, &HookedPlaceTest };
            const bool ok = tailHook.Init() && tailHook.Enable() && testHook.Init() && testHook.Enable();
            REX::INFO("workshop: place in red {} (status at {:#x}); [Workshop] bPlaceInRed={}, reasons {:#x}", ok ? "hooked" : "FAILED",
                reinterpret_cast<std::uintptr_t>(g_status), GetSettings().workshopPlaceInRed ? 1 : 0, GetSettings().workshopPlaceInRedMask);
        }

        // ---- Ground snap ([Workshop] bGroundSnap) ----
        //
        // The solver holds the item along the look ray at its holding distance (lookPos + lookDir times 0x1430f76e4, decompiled at
        // 0x14037ea00 and after), then drops it to the ground with one function (Address Library 2195553, 0x1403b9e30), called twice:
        // at solver+0xd98 (0x14037f438) before the snap search, and at solver+0x2631 (0x140380cd1) when the item didn't snap and isn't
        // one that clamps up or casts forward (CurrentPlacementItemData's clampUp and forwardCast, +0xB5 and +0xB6). Both write the
        // dropped position over the held one (the r8 argument) and the first sets the query's "nothing under it" byte (+0x58, read at
        // 0x14037f43d). With ground snap off, in workshop mode, neither runs: the item stays where it's held, and its answer is "not
        // dropped", which is the game's own answer when nothing is under it.
        using DropCast = bool(void*, RE::Workshop::PlacementItemData*, RE::NiPoint3*, bool);
        DropCast*                  g_dropCast = nullptr;
        std::atomic<std::uint32_t> g_dropsSkipped{ 0 };

        bool HookedDropCast(void* a_query, RE::Workshop::PlacementItemData* a_data, RE::NiPoint3* a_out, bool a_flag)
        {
            if (!GetSettings().workshopGroundSnap && g_inMode) { ++g_dropsSkipped; return false; }
            return g_dropCast(a_query, a_data, a_out, a_flag);
        }

        void InstallGroundSnap()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: the drop to the ground is only known for 1.11.240; [Workshop] bGroundSnap does nothing");
                return;
            }
            const auto first = CallTarget(REL::ID{ 2194908 }, 0xd98, REL::ID{ 2195553 }, "the solver's first drop");
            const auto second = CallTarget(REL::ID{ 2194908 }, 0x2631, REL::ID{ 2195553 }, "the solver's second drop");
            if (!first || !second) { REX::WARN("workshop: [Workshop] bGroundSnap does nothing"); return; }
            g_dropCast = reinterpret_cast<DropCast*>(first);
            static REL::THook<DropCast> firstHook{ "workshop ground snap: first drop", REL::ID{ 2194908 }, 0xd98, &HookedDropCast };
            static REL::THook<DropCast> secondHook{ "workshop ground snap: second drop", REL::ID{ 2194908 }, 0x2631, &HookedDropCast };
            const bool ok = firstHook.Init() && firstHook.Enable() && secondHook.Init() && secondHook.Enable();
            REX::INFO("workshop: ground snap {}; [Workshop] bGroundSnap={}", ok ? "hooked" : "FAILED", GetSettings().workshopGroundSnap ? 1 : 0);
        }

        // ---- The stick on what's held ([Workshop] fRotateSpeed, fRotateFineSpeed, bRotateFine, bStickPushPull) ----
        //
        // The game's own two steps, called from Update with what the stick asks this frame (Input.cpp, through SetStick):
        // - Rotate (Address Library 2195211, 0x1403a1f80 in 1.11.240): WorkshopMenu's handler calls it for the triggers (re/text.asm
        //   0x140b2c2a2 to 0x140b2c320, cl 0 for RTrigger, 1 for LTrigger, the event's value in xmm1, r8b set only on a first press,
        //   which steps through the snap points instead). It turns the item's angle (Address Library 4797155) by fItemRotationSpeed
        //   (+0x8C reads it) degrees times the value, which it caps at 1; cl 0 takes the angle down, anticlockwise seen from above.
        // - Push and pull (Address Library 2195139, 0x140396da0): the handler's ZoomIn and ZoomOut call it (0x140b2c230, the mouse wheel),
        //   with the ContextData it made, farther in dl and the amount in xmm2. It moves the hold distance (4797254) by
        //   fItemHoldDistantSpeed (its first read) times the amount, up to fMaxPushAwayDistance or down to the least (4797158), then asks
        //   0x1403a3b60 (2195217) whether the spot still holds, with the ContextData, and puts the distance back if not.
        // Each reads its game setting first thing; that the setting is the one named is checked once, at the first use.
        using RotateFn = void(bool, float, bool);
        using PushPullFn = void(RE::Workshop::ContextData*, bool, float);
        RotateFn*    g_rotate = nullptr;
        PushPullFn*  g_pushPull = nullptr;
        const float* g_rotateDegrees = nullptr;   // fItemRotationSpeed:Workshop's value, as Rotate reads it
        const float* g_pushUnits = nullptr;       // fItemHoldDistantSpeed:Workshop's value, as push and pull reads it
        std::atomic<float> g_stickTurn{ 0 }, g_stickPush{ 0 };

        // The rip-relative movss at a_at (F3 0F 10, ModRM 05 or 0D): the address it reads.
        const float* MovssTarget(std::uintptr_t a_at)
        {
            const auto* op = reinterpret_cast<const std::uint8_t*>(a_at);
            if (op[0] != 0xF3 || op[1] != 0x0F || op[2] != 0x10 || (op[3] != 0x05 && op[3] != 0x0D)) return nullptr;
            std::int32_t rel = 0;
            std::memcpy(&rel, op + 4, sizeof rel);
            return reinterpret_cast<const float*>(a_at + 8 + rel);
        }

        void InstallStickSteps()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: the game's rotate and push are only known for 1.11.240; fRotateSpeed and bStickPushPull do nothing");
                return;
            }
            const auto rotate = REL::Relocation<std::uintptr_t>{ REL::ID{ 2195211 } }.address();
            const auto push = REL::Relocation<std::uintptr_t>{ REL::ID{ 2195139 } }.address();
            const std::uint8_t frame[]{ 0x48, 0x83, 0xEC, 0x38 };   // sub rsp,0x38, both
            if (std::memcmp(reinterpret_cast<const void*>(rotate), frame, sizeof frame) == 0 && (g_rotateDegrees = MovssTarget(rotate + 0x8C)))
                g_rotate = reinterpret_cast<RotateFn*>(rotate);
            else
                REX::WARN("workshop: the game's rotate isn't as expected at {:#x}; fRotateSpeed does nothing", rotate);
            if (std::memcmp(reinterpret_cast<const void*>(push), frame, sizeof frame) == 0 && (g_pushUnits = MovssTarget(push + 4)))
                g_pushPull = reinterpret_cast<PushPullFn*>(push);
            else
                REX::WARN("workshop: the game's push and pull isn't as expected at {:#x}; bStickPushPull does nothing", push);
        }

        // Once the game runs: each step's setting is the one it should be, by the name the Setting keeps 8 bytes past its value.
        bool StepsChecked()
        {
            static int s_ok = -1;
            if (s_ok >= 0) return s_ok == 1;
            const auto named = [](const float* a_value, const char* a_name) {
                auto* setting = RE::GetINISetting(a_name);
                return setting && reinterpret_cast<const std::uint8_t*>(setting) + 8 == reinterpret_cast<const std::uint8_t*>(a_value);
            };
            if (g_rotate && !named(g_rotateDegrees, "fItemRotationSpeed:Workshop")) { REX::WARN("workshop: the game's rotate doesn't read fItemRotationSpeed:Workshop; fRotateSpeed does nothing"); g_rotate = nullptr; }
            if (g_pushPull && !named(g_pushUnits, "fItemHoldDistantSpeed:Workshop")) { REX::WARN("workshop: the game's push and pull doesn't read fItemHoldDistantSpeed:Workshop; bStickPushPull does nothing"); g_pushPull = nullptr; }
            REX::INFO("workshop: the game's rotate {} ({} degrees a call), its push and pull {} ({} units a call)", g_rotate ? "found" : "not used",
                g_rotateDegrees ? *g_rotateDegrees : 0.0f, g_pushPull ? "found" : "not used", g_pushUnits ? *g_pushUnits : 0.0f);
            s_ok = 1;
            return true;
        }

        void StepStick(float a_dt)
        {
            const auto& s = GetSettings();
            const float turn = g_stickTurn.load(), push = g_stickPush.load();
            static float s_turned = 0, s_pushedFrom = -1;
            static double s_since = 0;
            static bool s_turning = false, s_pushing = false;
            const bool asked = g_inMode && g_holding && (turn != 0 || push != 0) && StepsChecked();   // the check may drop either
            const bool turning = asked && turn != 0 && g_rotate;
            const bool pushing = asked && push != 0 && g_pushPull && g_contextCtor;
            auto* angle = REL::Relocation<float*>{ REL::ID{ 4797155 } }.get();
            if (turning) {
                const float speed = TurnSpeed(s.workshopRotateFine, s.workshopRotateSpeed, s.workshopRotateFineSpeed);
                const auto step = StepFor(turn, speed, a_dt, *g_rotateDegrees, 1.0f);
                if (!s_turning) { s_turned = 0; s_since = NowSeconds(); if (s.workshopLog) REX::INFO("workshop: the stick turns what's held, {} degrees a second ({}), angle {:.1f}", speed, s.workshopRotateFine ? "fine" : "coarse", math::Deg(*angle)); }
                const float before = *angle;
                if (step.amount > 0) g_rotate(!step.positive, step.amount, false);
                s_turned += math::Deg(math::WrapPi(*angle - before));
            } else if (s_turning && s.workshopLog) {
                REX::INFO("workshop: the stick turned what's held {:.1f} degrees in {:.2f} s, angle {:.1f}", s_turned, NowSeconds() - s_since, math::Deg(*angle));
            }
            s_turning = turning;
            if (pushing) {
                if (!s_pushing) { s_pushedFrom = HoldDistance(); s_since = NowSeconds(); if (s.workshopLog) REX::INFO("workshop: the stick {} what's held, from {:.0f}", push > 0 ? "pushes" : "pulls", s_pushedFrom); }
                if (const auto step = StepFor(push, s.workshopPushPullSpeed, a_dt, *g_pushUnits, 0); step.amount > 0) {
                    alignas(16) std::byte raw[sizeof(RE::Workshop::ContextData)]{};
                    auto* context = reinterpret_cast<RE::Workshop::ContextData*>(raw);
                    HookedContext(context, RE::PlayerCharacter::GetSingleton());   // the game's own, then the hand's line, as every caller gets
                    g_pushPull(context, step.positive, step.amount);
                }
            } else if (s_pushing && s.workshopLog) {
                REX::INFO("workshop: the hold distance went {:.0f} to {:.0f} in {:.2f} s", s_pushedFrom, HoldDistance(), NowSeconds() - s_since);
            }
            s_pushing = pushing;
        }

        double g_lastBudget = -1;
        bool g_menuSeen = false;
        float g_lastCount[4]{ -1, -1, -1, -1 };
    }

    void InstallPatches()
    {
        InstallNoObjectLimit();
        InstallPointer();
        InstallPlaceInRed();
        InstallGroundSnap();
        InstallStickSteps();
    }

    void OnGameData()
    {
        static ModeLog mode;
        RE::Workshop::RegisterForWorkshopModeEvent(&mode);
        if (!GetSettings().workshopLog) return;
        static PlacedLog placed;
        RE::Workshop::RegisterForItemPlaced(&placed);
        // UIUtils::PlayMenuSound (Address Library 2249707, 0x141086570 in 1.11.240; WorkshopMenu calls it with the sounds' names, re/text.asm
        // 0x140b2d6a3 to 0x140b2d7da) still holds the name in rcx at its first call, +0xD. Only for the log, and only on 1.11.240.
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static REL::THook<void*(const char*)> sound{ "workshop log: menu sounds", REL::ID{ 2249707 }, 0xD, &HookedSoundLookup };
            g_soundHook = &sound;
            const bool ok = *reinterpret_cast<const std::uint8_t*>(REL::Relocation<std::uintptr_t>{ REL::ID{ 2249707 } }.address() + 0xD) == 0xE8 && sound.Init() && sound.Enable();
            REX::INFO("workshop: menu sound log {}", ok ? "on" : "FAILED");
        }
        if (auto* av = RE::ActorValue::GetSingleton()) {
            auto id = [](const RE::ActorValueInfo* a_info) { return a_info ? a_info->GetFormID() : 0u; };
            REX::INFO("workshop: the budget's actor values: current draws {:08X}, max draws {:08X}, current triangles {:08X}, max triangles {:08X}; player owned {:08X}",
                id(av->workshopCurrentDraws), id(av->workshopMaxDraws), id(av->workshopCurrentTriangles), id(av->workshopMaxTriangles), id(av->workshopPlayerOwned));
        }
        REX::INFO("workshop: logging workshop mode and what's placed");
    }

    bool InMode() { return g_inMode; }

    static std::atomic<bool> g_browseGrip{ false };
    bool StickBrowses() { return g_inMode && GetSettings().workshopStickBrowses; }
    void SetBrowseGripHeld(bool a_held) { g_browseGrip = a_held; }
    bool StickRotates() { return g_inMode && g_holding && GetSettings().workshopStickRotates && (!GetSettings().workshopStickBrowses || g_browseGrip); }

    void SetStick(float a_turn, float a_push)
    {
        g_stickTurn = a_turn;
        g_stickPush = a_push;
    }

    bool TurnsByStep()
    {
        const auto& s = GetSettings();
        return g_rotate && TurnSpeed(s.workshopRotateFine, s.workshopRotateSpeed, s.workshopRotateFineSpeed) > 0;
    }

    void Update()
    {
        {
            static auto s_last = std::chrono::steady_clock::now();
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::min(std::chrono::duration<float>(now - s_last).count(), 0.1f);
            s_last = now;
            if (!g_inMode) { std::scoped_lock l(g_smoothMutex); g_smoother.Clear(); }
            StepStick(dt);
        }
        // What's held to place, for [Workshop] bStickRotates (StickRotates, read by the input and the camera).
        {
            const auto* handle = RE::Workshop::GetPlacementItem();
            g_holding = g_inMode && handle && handle->get();
        }
        // [Workshop] bGridSnap and bOutlines onto the game's own settings as each changes, kept out of Fallout4Prefs.ini. In 1.11.240
        // their values are at 0x142edf7c0 and 0x142edf148 (the Setting objects 8 bytes before), and the game reads them where it uses
        // them, so a change takes at once: grid snap in the placement solver (re/text.asm 0x140380ce1), the outline in seven places,
        // among them the highlight's own function (0x1403c52a9).
        {
            static int s_grid = -1, s_outlines = -1;
            const auto set = [](const char* a_name, bool a_value, int& a_was) {
                if (a_was == static_cast<int>(a_value) || a_was == -2) return;
                auto* setting = RE::GetINISetting(a_name);
                if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kBinary) { REX::WARN("workshop: no game setting {}", a_name); a_was = -2; return; }
                hands::KeepOutOfPrefs(setting);
                const bool was = setting->GetBinary();
                setting->SetBinary(a_value);
                a_was = static_cast<int>(a_value);
                REX::INFO("workshop: {} {}, was {} (the setting at {:#x})", a_name, a_value ? 1 : 0, was ? 1 : 0, reinterpret_cast<std::uintptr_t>(setting));
            };
            set("bWorkshopEnableGridBasedSnapping:Workshop", GetSettings().workshopGridSnap, s_grid);
            set("bWorkshopShaderOutlineByDefault:Workshop", GetSettings().workshopOutlines, s_outlines);
        }
        // [Workshop] bObjectSnap through uWorkshopSnapTargetOnlyThreshold:Workshop (75 by default, at 0x142edf070 in 1.11.240). The
        // solver searches the snap points only while the item's count of them (0x1430f7748, in CurrentPlacementItemData at +0x48) is
        // under it, and goes on to grid snap when not (re/text.asm 0x14037f59d to the jae at 0x14037f5b2, which jumps to the grid snap's
        // read at 0x140380ce1); nothing else reads it. 0 turns the search off; on, it goes back to the value it had.
        {
            static int s_objectSnap = -1;
            static std::uint32_t s_threshold = 0;
            const bool on = GetSettings().workshopObjectSnap;
            if (s_objectSnap != -2 && s_objectSnap != static_cast<int>(on)) {
                auto* setting = RE::GetINISetting("uWorkshopSnapTargetOnlyThreshold:Workshop");
                if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kUInt) {
                    REX::WARN("workshop: no game setting uWorkshopSnapTargetOnlyThreshold:Workshop; [Workshop] bObjectSnap does nothing");
                    s_objectSnap = -2;
                } else {
                    hands::KeepOutOfPrefs(setting);
                    const std::uint32_t was = setting->GetUInt();
                    if (s_objectSnap == -1) s_threshold = was;   // the game's own, before NGVR touched it
                    setting->SetUInt(on ? s_threshold : 0);
                    s_objectSnap = static_cast<int>(on);
                    REX::INFO("workshop: object snap {}: uWorkshopSnapTargetOnlyThreshold:Workshop {}, was {} (the setting at {:#x})", on ? "on" : "off",
                        setting->GetUInt(), was, reinterpret_cast<std::uintptr_t>(setting));
                }
            }
        }
        if (!GetSettings().workshopLog) return;
        auto* ui = RE::UI::GetSingleton();
        static const RE::BSFixedString menuName(RE::WorkshopMenu::MENU_NAME);
        auto menu = ui ? ui->GetMenu(menuName) : nullptr;
        auto* workshopMenu = menu ? static_cast<RE::WorkshopMenu*>(menu.get()) : nullptr;
        if (!workshopMenu) { if (g_menuSeen) REX::INFO("workshop: the menu is gone"); g_menuSeen = false; g_lastBudget = -1; return; }
        g_menuSeen = true;
        // The meter's value, which WorkshopMenu keeps from the budget function each frame (re/text.asm 0x140b336d4 to the compare at 0x140b33751).
        const double budget = static_cast<double>(workshopMenu->lastBudget);
        if (budget != g_lastBudget) REX::INFO("workshop: the meter reads {:.3f}", budget);
        g_lastBudget = budget;
        // What's being placed and whether it may go down: the placement status (Address Library 4797145, 0x1430f6ee6 in 1.11.240, written
        // with PlacementStatusValue's values by the placement solver, re/text.asm 0x140381d19 and the sites near it; docs/BASE-BUILDING.md).
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static std::int32_t lastStatus = -1;
            static std::uint32_t lastItem = 0xFFFFFFFF;
            static std::int32_t lastRow = -1;
            const std::int32_t status = *REL::Relocation<std::int8_t*>{ REL::ID{ 4797145 } }.get();
            const auto itemRef = RE::Workshop::GetPlacementItem()->get();
            const std::uint32_t item = itemRef ? itemRef->GetFormID() : 0;
            const std::int32_t row = *RE::Workshop::GetCurrentRow();
            if (status != lastStatus || item != lastItem || row != lastRow)
                REX::INFO("workshop: placing {:08X} {}, status {}, menu row {}", item, itemRef ? NameOf(itemRef.get()) : "(nothing)", status, row);
            lastStatus = status; lastItem = item; lastRow = row;
            // Where the thing being placed is, against the player and the line pointed along, each fLogItemSeconds: the look ray's test.
            static auto s_next = std::chrono::steady_clock::time_point{};
            if (const auto now = std::chrono::steady_clock::now(); itemRef && now >= s_next) {
                s_next = now + std::chrono::microseconds(static_cast<std::int64_t>(GetSettings().workshopLogItemSeconds * 1e6f));
                auto* player = RE::PlayerCharacter::GetSingleton();
                math::Vec3 from{}, along{};
                const int hand = GetSettings().workshopPointerHand;
                const bool pointing = hand >= 0 && hands::WorldPointing(hand, from, along);
                const auto& p = itemRef->data.location;
                const auto& me = player ? player->data.location : RE::NiPoint3{};
                // 0x1430f6ed0: snapped, set with the snap sound (re/text.asm after 0x140380e58) and cleared on the path with no snap (0x140380bea).
                const bool snapped = *reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x30f6ed0 }.address()) != 0;
                REX::INFO("workshop: the item at ({:.0f} {:.0f} {:.0f}), {:.0f} from the player at bearing {:.0f}, {:.0f} above the player's feet, facing {:.1f}; {} along ({:.2f} {:.2f} {:.2f}) at bearing {:.0f}; {} contexts pointed; snapped {}; {} drops skipped",
                    p.x, p.y, p.z, std::hypot(p.x - me.x, p.y - me.y), math::Deg(std::atan2(p.x - me.x, p.y - me.y)), p.z - me.z, math::Deg(itemRef->data.angle.z),
                    pointing ? "the hand" : "the head", along.x, along.y, along.z, math::Deg(std::atan2(along.x, along.y)), g_pointed.load(), snapped, g_dropsSkipped.load());
            }
        }
        // The workshop's own count of what's built, which placing adds to whatever the meter says.
        RE::ObjectRefHandle handle;
        { std::scoped_lock l(g_workshopMutex); handle = g_workshop; }
        const auto workshop = handle.get();
        auto* av = RE::ActorValue::GetSingleton();
        if (!workshop || !av) return;
        RE::ActorValueInfo* const which[4]{ av->workshopCurrentDraws, av->workshopMaxDraws, av->workshopCurrentTriangles, av->workshopMaxTriangles };
        float now[4]{};
        for (int i = 0; i < 4; ++i) now[i] = which[i] ? workshop->GetActorValue(*which[i]) : -1;
        if (std::memcmp(now, g_lastCount, sizeof now) != 0)
            REX::INFO("workshop: {:08X} has {:.0f} draws of {:.0f}, {:.0f} triangles of {:.0f}", workshop->GetFormID(), now[0], now[1], now[2], now[3]);
        std::memcpy(g_lastCount, now, sizeof now);
    }
}
