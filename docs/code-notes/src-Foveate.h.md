# Comments from src/Foveate.h

Every comment taken out of `src/Foveate.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `struct ID3D11Device;`:

Foveate.h - [Stereo] bFoveatedShading: the game's world shades its outer view coarser, through a shading-rate image that NGVR's own
build of DXVK takes (tools/dxvk, its patch). Each eye's image is full rate within fFoveatedInner of the eye's own axis, 2 by 2 out to
fFoveatedOuter, 4 by 4 beyond (by default never). Only the stages iFoveatedStages names: the G-buffer, the lights, the composite and forward,
the last only with [Stereo] bFoveatedForward. With Proton's own DXVK, or plain D3D11, the interface isn't there and nothing changes.

**Line 12**, before `enum Stage : int { kGBuffer = 1, kLights = 2, kComposite = 4, kForward = 8 };`:

Kinds of stage, as bits of iFoveatedStages.

**Line 15**, before `bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx);`:

Once, with the game's device and context: looks for the interface. False and a line in the log if it's not there.

**Line 18**, before `void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth);`:

Around one of the game's world stages for an eye (0 or 1), the main depth giving the size it renders at.

**Line 20**, before `void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth);`:

[Stereo] bSinglePass's G-buffer, drawn into targets two eyes wide: each eye's rates in its half.

**Line 22**, before `void SetDrawn(float a_x, float a_y);`:

The part of each eye's target this frame draws, from its top left, as fractions of its sides: the renderer's dynamic resolution
([Debug] iDynamicResTestMode 3). 1, 1 (the whole target) unless set; the rates follow the drawn part's axis.

**Line 27**, before `void Pause();`:

Around NGVR's own passes inside those stages that must stay full rate (the borrow mask).
