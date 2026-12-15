#include "PostureLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

using namespace ngvr;

int main()
{
    const posture::Settings s;
    CHECK(Near(posture::BodyPitch(0, 120, 0, false, s), 0));
    CHECK(Near(math::Deg(posture::BodyPitch(18, 120, 0, true, s)), 0.15f * 105.3f));
    CHECK(Near(math::Deg(posture::BodyPitch(18, 120, 0, false, s)), 0.15f * 105.3f / 1.2f));
    CHECK(Near(math::Deg(posture::BodyPitch(18, 120, math::Rad(30), true, s)), 0.15f * 108.3f));
    CHECK(Near(posture::BodyPitch(-10, 120, 0, false, s), 0));
    CHECK(Near(math::Deg(posture::BodyPitch(500, 120, 0, true, s)), 105.3f));
    CHECK(Near(posture::BodyPitch(10, 0, 0, false, s), 0));

    const float torso = 40, drop = 18, pitch = posture::BodyPitch(drop, 120, 0, false, s);
    const auto hips = posture::HipsFor(pitch, drop, 0, torso);
    CHECK(Near(hips.back, torso * std::sin(pitch)) && Near(hips.down, drop - torso * (1 - std::cos(pitch))));
    // the neck stays put, upright or leaning back at rest as the game's torso does (5.5 degrees)
    for (const float forward : { 0.0f, -3.8f, 2.0f }) {
        const float up = std::sqrt(torso * torso - forward * forward);
        for (const float d : { 0.0f, 18.0f, 34.0f }) {
            const float p = posture::BodyPitch(d, 112, 0, false, s);
            const auto h = posture::HipsFor(p, d, forward, up);
            const float neckY = -h.back + forward * std::cos(p) + up * std::sin(p), neckZ = -h.down - forward * std::sin(p) + up * std::cos(p);
            CHECK(Near(neckY, forward) && Near(neckZ, up - d));
        }
    }
    const auto plain = posture::HipsFor(0, drop, -3.8f, torso);
    CHECK(Near(plain.back, 0) && Near(plain.down, drop));

    std::printf("PostureTests: all passed\n");
    return 0;
}
