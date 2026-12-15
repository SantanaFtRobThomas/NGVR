#pragma once
// use menus::Get and IsOpen, not UI::GetMenu or GetMenuOpen: CommonLibF4's AddRef increments unlocked while the game's UI threads take theirs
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
        // the caller must know a_menu is alive: from the UI's map under its lock, or another ref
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
            // the count is the int at +0x08 of the menu's first base, SWFToCodeFunctionHandler (a GFx FunctionHandler)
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
            if (auto* const m = std::exchange(_menu, nullptr)) m->Release();   // already atomic in CommonLibF4
        }

        RE::IMenu* _menu = nullptr;
    };
    static_assert(sizeof(Scaleform::RefCountImplCore) == 0x10);

    // under the menu map's lock, as UI::GetMenu looks, with the reference taken atomically
    [[nodiscard]] inline MenuRef Get(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return {};
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu ? MenuRef{ it->second.menu.get() } : MenuRef{};
    }

    // the game's lock on UI::menuStack (id 2707104, 0x143dbd368): written by UI::ProcessMessages, read at 0x141a81b90; recursive for the writer
    [[nodiscard]] inline RE::BSReadWriteLock& StackLock()
    {
        static REL::Relocation<RE::BSReadWriteLock*> lock{ REL::ID{ 2707104 } };
        return *lock;
    }

    // never seen by the player, so Stack leaves it out: it brings up no panel and is never on top
    inline constexpr std::string_view kNgvrReticleMenu = "NGVRScopeReticleMenu";

    // read under the stack's lock then walked without it, so nothing NGVR does with them runs inside the game's lock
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

    // no reference taken: the map holds one while its lock is held
    [[nodiscard]] inline bool IsOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return false;
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu && it->second.menu->OnStack();
    }

    [[nodiscard]] inline MenuRef GetOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)
    {
        if (!a_ui) return {};
        RE::BSAutoReadLock l{ RE::UI::GetMenuMapRWLock() };
        const auto it = a_ui->menuMap.find(a_name);
        return it != a_ui->menuMap.end() && it->second.menu && it->second.menu->OnStack() ? MenuRef{ it->second.menu.get() } : MenuRef{};
    }
}
