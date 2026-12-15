# Comments from src/Body.cpp

Every comment taken out of `src/Body.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Body.h"`:

Body.cpp - the third-person model as your own body. The game keeps it, posed by its own graph, and culled in first person.

It's shown, stood under the head and its arms laid on the same hands as the first-person ones. The first-person pass draws its arms and weapon over
the world, so those show where the two overlap. See HANDOFF, "The body".

**Line 27**, after `std::atomic<float> g_scale{ 0.0f };`: the model's size as last shown, for Scale()

**Line 28**, before `std::mutex                            g_anchorsMutex;`:

[Holsters]: the anchors as last drawn, and when

**Line 43**, before `hands::Xform comRest, thighRest[2], calfRest[2], footRest[2];`:

As first seen, which the game's animation doesn't touch again while you're in first person. The legs start from here each frame.

**Line 46**, after `int anchor[holsters::kBones]{ -1, -1, -1, -1, -1, -1 };`: [Holsters]: the bones its slots hang on

**Line 49**, after `m::Vec3 spineToNeck{};`: SPINE1 to the neck at rest, on the root, in the model's units: what [Body] bFrikPosture pitches about

**Line 50**, after `hands::Xform footOnRoot[2];`: where each foot stands, on the root

**Line 56**, before `Bones& BonesOf(RE::NiAVObject* a_third, RE::BSFlattenedBoneTree* a_tree)`:

The rest pose is what the game's animation left it in, the first time a skeleton is seen in first person. That's only good once:
power armor rebuilds the skeleton, and the new one comes posed mid-step with its camera bone off on the exit's camera move, which made
a body 7% too small. So each kind of skeleton keeps its first rest for the session.

**Line 62**, before `if (s.tree == a_tree && s.boneCount == a_tree->boneCount) return s;`:

The address alone won't do: a load can free one skeleton and allocate a different kind in its place.

**Line 119**, before `void LayLeg(const Bones& a_b, int a_i, const hands::Xform& a_foot, const m::Vec3& a_hint)`:

A leg from its hip to a_foot: each of its two bones turned the least, from where they rest, to get the knee to where it must go. The foot takes a_foot's rotation.

**Line 152**, before `void Describe(RE::NiAVObject* a_object, int a_depth, std::string& a_out)`:

[Body] bLogFace (dev): each shape under the face node, its flags (1 = culled), fade and scale, logged as they change.

**Line 177**, before `void ShowHeadParts(RE::Actor* a_me, RE::NiAVObject* a_third, bool a_show)`:

What's worn in the listed biped slots (armor slot numbers less 30): the camera is inside a helmet as much as a head.

**Line 181**, before `static RE::BSFixedString& s_face = Forever<RE::BSFixedString>("BSFaceGenNiNodeSkinned");`:

Looked up each time and never kept: the game replaces the face behind our back, and a load frees it. Keeping it crashed on loading a save.

**Line 191**, before `static bool s_was = true;`:

Power armor's helmets are skinned straight onto the model, so no slot has them. A look once a second finds what's put on
later, ten times a second in the armor: once a second left its helmet round the view for most of a second after getting
in (pau25, pau26).

**Line 214**, before `struct HiddenByName`:

Objects under a_root, down to a_most levels, whose names have one of a_words: hidden while a_hide, and shown again after, only
those this hid. Looked at ten times a second, since an armor's pieces come a moment after its skeleton (pad3: none at the first
look, the chest hidden by the next, a second later then); a change in what's found is logged.
What this hid is kept by address, never read through (a load frees the model, as ShowHeadParts says), and shown again only if
it's found again then: one the game had hidden itself stays hidden, and so does one on a model of before.

**Line 250**, after `if (!ours && object->GetAppCulled()) continue;`: the game's

