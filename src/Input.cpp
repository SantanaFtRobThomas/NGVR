#include "Input.h"
#include "Forever.h"
#include "Actions.h"
#include "ArmorSpeed.h"
#include "ActionsLogic.h"
#include "Camera.h"
#include "Config.h"
#include "Debug.h"
#include "Throw.h"
#include "Holsters.h"
#include "Headset.h"
#include "MathLogic.h"
#include "Panel.h"
#include "Terminal.h"
#include "Lockpick.h"
#include "Grab.h"
#include "GunPalette.h"
#include "HandHud.h"
#include "Reload.h"
#include "Hands.h"
#include "InputLogic.h"
#include "RouteLogic.h"
#include "UiLogic.h"
#include "Melee.h"
#include "Menu.h"
#include "MenuRef.h"
#include "OffPrompt.h"
#include "Prompts.h"
#include "Subtitles.h"
#include "Vats.h"
#include "Holotape.h"
#include "Workshop.h"
#include "WorkshopLogic.h"

namespace ngvr
{
    namespace
    {
        // declared here so <xinput.h> and its import library aren't needed
        struct XINPUT_GAMEPAD { std::uint16_t wButtons; std::uint8_t bLeftTrigger, bRightTrigger; std::int16_t sThumbLX, sThumbLY, sThumbRX, sThumbRY; };
        struct XINPUT_STATE { std::uint32_t dwPacketNumber; XINPUT_GAMEPAD Gamepad; };
        struct XINPUT_VIBRATION { std::uint16_t wLeftMotorSpeed, wRightMotorSpeed; };
        struct XINPUT_CAPABILITIES { std::uint8_t Type, SubType; std::uint16_t Flags; XINPUT_GAMEPAD Gamepad; XINPUT_VIBRATION Vibration; };
        constexpr std::uint32_t ERROR_SUCCESS_ = 0, ERROR_DEVICE_NOT_CONNECTED_ = 1167;
        enum : std::uint16_t {
            kDpadUp = 0x0001, kDpadDown = 0x0002, kDpadLeft = 0x0004, kDpadRight = 0x0008, kStart = 0x0010, kBack = 0x0020,
            kLS = 0x0040, kRS = 0x0080, kLB = 0x0100, kRB = 0x0200, kBtnA = 0x1000, kBtnB = 0x2000, kBtnX = 0x4000, kBtnY = 0x8000
        };
        using GetStateFn = std::uint32_t(__stdcall*)(std::uint32_t, XINPUT_STATE*);
        using SetStateFn = std::uint32_t(__stdcall*)(std::uint32_t, XINPUT_VIBRATION*);
        using GetCapsFn = std::uint32_t(__stdcall*)(std::uint32_t, std::uint32_t, XINPUT_CAPABILITIES*);
        GetStateFn g_getStateOld = nullptr;
        SetStateFn g_setStateOld = nullptr;
        GetCapsFn  g_getCapsOld = nullptr;
        std::uint32_t g_packet = 1;
        XINPUT_GAMEPAD g_lastPad{};
        std::atomic<float> g_lastMoveX{ 0 }, g_lastMoveY{ 0 };
        std::atomic<float> g_moveRaw{ 0 }, g_movePad{ 0 };
        std::atomic<bool> g_stickTaken[2]{};
        std::atomic<std::uint64_t> g_polls{ 0 };
        std::atomic<bool> g_hammerGunGrip{ false };

        // in the order of Settings::map, as (hand, button bit) pairs
        struct Control { int hand; std::uint32_t bit; };
        constexpr Control kControls[12]{
            { 1, kTrigger }, { 0, kTrigger }, { 1, kGrip }, { 0, kGrip }, { 1, kA }, { 1, kB }, { 0, kA }, { 0, kB },
            { 1, kStickClick }, { 0, kStickClick }, { 1, kMenu }, { 0, kMenu }
        };

        std::uint32_t PadFor(const std::string& a_name, int a_slot)
        {
            if (const auto prompt = actions::PromptPad(a_slot)) return prompt;
            const auto bit = input::PadBitOf(a_name);
            return bit != 0 ? bit : actions::PadFallback(a_slot);
        }

        bool GripTriggerMenuUp()
        {
            const auto& s = GetSettings();
            if (s.gripTriggerMenus.empty()) return false;
            static std::mutex s_mutex;
            static std::string s_from;
            static std::vector<RE::BSFixedString>* s_names = nullptr;
            std::scoped_lock l(s_mutex);
            if (!s_names || s_from != s.gripTriggerMenus) {
                if (!s_names) s_names = new std::vector<RE::BSFixedString>();   // never freed: kept past the game's string cache at exit
                s_names->clear();
                s_from = s.gripTriggerMenus;
                for (std::size_t at = 0; at <= s_from.size();) {
                    const auto comma = std::min(s_from.find(',', at), s_from.size());
                    if (const auto t = config::trim(std::string_view(s_from).substr(at, comma - at)); !t.empty()) s_names->emplace_back(std::string(t).c_str());
                    at = comma + 1;
                }
            }
            auto* const ui = RE::UI::GetSingleton();
            return ui && std::ranges::any_of(*s_names, [&](const RE::BSFixedString& a_n) { return menus::IsOpen(ui, a_n); });
        }

        std::atomic<bool> g_padSqueeze[2]{};

        // any thread may call it
        std::uint32_t TriggerPadNow()
        {
            const auto& s = GetSettings();
            if (s.triggerPadMenus.empty()) return 0;
            static std::mutex s_mutex;
            static std::string s_from;
            static std::vector<std::pair<RE::BSFixedString, std::uint32_t>>* s_entries = nullptr;
            std::scoped_lock l(s_mutex);
            if (!s_entries || s_from != s.triggerPadMenus) {
                if (!s_entries) s_entries = new std::vector<std::pair<RE::BSFixedString, std::uint32_t>>();   // never freed: kept past the game's string cache at exit
                s_entries->clear();
                s_from = s.triggerPadMenus;
                for (const auto& e : input::TriggerPadEntries(s_from)) s_entries->emplace_back(RE::BSFixedString(e.menu.c_str()), e.pad);
                if (s_entries->empty()) REX::WARN("input: [Input] sTriggerPadMenus={} has no Menu:Button entry with a pad button", s_from);
            }
            auto* const ui = RE::UI::GetSingleton();
            if (!ui) return 0;
            for (const auto& [name, pad] : *s_entries)
                if (menus::IsOpen(ui, name)) return pad;
            return 0;
        }

        bool XdiLoaded()
        {
            static const bool s_loaded = REX::W32::GetModuleHandleW(L"XDI.dll") != nullptr;   // first asked in play, with every plugin loaded
            return s_loaded;
        }
        bool WheelUp()
        {
            bool plays = false;
            return subtitles::InConversation(plays) && !plays;
        }

        // any thread: RouteNow runs on the UI thread for the hints too
        bool ConversationHeld(const Settings& s, bool* a_linePlays = nullptr)
        {
            if (a_linePlays) *a_linePlays = false;
            if (!s.flickSkipsLine) return false;
            bool plays = false;
            const bool open = subtitles::InConversation(plays);
            if (a_linePlays) *a_linePlays = plays;
            static std::atomic<std::int64_t> s_lastOpen{ 0 };
            const std::int64_t now = std::chrono::steady_clock::now().time_since_epoch().count();
            if (open) { s_lastOpen = now; return true; }
            const std::int64_t last = s_lastOpen.load();
            return last != 0 && std::chrono::duration<float>(std::chrono::steady_clock::duration(now - last)).count() < s.conversationGrace;
        }

        route::Now RouteNow(const Settings& s, bool a_underBox = false)
        {
            route::Now n;
            for (int i = 0; i < 12; ++i) {
                n.pad[i] = PadFor(s.map[i], i);
                n.hand[i] = s.controlHand[i];
                n.takes[i] = s.sendActions && actions::Takes(i);
                n.nearHead[i] = s.vatsNearHead > 0 && _stricmp(s.map[i].c_str(), "VATS") == 0 && !actions::PromptPad(i);
                if (n.activateSlot < 0 && _stricmp(s.map[i].c_str(), "Activate") == 0) n.activateSlot = i;
            }
            for (int j = 0; j < 6; ++j) n.keys[j] = ui::VirtualKey(s.laserKeys[j]);
            n.context = a_underBox ? 16 : actions::TopContext();   // 16: UserEvents::INPUT_CONTEXT_ID::kWorkshop
            n.mouse = a_underBox ? false : panel::MouseMode();
            n.gunHand = s.gunHand;
            n.quickHand = input::QuickClickHand(s.quickEnabled, s.quickOpenHand);
            // not under a game menu (its first message box, Store's question): there every control is as [Input] maps it
            const bool two = workshop::TwoModes() && (a_underBox || !panel::Up());
            n.twoModes = two;
            n.pointing = s.workshopPointerHand >= 0 ? s.workshopPointerHand : s.controlHand[0];
            // not on a menu's panel: ExamineConfirmMenu took the pull as A, its Yes, as well as the click on Cancel
            const bool laserClicks = !a_underBox && s.workshopLaserTriggerClicks && panel::ClickHand() == n.pointing;
            n.acceptHand = s.workshopTriggerAccepts && workshop::InMode() && !two && !laserClicks ? n.pointing : -1;
            // in the Pip-Boy and seated Y is the pad's Y, not sLeftB's Pause, which brought up the pause menu
            static const RE::BSFixedString& s_pipboyName = Forever<RE::BSFixedString>("PipboyMenu");
            static const RE::BSFixedString& s_sitName = Forever<RE::BSFixedString>("SitWaitMenu");
            n.pipboyY = (s.pipboyYIsPadY && menus::IsOpen(RE::UI::GetSingleton(), s_pipboyName)) || (s.sitYIsPadY && menus::IsOpen(RE::UI::GetSingleton(), s_sitName));
            n.padYSlot = s.padYSlot;
            static const RE::BSFixedString& s_looksName = Forever<RE::BSFixedString>("LooksMenu");
            const bool looksUp = menus::IsOpen(RE::UI::GetSingleton(), s_looksName);
            n.looksDone = s.looksDoneOnRightGrip && looksUp;
            // the left grip is RT in the looks menu: the right trigger is the laser's click, so nothing pressed RT
            n.looksNext = s.looksNextOnLeftGrip && looksUp;
            n.looksNoFace = prompts::LooksFaceUp();
            n.gripTriggers = GripTriggerMenuUp();
            n.triggerPad = TriggerPadNow();
            if (two) {
                const auto mode = workshop::CurrentTwoMode();
                const bool pointed = workshop::Pointing();
                const auto r = workshop::TwoModeRouteOf(mode, workshop::Taken(), false, pointed, s.workshopPlaceOnPointing);
                n.twoTrigger = r.trigger == workshop::TriggerHand::Off ? 1 - n.pointing : r.trigger == workshop::TriggerHand::Pointing ? n.pointing : -1;
                const auto tap = static_cast<workshop::PointedAction>(s.workshopGeneralTapA);
                if (mode == workshop::TwoMode::General && pointed)
                    n.twoA = tap == workshop::PointedAction::Scrap ? route::kX : tap == workshop::PointedAction::Store ? route::kB : 0;
            }
            n.offBack = (s.workshopOffHandBack || two) && workshop::InMode();
            n.offBackPutsBack = n.offBack && workshop::Holding();
            // not with nothing held, where B backs out of the build menu's rows; the quick menu's case is Menu.cpp's
            if (s.workshopNudgeBLeaves && workshop::Nudging() && workshop::InMode() && !panel::Up() && !menu::QuickOpen()) n.nudgeLeaveHand = s.gunHand;
            n.vatsCrit = vats::CritTakes();
            n.vatsCritHands = s.vatsCritHands;
            n.lockTurnHand = lockpick::Active() ? lockpick::LockHand() : -1;
            // the game's own wheel has its bottom choice on A, and a pick can't start the conversation over
            n.conversationNoA = ConversationHeld(s) && !route::WheelTakesA(s.wheelPicksWithA, XdiLoaded(), WheelUp());
            n.armorExit = s.powerArmorExitOffHand && actions::InPlay() && RE::PowerArmor::PlayerInPowerArmor();
            n.offPicks = actions::InPlay() && hands::PickFound() && hands::PickHand() == 1 - s.gunHand;
            n.onActivateIdle = n.offPicks;
            n.laserHand = a_underBox ? -1 : n.mouse ? s.laserHandAt : panel::ClickHand() >= 0 ? panel::ClickHand() : terminal::ClickHand();
            // a held wire takes the pad's Y even on the placing trigger: the game's A does nothing to a wire
            if (s.workshopOffTriggerWires && two && !n.mouse) {
                const int h = 1 - n.pointing;
                const auto mode = workshop::CurrentTwoMode();
                const bool wire = mode == workshop::TwoMode::Carry && workshop::HoldingWire();
                const bool general = mode == workshop::TwoMode::General && workshop::PointedTakesWire();
                if ((wire || (general && h != n.twoTrigger)) && h != n.laserHand && h != n.acceptHand) n.wireHand = h;
            }
            // not in Carry: no other control sends its SCRAP, and neither Supply Line nor Tag for Search has a use
            if (const auto rb = static_cast<workshop::SupplyControl>(s.workshopSupplyLineControl);
                rb != workshop::SupplyControl::None && two && !n.mouse && workshop::CurrentTwoMode() != workshop::TwoMode::Carry) {
                const int off = 1 - n.pointing;
                for (int i = 0; i < 12; ++i) {
                    const auto k = route::kKinds[i];
                    if (n.hand[i] != off) continue;
                    if ((rb == workshop::SupplyControl::Lower && k == route::Kind::A) || (rb == workshop::SupplyControl::Click && k == route::Kind::StickClick && off != n.quickHand))
                        n.rbSlot = i;
                }
            }
            if (s.menuLayout) {
                for (int p = 0; p < 12; ++p) n.layout[p] = input::PadBitOf(s.menuMap[p]);
                n.menuButtons = a_underBox ? 0 : actions::MenuButtons();
            }
            return n;
        }

