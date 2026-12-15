# Comments from src/ShaderSwap.cpp

Every comment taken out of `src/ShaderSwap.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ShaderSwap.h"`:

ShaderSwap.cpp - see ShaderSwap.h.

**Line 35**, before `REL::Relocation<RE::BSDFPrePassShader**> g_prepass{ REL::ID{ 2712985 } };`:

The DFPrepass shader's one instance: its constructor (0x1422033d0) stores itself there, its destructor clears it.

**Line 47**, after `std::unordered_map<ID3D11VertexShader*, Made> g_made;`: with bShaderCensus

**Line 49**, after `std::unordered_map<std::string, std::string> g_replace;`: the game's checksum to the file made instead

**Line 51**, before `std::string g_spSum, g_spFile;`:

[Debug] sSinglePassShader: the game's shader with that checksum, to the doubled one made beside it from the file

**Line 54**, before `using CreatePixelShaderFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);`:

With it, each pixel shader's bytecode as the device gets it (after ShaderPatch's change, when it makes one), to dump the ones
the doubled shader's draws use.

**Line 70**, before `std::string Checksum(const void* a_code, SIZE_T a_size)`:

DXBC's own checksum, bytes 4 to 19 after "DXBC". Empty for anything else.

**Line 128**, before `constexpr UINT kObjectBytes = 112;   // the per-object block's first seven rows: the world transform and the previous one`:

[Debug] bLogFrameConstants.

**Line 133**, after `std::vector<float> frame;`: buffer 12 at the G-buffer's first draw

**Line 134**, after `ID3D11Buffer* frameBuffer = nullptr;`: which buffer that was, and where in it

**Line 137**, after `ID3D11Buffer* objects = nullptr;`: staging, kObjectMax blocks

**Line 141**, after `int g_snoopState = 0;`: 0 counting frames, 1 the left eye's G-buffer, 2 between, 3 the right eye's, 4 done

**Line 143**, after `int g_snoopEye = -1;`: the eye being read, while its G-buffer draws

**Line 146**, before `int g_censusPhase = 0;`:

The binding census of the snooped frame (GBufferStage): 0 waiting, 1 the left eye's G-buffer stages, 2 the right eye's, 3 logged.

**Line 148**, after `const char* g_censusStage = nullptr;`: the G-buffer stage drawing now, in phases 1 and 2

**Line 149**, after `std::map<std::tuple<int, std::string, std::uintptr_t, UINT>, int> g_censusBinds;`: eye, stage, buffer 12, its offset: draws

**Line 150**, after `constexpr std::size_t kCameraBytes = 0x250;`: BSGraphics::CameraStateData

**Line 151**, after `constexpr std::size_t kCacheMax = 8;`: BSGraphics::State's cameraDataCache entries kept

**Line 155**, after `const void* camera = nullptr;`: the entry's reference camera

**Line 183**, after `std::map<std::pair<int, std::string>, bool> g_cameraSame;`: eye, stage: the CPU camera state at its start the eye's first

**Line 185**, before `void BoundBuffer(ID3D11DeviceContext* a_ctx, bool a_pixel, UINT a_slot, ID3D11Buffer*& a_buffer, UINT& a_offset, UINT& a_bytes)`:

A constant buffer bound at a stage's slot, with its offset and size when bound by range (ID3D11DeviceContext1).

**Line 246**, before `void MapRows(int a_eye, const std::vector<float>& a_rows)`:

Which of buffer 12's rows are which CPU camera field, for one eye: a row equal to a field's row, or to its column (transposed).

**Line 296**, before `float g_dOx = 0, g_dOy = 0, g_dPos[3]{};`:

[Debug] iRightCameraBlock. The game uploads buffer 12 several times in an eye's G-buffer (a discarding map of the same buffer):
zqh4 saw PosAdjust go from the eye's place near the player to a place in the world's units partway through. So each upload is
caught as the game unmaps it, the left eye's kept in order, and the right eye's k-th compared with the block made from the
left eye's k-th (the 0th: what's in the buffer as the eye's G-buffer starts), made as the left eye's k-th is uploaded.

**Line 308**, after `UINT g_cb12Width = 0;`: its whole size

**Line 309**, after `void* g_cb12Mapped = nullptr;`: its pointer between the game's map and unmap

**Line 310**, before `std::vector<std::uint8_t> g_cb12Shadow;`:

