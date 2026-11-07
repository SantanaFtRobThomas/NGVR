# Base building: findings and plan

Status: step 1, the object limit, is done and tested, and so is the world in view in workshop mode, part of step 2 (2026-11-06). The rest is a plan. The user asked for a plan first and to hold off building it while other work remains.

The goal, in the user's words: FO4VR's base building is "OK, and probably a decent enough starting point", but it'd be better with a PALM-style menu for quickly turning things like place in red and snapping on and off, with the settlement object limit removal baked in.

Everything below marked **read** comes from the disassembly of Fallout4.exe 1.11.240.0 and hasn't been run. Addresses are for that version. As with every other address here, each needs a second source before use, and each behaviour needs checking in the running game. `FUN_` names are Ghidra's.

## What the FO4VR setup has

Read from the files in the user's FO4VR install, not from their code, none of which may be copied (see "Licences").

| Mod | What it gives |
|---|---|
| `placeinred_vr.dll` with `PlaceInRedVR.toml` | Four switches read at startup: `EnableRedPlacement`, `EnableGroundSnap`, `EnableObjectSnap`, `EnableOutlines` |
| `place.dll` with `place.ini` | The same switches with hotkeys, plus: rotate, move and scale with step lists (rotate 0.1 to 90 degrees, move 0.1 to 100 units, scale 1 to 50%), mouse-wheel rotation, slowing time while building (`buildTimescale`, default 0.01), moving without snapping to the cell |
| `wheelmenu.dll` (RobCo PALM 1.2) | The wheel: click the right stick to open, point and click to select. It needs RPS UI, which exists only for FO4VR |

The user's complaint is that changing any of those means editing a file or reaching for a hotkey a headset can't reach. That's the gap to fill.

## What the game does

### The object limit: one function (read)

`FUN_14037d6c0` returns how full the budget is:

```
max(currentDraws / maxDraws, currentTriangles / maxTriangles), capped at 1.0
```

The four values are globals, 0x1430f6f20 and 0x1430f76cc for draws, 0x1430f6f24 and 0x1430f76dc for triangles. `FUN_140390330` fills them from the workshop's actor values, and the maxima fall back to `uWorkshopBudgetDrawCount` and `uWorkshopBudgetTriangleCount` only if the actor value's zero. So changing those settings wouldn't reach a settlement with its own values.

Six call sites use it, all in `WorkshopMenu`'s code, and nothing stores its address: 0x140b2d771, 0x140b2d811 and 0x140b2d8a3 (the menu's input, the first of which plays the refusal), 0x140b2e98f (`CheckAndSetItemForPlacement`, Address Library 2224991) and 0x140b2ed39 (`UpdateButtonText`, 2224992), each comparing the result with 1.0, and 0x140b336d4, which keeps it as a double in `WorkshopMenu::lastBudget` (+0x420 in CommonLibF4) for the meter. The function is Address Library 2194881; that its result lands in CommonLibF4's `lastBudget` is the second source.

**Done:** with `[Workshop] bNoObjectLimit=1`, the default, `Workshop.cpp` overwrites the function's first bytes with `xorps xmm0,xmm0; ret` at load, on 1.11.240 only and only if they're the expected `mov eax,[rip+...]`. Every gate passes and the meter reads empty. The game's bookkeeping carries on: the workshop's draws and triangles still rise with each thing built, so turning it off later puts the real numbers back. An empty meter loses the hint that a settlement's getting heavy, so the setting could later grow a scale that keeps the meter meaningful. Not needed for a first version.

The test is `tools/t/ws.sh` (local): Sanctuary from `coc SanctuaryExt`, `StartWorkshop` from the console, the pad's A pressed to go down Structures, Wood and Prefabs and then twice to build, with `[Workshop] bLog=1`. That logs the game's own `Workshop::ItemPlacedEvent` and `WorkshopModeEvent`, the meter (`WorkshopMenu::lastBudget`), the item being placed with its status, the workshop's counts and the menu's sounds. Sanctuary has 2,222 draws built of its 3,000. Setting its maximum to 1,000 puts it over:

| Run | bNoObjectLimit | Maximum | Meter | Item picked | Two build presses | Draws after |
|---|---|---|---|---|---|---|
| ws13 | 0 | 3,000 | 0.741, 0.742, 0.743 | Floor and Roof | both built | 2,228 |
| ws17 | 0 | 1,000 | 1.000 | none | `UIWorkshopModeItemPutDownFail` twice | 2,222 |
| ws18 | 1 | 1,000 | 0.000 | Floor and Roof | both built | 2,228 of 1,000 |

