// DxvkConfig.h - [Game] sDxvkCachedResources: DXVK's d3d11.cachedDynamicResources added to the DXVK_CONFIG variable as the plugin
// loads, before the game's first DXGI factory reads it, so the game folder's dxvk.conf needn't change.
#pragma once

namespace ngvr::dxvkconfig
{
    void Apply();   // at load, before anything that may make a DXGI factory; nothing when the key is empty
}
