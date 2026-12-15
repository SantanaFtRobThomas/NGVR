# Comments from src/BoneTree.cpp

Every comment taken out of `src/BoneTree.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BoneTree.h"`:

BoneTree.cpp - see BoneTree.h.

**Line 28**, before `static m::Mat3 ThinAcross(const m::Mat3& a_r, float a_across)`:

A bone's turn with its own y and z scaled by a_across, its x kept: r times diag(1, a_across, a_across).

**Line 36**, before `static Xform ThinInverse(const Xform& a_x, float a_across)`:

The inverse of a bone's transform whose turn ThinAcross thinned by a_across (1 = not): diag(1, 1/a_across, 1/a_across) times the
turn's transpose, where Inverse's transpose alone would hold for a turn only.

**Line 98**, before `const m::Mat3 handOnFore = LocalOf(a_tree, a.hand).r;`:

The hand against its forearm as the skeleton has it now: PoseArm takes a quarter turn round (right +, left -) as none.

**Line 132**, before `const bool onFore1 = a_arm.handOnFore1 && s.handParentFromSkeleton;`:

[Hands] bHandParentFromSkeleton: a hand on ForeArm1 makes that bone the whole forearm.

**Line 139**, before `if (s.bodyFirstPersonForearmKeepsLength && a_elbowForearm > 0) {`:

[Body] bFirstPersonForearmKeepsLength: another skeleton's forearm longer than this one's, and this one lies at its hand end,
as long against that one as the two skeletons have them. Out of armor they're the same, and an arm stretched past its reach
stretches both alike.

**Line 150**, before `const int collarParent = a_arm.collar >= 0 ? a_tree->bone[a_arm.collar].parent : -1;`:

The shoulder's reach: the collarbone turns from its rest so the upper arm moves after the hand. From the rest each frame, as
nothing else puts it back on the body, whose animation doesn't run.

**Line 168**, before `if (s.wristAwareElbow && !a_elbow && !a_fold) {`:

bWristAwareElbow: turned round the line from the shoulder to the hand for a wrist that can be made (WristLogic.h). Not for an
elbow given from elsewhere, which had it there, nor a folded arm, which isn't seen.

**Line 185**, before `if (a_wrist.backDegrees < 180 || a_wrist.inDegrees < 180 || a_wrist.sideDegrees < 180) {`:

a_wrist: a hand free to turn on what it's on (the off hand on a gun, [Hands] fTwoHandWristBackMostDegrees and the others) bent
past its limits from the forearm's line turned about the wrist, the least way, until it isn't. The elbow's turn round the
shoulder-to-hand line (bWristAwareElbow) can't straighten a wrist whose hand points where no forearm from that shoulder can, as
with an arm at its full reach, and it weighs a bend back no worse than one in. Off by default (180 each).

**Line 204**, before `m::Vec3 inner = m::Sub(fx, m::Scale(ux, m::Dot(fx, ux)));`:

An arm's bones bend towards their own +y and hinge about +z (measured on both arms).

**Line 212**, before `const m::Mat3 neutral = RollX(foreRot, sign * m::Rad(90));`:

The wrist's roll against the forearm, some of it taken up along the forearm. At rest the hand lies a quarter turn round from the forearm (right +, left -).

**Line 218**, after `static std::chrono::steady_clock::time_point s_said[2][3]{};`: each arm, each way it's solved

**Line 221**, before `if (now - s_said[a_side][way] > std::chrono::milliseconds(500)) {`:

A folded arm ([Body] bFoldFirstPersonArm) too: its upper arm isn't seen, but its forearm and hand are.

**Line 224**, before `const m::Vec3 handX = m::Column(hand.r, 0);`:

The bend: the hand's length (its x) against the forearm's. Up the hinge's way is the bend's own direction in the hand.

**Line 248**, before `const float thin = s.powerArmorForearmScale != 1.0f && RE::PowerArmor::PlayerInPowerArmor() ? s.powerArmorForearmScale : 1.0f;`:

[Hands] fPowerArmorForearmScale: in power armor the forearm's bones thinned across their own y and z, their x (along the forearm)
kept, so the plates on them come in round the arm and still run from the elbow to the wrist. The armor's plates on the forearm
filled the view round the wrist's HUD (the play test of 27 November, F10 11:07:24); a scale of the whole bone shortened them too
(the user, 27 November: "they need to retain their length"). A node's scale is one number, so the thinning goes in its matrix,
and what hangs off these bones is placed through the matrix's true inverse (ThinInverse), which puts the hand back as it was.

**Line 267**, before `PutLocal(a_tree, a_arm.hand, Compose(ThinInverse(fore1World, thin), hand));`:

ForeArm2 and ForeArm3 are side bones there, left as they are, and nothing of the power armor's arm is on them.
