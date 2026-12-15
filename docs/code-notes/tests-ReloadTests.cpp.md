# Comments from tests/ReloadTests.cpp

The comments taken out of `tests/ReloadTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ReloadLogic.h"`:

ReloadTests.cpp - the rules of a manual reload. The first part is VRReload's own tests, as they were (../fo4-vr-plus/mods/VRReload/tests/logic_tests.cpp).

**Line 13**, after `{`: A tap: only with no target, and only if short.

**Line 23**, after `{`: A partly used pistol: the chambered round stays, and the new magazine doesn't need racking.

**Line 32**, after `f.grip = true;`: Not at the shoulder: nothing.

**Line 45**, after `{`: Fired dry: the slide locks, the new magazine waits for the slide, and the count stays 0 till then.

**Line 63**, after `{`: Seated in an emptied gun and taken out again before the slide's worked: its waiting rounds leave with it, and go back in.

**Line 83**, after `{`: The same without bPullOut: it drops at once with its waiting rounds, lost only with bLoseDropped.

**Line 91**, after `{`: A chambered round fired with the magazine out locks the slide, and doesn't read as a reload.

**Line 99**, after `{`: Dropping the held magazine goes back to Out, and another can be taken.

**Line 109**, after `{`: Short of ammo: the magazine holds what's left, and nothing can be taken with none spare.

**Line 122**, after `{`: Without the extra round, a chambered gun still totals the capacity.

**Line 130**, after `{`: The game's own reload while the magazine is out puts it back. So does changing gun.

**Line 147**, after `{`: The slide: needs nearly all of its travel, and a locked one only has to be let go.

**Line 161**, after `CHECK(!a.grabbed && !s.held);`: Nothing to rack: the grip is left alone.

**Line 163**, after `CHECK(!a.grabbed && s.pull == 3);`: Locked, and the hand isn't at it.

**Line 169**, after `{`: A gun put away part-fired comes back part-fired.

**Line 174**, before `Frame in; in.manual = true; in.count = 7;`:

The next frame's Update sees no rise, so it isn't read as the game's reload.

**Line 179**, after `{`: Put away mid-reload: the well stays empty, and a magazine in the hand is lost.

**Line 185**, after `{`: Put away seated but not racked: still waiting for the slide, and still can't fire.

**Line 191**, after `{`: Ammo gone while it was away, and a smaller magazine fitted while it was away.

**Line 198**, after `{`: Falling stops at the floor.

**Line 203**, after `{`: Out of the gun: along the well's line, with the gun, until it's its length out; then free from the mouth at that speed.

**Line 222**, after `{`: bDropLands: a magazine lies on its thinnest side; its lowest corner gives how high its origin rests.

**Line 236**, after `{`: bPullOut: held, the magazine's free in the well for the hand; let go before the hand has it, it drops.

**Line 252**, after `{`: Freed and dropped: with bLoseDropped its rounds leave the inventory as it's freed, and aren't put back.

**Line 264**, after `{`: Without bLoseDropped nothing moves in the inventory.

**Line 271**, after `{`: Empty: it drops at once.

**Line 278**, after `{`: Pulled out by the hand, stowed over the shoulder: what's in it goes back.

**Line 296**, after `{`: Pulled out and let go of anywhere else: it drops, with what's in it.

**Line 305**, after `{`: Pulled out and put back in: it goes in with what it held, not a fresh load.

**Line 314**, after `{`: A fresh one with bLoseDropped: its rounds leave as it's taken, go back as it's seated; fumbled, they're lost.

**Line 333**, after `{`: The gun put away, or the game's reload, with one out: what was taken goes back, and the gun comes back with its well empty.

**Line 347**, after `{`: bPullOut off: over the shoulder is just somewhere to drop it.

**Line 356**, after `{`: Where a magazine comes from: behind the face, not below the belt, not out at arm's length.

**Line 365**, after `{`: Forms in hex, as the ini has them.

**Line 372**, after `{`: The lists: everything by default, with the Flamer left out.

**Line 379**, before `const char* heavy = "ccbgsfo4116-heavyflamer.esl|000809";`:

plugin|id entries, beside hex: the Heavy Incinerator from a light plugin, loaded as FE 012 809.

**Line 388**, before `CHECK(Manual("*", "809", 0xFE012809, heavy));`:

A hex entry names the running id only, and a key names the plugin and its own id only.

**Line 397**, after `{`: A gun's sounds on the default's.

**Line 409**, after `CHECK(!GunSoundsFor(table, fallback, 0, "") && !GunSoundsFor(table, fallback, 0, "nope|000001"));`: "nope" and "" aren't guns

