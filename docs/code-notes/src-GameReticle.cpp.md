# Comments from src/GameReticle.cpp

Every comment taken out of `src/GameReticle.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 14**, after `constexpr int kFrames = 21;`: ScopeMenu.swf's ScopeMenu clip (sprite 136): 21 frames

**Line 18**, after `bool             g_asked = false;`: the menu asked open, and not yet asked closed

**Line 19**, after `int              g_idle = 0;`: Wants in a row with none wanted

**Line 29**, after `return static_cast<int>(std::chrono::duration<float>(now - g_cycleStart).count()) % kFrames;`: a second each

**Line 38**, before `menuFlags.set(RE::UI_MENU_FLAGS::kAllowSaving, RE::UI_MENU_FLAGS::kCustomRendering);`:

The game draws a menu only with kCustomRendering and the name of a renderer it draws (IMenu's
PassesRenderConditionText, 0x141b198e0, reason 4, as a renderer's draw of its menus asks, 0x141a81f20). In play that's
the HUD's, HUDScreenModel: FlatScreenModel, the flat menus', is off then (gov4's renderer lines). Stereo.cpp keeps what
this menu draws and puts the HUD's target back as it was.

**Line 46**, before `using Load_t = bool(RE::BSScaleformManager*, RE::IMenu&, Scaleform::Ptr<Scaleform::GFx::Movie>&, const char*, const char*,`:

As the game's ScopeMenu loads it (0x140afc190): BSScaleformManager's LoadMovie (ID 2287422, 0x141b1b1d0), the movie's
code object at _root.ScopeMenuInstance, NoBorder (3). Its eighth argument, which CommonLibF4's LoadMovie leaves out, is
the game's "narrower than ultrawide" (it loads ScopeMenuUW with ShowAll otherwise).

**Line 65**, before `void Apply()`:

The frame wanted, through the movie's own SetOverlay, as ScopeMenu does at its open (0x140afc6c0); the Hold Breath hint off.

**Line 71**, before `Scaleform::GFx::Value hint, button, vita;`:

The Hold Breath hint: its bar hidden, and its buttons too, as ScopeMenu.SetIsVita turns them (ButtonVisible).

**Line 85**, after `if (m_said == 1 && !m_toldState) {`: once: how the game sees it, for a menu it never draws

**Line 91**, before `if (GetSettings().dumpGameReticles && ++m_advances % 1800 == 1)`:

[Debug] bDumpGameReticles: the game's count of this menu's advances without a draw (IMenu +0x5C), each 20 s: once
settled NGVR stops drawing it (Stereo.cpp's ReticleMenuRender).
