#pragma once

namespace ngvr::gfx
{
    inline double Num(const Scaleform::GFx::Value& a_v, double a_otherwise = 0.0)
    {
        if (a_v.IsNumber()) return a_v.GetNumber();
        if (a_v.IsInt()) return a_v.GetInt();
        if (a_v.IsUInt()) return static_cast<double>(a_v.GetUInt());
        return a_otherwise;
    }
}