**Line 411**, before `const char* both = "463F:A,B,C,D|DLCCoast.esm|25FC4:E,,F,0|ccsbjfo4003-grenade.esl|000071:7,8,9,A";`:

A gun as plugin|id, as sWeapons takes it, among hex ones: found by its key, whatever the case and leading zeros, not by its form.

**Line 421**, before `const SoundLookup lookup = [](std::string_view a_plugin, std::uint32_t a_id, void* a_asked) -> std::uint32_t {`:

Sounds as plugin|id, the lookup standing in for the data handler: the Far Harbor sounds at load slot 03, nothing else found.

**Line 431**, before `CHECK(SoundsEnd("A,B,C,D|463F:E") == 7 && SoundsEnd("A,B") == std::string_view::npos);`:

Where a gun's sounds end: a '|' after a '.' in the place is the sound's; the next is the next gun's.

**Line 443**, after `{`: sCellWeapons: a gun, its cell's shape, and the way it runs out.

**Line 455**, after `{`: sMagazineWays: a gun's magazine out of the gun another way than -z, the Assault Rifle's to its left.

**Line 468**, after `{`: PlaceOf, [Hands] sTwoHandGrips: the Minigun's left rear handle, a point or a stretch.

**Line 485**, after `{`: sGraphEvents: the Acid Soaker's graph told it's reloaded, its events in order.

**Line 497**, after `{`: sGateShifts: the Broadsider's ball goes in on top of the barrel, 12 units back and 9 up from its seat; three numbers or none.

**Line 509**, after `{`: A way as three numbers: the Baseball Launcher's can, up and right at 45 degrees; '/' as a space; zero or junk refused.

**Line 521**, after `{`: sWellMouths: a gun's mouth in units, 0 when not listed or not a number above 0; the last entry counts.

**Line 527**, before `CoverEntry cover;`:

sCovers: node, degrees and way; the last entry for a gun counts, a broken one takes nothing.

**Line 540**, before `CHECK(CoverOf("fallout4.esm|221235:RailwayRifleLid:0:105:-x", "fallout4.esm|221235", cover) && cover.node == "RailwayRifleLid:0" &&`:

A shape's name with its own colon is the node: the degrees and the way are the last two fields (bCoverOnEject's lid).

**Line 543**, before `const char* caps = "fallout4.esm|1025ac:1,fallout4.esm|004822:0.5,fallout4.esm|00463f:12";`:

sCapacities: whole numbers of 1 or more, else the game's (0).

**Line 547**, before `CHECK(CapacityWith(6, 7, 6) == 6 && CapacityWith(6, 4, 6) == 6 && CapacityWith(0, 7, 6) == 7);`:

The listed number, but not over a mod's unlimited 0 (Never Ending); the Flare Gun's record holds 0 too, so its 1 counts.

**Line 551**, after `{`: sAmmoModelWeapons: a gun and its gate, WeaponMagazine if none is given.

**Line 564**, after `bool gun = true;`: "gun": a copy of what the gate holds in the gun's model, with or beside "all", any order

**Line 571**, after `{`: "all": the cell in the hand is as many as there's room for and to spare, all in at once.

**Line 590**, before `Gun g;`:

Loaded a round at a time with no chamber, lever or bolt: each round goes straight into the count, up to the capacity.

**Line 608**, after `{`: A cell has no chamber: all of it leaves, and seated it fires at once, as full as the capacity.

**Line 638**, after `{`: The eject button, by name.

**Line 650**, after `{`: The grip stays the reload's until it's let go, so a seated magazine doesn't turn into holding the barrel.

**Line 659**, after `{`: sSingleWeapons: plugin|id, as NGVR-Weapons.ini names weapons.

**Line 665**, before `const auto single = [](int count, bool lose) { Frame f; f.weapon = 9; f.manual = true; f.single = true; f.count = count; f.carried = 100; f.capacity =`:

[Reload] bSingleRounds: the lever-action rifle, 5 in the tube and one more in the chamber.

**Line 667**, after `{`: Topped up behind a chambered round: each goes straight into the count; with bLoseDropped it leaves the inventory as it's taken and comes back as it goes in.

**Line 680**, after `{`: Fired dry: rounds wait in the tube, the count stays 0, and the lever brings them up.

**Line 698**, after `{`: Full, or nothing to spare: no round is taken.

**Line 715**, after `{`: Let go of: over the shoulder it's put back, anywhere else it drops and with bLoseDropped it's lost. The eject button does nothing.

