# Comments from src/Lockpick.cpp

Every comment taken out of `src/Lockpick.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 21**, before `constexpr std::ptrdiff_t kPick = 0x188;      // the pick's angle, degrees, 0 straight up, + to the left`:

The menu's fields (0x14106b200 and the handlers it calls).

**Line 33**, before `std::uint32_t PinsCarried()`:

The bobby pins the player carries (form 0000000A).

**Line 63**, after `bool  g_turned = false;`: NGVR turned the lock on an earlier frame and hasn't let it go since

**Line 64**, before `float g_wristRef[2][3][3]{};`:

[Lockpick] bWrists: each hand's turn as the menu opened (or as it was first tracked after), the eased pick and turn, the rolls
last read (bLog), and the menu's last frame's time

**Line 71**, after `bool  g_wristWait = false;`: [Lockpick] bWristsWaitAfterBreak: a pin broke and the lock hand hasn't rolled back since

**Line 72**, after `bool  g_pressWait = false;`: the same for the trigger or stick: a pin broke while it turned the lock, and it hasn't been let go since

**Line 74**, after `std::atomic<bool> g_boxUp{ false };`: a message box over the lock, as its last frame saw

**Line 78**, before `constexpr std::ptrdiff_t kLockModel = 0x168, kPickModel = 0x170, kModelNode = 0x20;`:

[Lockpick] bWorld: the copies, the game's nodes they follow, and where the menu's scene stands in the world. The game's thread.

**Line 89**, after `hands::Xform              g_scene;`: the menu's scene in the world

**Line 92**, after `std::atomic<bool>         g_worldFailed{ false };`: the world's cull never reached a copy: the lock's on the panel

**Line 93**, after `bool                      g_clearedBG = false, g_clearedPause = false;`: the menu's freeze flags this took off

**Line 94**, before `RE::NiPointer<RE::NiAVObject> g_skipHidden[2];`:

[Lockpick] bSkip: the game's lock and pick culled while a skipped menu was up, and that menu's last frame

**Line 98**, before `void ClearFreezeFlags(RE::IMenu* a_menu)`:

The flat game stops drawing the world behind this menu (its freeze-frame flags: lkw1's world renders stayed at 2210 the whole
time it was up). The flags off, and the UI's counts of menus with them taken back by one, as its close would: the close then
finds them off and takes nothing. Each only while it's on, so a second call takes nothing.

**Line 123**, before `void Match(const RE::NiAVObject* a_from, RE::NiAVObject* a_to, bool a_root = false)`:

The game's tree's transforms and hidden flags onto the copy's, node for node (the copy is its clone, the same shape). The roots'
hidden flags aren't: the game's root is hidden by NGVR, the copy's always shown.

**Line 130**, before `if (auto* const ff = const_cast<RE::NiAVObject*>(a_from)->IsFadeNode()) {`:

The copy's fade as the menu's: the lock's copy was made at fade 0 and the world never brought it up, so nothing of it drew
but the pick (lkx1, lkx4: the lock's fade node 0.00, the pick's 1.00, the menu's 1.00).

**Line 151**, before `void LogCopy(const RE::NiAVObject* a_root, const RE::NiAVObject* a_obj, int a_depth = 0)`:

[Lockpick] bLog: each mesh of a copy, once: where it's drawn, its bound, hidden or not, and its skin's bones (in the copy, or
still the game's in the menu's scene).

**Line 183**, before `void PutBack(WorldPiece& a_piece)`:

A copy out of the world and the game's own shown again (hidden while the copy stood in for it), in case its menu keeps it
for the next lock.

**Line 205**, before `constexpr float kFaceBeyondRoot = -5.9f;`:

The lock's face, 6 units nearer than its root in the menu's scene once the intro's played (lkx5, 3 s in: 'lock:0' at y 64.1,
the root at 70, the pick's node at 64.3; lkw10's 87.2 was the menu's first frame, the lock still flying in).

**Line 209**, before `void PlaceScene(const RE::NiAVObject* a_lock)`:

The menu's scene placed as FO4VR places its lock model (its fLockpickModelX/Y/Z:VRUI 0, 55, -2, under the headset, at
fLockModelScale/fLockpickingScale 0.7, with the lock at its fLockPositionY:Interface -10 in it): the scene's origin
fWorldAhead ahead of the eyes and fWorldDown below them along where they face (level), its +y away from them and +z up, at
fWorldScale, the lock's root moved to fWorldLockDepth along +y in it. The flat game puts the lock at fLockPositionYWide
(70) on a wide screen, and the pick and the screwdriver with it (the same root place).

