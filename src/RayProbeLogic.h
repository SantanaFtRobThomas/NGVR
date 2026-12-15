#pragma once
// [RayTracing] iProbe: docs/RAYTRACING.md's first step, a D3D12 device beside the game's that traces test boxes
#include "BorrowLogic.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ngvr::rayprobe
{
    // each level adds one step, so a hang or a cost names its step
    enum Level : int
    {
        kOff = 0,
        kDevice = 1,
        kDepthCopy = 2,
        kFenceTrip = 3,
        kRays = 4,
        kShown = 5,
    };

    inline int ClampLevel(int a_level) { return a_level < kOff ? kOff : a_level > kShown ? kShown : a_level; }

    struct Box
    {
        float x = 0, y = 0, z = 0;   // the centre, from where the eye was when the probe first ran
        float size = 0;
    };

    // rings 3 to 15 m out, half low enough to sit on the ground and shade it, half overhead
    inline std::vector<Box> ProbeBoxes()
    {
        std::vector<Box> out;
        constexpr int kRings = 4, kPerRing = 12;
        constexpr double kPi = 3.14159265358979323846;
        for (int r = 0; r < kRings; ++r) {
            const double radius = 210.0 + 220.0 * r;
            for (int i = 0; i < kPerRing; ++i) {
                const double turn = 2.0 * kPi * (i + 0.5 * (r & 1)) / kPerRing;
                const bool low = ((i + r) & 1) == 0;
                Box b;
                b.size = static_cast<float>(40.0 + 15.0 * ((i * 7 + r * 3) % 4));
                b.x = static_cast<float>(radius * std::cos(turn));
                b.y = static_cast<float>(radius * std::sin(turn));
                b.z = static_cast<float>(low ? -110.0 : 150.0 + 40.0 * (i % 3));
                out.push_back(b);
            }
        }
        return out;
    }

    // an instance's transform is three rows of a 3x4 matrix, taking the unit cube to the box
    inline std::array<float, 12> InstanceRows(const Box& a_box)
    {
        return { a_box.size, 0, 0, a_box.x,
                 0, a_box.size, 0, a_box.y,
                 0, 0, a_box.size, a_box.z };
    }

    inline const std::array<float, 24>& CubeVertices()
    {
        static constexpr std::array<float, 24> v{ -0.5f, -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, 0.5f, -0.5f, -0.5f, 0.5f, -0.5f,
                                                  -0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f };
        return v;
    }

    inline const std::array<std::uint16_t, 36>& CubeIndices()
    {
        static constexpr std::array<std::uint16_t, 36> i{ 0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                                          1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7 };
        return i;
    }

    // root constants in src/shaders/RayProbe.hlsl's order
    struct Constants
    {
        float clipToRel[16]{};   // row vectors: clip space to the world less the eye's position
        float eyeFromAnchor[4]{};
        float info[4]{};         // drawn width and height, 1 when depth runs 1 near to 0 far, 1 on a frame that counts
        float light[4]{};        // toward the light, and the shadow ray's length
        float pad[4]{};
    };
    static_assert(sizeof(Constants) == 32 * 4);

    // the eye's position less the boxes' anchor, kept small so the rays keep their precision
    inline bool Fill(Constants& a_c, const float* a_viewProj, const float* a_eyePos, const float* a_anchor, std::uint32_t a_w, std::uint32_t a_h, bool a_inverted, bool a_count)
    {
        borrow::Mat4 inv{};
        if (!a_viewProj || !a_eyePos || !borrow::Invert(borrow::FromFloats(a_viewProj), inv)) return false;
        for (int i = 0; i < 16; ++i) a_c.clipToRel[i] = static_cast<float>(inv[i]);
        for (int i = 0; i < 3; ++i) a_c.eyeFromAnchor[i] = static_cast<float>(static_cast<double>(a_eyePos[i]) - a_anchor[i]);
        a_c.info[0] = static_cast<float>(a_w);
        a_c.info[1] = static_cast<float>(a_h);
        a_c.info[2] = a_inverted ? 1.0f : 0.0f;
        a_c.info[3] = a_count ? 1.0f : 0.0f;
        const double l[3]{ 0.35, 0.25, 0.9 };
        const double n = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
        for (int i = 0; i < 3; ++i) a_c.light[i] = static_cast<float>(l[i] / n);
        a_c.light[3] = 5000.0f;
        return true;
    }

    // what the shader does with one pixel's depth: the world point, less the anchor
    inline std::array<double, 3> PixelToAnchored(const Constants& a_c, double a_px, double a_py, double a_depth)
    {
        const double u = (a_px + 0.5) / a_c.info[0], v = (a_py + 0.5) / a_c.info[1];
        const double clip[4]{ u * 2 - 1, 1 - v * 2, a_depth, 1 };
        double p[4]{};
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 4; ++k) p[c] += clip[k] * a_c.clipToRel[k * 4 + c];
        return { p[0] / p[3] + a_c.eyeFromAnchor[0], p[1] / p[3] + a_c.eyeFromAnchor[1], p[2] / p[3] + a_c.eyeFromAnchor[2] };
    }
}