The game's discarding maps of it are given this memory to write in, copied into the mapped memory at its unmap. The mapped
memory is write-combined, under DXVK the card's own where it can be: reading the upload back from there cost about 1 ms of
the render thread a frame (otp1a, otq1: the copy in NGVR's Unmap was 16% of its samples). Here it's read from the cache.

**Line 314**, after `void* g_cb12Real = nullptr;`: the mapped memory the shadow goes to at the unmap

**Line 315**, after `bool g_ourMap = false;`: the map is NGVR's own

**Line 316**, after `std::vector<float> g_cb12Now;`: what the game last put in it

**Line 317**, after `int g_gbufferEye = -1;`: the eye whose G-buffer stage runs now

**Line 318**, after `std::vector<std::vector<float>> g_leftUploads;`: this frame's left eye: the block at its G-buffer's start, then each upload in it

**Line 319**, after `int g_rightUpload = 0;`: the right eye's uploads in its G-buffer so far

**Line 320**, after `std::vector<std::vector<float>> g_rightMade, g_rightMadeLast;`: the right eye's made blocks by upload, this frame and last

**Line 321**, after `int g_previousCompared = 0;`: blocks whose previous frame's rows were made and compared, this window

**Line 322**, after `int g_previousMoved = 0;`: of them, blocks whose camera moved since the last frame (the game's 31 to 34 not its 37 to 40)

**Line 323**, after `float g_previousMovedWorst = 0, g_previousMovedPlace = 0;`: in those, rows 31 to 34's largest difference, and row 36's xyz

**Line 329**, before `constexpr UINT kRightCbBytes = camerablock::kRows * 16;`:

[Debug] iSinglePassTest: the right eye's block made at the left eye's latest upload, bound at b11 for the doubled shader.

**Line 332**, before `bool g_replayViewport = false;`:

[Debug] iSinglePassReplay: the left eye's G-buffer viewport, read at its first replayed draw a frame, and the draws replayed

**Line 336**, before `ID3D11RenderTargetView* g_gameRtv[8]{};`:

Mode 3: the game's bound targets as it last set them in the left eye's G-buffer (not owned: the game keeps them), and the
right eye's set they map to

**Line 344**, after `bool ReplayAll() { return GetSettings().singlePassTest == 5 || GetSettings().singlePassTest == 6; }`: every draw replayed, no doubled shader

**Line 345**, before `bool BlockWanted() { return GetSettings().rightCameraBlock > 0 || GetSettings().singlePass; }`:

The camera blocks caught and made: for iRightCameraBlock's tests and for [Stereo] bSinglePass (OnePass.cpp).

**Line 349**, before `const std::vector<float>* LastMade(int a_k) { return a_k < static_cast<int>(g_rightMadeLast.size()) && !g_rightMadeLast[a_k].empty() ? &g_rightMadeLas`:

The previous frame's rows come from last frame's made block for this upload, when there was one.

**Line 352**, before `void MakeAtLeft(ID3D11DeviceContext* a_ctx, int a_k)`:

The right eye's k-th block, made from the left eye's k-th as the game uploads it, before either eye draws (as a single pass needs
it); with iSinglePassTest also put in g_rightCb, NGVR's buffer, for the doubled draws until the game's next upload.

**Line 369**, before `void RightBlock(int a_k, const std::vector<float>& a_game, float* a_write)`:

The right eye's k-th block against the one made at the left eye's k-th; with iRightCameraBlock 1 or 2 the made one (2: its
offset change doubled) written into a_write, the game's mapped block, before the GPU has it.

**Line 448**, before `void BlockStageStart(ID3D11DeviceContext* a_ctx, int a_eye)`:

An eye's G-buffer starts: the block in the buffer now is its 0th. For the right eye, that one's made from the left's 0th and,
with 1 or 2, written into the game's buffer by NGVR's own discarding map (the game's binding stays as it is).

**Line 527**, before `int g_spFrames = 0;`:

[Debug] iSinglePassTest. On a test frame, each G-buffer draw of the doubled shader's game shader is drawn again: in the left eye's
G-buffer once with its instances doubled into the side targets (twice the eye's width; the doubled shader puts instance 0 in the
left half with the game's block, instance 1 in the right with g_rightCb), and in each eye's as the eye draws it into that eye's
reference targets. All are NGVR's, cleared on the frame, with depth written: the game's own G-buffer only tests the z-prepass's.
At the right eye's end the side halves are read back against the references.

**Line 551**, after `SideSet sets[3];`: 0 the side targets, 1 the left eye's references, 2 the right eye's

**Line 556**, before `struct ReplayCensus`:

iSinglePassTest 5, the left eye's G-buffer draws on a test frame: each draw's target set, viewports, scissor, the stages
beyond vertex and pixel, and why a draw wasn't replayed

**Line 563**, before `int readers[9]{};`:

draws whose shaders read a G-buffer target (an index of g_side.game, 8 the depth) as a resource: under single pass's
substitution they'd read the game's, stale

**Line 569**, after `std::map<ID3D11PixelShader*, int> g_spPixel;`: the pixel shaders at the left eye's drawn-again draws, this test frame

**Line 571**, after `bool g_spMoved = false;`: this test frame's camera moved since the last frame

**Line 574**, after `using spcopy::FormatBytes;`: SinglePassCopy.h's, shared with the live path (OnePass.cpp)

**Line 580**, before `bool MakeSet(ID3D11Device* a_device, ID3D11RenderTargetView* const* a_rtv, UINT a_count, ID3D11DepthStencilView* a_dsv, UINT a_wide, SideSet& a_set)`:

A set of targets like the game's bound ones, a_wide times as wide.

**Line 745**, after `const bool swapped = GetSettings().singlePassTest == 4;`: the left eye in the side's right half

**Line 819**, before `std::vector<std::vector<std::uint8_t>> blocks[2];`:

The per-object blocks: how many of the right eye's the left eye drew too, whole and by the world rows alone.

**Line 849**, before `void ReadReplacements()`:

"checksum=path,checksum=path": the path from the game's folder.

**Line 914**, before `block = g_rightMade.back();`:

the made block for the left eye's last upload: the right eye's own last upload would have left its like in the buffer

**Line 921**, after `std::vector<float> all = g_cb12Now;`: past the block's rows, what the game last put there

**Line 945**, after `namespace { void CopyTest(ID3D11DeviceContext* a_ctx); }`: [Debug] iSinglePassCopy, below

**Line 950**, before `static int s_lastEye = -1;`:

A frame's first G-buffer stage: the left eye's, after the right eye's or none. The snoop's frame starts there.

**Line 966**, before `bool moved = false;`:

every 600 frames from the 300th, and up to 5 frames whose camera moved since the last frame (the left eye's block at its
G-buffer's start: the previous frame's unjittered rows 31 to 34 not this frame's 37 to 40), 30 frames apart at least

**Line 1003**, before `if (frameStart && g_censusPhase == 0 && g_snoopState == 0 && g_snoopFrames == 299) g_censusPhase = 1;`:

the census's frame: from the snoop's left eye to the next frame's left eye

**Line 1043**, before `void DrawAgain(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)`:

The same draw again through the context's own calls.

**Line 1068**, before `std::string Describe(ID3D11View* a_view)`:

A bound target described for the census: its slot in the side set (G0 to G5) or its format and size.

**Line 1081**, before `void SideReplay(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)`:

[Debug] iSinglePassTest 5: every G-buffer draw replayed. The left eye's: into the side's left half as the game draws it, into
its right half with the viewport moved and the right eye's made block at the vertex stage's buffer 12, and into the left
eye's references; the right eye's into its references. The game's own shaders and states throughout, so the stencil is
drawn too. Targets are matched to the side set by resource, so a draw binding a part of the set is replayed too.

**Line 1161**, before `int index[8]{};`:

each bound slot's side target, by resource; the view's format must be the side's

**Line 1192**, after `DrawAgain(a_ctx, a_args, a_originals);`: the left half, as the game drew it

**Line 1193**, before `D3D11_VIEWPORT moved[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};`:

the right half: the viewport and scissor moved by an eye's width, the right eye's block at buffer 12

**Line 1230**, before `constexpr unsigned kStencilBits = 0x81;`:

The stencil bits the G-buffer writes: 0, 1 and 129 (HANDOFF, borrowing's stencil census). The copy test compares every bit.

**Line 1234**, before `void CopyTest(ID3D11DeviceContext* a_ctx)`:

[Debug] iSinglePassCopy: at the left eye's G-buffer end, the game's targets out to the side's right half, cleared, and back.

**Line 1327**, before `void ReplayOwnSet(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)`:

Mode 3: the game's draw again into the right eye's own set (the side's right-eye references, the eye's size), switched to and back.

**Line 1357**, before `if (g_replayFrames % 600 == 299) {`:

every 600 frames, whether the followed binding is what's bound

**Line 1467**, after `ID3D11Buffer* cb[2]{};`: b11, b12

**Line 1483**, before `const int leftHalf = mode == 4 ? 1 : 0;`:

the shader picks the half by its viewport index: the eye's own viewport in each half (4: the halves swapped, the
left eye's on the right)

**Line 1501**, after `ID3D11Buffer* both[2]{ g_rightCb, cb[1] };`: b11 the right eye's block, b12 the game's (the left eye's)

**Line 1517**, before `omSet(8, rtv, dsv);`:

the game's state back

**Line 1583**, before `std::unordered_map<ID3D11VertexShader*, std::uint32_t> technique;`:

Each D3D shader's technique, from the DFPrepass shader's own table.