**Line 220**, before `float h = ngvr::PlayHeading();`:

Where the eyes look, level: the heading the headset's forward was laid onto, with the head's turn off that forward (in a
menu the heading stays put and the head turns alone).

**Line 232**, before `const float faceBeyond = scale * (s.lockpickWorldLockDepth + kFaceBeyondRoot);`:

How far past the scene's origin the lock's face stands, along where you face.

**Line 234**, before `float ahead = s.lockpickWorldAhead;`:

[Lockpick] fWorldClearance: nearer when what's being picked is closer than the lock's face (lkw7, lkw8: the face 72 units
ahead, behind a barricade nearer than that). Rays from the eyes past the face, at its middle and four points round it,
the nearest hit taken.

**Line 242**, after `const float side = 8 * scale / 0.7f;`: round the lock's face

**Line 256**, before `const math::Vec3 shift{ 0, s.lockpickWorldLockDepth - lock.y, 0 };`:

world(p) = origin + r * scale * (p + shift): the lock's root, and the pick's with it, at fWorldLockDepth along +y.

**Line 284**, before `const bool fresh = a_piece.from.get() == a_from && !a_piece.logged && NowMs() - a_piece.madeAt > 3000;`:

[Lockpick] bLog: the trees once the menu's intro has played (its first frame has the pick and the screwdriver where they fly
in from: lkw10's tree log at the open had the pick 22 units ahead, the stills' disparity had it at the lock).

**Line 288**, before `auto root = [](const char* a_which, RE::NiAVObject* a_o) {`:

What the world left on the copy's root since the last frame, before it's matched again.

**Line 301**, before `if (!g_worldFailed && NowMs() - a_piece.madeAt > 500) {`:

The menu draws its own lock into the UI's layer, which goes over the world with the HUD while the panel's away: the same
picture in both eyes, at no depth (lkw6: the lock's pixels the same in each eye with [Stereo] bBorrowRightEye off, the sky
92 px apart). Hidden in the menu's scene, so only the world's copy shows. If the world's cull hasn't reached the copy half
a second on (its fade node's frame count still 0, as lkx6's never drawn copy had), the lock goes back on the panel, as
without bWorld, so there's always a lock (AfterAdvance).

**Line 313**, before `const hands::Xform parentWorld = hands::ToXform(g_worldParent->world);`:

Its place in the world: the menu's scene placed, then where the game has it in that scene.

**Line 343**, before `void HookedThumbstick(void* a_user, const RE::ThumbstickEvent* a_event)`:

bVR: the pad's sticks don't turn the pick or the lock; the hands do (OnAdvance). Taken as the game takes them (+0x24 = 2).

**Line 412**, before `std::string t = "LOCKPICKING\n";`:

As long as the game's own (DLSTRINGS 0x33ac8): the box is sized for it, and a longer text ran under its OK (lkb1).

**Line 430**, before `if (const auto now = NowMs(); now - g_lastAdvance.exchange(now) > 250) {`:

A menu just opened (no frame of one for a quarter second): a grip already held as it opens isn't a squeeze in it.

**Line 450**, before `static const RE::BSFixedString& kBox = Forever<RE::BSFixedString>("MessageBoxMenu");`:

A message box over the lock, its tutorial the first time: the hands leave the lock alone while it's read (the laser's back for it).

**Line 452**, after `const bool box = s.lockpickTutorialText && menus::IsOpen(RE::UI::GetSingleton(), kBox);`: [Lockpick] bTutorialText

**Line 462**, before `if (const auto pins = PinsCarried(); pins < g_lastPins) {`:

A pin broke: the bobby pins carried fall by one. (The strain the game rumbles falls at a new turn too, lws0: not a break.)

**Line 465**, before `const bool waits = s.lockpickWrists && s.lockpickWristsWaitAfterBreak;`:

