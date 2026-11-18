// Highlight.cpp - [Grab] bHighlight: what a press of the grip would take is lit with the game's own VATS highlight, the outline VATS and the
// workshop draw, in a colour of its own. See HANDOFF, "Grabbing".
//
// Ported from ROCK (https://github.com/brunocatani/ROCK), src/physics-interaction/hand/VatsSelectionHighlight.cpp, at commit bd9c3ca
// (2026-10-13): the VatsEffectTarget built from the thing's 3D and put in the game's own target list, the effect turned on without its
// image-space flag and with the rollover state, and the override colour saved before and put back after, only while it's still ours.
// Copyright (C) Bruno Catani and ROCK's contributors. ROCK is under the GNU General Public License version 3, and so is this file:
// GPL-3.0-only, not "or later" like the rest of NGVR. Which things to light is NGVR's own (HighlightLogic.h).
//
// What differs from ROCK: the addresses are this game's, not FO4VR's, and stopping takes only our targets out. ROCK's last stop clears
// the whole list, the game's targets with it; here the effect is turned off only when the list is empty after ours are out.
//
// The game's functions (1.11.240), each found from ROCK's FO4VR ID through the original game's Address Library, in the same order and
// spacing beside ScreenSplatter (CommonLibF4: OG 0x1401e4ee0, here 0x1403764d0), and checked against what it does:
//   ctor     2194796  0x140378880  (this, NiAVObject* root): the 0xA8 object, refcount at 0, the root kept in a small array counted at 0x30
//   dtor     2194797  0x1403789a0  its members; the game's release then frees the 0xA8 through MemoryManager::Deallocate (0x1401e03a0)
//   enable   2194803  0x140378d60  (bool, bool): on; turns ImageSpaceManager's (2712627) effect on when the list isn't empty
//   disable  2194804  0x140378de0  (bool clear): off, and with clear the list emptied
//   add      2194806  0x140379050  (Target**): put in the list, which takes a reference, if its count at 0x30 isn't 0
//   remove   2194808  0x140379300  (Target**): out of the list, which lets its reference go
//   colour   2317986  0x1421db8e0  (r, g, b): each raised to 2.2, stored, and the override turned on
//   list     4797095  0x1430f6dc8  the targets; its count at 4797097, 0x1430f6dd8
//   override 2712810  0x143e5f59c  on; its colour at 2712811, 0x143e5f5a0. ImageSpaceEffectVatsTarget::UpdateParams (CommonLibF4 2317983)
//                                  reads both. The workshop's highlight (0x1403c5280) sets its colours through the same setter.
// Install checks that the code reaches those globals where it should, so a wrong ID is found before anything's written.
#include "Highlight.h"
#include "Forever.h"
#include "MenuRef.h"

#include "Config.h"
#include "HighlightLogic.h"
#include "Workshop.h"

#include "RE/I/ImageSpaceManager.h"

#include <cstring>
#include <format>
#include <mutex>

namespace ngvr::highlight
{
    namespace
    {
        // The game's VatsEffectTarget: only its size, its refcount at 0 and the count of roots it lights at 0x30 are read here.
        struct Target : RE::BSIntrusiveRefCounted
        {
            std::byte rest[0xA8 - sizeof(RE::BSIntrusiveRefCounted)];

            std::uint32_t Roots() const { return *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::byte*>(this) + 0x30); }
        };
        static_assert(sizeof(Target) == 0xA8);

        struct Game
        {
            Target* (*ctor)(Target*, RE::NiAVObject*) = nullptr;
            void (*dtor)(Target*) = nullptr;
            void (*enable)(bool, bool) = nullptr;
            void (*disable)(bool) = nullptr;
            void (*add)(Target**) = nullptr;
            void (*remove)(Target**) = nullptr;
            void (*colour)(float, float, float) = nullptr;
            Target***      list = nullptr;
            std::uint32_t* count = nullptr;
            std::uint8_t*  on = nullptr;
            float*         rgb = nullptr;
        };

        template <class T>
        T At(std::uint64_t a_id) { return reinterpret_cast<T>(REL::Relocation<std::uintptr_t>{ REL::ID{ a_id } }.address()); }

        // The instruction at a_at is these bytes (-1 for any) and its rip-relative operand, a_disp bytes in, reaches a_global.
        bool Reaches(std::uintptr_t a_at, std::initializer_list<int> a_bytes, int a_disp, int a_length, const void* a_global)
        {
            const auto* code = reinterpret_cast<const std::uint8_t*>(a_at);
            int i = 0;
            for (const int b : a_bytes) {
                if (b >= 0 && code[i] != b) return false;
                ++i;
            }
            std::int32_t disp;
            std::memcpy(&disp, code + a_disp, sizeof(disp));
            return a_at + a_length + disp == reinterpret_cast<std::uintptr_t>(a_global);
        }

        Game        g_game;
        bool        g_tried = false, g_ready = false;
        std::mutex  g_mutex;

