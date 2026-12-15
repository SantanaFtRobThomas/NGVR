# Comments from src/DxvkConfig.cpp

Every comment taken out of `src/DxvkConfig.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "DxvkConfig.h"`:

DxvkConfig.cpp - see DxvkConfig.h.

[Game] sDxvkCachedResources. DXVK reads its settings when the first DXGI factory makes its instance (a refcounted singleton,
dxgi_factory.cpp): dxvk.conf, then the DXVK_CONFIG variable, whose entries win. The game makes its factory in its renderer's
start, after plugins load, so a line added to the process's variable here reaches it. DXVK reads the variable into a MAX_PATH
buffer and ignores all of it when it's longer (util_env.cpp, getEnvVar), so a line that won't fit is left out. Called before
anything of NGVR's that may make a factory (the headset, Streamline). Under Windows' own D3D11 the variable does nothing.
