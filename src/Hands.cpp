// Hands.cpp - the first-person arms and weapon on the controllers, and shots from the muzzle.
//
// The game draws the arms and weapon in their own space near the world origin: first-person space plus the player's location is world space
// (HANDOFF: "The first-person pass"). Each frame after the game's animation:
//   1. the skeleton is laid under the head, turned only by the player's heading, so the shoulders don't tip with the head;
//   2. the gun goes on the right controller, and the hand wherever the animation holds it against the gun, so any gun works with no data for it;
//      with no gun out, each hand takes the place it would have around a pistol's grip;
//   3. each arm is solved from its shoulder to its hand.
// Bones: BSFlattenedBoneTree has a flat table of bones; those with a scene node take their transform from the node and the rest from the table
// (0x1416c7230 in 1.11.240), so a bone's local is written wherever it's read. Its update, UpdateDownwardPass on the tree's parent, does the rest.
//
// The arm solve follows the idea of FRIK's Skeleton::setArms (Fallout 4 VR Body, GPL-3.0); see HandLogic.h.
#include "Hands.h"
#include "Camera.h"
#include "Config.h"
#include "HandLogic.h"
#include "ConfigLogic.h"

namespace ngvr::hands
{
    namespace
    {
        namespace m = math;

        std::atomic<bool> g_active{ false };
        float             g_head[3]{};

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

        struct Arm { int upper = -1, fore1 = -1, fore2 = -1, fore3 = -1, hand = -1; float upperLength = 0, foreLength = 0; };
        struct Bones
        {
            RE::BSFlattenedBoneTree* tree = nullptr;
            Arm arm[2];
            int camera = -1, weapon = -1;
        };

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

        // The bones of this skeleton, found once. A new skeleton comes with a new tree (a load, power armor).
        Bones& BonesOf(RE::BSFlattenedBoneTree* a_tree)
        {
            static Bones s;
            if (s.tree == a_tree) return s;
            s = {};
            s.tree = a_tree;
            s.camera = FindBone(a_tree, "Camera");
            s.weapon = FindBone(a_tree, "Weapon");
            const char* const names[2][5] = { { "LArm_UpperArm", "LArm_ForeArm1", "LArm_ForeArm2", "LArm_ForeArm3", "LArm_Hand" }, { "RArm_UpperArm", "RArm_ForeArm1", "RArm_ForeArm2", "RArm_ForeArm3", "RArm_Hand" } };
            for (int i = 0; i < 2; ++i) {
                auto& a = s.arm[i];
                a.upper = FindBone(a_tree, names[i][0]); a.fore1 = FindBone(a_tree, names[i][1]); a.fore2 = FindBone(a_tree, names[i][2]); a.fore3 = FindBone(a_tree, names[i][3]); a.hand = FindBone(a_tree, names[i][4]);
                if (a.upper < 0 || a.fore1 < 0 || a.fore2 < 0 || a.fore3 < 0 || a.hand < 0) { REX::WARN("hands: arm {} of this skeleton has missing bones", i); a.upper = -1; continue; }
                a.upperLength = m::Length(LocalOf(a_tree, a.fore1).t);
                a.foreLength = m::Length(LocalOf(a_tree, a.fore2).t) + m::Length(LocalOf(a_tree, a.fore3).t) + m::Length(LocalOf(a_tree, a.hand).t);
                REX::INFO("hands: arm {}: upper {:.1f}, forearm {:.1f} units", i, a.upperLength, a.foreLength);
            }
            REX::INFO("hands: skeleton of {} bones; camera bone {}, weapon bone {}", a_tree->boneCount, s.camera, s.weapon);
            return s;
        }

        // A controller in first-person space, with the grip's own adjustment.
        Xform ControllerNow(const Controller& a_hand, const Pose& a_head, const m::Vec3& a_headAt, float a_yaw, float a_heading)
        {
            const float units = m::kUnitsPerMetre * GetSettings().worldScale;
            m::Mat3 rot;
            std::memcpy(rot.m, a_hand.pose.rot, sizeof rot.m);
            const m::Vec3 rel{ a_hand.pose.pos[0] - a_head.pos[0], a_hand.pose.pos[1] - a_head.pos[1], a_hand.pose.pos[2] - a_head.pos[2] };
            Xform x;
            x.r = TrackToGame(rot, a_yaw, a_heading);
            x.t = m::Add(a_headAt, m::Scale(TrackToGame(rel, a_yaw, a_heading), units));
            return x;
        }

