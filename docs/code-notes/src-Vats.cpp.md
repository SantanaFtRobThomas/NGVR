# Comments from src/Vats.cpp

Every comment taken out of `src/Vats.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Vats.h"`:

Vats.cpp - [VATS]: the game's VATS, changed where FO4VR changed it. See Vats.h and HANDOFF, "VATS as FO4VR has it".

The flat game's VATSMenu (1.11.240; vtable ID 853256, 0x1425418c0, RTTI .?AVVATSMenu@@) keeps its work in a private object, a
VATSMenuPrivate::VatsMenuObj (vtable 0x142541a80, RTTI .?AVVatsMenuObj@VATSMenuPrivate@@), at the menu's +0xe8: built there by the
menu's constructor (0x140b15284, 0x140b15368), read there by the menu's methods (0x140b15921, 0x140b159ef, 0x140b15da0). The object
makes the input layer as it's built (0x140b176da): every user event off, then kVATS, kMenu and kLooking (0x80a) on, and kMovement
with [VATS] bVATSMovementEvents. FO4VR 1.2.72's builds the same layer with kFighting as well (0x84a). The layer is kept at the
object's +0x1508: made there by AllocateNewLayer (0x140b17383, 0x1416688c0), turned off there for its playback (0x140b19920), let go
there as the object goes (0x140b17eec). BSInputEnableManager::EnableUserEvent is 2268263 (0x14166a620), called with the menu's
sender, 2, as the object's own calls are. The manager's own record of the layer (its debug name, 'VATS Menu Input Layer', and its
wrapper at the layer's ID) is checked before the layer is touched.

**Line 42**, after `constexpr std::uintptr_t kObjOffset = 0xe8;`: the menu's VatsMenuObj

**Line 43**, after `constexpr std::uintptr_t kObjVtable = 0x2541a80;`: VatsMenuObj's vtable, from the game's base

**Line 44**, after `constexpr std::uintptr_t kLayerOffset = 0x1508;`: the object's input layer

**Line 47**, after `const void*       g_letThrough = nullptr;`: the menu whose layer has fighting let through

**Line 48**, after `std::uint32_t     g_layerId = 0;`: that menu's input layer, when g_layerOk

**Line 50**, after `bool              g_walking = false;`: [VATS] bWalk: movement let through that layer now

**Line 51**, after `bool              g_stickGiven = false;`: [VATS] bWalk: the moving stick sent as 'Move' events last frame

**Line 52**, after `std::atomic<const void*> g_ended{ nullptr };`: the menu [VATS] bEndAtNoAP ended, cleared as VATSMenu goes

**Line 53**, after `bool              g_known = false;`: the build checked once: 1.11.240

**Line 66**, before `void ShowHands(const Settings& a_s, const char* a_where)`:

[VATS] bShowHands: the game culls the first person's root while VATS is up (vat1: 'skeleton.nif' culled, WEAPON not); FO4VR
keeps it drawn. Put back each frame after the game's update, before the eyes are drawn. The game shows it again as VATS goes.

**Line 83**, before `namespace`:

---- [VATS] fShotAPMult: AP per shot, as FO4VR takes it ----
FO4VR 1.2.72's VatsMenuObj takes each shot's AP in its BSTEventSink<WeaponFiredEvent> (0x140beeef0): the weapon's
attackActionPointCost through the game's action cost (0x1406874c0), over the shots of a VATS attack for an automatic
(0x141068470), with the perk entry point kModVATSAttackAP, times fVATSFireWeaponActionPointsMultiplier:VATS (0.75), as damage
to the player's AP. The flat game's sink (ID 2224754, the second of the vtable VTABLE::VATSMenuPrivate__VatsMenuObj[3], ID
252569) only takes fVATSAPCostWeaponThrown for a grenade or mine. Hooked here: the flat one first, then the rest of FO4VR's for
anything else, while the trigger fires in VATS. The flat twins: the action cost (ID 2209661, 0x1406f7900, the same code as
FO4VR's, calling ID 2209662 at +0x8d), the shots of an attack (ID 2224734, 0x140b16900, whose reads of uVATSNumAutoMeleeHits,
VATSLongBurstKeyword, uVATSNumAutoShots and uVATSNumLongBurstShots are checked against IDs 1263059, 4799685, 1529146 and 604937),
and the queued attack's own call of the perk entry point (0x140b1a32a): the weapon's instance, a BGSObjectInstance of the
target with no instance data, then the cost.

**Line 111**, before `std::int32_t ActionOf(int a_type)`:

The action a weapon's type counts as (ActionPoints::Action), as the action cost's own wrapper maps it.

**Line 121**, before `std::uintptr_t RipTarget(std::uintptr_t a_at, std::size_t a_disp, std::size_t a_len)`:

A rip-relative operand's target: the instruction at a_at, a_len long, its 32-bit displacement at a_disp.

**Line 148**, before `const std::uint32_t flags = inst ? inst->flags.underlying() : weapon->weaponData.flags.underlying();`:

The shots of a VATS attack, from the instance's flags or the form's, as 0x140b16900 counts them.

**Line 197**, before `void EndAtNoAP(const Settings& a_s, const void* a_menu)`:

[VATS] bEndAtNoAP: FO4VR's VatsMenuObj update (0x140bf1060) reads the player's AP each frame and, at 0 or below, calls
0x140beee50, which sends VATSMenu kHide through the UI message queue (0x1420d69e0, type 3), unless a perk's wait for a shot
in flight holds it (0x141064dc0: VATS's +0xa8 and a perk on the player, not mirrored here). Once a menu, while the trigger fires.
Run before the eyes, each frame drawn: the camera's update, where Update runs, isn't called again after VATS's first frame
(ven3: no camera line for the 7.8 s VATS was up, and this check ran once, at 70 AP).

**Line 269**, before `namespace`:

---- [VATS] bGunPick: the target the gun points at, as FO4VR picks it ----
The flat VatsMenuObj keeps VATS's targets as references at +0x220 (a BSTArray, its count at +0x230), in the order it shows them
at +0x238 (8 bytes each, the first 4 the reference's index at +0x220; their count at +0x248), and the one selected as an index
into that order at +0x1230. Its SelectTarget (ID 2224767, 0x140b1c620) takes the object and an index: it checks it against +0x248
and +0x1230, writes +0x1230, clears the part (+0x1234 to -1) and tells the menu's movie (SetSelectedPart, PartInfos). The pad's next
and previous target (ID 2224750, 0x140b1a9c0) adds 1 or -1 to +0x1230, wraps it by +0x230 and jumps to it. The object's update (ID
2224763, 0x140b1b910; the object, then the frame's seconds) finds the selected reference again at its new place after sorting
(+0x1230, +0x248, +0x238, +0x220). That update is hooked where the menu's state function (ID 2224771) calls it, at +0x60c and
+0x8b8, so the pick runs on the menu's own thread after the game's work, and selects as the game's own calls do.

**Line 284**, before `SelectTarget_t* g_selectPart = nullptr;`:

[VATS] bGunPart. The selected target's parts are at +0x318 (inline when the int at +0x310 is below 0, else a pointer there),
0x38 bytes each with the part's node at +0x8, their count at +0x698; the menu's state function (ID 2224771) projects each
node's world place (+0xa0) on this same thread (+0x1191 to +0x1206). The selected part is at +0x1234. SelectPart (ID 2224746,
0x140b19b20; the object, then the index) checks it against +0x698, writes +0x1234 and tells the movie, as the pad's own does.

**Line 290**, before `std::mutex                 g_pickMutex;`:

The menu's thread is one of the UI's job threads, alongside the main thread's use of the actors' scene graphs; it doesn't
walk them. It publishes the targets' form IDs in its order; the main thread, before the eyes, finds each one's place and
the gun's muzzle and publishes those; the menu's thread picks from the copies (FromPlaced, VatsLogic.h).

**Line 426**, before `std::atomic<std::uint32_t> g_selectedId{ 0 };`:

[VATS] bFloatChance: the target selected now, as the menu's thread finds it after the game's update (+0x1230 into the
order at +0x238, into the references at +0x220): its form ID, 0 for none. The main thread finds its head (PlaceFloat).

**Line 459**, before `std::mutex      g_floatMutex;`:

[VATS] bFloatChance, on the main thread before the eyes: FO4VR's WSVATSModel (Fallout4VR.exe 1.2.72, 0x140c916f0) places its
panel each frame at VATS's target: the node of body part 1 (Head1) of the target's part data (0x140dc0740 with 1), else its
place raised by its height (0x140dd7130), then fVATSZ:VRUI (45) up, facing the headset, with the world's up as its own, and
sized fVATSScale:VRUI (0.6) plus fDynamicScaleFactor:VRUI (0.003) a unit past fDynamicScaleMinDist:VRUI (40) from the headset.
Here the head is found the same way, else the top of the target's 3D's bound (its centre raised by its radius, no more than
fGunPickRadius), else its place.

**Line 467**, after `math::Vec3      g_floatFrom;`: the player's place, for the parts' still layout (HookedPartProject)

**Line 470**, after `std::atomic<bool> g_critArmed{ false };`: [VATS] bFireCrit: the critical button pressed, the next shot not yet made

**Line 510**, before `void PlaceTargets(const Settings& a_s, bool a_open)`:

The main thread's half, before the eyes each frame while VATS is up: each target the menu's thread last named, by its
skeleton's COM, and no bigger than fGunPickRadius: an actor's 3D bound can reach far past it (vgp5: a raider's 168 to 231
units round a middle that wandered 150 units, so the gun on the other raider picked it too). A reference with no 3D is at
its place with no radius; one that's gone is left out (FromPlaced puts it behind the gun).

**Line 561**, before `void InstallLeaveView()`:

[VATS] bLeaveView. VATS's per-frame update (ID 2224723, in VATSMenu's vtable at 0x1425418e0, on the UI's job thread) calls its
camera's update (ID 2214907) with the menu object's +0x120 unless the free camera is on. That function, once its camera node
(+0x90) is set and +0xa0 isn't 0, writes the node's turn and place, updates it, writes PlayerCamera +0x168, makes the world
camera's frustum from that field of view (ID 2317601 at +0x303, through NiCamera::SetViewFrustum), and calls 0x142183870 with
it. vez3 and vez4 caught those frustum writes on job threads 528 to 548, about once a frame, the left eye's render racing them.
The guard's branch (+0x277, je to +0x320, the step's end) becomes a jmp: the function goes on as if the flag were 0.

**Line 583**, before `using Project_t = bool(RE::NiCamera*, const RE::NiPoint3*, float*, float*, float*, float);`:

[VATS] bPartsOnOverlay. The menu's state function (ID 2224771) places the boxes over the target's parts by projecting
each part's node through the world camera (WorldRootCamera, ID 2228956, at +0x1131) with NiCamera's world-to-screen (ID
2270343, 0x1416d2270: it reads only the camera's worldToCam and port), at +0x1215, in the loop over the parts that ends in
UpdatePartPositions. The camera holds the game's whole view, which the overlay shows at fHudScale of the eye. That call gets
a copy with the overlay's frustum (markers::OverlayCamera), as the quest markers do. The same projection of the target
itself (+0xab6) is left as the game has it: given the overlay's camera too, the menu showed the other raider as the
target while the selection stayed on the one the gun picked, 30 degrees right, inside the overlay near its edge (pof1).
Why isn't known.

**Line 595**, before `std::atomic<std::uint32_t> g_partsPinned{ 0 };`:

[VATS] bFloatChance: the parts laid out round the middle of the stage as they stand round the target, seen square from the
player (its right and the world's up, fFloatPartsSpread a unit), whatever the camera does. Left to the game, with a scope the
box jumped between two places from one update to the next, and was hidden at one, so the cut often met an empty square
(vfs1, vfs3). All of them at one point (vfs4) kept the box still, but the stick no longer changed the part (vfp1): the game
picks the next part by its direction on screen. Which way is right and up on the stage is taken from the game's own
projection of the target's head and points beside it, so only the camera's turn, never its place or zoom, counts.

**Line 622**, before `float hx = 0, hy = 0, hz = 0, rx = 0, ry = 0, rz = 0, ux = 0, uy = 0, uz = 0;`:

The stage's sense of right and up, from the game's camera; kept from the last time the head was ahead of it.

**Line 633**, before `const math::Vec3 d{ a_world->x - head.x, a_world->y - head.y, a_world->z - (head.z - 50.0f) };`:

About the chest, a little below the head, at the middle.

**Line 724**, before `g_stickGiven = false;`:

VATS closed with the stick held: one 'Move' event at rest, or the player walks on until the stick moves again.

**Line 765**, before `const auto id = layer->layerID;`:

The manager keeps each layer's flags, wrapper and debug name at the layer's ID: the menu's must be the one it named.

**Line 788**, before `if (s.vatsWalk && g_layerOk) {`:

[VATS] bWalk: the stick walks while targets are picked, and not while VATS plays the shots out, as in FO4VR (the user's play
test of 2026-11-17, item 20). VATS's layer blocks movement (0x80a: looking, menus and VATS); the game's own
bVATSMovementEvents:VATS lets nothing more through (vmw1). Let through, the pad's stick still didn't walk (vwk1), nor did
the stick written into the player's controls (PlayerControls' moveInputVec, vwl1).

**Line 804**, before `const auto stick = walk ? input::LastMove() : input::Axes{};`:

In VATS the pad's stick is 'ChangePart' (vwm2's input events), so it goes as NGVR's own 'Move' events, which the player's
movement handler takes as it takes the pad's outside VATS (the user, 2026-11-18). vwm2: 960 units in 4.5 s.

**Line 808**, before `static RE::NiPoint3 s_from{};`:

[VATS] fWalkAPPerMetre: the walk costs AP by the ground it covers while the stick's sent (the user's play test of
2026-11-19, items 3 and 25), and stops when there's too little for the next step. The walk's own metres are the
player's place from frame to frame across the ground, a metre 70 units; a frame's step is short, so it's taken at once.

