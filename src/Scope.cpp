#include "Scope.h"
#include "AimBlock.h"
#include "GameReticle.h"
#include "Forever.h"
#include "BoneTree.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "Hands.h"
#include "HandLogic.h"
#include "ScopeLogic.h"
#include "ShapeLogic.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string_view>
#include <vector>

// [Scope] step 1: what a scoped gun's scope is, logged once as the gun is drawn (bLog). Its shapes under sScopeNode, each as a box on the
// gun's frame, the ones whose names have a part of sLensShapes in them marked; and its magnification, from the instance (kHasScope and
// its zoom data, as the game's own scopes set them) and from each attached mod's properties (kFOVMult, 49, as See-Through Scopes sets
// it; kZoomData, 67; kCameraOffsetX to Z, 70 to 72: CommonLibF4's BGSMod::Property names).
// Step 2 (bRender): the eyepiece on the gun, found once a model (ScopeLogic.h's ChooseLens), and each frame where it's drawn, for
// Stereo.cpp's third render.
namespace ngvr::scope
{
    namespace
    {
        namespace m = math;
        using hands::Xform;

        // Does a_name have one of the comma-separated parts of a_list in it, whatever the case? A part starting with ! rules a name with
        // the rest in it out (sScreenShapes' !Warp: See-Through Scopes' ScreenWarp isn't the screen).
        bool NameHasPart(std::string_view a_name, std::string_view a_list)
        {
            const auto same = [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
            bool any = false;
            while (!a_list.empty()) {
                const auto comma = a_list.find(',');
                std::string_view part = a_list.substr(0, comma);
                a_list = comma == std::string_view::npos ? std::string_view{} : a_list.substr(comma + 1);
                while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
                while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
                const bool not_ = !part.empty() && part.front() == '!';
                if (not_) part.remove_prefix(1);
                if (part.empty() || std::search(a_name.begin(), a_name.end(), part.begin(), part.end(), same) == a_name.end()) continue;
                if (not_) return false;
                any = true;
            }
            return any;
        }

        Xform ChainTo(const RE::NiAVObject* a_node, const RE::NiAVObject* a_stop)
        {
            Xform chain;
            for (const RE::NiAVObject* n = a_node; n && n != a_stop; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            return chain;
        }

        // The first node (not a shape) called a_name under a_root: the All American's front sight is a shape called 'Sight' (kam3).
        RE::NiAVObject* FindNamedNode(RE::NiAVObject* a_root, std::string_view a_name, int a_depth = 0)
        {
            auto* const node = a_root && a_depth <= 40 ? a_root->IsNode() : nullptr;
            if (!node) return nullptr;
            if (node->name.c_str() && a_name == node->name.c_str()) return node;
            for (auto& child : node->children)
                if (auto* const found = FindNamedNode(child.get(), a_name, a_depth + 1)) return found;
            return nullptr;
        }

        // [Scope] sScopeNode: the first of its comma-separated names the gun's model has, and that name. Weaponsmith Extended 2's All
        // American hangs every scope on 'P-MarksmanScope', not the game's 'P-Scope' (kam3's tree): no scope was found, no picture drawn, and
        // its own soft lens shapes were what the eye saw, "a smeary effect" (the user's weapon test of 7 December, 22:59; kam1).
        RE::NiAVObject* FindScopeNode(RE::NiAVObject* a_root, std::string_view a_names, std::string_view* a_which = nullptr)
        {
            while (!a_names.empty()) {
                const auto comma = a_names.find(',');
                std::string_view name = a_names.substr(0, comma);
                a_names.remove_prefix(comma == std::string_view::npos ? a_names.size() : comma + 1);
                while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
                while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
                if (name.empty()) continue;
                if (auto* const found = FindNamedNode(a_root, name)) {
                    if (a_which) *a_which = name;
                    return found;
                }
            }
            return nullptr;
        }

        // A shape's points on a_frame's axes, as a box, and each point onto a_points too when it's given. Skinned shapes have none to read.
        shape::Box ShapeOnGun(RE::BSTriShape* a_shape, const RE::NiAVObject* a_frame, std::vector<m::Vec3>* a_points)
        {
            shape::Box box;
            auto* const rd = a_shape->skinInstance ? nullptr : static_cast<RE::BSGraphics::TriShape*>(a_shape->rendererData);
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            if (vb && vb->data && !vb->invalidCpuData) {
                const Xform to = ChainTo(a_shape, a_frame);
                shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, a_shape->numVertices, shape::LayoutOf(a_shape->vertexDesc.desc),
                    [&](const m::Vec3& a_p) {
                        const m::Vec3 p = hands::Apply(to, a_p);
                        box.Add(p);
                        if (a_points) a_points->push_back(p);
                    });
            }
            return box;
        }

        // Each shape under a_root, culled or not (See-Through Scopes keeps its see-through parts culled until the gun's graph aims), as a
        // box round its points on a_frame's axes.
        void LogShapes(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_lens, int& a_budget, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_budget <= 0) return;
            if (auto* const node = a_root->IsNode()) {
                REX::INFO("scope:   {:{}}node '{}' culled {}", "", a_depth * 2, node->name.c_str(), node->GetAppCulled());
                for (auto& child : node->children) LogShapes(child.get(), a_frame, a_lens, a_budget, a_depth + 1);
                return;
            }
            auto* const shape = a_root->IsTriShape();
            if (!shape) return;
            --a_budget;
            const shape::Box box = ShapeOnGun(shape, a_frame, nullptr);
            const bool lens = NameHasPart(shape->name.c_str() ? shape->name.c_str() : "", a_lens);
            if (box.Empty())
                REX::INFO("scope:   {:{}}shape '{}' culled {}{}: no points to read", "", a_depth * 2, shape->name.c_str(), shape->GetAppCulled(), lens ? ", a lens" : "");
            else
                REX::INFO("scope:   {:{}}shape '{}' culled {}{}: on the gun ({:.2f} {:.2f} {:.2f}) to ({:.2f} {:.2f} {:.2f}), middle ({:.2f} {:.2f} {:.2f})", "", a_depth * 2,
                    shape->name.c_str(), shape->GetAppCulled(), lens ? ", a lens" : "", box.lo.x, box.lo.y, box.lo.z, box.hi.x, box.hi.y, box.hi.z,
                    box.Centre().x, box.Centre().y, box.Centre().z);
        }

