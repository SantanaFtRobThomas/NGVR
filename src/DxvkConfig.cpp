// the variable is ignored whole past MAX_PATH (DXVK's util_env.cpp, getEnvVar), so a line that won't fit is left out

#include "DxvkConfig.h"
#include "Config.h"

#include <windows.h>

#include <string>

namespace ngvr::dxvkconfig
{
    void Apply()
    {
        const std::string& flags = ngvr::GetSettings().dxvkCachedResources;
        if (flags.empty()) return;
        if (flags.find_first_not_of("cvira") != std::string::npos) {
            REX::WARN("dxvk: [Game] sDxvkCachedResources={} has a letter DXVK doesn't take (c, v, i, r, a); left out", flags);
            return;
        }
        wchar_t buffer[MAX_PATH] = {};
        const DWORD had = GetEnvironmentVariableW(L"DXVK_CONFIG", buffer, MAX_PATH);
        if (had >= MAX_PATH) {
            REX::WARN("dxvk: DXVK_CONFIG was already {} characters, too long for DXVK to read; [Game] sDxvkCachedResources left out", had);
            return;
        }
        std::wstring line = had > 0 ? std::wstring(buffer, had) + L";" : std::wstring();
        const std::string entry = "d3d11.cachedDynamicResources = " + flags;
        line += std::wstring(entry.begin(), entry.end());
        if (line.size() >= MAX_PATH) {
            REX::WARN("dxvk: DXVK_CONFIG with [Game] sDxvkCachedResources would be {} characters, too long for DXVK to read; left out", line.size());
            return;
        }
        if (!SetEnvironmentVariableW(L"DXVK_CONFIG", line.c_str())) {
            REX::WARN("dxvk: setting DXVK_CONFIG failed ({}); [Game] sDxvkCachedResources left out", GetLastError());
            return;
        }
        REX::INFO("dxvk: '{}' added to DXVK_CONFIG ([Game] sDxvkCachedResources){}; DXVK's dxgi log says 'Found config env' if it took",
            entry, had > 0 ? ", after the variable's own" : "");
    }
}
