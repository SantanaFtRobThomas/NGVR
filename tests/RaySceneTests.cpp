#include "RaySceneLogic.h"

#include <cmath>
#include <cstdio>

using namespace ngvr::rayscene;

int main()
{
    int fails = 0;
    const auto expect = [&](bool a_ok, const char* a_what) { if (!a_ok) { std::printf("FAIL: %s\n", a_what); ++fails; } };
    expect(HalfToFloat(0x3c00) == 1.0f, "one");
    expect(HalfToFloat(0xc000) == -2.0f, "minus two");
    expect(HalfToFloat(0x7bff) == 65504.0f, "the largest");
    expect(HalfToFloat(0x0001) == std::ldexp(1.0f, -24), "the smallest subnormal");
    expect(HalfToFloat(0x0000) == 0.0f && !std::signbit(HalfToFloat(0x0000)), "zero");
    expect(std::signbit(HalfToFloat(0x8000)), "minus zero");
    expect(std::isinf(HalfToFloat(0x7c00)), "infinity");
    expect(std::isnan(HalfToFloat(0x7e00)), "nan");
    expect(HalfToFloat(0x3555) > 0.333f && HalfToFloat(0x3555) < 0.3334f, "a third");
    const char* const vines = "Textures\\Landscape\\Plants\\Vines01_d.dds";
    expect(PathHasAny(vines, "Landscape\\Plants,FallenLeaves,Vine"), "the wall's vines");
    expect(PathHasAny(vines, "roof, landscape/plants"), "the other slash, any case, a space");
    expect(!PathHasAny("Textures\\Architecture\\Buildings\\RoofingAlphas01_d.DDS", "Landscape\\Plants,FallenLeaves,Vine"), "a roof stays");
    expect(!PathHasAny(vines, "") && !PathHasAny(vines, " , ") && !PathHasAny("", "Vine"), "nothing listed, nothing named");
    std::printf("%s\n", fails ? "RaySceneTests failed" : "RaySceneTests passed");
    return fails ? 1 : 0;
}
