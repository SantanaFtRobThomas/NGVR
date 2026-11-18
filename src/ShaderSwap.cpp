// ShaderSwap.cpp - see ShaderSwap.h.
#include "ShaderSwap.h"

#include "Config.h"
#include "CameraBlockLogic.h"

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
        // left eye's k-th (the 0th: what's in the buffer as the eye's G-buffer starts).
        float g_dOx = 0, g_dOy = 0, g_dPos[3]{};
        bool g_ahead = false;
        using MapFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
        using UnmapFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
        MapFn g_mapOld = nullptr;
        UnmapFn g_unmapOld = nullptr;
        ID3D11Resource* g_cb12 = nullptr;          // the game's buffer 12, as bound at a G-buffer draw; not owned
        UINT g_cb12Bytes = 0;
        void* g_cb12Mapped = nullptr;              // its pointer between the game's map and unmap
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

        // The right eye's k-th block against the one made from the left eye's k-th; with iRightCameraBlock 1 or 2 the made one (2: its
        // offset change doubled) written into a_write, the game's mapped block, before the GPU has it.
        void RightBlock(int a_k, const std::vector<float>& a_game, float* a_write)
        {
            if (a_k >= static_cast<int>(g_leftUploads.size()) || !g_ahead) return;
            const auto& left = g_leftUploads[a_k];
            if (left.size() != a_game.size() || left.size() < static_cast<std::size_t>(camerablock::kRows) * 4) return;
            // the previous frame's rows from last frame's made block for this upload, when there was one
            const std::vector<float>* last = a_k < static_cast<int>(g_rightMadeLast.size()) && !g_rightMadeLast[a_k].empty() ? &g_rightMadeLast[a_k] : nullptr;
            const bool previous = last != nullptr;
            g_previousCompared += previous;
            const auto made = camerablock::MakeRight(left, g_dOx, g_dOy, g_dPos, last);
            if (static_cast<int>(g_rightMade.size()) <= a_k) g_rightMade.resize(a_k + 1);
            g_rightMade[a_k] = made;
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
            if (SUCCEEDED(result) && a_resource && a_resource == g_cb12 && !g_ourMap && a_out && a_type != D3D11_MAP_READ) g_cb12Mapped = a_out->pData;
            return result;
        }

        void STDMETHODCALLTYPE HookedUnmap(ID3D11DeviceContext* a_ctx, ID3D11Resource* a_resource, UINT a_sub)
        {
            if (a_resource && a_resource == g_cb12 && g_cb12Mapped && !g_ourMap) {
                auto* f = static_cast<float*>(g_cb12Mapped);
                g_cb12Now.assign(f, f + g_cb12Bytes / 4);
                if (g_gbufferEye == 0) g_leftUploads.push_back(g_cb12Now);
                else if (g_gbufferEye == 1) RightBlock(++g_rightUpload, g_cb12Now, f);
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
                g_leftUploads.assign(1, g_cb12Now);
                return;
            }
            g_rightUpload = 0;
            g_rightMade.clear();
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
        }
    }

    bool Wanted() { return GetSettings().shaderCensus || !GetSettings().shaderReplace.empty(); }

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
        REX::INFO("shader swap: watching the vertex shaders the game creates ({} to swap{})", g_replace.size(), GetSettings().shaderCensus ? ", census on" : "");
    }

    void CountDraw(ID3D11DeviceContext* a_ctx)
    {
        ID3D11VertexShader* vs = nullptr;
        a_ctx->VSGetShader(&vs, nullptr, nullptr);
        std::scoped_lock lock(g_lock);
        ++g_draws[vs];
        if (vs) vs->Release();
    }

    bool Snooping() { return g_snoopEye >= 0 || g_censusStage || (GetSettings().rightCameraBlock > 0 && !g_cb12 && g_gbufferEye >= 0); }

    void EyesAhead(float a_dOffsetX, float a_dOffsetY, const float a_dPos[3])
    {
        g_dOx = a_dOffsetX;
        g_dOy = a_dOffsetY;
        for (int i = 0; i < 3; ++i) g_dPos[i] = a_dPos[i];
        g_ahead = true;
    }

    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin, const char* a_stage)
    {
        if (!a_ctx) return;
        // A frame's first G-buffer stage: the left eye's, after the right eye's or none. The snoop's frame starts there.
        static int s_lastEye = -1;
        const bool frameStart = a_begin && a_eye == 0 && s_lastEye != 0;
        if (a_begin) s_lastEye = a_eye;
        if (GetSettings().rightCameraBlock > 0) {
            HookMaps(a_ctx);
            if (a_begin) BlockStageStart(a_ctx, a_eye);
            else BlockStageEnd(a_eye);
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

    void SnoopDraw(ID3D11DeviceContext* a_ctx)
    {
        if (GetSettings().rightCameraBlock > 0 && !g_cb12 && g_gbufferEye >= 0) {
            ID3D11Buffer* buffer = nullptr;
            UINT offset = 0, bytes = 0;
            BoundBuffer(a_ctx, false, 12, buffer, offset, bytes);
            if (buffer && offset == 0) {
                D3D11_BUFFER_DESC desc{};
                buffer->GetDesc(&desc);
                if (desc.Usage == D3D11_USAGE_DYNAMIC) {
                    g_cb12 = buffer;   // the game keeps it for its life; not owned here
                    g_cb12Bytes = std::min<UINT>(desc.ByteWidth, camerablock::kRows * 16);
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