        void LogRoute(const route::Uses& a_u, int a_context)
        {
            static route::Uses s_said{};
            static bool s_any = false;
            if (s_any && a_u == s_said) return;
            s_any = true;
            s_said = a_u;
            std::string line;
            for (int i = 0; i < 12; ++i) {
                const auto& x = a_u[i];
                line += std::format("{}{} {}", i ? "; " : "", route::kSlotNames[i], route::kViaNames[static_cast<int>(x.via)]);
                if (x.via == route::Via::Pad || x.via == route::Via::Action) line += std::format(" {}", input::PadNameOf(x.pad));
                if (x.via == route::Via::Key) line += std::format(" key {:#x}", x.key);
                if (x.why != route::Why::Setting) line += std::format(" ({})", route::kWhyNames[static_cast<int>(x.why)]);
                if (x.nearHead) line += " by the head";
            }
            REX::INFO("input: route now, context {}: {}", a_context, line);
        }

        float AfterDeadzone(float a_v)
        {
            const float dz = GetSettings().stickDeadzone;
            const float mag = std::fabs(a_v);
            if (mag <= dz) return 0;
            return (mag - dz) / (1.0f - dz) * (a_v < 0 ? -1.0f : 1.0f);
        }
        std::int16_t ToAxis(float a_v) { return static_cast<std::int16_t>(std::clamp(a_v, -1.0f, 1.0f) * 32767.0f); }
        std::int16_t Axis(float a_v) { return ToAxis(AfterDeadzone(a_v)); }

        // the stick pushes relative to the head or a controller, but the game takes it relative to the player
        void TurnMoveStick(const Frame& a_f, float& a_x, float& a_y)
        {
            const auto& s = GetSettings();
            const Pose* ref = s.moveRelativeToAt == "left" ? &a_f.hand[0].pose : s.moveRelativeToAt == "right" ? &a_f.hand[1].pose : &a_f.head;
            if (!ref->valid) return;
            math::Mat3 rot;
            std::memcpy(rot.m, ref->rot, sizeof rot.m);
            math::RotateStick(a_x, a_y, math::WrapPi(math::TrackingYaw(rot) - PlayYaw()));
        }

        std::atomic<std::uint32_t> g_buttonsSeen[2]{}, g_menuHeld[2]{};
        std::uint32_t LooksTakes(int a_hand)
        {
            const auto& s = GetSettings();
            if (!s.looksGripsMenus || (!s.looksDoneOnRightGrip && !s.looksNextOnLeftGrip)) return 0;
            const bool right = s.looksDoneOnRightGrip && s.controlHand[2] == a_hand, left = s.looksNextOnLeftGrip && s.controlHand[3] == a_hand;
            if (!right && !left) return 0;
            static const RE::BSFixedString& s_name = Forever<RE::BSFixedString>("LooksMenu");
            return menus::IsOpen(RE::UI::GetSingleton(), s_name) ? kGrip : 0;
        }

        std::uint32_t MenuTakesNow(int a_hand)
        {
            const auto& s = GetSettings();
            const std::uint32_t grips = GripTriggerMenuUp() ? kGrip : 0;
            const std::uint32_t triggers = TriggerPadNow() != 0 ? kTrigger : 0;
            if (!s.menuLayout) return LooksTakes(a_hand) | grips | triggers;
            std::array<std::uint32_t, 12> layout{};
            for (int p = 0; p < 12; ++p) layout[p] = input::PadBitOf(s.menuMap[p]);
            return route::MenuTakes(layout, actions::MenuButtons(), a_hand) | LooksTakes(a_hand) | grips | triggers;
        }

        std::mutex g_latchMutex;   // the game's poll and, in the mouse mode, the render thread both latch
        void LatchMenuPresses(const Frame& a_f)
        {
            const auto& s = GetSettings();
            std::scoped_lock l(g_latchMutex);
            for (int h = 0; h < 2; ++h) {
                const std::uint32_t b = a_f.hand[h].buttons;
                std::uint32_t menu = g_menuHeld[h].load() & b;
                if (const std::uint32_t fresh = b & ~g_buttonsSeen[h].load()) {
                    const std::uint32_t taken = fresh & MenuTakesNow(h);
                    if (taken && s.logInputEvents) REX::INFO("input: hand {}'s press {:#x} is a menu's: NGVR's own uses of it stand aside till it's let go", h, taken);
                    menu |= taken;
                }
                g_menuHeld[h] = menu;
                g_buttonsSeen[h] = b;
            }
        }

        // id 2194970, the game's workshop search as the quick menu uses it; asked on the task queue twice a second
        std::atomic<bool> g_workshopNear{ false };
        constexpr int     kLootContext = 25;   // input context of QuickContainerMenu: the loot list, up over play
        void AskWorkshopNear()
        {
            static auto s_asked = std::chrono::steady_clock::time_point{};
            static std::atomic<bool> s_pending{ false };
            const auto now = std::chrono::steady_clock::now();
            if (now - s_asked < std::chrono::milliseconds(500) || s_pending.exchange(true)) return;
            s_asked = now;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { s_pending = false; return; }
            task->AddTask([] {
                auto* player = RE::PlayerCharacter::GetSingleton();
                const bool near = player && RE::Workshop::FindNearestValidWorkshop(*player) != nullptr;
                if (g_workshopNear.exchange(near) != near && GetSettings().logInputEvents)
                    REX::INFO("input: {} ([Workshop] bHoldToEnter)", near ? "a workshop is near: a hold of the off hand's upper button enters it" : "no workshop near");
                s_pending = false;
            });
        }

        void EnterWorkshopByHold()
        {
            auto* task = F4SE::GetTaskInterface();
            if (!task) return;
            task->AddTask([] {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* near = player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;
                if (!near) { REX::INFO("input: the off hand's upper button held, but no workshop is near now ([Workshop] bHoldToEnter)"); return; }
                REX::INFO("input: the off hand's upper button held {:.1f} s: entering workshop mode at {:08X} ([Workshop] bHoldToEnter)",
                    GetSettings().workshopEnterHoldSeconds, near->GetFormID());
                RE::Workshop::StartWorkshop(near);   // id 2195134, as the quick menu's Enter workshop
            });
        }

