#include "DxgiFactory.h"

#include "Config.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#undef ERROR

namespace ngvr::dxgifactory
{
    namespace
    {
        using CreateFactoryFn = HRESULT(WINAPI*)(REFIID, void**);
        CreateFactoryFn g_old = nullptr;

        HRESULT WINAPI HookedCreateFactory(REFIID a_iid, void** a_factory)
        {
            const HRESULT result = CreateDXGIFactory1(a_iid, a_factory);
            REX::INFO("dxgi: the game's CreateDXGIFactory answered by CreateDXGIFactory1: result {:#x} ([VR] bDxgiFactory1)", static_cast<std::uint32_t>(result));
            return SUCCEEDED(result) || !g_old ? result : g_old(a_iid, a_factory);
        }

        std::string ModulePath(const wchar_t* a_name)
        {
            const HMODULE module = GetModuleHandleW(a_name);
            wchar_t path[MAX_PATH]{};
            if (!module || !GetModuleFileNameW(module, path, MAX_PATH)) return "not loaded";
            char out[MAX_PATH * 3]{};
            WideCharToMultiByte(CP_UTF8, 0, path, -1, out, sizeof out, nullptr, nullptr);
            return out;
        }
    }

    void Install()
    {
        if (!GetSettings().dxgiFactory1) { REX::INFO("dxgi: the game's own DXGI 1.0 factory left ([VR] bDxgiFactory1=0)"); return; }
        g_old = reinterpret_cast<CreateFactoryFn>(
            REX::FModule::GetExecutingModule().SetImportFunctionPointer("CreateDXGIFactory", "dxgi.dll", reinterpret_cast<void*>(&HookedCreateFactory)));
        REX::INFO("dxgi: the game's CreateDXGIFactory import {} ([VR] bDxgiFactory1)", g_old ? "hooked" : "not found");
    }

    void LogDevice(ID3D11Device* a_device)
    {
        if (!a_device) return;
        IDXGIDevice* dxgi = nullptr;
        IDXGIAdapter* adapter = nullptr;
        IUnknown* factory = nullptr;
        DXGI_ADAPTER_DESC desc{};
        if (SUCCEEDED(a_device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&adapter))) adapter->GetDesc(&desc);
        const bool factory1 = adapter && SUCCEEDED(adapter->GetParent(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)));
        char card[384]{};
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, card, sizeof card, nullptr, nullptr);
        REX::INFO("dxgi: the game's device is on '{}', its factory DXGI 1.1: {}; d3d11 {}, dxgi {}", card, factory1 ? "yes" : "no", ModulePath(L"d3d11.dll"), ModulePath(L"dxgi.dll"));
        const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        const bool wine = ntdll && GetProcAddress(ntdll, "wine_get_version");
        // only dxvk's devices answer to its Vulkan interop interface
        constexpr GUID kDxvkInterop{ 0xe2ef5fa5, 0xdc21, 0x4af7, { 0x90, 0xc4, 0xf6, 0x7e, 0xf6, 0xa0, 0x93, 0x23 } };
        IUnknown* interop = nullptr;
        if (!wine && SUCCEEDED(a_device->QueryInterface(kDxvkInterop, reinterpret_cast<void**>(&interop))))
            REX::WARN("dxgi: the game runs on DXVK, and SteamVR on Windows takes no pictures from it: remove d3d11.dll, dxgi.dll and dxvk.conf from beside Fallout4.exe");
        if (interop) interop->Release();
        if (factory) factory->Release();
        if (adapter) adapter->Release();
        if (dxgi) dxgi->Release();
    }
}
