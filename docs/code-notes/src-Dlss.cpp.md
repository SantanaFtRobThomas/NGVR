# Comments from src/Dlss.cpp

Every comment taken out of `src/Dlss.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 28**, before `constexpr char kProjectId[] = "a193ff8c-9f86-4479-801d-a2669e4ca551";`:

This mod's own identity for NGX, which asks for one when there's no id from NVIDIA.

**Line 49**, after `float g_minShare[2]{};`: MinDrawnShare: each eye's at rung 0, 0 until its options are set

**Line 50**, before `struct BiasedEntry { std::size_t index; D3D11_SAMPLER_DESC desc; };   // the table's index and the game's own desc`:

[DLSS] bDynamic: the bias follows the share of each side drawn (FollowRatio), so it's log2 of what's drawn over the output, less
1, at every ratio. A set of the table's biased samplers is made for each twentieth met, and kept.

**Line 52**, after `struct BiasedEntry { std::size_t index; D3D11_SAMPLER_DESC desc; };`: the table's index and the game's own desc

**Line 54**, after `std::unordered_map<int, std::vector<ID3D11SamplerState*>> g_biasSets;`: by the ratio in twentieths: one for each of g_biased

**Line 59**, before `void TraceMotion(ID3D11DeviceContext* a_context, ID3D11Device* a_device, int a_eye, std::uint64_t a_frame, ID3D11Texture2D* a_motion, const sl::float4`:

[Debug] bTraceMotion: the game's motion vectors at five points, each beside what the frame's two camera matrices say that
point's move on screen should be, for a far point. prev = cur + mv in texture space is what Streamline wants, so a fit of
read against predicted gives the scale [DLSS] fMotionScale needs: 1 is right, -1 is a flipped sign, 0.5 means clip units.
a_drawnW, a_drawnH: the top left corner the eye drew ([DLSS] bDynamic, [Debug] iDynamicResTestMode 3), 0 = the whole. The points
are the drawn part's, and the prediction is in its UV, as DLSS reads the vectors against its input extent.

**Line 130**, after `std::string g_presetNow;`: [Debug] sDlssSwitchTest: the model switched to mid-run; empty = [DLSS] sPreset

**Line 131**, before `constexpr int kViewports = 4;`:

[DLSS] bDynamic's ladder: rung 0 sMode and sPreset, 1 sDynamicLowModel under fDynamicModelBelow, 2 UltraPerformance's third
(bDynamicUltra), 3 Quality at the targets' whole size for a whole-size guard's frames when sMode can't take that size (a live
UltraPerformance on larger targets, WholeRung). With bDynamicRungViewports rung 0's eyes are Streamline viewports 0 and 1 and
the other rungs' 2 and 3, each its own DLSS, so a switch between rung 0 and another doesn't make one again; between two others
it does (their options differ). Streamline allows 4 DLSS viewports: a viewport per rung and eye (6 with the ultra rung) had it
warn "Exceeded max number (4) of allowed viewports for DLSS" every frame from the ultra rung's first use, and M's picture came
back streaked after it (lad11, batch-1982).

**Line 140**, after `bool        g_resetNext[2]{};`: the eye's next evaluate on a rung whose history is old

**Line 142**, after `std::uint32_t g_minRender[kViewports][2]{};`: each viewport's least input at its output, as DLSS reports it

**Line 143**, after `std::uint32_t g_maxRender[kViewports][2]{};`: and the largest

**Line 145**, after `float       g_targetShare = 1.0f;`: TargetShare: set at Init, for the session

**Line 146**, before `struct Seen { bool valid = false; std::string mode, preset; float fraction = 0; } g_seen;`:

LatchFrame: what the settings said when last looked at, and what the frames run.

**Line 149**, after `int g_sayDrawn = 0;`: evaluates still to log the size drawn, after a change

**Line 150**, after `int g_watch = 0;`: frames still to log the evaluate's time and the frame's ([Debug] sDlssSwitchTest, a rung switch)

**Line 152**, before `std::string_view Fixed(std::string_view a_name)`:

The names as fixed strings, for the meter, which keeps them past this frame.

**Line 159**, before `std::string_view RungMode()`:

The rung's mode and model ([Debug] sDlssSwitchTest's model over rung 0's).

**Line 174**, before `bool SetOptions(int a_eye, std::uint32_t a_w, std::uint32_t a_h)`:

Asking for the options again each frame is cheap, but Streamline treats a change as a new feature, so ask only on one: a new
output size, mode or model on the viewport.

**Line 198**, before `if (g_optimal) {`:

[DLSS] bDynamic: the least input this mode takes at this output, for the controller's floor (MinDrawnShare)

**Line 212**, before `std::uint64_t VramUsedMb()`:

The GPU's memory in use, MB, for the log as a DLSS is made: 0 when the adapter can't say.

**Line 284**, before `p.flags = sl::PreferenceFlags::eUseManualHooking | sl::PreferenceFlags::eUseFrameBasedResourceTagging;`:

Manual hooking: Streamline stays out of every D3D call but those we hand it. No update downloads: what's installed is what runs.

**Line 298**, before `IDXGIFactory1* factory = nullptr;`:

The render targets are made before the game hands over its device, and their size depends on whether DLSS will run: so ask now, of the cards there are.

**Line 363**, after `g_watch = 6;`: the switch's frames: a DLSS made, or not

**Line 371**, before `bool Ready() { return g_supported && g_setOptions && g_failures <= 3; }`:

Not once Evaluate has given up (more than 3 failures): the eyes then go as without DLSS ([Stereo] bDisableTAA), not jittered with nothing
to resolve it.

**Line 427**, before `void ApplyMipBias(ID3D11Device* a_device)`:

DLSS adds up jittered frames into more detail than one frame holds, so textures are sampled a level sharper than the render size
alone would pick, DLAA included (dlss::MipBias). The game's samplers live in one table (BSGraphics.h, by address mode, filter and
minimum level), so they're remade with the bias.

**Line 434**, after `const float bias = dlss::MipBias(TargetShare(), s.dlssMipBiasValue);`: FollowRatio adds the drawn corner's log2

**Line 505**, before `if (a_swapChain && *a_swapChain) {`:

Manual hooking asks for the swap chain to go through Streamline, so that its per-frame work runs at Present.

**Line 553**, before `const auto& ts = GetSettings();`:

[Debug] sDlssSwitchTest and fDlssExtentTest: what a model change, or a changing input size, costs the frames around it

**Line 556**, after `static std::size_t s_switchNext = 0;`: the next "SECONDS:PRESET" of the list

**Line 579**, after `} else if (since >= at - 0.2f && since > 0.0f && s_watch == 0) s_watch = 14;`: the frames before it

**Line 588**, before `if (g_minRender[vp][0] && g_maxRender[vp][0]) {`:

An input outside the mode's range fails the evaluate, and four failures end DLSS for the session: a corner a pixel off what the
mode takes (UltraPerformance takes one size) is told DLSS as the nearest it takes, within the drawn target.

**Line 619**, before `if (GetSettings().dlssSkyCameraMotion)`:

[DLSS] bSkyCameraMotion: the sky's pixels given the camera's move before DLSS reads them (SkyMotion.h). Before the trace, so it shows what DLSS gets.
