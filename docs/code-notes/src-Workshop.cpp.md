# Comments from src/Workshop.cpp

Every comment taken out of `src/Workshop.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 36**, before `const auto at = REL::Relocation<std::uintptr_t>{ REL::ID{ 2194881 } }.address();`:

How full a settlement's budget is: max(draws / max draws, triangles / max triangles), capped at 1.0 (Address Library 2194881,
0x14037d6c0 in 1.11.240; no name in CommonLibF4). Its only six callers are WorkshopMenu's (re/text.asm): the menu's input at
0x140b2d771, 0x140b2d811 and 0x140b2d8a3, CheckAndSetItemForPlacement (2224991) at 0x140b2e98f, UpdateButtonText (2224992) at
0x140b2ed39, each comparing it with 1.0, and 0x140b336d4, whose result goes to WorkshopMenu::lastBudget (+0x420), the meter.
Answering 0 passes every gate and empties the meter, while the game still counts what's built.

**Line 62**, before `void Tick(const char* a_why)`:

---- Ticks in the hand ([Workshop] bHaptics) ----

FO4VR pulses its primary hand (0.01 s at 0.3, fWorkshopEditRumbleDuration and fWorkshopEditRumbleIntensity:VRInput) when the
ref pointed at changes and at two places in its solver (0x1402170a0, 0x140202240 and 0x140202384 in 1.2.72). Here: what's
pointed at changing, a snap and a placing. At most one each 0.05 s, so a sweep over many things isn't a buzz.

**Line 95**, after `std::atomic<bool> g_holding{ false };`: something's held to place, as of the last Update

**Line 96**, after `std::atomic<bool> g_holdingWire{ false };`: and it's a wire (a bendable spline), one end on what the game's Attach Wire took

**Line 97**, after `std::atomic<bool> g_takesWire{ false };`: or it's a thing a wire goes to (the game's PowerConnection keyword or actor value)

**Line 98**, after `std::atomic<bool> g_taken{ false };`: really held, not only pointed at, as of the last Update (UpdateNudge)

**Line 100**, after `std::string       g_heldName;`: what's held to place, by name, as of the last Update ([Workshop] bNudgeBox)

**Line 101**, after `std::atomic<bool> g_pointing{ false };`: the game's pick has something, as of the last Update

**Line 102**, after `std::atomic<bool> g_menuWanted{ false };`: [Workshop] bTwoModes: Spawn's menu wanted; General as the mode starts

**Line 104**, before `std::mutex        g_timeMutex;`:

---- The game's clock while building ([Workshop] fBuildTimescale) ----

Place Everywhere VR slows the game's clock while building (its buildTimescale, 0.01), so the sun and shadows hold still. Here: the
Calendar's TimeScale global (game time per real time, 20 by default) is set while workshop mode is on and put back as it ends.
Globals go into saves, so it's put back before each save and set again after (F4SE's PreSaveGame and PostSaveGame), and put back
before a load. The mode's event comes on the main thread and Update on a job thread, so it's under a lock.

**Line 112**, after `std::atomic<bool> g_saving{ false };`: between PreSaveGame and PostSaveGame: not set again, whatever frames pass

**Line 136**, before `struct ModeLog final : RE::BSTEventSink<RE::Workshop::WorkshopModeEvent>`:

Workshop mode starting and ending: for InMode, and the log's workshop.

**Line 152**, before `REL::THook<void*(const char*)>* g_soundHook = nullptr;`:

For the log: the workshop's own menu sounds, which say whether a press placed something (PutDown) or was refused (PutDownFail).

**Line 161**, before `using ContextCtor = RE::Workshop::ContextData*(RE::Workshop::ContextData*, RE::Actor*);`:

---- What workshop mode points with ([Workshop] sPointer) ----

Workshop::ContextData's constructor (0x1403897f0 in 1.11.240, no Address Library name) fills where the player looks:
lookPos at +0 and lookDir at +0xC, from the player's virtual at +0x738 (GetEyeVector). Its code matches CommonLibF4's inline
ContextData field for field: zAngle at +0x18 from the actor's +0xC8, parentCell at +0x20 from +0xB8, the worldspace at +0x28,
then GetEyeVector(lookPos, lookDir, false) (re/text.asm 0x1403897f0 to 0x14038989a). Its 17 callers (Ghidra's references) are
the placement solver's (0x140bd56ac, 0x1403a1a5e), WorkshopMenu's input, placing and scrapping (0x140b2...), and the rest of
the workshop's: so hooking every call, and not the virtual, moves placing, picking and scrapping together without moving
activation or line of sight. After the original, in workshop mode, the line becomes the chosen hand's.

**Line 175**, after `std::atomic<std::uint32_t> g_pointed{ 0 };`: contexts given the hand's line, for the log

**Line 177**, before `std::mutex   g_smoothMutex;`:

[Workshop] fSmoothSeconds: the hand's line, averaged (WorkshopLogic.h), for every caller alike.

**Line 180**, before `std::atomic<float>    g_groundLift{ 0 };`:

[Workshop] bPushAlongGround: how far the line handed to the game is lifted, in radians, while one thing's held (LiftToHoldPoint);
and the line as last handed over, lift and all (under g_smoothMutex).

**Line 183**, after `constexpr float       kGroundLiftLimit = 1.4f;`: about 80 degrees from level, either way

**Line 186**, before `std::mutex            g_beamMutex;`:

[Workshop] bPointerBeam: the line handed to the game, from the hand to what it meets. From Update, for the render thread.

**Line 194**, before `float HoldDistance()`:

How far off what's held is: Address Library 4797254, 0x1430f76e4 in 1.11.240, which StartWorkshop sets to 300 and the
solver holds the item at along the look line (docs/BASE-BUILDING.md; its push and pull below writes it too).

**Line 202**, before `struct NudgeState`:

---- Nudge mode ([Workshop] bNudge and the rest; docs/BASE-BUILDING.md, "The off-hand palette and nudge mode") ----

The solver holds the item at lookPos plus lookDir times the hold distance, plus the move mode's two offsets (re/text.asm
0x14037ed46 to 0x14037ee1c), before the drop and the snaps. So with the ContextData's line frozen where it was as the item was
taken, the item stays put whatever the hand and head do, and lookPos moved by a nudge moves the item with it. zAngle, the
player's heading, is frozen too, so turning yourself doesn't turn it. Yaw is the game's own rotate (its turn at 4797155 is added
to the solver's facing); pitch and roll are the reference's angle x and y, which the hold and the game's put-down keep (tilt1,
tilt2). The game puts it down as anything placed, wires and all. With bNudgeStopsSnaps the snaps are off while nudging, and the
drop nudge lets the solver's own drop run once, its change kept in the offset.

**Line 214**, after `bool          logged = false;`: the freeze is in the log

**Line 215**, after `std::uint32_t ref = 0;`: what's held, by form ID: another is frozen anew

**Line 218**, after `math::Vec3    anchor{};`: where the game had it the frame before the freeze

**Line 220**, after `bool          anchorPending = false;`: the freeze's frame: its drop puts it at the anchor, not the line's point

**Line 221**, after `double        placingSince = -1;`: [Workshop] bNudgeOffPlaces: nudge mode went off with it held, and Place was asked then

**Line 226**, after `std::atomic<bool>                   g_nudging{ false };`: bNudge with something held, as of the last Update

**Line 227**, after `std::atomic<bool>                   g_nudgePlacing{ false };`: nudge mode off with it held: the line stays frozen till it's down

**Line 228**, after `std::atomic<bool>                   g_dropAsked{ false };`: the drop nudge, for the solver's next drop

**Line 230**, after `std::atomic<bool>                   g_placeAsked{ false };`: the wheel's Place, for Input.cpp's A

**Line 232**, before `std::mutex                          g_axesMutex;`:

The axes' beams ([Workshop] fNudgeAxisMetres): from Update, for the render thread.

**Line 237**, before `void NudgeLine(RE::Workshop::ContextData& a_context)`:

After the pointing hand's line: the frozen line, with the nudges' offset, in place of whatever it was.

**Line 258**, before `void PointWithHand(RE::Workshop::ContextData& a_context)`:

[Workshop] sPointer: the hand's line in place of the eye's.

**Line 279**, before `if (GetSettings().workshopFacingPointer) {`:

[Workshop] sFacing=pointer: the facing the solver turns what's held by (zAngle, the actor's heading, which follows the
headset) becomes the line's heading, as the look's is in the flat game: turning the head turned the Cat Cage held (the user's
play test of 2026-11-29, F10s 15:24:20 to 15:24:22). Straight down keeps the last line's.

**Line 320**, before `using SolverTail = void(void*);`:

---- Place in red ([Workshop] bPlaceInRed, sPlaceInRedReasons) ----

Two gates refuse a red spot, and both are passed for the reasons let through (docs/BASE-BUILDING.md, "Red or green").

1. The placement solver (Address Library 2194908, 0x14037e6a0 in 1.11.240) writes its status byte (Address Library 4797145,
   0x1430f6ee6) at a few sites from 0x140381bc8 to 0x140381d9e, then at 0x140381fef copies it to the published status
   (0x1430f6ee7) and sends PlacementStatusEvent if it changed. PlaceCurrentReference places only with the published status 1,
   and the menu asks the same of it. Between the two, at solver+0x386b (0x140381f0b), is a call to a local array's destructor
   (Address Library 2195421) on every path that has an item: the only jump past it, at 0x14037eb64, is taken with no item, and
   the solver's one return is after the publish. Hooked there, the status is set to Valid after the solver's last write, so the
   menu and the event see a good spot. The highlight was chosen before (0x140381da5), so it stays red.
2. PlaceCurrentReference (Address Library 2195155, CommonLibF4's ID for it) asks its own test (Address Library 2195129,
   0x140394930) at +0x298 (0x140398f48). The test writes 7, 4 or 5 when the spot is outside the build area, terrain only or
   water, and for the item being placed says no when the solver's floating or intersecting flag is up (its last clause, which
   reads 0x1430f6ee0 and 0x1430f6ee1, the flags the solver sets as it chooses 2 and 3 at 0x140381c78 and 0x140381c49). If it
   says no for a reason let through, the hook says yes.

**Line 341**, after `std::atomic<int>       g_solverStatus{ -1 };`: the solver's status this frame, before the override

**Line 342**, after `std::atomic<std::uint32_t> g_letThrough{ 0 };`: frames given Valid, for the log

**Line 384**, before `std::uintptr_t CallTarget(REL::ID a_function, std::ptrdiff_t a_offset, REL::ID a_target, const char* a_what)`:

The function a_function+a_offset calls, if it's an E8 call to a_target's Address Library address; 0, with a warning, if not.

**Line 411**, before `using DropCast = bool(void*, RE::Workshop::PlacementItemData*, RE::NiPoint3*, bool);`:

---- Ground snap ([Workshop] bGroundSnap) ----

The solver holds the item along the look ray at its holding distance (lookPos + lookDir times 0x1430f76e4, decompiled at
0x14037ea00 and after), then drops it to the ground with one function (Address Library 2195553, 0x1403b9e30), called twice:
at solver+0xd98 (0x14037f438) before the snap search, and at solver+0x2631 (0x140380cd1) when the item didn't snap and isn't
one that clamps up or casts forward (CurrentPlacementItemData's clampUp and forwardCast, +0xB5 and +0xB6). Both write the
dropped position over the held one (the r8 argument) and the first sets the query's "nothing under it" byte (+0x58, read at
0x14037f43d). With ground snap off, in workshop mode, neither runs: the item stays where it's held, and its answer is "not
dropped", which is the game's own answer when nothing is under it.

**Line 434**, before `std::unique_lock l(g_nudgeMutex);`:

The freeze's frame: held where the game had it, not at the frozen line's point, which is where it would be before
the drop (a placed wall jumped 46 units up in nudge1). The offset takes the difference, so it stays there.

**Line 450**, before `const RE::NiPoint3 before = *a_out;`:

The drop nudge: the solver's own drop once, from where the frozen line holds it, and what it moved kept in the offset.

**Line 480**, before `using RotateFn = void(bool, float, bool);`:

---- The stick on what's held ([Workshop] fRotateSpeed, fRotateFineSpeed, bRotateFine, bStickPushPull) ----

The game's own two steps, called from Update with what the stick asks this frame (Input.cpp, through SetStick):
- Rotate (Address Library 2195211, 0x1403a1f80 in 1.11.240): WorkshopMenu's handler calls it for the triggers (re/text.asm
  0x140b2c2a2 to 0x140b2c320, cl 0 for RTrigger, 1 for LTrigger, the event's value in xmm1, r8b set only on a first press,
  which steps through the snap points instead). It turns the item's angle (Address Library 4797155) by fItemRotationSpeed
  (+0x8C reads it) degrees times the value, which it caps at 1; cl 0 takes the angle down, anticlockwise seen from above.
- Push and pull (Address Library 2195139, 0x140396da0): the handler's ZoomIn and ZoomOut call it (0x140b2c230, the mouse wheel),
  with the ContextData it made, farther in dl and the amount in xmm2. It moves the hold distance (4797254) by
  fItemHoldDistantSpeed (its first read) times the amount, up to fMaxPushAwayDistance or down to the least (4797158), then asks
  0x1403a3b60 (2195217) whether the spot still holds, with the ContextData, and puts the distance back if not.
Each reads its game setting first thing; that the setting is the one named is checked once, at the first use.

**Line 500**, after `const float* g_rotateDegrees = nullptr;`: fItemRotationSpeed:Workshop's value, as Rotate reads it

**Line 501**, after `const float* g_pushUnits = nullptr;`: fItemHoldDistantSpeed:Workshop's value, as push and pull reads it

**Line 504**, before `const float* MovssTarget(std::uintptr_t a_at)`:

The rip-relative movss at a_at (F3 0F 10, a ModRM of mod 0 and rm 5, into xmm0 to xmm7): the address it reads.

**Line 531**, before `const auto side = REL::Relocation<std::uintptr_t>{ REL::ID{ 2195140 } }.address();`:

The move mode's other two steps read the same setting first thing, as push and pull does.

**Line 540**, before `bool StepsChecked()`:

Once the game runs: each step's setting is the one it should be, by the name the Setting keeps 8 bytes past its value.

**Line 557**, before `void StepMove(float a_dt)`:

[Workshop] fMoveSpeed: in the game's move mode, the left stick through the game's three steps at so many units a second, with its
handler's signs (re/text.asm 0x140b2deee to 0x140b2df4d): y up further off, or up with LB; x right is the sideways step's dl 0.

**Line 585**, before `bool LiftToHoldPoint(float* a_lift = nullptr)`:

[Workshop] bPushAlongGround: the game's push and pull move only the hold distance and put it back if the spot doesn't hold. With
the line pointed down, the point that far along is under the ground what's held stands on, wherever the stick takes it, so
every step's put back (gmr3: 369 to 369 both ways, the line 20 degrees down from 87 over a Wall on the ground; pointed up in
gmr1, it went 369 to 669). The line's lifted till that point is 10 units over what's held, and the game's next steps hold.
False if it's that high already: the step was refused for something else.

**Line 657**, before `struct Reach`:

---- Pick reach ([Workshop] fPickReach) ----

Workshop mode's per-frame pick for what to move or scrap (2194909, 0x1403820f0 in 1.11.240) calls two casts, 0x1403abf60 (Address
Library 2195314) and 0x1403ab130 (2195312). Each casts as far as a function-local static of its own, 4797560 (0x1430f882c) and
4797565 (0x1430f8844), times 0.0142875 for Havok: each reads it at +0xCF, and its first run sets it to 600 (0x142483e54) under a
thread-safe static's guard (4797561 and 4797566: 0 before, -1 while being set, then the epoch it was set in, which MSVC counts up
from INT_MIN, so negative; the cast runs the set-up while the guard is above the thread's epoch). FO4VR's VR path takes
fPrimaryWorkshopGrabDistance:VR (1200) instead. Written once a guard says it's set.

**Line 669**, after `float               game = 0;`: the game's own, 600, before any change

**Line 698**, before `void UpdateSnapRadius()`:

---- Snap radius ([Workshop] fSnapRadiusScale) ----

CurrentPlacementItemData (CommonLibF4's ID, 4797261, 0x1430f7700 in 1.11.240) keeps the held item's snapPointQueryRadius at +0x8C,
and the solver reads it there for its snap search (re/text.asm 0x14037f789, 0x1430f778c; its only read), each frame. FO4VR multiplies
the same read by fWorkshopSnapRadiusMultiplier:VRInput (2.5). It's set with each item, so a value that isn't the one NGVR wrote is the
game's own, and NGVR's is that times the scale.

**Line 727**, before `void WatchPointedAndSnap()`:

---- What's pointed at, and a snap: for bHaptics, and the log ----

The pick for what to move or scrap (2194909, 0x1403820f0) keeps the ref it found as a handle at 4797235 (0x1430f7680), clearing it
when that's gone (0x1403821c3). The solver sets 0x1430f6ed0 as it snaps, with the snap sound (0x140380e75), and clears it on its
path with no snap (0x140380bea).

**Line 759**, before `void UpdateNudge()`:

Nudge mode, each frame: whether something's held to nudge, a new one frozen anew, and the nudges asked since the last frame.

**Line 775**, before `auto* data = RE::Workshop::GetCurrentPlacementItemData();`:

Held, not just pointed at. The item's handle is set while a placed thing is only pointed at, with the status NoEditItem; but
after a put-down the status stays as it was (Valid, nudge1) while the handle follows what's pointed at, Codsworth included.
So also: the solver's own item data (CurrentPlacementItemData, set by its Set as a thing is taken) is set, and for this one.

**Line 783**, before `static auto* const s_workshopItem = RE::TESForm::GetFormByID<RE::BGSKeyword>(0x54BA6);`:

Placed already, so a thing selected from the world and not the build menu's new one: linked to its workshop by
WorkshopItemKeyword (Fallout4.esm 00054BA6), as the game links what it places. [Workshop] bNudgeNew takes new ones too.
[Workshop] bNudgeCarried: or taken in Carry, from the world and not the build menu (bTwoModes), linked or not. Not every
thing already in a settlement is linked (the test cell's chem bench, run nwk1), and those were moved, not nudged.

**Line 814**, before `const bool offHeld = g_nudge.frozen && !s.workshopNudge && s.workshopNudgeOffPlaces && item && g_nudge.ref == item->GetFormID();`:

[Workshop] bNudgeOffPlaces: nudge mode turned off with the thing still held puts it down where the nudges left it, as
the wheel's Place does, the line kept frozen till the game has it down. Let go of the line at once, the game's hold
took it back to the pointing hand's line and it jumped there (the user's play test, 2026-11-19). Given up after 3 s,
as Input.cpp drops a Place that old.

**Line 838**, before `if (menu::QuickOpen()) menu::CloseQuick("nudge mode off with something held");`:

As the wheel's Place: the wheel shut first (switched off from its Workshop section, it stayed open), then A once the pad's free.

**Line 842**, before `if (static bool s_was = false; on != s_was) {`:

[Workshop] bNudgeWheel: the quick menu at its Nudge section while something's held to nudge.

**Line 859**, before `auto* drawn = item->Get3D();`:

Where it's drawn, as the beams are lined up against what's seen; its reference's place if it has no 3D yet.

**Line 879**, before `static RE::NiPoint3 s_at{}, s_angle{};`:

Where it is each time it moves or turns, so a nudge's effect is in the log the frame the solver shows it.

**Line 904**, before `auto* turn = REL::Relocation<float*>{ REL::ID{ 4797155 } }.get();`:

Yaw: the game's turn (4797155), which the solver adds to the facing, written as its rotate writes it: plus the
step, then fmod 2 pi and up into 0 to 2 pi (re/text.asm 0x1403a203b to 0x1403a205a); clockwise from above, as the
engine's heading goes. Not the rotate itself: it also keeps its last step (0x1430f6f00, 0x1403a2033), which the
facing carries too, so in nudge1 three calls of 5 degrees turned the wall 20 and three back turned it 25.

**Line 916**, before `RE::NiPoint3 angle = a;`:

Pitch and roll: the reference's own angle x and y, z left as the game has it.

**Line 949**, before `static const bool known = REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 };`:

The game's move mode (Accept held past 0.25 s): 0x140396f20 (Address Library 2195143) sets it from dl, the solver and the spot's
check read it (0x14037ebce, 0x1403a3c5f): Address Library 4797137, 0x1430f6ede in 1.11.240.

**Line 962**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

UIUtils::PlayMenuSound (Address Library 2249707, 0x141086570 in 1.11.240; WorkshopMenu calls it with the sounds' names, re/text.asm
0x140b2d6a3 to 0x140b2d7da) still holds the name in rcx at its first call, +0xD. Only for the log, and only on 1.11.240.

**Line 1085**, before `if (action->kind == Kind::Step || action->kind == Kind::TurnStep) {`:

The step, turn step and frame are settings, changed at once, kept in NGVR.ini only by the menu's save.

**Line 1125**, before `static std::atomic<bool> s_queued{ false };`:

[Workshop] bStepsAsTasks: one task at a time; a frame whose task hasn't run yet adds its time to it.

**Line 1142**, before `{`:

What's held to place, for [Workshop] bStickRotates (StickRotates, read by the input and the camera).

**Line 1149**, before `g_takesWire = g_holding && !g_holdingWire && RE::PowerUtils::ItemIsPowerConnection(held.get());`:

[Workshop] bOffTriggerWires: in General the game's placement item is what's pointed at. Its own test for a wire's end
(PowerUtils::ItemIsPowerConnection, 0x14038e380: the PowerConnection keyword, "a wire from the workshop can be connect to
the item", or its actor value) says whether its Y attaches one there: pointed at a wooden floor its Y was the player's
Jump (wir6, 79 units), at a generator a wire (wir2).

**Line 1167**, before `static const RE::TESObjectREFR* s_liftFor = nullptr;`:

bPushAlongGround's lift lasts while the one thing's held: put down, let go or another taken, the hand's line is the hand's.

**Line 1175**, before `{`:

[Workshop] bPointerBeam: the hand's line as the game was handed it, out to the hold distance while something's held (what's
held is near its end) or fPointerBeamUnits, stopped at the first thing it meets. The game's pick and its hold both go along it.

**Line 1182**, before `const bool quickHides = s.workshopPointerBeamOffInQuick && menu::QuickOpen();`:

[Workshop] bPointerBeamOffInQuick: none while the quick menu's open, as the menus' laser hides then (the play test of
2026-11-19, item 2: "the yellow laser pointer ... does not disappear whilst PALM is open").

**Line 1218**, before `const bool snapsStopped = g_nudging && GetSettings().workshopNudgeStopsSnaps;`:

[Workshop] bNudgeStopsSnaps: grid and object snap off while nudging, as the drop is (HookedDropCast).

**Line 1220**, before `{`:

[Workshop] bGridSnap and bOutlines onto the game's own settings as each changes, kept out of Fallout4Prefs.ini. In 1.11.240
their values are at 0x142edf7c0 and 0x142edf148 (the Setting objects 8 bytes before), and the game reads them where it uses
them, so a change takes at once: grid snap in the placement solver (re/text.asm 0x140380ce1), the outline in seven places,
among them the highlight's own function (0x1403c52a9).

**Line 1239**, before `{`:

[Workshop] bObjectSnap through uWorkshopSnapTargetOnlyThreshold:Workshop (75 by default, at 0x142edf070 in 1.11.240). The
solver searches the snap points only while the item's count of them (0x1430f7748, in CurrentPlacementItemData at +0x48) is
under it, and goes on to grid snap when not (re/text.asm 0x14037f59d to the jae at 0x14037f5b2, which jumps to the grid snap's
read at 0x140380ce1); nothing else reads it. 0 turns the search off; on, it goes back to the value it had.

**Line 1279**, before `const double budget = static_cast<double>(workshopMenu->lastBudget);`:

The meter's value, which WorkshopMenu keeps from the budget function each frame (re/text.asm 0x140b336d4 to the compare at 0x140b33751).

**Line 1283**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

What's being placed and whether it may go down: the placement status (Address Library 4797145, 0x1430f6ee6 in 1.11.240, written
with PlacementStatusValue's values by the placement solver, re/text.asm 0x140381d19 and the sites near it; docs/BASE-BUILDING.md).

**Line 1296**, before `if (static auto s_next13 = std::chrono::steady_clock::time_point{}; status == kTimer && std::chrono::steady_clock::now() >= s_next13) {`:

The game's pause between placings (status 13, Timer): the solver counts 0x1430f6f04 down by 0x14339f430 each run
(re/text.asm 0x14037e7c5) and gives 13 while it's above 0 (0x140381c2c). Logged each second it lasts, with the step.

**Line 1307**, before `static auto s_next = std::chrono::steady_clock::time_point{};`:

Where the thing being placed is, against the player and the line pointed along, each fLogItemSeconds: the look ray's test.

**Line 1317**, before `const bool snapped = *reinterpret_cast<const std::uint8_t*>(REL::Offset{ 0x30f6ed0 }.address()) != 0;`:

0x1430f6ed0: snapped, set with the snap sound (re/text.asm after 0x140380e58) and cleared on the path with no snap (0x140380bea).

**Line 1324**, before `RE::ObjectRefHandle handle;`:

The workshop's own count of what's built, which placing adds to whatever the meter says.
