# Comments from src/Scope.cpp

Every comment taken out of `src/Scope.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 19**, before `namespace ngvr::scope`:

[Scope] step 1: what a scoped gun's scope is, logged once as the gun is drawn (bLog). Its shapes under sScopeNode, each as a box on the
gun's frame, the ones whose names have a part of sLensShapes in them marked; and its magnification, from the instance (kHasScope and
its zoom data, as the game's own scopes set them) and from each attached mod's properties (kFOVMult, 49, as See-Through Scopes sets
it; kZoomData, 67; kCameraOffsetX to Z, 70 to 72: CommonLibF4's BGSMod::Property names).
Step 2 (bRender): the eyepiece on the gun, found once a model (ScopeLogic.h's ChooseLens), and each frame where it's drawn, for
Stereo.cpp's third render.

**Line 32**, before `bool NameHasPart(std::string_view a_name, std::string_view a_list)`:

Does a_name have one of the comma-separated parts of a_list in it, whatever the case? A part starting with ! rules a name with
the rest in it out (sScreenShapes' !Warp: See-Through Scopes' ScreenWarp isn't the screen).

**Line 60**, before `RE::NiAVObject* FindNamedNode(RE::NiAVObject* a_root, std::string_view a_name, int a_depth = 0)`:

The first node (not a shape) called a_name under a_root: the All American's front sight is a shape called 'Sight' (kam3).

**Line 71**, before `RE::NiAVObject* FindScopeNode(RE::NiAVObject* a_root, std::string_view a_names, std::string_view* a_which = nullptr)`:

[Scope] sScopeNode: the first of its comma-separated names the gun's model has, and that name. Weaponsmith Extended 2's All
American hangs every scope on 'P-MarksmanScope', not the game's 'P-Scope' (kam3's tree): no scope was found, no picture drawn, and
its own soft lens shapes were what the eye saw, "a smeary effect" (the user's weapon test of 7 December, 22:59; kam1).

**Line 91**, before `shape::Box ShapeOnGun(RE::BSTriShape* a_shape, const RE::NiAVObject* a_frame, std::vector<m::Vec3>* a_points)`:

A shape's points on a_frame's axes, as a box, and each point onto a_points too when it's given. Skinned shapes have none to read.

**Line 109**, before `void LogShapes(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_lens, int& a_budget, int a_depth = 0)`:

Each shape under a_root, culled or not (See-Through Scopes keeps its see-through parts culled until the gun's graph aims), as a
box round its points on a_frame's axes.

**Line 132**, before `RE::BSEffectShaderMaterial* EffectMaterialOf(RE::BSTriShape* a_shape)`:

A shape's effect shader material, or null: the scopes' reticles are drawn by effect shaders.

**Line 140**, before `bool StandIn(const RE::NiTexture* a_texture)`:

[Scope] sReticleShapes: a texture the game didn't find is bound as its stand-in, the 1x1 'DefaultTexture_DiffuseMap', which
drawn in the picture was a square: black for the Crossbow's and the DKS-501's Combat Scopes, whose CSCrossbowReticle.dds and
CSHuntingRifleReticle.dds aren't installed (the user's weapon test of 8 December, F10 12:23:07 and 12:24:50; runs sdz3 and sdz4).
Such a shape still counts as one of the two kept, so no other shape takes its place; with none drawn, the crosshair is.

**Line 150**, before `void GatherReticles(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_list, std::vector<std::pair<RE::BSTriShape*, shape::Box>`:

[Scope] sReticleShapes: the shapes under a_root named with a part of a_list and drawn by an effect shader, each with its box on
a_frame's axes, in the model's order.

**Line 166**, before `void GatherShapes(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, std::string_view a_lens, std::string_view a_screen, std::vector<ShapeBox>& a_`:

Every shape under a_root, culled or not, as a box on a_frame's axes with its lens mark, and all their points.

**Line 182**, before `std::vector<std::string> EquippedModKeys(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)`:

The mods on a_gun's equipped stack, each as plugin|id.

**Line 202**, before `void LogMagnification(RE::PlayerCharacter* a_player, const equipped::Weapon& a_gun)`:

The gun's magnification as the instance has it, and as each mod attached to the equipped stack sets it.

**Line 259**, before `auto* const node = scope->IsNode();`:

The model's put together over a few frames: wait until the scope has something under it.

**Line 270**, before `struct Found`:

The drawn gun's eyepiece on its frame and its magnification, worked out once a model.

**Line 273**, after `RE::NiPointer<RE::NiAVObject> held;`: held, so another gun's model can't come at its address and keep this one's lens

**Line 278**, after `int             emptyFrames = 0;`: frames with no scope node while sEyepieces gives an eyepiece (its wait)

**Line 279**, after `int             stillFrames = 0;`: [Scope] bMeasureWhenStill: frames the scope has held still on the gun, and of the wait

**Line 284**, after `int             overlay = -1;`: [Scope] bGameReticle: the zoom data's overlay, for an instance with kHasScope (the flat game's ScopeMenu)

**Line 285**, after `bool            projects = false;`: [Scope] fReflexReticleUnits: its own reticle out where you aim, a reflex sight's

**Line 286**, before `struct OwnReticle`:

[Scope] sReticleShapes: the scope's own reticle shapes, held, and where each is from the eyepiece; the furthest first.

**Line 295**, before `struct Hidden`:

[Scope] sHideNodes with no scope picture (bRender and bLogAim off): the drawn gun's model whose listed parts are hidden.

**Line 306**, before `std::mutex g_eyeMutex;`:

[Debug] bLogAim's copy of the eyepiece, for the game's thread as it fires.

**Line 317**, before `int CullNamed(RE::NiAVObject* a_root, const std::vector<std::string>& a_names, int a_depth = 0)`:

[Scope] sHideNodes: each object under a_root named in a_names is culled; how many.

**Line 332**, before `void HideListed(RE::NiAVObject* a_scope, RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)`:

[Scope] sHideNodes: the parts listed for the equipped gun's mods, culled under the scope's node.

**Line 346**, before `bool EyepieceGiven(RE::PlayerCharacter* a_player, const RE::TESObjectWEAP* a_gun)`:

[Scope] sEyepieces: whether it gives an eyepiece for one of the equipped gun's mods.

**Line 358**, before `void HideOnly(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode)`:

[Scope] sHideNodes with no scope picture: Find never runs, but the parts are drawn wrong flat too (the MK14 magnifier's dark disc,
mkf1), so they're hidden all the same, under the scope node once it's put together, or the gun's own after 30 frames with none.

**Line 385**, before `const bool given = !node && EyepieceGiven(player, gun.form);`:

With no sScopeNode at all, sEyepieces may still give the eyepiece for one of the gun's mods: Weaponsmith Extended 2's M82a3
AMR has its scope in its receiver's own model and its scope mods none, so the game makes no P-Scope (m8t1) and no picture was
ever drawn (the user's weapon test of 8 December, F10 15:31:37: "no scope picture"). Its eyepiece is then on the gun's own
node, after 30 frames, in case a scope node is still to come.

**Line 391**, before `if (s.scopeMeasureWhenStill && node) {`:

[Scope] bMeasureWhenStill: measured with the game running, the gun drawn and not being drawn, and the scope still on the gun
kStillFrames frames, waiting kWaitFrames of the game running at most. The Pipe Grenade Launcher's scope rides its barrel, which
swings out 100 degrees to load; as the Pip-Boy closed it was measured swung part way, its eyepiece at (3.29 -2.24 8.25) on the
gun for (0 4.63 7.09), and the picture went (the user's weapon test of 8 December, F10 18:51:52).

**Line 435**, before `if (auto* const mod = gun.instance->zoomData->isMod; mod && s.scopeNightVision) {`:

[Scope] bNightVision: the zoom data's image-space modifier, by its editor ID or its form ID in hex.

**Line 447**, before `if (s.scopeLensRearFace && g_found.lens.byName && g_found.lens.rearY < g_found.lens.middle.y) {`:

[Scope] bLensRearFace: a lens shape's picture on its back, not in its middle. With bEyepieceDepth the picture is hidden where
the eye's depth has something nearer than it, and a lens that bulges back toward the eye was nearer at its middle: the Combat
Scope (2.5x)'s showed its own glass as a disc in the middle of the picture (the user's weapon test of 27 November, the Combat
Shotgun and the Deliverer, F10 23:26:33).

**Line 455**, before `if (!s.scopeEyepieces.empty())`:

[Scope] sEyepieces: the eyepiece given for one of the gun's mods, over the one found.

**Line 473**, before `if (halfHeight > 0) {`:

Five numbers: a window, the picture filling its rectangle (Weaponsmith Extended 2's Holo Sight).

**Line 499**, before `if (!l.found || l.byScreen || s.scopeReticleShapes.empty()) return;`:

[Scope] sReticleShapes: the scope's own reticle, drawn in the picture where the scope points in place of NGVR's crosshair.

**Line 522**, before `g_found.projects = ProjectsReticle(aheads, s.scopeReflexReticleUnits);`:

[Scope] fReflexReticleUnits: a reticle out where you aim is a reflex sight's: no picture.

**Line 535**, before `int gameFrame = -1;`:

[Scope] bGameReticle: the overlay frame this scope's picture wants, asked of the reticle menu however Update ends.

**Line 550**, before `const Xform gun = hands::ToXform(a_weaponNode->world);`:

The gun's frame as it's drawn now: the eyepiece, and the barrel's way and the gun's up from it, whatever the frame's scale.

**Line 565**, before `if (s.scopeGameReticle && s.scopeDraw && g_found.overlay >= 0 && !l.byScreen && !l.window)   // [Scope] bDraw: else no picture to put it in`:

[Scope] bGameReticle: a scope with kHasScope, which the flat game draws through ScopeMenu, takes that overlay's frame as its
reticle, before any shape of its own: the flat game culls the gun while ScopeMenu is up, so such a shape is never seen there.
A round eyepiece only: a window's sight or a recon screen keeps its own.

**Line 571**, before `g_view.reticleCount = 0;`:

[Scope] sReticleShapes: each of the scope's own reticle shapes whose texture the game has loaded, read each frame (a material can
be given another texture).

**Line 618**, before `bool IsInIronSights(RE::Actor& a_self)`:

Actor.IsInIronSights as the game's native has it (0x141107a80 in 1.11.240: the gun state, bits 14 to 17 of the word at +0x134,
is 6, sighted, or 8, firing sighted), and also true for the player while an eye looks through NGVR's scope.
