// Throw.cpp - [Throw]: a throwable by hand. See Throw.h, ThrowLogic.h, and HANDOFF, "Throwing by hand".
//
// The throw is the game's own: TESObjectWEAP::Fire (ID 2198960, 0x1404799b0 in 1.11.240) with the equipped throwable, as its throw
// animation's release would. From the disassembly: the weapon instance in rcx (its +0 the form, +8 the instance data), the shooter in
// rdx (checked for an actor, form type 0x41), the equip index in r8d, the ammo in r9 (null: the fire finds it) and a poison on the
// stack; CommonLibF4 names the ID TESObjectWEAP::Fire. Its launch is prepared at +0x285 (Hands.cpp hooks it, and hands a throw by hand
// here: the origin is the hand, the angles the swing's), then made at +0x6e6, the call at 0x14047a096 to 0x140e421e0 (ID 2236958)
// with a handle to fill and the launch data, whose handle the fire then looks up. That call is checked at run time before it's hooked,
// and what it made is checked to be a projectile reference of the throwable's, fired by the player, before it's touched: its velocity
// (Projectile +0x18c) set to the swing's, and its fuse (+0x230, explosionTimer) shortened by the cooking. The fuse to cook from is the
// throwable's projectile's own timer (BGSProjectileData +0x24), when that projectile goes off on a timer (kExplosionAltTrigger).
#include "Throw.h"
#include "Vats.h"
#include "Holsters.h"
#include "Forever.h"

#include "BoneTree.h"
#include "Camera.h"
#include "CallSite.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "Debug.h"
#include "Grab.h"
#include "Input.h"
#include "GrabLogic.h"
#include "HandLogic.h"
#include "Hands.h"
#include "HeldPoseLogic.h"
#include "HiggsLogic.h"
#include "Headset.h"
#include "MenuRef.h"
#include "Physics.h"
#include "ShapeLogic.h"
#include "ThrowLogic.h"

#include <atomic>
#include <memory>
#include <d3d11.h>
#include <map>
#include <mutex>
#include <optional>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include <windows.h>
#undef ERROR  // wingdi.h defines ERROR, which REX::ERROR is not

namespace ngvr::throwing
{
    namespace
    {
        namespace m = math;

        constexpr std::ptrdiff_t kLaunchCall = 0x6e6;   // in TESObjectWEAP::Fire: the call that makes the projectile
        constexpr float          kCmPerUnit = 100.0f / m::kUnitsPerMetre;
        constexpr float          kHalfUnits = 2.0f;   // about half a grenade's width

        std::atomic<bool> g_ownsOnGrip{ false }, g_ownsOffGrip{ false }, g_active{ false };
        std::mutex        g_updateMutex;   // Update, from the camera update, against OnLoadStarting, from the game's messages
        State             g_state;
        int               g_onSide = 1;
        // Each grip is ours from its press to its let-go, or not at all, so the game never sees half a press: whether it was ours at the
        // press, and whether it was down last frame.
        bool              g_onLatched = false, g_offLatched = false, g_onDown = false, g_offDown = false;
        RE::TESObjectWEAP* g_heldForm = nullptr;   // the throwable that came into the hand

        // The equipped throwable: a grenade or a mine in the player's equipped items, with its equip index.
        struct Throwable
        {
            RE::TESObjectWEAP*               form = nullptr;
            RE::TESObjectWEAP::InstanceData* instance = nullptr;
            RE::BGSEquipIndex                index{};
        };
        bool FindThrowable(RE::PlayerCharacter* a_player, Throwable& a_out)
        {
            const auto w = equipped::Find(a_player, [](const equipped::Weapon& a_w) {
                const auto type = a_w.form->weaponData.type.get();
                return type == RE::WEAPON_TYPE::kGrenade || type == RE::WEAPON_TYPE::kMine;
            });
            if (!w) return false;
            a_out.form = w.form;
            a_out.instance = w.instance;
            a_out.index = w.index;
            return true;
        }
        std::int32_t CountOf(RE::PlayerCharacter* a_player, RE::TESObjectWEAP* a_form)
        {
            return a_player && a_form ? static_cast<std::int32_t>(a_player->GetInventoryObjectCount(a_form)) : 0;
        }
        // Its fuse: its projectile's timer, if that projectile goes off on one. 0: it goes off when it hits.
        float FuseOf(const Throwable& a_t)
        {
            auto* const projectile = a_t.form ? RE::TESObjectWEAP::GetProjectile(a_t.form, nullptr, a_t.instance) : nullptr;
            if (!projectile) return 0;
            constexpr std::uint32_t kAltTrigger = 0x4;   // BGSProjectileFlags::kExplosionAltTrigger
            const float timer = projectile->data.explosionTimer;
            return (projectile->data.flags & kAltTrigger) && std::isfinite(timer) && timer > 0 && timer < 60 ? timer : 0;
        }
        // A knife, a dart or a stick grenade: its projectile is an arrow (PARW), with no body.
        bool FliesAsArrow(const Throwable& a_t)
        {
            auto* const projectile = a_t.form ? RE::TESObjectWEAP::GetProjectile(a_t.form, nullptr, a_t.instance) : nullptr;
            constexpr std::uint32_t kArrow = 0x400000;   // BGSProjectileFlags::kMotionArrow
            return projectile && (projectile->data.flags & kArrow);
        }
        // No pin to pull: a mine ([Throw] bMinesWithoutPin), or a knife or dart, a throwable whose projectile flies as an arrow with no
        // timed fuse ([Throw] bThrownWeaponsWithoutPin). The stick grenades fly as arrows too, on a 5.5 s fuse, and keep theirs, as does
        // Weaponsmith Extended 2's explosive throwing knife (5 s). The user's weapon test of 12 December: "mines should not need the pull
        // the pin mechanic"; the throwing knife "shouldn't need the pin pulling".
        const char* PinlessWhy(const Throwable& a_t)
        {
            if (!a_t.form) return nullptr;
            const auto& s = GetSettings();
            if (s.throwMinesWithoutPin && a_t.form->weaponData.type.get() == RE::WEAPON_TYPE::kMine) return "a mine ([Throw] bMinesWithoutPin)";
            return s.throwThrownWithoutPin && FliesAsArrow(a_t) && !(FuseOf(a_t) > 0) ? "thrown as an arrow, no timed fuse ([Throw] bThrownWeaponsWithoutPin)" : nullptr;
        }

