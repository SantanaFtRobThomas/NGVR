# Comments from src/MenuRef.h

Every comment taken out of `src/MenuRef.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Config.h"`:

MenuRef.h - a menu held by NGVR, with its reference taken atomically.

CommonLibF4's Scaleform::RefCountImpl::AddRef (include/Scaleform/R/RefCountBase.h, upstream as of 77b0d34) makes an atomic reference
to the count and then increments the plain field instead, so every copy of a Scaleform::Ptr<IMenu> (UI::GetMenu returns one) is an
unlocked read-add-write. The game takes and drops its own references to the same menus on the UI's job threads (0x141a80320, a
lookup by name that the actors' processing calls each frame), so an increment of NGVR's can be lost, and the count end one short:
VATSMenu was destroyed while still open, its part list already bad (gvs11, and the user's crash 2026-11-15 23:27:51). Release is
atomic in CommonLibF4, so only the reference's taking is NGVR's here. Use menus::Get instead of UI::GetMenu, and menus::IsOpen
instead of UI::GetMenuOpen, which copies the same pointer.

**Line 25**, before `explicit MenuRef(RE::IMenu* a_menu) : _menu(a_menu) { Take(); }`:

Takes a reference of its own to a_menu, which the caller must know is alive (from the UI's map under its lock, or another ref).

**Line 46**, before `auto* const core = static_cast<Scaleform::RefCountImplCore*>(_menu);`:

The count is RefCountImplCore's int at +0x08 of the menu's first base (SWFToCodeFunctionHandler, a GFx FunctionHandler).

**Line 57**, after `if (auto* const m = std::exchange(_menu, nullptr)) m->Release();`: CommonLibF4's Release is atomic

**Line 64**, before `[[nodiscard]] inline MenuRef Get(const RE::UI* a_ui, const RE::BSFixedString& a_name)`:

UI::GetMenu with the reference taken atomically: under the menu map's lock, as UI::GetMenu looks.

**Line 73**, before `[[nodiscard]] inline RE::BSReadWriteLock& StackLock()`:

The game's lock on UI::menuStack (ID 2707104, 0x143dbd368): UI::ProcessMessages takes it to write as menus open and close,
the game's own walks of the stack to read (0x141a81b90, before its image-space pass). Recursive for the thread that writes.

**Line 81**, before `inline constexpr std::string_view kNgvrReticleMenu = "NGVRScopeReticleMenu";`:

[Scope] bGameReticle's menu (GameReticle.cpp): NGVR's own, holding the game's scope overlay for the scope's picture. Never one the
player sees, so Stack leaves it out: it brings up no panel and is never the menu on top for NGVR.

**Line 85**, before `[[nodiscard]] inline std::vector<MenuRef> Stack(const RE::UI* a_ui)`:

The menus on the stack, bottom first, each held: read under the stack's lock, then walked without it, so nothing NGVR does
with them (a movie's calls, the menu map's lock) runs inside the game's lock. Without NGVR's reticle menu.

**Line 98**, before `[[nodiscard]] inline bool IsOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)`:

UI::GetMenuOpen without its reference: the map holds one while its lock is held, so the flag is read with none taken.

**Line 107**, before `[[nodiscard]] inline MenuRef GetOpen(const RE::UI* a_ui, const RE::BSFixedString& a_name)`:

The menu, only while it's on the stack (open): Get and IsOpen in one look.
