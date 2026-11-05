// GpuTimer.h - [Debug] bTraceGpu: GPU milliseconds for each stretch of a stereo frame, from D3D timestamps.
#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::gputimer
{
    enum Mark : int { kStart, kWorldL, kImageL, kDlssL, kWorldR, kImageR, kDlssR, kMarkCount };

    void Init(ID3D11Device* a_device, ID3D11DeviceContext* a_context);   // nothing happens until this is called
    void Stamp(Mark a_mark);   // kStart opens a frame, kDlssR closes it and logs every 600 frames
    // With [Debug] bTraceStages too: a named mark inside an eye's world render, and the log gives the time from each mark to the next, in the order they came.
    void StageStamp(int a_eye, const char* a_name);
}
