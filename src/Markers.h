#pragma once

namespace ngvr::markers
{
    // 1.11.240 only
    void Install();
    void SetOverlaySizes(float a_eyeW, float a_eyeH, float a_stageW, float a_stageH);
    // both eyes' average frustum; only worldToCam and port are written, a_out untouched on false; any thread
    bool OverlayCamera(const RE::NiCamera* a_cam, RE::NiCamera* a_out);
}