        XINPUT_GAMEPAD PadFromFrame(const Frame& a_f)
        {
            XINPUT_GAMEPAD pad{};
            const auto& s = GetSettings();
            static input::Sticks s_sticks;
            static auto s_lastPoll = std::chrono::steady_clock::now();
            const auto poll = std::chrono::steady_clock::now();
            const float pollDt = std::min(std::chrono::duration<float>(poll - s_lastPoll).count(), 0.1f);
            s_lastPoll = poll;
            auto sticks = input::StepSticks(s_sticks, (a_f.hand[0].buttons & kStickClick) != 0, (a_f.hand[1].buttons & kStickClick) != 0, pollDt, s.stickClickWaitSeconds);
            // a pad click on another control's region isn't a stick click: Pad.cpp put that control's bit in instead
            for (int h = 0; h < 2; ++h)
                if (a_f.hand[h].clickAs != kStickClick) sticks.pass[h] = false;
            if (s.workshopHoldToEnter) AskWorkshopNear();
            static bool s_bipodPassWas = false, s_bipodPress = false;
            {
                const bool pass = sticks.pass[s.gunHand];
                if (pass && !s_bipodPassWas) {
                    s_bipodPress = hands::BipodOwnsClick();
                    if (s_bipodPress) hands::BipodClicked();
                }
                if (!pass) s_bipodPress = false;
                s_bipodPassWas = pass;
            }
            // [Quick] fOpenHoldSeconds: so the turning stick pushed hard enough to click doesn't open it
            const int quickHand = input::QuickClickHand(s.quickEnabled, s.quickOpenHand);
            static bool  s_quickWas = false;
            static float s_quickHeld = 0;
            {
                const bool down = quickHand >= 0 && sticks.pass[quickHand] && !(s_bipodPress && quickHand == s.gunHand);
                const bool click = input::HeldFor(s_quickHeld, down, pollDt, s.quickOpenHold);
                if (click && !s_quickWas) menu::ToggleQuick(quickHand);
                s_quickWas = click;
            }
            // the grip stays the hammer's till let go, so it isn't a fresh press to the game as it cocks
            static bool s_thumbGrip = false;
            const bool thumbMoves = s.reloadHammerFlickMoveStick && s.stickRoleAt[s.gunHand] == static_cast<int>(input::StickRole::Move);
            const bool thumbStick = s.reloadEnabled && s.reloadHammers && s.reloadHammerFlick && (thumbMoves || s.stickRoleAt[s.gunHand] == static_cast<int>(input::StickRole::Turn));
            {
                const bool gunGrip = (input::PlayButtons(s.gunHand, a_f.hand[s.gunHand].buttons) & kGrip) != 0;
                const bool was = s_thumbGrip;
                s_thumbGrip = thumbStick && gunGrip && (s_thumbGrip || reload::HammerThumbable());
                if (s_thumbGrip != was) REX::INFO("input: the gun hand's grip {} the hammer's", s_thumbGrip ? "is" : "is no longer");
                g_hammerGunGrip = s_thumbGrip;
            }
            // the arm swings the weapon, so the attack button mustn't start the game's swing as well
            const bool meleeOut = s.meleeEnabled && (hands::SwungOut() || (s.meleeFists && hands::FistsOut()));
            // [Melee] sTriggerWeapons: a press begun drawn, so the press that drew it doesn't go on as a rev
            static bool s_trigWas = false, s_trigRevs = false;
            {
                const bool trig = (a_f.hand[s.gunHand].buttons & kTrigger) != 0;
                if (trig && !s_trigWas) s_trigRevs = melee::TriggerWeaponOut();
                if (!trig || !melee::TriggerWeaponOut()) s_trigRevs = false;
                s_trigWas = trig;
            }
            const bool swungNoTrigger = (meleeOut && !s.meleeTrigger && !s_trigRevs) || reload::WithholdsTrigger() || hands::Carried();
            // [Melee] bBashSwings=0 because under bNoNativeHit the game's bash lands nothing and still uses action points
            const bool gunNoBash = !s.meleeGunGripBash && hands::GunOut() && !hands::SwungOut();
            // with nothing out the game's bash draws the weapon, which a grip the grab had nothing for did
            const bool awayNoBash = !s.meleeAwayGripBash && !hands::GunOut() && !hands::SwungOut() && !hands::FistsOut();
            const bool noBash = (meleeOut && !s.meleeBash) || gunNoBash || awayNoBash;
            static bool s_noBashSaid = false;
            if (noBash != s_noBashSaid) {
                REX::INFO("input: the bash {} the game", noBash ? "is kept from" : "goes to");
                s_noBashSaid = noBash;
            }
            const auto press = [&](std::uint32_t a_bit, bool a_menu = false) {
                if (a_bit == 0x10000) pad.bLeftTrigger = 255;
                else if (a_bit == 0x20000) { if (a_menu || !swungNoTrigger) pad.bRightTrigger = 255; }
                else pad.wButtons |= static_cast<std::uint16_t>(a_bit);
            };
            const int off = 1 - s.gunHand;
            // the game gets nothing, action included: a B in the magazine's learn mode is the gun's switch, not the Pip-Boy
            const bool blocked = hands::Adjusting();
            route::Now routeNow = RouteNow(s);
            routeNow.mouse = false;
            const int pointing = routeNow.pointing;
            const bool two = routeNow.twoModes;
            const int twoOff = 1 - pointing;
            const bool gripBack = two && ((a_f.hand[0].buttons & kGrip) != 0 || (a_f.hand[1].buttons & kGrip) != 0);
            const auto twoMode = two ? workshop::CurrentTwoMode() : workshop::TwoMode::General;
            const auto route = two ? workshop::TwoModeRouteOf(twoMode, workshop::Taken(), gripBack, workshop::Pointing(), s.workshopPlaceOnPointing) : workshop::TwoModeRoute{};
            if (static bool s_said = false; gripBack != s_said) {
                s_said = gripBack;
                REX::INFO("input: workshop {}: a grip {}", workshop::TwoModeName(twoMode), gripBack ? "held: the sticks walk and turn" : "let go: the sticks are the mode's again, each once it's back near the middle");
            }
            if (static int s_said = -1; (two ? static_cast<int>(twoMode) : -1) != s_said) {
                s_said = two ? static_cast<int>(twoMode) : -1;
                if (two) REX::INFO("input: workshop mode in {} ([Workshop] bTwoModes)", workshop::TwoModeName(twoMode));
            }
            const int acceptHand = routeNow.acceptHand;
            const bool gripWorks = workshop::GripMoveStick() && (a_f.hand[pointing].buttons & kGrip) != 0;
            static bool s_gripSaid = false;
            if (gripWorks != s_gripSaid) {
                REX::INFO("input: workshop mode: the grip {} the moving stick", gripWorks ? "gives what's held" : "gives you back");
                s_gripSaid = gripWorks;
            }
            const bool offBack = routeNow.offBack;
            // kept till let go: held past leaving, it reached the game as sLeftB's Pause, toggling the pause menu repeatedly
            static bool s_offBDown = false, s_offBOurs = false;
            const bool offBDown = (a_f.hand[off].buttons & kB) != 0;
            if (offBDown && !s_offBDown) s_offBOurs = offBack;
            if (!offBDown) s_offBOurs = false;
            s_offBDown = offBDown;
            const bool offBKept = offBack || (s.workshopLeaveHoldKeepsButton && s_offBOurs);
            // kept till let go: the armor's flag clears mid-hold, and falling back to the button's own control re-entered the armor
            const bool armorExit = routeNow.armorExit;
            const bool offPicks = routeNow.offPicks;
            static bool s_offADown = false, s_offAsActivate = false, s_offOwnPrompt = false;
            const bool offADown = (a_f.hand[off].buttons & kA) != 0;
            if (offADown && !s_offADown) {
                s_offAsActivate = armorExit || offPicks;
                s_offOwnPrompt = !s_offAsActivate && actions::InPlay() && offprompt::Up();
                if (s_offOwnPrompt) {
                    if (s.logInputEvents) REX::INFO("input: the off hand's lower button down with its own prompt up: it activates that ([Activate] bBothPrompts)");
                    offprompt::Activate();
                }
            }
            if (!offADown) s_offAsActivate = s_offOwnPrompt = false;
            s_offADown = offADown;
            static bool s_onDown = false, s_onIdle = false;
            const int activateAt = routeNow.activateSlot;
            const bool onDown = activateAt >= 0 && activateAt < 12 && route::kKinds[activateAt] == route::Kind::A && routeNow.hand[activateAt] != off &&
                (a_f.hand[routeNow.hand[activateAt]].buttons & kA) != 0;
            if (onDown && !s_onDown) {
                s_onIdle = routeNow.onActivateIdle;
                if (s_onIdle && s.logInputEvents) REX::INFO("input: the gun hand's Activate down while the off hand has the pick: it presses nothing ([Activate] bEitherHand)");
            }
            if (!onDown) s_onIdle = false;
            s_onDown = onDown;
            const bool offActivates = s_offAsActivate;
            const int activateSlot = offActivates ? routeNow.activateSlot : -1;
            if (static bool s_said = false; armorExit != s_said) {
                s_said = armorExit;
                REX::INFO("input: {}", armorExit ? "in power armor, in play: the off hand's lower button is Activate, until it's let go ([Input] bPowerArmorExitOffHand)" : "out of power armor or play: the off hand's lower button as mapped, from its next press");
            }
            if (static bool s_said = false; offActivates != s_said) {
                s_said = offActivates;
                REX::INFO("input: the off hand's lower button {}", offActivates ? std::format("down {}: Activate, through {}", armorExit ? "in power armor" : "with its line on something ([Activate] bEitherHand)",
                    activateSlot >= 0 ? std::format("control {}", activateSlot) : std::string("the pad's A")) : "let go");
            }
            static bool s_triggerWas = false, s_triggerTaps = false;
            static auto s_tapUntil = std::chrono::steady_clock::time_point{};
            if (acceptHand < 0) s_triggerWas = s_triggerTaps = false;   // a pull let go outside workshop mode isn't still under way in it
            bool activateToGame = offActivates;
            const bool pipY = routeNow.pipboyY;
            if (static bool s_said = false; pipY != s_said) {
                s_said = pipY;
                const std::string_view control = routeNow.padYSlot >= 0 && routeNow.padYSlot < 12 ? route::kSlotNames[routeNow.padYSlot] : std::string_view{ "no control" };
                if (pipY) REX::INFO("input: the Pip-Boy open, or seated: {} is the pad's Y ([Input] sPadYControl, bPipboyYIsPadY, bSitYIsPadY)", control);
                else REX::INFO("input: {} as mapped again", control);
            }
            routeNow.armorExit = offActivates;
            routeNow.offPicks = false;   // bEitherHand's press is offActivates too, kept to the part it went down with
            routeNow.onActivateIdle = s_onIdle;
            routeNow.offBack = offBKept;
            const route::Uses routed = route::RouteOf(routeNow);
            if (s.logInputEvents) LogRoute(routed, routeNow.context);
            // a press keeps the route it began with, so Pause held into the pause menu doesn't become its Y (ResetToDefault)
            route::Uses played = routed;
            if (s.menuLayout) {
                auto n = routeNow;
                n.layout = {};
                played = route::RouteOf(n);
            }
            static bool s_wasDown[12]{}, s_menuPress[12]{}, s_nudgePress[12]{}, s_heldWas[12]{}, s_letGo[12]{};
            static int  s_beganIn[12]{};
            const int menuContextUp = [] {
                int stack[actions::kStackKept];
                const int n = actions::ContextStack(stack);
                for (int k = n - 1; k >= 0; --k)
                    if (route::IsMenuContext(stack[k])) return stack[k];
                return -1;
            }();
            static route::Use s_menuUse[12]{};
            static bool s_wasHeldMenuGrip[12]{};   // for the log of a menu's grip play would have taken
            bool looksNextHeld = false;   // [Looks] bNextOnLeftGrip: the grip's RT, kept through the triggers' pass below
            static input::HoldOrTap s_gunMenu;
            bool gunMenuOpen = false;
            bool gripLT = false, gripRT = false;   // [Input] sGripTriggerMenus: the grips' LT and RT, set after the triggers' passes below
            for (int i = 0; i < 12; ++i) {
                const auto& c = kControls[i];
                const int hand = s.controlHand[i];
                {
                    const bool down = c.bit == kStickClick ? sticks.pass[hand] : (a_f.hand[hand].buttons & c.bit) != 0;
                    if (down && !s_wasDown[i]) {
                        s_nudgePress[i] = routed[i].why == route::Why::NudgeLeave;
                        if (s_nudgePress[i]) {
                            ApplySetting("Workshop", "bNudge", "0");
                            REX::INFO("input: control {} pressed in nudge mode: nudge mode off ([Workshop] bNudgeBLeaves)", i);
                        }
                        // held till let go, so an A held as the conversation ends never becomes play's Activate
                        s_menuPress[i] = routed[i].why == route::Why::MenuLayout || routed[i].why == route::Why::TriggerPad || routed[i].why == route::Why::ConversationA;
                        if (routed[i].why == route::Why::ConversationA && s.logInputEvents)
                            REX::INFO("input: control {} pressed in a conversation: nothing, the flick down skips ([Input] bFlickSkipsLine)", i);
                        s_menuUse[i] = routed[i];
                        if (c.bit == kTrigger) g_padSqueeze[hand] = routed[i].why == route::Why::TriggerPad;
                        if (routed[i].why == route::Why::TriggerPad)
                            REX::INFO("input: control {} pressed: the pad's {} ([Input] sTriggerPadMenus)", i, input::PadNameOf(routed[i].pad));
                        else if (s_menuPress[i] && s.logInputEvents)
                            REX::INFO("input: control {} pressed in a menu: {} ([Input] bMenuLayout)", i, routed[i].via == route::Via::Click ? std::string("the laser's click") : std::format("the pad's {}", input::PadNameOf(routed[i].pad)));
                    }
                    if (!down) s_menuPress[i] = s_nudgePress[i] = false;
                    if (!down && c.bit == kTrigger) g_padSqueeze[hand] = false;
                    s_wasDown[i] = down;
                }
                const bool menu = s_menuPress[i];
                const route::Use& use = menu ? s_menuUse[i] : played[i];
                bool held = c.bit == kStickClick ? sticks.pass[hand] && input::ReachesGame(i, hand, quickHand) && !(s_bipodPress && hand == s.gunHand) : (a_f.hand[hand].buttons & c.bit) != 0;
                // a menu's own grip isn't play's: with the Ripper out the swung weapon's rule cut the looks menu's RT
                const bool menuGrip = use.why == route::Why::LooksNext || use.why == route::Why::GripTriggers || use.why == route::Why::LooksDone;
                if (menuGrip && held && !s_wasHeldMenuGrip[i]) {
                    if (hands::LeftGripOnGun() || grab::OwnsGrip(hand) || holsters::OwnsButton(hand, c.bit) || (noBash && actions::IsMelee(i)))
                        REX::INFO("input: control {} is the menu's ({}), though play would take it (the barrel {}, a grab {}, a holster {}, the bash {})", i,
                            use.why == route::Why::LooksNext ? "[Looks] bNextOnLeftGrip" : use.why == route::Why::LooksDone ? "[Looks] bDoneOnRightGrip" : "[Input] sGripTriggerMenus",
                            hands::LeftGripOnGun(), grab::OwnsGrip(hand), holsters::OwnsButton(hand, c.bit), noBash && actions::IsMelee(i));
                }
                s_wasHeldMenuGrip[i] = menuGrip && held;
                bool thumbClaim = false;
                if (!menu && !menuGrip) {
                    if (hand == off && c.bit == kGrip && hands::LeftGripOnGun()) held = false;
                    if (c.bit == kGrip && grab::OwnsGrip(hand)) held = false;
                    if (c.bit == kTrigger && grab::OwnsTrigger(hand)) held = false;
                    if (c.bit == kGrip && throwing::OwnsGrip(hand)) held = false;
                    if (c.bit == kGrip && holotape::OwnsGrip(hand)) held = false;
                    if (holsters::OwnsButton(hand, c.bit)) held = false;
                    if (c.bit == kTrigger && throwing::OwnsTrigger(hand)) held = false;
                    if (hand == off && c.bit == kGrip && reload::OwnsOffHand()) held = false;
                    if (hand == off && c.bit == kTrigger && reload::OwnsOffTrigger()) held = false;
                    if (reload::OwnsEjectPress(hand, c.bit, held)) held = false;
                    if (hand == s.gunHand && c.bit == kGrip && hands::GunGripTaken()) held = false;
                    if (hand == s.gunHand && c.bit == kGrip && s_thumbGrip) { thumbClaim = held; held = false; }
                }
                // after the claims above, so a grip the hammer, a grab, a holster or the carry took isn't held here
                if (!menu && !menuGrip && c.bit == kGrip && hand == gunpalette::StickMenuHand()) {
                    // a grip whose hold throws the grenade stays the game's: the menu took the hold and the grenade never left
                    bool leftToThrow = false;
                    if (s.gunPaletteStickLeavesThrow && actions::IsMelee(i) && !noBash) {
                        static RE::Setting* const delay = RE::GetINISetting("fThrowDelay:Controls");   // looked up once: the look-up walks the list
                        leftToThrow = !delay || delay->GetFloat() < 10.0f;
                        static int s_said = -1;
                        if (s_said != static_cast<int>(leftToThrow)) {
                            s_said = static_cast<int>(leftToThrow);
                            REX::INFO("gun palette: control {} is the game's Melee, and its hold {} (fThrowDelay:Controls {}): the stick menu {} ([GunPalette] bStickMenuLeavesThrow)", i,
                                leftToThrow ? "throws the equipped grenade" : "throws nothing", delay ? std::format("{:.2f}", delay->GetFloat()) : std::string("not found"),
                                leftToThrow ? "leaves it to the game" : "takes it");
                        }
                    }
                    gunpalette::SetGripLeftToThrow(leftToThrow);
                    const bool applies = actions::InPlay() && gunpalette::StickMenuReady() && !menu::QuickOpen() && !panel::Up() && !leftToThrow;
                    const bool was = s_gunMenu.down, gated = s_gunMenu.gated && !s_gunMenu.fired;
                    // kept for the whole press: the hammer's claim drops with the grip, and its tap must never reach the game
                    static bool s_pressThumbs = false;
                    if ((held || thumbClaim) && !was) s_pressThumbs = false;
                    if (thumbClaim) s_pressThumbs = true;
                    const auto st = input::StepHoldOrTap(s_gunMenu, held || thumbClaim, applies, pollDt, s.gunPaletteStickHoldSeconds, 0.1f);
                    if (held && !was && s_gunMenu.gated && s.logInputEvents)
                        REX::INFO("input: control {} pressed on a gun with actions: held back till it's let go or held {:.2f} s ([GunPalette] bStickMenu)", i, s.gunPaletteStickHoldSeconds);
                    if (!held && !thumbClaim && was && gated && !s_pressThumbs && s.logInputEvents) REX::INFO("input: control {} let go before the hold: a tap of it to the game ([GunPalette] bStickMenu)", i);
                    held = st.toGame && !s_pressThumbs;
                    gunMenuOpen = s_gunMenu.down && s_gunMenu.fired;
                } else if (c.bit == kGrip && hand == gunpalette::StickMenuHand()) {
                    s_gunMenu = { held, false, false, 0, 0 };   // a menu has it: a grip still held after goes to the game, and nothing stale opens it
                }
                if (gripWorks && c.bit == kGrip && hand == pointing) held = false;
                if (offBKept && c.bit == kB && hand == off) held = false;
                if (s.workshopHoldToEnter && c.bit == kB && hand == off) {
                    static input::HoldOrTap s_enter;
                    const bool play = actions::InPlay() || (s.workshopHoldToEnterOverLoot && actions::TopContext() == kLootContext);
                    const bool applies = !menu && play && !workshop::InMode() && g_workshopNear;
                    const bool was = s_enter.down;
                    const auto st = input::StepHoldOrTap(s_enter, held, applies, pollDt, s.workshopEnterHoldSeconds, 0.1f);
                    if (held && !was && s_enter.gated && s.logInputEvents) REX::INFO("input: the off hand's upper button pressed with a workshop near: held back till it's let go or held {:.1f} s ([Workshop] bHoldToEnter)", s.workshopEnterHoldSeconds);
                    if (!held && was && s_enter.tapLeft > 0 && s.logInputEvents) REX::INFO("input: the off hand's upper button let go before the hold: a tap of {} to the game ([Workshop] bHoldToEnter)", s.map[i]);
                    held = st.toGame;
                    if (st.fire) EnterWorkshopByHold();
                }
                if (two && (c.bit == kGrip || c.bit == kTrigger)) held = false;
                if (two && c.bit == kA && hand == pointing) held = false;
                if (offActivates && c.bit == kA && hand == off) held = false;
                if (s_offOwnPrompt && c.bit == kA && hand == off) held = false;
                if (!menu && s_onIdle && i == routeNow.activateSlot) held = false;
                if (!menu && s.vatsNearHead > 0 && _stricmp(s.map[i].c_str(), "VATS") == 0 && !actions::PromptPad(i)) {
                    // not while the control answers the game's prompt (sPromptControl): it's the prompt's then, wherever the hand is
                    static input::NearGate s_near[12];
                    const auto& hp = a_f.hand[hand].pose;
                    const float d = hp.valid && a_f.head.valid ? std::sqrt((hp.pos[0] - a_f.head.pos[0]) * (hp.pos[0] - a_f.head.pos[0]) +
                        (hp.pos[1] - a_f.head.pos[1]) * (hp.pos[1] - a_f.head.pos[1]) + (hp.pos[2] - a_f.head.pos[2]) * (hp.pos[2] - a_f.head.pos[2])) : -1.0f;
                    const bool wasDown = s_near[i].down;
                    held = input::StepNearGate(s_near[i], held, d, s.vatsNearHead);
                    if (s_near[i].down && !wasDown)
                        REX::INFO("input: control {} ({}) pressed {:.2f} m from the head: {} ([Input] fVatsNearHeadMetres {:.2f})", i, s.map[i], d,
                            held ? "VATS" : "nothing, too far", s.vatsNearHead);
                }
                if (s.powerArmorOnHandTap > 0 && s.powerArmorExitOffHand && hand != off && (_stricmp(s.map[i].c_str(), "Activate") == 0 || input::PadBitOf(s.map[i]) == kBtnA)) {
                    static input::TapCap s_tap[12];
                    const bool was = s_tap[i].down, inArmor = actions::InPlay() && RE::PowerArmor::PlayerInPowerArmor();
                    const bool raw = held;
                    held = input::StepTapCap(s_tap[i], raw, inArmor, pollDt, s.powerArmorOnHandTap);
                    static bool s_cutSaid[12]{};
                    if (raw && !was) {
                        s_cutSaid[i] = false;
                        if (s_tap[i].capped) REX::INFO("input: control {} ({}) pressed in power armor: a tap of at most {:.2f} s ([Input] fPowerArmorOnHandTapSeconds)", i, s.map[i], s.powerArmorOnHandTap);
                    }
                    if (raw && !held && s_tap[i].capped && !s_cutSaid[i]) {
                        s_cutSaid[i] = true;
                        REX::INFO("input: control {} ({}) held past {:.2f} s in power armor: let go to the game", i, s.map[i], s.powerArmorOnHandTap);
                    }
                }
                if (i == activateSlot && offActivates) held = true;
                if (held && !menu && !s.powerArmorExitOffHand && (_stricmp(s.map[i].c_str(), "Activate") == 0 || input::PadBitOf(s.map[i]) == kBtnA)) activateToGame = true;
                // with bFire the off hand's X went to the game as Reload, so the game's critical button never came
                if (c.bit == kA && vats::CritPress(hand, held)) held = false;
                if (static bool s_heldBackSaid[12]{}; menu && s.logInputEvents) {
                    const bool raw = c.bit == kStickClick ? sticks.pass[hand] : (a_f.hand[hand].buttons & c.bit) != 0;
                    if (raw && !held && !s_heldBackSaid[i]) {
                        std::string by;
                        const auto add = [&](bool a_b, const char* a_what) { if (a_b) by += std::string(by.empty() ? "" : ", ") + a_what; };
                        add(hand == off && c.bit == kGrip && hands::LeftGripOnGun(), "the barrel's hold");
                        add(c.bit == kGrip && grab::OwnsGrip(hand), "the grab's grip");
                        add(c.bit == kTrigger && grab::OwnsTrigger(hand), "the grab's trigger");
                        add(c.bit == kGrip && throwing::OwnsGrip(hand), "throwing's grip");
                        add(c.bit == kGrip && holotape::OwnsGrip(hand), "a holotape's grip");
                        add(c.bit == kTrigger && throwing::OwnsTrigger(hand), "throwing's trigger");
                        add(holsters::OwnsButton(hand, c.bit), "the holsters");
                        add(hand == off && ((c.bit == kGrip && reload::OwnsOffHand()) || (c.bit == kTrigger && reload::OwnsOffTrigger())), "the reload");
                        add(hand == s.gunHand && c.bit == kGrip && hands::GunGripTaken(), "the carry");
                        add(hand == s.gunHand && c.bit == kGrip && s_thumbGrip, "the hammer");
                        add(gripWorks && c.bit == kGrip && hand == pointing, "bGripMoveStick");
                        add(two && (c.bit == kGrip || c.bit == kTrigger || (c.bit == kA && hand == pointing)), "bTwoModes");
                        add(offBKept && c.bit == kB && hand == off, "bOffHandBack");
                        add(offActivates && c.bit == kA && hand == off, "bPowerArmorExitOffHand");
                        REX::INFO("input: control {}'s menu press held back by {}", i, by.empty() ? std::string("something unnamed") : by);
                    }
                    s_heldBackSaid[i] = raw && !held;
                }
                const bool accepts = c.bit == kTrigger && hand == acceptHand;
                const bool padY = pipY && hand == 0 && c.bit == kB;
                const auto bit = use.pad;
                if (menu && use.via == route::Via::Click) held = false;   // the laser's trigger clicks where it points
                if (s_nudgePress[i]) held = false;
                // a menu's own grip isn't the swing's trigger: with the Ripper drawn this cut the looks menu's RT
                if (!menu && !menuGrip && bit == 0x20000 && swungNoTrigger) held = false;
                if (!menu && !menuGrip && noBash && !accepts && actions::IsMelee(i)) held = false;
                if (accepts) {
                    // a pull begun while the grip works the stick taps A, so it never starts the game's move mode
                    if (held && !s_triggerWas) {
                        s_triggerTaps = gripWorks;
                        if (s_triggerTaps) {
                            s_tapUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(120);
                            REX::INFO("input: workshop mode: the trigger taps A, the grip held");
                        }
                    }
                    s_triggerWas = held;
                    if (s_triggerTaps) held = false;
                    static bool s_said = false;
                    if (held != s_said) { REX::INFO("input: workshop mode: the trigger {} A", held ? "presses" : "lets go of"); s_said = held; }
                }
                // menu contexts are sought down the whole stack: the pause menu's is 0 3 21 1 2, topped by ThumbNav's
                {
                    const bool raw = s_wasDown[i];
                    const int menuCtx = menuContextUp;
                    if (raw && !s_heldWas[i]) { s_beganIn[i] = menuCtx; s_letGo[i] = false; }
                    if (!raw) s_letGo[i] = false;
                    s_heldWas[i] = raw;
                    if (s.heldIntoMenuLetGo && raw && !menu && !s_letGo[i] && s_beganIn[i] < 0 && menuCtx >= 0) {
                        s_letGo[i] = true;
                        REX::INFO("input: control {} ({}) was pressed in play and is still held as a menu's context ({}) comes up: let go there till it's released ([Input] bHeldIntoMenuLetGo)", i, s.map[i], menuCtx);
                    }
                    if (s_letGo[i]) held = false;
                }
                const bool take = !menu && !accepts && !padY && s.sendActions && actions::Takes(i);
                actions::Hold(i, take && held && !blocked);
                // before any gate on its job, and after Hold, so a press Hold has is one Pressed has
                actions::Pressed(i, s_wasDown[i] && !blocked);
                if (held && !take) press(bit, menu);
                if (held && use.why == route::Why::LooksNext) looksNextHeld = true;
                if (held && use.why == route::Why::GripTriggers && c.bit == kGrip) { gripLT |= bit == 0x10000; gripRT |= bit == 0x20000; }
            }
            {
                // decided as it goes down: the armor's flag clears as the way out begins, with the press still held
                static bool s_wasHeld = false, s_inArmor = false;
                if (activateToGame && !s_wasHeld) s_inArmor = actions::InPlay() && RE::PowerArmor::PlayerInPowerArmor();
                s_wasHeld = activateToGame;
                armorspeed::NoteActivateHeld(activateToGame && s_inArmor);
            }
            if (offActivates && activateSlot < 0) press(kBtnA);
            // the pad's LB has the left stick raise and lower what's held (re/text.asm 0x140b2deee, WorkshopMenu: +0x41B while LShoulder held)
            bool raising = false;
            if (s.workshopOffGripRaises && workshop::Adjusting()) {
                const bool grip = (a_f.hand[1 - pointing].buttons & kGrip) != 0;
                static bool s_said = false;
                if (grip != s_said) { REX::INFO("input: workshop move mode: the other grip {} LB", grip ? "presses" : "lets go of"); s_said = grip; }
                if (grip) press(kLB);
                raising = grip;
            }
            if (!s_menuPress[0] && PadFor(s.map[0], 0) == 0x20000 && !(s.sendActions && actions::Takes(0)) && s.controlHand[0] != acceptHand && !two)
                pad.bRightTrigger = swungNoTrigger || grab::OwnsTrigger(s.controlHand[0]) || throwing::OwnsTrigger(s.controlHand[0]) || holsters::OwnsButton(s.controlHand[0], kTrigger) || (s.controlHand[0] == 1 - s.gunHand && reload::OwnsOffTrigger()) ? 0 : static_cast<std::uint8_t>(std::clamp(a_f.hand[s.controlHand[0]].trigger, 0.0f, 1.0f) * 255.0f);
            if (!s_menuPress[1] && PadFor(s.map[1], 1) == 0x10000 && !(s.sendActions && actions::Takes(1)) && s.controlHand[1] != acceptHand && !two)
                pad.bLeftTrigger = grab::OwnsTrigger(s.controlHand[1]) || throwing::OwnsTrigger(s.controlHand[1]) || holsters::OwnsButton(s.controlHand[1], kTrigger) || (s.controlHand[1] == 1 - s.gunHand && reload::OwnsOffTrigger()) ? 0 : static_cast<std::uint8_t>(std::clamp(a_f.hand[s.controlHand[1]].trigger, 0.0f, 1.0f) * 255.0f);
            if (const int laser = panel::ClickHand() >= 0 ? panel::ClickHand() : terminal::ClickHand(); laser >= 0) {
                if (laser == s.controlHand[0] && PadFor(s.map[0], 0) == 0x20000) pad.bRightTrigger = 0;
                if (laser == s.controlHand[1] && PadFor(s.map[1], 1) == 0x10000) pad.bLeftTrigger = 0;
            }
            // the lock hand's trigger is Lockpick.cpp's, read from the hand, not the pad's
            if (lockpick::Active() && !lockpick::BoxUp()) {
                const int lock = lockpick::LockHand();
                if (lock == s.controlHand[0] && PadFor(s.map[0], 0) == 0x20000) pad.bRightTrigger = 0;
                if (lock == s.controlHand[1] && PadFor(s.map[1], 1) == 0x10000) pad.bLeftTrigger = 0;
            }
            if (looksNextHeld) pad.bRightTrigger = 255;   // [Looks] bNextOnLeftGrip: the pass above set it from the right trigger
            {
                // logged always: a play test's log had none of these lines while harness taps all stepped the preset
                static bool s_looksWas = false;
                if (looksNextHeld != s_looksWas) {
                    s_looksWas = looksNextHeld;
                    REX::INFO("input: the left grip {} the pad's RT, the Looks menu's next preset ([Looks] bNextOnLeftGrip)", looksNextHeld ? "presses" : "lets go of");
                }
            }
            if (s_letGo[0] && PadFor(s.map[0], 0) == 0x20000) pad.bRightTrigger = 0;
            if (s_letGo[1] && PadFor(s.map[1], 1) == 0x10000) pad.bLeftTrigger = 0;
            // after the passes above: they wrote the right trigger's pull over the grip's RT, then the laser's click cleared it
            if (routeNow.gripTriggers) {
                static bool s_ltWas = false, s_rtWas = false;
                if (gripLT != s_ltWas || gripRT != s_rtWas) {
                    REX::INFO("input: the grips press the pad's LT {} and RT {} ([Input] sGripTriggerMenus)", gripLT, gripRT);
                    s_ltWas = gripLT;
                    s_rtWas = gripRT;
                }
                pad.bLeftTrigger = gripLT ? 255 : 0;
                pad.bRightTrigger = gripRT ? 255 : 0;
            }
            if (routeNow.triggerPad != 0) pad.bLeftTrigger = pad.bRightTrigger = 0;
            // a clicked hint presses its button: the book menu's TAKE is the pad's A, which its click alone never pressed
            if (const std::uint32_t hint = panel::HintTap(); hint && !blocked) press(hint, true);
            // [Workshop] bNudgeWheel's Place: 0.12 s of A, shorter than the 0.25 s that would start the game's move mode
            {
                static auto s_placeUntil = std::chrono::steady_clock::time_point{};
                const auto now = std::chrono::steady_clock::now();
                if (!blocked && workshop::TakePlace()) s_placeUntil = now + std::chrono::milliseconds(120);
                if (!blocked && (now < s_placeUntil || now < s_tapUntil)) press(kBtnA);
            }
            // bTwoModes' trigger taps A for 0.12 s, so a slow pull never starts the game's move mode
            {
                static bool s_pulled[2]{};
                static auto s_aUntil = std::chrono::steady_clock::time_point{}, s_bitUntil = std::chrono::steady_clock::time_point{};
                static std::uint32_t s_bit = 0;
                static workshop::TapOrHold s_a;
                const auto now = std::chrono::steady_clock::now();
                const int want = route.trigger == workshop::TriggerHand::Off ? twoOff : route.trigger == workshop::TriggerHand::Pointing ? pointing : -1;
                for (int h = 0; h < 2; ++h) {
                    const bool pulled = two && (a_f.hand[h].buttons & kTrigger) != 0;
                    if (pulled && !s_pulled[h]) {
                        if (h == want && h != routeNow.wireHand) s_aUntil = now + std::chrono::milliseconds(120);
                        REX::INFO("input: workshop {}: the {} trigger {}", workshop::TwoModeName(twoMode), h == pointing ? "pointing hand's" : "off hand's",
                            h == routeNow.wireHand ? "presses the pad's Y, the game's Attach Wire ([Workshop] bOffTriggerWires)" : h == want ? "taps A"
                            : twoMode == workshop::TwoMode::General && h == pointing ? "does nothing, nothing pointed at" : "does nothing in this mode");
                    }
                    s_pulled[h] = pulled;
                }
                const auto tapAction = static_cast<workshop::PointedAction>(s.workshopGeneralTapA), holdAction = static_cast<workshop::PointedAction>(s.workshopGeneralHoldA);
                const float hold = holdAction == workshop::PointedAction::None ? 0.0f : s.workshopGeneralHoldSeconds;
                const bool aDown = two && twoMode == workshop::TwoMode::General && (a_f.hand[pointing].buttons & kA) != 0;
                if (const int got = s_a.Step(aDown, std::chrono::duration<double>(now.time_since_epoch()).count(), hold); got != 0) {
                    const auto action = got == 1 ? tapAction : holdAction;
                    const bool pointed = workshop::Pointing();
                    REX::INFO("input: workshop General: the pointing hand's A {}: {}", got == 1 ? "tapped" : "held", !pointed ? std::string("nothing pointed at, so nothing")
                        : action == workshop::PointedAction::None ? std::string("none, so nothing") : std::format("{}, the pad's {}", workshop::PointedActionName(action), action == workshop::PointedAction::Scrap ? "X" : "B"));
                    if (pointed && action != workshop::PointedAction::None) {
                        s_bit = action == workshop::PointedAction::Scrap ? kBtnX : kBtnB;
                        s_bitUntil = now + std::chrono::milliseconds(120);
                    }
                }
                if (!blocked && now < s_aUntil) press(kBtnA);
                if (!blocked && now < s_bitUntil) press(s_bit);
                if (!blocked && routeNow.wireHand >= 0 && (a_f.hand[routeNow.wireHand].buttons & kTrigger) != 0) press(kBtnY);
            }
            {
                static bool s_down = false, s_left = false;
                static auto s_since = std::chrono::steady_clock::time_point{}, s_backUntil = std::chrono::steady_clock::time_point{};
                const auto now = std::chrono::steady_clock::now();
                // a press begun outside workshop mode, the hold that entered it, counts for nothing till let go
                static bool s_rawWas = false, s_fromOutside = false;
                const bool raw = (a_f.hand[off].buttons & kB) != 0;
                if (raw && !s_rawWas) s_fromOutside = s.workshopHoldToEnter && !offBack;
                if (!raw) s_fromOutside = false;
                s_rawWas = raw;
                const bool down = offBack && raw && !s_fromOutside;
                if (down && !s_down) { s_since = now; s_left = false; }
                if (down && !s_left && now - s_since >= std::chrono::duration<float>(s.workshopLeaveHoldSeconds)) {
                    s_left = true;
                    REX::INFO("input: workshop mode: the off hand's upper button held {:.1f} s: leaving workshop mode ([Workshop] {})", s.workshopLeaveHoldSeconds, two ? "bTwoModes" : "bOffHandBack");
                    if (auto* task = F4SE::GetTaskInterface()) task->AddTask([] { RE::Workshop::RequestExitWorkshop(false); });
                }
                if (!down && s_down && !s_left && two) {
                    const auto was = workshop::CurrentTwoMode();
                    const auto tap = workshop::TapTwoMode();
                    REX::INFO("input: workshop mode: the off hand's upper button tapped: {} to {}{}", workshop::TwoModeName(was), tap.menuWanted ? "Spawn" : "General",
                        tap.pressB ? ", the pad's B putting back what's held" : "");
                    if (tap.pressB) s_backUntil = now + std::chrono::milliseconds(120);
                } else if (!down && s_down && !s_left) {
                    const bool holding = workshop::Holding();
                    REX::INFO("input: workshop mode: the off hand's upper button tapped: {}", holding ? "the pad's B, to put back what's held" : "nothing held, so nothing");
                    if (holding) s_backUntil = now + std::chrono::milliseconds(120);
                }
                s_down = down;
                if (!blocked && now < s_backUntil) press(kBtnB);
            }
            if (blocked) {
                workshop::SetStick(0, 0);
                workshop::SetMoveStick(0, 0, false);
                actions::Hold(actions::kFlickUp, false);
                actions::Hold(actions::kFlickDown, false);
                actions::JumpToPlayer(false);
                return XINPUT_GAMEPAD{};
            }
            // logged as each starts, since the two-stick hold mustn't let one through
            static bool s_alone[2]{};
            for (int k = 0; k < 2; ++k) {
                const int i = k == 0 ? 8 : 9;   // sRightStickClick, sLeftStickClick
                const int h = s.controlHand[i];
                const bool alone = sticks.pass[h] && input::ReachesGame(i, h, quickHand) && !(s_bipodPress && h == s.gunHand) && (PadFor(s.map[i], i) != 0 || actions::Takes(i));
                if (alone && !s_alone[k]) REX::INFO("input: the {} stick click reaches the game as {}", h == 1 ? "right" : "left", s.map[i]);
                s_alone[k] = alone;
            }
            const bool laserSticks = panel::StickHand() >= 0;
            static bool s_laserSticksSaid = false;
            if (laserSticks != s_laserSticksSaid) {
                REX::INFO("input: {}", laserSticks ? "the laser's hand has the stick that steps the menu (bHandStickSteps)" : "the sticks are back to sLeftStick and sRightStick");
                s_laserSticksSaid = laserSticks;
            }
            static bool s_twoOurs[2]{};
            bool twoHas[2]{};
            // out of play till centred, so a push held as the grip's let go neither turns nor flicks
            static bool s_gunMenuStick = false;
            const int gunMenuHand = gunpalette::StickMenuHand();
            {
                const float x = a_f.hand[gunMenuHand].stickX, y = a_f.hand[gunMenuHand].stickY;
                s_gunMenuStick = gunMenuOpen || (s_gunMenuStick && std::sqrt(x * x + y * y) >= s.flickThreshold * 0.5f);
                const bool downThumbs = s_thumbGrip && gunMenuHand == s.gunHand && y < 0 && std::fabs(y) >= std::fabs(x);
                gunpalette::StickMenu(gunMenuOpen, x, downThumbs ? 0.0f : y);
            }
            static input::ThumbStick s_thumbStick;
            {
                const auto& st = a_f.hand[s.gunHand];
                if (input::StepThumbStick(s_thumbStick, s_thumbGrip && thumbMoves, st.stickX, st.stickY, s.flickThreshold) && !gunMenuOpen) {
                    reload::ThumbHammerAsked();
                    REX::INFO("input: the gun hand's moving stick flicked back with its grip held thumbs the hammer ([Reload] bHammerFlickMoveStick)");
                }
            }
            for (int h = 0; h < 2; ++h) {
                const bool want = two && (h == twoOff ? route.browse : route.work);
                const bool kept = workshop::StickHandOver(s_twoOurs[h], want, a_f.hand[h].stickX, a_f.hand[h].stickY, s.flickThreshold * 0.5f);
                twoHas[h] = two && s_twoOurs[h] && !kept;
                g_stickTaken[h] = (two && (s_twoOurs[h] || kept)) || (s_gunMenuStick && h == gunMenuHand) || (s_thumbStick.ours && h == s.gunHand);
            }
            const auto move = input::MenuStickWith(a_f, input::StickRole::Move);
            float moveX = AfterDeadzone(move.x), moveY = AfterDeadzone(move.y);
            // no walking till the stick's centred: a grip let go with the stick still over mustn't walk you off
            float gripTurn = 0, gripPush = 0;
            static bool s_moveKept = false;
            const bool moveKept = workshop::StepStickKept(s_moveKept, gripWorks, move.x, move.y, s.flickThreshold * 0.5f);
            if (gripWorks) {
                const auto split = workshop::SplitStick(moveX * (s.workshopStickRotatesReversed ? -1.0f : 1.0f), moveY, true);
                gripTurn = split.turn;
                gripPush = split.push;
            }
            if (moveKept) moveX = moveY = 0;
            // the game's move mode takes the stick as it is, and a menu's step isn't a way through the world
            if ((moveX != 0 || moveY != 0) && !workshop::Adjusting() && !laserSticks) TurnMoveStick(a_f, moveX, moveY);
            pad.sThumbLX = ToAxis(moveX); pad.sThumbLY = ToAxis(moveY);
            g_moveRaw = std::max(g_moveRaw.load(), std::hypot(move.x, move.y));
            g_movePad = std::max(g_movePad.load(), std::hypot(moveX, moveY));
            g_lastMoveX = moveX;
            g_lastMoveY = moveY;
            // the left stick goes to Workshop.cpp, not the game, whose own move mode step is 10 units a frame
            if (s.workshopMoveSpeed > 0 && workshop::Adjusting()) {
                workshop::SetMoveStick(moveX, moveY, raising);
                pad.sThumbLX = pad.sThumbLY = 0;
            } else {
                workshop::SetMoveStick(0, 0, false);
            }
            const auto turn = input::MenuStickWith(a_f, input::StickRole::Turn);
            auto* const ui = RE::UI::GetSingleton();
            const bool paused = !ui || ui->GameIsPaused();
            static input::Flick s_flick;
            if (paused) s_flick = {};
            else input::StepFlick(s_flick, turn.x, turn.y, s.flickThreshold);
            static bool s_downWas = false, s_flickThumbs = false;
            if (s_flick.down && !s_downWas && s_thumbGrip) {
                s_flickThumbs = true;
                reload::ThumbHammerAsked();
            }
            if (!s_flick.down) s_flickThumbs = false;
            s_downWas = s_flick.down;
            // the stick menu has nothing down (up is laser and torch, sideways zoom), so down can thumb the hammer
            {
                static bool s_menuDownWas = false;
                const auto& st = a_f.hand[gunMenuHand];
                const bool menuDown = gunMenuOpen && s_thumbGrip && gunMenuHand == s.gunHand && st.stickY <= -s.flickThreshold && std::fabs(st.stickY) >= std::fabs(st.stickX);
                if (menuDown && !s_menuDownWas) {
                    reload::ThumbHammerAsked();
                    REX::INFO("input: the gun stick menu's stick pushed down: the hammer's thumb ([GunPalette] bStickMenu, [Reload] bHammerFlick)");
                }
                s_menuDownWas = menuDown;
            }
            input::Flick flick = s_flick;
            if (s_flickThumbs) flick.down = false;
            static bool s_workKept = false;
            const bool working = workshop::StickRotates() && (s.workshopStickBrowses || s.workshopStickPushPull);
            const bool kept = !paused && workshop::StepStickKept(s_workKept, working, turn.x, turn.y, s.flickThreshold * 0.5f);
            if (kept) flick = {};
            // the d-pad is held while the stick is, so the game's own repeat steps a long row
            if (workshop::StickBrowses() && !paused) {
                bool grip = false;
                for (int h = 0; h < 2; ++h)
                    if (s.stickRoleAt[h] == static_cast<int>(input::StickRole::Turn) && (a_f.hand[h].buttons & kGrip)) grip = true;
                workshop::SetBrowseGripHeld(grip);
                static input::Flick s_side;   // the flick's logic across: up is right, down is left
                input::StepFlick(s_side, turn.y, turn.x, s.flickThreshold);
                if (grip || kept) s_side = {};
                const bool up = flick.up, down = flick.down;
                static int s_said = 0;
                const int now = up ? 1 : down ? 2 : s_side.up ? 3 : s_side.down ? 4 : 0;
                if (now != s_said) {
                    if (now) REX::INFO("input: workshop mode: the stick presses the d-pad {}", now == 1 ? "up" : now == 2 ? "down" : now == 3 ? "right" : "left");
                    s_said = now;
                }
                if (up) press(kDpadUp);
                if (down) press(kDpadDown);
                if (s_side.up) press(kDpadRight);
                if (s_side.down) press(kDpadLeft);
                flick = {};
            } else {
                workshop::SetBrowseGripHeld(false);
            }
            // the off hand's d-pad in Spawn is held while the stick is, so the game's repeat steps a long row
            {
                static input::Flick s_up, s_side;
                if (twoHas[twoOff] && route.browse && !paused) {
                    input::StepFlick(s_up, a_f.hand[twoOff].stickX, a_f.hand[twoOff].stickY, s.flickThreshold);
                    input::StepFlick(s_side, a_f.hand[twoOff].stickY, a_f.hand[twoOff].stickX, s.flickThreshold);
                } else {
                    s_up = {};
                    s_side = {};
                }
                static int s_said = 0;
                const int now = s_up.up ? 1 : s_up.down ? 2 : s_side.up ? 3 : s_side.down ? 4 : 0;
                if (now != s_said) {
                    if (now) REX::INFO("input: workshop Spawn: the off hand's stick presses the d-pad {}", now == 1 ? "up" : now == 2 ? "down" : now == 3 ? "right" : "left");
                    s_said = now;
                }
                if (s_up.up) press(kDpadUp);
                if (s_up.down) press(kDpadDown);
                if (s_side.up) press(kDpadRight);
                if (s_side.down) press(kDpadLeft);
            }
            // bFlickSkipsLine skips only while a line is spoken: with the choices up the pad's A would pick the bottom one
            {
                bool linePlays = false;
                const bool talk = !paused && ConversationHeld(s, &linePlays);
                static bool s_lineDownWas = false, s_lineFlick = false, s_lineSkips = false;
                if (flick.down && !s_lineDownWas) {
                    s_lineFlick = talk;
                    s_lineSkips = talk && linePlays;
                    if (talk) REX::INFO("input: a flick down in a conversation: {} ([Input] bFlickSkipsLine)", s_lineSkips ? "the line skipped (the pad's A)" :
                        linePlays ? "nothing" : "nothing, no line being spoken");
                }
                if (!flick.down) s_lineFlick = s_lineSkips = false;
                s_lineDownWas = flick.down;
                if (s_lineFlick) {
                    bool plays = false;
                    if (s_lineSkips && subtitles::InConversation(plays)) press(kBtnA);
                    flick.down = false;
                }
            }
            // atomics: the UI thread looks for the loot list once a frame
            static std::atomic<bool> s_loot{ false }, s_lootAsked{ false };
            if (s.flickScrollsLoot && !paused && !s_lootAsked.exchange(true)) {
                if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([] { s_loot = handhud::ElementShowing("HUDMenu", "CenterGroup_mc.QuickContainerWidget_mc"); s_lootAsked = false; });
                else s_lootAsked = false;
            }
            const bool lootScrolls = s.flickScrollsLoot && !paused && s_loot;
            static bool s_saidLoot = false;
            if (lootScrolls != s_saidLoot) {
                REX::INFO("input: the loot list {}", lootScrolls ? "shows: a flick up or down steps it" : "has gone: flicks press their buttons again");
                s_saidLoot = lootScrolls;
            }
            if (lootScrolls) {
                if (flick.up) press(kDpadUp);
                if (flick.down) press(kDpadDown);
                flick = {};
            }
            static input::Flick s_said;
            static bool s_saidThumb = false;
            if (s_flickThumbs != s_saidThumb) {
                if (s_flickThumbs) REX::INFO("input: a flick down with the gun hand's grip held thumbs the hammer");
                s_saidThumb = s_flickThumbs;
            }
            if (flick.up != s_said.up || flick.down != s_said.down) {
                if (flick.up || flick.down) REX::INFO("input: a flick {} presses {}", flick.up ? "up" : "down", flick.up ? s.turnStickUp : s.turnStickDown);
                s_said = flick;
            }
            const bool sendUp = s.sendActions && actions::Takes(actions::kFlickUp), sendDown = s.sendActions && actions::Takes(actions::kFlickDown);
            actions::Hold(actions::kFlickUp, sendUp && flick.up);
            actions::Hold(actions::kFlickDown, sendDown && flick.down);
            // the jump goes to PlayerControls alone, not the pad, whose Y the workshop takes as Attach Wire
            const bool flickJumpsOnly = s.workshopOffTriggerWires && two && !sendUp && PadFor(s.turnStickUp, actions::kFlickUp) == kBtnY;
            actions::JumpToPlayer(flickJumpsOnly && flick.up);
            if (static bool s_saidJump = false; flickJumpsOnly && flick.up != s_saidJump) {
                s_saidJump = flick.up;
                if (flick.up) REX::INFO("input: workshop {}: the flick's Jump to the player alone, not the pad's Y ([Workshop] bOffTriggerWires)", workshop::TwoModeName(twoMode));
            }
            if (flick.up && !sendUp && !flickJumpsOnly) press(PadFor(s.turnStickUp, actions::kFlickUp));
            if (flick.down && !sendDown) press(PadFor(s.turnStickDown, actions::kFlickDown));
            pad.sThumbRY = paused ? Axis(turn.y) : 0;
            // with snap or smooth turning the stick's x is Camera.cpp's, which turns the player, not the pad's
            pad.sThumbRX = s.smoothTurn || s.snapTurnDegrees > 0 ? 0 : Axis(turn.x);
            // rotate is the triggers' in WorkshopMenu (re/text.asm 0x140b2c267 to 0x140b2c320), by their value each frame: right anticlockwise from above
            float workTurn = 0, workPush = 0;
            const bool twoWorks = twoHas[pointing] && route.work;
            if (workshop::StickRotates() || twoWorks) {
                const auto stick = twoWorks ? input::Axes{ a_f.hand[pointing].stickX, a_f.hand[pointing].stickY } : input::Axes{ turn.x, turn.y };
                const float x = AfterDeadzone(stick.x) * (s.workshopStickRotatesReversed ? -1.0f : 1.0f);
                const auto split = workshop::SplitStick(x, AfterDeadzone(stick.y), s.workshopStickPushPull || twoWorks);
                workPush = split.push;
                if (workshop::TurnsByStep()) {
                    workTurn = split.turn;
                } else {
                    const auto amount = static_cast<std::uint8_t>(std::clamp(std::abs(split.turn), 0.0f, 1.0f) * 255.0f);
                    if (split.turn > 0) pad.bRightTrigger = std::max(pad.bRightTrigger, amount);
                    else if (split.turn < 0) pad.bLeftTrigger = std::max(pad.bLeftTrigger, amount);
                }
                pad.sThumbRX = 0;
            }
            if (gripTurn != 0 || gripPush != 0) {
                workPush = gripPush;
                workTurn = 0;
                if (workshop::TurnsByStep()) {
                    workTurn = gripTurn;
                } else if (gripTurn != 0) {
                    const auto amount = static_cast<std::uint8_t>(std::clamp(std::abs(gripTurn), 0.0f, 1.0f) * 255.0f);
                    if (gripTurn > 0) pad.bRightTrigger = std::max(pad.bRightTrigger, amount);
                    else pad.bLeftTrigger = std::max(pad.bLeftTrigger, amount);
                }
            }
            workshop::SetStick(workTurn, workPush);
            return pad;
        }

