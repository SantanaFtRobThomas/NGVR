# Comments from src/Holotape.cpp

Every comment taken out of `src/Holotape.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 30**, before `namespace ngvr::holotape`:

The tape is the first-person tree's 'TapREF' (its shape 'TapREF_mesh:0'), a child of the Pip-Boy's 'TapeDeck01': as a holotape on the
test cell's desk was played, 0.5 s into the animation it was at (-21.9 -22.7 -13.3) from the deck, 34 units (hft1); the stills had it in
the air below the view (hst1, 13.5 to 14.5 s), nowhere near either hand. Its place in the deck's axes is the whole of its flight, so
how far that is from the deck says whether it's in.

**Line 41**, after `bool  g_hidden = false;`: this hid the tape and hasn't shown it again

**Line 42**, after `float g_heldUnits = -1;`: the held tape's middle from the deck, units, this frame; -1 with none held

**Line 44**, before `struct DeckState`:

[Pipboy] bTapeDeckOpens: the deck's lid ('TapeDeckLid') and its flap ('TapeDeck02', both under 'TapeDeck01') as the game's load
has them open: it lifts the lid 0.8 units and swings the flap 18 degrees 0.95 to 1.1 s into its animation, a second after the
tape went in by the hand, and shuts them at 2.05 to 2.2 s; its tape ('TapREF') slides in from 5.1 units along the deck's y to its
seat at 1.5 to 1.65 s, and rests at (-0.05 1.94 0.01) after 4.1 s (hdk2, hdk3, the test cell desk's tape). Measured on the
game's own Pip-Boy.

**Line 51**, after `float                                 open = 0;`: 0 shut to 1 open, as NGVR has it

**Line 52**, after `bool                                  inserting = false;`: a tape went in: the slide, then the lid shut, then held till the game's done

**Line 53**, after `bool                                  snapping = false;`: [Pipboy] bTapeSnaps: that insert began with the held copy's snap to the mouth

**Line 54**, after `bool                                  snapEnded = false;`: and the copy's been taken off the hand

**Line 57**, after `bool                                  posed = false;`: NGVR set the lid and flap last frame

**Line 58**, after `RE::NiTransform                       lidRest, flapRest;`: as the game had them before NGVR moved them

**Line 62**, before `struct Snap`:

[Pipboy] bTapeSnaps: the held tape's copy, out of the hand's keeping, on its way into the deck's mouth. Handed over on the update
thread as it goes in; posed on the render thread (PoseDeck), from where it was to the deck's own tape at the mouth, then hidden;
taken off the hand on the update thread once it's there (EndSnap).

**Line 70**, after `hands::Xform                          from, to;`: on the deck tape's parent's frame

**Line 83**, before `bool OwnMiddle(RE::NiAVObject* a_object, math::Vec3& a_middle, float& a_half, math::Vec3& a_size, bool& a_points)`:

The middle of every shape's points under a_object (those on the CPU, not skinned, not culled under it) on its own axes, and half
its box's diagonal; with none, its bounds' sphere. False if neither is known.

**Line 122**, before `struct DeckOut`:

What PoseDeck puts on the deck at the world's render, after the arms are posed: the game's animation sets the deck's parts each
frame after the camera's update, so set there they never showed (hdv1: the open deck's stills the same as the shut).

**Line 132**, before `struct Held`:

[Pipboy] bTapeInHand. The tape stays where it was in the world while it's held: only its 3D is hidden and a copy of it shown in
the palm, so it's always either there or, once it's in the deck, the player's, taken as the activate button takes it.

**Line 137**, after `RE::NiPointer<RE::NiAVObject>    world;`: the reference's own 3D, hidden while held

**Line 138**, after `RE::NiPointer<RE::NiAVObject>    copy;`: in the hand, on its first-person bone

**Line 139**, after `float                            nearest = 0;`: the held tape's nearest to the deck, units

**Line 144**, after `RE::NiPointer<RE::TESObjectREFR>& g_ready = Forever<RE::NiPointer<RE::TESObjectREFR>>();`: the tape a press would take now

**Line 146**, before `std::mutex                        g_litMutex;`:

[Pipboy] bTapeLit: the tape a press would take, the hand whose press it is (-1 for none) and its middle, for [Grab]'s highlight
(on the update thread) and its marker (read on the render thread).

**Line 153**, before `std::mutex                            g_checkMutex;`:

[Pipboy] bTapePlays' read back: the tape put in the deck, and when to log whether the game plays it.

**Line 157**, before `std::atomic<std::int64_t>             g_loadStarted{ 0 };`:

The last load into the Pip-Boy NGVR started, as steady_clock ticks; 0 for none. For [Pipboy] bTapeHoldsPipboy in Hands.cpp.

**Line 190**, before `bool Palm(int a_side, m::Vec3& a_at)`:

The palm's middle, where the grab seats what it holds: [Grab] fPalm along the hand, fSeatUnits the way the palm faces.

**Line 206**, before `bool Drawn(RE::NiNode* a_bone, int a_side, const m::Vec3& a_inTree, m::Vec3& a_at)`:

A place in the first-person tree where NGVR draws it. The tree's world is the game's animation pose in its own space, near the
origin (hft1's LArm_Hand at -23 32 98), not the world: the deck read from it was 28 m from the head (tih2). So the place is
taken in a_bone's frame and put on a_side's drawn hand. False without either.

**Line 217**, before `int DeckHand()`:

The hand whose arm has the tape deck. [Pipboy] bTapeDeckWhereSeen: the left, where the model is whatever hand the gun's in; iHand and
bHandSwaps move only the wrist mode's screen. By them, left-handed, the deck was at the bare right wrist and the right hand was
refused a tape (lhtL, lhtN, batch-2277).

**Line 226**, before `bool DeckAt(m::Vec3& a_at)`:

The Pip-Boy's tape deck where NGVR draws it: it rides the left forearm ('TapeDeck01' under LArm_ForeArm3), taken from the left
hand bone onto the hand with the Pip-Boy.

**Line 242**, before `RE::TESObjectREFR* NearestTape(const m::Vec3& a_at, float a_radius, float& a_distance)`:

The nearest holotape to a_at within a_radius units, by its 3D's middle.

**Line 261**, before `bool PullLine(int a_side, const m::Vec3& a_palm, m::Vec3& a_from, m::Vec3& a_along)`:

The line a_side's hand points along as [Grab]'s pull has it: out of the palm with sPullFrom=palm (turned fPullPalmTiltDegrees
toward the fingertips), else along the controller. False if the hand isn't known.

**Line 278**, after `float              units = 0;`: from the line's start to the tape's middle

**Line 279**, after `float              off = 0;`: its middle off the line, units

**Line 280**, after `float              degrees = 0;`: off the line, seen from the start

**Line 281**, after `bool               blocked = false;`: something solid between

**Line 284**, before `Pointed PointedTape(int a_side, const m::Vec3& a_palm, bool a_any = false)`:

[Pipboy] bTapePull: the holotape a_side's hand points at, as [Grab]'s pull finds a loose thing: within fPullReachUnits, and
fPullDegrees or fPullRadiusUnits of the line, the nearest the line; blocked if a ray to it stops short of it. With a_any, the
nearest the line within twice those, for the log of a press that took nothing.

**Line 319**, after `Pointed g_readyPointed;`: with bTapePull, g_ready when it was found by pointing

**Line 321**, before `void SayWhyNot(int a_side, const m::Vec3& a_palm, const char* a_because)`:

Why a press of a_side's grip took no tape, if a tape was near the palm or near its line: for the log, so a play test's "it
can't be taken" has its cause (the user's 2026-11-23 13:55 presses at the test cell's desk logged nothing).

**Line 337**, before `bool FromHead(const Frame& a_frame, const m::Vec3& a_world, m::Vec3& a_out)`:

a_world from the head in the head's axes (right, up, back), metres, as sFakeInput's RA places a hand; false if not known.

**Line 382**, before `const auto& s = GetSettings();`:

Turned as it lay against the hand as it is, its middle in the palm, its size kept.

**Line 399**, before `void Insert(float a_units)`:

In the deck: the tape put back where it was and taken by the player as the activate button takes it (so a quest's script on
it runs), then the game's own load of it into the Pip-Boy, which plays it.

**Line 406**, before `const bool snaps = GetSettings().pipboyTapeDeckOpens && GetSettings().pipboyTapeSnaps && g_held.copy;`:

[Pipboy] bTapeSnaps: the copy's left on the hand for PoseDeck to take into the deck's mouth.

**Line 416**, after `if (GetSettings().pipboyTapeDeckOpens) {`: [Pipboy] bTapeDeckOpens: it slides in, then the lid shuts (DeckUpdate)

**Line 437**, before `static REL::Relocation<void (*)(RE::PlayerCharacter*, RE::BGSNote*)> stop{ REL::ID{ 2233209 } };`:

As the game's own Play button does it (its handler, 0x140de01d0 on 1.11.240): the tape playing now stopped
(StopHolotape, 0x140d773c0), this one made the player's (PlayerCharacter +0xA40), then the deck's animation. Its
"holotapeLoaded" event plays the player's tape (HolotapeLoadedHandler: PlayHolotape with none given takes +0xA40), so
with nothing set there, the tape went in and nothing played (the play test of 2026-11-25, item 53).

**Line 461**, after `const int side = 1 - DeckHand();`: the hand without the Pip-Boy

**Line 477**, before `if (g_held.ref) {`:

Held: the copy against the deck; a let-go anywhere else puts it back.

**Line 503**, before `if (now >= g_scanAt) {`:

Ready: a tape a press would take, looked for every 0.1 s round the palm. Not with a weapon out, the grab holding or about to
hold something, nor at a holster that acts.
With bTapePull, or else one the hand points at, as [Grab]'s pull points.

**Line 540**, before `{`:

The Pip-Boy's own hand can't bring a tape to its own wrist: a press of it near a tape or at one is only logged.

**Line 553**, before `{`:

bTapePlays' read back: 6 s after a tape went in, whether the game plays it, read on the task's thread as the game's own are.

**Line 569**, before `if (s.pipboyTapeLog && palmOk && now >= g_logAt) {`:

[Pipboy] bTapeLog: the nearest tape within 2 m each second, for placing the harness's hand on it.

**Line 618**, before `RE::NiTransform Blend(const RE::NiTransform& a_a, const RE::NiTransform& a_b, float a_f)`:

a to b by a_f: the place along the line, the turn by its rows' blend made a rotation again (the deck's turns are under 20 degrees)

**Line 655**, before `bool DeckUpdate(RE::NiAVObject* a_fp, RE::NiAVObject* a_tape)`:

[Pipboy] bTapeDeckOpens: the lid and flap open as the held tape nears the deck, the tape slides in once it's in, the lid shuts.
Each frame after the game's animation, as the arms are posed. True while it has the tape ('TapREF') in its hands, so
bHideFlyingTape leaves it be.

**Line 687**, before `const float snap = g_deck.snapping ? s.pipboyTapeSnapSeconds : 0.0f;`:

[Pipboy] bTapeSnaps: first the held copy into the mouth (PoseDeck), the deck's own tape waiting there; the copy's taken
off the hand once it's in.

**Line 706**, before `std::int64_t load = 0;`:

Held till the game's animation is over, as it would open and shut the lid again and fly its tape in: its load started
after this insert and not fTapeDeckHoldSeconds ago; or, with no load seen a second on, once shut.

**Line 719**, before `const bool want = s.pipboyTapeDeckHeldOpen || (s.pipboyTapeDeckOpens && g_heldUnits >= 0 && g_heldUnits <= s.pipboyTapeDeckOpenCm * UnitsPerCm());`:

Open while the held tape's within fTapeDeckOpenCm of the deck, over fTapeDeckSeconds; shut again as it leaves.
[Pipboy] bTapeDeckHeldOpen (dev): open always, to look at it.

**Line 730**, after `if (!g_deck.posed) {`: the game's own pose, put back when NGVR's done

**Line 743**, before `std::vector<RE::NiPointer<RE::NiAVObject>> g_lowHidden;`:

[Pipboy] bTapeDeckHideLowPipboy: with [Body] bArms the body's own low Pip-Boy ('PipboyBodyLowPlayer', one mesh, its deck shut)
is drawn on the wrist round the first person's, so its shut lid stays over the open one. Hidden while NGVR has the deck,
shown again as it was after. Render thread.

**Line 747**, before `std::chrono::steady_clock::time_point g_lowNextLook{};`:

With [Body] bHideLowPipboy the body has hidden its low Pip-Boy already, so the look finds none: while none is found it's looked
for again four times a second, not each frame (tsd1 walked and logged 1135 times), and a look that finds none is logged once
a pose of the deck. A body that gets its low Pip-Boy later (a new model after power armor) is still found.

**Line 765**, before `if (!g_lowHidden.empty() && GetSettings().pipboyTapeDeckLowEachBody) {`:

[Pipboy] bTapeDeckLowPipboyEachBody: going into or out of power armor the game gives the player a new model, and the shapes
found on the old one are no longer drawn: the new body's are looked for. The old ones are shown again, in case that model
comes back.

**Line 807**, before `auto* const player = RE::PlayerCharacter::GetSingleton();`:

The deck's parts are scene nodes under 'TapeDeck01', under the first person's 'PipboyBody', none of them bones of its flattened
tree (FindBone -1). Set here, after hands::Update, with a downward update, they reach the picture (hds3, the deck at 4x, its lid
open); set at the camera's update, the game's animation put them back first (hdv1).

**Line 822**, after `static float s_deckScale = -1;`: the deck's own scale, put back after [Pipboy] fTapeDeckScale (dev)

**Line 844**, before `std::scoped_lock l(g_snapMutex);`:

[Pipboy] bTapeSnaps: the held tape's copy from where it left the hand into the deck's mouth, turned and sized as the deck's own tape
there, which is hidden till it's in; then the copy's hidden and the deck's tape slides in (DeckUpdate).