        // ---- in the hand ----
        static const RE::BSFixedString& kHeldName = Forever<RE::BSFixedString>("NGVRThrowable");
        RE::NiPointer<RE::NiAVObject>& g_held = Forever<RE::NiPointer<RE::NiAVObject>>();           // the copy in the hand
        RE::NiPointer<RE::NiAVObject>& g_hiddenWeapon = Forever<RE::NiPointer<RE::NiAVObject>>();   // the gun's node, culled while the throwable's in the hand
        m::Vec3 g_heldLocal;                            // its place on the hand bone, in the bone's units
        m::Vec3 g_pinLocal;                             // where the off hand takes its pin, on the hand bone ([Throw] sPinAt, else its middle)
        bool    g_lighterIn = false;                    // g_pin is the lighter ([Throw] sLighterModel)
        m::Vec3 g_flameLocal;                           // and its flame's lighting point on the off hand's bone ([Throw] sLighterFlameAt)
        bool    g_flameUp = false;                      // the lighter's flame stands up ([Throw] bLighterFlameUp)
        m::Vec3 g_flameBaseLocal;                       // and then its billboard's place on the off hand's bone,
        float   g_flameRise = 0;                        // and its lighting point's height over that, up the world's up, in the bone's units
        // For the fingers (FingerBox, from the hands' update): which hand holds it, where on the bone and how round, in the bone's units.
        struct HeldBox
        {
            int     side = -1;
            m::Vec3 local;
            float   radius = 0;
            bool          fitted = false;   // [Throw] bFingersFitModel: lo to hi, its own shapes' box in its frame, put on the bone by hold
            hands::Xform  hold;
            m::Vec3       lo, hi;
            bool                  hasFingers = false;   // [Throw] bSavedFingers: its sThrowFingers, thumb to little, root to tip
            std::array<float, 15> fingers{};
            bool                  hasThumb = false;     // and its sThrowThumb: the thumb root's turn past its curl, the left hand's degrees
            std::array<float, 3>  thumb{};
        };
        std::mutex g_heldBoxMutex;
        HeldBox    g_heldBox;
        RE::NiNode* HandBone(int a_side)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const root = player ? player->firstPerson3D.get() : nullptr;
            auto* const bone = root ? root->GetObjectByName(RE::BSFixedString{ a_side == 0 ? "LArm_Hand" : "RArm_Hand" }) : nullptr;
            return bone ? bone->IsNode() : nullptr;
        }
        // [Throw] sPinModel: the pin's stand-in in the off hand.
        RE::NiPointer<RE::NiAVObject>& g_pin = Forever<RE::NiPointer<RE::NiAVObject>>();
        RE::NiPointer<RE::NiAVObject>& g_pinShape = Forever<RE::NiPointer<RE::NiAVObject>>();   // [Throw] sPinParts: the pin's own shape, on the off hand's bone
        void UnshowPin()
        {
            if (g_pinShape) {
                if (auto* const parent = g_pinShape->parent) parent->DetachChild(g_pinShape.get());
                g_pinShape.reset();
            }
            if (g_pin) {
                if (auto* const parent = g_pin->parent) parent->DetachChild(g_pin.get());
                g_pin.reset();
            }
            g_lighterIn = false;
            g_flameUp = false;
        }
        // ---- [Throw] sPinParts: the throwable's own pin and ring, taken off its model at the pull and held in the off hand ----
        // The game's grenades are one shape, pin and all (GrenadeFrag.nif: one BSTriShape of 862 vertices), but the pin's pieces are
        // parts of it that touch nothing else: a ring of 123 vertices and a pin of 64 (read from the model). The parts inside the box
        // sPinParts gives for the throwable's model become a shape of their own, the rest another that takes the original's place in
        // the hand. Each is a copy of the original shape (its shader and material as the game set them up) drawing only its triangles
        // (ShapeOf). The pin's shape goes onto the off hand's bone where it was on the throwable, so it's pulled away.
        std::string ToLower(std::string a_s)
        {
            for (auto& c : a_s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return a_s;
        }
        std::string Trim(const std::string& a_s)
        {
            const auto b = a_s.find_first_not_of(" \t"), e = a_s.find_last_not_of(" \t");
            return b == std::string::npos ? std::string{} : a_s.substr(b, e - b + 1);
        }
        std::vector<std::string> Split(const std::string& a_s, char a_by)
        {
            std::vector<std::string> out;
            std::size_t at = 0;
            while (at <= a_s.size()) {
                const auto next = a_s.find(a_by, at);
                out.push_back(a_s.substr(at, next == std::string::npos ? std::string::npos : next - at));
                if (next == std::string::npos) break;
                at = next + 1;
            }
            return out;
        }
        struct PinBox { std::string model; m::Vec3 lo, hi; };
        // One model|xmin,ymin,zmin,xmax,ymax,zmax entry, the model trimmed as written. False if it isn't one.
        bool PinBoxOf(const std::string& a_entry, PinBox& a_out)
        {
            const auto bar = a_entry.find('|');
            if (bar == std::string::npos) return false;
            float f[6]{};
            if (std::sscanf(a_entry.c_str() + bar + 1, "%f,%f,%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]) != 6) return false;
            a_out = { Trim(a_entry.substr(0, bar)), { f[0], f[1], f[2] }, { f[3], f[4], f[5] } };
            return true;
        }
        // Every box sPinParts gives a model: the flash bang's two rings are one box, and each ring's pin, through the fuse head, its own.
        std::vector<shape::Box> PinBoxesFor(const char* a_model)
        {
            std::vector<shape::Box> out;
            if (!a_model) return out;
            const std::string want = ToLower(a_model);
            for (const auto& entry : Split(GetSettings().throwPinParts, ';')) {
                PinBox one;
                if (!PinBoxOf(entry, one) || ToLower(one.model) != want) continue;
                auto& box = out.emplace_back();
                box.lo = one.lo;
                box.hi = one.hi;
            }
            return out;
        }
        // [Throw] sHoldModels: the throwable's own hold, model|x,y,z,pitch,yaw,roll, the model as its form names it. False if none.
        bool HoldFor(const char* a_model, float (&a_out)[6])
        {
            if (!a_model) return false;
            const std::string want = ToLower(a_model);
            for (const auto& entry : Split(GetSettings().throwHoldModels, ';')) {
                const auto bar = entry.find('|');
                if (bar == std::string::npos) continue;
                float f[6]{};
                if (std::sscanf(entry.c_str() + bar + 1, "%f,%f,%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]) != 6) continue;
                if (Trim(ToLower(entry.substr(0, bar))) != want) continue;
                std::copy(std::begin(f), std::end(f), a_out);
                return true;
            }
            return false;
        }
        // [Throw] sPinAt: where on its own model the off hand takes the pin, model|x,y,z, the model as its form names it. False if none.
        bool PinAtFor(const char* a_model, m::Vec3& a_out)
        {
            if (!a_model) return false;
            const std::string want = ToLower(a_model);
            for (const auto& entry : Split(GetSettings().throwPinAt, ';')) {
                const auto bar = entry.find('|');
                if (bar == std::string::npos) continue;
                float f[3]{};
                if (std::sscanf(entry.c_str() + bar + 1, "%f,%f,%f", &f[0], &f[1], &f[2]) != 3) continue;
                if (Trim(ToLower(entry.substr(0, bar))) != want) continue;
                a_out = { f[0], f[1], f[2] };
                return true;
            }
            return false;
        }
        // [Throw] sLitModels: the models, as their forms name them, lit at the pull instead of pinned.
        bool LitFor(const char* a_model)
        {
            if (!a_model) return false;
            const std::string want = ToLower(a_model);
            for (const auto& entry : Split(GetSettings().throwLitModels, ';'))
                if (Trim(ToLower(entry)) == want) return true;
            return false;
        }
        RE::BSTriShape* FirstShape(RE::NiAVObject* a_object, int a_depth = 0)
        {
            if (!a_object || a_depth > 8) return nullptr;
            if (auto* const shape = a_object->IsTriShape(); shape && !shape->skinInstance) return shape;
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children)
                    if (auto* const found = FirstShape(child.get(), a_depth + 1)) return found;
            return nullptr;
        }
        // Every shape under a_object, depth first, as FirstShape finds the first.
        void Shapes(RE::NiAVObject* a_object, std::vector<RE::BSTriShape*>& a_out, int a_depth = 0)
        {
            if (!a_object || a_depth > 8) return;
            if (auto* const shape = a_object->IsTriShape(); shape && !shape->skinInstance) { a_out.push_back(shape); return; }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) Shapes(child.get(), a_out, a_depth + 1);
        }
        hands::Xform ChainTo(const RE::NiAVObject* a_node, const RE::NiAVObject* a_stop)
        {
            hands::Xform chain;
            for (const RE::NiAVObject* n = a_node; n && n != a_stop; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            return chain;
        }
        // [Throw] bFingersFitModel: the box round the points of every shape under a_object, on a_top's frame, a_top's own place left out (the
        // hold replaces it). Shapes whose points aren't on the CPU, or are skinned, are counted in a_unread.
        void ModelBox(RE::NiAVObject* a_object, const RE::NiAVObject* a_top, shape::Box& a_box, int& a_unread, int a_depth = 0)
        {
            if (!a_object || a_depth > 8) return;
            if (auto* const tri = a_object->IsTriShape()) {
                auto* const rd = tri->skinInstance ? nullptr : static_cast<RE::BSGraphics::TriShape*>(tri->rendererData);
                auto* const vb = rd ? rd->vertexBuffer : nullptr;
                if (!vb || !vb->data || vb->invalidCpuData) { ++a_unread; return; }
                const hands::Xform to = ChainTo(tri, a_top);
                if (shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, tri->numVertices, shape::LayoutOf(tri->vertexDesc.desc),
                        [&](const m::Vec3& a_p) { a_box.Add(hands::Apply(to, a_p)); }) == 0)
                    ++a_unread;
                return;
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) ModelBox(child.get(), a_top, a_box, a_unread, a_depth + 1);
        }
        struct Mesh
        {
            std::vector<m::Vec3>        points;
            std::vector<std::uint16_t>  indices;
        };
        bool ReadMesh(RE::BSTriShape* a_shape, Mesh& a_out)
        {
            auto* const rd = static_cast<RE::BSGraphics::TriShape*>(a_shape->rendererData);
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            auto* const ib = rd ? rd->indexBuffer : nullptr;
            const std::uint64_t desc = a_shape->vertexDesc.desc;
            const auto layout = shape::LayoutOf(desc);
            const std::uint32_t nv = a_shape->numVertices, ni = a_shape->numTriangles * 3;
            if (!vb || !vb->data || vb->invalidCpuData || !ib || !ib->data || !layout.valid || static_cast<std::size_t>(nv) * layout.stride > vb->dataSize ||
                static_cast<std::size_t>(ni) * 2 > ib->dataSize)
                return false;
            const auto* data = static_cast<const std::uint8_t*>(vb->data);
            for (std::uint32_t i = 0; i < nv; ++i) a_out.points.push_back(shape::PositionAt(data, layout, i));
            a_out.indices.assign(static_cast<const std::uint16_t*>(ib->data), static_cast<const std::uint16_t*>(ib->data) + ni);
            return true;
        }
        // A copy of a_like drawing only a_mesh's triangles flagged a_want: the original's vertex buffer, and an index buffer of its own
        // (the renderer's CreateTriShape never returned, from the camera's update or an F4SE task: tpp2, tpp3). The copy's renderer
        // data is NGVR's while it shows; the original's is put back before the copy goes (PutBackGeometry), so the game frees only
        // what it made.
        struct OwnGeometry
        {
            RE::BSGraphics::TriShape         tri{};
            RE::BSGraphics::IndexBuffer      ib{};
            std::vector<std::uint16_t>       indices;
            ID3D11Buffer*                    buffer = nullptr;
            void*                            original = nullptr;
            RE::NiPointer<RE::BSTriShape>    shape;
        };
        std::vector<std::unique_ptr<OwnGeometry>>& g_own = Forever<std::vector<std::unique_ptr<OwnGeometry>>>();
        void PutBackGeometry()
        {
            if (!g_own.empty() && GetSettings().throwLog) REX::INFO("throw: sPinParts: the original's geometry put back on {} shapes", g_own.size());
            for (auto& own : g_own) {
                if (own->shape) own->shape->rendererData = own->original;
                if (own->buffer) own->buffer->Release();
            }
            g_own.clear();
        }
        RE::BSTriShape* ShapeOf(RE::BSTriShape* a_like, const Mesh& a_mesh, const std::vector<char>& a_tris, char a_want)
        {
            auto* const rd = RE::BSGraphics::GetRendererData();
            auto* const device = rd ? reinterpret_cast<ID3D11Device*>(rd->device) : nullptr;
            auto* const likeData = static_cast<RE::BSGraphics::TriShape*>(a_like->rendererData);
            if (!device || !likeData) return nullptr;
            auto own = std::make_unique<OwnGeometry>();
            shape::Box box;
            for (std::size_t t = 0; t < a_tris.size(); ++t) {
                if (a_tris[t] != a_want) continue;
                for (int k = 0; k < 3; ++k) {
                    const std::uint16_t v = a_mesh.indices[t * 3 + k];
                    own->indices.push_back(v);
                    box.Add(a_mesh.points[v]);
                }
            }
            if (own->indices.empty()) return nullptr;
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = static_cast<UINT>(own->indices.size() * sizeof(std::uint16_t));
            desc.Usage = D3D11_USAGE_IMMUTABLE;
            desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
            D3D11_SUBRESOURCE_DATA init{ own->indices.data(), 0, 0 };
            if (FAILED(device->CreateBuffer(&desc, &init, &own->buffer)) || !own->buffer) return nullptr;
            own->ib.buffer = reinterpret_cast<REX::W32::ID3D11Buffer*>(own->buffer);
            own->ib.data = own->indices.data();
            own->ib.dataSize = own->ib.maxDataSize = desc.ByteWidth;
            own->ib.refCount = 1;
            own->tri.vertexDesc = likeData->vertexDesc;
            own->tri.vertexBuffer = likeData->vertexBuffer;
            own->tri.indexBuffer = &own->ib;
            own->tri.uiRefCount = 1;
            auto* const copy = static_cast<RE::BSTriShape*>(a_like->Clone());
            if (!copy) { own->buffer->Release(); return nullptr; }
            own->original = copy->rendererData;
            own->shape.reset(copy);
            copy->rendererData = &own->tri;
            copy->numTriangles = static_cast<std::uint32_t>(own->indices.size() / 3);
            const auto c = box.Centre();
            copy->modelBound.center = { c.x, c.y, c.z };
            copy->modelBound.fRadius = m::Length(box.Half());
            if (GetSettings().throwLog) REX::INFO("throw: sPinParts: a shape of {} triangles, its own index buffer", copy->numTriangles);
            g_own.push_back(std::move(own));
            return copy;
        }
        // A hold's place (as sHold) from the palm, on the hand's bone. [Hands] bMirrorByShape: the off hand's, so the left's: the right's is
        // that across the bones (MirrorLogic.h).
        m::Vec3 PalmPlace(int a_side, const float* a_hold)
        {
            const auto& s = GetSettings();
            if (a_side == 1 && s.mirrorByShape) {
                const m::Vec3 left = PalmPlace(0, a_hold);
                return { left.x, left.y, -left.z };
            }
            return m::Add(m::Add(m::Vec3{ s.grabPalm, 0, 0 }, m::Scale(grab::PalmNormal(a_side), s.grabSeatUnits)), m::Vec3{ a_hold[0], a_hold[1], a_hold[2] });
        }
        // [Hands] bMirrorByShape: the plane a_model's copy is the same either side of (hands::MirrorPlaneOf), found once a session: 2 to 5 ms.
        mirror::Plane PlaneOfModel(const std::string& a_model, RE::NiAVObject* a_copy, int& a_meshes)
        {
            struct Found { mirror::Plane plane; int meshes = 0; };
            static std::map<std::string, Found> s_found;   // under g_updateMutex, as its callers are
            Found& found = s_found[a_model];
            if (found.meshes == 0) {
                found.plane = hands::MirrorPlaneOf(a_copy, a_copy, found.meshes);
                if (found.meshes == 0) REX::WARN("throw: 'meshes\\{}': none of its meshes can be read, so it's mirrored in its x ([Hands] bMirrorByShape)", a_model);
            }
            a_meshes = found.meshes;
            return found.plane;
        }
        // [Throw] bPinInFingers: the pulled pin hooked on the middle finger's knuckle as it's drawn now, or at sPinHold's
        // place when NGVR hasn't posed the fingers. Returns where its middle is, on the hand's bone.
        m::Vec3 KeepPinInFingers(int a_side)
        {
            auto* const shape = g_pinShape ? g_pinShape->IsTriShape() : nullptr;
            m::Vec3 at;
            // Its middle on the skin, half of it out: 0.4 of its radius off, air showed between them (pinh1); in the crook, it was hidden (ping1).
            if (!hands::KnuckleInHand(a_side, at)) at = PalmPlace(a_side, GetSettings().throwPinHold);
            if (!shape) return at;
            hands::Xform x = hands::ToXform(shape->local);
            const auto& c = shape->modelBound.center;
            x.t = m::Sub(at, m::Mul(x.r, m::Scale(m::Vec3{ c.x, c.y, c.z }, x.s)));
            hands::FromXform(x, shape->local);
            return at;
        }
        // At the pull: the pin's parts off the throwable in the hand onto the off hand. False if sPinParts has nothing for it.
        bool ShowOwnPin(int a_side)
        {
            const auto& s = GetSettings();
            auto* const bone = HandBone(a_side);
            const char* const path = g_heldForm ? static_cast<RE::TESModel*>(g_heldForm)->GetModel() : nullptr;
            const auto boxes = PinBoxesFor(path);
            if (!bone || !g_held || boxes.empty()) return false;
            if (s.throwLog) REX::INFO("throw: sPinParts: taking the pin off 'meshes\\{}', {} box{}", path, boxes.size(), boxes.size() == 1 ? "" : "es");
            // The first of its shapes with some of its parts in the box and some not: the MIRV's (DLC04\Weapons\RaiderGrenades\
            // MIRVGrenadeFrag.nif) first ten are its bomblets, the frag grenade's body with its ring the eleventh (the user, 2026-11-17:
            // "the mirv frag has a pin, but it falls back to the wedding ring").
            std::vector<RE::BSTriShape*> shapes;
            Shapes(g_held.get(), shapes);
            RE::BSTriShape* original = nullptr;
            Mesh mesh;
            std::vector<char> tris;
            std::ptrdiff_t taken = 0;
            int read = 0;
            for (auto* const candidate : shapes) {
                Mesh m;
                if (!ReadMesh(candidate, m)) continue;
                ++read;
                auto in = shape::PartsInBoxes(m.points, m.indices, boxes);
                const auto n = std::ranges::count(in, 1);
                if (n == 0 || n == static_cast<std::ptrdiff_t>(in.size())) continue;
                original = candidate;
                mesh = std::move(m);
                tris = std::move(in);
                taken = n;
                break;
            }
            if (!original) {
                REX::WARN("throw: [Throw] sPinParts: none of the {} shapes of 'meshes\\{}' ({} read) has parts in its box and parts out", shapes.size(), path, read);
                return false;
            }
            if (s.throwLog) REX::INFO("throw: sPinParts: '{}', {} of its {} shapes, read {} vertices, {} triangles", original->name.c_str(),
                std::ranges::find(shapes, original) - shapes.begin() + 1, shapes.size(), mesh.points.size(), mesh.indices.size() / 3);
            if (s.throwLog) REX::INFO("throw: sPinParts: {} triangles in the box; making the pin's shape", taken);
            auto* const pin = ShapeOf(original, mesh, tris, 1);
            if (s.throwLog) REX::INFO("throw: sPinParts: the pin's shape {}; making the rest", pin != nullptr);
            auto* const body = ShapeOf(original, mesh, tris, 0);
            if (s.throwLog) REX::INFO("throw: sPinParts: the rest {}", body != nullptr);
            if (!pin || !body) {
                REX::WARN("throw: [Throw] sPinParts: no shape made for the pin ({}) or the rest ({})", pin != nullptr, body != nullptr);
                PutBackGeometry();
                return false;
            }
            // The rest where the original was; the original hidden.
            auto* const parent = original->parent;
            // Where the original is, from the throwing hand and the locals below its bone, both hands as hands::WorldHand gives them,
            // in one space: the copy's own world place isn't kept (HeldAt), and from it the pin went 40 units off the off hand (tpp4).
            auto* const onBone = HandBone(g_onSide);
            hands::Xform chain, onHandAt, offHandAt;
            for (RE::NiAVObject* n = original; n && n != onBone; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            if (!onBone || !hands::WorldHand(g_onSide, onHandAt) || !hands::WorldHand(a_side, offHandAt)) {
                REX::WARN("throw: sPinParts: no place for the hands");
                PutBackGeometry();
                return false;
            }
            const hands::Xform originalWorld = hands::Compose(onHandAt, chain);
            if (parent) parent->AttachChild(body, true);
            original->SetAppCulled(true);
            // The pin on the off hand's bone, turned as it is on the throwable now. Its middle goes to the fingers: it kept its gap from the
            // hand, up to fPinReachCm and the pin's own way off the throwable's middle, and hung in the air beside it (the user's weapon
            // test of 13 December, the Pulse Grenade: "it floats near the left hand").
            hands::Xform onHand = hands::Compose(hands::Inverse(offHandAt), originalWorld);
            const m::Vec3 wasAt = hands::Apply(onHand, m::Vec3{ pin->modelBound.center.x, pin->modelBound.center.y, pin->modelBound.center.z });
            hands::FromXform(onHand, pin->local);
            pin->local.scale = 1.0f;
            bone->AttachChild(pin, true);
            g_pinShape.reset(pin);
            const m::Vec3 nowAt = s.throwPinInFingers ? KeepPinInFingers(a_side) : wasAt;
            if (s.throwLog)
                REX::INFO("throw: the pin's own parts ([Throw] sPinParts): {} of {} triangles of 'meshes\\{}' onto the {} hand, its middle at ({:.1f} {:.1f} {:.1f}) on its bone, {:.1f} cm from where it was{}", taken, tris.size(), path,
                    a_side == 0 ? "left" : "right", nowAt.x, nowAt.y, nowAt.z, m::Length(m::Sub(nowAt, wasAt)) * kCmPerUnit, s.throwPinInFingers ? " ([Throw] bPinInFingers)" : "");
            return true;
        }

        // A model loaded into a hand (sPinModel, sLighterModel), held from its palm at a_hold (as sHold) and a_scale; null if it won't load.
        // a_point, if given, is a place on the model, turned into the same place on the hand's bone. a_part: only a part of it will show, its
        // middle on the model's origin (PartsOnly).
        RE::NiAVObject* ModelInHand(int a_side, const std::string& a_model, const float* a_hold, float a_scale, const char* a_key, m::Vec3* a_point = nullptr, bool a_part = false)
        {
            const auto& s = GetSettings();
            auto* const bone = HandBone(a_side);
            if (!bone || a_model.empty()) return nullptr;
            RE::NiPointer<RE::NiNode> loaded;
            RE::BSModelDB::DBTraits::ArgsType args{};
            args.prepareAfterLoad = 1;
            args.performProcess = 1;
            args.loadTextures = 1;
            const auto error = RE::BSModelDB::Demand(a_model.c_str(), std::addressof(loaded), args);
            auto* const copy = loaded ? static_cast<RE::NiAVObject*>(loaded->Clone()) : nullptr;
            if (!copy) {
                REX::WARN("throw: [Throw] {} 'meshes\\{}' didn't load (error {})", a_key, a_model, static_cast<int>(error));
                return nullptr;
            }
            const auto strip = [](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                if (a_object->collisionObject) a_object->collisionObject.reset();
                if (auto* const node = a_object->IsNode())
                    for (auto& child : node->children) a_self(a_self, child.get());
            };
            strip(strip, copy);
            // A worn model (Clothes\Ring\WornRing.nif) is skinned to the body's bones and draws nothing loose (tpn1 to tpn4).
            bool skinned = false;
            const auto findSkin = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object || skinned) return;
                if (auto* const geometry = a_object->IsGeometry(); geometry && geometry->skinInstance) skinned = true;
                if (auto* const node = a_object->IsNode())
                    for (auto& child : node->children) a_self(a_self, child.get());
            };
            findSkin(findSkin, copy);
            if (skinned) REX::WARN("throw: [Throw] {} 'meshes\\{}' is skinned to a body, as worn models are, and won't show in the hand", a_key, a_model);
            copy->local = {};
            copy->local.rotate.MakeIdentity();
            hands::Xform x;
            x.r = hands::FromEulerDegrees(a_hold[3], a_hold[4], a_hold[5]);
            x.t = PalmPlace(a_side, a_hold);
            // [Hands] bMirrorByShape: the hold is the off hand's, the left's, and left-handed that's the right hand.
            if (a_side == 1 && s.mirrorByShape) {
                int meshes = 0;
                mirror::Plane plane = PlaneOfModel(a_model, copy, meshes);
                if (a_part) plane.d = 0;
                x.t = PalmPlace(0, a_hold);
                x.s = a_scale;
                x = mirror::OtherHand(x, plane);
                x.s = 1;
                if (s.throwLog)
                    REX::INFO("throw: {} mirrored from the left hand in its own plane, ({:.3f} {:.3f} {:.3f}) at {:.2f}, {} meshes ([Hands] bMirrorByShape)", a_key, plane.n.x, plane.n.y,
                        plane.n.z, plane.d, meshes);
            }
            hands::FromXform(x, copy->local);
            copy->local.scale = a_scale;
            if (a_point) *a_point = hands::Apply(x, m::Scale(*a_point, a_scale));
            bone->AttachChild(copy, true);
            if (s.throwLog) REX::INFO("throw: {} 'meshes\\{}' in the {} hand", a_key, a_model, a_side == 0 ? "left" : "right");
            return copy;
        }

        // [Throw] sPinModel as model|box: only the model's parts in the box are drawn, their middle on the model's origin, so sPinHold
        // places them. The first of its shapes with parts in the box gives them, a copy drawing only those (ShapeOf), and every shape of
        // the model is hidden. The user, 2026-12-08: a throwable with no pin of its own shows the frag grenade's, not the wedding ring.
        bool PartsOnly(RE::NiAVObject* a_copy, const PinBox& a_box)
        {
            const auto& s = GetSettings();
            auto* const root = a_copy ? a_copy->IsNode() : nullptr;
            if (!root) return false;
            std::vector<RE::BSTriShape*> shapes;
            Shapes(a_copy, shapes);
            int read = 0;
            for (auto* const candidate : shapes) {
                Mesh mesh;
                if (!ReadMesh(candidate, mesh)) continue;
                ++read;
                const auto in = shape::PartsInBox(mesh.points, mesh.indices, a_box.lo, a_box.hi);
                const auto n = std::ranges::count(in, 1);
                if (n == 0) continue;
                auto* const pin = ShapeOf(candidate, mesh, in, 1);
                if (!pin) {
                    REX::WARN("throw: [Throw] sPinModel: no shape made for the parts of 'meshes\\{}' in its box", a_box.model);
                    return false;
                }
                // Its place under the root, moved so the parts' middle (the copy's bound, ShapeOf) is on the root's origin.
                hands::Xform onRoot = ChainTo(candidate, a_copy);
                const m::Vec3 middle{ pin->modelBound.center.x, pin->modelBound.center.y, pin->modelBound.center.z };
                onRoot.t = m::Sub(onRoot.t, hands::Apply(onRoot, middle));
                hands::FromXform(onRoot, pin->local);
                for (auto* const shape : shapes) shape->SetAppCulled(true);
                root->AttachChild(pin, true);
                if (s.throwLog)
                    REX::INFO("throw: sPinModel: {} of {} triangles of 'meshes\\{}' ('{}', {} of its {} shapes), their middle ({:.1f} {:.1f} {:.1f}) on the hold", n, in.size(),
                        a_box.model, candidate->name.c_str(), std::ranges::find(shapes, candidate) - shapes.begin() + 1, shapes.size(), middle.x, middle.y, middle.z);
                return true;
            }
            REX::WARN("throw: [Throw] sPinModel: none of the {} shapes of 'meshes\\{}' ({} read) has parts in its box", shapes.size(), a_box.model, read);
            return false;
        }

        void ShowPin(int a_side)
        {
            const auto& s = GetSettings();
            UnshowPin();
            if (ShowOwnPin(a_side)) return;
            PinBox box;
            const bool parts = PinBoxOf(s.throwPinModel, box);
            auto* const copy = ModelInHand(a_side, parts ? box.model : s.throwPinModel, s.throwPinHold, s.throwPinScale, "sPinModel", nullptr, parts);
            if (!copy) return;
            g_pin.reset(copy);
            if (parts && !PartsOnly(copy, box)) UnshowPin();
        }

        // [Throw] sLighterModel: with a throwable that's lit (sLitModels) in the hand, a lighter in the other, from the summon to the throw
        // (the user, 2026-11-17, item 16: "it would be nice if the left hand had a lighter in it"). It takes the pin's place, as nothing
        // is pinned then.
        void ShowLighter(int a_side)
        {
            const auto& s = GetSettings();
            UnshowPin();
            m::Vec3 flame{ s.throwLighterFlameAt[0], s.throwLighterFlameAt[1], s.throwLighterFlameAt[2] };
            if (auto* const copy = ModelInHand(a_side, s.throwLighterModel, s.throwLighterHold, s.throwLighterScale, "sLighterModel", &flame)) {
                g_pin.reset(copy);
                g_lighterIn = true;
                g_flameLocal = flame;
                // [Throw] bLighterFlameUp: the flame stands up in the world, as a flame does, whichever way the lighter's held. LighterOn.nif's
                // flame is a billboard of mode 1 (NiBillboardNode 'flame'), which the game turns about one of the node's own level axes to
                // face the eye (0x1416dbc80, from its UpdateWorldData), so the flame leaned with the lighter and was edge on from some sides
                // (the user's F10s of 19 Nov 12:32, item 12). Mode 5 there drops the node's turn for the world's axes and turns it about the
                // world's up to face the eye, the way the flame's card faces (lfu7: as full as the model's own). Its place is still the
                // lighter's top. Its glow (mode 4) is left alone. Tried first: the node or its parent turned upright each frame (lfu1, lfu3),
                // mode 0 (lfu2), and mode 5 with the card turned a quarter (lfu5): edge on or gone.
                int changed = 0;
                const auto find = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                    if (!a_object) return;
                    if (const auto* rtti = a_object->GetRTTI(); s.throwLighterFlameUp && rtti && std::string_view(rtti->GetName()) == "NiBillboardNode") {
                        auto& mode = static_cast<RE::NiBillboardNode*>(a_object)->flags.flags;
                        if ((mode & 7) == static_cast<std::uint16_t>(RE::NiBillboardNode::FaceMode::kRotateAboutUp)) {
                            mode = static_cast<std::uint16_t>((mode & ~7) | static_cast<std::uint16_t>(RE::NiBillboardNode::FaceMode::kBSRotateAboutUp));
                            // Where its flame lights things, standing up: sLighterFlameAt's height over the billboard, from its place.
                            if (!g_flameUp) {
                                g_flameUp = true;
                                const auto& at = a_object->local.translate;
                                const m::Vec3 off{ (at.x - s.throwLighterFlameAt[0]) * s.throwLighterScale, (at.y - s.throwLighterFlameAt[1]) * s.throwLighterScale,
                                    (at.z - s.throwLighterFlameAt[2]) * s.throwLighterScale };
                                g_flameBaseLocal = m::Add(flame, m::Mul(hands::ToXform(copy->local).r, off));
                                g_flameRise = (s.throwLighterFlameAt[2] - at.z) * s.throwLighterScale;
                            }
                            ++changed;
                        }
                    }
                    if (auto* const node = a_object->IsNode())
                        for (auto& child : node->children) a_self(a_self, child.get());
                };
                find(find, copy);
                if (s.throwLog && s.throwLighterFlameUp) REX::INFO("throw: the lighter's flame stands up, {} billboard{} to turn about the world's up ([Throw] bLighterFlameUp)", changed, changed == 1 ? "" : "s");
            }
        }
        // [Throw] sPinSound, as plugin|id.
        void PlayPinSound()
        {
            const auto& s = GetSettings();
            const auto bar = s.throwPinSound.find('|');
            if (bar == std::string::npos) return;
            const std::string plugin = s.throwPinSound.substr(0, bar);
            const auto id = static_cast<std::uint32_t>(std::strtoul(s.throwPinSound.c_str() + bar + 1, nullptr, 16));
            auto* const handler = RE::TESDataHandler::GetSingleton();
            auto* const sound = handler ? handler->LookupForm<RE::BGSSoundDescriptorForm>(id & 0xFFFFFF, plugin) : nullptr;
            auto* const audio = RE::BSAudioManager::GetSingleton();
            if (!sound || !audio) {
                static bool s_said = false;
                if (!s_said) REX::WARN("throw: no sound [Throw] sPinSound={} in the game", s.throwPinSound);
                s_said = true;
                return;
            }
            RE::BSSoundHandle handle;
            const bool played = audio->GetSoundHandle(handle, sound, 0.0f, 0x10, nullptr) && handle.Play();
            if (s.throwLog) REX::INFO("throw: the pin's sound {}: {}", s.throwPinSound, played ? "playing" : "failed");
        }

        // ---- [Throw] sLitModels: the rag lit at the pull ----
        // The molotov has no pin: its rag is lit. The game's flames aren't on the model in the hand (MolotovCocktail.nif) but on its
        // projectile's (MolotovCocktailProjectile.nif: a glow at the wick, the wick's own and four flames, each drawn by an effect shader).
        // At the pull a copy of the projectile's model, its own lit shapes (the bottle, its labels and its wick) hidden, joins the copy in
        // the hand, moved by where the two models have the shape they share: the projectile's has the bottle 3.2 lower on its root. Its
        // addon nodes (a small fire's particles, and what else they name) aren't made, so there's no light from it.
        RE::NiPointer<RE::NiAVObject>& g_flames = Forever<RE::NiPointer<RE::NiAVObject>>();
        void Unlight()
        {
            if (!g_flames) return;
            if (auto* const parent = g_flames->parent) parent->DetachChild(g_flames.get());
            g_flames.reset();
        }
        // Each lit shape's vertex count and its bound's middle on a_root's frame (a_root's own local left out), and how many are drawn by
        // an effect shader; a_cullLit hides the lit ones.
        struct ShapeAt
        {
            std::uint32_t vertices = 0;
            m::Vec3       middle;
        };
        void ShapesOf(RE::NiAVObject* a_object, RE::NiAVObject* a_root, bool a_cullLit, std::vector<ShapeAt>& a_lit, int& a_effects, int a_depth = 0)
        {
            if (!a_object || a_depth > 12) return;
            if (auto* const node = a_object->IsNode()) {
                for (auto& child : node->children) ShapesOf(child.get(), a_root, a_cullLit, a_lit, a_effects, a_depth + 1);
                return;
            }
            auto* const shape = a_object->IsTriShape();
            if (!shape || shape->skinInstance || (!a_cullLit && shape->GetAppCulled())) return;
            if (netimmerse_cast<RE::BSEffectShaderProperty*>(shape->properties[1].get())) {
                ++a_effects;
                return;
            }
            const auto& c = shape->modelBound.center;
            a_lit.push_back({ shape->numVertices, hands::Apply(ChainTo(shape, a_root), m::Vec3{ c.x, c.y, c.z }) });
            if (a_cullLit) shape->SetAppCulled(true);
        }
        void Light(const Throwable& a_t)
        {
            Unlight();
            auto* const held = g_held ? g_held->IsNode() : nullptr;
            auto* const projectile = a_t.form ? RE::TESObjectWEAP::GetProjectile(a_t.form, nullptr, a_t.instance) : nullptr;
            const char* const path = projectile ? projectile->GetModel() : nullptr;
            if (!held || !path || !*path) {
                REX::WARN("throw: [Throw] sLitModels: nothing in the hand ({}) or no projectile model ('{}') to light it from", held != nullptr, path ? path : "");
                return;
            }
            RE::NiPointer<RE::NiNode> loaded;
            RE::BSModelDB::DBTraits::ArgsType args{};
            args.prepareAfterLoad = 1;
            args.performProcess = 1;
            args.loadTextures = 1;
            const auto error = RE::BSModelDB::Demand(path, std::addressof(loaded), args);
            auto* const copy = loaded ? static_cast<RE::NiAVObject*>(loaded->Clone()) : nullptr;
            if (!copy) {
                REX::WARN("throw: [Throw] sLitModels: the projectile's model 'meshes\\{}' didn't load (error {})", path, static_cast<int>(error));
                return;
            }
            RE::NiPointer<RE::NiAVObject> keep{ copy };
            const auto strip = [](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                if (a_object->collisionObject) a_object->collisionObject.reset();
                if (auto* const node = a_object->IsNode())
                    for (auto& child : node->children) a_self(a_self, child.get());
            };
            strip(strip, copy);
            std::vector<ShapeAt> inHand, onProjectile;
            int handEffects = 0, effects = 0;
            ShapesOf(held, held, false, inHand, handEffects);
            ShapesOf(copy, copy, true, onProjectile, effects);
            const ShapeAt* p = nullptr;
            const ShapeAt* h = nullptr;
            for (const auto& a : onProjectile)
                for (const auto& b : inHand)
                    if (a.vertices == b.vertices && (!p || a.vertices > p->vertices)) {
                        p = &a;
                        h = &b;
                    }
            if (!p || effects == 0) {
                REX::WARN("throw: [Throw] sLitModels: 'meshes\\{}' has {} flame shapes and {} shape the model in the hand has too; not lit", path, effects, p ? "a" : "no");
                return;
            }
            const m::Vec3 d = m::Sub(p->middle, h->middle);
            copy->local = {};
            copy->local.rotate.MakeIdentity();
            copy->local.translate = { -d.x, -d.y, -d.z };
            copy->local.scale = 1.0f;
            held->AttachChild(copy, true);
            g_flames = keep;
            REX::INFO("throw: lit ([Throw] sLitModels): {} flame shapes of 'meshes\\{}' on it, moved {:.2f},{:.2f},{:.2f} by the {}-vertex shape both have",
                effects, path, -d.x, -d.y, -d.z, p->vertices);
        }

        void Unshow()
        {
            Unlight();
            UnshowPin();
            PutBackGeometry();
            if (g_held) {
                if (auto* const parent = g_held->parent) parent->DetachChild(g_held.get());
                g_held.reset();
            }
            {
                std::scoped_lock lock(g_heldBoxMutex);
                g_heldBox = {};
            }
            if (g_hiddenWeapon) {
                g_hiddenWeapon->SetAppCulled(false);
                g_hiddenWeapon.reset();
            }
        }
        // The throwable's own model, copied onto the hand bone at [Throw] sHold, and the gun hidden.
        // Whether a model has a shape to draw.
        bool Draws(const RE::NiAVObject* a_object)
        {
            if (!a_object) return false;
            if (const_cast<RE::NiAVObject*>(a_object)->IsGeometry()) return true;
            if (auto* const node = const_cast<RE::NiAVObject*>(a_object)->IsNode())
                for (const auto& child : node->children)
                    if (Draws(child.get())) return true;
            return false;
        }
        bool Show(const Throwable& a_t, int a_side)
        {
            const auto& s = GetSettings();
            Unshow();
            auto* const bone = HandBone(a_side);
            const char* path = a_t.form ? static_cast<RE::TESModel*>(a_t.form)->GetModel() : nullptr;
            if (!bone || !path || !*path) {
                REX::WARN("throw: no hand bone ({}) or model ('{}') to show the throwable in the hand", bone != nullptr, path ? path : "");
                return false;
            }
            RE::NiPointer<RE::NiNode> loaded;
            RE::BSModelDB::DBTraits::ArgsType args{};
            args.prepareAfterLoad = 1;
            args.performProcess = 1;
            args.loadTextures = 1;
            const auto error = RE::BSModelDB::Demand(path, std::addressof(loaded), args);
            // [Throw] bModelFromProjectile: a model that draws nothing is held as its projectile's. Weaponsmith Extended 2's throwing knives
            // are a dummy (ThrownKnifeDummy.nif: a node, no shapes) their mods hang the blade and handle on; their projectile's model has
            // both (the user's weapon test of 12 December: "no model in hand").
            bool asProjectile = false;
            if (loaded && s.throwModelFromProjectile && !Draws(loaded.get())) {
                auto* const projectile = RE::TESObjectWEAP::GetProjectile(a_t.form, nullptr, a_t.instance);
                const char* const theirs = projectile ? static_cast<RE::TESModel*>(projectile)->GetModel() : nullptr;
                RE::NiPointer<RE::NiNode> other;
                if (theirs && *theirs) RE::BSModelDB::Demand(theirs, std::addressof(other), args);
                if (other && Draws(other.get())) {
                    REX::INFO("throw: '{}': its model 'meshes\\{}' draws nothing, so it's held as its projectile's, 'meshes\\{}' ([Throw] bModelFromProjectile)",
                        a_t.form->GetFullName(), path, theirs);
                    loaded = other;
                    path = theirs;
                    asProjectile = true;
                } else
                    REX::WARN("throw: '{}': its model 'meshes\\{}' draws nothing, nor does its projectile's ('{}')", a_t.form->GetFullName(), path, theirs ? theirs : "");
            }
            auto* const copy = loaded ? static_cast<RE::NiAVObject*>(loaded->Clone()) : nullptr;
            if (!copy) {
                REX::WARN("throw: the throwable's model 'meshes\\{}' didn't load (error {})", path, static_cast<int>(error));
                return false;
            }
            // Drawn only: no collision of its own in the hand.
            const auto strip = [](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                if (a_object->collisionObject) a_object->collisionObject.reset();
                if (auto* const node = a_object->IsNode())
                    for (auto& child : node->children) a_self(a_self, child.get());
            };
            strip(strip, copy);
            copy->name = kHeldName;
            copy->local = {};
            copy->local.rotate.MakeIdentity();
            // In the palm: Grab's palm point ([Grab] fPalmUnits along the hand bone), moved the way the palm faces by Grab's seat and a
            // little more for the throwable's own half, then sHold, or the model's own from sHoldModels.
            float own[6]{};
            bool ownHold = false;
            // [Throw] bSavedHolds: the throwable's own hold in its section of NGVR-Weapons.ini (magpose writes sThrowHold), before sHoldModels.
            if (s.throwSavedHolds && a_t.form) {
                std::string text;
                const std::string key = hands::FormKey(a_t.form);
                if (!key.empty() && hands::SavedWeaponValue(key, "sThrowHold", text) &&
                    std::sscanf(text.c_str(), "%f,%f,%f,%f,%f,%f", &own[0], &own[1], &own[2], &own[3], &own[4], &own[5]) == 6) {
                    ownHold = true;
                    REX::INFO("throw: {} held by its saved sThrowHold: {} ([Throw] bSavedHolds)", key, text);
                }
            }
            // [Throw] bSavedFingers: the holding hand's fingers from the throwable's own sThrowFingers, beside its sThrowHold.
            std::array<float, 15> savedFingers{};
            bool hasFingers = false;
            std::array<float, 3> savedThumb{};
            bool hasThumb = false;
            if (s.throwSavedFingers && a_t.form) {
                std::string text;
                const std::string key = hands::FormKey(a_t.form);
                if (!key.empty() && hands::SavedWeaponValue(key, "sThrowFingers", text)) {
                    hasFingers = hands::FingersFromText(text, savedFingers);
                    if (hasFingers) REX::INFO("throw: {} posed by its saved sThrowFingers: {} ([Throw] bSavedFingers)", key, text);
                    else REX::WARN("throw: {}'s sThrowFingers '{}' isn't 15 numbers; the fingers close on it", key, text);
                }
                // And its sThrowThumb: FRIK's open to closed path can't take the thumb's root where the game's throw has it (44 degrees
                // off it), and on that path the thumb lies inside a molotov's bottle at any curl, so magpose saves the turn past it.
                if (hasFingers && hands::SavedWeaponValue(key, "sThrowThumb", text)) {
                    hasThumb = std::sscanf(text.c_str(), "%f,%f,%f", &savedThumb[0], &savedThumb[1], &savedThumb[2]) == 3;
                    if (hasThumb) REX::INFO("throw: {}'s thumb turned by its saved sThrowThumb: {} ([Throw] bSavedFingers)", key, text);
                    else REX::WARN("throw: {}'s sThrowThumb '{}' isn't 3 numbers; the thumb keeps to its curl", key, text);
                }
            }
            if (!ownHold) {
                ownHold = HoldFor(path, own);
                if (ownHold && s.throwLog) REX::INFO("throw: 'meshes\\{}' held by its own [Throw] sHoldModels: {},{},{},{},{},{}", path, own[0], own[1], own[2], own[3], own[4], own[5]);
            }
            // A throwing knife by its handle ([Throw] fKnifeHoldFromBack), turned by sKnifeHold. An arrow flies along its model's y, so its
            // point's at the front of it and its handle at the back; held by its middle, the hand was round the blade's root (tbk3, tbk4), and by
            // the repo's sHold, unturned, the blade ran back through the wrist (tbq1, tbq2). The darts, 14 units long, aren't knives.
            float knifeAlong = 0, knifeHold[6]{};
            bool knife = false, knifeTurned = false;
            if (!ownHold && s.throwKnifeHoldFromBack > 0 && FliesAsArrow(a_t) && (asProjectile || !(FuseOf(a_t) > 0))) {
                shape::Box box;
                int unread = 0;
                ModelBox(copy, copy, box, unread);
                knife = unread == 0 && !box.Empty() && KnifeHoldAlong(box.lo, box.hi, s.throwKnifeHoldFromBack, knifeAlong);
                knifeTurned = knife && std::sscanf(s.throwKnifeHold.c_str(), "%f,%f,%f,%f,%f,%f", &knifeHold[0], &knifeHold[1], &knifeHold[2], &knifeHold[3],
                    &knifeHold[4], &knifeHold[5]) == 6;
                if (knife && s.throwLog)
                    REX::INFO("throw: a knife, {:.1f} units long: held {:.1f} along it from its model's origin, {:.2f} of it from its back ([Throw] fKnifeHoldFromBack), by {}",
                        box.hi.y - box.lo.y, knifeAlong, s.throwKnifeHoldFromBack, knifeTurned ? "sKnifeHold" : "sHold");
            }
            const float* h = ownHold ? own : knifeTurned ? knifeHold : s.throwHold;
            hands::Xform x;
            x.r = hands::FromEulerDegrees(h[3], h[4], h[5]);
            // [Hands] bMirrorByShape: every hold is the right hand's, and the left has it as it looks in a mirror (MirrorLogic.h). By the same
            // numbers it was upside down there: the hands' bones run against each other across the palm.
            const bool mirrored = a_side == 0 && s.mirrorByShape;
            x.t = m::Add(m::Add(m::Vec3{ s.grabPalm, 0, 0 }, m::Scale(grab::PalmNormal(mirrored ? 1 : a_side), s.grabSeatUnits + kHalfUnits)), m::Vec3{ h[0], h[1], h[2] });
            if (knife) x.t = hands::Apply(x, m::Vec3{ 0, -knifeAlong, 0 });
            if (mirrored) {
                int meshes = 0;
                const mirror::Plane plane = PlaneOfModel(path, copy, meshes);
                x = mirror::OtherHand(x, plane);
                REX::INFO("throw: 'meshes\\{}' in the left hand is mirrored in its own plane, ({:.3f} {:.3f} {:.3f}) at {:.2f}, {:.2f} units from the same either side of it, {} meshes "
                          "([Hands] bMirrorByShape)", path, plane.n.x, plane.n.y, plane.n.z, plane.d, plane.off, meshes);
            }
            hands::FromXform(x, copy->local);
            bone->AttachChild(copy, true);
            g_held.reset(copy);
            // Its bounds, from the model as loaded (its own frame): the fingers close on the sphere round its middle.
            const auto& bound = loaded->worldBound;
            const bool boundOk = bound.fRadius > 0.5f && bound.fRadius < 30;
            const float radius = boundOk ? bound.fRadius : kHalfUnits;
            // The bound is the loaded model's, its root's own transform in it; the copy's root is set to the hold above, the model's
            // own turn dropped (the molotov's root turns it 90 degrees: its middle came 14 units off the drawn bottle, tsm3).
            const m::Vec3 inModel = hands::Apply(hands::Inverse(hands::ToXform(loaded->world)), m::Vec3{ bound.center.x, bound.center.y, bound.center.z });
            const m::Vec3 middle = boundOk ? hands::Apply(x, inModel) : x.t;
            // [Throw] bFingersFitModel: its own shapes' box, for the fingers, turned as it's held; the sphere's cube was 8 units across the frag
            // grenade's 4.2 to 5.5 and the fingers stopped nearly open (frg2: 0.21 0.17 0.17 0.08).
            shape::Box modelBox;
            int unread = 0;
            if (s.throwFingersFitModel) ModelBox(copy, copy, modelBox, unread);
            const bool fitted = s.throwFingersFitModel && !modelBox.Empty() && unread == 0;
            {
                std::scoped_lock lock(g_heldBoxMutex);
                g_heldBox = { a_side, middle, radius, fitted, x, modelBox.lo, modelBox.hi, hasFingers, savedFingers, hasThumb, savedThumb };
            }
            if (s.throwFingersFitModel && s.throwLog) {
                if (fitted)
                    REX::INFO("throw: the fingers close on its own shapes' box, ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) in its frame, {} points ([Throw] bFingersFitModel)",
                        modelBox.lo.x, modelBox.lo.y, modelBox.lo.z, modelBox.hi.x, modelBox.hi.y, modelBox.hi.z, modelBox.points);
                else
                    REX::INFO("throw: {} of its shapes' points couldn't be read, so the fingers close on its sphere ([Throw] bFingersFitModel)", unread);
            }
            g_heldLocal = middle;
            // The pin's place, from the model's own frame as the hold puts it on the bone: the molotov's rag, at its neck, is 16 cm from
            // its middle, past fPinReachCm (the user's play test of 2026-11-16).
            m::Vec3 pinAt;
            const bool ownPin = PinAtFor(path, pinAt);
            g_pinLocal = ownPin ? hands::Apply(x, pinAt) : middle;
            if (ownPin && s.throwLog)
                REX::INFO("throw: its pin taken at ({:.1f} {:.1f} {:.1f}) on the hand bone, {:.1f} units from its middle ([Throw] sPinAt)", g_pinLocal.x, g_pinLocal.y, g_pinLocal.z,
                    m::Length(m::Sub(g_pinLocal, middle)));
            if (s.throwHideWeapon) {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const root = player ? player->firstPerson3D.get() : nullptr;
                auto* const weapon = root ? root->GetObjectByName(RE::BSFixedString{ "Weapon" }) : nullptr;
                if (weapon && !weapon->GetAppCulled()) {
                    weapon->SetAppCulled(true);
                    g_hiddenWeapon.reset(weapon);
                }
            }
            if (s.throwLog)
                REX::INFO("throw: '{}' in the {} hand: 'meshes\\{}', radius {:.1f}, its middle at ({:.1f} {:.1f} {:.1f}) on the hand bone, its root at ({:.2f} {:.2f} {:.2f})",
                    a_t.form->GetFullName(), a_side == 0 ? "left" : "right", path, radius, middle.x, middle.y, middle.z, x.t.x, x.t.y, x.t.z);
            return true;
        }
        // Where the throwable is: the hand bone's place with the hold. False with no hand bone.
        // The first person's tree is drawn in a space of its own, near its origin (the flipbook's 'skeleton.nif' at (0 0 27)), so the
        // copy's own world place isn't the game world's (thr5: 1723 m off): the hand's world place with the copy's place on it is.
        bool HeldAt(int a_side, m::Vec3& a_out, bool a_pin = false)
        {
            hands::Xform hand;
            if (!hands::WorldHand(a_side, hand)) return false;
            a_out = g_held ? hands::Apply(hand, a_pin ? g_pinLocal : g_heldLocal) : hand.t;
            return true;
        }

        // ---- the throw ----
        // The last throw's flight, at 0.1 to 5 s out: where it is, its velocity and its fuse, till it's gone (gone off, or stopped).
        constexpr int kFlightSamples = 10;
        struct Flight
        {
            RE::ObjectRefHandle handle;
            m::Vec3             from;
            std::chrono::steady_clock::time_point at{};
            int                 next = kFlightSamples;
            float               asked = 0;   // units a second
            // [Throw] bCook: the cooking to take off its fuse. The game starts the fuse after the launch, so it's taken off on the first
            // frame the fuse is set (thr2: no fuse at the launch, 2.41 s left 0.11 s out of its 2.5).
            bool                cookPending = false;
            float               cooked = 0, budget = 0;
            // [Throw] bSetVelocity: a grenade flies as its physics body, which the game starts at 0.6 to 0.75 of its projectile's own
            // velocity (thr2, thr4: 8.4 and 11 m/s across for 14.1 and 18.8 asked), so the body's set on the first frame it has one.
            bool                speedPending = false;
            m::Vec3             velocity;   // units a second
            // [Throw] bKeepSpeed: the body's air drag taken back each frame till it first hits something (thr8: set to 15 m/s it was
            // down to 12.4 at 0.1 s and 5.4 at 0.5 s, and landed 6.5 m out), so it flies as thrown.
            bool                keepSpeed = false;
            // [Throw] bArrowsFlyAsThrown: an arrow (a knife, a dart, a stick grenade) has no body. The game sets its velocity again after
            // the launch, at 0.7 of what's asked, and drops it at its projectile's share of gravity, half (tbk1: 963 units a second asked,
            // 667 flown, falling at 345 a second squared), so its velocity's written each frame till it hits: the throw's, and the world's fall.
            bool                arrow = false;
            m::Vec3             lastSet;    // the velocity set last frame
            std::chrono::steady_clock::time_point lastAt{};
            m::Vec3             lastAt3D;   // where it was last frame, world units
            float               flown = 0;  // its flight's seconds, by how far it went (VATS holds it still: vke5)
            // [Throw] bThrownAsObjects: a knife, a dart or a stick grenade, made as a grenade, so it has a body: how its model's root was
            // held, the spin it leaves with and how it was going last frame.
            bool                object = false;
            hands::Xform        root;
            m::Vec3             spin;       // radians a second
            m::Vec3             going;      // units a second
            m::Vec3             goingAt;    // and its middle, world units
            m::Vec3             clearAt;    // its middle when it was last clear of the world
            std::chrono::steady_clock::time_point goingWhen{};
        };
        constexpr float kGravity = 9.81f * m::kUnitsPerMetre;   // Havok's, units a second squared (thr4's flight fits 9.3 to 10)
        Flight g_flight;

        // [Throw] bThrownAsObjects. A knife's, a dart's or a stick grenade's projectile is an arrow: no body, so it can't tumble, bounce or
        // lie down. Which class the game makes is read from its record's motion bits at the launch (0x140e421e0), so the throw is launched
        // with the grenade's there instead, put back right after, and the game makes it one with its model's own body. What such a grenade
        // strikes it doesn't cut: so when it hits somebody (HookedImpact, which may be on a physics thread) the game's own arrow is launched
        // there the same way it was going, on the next update, and takes its place, with the weapon's damage, its effects and its fuse.
        std::atomic<RE::Projectile*> g_object{ nullptr };   // the one in flight
        std::atomic<const RE::TESObjectREFR*> g_justThrown{ nullptr };   // JustThrown: the last throw's, only compared
        std::atomic<std::int64_t>             g_justUntil{ 0 };          // steady clock ticks
        struct Struck
        {
            bool                on = false;
            m::Vec3             at;     // world units
            RE::ObjectRefHandle who;
            bool                onWay = true;   // at is where its way met them; else it's their middle, off its way
        };
        std::mutex g_struckMutex;
        Struck     g_struck;
        std::optional<RE::ProjectileLaunchData>& g_launchData = Forever<std::optional<RE::ProjectileLaunchData>>();   // the throw's launch, to launch the arrow with
        bool LaunchArrow(RE::Projectile* a_object, const m::Vec3& a_from, const m::Vec3& a_velocity, const char* a_why);

        // The thrown ones still about. A projectile's record says how long one lasts; an arrow takes no notice, and Weaponsmith Extended 2's
        // throwing knives say half a second, which as a grenade ended them in the air (obj5, obj6). They last what the rest do instead.
        struct Lying
        {
            RE::ObjectRefHandle                   handle;
            std::chrono::steady_clock::time_point since{};
        };
        constexpr float    kLasts = 100;   // seconds: the game's grenades' own
        std::vector<Lying> g_lying;
        void KeepLying()
        {
            if (g_lying.empty()) return;
            const auto now = std::chrono::steady_clock::now();
            std::erase_if(g_lying, [&](const Lying& a_l) {
                const auto ref = a_l.handle.get();
                if (!ref || ref->IsDeleted() || ref->GetFormType() != RE::ENUM_FORM_ID::kPGRE) return true;
                if (std::chrono::duration<float>(now - a_l.since).count() > kLasts) return true;
                auto* const p = static_cast<RE::Projectile*>(ref.get());
                auto* const base = p->GetObjectReference() ? p->GetObjectReference()->As<RE::BGSProjectile>() : nullptr;
                const float lifetime = base ? base->data.lifetime : 0;
                if (lifetime > 0 && lifetime < kLasts && p->age > 0.5f * lifetime) p->age = 0.5f * lifetime;
                return false;
            });
        }
        // Its record names no collision layer, as an arrow needs none: the Jk knives flew through the raider and the walls (obj6). The other
        // throwables' is L_WEAPON.
        bool NoLayer(RE::Projectile* a_p)
        {
            auto* const base = a_p->GetObjectReference() ? a_p->GetObjectReference()->As<RE::BGSProjectile>() : nullptr;
            return base && !base->data.collisionLayer;
        }
        // It goes off on what it lands on: an explosion with no fuse, and one that does something (the venomous knife's is the game's 1-point
        // stagger, for whom it strikes: on the ground it only lies there).
        bool GoesOffOnTheGround(const RE::BGSProjectile* a_record)
        {
            using Flags = RE::BGSProjectile::BGSProjectileFlags;
            if (!a_record || !(a_record->data.flags & static_cast<std::uint32_t>(Flags::kExplosion)) || (a_record->data.flags & static_cast<std::uint32_t>(Flags::kExplosionAltTrigger)))
                return false;
            return a_record->data.explosionType && a_record->data.explosionType->data.damage > 1;
        }

        void EndObject()
        {
            g_object = nullptr;
            g_flight.object = false;
            g_launchData.reset();
            std::scoped_lock lock(g_struckMutex);
            g_struck = {};
        }

        // [Throw] bLog: the player's last grenade or mine, thrown by hand or by the game's own throw, followed till it's gone: each change of
        // its state, its fuse and whoever is nearest it, to hold one kind of throw against the other (a mine lies, arms, is set off and is
        // disarmed as the game has it).
        struct Watch
        {
            RE::ObjectRefHandle handle;
            const char*         by = "";
            std::chrono::steady_clock::time_point at{};
            m::Vec3             from;
            std::uint64_t       flags = 0;
            bool                fused = false, resting = false, first = true;
            float               lastFuse = 0, said = 0;
            int                 lines = 0;
        };
        Watch g_watch;
        std::string WatchState(RE::Projectile* a_p)
        {
            auto* const node = a_p->Get3D();
            const m::Vec3 at = node ? m::Vec3{ node->world.translate.x, node->world.translate.y, node->world.translate.z } :
                                      m::Vec3{ a_p->data.location.x, a_p->data.location.y, a_p->data.location.z };
            std::string up = "no model";
            if (node) {
                const auto r = hands::ToXform(node->world).r;
                up = std::format("its axes' rise ({:.2f} {:.2f} {:.2f})", m::Column(r, 0).z, m::Column(r, 1).z, m::Column(r, 2).z);
            }
            float nearest = 1e9f;
            std::string who = "nobody";
            if (auto* const lists = RE::ProcessLists::GetSingleton()) {
                for (const auto& h : lists->highActorHandles) {
                    const auto a = h.get();
                    if (!a || a->IsDead(false)) continue;
                    const float d = m::Length(m::Sub({ a->data.location.x, a->data.location.y, a->data.location.z }, at));
                    if (d < nearest) { nearest = d; who = std::format("{:08X} '{}' {:.0f} units", a->GetFormID(), a->GetDisplayFullName(), d); }
                }
            }
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const float own = player ? m::Length(m::Sub({ player->data.location.x, player->data.location.y, player->data.location.z }, at)) : 0;
            return std::format("at ({:.0f} {:.0f} {:.1f}), {}, flags {:#x}, fuse {:.2f}, blink {:.2f}, age {:.2f}, mine {}; the player {:.0f} units off, nearest {}", at.x, at.y, at.z, up,
                a_p->flags, a_p->explosionTimer > 1e6f ? -1.0f : a_p->explosionTimer, a_p->blinkTimer, a_p->age, a_p->IsMine(), own, who);
        }
        void StartWatch(const RE::ObjectRefHandle& a_handle, const char* a_by)
        {
            g_watch = {};
            g_watch.handle = a_handle;
            g_watch.by = a_by;
            g_watch.at = std::chrono::steady_clock::now();
        }
        void WatchOn()
        {
            if (!*g_watch.by) return;
            const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_watch.at).count();
            const auto ref = g_watch.handle.get();
            if (!ref || ref->GetFormType() != RE::ENUM_FORM_ID::kPGRE || ref->IsDeleted()) {
                REX::INFO("throw: watch ({}) {:.2f} s out: gone; its fuse last {:.2f}", g_watch.by, seconds, g_watch.fused ? g_watch.lastFuse : -1.0f);
                g_watch = {};
                return;
            }
            auto* const p = static_cast<RE::Projectile*>(ref.get());
            m::Vec3 body;
            const bool resting = grab::BodyVelocity(p, body) && m::Length(body) < 1 && seconds > 0.3f;
            const bool fused = std::isfinite(p->explosionTimer) && p->explosionTimer < 1e6f;
            const char* const why = g_watch.first ? "made" : p->flags != g_watch.flags ? "its flags changed" : fused != g_watch.fused ? "its fuse changed" :
                resting && !g_watch.resting ? "at rest" : seconds - g_watch.said >= 5 ? "still there" : nullptr;
            if (why && g_watch.lines < 60) {
                ++g_watch.lines;
                REX::INFO("throw: watch ({}) {:.2f} s out, {}: {}", g_watch.by, seconds, why, WatchState(p));
                g_watch.said = seconds;
            }
            g_watch.first = false;
            g_watch.flags = p->flags;
            g_watch.fused = fused;
            g_watch.resting = g_watch.resting || resting;
            g_watch.lastFuse = p->explosionTimer;
        }

