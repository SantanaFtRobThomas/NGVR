# Comments from src/Foveate.cpp

Every comment taken out of `src/Foveate.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 18**, before `struct IDxvkExtContextNgvr : public IUnknown`:

NGVR's interface in its own DXVK build (tools/dxvk): DXVK's extension context as d3d11_interfaces.h in DXVK (zlib licence)
lays it out, its Cuda launch from ID3D11VkExtContext1, then NGVR's one call.

**Line 30**, before `virtual void STDMETHODCALLTYPE SetShadingRateImage(ID3D11Resource*, UINT, UINT) = 0;`:

An R8_UINT texture made with D3D11_RESOURCE_MISC_RESOURCE_CLAMP, a texel a 16 by 16 tile; render passes exactly a_w by a_h
take it. Null stops it.

**Line 38**, before `constexpr int kBoth = 2;`:

An image is made for each kind (the left eye's, the right eye's, both side by side for [Stereo] bSinglePass's G-buffer), size,
and part of each eye's target drawn (the renderer's dynamic resolution, [Debug] iDynamicResTestMode 3: the eye draws only its
target's top left corner, so the rates follow the corner's own axis), and kept.

**Line 42**, after `constexpr int kSteps = 64;`: the drawn part in 64ths of a side: the axis within 8 pixels of its place at an eye 2100 wide

**Line 45**, after `constexpr std::size_t kMaxImages = 96;`: past it all are let go and made again as met

**Line 46**, after `bool g_readBack[3]{};`: the first image of each kind was read back

**Line 48**, after `int g_drawnX = kSteps, g_drawnY = kSteps;`: this frame's (SetDrawn)

**Line 49**, after `bool g_on = false;`: an image is set

**Line 50**, after `bool g_paused = false;`: one was, and Resume sets it again

**Line 51**, after `int g_set = -1;`: which of g_images is set

**Line 62**, before `bool Make(EyeImage& im, int a_eye, UINT a_w, UINT a_h, int a_drawnX, int a_drawnY)`:

a_eye 0 or 1: that eye's image, a_w by a_h. kBoth: a_w is two eyes wide, the left eye's rates in the left half and the
right eye's in the right, each tile taking the eye its centre is in. a_drawnX and a_drawnY: the part of each eye's side drawn,
in kSteps, from its top left (the right eye's at a_w / 2 in kBoth: single pass moves its viewport by an eye's width).

**Line 99**, after `d.MiscFlags = D3D11_RESOURCE_MISC_RESOURCE_CLAMP;`: NGVR's DXVK makes such an R8_UINT texture a shading-rate image

**Line 103**, before `if (!std::exchange(g_readBack[a_eye], true)) {`:

What the texture holds, read back: proof the rates reached it. The first of each kind only: a read back waits for the GPU.

**Line 138**, before `void Set(ID3D11Texture2D* a_tex, UINT a_w, UINT a_h)`:

In the context's order with [Game] iSubmitThread: the call is DXVK's extension's, past the context's calls.

**Line 168**, before `const int stages = GetSettings().foveatedStages & (GetSettings().foveatedForward ? ~0 : ~static_cast<int>(kForward));`:

[Stereo] bFoveatedForward=0 leaves the forward stage at full rate: its effects showed their meshes' lines (v18a, v18e).