**Line 731**, before `f = single(2, true); f.grip = true; f.atShoulder = true;`:

Put away with a round in the hand: it goes back, and the gun comes back as it was, not with a magazine out.

**Line 739**, before `{   // The stroke: down past 0.9 and back under 0.15 works it; let go after the full stroke also does; part of the way doesn't.`:

[Reload] bWorkLever: the lever worked after every shot by the wrist, both hands on the gun.

**Line 740**, after `{`: The stroke: down past 0.9 and back under 0.15 works it; let go after the full stroke also does; part of the way doesn't.

**Line 749**, after `{`: [Reload] bWorkPump: the off hand back 7.6 of a forend's 8 cm is the full stroke; pushed home past where it took hold, it's worked.

**Line 750**, before `Lever l;`:

Back 4 cm and home again isn't; nor is the hand going forward first. No travel: no stroke.

**Line 760**, after `{`: Each shot leaves it to be worked: the trigger's withheld, a round goes into the tube in the count, and the lever chambers it.

**Line 773**, before `c = Cocked(g, 5, true);`:

Worked again with that round chambered: it's thrown out, the next fed, and with bLoseDropped it's gone.

**Line 780**, after `{`: bEmptyTubeCounts: fed into the emptied gun, the round's in the count at once; the trigger's held till the lever chambers it.

**Line 803**, after `{`: The last shot leaves it empty, as before: rounds fed wait in the tube, and the lever brings them up.

**Line 816**, after `{`: bHammerThumbStroke: the thumb reaches the spur with the hammer down, draws it back, and goes back to the grip.

**Line 827**, after `{`: Put away unworked, it comes back unworked; without bWorkLever a shot leaves the next round chambered.

**Line 837**, before `{`:

[Reload] bBoltGrabAtHandle: the knob is the point farthest from the bolt's own y, however far along it.

**Line 849**, before `{   // The stroke, in order, and the gates: no drawing back till it's turned up, no turning down till it's home.`:

[Reload] bWorkBolt: the bolt turned up 90, back 6 units, home, down.

**Line 850**, after `{`: The stroke, in order, and the gates: no drawing back till it's turned up, no turning down till it's home.

**Line 870**, before `StepBolt(b, false, true, 0, 6, 90, 6);`:

Let go part way: it stays, and taken again it goes on from there.

**Line 881**, before `Bolt d;`:

fBoltDropShare: let go home a little short of down, it drops shut, and worked if it had been back; drawn out or turned up past
the share, it stays; 0, it stays.

**Line 902**, after `{`: Each shot leaves it to be worked; worked it chambers the next; a fresh magazine in an emptied gun waits for it.

**Line 910**, before `f.count = 4; Update(g, f);`:

Unworked, the magazine out: nothing's chambered, so it all leaves with the magazine; seated again it waits for the bolt.