bWristsWaitAfterBreak: whichever was turning the lock waits to be let go. The trigger or stick only with bWrists, the
roll only with bWristTurnsLock.

**Line 470**, after `if (rollWait) { g_wristWait = true; g_wristTurn = 0; }`: at once, not eased: the new pin isn't turned meanwhile (lws2: to 0.22 eased)

**Line 481**, before `const auto now = NowMs();`:

[Lockpick] bWrists: each hand's roll since the menu opened, eased; the pick hand's points the pick, the lock hand's turns
the lock (the trigger and stick still do too).

**Line 494**, before `if (g_pressWait) {`:

The trigger or stick let go since a pin broke under it: it turns the lock again.

**Line 502**, before `if (!s.lockpickWristTurnsLock) {`:

bWristTurnsLock: the lock hand's roll turns the lock too. 0: only its trigger (or stick), the user's play test of
2026-11-22: "only the left wrist rolling is active, and the trigger turns the lock. It feels wrong on the right hand."

**Line 524**, before `if (turn == 0 && pickWanted && std::abs(pick - a) > 0.25f) rotatePick(a_menu, pick - a);`:

The pick held still while the lock turns, as the game's own handler has it.

**Line 527**, before `if (turn == 0 && g_turned && s.lockpickReleaseTurn) {`:

[Lockpick] bReleaseTurn: as the turn stops, the lock let go as the game's own trigger lets it go, TurnLock with 0
(0x14106d836): the strain's sound stopped (its handle at +0x198), its rumble 0, the turning flag cleared, so the lock goes
back. NGVR called it only while turning, and the user's lock stayed turned with the strain sounding on (play test of
2026-11-20, item 6 b and c).

**Line 536**, before `if (s.lockpickGripLeaves)`:

bGripLeaves: a grip squeezed while the menu is up, and let go.

**Line 548**, before `if (s.lockpickHapticStrength > 0)`:

The game's rumble, as its pad would have it: the lock turning in the lock's hand, the pick's strain in both. Each call holds
for a frame or so; the game calls them every frame they're on.

**Line 563**, before `const auto* sound = reinterpret_cast<const std::uint8_t*>(a_menu) + kStrainSound;`:

The strain's sound (BSSoundHandle at +0x198, which TurnLock with 0 stops): its id and state (1 playing).

**Line 591**, before `auto* const player = RE::PlayerCharacter::GetSingleton();`:

Hung where the player's body hangs, a world node the cull visits each frame. Not the shadow scene node: its cull visits one
more child past its own (slot 7; lkx6 the lock in its empty slot 4 never drew, lkx7 and lkx8 the pick in slot 8 never drew).

**Line 606**, before `auto* const ui = RE::UI::GetSingleton();`:

The world drawn behind the menu, or a lock in the world would never be drawn (ClearFreezeFlags).

**Line 616**, after `if (g_worldFailed) {`: the panel has it now (WorldShown), till the menu goes

**Line 620**, before `if (auto* const ui = RE::UI::GetSingleton()) {`:

The freeze flags back as the menu had them, and the UI's counts with them: without them the game draws its lock
over the eyes' pictures, not on the panel (lkx22: the panel back, the lock still over everything).

**Line 641**, before `if (auto* const movie = a_menu->uiMovie.get()) {`:

Its movie (the hint bar, the lock's backdrop): with the panel away (Terminal.cpp WorldMenus) it would go over the eyes with the
HUD. On the menu's own advance, the movie's thread; the movie goes with the menu, so nothing is put back.

**Line 647**, after `ClearFreezeFlags(a_menu);`: the world drawn behind it: frozen, the eyes went black with the panel (skl1)

**Line 648**, before `RE::NiAVObject* const models[2]{ MenuModel(a_menu, kLockModel), MenuModel(a_menu, kPickModel) };`:

Its lock and pick, culled as bWorld culls them for its copies (ShowPiece). Not there till its 3D is set up (the game's first
advance on the main thread), and gone once the success has torn it down (0x14106bd20 clears +0x168 and +0x170).

**Line 673**, before `if ((g_skipHidden[0] || g_skipHidden[1]) && NowMs() - g_lastSkipFrame.load() > 250) {`:

[Lockpick] bSkip: the game's lock and pick shown again once the skipped menu's gone, in case the next menu is given them.