        std::uint32_t __stdcall HookedGetState(std::uint32_t a_user, XINPUT_STATE* a_state)
        {
            ++g_polls;
            const auto& s = GetSettings();
            if (!s.inputEnabled || !GetHeadset() || a_user != 0 || !a_state) return g_getStateOld ? g_getStateOld(a_user, a_state) : ERROR_DEVICE_NOT_CONNECTED_;
            Frame f = GetLatestFrame();
            LatchMenuPresses(f);
            // held buttons stay up till let go, so the press that closed a menu can't reopen it
            static bool s_wasMouse = false;
            static std::uint32_t s_held[2]{};
            const bool mouse = panel::MouseMode();
            for (int h = 0; h < 2; ++h) {
                if (s_wasMouse && !mouse) s_held[h] = f.hand[h].buttons;
                s_held[h] &= f.hand[h].buttons;
                f.hand[h].buttons &= ~s_held[h];
                if (s_held[h] & kTrigger) f.hand[h].trigger = 0;
            }
            s_wasMouse = mouse;
            // buttons held as bTwoModes starts or stops stay up till let go: the A held to store mustn't answer Yes
            {
                static bool s_twoWas = false;
                static std::uint32_t s_twoBack[2]{};
                const bool two = workshop::TwoModes() && !panel::Up();
                const int pointing = s.workshopPointerHand >= 0 ? s.workshopPointerHand : s.controlHand[0];
                for (int h = 0; h < 2; ++h) {
                    if (two != s_twoWas) s_twoBack[h] = f.hand[h].buttons & (kGrip | kTrigger | (h == pointing ? kA : 0u));
                    s_twoBack[h] &= f.hand[h].buttons;
                    f.hand[h].buttons &= ~s_twoBack[h];
                    if (s_twoBack[h] & kTrigger) f.hand[h].trigger = 0;
                }
                if (two != s_twoWas && (s_twoBack[0] | s_twoBack[1]) != 0)
                    REX::INFO("input: workshop mode's two modes {}: buttons held now kept up till let go (left {:#x}, right {:#x})", two ? "take over" : "step aside", s_twoBack[0], s_twoBack[1]);
                s_twoWas = two;
            }
            if (mouse) {   // the game's menus take the mouse only with no pad connected
                for (int i = 0; i < actions::kSlots; ++i) { actions::Hold(i, false); actions::Pressed(i, false); }
                return ERROR_DEVICE_NOT_CONNECTED_;
            }
            XINPUT_GAMEPAD pad = PadFromFrame(f);
            if (DryPresses()) {
                static XINPUT_GAMEPAD s_dry{};
                if (pad.wButtons != s_dry.wButtons || pad.bLeftTrigger != s_dry.bLeftTrigger || pad.bRightTrigger != s_dry.bRightTrigger)
                    REX::INFO("input: dry: the pad would have buttons {:#06x} triggers {}/{}", pad.wButtons, pad.bLeftTrigger, pad.bRightTrigger);
                s_dry = pad;
                pad = XINPUT_GAMEPAD{};
            }
            XINPUT_STATE real{};
            if (g_getStateOld && g_getStateOld(0, &real) == ERROR_SUCCESS_) {
                pad.wButtons |= real.Gamepad.wButtons;
                pad.bLeftTrigger = std::max(pad.bLeftTrigger, real.Gamepad.bLeftTrigger);
                pad.bRightTrigger = std::max(pad.bRightTrigger, real.Gamepad.bRightTrigger);
                if (pad.sThumbLX == 0 && pad.sThumbLY == 0) { pad.sThumbLX = real.Gamepad.sThumbLX; pad.sThumbLY = real.Gamepad.sThumbLY; }
                if (pad.sThumbRX == 0 && pad.sThumbRY == 0) { pad.sThumbRX = real.Gamepad.sThumbRX; pad.sThumbRY = real.Gamepad.sThumbRY; }
            }
            if (GetSettings().jetpackOnHold) {
                static actions::Repress s_repress;
                static std::uint64_t    s_serial = ~0ull;
                static bool             s_up = false;
                const std::uint32_t     jump = actions::JumpPadBit();
                if (f.serial != s_serial) {
                    s_serial = f.serial;
                    const bool held = jump != 0 && actions::InPlay() && (pad.wButtons & jump) != 0;
                    const bool shown = actions::StepRepress(s_repress, held, actions::Airborne());
                    s_up = held && !shown;
                    if (s_up) REX::INFO("input: the pad's Jump held into the air: let go for a frame and pressed again, the jetpack's start");
                }
                if (s_up) pad.wButtons &= static_cast<std::uint16_t>(~jump);
            }
            if (GetSettings().logShots && (pad.bRightTrigger != g_lastPad.bRightTrigger || pad.bLeftTrigger != g_lastPad.bLeftTrigger)) REX::INFO("input: triggers now {}/{} (poll {})", pad.bLeftTrigger, pad.bRightTrigger, g_polls.load());
            if (GetSettings().logShots && pad.wButtons != g_lastPad.wButtons) REX::INFO("input: buttons now {:#06x}", pad.wButtons);
            if (std::memcmp(&pad, &g_lastPad, sizeof pad) != 0) { ++g_packet; g_lastPad = pad; }
            a_state->dwPacketNumber = g_packet;
            a_state->Gamepad = pad;
            if (const auto polls = g_polls.load(); polls == 1 || polls % 36000 == 0) REX::INFO("input: {} XInput polls; buttons {:#06x} L ({},{}) R ({},{}) triggers {}/{}", g_polls.load(), pad.wButtons, pad.sThumbLX, pad.sThumbLY, pad.sThumbRX, pad.sThumbRY, pad.bLeftTrigger, pad.bRightTrigger);
            return ERROR_SUCCESS_;
        }

