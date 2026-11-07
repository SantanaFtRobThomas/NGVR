#include "Input.h"
#include "Actions.h"
#include "Camera.h"
#include "Config.h"
#include "Headset.h"
#include "MathLogic.h"
#include "Panel.h"
#include "Grab.h"
#include "Reload.h"
#include "Hands.h"
#include "InputLogic.h"

namespace ngvr
{
    namespace
    {
        // XInput's structures, so <xinput.h> and its import library aren't needed.
        struct XINPUT_GAMEPAD { std::uint16_t wButtons; std::uint8_t bLeftTrigger, bRightTrigger; std::int16_t sThumbLX, sThumbLY, sThumbRX, sThumbRY; };
        struct XINPUT_STATE { std::uint32_t dwPacketNumber; XINPUT_GAMEPAD Gamepad; };
        struct XINPUT_VIBRATION { std::uint16_t wLeftMotorSpeed, wRightMotorSpeed; };
        struct XINPUT_CAPABILITIES { std::uint8_t Type, SubType; std::uint16_t Flags; XINPUT_GAMEPAD Gamepad; XINPUT_VIBRATION Vibration; };
        constexpr std::uint32_t ERROR_SUCCESS_ = 0, ERROR_DEVICE_NOT_CONNECTED_ = 1167;
        enum : std::uint16_t {
            kDpadUp = 0x0001, kDpadDown = 0x0002, kDpadLeft = 0x0004, kDpadRight = 0x0008, kStart = 0x0010, kBack = 0x0020,
            kLS = 0x0040, kRS = 0x0080, kLB = 0x0100, kRB = 0x0200, kBtnA = 0x1000, kBtnB = 0x2000, kBtnX = 0x4000, kBtnY = 0x8000,
            kLT = 0x10000 >> 16, kRT = 0x20000 >> 16  // the triggers are separate fields; these two tags are ours
        };
        using GetStateFn = std::uint32_t(__stdcall*)(std::uint32_t, XINPUT_STATE*);
        using SetStateFn = std::uint32_t(__stdcall*)(std::uint32_t, XINPUT_VIBRATION*);
        using GetCapsFn = std::uint32_t(__stdcall*)(std::uint32_t, std::uint32_t, XINPUT_CAPABILITIES*);
        GetStateFn g_getStateOld = nullptr;
        SetStateFn g_setStateOld = nullptr;
        GetCapsFn  g_getCapsOld = nullptr;
        std::uint32_t g_packet = 1;
        XINPUT_GAMEPAD g_lastPad{};
        std::atomic<std::uint64_t> g_polls{ 0 };

        // The twelve VR controls, in the order of Settings::map, as (hand, button bit) pairs.
        struct Control { int hand; std::uint32_t bit; };
        constexpr Control kControls[12]{
            { 1, kTrigger }, { 0, kTrigger }, { 1, kGrip }, { 0, kGrip }, { 1, kA }, { 1, kB }, { 0, kA }, { 0, kB },
            { 1, kStickClick }, { 0, kStickClick }, { 1, kMenu }, { 0, kMenu }
        };

