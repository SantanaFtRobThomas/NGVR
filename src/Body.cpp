// Body.cpp - the third-person model as your own body. The game keeps it, posed by its own graph, and culled in first person.
//
// It's shown, stood under the head and its arms laid on the same hands as the first-person ones. The first-person pass draws its arms and weapon over
// the world, so those show where the two overlap. See HANDOFF, "The body".
#include "Body.h"

#include "BodyLogic.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "Hands.h"

namespace ngvr::body
{
    namespace
    {
        namespace m = math;

        struct Bones
        {
            RE::BSFlattenedBoneTree* tree = nullptr;
            RE::NiAVObject* face = nullptr;
            hands::Arm arm[2];
            RE::NiAVObject* weapon = nullptr;
            float eyes = 0;   // the camera bone's height in the model, at its own size
            int com = -1;
            int thigh[2]{ -1, -1 }, calf[2]{ -1, -1 }, foot[2]{ -1, -1 };
            // As first seen, which the game's animation doesn't touch again while you're in first person. The legs start from here each frame.
            hands::Xform comRest, thighRest[2], calfRest[2], footRest[2];
            hands::Xform footOnRoot[2];   // where each foot stands, on the root
            bool legs = false;
        };

        Bones& BonesOf(RE::NiAVObject* a_third, RE::BSFlattenedBoneTree* a_tree)
        {
            static Bones s;
            if (s.tree == a_tree) return s;
            s = {};
            s.tree = a_tree;
            static RE::BSFixedString s_face{ "BSFaceGenNiNodeSkinned" };
            s.face = a_third->GetObjectByName(s_face);
            for (int i = 0; i < 2; ++i) s.arm[i] = hands::ArmOf(a_tree, i);
            const int weapon = hands::FindBone(a_tree, "Weapon");
            if (weapon >= 0) s.weapon = a_tree->bone[weapon].node.get();
            const auto bone = [&](const char* a_name) { const int i = hands::FindBone(a_tree, a_name); return i < 0 ? hands::Xform{} : hands::WorldOf(a_tree, i); };
            const auto ground = a_third->world.translate;
            for (const char* name : { "COM", "SPINE2", "Chest", "Neck", "Head", "Camera", "LLeg_Calf", "LLeg_Foot", "RArm_UpperArm" }) {
                const auto at = bone(name);
                REX::INFO("body: {} at ({:.1f} {:.1f} {:.1f}) from the root", name, at.t.x - ground.x, at.t.y - ground.y, at.t.z - ground.z);
            }
            s.com = hands::FindBone(a_tree, "COM");
            const char* const legs[2][3] = { { "LLeg_Thigh", "LLeg_Calf", "LLeg_Foot" }, { "RLeg_Thigh", "RLeg_Calf", "RLeg_Foot" } };
            for (int i = 0; i < 2; ++i) { s.thigh[i] = hands::FindBone(a_tree, legs[i][0]); s.calf[i] = hands::FindBone(a_tree, legs[i][1]); s.foot[i] = hands::FindBone(a_tree, legs[i][2]); }
            s.legs = s.com >= 0;
            for (int i = 0; i < 2; ++i) if (s.thigh[i] < 0 || s.calf[i] < 0 || s.foot[i] < 0) s.legs = false;
            if (s.legs) {
                s.comRest = hands::LocalOf(a_tree, s.com);
                const hands::Xform rootAtRest = hands::Inverse(hands::ToXform(a_third->world));
                for (int i = 0; i < 2; ++i) {
                    s.thighRest[i] = hands::LocalOf(a_tree, s.thigh[i]);
                    s.calfRest[i] = hands::LocalOf(a_tree, s.calf[i]);
                    s.footRest[i] = hands::LocalOf(a_tree, s.foot[i]);
                    s.footOnRoot[i] = hands::Compose(rootAtRest, hands::WorldOf(a_tree, s.foot[i]));
                }
            } else REX::WARN("body: this skeleton has missing leg bones; the legs stay as they are");
            const int camera = hands::FindBone(a_tree, "Camera");
            s.eyes = camera >= 0 ? hands::LocalOf(a_tree, camera).t.z : 0;
            REX::INFO("body: a skeleton of {} bones; arms {} and {}; {} head, {} weapon bone", a_tree->boneCount, s.arm[0].upper, s.arm[1].upper, s.face ? "a" : "no", s.weapon ? "a" : "no");
            return s;
        }

