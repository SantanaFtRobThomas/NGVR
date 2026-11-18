// CameraBlockTests.cpp - the right eye's camera block made from the left eye's, against both eyes' blocks as the game made them
// (one frame at Sanctuary, cfc1, logged by [Debug] bLogFrameConstants).
#include "CameraBlockLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::camerablock;

namespace
{
    // left, then right, all 47 rows; the camera is still, so the previous frame's rows are this frame's unjittered ones
    constexpr float kLeft[kRows][4] = {
        { -0.121858f, 0.992548f, 0, 0 }, { 0, 0, 1, 0 }, { -0.992548f, -0.121858f, 0, 0 }, { 0, 0, 0, 1 },
        { 0.930073f, 0, 0.0696353f, 0 }, { 0, 0.868672f, 0.0355436f, 0 }, { 0, 0, 1.00001f, -3.00003f }, { 0, 0, 1, 0 },
        { -0.182453f, 0.914656f, 0, 0 }, { -0.0352787f, -0.00433127f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { -0.121858f, 0, -0.992548f, 0 }, { 0.992548f, 0, -0.121858f, 0 }, { 0, 1, 0, 0 }, { 0, 0, 0, 1 },
        { -0.13102f, 0, 0, -0.983424f }, { 1.06717f, 0, 0, -0.196171f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, -0.333331f, 0.333333f },
        { 1.07518f, 0, 0, -0.0748707f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, 0, 1 }, { 0, 0, -0.333331f, 0.333333f },
        { 1.07518f, 0, 0, -0.0748707f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, 0, 1 }, { 0, 0, -0.333331f, 0.333333f },
        { 0.02f, 125, 1.2f, 160 }, { 0.36f, -0.4f, 0, 0 }, { 0, 0, 0.392562f, 10.3804f },
        { -0.182742f, 0.914621f, 0, 0 }, { -0.0349798f, -0.00429457f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { 0.231079f, -1.88217f, 147.49f, 174.714f }, { 0.231079f, -1.88217f, 147.49f, 18.9625f },
        { -0.182742f, 0.914621f, 0, 0 }, { -0.0349798f, -0.00429457f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { 4.04858e-06f, 2e-05f, 0.0121457f, -0.49872f }, { 0.0738377f, 0.204717f, 0.447875f, 0.35f }, { 0.0370308f, 0.0657568f, 0.108712f, 0.85f },
        { 0.815355f, 1.12299f, 1.53025f, 0.95f }, { 0.209841f, 0.361634f, 0.566183f, 0 }, { 2e-05f, 3.33333e-05f, -0.49872f, -0.497867f },
    };
    constexpr float kRight[kRows][4] = {
        { -0.121858f, 0.992548f, 0, 0 }, { 0, 0, 1, 0 }, { -0.992548f, -0.121858f, 0, 0 }, { 0, 0, 0, 1 },
        { 0.930073f, 0, -0.0702183f, 0 }, { 0, 0.868672f, 0.0355436f, 0 }, { 0, 0, 1.00001f, -3.00003f }, { 0, 0, 1, 0 },
        { -0.0436417f, 0.931699f, 0, 0 }, { -0.0352787f, -0.00433127f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { -0.121858f, 0, -0.992548f, 0 }, { 0.992548f, 0, -0.121858f, 0 }, { 0, 1, 0, 0 }, { 0, 0, 0, 1 },
        { -0.13102f, 0, 0, -1.00175f }, { 1.06717f, 0, 0, -0.0469229f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, -0.333331f, 0.333333f },
        { 1.07518f, 0, 0, 0.0754976f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, 0, 1 }, { 0, 0, -0.333331f, 0.333333f },
        { 1.07518f, 0, 0, 0.0754976f }, { 0, 1.15118f, 0, -0.0409172f }, { 0, 0, 0, 1 }, { 0, 0, -0.333331f, 0.333333f },
        { 0.02f, 125, 1.2f, 160 }, { 0.36f, -0.4f, 0, 0 }, { 0, 0, 0.375f, 0.125f },
        { -0.043931f, 0.931663f, 0, 0 }, { -0.0349798f, -0.00429457f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { -0.231079f, 1.88217f, 147.49f, 0.125f }, { -0.231079f, 1.88217f, 147.49f, 0.125f },
        { -0.043931f, 0.931663f, 0, 0 }, { -0.0349798f, -0.00429457f, 0.868672f, 0 }, { -0.992556f, -0.121859f, 0, -3.00003f }, { -0.992548f, -0.121858f, 0, 0 },
        { 4.04858e-06f, 2e-05f, 0.0121457f, -0.49872f }, { 0.0738377f, 0.204717f, 0.447875f, 0.35f }, { 0.0370308f, 0.0657568f, 0.108712f, 0.85f },
        { 0.815355f, 1.12299f, 1.53025f, 0.95f }, { 0.209841f, 0.361634f, 0.566183f, 0 }, { 2e-05f, 3.33333e-05f, -0.49872f, -0.497867f },
    };

    std::vector<float> Block(const float (&a_rows)[kRows][4])
    {
        std::vector<float> v;
        for (const auto& r : a_rows) v.insert(v.end(), r, r + 4);
        return v;
    }

    // The largest difference over the made parts. The log has six figures: 5e-6 is half its last digit near 1.
    float Worst(const std::vector<float>& a_made, const std::vector<float>& a_right, bool a_previous = false)
    {
        float worst = 0;
        for (int row = 0; row < kRows; ++row)
            for (int c = 0; c < MadeColumns(row, a_previous); ++c) worst = std::fmax(worst, std::fabs(a_made[row * 4 + c] - a_right[row * 4 + c]));
        return worst;
    }

    void Made()
    {
        const auto left = Block(kLeft), right = Block(kRight);
        const float dOx = kRight[4][2] - kLeft[4][2];   // -0.1398536: the eyes' offsets, nominal +-0.0699
        const float dPos[3] = { kRight[35][0] - kLeft[35][0], kRight[35][1] - kLeft[35][1], 0 };
        const auto made = MakeRight(left, dOx, 0, dPos);
        CHECK(Worst(made, right) < 5e-6f);
        // rows 8, 16, 17, 20 and the unjittered 37 moved, and by the game's amounts
        CHECK(std::fabs(made[8 * 4] - right[8 * 4]) < 5e-6f && std::fabs(made[8 * 4] - left[8 * 4]) > 0.1f);
        CHECK(std::fabs(made[17 * 4 + 3] - right[17 * 4 + 3]) < 5e-6f && std::fabs(made[17 * 4 + 3] - left[17 * 4 + 3]) > 0.1f);
        CHECK(std::fabs(made[16 * 4 + 3] - right[16 * 4 + 3]) < 5e-6f && std::fabs(made[16 * 4 + 3] - left[16 * 4 + 3]) > 0.01f);
        CHECK(std::fabs(made[37 * 4] - right[37 * 4]) < 5e-6f && std::fabs(made[37 * 4] - left[37 * 4]) > 0.1f);
        // the previous frame's rows from the right eye's last made block: here the camera is still, so this one
        const auto withLast = MakeRight(left, dOx, 0, dPos, &made);
        CHECK(Worst(withLast, right, true) < 5e-6f);
        CHECK(std::fabs(withLast[31 * 4] - right[31 * 4]) < 5e-6f && std::fabs(left[31 * 4] - right[31 * 4]) > 0.1f);
        CHECK(std::fabs(withLast[36 * 4 + 1] - right[36 * 4 + 1]) < 5e-6f && withLast[36 * 4 + 3] == left[36 * 4 + 3]);
        CHECK(Worst(made, right, true) > 0.1f);   // without it, the previous rows are still the left's
        const std::vector<float> shortLast(10, 0.0f);
        CHECK(MakeRight(left, dOx, 0, dPos, &shortLast)[31 * 4] == left[31 * 4]);   // too short: not used
        // the parts not made stay the left's
        for (int row = 0; row < kRows; ++row)
            for (int c = MadeColumns(row, false); c < 4; ++c) CHECK(made[row * 4 + c] == left[row * 4 + c]);
        // nothing from the left as it is: the control's doubled offset is off by the offset again
        const auto control = MakeRight(left, 2 * dOx, 0, dPos);
        CHECK(Worst(control, right) > 0.13f);
        CHECK(Worst(left, right) > 0.13f);
        // a vertical offset moves rows 5, 9, 21 and ClipToWorld's w by y
        const float none[3] = { 0, 0, 0 };
        const auto up = MakeRight(left, 0, 0.1f, none);
        CHECK(std::fabs(up[5 * 4 + 2] - (left[5 * 4 + 2] + 0.1f)) < 1e-6f);
        CHECK(std::fabs(up[9 * 4 + 1] - (left[9 * 4 + 1] + 0.1f * left[2 * 4 + 1])) < 1e-6f);
        CHECK(std::fabs(up[21 * 4 + 3] - (left[21 * 4 + 3] - 0.1f / left[5 * 4 + 1])) < 1e-6f);
        CHECK(std::fabs(up[18 * 4 + 3] - (left[18 * 4 + 3] + left[14 * 4 + 1] * (-0.1f / left[5 * 4 + 1]))) < 1e-6f);
    }

    void Put()
    {
        const auto left = Block(kLeft), right = Block(kRight);
        auto out = right;
        out[30 * 4 + 3] = 99;    // the game's own, kept
        out[24 * 4 + 3] = 98;
        out[35 * 4 + 3] = 97;
        PutMade(left, out.data(), false);
        CHECK(out[30 * 4 + 3] == 99 && out[24 * 4 + 3] == 98 && out[35 * 4 + 3] == 97);
        CHECK(out[4 * 4 + 2] == left[4 * 4 + 2] && out[35 * 4] == left[35 * 4] && out[46 * 4 + 3] == left[46 * 4 + 3]);
        CHECK(out[31 * 4] == right[31 * 4] && out[36 * 4] == right[36 * 4]);   // the previous rows only with a last block
        PutMade(left, out.data(), true);
        CHECK(out[31 * 4] == left[31 * 4] && out[36 * 4] == left[36 * 4] && out[36 * 4 + 3] == right[36 * 4 + 3]);
        std::vector<float> small(10, 1.0f);
        PutMade(small, out.data(), true);   // too short: nothing written
        CHECK(out[0] == left[0]);
        const float none[3] = { 0, 0, 0 };
        CHECK(MakeRight(small, 1, 1, none).size() == small.size());
    }
}

int main()
{
    Made();
    Put();
    std::printf("CameraBlockTests: all passed\n");
    return 0;
}
