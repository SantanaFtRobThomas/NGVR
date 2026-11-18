// Body.h - the third-person model, your own body in VR.
#pragma once

namespace ngvr::body
{
    // Before the eyes, on the render thread: shows the model and puts it under the head.
    void Update();
    // The model's size now: [Body] fScale, or as measured from the head at the last recentre. 0 before the body has been shown. Any thread.
    float Scale();
    // [Holsters]: where the bones holster slots hang on (HolstersLogic.h's kBoneNames) were last drawn, in the world, and the body's
    // forward. False before the body's been shown, or if that was over a quarter of a second ago (not first person, power armor without
    // the body, a load). Any thread.
    struct Anchors
    {
        float bone[6][3]{};
        bool  has[6]{};
        float forward[3]{ 0, 1, 0 };
    };
    bool LastAnchors(Anchors& a_out);
}