        // A shape's effect shader material, or null: the scopes' reticles are drawn by effect shaders.
        RE::BSEffectShaderMaterial* EffectMaterialOf(RE::BSTriShape* a_shape)
        {
            auto* const property = a_shape ? a_shape->properties[1].get() : nullptr;
            auto* const effect = property ? netimmerse_cast<RE::BSEffectShaderProperty*>(property) : nullptr;
            return effect ? static_cast<RE::BSEffectShaderMaterial*>(effect->material) : nullptr;
        }

        // [Scope] sReticleShapes: a texture the game didn't find is bound as its stand-in, the 1x1 'DefaultTexture_DiffuseMap', which
        // drawn in the picture was a square: black for the Crossbow's and the DKS-501's Combat Scopes, whose CSCrossbowReticle.dds and
        // CSHuntingRifleReticle.dds aren't installed (the user's weapon test of 8 December, F10 12:23:07 and 12:24:50; runs sdz3 and sdz4).
        // Such a shape still counts as one of the two kept, so no other shape takes its place; with none drawn, the crosshair is.
        bool StandIn(const RE::NiTexture* a_texture)
        {
            const char* const name = a_texture ? a_texture->name.c_str() : nullptr;
            return name && std::string_view(name).starts_with("DefaultTexture");
        }

        // [Scope] sReticleShapes: the shapes under a_root named with a part of a_list and drawn by an effect shader, each with its box on
        // a_frame's axes, in the model's order.
        void GatherReticles(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_list, std::vector<std::pair<RE::BSTriShape*, shape::Box>>& a_out,
            int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_out.size() >= 16) return;
            if (auto* const node = a_root->IsNode()) {
                for (auto& child : node->children) GatherReticles(child.get(), a_frame, a_list, a_out, a_depth + 1);
                return;
            }
            auto* const shape = a_root->IsTriShape();
            if (!shape || !NameHasPart(shape->name.c_str() ? shape->name.c_str() : "", a_list) || !EffectMaterialOf(shape)) return;
            const shape::Box box = ShapeOnGun(shape, a_frame, nullptr);
            if (!box.Empty()) a_out.emplace_back(shape, box);
        }