In ws18's stills the size bar is empty, and the first Floor and Roof stands behind the preview of the next.

Three things learned on the way, for the steps after this one:

- **A press longer than 0.25 s doesn't build.** `WorkshopMenu`'s input (0x140b2c170, its Accept branch) starts a hold action when Accept is held past the constant at 0x14292942c (0.25 s) with an item in hand, and the release then only ends the hold. The test's 0.3 s presses built nothing; 0.1 s presses build. A natural press on a VR controller can easily last that long, so step 7's controls need to take this into account: a short tap, or Accept sent on the press and not the release.
- **The console doesn't know the budget's actor values by name.** `setav WorkshopMaxDraws` answers "Item 'WorkshopMaxDraws' not found for parameter Actor Value." Their form ids work: 34A current draws, 34B maximum draws, 348 current triangles, 349 maximum triangles (from CommonLibF4's `ActorValue` singleton, logged by `bLog`). So `250FE.setav 34B 1000` lowers Sanctuary's maximum. The game counts the current values itself.
- **In mouse mode the right A sends E,** which moves through the menu but doesn't build. Its hint is Enter. The test uses the pad, with `[Laser] bMouseMode=0`, which is what workshop mode will want anyway, since the world has to be visible and pointed at.

### Red or green: one status byte (read)

The placement solver is `FUN_14037e6a0`, 2,400 decompiled lines, run each frame from `FUN_140bd5660`. It takes a `Workshop::ContextData`.

The status is the byte at 0x1430f6ee6, with the values of `RE::Workshop::PlacementStatusValue`. 1 is valid. The solver's decision comes down to a local that picks the highlight, `FUN_1403c5280(valid ? 1 : 3)`, and then sends a `PlacementStatusEvent` if the status changed. Its writes are few and close together:

| Site | Status | Meaning |
|---|---|---|
| 0x140381d19 | 1 | valid |
| 0x140381bc8 from 0x140381c60, 0x140381d9e | 3 | intersecting: the solver's flag at 0x1430f6ee1 is up, or `FUN_140394930` refused while the status still read valid |
| 0x140381ccb | 0xa | unsupported |
| 0x140381ce8 | 0xb | must snap |
| 0x140381d0d | 0xc | radius overlap, when `FUN_1403909a0` says no |
| 0x140381c3a | 0xd | timer |
| 0x140381c26, 0x140381bc8 | from a register | floating (2, with the flag at 0x1430f6ee0 set at 0x140381c78), outside the build area (7), others |

`FUN_14038ced0` handles wires (6, 8 and 2), and `FUN_140395221` writes 5, the water restriction. `PlaceCurrentReference` is `FUN_140398cb0` and needs reading in full to see which of these it reads for itself.

**The first plan, not taken:** place in red as a set of reasons, not one switch. Intercept the two tests, `FUN_140394930` and `FUN_1403909a0`, at their call sites to answer yes for the reasons turned on, and handle the build area and floating at the branches around 0x140381c03. If that leaves a stubborn case, overwriting the status after the solver returns (its two callers are `FUN_140bd5660` and `FUN_1403a1a40`) is the fallback, though the highlight would then need setting too. Wires are a separate case: leave them to the game at first.

**Done, place in red (2026-11-08):** two hooks, both checked to be `E8` calls to the function the Address Library names. The first is at solver+0x386b (0x140381f0b), a call on every path with an item, after the last status write and before the publish at 0x140381fef. There a status in `sPlaceInRedReasons` becomes Valid, so the published status, the menu and `PlacementStatusEvent` all see a good spot. The highlight was already chosen, so the outline stays red. The second is PlaceCurrentReference's own test, at +0x298. That test writes 7, 4 or 5 itself. It also refuses the item being placed while the solver's floating or intersecting flag is up. When it refuses for a reason in the list, the hook says yes. The default list is Floating, Intersecting, Unsupported, MustSnap and RadiusOverlap; OutsideBuildArea, TerrainOnly and Water can be added. Wires and the timer can't be.

| Run | bPlaceInRed | Status held | A pressed | Result |
|---|---|---|---|---|
| wq4 | 0 | 3 Intersecting | yes | `UIWorkshopModeItemPutDownFail`, nothing placed |
| wq4 | 0 | 10 Unsupported | yes | `UIWorkshopModeItemPutDownFail`, nothing placed |
| wq5 | 1 | 3, given as Valid | yes | the test said no, Intersecting, let through; placed FF00101B |
| wq5 | 1 | 10, given as Valid | yes | the test said yes; placed FF001025 |

Measured, from the game's placed event and its menu sounds. wq5 logged no put-down sound on success, though wq4 logged the fail sound, so the success sound goes another way. The placed event is the proof.

### Snapping and outlines (read)

| Setting | Value at | Default |
|---|---|---|
| `bWorkshopEnableGridBasedSnapping:Workshop` | 0x142edf7c0 | 0 |
| `fSnapVerticalUnits`, `fSnapRotationDegrees:Workshop` | 0x142edf370, 0x142edf3a0 | 32, 45 |
| `uWorkshopSnapTargetOnlyThreshold:Workshop` | 0x142edf070 | 75 |
| `bWorkshopShaderOutlineByDefault:Workshop` | 0x142edf148 | 1 |
| `bWorkshopForceGreenDefaultShader:Workshop` | 0x142edf130 | 0 |
| `fItemPlacementRadius:Workshop` | 0x142edf400 | 5000 |

Grid snap and outlines look like settings to flip at run time, if they're read live and not cached, which each needs testing. Object snap and ground snap have no setting. Both are branches in the solver, around 0x14037ed46 and 0x14037f570 (`DAT_1430f6ee9`) and the snap candidate search that uses the threshold (line 1002 of the decompile). They'll take a closer read at implementation.

**What the snap flags are:** the block at 0x1430f7700 is CommonLibF4's `Workshop::PlacementItemData`, the current item's (Address Library 4797261, `CurrentPlacementItemData`). So 0x1430f7780 is its `sinkDepth`, 0x1430f77b5 `clampUp`, 0x1430f77b6 `forwardCast`, 0x1430f77ba `isSet` and 0x1430f77bb `mustSnap`; 0x1430f7730 is the size of its `body` array and 0x1430f7748 the size of the array after it, the one compared with `uWorkshopSnapTargetOnlyThreshold`. The setting names come from the executable's own Setting objects: the solver also reads `fDropModeCastDist` (eight times), `fWorkshopSnapIntersectAdjust`, `fMaxPushAwayDistance` and `fPlayerOutsideBuildAreaTimerDuration`.

**Done, ground snap (2026-11-08):** the solver holds the item along the look ray (lookPos plus lookDir times the holding distance at 0x1430f76e4, plus two offsets), then drops it with one function, Address Library 2195553 (0x1403b9e30), called at solver+0xd98 before the snap search and at solver+0x2631 when nothing snapped and the item doesn't clamp up or cast forward. Both write the dropped position over the held one. `[Workshop] bGroundSnap=0` skips both calls in workshop mode and answers "not dropped", the game's own answer when nothing's under the item.

| Run | bGroundSnap | Hand | Item's origin above the player's feet | Status | Drops skipped |
|---|---|---|---|---|---|
| wq8 | 1 | 10 degrees up | 60 | 1 Valid | 0 |
| wq9 | 0 | 10 degrees up | 76 | 2 Floating | 128 |
| wq10 | 0 | 35 degrees up | 309 | 2 Floating | 130 |

Measured. With it off the item stays on the hand's ray. The game holds its middle there, not its origin, which is why a tall prefab's origin sits a little over 100 units below the ray. Floating items go down only with place in red letting `Floating` through, which its default list does.

**Done, object snap (2026-11-08):** the snap search runs only while the item's count at 0x1430f7748 is under `uWorkshopSnapTargetOnlyThreshold` (re/text.asm 0x14037f59d to the jae at 0x14037f5b2, which jumps to grid snap at 0x140380ce1), and nothing else reads that setting. `[Workshop] bObjectSnap=0` sets it to 0, kept out of `Fallout4Prefs.ini`, so the search never runs and grid snap, if on, still does; 1 puts back the value it had.

| Run | bObjectSnap | The second floor, once the first was down | Snap sound | Status |
|---|---|---|---|---|
| wq11 | 1 | jumped 256 units to the first's far edge, turned 180 degrees; snapped flag up | yes | 1 |
| wq12 | 0 | stayed where it was held, on the first; snapped flag down | no | 3 Intersecting |

Measured, from the game's snap sound, its snapped flag (0x1430f6ed0, set with the sound after 0x140380e58 and cleared at 0x140380bea) and the item's position.

**Done, grid snap and outlines (2026-11-08):** both are read live. `[Workshop] bGridSnap` and `bOutlines` go onto the two settings as each changes, through `hands::KeepOutOfPrefs`, so `Fallout4Prefs.ini` keeps the user's own values. The game reads grid snap in the solver (0x140380ce1) and the outline in seven places, among them the highlight's own function (0x1403c52a9), so nothing's cached. Run wq1: the wheel's Grid snap went 0 to 1 and Outlines 1 to 0, each in the config and the game setting at once.

### The look ray: where placement points (read)

`FUN_1403897f0` is `ContextData`'s constructor. It fills `lookPos` and `lookDir` by calling the player's virtual at +0x738 (`GetEyeVector`). It has 17 callers, including the per-frame solver and the place and scrap paths, so they all agree on where you're looking.

**The plan:** hook the constructor's 17 call sites with one template: call the original, then in workshop mode overwrite `lookPos` and `lookDir` (offsets 0 and 0xC) with the chosen controller's ray. In VR, pointing with the hand is the whole point of the change, and this moves placing, picking and scrapping together. Hooking the virtual itself would be one hook, but it'd also redirect everything else that asks for the player's eye ray while in workshop mode, such as activation and line of sight. `WorkshopModeEvent` says when workshop mode is on.

`Rays.cpp` already casts from a controller. `[Workshop] sPointer=right|left|head` makes it a setting.

**Done (2026-11-08):** the 17 call sites are hooked, each checked to be an `E8` call to the constructor, which is checked by its first bytes. The constructor's code matches CommonLibF4's `ContextData` field for field (`lookPos` at 0, `lookDir` at 0xC, `zAngle` at 0x18, the cell at 0x20, the worldspace at 0x28), which is the second source. With `sPointer` a hand, in workshop mode and for the player only, the hook writes `hands::WorldPointing`'s ray over the eye's. The default is `head`, the game's own ray.

| Run | sPointer | Hand | Item's bearing from the player | Ray's bearing | Contexts pointed |
|---|---|---|---|---|---|
| wq2 | right | 50 degrees right | 166 | 172 | 3,511 rising |
| wq2 | right | swung to 50 degrees left | -76 | -82 | 5,941 at the end |
| wq3 | head | 50 degrees right | 45 | the player's heading, 45 | 0 |

Measured. The item follows the hand's ray, a few degrees off it because the ray starts at the hand and not the player, and with `head` it stays ahead of the player whatever the hand does. The fake pose's ray points steeply down, so its bearing swings further than the pose's yaw; a real controller's laser should be gentler. In wq3 the item's position log looked as if it stopped after two lines: `shots/work/wsq.sh` prints a line only when it differs from the one before, and the item didn't move. `NGVR.log` has every line.

### Getting in and out (read and from `HANDOFF.md`)

`StartWorkshop` is 0x1403960a0, `RequestExitWorkshop` 0x140396770, `ToggleEditMode` 0x140395420. `StartWorkshop` pushes a "Workshop Input Layer". Today workshop mode needs the pad's Back button, which no VR control presses, and `WorkshopMenu` isn't on `sNoBackdropMenus`, so the world's hidden behind its backdrop. Both are known gaps.

**The plan:** the quick menu gets an entry that calls `StartWorkshop` on the nearest workshop (`FindNearestValidWorkshop` is 0x140385720) or exits, so it needs no spare button. `sLeftMenu`-style binding of `Back` stays available.

**Done, from the wheel (2026-11-08):** the quick menu's Workshop section says Enter workshop near a workshop, calling `StartWorkshop` on `FindNearestValidWorkshop`'s answer, and Leave workshop in workshop mode, calling `RequestExitWorkshop`. In workshop mode the wheel shows `[Quick] sWorkshopSections` instead of `sSections`. Run wq1: entered on 000250FE, the wheel opened in workshop mode, and Leave ended it.

**Done, the world in view (2026-11-06):** `WorkshopMenu` is in `[UI] sWorldMenus`, not `sNoBackdropMenus` as planned. As a world menu it brings no panel, so the laser's mouse mode stays off and the controllers stay a gamepad, which is what builds (the mouse mode's E only works the lists). Its bars go on the overlay with the HUD. Run wr1, with the repo's defaults and nothing else changed: the help box on entry comes up on the panel and the first A closes it, three more go down Structures, Wood and Prefabs, and two build, each with the game's placed event. In the stills the preview and what's built stand in the stereo world, and the top bar, the item's name and costs, the path and the button hints read clearly on the overlay. The other route, a panel with no backdrop, would need a new setting to keep the mouse mode off; it isn't needed.

