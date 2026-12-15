# Comments from src/BoneTree.h

Every comment taken out of `src/BoneTree.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "ArmLogic.h"`:

BoneTree.h - a skeleton's flat bone table, and an arm laid on it. Both the first-person and the third-person model have one.

**Line 19**, before `Xform ModelOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);`:

A bone against the tree's root, composed from the locals alone: the pose the animation wrote, before any world update. The worlds
are what was last drawn.

**Line 26**, after `int chest = -1;`: the skeleton's Chest bone, for [Hands] bFrikArms; -1 if it has none

**Line 29**, after `float handLength = 0;`: and its length from that bone

**Line 33**, before `struct ArmIk`:

[Hands] bFrikArms at one place an arm is solved, for one side: the wrist's smoothing and when it was last stepped. Each place keeps
its own and passes it once a frame, or the smoothing would go faster.

**Line 39**, after `float turn = 0;`: bWristAwareElbow: last frame's turn of the elbow, radians, and when

**Line 43**, before `Arm ArmOf(const RE::BSFlattenedBoneTree* a_tree, int a_side);`:

A side's arm on this skeleton, 0 left, 1 right; upper -1 if bones are missing.

**Line 46**, before `float ForearmLength(const Arm& a_arm);`:

The arm's forearm as PoseArm lays it, from its skeleton, before [Hands] fArmScale: ForeArm1's length to the hand when the hand
hangs off it ([Hands] bHandParentFromSkeleton), otherwise the three bones to the hand.

**Line 50**, before `void UnfoldArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm);`:

Puts a folded arm's shoulder back, before the tree's update that PoseArm reads.

**Line 53**, before `void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_hand, const m::Mat3& a_body, bool a_fold = false,`:

The elbow solved, the arm laid from the shoulder to a_hand, in the tree's world. a_body is the body's rotation, for the elbow's hint.
a_fold: the collarbone and upper arm are shrunk into the elbow, so that a mesh on them ends there.
a_shoulder and a_elbow, when given, are used instead of the tree's shoulder and the solved elbow: another skeleton's arm, to lie along.
a_elbowForearm is that arm's ForearmLength: a longer one than this ([Body] bFirstPersonForearmKeepsLength) slides the elbow towards
the hand by the two lengths' ratio, so this forearm stretches no more than that one does.
a_ik, when given and [Hands] bFrikArms is on, solves the shoulder and elbow FRIK's way (ArmLogic.h) instead of by the hint: the
collarbone turns so the shoulder reaches after the hand. Not with a fold or a given elbow.
a_wrist: once the elbow's solved, a hand bent past it from the forearm turned about the wrist, the least way, until it isn't (a hand
free to turn on what it's on: the off hand on a gun, [Hands] fTwoHandWristBackMostDegrees and the others). The wrist stays where
a_hand has it. The default limits nothing.
