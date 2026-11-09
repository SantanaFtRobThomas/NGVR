// GpuTimer.h - [Debug] bTraceGpu: GPU milliseconds for each stretch of a stereo frame, from D3D timestamps.
#pragma once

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
    // How many 600-frame windows have been logged. [Debug] fMaskRightEye uses it to switch its mask on in every other window.
    int Windows();
}
