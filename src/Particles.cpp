// Particles.cpp - [Stereo] bUprightParticles. The game draws a particle system (NiParticles, geometry type 1) by building each sprite's four
// corners on the CPU as it draws (2277107, called once, from the draw by geometry type 2318696 at +0xD5). The builder turns them by the
// view's up and right from the renderer's state (the thread's context at TLS +0xB20, else the global 2704428; its shadow state's ViewData,
// +0x2260 up and +0x2270 right). Those carry the head's roll, so smoke and fire tilt with the head. Around that one call the pair is swapped
// for one without the roll and put back after. The particles' places are untouched; only each sprite's picture turns.
#include "Particles.h"
#include "Config.h"
#include "ParticlesLogic.h"
#include <cmath>
#include <cstring>
#include <format>
#include <string>
#include <intrin.h>

namespace ngvr::particles
{
    namespace
    {
        using Build_t = void(std::uint32_t, void*, void*);
        REL::THook<Build_t>* g_build = nullptr;
        std::uint64_t        g_calls = 0;
        constexpr std::size_t kUp = 0x2260, kRight = 0x2270;

        std::byte* Context()
        {
            static const auto tlsIndex = REL::ID{ 2787938 }.address();
            static const auto global = REL::ID{ 2704428 }.address();
            const auto index = *reinterpret_cast<const std::uint32_t*>(tlsIndex);
            auto* const slots = reinterpret_cast<std::byte**>(__readgsqword(0x58));
            auto* const own = *reinterpret_cast<std::byte**>(slots[index] + 0xB20);
            return own ? own : *reinterpret_cast<std::byte**>(global);
        }

        math::Vec3 Read(const std::byte* a_at) { const auto* f = reinterpret_cast<const float*>(a_at); return { f[0], f[1], f[2] }; }
        void Write(std::byte* a_at, const math::Vec3& a_v) { auto* f = reinterpret_cast<float*>(a_at); f[0] = a_v.x; f[1] = a_v.y; f[2] = a_v.z; }

        float Half(std::uint16_t a_h)
        {
            const std::uint32_t sign = (a_h >> 15) & 1, exp = (a_h >> 10) & 0x1F, man = a_h & 0x3FF;
            float v = exp == 0 ? std::ldexp(static_cast<float>(man), -24) : std::ldexp(static_cast<float>(man | 0x400), static_cast<int>(exp) - 25);
            return sign ? -v : v;
        }

        // The consumer's side: each sprite's first edge as written (16-byte vertices, four a sprite, x y z as halves in the system's own
        // space), turned to the world by the system's rotation (the builder's sum the other way) and measured as an angle in the level
        // view's right and up. One system, the first of 10 or more sprites seen, its first three sprites, once a second of calls.
        const void* g_watched = nullptr;
        std::uint64_t g_lastCornerLog = 0;
        void LogCorners(std::uint32_t a_count, const void* a_geometry, const void* a_out, const math::Vec3& a_up, const math::Vec3& a_right)
        {
            if (!g_watched && a_count >= 10) g_watched = a_geometry;
            if (a_geometry != g_watched || a_count < 3 || g_calls - g_lastCornerLog < 3000) return;
            g_lastCornerLog = g_calls;
            math::Vec3 levelUp, levelRight;
            UprightAxes(a_up, a_right, levelUp, levelRight);
            const auto* g = static_cast<const std::byte*>(a_geometry);
            const auto row = [&](int i) { const auto* f = reinterpret_cast<const float*>(g + 0x70 + 0x10 * i); return math::Vec3{ f[0], f[1], f[2] }; };
            const auto* v = static_cast<const std::uint16_t*>(a_out);
            std::string text;
            for (int sprite = 0; sprite < 3; ++sprite) {
                const auto* v0 = v + sprite * 32;   // 4 vertices of 8 halves
                const auto* v1 = v0 + 8;
                const math::Vec3 e{ Half(v1[0]) - Half(v0[0]), Half(v1[1]) - Half(v0[1]), Half(v1[2]) - Half(v0[2]) };
                const auto world = math::Add(math::Add(math::Scale(row(0), e.x), math::Scale(row(1), e.y)), math::Scale(row(2), e.z));
                const float deg = std::atan2(math::Dot(world, levelRight), math::Dot(world, levelUp)) * 57.2957795f;
                text += std::format(" {:.1f}", deg);
            }
            REX::INFO("particles: system {} of {} sprites, call {}: first edges at{} degrees from the level up", a_geometry, a_count, g_calls, text);
        }

        void HookedBuild(std::uint32_t a_count, void* a_geometry, void* a_out)
        {
            const auto& s = GetSettings();
            std::byte* const ctx = Context();
            if (!ctx) { (*g_build)(a_count, a_geometry, a_out); return; }
            const math::Vec3 up = Read(ctx + kUp), right = Read(ctx + kRight);
            math::Vec3 newUp = up, newRight = right;
            if (s.uprightParticles) UprightAxes(up, right, newUp, newRight);
            if (s.logParticleAxes && g_calls % 600 == 0) {
                const auto view = math::Cross(up, right);
                REX::INFO("particles: call {}, {} sprites; up {:.3f} {:.3f} {:.3f}, right {:.3f} {:.3f} {:.3f}, up x right {:.3f} {:.3f} {:.3f}; given up "
                          "{:.3f} {:.3f} {:.3f}, right {:.3f} {:.3f} {:.3f}",
                    g_calls, a_count, up.x, up.y, up.z, right.x, right.y, right.z, view.x, view.y, view.z, newUp.x, newUp.y, newUp.z,
                    newRight.x, newRight.y, newRight.z);
            }
            ++g_calls;
            if (s.uprightParticles) {
                alignas(16) std::byte keep[0x20];
                std::memcpy(keep, ctx + kUp, sizeof(keep));
                Write(ctx + kUp, newUp);
                Write(ctx + kRight, newRight);
                (*g_build)(a_count, a_geometry, a_out);
                std::memcpy(ctx + kUp, keep, sizeof(keep));
            } else {
                (*g_build)(a_count, a_geometry, a_out);
            }
            if (s.logParticleAxes) LogCorners(a_count, a_geometry, a_out, up, right);
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.uprightParticles && !s.logParticleAxes) return;
        // E8 call at 0x14221f155 in 1.11.240: the draw's case for particles.
        // The call and its target both: another call at this spot would be hooked with the builder's signature.
        const auto site = REL::ID{ 2318696 }.address() + 0xD5;
        const auto* const call = reinterpret_cast<const std::uint8_t*>(site);
        std::int32_t rel = 0;
        std::memcpy(&rel, call + 1, sizeof(rel));
        if (call[0] != 0xE8 || site + 5 + rel != REL::ID{ 2277107 }.address()) {
            REX::WARN("particles: the particle builder's call isn't as expected, so bUprightParticles does nothing");
            return;
        }
        static REL::THook<Build_t> build{ "the particle corner builder", REL::ID{ 2318696 }, 0xD5, &HookedBuild };
        g_build = &build;   // before Enable: the hook can run as soon as it's on
        build.Init();
        if (!build.Enable()) {
            REX::WARN("particles: the particle builder's hook didn't go on, so bUprightParticles does nothing");
            return;
        }
        REX::INFO("particles: hook on (upright {}, log {})", s.uprightParticles, s.logParticleAxes);
    }
}
