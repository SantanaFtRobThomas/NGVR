#pragma once
// WorkshopLogic.h - [Workshop]'s pure logic: the placement statuses and which of them place in red lets through. No game types, so
// tests/WorkshopTests.cpp can check it.
#include <array>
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
}
