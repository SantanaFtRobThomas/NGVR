#include "SunGridLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::sungrid;

    void Axes(double a_turn, double a_out[3][3])
    {
        const double el = 0.9, az = 0.4 + a_turn;
        const double d[3]{ std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), -std::sin(el) };
        const double side[3]{ -std::sin(az), std::cos(az), 0 };
        for (int k = 0; k < 3; ++k) { a_out[0][k] = d[k]; a_out[1][k] = side[k]; }
        a_out[2][0] = d[1] * side[2] - d[2] * side[1];
        a_out[2][1] = d[2] * side[0] - d[0] * side[2];
        a_out[2][2] = d[0] * side[1] - d[1] * side[0];
    }

    // the game's own fit: the light camera's place floored to whole texels along its directions
    void Snap(const double a_axes[3][3], const double a_at[3], double a_texel, float a_out[3])
    {
        double p[3]{};
        for (int i = 0; i < 3; ++i) {
            const double c = std::floor((a_at[0] * a_axes[i][0] + a_at[1] * a_axes[i][1] + a_at[2] * a_axes[i][2]) / a_texel) * a_texel;
            for (int k = 0; k < 3; ++k) p[k] += c * a_axes[i][k];
        }
        for (int k = 0; k < 3; ++k) a_out[k] = static_cast<float>(p[k]);
    }

    // how far into its texel a still point of the world lies, along one direction
    double Into(const double a_axes[3][3], int a_i, const double a_point[3], const float a_at[3], double a_texel)
    {
        double c = 0;
        for (int k = 0; k < 3; ++k) c += (a_point[k] - a_at[k]) * a_axes[a_i][k];
        return c / a_texel;
    }
}

