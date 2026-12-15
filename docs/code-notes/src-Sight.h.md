# Comments from src/Sight.h

Every comment taken out of `src/Sight.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Sight.h - a laser sight: a beam from the muzzle along the barrel to what it meets, and a dot there. [Sight]. And the grab marker's dot, drawn the same way ([Grab] bMarker).

**Line 14**, before `void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit);`:

Render thread, from Hands once the gun's placed: the beam in tracking space, metres. a_any false for none this frame.

**Line 17**, before `void SetMarks(const bool a_any[2], const math::Vec3 a_at[2]);`:

Render thread, from Hands: where each hand's grab marker goes, in tracking space, metres. a_any[i] false for none.

**Line 20**, before `struct SlotRing`:

Render thread, from Hands: the holsters' slots to draw as rings ([Holsters] iShowSlots), in tracking space, metres. a_count 0 for none.

**Line 25**, after `bool       acts = false;`: a press there would act: drawn in [Holsters] fShowAct's colour

**Line 30**, before `struct EyeDepth`:

The eye's own depth as the game left it after its world, and the world's projection's d = p22 + p32 / z: what hides the beam
behind the gun, the hands or a wall ([Sight] bDepthTest). No view: drawn over all.

**Line 40**, before `void DepthInto(blit::GlowLook& a_look, const EyeDepth& a_depth);`:

a_look hidden where a_depth has something nearer than it: the world's and the first-person pass's ranges as the game wrote them.
Nothing if a_depth has no view. Also the workshop's placing beam's ([Workshop] bPointerBeamDepth).

**Line 44**, before `void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const EyeDepth& a_depth = {});`:

Over an eye's picture, with the HUD, while that eye's depth is still the game's.
