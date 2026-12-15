# Comments from src/NudgeAxes.cpp

Every comment taken out of `src/NudgeAxes.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 23**, before `math::Vec3 from{};`:

The game's world to tracking space as the last frame had it, end by end, so the beams sit on what's held as it's drawn.

**Line 39**, before `constexpr float kColours[3][4]{ { 1.0f, 0.25f, 0.2f, 0.9f }, { 0.25f, 0.95f, 0.3f, 0.9f }, { 0.3f, 0.5f, 1.0f, 0.9f } };`:

X red, Y green, Z blue, as the wheel's buttons are tinted.

**Line 46**, before `const float half = math::Length(math::Sub(from, eyePos)) * std::tan(math::Rad(s.workshopNudgeAxisWidthDegrees) * 0.5f);`:

As wide as fNudgeAxisWidthDegrees at what's held, however far off: a laser's width there is under a pixel.

**Line 61**, before `if (s.workshopPointerBeamAtHand && s.workshopPointerHand >= 0) {`:

[Workshop] bPointerBeamAtHand: along the hand's line as it is now, not the line the game was handed, which fSmoothSeconds eases
and so trails a moving hand (the user's play test, 2026-11-12, F10 125815), as far out as the game's pick ends. Its start alone
wasn't enough: a turning hand barely moves the line's start, and the beam's end, on the eased line, still swung behind (bpa1).
Its own ray along that line, as the laser sight casts one from the muzzle: the eased line's length, put on the hand's line,
ran through walls and the ground the hand's line met sooner, and stopped short in the air where it met later (the user's play
test, 2026-11-13: "doesn't interact with the world"). Cast once a frame, for the left eye, and the right eye takes the same.

**Line 97**, before `blit::GlowLook look;`:

[Workshop] bPointerBeamDepth: hidden where the eye's depth has something in front of it, the hand that holds it or what it
passes behind, as the laser sight is: drawn over all, it crossed the fingers (the user's F10 of 17:10:53). Solid all through, as
DrawSolid draws it.

**Line 111**, before `const float half = math::Length(math::Sub(to, eyePos)) * std::tan(math::Rad(s.workshopPointerBeamDotDegrees) * 0.5f);`:

And a dot where it ends, as wide as fPointerBeamDotDegrees from the eye, so the end shows however far off it is.