**Line 853**, before `struct ClothSpan`:

[Debug] bLogStretch: the user saw an NPC's head (its hair) stretch out further and further while VATS was up, and go back as it
closed (2026-11-16, F10 2332 to 2336). In the harness it's the hair's Havok cloth: FE009970's Hair_Cloth_Root 124 to 430 units
from its root (vh4), not in every load, as the dummies' looks are picked per load. Each frame in VATS, for each nearby actor
with cloth bones (a name with "Cloth"), the furthest of them from its head node; once a second the three that reached
furthest, with the least and most over that second. A head's own hair is within about 40 units of it.

**Line 951**, before `if (g_fires.load())`:

The trigger let through by Update on VATS's first frame; it's set false again as the camera's update returns after VATS.

**Line 958**, before `namespace`:

---- [VATS] bFireCrit: the critical button with bFire ----
VATSMenu's user-event handler (ID 2224757, 0x140b1ae90, the menu's input object at +0xb0) calls ApplyCritical (ID 2224752,
0x140b1aa70) on its VatsMenuObj at +0x4db for the event of that name, which VATS's map puts on the pad's X (0x4000; "context 14
map, pad (3): Cancel=0x100 Cancel=0x2000 ApplyCritical=0x4000"). ApplyCritical goes on when the meter's full (the player's
vatsCriticalCharge at +0xd48 at 100.0, or vatsCriticalCount at +0xd4c above 0) and marks VATS's queued attacks; with bFire there
are none, so the button did nothing (the user, 2026-11-19, items 2 and 26). VATS's own launch for a critical attack ORs 0x1000000
into each projectile's flags (+0x260, 0x140e5d46c), and the hit's data (0x140e3aa4f) makes a hit from such a projectile critical:
the gun's critical damage and effect. Here the button arms the meter, and the next projectile of the player's in VATS gets that
flag; the meter's spent then. VATS closing first leaves it full.

**Line 1020**, before `const int mask = GetSettings().vatsCritHands & (a_hand == GetSettings().gunHand ? 1 : 2);`:

Not full, or not the hand [VATS] sCritHand names: the press is the button's own.
