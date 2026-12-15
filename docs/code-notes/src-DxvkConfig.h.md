# Comments from src/DxvkConfig.h

The comments taken out of `src/DxvkConfig.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

DxvkConfig.h - [Game] sDxvkCachedResources: DXVK's d3d11.cachedDynamicResources added to the DXVK_CONFIG variable as the plugin
loads, before the game's first DXGI factory reads it, so the game folder's dxvk.conf needn't change.