        std::uint32_t __stdcall HookedSetState(std::uint32_t a_user, XINPUT_VIBRATION* a_vib)
        {
            return g_setStateOld ? g_setStateOld(a_user, a_vib) : ERROR_SUCCESS_;
        }

        std::uint32_t __stdcall HookedGetCaps(std::uint32_t a_user, std::uint32_t a_flags, XINPUT_CAPABILITIES* a_caps)
        {
            if (!GetSettings().inputEnabled || !GetHeadset() || a_user != 0 || !a_caps) return g_getCapsOld ? g_getCapsOld(a_user, a_flags, a_caps) : ERROR_DEVICE_NOT_CONNECTED_;
            if (panel::MouseMode()) return ERROR_DEVICE_NOT_CONNECTED_;
            *a_caps = XINPUT_CAPABILITIES{};
            a_caps->Type = 1;      // xinput.h's XINPUT_DEVTYPE_GAMEPAD
            a_caps->SubType = 1;   // xinput.h's XINPUT_DEVSUBTYPE_GAMEPAD
            a_caps->Gamepad = XINPUT_GAMEPAD{ 0xF3FF, 255, 255, -1, -1, -1, -1 };
            a_caps->Vibration = XINPUT_VIBRATION{ 65535, 65535 };
            return ERROR_SUCCESS_;
        }
    }

