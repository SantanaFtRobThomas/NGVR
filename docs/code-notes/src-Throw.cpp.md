# Comments from src/Throw.cpp

Every comment taken out of `src/Throw.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Throw.h"`:

Throw.cpp - [Throw]: a throwable by hand. See Throw.h, ThrowLogic.h, and HANDOFF, "Throwing by hand".

The throw is the game's own: TESObjectWEAP::Fire (ID 2198960, 0x1404799b0 in 1.11.240) with the equipped throwable, as its throw
animation's release would. From the disassembly: the weapon instance in rcx (its +0 the form, +8 the instance data), the shooter in
rdx (checked for an actor, form type 0x41), the equip index in r8d, the ammo in r9 (null: the fire finds it) and a poison on the
stack; CommonLibF4 names the ID TESObjectWEAP::Fire. Its launch is prepared at +0x285 (Hands.cpp hooks it, and hands a throw by hand
here: the origin is the hand, the angles the swing's), then made at +0x6e6, the call at 0x14047a096 to 0x140e421e0 (ID 2236958)
with a handle to fill and the launch data, whose handle the fire then looks up. That call is checked at run time before it's hooked,
and what it made is checked to be a projectile reference of the throwable's, fired by the player, before it's touched: its velocity
(Projectile +0x18c) set to the swing's, and its fuse (+0x230, explosionTimer) shortened by the cooking. The fuse to cook from is the
throwable's projectile's own timer (BGSProjectileData +0x24), when that projectile goes off on a timer (kExplosionAltTrigger).

**Line 56**, after `constexpr std::ptrdiff_t kLaunchCall = 0x6e6;`: in TESObjectWEAP::Fire: the call that makes the projectile

**Line 61**, after `std::mutex        g_updateMutex;`: Update, from the camera update, against OnLoadStarting, from the game's messages

**Line 64**, before `bool              g_onLatched = false, g_offLatched = false, g_onDown = false, g_offDown = false;`:

Each grip is ours from its press to its let-go, or not at all, so the game never sees half a press: whether it was ours at the
press, and whether it was down last frame.

**Line 67**, after `RE::TESObjectWEAP* g_heldForm = nullptr;`: the throwable that came into the hand

**Line 69**, before `struct Throwable`:

The equipped throwable: a grenade or a mine in the player's equipped items, with its equip index.

**Line 92**, before `float FuseOf(const Throwable& a_t)`:

Its fuse: its projectile's timer, if that projectile goes off on one. 0: it goes off when it hits.

**Line 97**, after `constexpr std::uint32_t kAltTrigger = 0x4;`: BGSProjectileFlags::kExplosionAltTrigger

**Line 101**, before `bool FliesAsArrow(const Throwable& a_t)`:

A knife, a dart or a stick grenade: its projectile is an arrow (PARW), with no body.

**Line 105**, after `constexpr std::uint32_t kArrow = 0x400000;`: BGSProjectileFlags::kMotionArrow

**Line 108**, before `const char* PinlessWhy(const Throwable& a_t)`:

No pin to pull: a mine ([Throw] bMinesWithoutPin), or a knife or dart, a throwable whose projectile flies as an arrow with no
timed fuse ([Throw] bThrownWeaponsWithoutPin). The stick grenades fly as arrows too, on a 5.5 s fuse, and keep theirs, as does
Weaponsmith Extended 2's explosive throwing knife (5 s). The user's weapon test of 12 December: "mines should not need the pull
the pin mechanic"; the throwing knife "shouldn't need the pin pulling".

**Line 120**, before `static const RE::BSFixedString& kHeldName = Forever<RE::BSFixedString>("NGVRThrowable");`:

---- in the hand ----

**Line 122**, after `RE::NiPointer<RE::NiAVObject>& g_held = Forever<RE::NiPointer<RE::NiAVObject>>();`: the copy in the hand

**Line 123**, after `RE::NiPointer<RE::NiAVObject>& g_hiddenWeapon = Forever<RE::NiPointer<RE::NiAVObject>>();`: the gun's node, culled while the throwable's in the hand

**Line 125**, after `m::Vec3 g_pinLocal;`: where the off hand takes its pin, on the hand bone ([Throw] sPinAt, else its middle)

**Line 127**, after `m::Vec3 g_flameLocal;`: and its flame's lighting point on the off hand's bone ([Throw] sLighterFlameAt)

**Line 128**, after `bool    g_flameUp = false;`: the lighter's flame stands up ([Throw] bLighterFlameUp)

**Line 129**, after `m::Vec3 g_flameBaseLocal;`: and then its billboard's place on the off hand's bone,

**Line 130**, after `float   g_flameRise = 0;`: and its lighting point's height over that, up the world's up, in the bone's units

**Line 131**, before `struct HeldBox`:

For the fingers (FingerBox, from the hands' update): which hand holds it, where on the bone and how round, in the bone's units.

**Line 137**, after `bool          fitted = false;`: [Throw] bFingersFitModel: lo to hi, its own shapes' box in its frame, put on the bone by hold

**Line 154**, before `RE::NiPointer<RE::NiAVObject>& g_pin = Forever<RE::NiPointer<RE::NiAVObject>>();`:

[Throw] sPinModel: the pin's stand-in in the off hand.

**Line 156**, after `RE::NiPointer<RE::NiAVObject>& g_pinShape = Forever<RE::NiPointer<RE::NiAVObject>>();`: [Throw] sPinParts: the pin's own shape, on the off hand's bone

**Line 170**, before `std::vector<std::string> Split(const std::string& a_s, char a_by)`:

---- [Throw] sPinParts: the throwable's own pin and ring, taken off its model at the pull and held in the off hand ----
The game's grenades are one shape, pin and all (GrenadeFrag.nif: one BSTriShape of 862 vertices), but the pin's pieces are
parts of it that touch nothing else: a ring of 123 vertices and a pin of 64 (read from the model). The parts inside the box
sPinParts gives for the throwable's model become a shape of their own, the rest another that takes the original's place in
the hand. Each is a copy of the original shape (its shader and material as the game set them up) drawing only its triangles
(ShapeOf). The pin's shape goes onto the off hand's bone where it was on the throwable, so it's pulled away.

**Line 189**, before `bool PinBoxOf(const std::string& a_entry, PinBox& a_out)`:

One model|xmin,ymin,zmin,xmax,ymax,zmax entry, the model trimmed as written. False if it isn't one.

**Line 199**, before `std::vector<shape::Box> PinBoxesFor(const char* a_model)`:

Every box sPinParts gives a model: the flash bang's two rings are one box, and each ring's pin, through the fuse head, its own.

**Line 214**, before `bool HoldFor(const char* a_model, float (&a_out)[6])`:

[Throw] sHoldModels: the throwable's own hold, model|x,y,z,pitch,yaw,roll, the model as its form names it. False if none.

**Line 230**, before `bool PinAtFor(const char* a_model, m::Vec3& a_out)`:

[Throw] sPinAt: where on its own model the off hand takes the pin, model|x,y,z, the model as its form names it. False if none.

**Line 246**, before `bool LitFor(const char* a_model)`:

[Throw] sLitModels: the models, as their forms name them, lit at the pull instead of pinned.

**Line 264**, before `void Shapes(RE::NiAVObject* a_object, std::vector<RE::BSTriShape*>& a_out, int a_depth = 0)`:

Every shape under a_object, depth first, as FirstShape finds the first.

**Line 278**, before `void ModelBox(RE::NiAVObject* a_object, const RE::NiAVObject* a_top, shape::Box& a_box, int& a_unread, int a_depth = 0)`:

[Throw] bFingersFitModel: the box round the points of every shape under a_object, on a_top's frame, a_top's own place left out (the
hold replaces it). Shapes whose points aren't on the CPU, or are skinned, are counted in a_unread.

**Line 317**, before `struct OwnGeometry`:

A copy of a_like drawing only a_mesh's triangles flagged a_want: the original's vertex buffer, and an index buffer of its own
(the renderer's CreateTriShape never returned, from the camera's update or an F4SE task: tpp2, tpp3). The copy's renderer
data is NGVR's while it shows; the original's is put back before the copy goes (PutBackGeometry), so the game frees only
what it made.

**Line 384**, before `m::Vec3 PalmPlace(int a_side, const float* a_hold)`:

A hold's place (as sHold) from the palm, on the hand's bone. [Hands] bMirrorByShape: the off hand's, so the left's: the right's is
that across the bones (MirrorLogic.h).

**Line 395**, before `mirror::Plane PlaneOfModel(const std::string& a_model, RE::NiAVObject* a_copy, int& a_meshes)`:

[Hands] bMirrorByShape: the plane a_model's copy is the same either side of (hands::MirrorPlaneOf), found once a session: 2 to 5 ms.

**Line 408**, before `m::Vec3 KeepPinInFingers(int a_side)`:

[Throw] bPinInFingers: the pulled pin hooked on the middle finger's knuckle as it's drawn now, or at sPinHold's
place when NGVR hasn't posed the fingers. Returns where its middle is, on the hand's bone.

**Line 414**, before `if (!hands::KnuckleInHand(a_side, at)) at = PalmPlace(a_side, GetSettings().throwPinHold);`:

Its middle on the skin, half of it out: 0.4 of its radius off, air showed between them (pinh1); in the crook, it was hidden (ping1).

**Line 423**, before `bool ShowOwnPin(int a_side)`:

At the pull: the pin's parts off the throwable in the hand onto the off hand. False if sPinParts has nothing for it.

**Line 432**, before `std::vector<RE::BSTriShape*> shapes;`:

The first of its shapes with some of its parts in the box and some not: the MIRV's (DLC04\Weapons\RaiderGrenades\
MIRVGrenadeFrag.nif) first ten are its bomblets, the frag grenade's body with its ring the eleventh (the user, 2026-11-17:
"the mirv frag has a pin, but it falls back to the wedding ring").

**Line 471**, before `auto* const parent = original->parent;`:

The rest where the original was; the original hidden.

**Line 473**, before `auto* const onBone = HandBone(g_onSide);`:

Where the original is, from the throwing hand and the locals below its bone, both hands as hands::WorldHand gives them,
in one space: the copy's own world place isn't kept (HeldAt), and from it the pin went 40 units off the off hand (tpp4).

**Line 486**, before `hands::Xform onHand = hands::Compose(hands::Inverse(offHandAt), originalWorld);`:

The pin on the off hand's bone, turned as it is on the throwable now. Its middle goes to the fingers: it kept its gap from the
hand, up to fPinReachCm and the pin's own way off the throwable's middle, and hung in the air beside it (the user's weapon
test of 13 December, the Pulse Grenade: "it floats near the left hand").

**Line 502**, before `RE::NiAVObject* ModelInHand(int a_side, const std::string& a_model, const float* a_hold, float a_scale, const char* a_key, m::Vec3* a_point = nullptr,`:

A model loaded into a hand (sPinModel, sLighterModel), held from its palm at a_hold (as sHold) and a_scale; null if it won't load.
a_point, if given, is a place on the model, turned into the same place on the hand's bone. a_part: only a part of it will show, its
middle on the model's origin (PartsOnly).

**Line 528**, before `bool skinned = false;`:

A worn model (Clothes\Ring\WornRing.nif) is skinned to the body's bones and draws nothing loose (tpn1 to tpn4).

**Line 543**, before `if (a_side == 1 && s.mirrorByShape) {`:

[Hands] bMirrorByShape: the hold is the off hand's, the left's, and left-handed that's the right hand.

**Line 564**, before `bool PartsOnly(RE::NiAVObject* a_copy, const PinBox& a_box)`:

[Throw] sPinModel as model|box: only the model's parts in the box are drawn, their middle on the model's origin, so sPinHold
places them. The first of its shapes with parts in the box gives them, a copy drawing only those (ShapeOf), and every shape of
the model is hidden. The user, 2026-12-08: a throwable with no pin of its own shows the frag grenade's, not the wedding ring.

**Line 587**, before `hands::Xform onRoot = ChainTo(candidate, a_copy);`:

Its place under the root, moved so the parts' middle (the copy's bound, ShapeOf) is on the root's origin.

**Line 616**, before `void ShowLighter(int a_side)`:

[Throw] sLighterModel: with a throwable that's lit (sLitModels) in the hand, a lighter in the other, from the summon to the throw
(the user, 2026-11-17, item 16: "it would be nice if the left hand had a lighter in it"). It takes the pin's place, as nothing
is pinned then.

**Line 628**, before `int changed = 0;`:

[Throw] bLighterFlameUp: the flame stands up in the world, as a flame does, whichever way the lighter's held. LighterOn.nif's
flame is a billboard of mode 1 (NiBillboardNode 'flame'), which the game turns about one of the node's own level axes to
face the eye (0x1416dbc80, from its UpdateWorldData), so the flame leaned with the lighter and was edge on from some sides
(the user's F10s of 19 Nov 12:32, item 12). Mode 5 there drops the node's turn for the world's axes and turns it about the
world's up to face the eye, the way the flame's card faces (lfu7: as full as the model's own). Its place is still the
lighter's top. Its glow (mode 4) is left alone. Tried first: the node or its parent turned upright each frame (lfu1, lfu3),
mode 0 (lfu2), and mode 5 with the card turned a quarter (lfu5): edge on or gone.

**Line 642**, before `if (!g_flameUp) {`:

Where its flame lights things, standing up: sLighterFlameAt's height over the billboard, from its place.

**Line 661**, before `void PlayPinSound()`:

[Throw] sPinSound, as plugin|id.

**Line 683**, before `RE::NiPointer<RE::NiAVObject>& g_flames = Forever<RE::NiPointer<RE::NiAVObject>>();`:

---- [Throw] sLitModels: the rag lit at the pull ----
The molotov has no pin: its rag is lit. The game's flames aren't on the model in the hand (MolotovCocktail.nif) but on its
projectile's (MolotovCocktailProjectile.nif: a glow at the wick, the wick's own and four flames, each drawn by an effect shader).
At the pull a copy of the projectile's model, its own lit shapes (the bottle, its labels and its wick) hidden, joins the copy in
the hand, moved by where the two models have the shape they share: the projectile's has the bottle 3.2 lower on its root. Its
addon nodes (a small fire's particles, and what else they name) aren't made, so there's no light from it.

**Line 696**, before `struct ShapeAt`:

Each lit shape's vertex count and its bound's middle on a_root's frame (a_root's own local left out), and how many are drawn by
an effect shader; a_cullLit hides the lit ones.

**Line 794**, before `bool Draws(const RE::NiAVObject* a_object)`:

The throwable's own model, copied onto the hand bone at [Throw] sHold, and the gun hidden.
Whether a model has a shape to draw.

**Line 821**, before `bool asProjectile = false;`:

[Throw] bModelFromProjectile: a model that draws nothing is held as its projectile's. Weaponsmith Extended 2's throwing knives
are a dummy (ThrownKnifeDummy.nif: a node, no shapes) their mods hang the blade and handle on; their projectile's model has
both (the user's weapon test of 12 December: "no model in hand").

**Line 844**, before `const auto strip = [](auto&& a_self, RE::NiAVObject* a_object) -> void {`:

Drawn only: no collision of its own in the hand.

**Line 855**, before `float own[6]{};`:

In the palm: Grab's palm point ([Grab] fPalmUnits along the hand bone), moved the way the palm faces by Grab's seat and a
little more for the throwable's own half, then sHold, or the model's own from sHoldModels.

**Line 859**, before `if (s.throwSavedHolds && a_t.form) {`:

[Throw] bSavedHolds: the throwable's own hold in its section of NGVR-Weapons.ini (magpose writes sThrowHold), before sHoldModels.

**Line 869**, before `std::array<float, 15> savedFingers{};`:

[Throw] bSavedFingers: the holding hand's fingers from the throwable's own sThrowFingers, beside its sThrowHold.

**Line 882**, before `if (hasFingers && hands::SavedWeaponValue(key, "sThrowThumb", text)) {`:

And its sThrowThumb: FRIK's open to closed path can't take the thumb's root where the game's throw has it (44 degrees
off it), and on that path the thumb lies inside a molotov's bottle at any curl, so magpose saves the turn past it.

**Line 894**, before `float knifeAlong = 0, knifeHold[6]{};`:

A throwing knife by its handle ([Throw] fKnifeHoldFromBack), turned by sKnifeHold. An arrow flies along its model's y, so its
point's at the front of it and its handle at the back; held by its middle, the hand was round the blade's root (tbk3, tbk4), and by
the repo's sHold, unturned, the blade ran back through the wrist (tbq1, tbq2). The darts, 14 units long, aren't knives.

**Line 913**, before `const bool mirrored = a_side == 0 && s.mirrorByShape;`:

[Hands] bMirrorByShape: every hold is the right hand's, and the left has it as it looks in a mirror (MirrorLogic.h). By the same
numbers it was upside down there: the hands' bones run against each other across the palm.

**Line 928**, before `const auto& bound = loaded->worldBound;`:

Its bounds, from the model as loaded (its own frame): the fingers close on the sphere round its middle.

**Line 932**, before `const m::Vec3 inModel = hands::Apply(hands::Inverse(hands::ToXform(loaded->world)), m::Vec3{ bound.center.x, bound.center.y, bound.center.z });`:

The bound is the loaded model's, its root's own transform in it; the copy's root is set to the hold above, the model's
own turn dropped (the molotov's root turns it 90 degrees: its middle came 14 units off the drawn bottle, tsm3).

**Line 936**, before `shape::Box modelBox;`:

[Throw] bFingersFitModel: its own shapes' box, for the fingers, turned as it's held; the sphere's cube was 8 units across the frag
grenade's 4.2 to 5.5 and the fingers stopped nearly open (frg2: 0.21 0.17 0.17 0.08).

**Line 954**, before `m::Vec3 pinAt;`:

The pin's place, from the model's own frame as the hold puts it on the bone: the molotov's rag, at its neck, is 16 cm from
its middle, past fPinReachCm (the user's play test of 2026-11-16).

**Line 976**, before `bool HeldAt(int a_side, m::Vec3& a_out, bool a_pin = false)`:

Where the throwable is: the hand bone's place with the hold. False with no hand bone.
The first person's tree is drawn in a space of its own, near its origin (the flipbook's 'skeleton.nif' at (0 0 27)), so the
copy's own world place isn't the game world's (thr5: 1723 m off): the hand's world place with the copy's place on it is.

**Line 987**, before `constexpr int kFlightSamples = 10;`:

---- the throw ----
The last throw's flight, at 0.1 to 5 s out: where it is, its velocity and its fuse, till it's gone (gone off, or stopped).

**Line 997**, before `bool                cookPending = false;`:

[Throw] bCook: the cooking to take off its fuse. The game starts the fuse after the launch, so it's taken off on the first
frame the fuse is set (thr2: no fuse at the launch, 2.41 s left 0.11 s out of its 2.5).

**Line 1001**, before `bool                speedPending = false;`:

[Throw] bSetVelocity: a grenade flies as its physics body, which the game starts at 0.6 to 0.75 of its projectile's own
velocity (thr2, thr4: 8.4 and 11 m/s across for 14.1 and 18.8 asked), so the body's set on the first frame it has one.

**Line 1005**, before `bool                keepSpeed = false;`:

[Throw] bKeepSpeed: the body's air drag taken back each frame till it first hits something (thr8: set to 15 m/s it was
down to 12.4 at 0.1 s and 5.4 at 0.5 s, and landed 6.5 m out), so it flies as thrown.

**Line 1008**, before `bool                arrow = false;`:

[Throw] bArrowsFlyAsThrown: an arrow (a knife, a dart, a stick grenade) has no body. The game sets its velocity again after
the launch, at 0.7 of what's asked, and drops it at its projectile's share of gravity, half (tbk1: 963 units a second asked,
667 flown, falling at 345 a second squared), so its velocity's written each frame till it hits: the throw's, and the world's fall.

**Line 1012**, after `m::Vec3             lastSet;`: the velocity set last frame

**Line 1015**, after `float               flown = 0;`: its flight's seconds, by how far it went (VATS holds it still: vke5)

**Line 1016**, before `bool                object = false;`:

[Throw] bThrownAsObjects: a knife, a dart or a stick grenade, made as a grenade, so it has a body: how its model's root was
held, the spin it leaves with and how it was going last frame.

**Line 1022**, after `m::Vec3             goingAt;`: and its middle, world units

**Line 1023**, after `m::Vec3             clearAt;`: its middle when it was last clear of the world

**Line 1026**, after `constexpr float kGravity = 9.81f * m::kUnitsPerMetre;`: Havok's, units a second squared (thr4's flight fits 9.3 to 10)

**Line 1029**, before `std::atomic<RE::Projectile*> g_object{ nullptr };   // the one in flight`:

[Throw] bThrownAsObjects. A knife's, a dart's or a stick grenade's projectile is an arrow: no body, so it can't tumble, bounce or
lie down. Which class the game makes is read from its record's motion bits at the launch (0x140e421e0), so the throw is launched
with the grenade's there instead, put back right after, and the game makes it one with its model's own body. What such a grenade
strikes it doesn't cut: so when it hits somebody (HookedImpact, which may be on a physics thread) the game's own arrow is launched
there the same way it was going, on the next update, and takes its place, with the weapon's damage, its effects and its fuse.

**Line 1034**, after `std::atomic<RE::Projectile*> g_object{ nullptr };`: the one in flight

**Line 1035**, after `std::atomic<const RE::TESObjectREFR*> g_justThrown{ nullptr };`: JustThrown: the last throw's, only compared

**Line 1049**, before `struct Lying`:

The thrown ones still about. A projectile's record says how long one lasts; an arrow takes no notice, and Weaponsmith Extended 2's
throwing knives say half a second, which as a grenade ended them in the air (obj5, obj6). They last what the rest do instead.

**Line 1073**, before `bool NoLayer(RE::Projectile* a_p)`:

Its record names no collision layer, as an arrow needs none: the Jk knives flew through the raider and the walls (obj6). The other
throwables' is L_WEAPON.

**Line 1080**, before `bool GoesOffOnTheGround(const RE::BGSProjectile* a_record)`:

It goes off on what it lands on: an explosion with no fuse, and one that does something (the venomous knife's is the game's 1-point
stagger, for whom it strikes: on the ground it only lies there).

**Line 1099**, before `struct Watch`:

[Throw] bLog: the player's last grenade or mine, thrown by hand or by the game's own throw, followed till it's gone: each change of
its state, its fuse and whoever is nearest it, to hold one kind of throw against the other (a mine lies, arms, is set off and is
disarmed as the game has it).

**Line 1181**, before `const auto type = object ? object->GetFormType() : RE::ENUM_FORM_ID::kNONE;`:

An arrow (a knife, a dart, a stick grenade) is followed too: it has no body, and flies by the velocity set at its launch.

**Line 1203**, before `m::Vec3     going = m::Length(g_flight.going) > 1 ? g_flight.going : g_flight.velocity;`:

As it was going before the hit: the body's own has been turned back by it.

**Line 1208**, before `if (!struck.on && hasBody && !g_flight.speedPending && m::Length(g_flight.going) > 1) {`:

The game tells its own grenades of what they land on, but not of somebody (obja: off the raider's chest at 10.8 m/s, no
impact): whom it met is found by how its way changed, as [Grab] bThrownHurts finds whom a grabbed thing's thrown at.

**Line 1223**, before `constexpr float kThrough = 1.5f;   // units: less is only lying on it`:

Thin and fast, it can go into a floor or a wall point first and sink through (objl: 63 units under the floor, till the game
brought it back 30 over it): then it's put back on the side it came from, all of it clear, and off it.

**Line 1232**, before `const m::Vec3 to = m::Add(point, m::Scale(normal, kClear));`:

And laid along it, its length its model's y: on its tip it went in again (objs).

**Line 1249**, before `if (static std::string s_path; GetSettings().throwLog && !g_flight.speedPending && !g_flight.keepSpeed) {`:

[Throw] bLog: where it goes in the second after its first hit, each frame: does it go into what it lands on?

**Line 1267**, before `if (who && struck.onWay) {`:

Toward a hand's breadth inside them from where it touched: it may have only brushed them, and the game's own, a line, then
passes them by (objg, over the raider's head).

**Line 1295**, before `const float dt = std::chrono::duration<float>(now - g_flight.lastAt).count();`:

The time it flew by how far it went, as a body's below: VATS holds it still.

**Line 1313**, before `if (auto* const node = g_flight.object ? p->Get3D() : nullptr) {`:

Its middle where the held one's was: what flies can be another model than what's held, with its own origin (the plain throwing
knife's are 6 units apart, objmid1).

**Line 1334**, before `const float dt = std::chrono::duration<float>(now - g_flight.lastAt).count();`:

Free flight since last frame: what was set, less the drag, plus gravity. Anything else is a hit, and from there it's
the game's.
Gravity for the time it flew, by how far it went along what was set, not by a clock. While VATSMenu is up the body is
held still though the game's clock runs at x0.04 (vke5: 0.00 m in 10 s of VATS). By the real second it was falling at
887 u/s 1.5 s into VATS (vke3); by the game's clock at 144 u/s after 10 s, and it landed 2.1 m out where thr14's went 3.9.

**Line 1345**, before `const float most = g_flight.object ? 2.5f * dt * m::Length(g_flight.lastSet) + 20 : 0.25f * m::Length(g_flight.lastSet) + 50;`:

A knife's tip that touches slows it less than a grenade's round side: its speed put back then drove it into the floor (objn:
half in, then down through it). The drag takes about a fiftieth a 72nd of a second (thr8).

**Line 1384**, after `bool         object = false;`: [Throw] bThrownAsObjects: launched as a grenade, from how it's held

**Line 1389**, after `bool            g_launched = false;`: the armed throw's projectile was made

**Line 1446**, before `auto* const base = p->GetObjectReference() ? p->GetObjectReference()->As<RE::BGSProjectile>() : nullptr;`:

The game gives it its velocity after this, along the launch's angles (TakeLaunch: the swing's), at its projectile's speed:
thr1, a mine set to 700 u/s, flew at 400. The speed's share of the projectile's own is its speed multiplier.

**Line 1477**, before `using AddImpact_t = std::uint32_t(RE::Projectile*, const RE::Projectile::ImpactCreation&);`:

[Throw] bLog: what a throw of the player's hits, as the game adds the impact: GrenadeProjectile::AddImpact, slot 0xE4 as
AimLog.cpp has Projectile's, with who was hit, the body and its filter's layer.

**Line 1496**, before `if (a_this && a_this == g_object.load() && a_impact.collidee && a_impact.collidee->IsActor()) {`:

[Throw] bThrownAsObjects: somebody it strikes is the game's own projectile's, launched on the next update (Follow). None of the
game's grenade's: one impact is all that keeps, and it stops the body dead.

**Line 1505**, before `if (a_this && a_this->GetFormType() == RE::ENUM_FORM_ID::kPGRE) {`:

And on the ground, one with nothing to go off only lies where it stops.

**Line 1516**, before `using FireFn = void(const void* a_instance, RE::TESObjectREFR* a_shooter, std::uint32_t a_equipIndex, RE::TESAmmo* a_ammo, RE::AlchemyItem* a_poison);`:

The game's fire, guarded: a fault in it turns throwing by hand off rather than taking the game down. Nothing here to unwind,
so the equip index goes as the 32 bits it is (r8d) rather than as its class.

**Line 1525**, after `return 1;`: EXCEPTION_EXECUTE_HANDLER

**Line 1546**, before `bool CallKill(void (*a_kill)(RE::Projectile*), RE::Projectile* a_p)`:

Projectile::Kill, ID 2236961 (0x140e43740): gone, with nothing set off.

**Line 1557**, before `bool LaunchArrow(RE::Projectile* a_object, const m::Vec3& a_from, const m::Vec3& a_velocity, const char* a_why)`:

[Throw] bThrownAsObjects: the game's own projectile, an arrow, in place of a_object: from a_from at a_velocity (world units, a
second), with what's left of its fuse. Follow keeps it to its flight from there, as it does any arrow ([Throw] bArrowsFlyAsThrown).

**Line 1583**, before `const bool  fused = record && (record->data.flags & static_cast<std::uint32_t>(RE::BGSProjectile::BGSProjectileFlags::kExplosionAltTrigger)) && record`:

Its fuse, if it has one: what the first's had left.

**Line 1602**, before `bool FireNow(const Throwable& a_t, const m::Vec3& a_from, const m::Vec3& a_velocity, float a_cooked, float a_budget, const char* a_why,`:

The game's fire of the throwable, from the hand along a_velocity. On the main thread, outside the fire's own handling. a_root and
a_spin: how its model's root was held and how it turned, for one that leaves as an object ([Throw] bThrownAsObjects).

**Line 1631**, before `bool removed = false;`:

One goes: the fire's own, if it took one, or one taken here.

**Line 1647**, before `void TestThrow(const ngvr::Settings& a_s, RE::PlayerCharacter* a_player)`:

[Debug] sTestThrow: seconds after the load, metres a second, degrees up: the equipped throwable thrown once from the on-hand
along the headset's heading, with no buttons.

**Line 1658**, before `m::Vec3 ahead = m::Scale(m::Column(head.r, 2), -1);`:

The head's forward is its -z (x right, y up, z back), flattened to a heading, then raised.

**Line 1672**, before `grab::Recent     g_swing;`:

[Throw] bThrownAsObjects: its middle beside the player, and how the hand turned, as [Grab] keeps a held thing's.

**Line 1679**, before `m::Vec3 g_lastRoot, g_run;`:

[Throw] bFromPlayer: the camera root's place last frame, and its velocity (game units a second) as the last frame had it.

**Line 1681**, after `std::atomic<int> g_claimSide{ -1 };`: [Throw] bBeforeHolsters: the hand at sBack with a throwable to take, this frame

**Line 1698**, after `if (held.fitted) {`: [Throw] bFingersFitModel: its own box, put on the bone by its hold

**Line 1725**, before `const float flip = a_side == 1 ? -1.0f : 1.0f;`:

The hands' bones are mirror images across their z, so the right's turn is the left's mirrored: -pitch, -yaw, roll.

**Line 1791**, before `if (!s.throwInVats) {`:

[Throw] bInVats=0: nothing taken from behind the back while VATS is up, and one in the hand goes back as it opens (the user,
2026-11-16: grenades suppressed in VATS for now). The game's own VATS throw is untouched.

**Line 1808**, before `if (g_state.stage != Stage::kIdle && (!equipped || t.form != g_heldForm || CountOf(player, g_heldForm) <= 0)) {`:

The one in the hand is no longer what's equipped, or none are left (a menu took it): it goes back, the grips still ours
till they're let go.

**Line 1835**, before `if (atPlace && in.have && s.throwBeforeHolsters) g_claimSide = on;`:

[Throw] bBeforeHolsters: there, with one to take, the grip is the throw's and [Holsters] leaves it (Holsters.cpp). Else
a hand in a slot that would holster or draw isn't reaching for a throwable.

**Line 1839**, before `if (in.onGrip && !g_onDown && in.have && !in.atBack && g_state.stage == Stage::kIdle && from.forward < 0)`:

A grip behind the eyes with one to take that takes nothing: where the hand was, to tune sBack from (the user's reach of
2026-11-24 was logged only by [Holsters], which measures another point).

**Line 1850**, before `m::Vec3 rootAt = hand.t;`:

[Throw] bFromPlayer: the player's own movement, as the camera root's place the hands are placed from (Grab.cpp's
bKeepUpWithPlayer reads it so), is taken off the hand's, so fStrength and the speeds are the swing's alone, and it's added back
as it is at the launch: a grenade thrown running went at fStrength times the run (the user's play test of 28 November, Q5:
grenades as [Grab] bThrowFromPlayer). A step longer than a run's (a teleport, a load) is none.

**Line 1868**, before `g_swing.Push(clock, m::Sub(hands::Apply(hand, g_heldLocal), s.throwFromPlayer ? rootAt : m::Vec3{}));`:

With bFromPlayer off the run's the throw's, as it is for the rest.

**Line 1877**, before `if (g_state.stage != Stage::kIdle && HeldAt(on, heldAt, true) && hands::WorldHand(off, offHand)) {`:

From the off-hand's palm, where Grab takes things, to the throwable.

**Line 1881**, before `static float s_logSince = 0;`:

[Throw] bLog: once a second while it's in the hand, the way from the off hand's palm to where it takes the pin, in the
headset's axes, so a test's fake hand can be put there.

**Line 1892**, before `if (s.throwLightReachCm > 0 && g_lighterIn && g_pin && (g_state.stage == Stage::kHeld || g_state.stage == Stage::kPinning)) {`:

[Throw] fLightReachCm: the lighter's flame held to the rag lights it, as a real one would, with no grab (the user, 2026-11-19,
item 12: "holding it to the end of the molotov doesn't light it"). The rag is where sPinAt puts the pin.

**Line 1897**, before `if (g_flameUp) {`:

Standing up, the flame rises from its billboard's place along the world's up, not the lighter's: sLighterFlameAt's
height over the billboard's, up from where the billboard is.

**Line 1903**, before `const m::Vec3 nearest = s.throwLightAlongFlame ? grab::NearestOnSegment(heldAt, base, flame) : flame;`:

[Throw] bLightAlongFlame: anywhere along the flame, base to tip, not its tip alone. The user found 4 cm from the tip hard
to catch, and each light in their log came with the tip 3.7 cm above the rag, the rag in the flame (play test, 2026-11-19,
item 10).

**Line 1913**, before `hands::Xform eyes;`:

The way from the flame to the rag in the headset's axes too, so a test's fake hand can be put there.

**Line 1942**, after `if (LitFor(static_cast<RE::TESModel*>(t.form)->GetModel())) ShowLighter(off);`: [Throw] sLighterModel

**Line 1951**, before `if (LitFor(t.form ? static_cast<RE::TESModel*>(t.form)->GetModel() : nullptr)) Light(t);`:

[Throw] sLitModels: a molotov's rag is lit, with no pin to show or hear.

**Line 1967**, before `m::Vec3 from;`:

From where it's drawn in the hand, or the hand, or where the hand was last seen.

**Line 1971**, before `m::Vec3 spin;`:

[Throw] bThrownAsObjects: a knife, a dart or a stick grenade leaves as a thing let go with [Grab] does: at its own middle's speed
over [Grab] fThrowSeconds, not the wrist's fastest frame, turning as the hand did.

**Line 2007**, before `const bool holding = g_state.stage != Stage::kIdle;`:

The grips, each ours from its press to its let-go: the on-hand's if, as it was pressed, it was behind the back with one to take
(as Input saw it, last frame's claim) or it took one; the off-hand's if it was within reach of the pin or took it. While a
grip's up, its next press is claimed ahead, as Input reads the grips before this runs.

**Line 2028**, before `if (!GetSettings().throwEnabled && !(GetSettings().testThrow[0] > 0) && !vats::CritWanted()) return;`:

The launch is hooked for throwing, and for [VATS] bFireCrit's critical shot (vats::Install comes first).
