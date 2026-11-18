// ShaderSwap.cpp - see ShaderSwap.h.
#include "ShaderSwap.h"

#include "Config.h"

#include "RE/B/BSDFPrePassShader.h"

#include <windows.h>
#include <d3d11.h>
#undef ERROR

#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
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