    namespace
    {
        // the game imports XINPUT1_3.dll by ordinal (2 GetState, 3 SetState, 4 GetCapabilities), which CommonLib's import helper can't see
        struct ImportDescriptor { std::uint32_t originalFirstThunk, timeDateStamp, forwarderChain, name, firstThunk; };

        std::uintptr_t PatchImportByOrdinal(std::uintptr_t a_base, const char* a_dll, std::uint16_t a_ordinal, void* a_new)
        {
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(a_base);
            const auto peOff = *reinterpret_cast<const std::uint32_t*>(bytes + 0x3C);
            const auto* opt = bytes + peOff + 24;
            const auto importRva = *reinterpret_cast<const std::uint32_t*>(opt + 120);   // offset 120: DataDirectory[1].VirtualAddress
            if (!importRva) return 0;
            for (auto* desc = reinterpret_cast<const ImportDescriptor*>(bytes + importRva); desc->name; ++desc) {
                const auto* name = reinterpret_cast<const char*>(bytes + desc->name);
                if (_stricmp(name, a_dll) != 0) continue;
                const auto* lookup = reinterpret_cast<const std::uint64_t*>(bytes + (desc->originalFirstThunk ? desc->originalFirstThunk : desc->firstThunk));
                auto* iat = reinterpret_cast<std::uintptr_t*>(a_base + desc->firstThunk);
                for (std::size_t k = 0; lookup[k]; ++k) {
                    if (!(lookup[k] >> 63) || (lookup[k] & 0xFFFF) != a_ordinal) continue;
                    std::uint32_t old = 0;
                    if (!REX::W32::VirtualProtect(&iat[k], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &old)) return 0;
                    const auto previous = iat[k];
                    iat[k] = reinterpret_cast<std::uintptr_t>(a_new);
                    REX::W32::VirtualProtect(&iat[k], sizeof(void*), old, &old);
                    return previous;
                }
            }
            return 0;
        }
    }

