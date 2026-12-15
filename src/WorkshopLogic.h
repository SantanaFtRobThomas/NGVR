#pragma once
#include "MathLogic.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::workshop
{
    // in RE::Workshop::PlacementStatusValue's order, the solver's status byte values (docs/BASE-BUILDING.md has where each is written)
    inline constexpr std::array<std::string_view, 14> kStatusNames{ "NoEditItem", "Valid", "Floating", "Intersecting", "TerrainOnly", "Water",
        "SplineTooLong", "OutsideBuildArea", "RedundantSpline", "AttachedSplineInvalid", "Unsupported", "MustSnap", "RadiusOverlap", "Timer" };
    inline constexpr int kNoEditItem = 0, kValid = 1, kTimer = 13;

    inline std::string_view StatusName(int a_status)
    {
        return a_status >= 0 && a_status < static_cast<int>(kStatusNames.size()) ? kStatusNames[a_status] : std::string_view{ "unknown" };
    }

    // wire statuses have a test place in red can't reach; the timer is a pause, not a wrong spot
    inline bool CanLetThrough(int a_status)
    {
        return a_status == 2 || a_status == 3 || a_status == 4 || a_status == 5 || a_status == 7 || (a_status >= 10 && a_status <= 12);
    }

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

    // the highlight is chosen earlier in the solver, so a spot let through stays red
    inline int StatusAfterSolver(int a_status, bool a_on, std::uint32_t a_mask) { return a_on && Lets(a_mask, a_status) ? kValid : a_status; }

    // the test writes OutsideBuildArea, TerrainOnly or Water itself; otherwise it read the solver's flags, so the solver's status is why
    inline int TestRefusal(int a_before, int a_after, int a_solver)
    {
        if (a_after != a_before) return a_after;
        if (a_solver != kValid && a_solver != kNoEditItem) return a_solver;
        return -1;
    }


    // the game's rotate caps its amount at 1, hence a_cap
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

    inline float TurnSpeed(bool a_fine, float a_coarse, float a_fineSpeed) { return a_fine ? a_fineSpeed : a_coarse; }

    // the longer axis wins, as FO4VR's stick does, so a push on a slant doesn't do both
    struct Split
    {
        float turn = 0, push = 0;
    };
    inline Split SplitStick(float a_x, float a_y, bool a_pushPull)
    {
        if (!a_pushPull) return { a_x, 0 };
        return std::fabs(a_x) >= std::fabs(a_y) ? Split{ a_x, 0 } : Split{ 0, a_y };
    }

    // kept till the stick's back in the middle, so a grip let go with it over doesn't press the d-pad
    inline bool StepStickKept(bool& a_kept, bool a_active, float a_x, float a_y, float a_release)
    {
        a_kept = (a_active || a_kept) && (std::fabs(a_x) > a_release || std::fabs(a_y) > a_release);
        return a_kept || a_active;
    }

    // one sample a tracking frame: callers in one frame add nothing, and a hand held still still adds its sample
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


    inline std::vector<float> StepList(std::string_view a_list, const std::vector<float>& a_fallback)
    {
        std::vector<float> out;
        std::size_t at = 0;
        for (;;) {
            const auto comma = a_list.find(',', at);
            std::string item(a_list.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at));
            while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.pop_back();
            char* stop = nullptr;
            const float v = std::strtof(item.c_str(), &stop);
            if (!item.empty() && stop && *stop == 0 && std::isfinite(v) && v > 0) out.push_back(v);
            if (comma == std::string_view::npos) break;
            at = comma + 1;
        }
        return out.empty() ? a_fallback : out;
    }

    // the settings' own defaults, for a list with nothing usable in it
    inline constexpr std::string_view kNudgeStepsDefault = "1,5,10,25,50", kNudgeTurnStepsDefault = "1,5,15,45,90";

    inline float NudgeStep(std::string_view a_list, std::string_view a_default, int a_index)
    {
        const auto steps = StepList(a_list, StepList(a_default, { 1.0f }));
        return steps[static_cast<std::size_t>(std::clamp(a_index, 0, static_cast<int>(steps.size()) - 1))];
    }

    inline int NextNudgeStep(std::string_view a_list, std::string_view a_default, int a_index)
    {
        const int n = static_cast<int>(StepList(a_list, StepList(a_default, { 1.0f })).size());
        return (std::clamp(a_index, 0, n - 1) + 1) % n;
    }

    enum class NudgeFrame { World, Player, Object };
    inline constexpr std::array<std::string_view, 3> kNudgeFrameNames{ "World", "Player", "Object" };
    inline std::string_view NudgeFrameName(NudgeFrame a_frame) { return kNudgeFrameNames[static_cast<std::size_t>(a_frame)]; }
    inline std::optional<NudgeFrame> NudgeFrameOf(std::string_view a_name)
    {
        for (std::size_t i = 0; i < kNudgeFrameNames.size(); ++i) {
            const auto n = kNudgeFrameNames[i];
            if (n.size() == a_name.size() && std::equal(n.begin(), n.end(), a_name.begin(), [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); }))
                return static_cast<NudgeFrame>(i);
        }
        return std::nullopt;
    }
    inline NudgeFrame NextNudgeFrame(NudgeFrame a_frame) { return static_cast<NudgeFrame>((static_cast<int>(a_frame) + 1) % 3); }

    // headings clockwise from north (+y): h faces (sin h, cos h, 0), its right (cos h, -sin h, 0)
    inline math::Vec3 NudgeAxis(NudgeFrame a_frame, int a_axis, float a_playerHeading, float a_objectYaw)
    {
        if (a_axis == 2) return math::Vec3{ 0, 0, 1 };
        if (a_frame == NudgeFrame::World) return a_axis == 0 ? math::Vec3{ 1, 0, 0 } : math::Vec3{ 0, 1, 0 };
        const float h = a_frame == NudgeFrame::Player ? a_playerHeading : a_objectYaw;
        return a_axis == 0 ? math::Vec3{ std::cos(h), -std::sin(h), 0 } : math::Vec3{ std::sin(h), std::cos(h), 0 };
    }

    struct NudgeAction
    {
        enum class Kind { Move, Turn, Drop, Step, TurnStep, Frame } kind = Kind::Move;
        int axis = 0;   // move: 0 x, 1 y, 2 z; turn: 0 pitch (angle x), 1 roll (y), 2 yaw (z)
        int sign = 1;
    };
    inline std::optional<NudgeAction> NudgeActionOf(std::string_view a_name)
    {
        std::string n(a_name);
        for (auto& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n == "drop") return NudgeAction{ NudgeAction::Kind::Drop };
        if (n == "step") return NudgeAction{ NudgeAction::Kind::Step };
        if (n == "turnstep") return NudgeAction{ NudgeAction::Kind::TurnStep };
        if (n == "frame") return NudgeAction{ NudgeAction::Kind::Frame };
        if (n.size() < 2 || (n[0] != '+' && n[0] != '-')) return std::nullopt;
        const int sign = n[0] == '+' ? 1 : -1;
        const auto rest = std::string_view(n).substr(1);
        constexpr std::array<std::string_view, 3> moves{ "x", "y", "z" }, turns{ "pitch", "roll", "yaw" };
        for (int i = 0; i < 3; ++i) {
            if (rest == moves[static_cast<std::size_t>(i)]) return NudgeAction{ NudgeAction::Kind::Move, i, sign };
            if (rest == turns[static_cast<std::size_t>(i)]) return NudgeAction{ NudgeAction::Kind::Turn, i, sign };
        }
        return std::nullopt;
    }

    inline constexpr std::string_view kNudgeButtonsDefault =
        "+y,+z,+x,step,-y,-z,-x,+pitch,+yaw,+roll,turnstep,-pitch,-yaw,-roll,frame,drop,place";
    inline std::vector<std::string> NudgeButtons(std::string_view a_list, std::vector<std::string>* a_ignored = nullptr)
    {
        std::vector<std::string> out;
        std::size_t at = 0;
        for (;;) {
            const auto comma = a_list.find(',', at);
            std::string name(a_list.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at));
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(name.begin());
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
            for (auto& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!name.empty()) {
                if (name != "place" && !NudgeActionOf(name)) { if (a_ignored) a_ignored->push_back(name); }
                else if (std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
            }
            if (comma == std::string_view::npos) break;
            at = comma + 1;
        }
        return out.empty() && a_list != kNudgeButtonsDefault ? NudgeButtons(kNudgeButtonsDefault) : out;
    }

    inline std::string NudgeButtonLabel(std::string_view a_name)
    {
        if (a_name == "place") return "Place";
        const auto action = NudgeActionOf(a_name);
        if (!action) return std::string(a_name);
        using K = NudgeAction::Kind;
        switch (action->kind) {
        case K::Drop: return "Drop";
        case K::Step: return "Step";
        case K::TurnStep: return "Turn step";
        case K::Frame: return "Frame";
        case K::Move: return std::string(action->sign > 0 ? "+" : "-") + "XYZ"[action->axis];
        case K::Turn: {
            constexpr std::array<std::string_view, 3> turns{ "Pitch", "Roll", "Yaw" };
            return std::string(action->sign > 0 ? "+" : "-") + std::string(turns[static_cast<std::size_t>(action->axis)]);
        }
        }
        return std::string(a_name);
    }

    struct SwitchName { std::string_view key, label; };
    inline constexpr std::array<SwitchName, 7> kSwitchNames{ { { "bPlaceInRed", "Place in red" }, { "bGridSnap", "Grid snap" }, { "bObjectSnap", "Object snap" },
        { "bGroundSnap", "Ground snap" }, { "bOutlines", "Outlines" }, { "bRotateFine", "Fine turning" }, { "bNudge", "Nudge mode" } } };

    inline const SwitchName* SwitchNamed(std::string_view a_key)
    {
        const auto same = [](std::string_view a, std::string_view b) {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
        };
        for (const auto& s : kSwitchNames)
            if (same(a_key, s.key) || same(a_key, s.key.substr(1))) return &s;
        return nullptr;
    }

    inline constexpr std::string_view kPaletteButtonsDefault = "bPlaceInRed,bRotateFine,bObjectSnap,bNudge";
    inline constexpr std::size_t      kPaletteMostButtons = 8;
    inline std::vector<std::string_view> PaletteButtons(std::string_view a_list, std::vector<std::string>* a_ignored = nullptr)
    {
        std::vector<std::string_view> out;
        std::size_t at = 0;
        for (;;) {
            const auto comma = a_list.find(',', at);
            auto name = a_list.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at);
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.remove_prefix(1);
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.remove_suffix(1);
            if (!name.empty()) {
                const auto* s = SwitchNamed(name);
                if (!s || out.size() >= kPaletteMostButtons) { if (a_ignored) a_ignored->emplace_back(name); }
                else if (std::find(out.begin(), out.end(), s->key) == out.end()) out.push_back(s->key);
            }
            if (comma == std::string_view::npos) break;
            at = comma + 1;
        }
        return out.empty() && a_list != kPaletteButtonsDefault ? PaletteButtons(kPaletteButtonsDefault) : out;
    }

    // straight up or down has no upright plane to turn in, so it's left as it is
    inline math::Vec3 LiftedLine(const math::Vec3& a_along, float a_lift, float a_limit)
    {
        const float level = std::hypot(a_along.x, a_along.y);
        const float length = std::hypot(level, a_along.z);
        if (a_lift == 0 || level < 1e-4f || length < 1e-4f) return a_along;
        const float pitch = std::clamp(std::atan2(a_along.z, level) + a_lift, -a_limit, a_limit);
        const float across = std::cos(pitch) * length / level;
        return { a_along.x * across, a_along.y * across, std::sin(pitch) * length };
    }

    // engine headings, clockwise from +y in 0 to 2 pi; within about 3 degrees of vertical there's no heading
    inline std::optional<float> HeadingOfLine(const math::Vec3& a_along)
    {
        const float level = std::hypot(a_along.x, a_along.y);
        const float length = std::hypot(level, a_along.z);
        if (length < 1e-4f || level < 0.05f * length) return std::nullopt;
        float heading = std::atan2(a_along.x, a_along.y);
        if (heading < 0) heading += 2.0f * math::kPi;
        return heading;
    }

    inline float LiftToHold(float a_height, float a_hold, float a_pitchDown, float a_margin)
    {
        if (a_hold <= 0) return 0;
        const float want = std::asin(std::clamp((a_height - a_margin) / a_hold, -1.0f, 1.0f));
        return a_pitchDown > want ? a_pitchDown - want : 0;
    }

    enum class TwoMode { General, Spawn, Carry };
    inline TwoMode TwoModeOf(bool a_menuWanted, bool a_holding)
    {
        return a_menuWanted ? TwoMode::Spawn : a_holding ? TwoMode::Carry : TwoMode::General;
    }
    inline std::string_view TwoModeName(TwoMode a_mode)
    {
        return a_mode == TwoMode::Spawn ? "Spawn" : a_mode == TwoMode::Carry ? "Carry" : "General";
    }

    enum class TriggerHand { None, Off, Pointing };

    // with nothing pointed at, the pad's A would build the menu's item, so General's trigger and A do nothing
    struct TwoModeRoute
    {
        bool        browse = false;
        bool        work = false;
        TriggerHand trigger = TriggerHand::None;
        bool        buttonA = false;
        bool        menu = false;
    };
    inline TwoModeRoute TwoModeRouteOf(TwoMode a_mode, bool a_holding, bool a_gripBack, bool a_pointing, bool a_placeWithPointing = false)
    {
        TwoModeRoute r;
        if (a_mode == TwoMode::General) {
            r.trigger = a_pointing ? TriggerHand::Pointing : TriggerHand::None;
            r.buttonA = a_pointing;
            return r;
        }
        r.menu = a_mode == TwoMode::Spawn;
        r.trigger = a_placeWithPointing ? TriggerHand::Pointing : TriggerHand::Off;
        r.browse = r.menu && !a_gripBack;
        r.work = a_holding && !a_gripBack;
        return r;
    }

    // the game's B lets go of a new piece in Spawn and puts a carried one back where it was
    struct ModeTap
    {
        bool menuWanted = false;
        bool pressB = false;
    };
    inline ModeTap TapTwoModes(bool a_menuWanted, bool a_holding)
    {
        if (a_menuWanted || a_holding) return { false, a_holding };
        return { true, false };
    }

    struct TapOrHold
    {
        bool   down = false, done = false;
        double since = 0;
        int Step(bool a_down, double a_t, float a_hold)
        {
            int out = 0;
            if (a_down && !down) {
                since = a_t;
                done = false;
                if (a_hold <= 0) { done = true; out = 1; }
            }
            if (a_down && !done && a_t - since >= a_hold) { done = true; out = 2; }
            if (!a_down && down && !done) out = 1;
            down = a_down;
            return out;
        }
    };

    enum class SupplyControl { None, Lower, Click };
    inline std::optional<SupplyControl> SupplyControlOf(std::string_view a_name)
    {
        std::string n;
        for (const char c : a_name)
            if (c != ' ' && c != '\t') n += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n.empty() || n == "none") return SupplyControl::None;
        if (n == "lower") return SupplyControl::Lower;
        if (n == "click") return SupplyControl::Click;
        return std::nullopt;
    }

    enum class PointedAction { None, Scrap, Store };
    inline std::optional<PointedAction> PointedActionOf(std::string_view a_name)
    {
        std::string n;
        for (const char c : a_name)
            if (c != ' ' && c != '\t') n += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n.empty() || n == "none") return PointedAction::None;
        if (n == "scrap") return PointedAction::Scrap;
        if (n == "store") return PointedAction::Store;
        return std::nullopt;
    }
    inline std::string_view PointedActionName(PointedAction a_action)
    {
        return a_action == PointedAction::Scrap ? "scrap" : a_action == PointedAction::Store ? "store" : "none";
    }

    // only near the middle, so a push begun for walking never steps the menu as a grip's let go
    inline bool StickHandOver(bool& a_ours, bool a_want, float a_x, float a_y, float a_release)
    {
        if (a_ours != a_want && std::fabs(a_x) <= a_release && std::fabs(a_y) <= a_release) a_ours = a_want;
        return a_ours != a_want;
    }
}
