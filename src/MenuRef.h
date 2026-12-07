#pragma once
// MenuRef.h - a menu held by NGVR, with its reference taken atomically.
//
// CommonLibF4's Scaleform::RefCountImpl::AddRef (include/Scaleform/R/RefCountBase.h, upstream as of 77b0d34) makes an atomic reference
// to the count and then increments the plain field instead, so every copy of a Scaleform::Ptr<IMenu> (UI::GetMenu returns one) is an
// unlocked read-add-write. The game takes and drops its own references to the same menus on the UI's job threads (0x141a80320, a
// lookup by name that the actors' processing calls each frame), so an increment of NGVR's can be lost, and the count end one short:
// VATSMenu was destroyed while still open, its part list already bad (gvs11, and the user's crash 2026-11-15 23:27:51). Release is
// atomic in CommonLibF4, so only the reference's taking is NGVR's here. Use menus::Get instead of UI::GetMenu, and menus::IsOpen
// instead of UI::GetMenuOpen, which copies the same pointer.
#include "Config.h"

#include <cstddef>
#include <string_view>
#include <intrin.h>
#include <utility>

namespace ngvr::menus
{
    class MenuRef
    {
    public:
        MenuRef() = default;
        MenuRef(std::nullptr_t) {}
        // Takes a reference of its own to a_menu, which the caller must know is alive (from the UI's map under its lock, or another ref).
        explicit MenuRef(RE::IMenu* a_menu) : _menu(a_menu) { Take(); }
        MenuRef(const MenuRef& a_rhs) : _menu(a_rhs._menu) { Take(); }
        MenuRef(MenuRef&& a_rhs) noexcept : _menu(std::exchange(a_rhs._menu, nullptr)) {}
        MenuRef& operator=(MenuRef a_rhs) noexcept
        {
            std::swap(_menu, a_rhs._menu);
            return *this;
        }
        ~MenuRef() { Drop(); }

        [[nodiscard]] RE::IMenu* get() const noexcept { return _menu; }
        RE::IMenu* operator->() const noexcept { return _menu; }
        RE::IMenu& operator*() const noexcept { return *_menu; }
        explicit operator bool() const noexcept { return _menu != nullptr; }
        void reset() { Drop(); }

    private:
        void Take()
        {
            if (!_menu) return;
            // The count is RefCountImplCore's int at +0x08 of the menu's first base (SWFToCodeFunctionHandler, a GFx FunctionHandler).
            auto* const core = static_cast<Scaleform::RefCountImplCore*>(_menu);
            auto* const count = reinterpret_cast<volatile long*>(reinterpret_cast<std::byte*>(core) + 0x08);
            if (GetSettings().atomicMenuRef) {
                _InterlockedIncrement(count);
            } else {
                *count = *count + 1;   // [Debug] bAtomicMenuRef=0: CommonLibF4's unlocked increment, for comparing
            }
        }
        void Drop()
        {
            if (auto* const m = std::exchange(_menu, nullptr)) m->Release();   // CommonLibF4's Release is atomic
        }

        RE::IMenu* _menu = nullptr;
    };
    static_assert(sizeof(Scaleform::RefCountImplCore) == 0x10);

    // UI::GetMenu with the reference taken atomically: under the menu map's lock, as UI::GetMenu looks.
    [[nodiscard]] inline MenuRef Get(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return {};
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu ? MenuRef{ it->second.menu.get() } : MenuRef{};
    }

    // The game's lock on UI::menuStack (ID 2707104, 0x143dbd368): UI::ProcessMessages takes it to write as menus open and close,
    // the game's own walks of the stack to read (0x141a81b90, before its image-space pass). Recursive for the thread that writes.
    [[nodiscard]] inline RE::BSReadWriteLock& StackLock()
    {
        static REL::Relocation<RE::BSReadWriteLock*> lock{ REL::ID{ 2707104 } };
        return *lock;
    }

    // [Scope] bGameReticle's menu (GameReticle.cpp): NGVR's own, holding the game's scope overlay for the scope's picture. Never one the
    // player sees, so Stack leaves it out: it brings up no panel and is never the menu on top for NGVR.
    inline constexpr std::string_view kNgvrReticleMenu = "NGVRScopeReticleMenu";

    // The menus on the stack, bottom first, each held: read under the stack's lock, then walked without it, so nothing NGVR does
    // with them (a movie's calls, the menu map's lock) runs inside the game's lock. Without NGVR's reticle menu.
    [[nodiscard]] inline std::vector<MenuRef> Stack(const RE::UI* a_ui)
    {
        std::vector<MenuRef> out;
        if (!a_ui) return out;
        RE::BSAutoReadLock l{ StackLock() };
        out.reserve(a_ui->menuStack.size());
        for (const auto& m : a_ui->menuStack)
            if (m && std::string_view{ m->menuName.c_str() ? m->menuName.c_str() : "" } != kNgvrReticleMenu) out.emplace_back(m.get());
        return out;
    }

    // UI::GetMenuOpen without its reference: the map holds one while its lock is held, so the flag is read with none taken.
    [[nodiscard]] inline bool IsOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return false;
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu && it->second.menu->OnStack();
    }

    // The menu, only while it's on the stack (open): Get and IsOpen in one look.
    [[nodiscard]] inline MenuRef GetOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return {};
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu && it->second.menu->OnStack() ? MenuRef{ it->second.menu.get() } : MenuRef{};
    }
}