        // Every shape under a_root, culled or not, as a box on a_frame's axes with its lens mark, and all their points.
        void GatherShapes(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_lens, std::string_view a_screen, std::vector<ShapeBox>& a_boxes,
            std::vector<m::Vec3>& a_points, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_boxes.size() >= 200) return;
            if (auto* const node = a_root->IsNode()) {
                for (auto& child : node->children) GatherShapes(child.get(), a_frame, a_lens, a_screen, a_boxes, a_points, a_depth + 1);
                return;
            }
            auto* const shape = a_root->IsTriShape();
            if (!shape) return;
            const shape::Box box = ShapeOnGun(shape, a_frame, &a_points);
            const char* const name = shape->name.c_str() ? shape->name.c_str() : "";
            if (!box.Empty()) a_boxes.push_back({ box.lo, box.hi, NameHasPart(name, a_lens), !a_screen.empty() && NameHasPart(name, a_screen) });
        }

        struct Equipped
        {
            RE::TESObjectWEAP*               form = nullptr;
            RE::TESObjectWEAP::InstanceData* instance = nullptr;
        };

        Equipped EquippedGun(RE::PlayerCharacter* a_player)
        {
            const auto w = equipped::First(a_player);
            return { w.form, w.instance };
        }

        // The mods on a_gun's equipped stack, each as plugin|id.
        std::vector<std::string> EquippedModKeys(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)
        {
            std::vector<std::string> out;
            if (!a_player || !a_player->inventoryList || !a_gun) return out;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_gun) continue;
                int stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= 64; stack = stack->nextStack.get()) {
                    if (!stack->IsEquipped() || !stack->extra) continue;
                    if (auto* const mods = stack->extra->GetByType<RE::BGSObjectInstanceExtra>())
                        for (const auto& index : mods->GetIndexData())
                            if (auto* const mod = RE::TESForm::GetFormByID(index.objectID)) out.push_back(hands::FormKey(mod));
                    return out;
                }
            }
            return out;
        }

        // The gun's magnification as the instance has it, and as each mod attached to the equipped stack sets it.
        void LogMagnification(RE::PlayerCharacter* a_player, const Equipped& a_gun)
        {
            if (a_gun.instance) {
                const bool hasScope = a_gun.instance->flags.all(RE::WEAPON_FLAGS::kHasScope);
                if (auto* const zoom = a_gun.instance->zoomData)
                    REX::INFO("scope: the instance: has a scope {}; zoom data {:08X}, field of view times {:.3f}, overlay {}, camera offset ({:.2f} {:.2f} {:.2f}), image-space modifier {:08X} '{}'", hasScope,
                        zoom->GetFormID(), zoom->zoomData.fovMult, zoom->zoomData.overlay, zoom->zoomData.cameraOffset.x, zoom->zoomData.cameraOffset.y, zoom->zoomData.cameraOffset.z,
                        zoom->isMod ? zoom->isMod->GetFormID() : 0, zoom->isMod ? zoom->isMod->formEditorID.c_str() : "");
                else
                    REX::INFO("scope: the instance: has a scope {}; no zoom data", hasScope);
            }
            if (!a_player->inventoryList || !a_gun.form) return;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_gun.form) continue;
                int stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= 64; stack = stack->nextStack.get()) {
                    if (!stack->IsEquipped() || !stack->extra) continue;
                    auto* const mods = stack->extra->GetByType<RE::BGSObjectInstanceExtra>();
                    if (!mods) { REX::INFO("scope: the equipped stack has no mods"); return; }
                    for (const auto& index : mods->GetIndexData()) {
                        auto* const mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(index.objectID);
                        if (!mod) continue;
                        RE::BGSMod::Attachment::Mod::Data data{};
                        mod->GetData(data);
                        std::string props;
                        for (std::uint32_t i = 0; i < data.propertyModCount && data.propertyMods; ++i) {
                            const auto& p = data.propertyMods[i];
                            const std::uint32_t target = p.target;
                            if (target == 48 || target == 49 || target == 67 || (target >= 70 && target <= 72)) {
                                if (target == 67)
                                    props += std::format(" {}=form {:08X}", target, p.data.form ? p.data.form->GetFormID() : 0);
                                else
                                    props += std::format(" {}=({:.3f}, {:.3f} / int {}) op {}", target, p.data.mm.min.f, p.data.mm.max.f, p.data.mm.min.i, static_cast<int>(p.op));
                            }
                        }
                        REX::INFO("scope: mod {:08X} '{}':{}", index.objectID, RE::TESFullName::GetFullName(*mod), props.empty() ? " no scope properties" : props);
                    }
                    return;
                }
            }
        }

        void LogScope(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)
        {
            const auto& s = GetSettings();
            static RE::NiPointer<RE::NiAVObject>& s_logged = Forever<RE::NiPointer<RE::NiAVObject>>();
            if (a_held == s_logged.get()) return;
            std::string_view which;
            auto* const scope = FindScopeNode(a_held, s.scopeNode, &which);
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!scope || !player) {
                s_logged = a_held;
                REX::INFO("scope: '{}' has none of '{}'", a_held->name.c_str(), s.scopeNode);
                return;
            }
            // The model's put together over a few frames: wait until the scope has something under it.
            auto* const node = scope->IsNode();
            if (!node || node->children.empty()) return;
            s_logged = a_held;
            const Xform onGun = ChainTo(scope, a_weaponNode);
            REX::INFO("scope: '{}' has '{}' at ({:.2f} {:.2f} {:.2f}) on the gun", a_held->name.c_str(), which, onGun.t.x, onGun.t.y, onGun.t.z);
            int budget = 60;
            LogShapes(scope, a_weaponNode, s.scopeLensShapes, budget);
            LogMagnification(player, EquippedGun(player));
        }

        // The drawn gun's eyepiece on its frame and its magnification, worked out once a model.
        struct Found
        {
            RE::NiPointer<RE::NiAVObject> held;   // held, so another gun's model can't come at its address and keep this one's lens
            bool            done = false;
            Lens            lens;
            float           magnification = 0;
            bool            nightVision = false;
            int             emptyFrames = 0;   // frames with no scope node while sEyepieces gives an eyepiece (its wait)
            int             stillFrames = 0;   // [Scope] bMeasureWhenStill: frames the scope has held still on the gun, and of the wait
            int             waitFrames = 0;
            Xform           lastChain;
            bool            chainKnown = false;
            bool            waitSaid = false;
            int             overlay = -1;   // [Scope] bGameReticle: the zoom data's overlay, for an instance with kHasScope (the flat game's ScopeMenu)
            bool            projects = false;   // [Scope] fReflexReticleUnits: its own reticle out where you aim, a reflex sight's
            // [Scope] sReticleShapes: the scope's own reticle shapes, held, and where each is from the eyepiece; the furthest first.
            struct OwnReticle
            {
                RE::NiPointer<RE::BSTriShape> shape;
                ReticleShape                  at;
            };
            std::vector<OwnReticle> reticles;
        };
        Found& g_found = Forever<Found>();
        // [Scope] sHideNodes with no scope picture (bRender and bLogAim off): the drawn gun's model whose listed parts are hidden.
        struct Hidden
        {
            RE::NiPointer<RE::NiAVObject> held;
            bool            done = false;
            int             emptyFrames = 0;
        };
        Hidden& g_hidden = Forever<Hidden>();
        View g_view;
        bool g_viewValid = false;

        // [Debug] bLogAim's copy of the eyepiece, for the game's thread as it fires.
        std::mutex g_eyeMutex;
        bool       g_eyeKnown = false;
        m::Vec3    g_eyeOnGun;
        void PublishEye(bool a_known, const m::Vec3& a_onGun = {})
        {
            std::scoped_lock l(g_eyeMutex);
            g_eyeKnown = a_known;
            g_eyeOnGun = a_onGun;
        }

        // [Scope] sHideNodes: each object under a_root named in a_names is culled; how many.
        int CullNamed(RE::NiAVObject* a_root, const std::vector<std::string>& a_names, int a_depth = 0)
        {
            if (!a_root || a_depth > 16) return 0;
            int culled = 0;
            const char* const name = a_root->name.c_str();
            if (name && std::ranges::find(a_names, std::string_view(name)) != a_names.end()) {
                a_root->SetAppCulled(true);
                ++culled;
            }
            if (auto* const node = a_root->IsNode())
                for (auto& child : node->children) culled += CullNamed(child.get(), a_names, a_depth + 1);
            return culled;
        }

        // [Scope] sHideNodes: the parts listed for the equipped gun's mods, culled under the scope's node.
        void HideListed(RE::NiAVObject* a_scope, RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)
        {
            const auto& list = GetSettings().scopeHideNodes;
            if (list.empty() || !a_scope || !a_player || !a_gun) return;
            std::vector<std::string> names;
            std::string mods;
            for (const std::string& key : EquippedModKeys(a_player, a_gun))
                if (HiddenNodesOf(list, key, names)) mods += (mods.empty() ? "" : ", ") + key;
            if (names.empty()) return;
            const int culled = CullNamed(a_scope, names);
            REX::INFO("scope: {} of the scope's parts not drawn, for mod {} ([Scope] sHideNodes)", culled, mods);
        }

        // [Scope] sEyepieces: whether it gives an eyepiece for one of the equipped gun's mods.
        bool EyepieceGiven(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)
        {
            const auto& list = GetSettings().scopeEyepieces;
            if (list.empty() || !a_player || !a_gun) return false;
            m::Vec3 middle;
            float radius = 0;
            for (const std::string& key : EquippedModKeys(a_player, a_gun))
                if (EyepieceOf(list, key, middle, radius)) return true;
            return false;
        }

        // [Scope] sHideNodes with no scope picture: Find never runs, but the parts are drawn wrong flat too (the MK14 magnifier's dark disc,
        // mkf1), so they're hidden all the same, under the scope node once it's put together, or the gun's own after 30 frames with none.
        void HideOnly(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)
        {
            const auto& s = GetSettings();
            if (s.scopeHideNodes.empty()) return;
            if (g_hidden.held.get() != a_held) { g_hidden = {}; g_hidden.held.reset(a_held); }
            if (g_hidden.done) return;
            RE::NiAVObject* scope = FindScopeNode(a_held, s.scopeNode);
            RE::NiNode* const node = scope ? scope->IsNode() : nullptr;
            if (node && node->children.empty()) return;   // still being put together
            if (!node && ++g_hidden.emptyFrames < 30) return;
            g_hidden.done = true;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            HideListed(node ? scope : a_weaponNode, player, player ? EquippedGun(player).form : nullptr);
        }

        void Find(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)
        {
            const auto& s = GetSettings();
            if (g_found.held.get() != a_held) { g_found = {}; g_found.held.reset(a_held); }
            if (g_found.done) return;
            RE::NiAVObject* scope = FindScopeNode(a_held, s.scopeNode);
            RE::NiNode* node = scope ? scope->IsNode() : nullptr;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const Equipped gun = player ? EquippedGun(player) : Equipped{};
            if (node && node->children.empty()) return;   // still being put together
            // With no sScopeNode at all, sEyepieces may still give the eyepiece for one of the gun's mods: Weaponsmith Extended 2's M82a3
            // AMR has its scope in its receiver's own model and its scope mods none, so the game makes no P-Scope (m8t1) and no picture was
            // ever drawn (the user's weapon test of 8 December, F10 15:31:37: "no scope picture"). Its eyepiece is then on the gun's own
            // node, after 30 frames, in case a scope node is still to come.
            const bool given = !node && EyepieceGiven(player, gun.form);
            if (given && ++g_found.emptyFrames < 30) return;
            // [Scope] bMeasureWhenStill: measured with the game running, the gun drawn and not being drawn, and the scope still on the gun
            // kStillFrames frames, waiting kWaitFrames of the game running at most. The Pipe Grenade Launcher's scope rides its barrel, which
            // swings out 100 degrees to load; as the Pip-Boy closed it was measured swung part way, its eyepiece at (3.29 -2.24 8.25) on the
            // gun for (0 4.63 7.09), and the picture went (the user's weapon test of 8 December, F10 18:51:52).
            if (s.scopeMeasureWhenStill && node) {
                constexpr int kStillFrames = 6, kWaitFrames = 135;
                auto* const ui = RE::UI::GetSingleton();
                const bool paused = !ui || ui->GameIsPaused();
                if (!paused && ++g_found.waitFrames <= kWaitFrames) {
                    const auto state = player ? player->weaponState : RE::WEAPON_STATE::kSheathed;
                    bool moving = (state != RE::WEAPON_STATE::kSheathed && state != RE::WEAPON_STATE::kDrawn) || aimblock::Drawing();
                    const Xform chain = ChainTo(node, a_weaponNode);
                    if (g_found.chainKnown) {
                        float off = m::Length(m::Sub(chain.t, g_found.lastChain.t));
                        for (int r = 0; r < 3; ++r) off += m::Length(m::Sub(m::Column(chain.r, r), m::Column(g_found.lastChain.r, r)));
                        if (off > 0.01f) moving = true;
                    }
                    g_found.lastChain = chain;
                    g_found.chainKnown = true;
                    g_found.stillFrames = moving ? 0 : g_found.stillFrames + 1;
                    if (g_found.stillFrames < kStillFrames) {
                        if (!g_found.waitSaid && moving) {
                            g_found.waitSaid = true;
                            REX::INFO("scope: '{}': waiting to measure until the scope's still on the gun (weapon state {}) ([Scope] bMeasureWhenStill)", a_held->name.c_str(),
                                static_cast<int>(state));
                        }
                        return;
                    }
                    if (g_found.waitSaid) REX::INFO("scope: '{}': still after {} frames", a_held->name.c_str(), g_found.waitFrames);
                } else if (paused) {
                    g_found.stillFrames = 0;
                    return;
                }
            }
            if (given && a_weaponNode) {
                scope = a_weaponNode;
                node = a_weaponNode->IsNode();
                REX::INFO("scope: '{}' has no scope node, but sEyepieces gives its eyepiece: on the gun's own node", a_held->name.c_str());
            }
            g_found.done = true;
            HideListed(scope, player, gun.form);
            if (gun.instance && gun.instance->zoomData) {
                g_found.magnification = gun.instance->zoomData->zoomData.fovMult;
                if (gun.instance->flags.all(RE::WEAPON_FLAGS::kHasScope)) g_found.overlay = static_cast<int>(gun.instance->zoomData->zoomData.overlay);
                // [Scope] bNightVision: the zoom data's image-space modifier, by its editor ID or its form ID in hex.
                if (auto* const mod = gun.instance->zoomData->isMod; mod && s.scopeNightVision) {
                    const std::string names = std::format("{} {:08X}", mod->formEditorID.c_str(), mod->GetFormID());
                    g_found.nightVision = NameHasPart(names, s.scopeNightVisionModifiers);
                    REX::INFO("scope: the zoom data's image-space modifier {}: {}", names, g_found.nightVision ? "night vision" : "not night vision");
                }
            }
            if (!node) return;
            std::vector<ShapeBox> boxes;
            std::vector<m::Vec3> points;
            GatherShapes(scope, a_weaponNode, s.scopeLensShapes, s.scopeScreenShapes, boxes, points);
            g_found.lens = ChooseLens(boxes, points, TubeFit{ .on = s.scopeFitTube }, 1.0f, 0.5f, 0.75f, s.scopeLensWindowAspect);
            // [Scope] bLensRearFace: a lens shape's picture on its back, not in its middle. With bEyepieceDepth the picture is hidden where
            // the eye's depth has something nearer than it, and a lens that bulges back toward the eye was nearer at its middle: the Combat
            // Scope (2.5x)'s showed its own glass as a disc in the middle of the picture (the user's weapon test of 27 November, the Combat
            // Shotgun and the Deliverer, F10 23:26:33).
            if (s.scopeLensRearFace && g_found.lens.byName && g_found.lens.rearY < g_found.lens.middle.y) {
                REX::INFO("scope: the lens shape's picture on its back, {:.2f} behind its middle ([Scope] bLensRearFace)", g_found.lens.middle.y - g_found.lens.rearY);
                g_found.lens.middle.y = g_found.lens.rearY;
            }
            // [Scope] sEyepieces: the eyepiece given for one of the gun's mods, over the one found.
            if (!s.scopeEyepieces.empty())
                for (const std::string& key : EquippedModKeys(player, gun.form)) {
                    m::Vec3 middle;
                    float radius = 0, halfHeight = 0;
                    if (!EyepieceOf(s.scopeEyepieces, key, middle, radius, &halfHeight)) continue;
                    const Xform onGun = ChainTo(scope, a_weaponNode);
                    const m::Vec3 at = hands::Apply(onGun, middle);
                    const Lens& found = g_found.lens;
                    REX::INFO("scope: the eyepiece for mod {} from [Scope] sEyepieces: ({:.2f} {:.2f} {:.2f}) on its node, ({:.2f} {:.2f} {:.2f}) on the gun, radius {:.2f}; "
                        "the one found {} at ({:.2f} {:.2f} {:.2f}), radius {:.2f}", key, middle.x, middle.y, middle.z, at.x, at.y, at.z, radius,
                        found.found ? "was" : "would have been", found.middle.x, found.middle.y, found.middle.z, found.radius);
                    Lens set;
                    set.found = true;
                    set.bySetting = true;
                    set.middle = at;
                    const float scale = m::Length(m::Sub(hands::Apply(onGun, m::Add(middle, m::Vec3{ 1, 0, 0 })), at));
                    set.radius = radius * scale;
                    // Five numbers: a window, the picture filling its rectangle (Weaponsmith Extended 2's Holo Sight).
                    if (halfHeight > 0) {
                        set.window = true;
                        set.halfWidth = set.radius;
                        set.halfHeight = halfHeight * scale;
                        REX::INFO("scope: a window {:.2f} wide and {:.2f} high on the gun, the picture filling it with no field stop", 2 * set.halfWidth, 2 * set.halfHeight);
                    }
                    g_found.lens = set;
                    break;
                }
            const auto& l = g_found.lens;
            if (l.byTube)
                REX::INFO("scope: the back of the scope's box, at ({:.2f} {:.2f} {:.2f}) radius {:.2f}, had points {} ways round of 16, so the tube's ring is the eyepiece ([Scope] bFitTube)",
                    l.rearRing.x, l.rearRing.y, l.rearRing.z, l.rearRadius, l.ringWays);
            REX::INFO("scope: '{}': {} shapes, {} points; the eyepiece {} at ({:.2f} {:.2f} {:.2f}) on the gun, radius {:.2f}; magnification {:.2f}{}", a_held->name.c_str(),
                boxes.size(), points.size(), !l.found ? "not found" : l.bySetting ? "from sEyepieces" : l.byScreen ? "a recon screen (sScreenShapes)" : l.byLongLens ? "a long lens shape's back" : l.byName ? "a lens shape" : l.byTube ? "the tube's ring" : l.byDisc ? "a thin round shape" : "the back of the scope", l.middle.x, l.middle.y, l.middle.z, l.radius,
                g_found.magnification, g_found.magnification < s.scopeMinMagnification ? ", too little for a picture" : "");
            if (l.byScreen) REX::INFO("scope: the screen {:.2f} wide and {:.2f} high on the gun", 2 * l.halfWidth, 2 * l.halfHeight);
            if (l.window && !l.bySetting)
                REX::INFO("scope: the glass is a window {:.2f} wide and {:.2f} high on the gun, the picture filling it ([Scope] fLensWindowAspect)", 2 * l.halfWidth, 2 * l.halfHeight);
            if (l.byLongLens || l.byDisc)
                REX::INFO("scope: the back of the scope's box, at ({:.2f} {:.2f} {:.2f}) radius {:.2f}, had points {} ways round of 16, so {} is the eyepiece ([Scope] bFitTube)",
                    l.rearRing.x, l.rearRing.y, l.rearRing.z, l.rearRadius, l.ringWays, l.byLongLens ? "the long lens shape's back" : "the thin round shape, with no tube's ring,");
            else if (l.ringWays >= 0 && !l.byTube && !l.bySetting)
                REX::INFO("scope: the back of the scope's box had points {} ways round of 16, {} ([Scope] bFitTube)", l.ringWays,
                    l.ringWays >= TubeFit{}.keepWays ? "so it's kept" : "too few, but no tube's ring was found there, so it's kept");
            // [Scope] sReticleShapes: the scope's own reticle, drawn in the picture where the scope points in place of NGVR's crosshair.
            if (!l.found || l.byScreen || s.scopeReticleShapes.empty()) return;
            std::vector<std::pair<RE::BSTriShape*, shape::Box>> shapes;
            GatherReticles(scope, a_weaponNode, s.scopeReticleShapes, shapes);
            std::vector<float> aheads;
            for (const auto& [shape, box] : shapes) {
                ReticleShape at;
                auto* const material = EffectMaterialOf(shape);
                auto* const texture = material ? material->baseTexture.get() : nullptr;
                const char* const path = material && material->sourceTexturePath.c_str() ? material->sourceTexturePath.c_str() : "";
                if (!ReticleFrom({ box.lo, box.hi }, l.middle, at)) {
                    REX::INFO("scope: '{}' ('{}') isn't a flat square facing back in front of the eyepiece: left out ([Scope] sReticleShapes)", shape->name.c_str(), path);
                    continue;
                }
                const bool kept = g_found.reticles.size() < 2;
                REX::INFO("scope: the scope's own reticle '{}', '{}', {:.2f} by {:.2f}, {:.2f} in front of the eyepiece; colour ({:.2f} {:.2f} {:.2f} {:.2f}) times {:.2f}; "
                          "the texture {}{} ([Scope] sReticleShapes)", shape->name.c_str(), path, 2 * at.halfX, 2 * at.halfY, at.ahead, material->baseColor.r, material->baseColor.g,
                    material->baseColor.b, material->baseColor.a, material->baseColorScale, StandIn(texture) ? "the game's stand-in for a file it didn't find, not drawn" :
                    texture && texture->rendererTexture ? "loaded" : "NOT loaded yet",
                    kept ? "" : "; a third: left out");
                if (kept) g_found.reticles.push_back({ RE::NiPointer<RE::BSTriShape>(shape), at });
                aheads.push_back(at.ahead);
            }
            // [Scope] fReflexReticleUnits: a reticle out where you aim is a reflex sight's: no picture.
            g_found.projects = ProjectsReticle(aheads, s.scopeReflexReticleUnits);
            if (g_found.projects && g_found.magnification >= s.scopeMinMagnification)
                REX::INFO("scope: its own reticle is more than {:.0f} units in front of the glass, a reflex sight's: no picture, though it magnifies {:.2f} ([Scope] fReflexReticleUnits)",
                    s.scopeReflexReticleUnits, g_found.magnification);
            std::sort(g_found.reticles.begin(), g_found.reticles.end(), [](const auto& a, const auto& b) { return a.at.ahead > b.at.ahead; });
        }
    }

    void Update(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)
    {
        const auto& s = GetSettings();
        g_viewValid = false;
        // [Scope] bGameReticle: the overlay frame this scope's picture wants, asked of the reticle menu however Update ends.
        int gameFrame = -1;
        struct Ask { int& frame; ~Ask() { gamereticle::Want(frame); } } ask{ gameFrame };
        if (!a_held || !a_weaponNode) {
            g_found = {};
            PublishEye(false);
            return;
        }
        if (s.scopeLog) LogScope(a_held, a_weaponNode);
        if (!s.scopeRender && !s.logAim) { HideOnly(a_held, a_weaponNode); return; }
        Find(a_held, a_weaponNode);
        const auto& l = g_found.lens;
        PublishEye(l.found, l.middle);
        if (!s.scopeRender) return;
        if (!l.found || g_found.magnification < s.scopeMinMagnification || g_found.projects) return;
        // The gun's frame as it's drawn now: the eyepiece, and the barrel's way and the gun's up from it, whatever the frame's scale.
        const Xform gun = hands::ToXform(a_weaponNode->world);
        const m::Vec3 at = hands::Apply(gun, l.middle);
        g_view.at = at;
        g_view.forward = m::Normalized(m::Sub(hands::Apply(gun, m::Add(l.middle, m::Vec3{ 0, 1, 0 })), at));
        g_view.up = m::Normalized(m::Sub(hands::Apply(gun, m::Add(l.middle, m::Vec3{ 0, 0, 1 })), at));
        const float scale = m::Length(m::Sub(hands::Apply(gun, m::Add(l.middle, m::Vec3{ 1, 0, 0 })), at));
        g_view.radius = l.radius * scale;
        g_view.screen = l.byScreen;
        g_view.halfWidth = l.halfWidth * scale;
        g_view.halfHeight = l.halfHeight * scale;
        g_view.tanHalf = l.byScreen ? ScreenTanHalf(g_view.halfWidth, g_view.halfHeight, s.scopeScreenEyeCm * 0.7f, g_found.magnification)   // 0.7 units a centimetre
                                    : PictureTanHalf(s.scopeFieldDegrees, g_found.magnification);
        g_view.nightVision = g_found.nightVision;
        g_view.window = l.window;
        // [Scope] bGameReticle: a scope with kHasScope, which the flat game draws through ScopeMenu, takes that overlay's frame as its
        // reticle, before any shape of its own: the flat game culls the gun while ScopeMenu is up, so such a shape is never seen there.
        // A round eyepiece only: a window's sight or a recon screen keeps its own.
        if (s.scopeGameReticle && s.scopeDraw && g_found.overlay >= 0 && !l.byScreen && !l.window)   // [Scope] bDraw: else no picture to put it in
            gameFrame = s.scopeGameReticleFrame >= 0 ? s.scopeGameReticleFrame : g_found.overlay;
        g_view.gameFrame = gameFrame;
        // [Scope] sReticleShapes: each of the scope's own reticle shapes whose texture the game has loaded, read each frame (a material can
        // be given another texture).
        g_view.reticleCount = 0;
        for (const auto& r : g_found.reticles) {
            auto* const material = EffectMaterialOf(r.shape.get());
            auto* const texture = material ? material->baseTexture.get() : nullptr;
            auto* const renderer = texture ? texture->rendererTexture : nullptr;
            auto* const view = renderer ? reinterpret_cast<ID3D11ShaderResourceView*>(renderer->srView) : nullptr;
            if (!view || StandIn(texture) || g_view.reticleCount >= 2) continue;
            auto& o = g_view.reticles[g_view.reticleCount++];
            o.texture = view;
            o.halfX = r.at.halfX * scale;
            o.halfY = r.at.halfY * scale;
            o.ahead = r.at.ahead * scale;
            const float k = material->baseColorScale;
            o.colour[0] = material->baseColor.r * k;
            o.colour[1] = material->baseColor.g * k;
            o.colour[2] = material->baseColor.b * k;
            o.colour[3] = material->baseColor.a;
        }
        g_viewValid = true;
    }

    bool ViewThisFrame(View& a_out)
    {
        if (!g_viewValid) return false;
        a_out = g_view;
        g_viewValid = false;   // a frame the hands aren't placed, Update isn't called: no picture then, rather than the last one's
        return true;
    }

    bool EyepieceOnGun(m::Vec3& a_out)
    {
        std::scoped_lock l(g_eyeMutex);
        if (!g_eyeKnown) return false;
        a_out = g_eyeOnGun;
        return true;
    }

    namespace
    {
        std::atomic<std::int64_t> g_lookedMs{ -1000000 };
        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // Actor.IsInIronSights as the game's native has it (0x141107a80 in 1.11.240: the gun state, bits 14 to 17 of the word at +0x134,
        // is 6, sighted, or 8, firing sighted), and also true for the player while an eye looks through NGVR's scope.
        bool IsInIronSights(RE::Actor& a_self)
        {
            const auto state = a_self.gunState;
            if (state == RE::GUN_STATE::kSighted || state == RE::GUN_STATE::kFireSighted) return true;
            if (&a_self != RE::PlayerCharacter::GetSingleton() || !LookedThrough()) return false;
            static std::atomic<bool> s_said{ false };
            if (!s_said.exchange(true)) REX::INFO("scope: a script asked if the player is in iron sights while an eye looks through the scope: yes ([Scope] bSightedForScripts)");
            return true;
        }
    }

    std::vector<std::string> ModKeysOf(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun) { return EquippedModKeys(a_player, a_gun); }

    void NoteLookedThrough() { g_lookedMs.store(NowMs(), std::memory_order_relaxed); }

    bool LookedThrough() { return NowMs() - g_lookedMs.load(std::memory_order_relaxed) < 250; }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) return false;
        a_vm->BindNativeMethod("Actor"sv, "IsInIronSights"sv, IsInIronSights, true);
        REX::INFO("scope: Actor.IsInIronSights bound to NGVR's, true for the player while an eye looks through the scope ([Scope] bSightedForScripts)");
        return true;
    }
}
