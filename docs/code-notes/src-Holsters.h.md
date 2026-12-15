# Comments from src/Holsters.h

Every comment taken out of `src/Holsters.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Holsters.h - [Holsters]: weapons put away on your body and drawn from it by hand (HolstersLogic.h; VirtualHolsters' design).

**Line 9**, before `void Update();`:

The camera's update, on the game's thread: the gun hand against the slots, the button's press, the equip.

**Line 11**, before `bool OwnsButton(int a_side, unsigned a_bit);`:

Whether a_side's holster button is the holsters' and not the game's: from a press begun in a slot that acts, to its let-go.

**Line 13**, before `bool AtSlotThatActs(int a_side);`:

Whether a_side's hand is in a slot that would act on a press now (Throw leaves such a press alone).

**Line 15**, before `void ShowOnBody(RE::NiAVObject* a_third, const body::Anchors& a_bones);`:

[Holsters] bShow, Body.cpp's update on the render thread, the body posed for this frame: each full slot's weapon put on a_third
(the body's root) at its slot, from a_bones (the bones as drawn now). Only here are those copies attached and detached.

**Line 18**, before `void HideOnBody();`:

The same thread, the body not shown this frame (another camera, power armor without it): those copies are hidden.

**Line 20**, before `bool IsBodyCopy(const RE::NiAVObject* a_object);`:

Whether a_object is one of those copies of a weapon's model (named as the model is). Any thread.

**Line 22**, before `struct Shown`:

[Holsters] iShowSlots: the slots to draw now, as Update found them: each one's middle from the player's feet in the game's units,
its radius in centimetres, and whether a press there would act. Any thread.

**Line 30**, after `bool  square = false;`: [Holsters] bZones: a square, not a ring
