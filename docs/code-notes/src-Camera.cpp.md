# Comments from src/Camera.cpp

Every comment taken out of `src/Camera.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 40**, before `void UnstickFirstPerson()`:

[Scope] fUnstickFirstPersonSeconds: the first person's root culled for this long in plain play, the camera in first person, a
weapon drawn and no scope menu up, is shown again, here on the game's thread. Twice the user's hands and gun went for good with
that cull set and nothing clearing it, each time with a recon scope on the gun pointing at the floor ("first person: hidden at
world render 50349; camera state 0, weapon state 3", 2026-11-17 23:38:34; again at 2026-11-22 23:08:39 with
bHideFirstPersonBySwitch on, so not the scope render's own cull). Who sets it is unknown.

**Line 68**, before `std::atomic<float> g_deathGrey{ 0.0f };`:

[Camera] fDeathGreySeconds: the player's death, watched on the game's thread for the eyes' pass. The user died to their own
grenade in a test and didn't see it: NGVR keeps the view in first person through the death camera (state 11), and the game
went to its main menu with no save to load (2026-11-22, 23:20:47). They asked for the game to go black and white.

**Line 94**, before `math::Mat3 ToMat(const RE::NiMatrix3& m)`:

NiMatrix3 keeps the local axes as its rows (row-vector convention: world = local * M), seen in the game on
2026-11-04: the camera root's rows were (right, forward, up) and the NiCamera's (forward, up, right). MathLogic
works with column vectors, so the stored matrix is transposed on the way in and out.

**Line 137**, before `bool g_snapArmed = true;`:

Snap turn: a push of the turning stick ([Input] sRightStick=Turn by default) past fSnapTurnThreshold, further across than up or
down, turns the player by iSnapTurnDegrees once; the stick has to come back under the threshold before the next. The camera
follows through the heading below.

**Line 145**, before `if (workshop::StickRotates() || workshop::StickBrowses()) { g_snapArmed = false; return; }`:

The stick rotates what's held in workshop mode ([Workshop] bStickRotates), and must come back before it turns again.

**Line 152**, before `player->data.angle.z += math::Rad(static_cast<float>(s.snapTurnDegrees)) * (x > 0 ? 1.0f : -1.0f);`:

The engine's heading is clockwise from north; stick right turns right (clockwise).

**Line 159**, before `std::chrono::steady_clock::time_point g_turnLast{};`:

Smooth turn: the right stick turns the player at up to fSmoothTurnSpeed, by the real time since the last update, so it's the same
speed whatever the frame rate. Not while a menu pauses the game: the stick is the menu's then. The camera follows through the
heading, as with a snap.

**Line 170**, after `if (workshop::StickRotates() || workshop::StickBrowses()) return;`: the stick rotates what's held, or steps the menu, in workshop mode

**Line 179**, before `math::PlayAnchor  g_anchor;`:

The play space (MathLogic.h). The yaw follows the head while bHeadingFollowsHead turns the player with it.

**Line 188**, before `void RecentreChord(const Frame& a_frame)`:

Both stick clicks held: recentre. Once per hold.

**Line 201**, after `std::atomic<std::uint64_t> g_cameraSerial{ 0 };`: the frame the camera was last placed from

**Line 202**, after `std::atomic<std::uint64_t> g_poseGeneration{ 0 };`: [VR] bLatePoseWait: SetLatestPoses' count

**Line 203**, after `std::uint64_t              g_cameraPoseGeneration = 0;`: the count PlaceCameraFromNewestPose last placed the camera at

**Line 205**, after `float g_updateHeading = 0;`: the heading the last update left, with this frame's turn of the head in it

**Line 206**, before `std::atomic<bool> g_vatsHeld{ false };`:

[VATS] bKeepHeading. VATS turns the player to face its target (21.3 to 25.3 degrees in vx0) while the game has the camera
disabled, so no update follows; with [VATS] bLeaveView the view stays where it was through VATS. The first update after, the
game's first-person camera takes up the new heading and the view jumped by the turn (vx0: 31 px in the still as VATS closed).
Set while the camera's updates are skipped in VATS; the first update after puts the heading and pitch back as the view had them.

**Line 211**, after `float g_updatePitch = 0;`: the player's pitch at the last update, for the same

**Line 212**, before `std::mutex       g_rootWroteMutex;`:

[Camera] bUnwrittenRootKeepsHeading: the camera root's turn as NGVR last wrote it, from either thread, to tell whether the game has
written its own since.

**Line 220**, before `struct HeldPlace { float x = 0, y = 0, z = 0, heading = 0; };`:

[Camera] sFirstPersonStates: where the view's held, taken as a listed state begins: the player's place and the heading the last
update left. Fixed, not followed: at a death the body's flung (dth3: 286 units and from 134 to 357 degrees in 2 s), and the
view went with it. Written on the update's thread before g_heldOn.

**Line 226**, before `HeldPlace    g_followFrom;`:

[Camera] sFollowStates: the place and the body's head as the state began; the view goes as far as the head has since.

**Line 231**, before `struct TerminalHold`:

[Terminal] bKeepPlace. Activating a terminal puts the player in it as furniture: in the one frame the sit state leaves 0 the game
has moved the player onto the terminal's spot and turned them to it (run tmd5: 400 -1560 heading 0 to 343 -1433 heading 60, the
sit state 1 then 2, 3 as TerminalMenu comes up 0.7 s later), and it stays 1 to 4 until the way out ends at 0, the player left
there. So the place is the one from the update before. All on the camera update's thread.

**Line 237**, after `HeldPlace          view;`: where the view's kept and the heading it keeps

**Line 238**, after `float              angle = 0;`: the player's own heading then, to put back

**Line 239**, after `RE::TESObjectCELL* cell = nullptr;`: the cell then

**Line 241**, after `TerminalHold      g_free;`: the last update out of a terminal

**Line 243**, after `TerminalHold      g_term;`: the one kept

**Line 245**, after `RE::NiPoint3      g_written{};`: [Debug] bLogCamera: where PlaceCamera last put the root (WatchRenderCamera)

**Line 246**, after `math::Vec3        g_lean{};`: and the head's lean it added

**Line 247**, after `std::atomic<std::int64_t> g_keepEndedMs{ 0 };`: [Debug] bLogCameraAtKeep: when the last keep ended

**Line 248**, after `std::atomic<std::uint32_t> g_keepVisits{ 0 };`: and how many have begun

**Line 254**, before `bool              g_termPending = false;`:

[Terminal] bKeepBeforeWalk: the game's walking the player, perhaps to a terminal or bench: the view's kept, not yet known for one.

**Line 257**, after `bool              g_walkLetGo = false;`: a walk's keep let go while the game still walks the player: not kept again till it stops

**Line 260**, after `int               g_termLogUpdates = 0;`: [Debug] bLogCamera: updates after the release still to log the view's yaw for

**Line 262**, before `int KeptFurniture(RE::PlayerCharacter* a_player)`:

The furniture the player's in whose place NGVR keeps, from the way in to the end of the way out: 1 a terminal ([Terminal]
bKeepPlace), 2 a workbench other than the power armor station ([UI] bBenchKeepPlace: TESFurniture's bench type, set for every
bench, none for a chair or a bed), 3 any other furniture but a power armor frame (its keyword FurnitureTypePowerArmor, 0x3430B,
as ArmorSpeed reads it) or the power armor station ([Camera] bKeepPlaceInFurniture): Vault 118's door console, whose Pip-Boy plug
animation moved the view 12 units into it (the user's play test of 30 November, F10 22:17:30), a chair, a bed. 0 for none.

**Line 283**, after `int g_termKind = 1;`: the kept furniture's, for the logs

**Line 293**, before `bool IsSeat(RE::PlayerCharacter* a_player)`:

[Camera] bSeatMovesView: the player is sitting, getting into or out of a seat: kind 3 furniture whose base has any of
[Camera] sSeatKeywords, keyword editor ids or form ids in hex. Fallout4.esm marks 155 of its furniture (chairs, stools,
couches, benches, picnic tables) FurnitureClassRelaxation, and two more chairs only AnimFurnChairSitAnims. Vault 118's door console (NPCPipBoyPlugin:
AnimFurnPipBoyPlugin, FurnitureForce1stPerson) and the beds (IsSleepFurniture) have neither, so those stay kept.

**Line 324**, before `constexpr float kFurnitureRideUnits = 50.0f;`:

[Camera] bKeepPlaceInFurniture: furniture that carries the player off (a vertibird's seat) lets the view go once it has moved them
this far from where it sat them, and isn't kept again till they're out of it.

**Line 331**, before `void KeepPlaceAtTerminal(RE::PlayerCharacter* a_player)`:

[Terminal] bKeepPlace and [UI] bBenchKeepPlace, once an update before the view's placed. A bench puts the player at its spot on the
way in as a terminal does, and its way out stands them up and moves them after about half a second with the controls locked
(the user's play test of 2026-11-21: "the player physically moves... That shouldn't happen").

**Line 342**, before `static int s_movedLines = 0;`:

[Debug] bLogCameraAtKeep: the player moved, out of any kept furniture: how the game has them then, so a way in that moves
them before the keep is seen (tkk3: from 29 units away the player slid to the terminal before it). 40 lines a keep.

**Line 345**, after `static std::uint32_t s_movedLinesVisit = 0;`: a new keep, a new 40

**Line 346**, before `const bool gamesMove = g_freeSeen && s.logCameraAtKeep && s_movedLines < 40 &&`:

Only the game's moves: its pathing, or seated. The player's own walking isn't logged (it spent the 40, tkk6).

**Line 362**, before `const bool pathing = a_player->IsPathing();`:

[Terminal] bKeepBeforeWalk: the game walking the player (its pathing; the player's own stick never is, tkk6): kept from
where they stood, before the walk's first step moves the view.

**Line 366**, before `if (s.terminalKeepBeforeWalk && s.terminalKeepPlace && g_freeSeen && a_player->parentCell == g_free.cell &&`:

bKeepPlace's alone: only a terminal's way in is such a walk (a bench's, a chair's and power armor's weren't: bnq, chr, pak),
and with bKeepPlace off a terminal's view is the game's, which a hold let go at its way in would break.

**Line 415**, before `if (a_player->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) { release("the walk was to furniture not kept"); return; }`:

Sitting in something not kept (a chair, a bed, power armor): released at once, not a second on.

**Line 450**, before `if (a_player->parentCell != g_term.cell || off > s.terminalKeepPlaceMostUnits) {`:

Out of it: put the player back where the view is, facing as they faced, by the console's setpos and setangle (as the
harness places the player in every run), on the game's thread after this update. Not from another cell or from further
than fKeepPlaceMostUnits: then the view's the game's again where the player is.

**Line 478**, before `const bool back = off < 2.0f && std::fabs(math::WrapPi(a_player->data.angle.z - g_term.angle)) < math::Rad(1.0f);`:

The view stays until the player's back and facing as before, or a second on.

**Line 491**, before `void HideInFurniture(RE::PlayerCharacter* a_player)`:

[Camera] sHideInFurniture: while the view's kept (a terminal, a bench, furniture), the game's animation objects named there are
hidden. They hang from the game's animated body, no longer where the view is: Vault 118's door console hangs its Pip-Boy cable,
NiNode 'AnimObjects\pipboyPlugAnimObject.nif', straight on the first-person root for the plug (vpc1 against vpc2, batch-1928),
and it crossed the view (the user's play test of 30 November, F10 22:17:30). On both roots; hidden till the game takes it off.

**Line 543**, before `if (!o->GetAppCulled()) o->SetAppCulled(true);`:

Kept hidden till the game takes it off: the way out ends the keep while the plug's still hung (vph1: shown
again at the put-back, the anim object still there). The game hangs it culled and shows it a moment later
(vph3's tree at 9.5 s), so a show of its own after this one is undone too.

**Line 554**, before `void QuickStand(RE::PlayerCharacter* a_player)`:

[UI] bBenchQuickStand. A bench's menu closed leaves the player in its way out, the camera "animated" (state 7) and the controls
locked, for about a second (the user's play log of 2026-11-21, 10:36:50.45 to 51.45: "I'm still prevented from moving for about a
second"). As its menu closes, the game's own quick stop of the furniture (Actor::StopInteractingQuick, 0x140cdbfa0, ID 2231227,
which the game uses for an actor whose chair unloads) ends it at once: sit state 0, so [UI] bBenchKeepPlace puts the player back
the same update. Its second argument, which moves the actor to the furniture's way out, is off: the put-back places them.

**Line 585**, after `float      standHeight = 145.0f;`: the head over the feet as the seat began

**Line 587**, after `math::Vec3 shown{};`: the feet shown

**Line 588**, after `bool       latched = false;`: the way in's last feet, against the player's place, for the seated time

**Line 590**, after `bool       seated = false;`: seated in first person once: the way out's state 9 is after it

**Line 591**, after `bool       turned = false;`: bSeatTurnsView done

**Line 592**, after `int        fade = 0;`: bFadeIntoSitting: 0 none, 1 out into the seat, 2 back in, 3 out of it, 4 back in

**Line 599**, after `std::atomic<bool>  g_seatWayInBlack{ false };`: fade 1 or 3: SeatWayInBlack

**Line 600**, before `std::atomic<bool>  g_looksSeatFadeAsked{ false };`:

[Camera] bFadeIntoSitting with [Looks] bThirdPerson: the looks menu closed in the seat it opened from (Doc Crocker's chair), the
seat's way out asked to fade, and the menu's view held till it's black.

**Line 607**, before `HeldPlace         g_looks;`:

[Looks] bThirdPerson: while LooksMenu is up (the mirror, the barber, the surgeon, showlooksmenu), the game's third-person
camera, which draws the head as it should (in first person the flat game draws it as a bald pointed skull, the play test of
2026-11-20, item 4), and the view in front of the player facing them, as FO4VR's Game.PlaceHMDCharGen puts it (48 units ahead
of the player's furniture, turned round). The user's answer to Q2 of 2026-11-21: "Go with option a". The camera update's thread.

**Line 613**, after `bool              g_looksForced = false;`: the menu found the camera in first person: put back to it as it closes

**Line 614**, before `RE::NiPoint3      g_looksFrom;`:

[Looks] fSettleSeconds: the player's place and heading g_looks was last placed from, when they last moved, and how often the
view has followed them since the menu came up.

**Line 622**, before `void PlaceLooks(RE::PlayerCharacter* a_player)`:

The view in front of the player facing them. Seated ([Camera] bSeatMovesView), at the seat's feet, the body's head less its height
over the feet as the seat began, which put your eyes at the seated head: at the player's, the view was at a standing head over the
seated one in Doc Crocker's chair (the user's play test of 6 December). The seat's own view may not be there yet in
bFadeIntoSitting's black.

**Line 638**, before `bool LooksSettled()`:

[Looks] fSettleSeconds, with [Camera] bFadeIntoSitting: the looks view has had the player still that long.

**Line 653**, before `static bool s_leaving = false;`:

The menu gone with the camera forced: the view stays in front of the character till the game's camera is first person
again (lkt3: one update in third person after the close held the view at the player facing the Looks view's way, 180
degrees off), at most a second.

**Line 680**, before `if (g_looksFadeHeld) {`:

Held for the seat's fade: let go once it's black, out of the seat, or after fSitFadeMostSeconds.

**Line 692**, before `if (up && g_looksOn && s.looksSettleSeconds > 0 && !g_looksSettleSaid) {`:

[Looks] fSettleSeconds: the menu up, the view follows the player while the game still moves them. Doc Crocker's chair opens
the menu mid-sit: the view was placed from (1076.5 -707.0) heading 118.3, and the player sat at (1104.9 -673.9) heading
147.3 0.6 s later, so the view looked at the chair 48 degrees off its own way (the user's play test of 6 December, F10 19:43).
Only till they've been still that long: after that the menu's own turning of the character leaves the view where it is.

**Line 745**, before `bool FollowsBody(const RE::PlayerCamera* a_cam)`:

[Camera] sFollowStates: the game's camera is in a state listed there, other than first person.

**Line 749**, after `if (g_looksOn) return false;`: [Looks] bThirdPerson

**Line 756**, before `bool BodyHeadAt(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out)`:

The third-person model's head bone, where the animation has it.

**Line 767**, before `void UpdateSeat(const RE::PlayerCamera* a_cam, RE::PlayerCharacter* a_player)`:

[Camera] bSeatMovesView: in a seat (IsSeat) the view goes where the body's head goes. The way in walks the body from where the
game put it, turns it and sits it (camera state 9; fur0: the head from 145 units over the feet to 104.6 in 3.4 s), and the way
out stands it up. The feet under the view are the head's place less the head's height over the feet as the seat began. Seated,
in first person, the third-person head isn't updated (fur0: left 38 units from the seat), so the feet the way in ended on are
kept against the player's place. The game's jumps (the way in's first frame moved the player and body 48 units at once, the way
out's first frame had the stale head) go into an offset eased out at fSeatGlideUnitsPerSecond (SeatLogic.h), and so does the
step back to the player's own place once out. bSeatTurnsView: seated, the view faces the way the seat does, turned at once
as a snap turn is. bFadeIntoSitting: still while it fades out, moved in the black, faded back in; the same standing up.

**Line 790**, before `v.shown = g_freeSeen ? math::Vec3{ g_free.view.x, g_free.view.y, g_free.view.z } : here;`:

Where the view was: the last update out of furniture, as the way in's first frame has already moved the player.

**Line 807**, before `math::Vec3 target = here;`:

The feet the body gives: its head's, outside first person; seated in first person, the way in's last, with the player.

**Line 821**, before `const auto turn = [&] {`:

bSeatTurnsView: once seated, the way the game sits the player (at once, or in the black of bFadeIntoSitting).

**Line 830**, before `if (g_looksSeatFadeAsked.exchange(false) && v.fade != 1 && v.fade != 3) {`:

The looks menu gone in this seat (LooksPlace): the way out fades from here, timed from now.

**Line 839**, after `case 1:`: into the seat: still till black and seated, then there at once

**Line 848**, before `v.glide = {};`:

Never seated in first person: Doc Crocker's chair opens the looks menu in camera state 9 (the user's play test of
5 December, black till they left). The menu's view once the player's still in it ([Looks] fSettleSeconds: the sit
still moved them 0.6 s after the menu came up, 6 December), or the seat's at the time limit.

**Line 858**, after `case 3:`: out of the seat: still till black and out, then at the player's place

**Line 876**, before `if (s.fadeIntoSitting && v.seated && v.fade != 4 && (!first || !isSeat || sit != RE::SIT_SLEEP_STATE::kIsSitting)) {`:

bFadeIntoSitting: the way out begins (the camera leaves first person, or the sit state moves on): fade out where seated.

**Line 884**, after `const float inPhase = std::chrono::duration<float>(now - v.fadeAt).count();`: since a phase set above, if one was

**Line 888**, before `if (!isSeat && v.fade == 0 && math::Length(v.glide.offset) == 0) {`:

Out of the seat, eased back to the player's place and not fading: over. The player's heading is the view's, so it doesn't turn.

**Line 911**, before `bool HeldOverPlayer(const RE::PlayerCamera* a_cam)`:

[Camera] sFirstPersonStates: the game's camera is in a state listed there, other than first person; or in sFollowStates.

**Line 928**, after `{`: each change of the game's camera state, for the logs

**Line 936**, after `{`: Furniture, for the logs: each change of the player's sit or sleep state, or of the camera's while in furniture, then every

**Line 937**, before `static int s_sit = 0, s_cam = -2;`:

quarter second for 6 s: the furniture, where the player and the body's head are, and whether the body is culled.

**Line 972**, after `HideInFurniture(player);`: [Camera] sHideInFurniture

**Line 973**, after `UpdateSeat(a_cam, player);`: [Camera] bSeatMovesView

**Line 976**, after `{`: [Camera] sFirstPersonStates: in those states the view's held over the player (PlaceCamera), so the player's own body isn't

**Line 977**, before `static bool s_hidden = false;`:

drawn, as in first person: the game shows it outside first person, a body seen from 230 units at a death (run dth2).

**Line 991**, before `if (follows && g_heldOn && player) {`:

[Camera] sFollowStates: the view goes as far as the body's head has since the state began, in all three; the heading
stays, turned only by your own head. The player's place doesn't move through the way into power armor: the game
snaps it about (the user's log of 16:54:03: 300 units off, then where the armor is at the end) while the body's
animation carries the head.

**Line 1025**, before `if (hands::Adjusting()) g_turnLast = {};`:

In adjust mode the sticks move the grip (Hands.cpp), not the player; nor with [Laser] bHandStickSteps while the laser works a
menu, when the laser hand's stick steps the menu, even one that doesn't pause the game. The stick has to come back before a snap.

**Line 1039**, before `static bool s_recentreWaitSaid = false;`:

[Camera] bRecentreWhenWorn: a recentre asked for while the runtime says the headset isn't worn waits until it is. The 28 Nov
play: a load recentred on the headset in standby, 0.9 m from where it was then worn and turned 34 degrees, and a held turn
swung the view round a point "0.5m off my right".

**Line 1049**, before `const bool provisional = !g_anchorSet && s.recentreWhenWorn && frame.headsetOff;`:

The first anchor can't wait: there's none to draw by. Taken with the headset off, it's taken again once it's worn.
The user's 17:37 load set its first anchor during the load with the headset in standby (no earlier one).

**Line 1073**, before `const math::Mat3 gameRot = ToMat(root->world.rotate);`:

The game's own look direction this frame gives the heading the headset's forward is laid onto.

**Line 1076**, before `if (s.logCamera) {`:

[Debug] bLogCamera: how far the game's root is turned off the player's own heading, as it changes, with the weapon's
state: a draw's or a reload's animation turning the first-person camera shows here (play-test item 6, 2026-11-20).

**Line 1088**, before `if (s.headingFromPlayer && !keptFromVats && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn) {`:

[Camera] bHeadingFromPlayer: in first person, the player's own heading, the root's turn off it taken out up to
fHeadingFromPlayerMaxDegrees: a draw's or a reload's animation turns the first-person camera a little off the player (0.15
degrees and back over 0.6 s for the 10mm, wsd1), and that turn came into the view. A turn past that still turns the view, less
those degrees, so nothing jumps where it crosses them.

**Line 1111**, before `if (s.unwrittenRootKeepsHeading && !g_termOn && !g_looksOn && !g_heldOn && !g_seatOn) {`:

[Camera] bUnwrittenRootKeepsHeading: on an update where the game hasn't turned the root itself, its turn is still the one NGVR
wrote, with the head's turn off the anchor in it. While the heading doesn't follow the head (a menu's open) the anchor stays,
so reading that back as the game's adds the head's turn again each such update: as a locker's menu opened with the head
turning, frames swung up to 78 degrees and back (lkrf, play-test item 27). The heading the last update used is the game's.

**Line 1136**, before `if (s.logCamera && (g_termRestoring || g_termLogUpdates > 0)) {`:

[Debug] bLogCamera, [Terminal] bKeepPlace: the view's yaw in the world (the heading with the head's turn off the anchor)
and the player's heading, while the player's being put back and for ten updates after: the hand back from the kept heading.

**Line 1147**, before `void PlaceCamera(RE::PlayerCamera* a_cam, const Frame& a_frame, float a_heading, bool a_fromUpdate)`:

Puts the head on the camera. From the game's update, a turn of the head also turns the player and the anchor, and that's kept. From the
render thread it's only for this picture, and the next update takes up the same turn itself.

**Line 1162**, before `auto* player = RE::PlayerCharacter::GetSingleton();`:

Turning the head turns the player, and the anchor turns with it, so the view doesn't move for it: the game's forward is
where you look. Only walking around in first person: a menu or a scene has the heading to itself.

**Line 1166**, before `const bool kept = g_termOn || g_looksOn;`:

[Terminal] bKeepPlace, [UI] bBenchKeepPlace, [Looks] bThirdPerson: the kept heading stays, turned only by your own head, as in
a menu.

**Line 1170**, before `const bool seated = g_seatOn && !kept;`:

[Camera] bSeatMovesView: the seat's feet and heading, the heading turned only by your own head, as kept.

**Line 1193**, before `math::Mat3 local = world;`:

world = parentWorld * local

**Line 1198**, before `const float units = math::kUnitsPerMetre * s.worldScale;`:

Height: the headset's height above the floor plus fHeightOffset, over the player's feet (the game's own
eye height otherwise). The root's parent has no offset here (its world equals its local).

**Line 1203**, before `float armor = armorNow;`:

[Camera] bPowerArmorHeightHeld: a held view keeps the armor's height from as its hold began. The way out of the armor
has the player out of it on the frame the camera goes to state 9, or one before, so the height seen in the last 0.3 s
is the one taken.

**Line 1223**, before `static float s_drop = 0;`:

[Camera] fSneakDropCm: lowered while sneaking, eased in and out over about a fifth of a second. Actor::IsSneaking
(2207655, 0x140666050) reads the actor state's stance, [actor+0x134] & 0x3800 == 0x800, as CommonLibF4's ActorState
has it (stance at +0x0C bit 11, the state at +0x128).

**Line 1239**, before `static float s_lift = s.heightOffset;`:

A lift changed while playing (the Calibrate page's steps): the eyes' new height over the feet, as written.

**Line 1246**, before `if (s.positionalTracking) {`:

Leaning: the head's offset from the anchor. If the game hasn't set the root's position since we last did, the old offset is
still in it, so it comes off first.

**Line 1253**, before `if (seated) { at.x = g_seat.x; at.y = g_seat.y; }   // [Camera] bSeatMovesView`:

Walking, the game has the root some way behind the player (23 units at a run in 1.11.240), and swaying with its animation:
fine on a flat screen, but the view has to be over the body. In a scene or VATS, the game's place stands, unless
[Camera] sFirstPersonStates holds that state over the player too.

**Line 1256**, after `if (seated) { at.x = g_seat.x; at.y = g_seat.y; }`: [Camera] bSeatMovesView

**Line 1257**, after `else if (kept) { at.x = keptView.x; at.y = keptView.y; }`: [Terminal] bKeepPlace, [Looks] bThirdPerson

**Line 1269**, before `if (auto* worldCam = RE::Main::WorldRootCamera(); worldCam && worldCam->parent != root) {`:

The render camera may not hang off the root: set it as well.

**Line 1286**, before `if (treeguard::BeginEdit(GetSettings().treeEditsBetweenRenders)) {`:

[Camera] bTreeEditsBetweenRenders: Throw and Reload change the first-person tree, so not while the world's drawn; Grab with
them, as Throw decides first whether a grip is a grab.

**Line 1305**, after `fpcull::Update();`: [Game] bGuardFirstPersonCull, [Debug] bLogFirstPersonCull: the root taken up, its SetAppCulled hooked

**Line 1319**, before `if (GetSettings().logCamera) {`:

[Debug] bLogCamera: the player's furniture as it changes (its sit state, the reference it occupies and that one's form type,
its interacting state), with the place and heading: a terminal's way in moves the player onto its spot 0.65 s before
TerminalMenu comes up (run trm4).

**Line 1360**, before `REL::THook<void(RE::PlayerCamera*)>* g_stepUpdateHook = nullptr;`:

[VATS] bKeepUpdating. In VATS the game disables the player's camera (TESCamera::enabled, +0x30), so its per-frame update
(ID 2248327, 0x141025e20, which holds call site A) returns at once, and AfterUpdate with it. The player's camera step (ID 2232922,
0x140d5a670) still calls it each frame, at +0xc9, on the thread AfterUpdate runs on in play (ven7: 120 to 143 calls a second in
VATS, each one returning early, the camera's disabled). That call is hooked: when the update it makes doesn't reach
AfterUpdate, the hands' work runs there instead.

**Line 1376**, before `const bool run = s.vatsKeepUpdating && vats::TriggerFires();`:

Only while the trigger fires in VATS ([VATS] bFire): the flat VATS's playback is another case, not looked at.

**Line 1382**, before `physics::Update();`:

AfterUpdate's, in its order, but for melee (a hit by hand in VATS takes no AP, so it would be a free hit in slow time) and the
workshop (not in VATS). The camera itself is placed from the headset at the render, as it is whenever this update is late.

**Line 1420**, before `void RefuseVanityCamera(RE::PlayerCamera*)`:

The game's vanity camera orbits the player in third person, after two minutes with no input (a moving headset isn't
input) or whenever bForceAutoVanityMode is set. It's off for good, not a setting: the user's decision.

**Line 1429**, before `void WatchRenderCamera(RE::NiAVObject* a_root)`:

[Debug] bLogCamera: the left eye's camera as each frame renders it (Stereo.cpp CameraPlaced), against the frame before: a move of
more than 0.4 units or 0.5 degrees in one frame is logged, with where NGVR last put the root and whether a terminal or bench keeps
the view. For the lurch the user saw entering and leaving terminals (the play test of 2026-11-21, item 8): the stills, every half
second, can't show a few frames' move. A slower drift (the game's turn toward a terminal, under half a degree a frame: tka0) is
logged once it adds up to 2 units or 2 degrees since the last line, with how many frames it took.

**Line 1442**, before `struct Step { std::int64_t at; float moved, turned; };`:

Every frame's move and turn, logged or not, so a jump as a keep begins is seen: the last second's (bLogCameraAtKeep).

**Line 1449**, before `const float yaw = math::Deg(std::atan2(r.entry[0][1], r.entry[1][1]));`:

The root's forward (its y axis, as the camera axes have it by default) on the ground: its heading.

**Line 1464**, before `static std::uint32_t s_visit = 0;`:

[Debug] bLogCameraAtKeep: logged only while a terminal or bench keeps the view and a second after, its own lines each visit, the
second after its own too; each watch ends with the most it moved and turned in a frame, kept and after, logged or not.

**Line 1503**, before `int& said = atKeep && !kept ? s_saidAfter : s_said;`:

While kept, 120 lines a visit; the second after, 60 of its own; bLogCamera alone, 300.

**Line 1599**, before `static REL::THookVFT<void(RE::PlayerCamera*)> hook{ "PlayerCamera::Update", REL::Offset{ RE::VTABLE::PlayerCamera[0].offset() }, 3, &HookedUpdate };`:

TESCamera's virtual table: 0 dtor, 1 SetCameraRoot, 2 SetEnabled, 3 Update (RE/T/TESCamera.h).

**Line 1605**, before `if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {`:

The game also calls PlayerCamera::Update (0x140827c80 in 1.11.240, the vtable's slot 3) directly, bypassing the
vtable, from two places in PlayerCamera's own code: re/text.asm `call 0x140827c80` at 0x141026035 and 0x1410273a6.

**Line 1617**, before `static REL::THook<void(RE::PlayerCamera*)> vanityIdle{ "vanity camera, idle input", REL::Offset{ 0x1026554 }, 0, &RefuseVanityCamera };`:

0x14102b4a0 sets CameraStates::kAutoVanity. It has these two callers (re/text.asm, Ghidra's references): the camera's
idle-input event, whose flag allowAutoVanityMode comes from the save, and PlayerCamera's update, on bForceAutoVanityMode.
