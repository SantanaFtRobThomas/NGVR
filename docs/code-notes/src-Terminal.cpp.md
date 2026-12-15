# Comments from src/Terminal.cpp

Every comment taken out of `src/Terminal.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 28**, before `struct Monitor`:

The glass as the game thread found it when the menu came up: its triangles in its own axes and where it is in the world. A
terminal doesn't move while it's in use, so the frames after read this copy, not the game's scene.

**Line 40**, after `std::atomic<bool>              g_projected{ false };`: [Terminal] bProjected: the terminal's screen is on the panel now

**Line 42**, after `float                          g_hiddenScale = 1;`: its own scale, given back as it's shown

**Line 43**, after `RE::NiPointer<RE::NiAVObject>  g_blank;`: [Terminal] bProjectedBlank: the model's own glass, dark, shown in its place

**Line 47**, before `math::Vec3     g_beamFrom, g_beamTo;   // tracking space, metres`:

The Present thread's own, Update to Draw.

**Line 67**, before `std::string DiffuseOf(RE::BSTriShape* a_shape)`:

The path of a shape's diffuse texture, or empty.

**Line 74**, before `bool ReadGlass(RE::BSTriShape* a_shape, Glass& a_out)`:

A shape's points, texture coordinates and triangles as the game keeps them on the CPU, or false if it doesn't.

**Line 108**, before `std::shared_ptr<const Monitor> FindMonitor(RE::BSTriShape** a_shape = nullptr)`:

On the game thread, as the menu comes up. The terminal: the reference whose model holds what the menu culled (its scrolling
text, 'ScreenType:0', trm4), else the nearest terminal within 4 m. Its glass: of its shapes with the Pip-Boy screen's texture,
the one whose coordinates span the most (35 terminal meshes: always one); else the shape with as many points and triangles as
a culled one, which the game's text lies over (all but TerminalOnImprovisedWorkshop.nif, one point off).
a_shape: the glass itself, for [Terminal] bProjected to hide (on the game thread; Monitor is shared with the Present thread
and holds no reference to the game's scene).

**Line 123**, after `std::vector<std::pair<std::uint32_t, std::uint32_t>> culled;`: points and triangles

**Line 180**, before `auto* const texture = DiffuseTextureOf(byTexture);`:

What the glass's material samples (the user's play test of 2026-11-16, item 52: the text a little blurry): its diffuse
texture's size and mip levels, and whether it's the Pip-Boy screen's target. ted1: not the target, a texture of its own.

**Line 205**, before `bool TellMovie(float a_u, float a_v, bool a_down, float* a_x = nullptr, float* a_y = nullptr)`:

The menu's movie hears the laser at a_x, a_y in its viewport's coordinates, a_down the button.

**Line 223**, before `void ScaleGlass(RE::NiAVObject* a_glass, float a_scale)`:

On the game thread: [Terminal] bProjected's hiding of the monitor's glass as the terminal's screen goes onto the panel, so the
menu isn't on the monitor behind it too, and its showing again as the menu goes (only what was hidden here).
Hidden by its scale, not its culled flag: culled (tpj1), the menu still showed on the monitor behind the panel. a_check: the
hide looked at again a while after, and done again if something gave the glass its scale back.

**Line 234**, before `void BlankCopy(RE::BSTriShape* a_glass)`:

[Terminal] bProjectedBlank: while the glass is hidden, a glass of NGVR's in its place, renamed so the menu's renderer, which
finds the glass by its name, doesn't know it: the monitor shows a dark glass, as a terminal that's off. The renderer draws the
menu onto the glass past its culled flag (tpj1) and its own screen mode (tdk3: set to none, the menu still showed, in white),
and the glass's own shader is the menu's by the time it's hidden (tdk5: a copy of it showed the menu), so the copy is the
terminal model's own glass, as it loads, before any menu. The real glass stays hidden by its scale. The game thread's alone.

**Line 313**, before `static const RE::BSFixedString& rname = Forever<RE::BSFixedString>("TerminalMenu");`:

What the game's TerminalMenu renderer draws the menu onto, for the log: its glass and mask by name and material.

**Line 355**, before `if (const bool projected = up && s.terminalProjected; projected != g_projected.load()) {`:

[Terminal] bProjected: the screen on the panel (Stereo.cpp's PipboyScreen), the monitor's glass hidden meanwhile; the laser on
the panel, not the monitor.

**Line 362**, after `if (g_projected) {`: looked at again every second

**Line 397**, before `const int hand = s.laserHandAt;`:

The laser: the panel's own line, into the world as [Laser] bConsolePick takes it, then into the glass's axes.

**Line 416**, before `const bool wasDown = g_down;`:

Into the menu's movie as its mouse, as the panel's laser goes into a menu's: smoothed, held through a click, heard only once it
moves (fHoverSlopPixels), and before a press the movie hears it leave and come back, so the row under it takes the highlight
first, not the one the pad last chose (the panel's lz7).

**Line 480**, before `if (lockpick::WorldShown() || minigames::SkipsLocks()) add("LockpickingMenu");`:

[Lockpick] bWorld: its lock's in the world, nothing on the panel. bSkip: never on the panel, from its first frame (the play log of
2 December placed the panel 30 ms before the menu's 3D was up); nothing of it is drawn (lockpick::HideForSkip).

**Line 501**, before `const float size = s.laserDotSize * std::clamp(g_beamMetres / std::max(s.panelDepth, 0.1f), 0.05f, 2.0f);`:

The dot, facing the eye, the size the panel's has at its distance.