int main()
{
    CHECK(TexelOf(2) == 2.0 && TexelOf(-4) == 0.25 && TexelOf(0) == 0.0);
    CHECK(std::abs(Wrap(5.3, 2.0) + 0.7) < 1e-9 && std::abs(Wrap(-0.4, 2.0) + 0.4) < 1e-9);

    // at Sanctuary, the sun turning 2e-5 a frame, and a bush a few metres from the player
    const double player[3]{ -79962, 89701, 7810 }, bush[3]{ -80150, 89400, 7760 };
    const double texel = 1.0;
    Grid g;
    double worstGame = 0, worstOurs = 0, lastGame[3]{}, lastOurs[3]{};
    for (int f = 0; f < 600; ++f) {
        double axes[3][3];
        Axes(f * 2e-5, axes);
        const double at[3]{ player[0] + 0.5 * f, player[1], player[2] };   // walking, 36 units a second
        float game[3], ours[3];
        Snap(axes, at, texel, game);
        for (int k = 0; k < 3; ++k) ours[k] = game[k];
        Turn(g, axes, at, texel, ours);
        for (int i = 1; i < 3; ++i) {
            const double a = Into(axes, i, bush, game, texel), b = Into(axes, i, bush, ours, texel);
            if (f) {
                worstGame = std::max(worstGame, std::abs(Wrap(a - lastGame[i], 1.0)));
                worstOurs = std::max(worstOurs, std::abs(Wrap(b - lastOurs[i], 1.0)));
            }
            lastGame[i] = a;
            lastOurs[i] = b;
        }
        for (int k = 0; k < 3; ++k) CHECK(std::abs(ours[k] - game[k]) <= 0.87 * texel + 0.02);
    }
    std::printf("a bush's place in its texel moves by up to %.3f of one a frame as the game fits it, %.3f turned about the player\n", worstGame, worstOurs);
    CHECK(worstGame > 0.2);
    CHECK(worstOurs < 0.06);

    // another texel size starts over on the game's own lines
    double axes[3][3];
    Axes(0.5, axes);
    float at[3]{ 10, 20, 30 };
    Turn(g, axes, player, 2.0, at);
    CHECK(at[0] == 10 && at[1] == 20 && at[2] == 30);
    Turn(g, axes, player, 0.0, at);
    CHECK(at[0] == 10 && g.texel == 2.0);

    // a near cascade either side of a 2048 map's width, as the head turns
    const double t1 = FineTexel(2140, 2048, 16, 0);
    CHECK(t1 >= 2140 / (2048 - kSpareTexels) && t1 < 1.1);
    CHECK(FineTexel(2050, 2048, 16, t1) == t1);   // a small turn back keeps it
    CHECK(FineTexel(2016, 2048, 16, t1) < t1);
    const double t2 = FineTexel(1700, 2048, 16, t1);
    CHECK(t2 < t1 && t2 >= 1700 / (2048 - kSpareTexels));
    CHECK(FineTexel(2400, 2048, 16, t1) > t1);
    CHECK(FineTexel(2140, 2048, 0, 0) == 0 && FineTexel(0, 2048, 16, 0) == 0 && FineTexel(2140, 4, 16, 0) == 0);
    for (double e = 300; e < 9000; e *= 1.07) {
        const double t = FineTexel(e, 2048, 16, 0);
        const Span s = Widen(-0.37 * e, 0.63 * e, t);
        const double n = (s.hi - s.lo) / t;
        CHECK(std::abs(n - std::round(n)) < 1e-6 && std::round(n) <= 2048);
        CHECK(s.lo <= -0.37 * e - 2 * t + 1e-6 && s.hi >= 0.63 * e + 2 * t - 1e-6);
        CHECK(t <= e / (2048 - kSpareTexels) * std::exp2(1.0 / 16) * (1 + 1e-6));
    }

    // the camera put onto a fine texel's grid lies on it along each direction, and moves under a texel
    const double fine = std::exp2(2.0 / 16);
    float on[3]{ -79962.3f, 89701.7f, 7810.2f };
    const float was[3]{ on[0], on[1], on[2] };
    Snap(axes, fine, on);
    double moved = 0;
    for (int i = 0; i < 3; ++i) {
        const double c = on[0] * axes[i][0] + on[1] * axes[i][1] + on[2] * axes[i][2];
        CHECK(std::abs(Wrap(c / fine, 1.0)) < 0.02);
    }
    for (int k = 0; k < 3; ++k) moved += (on[k] - was[k]) * (on[k] - was[k]);
    CHECK(std::sqrt(moved) < std::sqrt(3.0) * fine);

    // walking on a fine texel's grid, a still point keeps its place in its texel, so shadow edges don't crawl
    double worstFine = 0, lastFine[3]{};
    for (int f = 0; f < 300; ++f) {
        float walk[3]{ static_cast<float>(player[0] + 0.5 * f), static_cast<float>(player[1] + 0.2 * f), static_cast<float>(player[2]) };
        Snap(axes, fine, walk);
        for (int i = 1; i < 3; ++i) {
            const double a = Into(axes, i, bush, walk, fine);
            if (f) worstFine = std::max(worstFine, std::abs(Wrap(a - lastFine[i], 1.0)));
            lastFine[i] = a;
        }
    }
    std::printf("walking on a fine texel's grid, a bush's place in its texel moves by up to %.4f of one a frame\n", worstFine);
    CHECK(worstFine < 0.02);

    // far from the origin with the sun turning, the turn about the player steadies our grid too
    {
        Grid fg;
        double worstSnap = 0, worstTurned = 0, lastSnap[3]{}, lastTurned[3]{};
        for (int f = 0; f < 600; ++f) {
            double turning[3][3];
            Axes(f * 2e-5, turning);
            const double walk[3]{ player[0] + 0.5 * f, player[1], player[2] };
            float snapped[3]{ static_cast<float>(walk[0]), static_cast<float>(walk[1]), static_cast<float>(walk[2]) };
            Snap(turning, fine, snapped);
            float turned[3]{ snapped[0], snapped[1], snapped[2] };
            Turn(fg, turning, walk, fine, turned);
            for (int i = 1; i < 3; ++i) {
                const double a = Into(turning, i, bush, snapped, fine), b = Into(turning, i, bush, turned, fine);
                if (f) {
                    worstSnap = std::max(worstSnap, std::abs(Wrap(a - lastSnap[i], 1.0)));
                    worstTurned = std::max(worstTurned, std::abs(Wrap(b - lastTurned[i], 1.0)));
                }
                lastSnap[i] = a;
                lastTurned[i] = b;
            }
        }
        std::printf("on a fine texel's grid with the sun turning, a bush moves by up to %.3f of a texel a frame, %.3f turned about the player\n", worstSnap, worstTurned);
        CHECK(worstSnap > 0.2);
        CHECK(worstTurned < 0.06);
    }

    // a head swaying across the game's own steps, at 2048 and 1955 units, changes our texel once at most
    for (const double step : { 2048.0, 1955.0 }) {
        double held = 0;
        int changes = -1;
        for (int f = 0; f < 200; ++f) {
            const double e = step + (f % 2 ? 3.0 : -3.0) + 0.01 * f;
            const Fit r = Refit({ -0.4 * e, 0.6 * e }, { -300, 500 }, 2048, 0, 16, held);
            CHECK(r.texel > 0 && r.wide <= 2048);
            if (r.texel != held) ++changes;
            held = r.texel;
        }
        CHECK(changes <= 1);
    }
    // a slow turn out and back changes it a step at a time, a dozen times at most
    {
        double held = 0;
        int changes = 0;
        for (int f = 0; f <= 400; ++f) {
            const double e = 1800 + 500 * (f <= 200 ? f : 400 - f) / 200.0;
            const Fit r = Refit({ 0, e }, { 0, 800 }, 2048, 0, 16, held);
            if (held > 0 && r.texel != held) {
                ++changes;
                CHECK(std::abs(std::log2(r.texel / held)) < 3.0 / 16);
            }
            held = r.texel;
        }
        CHECK(changes <= 13);
    }
    // a step down that lands on a step's very edge, then the width and height trading places a frame apart
    {
        const double edge = std::exp2(-3.0 / 16) * (2048 - kSpareTexels);
        double held = FineTexel(2000, 2048, 16, 0);
        int changes = 0;
        for (int f = 0; f < 100; ++f) {
            const double e = edge * (f % 2 ? 1.004 : 0.9995);
            const double t = FineTexel(e, 2048, 16, held);
            CHECK(t >= e / (2048 - kSpareTexels));
            if (t != held) ++changes;
            held = t;
        }
        CHECK(changes == 1);
    }
    CHECK(Refit({ 0, 2140 }, { 0, 2140 }, 2048, 100, 16, 0).texel == 0);   // the rectangle's offset leaves no room
    {
        const double plain[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        const double camera[3]{ 1, 2, 3 }, eye[3]{ 11, 22, 33 };
        const auto b = BallAbout(plain, camera, eye, 5);
        CHECK(b.x.lo == 25 && b.x.hi == 35 && b.y.lo == 15 && b.y.hi == 25 && b.depth.lo == 5 && b.depth.hi == 15);   // right, up, forward
        const auto h = Hull({ 0, 10 }, { -5, 3 });
        CHECK(h.lo == -5 && h.hi == 10);
    }
    {
        // a ball's sides are the same however the light and eye sit, so turning or walking never changes the detail
        double held = 0;
        int changes = 0;
        for (int step = 0; step < 400; ++step) {
            const double a = step * 0.037, b = step * 0.011;
            const double turned[3][3]{ { std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b) }, { -std::sin(a), std::cos(a), 0 },
                { -std::cos(a) * std::sin(b), -std::sin(a) * std::sin(b), std::cos(b) } };
            const double camera[3]{ 1000.0 * std::sin(step * 0.3), -2000, 500 }, eye[3]{ 120000.0 + step * 3.1, 89000.0 - step * 1.7, 7800 };
            const auto ball = BallAbout(turned, camera, eye, 864);
            const auto fit = Refit(ball.x, ball.y, 2048, 0, 16, held);
            CHECK(fit.texel > 0 && fit.x.lo <= ball.x.lo && fit.x.hi >= ball.x.hi && fit.y.lo <= ball.y.lo && fit.y.hi >= ball.y.hi);
            if (step > 0 && fit.texel != held) ++changes;
            held = fit.texel;
        }
        CHECK(changes == 0);
        CHECK(held < 0.9);   // 1728 units over the map's 2042 free texels, finer than the game's whole units
    }
    std::puts("sun grid tests passed");
    return 0;
}
