# Comments from src/Holotape.h

Every comment taken out of `src/Holotape.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 10**, before `namespace ngvr::holotape`:

[Pipboy] bHideFlyingTape: a holotape played from the world. The flat game's first-person animation brings the tape into the Pip-Boy's
deck from where its right hand would be; NGVR's hands are where yours are, so the tape flew through the air to the deck from there.
[Pipboy] bTapeInHand: a holotape lying in the world taken in the hand without the Pip-Boy by its grip, and played as it's brought to the
deck (the user's play test of 2026-11-22c, item 13: "It would be nice if you picked them up and brought them close to the pip-boy").
Holotapes aren't loose things the grab can hold: their references have no physics.

**Line 17**, before `void Update();`:

Main thread, each frame after the camera's update: the tape hidden while it's further from the deck than [Pipboy] fTapeShowCm; with
bTapeInHand, the grip against the tapes near the hand, the held tape against the deck.

**Line 20**, before `bool OwnsGrip(int a_side);`:

Whether a_side's grip is the tape's, so Input.cpp keeps it from the game: claimed ahead while the palm's within reach of a tape,
and from a press begun so to its let-go.

**Line 23**, before `RE::TESObjectREFR* Lit(int a_side);`:

[Pipboy] bTapeLit: the tape a press of a_side's grip would take now, for [Grab]'s highlight to light; null for none. Update thread.

**Line 25**, before `bool Marked(int a_side, math::Vec3& a_world);`:

The same tape's middle in the world, for [Grab] bMarker's dot; false for none. Any thread.

**Line 27**, before `float SinceLoad(std::int64_t& a_load);`:

Seconds since bTapeInHand last started the game's load of a tape into the Pip-Boy, and that load's stamp (the same till the next);
-1 and 0 for none yet. Any thread.

**Line 30**, before `void PoseDeck();`:

[Pipboy] bTapeDeckOpens: the deck's lid and flap, and the tape sliding in, as Update last had them, put on at the world's render
after the arms are posed (the game's animation sets them after Update). Render thread.

**Line 33**, before `std::string DescribePipboyModels();`:

[Debug] bWherePipboyModels: for an F10's where line, each Pip-Boy mesh of the first person's model and the body's: drawn or hidden,
its fade, its shader's alpha and its fade node's fade; and the shapes bTapeDeckHideLowPipboy holds. The thread that draws the world.
