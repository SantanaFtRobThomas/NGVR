#pragma once
namespace ngvr::lamp
{
    // render thread, before the eyes and after hands::Update has this frame's head
    void Update();
    // at plugin load
    void Install();
}
