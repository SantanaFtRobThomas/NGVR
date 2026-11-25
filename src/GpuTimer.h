// GpuTimer.h - [Debug] bTraceGpu: GPU milliseconds for each stretch of a stereo frame, from D3D timestamps.
#pragma once
#include <string_view>

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::gputimer
{
    // kCopyL and kCopyR: after NGVR's copy of the eye into the texture SteamVR gets, with the sharpening and the HUD drawn into it.
    // kScope: after [Scope] bRender's third render, first in the frame, whether or not it ran.
    enum Mark : int { kStart, kScope, kWorldL, kImageL, kDlssL, kCopyL, kWorldR, kImageR, kDlssR, kCopyR, kMarkCount };

    void Init(ID3D11Device* a_device, ID3D11DeviceContext* a_context);   // nothing happens until this is called
    void Stamp(Mark a_mark);   // kStart opens a frame, kCopyR closes it and logs every 600 frames
    // With [Debug] bTraceStages too: a named mark inside an eye's world render, and the log gives the time from each mark to the next, in the order they came.
    void StageStamp(int a_eye, const char* a_name);
    // [Debug] bTraceGpuPasses: GPU time over the whole frame (start to the next start, the UI and the present's work too) split at
    // each mark: a change of render target or depth target, the first of a run of compute dispatches, and the marks above. A
    // segment is named by the mark that starts it; every 600 frames the log has the costliest names, ms a frame and marks a frame.
    bool PassTracing();
    void PassMark(std::string_view a_label);
    // The span from kStart to kCopyR of the frame last read back, in ms, once: below 0 when none came back since the last call.
    float TakeSpanMs();
    // The same span of the frame last read back, left for TakeSpanMs: below 0 before any came back. [PerfMeter] reads it.
    float LastSpanMs();
    // How many 600-frame windows have been logged. [Debug] fMaskRightEye uses it to switch its mask on in every other window.
    int Windows();
}
