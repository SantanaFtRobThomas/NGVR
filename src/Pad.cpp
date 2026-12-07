// Pad.cpp - [Input] sPadRegions: each frame's touchpads counted by region (PadLogic.h), before anything reads the frame.
#include "Pad.h"
#include "Config.h"
#include "InputLogic.h"
#include "PadLogic.h"
#include "PromptsLogic.h"

#include <algorithm>
#include <chrono>
#include <format>

namespace ngvr::pad
{
    namespace
    {
        std::uint32_t BitOf(Does a_d)
        {
            switch (a_d) {
            case Does::A: return kA;
            case Does::B: return kB;
            case Does::Menu: return kMenu;
            case Does::StickClick: return kStickClick;
            default: return 0;
            }
        }

        // The settings' maps, read again when they change (the frame's thread only).
        struct Maps
        {
            std::string turnText, moveText;
            bool        turnOnly = true, moveOnly = false, read = false;
            Map         turn, move;
        };
        const Maps& MapsOf(const Settings& a_s)
        {
            static Maps s_maps;
            if (s_maps.read && s_maps.turnText == a_s.turnPad && s_maps.moveText == a_s.movePad && s_maps.turnOnly == a_s.turnPadPressOnly && s_maps.moveOnly == a_s.movePadPressOnly)
                return s_maps;
            s_maps.read = true;
            s_maps.turnText = a_s.turnPad;
            s_maps.moveText = a_s.movePad;
            s_maps.turnOnly = a_s.turnPadPressOnly;
            s_maps.moveOnly = a_s.movePadPressOnly;
            int bad = 0;
            s_maps.turn = MapFrom(a_s.turnPad, a_s.turnPadPressOnly, &bad);
            s_maps.move = MapFrom(a_s.movePad, a_s.movePadPressOnly, &bad);
            const auto name = [](const Map& m) {
                std::string out;
                for (int i = 1; i < static_cast<int>(m.does.size()); ++i)
                    out += std::format("{}{} {}", i > 1 ? ", " : "", kRegionNames[i], kDoesNames[static_cast<int>(m.does[i])]);
                return out + (m.pressOnly ? ", the stick only while pressed" : "");
            };
            REX::INFO("pad: [Input] sTurnPad: {}; sMovePad: {}{}", name(s_maps.turn), name(s_maps.move), bad ? std::format(" ({} entries unread)", bad) : std::string());
            return s_maps;
        }
    }

    void HandMaps(Map (&a_out)[2])
    {
        const auto& s = GetSettings();
        for (int h = 0; h < 2; ++h)
            a_out[h] = s.stickRoleAt[h] == static_cast<int>(input::StickRole::Turn) ? MapFrom(s.turnPad, s.turnPadPressOnly) : MapFrom(s.movePad, s.movePadPressOnly);
    }

    bool On()
    {
        const auto& s = GetSettings();
        const auto set = s.padRegions;
        if (prompts::SameWord(prompts::Trim(set), "auto")) {
            const auto kind = prompts::KindOfSetting(s.promptsController);
            if (kind) return *kind == prompts::Kind::Vive;
            const auto* const headset = GetHeadset();
            return headset && prompts::KindOfRuntime(headset->ControllerType()) == prompts::Kind::Vive;
        }
        return prompts::SameWord(prompts::Trim(set), "1") || prompts::SameWord(prompts::Trim(set), "on") || prompts::SameWord(prompts::Trim(set), "true");
    }

    void Apply(Frame& a_frame)
    {
        static Hand s_hand[2];
        static input::Sticks s_gate;
        static bool s_wasOn = false;
        const bool on = On();
        if (on != s_wasOn) {
            REX::INFO("pad: [Input] sPadRegions '{}': the pads' clicks {}", GetSettings().padRegions, on ? "by region" : "as the stick clicks");
            s_wasOn = on;
            s_hand[0] = s_hand[1] = Hand{};
            s_gate = {};
        }
        static auto s_last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::min(std::chrono::duration<float>(now - s_last).count(), 0.1f);
        s_last = now;
        if (!on) return;
        const auto& s = GetSettings();
        const Maps& maps = MapsOf(s);
        const bool click[2]{ (a_frame.hand[0].buttons & kStickClick) != 0, (a_frame.hand[1].buttons & kStickClick) != 0 };
        // A push waits for the other pad as the clicks do (Input.cpp's own StepSticks): both pressed is NGVR's hold, and turns nothing.
        const auto gate = input::StepSticks(s_gate, click[0], click[1], dt, s.stickClickWaitSeconds);
        for (int h = 0; h < 2; ++h) {
            auto& c = a_frame.hand[h];
            const Map& m = s.stickRoleAt[h] == static_cast<int>(input::StickRole::Turn) ? maps.turn : maps.move;
            const bool was = s_hand[h].down;
            const Out o = Step(s_hand[h], click[h], c.stickX, c.stickY, m, s.padCentre, gate.pass[h]);
            if (click[h] && !was && s.logInputEvents)
                REX::INFO("pad: the {} pad pressed at ({:.2f} {:.2f}): {}, {}", h == 0 ? "left" : "right", c.stickX, c.stickY,
                    kRegionNames[static_cast<int>(s_hand[h].region)], kDoesNames[static_cast<int>(o.click)]);
            c.stickX = o.x;
            c.stickY = o.y;
            c.clickAs = BitOf(o.click);
            // A region that's the hand's A, B or menu button presses it once the click passes, so all that reads the frame has it (the
            // activate routing, the workshop, grip adjust, the thumb's curl); the click's own bit stays for the two-pad hold.
            if (gate.pass[h]) c.buttons |= c.clickAs & ~kStickClick;
        }
    }
}