        // Where the gun's own frame (x right, y along the barrel, z up) sits on the right controller, or the left mirrored.
        Grip GunGripDefault()
        {
            const auto& s = GetSettings();
            return { s.gripPitch, s.gripYaw, s.gripRoll, s.gripX, s.gripY, s.gripZ };
        }
        Grip SwungGripDefault()
        {
            const auto& s = GetSettings();
            return { s.meleePitch, s.meleeYaw, s.meleeRoll, s.meleeX, s.meleeY, s.meleeZ };
        }

        // ---- A grip for each weapon, saved by plugin and id in NGVR-Weapons.ini --------------------------------------
        std::mutex g_gripMutex;
        Grip g_heldGrip;                           // the weapon in hand now
        std::atomic<bool> g_adjusting{ false };
        std::atomic<bool> g_gunDrawn{ false };     // a gun is out, so the pick goes along its barrel; a bat's adjusted grip doesn't move the pick
        std::atomic<bool> g_blockPad{ false };     // adjusting, or a button pressed for it still down: it mustn't reach the game when it stops
        std::map<std::string, Grip> g_savedGrips;
        std::map<std::string, std::string> g_savedNames;

        void LoadGrips()
        {
            const auto path = PluginFile(L"NGVR-Weapons.ini");
            std::ifstream in(path, std::ios::binary);
            if (!in) return;
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            config::Values values;
            values.parse(text);
            constexpr std::string_view kSuffix = ".sgrip";
            for (const auto& [key, value] : values.entries) {
                if (key.size() <= kSuffix.size() || !key.ends_with(kSuffix)) continue;
                Grip g;
                if (GripFromText(value, g)) g_savedGrips[key.substr(0, key.size() - kSuffix.size())] = g;
            }
            REX::INFO("hands: {} saved grips in {}", g_savedGrips.size(), path.string());
        }

        void SaveGrips()
        {
            const auto path = PluginFile(L"NGVR-Weapons.ini");
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) { REX::WARN("hands: can't write {}", path.string()); return; }
            out << "; NGVR's saved grips, one section per weapon: plugin|id. Made by the adjust mode (hold both sticks in, see NGVR.ini [Hands]).\r\n";
            out << "; sGrip=pitch,yaw,roll degrees, then right,up,back metres, in the controller's axes. Delete a section to go back to the defaults.\r\n";
            for (const auto& [key, grip] : g_savedGrips) {
                out << "[" << key << "]\r\n";
                if (const auto name = g_savedNames.find(key); name != g_savedNames.end() && !name->second.empty()) out << "; " << name->second << "\r\n";
                out << "sGrip=" << GripText(grip) << "\r\n";
            }
            REX::INFO("hands: {} saved grips written to {}", g_savedGrips.size(), path.string());
        }

        // Where the weapon's own node says which form it is, so nothing depends on the layout of the process data.
        std::string KeyOfWeapon(RE::NiAVObject* a_child, std::string& a_name)
        {
            std::uint32_t id = 0;
            if (!a_child || !FormIdFromNodeName(a_child->name.c_str(), id)) return {};
            auto* form = RE::TESForm::GetFormByID(id);
            auto* file = form ? form->GetFile(0) : nullptr;
            if (!file) return {};
            a_name = std::string(RE::TESFullName::GetFullName(*form));
            return WeaponKey(file->GetFilename(), file->IsLight() ? (id & 0xFFF) : (id & 0xFFFFFF));
        }

