// BoneTree.cpp - see BoneTree.h.
#include "BoneTree.h"

#include "Config.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace ngvr::hands
{
    Xform ToXform(const RE::NiTransform& a_t)
    {
        Xform x;
        for (int i = 0; i < 3; ++i) { x.r.m[0][i] = a_t.rotate.entry[i].x; x.r.m[1][i] = a_t.rotate.entry[i].y; x.r.m[2][i] = a_t.rotate.entry[i].z; }
        x.t = { a_t.translate.x, a_t.translate.y, a_t.translate.z };
        x.s = a_t.scale;
        return x;
}

void FromXform(const Xform& a_x, RE::NiTransform& a_t)
{
        for (int i = 0; i < 3; ++i) { a_t.rotate.entry[i].x = a_x.r.m[0][i]; a_t.rotate.entry[i].y = a_x.r.m[1][i]; a_t.rotate.entry[i].z = a_x.r.m[2][i]; }
        a_t.translate = { a_x.t.x, a_x.t.y, a_x.t.z };
        a_t.scale = a_x.s;
}

// A bone's turn with its own y and z scaled by a_across, its x kept: r times diag(1, a_across, a_across).
static m::Mat3 ThinAcross(const m::Mat3& a_r, float a_across)
{
        m::Mat3 o = a_r;
        for (int row = 0; row < 3; ++row) { o.m[row][1] *= a_across; o.m[row][2] *= a_across; }
        return o;
}

// The inverse of a bone's transform whose turn ThinAcross thinned by a_across (1 = not): diag(1, 1/a_across, 1/a_across) times the
// turn's transpose, where Inverse's transpose alone would hold for a turn only.
static Xform ThinInverse(const Xform& a_x, float a_across)
{
        if (a_across == 1.0f) return Inverse(a_x);
        Xform o;
        o.r = m::Transpose(ThinAcross(a_x.r, 1.0f / a_across));
        for (int col = 0; col < 3; ++col) { o.r.m[1][col] /= a_across; o.r.m[2][col] /= a_across; }
        o.s = a_x.s != 0 ? 1.0f / a_x.s : 1.0f;
        o.t = m::Scale(m::Mul(o.r, a_x.t), -o.s);
        return o;
}

int FindBone(const RE::BSFlattenedBoneTree* a_tree, const char* a_name)
{
        for (int i = 0; i < a_tree->boneCount; ++i) {
            if (_stricmp(a_tree->bone[i].name.c_str(), a_name) == 0) return i;
        }
        return -1;
}

Xform LocalOf(const RE::BSFlattenedBoneTree* a_tree, int a_i)
{
        const auto& b = a_tree->bone[a_i];
        return ToXform(b.node ? b.node->local : b.local);
}

Xform WorldOf(const RE::BSFlattenedBoneTree* a_tree, int a_i)
{
        const auto& b = a_tree->bone[a_i];
        return ToXform(b.node ? b.node->world : b.world);
}

void PutLocal(RE::BSFlattenedBoneTree* a_tree, int a_i, const Xform& a_local)
{
        auto& b = a_tree->bone[a_i];
        FromXform(a_local, b.node ? b.node->local : b.local);
}

Xform ModelOf(const RE::BSFlattenedBoneTree* a_tree, int a_i)
{
        Xform model;
        for (int i = a_i, steps = 0; i >= 0 && i < a_tree->boneCount && steps < a_tree->boneCount; i = a_tree->bone[i].parent, ++steps) model = Compose(LocalOf(a_tree, i), model);
        return model;
}

Arm ArmOf(const RE::BSFlattenedBoneTree* a_tree, int a_side)
{
        const char* const names[2][5] = { { "LArm_UpperArm", "LArm_ForeArm1", "LArm_ForeArm2", "LArm_ForeArm3", "LArm_Hand" }, { "RArm_UpperArm", "RArm_ForeArm1", "RArm_ForeArm2", "RArm_ForeArm3", "RArm_Hand" } };
        Arm a;
        a.upper = FindBone(a_tree, names[a_side][0]); a.fore1 = FindBone(a_tree, names[a_side][1]); a.fore2 = FindBone(a_tree, names[a_side][2]); a.fore3 = FindBone(a_tree, names[a_side][3]); a.hand = FindBone(a_tree, names[a_side][4]);
        if (a.upper < 0 || a.fore1 < 0 || a.fore2 < 0 || a.fore3 < 0 || a.hand < 0) { REX::WARN("hands: arm {} of this skeleton has missing bones", a_side); a.upper = -1; return a; }
        a.collar = FindBone(a_tree, a_side == 1 ? "RArm_Collarbone" : "LArm_Collarbone");
        a.chest = FindBone(a_tree, "Chest");
            if (a.collar >= 0) a.collarAtRest = LocalOf(a_tree, a.collar);
            a.upperAtRest = LocalOf(a_tree, a.upper);
            a.upperLength = m::Length(LocalOf(a_tree, a.fore1).t);
        a.foreLength = m::Length(LocalOf(a_tree, a.fore2).t) + m::Length(LocalOf(a_tree, a.fore3).t) + m::Length(LocalOf(a_tree, a.hand).t);
        a.handOnFore1 = a_tree->bone[a.hand].parent == a.fore1;
        a.handLength = m::Length(LocalOf(a_tree, a.hand).t);
        if (a.handOnFore1) REX::INFO("hands: arm {} of a skeleton of {} bones has its hand on ForeArm1, {:.2f} units out; ForeArm2 and ForeArm3 beside it would sum to {:.2f}", a_side, a_tree->boneCount, a.handLength, a.foreLength);
        if (GetSettings().logArms) {
            // The hand against its forearm as the skeleton has it now: PoseArm takes a quarter turn round (right +, left -) as none.
            const m::Mat3 handOnFore = LocalOf(a_tree, a.hand).r;
            const m::Mat3 neutral = RollX(m::Mat3{}, (a_side == 1 ? 1.0f : -1.0f) * m::Rad(90));
            const m::Vec3 hx = m::Column(handOnFore, 0);
            REX::INFO("hands: arm {} of a skeleton of {} bones: the hand rolled {:.0f} from the forearm and bent {:.0f}, its forearm bones rolled {:.0f} and {:.0f}", a_side, a_tree->boneCount,
                m::Deg(RollBetween(neutral, handOnFore, 1)), m::Deg(std::acos(std::clamp(hx.x, -1.0f, 1.0f))), m::Deg(RollBetween(m::Mat3{}, LocalOf(a_tree, a.fore2).r, 1)),
                m::Deg(RollBetween(m::Mat3{}, LocalOf(a_tree, a.fore3).r, 1)));
        }
        return a;
}

float ForearmLength(const Arm& a_arm)
{
        return a_arm.handOnFore1 && GetSettings().handParentFromSkeleton ? a_arm.handLength : a_arm.foreLength;
}

void UnfoldArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm)
    {
        if (a_arm.upper < 0) return;
        if (a_arm.collar >= 0) PutLocal(a_tree, a_arm.collar, a_arm.collarAtRest);
        PutLocal(a_tree, a_arm.upper, a_arm.upperAtRest);
    }

    void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_handAsked, const m::Mat3& a_body, bool a_fold,
        const m::Vec3* a_shoulder, const m::Vec3* a_elbow, ArmIk* a_ik, float a_elbowForearm, const arm::wrist::Limit& a_wrist)
{
        Xform hand = a_handAsked;   // its turn may be eased towards the forearm below (a_wrist)
        const auto& s = GetSettings();
        const int parent = a_tree->bone[a_arm.upper].parent;
        if (parent < 0) return;
        Xform parentWorld = WorldOf(a_tree, parent);
        m::Vec3 shoulder = a_shoulder ? *a_shoulder : WorldOf(a_tree, a_arm.upper).t;
        const float sign = a_side == 1 ? 1.0f : -1.0f;
        const m::Vec3 hint = m::Mul(a_body, m::Vec3{ sign * s.elbowOut, -s.elbowBack, -s.elbowDown });
        // [Hands] bHandParentFromSkeleton: a hand on ForeArm1 makes that bone the whole forearm.
        const bool onFore1 = a_arm.handOnFore1 && s.handParentFromSkeleton;
        const float upperLength = a_arm.upperLength * s.armScale, foreLength = ForearmLength(a_arm) * s.armScale;
        bool solved = false;
        m::Vec3 elbow{};
        if (a_elbow) {
            elbow = *a_elbow;
            // [Body] bFirstPersonForearmKeepsLength: another skeleton's forearm longer than this one's, and this one lies at its hand end,
            // as long against that one as the two skeletons have them. Out of armor they're the same, and an arm stretched past its reach
            // stretches both alike.
            if (s.bodyFirstPersonForearmKeepsLength && a_elbowForearm > 0) {
                if (const float ratio = ForearmLength(a_arm) / a_elbowForearm; ratio < 0.99f) elbow = m::Add(hand.t, m::Scale(m::Sub(elbow, hand.t), ratio));
            }
            solved = true;
        } else if (a_ik && s.frikArms && !a_shoulder && !a_fold) {
            const auto now = std::chrono::steady_clock::now();
            const float dt = a_ik->last.time_since_epoch().count() == 0 ? 1.0f / 90 : std::chrono::duration<float>(now - a_ik->last).count();
            a_ik->last = now;
            // The shoulder's reach: the collarbone turns from its rest so the upper arm moves after the hand. From the rest each frame, as
            // nothing else puts it back on the body, whose animation doesn't run.
            const int collarParent = a_arm.collar >= 0 ? a_tree->bone[a_arm.collar].parent : -1;
            a_ik->reached = false;
            if (parent == a_arm.collar && collarParent >= 0) {
                Xform collar = Compose(WorldOf(a_tree, collarParent), a_arm.collarAtRest);
                const m::Vec3 rest = Apply(collar, a_arm.upperAtRest.t);
                const m::Vec3 reach = s.frikArm.shoulderReach > 0 ? arm::ShoulderReach(rest, hand.t, upperLength + foreLength, s.frikArm) : m::Vec3{};
                if (m::Length(reach) > 1e-3f) {
                    collar.r = m::Mul(arm::TurnBetween(m::Sub(rest, collar.t), m::Sub(m::Add(rest, reach), collar.t)), collar.r);
                    a_ik->reached = true;
                }
                PutLocal(a_tree, a_arm.collar, Compose(Inverse(WorldOf(a_tree, collarParent)), collar));
                parentWorld = collar;
                shoulder = Apply(collar, a_arm.upperAtRest.t);
            }
            const m::Vec3 collarAt = a_arm.collar >= 0 ? parentWorld.t : shoulder;
            const float chestZ = a_arm.chest >= 0 ? WorldOf(a_tree, a_arm.chest).t.z : shoulder.z;
            const arm::Elbow e = arm::FrikElbow(a_side, shoulder, collarAt, hand.r, hand.t, upperLength, foreLength, m::Column(a_body, 1), chestZ, dt, a_ik->twist, s.frikArm);
            if (e.ok) { elbow = e.at; solved = true; }
        }
        if (!solved) elbow = SolveElbow(shoulder, hand.t, upperLength, foreLength, hint);
        // bWristAwareElbow: turned round the line from the shoulder to the hand for a wrist that can be made (WristLogic.h). Not for an
        // elbow given from elsewhere, which had it there, nor a folded arm, which isn't seen.
        if (s.wristAwareElbow && !a_elbow && !a_fold) {
            const float best = arm::wrist::BestTurn(a_side, shoulder, elbow, hand.t, hand.r, a_ik ? a_ik->turn : 0.0f, s.wrist, m::Column(a_body, 1), m::Column(a_body, 0));
            float turn = best;
            if (a_ik) {
                const auto now = std::chrono::steady_clock::now();
                const bool first = a_ik->turnAt.time_since_epoch().count() == 0;
                const float dt = first ? 1.0f : std::min(std::chrono::duration<float>(now - a_ik->turnAt).count(), 0.25f);
                a_ik->turnAt = now;
                turn = a_ik->turn = first ? best : arm::wrist::Toward(a_ik->turn, best, arm::MoveFraction(s.wrist.retention, dt));
            }
            elbow = arm::wrist::TurnedElbow(shoulder, elbow, hand.t, turn);
        }

        const m::Vec3 ux = m::Normalized(m::Sub(elbow, shoulder));
        const m::Vec3 fx = m::Normalized(m::Sub(hand.t, elbow));
        // a_wrist: a hand free to turn on what it's on (the off hand on a gun, [Hands] fTwoHandWristBackMostDegrees and the others) bent
        // past its limits from the forearm's line turned about the wrist, the least way, until it isn't. The elbow's turn round the
        // shoulder-to-hand line (bWristAwareElbow) can't straighten a wrist whose hand points where no forearm from that shoulder can, as
        // with an arm at its full reach, and it weighs a bend back no worse than one in. Off by default (180 each).
        if (a_wrist.backDegrees < 180 || a_wrist.inDegrees < 180 || a_wrist.sideDegrees < 180) {
            arm::wrist::Bent was;
            if (m::Mat3 turn; arm::wrist::LimitTurn(m::Mul(m::Transpose(hand.r), fx), a_wrist, turn, &was)) {
                hand.r = m::Mul(hand.r, m::Transpose(turn));
                if (s.logArms) {
                    static std::chrono::steady_clock::time_point s_eased[2]{};
                    if (const auto now = std::chrono::steady_clock::now(); now - s_eased[a_side & 1] > std::chrono::milliseconds(500)) {
                        s_eased[a_side & 1] = now;
                        const arm::wrist::Bent is = arm::wrist::BentOf(m::Mul(m::Transpose(hand.r), fx));
                        REX::INFO("hands: arm {}: the hand bent back {:.0f} and to the side {:.0f} from the forearm, turned about the wrist to {:.0f} and {:.0f} ([Hands] fTwoHandWrist*MostDegrees back {:.0f}, in {:.0f}, side {:.0f})",
                            a_side, was.back, was.side, is.back, is.side, a_wrist.backDegrees, a_wrist.inDegrees, a_wrist.sideDegrees);
                    }
                }
            }
        }
        // An arm's bones bend towards their own +y and hinge about +z (measured on both arms).
        m::Vec3 inner = m::Sub(fx, m::Scale(ux, m::Dot(fx, ux)));
        if (m::Length(inner) < 1e-3f) inner = m::Sub(m::Scale(hint, -1), m::Scale(ux, m::Dot(hint, ux) * -1));
        inner = m::Normalized(inner);
        const m::Vec3 hinge = m::Cross(ux, inner);
        const m::Mat3 upperRot = m::FromColumns(ux, inner, hinge);
        const m::Mat3 foreRot = m::FromColumns(fx, m::Cross(hinge, fx), hinge);

        // The wrist's roll against the forearm, some of it taken up along the forearm. At rest the hand lies a quarter turn round from the forearm (right +, left -).
        const m::Mat3 neutral = RollX(foreRot, sign * m::Rad(90));
        const float roll = RollBetween(neutral, hand.r, 1) * s.forearmTwist * 0.5f;
        const m::Mat3 fore2Rot = RollX(foreRot, roll);
        const m::Mat3 fore3Rot = RollX(fore2Rot, roll);
        if (s.logArms) {
            static std::chrono::steady_clock::time_point s_said[2][3]{};   // each arm, each way it's solved
            const int way = a_elbow ? 0 : (s.frikArms && a_ik && !a_shoulder && !a_fold ? 1 : 2);
            const auto now = std::chrono::steady_clock::now();
            // A folded arm ([Body] bFoldFirstPersonArm) too: its upper arm isn't seen, but its forearm and hand are.
            if (now - s_said[a_side][way] > std::chrono::milliseconds(500)) {
                s_said[a_side][way] = now;
                // The bend: the hand's length (its x) against the forearm's. Up the hinge's way is the bend's own direction in the hand.
                const m::Vec3 handX = m::Column(hand.r, 0);
                const float bend = m::Deg(std::acos(std::clamp(m::Dot(fx, handX), -1.0f, 1.0f)));
                const m::Vec3 off = m::Sub(handX, m::Scale(fx, m::Dot(handX, fx)));
                const float aboutHinge = m::Deg(std::atan2(m::Dot(off, m::Cross(hinge, fx)), m::Dot(handX, fx)));
                const float acrossHinge = m::Deg(std::atan2(m::Dot(off, hinge), m::Dot(handX, fx)));
                const m::Mat3 bodyT = m::Transpose(a_body);
                const m::Vec3 e = m::Mul(bodyT, m::Sub(elbow, shoulder)), h = m::Mul(bodyT, m::Sub(hand.t, shoulder));
                const arm::wrist::Bent own = arm::wrist::BentOf(m::Mul(m::Transpose(hand.r), fx));   // in the hand's own axes, palm -y
                const m::Vec3 fb = m::Mul(bodyT, fx), xb = m::Mul(bodyT, m::Column(hand.r, 0)), pb = m::Scale(m::Mul(bodyT, m::Column(hand.r, 1)), -1);   // the palm faces -y
                REX::INFO("hands: arm {}: wrist bent {:.0f} degrees ({:.0f} with the elbow's hinge, {:.0f} across it; back {:.0f} and to the side {:.0f} in the hand's axes), rolled {:.0f} from the forearm; elbow ({:.1f} {:.1f} {:.1f}), hand ({:.1f} {:.1f} {:.1f}) from the shoulder; the forearm's way ({:.2f} {:.2f} {:.2f}), the hand's ({:.2f} {:.2f} {:.2f}), its palm's ({:.2f} {:.2f} {:.2f}); body axes (right, forward, up); {}",
                    a_side, bend, aboutHinge, acrossHinge, own.back, own.side, m::Deg(RollBetween(neutral, hand.r, 1)), e.x, e.y, e.z, h.x, h.y, h.z,
                    fb.x, fb.y, fb.z, xb.x, xb.y, xb.z, pb.x, pb.y, pb.z,
                    std::string(a_elbow ? "given" : (s.frikArms && a_ik && !a_shoulder && !a_fold ? "FRIK" : "NGVR")) + (a_fold && a_arm.collar >= 0 ? ", the upper arm folded" : ""));
            }
        }

        const float forearm = m::Length(m::Sub(hand.t, elbow));
        constexpr float kFolded = 0.01f;
    const bool fold = a_fold && a_arm.collar >= 0 && a_tree->bone[a_arm.collar].parent >= 0;
    const Xform upperWorld{ upperRot, fold ? elbow : shoulder, fold ? kFolded : 1 };
        Xform fore1World{ foreRot, elbow, 1 };
        Xform fore2World{ fore2Rot, m::Add(elbow, m::Scale(fx, forearm / 3)), 1 };
        Xform fore3World{ fore3Rot, m::Add(elbow, m::Scale(fx, forearm * 2 / 3)), 1 };
        // [Hands] fPowerArmorForearmScale: in power armor the forearm's bones thinned across their own y and z, their x (along the forearm)
        // kept, so the plates on them come in round the arm and still run from the elbow to the wrist. The armor's plates on the forearm
        // filled the view round the wrist's HUD (the play test of 27 November, F10 11:07:24); a scale of the whole bone shortened them too
        // (the user, 27 November: "they need to retain their length"). A node's scale is one number, so the thinning goes in its matrix,
        // and what hangs off these bones is placed through the matrix's true inverse (ThinInverse), which puts the hand back as it was.
        const float thin = s.powerArmorForearmScale != 1.0f && RE::PowerArmor::PlayerInPowerArmor() ? s.powerArmorForearmScale : 1.0f;
        if (thin != 1.0f)
            for (Xform* x : { &fore1World, &fore2World, &fore3World }) x->r = ThinAcross(x->r, thin);
        if (fold) {
            Xform collarWorld = parentWorld;
            collarWorld.t = elbow;
            collarWorld.s = kFolded;
            PutLocal(a_tree, a_arm.collar, Compose(Inverse(WorldOf(a_tree, a_tree->bone[a_arm.collar].parent)), collarWorld));
            PutLocal(a_tree, a_arm.upper, Compose(Inverse(collarWorld), upperWorld));
        } else {
            PutLocal(a_tree, a_arm.upper, Compose(Inverse(parentWorld), upperWorld));
        }
        PutLocal(a_tree, a_arm.fore1, Compose(Inverse(upperWorld), fore1World));
        if (onFore1) {
            // ForeArm2 and ForeArm3 are side bones there, left as they are, and nothing of the power armor's arm is on them.
            PutLocal(a_tree, a_arm.hand, Compose(ThinInverse(fore1World, thin), hand));
        } else {
            PutLocal(a_tree, a_arm.fore2, Compose(ThinInverse(fore1World, thin), fore2World));
            PutLocal(a_tree, a_arm.fore3, Compose(ThinInverse(fore2World, thin), fore3World));
            PutLocal(a_tree, a_arm.hand, Compose(ThinInverse(fore3World, thin), hand));
        }
}

}
