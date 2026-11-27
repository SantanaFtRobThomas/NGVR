// Where.cpp - [Debug] bWhereOnF10. tools/f10shot.py takes the headset's picture on F10 from outside the game; this puts the moment in
// NGVR.log beside it, so the picture can be made again in the harness: the cell, where the player stands and faces, the time and weather,
// what's in hand, the menus, and the head and controllers as sFakeInput's own entries (WhereLogic.h turns the poses back into them).
#include "Where.h"
#include "MenuRef.h"
#include "Camera.h"
#include "PoseMath.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "Panel.h"
#include "WhereLogic.h"
#include "Holotape.h"
#include <cmath>
#include <cstring>
#include <format>
#include <string>
#include <windows.h>

namespace ngvr::where
{
    namespace
    {

        std::string Weapon(RE::PlayerCharacter* a_player)
        {
            const auto w = equipped::First(a_player);
            return w ? std::format("{:08X} {}", w.form->GetFormID(), w.form->GetFullName() ? w.form->GetFullName() : "") : std::string("-");
        }
    }

    void Log(const char* a_why)
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const cell = player ? player->parentCell : nullptr;
        if (!cell) { REX::INFO("where ({}): no player in a cell", a_why); return; }
        const auto& at = player->data.location;
        const float heading = math::Deg(player->data.angle.z);
        const char* cellId = cell->GetFormEditorID();
        std::string place = std::format("cell {:08X} '{}'", cell->GetFormID(), cellId ? cellId : "");
        if (auto* const world = cell->worldSpace) {
            const char* wid = world->GetFormEditorID();
            place += std::format(" in {:08X} '{}'", world->GetFormID(), wid ? wid : "");
        }
        float hour = -1;
        if (auto* const cal = RE::Calendar::GetSingleton(); cal && cal->gameHour) hour = cal->gameHour->GetValue();
        std::uint32_t weather = 0;
        if (auto* const sky = RE::Sky::GetSingleton(); sky && sky->currentWeather) weather = sky->currentWeather->GetFormID();
        std::string menus;
        if (auto* ui = RE::UI::GetSingleton()) {
            for (const auto& m : menus::Stack(ui)) { if (m) { menus += m->menuName.c_str(); menus += ' '; } }
        }

        const Frame f = GetLatestFrame();
        const float playYaw = PlayYaw();
        std::string poses, input;
        if (f.head.valid) {
            const auto h = HeadFrom(MatOf(f.head), playYaw);
            poses += std::format("head at ({:.2f} {:.2f} {:.2f}) m in the room, Hy{:.1f},{:.1f},{:.1f}", f.head.pos[0], f.head.pos[1], f.head.pos[2], h.yaw, h.up, h.roll);
            // The fake head stands 1.6 m up at the room's middle; only the height is put back, the room's floor place isn't the harness's.
            input += std::format("1:Hp0,{:.2f},0 1:Hy{:.1f},{:.1f},{:.1f}", f.head.pos[1] - 1.6f, h.yaw, h.up, h.roll);
            for (int i = 0; i < 2; ++i) {
                const auto& c = f.hand[i];
                if (!c.tracked || !c.pose.valid) { poses += std::format("; {} not tracked", i ? "right" : "left"); continue; }
                const auto v = HandFrom(MatOf(f.head), PosOf(f.head), MatOf(c.pose), PosOf(c.pose));
                const auto entry = std::format("{}A{:.1f},{:.1f},{:.3f},{:.3f},{:.3f},{:.1f}", i ? 'R' : 'L', v.yaw, v.pitch, v.right, v.up, v.back, v.roll);
                poses += std::format("; {} {} buttons {:#x} trigger {:.2f}", i ? "right" : "left", entry, c.buttons, c.trigger);
                input += std::format(" 1:{}", entry);
            }
            // The presses held, after both poses: a left grip held makes it a two-handed hold, which aims the gun from the right hand to
            // the left. Without them a replay of the play test's F10 of 23:28:58 (psr2) aimed the plasma rifle 22 degrees left and 22 up of
            // where the user's scope looked. A replay that draws the gun after these should press them again once it's out.
            for (int i = 0; i < 2; ++i)
                if (const auto pressed = f.hand[i].buttons & kPressBits; f.hand[i].tracked && pressed) input += std::format(" 1:{}{}", i ? 'R' : 'L', pressed);
        } else {
            poses = "no head pose";
        }
        REX::INFO("where ({}): {}; at ({:.1f} {:.1f} {:.1f}) heading {:.1f} deg, the play space's forward laid on {:.1f}; game hour {:.2f}, weather {:08X}; "
                  "weapon {}; power armor {}; menus: {}; {}",
            a_why, place, at.x, at.y, at.z, heading, math::Deg(PlayHeading()), hour, weather, Weapon(player), panel::InPowerArmor(), menus, poses);
        // For a run: tools/testrun.sh's sStartupCommands (coc by the cell's editor ID, or by its form for an exterior's cell), then these
        // as sLoadedCommands, and the fake input. The head's yaw is from the play space's forward, which the body's heading carries.
        std::string go;
        if (auto* const world = cell->worldSpace) {
            const char* wid = world->GetFormEditorID();
            go = std::format("cow {} {} {}", wid ? wid : "", static_cast<int>(std::floor(at.x / 4096.0f)), static_cast<int>(std::floor(at.y / 4096.0f)));
        } else {
            go = std::format("coc {}", cellId ? cellId : "");
        }
        REX::INFO("where: again: sStartupCommands={}; sLoadedCommands=player.setpos x {:.1f}; player.setpos y {:.1f}; player.setpos z {:.1f}; player.setangle z {:.1f}; "
                  "set gamehour to {:.2f}; fw {:08X}; sFakeInput={}",
            go, at.x, at.y, at.z, math::Deg(PlayHeading()), hour, weather, input);
        if (GetSettings().wherePipboyModels) REX::INFO("where: the Pip-Boy's meshes ([Debug] bWherePipboyModels): {}", holotape::DescribePipboyModels());
    }

    void PollKey()
    {
        if (!GetSettings().whereOnF10) return;
        static bool s_down = false;
        const bool down = (::GetAsyncKeyState(VK_F10) & 0x8000) != 0;
        if (down && !s_down) Log("F10");
        s_down = down;
    }
}