**Not settled, getting in:** the console's `StartWorkshop` works from anywhere in Sanctuary. Activating the workbench from the console (`250FE.activate player`) started nothing, with Sanctuary unowned (wb1) and with its `WorkshopPlayerOwned` actor value (33C) set to 1 (wb2). A test game from `coc` hasn't been through the quest that gives Sanctuary, so this doesn't show whether pointing at the workbench and pressing A enters workshop mode in a real save. That's the user's check in the headset. A control to enter from anywhere is the user's choice too: every VR control already has a job (the left grip is VATS, the stick clicks sneak, sprint and recentre, the left menu pauses), and `Back`, the game's own hold-to-enter, toggles third person on a tap.

## The design

### The quick menu

A wheel in the room, in reach of the hand, like PALM: click the right stick, or another control chosen in the INI, then point and click with the laser. Used in workshop mode only at first. Its entries:

| Entry | Kind | Default | Setting |
|---|---|---|---|
| Place in red | on or off | on | `bPlaceInRed` |
| Ground snap | on or off | on | `bGroundSnap` |
| Object snap | on or off | off | `bObjectSnap` |
| Grid snap | on or off | off | `bGridSnap` |
| Outlines | on or off | on | `bOutlines` |
| Slow time | on or off | off | `bSlowTime`, `fBuildTimescale` |
| Rotate step | cycle | 15 degrees | `sRotateSteps` |
| Move step | cycle | none | `sMoveSteps` |
| Exit or enter workshop | action | | |

