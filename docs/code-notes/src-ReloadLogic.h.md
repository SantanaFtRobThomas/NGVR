# Comments from src/ReloadLogic.h

Every comment taken out of `src/ReloadLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

ReloadLogic.h - the rules of a manual reload, with no game in them. Tested in tests/ReloadTests.cpp.

Ported from VRReload (the same author's FO4VR mod, ../fo4-vr-plus/mods/VRReload/src/ReloadLogic.h), which ported them from the FNV mod's MagazineLogic.h.
The same phases, chamber rules and slide. FO4 keeps the count at 0 until the slide is racked, so an unracked gun can't fire without touching the trigger.

**Line 21**, before `struct Tap { bool down = false, armed = false; float held = 0; };`:

[Reload] bPullOut=0: right A's eject, a press with nothing to activate, let go within maxSeconds.

**Line 33**, before `inline int Fill(int capacity, int carried) {`:

A fresh magazine holds a full load, or what's left.

**Line 40**, before `struct Hold { bool down = false, armed = false; };`:

[Reload] bPullOut=1: the eject button pressed with nothing to activate frees the magazine at once (Press), and it stays free while that
press is held (Held).

**Line 53**, before `enum class Phase : std::uint8_t { In, Out, Held, Loose };`:

Where the magazine is. Out covers both the falling magazine and the empty well. Loose: freed by the eject button and still in the
well, for the other hand to pull out while the button's held.

**Line 59**, after `std::uint64_t weapon = 0;`: The weapon's generation, so that a re-attached or redrawn gun starts clean.

**Line 61**, after `bool chambered = false;`: A round is in the chamber. It is part of the game's count.

**Line 62**, after `bool locked = false;`: The slide is held back: the last round was fired, or the gun was drawn empty.

**Line 63**, after `int waiting = -1;`: Rounds in a seated magazine that the slide has yet to bring up, or -1 for none.

**Line 64**, after `int last = 0;`: The game's count on the last frame.

**Line 65**, after `int magazine = 0;`: Rounds in the magazine out of the gun, loose or in the hand.

**Line 66**, after `int taken = 0;`: How many of those were taken out of the inventory as it left the gun or the shoulder ([Reload] bLoseDropped):

**Line 67**, before `bool single = false;       // [Reload] bSingleRounds: loaded a round at a time through its gate. Held is then a round in the hand,`:

they go back if it's seated, stowed or the gun's put away, and are lost if it drops.

**Line 68**, after `bool single = false;`: [Reload] bSingleRounds: loaded a round at a time through its gate. Held is then a round in the hand,

**Line 69**, before `bool cell = false;         // [Reload] sCellWeapons: a cell, core or drum with no chamber: all its rounds leave with it, it fires as`:

magazine 1, and nothing leaves the gun.

**Line 70**, after `bool cell = false;`: [Reload] sCellWeapons: a cell, core or drum with no chamber: all its rounds leave with it, it fires as

**Line 71**, before `bool whole = false;        // [Reload] sAmmoModelWeapons' "all": with single, the round in the hand is as many as there's room for.`:

soon as it's seated, and nothing's ever chambered, locked back or waiting for a slide.

**Line 72**, after `bool whole = false;`: [Reload] sAmmoModelWeapons' "all": with single, the round in the hand is as many as there's room for.

**Line 76**, after `std::uint64_t weapon = 0;`: 0 for no gun drawn.

**Line 77**, after `bool manual = false;`: This gun's parts are known, so it takes manual reloads.

**Line 78**, after `bool eject = false;`: Eject() above.

**Line 79**, after `bool grip = false;`: The left grip.

**Line 80**, after `bool atShoulder = false;`: The left hand is where a fresh magazine is taken.

**Line 81**, after `bool atWell = false;`: The held magazine is at its place in the gun.

**Line 82**, after `bool ejectHeld = false;`: bPullOut: the press that freed the magazine is still held.

**Line 83**, after `bool atMagazine = false;`: bPullOut: the left hand is where it would hold the magazine as it sits in the gun.

**Line 84**, after `bool pullOut = false;`: [Reload] bPullOut: eject is a press that frees the magazine for the hand, and it drops when let go.

**Line 85**, after `bool loseDropped = false;`: [Reload] bLoseDropped: a magazine's rounds leave the inventory with it, so a dropped one's are lost.

**Line 86**, after `bool single = false;`: [Reload] bSingleRounds: this gun takes single rounds through its gate; atWell is the held round at the gate.

**Line 87**, after `bool cocking = false;`: [Reload] bWorkLever on a single-round gun, bWorkBolt on a bolt action: each shot leaves the chamber empty until it's worked.

**Line 88**, after `bool emptyCounts = false;`: [Reload] bEmptyTubeCounts: with cocking, a round fed into an empty gun is in the count at once, still to be chambered.

**Line 89**, after `bool cell = false;`: [Reload] sCellWeapons: Gun::cell.

**Line 90**, after `bool whole = false;`: Gun::whole.

**Line 91**, after `int count = 0;`: The game's count.

**Line 92**, after `int carried = 0;`: Rounds carried, which include the loaded ones.

**Line 94**, after `bool extraInChamber = true;`: A chambered round doesn't take a place in the magazine, so capacity + 1 fits.

**Line 97**, before `inline int RoundRoom(const Gun& g, int count, int capacity, bool extraInChamber) {`:

Single rounds: how many more the gun takes. With one chambered the game's count holds them all, the chamber's extra with
extraInChamber. With none chambered after a shot (bWorkLever) the count is all in the tube. Fired dry, they wait in the tube for the lever.

**Line 105**, before `inline int SpareRounds(const Gun& g, int count, int carried) { return carried - std::max(count, 0) - std::max(g.waiting, 0); }`:

Rounds carried and not in the gun: what's loaded, and what waits in the tube, are among those carried.

**Line 110**, after `bool loose = false;`: freed, still in the well

**Line 111**, after `bool pull = false;`: the left hand took the loose magazine

**Line 112**, after `bool stow = false;`: let go of over the shoulder: put away with what's in it

**Line 113**, after `int setCount = -1;`: What the game's count should become, or -1 to leave it.

**Line 114**, after `int removeRounds = 0;`: Rounds to take out of the inventory now (bLoseDropped).

**Line 115**, after `int addRounds = 0;`: Rounds to put back into it now.

**Line 118**, before `inline Step Update(Gun& g, const Frame& in) {`:

One frame. Writes to the game's count go through setCount, and are remembered as our own, so that only changes
made elsewhere are read as shots or as the game's own reload.

**Line 126**, before `out.restore = g.phase != Phase::In;`:

A gun put away or changed with its magazine out: whatever's in it is put away, as if stowed.

**Line 142**, before `if (in.count <= 0) { g.chambered = false; g.locked = !g.cell; }`:

A shot. The next round comes up by itself, and the last one leaves the slide back.

**Line 146**, before `out.gameReload = true;`:

The game's own reload, or the console: the gun is simply loaded.

**Line 163**, before `if (gripPressed && in.atShoulder && RoundRoom(g, in.count, in.capacity, in.extraInChamber) > 0 && SpareRounds(g, in.count, in.carried) > 0) {`:

A round from the shoulder, if there's room for it and one to spare. The eject button does nothing here.

**Line 167**, before `g.magazine = g.whole ? std::min(RoundRoom(g, in.count, in.capacity, in.extraInChamber), SpareRounds(g, in.count, in.carried)) : 1;`:

Gun::whole: as many as there's room for and to spare, in at once.

**Line 175**, before `const int rounds = std::max(0, in.count - (g.chambered ? 1 : 0)) + std::max(g.waiting, 0);`:

What's in the magazine leaves with it; the chambered round stays. Seated in an emptied gun and not yet racked, its rounds
are the ones waiting for the slide, not in the count.

**Line 187**, before `g.phase = Phase::Out;`:

Empty, or bPullOut off: it drops at once, and anything in it is lost.

**Line 216**, before `g.phase = Phase::In;`:

Through the gate: into the count behind a chambered round, or into the tube to wait for the lever.

**Line 225**, before `g.phase = Phase::In;`:

Let go of over the shoulder it's put back; anywhere else it drops, and with bLoseDropped it's lost.

**Line 234**, before `g.phase = Phase::In;`:

It goes in with what it holds: a fresh one as full as the rounds carried let it be, one pulled out as it was.

**Line 263**, before `struct Kept {`:

What a gun holds while it's put away, because the game refills a gun whenever it's drawn. A magazine in the left
hand is lost with the gun, so that gun comes back with its well empty; a single round in it, and the gun's as it was.

**Line 279**, before `inline int Restore(Gun& g, const Kept& k, int capacity, int carried) {`:

Puts a redrawn gun back as it was, and returns the count to set. Ammo may have gone, and the gun may hold fewer now.

**Line 291**, before `enum class ModWaits : std::uint8_t { Now, Empty, MagazineOut };`:

A weapon mod queued for the gun's load (NGVR's API, QueueGunMod; Loads of Ammo's ammo kinds): when it's made. A gun the game reloads
itself, at once; a gun loaded a round at a time (a gate, a breech, a crank, a bolt fed by hand), once it's empty, so the rounds left
in it fire as the kind they were; a magazine gun, once its magazine is out of it and in neither hand (stowed or dropped), so the next
magazine drawn is of the new kind.

**Line 299**, before `inline bool QueuedModCanBeMade(ModWaits a_waits, Phase a_phase, bool a_falling, int a_count) {`:

Whether the gun's as its queued mod waits for: a_phase the magazine's (a single-round gun's Held: a round in the hand), a_falling a
dropped magazine still sliding out of the well (once it's clear of the gun it may fall on), a_count the game's count of the gun.
An empty gun with a round in the hand waits for it: that round left the inventory as the old kind, and the change would give it
back as the new one.

**Line 312**, before `inline int Racked(Gun& g) {`:

The slide let go after being drawn back. Brings up the waiting magazine's first round, if there is one.

**Line 326**, before `inline bool SlideWanted(const Gun& g) { return !g.cell && (g.locked || g.waiting >= 0); }`:

Is there any reason to work the slide?

**Line 329**, before `struct Lever { bool back = false; float share = 0; };`:

[Reload] bWorkLever, the user's NVVR design: a single-round gun's lever is worked after every shot by the gun hand's wrist, turned down
and back up while both hands hold the gun. a_share is how far through the stroke the wrist is (0 at rest, 1 all of it). Worked once
it went nearly all the way (a_full) and came back near rest (a_home), or the hands let go after the full stroke.

**Line 348**, before `inline float PumpShare(float a_backUnits, float a_travelUnits) { return a_travelUnits > 0 ? a_backUnits / a_travelUnits : 0.0f; }`:

[Reload] bWorkPump: a pump gun's stroke is the lever's, its share how far the off hand has come back towards the gun hand since both
took hold, of the forend's travel. Pushed past where it took hold is home (StepLever clamps it to 0).

**Line 351**, before `struct Cocking { int setCount = -1, removeRounds = 0; bool chambered = false, thrown = false; };`:

The lever worked: rounds fed into an empty gun come up; after a shot the next round is chambered; with a round already chambered, that
round is thrown out and the next fed (with bLoseDropped it's lost from the inventory). Writes the count through setCount.

**Line 374**, before `inline bool TriggerWithheld(const Gun& g, int a_count, bool a_cocking) { return a_cocking && !g.chambered && a_count > 0; }`:

The trigger is kept from the game: bWorkLever or bWorkBolt, a round to come up and none chambered. An empty gun is the game's own to click.

**Line 377**, before `struct BoltHandle {`:

[Reload] bWorkBolt, the user's NVVR design: a bolt action's bolt in the left hand is turned up about the barrel's line (a_liftMax degrees),
drawn back along it (a_travel units), pushed home and turned down. It turns only while home and comes back only once turned up, and stays
where it's let go. a_angle is the hand's angle about the bolt's line, up positive; a_along how far back along the barrel it is; both
count from where the hand took hold, so a bolt left open is taken up again where it is. Worked once drawn back (a_share of the travel),
then home and turned down.
[Reload] bBoltGrabAtHandle: the handle's knob is the bolt's point farthest from the line it turns about, its own y through its origin
(BoltDrawn turns it so). Fed every point of the bolt's shapes in its axes.

**Line 399**, before `inline BoltStep StepBolt(Bolt& b, bool a_take, bool a_grip, float a_angle, float a_along, float a_liftMax, float a_travel, float a_share = 0.9f, float`:

a_drop ([Reload] fBoltDropShare): let go home and turned up no more than this share of the lift, it drops shut, and if it had been back
it's worked. 0: it stays where it's let go.

**Line 421**, before `b.lift = b.pull > 0.05f * a_travel ? a_liftMax : std::clamp(a_angle - b.angleAt, 0.0f, a_liftMax);`:

Back along the barrel it stays turned up; home it turns. Each measure follows the hand from where it took hold, and a hand past a
stop takes the stop with it, so coming back moves the bolt at once.

**Line 432**, before `struct Slide { bool held = false, back = false; float pull = 0; };`:

The slide in the left hand: gripped near it, it follows the hand back along its travel. Let go after nearly all
of it, it's racked. pull is how far back it sits: the hand's while held, all of it while locked, none otherwise.

**Line 459**, before `struct Fall {`:

A magazine let go of. Out of the gun ([Reload] fEjectSpeed): it slides out along the well's line at a speed, with the gun while it's in
it, so it can't pass through the gun, and from the mouth falls free with that speed. From the hand, or at speed 0, it falls from where
it is. Until the floor; no bounce yet. Positions are its origin's, in the world.

**Line 465**, after `float out = 0, speed = 0;`: in the well: how far it is from seated, and how fast it's going out

**Line 466**, after `math::Vec3 at, velocity;`: free

**Line 467**, after `bool landed = false;`: [Reload] bDropLands: on the floor under it, settling over landedAge

**Line 470**, before `inline Fall EjectFall(float a_out, float a_speed) {`:

Out of the well from a_out along its line at a_speed (units a second); at 0, free where it sits.

**Line 484**, before `inline bool StepFall(Fall& f, float dt, const math::Vec3& a_seated, const math::Vec3& a_down, float a_length, float floorZ, float gravity) {`:

One frame. a_seated and a_down: where the magazine sits in the gun and the well's line out of it (unit), in the world, this frame;
a_length: how far it goes from seated until it's clear of the mouth. Returns true the frame it leaves the well.

**Line 506**, before `inline math::Mat3 LyingTurn(const math::Mat3& a_turn, const math::Vec3& a_lo, const math::Vec3& a_hi) {`:

[Reload] bDropLands: a dropped magazine on what's under it, lying on its flattest side. a_lo and a_hi: its box in its own axes, about its
origin. LyingTurn: a_turn (its turn in the world as it lands) turned the least way that puts the box's thinnest axis upright, up or
down, whichever is nearer. Corner: the lowest (a_highest false) or highest of the box's corners, turned and scaled, as a height
from its origin. So a magazine at rest has its origin Corner(turn, ..., false) above the floor, negated.

**Line 527**, before `inline float GuideInterval(float distanceCm, float rangeCm) {`:

Ticks in the left hand from rangeCm out, quicker as the held magazine nears the well. The seconds until the next,
or 0 for none. From the FNV mod, where a player couldn't otherwise find the well on one gun.

**Line 534**, before `struct Shoulder { float forward = 10, below = 35, side = 60; };`:

Where a fresh magazine is taken from: the hand no further forward than this, no further below the head, no further to either side. Centimetres from the head.

**Line 540**, before `inline std::uint32_t FormOf(std::string_view text) {`:

A form id in hex, or 0 if it isn't one. Letters either way, with or without 0x.

**Line 558**, before `inline bool OnKeys(std::string_view list, std::string_view key) {`:

Is this weapon, as plugin|id (NGVR-Weapons.ini's names), on a comma-separated list of them? Case and spaces don't matter, nor
leading zeros in the id.

**Line 592**, before `inline bool Listed(std::string_view list, std::uint32_t form, std::string_view key) {`:

Is this gun on a comma-separated list of [Reload] sWeapons' kind? Each entry is * for any gun, a form id in hex as the game has it
while running, or plugin|id as NGVR-Weapons.ini names it (a_key, Reload.cpp's KeyOf). Hex can only name a gun the same way in every load
order when it's from Fallout4.esm: a DLC's or a light plugin's id depends on where the plugin loads. plugin|id doesn't.

**Line 607**, before `inline bool Manual(std::string_view weapons, std::string_view skip, std::uint32_t form, std::string_view key = {}) {`:

Which gun is taken by the rules of [Reload] sWeapons and sSkipWeapons.

**Line 612**, before `inline constexpr std::uint32_t kUnset = 0xFFFFFFFF;`:

The four sounds of a gun, as sound descriptor forms. 0 is silence, and kUnset takes the default.

**Line 616**, before `using SoundLookup = std::uint32_t (*)(std::string_view a_plugin, std::uint32_t a_id, void* a_context);`:

A sound named plugin|id, as the form the game has for it now, or 0 when it hasn't one: Reload.cpp asks the data handler, the tests
a table. A place in hex is the game's form id already and isn't asked about.

**Line 620**, before `inline Sounds SoundsFrom(std::string_view text, const Sounds& fallback, SoundLookup a_lookup = nullptr, void* a_context = nullptr) {`:

A gun's own sounds on the default's: "out,in,open,close", where a place left blank comes from the default and 0 is silence. Each place
is a form id in hex, or plugin|id ("dlccoast.esm|05d430"), which a_lookup turns into the game's form; one it can't find keeps the default.

**Line 650**, before `inline std::size_t SoundsEnd(std::string_view text) {`:

Where one gun's sounds in sGunSounds end: at the '|' that starts the next gun. A '|' after a '.' in the same place belongs to that
place, a sound named plugin|id: a hex id has no '.', and a plugin's name has its extension. Tested in ReloadTests.

**Line 666**, before `inline std::optional<Sounds> GunSoundsFor(std::string_view text, const Sounds& fallback, std::uint32_t form, std::string_view key, SoundLookup a_looku`:

A gun's own sounds from [Reload] sGunSounds, "gun:out,in,open,close|gun:...", each on the default's, or nothing if the gun isn't there.
An entry's gun runs to its ':': its form in hex, or plugin|id as NGVR-Weapons.ini names it (OnKeys). The last entry for a gun counts.
The sounds are as SoundsFrom takes them.

**Line 685**, before `struct Button { int hand = 1; std::uint32_t bit = 1; };`:

The button that ejects, by name, as a hand and one of Headset.h's bits. False for a name that isn't one.

**Line 698**, before `inline bool ButtonPairFrom(std::string_view names, Button& a, Button& b) {`:

Two of those, "RightA,LeftA": pressed together, as [Reload] sLearnReset has them. False unless both are buttons.

**Line 714**, before `inline bool OwnsGrip(bool wants, bool grip, bool& latched) {`:

Who has the left grip. While the reload wants it, or took it, it isn't anyone else's until it's let go: a magazine seats with the grip still down,
and without this the same press would then become the two-handed grip.

**Line 722**, before `enum class BreechPhase : std::uint8_t { Closed, Open, Held };`:

---- Revolvers and break-actions: opened, loaded, closed ([Reload] bBreeches) ----
The user's NVVR design (nvvr-hands/src/MagazineLogic.h, StepBreech and StepFlick, the user's own code after the fork): the eject button's
tap opens it, and the trigger then only clicks; the left grip over a shoulder takes a load (a moon clip, a speedloader, shells), and pushed
into the chambers it loads what the gun holds; a flick of the gun upwards, or the tap again, closes it.

**Line 731**, before `struct BreechIn {`:

loaded: the gun's count; carried: all the gun's ammo the player has, the loaded rounds among it, as the game counts it.

**Line 759**, before `struct Flick {`:

A flick upwards: the gun's elevation (degrees) risen by a_rise within a_window seconds.

**Line 779**, before `inline bool ParseWay(std::string_view way, math::Vec3& a_down) {`:

A way out of the gun in a magazine's own axes, as sCellWeapons and sMagazineWays give it: an axis (x, -x, y, -y, z or -z, any case, an
optional +), or three numbers apart by spaces or '/' (the Baseball Launcher's can, "0.71 0 0.71": up and right at 45 degrees, as the
Gatling Laser's reload it plays has it), made a unit. False, and a_down left, for anything else or a zero vector.

**Line 812**, before `struct CellEntry {`:

[Reload] sCellWeapons: a gun whose cell, core or drum is a shape of its own under WeaponMagazine, "plugin|id:shape" or
"plugin|id:shape:way", comma-separated. The shape is the start of its name, any case; the way (ParseWay) is how it runs out of the gun in
its own axes, or, left out, the face of its box farthest from its origin. False for a gun that isn't there.

**Line 843**, before `inline bool MagazineWayOf(std::string_view list, std::string_view key, math::Vec3& a_down) {`:

[Reload] sMagazineWays: a gun whose magazine, WeaponMagazine itself, goes into the gun another way than up its own -z: "plugin|id:way",
comma-separated, the way (ParseWay) it comes out of the gun in its own axes. False, and a_down left, for a gun not listed or a way that
isn't one.

**Line 858**, before `inline bool PlaceOf(std::string_view list, std::string_view key, math::Vec3& a_a, math::Vec3& a_b) {`:

A place on a weapon, "plugin|id:x y z" or "plugin|id:x y z x y z", comma-separated, in units on its node's frame ([Hands]
sTwoHandGrips): a point, or a stretch between two (a_b is a_a for a point). False, both left, for a weapon not listed or a place
that isn't three or six numbers.

**Line 893**, before `inline bool GraphEventsOf(std::string_view list, std::string_view key, std::vector<std::string>& a_events) {`:

[Reload] sGraphEvents: a gun whose own animation graph is told of a reload done by hand, "plugin|id:event/event...", comma-separated,
the events sent in that order. The Acid Soaker's jar empties a step at each shot and fills on its graph's weaponFireEffect (any state to
full), which the game's reload animation sends at 1.37 s and a reload by hand didn't. False,
a_events left, for a gun not listed or with no events.

**Line 919**, before `inline bool GateShiftOf(std::string_view list, std::string_view key, math::Vec3& a_shift) {`:

[Reload] sGateShifts: where a round goes in, moved from its gate on the gun, "plugin|id:x/y/z" in units on the gun's own axes,
comma-separated. False, a_shift left, for a gun that isn't there or an entry without three numbers.

**Line 948**, before `inline float PerGunNumber(std::string_view list, std::string_view key) {`:

[Reload] sAmmoModelWeapons: a gun loaded a round at a time with its ammo's own model, "plugin|id", "plugin|id:gate" or
"plugin|id:gate:flag", comma-separated, with one or more flags after the gate, each after a ':'. The gate is the node the round goes in
at, WeaponMagazine if it isn't given. "all": the one in the hand is as many as the gun has room for and there are to spare, all in at
once (a_whole). "gun": the one in the hand is a copy of what the gate holds in the gun's own model rather than the ammo's model (a_gun),
for a mod that changes what's loaded but not the ammo: the Fat Man's Experimental MIRV, a pack of nukes on the mini nuke's ammo. False
for a gun that isn't there.
A per-gun number, "plugin|id:number", comma-separated: the gun's, 0 if it isn't listed or the number isn't one above 0. The last
entry for a gun counts. [Reload] sWellMouths (how far down its well's line a gun's magazine or cell is taken in from, in place of
its whole length or bWellMouthAtParts's) and sCapacities.

**Line 979**, before `struct CoverEntry {`:

[Reload] sCovers: a cover on the gun opened while its magazine's out, "plugin|id:node:degrees:way", comma-separated: the cover's node by
name, and how far it turns about an axis of its own (ParseWay's), as the game's reload turns it (CrankTurn's sense). The degrees and the
way are the last two fields, so a shape's name with its own colon ("RailwayRifleLid:0") is a node. The last entry for a gun counts.
False for a gun not listed, or an entry without a node, a number of degrees from -360 to 360, or a way.

**Line 1016**, before `inline int CapacityOf(std::string_view list, std::string_view key) {`:

[Reload] sCapacities: how many a gun holds, in place of the game's: the Flare Gun's is 0, a flare at a time. 0 = the game's.

**Line 1022**, before `inline int CapacityWith(int a_listed, int a_game, int a_base) {`:

What the gun holds with a_listed from sCapacities (0: none listed), where the game's instance says a_game and the gun's own record
a_base: the listed number, unless a mod made the game's 0 where the record's isn't, as the legendary Never Ending does (its gun never
reloads, so NGVR leaves it alone). The Flare Gun's record says 0 too, so its entry of 1 still counts.

**Line 1064**, before `inline bool NameStarts(std::string_view a_name, std::string_view a_start) {`:

Whether a node's name starts with a_start, any case: sCellWeapons' shape among the gun's, whose names may end ":0".

**Line 1075**, before `struct Opening {`:

How a gun's breech opens, from [Reload] sBreechWeapons: plugin|id:axis:degrees, comma-separated. The opener (the crane, the barrels)
turns this far about this axis of its own (x, y or z). False if the gun isn't on the list, or its entry doesn't read.

**Line 1080**, after `math::Vec3 about{ 0, 1, 0 };`: the axis as a vector: the letter's, or a learned sBreech's (AxisTurn)

**Line 1116**, before `inline bool NameHasAny(std::string_view a_name, std::string_view a_parts) {`:

A node's name has one of a comma-separated list of parts in it, any case: [Reload] sBreechLoadShapes.

**Line 1137**, before `inline float Toward(float a_share, float a_target, float dt, float a_seconds) {`:

A share (0 shut .. 1 open) moved toward its target, all the way in a_seconds.

**Line 1144**, before `inline math::Mat3 AxisTurn(math::Vec3 a_axis, float a_degrees) {`:

---- A breech learned from the game's own reload ([Reload] bLearnBreeches) ----

**Line 1146**, before `inline math::Mat3 AxisTurn(math::Vec3 a_axis, float a_degrees) {`:

A turn of a_degrees about a_axis, read the way sBreechWeapons reads "y:100": as the node log's rows, so the right-handed turn the
other way. AxisTurn({0,1,0}, d) is TurnOf's y turn.

**Line 1155**, before `inline float AxisOfTurn(const math::Mat3& a_turn, math::Vec3& a_axis) {`:

The other way: a turn as AxisTurn's axis and its degrees, 0 to 180. A turn of nothing has the y axis.

**Line 1167**, before `struct BreechRecord {`:

One NGVR-Weapons.ini sBreech, as the learning writes it and a person can edit it, fields split by '|':
  opener WeaponMagazine|turn 0 1 0 100|shift 0 0.85 0|load MoonClip:0,BulletCase:0,Bullets:0|ejector Child2|push 0 -1 0
opener: the node that turns; turn: AxisTurn's axis in the opener's own axes, then degrees; shift: how far its origin moves by then
(the pivot's drift), in its own axes; load: the names of the shapes that come out and go in; ejector and push: a node under the
opener that pushes the load out, and how far, in the opener's axes. opener, turn and load are needed.

**Line 1183**, before `inline bool Numbers(std::string_view a, float* a_out, int a_count) {`:

a_count numbers split by spaces, and nothing after them.

**Line 1193**, after `}`: namespace detail

**Line 1240**, before `struct Tracked {`:

What the learning saw of one node under the gun while the game's reload played, against where it was when the reload began.

**Line 1242**, after `int parent = -1;`: its parent's place in the list, -1 for none

**Line 1243**, after `int shapes = 0;`: shapes hanging straight off it

**Line 1244**, after `bool named = false;`: one of them is named in sBreechLoadShapes

**Line 1252**, after `float turn = 20;`: fLearnTurnDegrees: the least an opener turns

**Line 1253**, after `float slide = 2;`: fLearnSlideUnits: the most its origin drifts as it turns

**Line 1254**, after `float travel = 5;`: fLearnTravelUnits: the least a load travels out and back

**Line 1255**, after `float pushMin = 0.3f, pushMax = 3;`: an ejector slides this far

**Line 1259**, after `std::vector<int> load;`: the nodes that carry the load, the top one of each

**Line 1261**, after `bool byName = false;`: nothing travelled: the load is the shapes named in sBreechLoadShapes

**Line 1262**, after `const char* why = "";`: when nothing was learned

**Line 1265**, before `inline Learned LearnBreech(const std::vector<Tracked>& a_nodes, const LearnLimits& a_lim = {}) {`:

The opener is the highest node that turns a_lim.turn degrees or more, drifting no more than a_lim.slide, comes back, and has under
it the load: nodes with shapes that travel a_lim.travel or more and come back, taking the top one where they nest. The node that has
every shape of the gun under it is the whole gun, not an opener. Where the most loads share an opener, that one. With no travelling
load, the shapes named in sBreechLoadShapes under a turning node are the load. The ejector: a node with shapes under the opener,
not the load or on it, that slides between a_lim.pushMin and pushMax and comes back; the one that slides furthest. It may turn: the
.44's spins with the cylinder as the crane closes (lx1, rm3).

**Line 1274**, after `const auto under = [&](int i, int a_above) {`: a_above is one of i's parents

**Line 1295**, after `const auto openerOf = [&](int i) {`: the highest turning node above i

**Line 1341**, before `inline bool NameMatches(std::string_view a_name, std::string_view a_parts) {`:

---- What's in each chamber of an opening breech ([Reload] bBreeches) ----

**Line 1343**, before `inline bool NameMatches(std::string_view a_name, std::string_view a_parts) {`:

Like NameHasAny, but a part starting with '!' rules a name out: "Bullets,!SpeedLoader" takes the .44's 44MagnumBullets:0 and not the Pipe
Revolver's RevolverSpeedLoaderBullets:0.

**Line 1361**, before `struct LoadBox { math::Vec3 lo, hi; };`:

The load's shapes, by their boxes on the opener, put in chambers: shapes whose boxes touch, or come within a_gap, share one. The .44's
moon clip, cases and bullets are one load; the double-barrel's two shells are two chambers. Each shape's chamber, numbered in the order
they first come.

**Line 1386**, before `inline int BreechLoaded(bool a_perChamber, int a_loaded, int a_capacity, int a_carried) {`:

After a push into an open breech, the rounds then loaded (NVVR's Loaded): a load of all the chambers at once (a moon clip, a
speedloader, a gun of one round) fills what it holds of what's carried; one of separate chambers (the double-barrel's shells) loads one.

**Line 1394**, before `inline int SpentSince(int a_loadedAtClose, int a_count) { return a_loadedAtClose > a_count ? a_loadedAtClose - a_count : 0; }`:

[Reload] bBreechChambers, the user's NVVR design (SpentSince and the chamber order in nvvr-hands/src/MagazineLogic.h, the user's own code):
the cases fired since the gun was last closed with a_loadedAtClose in it.

**Line 1398**, before `struct ChamberSets {`:

What's in each chamber of a load of separate ones, as bits, chamber 0 the lowest. The game never says which barrel fired, so chambers 0
to a_count - 1 hold the live rounds and a_count to a_loadedAtClose - 1 the spent cases, which stay in the gun until it opens. next: the
chamber the next push fills, -1 when they're all loaded. Up to 8 chambers.

**Line 1415**, before `struct Hammer {`:

---- A single-action revolver's hammer ([Reload] bHammers) ----
The user's NVVR design (Hammer, StepHammer and HammerFell in nvvr-hands/src/MagazineLogic.h, the user's own code): a shot leaves the
hammer down and the trigger only clicks; the left grip takes it within reach and draws it a_pull back: cocked, ready to fire. share:
how far back it is, 0 down to 1 cocked, following the hand while it's held; let go short of cocked, it falls back down. a_along: how far
the hand's gone back or down since it took hold.

**Line 1450**, before `inline bool ThumbHammer(Hammer& h) {`:

[Reload] bHammerFlick: the gun hand's thumb cocks a down hammer at once; not one the other hand has hold of. True if it cocked it.

**Line 1457**, before `struct ThumbStroke {`:

[Reload] bHammerThumbStroke: the gun hand's thumb as a flick cocks the hammer, a_t seconds after it. It turns to the hammer's spur over
a_reach (thumb 0 to 1, the hammer still drawn down), draws the hammer back over a_pull (hammer 0 down to 1 cocked, the thumb on it), and
goes back to the grip over a_back. on is false before and after.

**Line 1482**, before `struct Farthest {`:

The point of a part's shapes farthest from its origin, in its axes: a hammer's spur, where the thumb draws it.

**Line 1494**, before `inline void HammerFell(Hammer& h) {`:

A shot: the hammer falls.

**Line 1499**, before `inline bool ParseHammerTurn(std::string_view a_text, math::Vec3& a_axis, float& a_degrees) {`:

sHammerTurn: an axis and degrees, as sBreech's turn reads. False for anything else, or an axis of nothing.

**Line 1507**, before `inline float HammerAlong(const math::Vec3& a_handInGun, const math::Vec3& a_grabbedInGun) {`:

How far the hand's drawn it since it took hold, from where it took hold, both in the gun's axes (+y to the muzzle, z up): back along
the barrel or down, whichever is more.

**Line 1514**, before `struct Crank {`:

[Reload] sCrankWeapons: a gun charged by a crank, as the Laser Musket is. The left grip takes the handle within reach and the hand going
round the crank's axis turns it. Each whole turn, either way round, charges one shot; a turn back undoes what's not yet a whole one, so
a hand that shakes on the handle charges nothing. total: the crank's own turn since it was taken, in degrees, for drawing it.

**Line 1547**, after `while (std::fabs(c.turned) >= 359.5f) {`: a whole turn, give or take what adding up small steps loses (run cse4: -359.99)

**Line 1553**, before `inline bool CrankAngle(const math::Vec3& a_hand, const math::Vec3& a_pivot, const math::Vec3& a_axis, float a_minRadius, float& a_degrees) {`:

Where the hand is round the crank's axis, in degrees: a_hand and a_pivot in the gun's axes, a_axis the crank's. False with the hand
within a_minRadius of the axis, where the angle means nothing.

**Line 1567**, before `inline math::Mat3 CrankTurn(const math::Vec3& a_axis, float a_degrees) { return AxisTurn(a_axis, -a_degrees); }`:

The crank's turn in its own axes for a_degrees of the hand round a_axis as CrankAngle reads it, so the handle follows the hand.
AxisTurn turns the other way about its axis (the node log's rows), hence the minus.

**Line 1570**, before `inline int Charged(int a_count, int a_capacity, int a_carried, int a_charges) {`:

How many charges a whole turn adds now: one, while the gun has room and there's a round carried for it.

**Line 1575**, after `}`: namespace ngvr::reload