        void TellPlayer(std::string a_text)
        {
            REX::INFO("hands: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = std::move(a_text)] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        Xform GunOnController(int a_side, const Grip& a_grip)
        {
            const auto& s = GetSettings();
            Xform grip;
            const float units = m::kUnitsPerMetre * s.worldScale;
            grip.t = m::Scale(m::Vec3{ a_grip.right, a_grip.up, a_grip.back }, units);
            const m::Mat3 turned = FromEulerDegrees(a_grip.pitch, a_grip.yaw, a_grip.roll);
            grip.r = m::Mul(turned, m::FromColumns({ 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }));   // the gun's x, y, z in the controller's axes: right, -z, up
            if (a_side == 0) {
                // Across the controller's x: the mirror image keeps a right-handed frame by also reversing the gun's x.
                grip.t.x = -grip.t.x;
                const m::Vec3 flipX{ -1, 1, 1 };
                const auto mirror = [&](const m::Vec3& v) { return m::Vec3{ v.x * flipX.x, v.y * flipX.y, v.z * flipX.z }; };
                grip.r = m::FromColumns(m::Scale(mirror(m::Column(grip.r, 0)), -1), mirror(m::Column(grip.r, 1)), mirror(m::Column(grip.r, 2)));
            }
            return grip;
        }

        // How the hand bone sits on a pistol's frame with the animation's ready pose (RArm_Hand against Weapon, measured in 1.11.240): the bone's x along the
        // barrel, y to the gun's right, z down, the frame's origin 7 units away. The left hand mirrors it: its axes run the same way round in a mirrored skeleton.
        Xform HandOnGun(int a_side)
        {
            Xform weaponInHand;
            weaponInHand.t = { 6.39f, -2.10f, -3.13f };
            weaponInHand.r = m::FromColumns({ 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });
            Xform handInGun = Inverse(weaponInHand);
            if (a_side == 0) {
                // The left hand: the bone's z is reversed as well as the mirror (the skeleton's collarbones show it).
                handInGun.t.x = -handInGun.t.x;
                const auto mirror = [](const m::Vec3& v) { return m::Vec3{ -v.x, v.y, v.z }; };
                handInGun.r = m::FromColumns(mirror(m::Column(handInGun.r, 0)), mirror(m::Column(handInGun.r, 1)), m::Scale(mirror(m::Column(handInGun.r, 2)), -1));
            }
            return handInGun;
        }

        void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_hand, const m::Mat3& a_body)
        {
            const auto& s = GetSettings();
            const int parent = a_tree->bone[a_arm.upper].parent;
            if (parent < 0) return;
            const Xform parentWorld = WorldOf(a_tree, parent);
            const m::Vec3 shoulder = WorldOf(a_tree, a_arm.upper).t;
            const float sign = a_side == 1 ? 1.0f : -1.0f;
            const m::Vec3 hint = m::Mul(a_body, m::Vec3{ sign * s.elbowOut, -s.elbowBack, -s.elbowDown });
            const m::Vec3 elbow = SolveElbow(shoulder, a_hand.t, a_arm.upperLength * s.armScale, a_arm.foreLength * s.armScale, hint);

            const m::Vec3 ux = m::Normalized(m::Sub(elbow, shoulder));
            const m::Vec3 fx = m::Normalized(m::Sub(a_hand.t, elbow));
            // An arm's bones bend towards their own +y and hinge about +z (measured on both arms).
            m::Vec3 inner = m::Sub(fx, m::Scale(ux, m::Dot(fx, ux)));
            if (m::Length(inner) < 1e-3f) inner = m::Sub(m::Scale(hint, -1), m::Scale(ux, m::Dot(hint, ux) * -1));
            inner = m::Normalized(inner);
            const m::Vec3 hinge = m::Cross(ux, inner);
            const m::Mat3 upperRot = m::FromColumns(ux, inner, hinge);
            const m::Mat3 foreRot = m::FromColumns(fx, m::Cross(hinge, fx), hinge);

            // The wrist's roll against the forearm, some of it taken up along the forearm. At rest the hand lies a quarter turn round from the forearm (right +, left -).
            const m::Mat3 neutral = RollX(foreRot, sign * m::Rad(90));
            const float roll = RollBetween(neutral, a_hand.r, 1) * s.forearmTwist * 0.5f;
            const m::Mat3 fore2Rot = RollX(foreRot, roll);
            const m::Mat3 fore3Rot = RollX(fore2Rot, roll);

            const float forearm = m::Length(m::Sub(a_hand.t, elbow));
            const Xform upperWorld{ upperRot, shoulder, 1 };
            const Xform fore1World{ foreRot, elbow, 1 };
            const Xform fore2World{ fore2Rot, m::Add(elbow, m::Scale(fx, forearm / 3)), 1 };
            const Xform fore3World{ fore3Rot, m::Add(elbow, m::Scale(fx, forearm * 2 / 3)), 1 };
            PutLocal(a_tree, a_arm.upper, Compose(Inverse(parentWorld), upperWorld));
            PutLocal(a_tree, a_arm.fore1, Compose(Inverse(upperWorld), fore1World));
            PutLocal(a_tree, a_arm.fore2, Compose(Inverse(fore1World), fore2World));
            PutLocal(a_tree, a_arm.fore3, Compose(Inverse(fore2World), fore3World));
            PutLocal(a_tree, a_arm.hand, Compose(Inverse(fore3World), a_hand));
        }

        // The node a shot leaves from, under the weapon node, or null when this isn't a gun.
        RE::NiAVObject* FireNode(RE::BSFlattenedBoneTree* a_tree, int a_weapon)
        {
            if (a_weapon < 0) return nullptr;
            auto* node = a_tree->bone[a_weapon].node.get();
            if (!node || node->children.empty()) return nullptr;
            static RE::BSFixedString s_name{ "ProjectileNode" };
            return node->GetObjectByName(s_name);
        }

        REL::THook<bool(RE::ProjectileLaunchData*)>* g_prepareHook = nullptr;
        std::uint64_t g_shots = 0;

        // What each aim model kicked the view by, in degrees per shot, before [Hands] bViewRecoil took it away. A modded gun has an
        // aim model of its own, made from one of these.
        std::unordered_map<const RE::BGSAimModel*, float> g_viewKick;
        std::atomic<float> g_kickToAdd{ 0.0f };   // from the game's thread to the render thread

        // What you activate. The game aims its pick from the camera's node, and hands the origin and the direction to one function (Address
        // Library 2219554, 0x140994b80 in 1.11.240; its only caller is 2233116, at +0x12d). The hand's ray goes in their place. It's the
        // same pick for the prompt, the activate button and a loot menu, so they all follow the hand.
        using PickFn = void(void*, void*, const RE::NiPoint3*, const RE::NiPoint3*, std::int32_t);
        REL::THook<PickFn>* g_pickHook = nullptr;

        void HookedPick(void* a_caster, void* a_what, const RE::NiPoint3* a_origin, const RE::NiPoint3* a_direction, std::int32_t a_layer)
        {
            const auto& s = GetSettings();
            const int side = s.pickHand == "right" ? 1 : s.pickHand == "left" ? 0 : -1;
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            const Frame frame = GetLatestFrame();
            if (side < 0 || !g_active || !root || !frame.head.valid || !frame.hand[side].tracked) { (*g_pickHook)(a_caster, a_what, a_origin, a_direction, a_layer); return; }
            Grip grip = GunGripDefault();
            if (side == 1 && g_gunDrawn) { std::scoped_lock l(g_gripMutex); grip = g_heldGrip; }
            const Xform controller = ControllerNow(frame.hand[side], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
            const Xform aim = Compose(controller, GunOnController(side, grip));
            const m::Vec3 along = m::Column(aim.r, 1);
            const RE::NiPoint3 origin{ root->world.translate.x + aim.t.x, root->world.translate.y + aim.t.y, root->world.translate.z + aim.t.z };
            const RE::NiPoint3 direction{ along.x, along.y, along.z };
            if (s.logShots) {
                static int s_logged = 0;
                if (s_logged++ % 600 == 0) REX::INFO("hands: the pick goes from ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f}); the game's from ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f})", origin.x, origin.y, origin.z, along.x, along.y, along.z, a_origin->x, a_origin->y, a_origin->z, a_direction->x, a_direction->y, a_direction->z);
            }
            (*g_pickHook)(a_caster, a_what, &origin, &direction, a_layer);
        }

        // How hard this gun kicks in the hand, from what it would have done to the view. A shot from the player's gun.
        void GunFired(const RE::ProjectileLaunchData* a_data)
        {
            const auto& s = GetSettings();
            float degrees = s.recoilReference;
            auto* instance = a_data->fromWeapon.instanceData ? static_cast<RE::TESObjectWEAP::InstanceData*>(a_data->fromWeapon.instanceData.get()) : nullptr;
            if (auto* aim = instance ? instance->aimModel : nullptr) {
                auto& data = aim->aimModelData;
                const auto known = g_viewKick.find(aim);
                const float own = (data.aimModelRecoilMaxDegPerShot + data.aimModelRecoilMinDegPerShot) * 0.5f;
                if (known != g_viewKick.end()) degrees = known->second;
                else if (own > 0) degrees = own;
                if (!s.viewRecoil) { data.aimModelRecoilMaxDegPerShot = 0; data.aimModelRecoilMinDegPerShot = 0; }
            }
            const float strength = s.recoilByWeapon && s.recoilReference > 0 ? std::clamp(degrees / s.recoilReference, 0.25f, 3.0f) : 1.0f;
            if (s.logShots) REX::INFO("hands: fired; the game's kick {:.2f} degrees, in the hand {:.2f}", degrees, strength);
            float expected = g_kickToAdd.load();
            while (!g_kickToAdd.compare_exchange_weak(expected, expected + strength)) {}
        }

        bool HookedPrepareLaunch(RE::ProjectileLaunchData* a_data)
        {
            const bool ok = (*g_prepareHook)(a_data);
            const auto& s = GetSettings();
            auto* player = RE::PlayerCharacter::GetSingleton();
            static int s_calls = 0;
            if (s.logShots || s_calls < 5) REX::INFO("hands: prepare launch {}: result {}, shooter {} player {}, active {}", s_calls, ok, a_data ? static_cast<const void*>(a_data->shooter) : nullptr, static_cast<const void*>(player), g_active.load());
            ++s_calls;
            if (ok && a_data && a_data->shooter == player) GunFired(a_data);
            if (!ok || !s.aimFromMuzzle || !g_active || !a_data || a_data->shooter != player) return ok;
            // VATS aims for itself (0x140e42fc4 in 1.11.240).
            auto* fp = player->firstPerson3D.get();
            auto* tree = fp ? RE::BSUtilities::GetFlattenedBoneTree(fp) : nullptr;
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            if (!tree || !root || !cam->currentState || cam->currentState->id.get() != RE::CameraState::kFirstPerson) return ok;
            const auto& bones = BonesOf(tree);
            auto* muzzle = FireNode(tree, bones.weapon);
            auto* weapon = bones.weapon >= 0 ? tree->bone[bones.weapon].node.get() : nullptr;
            const Frame frame = GetLatestFrame();
            const auto& hand = frame.hand[1];
            if (!muzzle || !weapon || !hand.tracked || !frame.head.valid) return ok;

            // The controller as it is now, the gun on it, and the muzzle on the gun by the gun's own nodes: the animation may have the nodes elsewhere right now.
            const Xform controller = ControllerNow(hand, frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
            Grip held;
            { std::scoped_lock l(g_gripMutex); held = g_heldGrip; }
            Xform at = Compose(controller, GunOnController(1, held));
            Xform chain;
            for (RE::NiAVObject* n = muzzle; n && n != weapon; n = n->parent) chain = Compose(ToXform(n->local), chain);
            at = Compose(at, chain);
            const m::Vec3 from = m::Add(m::Vec3{ root->world.translate.x, root->world.translate.y, root->world.translate.z }, at.t);
            const m::Vec3 along = m::Column(at.r, 1);
            const auto angles = AnglesFor(along);
            if (s.logShots) {
                // The muzzle as the last frame drew it, in world space, to show the shot leaves the gun that's on show.
                const auto& w = muzzle->world;
                const m::Vec3 drawn{ w.translate.x + player->data.location.x, w.translate.y + player->data.location.y, w.translate.z + player->data.location.z };
                const m::Vec3 drawnAlong{ w.rotate.entry[1].x, w.rotate.entry[1].y, w.rotate.entry[1].z };
                const auto da = AnglesFor(drawnAlong);
                REX::INFO("hands: shot {}: drawn muzzle ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}", g_shots, drawn.x, drawn.y, drawn.z, m::Deg(da.z), m::Deg(da.x));
            }
            if (s.logShots || g_shots < 3) {
                REX::INFO("hands: shot {}: game's origin ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}; from the muzzle ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}", g_shots,
                    a_data->origin.x, a_data->origin.y, a_data->origin.z, m::Deg(a_data->zAngle), m::Deg(a_data->xAngle), from.x, from.y, from.z, m::Deg(angles.z), m::Deg(angles.x));
            }
            ++g_shots;
            a_data->origin = { from.x, from.y, from.z };
            a_data->zAngle = angles.z;
            a_data->xAngle = angles.x;
            return ok;
        }
    }

    bool Adjusting() { return g_blockPad; }

    void OnGameData()
    {
        LoadGrips();
        const auto& s = GetSettings();
        auto* handler = RE::TESDataHandler::GetSingleton();
        if (!handler || s.viewRecoil) return;
        auto& forms = handler->GetFormArray<RE::BGSAimModel>();
        for (auto* aim : forms) {
            if (!aim) continue;
            auto& data = aim->aimModelData;
            g_viewKick[aim] = (data.aimModelRecoilMaxDegPerShot + data.aimModelRecoilMinDegPerShot) * 0.5f;
            data.aimModelRecoilMaxDegPerShot = 0;
            data.aimModelRecoilMinDegPerShot = 0;
        }
        REX::INFO("hands: the game's kick to the view is off, on {} aim models", g_viewKick.size());
    }

    void InstallHooks()
    {
        if (!GetSettings().handsEnabled) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("hands: the launch call site is only known for 1.11.240; shots leave from the camera");
            return;
        }
        // TESObjectWEAP::Fire (2198960) prepares its launch data at +0x285, the call at 0x140479c35 to 0x140e42ea0, and takes the angles from it for its cone of fire.
        static REL::THook<bool(RE::ProjectileLaunchData*)> hook{ "TESObjectWEAP::Fire prepare launch", REL::ID{ 2198960 }, 0x285, &HookedPrepareLaunch };
        if (GetSettings().pickHand != "head") {
            const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2233116 } }.address() + 0x12d;
            const auto target = REL::Relocation<std::uintptr_t>{ REL::ID{ 2219554 } }.address();
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(site);
            const auto called = site + 5 + *reinterpret_cast<const std::int32_t*>(bytes + 1);
            if (bytes[0] != 0xE8 || called != target) {
                REX::WARN("hands: the pick's call isn't where expected ({:#x} calls {:#x}, not {:#x}); the game keeps its own", site, called, target);
            } else {
                static REL::THook<PickFn> pick{ "the view caster's pick", REL::ID{ 2233116 }, 0x12d, &HookedPick };
                g_pickHook = &pick;
                pick.Init();
                REX::INFO("hands: the pick follows the {} hand: {}", GetSettings().pickHand, pick.Enable() ? "installed" : "FAILED");
            }
        }
        g_prepareHook = &hook;
        hook.Init();
        REX::INFO("hands: launch hook {}", hook.Enable() ? "installed" : "FAILED");
    }

    void Update(const Frame& a_frame)
    {
        g_active = false;
        const auto& s = GetSettings();
        if (!s.handsEnabled || !a_frame.head.valid) return;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        if (s.logShots && player) {
            static int s_gun = -1, s_weapon = -1;
            const int gun = static_cast<int>(player->gunState), weapon = static_cast<int>(player->weaponState);
            if (gun != s_gun || weapon != s_weapon) { REX::INFO("hands: gun state {}, weapon state {}", gun, weapon); s_gun = gun; s_weapon = weapon; }
        }
        if (!player || !root || !cam->currentState || cam->currentState->id.get() != RE::CameraState::kFirstPerson) return;
        auto* fp = player->firstPerson3D.get();
        auto* tree = fp ? RE::BSUtilities::GetFlattenedBoneTree(fp) : nullptr;
        if (!tree) return;
        auto& bones = BonesOf(tree);
        if (bones.camera < 0) return;

        // The head in first-person space: world minus the player's location.
        const m::Vec3 headAt{ root->world.translate.x - player->data.location.x, root->world.translate.y - player->data.location.y, root->world.translate.z - player->data.location.z };
        const float yaw = PlayYaw(), heading = PlayHeading();

        // 1. The skeleton under the head, by the player's heading alone.
        const m::Mat3 body = m::RotZ(-heading);
        Xform skeleton;
        skeleton.r = body;
        skeleton.t = m::Sub(headAt, m::Mul(body, LocalOf(tree, bones.camera).t));
        Xform local = skeleton;
        if (fp->parent) local = Compose(Inverse(ToXform(fp->parent->world)), skeleton);
        FromXform(local, fp->local);
        RE::NiUpdateData data;
        fp->UpdateDownwardPass(data, 0);

        // 2. The hands.
        auto* muzzle = FireNode(tree, bones.weapon);
        // A gun goes on the controller and the hand follows, however the animation holds it. Something swung stays in the hand: its
        // length runs out of the top of the fist, and laid along the barrel's line it would bend the wrist a quarter turn.
        auto* weaponNode = bones.weapon >= 0 ? tree->bone[bones.weapon].node.get() : nullptr;
        const bool drawn = player->GetWeaponMagicDrawn();
        const bool gun = muzzle && drawn;
        g_gunDrawn = gun;
        if (s.logShots) {
            static RE::NiAVObject* s_loggedChild = nullptr;
            RE::NiAVObject* child = drawn && weaponNode && !weaponNode->children.empty() ? weaponNode->children[0].get() : nullptr;
            if (child != s_loggedChild) {
                s_loggedChild = child;
                if (child) {
                    const auto w = LocalOf(tree, bones.weapon);
                    REX::INFO("hands: in the hand: '{}', its node's local ({:.2f} {:.2f} {:.2f}); {}", child->name.c_str(), w.t.x, w.t.y, w.t.z, muzzle ? "a muzzle" : "no muzzle");
                    REX::INFO("hands:   the node's axes in the hand: x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f})", w.r.m[0][0], w.r.m[1][0], w.r.m[2][0], w.r.m[0][1], w.r.m[1][1], w.r.m[2][1], w.r.m[0][2], w.r.m[1][2], w.r.m[2][2]);
                    if (muzzle) {
                        Xform chain;
                        for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                        REX::INFO("hands:   the muzzle on the node: ({:.2f} {:.2f} {:.2f}), along ({:.2f} {:.2f} {:.2f})", chain.t.x, chain.t.y, chain.t.z, chain.r.m[0][1], chain.r.m[1][1], chain.r.m[2][1]);
                    }
                }
            }
        }
        // Which weapon is out, and how it sits.
        RE::NiAVObject* held = drawn && weaponNode && !weaponNode->children.empty() ? weaponNode->children[0].get() : nullptr;
        static RE::NiAVObject* s_heldWas = nullptr;
        static std::string s_heldKey, s_heldName;
        static bool s_heldFirst = true;
        if (held != s_heldWas || s_heldFirst) {
            s_heldFirst = false;
            s_heldWas = held;
            s_heldKey = KeyOfWeapon(held, s_heldName);
            Grip grip = held && !muzzle ? SwungGripDefault() : GunGripDefault();   // nothing in the hand: it still points, for the pick
            if (const auto saved = g_savedGrips.find(s_heldKey); saved != g_savedGrips.end()) {
                grip = saved->second;
                REX::INFO("hands: {} has a saved grip: {}", s_heldKey, GripText(grip));
            }
            std::scoped_lock l(g_gripMutex);
            g_heldGrip = grip;
        }
        Grip heldGrip;
        { std::scoped_lock l(g_gripMutex); heldGrip = g_heldGrip; }

        // Adjusting: both sticks held in starts and stops it. Sticks change the grip, right A saves, right B puts it back, left A goes to the default.
        static auto s_lastAdjust = std::chrono::steady_clock::now();
        const auto nowAdjust = std::chrono::steady_clock::now();
        const float adjustDt = std::chrono::duration<float>(nowAdjust - s_lastAdjust).count();
        s_lastAdjust = nowAdjust;
        {
            static std::chrono::steady_clock::time_point s_chordSince{};
            static bool s_chordDown = false, s_chordFired = false;
            static Grip s_before;
            static std::uint32_t s_buttonsWas[2]{};
            static float s_sinceTold = 0;
            const auto& l = a_frame.hand[0];
            const auto& r = a_frame.hand[1];
            const bool chord = s.adjustHoldSeconds > 0 && (l.buttons & kStickClick) && (r.buttons & kStickClick);
            if (chord && !s_chordDown) { s_chordDown = true; s_chordFired = false; s_chordSince = nowAdjust; }
            if (!chord) s_chordDown = false;
            bool toggled = false;
            if (chord && !s_chordFired && std::chrono::duration<float>(nowAdjust - s_chordSince).count() >= s.adjustHoldSeconds) { s_chordFired = true; toggled = true; }
            const auto pressed = [&](const Controller& a_h, int a_i, std::uint32_t a_bit) { return (a_h.buttons & a_bit) && !(s_buttonsWas[a_i] & a_bit); };
            if (!g_adjusting && toggled) {
                if (!held || s_heldKey.empty()) TellPlayer("Draw a weapon to adjust its grip");
                else {
                    s_before = heldGrip;
                    g_adjusting = true;
                    TellPlayer(std::format("Adjusting {}. Sticks move it, right grip for roll and back. A saves, B cancels", s_heldName));
                }
            } else if (g_adjusting) {
                if (toggled || !held || pressed(r, 1, kB)) {
                    { std::scoped_lock g(g_gripMutex); g_heldGrip = s_before; }
                    heldGrip = s_before;
                    g_adjusting = false;
                    TellPlayer("Grip unchanged");
                } else if (pressed(r, 1, kA)) {
                    g_savedGrips[s_heldKey] = heldGrip;
                    g_savedNames[s_heldKey] = s_heldName;
                    SaveGrips();
                    g_adjusting = false;
                    TellPlayer(std::format("Grip saved for {}", s_heldName));
                } else {
                    Grip next = pressed(l, 0, kA) ? (muzzle ? GunGripDefault() : SwungGripDefault()) : heldGrip;
                    next = AdjustGrip(next, l.stickX, l.stickY, r.stickX, r.stickY, (r.buttons & kGrip) != 0, adjustDt, s.adjustDegreesPerSecond, s.adjustMetresPerSecond);
                    { std::scoped_lock g(g_gripMutex); g_heldGrip = next; }
                    heldGrip = next;
                    s_sinceTold += adjustDt;
                    if (s_sinceTold > 1.0f && (l.stickX != 0 || l.stickY != 0 || r.stickX != 0 || r.stickY != 0)) { s_sinceTold = 0; REX::INFO("hands: grip now {}", GripText(next)); }
                }
            }
            s_buttonsWas[0] = l.buttons;
            s_buttonsWas[1] = r.buttons;
            if (g_adjusting) g_blockPad = true;
            else if (!(l.buttons | r.buttons)) g_blockPad = false;
        }

        // The gun's kick, and the pulse in the controller.
        static float s_kick = 0;
        static auto s_lastKick = std::chrono::steady_clock::now();
        const auto nowKick = std::chrono::steady_clock::now();
        const float kickDt = std::chrono::duration<float>(nowKick - s_lastKick).count();
        s_lastKick = nowKick;
        const float added = g_kickToAdd.exchange(0.0f);
        s_kick = StepKick(s_kick, added, 3.0f, kickDt, s.recoilReturnSeconds);
        if (added > 0 && s.hapticSeconds > 0) { if (auto* hs = GetHeadset()) hs->Haptic(1, s.hapticSeconds, std::clamp(added * s.hapticStrength, 0.0f, 1.0f)); }
        for (int i = 0; i < 2; ++i) {
            const auto& hand = a_frame.hand[i];
            const auto& arm = bones.arm[i];
            if (!hand.tracked || arm.upper < 0) continue;
            const Xform controller = ControllerNow(hand, a_frame.head, headAt, yaw, heading);
            Xform gunAt = Compose(controller, GunOnController(i, i == 1 && held ? heldGrip : GunGripDefault()));
            if (i == 1 && gun && s_kick > 1e-3f) gunAt = Compose(gunAt, KickOf(s_kick, s.recoilPitchDegrees, s.recoilBack));
            Xform handAt;
            if (i == 1 && gun) handAt = Compose(gunAt, Inverse(LocalOf(tree, bones.weapon)));   // wherever the animation holds it against the gun
            else handAt = Compose(gunAt, HandOnGun(i));
            PoseArm(tree, arm, i, handAt, body);
        }
        fp->UpdateDownwardPass(data, 0);

        g_head[0] = headAt.x; g_head[1] = headAt.y; g_head[2] = headAt.z;
        g_active = true;
    }

    bool FirstPersonHead(float a_out[3])
    {
        if (!g_active) return false;
        std::copy_n(g_head, 3, a_out);
        return true;
    }
}