The defaults follow the user's `PlaceInRedVR.toml`, except that the two step cycles and slow time are new here. All live under a new `[Workshop]` section, along with `bNoObjectLimit`, `sPointer` and `sMenuButton`, per the rule that everything's configurable. What's flipped in the wheel lasts for the session and, with `bRememberMenu=1`, is written to a small separate file so the INI's documented defaults stay untouched.

Later entries could include the rest of `place.ini`'s ideas (scale, moving by steps). `[dangerous] deleteEnabled` and the `duplicate` cheat stay out at first.

### How to draw it

**As built:** the wheel is drawn with ImGui into the settings menu's picture, which is the route NGVR's settings menu had already taken, so routes 1 and 2 below weren't needed. See `HANDOFF.md`, the quick menu.

Three routes, with a recommendation:

1. **NGVR's own quad and text, drawn in `Panel`'s pass.** Needs a small font atlas (an open font through stb_truetype, which is public domain) and a shader. It needs no game UI, works in any game state and is entirely ours to style. **Recommended.** A settings menu is planned for phase 8 and could use the same code.
2. **A Scaleform movie through the game's own UI.** Looks native, but it needs an SWF authored with tools of its own, and the UI pipeline here has already been the awkward part.
3. **Porting PALM.** It's GPL-3.0, so that would be allowed with attribution, but it's built on RPS UI, which needs FO4VR. Only the design carries over: where it sits, click to open, point to select.

