#pragma once
// ShaderCompile.h - HLSL compiled at the start through d3dcompiler_47's D3DCompile (loaded by hand by each user, so a missing DLL
// is a log line, not a crash): Blit, Borrow and AoHands.

#include <cstring>
#include <d3dcompiler.h>
#undef ERROR  // wingdi.h defines ERROR, which REX::ERROR is not

namespace ngvr::shader
{
    using D3DCompileFn = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

    // a_entry of a_source as a_target; nullptr and a log line under a_who if it doesn't compile.
    inline ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_source, const char* a_name, const char* a_entry, const char* a_target, const char* a_who)
    {
        ID3DBlob* code = nullptr;
        ID3DBlob* errors = nullptr;
        const auto hr = a_compile(a_source, std::strlen(a_source), a_name, nullptr, nullptr, a_entry, a_target, 0, 0, &code, &errors);
        if (FAILED(hr)) {
            REX::ERROR("{}: compiling {} failed {:#x}: {}", a_who, a_entry, static_cast<unsigned>(hr), errors ? static_cast<const char*>(errors->GetBufferPointer()) : "");
            if (errors) errors->Release();
            return nullptr;
        }
        if (errors) errors->Release();
        return code;
    }
}
