# Comments from tests/ThrowTests.cpp

Every comment taken out of `tests/ThrowTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ThrowLogic.h"`:

ThrowTests.cpp - a throwable by hand: summoned behind the back, the pin pulled by the other hand, cooked, thrown or put back.

**Line 28**, after `const Back b;`: over the shoulder (the user's choice, 2026-11-24)

**Line 35**, after `CHECK(!AtBack(31, -26, -34, b));`: the user's reach of 18:59:43, behind the hip

**Line 45**, before `CHECK(!Update(st, Reaching(true), s).summon);`:

Held from the start: not a press.

**Line 49**, before `CHECK(!Update(st, Reaching(true, false), s).summon);`:

Pressed in front, then moved behind still held: nothing.

**Line 53**, before `CHECK(Update(st, Reaching(true), s).summon);`:

Pressed behind the back: it comes into the hand.

**Line 68**, before `Update(st, Reaching(false), s);`:

A hand already holding something doesn't take one.

**Line 81**, before `Input in = Reaching(true, false);`:

Moving it about, held, does nothing.

**Line 97**, before `in.offGrip = true;`:

The off-hand's grab too far off doesn't take it.

**Line 104**, before `in.offGrip = true;`:

Near: taken.

**Line 109**, before `in.offDistanceCm = 12;`:

Let go before pulling it far enough: back to held, the pin in.

**Line 116**, before `in.onGrip = false;`:

Let go of the throwable now: it goes back.

**Line 136**, before `in.offGrip = false;`:

A swing: the fastest frame leaves, whole past fullSpeed.

**Line 152**, before `void LitByTheFlame()`:

[Throw] fLightReachCm: the lighter's flame at the rag lights it with no grab of the off hand's, held or mid-pull alike.

**Line 167**, before `CHECK(!Update(st, in, s).pin);`:

Lit again while it burns: nothing more.

**Line 169**, before `State st2;`:

Let go before it's lit: back to the inventory, as before.

**Line 224**, before `s.minCookSeconds = 2.0f;`:

With a minimum, a short fuse burns that long in the hand.

**Line 247**, before `void PinlessArmedAtOnce()`:

A mine, a knife or a dart ([Throw] bMinesWithoutPin, bThrownWeaponsWithoutPin): armed as it comes into the hand, no pin, no cooking
however long it's held; let go in front it's thrown, let go behind the back it goes back.

**Line 255**, after `in.fuse = 0;`: Throw.cpp gives a pinless one no fuse to cook

**Line 266**, before `in.dt = 0.011f;`:

Swung and let go in front: thrown, no cooking to take off.

**Line 274**, before `in.atBack = true;`:

Taken again and let go behind the back: put back, nothing thrown.

**Line 282**, before `Input pinned = Reaching(false);`:

With a pin, let go behind the back after it's out is a throw as before.

**Line 291**, before `void ShortFusesStartAtTheThrow()`:

[Throw] fCookFrom 2: the short fuses of the user's weapon test of 12 December start at the throw, held as long as you like.

**Line 318**, before `void AKnifeByItsHandle()`:

[Throw] fKnifeHoldFromBack: the two knives' boxes as the game read them (tbk3, tbk4), and other throwables' (tbc1, tbc6).

**Line 337**, before `CHECK(Near(Ease(0, 3), 0.1f));`:

Ease: a tenth at rest, whole at fullSpeed.

**Line 341**, before `Settings s;`:

Past maxSpeed is a glitch: nothing.

**Line 346**, before `Push(h, { 0, 5, 0 });`:

A glitch frame among a swing's: the fastest of the others.

**Line 350**, before `h = {};`:

The history keeps the last eight.

**Line 359**, before `const Vec off = OffSurface({ 4, 0, -9 }, { 0, 0, 1 }, 1.0f / 3, 0.5f);`:

Back off the floor: what went into it at a third, what went along it at the half; going away from it, as it was.