### Controls in workshop mode

NGVR presents the controllers as a gamepad, so the game's workshop pad controls arrive already: A accepts, B cancels, and so on. Three things need more, all as settings:

- **Rotating. Done (wq14 to wq20).** The game rotates on the pad's triggers, not its shoulder buttons. `WorkshopMenu`'s handler (re/text.asm 0x140b2c267 to 0x140b2c320) calls the rotate, 0x1403a1f80, with the direction and the event's value. That value is how far the trigger is pressed. The turn goes into 0x1430f6efc, which is added to the facing the solver gives, and it stays after the trigger is let go (wq17). With a full trigger every facing seen was a multiple of 5, which fits the value times `fItemRotationSpeed` (5) added each frame; that's inferred, not read. 0x1403a1a80 zeroes the angle (at 0x1403a1b6b), and the solver calls it at its start when 0x1430f6ee3 is set. What sets that flag hasn't been read. `bStickRotates` (default 0) turns the stick's x into those trigger values while something's held, so a stick pushed further rotates faster. It also stops the snap turn and smooth turn while it does. `bStickRotatesReversed` (default 0) swaps the direction. The shoulder buttons do nothing in workshop mode (wq14). Twisting the hand while holding the grip is still an idea.
- **Distance.** The right stick up and down moves the object along the ray. What `fWorkshopForwardCastMaxXYBound` allows needs checking.
- **Snap turn and locomotion.** Done for rotating: the stick doesn't turn the player while it's rotating something held, and turns them as ever with nothing held.

