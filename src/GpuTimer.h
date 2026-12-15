#pragma once
#include <string_view>

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::gputimer
{
    enum Mark : int { kStart, kScope, kWorldL, kImageL, kDlssL, kCopyL, kWorldR, kImageR, kDlssR, kCopyR, kMarkCount };

    void Init(ID3D11Device* a_device, ID3D11DeviceContext* a_context);   // nothing happens until this is called
    void Stamp(Mark a_mark);   // kStart opens a frame, kCopyR closes it and logs every 600 frames
    void StageStamp(int a_eye, const char* a_name);
    bool PassTracing();
    void PassMark(std::string_view a_label);
    float TakeSpanMs();
    float LastSpanMs();
    int Windows();
}
