// MarkerShapes.h - made by tools/svgshape.py from the user's drawings in markers/ (the user's own, kept in the repo). Don't edit:
// run `python3 tools/svgshape.py > src/MarkerShapes.h` after changing them. Each shape's contours in the marker picture's u and v,
// 0 to 1 across and down, its bottom middle at (0.5, 0.86); filled even-odd (QuestMarkersLogic.h Shape).
#pragma once

#include <array>

namespace ngvr::markers
{
    struct Point { float u, v; };
    // markers/filled-marker.svg: 1 contour(s), 11 points
    inline constexpr std::array<Point, 11> kFilledMarkerPoints{ {
        Point{ 0.30882f, 0.52237f }, Point{ 0.30882f, 0.14000f }, Point{ 0.38346f, 0.14000f }, Point{ 0.50000f, 0.34185f },
        Point{ 0.61654f, 0.14000f }, Point{ 0.69118f, 0.14000f }, Point{ 0.69118f, 0.52237f }, Point{ 0.53673f, 0.52237f },
        Point{ 0.53673f, 0.86000f }, Point{ 0.46327f, 0.86000f }, Point{ 0.46327f, 0.52237f },
    } };
    inline constexpr std::array<int, 1> kFilledMarkerContours{ 11 };
    // markers/hollow-marker.svg: 2 contour(s), 22 points
    inline constexpr std::array<Point, 22> kHollowMarkerPoints{ {
        Point{ 0.30882f, 0.52237f }, Point{ 0.30882f, 0.14000f }, Point{ 0.38346f, 0.14000f }, Point{ 0.50000f, 0.34185f },
        Point{ 0.61654f, 0.14000f }, Point{ 0.69118f, 0.14000f }, Point{ 0.69118f, 0.52237f }, Point{ 0.53673f, 0.52237f },
        Point{ 0.53673f, 0.86000f }, Point{ 0.46327f, 0.86000f }, Point{ 0.46327f, 0.52237f }, Point{ 0.31932f, 0.15050f },
        Point{ 0.31932f, 0.51188f }, Point{ 0.47376f, 0.51188f }, Point{ 0.47376f, 0.84950f }, Point{ 0.52624f, 0.84950f },
        Point{ 0.52624f, 0.51188f }, Point{ 0.68068f, 0.51188f }, Point{ 0.68068f, 0.15050f }, Point{ 0.62259f, 0.15050f },
        Point{ 0.50000f, 0.36284f }, Point{ 0.37741f, 0.15050f },
    } };
    inline constexpr std::array<int, 2> kHollowMarkerContours{ 11, 11 };
}
