// ShaderSwap.cpp - see ShaderSwap.h.
#include "ShaderSwap.h"

#include "Config.h"
#include "CameraBlockLogic.h"
#include "SinglePassLogic.h"
#include "SinglePassCopy.h"
#include "GpuTimer.h"
#include "OnePass.h"

#include "RE/B/BSDFPrePassShader.h"

#include <windows.h>
#include <d3d11.h>
#include <d3d11_1.h>
#undef ERROR

#include <cstdio>
#include <format>
#include <fstream>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <tuple>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace ngvr::shaderswap
{
    namespace
    {
        // The DFPrepass shader's one instance: its constructor (0x1422033d0) stores itself there, its destructor clears it.
        REL::Relocation<RE::BSDFPrePassShader**> g_prepass{ REL::ID{ 2712985 } };

        using CreateVertexShaderFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11VertexShader**);
        CreateVertexShaderFn g_createVertexShader = nullptr;

        struct Made
        {
            std::string checksum;
            std::vector<std::uint8_t> code;   // kept for the census only
        };
        std::mutex g_lock;
        std::unordered_map<ID3D11VertexShader*, Made> g_made;      // with bShaderCensus
        std::unordered_map<ID3D11VertexShader*, std::uint64_t> g_draws;
        std::unordered_map<std::string, std::string> g_replace;   // the game's checksum to the file made instead
        std::uint32_t g_replaced = 0;
        // [Debug] sSinglePassShader: the game's shader with that checksum, to the doubled one made beside it from the file
        std::string g_spSum, g_spFile;
        std::unordered_map<ID3D11VertexShader*, ID3D11VertexShader*> g_doubled;
        // With it, each pixel shader's bytecode as the device gets it (after ShaderPatch's change, when it makes one), to dump the ones
        // the doubled shader's draws use.
        using CreatePixelShaderFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
        CreatePixelShaderFn g_createPixelShader = nullptr;
        std::unordered_map<ID3D11PixelShader*, std::vector<std::uint8_t>> g_pixelCode;
        HRESULT STDMETHODCALLTYPE HookedCreatePixelShader(ID3D11Device* a_device, const void* a_code, SIZE_T a_size, ID3D11ClassLinkage* a_linkage, ID3D11PixelShader** a_shader)
        {
            const HRESULT result = g_createPixelShader(a_device, a_code, a_size, a_linkage, a_shader);
            if (SUCCEEDED(result) && a_shader && *a_shader && a_code && a_size) {
                const auto* bytes = static_cast<const std::uint8_t*>(a_code);
                std::scoped_lock lock(g_lock);
                g_pixelCode[*a_shader].assign(bytes, bytes + a_size);
            }
            return result;
        }

        // DXBC's own checksum, bytes 4 to 19 after "DXBC". Empty for anything else.
        std::string Checksum(const void* a_code, SIZE_T a_size)
        {
            const auto* bytes = static_cast<const std::uint8_t*>(a_code);
            if (!a_code || a_size < 20 || std::memcmp(bytes, "DXBC", 4) != 0) return {};
            std::string out;
            for (int i = 4; i < 20; ++i) out += std::format("{:02x}", bytes[i]);
            return out;
        }

        std::vector<std::uint8_t> ReadFile(const std::string& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            return in ? std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {}) : std::vector<std::uint8_t>{};
        }

        HRESULT STDMETHODCALLTYPE HookedCreateVertexShader(ID3D11Device* a_device, const void* a_code, SIZE_T a_size, ID3D11ClassLinkage* a_linkage, ID3D11VertexShader** a_shader)
        {
            const std::string sum = Checksum(a_code, a_size);
            HRESULT result = E_FAIL;
            bool swapped = false;
            if (const auto it = g_replace.find(sum); !sum.empty() && it != g_replace.end()) {
                const auto code = ReadFile(it->second);
                if (code.empty()) {
                    REX::WARN("shader swap: {} can't be read, so the game's {} stays", it->second, sum);
                } else {
                    result = g_createVertexShader(a_device, code.data(), code.size(), a_linkage, a_shader);
                    if (SUCCEEDED(result)) {
                        swapped = true;
                        ++g_replaced;
                        REX::INFO("shader swap: the game's vertex shader {} made from {} ({} bytes) instead", sum, it->second, code.size());
                    } else {
                        REX::WARN("shader swap: {} was refused ({:x}), so the game's {} stays", it->second, static_cast<std::uint32_t>(result), sum);
                    }
                }
            }
            if (!swapped) result = g_createVertexShader(a_device, a_code, a_size, a_linkage, a_shader);
            if (SUCCEEDED(result) && a_shader && *a_shader && !sum.empty() && sum == g_spSum) {
                const auto code = ReadFile(g_spFile);
                ID3D11VertexShader* doubled = nullptr;
                if (code.empty()) {
                    REX::WARN("single pass: {} can't be read, so the game's {} isn't doubled", g_spFile, sum);
                } else if (const HRESULT made = g_createVertexShader(a_device, code.data(), code.size(), nullptr, &doubled); FAILED(made) || !doubled) {
                    REX::WARN("single pass: {} was refused ({:x})", g_spFile, static_cast<std::uint32_t>(made));
                } else {
                    std::scoped_lock lock(g_lock);
                    g_doubled[*a_shader] = doubled;
                    REX::INFO("single pass: the game's vertex shader {} has a doubled one beside it, from {} ({} bytes)", sum, g_spFile, code.size());
                }
            }
            if (SUCCEEDED(result) && a_shader && *a_shader && GetSettings().shaderCensus) {
                const auto* bytes = static_cast<const std::uint8_t*>(a_code);
                std::scoped_lock lock(g_lock);
                g_made[*a_shader] = { swapped ? "swapped:" + sum : sum, std::vector<std::uint8_t>(bytes, bytes + a_size) };
            }
            return result;
        }

        // [Debug] bLogFrameConstants.
        constexpr UINT kObjectBytes = 112;   // the per-object block's first seven rows: the world transform and the previous one
        constexpr UINT kObjectMax = 4096;
        struct EyeSnoop
        {
            std::vector<float> frame;              // buffer 12 at the G-buffer's first draw
            ID3D11Buffer* frameBuffer = nullptr;   // which buffer that was, and where in it
            UINT frameOffset = 0;
            ID3D11Buffer* pixelFrameBuffer = nullptr;
            ID3D11Buffer* objects = nullptr;       // staging, kObjectMax blocks
            std::vector<UINT> objectBytes;
            std::vector<ID3D11VertexShader*> objectShader;
        };
        EyeSnoop g_snoop[2];
        int g_snoopState = 0;   // 0 counting frames, 1 the left eye's G-buffer, 2 between, 3 the right eye's, 4 done
        int g_snoopFrames = 0;
        int g_snoopEye = -1;    // the eye being read, while its G-buffer draws
        bool g_snoopFrameNext = false;   // buffer 12 read at the eye's first G-buffer draw, when it's surely this eye's

        // The binding census of the snooped frame (GBufferStage): 0 waiting, 1 the left eye's G-buffer stages, 2 the right eye's, 3 logged.
        int g_censusPhase = 0;
        const char* g_censusStage = nullptr;   // the G-buffer stage drawing now, in phases 1 and 2
        std::map<std::tuple<int, std::string, std::uintptr_t, UINT>, int> g_censusBinds;   // eye, stage, buffer 12, its offset: draws
        constexpr std::size_t kCameraBytes = 0x250;   // BSGraphics::CameraStateData
        constexpr std::size_t kCacheMax = 8;   // BSGraphics::State's cameraDataCache entries kept
        struct CameraCopy
        {
            std::array<std::uint8_t, kCameraBytes> bytes{};
            const void* camera = nullptr;   // the entry's reference camera
        };
        std::vector<CameraCopy> g_cameraFirst[2];
        bool g_cameraHave[2]{};
        std::vector<CameraCopy> CopyCameras()
        {
            std::vector<CameraCopy> out;
            const auto* gfx = RE::BSGraphics::State::GetSingleton();
            if (!gfx) return out;
            CameraCopy c;
            std::memcpy(c.bytes.data(), &gfx->cameraState, kCameraBytes);
            c.camera = gfx->cameraState.referenceCamera;
            out.push_back(c);
            const auto& cache = gfx->cameraDataCache;
            for (std::uint32_t i = 0; i < cache.size() && i < kCacheMax; ++i) {
                std::memcpy(c.bytes.data(), &cache[i], kCameraBytes);
                c.camera = cache[i].referenceCamera;
                out.push_back(c);
            }
            return out;
        }
        bool SameCameras(const std::vector<CameraCopy>& a_x, const std::vector<CameraCopy>& a_y)
        {
            if (a_x.size() != a_y.size()) return false;
            for (std::size_t i = 0; i < a_x.size(); ++i)
                if (a_x[i].bytes != a_y[i].bytes) return false;
            return true;
        }
        std::map<std::pair<int, std::string>, bool> g_cameraSame;   // eye, stage: the CPU camera state at its start the eye's first

        // A constant buffer bound at a stage's slot, with its offset and size when bound by range (ID3D11DeviceContext1).
        void BoundBuffer(ID3D11DeviceContext* a_ctx, bool a_pixel, UINT a_slot, ID3D11Buffer*& a_buffer, UINT& a_offset, UINT& a_bytes)
        {
            a_buffer = nullptr; a_offset = 0; a_bytes = 0;
            ID3D11DeviceContext1* ctx1 = nullptr;
            UINT first = 0, count = 0;
            if (SUCCEEDED(a_ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&ctx1))) && ctx1) {
                if (a_pixel) ctx1->PSGetConstantBuffers1(a_slot, 1, &a_buffer, &first, &count);
                else ctx1->VSGetConstantBuffers1(a_slot, 1, &a_buffer, &first, &count);
                ctx1->Release();
            } else if (a_pixel) {
                a_ctx->PSGetConstantBuffers(a_slot, 1, &a_buffer);
            } else {
                a_ctx->VSGetConstantBuffers(a_slot, 1, &a_buffer);
            }
            if (!a_buffer) return;
            D3D11_BUFFER_DESC desc{};
            a_buffer->GetDesc(&desc);
            a_offset = count ? first * 16 : 0;
            a_bytes = count ? std::min(count * 16, desc.ByteWidth - a_offset) : desc.ByteWidth;
        }

        ID3D11Buffer* MakeStaging(ID3D11Device* a_device, UINT a_bytes)
        {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = a_bytes;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ID3D11Buffer* out = nullptr;
            a_device->CreateBuffer(&desc, nullptr, &out);
            return out;
        }

        void ReadFrameConstants(ID3D11DeviceContext* a_ctx, EyeSnoop& a_eye)
        {
            ID3D11Buffer* buffer = nullptr;
            UINT offset = 0, bytes = 0;
            BoundBuffer(a_ctx, false, 12, buffer, offset, bytes);
            UINT pixelOffset = 0, pixelBytes = 0;
            BoundBuffer(a_ctx, true, 12, a_eye.pixelFrameBuffer, pixelOffset, pixelBytes);
            if (a_eye.pixelFrameBuffer) a_eye.pixelFrameBuffer->Release();   // kept only to compare the pointer
            if (!buffer || !bytes) { if (buffer) buffer->Release(); REX::WARN("frame constants: no vertex buffer 12 bound at the G-buffer's first draw"); return; }
            a_eye.frameBuffer = buffer;
            a_eye.frameOffset = offset;
            buffer->Release();
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            ID3D11Buffer* staging = device ? MakeStaging(device, bytes) : nullptr;
            if (device) device->Release();
            if (!staging) return;
            const D3D11_BOX box{ offset, 0, 0, offset + bytes, 1, 1 };
            a_ctx->CopySubresourceRegion(staging, 0, 0, 0, 0, buffer, 0, &box);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                const auto* f = static_cast<const float*>(m.pData);
                a_eye.frame.assign(f, f + bytes / 4);
                a_ctx->Unmap(staging, 0);
            }
            staging->Release();
        }

        // Which of buffer 12's rows are which CPU camera field, for one eye: a row equal to a field's row, or to its column (transposed).
        void MapRows(int a_eye, const std::vector<float>& a_rows)
        {
            if (!g_cameraHave[a_eye]) return;
            struct Field { const char* name; std::size_t offset; int rows; };
            constexpr Field fields[] = { { "viewMat", 0x50, 4 }, { "projMat", 0x90, 4 }, { "viewProjMat", 0xD0, 4 }, { "viewProjUnjittered", 0x110, 4 },
                { "currentViewProjUnjittered", 0x150, 4 }, { "previousViewProjUnjittered", 0x190, 4 }, { "inv1stPersonProjMat", 0x1D0, 4 },
                { "posAdjust", 0x210, 0 }, { "currentPosAdjust", 0x21C, 0 }, { "previousPosAdjust", 0x228, 0 } };
            auto same = [](float a, float b) { return std::abs(a - b) <= 1e-5f * std::max(1.0f, std::abs(a)); };
            const auto* world = RE::Main::WorldRootCamera();
            const auto& copies = g_cameraFirst[a_eye];
            for (std::size_t ci = 0; ci < copies.size(); ++ci) {
                const auto* f = reinterpret_cast<const float*>(copies[ci].bytes.data());
                const std::string who = ci == 0 ? std::string("cameraState") : std::format("cache {}", ci - 1);
                std::string out;
                int found = 0;
                for (std::size_t row = 0; row * 4 < a_rows.size(); ++row) {
                    const float* r = a_rows.data() + row * 4;
                    // rows of nothing but 0s and 1s match everything: left out
                    bool plain = true;
                    for (int c = 0; c < 4; ++c) plain = plain && (r[c] == 0 || r[c] == 1 || r[c] == -1);
                    if (plain) continue;
                    std::string hit;
                    for (const auto& fd : fields) {
                        const float* m = f + fd.offset / 4;
                        if (fd.rows == 0) {
                            if (same(r[0], m[0]) && same(r[1], m[1]) && same(r[2], m[2])) hit += std::format("{}{}.xyz", hit.empty() ? "" : "|", fd.name);
                            continue;
                        }
                        for (int k = 0; k < fd.rows; ++k) {
                            if (same(r[0], m[k * 4]) && same(r[1], m[k * 4 + 1]) && same(r[2], m[k * 4 + 2]) && same(r[3], m[k * 4 + 3]))
                                hit += std::format("{}{} row {}", hit.empty() ? "" : "|", fd.name, k);
                            if (same(r[0], m[k]) && same(r[1], m[4 + k]) && same(r[2], m[8 + k]) && same(r[3], m[12 + k]))
                                hit += std::format("{}{} column {}", hit.empty() ? "" : "|", fd.name, k);
                        }
                    }
                    if (!hit.empty()) { out += std::format(" {}={}", row, hit); ++found; }
                }
                REX::INFO("frame constants: the {} eye's {} (camera {}{}): {} of buffer 12's rows found:{}", a_eye ? "right" : "left", who, copies[ci].camera,
                    copies[ci].camera == world ? ", the world's" : "", found, out);
                if (copies[ci].camera != world) continue;
                for (const auto& fd : fields) {
                    const float* m = f + fd.offset / 4;
                    std::string v;
                    for (int i = 0; i < (fd.rows ? 16 : 3); ++i) v += std::format("{}{:.6g}", i == 0 ? "" : (i % 4 == 0 ? " | " : ", "), m[i]);
                    REX::INFO("frame constants: the {} eye's {} {}: {}", a_eye ? "right" : "left", who, fd.name, v);
                }
            }
        }

        // [Debug] iRightCameraBlock. The game uploads buffer 12 several times in an eye's G-buffer (a discarding map of the same buffer):
        // zqh4 saw PosAdjust go from the eye's place near the player to a place in the world's units partway through. So each upload is
        // caught as the game unmaps it, the left eye's kept in order, and the right eye's k-th compared with the block made from the
        // left eye's k-th (the 0th: what's in the buffer as the eye's G-buffer starts), made as the left eye's k-th is uploaded.
        float g_dOx = 0, g_dOy = 0, g_dPos[3]{};
        bool g_ahead = false;
        using MapFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
        using UnmapFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
        MapFn g_mapOld = nullptr;
        UnmapFn g_unmapOld = nullptr;
        ID3D11Resource* g_cb12 = nullptr;          // the game's buffer 12, as bound at a G-buffer draw; not owned
        UINT g_cb12Bytes = 0;
        UINT g_cb12Width = 0;                      // its whole size
        void* g_cb12Mapped = nullptr;              // its pointer between the game's map and unmap
        // The game's discarding maps of it are given this memory to write in, copied into the mapped memory at its unmap. The mapped
        // memory is write-combined, under DXVK the card's own where it can be: reading the upload back from there cost about 1 ms of
        // the render thread a frame (otp1a, otq1: the copy in NGVR's Unmap was 16% of its samples). Here it's read from the cache.
        std::vector<std::uint8_t> g_cb12Shadow;
        void* g_cb12Real = nullptr;                // the mapped memory the shadow goes to at the unmap
        bool g_ourMap = false;                     // the map is NGVR's own
        std::vector<float> g_cb12Now;              // what the game last put in it
        int g_gbufferEye = -1;                     // the eye whose G-buffer stage runs now
        std::vector<std::vector<float>> g_leftUploads;   // this frame's left eye: the block at its G-buffer's start, then each upload in it
        int g_rightUpload = 0;                     // the right eye's uploads in its G-buffer so far
        std::vector<std::vector<float>> g_rightMade, g_rightMadeLast;   // the right eye's made blocks by upload, this frame and last
        int g_previousCompared = 0;                // blocks whose previous frame's rows were made and compared, this window
        int g_previousMoved = 0;                   // of them, blocks whose camera moved since the last frame (the game's 31 to 34 not its 37 to 40)
        float g_previousMovedWorst = 0, g_previousMovedPlace = 0;   // in those, rows 31 to 34's largest difference, and row 36's xyz
        int g_blockFrames = 0, g_countsDiffer = 0, g_uploadsMin = 1 << 30, g_uploadsMax = 0;
        float g_blockWorst = 0;
        int g_blockWorstRow = -1, g_blockWorstUpload = -1;
        std::array<float, camerablock::kRows> g_blockRowWorst{};

        // [Debug] iSinglePassTest: the right eye's block made at the left eye's latest upload, bound at b11 for the doubled shader.
        constexpr UINT kRightCbBytes = camerablock::kRows * 16;
        ID3D11Buffer* g_rightCb = nullptr;
        // [Debug] iSinglePassReplay: the left eye's G-buffer viewport, read at its first replayed draw a frame, and the draws replayed
        bool g_replayViewport = false;
        D3D11_VIEWPORT g_replayVp{};
        std::uint64_t g_replayDraws = 0, g_replayFrames = 0;
        // Mode 3: the game's bound targets as it last set them in the left eye's G-buffer (not owned: the game keeps them), and the
        // right eye's set they map to
        ID3D11RenderTargetView* g_gameRtv[8]{};
        UINT g_gameRtvCount = 0;
        ID3D11DepthStencilView* g_gameDsv = nullptr;
        bool g_gameTargetsChanged = true, g_replayMapped = false, g_replayCleared = false;
        ID3D11RenderTargetView* g_replayRtv[8]{};
        std::uint64_t g_replaySkipped = 0, g_replayChecked = 0, g_replayCheckMiss = 0;
        bool ReplayAll() { return GetSettings().singlePassTest == 5 || GetSettings().singlePassTest == 6; }   // every draw replayed, no doubled shader
        // The camera blocks caught and made: for iRightCameraBlock's tests and for [Stereo] bSinglePass (OnePass.cpp).
        bool BlockWanted() { return GetSettings().rightCameraBlock > 0 || GetSettings().singlePass; }
        bool SinglePassOn() { return GetSettings().singlePassTest > 0 && GetSettings().rightCameraBlock > 0 && (!g_spSum.empty() || ReplayAll()); }

        // The previous frame's rows come from last frame's made block for this upload, when there was one.
        const std::vector<float>* LastMade(int a_k) { return a_k < static_cast<int>(g_rightMadeLast.size()) && !g_rightMadeLast[a_k].empty() ? &g_rightMadeLast[a_k] : nullptr; }

        // The right eye's k-th block, made from the left eye's k-th as the game uploads it, before either eye draws (as a single pass needs
        // it); with iSinglePassTest also put in g_rightCb, NGVR's buffer, for the doubled draws until the game's next upload.
        void MakeAtLeft(ID3D11DeviceContext* a_ctx, int a_k)
        {
            if (!g_ahead || a_k < 0 || a_k >= static_cast<int>(g_leftUploads.size())) return;
            const auto& left = g_leftUploads[a_k];
            if (left.size() < static_cast<std::size_t>(camerablock::kRows) * 4) return;
            if (static_cast<int>(g_rightMade.size()) <= a_k) g_rightMade.resize(a_k + 1);
            g_rightMade[a_k] = camerablock::MakeRight(left, g_dOx, g_dOy, g_dPos, LastMade(a_k));
            if (!g_rightCb || !a_ctx) return;
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(g_mapOld(a_ctx, g_rightCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                std::memcpy(m.pData, g_rightMade[a_k].data(), std::min<std::size_t>(g_rightMade[a_k].size() * sizeof(float), kRightCbBytes));
                g_unmapOld(a_ctx, g_rightCb, 0);
            }
        }

        // The right eye's k-th block against the one made at the left eye's k-th; with iRightCameraBlock 1 or 2 the made one (2: its
        // offset change doubled) written into a_write, the game's mapped block, before the GPU has it.
        void RightBlock(int a_k, const std::vector<float>& a_game, float* a_write)
        {
            if (a_k >= static_cast<int>(g_rightMade.size()) || g_rightMade[a_k].empty()) return;
            const auto& left = g_leftUploads[a_k];
            if (left.size() != a_game.size()) return;
            const std::vector<float>* last = LastMade(a_k);
            const bool previous = last != nullptr;
            g_previousCompared += previous;
            const auto& made = g_rightMade[a_k];
            // a still camera has the previous rows equal to this frame's unjittered ones, which a wrong rule would match too
            if (previous) {
                float moved = 0;
                for (int i = 0; i < 16; ++i) moved = std::max(moved, std::abs(a_game[31 * 4 + i] - a_game[37 * 4 + i]));
                if (moved > 1e-4f) {
                    ++g_previousMoved;
                    for (int i = 0; i < 16; ++i) g_previousMovedWorst = std::max(g_previousMovedWorst, std::abs(made[31 * 4 + i] - a_game[31 * 4 + i]));
                    for (int c = 0; c < 3; ++c) g_previousMovedPlace = std::max(g_previousMovedPlace, std::abs(made[36 * 4 + c] - a_game[36 * 4 + c]));
                }
            }
            for (int row = 0; row < camerablock::kRows; ++row) {
                for (int c = 0; c < camerablock::MadeColumns(row, previous); ++c) {
                    const float d = std::abs(made[row * 4 + c] - a_game[row * 4 + c]);
                    g_blockRowWorst[row] = std::max(g_blockRowWorst[row], d);
                    if (d > g_blockWorst) { g_blockWorst = d; g_blockWorstRow = row; g_blockWorstUpload = a_k; }
                }
            }
            const int mode = GetSettings().rightCameraBlock;
            if (a_write && (mode == 1 || mode == 2)) camerablock::PutMade(mode == 2 ? camerablock::MakeRight(left, 2 * g_dOx, g_dOy, g_dPos, last) : made, a_write, previous);
        }

        HRESULT STDMETHODCALLTYPE HookedMap(ID3D11DeviceContext* a_ctx, ID3D11Resource* a_resource, UINT a_sub, D3D11_MAP a_type, UINT a_flags, D3D11_MAPPED_SUBRESOURCE* a_out)
        {
            const HRESULT result = g_mapOld(a_ctx, a_resource, a_sub, a_type, a_flags, a_out);
            if (SUCCEEDED(result) && a_resource && a_resource == g_cb12 && !g_ourMap && a_out && a_type != D3D11_MAP_READ) {
                if (a_type == D3D11_MAP_WRITE_DISCARD && a_sub == 0 && g_cb12Width && a_out->pData) {
                    // the whole buffer is the game's to write; it writes it here instead
                    g_cb12Shadow.resize(g_cb12Width);
                    g_cb12Real = a_out->pData;
                    a_out->pData = g_cb12Shadow.data();
                } else {
                    g_cb12Real = nullptr;
                }
                g_cb12Mapped = a_out->pData;
            }
            return result;
        }

        void STDMETHODCALLTYPE HookedUnmap(ID3D11DeviceContext* a_ctx, ID3D11Resource* a_resource, UINT a_sub)
        {
            if (a_resource && a_resource == g_cb12 && g_cb12Mapped && !g_ourMap) {
                auto* f = static_cast<float*>(g_cb12Mapped);
                g_cb12Now.assign(f, f + g_cb12Bytes / 4);
                if (g_gbufferEye == 0) {
                    g_leftUploads.push_back(g_cb12Now);
                    MakeAtLeft(a_ctx, static_cast<int>(g_leftUploads.size()) - 1);
                } else if (g_gbufferEye == 1) RightBlock(++g_rightUpload, g_cb12Now, f);
                if (g_cb12Real) std::memcpy(g_cb12Real, g_cb12Shadow.data(), g_cb12Shadow.size());   // written, never read
                g_cb12Real = nullptr;
                g_cb12Mapped = nullptr;
            }
            g_unmapOld(a_ctx, a_resource, a_sub);
        }

        void HookMaps(ID3D11DeviceContext* a_ctx)
        {
            if (g_mapOld) return;
            auto** table = *reinterpret_cast<void***>(a_ctx);
            DWORD protect = 0;
            if (!VirtualProtect(table + 14, 2 * sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("camera block: the context's vtable can't be written"); return; }
            g_mapOld = reinterpret_cast<MapFn>(table[14]);
            g_unmapOld = reinterpret_cast<UnmapFn>(table[15]);
            table[14] = reinterpret_cast<void*>(&HookedMap);
            table[15] = reinterpret_cast<void*>(&HookedUnmap);
            VirtualProtect(table + 14, 2 * sizeof(void*), protect, &protect);
            REX::INFO("camera block: the context's Map and Unmap watched for buffer 12's uploads");
        }

        // An eye's G-buffer starts: the block in the buffer now is its 0th. For the right eye, that one's made from the left's 0th and,
        // with 1 or 2, written into the game's buffer by NGVR's own discarding map (the game's binding stays as it is).
        void BlockStageStart(ID3D11DeviceContext* a_ctx, int a_eye)
        {
            g_gbufferEye = a_eye;
            if (!g_cb12 || g_cb12Now.empty()) return;
            if (a_eye == 0) {
                g_replayViewport = false;
                if (GetSettings().singlePassReplay == 3) {
                    // what's bound as the stage starts; the hook on the game's sets follows it from here
                    ID3D11RenderTargetView* rtv[8]{};
                    ID3D11DepthStencilView* dsv = nullptr;
                    a_ctx->OMGetRenderTargets(8, rtv, &dsv);
                    g_gameRtvCount = 0;
                    for (UINT i = 0; i < 8; ++i) { g_gameRtv[i] = rtv[i]; if (rtv[i]) { g_gameRtvCount = i + 1; rtv[i]->Release(); } }
                    g_gameDsv = dsv;
                    if (dsv) dsv->Release();
                    g_gameTargetsChanged = true;
                    g_replayCleared = false;
                }
                if ((SinglePassOn() || GetSettings().singlePassReplay > 0 || GetSettings().singlePass) && !g_rightCb) {
                    ID3D11Device* device = nullptr;
                    a_ctx->GetDevice(&device);
                    D3D11_BUFFER_DESC desc{};
                    desc.ByteWidth = kRightCbBytes;
                    desc.Usage = D3D11_USAGE_DYNAMIC;
                    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                    if (device) { device->CreateBuffer(&desc, nullptr, &g_rightCb); device->Release(); }
                    REX::INFO("single pass: the right eye's camera block buffer {}", g_rightCb ? "made" : "FAILED");
                }
                g_leftUploads.assign(1, g_cb12Now);
                g_rightMade.clear();
                MakeAtLeft(a_ctx, 0);
                return;
            }
            g_rightUpload = 0;
            const int mode = GetSettings().rightCameraBlock;
            if (mode != 1 && mode != 2) { RightBlock(0, g_cb12Now, nullptr); return; }
            std::vector<float> block = g_cb12Now;
            RightBlock(0, g_cb12Now, block.data());
            D3D11_MAPPED_SUBRESOURCE m{};
            g_ourMap = true;
            if (SUCCEEDED(g_mapOld(a_ctx, g_cb12, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                std::memcpy(m.pData, block.data(), block.size() * sizeof(float));
                g_unmapOld(a_ctx, g_cb12, 0);
            }
            g_ourMap = false;
        }

        void BlockStageEnd(int a_eye)
        {
            g_gbufferEye = -1;
            if (a_eye != 1 || g_leftUploads.empty()) return;
            const int left = static_cast<int>(g_leftUploads.size()), right = g_rightUpload + 1;
            if (left != right) ++g_countsDiffer;
            g_rightMadeLast.swap(g_rightMade);
            g_uploadsMin = std::min(g_uploadsMin, left);
            g_uploadsMax = std::max(g_uploadsMax, left);
            if (++g_blockFrames >= 600) {
                std::string rows;
                for (int row = 0; row < camerablock::kRows; ++row)
                    if (g_blockRowWorst[row] > 1e-5f) rows += std::format(" {}:{:.2g}", row, g_blockRowWorst[row]);
                REX::INFO("camera block: over {} frames the left eye's G-buffer had {} to {} blocks (its start and each upload), the right's a different number in {} "
                          "frames; the right eye's made from the left's: rows 0 to 23, 28, 29, 37 to 46 and 35's xyz, and in {} blocks the previous frame's 31 to 34 "
                          "and 36's xyz from the last frame's made, within {:.3g} of the game's (row {} of block {}); rows past 1e-5:{}; the camera moved since the "
                          "last frame in {} blocks, rows 31 to 34 there within {:.3g}, 36's xyz within {:.3g}; {}",
                    g_blockFrames, g_uploadsMin, g_uploadsMax, g_countsDiffer, g_previousCompared, g_blockWorst, g_blockWorstRow, g_blockWorstUpload, rows.empty() ? " none" : rows,
                    g_previousMoved, g_previousMovedWorst, g_previousMovedPlace,
                    GetSettings().rightCameraBlock == 1 ? "the made blocks drawn with" : GetSettings().rightCameraBlock == 2 ? "the control (offset change doubled) drawn with" : "compared only");
                g_blockFrames = g_countsDiffer = g_previousCompared = g_previousMoved = 0;
                g_previousMovedWorst = g_previousMovedPlace = 0;
                g_uploadsMin = 1 << 30; g_uploadsMax = 0;
                g_blockWorst = 0; g_blockWorstRow = g_blockWorstUpload = -1;
                g_blockRowWorst = {};
            }
        }


        // [Debug] iSinglePassTest. On a test frame, each G-buffer draw of the doubled shader's game shader is drawn again: in the left eye's
        // G-buffer once with its instances doubled into the side targets (twice the eye's width; the doubled shader puts instance 0 in the
        // left half with the game's block, instance 1 in the right with g_rightCb), and in each eye's as the eye draws it into that eye's
        // reference targets. All are NGVR's, cleared on the frame, with depth written: the game's own G-buffer only tests the z-prepass's.
        // At the right eye's end the side halves are read back against the references.
        int g_spFrames = 0;
        bool g_spFrame = false;
        ID3D11DepthStencilState* g_spDepth = nullptr;
        struct SideSet
        {
            std::array<ID3D11Texture2D*, 8> tex{};
            std::array<ID3D11RenderTargetView*, 8> rtv{};
            ID3D11Texture2D* depth = nullptr;
            ID3D11DepthStencilView* dsv = nullptr;
            bool cleared = false;
        };
        struct SideTargets
        {
            bool made = false, failed = false;
            UINT count = 0, width = 0, height = 0;
            std::array<ID3D11Resource*, 8> game{};   // the game's targets they were made after; not owned
            ID3D11Resource* gameDepth = nullptr;
            std::array<DXGI_FORMAT, 8> format{};
            DXGI_FORMAT depthFormat = DXGI_FORMAT_UNKNOWN;
            SideSet sets[3];   // 0 the side targets, 1 the left eye's references, 2 the right eye's
        };
        SideTargets g_side;
        struct SideCounts { int draws[2]{}, drawn[2]{}, otherTargets = 0, viewport = 0, instanced = 0, plain = 0; };
        SideCounts g_spCounts;
        // iSinglePassTest 5, the left eye's G-buffer draws on a test frame: each draw's target set, viewports, scissor, the stages
        // beyond vertex and pixel, and why a draw wasn't replayed
        struct ReplayCensus
        {
            std::map<std::string, int> targets, viewports;
            int scissorOn = 0, hull = 0, domain = 0, geometry = 0, kinds[4]{};
            int notMade = 0, otherTarget = 0, viewFormat = 0, otherDepth = 0;
            // draws whose shaders read a G-buffer target (an index of g_side.game, 8 the depth) as a resource: under single pass's
            // substitution they'd read the game's, stale
            int readers[9]{};
            std::map<std::string, int> readerSlots;
        };
        ReplayCensus g_rc;
        std::map<ID3D11PixelShader*, int> g_spPixel;   // the pixel shaders at the left eye's drawn-again draws, this test frame
        std::set<ID3D11PixelShader*> g_spPixelDumped;
        bool g_spMoved = false;                        // this test frame's camera moved since the last frame
        int g_spMovedTests = 0, g_spLastTest = -1000;

        using spcopy::FormatBytes;   // SinglePassCopy.h's, shared with the live path (OnePass.cpp)
        using spcopy::KindOf;
        using spcopy::Depth24;
        using spcopy::TextureOf;
        using spcopy::ReadBack;

        // A set of targets like the game's bound ones, a_wide times as wide.
        bool MakeSet(ID3D11Device* a_device, ID3D11RenderTargetView* const* a_rtv, UINT a_count, ID3D11DepthStencilView* a_dsv, UINT a_wide, SideSet& a_set)
        {
            for (UINT i = 0; i < a_count; ++i) {
                ID3D11Texture2D* tex = TextureOf(a_rtv[i]);
                if (!tex) return false;
                D3D11_TEXTURE2D_DESC d{};
                tex->GetDesc(&d);
                tex->Release();
                D3D11_RENDER_TARGET_VIEW_DESC v{};
                a_rtv[i]->GetDesc(&v);
                if (v.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || d.SampleDesc.Count != 1) return false;
                d.Width *= a_wide;
                d.MipLevels = 1; d.ArraySize = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET; d.CPUAccessFlags = 0; d.MiscFlags = 0;
                v.Texture2D.MipSlice = 0;
                if (FAILED(a_device->CreateTexture2D(&d, nullptr, &a_set.tex[i])) || FAILED(a_device->CreateRenderTargetView(a_set.tex[i], &v, &a_set.rtv[i]))) return false;
            }
            ID3D11Texture2D* tex = TextureOf(a_dsv);
            if (!tex) return false;
            D3D11_TEXTURE2D_DESC d{};
            tex->GetDesc(&d);
            tex->Release();
            D3D11_DEPTH_STENCIL_VIEW_DESC v{};
            a_dsv->GetDesc(&v);
            if (v.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D || d.SampleDesc.Count != 1) return false;
            d.Width *= a_wide;
            const bool typeless = d.Format == DXGI_FORMAT_R24G8_TYPELESS || d.Format == DXGI_FORMAT_R32_TYPELESS || d.Format == DXGI_FORMAT_R32G8X24_TYPELESS;
            d.MipLevels = 1; d.ArraySize = 1; d.Usage = D3D11_USAGE_DEFAULT; d.CPUAccessFlags = 0; d.MiscFlags = 0;
            d.BindFlags = D3D11_BIND_DEPTH_STENCIL | (typeless ? D3D11_BIND_SHADER_RESOURCE : 0);   // readable for the copies
            v.Flags = 0;
            v.Texture2D.MipSlice = 0;
            return SUCCEEDED(a_device->CreateTexture2D(&d, nullptr, &a_set.depth)) && SUCCEEDED(a_device->CreateDepthStencilView(a_set.depth, &v, &a_set.dsv));
        }

        void MakeTargets(ID3D11DeviceContext* a_ctx, ID3D11RenderTargetView* const* a_rtv, UINT a_count, ID3D11DepthStencilView* a_dsv)
        {
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) { g_side.failed = true; return; }
            bool ok = MakeSet(device, a_rtv, a_count, a_dsv, 2, g_side.sets[0]) && MakeSet(device, a_rtv, a_count, a_dsv, 1, g_side.sets[1]) &&
                      MakeSet(device, a_rtv, a_count, a_dsv, 1, g_side.sets[2]);
            if (ok && !g_spDepth) {
                D3D11_DEPTH_STENCIL_DESC desc{};
                desc.DepthEnable = TRUE;
                desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
                ok = SUCCEEDED(device->CreateDepthStencilState(&desc, &g_spDepth));
            }
            std::string formats;
            if (ok) {
                g_side.count = a_count;
                for (UINT i = 0; i < a_count; ++i) {
                    ID3D11Texture2D* tex = TextureOf(a_rtv[i]);
                    D3D11_TEXTURE2D_DESC d{};
                    if (tex) { tex->GetDesc(&d); tex->Release(); }
                    g_side.game[i] = tex;
                    g_side.format[i] = d.Format;
                    g_side.width = d.Width;
                    g_side.height = d.Height;
                    formats += std::format(" {}", static_cast<int>(d.Format));
                }
                ID3D11Texture2D* tex = TextureOf(a_dsv);
                D3D11_TEXTURE2D_DESC d{};
                if (tex) { tex->GetDesc(&d); tex->Release(); }
                g_side.gameDepth = tex;
                g_side.depthFormat = d.Format;
            }
            g_side.made = ok;
            g_side.failed = !ok;
            D3D11_FEATURE_DATA_D3D11_OPTIONS3 options3{};
            const bool asked = SUCCEEDED(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS3, &options3, sizeof options3));
            REX::INFO("single pass: the device {} a viewport index from the vertex stage (D3D11_OPTIONS3{})", asked && options3.VPAndRTArrayIndexFromAnyShaderFeedingRasterizer ?
                "takes" : "doesn't say it takes", asked ? "" : " not answered");
            device->Release();
            REX::INFO("single pass: targets like the game's G-buffer's {}: {} targets{} at {}x{}, depth format {}; side targets twice as wide", ok ? "made" : "FAILED",
                a_count, formats, g_side.width, g_side.height, static_cast<int>(g_side.depthFormat));
        }

        bool SameTargets(ID3D11RenderTargetView* const* a_rtv, UINT a_count, ID3D11DepthStencilView* a_dsv)
        {
            if (a_count != g_side.count) return false;
            for (UINT i = 0; i < a_count; ++i) {
                ID3D11Texture2D* tex = TextureOf(a_rtv[i]);
                if (tex) tex->Release();
                if (tex != g_side.game[i]) return false;
            }
            ID3D11Texture2D* tex = TextureOf(a_dsv);
            if (tex) tex->Release();
            return tex == g_side.gameDepth;
        }

        void ClearSet(ID3D11DeviceContext* a_ctx, SideSet& a_set)
        {
            if (a_set.cleared) return;
            a_set.cleared = true;
            constexpr float zero[4]{};
            for (UINT i = 0; i < g_side.count; ++i) if (a_set.rtv[i]) a_ctx->ClearRenderTargetView(a_set.rtv[i], zero);
            if (a_set.dsv) a_ctx->ClearDepthStencilView(a_set.dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        }


        std::string Bands(const std::array<std::uint64_t, singlepass::kBands>& a_v)
        {
            std::string out;
            for (const auto v : a_v) out += std::format("{}{}", out.empty() ? "" : " ", v);
            return out;
        }

        void CompareSide(ID3D11DeviceContext* a_ctx)
        {
            const auto& c = g_spCounts;
            static bool s_pixelsLogged = false;   // modes 5 and 6 list their many pixel shaders on the first test frame only
            if (ReplayAll()) {
                REX::INFO("single pass: frame {}{}{}: every G-buffer draw replayed, the left eye's {} ({} replayed), the right eye's {} ({}); the left eye's not replayed: "
                          "before the side targets {}, a target outside the set {}, a view of another format {}, another depth {}; by call, indexed, plain, indexed "
                          "instanced, instanced: {} {} {} {}; scissor on in {}; hull, domain, geometry shaders bound in {}, {}, {}",
                    g_spFrames, GetSettings().singlePassTest == 6 ? " (the control: the right half with the left eye's block)" : "", g_spMoved ? " (the camera moved since the last frame)" : "",
                    c.draws[0], c.drawn[0], c.draws[1], c.drawn[1], g_rc.notMade, g_rc.otherTarget, g_rc.viewFormat, g_rc.otherDepth, g_rc.kinds[0], g_rc.kinds[1], g_rc.kinds[2],
                    g_rc.kinds[3], g_rc.scissorOn, g_rc.hull, g_rc.domain, g_rc.geometry);
                for (const auto& [key, n] : g_rc.targets) REX::INFO("single pass: the left eye's G-buffer draws into {}: {}", key, n);
                for (const auto& [key, n] : g_rc.viewports) REX::INFO("single pass: the left eye's G-buffer draws with viewports {}: {}", key, n);
                REX::INFO("single pass: the left eye's G-buffer draws reading a G-buffer target as a resource, by target 0 to {} and the depth: {} {} {} {} {} {} {} {} | {}{}",
                    g_side.count - 1, g_rc.readers[0], g_rc.readers[1], g_rc.readers[2], g_rc.readers[3], g_rc.readers[4], g_rc.readers[5], g_rc.readers[6], g_rc.readers[7],
                    g_rc.readers[8], g_rc.readerSlots.empty() ? " (none)" : "");
                for (const auto& [key, n] : g_rc.readerSlots) REX::INFO("single pass: the left eye's G-buffer draws reading {}: {}", key, n);
            } else REX::INFO("single pass: frame {}{}{}: the shader's G-buffer draws, the left eye {} ({} drawn again), the right eye {} ({}); not drawn again: other "
                      "targets {}, a viewport not at the corner {}; the shader in other calls: {} instanced, {} not indexed",
                g_spFrames, GetSettings().singlePassTest == 2 ? " (the control: the eyes' blocks swapped)" : GetSettings().singlePassTest == 3 ? " (each half by its viewport)" :
                    GetSettings().singlePassTest == 4 ? " (each half by its viewport, the left eye's on the right)" : "",
                g_spMoved ? " (the camera moved since the last frame)" : "",
                c.draws[0], c.drawn[0], c.draws[1], c.drawn[1], c.otherTargets, c.viewport, c.instanced, c.plain);
            const bool logPixels = !ReplayAll() || !s_pixelsLogged;
            s_pixelsLogged = s_pixelsLogged || ReplayAll();
            for (const auto& [ps, draws] : g_spPixel) {
                if (!logPixels) break;
                std::vector<std::uint8_t> code;
                {
                    std::scoped_lock lock(g_lock);
                    if (const auto it = g_pixelCode.find(ps); it != g_pixelCode.end()) code = it->second;
                }
                const std::string sum = code.empty() ? std::string("unknown") : Checksum(code.data(), code.size());
                REX::INFO("single pass: the left eye's drawn-again draws used pixel shader {} in {} draws ({} bytes)", sum, draws, code.size());
                if (code.empty() || !g_spPixelDumped.insert(ps).second) continue;
                const std::filesystem::path dir = "Data/F4SE/Plugins/NGVR-dumps/shaders";
                std::error_code error;
                std::filesystem::create_directories(dir, error);
                std::ofstream out(dir / std::format("ps-sp-{}.dxbc", sum.substr(0, 8)), std::ios::binary);
                out.write(reinterpret_cast<const char*>(code.data()), static_cast<std::streamsize>(code.size()));
            }
            if (!g_side.made) return;
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (!device) return;
            const int w = static_cast<int>(g_side.width), h = static_cast<int>(g_side.height);
            const int depthBytes = FormatBytes(g_side.depthFormat);
            const bool d24 = Depth24(g_side.depthFormat);
            const std::uint32_t mask = d24 ? 0x00FFFFFFu : 0xFFFFFFFFu, clear = d24 ? 0x00FFFFFFu : 0x3F800000u, nearUnits = 16;
            std::vector<std::uint8_t> side, ref;
            std::size_t sidePitch = 0, refPitch = 0;
            std::vector<std::uint8_t> same[2];
            if (depthBytes < 4 || !ReadBack(a_ctx, device, g_side.sets[0].depth, depthBytes, side, sidePitch)) {
                REX::WARN("single pass: the side depth can't be read (format {})", static_cast<int>(g_side.depthFormat));
                device->Release();
                return;
            }
            const bool swapped = GetSettings().singlePassTest == 4;   // the left eye in the side's right half
            for (int half = 0; half < 2; ++half) {
                if (!ReadBack(a_ctx, device, g_side.sets[1 + half].depth, depthBytes, ref, refPitch)) continue;
                auto s = singlepass::CompareDepth(side.data(), sidePitch, ref.data(), refPitch, w, h, swapped ? 1 - half : half, depthBytes, mask, clear, nearUnits);
                const double both = s.both ? static_cast<double>(s.both) : 1.0;
                REX::INFO("single pass: the {} half against the {} eye's own draws, depth: drawn in both {}, the same to the bit {} ({:.3f}%), within {} steps {} "
                          "({:.3f}%); drawn by the eye only {}, in the half only {}; across the eye in eighths, drawn in both [{}], within [{}], the eye's only [{}], the half's only [{}]",
                    (swapped ? 1 - half : half) ? "right" : "left", half ? "right" : "left", s.both, s.equal, 100.0 * s.equal / both, nearUnits, s.within, 100.0 * s.within / both, s.refOnly,
                    s.sideOnly, Bands(s.bandBoth), Bands(s.bandWithin), Bands(s.bandRefOnly), Bands(s.bandSideOnly));
                same[half] = std::move(s.same);
                if (ReplayAll() && d24) {
                    // the stencil's byte: drawn means not the clear's 0
                    const auto st = singlepass::CompareDepth(side.data(), sidePitch, ref.data(), refPitch, w, h, half, depthBytes, 0xFF000000u, 0, 0);
                    REX::INFO("single pass: the {} half's stencil: not 0 in both {}, the same {}; not 0 in the eye's only {}, in the half's only {}", half ? "right" : "left",
                        st.both, st.equal, st.refOnly, st.sideOnly);
                }
            }
            for (UINT i = 0; i < g_side.count; ++i) {
                const int bytes = FormatBytes(g_side.format[i]);
                if (!bytes || !ReadBack(a_ctx, device, g_side.sets[0].tex[i], bytes, side, sidePitch)) {
                    REX::INFO("single pass: target {} (format {}) not compared", i, static_cast<int>(g_side.format[i]));
                    continue;
                }
                for (int half = 0; half < 2; ++half) {
                    if (same[half].empty() || !ReadBack(a_ctx, device, g_side.sets[1 + half].tex[i], bytes, ref, refPitch)) continue;
                    const auto s = singlepass::CompareTarget(side.data(), sidePitch, ref.data(), refPitch, w, h, GetSettings().singlePassTest == 4 ? 1 - half : half, bytes,
                        KindOf(g_side.format[i]), same[half]);
                    const double n = s.compared ? static_cast<double>(s.compared) : 1.0;
                    REX::INFO("single pass: target {} (format {}), the {} eye's: of {} pixels both drew at the same depth, {} ({:.3f}%) the same to the bit, {} "
                              "({:.3f}%) every component within rounding, the worst component {:.4g} off; by rounding units within 1, 16, 256, past: {} {} {} {}",
                        i, static_cast<int>(g_side.format[i]), half ? "right" : "left", s.compared, s.equal, 100.0 * s.equal / n, s.within, 100.0 * s.within / n, s.worst,
                        s.buckets[0], s.buckets[1], s.buckets[2], s.buckets[3]);
                }
            }
            device->Release();
        }

        void LogBindCensus()
        {
            std::map<std::pair<int, std::string>, std::pair<int, std::set<std::pair<std::uintptr_t, UINT>>>> byStage;
            std::set<std::pair<std::uintptr_t, UINT>> byEye[2];
            for (const auto& [key, draws] : g_censusBinds) {
                const auto& [eye, stage, buffer, offset] = key;
                auto& s = byStage[{ eye, stage }];
                s.first += draws;
                s.second.insert({ buffer, offset });
                byEye[eye].insert({ buffer, offset });
            }
            for (const auto& [key, s] : byStage) {
                std::string pairs;
                for (const auto& [buffer, offset] : s.second) pairs += std::format(" {:x}+{}", buffer, offset);
                const auto same = g_cameraSame.find(key);
                REX::INFO("frame constants: census: the {} eye's {}: {} draws, buffer 12 at {} place{}:{}; the CPU camera state at its start {}", key.first ? "right" : "left",
                    key.second, s.first, s.second.size(), s.second.size() == 1 ? "" : "s", pairs,
                    same == g_cameraSame.end() ? "not read" : same->second ? "the eye's first" : "differs from the eye's first");
            }
            REX::INFO("frame constants: census: buffer 12 at {} place(s) in the left eye's G-buffer, {} in the right's", byEye[0].size(), byEye[1].size());
        }

        void CompareEyes(ID3D11DeviceContext* a_ctx)
        {
            const auto& l = g_snoop[0].frame;
            const auto& r = g_snoop[1].frame;
            REX::INFO("frame constants: buffer 12 is {} floats left, {} right; the same buffer in both eyes {}, at offsets {} and {}; the pixel stage's buffer 12 is the vertex stage's: left {}, right {}",
                l.size(), r.size(), g_snoop[0].frameBuffer == g_snoop[1].frameBuffer ? "yes" : "no", g_snoop[0].frameOffset, g_snoop[1].frameOffset,
                g_snoop[0].pixelFrameBuffer == g_snoop[0].frameBuffer ? "yes" : "no", g_snoop[1].pixelFrameBuffer == g_snoop[1].frameBuffer ? "yes" : "no");
            for (std::size_t row = 0; row * 4 < std::min(l.size(), r.size()); ++row) {
                float diff = 0;
                for (int c = 0; c < 4; ++c) diff = std::max(diff, std::abs(l[row * 4 + c] - r[row * 4 + c]));
                REX::INFO("frame constants: row {:2}: left ({:.6g}, {:.6g}, {:.6g}, {:.6g}) right ({:.6g}, {:.6g}, {:.6g}, {:.6g}){}", row, l[row * 4], l[row * 4 + 1], l[row * 4 + 2],
                    l[row * 4 + 3], r[row * 4], r[row * 4 + 1], r[row * 4 + 2], r[row * 4 + 3], diff == 0 ? " same" : std::format(" differs by up to {:.6g}", diff));
            }
            MapRows(0, l);
            MapRows(1, r);
            // The per-object blocks: how many of the right eye's the left eye drew too, whole and by the world rows alone.
            std::vector<std::vector<std::uint8_t>> blocks[2];
            for (int e = 0; e < 2; ++e) {
                auto& s = g_snoop[e];
                if (!s.objects) continue;
                D3D11_MAPPED_SUBRESOURCE m{};
                if (FAILED(a_ctx->Map(s.objects, 0, D3D11_MAP_READ, 0, &m))) continue;
                const auto* base = static_cast<const std::uint8_t*>(m.pData);
                for (std::size_t i = 0; i < s.objectBytes.size(); ++i)
                    blocks[e].emplace_back(base + i * kObjectBytes, base + i * kObjectBytes + s.objectBytes[i]);
                a_ctx->Unmap(s.objects, 0);
            }
            std::set<std::vector<std::uint8_t>> whole, world;
            for (const auto& b : blocks[0]) { whole.insert(b); world.insert(std::vector<std::uint8_t>(b.begin(), b.begin() + std::min<std::size_t>(48, b.size()))); }
            std::size_t sameWhole = 0, sameWorld = 0, sized = 0;
            for (const auto& b : blocks[1]) {
                if (b.size() >= 48) ++sized;
                sameWhole += whole.count(b);
                sameWorld += world.count(std::vector<std::uint8_t>(b.begin(), b.begin() + std::min<std::size_t>(48, b.size())));
            }
            // distinct blocks: a draw's block can repeat, so the counts above are of draws
            const std::set<std::vector<std::uint8_t>> rightWhole(blocks[1].begin(), blocks[1].end());
            std::size_t distinctShared = 0;
            for (const auto& b : rightWhole) distinctShared += whole.count(b);
            REX::INFO("frame constants: G-buffer draws with a buffer 2: left {}, right {}; of the right eye's, the left eye had {} the same in their first {} bytes, {} the same in their world rows (48 bytes); "
                      "distinct blocks: left {}, right {}, of the right's {} the left's too",
                blocks[0].size(), blocks[1].size(), sameWhole, kObjectBytes, sameWorld, whole.size(), rightWhole.size(), distinctShared);
            for (int e = 0; e < 2; ++e) if (g_snoop[e].objects) { g_snoop[e].objects->Release(); g_snoop[e].objects = nullptr; }
        }

        // "checksum=path,checksum=path": the path from the game's folder.
        void ReadReplacements()
        {
            const std::string& list = GetSettings().shaderReplace;
            std::size_t at = 0;
            while (at < list.size()) {
                std::size_t end = list.find(',', at);
                if (end == std::string::npos) end = list.size();
                const std::string item = list.substr(at, end - at);
                if (const auto eq = item.find('='); eq != std::string::npos && eq > 0) {
                    std::string sum = item.substr(0, eq);
                    for (auto& c : sum) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    g_replace[sum] = item.substr(eq + 1);
                }
                at = end + 1;
            }
            const std::string& sp = GetSettings().singlePassShader;
            if (const auto eq = sp.find('='); eq != std::string::npos && eq > 0) {
                g_spSum = sp.substr(0, eq);
                for (auto& c : g_spSum) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                g_spFile = sp.substr(eq + 1);
            }
        }
    }

    bool Wanted() { return GetSettings().shaderCensus || !GetSettings().shaderReplace.empty() || !GetSettings().singlePassShader.empty() || ReplayAll(); }

    void HookDevice(ID3D11Device* a_device)
    {
        if (g_createVertexShader || !a_device || !Wanted()) return;
        ReadReplacements();
        auto** table = *reinterpret_cast<void***>(a_device);
        DWORD protect = 0;
        if (!VirtualProtect(table + 12, sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("shader swap: the device's vtable can't be written"); return; }
        g_createVertexShader = reinterpret_cast<CreateVertexShaderFn>(table[12]);
        table[12] = reinterpret_cast<void*>(&HookedCreateVertexShader);
        VirtualProtect(table + 12, sizeof(void*), protect, &protect);
        REX::INFO("shader swap: watching the vertex shaders the game creates ({} to swap{}{})", g_replace.size(), GetSettings().shaderCensus ? ", census on" : "",
            g_spSum.empty() ? "" : ", one to double for single pass");
        if ((!g_spSum.empty() || ReplayAll()) && GetSettings().singlePassTest > 0 && VirtualProtect(table + 15, sizeof(void*), PAGE_READWRITE, &protect)) {
            g_createPixelShader = reinterpret_cast<CreatePixelShaderFn>(table[15]);
            table[15] = reinterpret_cast<void*>(&HookedCreatePixelShader);
            VirtualProtect(table + 15, sizeof(void*), protect, &protect);
            REX::INFO("single pass: the pixel shaders' bytecode kept, for the ones the tested draws use");
        }
    }

    void CountDraw(ID3D11DeviceContext* a_ctx)
    {
        ID3D11VertexShader* vs = nullptr;
        a_ctx->VSGetShader(&vs, nullptr, nullptr);
        std::scoped_lock lock(g_lock);
        ++g_draws[vs];
        if (vs) vs->Release();
    }

    ID3D11Buffer* RightBlockBuffer() { return g_rightCb; }
    ID3D11Buffer* GameBlockBuffer() { return static_cast<ID3D11Buffer*>(g_cb12); }   // a buffer: SnoopDraw took it from VSGetConstantBuffers
    bool BlocksReady() { return g_rightCb && g_cb12 && g_ahead && !g_rightMade.empty() && !g_rightMade.back().empty(); }
    const std::vector<float>& GameBlockNow() { return g_cb12Now; }

    std::vector<float> FinishRightBlocks(ID3D11DeviceContext* a_ctx, bool a_write, bool a_keep)
    {
        std::vector<float> block;
        if (!g_rightMade.empty() && !g_rightMade.back().empty()) {
            // the made block for the left eye's last upload: the right eye's own last upload would have left its like in the buffer
            block = g_rightMade.back();
            if (block.size() * sizeof(float) > g_cb12Bytes) block.resize(g_cb12Bytes / sizeof(float));
            if (a_write && g_cb12 && g_mapOld && a_ctx) {
                D3D11_MAPPED_SUBRESOURCE m{};
                g_ourMap = true;
                if (SUCCEEDED(g_mapOld(a_ctx, g_cb12, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                    std::vector<float> all = g_cb12Now;   // past the block's rows, what the game last put there
                    all.resize(g_cb12Bytes / sizeof(float));
                    std::memcpy(all.data(), block.data(), block.size() * sizeof(float));
                    std::memcpy(m.pData, all.data(), all.size() * sizeof(float));
                    g_unmapOld(a_ctx, g_cb12, 0);
                    g_cb12Now = all;
                }
                g_ourMap = false;
            }
        }
        if (a_keep) g_rightMadeLast.swap(g_rightMade);   // as the right eye's G-buffer end does: the previous frame's rows next frame
        return block;
    }

    bool Snooping() { return g_snoopEye >= 0 || g_censusStage || (!g_cb12 && g_gbufferEye >= 0 && BlockWanted()); }   // every draw: the cheap tests first

    void EyesAhead(float a_dOffsetX, float a_dOffsetY, const float a_dPos[3])
    {
        g_dOx = a_dOffsetX;
        g_dOy = a_dOffsetY;
        for (int i = 0; i < 3; ++i) g_dPos[i] = a_dPos[i];
        g_ahead = true;
    }

    namespace { void CopyTest(ID3D11DeviceContext* a_ctx); }   // [Debug] iSinglePassCopy, below

    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin, const char* a_stage)
    {
        if (!a_ctx) return;
        // A frame's first G-buffer stage: the left eye's, after the right eye's or none. The snoop's frame starts there.
        static int s_lastEye = -1;
        const bool frameStart = a_begin && a_eye == 0 && s_lastEye != 0;
        if (a_begin) s_lastEye = a_eye;
        if (BlockWanted()) {
            HookMaps(a_ctx);
            if (a_begin) BlockStageStart(a_ctx, a_eye);
            else BlockStageEnd(a_eye);
        }
        if (GetSettings().singlePass) {
            if (a_eye == 0) { if (a_begin) onepass::LeftBegin(a_ctx); else onepass::LeftEnd(a_ctx); }
            else if (a_eye == 1 && !a_begin) onepass::RightEnd(a_ctx);
        }
        if (GetSettings().singlePassCopy > 0 && !a_begin && a_eye == 0) CopyTest(a_ctx);
        if (SinglePassOn()) {
            if (frameStart) {
                // every 600 frames from the 300th, and up to 5 frames whose camera moved since the last frame (the left eye's block at its
                // G-buffer's start: the previous frame's unjittered rows 31 to 34 not this frame's 37 to 40), 30 frames apart at least
                bool moved = false;
                if (g_cb12Now.size() >= static_cast<std::size_t>(camerablock::kRows) * 4)
                    for (int i = 0; i < 16; ++i) moved = moved || std::abs(g_cb12Now[31 * 4 + i] - g_cb12Now[37 * 4 + i]) > 1e-4f;
                ++g_spFrames;
                const bool scheduled = g_spFrames % 600 == 300;
                const bool movedTest = moved && g_spMovedTests < 5 && g_spFrames - g_spLastTest >= 30;
                g_spFrame = scheduled || movedTest;
                if (g_spFrame) {
                    g_spMoved = moved;
                    g_spMovedTests += movedTest && !scheduled;
                    g_spLastTest = g_spFrames;
                    g_spCounts = {};
                    g_rc = {};
                    g_spPixel.clear();
                    for (auto& set : g_side.sets) set.cleared = false;
                }
            }
            if (!a_begin && a_eye == 1 && g_spFrame) {
                CompareSide(a_ctx);
                g_spFrame = false;
            }
        } else if (GetSettings().singlePassTest > 0 && frameStart) {
            static bool s_told = false;
            if (!s_told) REX::WARN("single pass: iSinglePassTest needs iRightCameraBlock=1 and sSinglePassShader; nothing tested");
            s_told = true;
        }
        if (GetSettings().singlePassReplay > 0 && !a_begin && a_eye == 1 && ++g_replayFrames % 600 == 0) {
            const int mode = GetSettings().singlePassReplay;
            REX::INFO("single pass: replay {}: {:.1f} of the left eye's G-buffer draws a frame {} with the right eye's block, over 600 frames{}{}", mode,
                g_replayDraws / 600.0, mode == 1 ? "drawn again" : mode == 3 ? "drawn again into the right eye's own set" : "given the binds alone", g_rightCb ? "" : " (no right block buffer)",
                mode == 3 ? std::format("; not replayed {:.1f} a frame; the followed binding was what's bound at {} of {} checks", g_replaySkipped / 600.0, g_replayChecked - g_replayCheckMiss, g_replayChecked) : "");
            g_replayDraws = g_replaySkipped = 0;
        }
        if (!GetSettings().logFrameConstants) return;
        if (a_begin) {
            // the census's frame: from the snoop's left eye to the next frame's left eye
            if (frameStart && g_censusPhase == 0 && g_snoopState == 0 && g_snoopFrames == 299) g_censusPhase = 1;
            else if (a_eye == 1 && g_censusPhase == 1) g_censusPhase = 2;
            else if (a_eye == 0 && g_censusPhase == 2) { g_censusPhase = 3; LogBindCensus(); }
            if (g_censusPhase == 1 || g_censusPhase == 2) {
                const int e = g_censusPhase - 1;
                g_censusStage = a_stage;
                {
                    const auto now = CopyCameras();
                    if (!g_cameraHave[e]) { g_cameraFirst[e] = now; g_cameraHave[e] = true; }
                    const bool same = SameCameras(now, g_cameraFirst[e]);
                    const auto key = std::make_pair(e, std::string(a_stage ? a_stage : "?"));
                    const auto it = g_cameraSame.find(key);
                    g_cameraSame[key] = it == g_cameraSame.end() ? same : (it->second && same);
                }
            }
        } else {
            g_censusStage = nullptr;
        }
        if (g_snoopState == 4) return;
        if (a_begin) {
            if (frameStart && g_snoopState == 0 && ++g_snoopFrames == 300) g_snoopState = 1;
            const bool mine = (a_eye == 0 && g_snoopState == 1) || (a_eye == 1 && g_snoopState == 2);
            if (!mine) return;
            if (a_eye == 1) g_snoopState = 3;
            auto& s = g_snoop[a_eye];
            g_snoopFrameNext = true;
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            if (device) { s.objects = MakeStaging(device, kObjectBytes * kObjectMax); device->Release(); }
            g_snoopEye = a_eye;
        } else if (g_snoopEye == a_eye) {
            g_snoopEye = -1;
            if (a_eye == 0) g_snoopState = 2;
            else { CompareEyes(a_ctx); g_snoopState = 4; }
        }
    }

    bool SideWanted() { return g_spFrame && g_gbufferEye >= 0; }

    namespace
    {
        // The same draw again through the context's own calls.
        void DrawAgain(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)
        {
            switch (a_args.kind) {
            case DrawKind::Indexed:
                if (a_originals.drawIndexed) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT)>(a_originals.drawIndexed)(a_ctx, a_args.count, a_args.start, a_args.base);
                break;
            case DrawKind::Plain:
                if (a_originals.draw) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT)>(a_originals.draw)(a_ctx, a_args.count, a_args.start);
                break;
            case DrawKind::IndexedInstanced:
                if (a_originals.drawIndexedInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT)>(a_originals.drawIndexedInstanced)(a_ctx, a_args.count,
                        a_args.instances, a_args.start, a_args.base, a_args.startInstance);
                break;
            case DrawKind::Instanced:
                if (a_originals.drawInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT)>(a_originals.drawInstanced)(a_ctx, a_args.count, a_args.instances,
                        a_args.start, a_args.startInstance);
                break;
            }
        }

        // A bound target described for the census: its slot in the side set (G0 to G5) or its format and size.
        std::string Describe(ID3D11View* a_view)
        {
            ID3D11Texture2D* tex = TextureOf(a_view);
            if (!tex) return "?";
            tex->Release();
            for (UINT j = 0; j < g_side.count; ++j) if (g_side.game[j] == tex) return std::format("G{}", j);
            if (tex == g_side.gameDepth) return "D";
            D3D11_TEXTURE2D_DESC d{};
            tex->GetDesc(&d);
            return std::format("f{} {}x{}", static_cast<int>(d.Format), d.Width, d.Height);
        }

        // [Debug] iSinglePassTest 5: every G-buffer draw replayed. The left eye's: into the side's left half as the game draws it, into
        // its right half with the viewport moved and the right eye's made block at the vertex stage's buffer 12, and into the left
        // eye's references; the right eye's into its references. The game's own shaders and states throughout, so the stencil is
        // drawn too. Targets are matched to the side set by resource, so a draw binding a part of the set is replayed too.
        void SideReplay(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)
        {
            const int eye = g_gbufferEye;
            if (!g_spFrame || eye < 0 || eye > 1) return;
            ++g_spCounts.draws[eye];
            ID3D11RenderTargetView* rtv[8]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(8, rtv, &dsv);
            UINT count = 0;
            for (UINT i = 0; i < 8; ++i) if (rtv[i]) count = i + 1;
            D3D11_VIEWPORT vps[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
            UINT viewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
            a_ctx->RSGetViewports(&viewports, vps);
            D3D11_RECT rects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
            UINT scissors = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
            a_ctx->RSGetScissorRects(&scissors, rects);
            bool scissorOn = false;
            {
                ID3D11RasterizerState* rs = nullptr;
                a_ctx->RSGetState(&rs);
                if (rs) { D3D11_RASTERIZER_DESC d{}; rs->GetDesc(&d); scissorOn = d.ScissorEnable; rs->Release(); }
            }
            auto release = [&] { for (auto* v : rtv) if (v) v->Release(); if (dsv) dsv->Release(); };
            if (eye == 0) {
                std::string key;
                for (UINT i = 0; i < count; ++i) key += rtv[i] ? Describe(rtv[i]) + " " : "- ";
                key += dsv ? "depth " + Describe(dsv) : "no depth";
                ++g_rc.targets[key];
                ++g_rc.viewports[viewports ? std::format("{} at {},{} {}x{}", viewports, vps[0].TopLeftX, vps[0].TopLeftY, vps[0].Width, vps[0].Height) : "none"];
                g_rc.scissorOn += scissorOn;
                ID3D11HullShader* hs = nullptr;
                ID3D11DomainShader* ds = nullptr;
                ID3D11GeometryShader* gs = nullptr;
                a_ctx->HSGetShader(&hs, nullptr, nullptr);
                a_ctx->DSGetShader(&ds, nullptr, nullptr);
                a_ctx->GSGetShader(&gs, nullptr, nullptr);
                g_rc.hull += hs != nullptr; g_rc.domain += ds != nullptr; g_rc.geometry += gs != nullptr;
                if (hs) hs->Release();
                if (ds) ds->Release();
                if (gs) gs->Release();
                ++g_rc.kinds[static_cast<int>(a_args.kind)];
                if (g_side.made) {
                    auto census = [&](const char* a_stage, ID3D11ShaderResourceView* const* a_srv, UINT a_n) {
                        bool any[9]{};
                        for (UINT i = 0; i < a_n; ++i) {
                            if (!a_srv[i]) continue;
                            ID3D11Resource* res = nullptr;
                            a_srv[i]->GetResource(&res);
                            int which = res && res == g_side.gameDepth ? 8 : -1;
                            for (UINT k = 0; k < g_side.count && which < 0; ++k) if (res == g_side.game[k]) which = static_cast<int>(k);
                            if (res) res->Release();
                            if (which < 0) continue;
                            any[which] = true;
                            ++g_rc.readerSlots[std::format("{} t{} {}", a_stage, i, which == 8 ? std::string("depth") : std::format("target {}", which))];
                        }
                        for (int k = 0; k < 9; ++k) g_rc.readers[k] += any[k];
                    };
                    ID3D11ShaderResourceView* srv[32]{};
                    a_ctx->PSGetShaderResources(0, 32, srv);
                    census("ps", srv, 32);
                    for (auto*& v : srv) if (v) { v->Release(); v = nullptr; }
                    a_ctx->VSGetShaderResources(0, 32, srv);
                    census("vs", srv, 32);
                    for (auto* v : srv) if (v) v->Release();
                }
                ID3D11PixelShader* ps = nullptr;
                a_ctx->PSGetShader(&ps, nullptr, nullptr);
                ++g_spPixel[ps];
                if (ps) ps->Release();
            }
            if (!g_side.made && !g_side.failed && count >= 6 && dsv) {
                bool full = true;
                for (UINT i = 0; i < count; ++i) full = full && rtv[i];
                if (full) MakeTargets(a_ctx, rtv, count, dsv);
            }
            if (!g_side.made) { if (eye == 0) ++g_rc.notMade; release(); return; }
            // each bound slot's side target, by resource; the view's format must be the side's
            int index[8]{};
            bool ok = true;
            for (UINT i = 0; i < count && ok; ++i) {
                index[i] = -1;
                if (!rtv[i]) continue;
                ID3D11Texture2D* tex = TextureOf(rtv[i]);
                if (tex) tex->Release();
                for (UINT j = 0; j < g_side.count; ++j) if (g_side.game[j] == tex) index[i] = static_cast<int>(j);
                if (index[i] < 0) { ok = false; if (eye == 0) ++g_rc.otherTarget; break; }
                D3D11_RENDER_TARGET_VIEW_DESC v{}, s{};
                rtv[i]->GetDesc(&v);
                g_side.sets[0].rtv[index[i]]->GetDesc(&s);
                if (v.Format != s.Format) { ok = false; if (eye == 0) ++g_rc.viewFormat; }
            }
            if (ok && dsv) {
                ID3D11Texture2D* tex = TextureOf(dsv);
                if (tex) tex->Release();
                if (tex != g_side.gameDepth) { ok = false; if (eye == 0) ++g_rc.otherDepth; }
            }
            if (!ok) { release(); return; }
            using OmSetFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
            auto bindSet = [&](SideSet& a_set) {
                ClearSet(a_ctx, a_set);
                ID3D11RenderTargetView* views[8]{};
                for (UINT i = 0; i < count; ++i) views[i] = index[i] >= 0 ? a_set.rtv[index[i]] : nullptr;
                if (a_originals.omSet) reinterpret_cast<OmSetFn>(a_originals.omSet)(a_ctx, count, views, dsv ? a_set.dsv : nullptr);
                else a_ctx->OMSetRenderTargets(count, views, dsv ? a_set.dsv : nullptr);
            };
            if (eye == 0) {
                bindSet(g_side.sets[0]);
                DrawAgain(a_ctx, a_args, a_originals);   // the left half, as the game drew it
                // the right half: the viewport and scissor moved by an eye's width, the right eye's block at buffer 12
                D3D11_VIEWPORT moved[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
                D3D11_RECT movedRects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
                for (UINT i = 0; i < viewports; ++i) { moved[i] = vps[i]; moved[i].TopLeftX += static_cast<float>(g_side.width); }
                for (UINT i = 0; i < scissors; ++i) { movedRects[i] = rects[i]; movedRects[i].left += static_cast<LONG>(g_side.width); movedRects[i].right += static_cast<LONG>(g_side.width); }
                a_ctx->RSSetViewports(viewports, moved);
                a_ctx->RSSetScissorRects(scissors, movedRects);
                ID3D11Buffer* cb = nullptr;
                UINT first = 0, constants = 0;
                ID3D11DeviceContext1* ctx1 = nullptr;
                if (FAILED(a_ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&ctx1)))) ctx1 = nullptr;
                if (ctx1) ctx1->VSGetConstantBuffers1(12, 1, &cb, &first, &constants);
                else a_ctx->VSGetConstantBuffers(12, 1, &cb);
                ID3D11Buffer* right = GetSettings().singlePassTest == 6 ? cb : g_rightCb;   // 6, the control: the left eye's block in the right half
                a_ctx->VSSetConstantBuffers(12, 1, &right);
                DrawAgain(a_ctx, a_args, a_originals);
                if (ctx1 && first) ctx1->VSSetConstantBuffers1(12, 1, &cb, &first, &constants);
                else a_ctx->VSSetConstantBuffers(12, 1, &cb);
                if (cb) cb->Release();
                if (ctx1) ctx1->Release();
                a_ctx->RSSetViewports(viewports, vps);
                a_ctx->RSSetScissorRects(scissors, rects);
            }
            bindSet(g_side.sets[1 + eye]);
            DrawAgain(a_ctx, a_args, a_originals);
            ++g_spCounts.drawn[eye];
            if (a_originals.omSet) reinterpret_cast<OmSetFn>(a_originals.omSet)(a_ctx, 8, rtv, dsv);
            else a_ctx->OMSetRenderTargets(8, rtv, dsv);
            release();
        }
    }

    void SideDraw(ID3D11DeviceContext* a_ctx, unsigned a_count, unsigned a_start, int a_base, const Originals& a_originals);
    void SideOther(ID3D11DeviceContext* a_ctx, bool a_instanced);

    namespace
    {
        // The stencil bits the G-buffer writes: 0, 1 and 129 (HANDOFF, borrowing's stencil census). The copy test compares every bit.
        constexpr unsigned kStencilBits = 0x81;
        int g_copyFrames = 0;

        // [Debug] iSinglePassCopy: at the left eye's G-buffer end, the game's targets out to the side's right half, cleared, and back.
        void CopyTest(ID3D11DeviceContext* a_ctx)
        {
            const int mode = GetSettings().singlePassCopy;
            ID3D11RenderTargetView* rtv[8]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(8, rtv, &dsv);
            auto release = [&] { for (auto* v : rtv) if (v) v->Release(); if (dsv) dsv->Release(); };
            UINT count = 0;
            while (count < 8 && rtv[count]) ++count;
            if (!g_side.made && !g_side.failed && count >= 6 && dsv) MakeTargets(a_ctx, rtv, count, dsv);
            if (!g_side.made || !dsv || !SameTargets(rtv, count, dsv)) {
                static int s_told = 0;
                if (s_told++ < 3) REX::WARN("single pass: copy: the targets bound at the left eye's G-buffer end aren't the side set's ({} bound); not copied", count);
                release();
                return;
            }
            ID3D11Device* device = nullptr;
            a_ctx->GetDevice(&device);
            const bool test = ++g_copyFrames % 600 == 300 && mode != 3;   // 3: no checks, for timing
            const int w = static_cast<int>(g_side.width), h = static_cast<int>(g_side.height);
            const int depthBytes = FormatBytes(g_side.depthFormat);
            std::vector<std::vector<std::uint8_t>> before(count + 1);
            std::size_t pitch = 0;
            if (test && device) {
                for (UINT i = 0; i < count; ++i) ReadBack(a_ctx, device, static_cast<ID3D11Texture2D*>(g_side.game[i]), FormatBytes(g_side.format[i]), before[i], pitch);
                ReadBack(a_ctx, device, static_cast<ID3D11Texture2D*>(g_side.gameDepth), depthBytes, before[count], pitch);
            }
            gputimer::StageStamp(0, "sp.draws");
            auto& side = g_side.sets[0];
            bool ok = true;
            for (UINT i = 0; i < count; ++i) a_ctx->CopySubresourceRegion(side.tex[i], 0, g_side.width, 0, 0, g_side.game[i], 0, nullptr);
            ok = spcopy::CopyDepth(a_ctx, static_cast<ID3D11Texture2D*>(g_side.gameDepth), side.dsv, 0, w, w, h, kStencilBits);
            constexpr float zero[4]{};
            for (UINT i = 0; i < count; ++i) a_ctx->ClearRenderTargetView(rtv[i], zero);
            a_ctx->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
            gputimer::StageStamp(0, "sp.out");
            if ((mode == 1 || mode == 3) && ok) {
                const D3D11_BOX box{ g_side.width, 0, 0, 2 * g_side.width, g_side.height, 1 };
                for (UINT i = 0; i < count; ++i) a_ctx->CopySubresourceRegion(g_side.game[i], 0, 0, 0, 0, side.tex[i], 0, &box);
                ok = spcopy::CopyDepth(a_ctx, side.depth, dsv, w, 0, w, h, kStencilBits);
            }
            if (test && device) {
                std::string line;
                std::vector<std::uint8_t> after;
                for (UINT i = 0; i <= count; ++i) {
                    const int bytes = i < count ? FormatBytes(g_side.format[i]) : depthBytes;
                    auto* tex = static_cast<ID3D11Texture2D*>(i < count ? g_side.game[i] : g_side.gameDepth);
                    if (!bytes || before[i].empty() || !ReadBack(a_ctx, device, tex, bytes, after, pitch) || after.size() != before[i].size()) { line += i < count ? std::format(" {} -", i) : " depth -"; continue; }
                    std::uint64_t same = 0, stencilSame = 0;
                    unsigned stencilBits = 0;
                    for (std::size_t p = 0; p + bytes <= after.size(); p += bytes) {
                        same += std::memcmp(after.data() + p, before[i].data() + p, bytes) == 0;
                        if (i == count && bytes == 4) { stencilSame += after[p + 3] == before[i][p + 3]; stencilBits |= before[i][p + 3]; }
                    }
                    const double n = static_cast<double>(after.size() / bytes);
                    line += i < count ? std::format(" {} {:.3f}%", i, 100.0 * same / n) : std::format(" depth and stencil {:.3f}%, the stencil alone {:.3f}% (its bits before: {:#x})",
                        100.0 * same / n, 100.0 * stencilSame / n, stencilBits);
                }
                REX::INFO("single pass: copy {}{}: the game's G-buffer after against before, the same to the bit:{}", g_copyFrames, mode == 2 ? " (the control: not copied back)" : "", line);
            }
            if (!ok) {
                static int s_told = 0;
                if (s_told++ < 3) REX::WARN("single pass: copy: the depth copy failed");
            }
            if (device) device->Release();
            release();
        }
    }

    void SideAfter(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)
    {
        if (ReplayAll()) SideReplay(a_ctx, a_args, a_originals);
        else if (a_args.kind == DrawKind::Indexed) SideDraw(a_ctx, a_args.count, a_args.start, a_args.base, a_originals);
        else SideOther(a_ctx, a_args.kind == DrawKind::IndexedInstanced || a_args.kind == DrawKind::Instanced);
    }

    bool ReplayWanted() { return g_gbufferEye == 0 && g_rightCb && g_cb12 && GetSettings().singlePassReplay > 0; }

    void NoteTargets(unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
    {
        if (g_gbufferEye != 0 || GetSettings().singlePassReplay != 3) return;
        g_gameRtvCount = 0;
        for (UINT i = 0; i < 8; ++i) {
            g_gameRtv[i] = i < a_count && a_rtvs ? a_rtvs[i] : nullptr;
            if (g_gameRtv[i]) g_gameRtvCount = i + 1;
        }
        g_gameDsv = a_dsv;
        g_gameTargetsChanged = true;
    }

    namespace
    {
        // Mode 3: the game's draw again into the right eye's own set (the side's right-eye references, the eye's size), switched to and back.
        void ReplayOwnSet(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)
        {
            using OmSetFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
            if (!g_side.made && !g_side.failed && g_gameRtvCount >= 6 && g_gameDsv) {
                bool full = true;
                for (UINT i = 0; i < g_gameRtvCount; ++i) full = full && g_gameRtv[i];
                if (full) MakeTargets(a_ctx, g_gameRtv, g_gameRtvCount, g_gameDsv);
            }
            if (!g_side.made || !a_originals.omSet) { ++g_replaySkipped; return; }
            if (g_gameTargetsChanged) {
                g_gameTargetsChanged = false;
                g_replayMapped = g_gameDsv != nullptr;
                for (UINT i = 0; i < 8; ++i) {
                    g_replayRtv[i] = nullptr;
                    if (!g_gameRtv[i]) continue;
                    ID3D11Texture2D* tex = TextureOf(g_gameRtv[i]);
                    if (tex) tex->Release();
                    int j = -1;
                    for (UINT k = 0; k < g_side.count; ++k) if (g_side.game[k] == tex) j = static_cast<int>(k);
                    if (j < 0) { g_replayMapped = false; break; }
                    g_replayRtv[i] = g_side.sets[2].rtv[j];
                }
                if (g_replayMapped) {
                    ID3D11Texture2D* tex = TextureOf(g_gameDsv);
                    if (tex) tex->Release();
                    g_replayMapped = tex == g_side.gameDepth;
                }
            }
            if (!g_replayMapped) { ++g_replaySkipped; return; }
            // every 600 frames, whether the followed binding is what's bound
            if (g_replayFrames % 600 == 299) {
                ID3D11RenderTargetView* rtv[8]{};
                ID3D11DepthStencilView* dsv = nullptr;
                a_ctx->OMGetRenderTargets(8, rtv, &dsv);
                bool same = dsv == g_gameDsv;
                for (UINT i = 0; i < 8; ++i) { same = same && rtv[i] == g_gameRtv[i]; if (rtv[i]) rtv[i]->Release(); }
                if (dsv) dsv->Release();
                ++g_replayChecked;
                g_replayCheckMiss += !same;
            }
            auto& set = g_side.sets[2];
            if (!g_replayCleared) {
                g_replayCleared = true;
                a_ctx->ClearDepthStencilView(set.dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
            }
            auto omSet = reinterpret_cast<OmSetFn>(a_originals.omSet);
            ID3D11Buffer* right = g_rightCb;
            ID3D11Buffer* game = static_cast<ID3D11Buffer*>(g_cb12);
            omSet(a_ctx, g_gameRtvCount, g_replayRtv, set.dsv);
            a_ctx->VSSetConstantBuffers(12, 1, &right);
            DrawAgain(a_ctx, a_args, a_originals);
            a_ctx->VSSetConstantBuffers(12, 1, &game);
            omSet(a_ctx, g_gameRtvCount, g_gameRtv, g_gameDsv);
            ++g_replayDraws;
        }
    }

    void Replay(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals)
    {
        if (GetSettings().singlePassReplay == 3) { ReplayOwnSet(a_ctx, a_args, a_originals); return; }
        if (!g_replayViewport) {
            UINT n = 1;
            a_ctx->RSGetViewports(&n, &g_replayVp);
            g_replayViewport = true;
        }
        ID3D11Buffer* right = g_rightCb;
        ID3D11Buffer* game = static_cast<ID3D11Buffer*>(g_cb12);   // a buffer: SnoopDraw took it from VSGetConstantBuffers
        a_ctx->VSSetConstantBuffers(12, 1, &right);
        a_ctx->RSSetViewports(1, &g_replayVp);
        if (GetSettings().singlePassReplay == 1) {
            switch (a_args.kind) {
            case DrawKind::Indexed:
                if (a_originals.drawIndexed) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT)>(a_originals.drawIndexed)(a_ctx, a_args.count, a_args.start, a_args.base);
                break;
            case DrawKind::Plain:
                if (a_originals.draw) reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT)>(a_originals.draw)(a_ctx, a_args.count, a_args.start);
                break;
            case DrawKind::IndexedInstanced:
                if (a_originals.drawIndexedInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT)>(a_originals.drawIndexedInstanced)(a_ctx, a_args.count,
                        a_args.instances, a_args.start, a_args.base, a_args.startInstance);
                break;
            case DrawKind::Instanced:
                if (a_originals.drawInstanced)
                    reinterpret_cast<void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT)>(a_originals.drawInstanced)(a_ctx, a_args.count, a_args.instances,
                        a_args.start, a_args.startInstance);
                break;
            }
        }
        a_ctx->VSSetConstantBuffers(12, 1, &game);
        a_ctx->RSSetViewports(1, &g_replayVp);
        ++g_replayDraws;
    }

    void SideOther(ID3D11DeviceContext* a_ctx, bool a_instanced)
    {
        ID3D11VertexShader* vs = nullptr;
        a_ctx->VSGetShader(&vs, nullptr, nullptr);
        if (!vs) return;
        bool doubled = false;
        {
            std::scoped_lock lock(g_lock);
            doubled = g_doubled.contains(vs);
        }
        vs->Release();
        if (doubled) ++(a_instanced ? g_spCounts.instanced : g_spCounts.plain);
    }

    void SideDraw(ID3D11DeviceContext* a_ctx, unsigned a_count, unsigned a_start, int a_base, const Originals& a_originals)
    {
        const int eye = g_gbufferEye;
        if (!g_spFrame || eye < 0 || eye > 1) return;
        ID3D11VertexShader* vs = nullptr;
        a_ctx->VSGetShader(&vs, nullptr, nullptr);
        ID3D11VertexShader* doubled = nullptr;
        if (vs) {
            std::scoped_lock lock(g_lock);
            if (const auto it = g_doubled.find(vs); it != g_doubled.end()) doubled = it->second;
        }
        if (!doubled) { if (vs) vs->Release(); return; }
        ++g_spCounts.draws[eye];
        ID3D11RenderTargetView* rtv[8]{};
        ID3D11DepthStencilView* dsv = nullptr;
        a_ctx->OMGetRenderTargets(8, rtv, &dsv);
        UINT count = 0;
        while (count < 8 && rtv[count]) ++count;
        bool ok = count > 0 && dsv;
        if (ok && !g_side.made && !g_side.failed) MakeTargets(a_ctx, rtv, count, dsv);
        ok = ok && g_side.made && SameTargets(rtv, count, dsv);
        if (!ok) ++g_spCounts.otherTargets;
        D3D11_VIEWPORT vps[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        UINT viewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        a_ctx->RSGetViewports(&viewports, vps);
        if (ok && (viewports < 1 || vps[0].TopLeftX != 0 || vps[0].TopLeftY != 0)) { ok = false; ++g_spCounts.viewport; }
        if (ok) {
            using DrawIndexedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
            using DrawIndexedInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
            using OmSetFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
            using SetDepthFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);
            auto drawIndexed = [&](UINT n, UINT s, INT b) {
                if (a_originals.drawIndexed) reinterpret_cast<DrawIndexedFn>(a_originals.drawIndexed)(a_ctx, n, s, b); else a_ctx->DrawIndexed(n, s, b);
            };
            auto drawDoubled = [&](UINT n, UINT s, INT b) {
                if (a_originals.drawIndexedInstanced) reinterpret_cast<DrawIndexedInstancedFn>(a_originals.drawIndexedInstanced)(a_ctx, n, 2, s, b, 0);
                else a_ctx->DrawIndexedInstanced(n, 2, s, b, 0);
            };
            auto omSet = [&](UINT n, ID3D11RenderTargetView* const* v, ID3D11DepthStencilView* d) {
                if (a_originals.omSet) reinterpret_cast<OmSetFn>(a_originals.omSet)(a_ctx, n, v, d); else a_ctx->OMSetRenderTargets(n, v, d);
            };
            auto setDepth = [&](ID3D11DepthStencilState* s, UINT r) {
                if (a_originals.setDepth) reinterpret_cast<SetDepthFn>(a_originals.setDepth)(a_ctx, s, r); else a_ctx->OMSetDepthStencilState(s, r);
            };
            D3D11_RECT rects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
            UINT scissors = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
            a_ctx->RSGetScissorRects(&scissors, rects);
            ID3D11DepthStencilState* depthState = nullptr;
            UINT stencilRef = 0;
            a_ctx->OMGetDepthStencilState(&depthState, &stencilRef);
            ID3D11Buffer* cb[2]{};   // b11, b12
            UINT first[2]{}, constants[2]{};
            ID3D11DeviceContext1* ctx1 = nullptr;
            if (FAILED(a_ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&ctx1)))) ctx1 = nullptr;
            if (ctx1) ctx1->VSGetConstantBuffers1(11, 2, cb, first, constants);
            else a_ctx->VSGetConstantBuffers(11, 2, cb);
            setDepth(g_spDepth, 0);
            if (eye == 0) {
                ID3D11PixelShader* ps = nullptr;
                a_ctx->PSGetShader(&ps, nullptr, nullptr);
                ++g_spPixel[ps];
                if (ps) ps->Release();
                auto& s = g_side.sets[0];
                ClearSet(a_ctx, s);
                omSet(count, s.rtv.data(), s.dsv);
                if (const int mode = GetSettings().singlePassTest; mode == 3 || mode == 4) {
                    // the shader picks the half by its viewport index: the eye's own viewport in each half (4: the halves swapped, the
                    // left eye's on the right)
                    const int leftHalf = mode == 4 ? 1 : 0;
                    D3D11_VIEWPORT halves[2]{ vps[0], vps[0] };
                    halves[0].TopLeftX += static_cast<float>(leftHalf * g_side.width);
                    halves[1].TopLeftX += static_cast<float>((1 - leftHalf) * g_side.width);
                    a_ctx->RSSetViewports(2, halves);
                    auto rectAt = [&](int a_half) { return D3D11_RECT{ static_cast<LONG>(a_half * g_side.width), 0, static_cast<LONG>((a_half + 1) * g_side.width), static_cast<LONG>(g_side.height) }; };
                    const D3D11_RECT rects2[2]{ rectAt(leftHalf), rectAt(1 - leftHalf) };
                    a_ctx->RSSetScissorRects(2, rects2);
                } else {
                    D3D11_VIEWPORT wide = vps[0];
                    wide.Width *= 2;
                    a_ctx->RSSetViewports(1, &wide);
                    const D3D11_RECT all{ 0, 0, static_cast<LONG>(2 * g_side.width), static_cast<LONG>(g_side.height) };
                    a_ctx->RSSetScissorRects(1, &all);
                }
                a_ctx->VSSetShader(doubled, nullptr, 0);
                ID3D11Buffer* both[2]{ g_rightCb, cb[1] };   // b11 the right eye's block, b12 the game's (the left eye's)
                if (GetSettings().singlePassTest == 2) std::swap(both[0], both[1]);
                a_ctx->VSSetConstantBuffers(11, 2, both);
                drawDoubled(a_count, a_start, a_base);
                a_ctx->VSSetShader(vs, nullptr, 0);
                if (ctx1 && (first[0] || first[1])) ctx1->VSSetConstantBuffers1(11, 2, cb, first, constants);
                else a_ctx->VSSetConstantBuffers(11, 2, cb);
            }
            auto& r = g_side.sets[1 + eye];
            ClearSet(a_ctx, r);
            omSet(count, r.rtv.data(), r.dsv);
            a_ctx->RSSetViewports(1, &vps[0]);
            const D3D11_RECT eyeRect{ 0, 0, static_cast<LONG>(g_side.width), static_cast<LONG>(g_side.height) };
            a_ctx->RSSetScissorRects(1, &eyeRect);
            drawIndexed(a_count, a_start, a_base);
            ++g_spCounts.drawn[eye];
            // the game's state back
            omSet(8, rtv, dsv);
            a_ctx->RSSetViewports(viewports, vps);
            a_ctx->RSSetScissorRects(scissors, rects);
            setDepth(depthState, stencilRef);
            if (depthState) depthState->Release();
            for (auto* b : cb) if (b) b->Release();
            if (ctx1) ctx1->Release();
        }
        for (auto* v : rtv) if (v) v->Release();
        if (dsv) dsv->Release();
        vs->Release();
    }

    void SnoopDraw(ID3D11DeviceContext* a_ctx)
    {
        if (BlockWanted() && !g_cb12 && g_gbufferEye >= 0) {
            ID3D11Buffer* buffer = nullptr;
            UINT offset = 0, bytes = 0;
            BoundBuffer(a_ctx, false, 12, buffer, offset, bytes);
            if (buffer && offset == 0) {
                D3D11_BUFFER_DESC desc{};
                buffer->GetDesc(&desc);
                if (desc.Usage == D3D11_USAGE_DYNAMIC) {
                    g_cb12 = buffer;   // the game keeps it for its life; not owned here
                    g_cb12Bytes = std::min<UINT>(desc.ByteWidth, camerablock::kRows * 16);
                    g_cb12Width = desc.ByteWidth;
                    REX::INFO("camera block: buffer 12 is {} ({} bytes, dynamic); its uploads watched from the next frame", static_cast<void*>(buffer), desc.ByteWidth);
                }
            }
            if (buffer) buffer->Release();
        }
        if (g_censusStage && (g_censusPhase == 1 || g_censusPhase == 2)) {
            ID3D11Buffer* buffer = nullptr;
            UINT offset = 0, bytes = 0;
            BoundBuffer(a_ctx, false, 12, buffer, offset, bytes);
            ++g_censusBinds[{ g_censusPhase - 1, g_censusStage, reinterpret_cast<std::uintptr_t>(buffer), offset }];
            if (buffer) buffer->Release();
        }
        if (g_snoopEye < 0) return;
        auto& s = g_snoop[g_snoopEye];
        if (g_snoopFrameNext) { g_snoopFrameNext = false; ReadFrameConstants(a_ctx, s); }
        if (!s.objects || s.objectBytes.size() >= kObjectMax) return;
        ID3D11Buffer* buffer = nullptr;
        UINT offset = 0, bytes = 0;
        BoundBuffer(a_ctx, false, 2, buffer, offset, bytes);
        if (!buffer) return;
        bytes = std::min(bytes, kObjectBytes);
        const D3D11_BOX box{ offset, 0, 0, offset + bytes, 1, 1 };
        a_ctx->CopySubresourceRegion(s.objects, 0, static_cast<UINT>(s.objectBytes.size()) * kObjectBytes, 0, 0, buffer, 0, &box);
        buffer->Release();
        s.objectBytes.push_back(bytes);
    }

    void LogCensus(int a_frames)
    {
        if (!GetSettings().shaderCensus || a_frames <= 0) return;
        std::vector<std::pair<ID3D11VertexShader*, std::uint64_t>> sorted;
        std::unordered_map<ID3D11VertexShader*, Made> made;
        {
            std::scoped_lock lock(g_lock);
            sorted.assign(g_draws.begin(), g_draws.end());
            g_draws.clear();
            made = g_made;
        }
        std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        // Each D3D shader's technique, from the DFPrepass shader's own table.
        std::unordered_map<ID3D11VertexShader*, std::uint32_t> technique;
        auto* prepass = *g_prepass;
        if (prepass) {
            for (auto* vs : prepass->GetVertexShaders())
                if (vs) technique[reinterpret_cast<ID3D11VertexShader*>(vs->shader)] = vs->id;
        }
        std::uint64_t total = 0;
        for (const auto& [vs, n] : sorted) total += n;
        REX::INFO("shader census: the left eye's G-buffer, {:.0f} draws a frame with {} vertex shaders; {} techniques in DFPrepass's table", static_cast<double>(total) / a_frames,
            sorted.size(), technique.size());
        const std::filesystem::path dir = "Data/F4SE/Plugins/NGVR-dumps/shaders";
        std::error_code error;
        std::filesystem::create_directories(dir, error);
        int shown = 0;
        for (const auto& [vs, n] : sorted) {
            if (++shown > 16) break;
            const auto t = technique.find(vs);
            const auto m = made.find(vs);
            char name[256]{};
            if (t != technique.end() && prepass) prepass->GetTechniqueName(t->second, name, sizeof name);
            const std::string sum = m != made.end() ? m->second.checksum : "unknown";
            REX::INFO("shader census: {:.1f} draws a frame, {}, technique {}, bytecode {} ({} bytes)", static_cast<double>(n) / a_frames,
                t != technique.end() ? "DFPrepass" : "not DFPrepass", t != technique.end() ? std::format("{:08x} {}", t->second, name) : std::string("-"), sum,
                m != made.end() ? m->second.code.size() : 0);
            if (m != made.end() && !m->second.code.empty()) {
                std::ofstream out(dir / std::format("vs-{}.dxbc", t != technique.end() ? std::format("{:08x}", t->second) : sum.substr(0, 8)), std::ios::binary);
                out.write(reinterpret_cast<const char*>(m->second.code.data()), static_cast<std::streamsize>(m->second.code.size()));
            }
        }
        if (g_replaced) REX::INFO("shader census: {} vertex shaders were made from other bytecode (sShaderReplace)", g_replaced);
    }
}