        // A leg from its hip to a_foot: each of its two bones turned the least, from where they rest, to get the knee to where it must go. The foot takes a_foot's rotation.
        void LayLeg(const Bones& a_b, int a_i, const hands::Xform& a_foot, const m::Vec3& a_hint)
        {
            auto* tree = a_b.tree;
            const int hip = tree->bone[a_b.thigh[a_i]].parent;
            if (hip < 0) return;
            const hands::Xform thigh = hands::WorldOf(tree, a_b.thigh[a_i]);
            const hands::Xform calf = hands::WorldOf(tree, a_b.calf[a_i]);
            const hands::Xform foot = hands::WorldOf(tree, a_b.foot[a_i]);
            const float upper = m::Length(m::Sub(calf.t, thigh.t)), lower = m::Length(m::Sub(foot.t, calf.t));
            hands::Xform to = a_foot;
            to.t = WithinReach(thigh.t, to.t, (upper + lower) * 0.998f);
            const m::Vec3 knee = hands::SolveElbow(thigh.t, to.t, upper, lower, a_hint);
            hands::Xform newThigh = thigh;
            newThigh.r = TurnedBy(thigh.r, m::Sub(calf.t, thigh.t), m::Sub(knee, thigh.t));
            hands::Xform newCalf = calf;
            newCalf.t = knee;
            newCalf.r = TurnedBy(calf.r, m::Sub(foot.t, calf.t), m::Sub(to.t, knee));
            hands::PutLocal(tree, a_b.thigh[a_i], hands::Compose(hands::Inverse(hands::WorldOf(tree, hip)), newThigh));
            hands::PutLocal(tree, a_b.calf[a_i], hands::Compose(hands::Inverse(newThigh), newCalf));
            hands::PutLocal(tree, a_b.foot[a_i], hands::Compose(hands::Inverse(newCalf), to));
        }

        void Show(RE::NiAVObject* a_node, bool a_show)
        {
            if (a_node && a_node->GetAppCulled() == a_show) a_node->SetAppCulled(!a_show);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.bodyEnabled) return;
        auto* me = RE::PlayerCharacter::GetSingleton();
        auto* third = me ? me->Get3D(false) : nullptr;
        auto* tree = third ? RE::BSUtilities::GetFlattenedBoneTree(third) : nullptr;
        if (!tree) return;
        auto& bones = BonesOf(third, tree);
        auto* cam = RE::PlayerCamera::GetSingleton();
        const bool first = cam && cam->currentState && cam->currentState->id.get() == RE::CameraState::kFirstPerson;
        if (!first) {
            // The model is the game's to show from out there, whole.
            Show(bones.face, true);
            Show(bones.weapon, true);
            return;
        }
        Show(third, true);
        Show(bones.face, !s.bodyHideHead);
        Show(bones.weapon, !s.bodyHideWeapon);

        const auto& at = hands::LastTargets();
        if (!at.valid) return;
        const m::Vec3 location{ me->data.location.x, me->data.location.y, me->data.location.z };
        const m::Vec3 head = m::Add(location, at.head);

        // The heading follows the head's past a dead zone.
        static auto s_last = std::chrono::steady_clock::now();
        static float s_heading = at.heading;
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - s_last).count();
        s_last = now;
        s_heading = StepHeading(s_heading, at.heading, m::Rad(s.bodyYawDeadzoneDegrees), m::Rad(s.bodyYawDegreesPerSecond), dt);

