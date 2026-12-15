#pragma once

namespace ngvr::visquery
{
    void Install();     // at load; does nothing unless [Game] iVisQueryJobs or [Debug] bTraceVisQuery is on and the code matches 1.11.240
    void FrameDone();   // called on the render thread once a frame
}