        void Follow()
        {
            KeepLying();
            static const float kAt[kFlightSamples]{ 0.1f, 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f };
            if (g_flight.next >= kFlightSamples && !g_flight.cookPending && !g_flight.speedPending && !g_flight.keepSpeed && !g_flight.arrow && !g_flight.object) return;
            const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_flight.at).count();
            const auto ref = g_flight.handle.get();
            auto* const object = ref.get();
            // An arrow (a knife, a dart, a stick grenade) is followed too: it has no body, and flies by the velocity set at its launch.
            const auto type = object ? object->GetFormType() : RE::ENUM_FORM_ID::kNONE;
            if (type != RE::ENUM_FORM_ID::kPGRE && type != RE::ENUM_FORM_ID::kPMIS && type != RE::ENUM_FORM_ID::kPARW) {
                REX::INFO("throw: flight {:.2f} s out: the projectile's gone{}{}", seconds, g_flight.cookPending ? ", its cooking never taken off" : "",
                    g_flight.speedPending ? ", its speed never set (no body)" : "");
                g_flight.next = kFlightSamples;
                g_flight.cookPending = g_flight.speedPending = g_flight.keepSpeed = g_flight.arrow = false;
                if (g_flight.object) EndObject();
                return;
            }
            auto* const p = static_cast<RE::Projectile*>(object);
            m::Vec3 at{ p->data.location.x, p->data.location.y, p->data.location.z };
            if (auto* const node = p->Get3D()) at = { node->world.translate.x, node->world.translate.y, node->world.translate.z };
            m::Vec3 body;
            const bool hasBody = grab::BodyVelocity(p, body);
            const auto now = std::chrono::steady_clock::now();
            if (g_flight.object) {
                Struck struck;
                {
                    std::scoped_lock lock(g_struckMutex);
                    std::swap(struck, g_struck);
                }
                // As it was going before the hit: the body's own has been turned back by it.
                m::Vec3     going = m::Length(g_flight.going) > 1 ? g_flight.going : g_flight.velocity;
                const float speed = m::Length(going);
                auto* const node = p->Get3D();
                m::Vec3 middle = node ? m::Vec3{ node->worldBound.center.x, node->worldBound.center.y, node->worldBound.center.z } : at;
                // The game tells its own grenades of what they land on, but not of somebody (obja: off the raider's chest at 10.8 m/s, no
                // impact): whom it met is found by how its way changed, as [Grab] bThrownHurts finds whom a grabbed thing's thrown at.
                if (!struck.on && hasBody && !g_flight.speedPending && m::Length(g_flight.going) > 1) {
                    const float dt = std::chrono::duration<float>(now - g_flight.goingWhen).count();
                    if (const auto who = dt < 0.25f ? grab::WhomItMet(p, g_flight.going, body, g_flight.goingAt, middle, dt, struck.at, struck.onWay) : nullptr) {
                        struck.on = true;
                        struck.who = who->GetHandle();
                    }
                }
                if (static int s_said = 0; !g_flight.speedPending && g_flight.flown == 0 && m::Length(g_flight.going) > 1 && GetSettings().throwLog && s_said < 20) {
                    ++s_said;
                    const float dt = std::chrono::duration<float>(now - g_flight.goingWhen).count();
                    const m::Vec3 off = m::Sub(middle, m::Add(g_flight.goingAt, m::Scale(g_flight.going, dt)));
                    REX::INFO("throw: its middle is ({:.1f} {:.1f} {:.1f}) units off where it was held and {:.3f} s of its way", off.x, off.y, off.z, dt);
                }
                // Thin and fast, it can go into a floor or a wall point first and sink through (objl: 63 units under the floor, till the game
                // brought it back 30 over it): then it's put back on the side it came from, all of it clear, and off it.
                constexpr float kThrough = 1.5f;   // units: less is only lying on it
                m::Vec3 point, normal;
                const float through = !struck.on && hasBody && node && !g_flight.speedPending && seconds < 10 ? grab::WentThrough(g_flight.clearAt, middle, point, normal) : 0;
                if (through <= 0) g_flight.clearAt = middle;
                if (through > kThrough) {
                    constexpr float kClear = 2.5f, kBack = 0.3f, kAlong = 0.7f;   // units off it; the shares of its speed back and along it
                    const auto off = OffSurface({ g_flight.going.x, g_flight.going.y, g_flight.going.z }, { normal.x, normal.y, normal.z }, kBack, kAlong);
                    // And laid along it, its length its model's y: on its tip it went in again (objs).
                    const m::Vec3 to = m::Add(point, m::Scale(normal, kClear));
                    hands::Xform root = hands::ToXform(node->world);
                    const m::Vec3 length = m::Column(root.r, 1);
                    const m::Vec3 flat = m::Sub(length, m::Scale(normal, m::Dot(length, normal)));
                    const m::Vec3 inModel = hands::Apply(hands::Inverse(root), middle);
                    if (m::Length(flat) > 0.05f) root.r = m::Mul(m::TurnFromTo(length, flat), root.r);
                    root.t = m::Sub(to, m::Mul(root.r, inModel));
                    g_flight.spin = m::Scale(g_flight.spin, 0.5f);
                    grab::PlaceBody(p, root, { off.x, off.y, off.z }, g_flight.spin);
                    if (GetSettings().throwLog)
                        REX::INFO("throw: {:.2f} s out it went through what's at ({:.0f} {:.0f} {:.0f}), by {:.1f} units: put back on this side, going ({:.0f} {:.0f} {:.0f})", seconds,
                            point.x, point.y, point.z, through, off.x, off.y, off.z);
                    g_flight.keepSpeed = false;
                    g_flight.clearAt = middle = to;
                    body = { off.x, off.y, off.z };
                }
                // [Throw] bLog: where it goes in the second after its first hit, each frame: does it go into what it lands on?
                if (static std::string s_path; GetSettings().throwLog && !g_flight.speedPending && !g_flight.keepSpeed) {
                    static int s_frames = 0;
                    if (s_path.empty()) s_frames = 0;
                    if (s_frames < 60) s_path += std::format(" {:.0f}", middle.z);
                    if (++s_frames == 60) REX::INFO("throw: its middle's height each frame from the hit:{}", s_path);
                } else if (g_flight.speedPending) {
                    s_path.clear();
                }
                g_flight.goingAt = middle;
                g_flight.goingWhen = now;
                if (struck.on) {
                    const auto who = struck.who.get();
                    const bool hard = speed >= GetSettings().throwObjectHitSpeed * m::kUnitsPerMetre;
                    REX::INFO("throw: {:.2f} s out it struck '{}' at {:.1f} m/s: {}", seconds, who ? who->GetDisplayFullName() : "?", speed / m::kUnitsPerMetre,
                        hard ? "the game's own projectile goes on from there" : "too slow to hurt ([Throw] fObjectHitMetresPerSecond), it bounces off");
                    constexpr float kBefore = 24;   // units short of where it touched, so the game's own pick finds them
                    m::Vec3 from = m::Sub(struck.at, m::Scale(going, speed > 1 ? kBefore / speed : 0));
                    // Toward a hand's breadth inside them from where it touched: it may have only brushed them, and the game's own, a line, then
                    // passes them by (objg, over the raider's head).
                    if (who && struck.onWay) {
                        constexpr float kInside = 12, kLow = 10, kChest = 90;   // units; the last two over their feet
                        const auto& feet = who->data.location;
                        const m::Vec3 in = m::Sub({ feet.x, feet.y, std::clamp(struck.at.z, feet.z + kLow, feet.z + kChest) }, struck.at);
                        const m::Vec3 to = m::Sub(m::Length(in) > kInside ? m::Add(struck.at, m::Scale(in, kInside / m::Length(in))) : m::Add(struck.at, in), from);
                        if (m::Length(to) > 1) going = m::Scale(to, speed / m::Length(to));
                    }
                    if (const m::Vec3 to = m::Sub(struck.at, middle); !struck.onWay && m::Length(to) > 1) {   // it caught them with an end: from its middle to theirs
                        from = middle;
                        going = m::Scale(to, speed / m::Length(to));
                    }
                    if (hard && LaunchArrow(p, from, going, "it struck somebody")) return;
                } else if (g_flight.speedPending && !hasBody && seconds > 0.3f && p->Get3D()) {
                    REX::INFO("throw: its model has no body to throw ([Throw] bThrownAsObjects): it flies as the game's own");
                    if (LaunchArrow(p, at, g_flight.velocity, "no body")) return;
                }
            }
            if (type == RE::ENUM_FORM_ID::kPARW && g_flight.speedPending) {
                g_flight.speedPending = false;
                g_flight.arrow = GetSettings().throwArrowsAsThrown && m::Length(g_flight.velocity) > 1;
                g_flight.lastSet = g_flight.velocity;
                g_flight.lastAt = now;
                g_flight.lastAt3D = at;
                REX::INFO("throw: an arrow, with no body: {} ({:.0f} {:.0f} {:.0f}) {:.0f} u/s", g_flight.arrow ? "kept to the throw's velocity and the world's gravity till it hits "
                    "([Throw] bArrowsFlyAsThrown)," : "the game's flight from", g_flight.velocity.x, g_flight.velocity.y, g_flight.velocity.z, m::Length(g_flight.velocity));
            } else if (g_flight.arrow) {
                // The time it flew by how far it went, as a body's below: VATS holds it still.
                const float dt = std::chrono::duration<float>(now - g_flight.lastAt).count();
                const float speed2 = m::Dot(g_flight.lastSet, g_flight.lastSet);
                const bool hit = !p->impacts.empty() || hasBody;   // one that's stuck has a body, at rest
                if (hit || dt > 0.25f || g_flight.flown > 10 || !(speed2 > 1)) {
                    g_flight.arrow = false;
                    if (GetSettings().throwLog) REX::INFO("throw: {:.2f} s out the arrow's {}: the game's from here", seconds, hit ? "hit something" : "been left too long");
                } else if (dt > 0) {
                    const float flew = std::clamp(m::Dot(m::Sub(at, g_flight.lastAt3D), g_flight.lastSet) / speed2, 0.0f, 2 * dt);
                    g_flight.flown += flew;
                    g_flight.lastSet.z -= kGravity * flew;
                    p->velocity = { g_flight.lastSet.x, g_flight.lastSet.y, g_flight.lastSet.z };
                    g_flight.lastAt = now;
                    g_flight.lastAt3D = at;
                }
            }
            if (g_flight.speedPending && hasBody) {
                g_flight.speedPending = false;
                // Its middle where the held one's was: what flies can be another model than what's held, with its own origin (the plain throwing
                // knife's are 6 units apart, objmid1).
                if (auto* const node = g_flight.object ? p->Get3D() : nullptr) {
                    const auto& c = node->worldBound.center;
                    const m::Vec3 inModel = hands::Apply(hands::Inverse(hands::ToXform(node->world)), m::Vec3{ c.x, c.y, c.z });
                    if (node->worldBound.fRadius > 0.5f && m::Length(inModel) < 60) g_flight.root.t = m::Sub(g_flight.from, m::Mul(g_flight.root.r, inModel));
                }
                const bool set = g_flight.object ? grab::PlaceBody(p, g_flight.root, g_flight.velocity, g_flight.spin, NoLayer(p) ? static_cast<std::uint32_t>(RE::COL_LAYER::kWeapon) : 0) : grab::SetBodyVelocity(p, g_flight.velocity);
                if (g_flight.object) {
                    at = g_flight.root.t;
                    body = g_flight.velocity;
                    g_flight.goingAt = g_flight.clearAt = g_flight.from;
                    REX::INFO("throw: it leaves as it was held, turning at {:.1f} rad/s ([Throw] bThrownAsObjects)", m::Length(g_flight.spin));
                }
                REX::INFO("throw: its body {:.2f} s out was going ({:.0f} {:.0f} {:.0f}) {:.0f} u/s; {} ({:.0f} {:.0f} {:.0f}) {:.0f} u/s", seconds, body.x, body.y, body.z,
                    m::Length(body), set ? "set to" : "NOT set to", g_flight.velocity.x, g_flight.velocity.y, g_flight.velocity.z, m::Length(g_flight.velocity));
                g_flight.keepSpeed = set && GetSettings().throwKeepSpeed;
                g_flight.lastSet = g_flight.velocity;
                g_flight.lastAt = now;
                g_flight.lastAt3D = at;
            } else if (g_flight.keepSpeed && hasBody) {
                // Free flight since last frame: what was set, less the drag, plus gravity. Anything else is a hit, and from there it's
                // the game's.
                // Gravity for the time it flew, by how far it went along what was set, not by a clock. While VATSMenu is up the body is
                // held still though the game's clock runs at x0.04 (vke5: 0.00 m in 10 s of VATS). By the real second it was falling at
                // 887 u/s 1.5 s into VATS (vke3); by the game's clock at 144 u/s after 10 s, and it landed 2.1 m out where thr14's went 3.9.
                const float dt = std::chrono::duration<float>(now - g_flight.lastAt).count();
                const float speed2 = m::Dot(g_flight.lastSet, g_flight.lastSet);
                const float flew = speed2 > 1 ? std::clamp(m::Dot(m::Sub(at, g_flight.lastAt3D), g_flight.lastSet) / speed2, 0.0f, 2 * dt) : dt;
                g_flight.flown += flew;
                const m::Vec3 ballistic = m::Add(g_flight.lastSet, { 0, 0, -kGravity * flew });
                const float off = m::Length(m::Sub(body, ballistic));
                // A knife's tip that touches slows it less than a grenade's round side: its speed put back then drove it into the floor (objn:
                // half in, then down through it). The drag takes about a fiftieth a 72nd of a second (thr8).
                const float most = g_flight.object ? 2.5f * dt * m::Length(g_flight.lastSet) + 20 : 0.25f * m::Length(g_flight.lastSet) + 50;
                if (dt <= 0 || dt > 0.25f || g_flight.flown > 5 || off > most) {
                    g_flight.keepSpeed = false;
                    if (GetSettings().throwLog)
                        REX::INFO("throw: {:.2f} s out the body's ({:.0f} {:.0f} {:.0f}) is {:.0f} u/s off its flight: it hit something, the game's from here", seconds, body.x, body.y,
                            body.z, off);
                } else {
                    grab::SetBodyVelocity(p, ballistic);
                    body = ballistic;
                    g_flight.lastSet = ballistic;
                    g_flight.lastAt = now;
                    g_flight.lastAt3D = at;
                }
            }
            if (g_flight.object && hasBody) g_flight.going = body;
            if (g_flight.cookPending && std::isfinite(p->explosionTimer) && p->explosionTimer > 0 && p->explosionTimer < 1000) {
                g_flight.cookPending = false;
                const float was = p->explosionTimer;
                p->explosionTimer = FuseLeft(was, g_flight.budget, g_flight.cooked);
                REX::INFO("throw: its fuse set {:.2f} s out: {:.2f} s, cooked {:.2f} of {:.2f} s: {:.2f} s left", seconds, was, g_flight.cooked, g_flight.budget, p->explosionTimer);
            }
            if (g_flight.next >= kFlightSamples || seconds < kAt[g_flight.next]) return;
            ++g_flight.next;
            const m::Vec3 moved = m::Sub(at, g_flight.from);
            REX::INFO("throw: flight {:.2f} s out: {:.2f} m along the ground, {:+.2f} m up; body {}; velocity ({:.0f} {:.0f} {:.0f}) {:.0f} u/s against {:.0f} asked, speed x{:.2f}, fuse {:.2f} s",
                seconds, std::sqrt(moved.x * moved.x + moved.y * moved.y) / m::kUnitsPerMetre, moved.z / m::kUnitsPerMetre,
                hasBody ? std::format("({:.0f} {:.0f} {:.0f}) {:.0f} u/s", body.x, body.y, body.z, m::Length(body)) : std::string{ "none" }, p->velocity.x, p->velocity.y, p->velocity.z,
                std::sqrt(p->velocity.x * p->velocity.x + p->velocity.y * p->velocity.y + p->velocity.z * p->velocity.z), g_flight.asked, p->speedMult, p->explosionTimer);
        }

        struct Armed
        {
            bool       on = false;
            m::Vec3    from;                 // world units
            m::Vec3    velocity;             // units a second
            float      cooked = 0, budget = 0;
            RE::TESObjectWEAP* form = nullptr;
            bool         object = false;   // [Throw] bThrownAsObjects: launched as a grenade, from how it's held
            hands::Xform root;             // its model's root in the hand, world units
            m::Vec3      spin;             // radians a second
        };
        Armed           g_armed;
        bool            g_launched = false;   // the armed throw's projectile was made
        bool            g_fault = false;
        REL::THook<RE::ObjectRefHandle*(RE::ObjectRefHandle*, RE::ProjectileLaunchData*)>* g_launchHook = nullptr;

        RE::ObjectRefHandle* HookedLaunch(RE::ObjectRefHandle* a_out, RE::ProjectileLaunchData* a_data)
        {
            using Flags = RE::BGSProjectile::BGSProjectileFlags;
            constexpr auto kTypes = static_cast<std::uint32_t>(Flags::kMotionTypes), kArrow = static_cast<std::uint32_t>(Flags::kMotionArrow);
            auto* const record = g_armed.on && g_armed.object && a_data ? a_data->projectileBase : nullptr;
            const std::uint32_t flags = record ? record->data.flags : 0;
            const bool asObject = record && (flags & kTypes) == kArrow;
            if (asObject) {
                g_launchData.emplace(*a_data);
                record->data.flags = (flags & ~kTypes) | static_cast<std::uint32_t>(Flags::kMotionGrenade);
            }
            auto* const result = (*g_launchHook)(a_out, a_data);
            if (asObject) record->data.flags = flags;
            if (!g_armed.on) {
                if (a_data && result) vats::Launched(result->get().get(), a_data->shooter);   // [VATS] bFireCrit
                if (GetSettings().throwLog && a_data && result && a_data->shooter == RE::PlayerCharacter::GetSingleton())
                    if (const auto made = result->get(); made && made->GetFormType() == RE::ENUM_FORM_ID::kPGRE) StartWatch(*result, "the game's own throw");
                return result;
            }
            if (!a_data || !result) return result;
            const auto& s = GetSettings();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto ref = result->get();
            auto* const object = ref.get();
            const auto type = object ? object->GetFormType() : RE::ENUM_FORM_ID::kNONE;
            const bool projectile = type == RE::ENUM_FORM_ID::kPGRE || type == RE::ENUM_FORM_ID::kPMIS || type == RE::ENUM_FORM_ID::kPARW ||
                                    type == RE::ENUM_FORM_ID::kPFLA || type == RE::ENUM_FORM_ID::kPCON || type == RE::ENUM_FORM_ID::kPBAR ||
                                    type == RE::ENUM_FORM_ID::kPBEA || type == RE::ENUM_FORM_ID::kPHZD;
            auto* const p = projectile ? static_cast<RE::Projectile*>(object) : nullptr;
            if (!p || a_data->shooter != player || p->weaponSource.object != g_armed.form) {
                REX::WARN("throw: the fire's launch made {} (form type {}), not the throwable's projectile from the player; left as it is",
                    static_cast<const void*>(object), static_cast<int>(type));
                return result;
            }
            g_launched = true;
            g_justUntil = (std::chrono::steady_clock::now() + std::chrono::milliseconds(500)).time_since_epoch().count();
            g_justThrown = p;
            g_flight = { *result, g_armed.from, std::chrono::steady_clock::now(), 0, m::Length(g_armed.velocity) };
            {
                std::scoped_lock lock(g_struckMutex);
                g_struck = {};
            }
            if (s.throwLog && type == RE::ENUM_FORM_ID::kPGRE) StartWatch(*result, "by hand");
            g_flight.object = asObject && type == RE::ENUM_FORM_ID::kPGRE;
            g_object = g_flight.object ? p : nullptr;
            if (g_flight.object) {
                g_lying.push_back({ *result, std::chrono::steady_clock::now() });
                g_flight.root = g_armed.root;
                g_flight.spin = g_armed.spin;
            }
            const RE::NiPoint3 was = p->velocity;
            const float fuse = p->explosionTimer, power = p->power, speedMult = p->speedMult;
            // The game gives it its velocity after this, along the launch's angles (TakeLaunch: the swing's), at its projectile's speed:
            // thr1, a mine set to 700 u/s, flew at 400. The speed's share of the projectile's own is its speed multiplier.
            auto* const base = p->GetObjectReference() ? p->GetObjectReference()->As<RE::BGSProjectile>() : nullptr;
            const float baseSpeed = base ? base->data.speed : 0, gravity = base ? base->data.gravity : 0;
            if (s.throwSetVelocity) {
                g_flight.speedPending = true;
                g_flight.velocity = g_armed.velocity;
                p->velocity = { g_armed.velocity.x, g_armed.velocity.y, g_armed.velocity.z };
                if (baseSpeed > 1 && std::isfinite(baseSpeed)) p->speedMult = m::Length(g_armed.velocity) / baseSpeed;
            }
            float fuseNow = fuse;
            if (s.throwCook && g_armed.cooked > 0) {
                if (std::isfinite(fuse) && fuse > 0 && fuse < 1000) fuseNow = p->explosionTimer = FuseLeft(fuse, g_armed.budget, g_armed.cooked);
                else {
                    g_flight.cookPending = true;
                    g_flight.cooked = g_armed.cooked;
                    g_flight.budget = g_armed.budget;
                }
            }
            static int s_said = 0;
            if (s.throwLog || s_said < 10) {
                ++s_said;
                REX::INFO("throw: launched {} (form type {}): the game's velocity ({:.0f} {:.0f} {:.0f}) {:.0f} u/s, power {:.2f}, speed x{:.2f} of its projectile's {:.0f} u/s (gravity {:.2f}), now x{:.2f}; set ({:.0f} {:.0f} {:.0f}) {:.0f} u/s{}; fuse {:.2f} s{}",
                    static_cast<const void*>(p), static_cast<int>(type), was.x, was.y, was.z, std::sqrt(was.x * was.x + was.y * was.y + was.z * was.z), power, speedMult, baseSpeed, gravity, p->speedMult,
                    g_armed.velocity.x, g_armed.velocity.y, g_armed.velocity.z, m::Length(g_armed.velocity), s.throwSetVelocity ? "" : " (not set: bSetVelocity off)", fuse,
                    fuseNow != fuse ? std::format(", cooked {:.2f} of {:.2f} s: {:.2f} s left", g_armed.cooked, g_armed.budget, fuseNow) :
                    g_flight.cookPending ? std::format(", not set yet: cooked {:.2f} of {:.2f} s comes off when it is", g_armed.cooked, g_armed.budget) : std::string{});
            }
            return result;
        }

        // [Throw] bLog: what a throw of the player's hits, as the game adds the impact: GrenadeProjectile::AddImpact, slot 0xE4 as
        // AimLog.cpp has Projectile's, with who was hit, the body and its filter's layer.
        using AddImpact_t = std::uint32_t(RE::Projectile*, const RE::Projectile::ImpactCreation&);
        REL::THookVFT<AddImpact_t>* g_impactHook = nullptr;
        std::uint32_t HookedImpact(RE::Projectile* a_this, const RE::Projectile::ImpactCreation& a_impact)
        {
            static std::atomic<int> s_said{ 0 };
            if (GetSettings().throwLog && a_this && a_this->shooter.get().get() == RE::PlayerCharacter::GetSingleton() && s_said < 60) {
                ++s_said;
                auto* const ref = a_impact.collidee;
                auto* const base = ref ? ref->GetObjectReference() : nullptr;
                const char* const name = base ? RE::TESFullName::GetFullName(*base).data() : nullptr;
                const char* const ours = physics::NameOfOurs(a_impact.collisionBodyId.m_value);
                std::uint32_t filter = 0;
                std::memcpy(&filter, &a_impact.collisionFilter, sizeof filter);
                REX::INFO("throw: it hits {} at ({:.0f} {:.0f} {:.0f}): reference {:08X} '{}', body {}, layer {}, filter {:#x}", ours ? ours : "something", a_impact.contactPoint.x,
                    a_impact.contactPoint.y, a_impact.contactPoint.z, ref ? ref->GetFormID() : 0, ref == RE::PlayerCharacter::GetSingleton() ? "the player" : name ? name : "",
                    a_impact.collisionBodyId.m_value, filter & 0x7F, filter);
            }
            // [Throw] bThrownAsObjects: somebody it strikes is the game's own projectile's, launched on the next update (Follow). None of the
            // game's grenade's: one impact is all that keeps, and it stops the body dead.
            if (a_this && a_this == g_object.load() && a_impact.collidee && a_impact.collidee->IsActor()) {
                if (a_impact.collidee != RE::PlayerCharacter::GetSingleton()) {
                    std::scoped_lock lock(g_struckMutex);
                    if (!g_struck.on) g_struck = { true, { a_impact.contactPoint.x, a_impact.contactPoint.y, a_impact.contactPoint.z }, a_impact.collidee->GetHandle() };
                }
                return 0xFFFFFFFF;   // none added, as the game's own says it
            }
            // And on the ground, one with nothing to go off only lies where it stops.
            if (a_this && a_this->GetFormType() == RE::ENUM_FORM_ID::kPGRE) {
                auto* const base = a_this->GetObjectReference();
                auto* const record = base ? base->As<RE::BGSProjectile>() : nullptr;
                using Flags = RE::BGSProjectile::BGSProjectileFlags;
                const bool ours = record && (record->data.flags & static_cast<std::uint32_t>(Flags::kMotionTypes)) == static_cast<std::uint32_t>(Flags::kMotionArrow);
                if (ours && !GoesOffOnTheGround(record)) return 0xFFFFFFFF;
            }
            return (*g_impactHook)(a_this, a_impact);
        }

        // The game's fire, guarded: a fault in it turns throwing by hand off rather than taking the game down. Nothing here to unwind,
        // so the equip index goes as the 32 bits it is (r8d) rather than as its class.
        using FireFn = void(const void* a_instance, RE::TESObjectREFR* a_shooter, std::uint32_t a_equipIndex, RE::TESAmmo* a_ammo, RE::AlchemyItem* a_poison);
        std::uint32_t  g_faultCode = 0;
        std::uintptr_t g_faultAt = 0;
        int Caught(const EXCEPTION_POINTERS* a_info)
        {
            g_faultCode = a_info && a_info->ExceptionRecord ? a_info->ExceptionRecord->ExceptionCode : 0;
            g_faultAt = a_info && a_info->ExceptionRecord ? reinterpret_cast<std::uintptr_t>(a_info->ExceptionRecord->ExceptionAddress) : 0;
            return 1;   // EXCEPTION_EXECUTE_HANDLER
        }
        bool CallFire(FireFn* a_fire, const void* a_instance, RE::TESObjectREFR* a_shooter, std::uint32_t a_index)
        {
            __try {
                a_fire(a_instance, a_shooter, a_index, nullptr, nullptr);
                return true;
            } __except (Caught(GetExceptionInformation())) {
                return false;
            }
        }

        bool CallLaunch(RE::ObjectRefHandle* a_out, RE::ProjectileLaunchData* a_data)
        {
            __try {
                (*g_launchHook)(a_out, a_data);
                return true;
            } __except (Caught(GetExceptionInformation())) {
                return false;
            }
        }
        // Projectile::Kill, ID 2236961 (0x140e43740): gone, with nothing set off.
        bool CallKill(void (*a_kill)(RE::Projectile*), RE::Projectile* a_p)
        {
            __try {
                a_kill(a_p);
                return true;
            } __except (Caught(GetExceptionInformation())) {
                return false;
            }
        }

        // [Throw] bThrownAsObjects: the game's own projectile, an arrow, in place of a_object: from a_from at a_velocity (world units, a
        // second), with what's left of its fuse. Follow keeps it to its flight from there, as it does any arrow ([Throw] bArrowsFlyAsThrown).
        bool LaunchArrow(RE::Projectile* a_object, const m::Vec3& a_from, const m::Vec3& a_velocity, const char* a_why)
        {
            if (g_fault || !g_launchData) return false;
            auto  data = *g_launchData;
            float yaw = 0, pitch = 0;
            data.origin = { a_from.x, a_from.y, a_from.z };
            if (!Angles({ a_velocity.x, a_velocity.y, a_velocity.z }, yaw, pitch)) return false;
            data.zAngle = yaw;
            data.xAngle = pitch;
            data.parentCell = a_object->GetParentCell();
            RE::ObjectRefHandle made;
            const bool called = CallLaunch(&made, &data);
            const auto ref = made.get();
            auto* const object = called ? ref.get() : nullptr;
            if (!object || object->GetFormType() != RE::ENUM_FORM_ID::kPARW) {
                g_fault = g_fault || !called;
                REX::WARN("throw: the game's own projectile wasn't made ({}): {}", a_why, called ? "the launch gave none" : "the launch faulted; throwing by hand is off till the game restarts");
                return false;
            }
            auto* const p = static_cast<RE::Projectile*>(object);
            const float speed = m::Length(a_velocity);
            auto* const record = data.projectileBase;
            if (record && record->data.speed > 1 && std::isfinite(record->data.speed)) p->speedMult = speed / record->data.speed;
            p->velocity = { a_velocity.x, a_velocity.y, a_velocity.z };
            // Its fuse, if it has one: what the first's had left.
            const bool  fused = record && (record->data.flags & static_cast<std::uint32_t>(RE::BGSProjectile::BGSProjectileFlags::kExplosionAltTrigger)) && record->data.explosionTimer > 0;
            const float left = a_object->explosionTimer;
            const bool  cook = fused && std::isfinite(left) && left > 0 && left < record->data.explosionTimer;
            REX::INFO("throw: the game's own projectile {} launched from ({:.0f} {:.0f} {:.0f}) at {:.1f} m/s ({}){}", static_cast<const void*>(p), a_from.x, a_from.y, a_from.z,
                speed / m::kUnitsPerMetre, a_why, cook ? std::format(", {:.2f} s of its fuse left", left) : std::string{});
            static REL::Relocation<void (*)(RE::Projectile*)> s_kill{ REL::ID{ 2236961 } };
            if (!CallKill(s_kill.get(), a_object)) REX::WARN("throw: the thrown one couldn't be taken away");
            EndObject();
            Flight flight{ made, a_from, std::chrono::steady_clock::now(), 0, speed };
            flight.speedPending = true;
            flight.velocity = a_velocity;
            flight.cookPending = cook;
            flight.budget = cook ? record->data.explosionTimer : 0;
            flight.cooked = cook ? flight.budget - left : 0;
            g_flight = flight;
            return true;
        }

        // The game's fire of the throwable, from the hand along a_velocity. On the main thread, outside the fire's own handling. a_root and
        // a_spin: how its model's root was held and how it turned, for one that leaves as an object ([Throw] bThrownAsObjects).
        bool FireNow(const Throwable& a_t, const m::Vec3& a_from, const m::Vec3& a_velocity, float a_cooked, float a_budget, const char* a_why,
            const hands::Xform* a_root = nullptr, const m::Vec3& a_spin = {})
        {
            const auto& s = GetSettings();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (g_fault || !player || !a_t.form || !g_launchHook) {
                REX::WARN("throw: not thrown ({}): {}", a_why, g_fault ? "a fault before" : !g_launchHook ? "the launch hook isn't in" : "no player or throwable");
                return false;
            }
            static REL::Relocation<FireFn*> s_fire{ RE::ID::TESObjectWEAP::Fire };
            const std::int32_t before = CountOf(player, a_t.form);
            const RE::BGSObjectInstanceT<RE::TESObjectWEAP> instance{ a_t.form, a_t.instance };
            g_armed = { true, a_from, a_velocity, a_cooked, a_budget, a_t.form, a_root != nullptr, a_root ? *a_root : hands::Xform{}, a_spin };
            g_launched = false;
            physics::LetThrowPast(s.throwPastHandsSeconds);   // before its body is made: it starts inside the hand's, and the gun's
            static_assert(sizeof(RE::BGSEquipIndex) == 4);
            std::uint32_t index = 0;
            std::memcpy(&index, &a_t.index, sizeof index);
            const bool called = CallFire(s_fire.get(), &instance, player, index);
            g_armed.on = false;
            if (!called) {
                g_fault = true;
                REX::ERROR("throw: the game's fire faulted throwing '{}' (code {:#x} at {:#x}, the game's base {:#x}): throwing by hand is off till the game restarts",
                    a_t.form->GetFullName(), g_faultCode, g_faultAt, REX::FModule::GetExecutingModule().GetBaseAddress());
                return false;
            }
            const std::int32_t fired = CountOf(player, a_t.form);
            // One goes: the fire's own, if it took one, or one taken here.
            bool removed = false;
            if (g_launched && fired == before && before > 0) {
                RE::TESObjectREFR::RemoveItemData data{ a_t.form, 1 };
                player->RemoveItem(data);
                removed = true;
            }
            const std::int32_t after = CountOf(player, a_t.form);
            REX::INFO("throw: '{}' {} ({}) at {:.1f} m/s from ({:.0f} {:.0f} {:.0f}); count {} -> {} after the fire -> {}{}", a_t.form->GetFullName(),
                g_launched ? "thrown" : "NOT launched", a_why, m::Length(a_velocity) / m::kUnitsPerMetre, a_from.x, a_from.y, a_from.z, before, fired, after,
                removed ? " (one taken here)" : "");
            if (s.throwHaptics && g_launched)
                if (auto* const headset = GetHeadset()) headset->Haptic(g_onSide, s.throwHapticSeconds * 2, s.throwHapticStrength);
            return g_launched;
        }

        // [Debug] sTestThrow: seconds after the load, metres a second, degrees up: the equipped throwable thrown once from the on-hand
        // along the headset's heading, with no buttons.
        void TestThrow(const ngvr::Settings& a_s, RE::PlayerCharacter* a_player)
        {
            static bool s_done = false;
            if (s_done || !(a_s.testThrow[0] > 0) || !a_player || DebugSecondsSinceLoad() < a_s.testThrow[0]) return;
            s_done = true;
            Throwable t;
            if (!FindThrowable(a_player, t)) { REX::WARN("throw: [Debug] sTestThrow: no throwable equipped"); return; }
            hands::Xform hand, head;
            if (!hands::WorldHand(a_s.gunHand, hand) || !hands::WorldHead(head)) { REX::WARN("throw: [Debug] sTestThrow: no hand or head"); return; }
            // The head's forward is its -z (x right, y up, z back), flattened to a heading, then raised.
            m::Vec3 ahead = m::Scale(m::Column(head.r, 2), -1);
            ahead.z = 0;
            ahead = m::Length(ahead) > 1e-4f ? m::Normalized(ahead) : m::Vec3{ 0, 1, 0 };
            const float up = m::Rad(a_s.testThrow[2]);
            const m::Vec3 way{ ahead.x * std::cos(up), ahead.y * std::cos(up), std::sin(up) };
            const m::Vec3 v = m::Scale(way, a_s.testThrow[1] * m::kUnitsPerMetre);
            const float fuse = FuseOf(t);
            const float cooked = std::isfinite(a_s.testThrow[3]) && a_s.testThrow[3] > 0 && fuse > 0 ? std::min(a_s.testThrow[3], fuse) : 0;
            REX::INFO("throw: [Debug] sTestThrow: '{}' (fuse {:.2f} s), {:.1f} m/s, {:.0f} degrees up, cooked {:.2f} s", t.form->GetFullName(), fuse, a_s.testThrow[1],
                a_s.testThrow[2], cooked);
            FireNow(t, hand.t, v, cooked, cooked > 0 ? fuse : 0, "sTestThrow");
        }

        // [Throw] bThrownAsObjects: its middle beside the player, and how the hand turned, as [Grab] keeps a held thing's.
        grab::Recent     g_swing;
        grab::RecentTurn g_turn;

        std::chrono::steady_clock::time_point g_last{};
        m::Vec3 g_lastHand;
        bool    g_lastValid = false;
        // [Throw] bFromPlayer: the camera root's place last frame, and its velocity (game units a second) as the last frame had it.
        m::Vec3 g_lastRoot, g_run;
        std::atomic<int> g_claimSide{ -1 };   // [Throw] bBeforeHolsters: the hand at sBack with a throwable to take, this frame
    }

    bool OwnsGrip(int a_side) { return a_side == g_onSide ? g_ownsOnGrip.load() : g_ownsOffGrip.load(); }
    bool Claims(int a_side) { return g_claimSide.load() == a_side; }

    bool FingerBox(int a_side, hands::Xform& a_box, m::Vec3& a_min, m::Vec3& a_max)
    {
        if (!GetSettings().throwFingersClose) return false;
        HeldBox held;
        {
            std::scoped_lock lock(g_heldBoxMutex);
            held = g_heldBox;
        }
        if (a_side != held.side) return false;
        hands::Xform hand;
        const float scale = hands::WorldHand(a_side, hand) && hand.s > 1e-4f ? hand.s : 1.0f;
        if (held.fitted) {   // [Throw] bFingersFitModel: its own box, put on the bone by its hold
            a_box = held.hold;
            a_box.t = m::Scale(held.hold.t, scale);
            a_box.s = held.hold.s * scale;
            a_min = held.lo;
            a_max = held.hi;
            return true;
        }
        a_box = {};
        a_box.t = m::Scale(held.local, scale);
        a_box.s = scale;
        const float r = held.radius * 0.8f;   // the bounding sphere is a little round the grenade
        a_min = { -r, -r, -r };
        a_max = { r, r, r };
        return true;
    }
    bool SavedFingers(int a_side, std::array<float, 15>& a_out)
    {
        std::scoped_lock lock(g_heldBoxMutex);
        if (a_side != g_heldBox.side || !g_heldBox.hasFingers) return false;
        a_out = g_heldBox.fingers;
        return true;
    }
    bool SavedThumb(int a_side, float (&a_degrees)[3])
    {
        std::scoped_lock lock(g_heldBoxMutex);
        if (a_side != g_heldBox.side || !g_heldBox.hasFingers || !g_heldBox.hasThumb) return false;
        // The hands' bones are mirror images across their z, so the right's turn is the left's mirrored: -pitch, -yaw, roll.
        const float flip = a_side == 1 ? -1.0f : 1.0f;
        a_degrees[0] = flip * g_heldBox.thumb[0];
        a_degrees[1] = flip * g_heldBox.thumb[1];
        a_degrees[2] = g_heldBox.thumb[2];
        return true;
    }
    bool OwnsTrigger(int a_side) { return a_side == g_onSide && g_active.load(); }
    bool Active() { return g_active.load(); }
    bool JustThrown(const RE::TESObjectREFR* a_ref)
    {
        return a_ref && a_ref == g_justThrown.load() && std::chrono::steady_clock::now().time_since_epoch().count() < g_justUntil.load();
    }

    bool TakeLaunch(RE::ProjectileLaunchData* a_data)
    {
        if (!g_armed.on || !a_data) return false;
        float yaw = 0, pitch = 0;
        a_data->origin = { g_armed.from.x, g_armed.from.y, g_armed.from.z };
        if (Angles({ g_armed.velocity.x, g_armed.velocity.y, g_armed.velocity.z }, yaw, pitch)) {
            a_data->zAngle = yaw;
            a_data->xAngle = pitch;
        }
        return true;
    }

    void OnLoadStarting()
    {
        std::scoped_lock lock(g_updateMutex);
        if (g_state.stage != Stage::kIdle || g_held) REX::INFO("throw: put back (a game's loading)");
        g_state = State{};
        Unshow();
        g_ownsOnGrip = g_ownsOffGrip = g_active = false;
        g_onLatched = g_offLatched = g_onDown = g_offDown = false;
        g_heldForm = nullptr;
        g_lastValid = false;
    }

    void Update()
    {
        std::scoped_lock lock(g_updateMutex);
        const auto& s = GetSettings();
        auto* const player = RE::PlayerCharacter::GetSingleton();
        TestThrow(s, player);
        Follow();
        if (GetSettings().throwLog) WatchOn();
        g_onSide = s.gunHand == 0 ? 0 : 1;
        const int on = g_onSide, off = 1 - on;
        g_claimSide = -1;   // set again below from this frame's hand
        const auto now = std::chrono::steady_clock::now();
        const float dt = g_lastValid ? std::chrono::duration<float>(now - g_last).count() : 0;
        g_last = now;
        auto* const ui = RE::UI::GetSingleton();
        const auto reset = [&](const char* a_why) {
            if (g_state.stage != Stage::kIdle && s.throwLog) REX::INFO("throw: put back ({})", a_why);
            g_state = State{};
            Unshow();
            g_ownsOnGrip = g_ownsOffGrip = g_active = false;
            g_onLatched = g_offLatched = false;
            g_heldForm = nullptr;
            g_lastValid = false;
        };
        if (!s.throwEnabled || !player || !ui) { if (g_state.stage != Stage::kIdle || g_held) reset("off"); else g_ownsOnGrip = g_ownsOffGrip = false; return; }
        if (ui->GameIsPaused()) { g_lastValid = false; return; }   // the fuse doesn't burn in a menu
        if (g_pinShape && s.throwPinInFingers) KeepPinInFingers(off);
        if (player->IsDead(false)) { reset("death"); return; }
        // [Throw] bInVats=0: nothing taken from behind the back while VATS is up, and one in the hand goes back as it opens (the user,
        // 2026-11-16: grenades suppressed in VATS for now). The game's own VATS throw is untouched.
        if (!s.throwInVats) {
            static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
            if (menus::IsOpen(ui, kVats)) {
                if (g_state.stage != Stage::kIdle || g_held) {
                    REX::INFO("throw: '{}' put back: VATS is up ([Throw] bInVats=0)", g_heldForm ? g_heldForm->GetFullName() : "?");
                    reset("VATS");
                }
                g_ownsOnGrip = g_ownsOffGrip = false;
                return;
            }
        }

        const Frame frame = GetLatestFrame();
        Throwable t;
        const bool equipped = FindThrowable(player, t);
        // The one in the hand is no longer what's equipped, or none are left (a menu took it): it goes back, the grips still ours
        // till they're let go.
        if (g_state.stage != Stage::kIdle && (!equipped || t.form != g_heldForm || CountOf(player, g_heldForm) <= 0)) {
            REX::INFO("throw: '{}' put back: the equipped throwable changed or ran out", g_heldForm ? g_heldForm->GetFullName() : "?");
            const bool onWas = g_state.onWas, offWas = g_state.offWas;
            g_state = State{};
            g_state.onWas = onWas;
            g_state.offWas = offWas;
            Unshow();
            g_heldForm = nullptr;
        }
        Input in;
        in.have = equipped && CountOf(player, t.form) > 0;
        in.onGrip = (input::PlayButtons(on, frame.hand[on].buttons) & kGrip) != 0;   // [Input] bMenuLayout: not a menu's press
        in.offGrip = (input::PlayButtons(off, frame.hand[off].buttons) & kGrip) != 0;
        in.dt = dt;
        const char* const pinless = equipped ? PinlessWhy(t) : nullptr;
        in.pinless = pinless != nullptr;
        in.fuse = s.throwCook && equipped && !in.pinless ? FuseToCook(FuseOf(t), s.throwCookFrom) : 0;
        if (frame.head.valid && frame.hand[on].tracked) {
            m::Mat3 axes;
            std::memcpy(axes.m, frame.head.rot, sizeof axes.m);
            const auto& p = frame.hand[on].pose.pos;
            // [Throw] bBackLevel: from the head held level, so looking down doesn't move the place over the shoulder
            const m::Vec3 headAt{ frame.head.pos[0], frame.head.pos[1], frame.head.pos[2] }, handAt{ p[0], p[1], p[2] };
            const hands::FromHead from = s.throwBackLevel ? hands::FromHeadLevelCm(headAt, axes, handAt) : hands::FromHeadCm(headAt, axes, handAt);
            const bool atPlace = AtBack(from.right, from.forward, from.up, { s.throwBack[0], s.throwBack[1], s.throwBack[2], s.throwBack[3] });
            // [Throw] bBeforeHolsters: there, with one to take, the grip is the throw's and [Holsters] leaves it (Holsters.cpp). Else
            // a hand in a slot that would holster or draw isn't reaching for a throwable.
            if (atPlace && in.have && s.throwBeforeHolsters) g_claimSide = on;
            in.atBack = atPlace && !holsters::AtSlotThatActs(on);
            // A grip behind the eyes with one to take that takes nothing: where the hand was, to tune sBack from (the user's reach of
            // 2026-11-24 was logged only by [Holsters], which measures another point).
            if (in.onGrip && !g_onDown && in.have && !in.atBack && g_state.stage == Stage::kIdle && from.forward < 0)
                REX::INFO("throw: a grip behind the eyes with '{}' to take took none: the hand {:.0f} right, {:.0f} up, {:.0f} forward from the "
                          "head{}; [Throw] sBack {:g},{:g},{:g},{:g}{}",
                    t.form ? t.form->GetFullName() : "?", from.right, from.up, from.forward, s.throwBackLevel ? " held level" : "", s.throwBack[0],
                    s.throwBack[1], s.throwBack[2], s.throwBack[3], atPlace ? " (in it, but a holster's slot acts there)" : "");
        }
        in.free = !grab::Holding(on);
        hands::Xform hand;
        const bool handOk = hands::WorldHand(on, hand);
        // [Throw] bFromPlayer: the player's own movement, as the camera root's place the hands are placed from (Grab.cpp's
        // bKeepUpWithPlayer reads it so), is taken off the hand's, so fStrength and the speeds are the swing's alone, and it's added back
        // as it is at the launch: a grenade thrown running went at fStrength times the run (the user's play test of 28 November, Q5:
        // grenades as [Grab] bThrowFromPlayer). A step longer than a run's (a teleport, a load) is none.
        m::Vec3 rootAt = hand.t;
        if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot)
            rootAt = m::Add({ cam->cameraRoot->world.translate.x, cam->cameraRoot->world.translate.y, cam->cameraRoot->world.translate.z }, hands::ViewShift());
        if (handOk && g_lastValid && dt > 1e-4f) {
            const m::Vec3 step = m::Sub(rootAt, g_lastRoot);
            g_run = s.throwFromPlayer && m::Length(step) < 150.0f ? m::Scale(step, 1.0f / dt) : m::Vec3{};
            const m::Vec3 v = m::Scale(m::Sub(m::Sub(hand.t, g_lastHand), m::Scale(g_run, dt)), 1.0f / dt / m::kUnitsPerMetre);
            in.velocity = { v.x, v.y, v.z };
        }
        if (handOk) { g_lastHand = hand.t; g_lastRoot = rootAt; }
        g_lastValid = handOk;
        static const auto s_since = now;
        const float clock = std::chrono::duration<float>(now - s_since).count();
        if (handOk && g_held) {
            // With bFromPlayer off the run's the throw's, as it is for the rest.
            g_swing.Push(clock, m::Sub(hands::Apply(hand, g_heldLocal), s.throwFromPlayer ? rootAt : m::Vec3{}));
            g_turn.Push(clock, hand.r);
        } else {
            g_swing.Clear();
            g_turn.Clear();
        }
        m::Vec3 heldAt;
        hands::Xform offHand;
        // From the off-hand's palm, where Grab takes things, to the throwable.
        if (g_state.stage != Stage::kIdle && HeldAt(on, heldAt, true) && hands::WorldHand(off, offHand)) {
            const m::Vec3 palm = hands::Apply(offHand, { s.grabPalm, 0, 0 });
            in.offDistanceCm = m::Length(m::Sub(palm, heldAt)) * kCmPerUnit;
            // [Throw] bLog: once a second while it's in the hand, the way from the off hand's palm to where it takes the pin, in the
            // headset's axes, so a test's fake hand can be put there.
            static float s_logSince = 0;
            s_logSince += dt;
            hands::Xform head;
            if (s.throwLog && s_logSince >= 1.0f && hands::WorldHead(head)) {
                s_logSince = 0;
                const m::Vec3 d = m::Scale(m::Mul(m::Transpose(head.r), m::Sub(heldAt, palm)), kCmPerUnit);
                REX::INFO("throw: the pin's place from the off hand's palm: {:.1f} cm right, {:.1f} up, {:.1f} back in the headset's axes ({:.1f} cm)", d.x, d.y, d.z,
                    in.offDistanceCm);
            }
            // [Throw] fLightReachCm: the lighter's flame held to the rag lights it, as a real one would, with no grab (the user, 2026-11-19,
            // item 12: "holding it to the end of the molotov doesn't light it"). The rag is where sPinAt puts the pin.
            if (s.throwLightReachCm > 0 && g_lighterIn && g_pin && (g_state.stage == Stage::kHeld || g_state.stage == Stage::kPinning)) {
                m::Vec3 flame = hands::Apply(offHand, g_flameLocal);
                m::Vec3 base = flame;
                // Standing up, the flame rises from its billboard's place along the world's up, not the lighter's: sLighterFlameAt's
                // height over the billboard's, up from where the billboard is.
                if (g_flameUp) {
                    base = flame = hands::Apply(offHand, g_flameBaseLocal);
                    flame.z += g_flameRise;
                }
                // [Throw] bLightAlongFlame: anywhere along the flame, base to tip, not its tip alone. The user found 4 cm from the tip hard
                // to catch, and each light in their log came with the tip 3.7 cm above the rag, the rag in the flame (play test, 2026-11-19,
                // item 10).
                const m::Vec3 nearest = s.throwLightAlongFlame ? grab::NearestOnSegment(heldAt, base, flame) : flame;
                const float cm = m::Length(m::Sub(nearest, heldAt)) * kCmPerUnit;
                in.lit = cm <= s.throwLightReachCm;
                static float s_flameSince = 0;
                s_flameSince += dt;
                if (in.lit || (s.throwLog && s_flameSince >= 1.0f)) {
                    s_flameSince = 0;
                    // The way from the flame to the rag in the headset's axes too, so a test's fake hand can be put there.
                    hands::Xform eyes;
                    const m::Vec3 d = hands::WorldHead(eyes) ? m::Scale(m::Mul(m::Transpose(eyes.r), m::Sub(heldAt, flame)), kCmPerUnit) : m::Vec3{};
                    REX::INFO("throw: the lighter's flame {:.1f} cm from the rag ({:.1f} right, {:.1f} up, {:.1f} back){}", cm, d.x, d.y, d.z,
                        in.lit ? ": lit ([Throw] fLightReachCm)" : "");
                }
            }
        }

        Settings k;
        k.strength = s.throwStrength;
        k.minSpeed = s.throwMinSpeed;
        k.fullSpeed = s.throwFullSpeed;
        k.maxSpeed = s.throwMaxSpeed;
        k.pinReachCm = s.throwPinReachCm;
        k.pinPullCm = s.throwPinPullCm;
        k.minCookSeconds = s.throwMinCookSeconds;
        const Stage was = g_state.stage;
        const Step step = throwing::Update(g_state, in, k);
        auto* const headset = GetHeadset();
        const auto pulse = [&](int a_side, float a_scale) { if (s.throwHaptics && headset) headset->Haptic(a_side, s.throwHapticSeconds, s.throwHapticStrength * a_scale); };
        if (step.none && s.throwLog) REX::INFO("throw: reached behind the back with no throwable equipped");
        if (step.summon) {
            if (!Show(t, on)) { g_state = State{}; g_state.onWas = true; }
            else {
                g_heldForm = t.form;
                pulse(on, 1);
                REX::INFO("throw: '{}' taken from behind the back ({} left), fuse {:.2f} s{}", t.form->GetFullName(), CountOf(player, t.form), in.fuse,
                    pinless ? std::format("; no pin, armed: {}", pinless) : std::string{});
                if (LitFor(static_cast<RE::TESModel*>(t.form)->GetModel())) ShowLighter(off);   // [Throw] sLighterModel
            }
        }
        if (was == Stage::kHeld && g_state.stage == Stage::kPinning) { pulse(off, 0.5f); if (s.throwLog) REX::INFO("throw: the off-hand has the pin ({:.1f} cm)", in.offDistanceCm); }
        else if (was == Stage::kHeld && in.offGrip && !g_offDown && s.throwLog)
            REX::INFO("throw: the off-hand's grab {:.1f} cm from it, past [Throw] fPinReachCm {:.0f}", in.offDistanceCm, s.throwPinReachCm);
        if (step.pin) {
            pulse(off, 1);
            pulse(on, 0.5f);
            // [Throw] sLitModels: a molotov's rag is lit, with no pin to show or hear.
            if (LitFor(t.form ? static_cast<RE::TESModel*>(t.form)->GetModel() : nullptr)) Light(t);
            else {
                ShowPin(off);
                PlayPinSound();
            }
            REX::INFO("throw: the pin's out: cooking, {:.2f} s in the hand", step.budget);
        }
        if (step.tick) pulse(on, 0.4f);
        if (step.cancel) {
            Unshow();
            pulse(on, 0.5f);
            REX::INFO("throw: {}: put back", in.pinless ? "let go behind the back" : "let go with the pin in");
        }
        if (step.cancel) g_heldForm = nullptr;
        if (step.thrown) {
            // From where it's drawn in the hand, or the hand, or where the hand was last seen.
            m::Vec3 from;
            if (!HeldAt(on, from)) from = handOk ? hand.t : g_lastHand;
            m::Vec3 swing = m::Scale(m::Vec3{ step.velocity.x, step.velocity.y, step.velocity.z }, m::kUnitsPerMetre);
            // [Throw] bThrownAsObjects: a knife, a dart or a stick grenade leaves as a thing let go with [Grab] does: at its own middle's speed
            // over [Grab] fThrowSeconds, not the wrist's fastest frame, turning as the hand did.
            m::Vec3 spin;
            hands::Xform root;
            const bool object = s.throwAsObjects && handOk && g_held && FliesAsArrow(t);
            if (object) {
                {
                    std::scoped_lock box(g_heldBoxMutex);
                    root = hands::Compose(hand, g_heldBox.hold);
                }
                const m::Vec3 own = g_swing.Velocity(s.grabThrowSeconds);
                const float speed = std::min(m::Length(own) / m::kUnitsPerMetre, s.throwMaxSpeed);
                const float scale = throwing::Ease(speed, s.throwFullSpeed) * s.throwStrength;
                const m::Vec3 wrist = swing;
                swing = m::Scale(own, scale);
                if (const float most = s.throwMaxSpeed * m::kUnitsPerMetre; m::Length(swing) > most) swing = m::Scale(swing, most / m::Length(swing));
                const m::Vec3 turn = g_turn.Spin(s.grabThrowSeconds);
                const float rate = m::Length(turn);
                float across = 0;
                if (rate > 1e-4f) {
                    const m::Vec3 axis = m::Scale(turn, 1.0f / rate), out = m::Sub(from, hands::Apply(hand, { s.grabPalm, 0, 0 }));
                    across = m::Length(m::Sub(out, m::Scale(axis, m::Dot(out, axis)))) / m::kUnitsPerMetre;
                }
                spin = m::Scale(turn, higgs::ThrowSpinShare(rate, across, s.grabThrowSpinScale, s.grabThrowSpinMost));
                REX::INFO("throw: let go at {:.1f} m/s over {:.2f} s, times {:.2f}: ({:.0f} {:.0f} {:.0f}), turning at {:.1f} rad/s; the wrist's fastest frame had ({:.0f} {:.0f} {:.0f})",
                    speed, s.grabThrowSeconds, scale, swing.x, swing.y, swing.z, rate, wrist.x, wrist.y, wrist.z);
            }
            Unshow();
            g_heldForm = nullptr;
            const m::Vec3 run = s.throwFromPlayer ? g_run : m::Vec3{};
            const m::Vec3 v = m::Add(swing, run);
            if (s.throwLog && s.throwFromPlayer)
                REX::INFO("throw: the swing {:.0f} units a second after fStrength, the run {:.0f} added as it is ([Throw] bFromPlayer)", m::Length(swing), m::Length(run));
            FireNow(t, from, v, step.cooked, step.budget, step.cookedOff ? "cooked off in the hand" : m::Length(swing) > 0 ? "let go" : "let go slowly: dropped",
                object ? &root : nullptr, spin);
        }
        // The grips, each ours from its press to its let-go: the on-hand's if, as it was pressed, it was behind the back with one to take
        // (as Input saw it, last frame's claim) or it took one; the off-hand's if it was within reach of the pin or took it. While a
        // grip's up, its next press is claimed ahead, as Input reads the grips before this runs.
        const bool holding = g_state.stage != Stage::kIdle;
        g_active = holding;
        const bool onReady = in.atBack && in.free && in.have;
        const bool offReady = g_state.stage == Stage::kHeld && std::isfinite(in.offDistanceCm) && in.offDistanceCm <= s.throwPinReachCm;
        if (!in.onGrip) g_onLatched = false;
        else if (!g_onDown) g_onLatched = g_ownsOnGrip.load() || holding;
        if (!in.offGrip) g_offLatched = false;
        else if (!g_offDown) g_offLatched = g_ownsOffGrip.load() || g_state.stage == Stage::kPinning;
        g_onDown = in.onGrip;
        g_offDown = in.offGrip;
        g_ownsOnGrip = in.onGrip ? g_onLatched || holding : onReady;
        g_ownsOffGrip = in.offGrip ? g_offLatched : offReady;
    }

    void Install()
    {
        // The launch is hooked for throwing, and for [VATS] bFireCrit's critical shot (vats::Install comes first).
        if (!GetSettings().throwEnabled && !(GetSettings().testThrow[0] > 0) && !vats::CritWanted()) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("throw: the fire's launch call is only known for 1.11.240; no throwing by hand");
            return;
        }
        const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2198960 } }.address() + kLaunchCall;
        const auto target = REL::Relocation<std::uintptr_t>{ REL::ID{ 2236958 } }.address();
        if (!callsite::Is(site, target)) {
            REX::WARN("throw: the fire's launch call isn't where expected ({:#x} calls {:#x}, not {:#x}); no throwing by hand", site, callsite::Target(site), target);
            return;
        }
        static REL::THook<RE::ObjectRefHandle*(RE::ObjectRefHandle*, RE::ProjectileLaunchData*)> hook{ "TESObjectWEAP::Fire launch", REL::ID{ 2198960 }, kLaunchCall, &HookedLaunch };
        g_launchHook = &hook;
        hook.Init();
        REX::INFO("throw: the fire's launch hooked: {}", hook.Enable() ? "installed" : "FAILED");
        if (GetSettings().throwLog || GetSettings().throwAsObjects) {
            static REL::THookVFT<AddImpact_t> impact{ "GrenadeProjectile::AddImpact", REL::Offset{ RE::VTABLE::GrenadeProjectile[0].offset() }, 0xE4, &HookedImpact };
            g_impactHook = &impact;
            REX::INFO("throw: a thrown grenade's impacts {} ([Throw] bThrownAsObjects, bLog)", impact.Init() && impact.Enable() ? "watched" : "NOT watched: the hook failed");
        }
    }
}