    bool input::HammerHasGunGrip() { return g_hammerGunGrip; }
    void input::NoteMenuPresses(const Frame& a_f) { LatchMenuPresses(a_f); }

    std::uint32_t input::PlayButtons(int a_hand, std::uint32_t a_buttons)
    {
        if (a_hand < 0 || a_hand > 1) return a_buttons;
        std::uint32_t menu = g_menuHeld[a_hand].load();
        if (const std::uint32_t fresh = a_buttons & ~g_buttonsSeen[a_hand].load()) menu |= fresh & MenuTakesNow(a_hand);
        return a_buttons & ~menu;
    }

    route::Uses input::MouseRoute()
    {
        // settings and atomics only: the render thread's Panel.cpp posts by it
        const auto& s = GetSettings();
        route::Now n;
        for (int i = 0; i < 12; ++i) n.hand[i] = s.controlHand[i];
        for (int j = 0; j < 6; ++j) n.keys[j] = ui::VirtualKey(s.laserKeys[j]);
        n.mouse = true;
        n.gunHand = s.gunHand;
        n.quickHand = input::QuickClickHand(s.quickEnabled, s.quickOpenHand);
        n.laserHand = s.laserHandAt;
        if (s.menuLayout)
            for (int p = 0; p < 12; ++p) n.menuKeys[p] = actions::MenuKey(input::PadBitOf(s.menuMap[p]));
        return route::RouteOf(n);
    }

