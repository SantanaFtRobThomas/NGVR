# Comments from src/Highlight.h

The comments taken out of `src/Highlight.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Highlight.h - [Grab] bHighlight: what a press of the grip would take is lit with the game's own VATS highlight. See HANDOFF, "Grabbing".

**Line 10**, before `void Update(RE::TESObjectREFR* const (&a_want)[2]);`:

Each frame on the game's update thread: light what each hand would take, a_want[0] the left's and a_want[1] the right's (null for
nothing). Everything's stopped with the setting off, and while the game lights things of its own (VATS, the workshop).

**Line 14**, before `void DropAll();`:

Stop lighting everything and give the colour back. On the update thread, or at a load.

**Line 17**, before `int GameListed();`:

How many things the game's VATS highlight list holds now, which the workshop's outline uses too; -1 if it wasn't found.

**Line 20**, before `std::string GameFlags();`:

The game's highlight state beside that list, for the workshop log: its on byte, its image-space byte and its rollover byte (each
set by its enable), whether ImageSpaceManager's VATS target effect, which draws the outline, is active, and the colour override
(the workshop's own colours go through it).
