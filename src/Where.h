#pragma once
namespace ngvr::where
{
    void Log(const char* a_why);
    // once a frame on the render thread
    void PollKey();
}