    std::uint32_t input::TriggerPadMenuButton() { return TriggerPadNow(); }
    bool          input::TriggerPadSqueeze(int a_hand) { return a_hand >= 0 && a_hand < 2 && g_padSqueeze[a_hand].load(); }

    route::Uses input::Route(bool a_mouse)
    {
        if (a_mouse) return MouseRoute();
        return route::RouteOf(RouteNow(GetSettings()));
    }

    route::Uses input::WorkshopRoute() { return route::RouteOf(RouteNow(GetSettings(), true)); }

    input::Axes input::MenuStickWith(const Frame& a_f, StickRole a_role)
    {
        const int hand = input::MenuStickHand(a_role, panel::StickHand());
        if (hand < 0) return StickWith(a_f, a_role);
        return { std::clamp(a_f.hand[hand].stickX, -1.0f, 1.0f), std::clamp(a_f.hand[hand].stickY, -1.0f, 1.0f) };
    }

    input::MovePeak input::TakeMovePeak() { return { g_moveRaw.exchange(0), g_movePad.exchange(0) }; }
    input::Axes input::LastMove() { return { g_lastMoveX.load(), g_lastMoveY.load() }; }

    input::Axes input::StickWith(const Frame& a_f, StickRole a_role)
    {
        const auto& s = GetSettings();
        Axes out;
        for (int h = 0; h < 2; ++h) {
            if (s.stickRoleAt[h] != static_cast<int>(a_role) || g_stickTaken[h]) continue;
            out.x += a_f.hand[h].stickX;
            out.y += a_f.hand[h].stickY;
        }
        out.x = std::clamp(out.x, -1.0f, 1.0f);
        out.y = std::clamp(out.y, -1.0f, 1.0f);
        return out;
    }

    bool InstallInputHooks()
    {
        if (!GetSettings().inputEnabled) { REX::INFO("input: [Input] bEnabled=0, the controllers don't reach the game"); return false; }
        const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
        const auto a = PatchImportByOrdinal(base, "XINPUT1_3.dll", 2, reinterpret_cast<void*>(&HookedGetState));
        const auto b = PatchImportByOrdinal(base, "XINPUT1_3.dll", 3, reinterpret_cast<void*>(&HookedSetState));
        const auto c = PatchImportByOrdinal(base, "XINPUT1_3.dll", 4, reinterpret_cast<void*>(&HookedGetCaps));
        g_getStateOld = reinterpret_cast<GetStateFn>(a);
        g_setStateOld = reinterpret_cast<SetStateFn>(b);
        g_getCapsOld = reinterpret_cast<GetCapsFn>(c);
        REX::INFO("input: XInput imports (by ordinal) hooked: GetState {:#x} SetState {:#x} GetCapabilities {:#x}", a, b, c);
        return a != 0;
    }
    std::uint64_t InputPollCount() { return g_polls; }
}
