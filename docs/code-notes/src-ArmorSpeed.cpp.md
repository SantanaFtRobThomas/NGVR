# Comments from src/ArmorSpeed.cpp

Every comment taken out of `src/ArmorSpeed.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 11**, before `namespace ngvr::armorspeed`:

[Camera] fPowerArmorTransitionSpeed. The way into and out of power armor is the player's furniture animation, played in camera
state 9 (furniture): 3.1 s in and 3.0 s out in the harness from the press (pxs0, pxs2, pat1), 8.4 s and 3.4 s in the user's log with
the walk up. Speeding only the player's animation (TESObjectREFR::UpdateAnimation's delta, pat4 and pat8) left both at 3.1 s and
3.0 s, so it's not the player's clock that times them. The game's whole clock does: at 8 (sgtm 8, pxs1, pxs3) they took 0.74 s and
1.05 s. So while it lasts the game's time multiplier (BSTimer::SetGlobalTimeMultiplier, what sgtm sets) is this, and the same game
time passes as ever, in less of yours: the world runs fast for that moment. It starts only when the camera's in state 9 in a power
armor frame (its base has the keyword FurnitureTypePowerArmor, Fallout4.esm 0x3430B, on 52 FURN records; chairs and benches don't),
being entered or occupied, and only with the multiplier and its target both at 1, so never in VATS or another slow time. It ends,
back to 1, when the state does, after kMaxSeconds of real time whatever happens (not to start again until the state is over), or if
anything else changed the multiplier meanwhile (then it's left as that set it).
[Camera] fSitTransitionSpeed does the same for a seat, with bFadeIntoSitting, while the way into or out of it is behind the black
(Camera.cpp's SeatWayInBlack): the user's play test of 4 December, "if fadeIntoSitting is active, increase the animation speed by 150%".
The way in was 3.8 s from the press to seated at Power Noodles (12:23:02.1 to 05.9 in the user's log).
[Camera] bSitSpeedAnimationOnly (on): a seat's way is the player's own animation, so the player's animation delta alone at 2.5 takes
it as fast as the clock did, 1.39 s in and 0.85 s out (sat0, as sit6 with the clock; sit7 at 1: 3.45 s and 2.11 s), with the clock,
voices and the world as ever (the user's play test of 5 December: voice lines sped up).

**Line 36**, after `bool g_seat = false;`: the faster clock is a seat's (fSitTransitionSpeed), not the armor's

**Line 41**, before `using UpdateAnimation_t = void(RE::TESObjectREFR*, float);`:

[Camera] bSitSpeedAnimationOnly: fSitTransitionSpeed speeds the player's animation, not the game's clock, so voices and the
world keep their speed (the user's play test of 5 December: "voice lines speed up ... can you speed up the animation without
speeding up the time clock?"). The player's TESObjectREFR::UpdateAnimation (slot 0x9F) with its delta multiplied: the way
into a seat is the player's own furniture animation, where power armor's is timed by the frame's (pat4, pat8).

**Line 53**, before `std::atomic<float> g_drawSpeed{ 1.0f };`:

[Hands] fEquipAnimationSpeed: a draw's own factor, with the seat's (they multiply), from DrawFaster(true) till DrawFaster(false)
or kDrawMaxSeconds of real time, whichever is first.

**Line 105**, before `for (const auto* handle : { &middle->currentFurniture, &middle->occupiedFurniture }) {`:

The way in has the frame as the furniture being entered (currentFurniture), the way out as the one occupied.

**Line 146**, before `std::atomic<bool> g_way{ false };`:

[Camera] fPowerArmorFadeSeconds: when the way in or out was last seen (camera state 9 in a power armor frame), and since when.

**Line 149**, before `std::atomic<std::int64_t> g_heldSince{ 0 }, g_holdFade{ 0 };`:

[Camera] fPowerArmorFadeHoldSeconds: since when Activate's been held in the armor (0 = it isn't), and when the hold's fade began (0 = none).

**Line 151**, after `bool g_holdLatched = false;`: this press has started its fade: not again until it's let go

**Line 152**, after `std::atomic<float> g_lastHold{ -1 };`: how long the last press was held, once let go; -1 while it's held

**Line 162**, after `if (g_way) return static_cast<float>(std::clamp(Seconds(now - g_wayStart) / fade, 0.0, 1.0));`: out to black as it starts

**Line 166**, before `const double after = Seconds(now - end) - fade * 0.5;`:

Black a moment more as the view lets go and settles where the body now is, then back in.

**Line 174**, before `const float seat = SeatFadeAlpha();`:

[Camera] bFadeIntoSitting: a seat's fade (Camera.cpp) and the armor's, whichever is blacker.

**Line 194**, before `const float seatSpeed = GetSettings().sitTransitionSpeed;`:

[Camera] fSitTransitionSpeed: a seat's way in or out, behind bFadeIntoSitting's black.

**Line 197**, before `const bool animationOnly = GetSettings().sitSpeedAnimationOnly;`:

[Camera] bSitSpeedAnimationOnly: the seat's way faster by the player's animation alone; the clock left to the armor.

**Line 200**, after `if (animationOnly && seatWayAny) HookUpdateAnimation(RE::PlayerCharacter::GetSingleton());`: only once a seat's way needs it

**Line 220**, before `if (GetSettings().powerArmorFadeSeconds > 0) {`:

[Camera] fPowerArmorFadeSeconds: the way in or out, whatever its speed.

**Line 223**, before `const float holdFor = GetSettings().powerArmorFadeHold;`:

fPowerArmorFadeHoldSeconds: a hold of Activate in the armor starts the fade before the way out's camera does. Once a press.

**Line 232**, before `static RE::Setting* const s_exitDelay = RE::GetINISetting("fPowerArmorExitDelay:Controls");`:

Let go before the game's own hold was up, there's no way out: back at once. After it, the way out is coming.
