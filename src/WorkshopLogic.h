#pragma once
// WorkshopLogic.h - [Workshop]'s pure logic: the placement statuses and which of them place in red lets through. No game types, so
// tests/WorkshopTests.cpp can check it.
#include "MathLogic.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::workshop
{
    // The placement solver's status byte takes RE::Workshop::PlacementStatusValue's values (docs/BASE-BUILDING.md has where each is
    // written). Named here as [Workshop] sPlaceInRedReasons names them.
    inline constexpr std::array<std::string_view, 14> kStatusNames{ "NoEditItem", "Valid", "Floating", "Intersecting", "TerrainOnly", "Water",
        "SplineTooLong", "OutsideBuildArea", "RedundantSpline", "AttachedSplineInvalid", "Unsupported", "MustSnap", "RadiusOverlap", "Timer" };
    inline constexpr int kNoEditItem = 0, kValid = 1, kTimer = 13;

    inline std::string_view StatusName(int a_status)
    {
        return a_status >= 0 && a_status < static_cast<int>(kStatusNames.size()) ? kStatusNames[a_status] : std::string_view{ "unknown" };
    }

    // Wires have a test of their own that place in red doesn't reach, and the timer is the game's pause between placings, not a reason
    // the spot is wrong: none of them can be let through, nor NoEditItem and Valid, which aren't refusals.
    inline bool CanLetThrough(int a_status)
    {
        return a_status == 2 || a_status == 3 || a_status == 4 || a_status == 5 || a_status == 7 || (a_status >= 10 && a_status <= 12);
    }

    // [Workshop] sPlaceInRedReasons as a mask with bit N for status N: names matched without regard to case, spaces trimmed. Names that
    // aren't statuses, or are statuses that can't be let through, go in a_ignored if it's given.
    inline std::uint32_t ReasonsOf(std::string_view a_list, std::vector<std::string>* a_ignored = nullptr)
    {
        const auto same = [](std::string_view a, std::string_view b) {
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i) {
                const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
                if (lower(a[i]) != lower(b[i])) return false;
            }
            return true;
        };
        std::uint32_t mask = 0;
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            std::string_view name = a_list.substr(0, comma);
            a_list = comma == std::string_view::npos ? std::string_view{} : a_list.substr(comma + 1);
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.remove_prefix(1);
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.remove_suffix(1);
            if (name.empty()) continue;
            int found = -1;
            for (int s = 0; s < static_cast<int>(kStatusNames.size()); ++s)
                if (same(name, kStatusNames[s])) found = s;
            if (found >= 0 && CanLetThrough(found)) mask |= 1u << found;
            else if (a_ignored) a_ignored->emplace_back(name);
        }
        return mask;
    }

    inline bool Lets(std::uint32_t a_mask, int a_status) { return CanLetThrough(a_status) && (a_mask >> a_status & 1u); }

    // What the solver's status becomes at the end of its frame, before the game publishes it: Valid if place in red is on and lets
    // the reason through, else as it was. The highlight is chosen earlier, so a spot let through stays red.
    inline int StatusAfterSolver(int a_status, bool a_on, std::uint32_t a_mask) { return a_on && Lets(a_mask, a_status) ? kValid : a_status; }

    // Why PlaceCurrentReference's own test said no. It writes OutsideBuildArea, TerrainOnly or Water itself when one of those is why
    // (a_after differs from a_before); otherwise it read the solver's floating and intersecting flags for the item being placed, so
    // the reason is the solver's status this frame, before any override. -1 when neither says: nothing to let through.
    inline int TestRefusal(int a_before, int a_after, int a_solver)
    {
        if (a_after != a_before) return a_after;
        if (a_solver != kValid && a_solver != kNoEditItem) return a_solver;
        return -1;
    }

    // ---- The stick on what's held ([Workshop] fRotateSpeed, bRotateFine, bStickPushPull) ----

    // One call of one of the game's own stepping functions: its rotate (fItemRotationSpeed degrees times an amount it caps at 1) or its
    // push and pull (fItemHoldDistantSpeed units times an amount), made to move a_perSecond times the stick's push each second.
    // a_cap 0: no cap. a_positive is the stick's sign.
    struct Step
    {
        bool  positive = false;
        float amount = 0;
    };
    inline Step StepFor(float a_stick, float a_perSecond, float a_dt, float a_perCall, float a_cap)
    {
        if (a_stick == 0 || !(a_perSecond > 0) || !(a_perCall > 0) || !(a_dt > 0)) return {};
        float amount = std::fabs(a_stick) * a_perSecond * a_dt / a_perCall;
        if (a_cap > 0) amount = std::min(amount, a_cap);
        return { a_stick > 0, amount };
    }

    // How fast the stick turns what's held, in degrees a second at full push: the fine speed while bRotateFine is on, else fRotateSpeed.
    // 0 is the game's own, through its triggers.
    inline float TurnSpeed(bool a_fine, float a_coarse, float a_fineSpeed) { return a_fine ? a_fineSpeed : a_coarse; }

    // With bStickPushPull the stick's longer axis wins, as FO4VR's stick does (|x| over |y| rotates, else push and pull), so a push on a
    // slant doesn't do both.
    struct Split
    {
        float turn = 0, push = 0;
    };
    inline Split SplitStick(float a_x, float a_y, bool a_pushPull)
    {
        if (!a_pushPull) return { a_x, 0 };
        return std::fabs(a_x) >= std::fabs(a_y) ? Split{ a_x, 0 } : Split{ 0, a_y };
    }

    // While the stick works what's held it presses nothing else, and stays so until it's back near the middle: a grip let go with the
    // stick still over mustn't press the d-pad. a_active: it works what's held this poll. Returns whether it's kept from the rest.
    inline bool StepStickKept(bool& a_kept, bool a_active, float a_x, float a_y, float a_release)
    {
        a_kept = (a_active || a_kept) && (std::fabs(a_x) > a_release || std::fabs(a_y) > a_release);
        return a_kept || a_active;
    }

    // ---- The pointing line, steadied ([Workshop] fSmoothSeconds, fSmoothResetUnits) ----
    //
    // FO4VR averages the point it holds the item at over its last 10 frames, and starts again when that point moves more than 6 units
    // from the newest (fWorkshopPlacementMinDistanceThreshold:VRInput, uiWorkshopPlacementMaxRememberedPositions; its solver at
    // 0x1401fefba in 1.2.72). Here the line itself is averaged over a time, so every caller of ContextData gets one line: a_from and
    // a_along averaged, a_along made unit again. The held point, for the restart, is a_from + a_along * a_distance. One sample a
    // tracking frame (a_frame, the controllers' serial): several callers in one frame get the same answer and add nothing, and a hand
    // held still still adds its sample each frame, so a step from it is eased in.
    struct LineSmoother
    {
        struct Sample
        {
            math::Vec3 from, along, held;
            double     t = 0;
        };
        std::vector<Sample> samples;   // oldest first
        math::Vec3    outFrom, outAlong;
        std::uint64_t lastFrame = 0;
        bool          any = false;
        int           restarts = 0;

        void Clear() { samples.clear(); any = false; }

        void Step(std::uint64_t a_frame, const math::Vec3& a_from, const math::Vec3& a_along, float a_distance, double a_t, float a_window, float a_reset)
        {
            if (any && a_frame == lastFrame) return;
            any = true;
            lastFrame = a_frame;
            const math::Vec3 held = math::Add(a_from, math::Scale(a_along, a_distance));
            if (!samples.empty() && math::Length(math::Sub(held, samples.back().held)) > a_reset) {
                samples.clear();
                ++restarts;
            }
            samples.push_back({ a_from, a_along, held, a_t });
            std::size_t old = 0;
            while (old + 1 < samples.size() && samples[old].t < a_t - a_window) ++old;
            samples.erase(samples.begin(), samples.begin() + static_cast<std::ptrdiff_t>(old));
            math::Vec3 from, along;
            for (const auto& s : samples) {
                from = math::Add(from, s.from);
                along = math::Add(along, s.along);
            }
            const float n = static_cast<float>(samples.size());
            outFrom = math::Scale(from, 1.0f / n);
            outAlong = math::Length(along) > 0 ? math::Normalized(along) : a_along;
        }
    };
}
