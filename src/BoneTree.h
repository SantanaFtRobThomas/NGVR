#pragma once
// BoneTree.h - a skeleton's flat bone table, and an arm laid on it. Both the first-person and the third-person model have one.
#include "ArmLogic.h"
#include "HandLogic.h"
#include "WristLogic.h"
#include <chrono>

namespace ngvr::hands
{
    namespace m = math;

    Xform ToXform(const RE::NiTransform& a_t);
    void FromXform(const Xform& a_x, RE::NiTransform& a_t);

    int FindBone(const RE::BSFlattenedBoneTree* a_tree, const char* a_name);
    Xform LocalOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);
    Xform WorldOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);
    void PutLocal(RE::BSFlattenedBoneTree* a_tree, int a_i, const Xform& a_local);
    // A bone against the tree's root, composed from the locals alone: the pose the animation wrote, before any world update. The worlds
    // are what was last drawn.
    Xform ModelOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);

    struct Arm
    {
        int collar = -1, upper = -1, fore1 = -1, fore2 = -1, fore3 = -1, hand = -1;
        int chest = -1;                    // the skeleton's Chest bone, for [Hands] bFrikArms; -1 if it has none
        float upperLength = 0, foreLength = 0;
        bool handOnFore1 = false;          // the hand's parent is ForeArm1, with ForeArm2 and ForeArm3 beside it (the power armor body's skeleton)
        float handLength = 0;              // and its length from that bone
        Xform collarAtRest, upperAtRest;   // as found, to undo a fold, and where bFrikArms' shoulder reach starts from each frame
    };

    // [Hands] bFrikArms at one place an arm is solved, for one side: the wrist's smoothing and when it was last stepped. Each place keeps
    // its own and passes it once a frame, or the smoothing would go faster.
    struct ArmIk
    {
        arm::Twist twist;
        std::chrono::steady_clock::time_point last{};
        bool reached = false;   // the last solve moved the collarbone
        float turn = 0;         // bWristAwareElbow: last frame's turn of the elbow, radians, and when
        std::chrono::steady_clock::time_point turnAt{};
    };

    // A side's arm on this skeleton, 0 left, 1 right; upper -1 if bones are missing.
    Arm ArmOf(const RE::BSFlattenedBoneTree* a_tree, int a_side);

    // The arm's forearm as PoseArm lays it, from its skeleton, before [Hands] fArmScale: ForeArm1's length to the hand when the hand
    // hangs off it ([Hands] bHandParentFromSkeleton), otherwise the three bones to the hand.
    float ForearmLength(const Arm& a_arm);

    // Puts a folded arm's shoulder back, before the tree's update that PoseArm reads.
    void UnfoldArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm);

    // The elbow solved, the arm laid from the shoulder to a_hand, in the tree's world. a_body is the body's rotation, for the elbow's hint.
    // a_fold: the collarbone and upper arm are shrunk into the elbow, so that a mesh on them ends there.
    // a_shoulder and a_elbow, when given, are used instead of the tree's shoulder and the solved elbow: another skeleton's arm, to lie along.
    // a_elbowForearm is that arm's ForearmLength: a longer one than this ([Body] bFirstPersonForearmKeepsLength) slides the elbow towards
    // the hand by the two lengths' ratio, so this forearm stretches no more than that one does.
    // a_ik, when given and [Hands] bFrikArms is on, solves the shoulder and elbow FRIK's way (ArmLogic.h) instead of by the hint: the
    // collarbone turns so the shoulder reaches after the hand. Not with a fold or a given elbow.
    // a_wrist: once the elbow's solved, a hand bent past it from the forearm turned about the wrist, the least way, until it isn't (a hand
    // free to turn on what it's on: the off hand on a gun, [Hands] fTwoHandWristBackMostDegrees and the others). The wrist stays where
    // a_hand has it. The default limits nothing.
    void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_hand, const m::Mat3& a_body, bool a_fold = false,
        const m::Vec3* a_shoulder = nullptr, const m::Vec3* a_elbow = nullptr, ArmIk* a_ik = nullptr, float a_elbowForearm = 0,
        const arm::wrist::Limit& a_wrist = {});
}
