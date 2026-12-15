#pragma once
#include "MathLogic.h"
#include <algorithm>

namespace ngvr::particles
{
    // near straight up or down it fades back to the game's own pair, so the sprites don't spin there
    inline void UprightAxes(const math::Vec3& a_up, const math::Vec3& a_right, math::Vec3& a_outUp, math::Vec3& a_outRight,
        float a_fadeFrom = 0.90f, float a_fadeTo = 0.98f)
    {
        const math::Vec3 view = math::Normalized(math::Cross(a_up, a_right));   // the game's right is view x up, so this is the view's own axis
        const math::Vec3 worldUp{ 0, 0, 1 };
        const float along = math::Dot(worldUp, view);
        const float steep = std::abs(along);
        float t = 1;
        if (steep >= a_fadeTo) t = 0;
        else if (steep > a_fadeFrom) t = (a_fadeTo - steep) / (a_fadeTo - a_fadeFrom);
        if (t <= 0) { a_outUp = a_up; a_outRight = a_right; return; }
        const math::Vec3 level = math::Normalized(math::Sub(worldUp, math::Scale(view, along)));
        const math::Vec3 up = t >= 1 ? level : math::Normalized(math::Add(math::Scale(a_up, 1 - t), math::Scale(level, t)));
        a_outUp = up;
        a_outRight = math::Cross(view, up);
    }
}
