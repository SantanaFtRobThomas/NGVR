#pragma once
// ParticlesLogic.h - [Stereo] bUprightParticles: the axes the game turns each particle's sprite by, without the head's roll.
#include "MathLogic.h"
#include <algorithm>

namespace ngvr::particles
{
    // a_up and a_right: the view's up and right, as the game hands them to its particle builder (world axes, z up). The result keeps the
    // view's own direction and handedness, with up as the world's up less its part along the view: what a level head would see. Looking
    // within the fade of straight up or down, the result goes back to the game's own pair, so the sprites don't spin there.
    // a_fadeFrom and a_fadeTo: the size of the view's z (0 level, 1 straight up or down) where that starts and where it's all the game's.
    inline void UprightAxes(const math::Vec3& a_up, const math::Vec3& a_right, math::Vec3& a_outUp, math::Vec3& a_outRight,
        float a_fadeFrom = 0.90f, float a_fadeTo = 0.98f)
    {
        const math::Vec3 view = math::Normalized(math::Cross(a_up, a_right));   // a_right is view x a_up, so this is the view's own axis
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