        // A gamepad button name from the INI -> the XInput bit, or a trigger tag (lt/rt), or 0 for none.
        std::uint32_t PadBit(const std::string& a_name)
        {
            static const std::pair<const char*, std::uint32_t> names[]{
                { "a", kBtnA }, { "b", kBtnB }, { "x", kBtnX }, { "y", kBtnY }, { "lb", kLB }, { "rb", kRB }, { "start", kStart }, { "back", kBack },
                { "ls", kLS }, { "rs", kRS }, { "dpadup", kDpadUp }, { "dpaddown", kDpadDown }, { "dpadleft", kDpadLeft }, { "dpadright", kDpadRight },
                { "lt", 0x10000 }, { "rt", 0x20000 }
            };
            for (const auto& [n, bit] : names) if (a_name == n) return bit;
            return 0;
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

        // The left stick pushes relative to the head or a controller; the game takes it relative to the player.
        void TurnMoveStick(const Frame& a_f, float& a_x, float& a_y)
        {
            const auto& s = GetSettings();
            const Pose* ref = s.moveRelativeToAt == "left" ? &a_f.hand[0].pose : s.moveRelativeToAt == "right" ? &a_f.hand[1].pose : &a_f.head;
            if (!ref->valid) return;
            math::Mat3 rot;
            std::memcpy(rot.m, ref->rot, sizeof rot.m);
            math::RotateStick(a_x, a_y, math::WrapPi(math::TrackingYaw(rot) - PlayYaw()));
        }

        XINPUT_GAMEPAD PadFromFrame(const Frame& a_f)
        {
            XINPUT_GAMEPAD pad{};
            const auto& s = GetSettings();
            // Both stick clicks are NGVR's hold (recentre, the menu, adjust mode): neither presses what it's mapped to, and one alone waits
            // fStickClickWaitSeconds for the other (InputLogic.h).
            static input::Sticks s_sticks;
            static auto s_lastPoll = std::chrono::steady_clock::now();
            const auto poll = std::chrono::steady_clock::now();
            const float pollDt = std::min(std::chrono::duration<float>(poll - s_lastPoll).count(), 0.1f);
            s_lastPoll = poll;
            const auto sticks = input::StepSticks(s_sticks, (a_f.hand[0].buttons & kStickClick) != 0, (a_f.hand[1].buttons & kStickClick) != 0, pollDt, s.stickClickWaitSeconds);
            // Your arm swings a melee weapon, so the attack button mustn't start the game's swing as well.
            const bool swungNoTrigger = GetSettings().meleeEnabled && !GetSettings().meleeTrigger && hands::SwungOut();
            const auto press = [&](std::uint32_t a_bit) {
                if (a_bit == 0x10000) pad.bLeftTrigger = 255;
                else if (a_bit == 0x20000) { if (!swungNoTrigger) pad.bRightTrigger = 255; }
                else pad.wButtons |= static_cast<std::uint16_t>(a_bit);
            };
            const int off = 1 - s.gunHand;
            // Each control from the hand it's on now ([Hands] bLeftHanded and its own switch, Config.cpp's Placed).
            for (int i = 0; i < 12; ++i) {
                const auto& c = kControls[i];
                const int hand = s.controlHand[i];
                const bool held = c.bit == kStickClick ? sticks.pass[hand] : (a_f.hand[hand].buttons & c.bit) != 0;
                if (!held) continue;
                if (hand == off && c.bit == kGrip && hands::LeftGripOnGun()) continue;   // holding the gun's barrel
                if (c.bit == kGrip && grab::OwnsGrip(hand)) continue;
                if (hand == off && c.bit == kGrip && reload::OwnsOffHand()) continue;
                press(PadBit(s.map[i]));
            }
            // analogue triggers, if the mapping says trigger -> trigger
            if (PadBit(s.map[0]) == 0x20000) pad.bRightTrigger = swungNoTrigger ? 0 : static_cast<std::uint8_t>(std::clamp(a_f.hand[s.controlHand[0]].trigger, 0.0f, 1.0f) * 255.0f);
            if (PadBit(s.map[1]) == 0x10000) pad.bLeftTrigger = static_cast<std::uint8_t>(std::clamp(a_f.hand[s.controlHand[1]].trigger, 0.0f, 1.0f) * 255.0f);
            // On the panel, the laser's trigger is a click, not the pad's.
            if (const int laser = panel::ClickHand(); laser >= 0) {
                if (laser == s.controlHand[0] && PadBit(s.map[0]) == 0x20000) pad.bRightTrigger = 0;
                if (laser == s.controlHand[1] && PadBit(s.map[1]) == 0x10000) pad.bLeftTrigger = 0;
            }
            if (hands::Adjusting()) return XINPUT_GAMEPAD{};
            // A stick click reaching the game, logged as each starts: the two-stick hold mustn't let one through.
            static bool s_alone[2]{};
            for (int k = 0; k < 2; ++k) {
                const int i = k == 0 ? 8 : 9;   // sRightStickClick, sLeftStickClick
                const int h = s.controlHand[i];
                const bool alone = sticks.pass[h] && PadBit(s.map[i]) != 0;
                if (alone && !s_alone[k]) REX::INFO("input: the {} stick click reaches the game as {}", h == 1 ? "right" : "left", s.map[i]);
                s_alone[k] = alone;
            }
            // The sticks by what each is for ([Input] sLeftStick, sRightStick).
            const auto move = input::StickWith(a_f, input::StickRole::Move);
            float moveX = AfterDeadzone(move.x), moveY = AfterDeadzone(move.y);
            if (moveX != 0 || moveY != 0) TurnMoveStick(a_f, moveX, moveY);
            pad.sThumbLX = ToAxis(moveX); pad.sThumbLY = ToAxis(moveY);
            const auto turn = input::StickWith(a_f, input::StickRole::Turn);
            // In play a flick of the turning stick up or down is a button, held while it is; in a menu that pauses the game its y is the
            // pad's, to scroll.
            auto* const ui = RE::UI::GetSingleton();
            const bool paused = !ui || ui->GameIsPaused();
            static input::Flick s_flick;
            if (paused) s_flick = {};
            else input::StepFlick(s_flick, turn.x, turn.y, s.flickThreshold);
            static input::Flick s_said;
            if (s_flick.up != s_said.up || s_flick.down != s_said.down) {
                if (s_flick.up || s_flick.down) REX::INFO("input: a flick {} presses {}", s_flick.up ? "up" : "down", s_flick.up ? s.turnStickUp : s.turnStickDown);
                s_said = s_flick;
            }
            // [Input] bSendActions: in plain play the flick goes to the game as the action it puts on that pad button (Actions.cpp).
            const bool send = s.sendActions && actions::Sending();
            actions::Hold(actions::kFlickUp, PadBit(s.turnStickUp), send && s_flick.up);
            actions::Hold(actions::kFlickDown, PadBit(s.turnStickDown), send && s_flick.down);
            if (s_flick.up && !send) press(PadBit(s.turnStickUp));
            if (s_flick.down && !send) press(PadBit(s.turnStickDown));
            pad.sThumbRY = paused ? Axis(turn.y) : 0;
            // With snap or smooth turning the stick's x is the plugin's (Camera.cpp turns the player), not the pad's.
            pad.sThumbRX = s.smoothTurn || s.snapTurnDegrees > 0 ? 0 : Axis(turn.x);
            return pad;
        }

        std::uint32_t __stdcall HookedGetState(std::uint32_t a_user, XINPUT_STATE* a_state)
        {
            ++g_polls;
            const auto& s = GetSettings();
            if (!s.inputEnabled || !GetHeadset() || a_user != 0 || !a_state) return g_getStateOld ? g_getStateOld(a_user, a_state) : ERROR_DEVICE_NOT_CONNECTED_;
            Frame f = GetLatestFrame();
            // A button still held as the mouse mode ends stays up until it's let go: the press that closed a menu mustn't reopen it.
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
            if (mouse) return ERROR_DEVICE_NOT_CONNECTED_;   // the game's menus take the mouse only with no pad connected
            XINPUT_GAMEPAD pad = PadFromFrame(f);
            // A real pad on port 0 still works: its buttons and axes are merged in.
            XINPUT_STATE real{};
            if (g_getStateOld && g_getStateOld(0, &real) == ERROR_SUCCESS_) {
                pad.wButtons |= real.Gamepad.wButtons;
                pad.bLeftTrigger = std::max(pad.bLeftTrigger, real.Gamepad.bLeftTrigger);
                pad.bRightTrigger = std::max(pad.bRightTrigger, real.Gamepad.bRightTrigger);
                if (pad.sThumbLX == 0 && pad.sThumbLY == 0) { pad.sThumbLX = real.Gamepad.sThumbLX; pad.sThumbLY = real.Gamepad.sThumbLY; }
                if (pad.sThumbRX == 0 && pad.sThumbRY == 0) { pad.sThumbRX = real.Gamepad.sThumbRX; pad.sThumbRY = real.Gamepad.sThumbRY; }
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
            // Rumble: nothing yet (haptics come with the hands). A real pad still gets it.
            return g_setStateOld ? g_setStateOld(a_user, a_vib) : ERROR_SUCCESS_;
        }

        std::uint32_t __stdcall HookedGetCaps(std::uint32_t a_user, std::uint32_t a_flags, XINPUT_CAPABILITIES* a_caps)
        {
            if (!GetSettings().inputEnabled || !GetHeadset() || a_user != 0 || !a_caps) return g_getCapsOld ? g_getCapsOld(a_user, a_flags, a_caps) : ERROR_DEVICE_NOT_CONNECTED_;
            if (panel::MouseMode()) return ERROR_DEVICE_NOT_CONNECTED_;
            *a_caps = XINPUT_CAPABILITIES{};
            a_caps->Type = 1;      // XINPUT_DEVTYPE_GAMEPAD
            a_caps->SubType = 1;   // XINPUT_DEVSUBTYPE_GAMEPAD
            a_caps->Gamepad = XINPUT_GAMEPAD{ 0xF3FF, 255, 255, -1, -1, -1, -1 };
            a_caps->Vibration = XINPUT_VIBRATION{ 65535, 65535 };
            return ERROR_SUCCESS_;
        }
    }

    namespace
    {
        // The game imports XINPUT1_3.dll by ordinal (2 GetState, 3 SetState, 4 GetCapabilities), which CommonLib's
        // name-based import helper can't see, so the import table is walked here. Minimal PE structures.
        struct ImportDescriptor { std::uint32_t originalFirstThunk, timeDateStamp, forwarderChain, name, firstThunk; };

        std::uintptr_t PatchImportByOrdinal(std::uintptr_t a_base, const char* a_dll, std::uint16_t a_ordinal, void* a_new)
        {
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(a_base);
            const auto peOff = *reinterpret_cast<const std::uint32_t*>(bytes + 0x3C);
            const auto* opt = bytes + peOff + 24;
            const auto importRva = *reinterpret_cast<const std::uint32_t*>(opt + 120);   // DataDirectory[1].VirtualAddress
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

    input::Axes input::StickWith(const Frame& a_f, StickRole a_role)
    {
        const auto& s = GetSettings();
        Axes out;
        for (int h = 0; h < 2; ++h) {
            if (s.stickRoleAt[h] != static_cast<int>(a_role)) continue;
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