        struct Lit
        {
            Key     key = 0;
            Target* target = nullptr;
            std::uint32_t form = 0;
        };
        Lit      g_lit[2];
        bool     g_haveSaved = false;
        Override g_saved, g_ours;

        bool Ready()
        {
            if (g_tried) return g_ready;
            g_tried = true;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("highlight: the game's VATS highlight is only known for 1.11.240; no highlight");
                return false;
            }
            Game g;
            g.ctor = At<decltype(g.ctor)>(2194796);
            g.dtor = At<decltype(g.dtor)>(2194797);
            g.enable = At<decltype(g.enable)>(2194803);
            g.disable = At<decltype(g.disable)>(2194804);
            g.add = At<decltype(g.add)>(2194806);
            g.remove = At<decltype(g.remove)>(2194808);
            g.colour = At<decltype(g.colour)>(2317986);
            g.list = At<Target***>(4797095);
            g.count = At<std::uint32_t*>(4797097);
            g.on = At<std::uint8_t*>(2712810);
            g.rgb = At<float*>(2712811);
            const auto addr = [](auto a_fn) { return reinterpret_cast<std::uintptr_t>(a_fn); };
            const auto clear = REL::Relocation<std::uintptr_t>{ REL::ID{ 2317987 } }.address();
            const auto* ctorField = reinterpret_cast<const std::uint8_t*>(addr(g.ctor) + 0x79);
            const auto* dtorField = reinterpret_cast<const std::uint8_t*>(addr(g.dtor) + 0x17);
            const std::uint8_t ctorLast[]{ 0x44, 0x88, 0xA7, 0xA0, 0x00, 0x00, 0x00 };   // mov [rdi+0xA0], r12b: the last field of an 0xA8
            const std::uint8_t dtorFirst[]{ 0x48, 0x8D, 0x99, 0x88, 0x00, 0x00, 0x00 };  // lea rbx, [rcx+0x88]
            const bool ok =
                Reaches(clear, { 0xC6, 0x05, -1, -1, -1, -1, 0x00 }, 2, 7, g.on) && reinterpret_cast<const std::uint8_t*>(clear)[7] == 0xC3 &&
                Reaches(addr(g.colour) + 0x73, { 0xF2, 0x0F, 0x11, 0x0D }, 4, 8, g.rgb) &&
                Reaches(addr(g.colour) + 0x81, { 0xC6, 0x05, -1, -1, -1, -1, 0x01 }, 2, 7, g.on) &&
                Reaches(addr(g.enable) + 0x06, { 0x83, 0x3D, -1, -1, -1, -1, 0x00 }, 2, 7, g.count) &&
                Reaches(addr(g.add) + 0xB8, { 0x48, 0x8D, 0x05 }, 3, 7, g.list) &&
                Reaches(addr(g.add) + 0xC5, { 0x48, 0x8D, 0x0D }, 3, 7, g.count) &&
                Reaches(addr(g.remove) + 0x7B, { 0x44, 0x8B, 0x0D }, 3, 7, g.count) &&
                std::memcmp(ctorField, ctorLast, sizeof(ctorLast)) == 0 && std::memcmp(dtorField, dtorFirst, sizeof(dtorFirst)) == 0;
            if (!ok) {
                REX::WARN("highlight: the game's VATS highlight isn't as expected; no highlight");
                return false;
            }
            g_game = g;
            g_ready = true;
            REX::INFO("highlight: the game's VATS highlight found");
            return true;
        }

        Override Read() { return Override{ *g_game.on != 0, { g_game.rgb[0], g_game.rgb[1], g_game.rgb[2] } }; }

        void Write(const Override& a_o)
        {
            for (int i = 0; i < 3; ++i) g_game.rgb[i] = a_o.rgb[i];
            *g_game.on = a_o.on ? 1 : 0;
        }

        void Release(Target* a_t)
        {
            if (a_t && a_t->DecRef() == 0) {
                g_game.dtor(a_t);
                RE::free(a_t);
            }
        }

        bool InList(const Target* a_t)
        {
            const auto* list = *g_game.list;
            for (std::uint32_t i = 0; list && i < *g_game.count; ++i) if (list[i] == a_t) return true;
            return false;
        }

        bool AnyLit() { return g_lit[0].target || g_lit[1].target; }

        // Workshop mode or VATS: the game runs the effect then. It empties the list on entering and lights its own as it picks them.
        bool GameMode()
        {
            static const RE::BSFixedString& s_vats = Forever<RE::BSFixedString>("VATSMenu");
            auto* const ui = RE::UI::GetSingleton();
            return workshop::InMode() || (ui && menus::IsOpen(ui, s_vats));
        }

        // The last of ours out: the colour back if it's still ours, and the effect off if the list is empty. Not when the game took ours
        // out itself, nor in its own modes: it turned the effect on for itself then (gh3: the workshop emptied the list on entering, and
        // turning it off after undid the workshop's own enable).
        void AfterLast(bool a_mayTurnOff)
        {
            const bool off = a_mayTurnOff && *g_game.count == 0 && !GameMode();
            if (off) g_game.disable(false);
            const bool back = g_haveSaved && ShouldRestore(Read(), g_ours);
            if (back) Write(g_saved);
            if (GetSettings().grabLog)
                REX::INFO("highlight: the last unlit; the effect {}, the colour {}", off ? "off" : "left to the game", back ? "put back" : "left, it's the game's now");
            g_haveSaved = false;
        }

        void Stop(Lit& a_lit, bool a_inList)
        {
            Target* t = a_lit.target;
            if (GetSettings().grabLog) REX::INFO("highlight: {:08X} unlit", a_lit.form);
            a_lit = {};
            if (a_inList) g_game.remove(&t);
            Release(t);
            if (!AnyLit()) AfterLast(a_inList);
        }

        void Start(Lit& a_slot, RE::NiAVObject* a_root, std::uint32_t a_form)
        {
            auto* const memory = static_cast<Target*>(RE::malloc(sizeof(Target)));
            if (!memory) return;
            std::memset(static_cast<void*>(memory), 0, sizeof(Target));
            Target* t = g_game.ctor(memory, a_root);
            t->IncRef();
            if (t->Roots() == 0) {
                Release(t);
                return;
            }
            const auto& s = GetSettings();
            if (!AnyLit()) {
                // The order is ROCK's: on (which may clear the override), then the colour, then in the list.
                g_saved = Read();
                g_haveSaved = true;
                g_game.enable(false, true);
                const auto rgb = Scaled(s.grabHighlightColor, s.grabHighlightIntensity);
                g_game.colour(rgb[0], rgb[1], rgb[2]);
                g_ours = Read();
            }
            g_game.add(&t);
            a_slot = Lit{ reinterpret_cast<Key>(a_root), t, a_form };
            if (s.grabLog) REX::INFO("highlight: {:08X} lit, {} in the game's list", a_form, *g_game.count);
        }
    }

    void Update(RE::TESObjectREFR* const (&a_want)[2])
    {
        std::scoped_lock l(g_mutex);
        if (!GetSettings().grabHighlight) {
            if (g_ready) for (auto& lit : g_lit) if (lit.target) Stop(lit, InList(lit.target));
            return;
        }
        if (!Ready()) return;

        // Ours the game took out (VATS clears the list) are let go; anything else in the list is the game's.
        std::uint32_t oursIn = 0;
        for (auto& lit : g_lit) {
            if (!lit.target) continue;
            if (InList(lit.target)) ++oursIn;
            else Stop(lit, false);
        }
        // In workshop mode and VATS nothing's lit even with the list empty (gh3: the bear relit in workshop mode, the workshop's pointer
        // elsewhere).
        const bool gameHas = *g_game.count > oursIn || GameMode();

        std::array<Key, 2> want{};
        RE::NiAVObject* root[2]{};
        for (int side = 0; side < 2; ++side) {
            if (!a_want[side]) continue;
            root[side] = a_want[side]->Get3D();
            want[side] = reinterpret_cast<Key>(root[side]);
        }
        const Plan plan = PlanFor(want, { g_lit[0].key, g_lit[1].key }, gameHas);
        for (const Key key : plan.stop)
            for (auto& lit : g_lit) if (key && lit.key == key) Stop(lit, true);
        for (const Key key : plan.start) {
            if (!key) continue;
            const int side = want[0] == key ? 0 : 1;
            for (auto& lit : g_lit) {
                if (lit.target) continue;
                Start(lit, root[side], a_want[side]->GetFormID());
                break;
            }
        }
    }

    int GameListed() { return Ready() && g_game.count ? static_cast<int>(*g_game.count) : -1; }

    std::string GameFlags()
    {
        if (!Ready() || !g_game.list) return "unknown";
        // 1.11.240: the enable (0x140378d60) writes 0x1430f6dc1, dc2 and dc4, just before the list at dc8, and sets the effect's active
        // byte only when the list isn't empty then.
        const auto* b = reinterpret_cast<const std::uint8_t*>(g_game.list) - 7;
        auto* manager = RE::ImageSpaceManager::GetSingleton();
        const auto* effect = manager ? manager->GetEffect(RE::ImageSpaceManager::ImageSpaceEffectEnum::EFFECT_VATS_TARGET) : nullptr;
        return std::format("on {}, image-space {}, rollover {}, the effect {}, the colour override {} ({:.3f} {:.3f} {:.3f})", b[0], b[1], b[3],
            effect ? (effect->isActive ? "active" : "inactive") : "missing", *g_game.on, g_game.rgb[0], g_game.rgb[1], g_game.rgb[2]);
    }

    void DropAll()
    {
        std::scoped_lock l(g_mutex);
        if (!g_ready) return;
        for (auto& lit : g_lit) if (lit.target) Stop(lit, InList(lit.target));
    }
}
