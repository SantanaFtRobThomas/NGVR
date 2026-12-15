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

namespace ngvr::scope
{
    namespace
    {
        namespace m = math;
        using hands::Xform;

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

        // nodes only: the All American's front sight is a shape called 'Sight'
        RE::NiAVObject* FindNamedNode(RE::NiAVObject* a_root, std::string_view a_name, int a_depth = 0)
        {
            auto* const node = a_root && a_depth <= 40 ? a_root->IsNode() : nullptr;
            if (!node) return nullptr;
            if (node->name.c_str() && a_name == node->name.c_str()) return node;
            for (auto& child : node->children)
                if (auto* const found = FindNamedNode(child.get(), a_name, a_depth + 1)) return found;
            return nullptr;
        }

        // a list, since Weaponsmith Extended 2's All American hangs every scope on 'P-MarksmanScope', not the game's 'P-Scope'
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

        // skinned shapes have no points to read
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

        // culled ones too: See-Through Scopes keeps its see-through parts culled until the gun's graph aims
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

        // the scopes' reticles are drawn by effect shaders
        RE::BSEffectShaderMaterial* EffectMaterialOf(RE::BSTriShape* a_shape)
        {
            auto* const property = a_shape ? a_shape->properties[1].get() : nullptr;
            auto* const effect = property ? netimmerse_cast<RE::BSEffectShaderProperty*>(property) : nullptr;
            return effect ? static_cast<RE::BSEffectShaderMaterial*>(effect->material) : nullptr;
        }

        // a missing texture is bound as the game's 1x1 'DefaultTexture_DiffuseMap', drawn in the picture as a black square
        bool StandIn(const RE::NiTexture* a_texture)
        {
            const char* const name = a_texture ? a_texture->name.c_str() : nullptr;
            return name && std::string_view(name).starts_with("DefaultTexture");
        }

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

        void LogMagnification(RE::PlayerCharacter* a_player, const equipped::Weapon& a_gun)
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
            // the model's put together over a few frames, so wait until the scope has something under it
            auto* const node = scope->IsNode();
            if (!node || node->children.empty()) return;
            s_logged = a_held;
            const Xform onGun = ChainTo(scope, a_weaponNode);
            REX::INFO("scope: '{}' has '{}' at ({:.2f} {:.2f} {:.2f}) on the gun", a_held->name.c_str(), which, onGun.t.x, onGun.t.y, onGun.t.z);
            int budget = 60;
            LogShapes(scope, a_weaponNode, s.scopeLensShapes, budget);
            LogMagnification(player, equipped::First(player));
        }

        struct Found
        {
            RE::NiPointer<RE::NiAVObject> held;   // a reference, so another gun's model can't come at its address and keep this one's lens
            bool            done = false;
            Lens            lens;
            float           magnification = 0;
            bool            nightVision = false;
            int             emptyFrames = 0;
            int             stillFrames = 0;
            int             waitFrames = 0;
            Xform           lastChain;
            bool            chainKnown = false;
            bool            waitSaid = false;
            int             overlay = -1;
            bool            projects = false;
            struct OwnReticle
            {
                RE::NiPointer<RE::BSTriShape> shape;
                ReticleShape                  at;
            };
            std::vector<OwnReticle> reticles;
        };
        Found& g_found = Forever<Found>();
        struct Hidden
        {
            RE::NiPointer<RE::NiAVObject> held;
            bool            done = false;
            int             emptyFrames = 0;
        };
        Hidden& g_hidden = Forever<Hidden>();
        View g_view;
        bool g_viewValid = false;

        // read on the game's thread as it fires ([Debug] bLogAim)
        std::mutex g_eyeMutex;
        bool       g_eyeKnown = false;
        m::Vec3    g_eyeOnGun;
        void PublishEye(bool a_known, const m::Vec3& a_onGun = {})
        {
            std::scoped_lock l(g_eyeMutex);
            g_eyeKnown = a_known;
            g_eyeOnGun = a_onGun;
        }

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

        // with no picture Find never runs, but the listed parts draw wrong flat too (the MK14 magnifier's dark disc)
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
            HideListed(node ? scope : a_weaponNode, player, equipped::First(player).form);
        }

        void Find(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)
        {
            const auto& s = GetSettings();
            if (g_found.held.get() != a_held) { g_found = {}; g_found.held.reset(a_held); }
            if (g_found.done) return;
            RE::NiAVObject* scope = FindScopeNode(a_held, s.scopeNode);
            RE::NiNode* node = scope ? scope->IsNode() : nullptr;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const equipped::Weapon gun = equipped::First(player);
            if (node && node->children.empty()) return;   // still being put together
            // the M82a3 AMR (Weaponsmith Extended 2) has no scope node, so wait 30 frames in case one's still to come
            const bool given = !node && EyepieceGiven(player, gun.form);
            if (given && ++g_found.emptyFrames < 30) return;
            // the Pipe Grenade Launcher's scope rides its swinging barrel; measured mid-swing as the Pip-Boy closed, the picture went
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
            // with bEyepieceDepth a lens bulging toward the eye hid the picture's middle behind its own glass (Combat Scope)
            if (s.scopeLensRearFace && g_found.lens.byName && g_found.lens.rearY < g_found.lens.middle.y) {
                REX::INFO("scope: the lens shape's picture on its back, {:.2f} behind its middle ([Scope] bLensRearFace)", g_found.lens.middle.y - g_found.lens.rearY);
                g_found.lens.middle.y = g_found.lens.rearY;
            }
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
            // a reticle out where you aim is a reflex sight's: no picture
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
        // the reticle menu is asked however Update ends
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
        // the flat game culls the gun while ScopeMenu is up, so a kHasScope scope's own shapes are never seen
        if (s.scopeGameReticle && s.scopeDraw && g_found.overlay >= 0 && !l.byScreen && !l.window)   // [Scope] bDraw: else no picture to put it in
            gameFrame = s.scopeGameReticleFrame >= 0 ? s.scopeGameReticleFrame : g_found.overlay;
        g_view.gameFrame = gameFrame;
        // read each frame, as a material can be given another texture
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

        // the game's native at 0x141107a80 in 1.11.240 tests gunState (bits 14 to 17 at +0x134) for 6 or 8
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