        // Its size: fixed, or measured from the head each time you recentre.
        static float s_scale = 1;
        static int s_recentres = -1;
        if (const int recentres = Recentres(); recentres != s_recentres) {
            s_recentres = recentres;
            s_scale = s.bodyScale > 0 ? s.bodyScale : ScaleToHead(at.head.z, bones.eyes, s.bodyScaleLeast, s.bodyScaleMost);
            REX::INFO("body: head at {:.1f} units, the model's eyes at {:.1f}: scale {:.3f}", at.head.z, bones.eyes, s_scale);
        }

        const hands::Xform placed = RootUnderHead(head, location.z, s_heading, s.bodyBack, s.bodyUp, s_scale);
        const hands::Xform view = s.bodySelfieMetres > 0 ? SelfieOf(head, at.heading, s.bodySelfieMetres * m::kUnitsPerMetre * s.worldScale) : hands::Xform{};
        const hands::Xform root = hands::Compose(view, placed);
        hands::FromXform(third->parent ? hands::Compose(hands::Inverse(hands::ToXform(third->parent->world)), root) : root, third->local);
        RE::NiUpdateData data;
        if (bones.legs) {
            hands::PutLocal(tree, bones.com, bones.comRest);
            for (int i = 0; i < 2; ++i) {
                hands::PutLocal(tree, bones.thigh[i], bones.thighRest[i]);
                hands::PutLocal(tree, bones.calf[i], bones.calfRest[i]);
                hands::PutLocal(tree, bones.foot[i], bones.footRest[i]);
            }
            // The hips drop for a head below the model's eyes.
            const float crouch = CrouchOf(at.head.z - s.bodyUp, bones.eyes * s_scale, s.bodyCrouchMost);
            auto com = bones.comRest;
            com.t.z -= crouch / s_scale;
            hands::PutLocal(tree, bones.com, com);
            third->UpdateDownwardPass(data, 0);

            // The feet step in the world, unturned by a selfie, and go through it afterwards.
            static Walk s_walk;
            static m::Vec3 s_was = placed.t;
            static m::Vec3 s_velocity{};
            const m::Vec3 moved = m::Sub(placed.t, s_was);
            s_was = placed.t;
            if (dt > 1e-4f) {
                const m::Vec3 v = m::Length(moved) > s.bodyWalk.snap ? m::Vec3{} : m::Scale(moved, 1.0f / dt);
                s_velocity = m::Add(s_velocity, m::Scale(m::Sub(v, s_velocity), std::min(dt * 10, 1.0f)));
            }
            m::Vec3 rest[2];
            for (int i = 0; i < 2; ++i) rest[i] = hands::Apply(placed, bones.footOnRoot[i].t);
            StepFeet(s_walk, rest, s_velocity, dt, s.bodyWalk);
            const m::Vec3 forward = m::Mul(root.r, m::Vec3{ 0, 1, 0 });
            const m::Vec3 right = m::Mul(root.r, m::Vec3{ 1, 0, 0 });
            for (int i = 0; i < 2; ++i) {
                hands::Xform foot = hands::Compose(root, bones.footOnRoot[i]);
                foot.t = hands::Apply(view, s_walk.foot[i].at);
                LayLeg(bones, i, foot, m::Add(forward, m::Scale(right, (i == 1 ? 1.0f : -1.0f) * s.bodyKneeOut)));
            }
        }
        third->UpdateDownwardPass(data, 0);

        if (s.bodyArms) {
            for (int i = 0; i < 2; ++i) {
                if (!at.tracked[i] || bones.arm[i].upper < 0) continue;
                hands::Xform hand = at.hand[i];
                hand.t = m::Add(hand.t, location);
                if (s.bodyHideHands && s.bodySelfieMetres <= 0) hand.s = 0.01f;   // the first-person hand is there; this one would show around its fingers
                hands::PoseArm(tree, bones.arm[i], i, hands::Compose(view, hand), root.r);
            }
            third->UpdateDownwardPass(data, 0);
        }
    }
}