**Line 257**, after `named.insert(0, a_hide ? "h" : "s");`: logged again when the list or the way changes (pau21's back-in hid the same five, unlogged)

**Line 263**, before `void ShowArmorParts(RE::NiAVObject* a_third, bool a_hide)`:

[Body] sPowerArmorHideShapes: the armor's own pieces on the third-person model, at any depth (its plates at the first, as its
helmet hangs; the frame, PAFrame01, at the second; the T-60's headlamp, PA_T60_HeadLamp, at the ninth, on the head bone's
p-Headlamp, the piece floating above the view in pau14), hidden while in it in first person; its chest piece is in the way
looking down (the user's play test, 2026-11-12).

**Line 273**, before `void ShowLowPipboy(RE::NiAVObject* a_third, bool a_hide)`:

[Body] bHideLowPipboy: with bArms the body's own low Pip-Boy ('PipboyBodyLowPlayer', its shapes under the skeleton) is on the
same wrist as the first person's, round it. DLSS off, lpb4 and lpb6 hidden alike, lpb5 drawn: its edge a thin rim round the
first person's silhouette, the surface the first person's in all three. The user's F10s of 2026-11-27 18:49 had both drawn;
the mottled patch on its top there shows with it hidden too (lpb7, lpb8), its own texture. Hidden in first person, shown again
outside it.

**Line 321**, before `static bool s_wasIn = false;`:

When the armor's flag came on, whatever the camera, and the last skeleton out of it: its pieces are looked for once that's
gone (ShowArmorParts below), whichever of the flag and the armor's skeleton comes first.

**Line 345**, before `const bool inside = state == RE::CameraState::kIronSights || state == RE::CameraState::kFurniture || state == RE::CameraState::kMount || state == RE::`:

The game shows it when the camera goes outside, and hasn't hidden it again for a state that stays inside.

**Line 362**, before `const bool settled = inArmor && (tree != s_treeOut || std::chrono::steady_clock::now() - s_inSince >= std::chrono::seconds(1));`:

Once the skeleton isn't the one walked in with, or a second after getting in (a load in the armor): the flag comes before
the armor's skeleton (0.1 s in pau20 and pau24), and a look then hid a ScreenGlowEffect01 on the body walked in with (pau19),
likely its Pip-Boy's, a body the game brings back on the way out. Back in first person from another camera later, at once
(pau23 showed the chest plate for a second when it waited then).

**Line 375**, before `static auto s_last = std::chrono::steady_clock::now();`:

The heading follows the head's past a dead zone.

**Line 383**, before `static float s_scale = 1;`:

Its size: fixed, or measured from the head each time you recentre, or get a new skeleton (a load, power armor).

**Line 396**, before `const m::Vec3 neckWanted = m::Sub(m::Sub(head, m::Scale(at.gazeForward, s.bodyEyeAhead * s_scale)), m::Scale(at.gazeUp, s.bodyEyeAbove * s_scale));`:

The neck goes under the head, from where your eyes are ahead of and above it, turned as your head is. The hips and feet stay until you've leaned past fLeanUnits.

**Line 414**, after `float postureDrop = 0, posturePitch = 0;`: [Body] bFrikPosture, for bDumpBody

**Line 428**, before `static float s_hipDrop = 0;`:

The hips drop for a head below the model's eyes.

**Line 432**, before `if (s.frikPosture && bones.spineToNeck.z > 0) {`:

Or, FRIK's way, the torso pitches forward about the neck as the head comes down, and the hips go back for it.

**Line 445**, before `static Walk s_walk;`:

The feet step in the world, unturned by a selfie, and go through it afterwards.

**Line 458**, before `const float ahead = StepSeconds(m::Length(s_velocity), s.bodyWalk) * 0.5f;`:

On the ground under where the step lands. rest's height above the ground, the ankle's, stays.

**Line 471**, before `const float below = std::max(hands::Apply(placed, bones.footOnRoot[0].t).z - s_walk.foot[0].at.z, hands::Apply(placed, bones.footOnRoot[1].t).z - s_wa`:

For next frame's hips, smoothly: the lower foot's distance below where it would stand on a flat floor.

**Line 482**, before `const int leans = s.frikPosture ? 2 : 1;`:

The torso leans from the waist to get the neck there, half in each of two bones. The split falls short of the whole turn, by more
the further it leans, so with bFrikPosture's bend it leans again from where the first left it, within what fLeanMostDegrees has left.

**Line 506**, before `{`:

[Holsters]: the torso and legs are where they'll be drawn; the slots hang on them, and a holstered weapon is shown there. The
hand's slots aren't taken from a selfie's view: the body's moved out in front of you.

**Line 525**, before `if (s.dumpBody && bones.legs && bones.spine1 >= 0 && bones.neck >= 0) {`:

bDumpBody: the torso as drawn, from the bones. The hips against their rest and the torso's pitch in the root's axes, and how far the
neck is from where the placement wanted it.

**Line 539**, before `const bool headShown = !s.bodyHideHead || s.bodySelfieMetres > 0;`:

A head you can see looks where you look: turned by what's between the body's way and the gaze.

**Line 562**, before `if (s.dumpBody) {`:

The arm as it's drawn, read back from the bones: the elbow and hand from the shoulder in the body's right, forward and up, the
elbow's bend, and how far the shoulder has reached from its rest.

**Line 582**, before `if (s.bodyFirstPersonArmFollows) {`:

The first-person forearm, which is the one drawn, then lies along this one, so only one shows.
