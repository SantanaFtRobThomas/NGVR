// ShaderSwap.cpp - see ShaderSwap.h.
#include "ShaderSwap.h"

#include "Config.h"

#include "RE/B/BSDFPrePassShader.h"

#include <windows.h>
#include <d3d11.h>
#include <d3d11_1.h>
#undef ERROR

#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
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
            REX::INFO("frame constants: G-buffer draws with a buffer 2: left {}, right {}; of the right eye's, the left eye had {} the same in their first {} bytes, {} the same in their world rows (48 bytes)",
                blocks[0].size(), blocks[1].size(), sameWhole, kObjectBytes, sameWorld);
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

    bool Snooping() { return g_snoopEye >= 0; }

    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin)
    {
        if (!GetSettings().logFrameConstants || !a_ctx || g_snoopState == 4) return;
        if (a_begin) {
            if (a_eye == 0 && g_snoopState == 0 && ++g_snoopFrames == 300) g_snoopState = 1;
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
