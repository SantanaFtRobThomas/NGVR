#pragma once

namespace ngvr::body
{
    // render thread, before the eyes
    void Update();
    // any thread; 0 before the body has been shown
    float Scale();
    // rows as HolstersLogic.h's kBoneNames; any thread, false if the body wasn't drawn in the last quarter second
    struct Anchors
    {
        float bone[6][3]{};
        bool  has[6]{};
        float forward[3]{ 0, 1, 0 };
    };
    bool LastAnchors(Anchors& a_out);
}