**Line 923**, after `{`: Breeches (the user's NVVR tests, MagazineTests.cpp): tap open, a load from the shoulder, seated, flicked shut; a load let go stays open.

**Line 939**, after `{`: A flick: 30 degrees up in 0.1 s is one; slowly, it isn't.

**Line 949**, after `{`: How a breech opens, by gun.

**Line 968**, after `{`: A turn as an axis and degrees, both ways, read as sBreechWeapons reads a letter: y:100 is RotY(-100 degrees).

**Line 985**, after `{`: An sBreech record, read and written.

**Line 1000**, after `{`: Learning a breech from what the game's reload did. The .44 as lx1 saw it: the crane turns 100 without drifting; on it the cylinder

**Line 1001**, before `std::vector<Tracked> v(9);`:

spins 54, the ejector slides 1.41 and spins with it, and the moon clip, cases and bullets fly 39 out and back; the hammer turns 45.

**Line 1004**, after `v[1] = { 0, 1, false, 100, 0, 0, 0, 0 };`: WeaponMagazine: the crane

**Line 1005**, after `v[2] = { 1, 1, false, 54, 0, 1.41f, 0, 0 };`: Child2: the ejector

**Line 1006**, after `v[3] = { 1, 1, true, 62, 26, 39, 0, 0 };`: Child3: the moon clip, tumbling as it flies

**Line 1007**, after `v[4] = { 1, 1, true, 62, 26, 39, 0, 0 };`: Child4: the cases

**Line 1008**, after `v[5] = { 1, 1, true, 62, 27, 39, 0, 0 };`: Child5: the bullets

**Line 1009**, after `v[6] = { 1, 1, false, 54, 0, 0, 0, 0 };`: Child1: the cylinder, spinning about the barrel on the crane

**Line 1010**, after `v[7] = { 0, 1, false, 45, 0, 0, 0, 0 };`: WeaponExtra1: the hammer

**Line 1031**, after `{`: The double-barrel: the hinge turns 55 with the barrels and both shells, which fly out and back on their own.

**Line 1034**, after `v[1] = { 0, 2, false, 55, 0.1f, 0, 0, 0 };`: WeaponMagazine: the hinge, with the barrels and the forend

**Line 1036**, after `v[3] = { 2, 1, true, 0, 0, 9, 0, 0 };`: Child1: ShotgunShellL

**Line 1037**, after `v[4] = { 2, 1, true, 0, 0, 9, 0, 0 };`: Child2: ShotgunShellR

**Line 1041**, before `std::vector<Tracked> w(v);`:

The whole gun turning in the reload isn't an opener: its hinge is.

**Line 1047**, before `std::vector<Tracked> g(4);`:

A lever gun: the lever turns, the rounds travel in through the gate, not on the lever.

**Line 1056**, after `{`: Which shapes are bullets, and the chambers a load's shapes make.

**Line 1060**, before `std::vector<LoadBox> b{ { { -2, -5, 0 }, { 2, -4.6f, 4 } }, { { -2, -4.8f, 0 }, { 2, -1.5f, 4 } }, { { -2, -1.5f, 0 }, { 2, -0.5f, 4 } } };`:

The .44: the moon clip at the back, the cases in it, the bullets ahead of them, touching. One chamber.

**Line 1064**, before `b = { { { -2.15f, -4.8f, 2.3f }, { -0.75f, 3.1f, 3.7f } }, { { 0.75f, -4.8f, 2.3f }, { 2.15f, 3.1f, 3.7f } } };`:

The double-barrel's two shells, side by side 2.9 apart. Two.

**Line 1069**, before `b = { { { 0, 0, 0 }, { 1, 1, 1 } }, { { 5, 0, 0 }, { 6, 1, 1 } }, { { 0.9f, 0, 0 }, { 5.1f, 1, 1 } }, { { 9, 9, 9 }, { 10, 10, 10 } } };`:

Joined through a third: 0 and 2 apart, both touching 1.

**Line 1074**, before `CHECK(BreechLoaded(false, 0, 6, 54) == 6 && BreechLoaded(false, 2, 6, 4) == 4);`:

A push: a whole load fills what's carried; a chamber's shell loads one.

**Line 1079**, before `CHECK(SpentSince(2, 1) == 1 && SpentSince(2, 0) == 2 && SpentSince(1, 2) == 0 && SpentSince(0, 0) == 0);`:

Spent and live chambers: the double-barrel closed with 2, one shot.

**Line 1099**, before `{`:

The hammer: cocked, nothing takes it; a shot drops it; taken in reach and drawn the pull back, cocked.

**Line 1120**, before `Hammer t;`:

bHammerFlick: the thumb cocks a down hammer outright; not a cocked one, nor one the other hand holds.

**Line 1129**, before `m::Mat3 rest{}, down{};`:

Run cm1's hammer on the Western Revolver: cocked at rest, turned 45 about its own x; the fire animation's down pose has it
straight. The turn from rest to down reads as AxisTurn's axis and degrees, and AxisTurn of them gives that turn back. The
log's rows go in as hands::ToXform has them, each a column.

**Line 1151**, before `CHECK(axis.x > 0.98f);`:

The default, sHammerTurn=1 0 0 45, is that turn.

**Line 1156**, after `{`: The crank: taken at the handle, a whole turn either way charges one; shaking back and forth charges nothing.

**Line 1174**, after `{`: Three turns in 30 degree steps from 180, as run cse4's hand went: three charges, though the steps add up to a hair under.

**Line 1191**, before `for (const ngvr::math::Vec3 axis : { ngvr::math::Vec3{ 1, 0, 0 }, ngvr::math::Vec3{ 0, -1, 0 }, ngvr::math::Vec3{ 0.3f, 0.2f, 0.9f } }) {`:

The drawn crank goes the hand's way: a point on it turned by CrankTurn reads that many more degrees round the axis.

**Line 1200**, after `{`: A queued mod (QueueGunMod): at once for the game's own reload, at empty for a gun loaded a round at a time, with the magazine

**Line 1201**, before `CHECK(ModWaitsFor(false, true) == ModWaits::Now && ModWaitsFor(false, false) == ModWaits::Now);`:

out and in no hand for a magazine gun; and the gun kept through it as it was, with its magazine out and its round chambered.
