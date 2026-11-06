// Body.h - the third-person model, your own body in VR.
#pragma once

namespace ngvr::body
{
    // Before the eyes, on the render thread: shows the model and puts it under the head.
    void Update();
    // The model's size now: [Body] fScale, or as measured from the head at the last recentre. 0 before the body has been shown. Any thread.
    float Scale();
}
