#include "ShaderPatch.h"

#include "Config.h"
#include "Foveate.h"
#include "ShaderPatchLogic.h"
#include "ShaderSwap.h"

#include <windows.h>
#include <d3d11.h>
#undef ERROR

#include <atomic>
#include <cstdint>
#include <vector>

namespace ngvr::shaderpatch
{
    namespace
    {
        using CreatePixelShaderFn = HRESULT (STDMETHODCALLTYPE*)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
        CreatePixelShaderFn g_createPixelShader = nullptr;
        std::atomic<std::uint32_t> g_seen{ 0 }, g_changed{ 0 }, g_normals{ 0 }, g_byDistance{ 0 }, g_byDepth{ 0 };

        HRESULT STDMETHODCALLTYPE HookedCreatePixelShader(ID3D11Device* a_device, const void* a_code, SIZE_T a_size, ID3D11ClassLinkage* a_linkage, ID3D11PixelShader** a_shader)
        {
            ++g_seen;
            if (a_code && a_size > 0) {
                const auto* bytes = static_cast<const std::uint8_t*>(a_code);
                std::vector<std::uint8_t> copy(bytes, bytes + a_size);
                const int pick = GetSettings().sunCascadesByDistance ? PickCascadeByDistance(copy) : 0;
                const bool early = !GetSettings().zPrePass && ClearForcedEarlyDepth(copy.data(), copy.size());
                const bool normals = LoosenNormalClamp(copy.data(), copy.size(), GetSettings().normalAwayLimit) > 0;
                if (pick < 0) ++g_byDepth;
                if (early || normals || pick > 0) {
                    const HRESULT result = g_createPixelShader(a_device, copy.data(), copy.size(), a_linkage, a_shader);
                    if (SUCCEEDED(result)) {
                        if (early) ++g_changed;
                        if (normals) ++g_normals;
                        if (pick > 0) ++g_byDistance;
                        if (a_shader) foveate::NotePixelShader(*a_shader, a_code, a_size);
                        return result;
                    }
                    if (pick > 0) ++g_byDepth;
                    REX::WARN("shaders: a patched pixel shader was refused: {:x}", static_cast<std::uint32_t>(result));
                }
            }
            const HRESULT result = g_createPixelShader(a_device, a_code, a_size, a_linkage, a_shader);
            if (SUCCEEDED(result) && a_shader) foveate::NotePixelShader(*a_shader, a_code, a_size);
            return result;
        }

        using CreateDeviceFn = HRESULT (WINAPI*)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
        CreateDeviceFn g_createDevice = nullptr;

        HRESULT WINAPI HookedCreateDevice(IDXGIAdapter* a_adapter, D3D_DRIVER_TYPE a_type, HMODULE a_software, UINT a_flags, const D3D_FEATURE_LEVEL* a_levels, UINT a_levelCount, UINT a_sdk,
            const DXGI_SWAP_CHAIN_DESC* a_desc, IDXGISwapChain** a_swap, ID3D11Device** a_device, D3D_FEATURE_LEVEL* a_level, ID3D11DeviceContext** a_context)
        {
            const HRESULT result = g_createDevice(a_adapter, a_type, a_software, a_flags, a_levels, a_levelCount, a_sdk, a_desc, a_swap, a_device, a_level, a_context);
            if (SUCCEEDED(result) && a_device && *a_device) shaderswap::HookDevice(*a_device);
            if (SUCCEEDED(result) && a_device && *a_device && !g_createPixelShader && (!GetSettings().zPrePass || GetSettings().normalAwayLimit > 0.0f || GetSettings().foveatedShading || GetSettings().sunCascadesByDistance)) {
                auto** table = *reinterpret_cast<void***>(*a_device);
                DWORD protect = 0;
                if (VirtualProtect(table + 15, sizeof(void*), PAGE_READWRITE, &protect)) {
                    g_createPixelShader = reinterpret_cast<CreatePixelShaderFn>(table[15]);
                    table[15] = reinterpret_cast<void*>(&HookedCreatePixelShader);
                    VirtualProtect(table + 15, sizeof(void*), protect, &protect);
                    REX::INFO("shaders: watching the pixel shaders the game creates");
                } else {
                    REX::ERROR("shaders: the device's vtable can't be written");
                }
            }
            return result;
        }
    }

    void Install()
    {
        if (GetSettings().zPrePass && GetSettings().normalAwayLimit <= 0.0f && !GetSettings().foveatedShading && !GetSettings().sunCascadesByDistance && !shaderswap::Wanted()) return;
        const auto old = REX::FModule::GetExecutingModule().SetImportFunctionPointer("D3D11CreateDeviceAndSwapChain", "d3d11.dll", reinterpret_cast<void*>(&HookedCreateDevice));
        g_createDevice = reinterpret_cast<CreateDeviceFn>(old);
        if (!g_createDevice) REX::ERROR("shaders: the game doesn't import D3D11CreateDeviceAndSwapChain, so depth will be wrong with [Stereo] bZPrePass=0, [Stereo] fNormalAwayLimit does nothing, and [Debug] bShaderCensus and sShaderReplace do nothing");
    }

    void LogCounts()
    {
        REX::INFO("shaders: {} of {} pixel shaders no longer force the early depth test; {} keep normals leaning away from the view up to {} ([Stereo] fNormalAwayLimit); "
                  "{} pick the sun's shadow map by distance from the eye, {} still by depth ([Stereo] bSunCascadesByDistance)",
            g_changed.load(), g_seen.load(), g_normals.load(), GetSettings().normalAwayLimit, g_byDistance.load(), g_byDepth.load());
    }

    std::uint32_t CascadePicksByDistance() { return g_byDistance.load(); }
    std::uint32_t CascadePicksByDepth() { return g_byDepth.load(); }
}
