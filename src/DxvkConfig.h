// set in DXVK_CONFIG at plugin load, before the game's first DXGI factory reads it, so dxvk.conf needn't change
#pragma once

namespace ngvr::dxvkconfig
{
    void Apply();   // at load, before anything that may make a DXGI factory; nothing when the key is empty
}