The facing below is the item's angle z, the engine's heading, clockwise from north. Each tap was 0.1 s. wq15's 2 s holds looked like the right trigger turned clockwise, but the angle went round more than once between the half-second samples, so the short taps are the ones to read.

| Run | Input | Facing before | After | Measured |
|---|---|---|---|---|
| wq18, `bStickRotates=1` | stick right 0.3 | 45.0 | 36.3 | -8.7 |
| wq18 | right trigger, full | 36.3 | -13.7 | -50.0 |
| wq18 | left trigger, full | -13.7 | 46.3 | +60.0 |
| wq18 | stick left 0.3 | 46.3 | 54.3 | +8.0 |
| wq19, `bStickRotatesReversed=1` | stick right 0.3 | 45.0 | 53.7 | +8.7 |
| wq19 | right trigger, full | 53.7 | 13.7 | -40.0 |
| wq17, `bStickRotates=1` | stick right 0.5 for 0.6 s | 45.0 | -101.9, held for 5 s after | |
| wq20, `bStickRotates=0`, the control | stick right 0.9 for 0.3 s | 45.0 | 90.0 | +45.0, the player's 45-degree snap turn: the hand's bearing 45 to 90, the item carried round with the view |

So the right trigger, and stick right, turn the item anticlockwise seen from above: the side nearest you goes right. A full trigger turns it 400 to 600 degrees a second. That's inferred from the two 0.1 s taps; the frame rate moves it. wq16 pushed the stick right and then left for 2 s each. The facing ended at 45.0 again, because the two pushes cancelled. The player's heading stayed at 45 through every run with `bStickRotates=1`.

### Other points to settle while building

- The HUD's budget meter and prompts are on the hands, so the workshop's widgets need looking at in that layout.
- Outlines are the first thing to check on real objects with the z-prepass off, since the highlight relies on depth tests that have just changed.
- Sim Settlements 2 is item 35 on `/home/callum/fo4-vr-plus/WISHLIST.md`. It builds through Papyrus and its own framework, so `bNoObjectLimit` should reach it, but nothing here's been tried with it.

## Licences

RobCo PALM is GPL-3.0, so it can be read and ported with attribution, though there's little to port. Place in Red VR and Place Everywhere: no licence checked, so no code from them. The switches they offer are ideas, not code, and every address above was found in the flat game independently.

## Steps

Each is small enough to test by itself with the fake-input harness.

1. `bNoObjectLimit`. Done: an item the game refused goes down, with the meter empty (the table above).
2. Entering and leaving. The world in view is done (`WorkshopMenu` a world menu, above). Left for the user: whether the workbench enters workshop mode in a real save, and which control, if any, enters it from anywhere.
3. Done (wq2, wq3). The look ray. Test: the placement reference's position from a known fake controller pose, predicted against measured, with the head turned the other way as the control.
4. Done (wq4, wq5). Place in red, one reason at a time, reading the status byte and the highlight. Test: an item inside a wall and one outside the build area, on and off.
5. Done: grid snap and outlines (wq1), ground snap (wq8 to wq10), object snap (wq11, wq12). Snap and outline switches, the same way.
6. The wheel. Done for what exists: entering, leaving, grid snap, outlines (wq1).
7. Rotation on the stick, keeping it from turning the player: done (wq14 to wq20). Distance on the stick is left.
8. The user's check in the headset, then Sim Settlements 2.

Steps 1 to 5 can reach a working setup, driven by the INI, before the wheel exists. That's useful in itself, since it's already what FO4VR offers.

## What could go wrong

- **Place in red has more paths than the table shows.** `PlaceCurrentReference` may repeat some tests, and the game may refuse at more than one layer. Likely, and manageable: `FUN_140398cb0` is the next thing to read.
- **Settings read once.** If grid snap or outlines are cached, they need a call or a patch, not a write.
- **Objects off the navmesh or out of bounds.** Placing in red can put settlers' furniture somewhere they can't reach. It's what the user's asking for, and FO4VR's setup has the same trade.
- **Saves.** The objects placed are ordinary references, so saves stay loadable with NGVR removed, but things placed in red stay where they are. `bNoObjectLimit` stores nothing.
