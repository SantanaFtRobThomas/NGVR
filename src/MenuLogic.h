#pragma once
// MenuLogic.h - NGVR's own menu in the headset ([Menu]): the hold that opens it, which presses count while it's open, where the laser
// is on its picture, and what the Quick page lists. No game and no ImGui here: tests/MenuTests.cpp.
#include "ConfigLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <span>
#include <string_view>
#include <vector>

namespace ngvr::menu
{
    // A control held a_seconds: true once per hold, on the frame it gets there; let go, it can fire again. a_seconds <= 0: never.
    struct Hold
    {
        bool  down = false, fired = false;
        float held = 0;
    };
    inline bool StepHold(Hold& a_h, bool a_down, float a_dt, float a_seconds)
    {
        if (!a_down || a_seconds <= 0) { a_h = {}; return false; }
        a_h.held = a_h.down ? a_h.held + std::max(a_dt, 0.0f) : 0.0f;
        a_h.down = true;
        if (a_h.fired || a_h.held < a_seconds) return false;
        a_h.fired = true;
        return true;
    }

    // The buttons while the menu is open, a bit each as Headset.h has them. One already down as the menu opens (the stick clicks that
    // opened it, a trigger still held) counts for nothing until it's let go: the menu mustn't take the hand that opened it as a click.
    struct Buttons
    {
        std::uint32_t was[2]{}, live[2]{};
    };
    // As the menu opens, with what's held then.
    inline void Arm(Buttons& a_b, const std::uint32_t a_now[2])
    {
        for (int h = 0; h < 2; ++h) { a_b.was[h] = a_now[h]; a_b.live[h] = ~a_now[h]; }
    }
    struct Step
    {
        std::uint32_t pressed[2]{};   // down this frame, and not last
        std::uint32_t held[2]{};      // down, and pressed since the menu opened
    };
    inline Step StepButtons(Buttons& a_b, const std::uint32_t a_now[2])
    {
        Step s;
        for (int h = 0; h < 2; ++h) {
            a_b.live[h] |= ~a_now[h];
            s.held[h] = a_now[h] & a_b.live[h];
            s.pressed[h] = s.held[h] & ~a_b.was[h];
            a_b.was[h] = a_now[h];
        }
        return s;
    }

    // Where the laser's hit is in the menu's picture, in its pixels: u from the left, v from the top, both 0..1 on it.
    struct Pixel { float x = 0, y = 0; };
    inline Pixel ToPixels(float a_u, float a_v, int a_width, int a_height)
    {
        return { std::clamp(a_u, 0.0f, 1.0f) * static_cast<float>(a_width), std::clamp(a_v, 0.0f, 1.0f) * static_cast<float>(a_height) };
    }

    // The right stick's y as the mouse wheel, in notches this frame: up scrolls up. Inside a_deadzone, nothing. A long frame counts as
    // a tenth of a second, so a stall doesn't throw the page.
    inline float WheelNotches(float a_stickY, float a_deadzone, float a_notchesPerSecond, float a_dt)
    {
        if (std::abs(a_stickY) <= a_deadzone) return 0.0f;
        return a_stickY * a_notchesPerSecond * std::clamp(a_dt, 0.0f, 0.1f);
    }

    // A setting's text as a switch: 1, true, yes and on are on, as config::Reader reads a bool.
    inline bool IsOn(std::string_view a_text)
    {
        auto is = [&](std::string_view a_word) {
            return a_text.size() == a_word.size() && std::equal(a_text.begin(), a_text.end(), a_word.begin(), [](char a, char b) { return (a >= 'A' && a <= 'Z' ? a - 'A' + 'a' : a) == b; });
        };
        return is("1") || is("true") || is("yes") || is("on");
    }

    // ---- The page of every setting -------------------------------------------------------------------------------------------
    // Decimal places for a float setting, shown and saved: as many as its default has, at least 2 and at most 5.
    inline int DecimalsOf(std::string_view a_default)
    {
        const auto dot = a_default.find('.');
        int n = 0;
        if (dot != std::string_view::npos) {
            for (auto c = dot + 1; c < a_default.size() && a_default[c] >= '0' && a_default[c] <= '9'; ++c) ++n;
        }
        return std::clamp(n, 2, 5);
    }

    // A float as a setting's text: rounded to a_decimals places, trailing zeros dropped. 0.600 is 0.6, 2.000 is 2, -0.0001 at 2 is 0.
    inline std::string FloatText(double a_value, int a_decimals)
    {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.*f", std::clamp(a_decimals, 0, 9), a_value);
        std::string s(buf);
        if (s.find('.') != std::string::npos) {
            while (s.back() == '0') s.pop_back();
            if (s.back() == '.') s.pop_back();
        }
        if (s == "-0") s = "0";
        return s;
    }

    // How far one pixel of a drag moves a number: 0.4% of its default's size, and at least one unit of its last decimal place. An
    // int moves at least a twentieth of a unit, so it takes 20 pixels a step.
    inline float DragSpeed(float a_default, int a_decimals)
    {
        const float least = a_decimals > 0 ? std::pow(10.0f, -static_cast<float>(a_decimals)) : 0.05f;
        return std::max(std::abs(a_default) * 0.004f, least);
    }

    // The same value, as its type reads it: 0.60 is 0.6, and On is 1. Text that doesn't read as the type is compared as text.
    inline bool SameValue(std::string_view a_type, std::string_view a_a, std::string_view a_b)
    {
        if (a_type == "bool") { bool x = false, y = false; if (config::parseBool(a_a, x) && config::parseBool(a_b, y)) return x == y; }
        if (a_type == "int") { int x = 0, y = 0; if (config::parseInt(a_a, x) && config::parseInt(a_b, y)) return x == y; }
        if (a_type == "float") {
            float x = 0, y = 0;
            if (config::parseFloat(a_a, x) && config::parseFloat(a_b, y)) return std::abs(x - y) <= 1e-6f * std::max({ 1.0f, std::abs(x), std::abs(y) });
        }
        return config::trim(a_a) == config::trim(a_b);
    }

    // A setting the page shows and won't change: [Menu] bEnabled, which off would shut the menu that changed it, with no way back.
    inline bool Locked(std::string_view a_section, std::string_view a_key)
    {
        return config::lower(a_section) == "menu" && config::lower(a_key) == "benabled";
    }

    // The settings by section, sections in the order the code first reads them and Debug last, each setting once, by its first record.
    struct Section
    {
        std::string              name;
        std::vector<std::size_t> rows;   // indices into the records
    };
    // a_dev: whether developers' settings (ConfigDev.h) are listed too.
    inline std::vector<Section> BySection(const std::vector<config::Record>& a_records, bool a_dev = true)
    {
        std::vector<Section> out;
        std::vector<std::string> seen;
        for (std::size_t i = 0; i < a_records.size(); ++i) {
            const auto& r = a_records[i];
            if (r.dev && !a_dev) continue;
            const auto name = config::lower(r.section) + "." + config::lower(r.key);
            if (std::find(seen.begin(), seen.end(), name) != seen.end()) continue;
            seen.push_back(name);
            auto s = std::find_if(out.begin(), out.end(), [&](const Section& a_s) { return config::lower(a_s.name) == config::lower(r.section); });
            if (s == out.end()) { out.push_back({ r.section, {} }); s = out.end() - 1; }
            s->rows.push_back(i);
        }
        std::stable_partition(out.begin(), out.end(), [](const Section& a_s) { return config::lower(a_s.name) != "debug"; });
        return out;
    }

    // ---- How settings bear on each other ----------------------------------------------------------------------------------------
    // Features that would otherwise fight, or settings that do nothing in some state, stated once here and shown together on the menu.
    // Each is from the code that reads them; a relation that only holds in part (the elbow hints against FRIK's arms: the folded
    // first-person arm still takes the hints) isn't listed.
    enum class Tie
    {
        Tunes,     // the other setting does nothing while the switch is off
        Needs,     // the switch does nothing while the other is off
        Instead,   // the other setting does nothing while the switch is on
        With,      // the other works alongside, both always in use: shown together, never dimmed
    };
    struct Relation
    {
        std::string_view section, key;   // the switch
        Tie              tie;
        std::string_view otherSection, otherKey;
        std::string_view note;           // for With: how the two bear on each other
    };
    inline constexpr Relation kRelations[]{
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmShoulderReach", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmShoulderDownwardDamp", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmElbowMinFlexionDegrees", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmElbowMaxFlexionDegrees", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmTwistWindowMinDegrees", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "bArmSmoothBlends", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmTwistRetention", {} },
        { "Hands", "bFrikArms", Tie::Tunes, "Hands", "fArmZoneScale", {} },
        { "Hands", "bFrikArms", Tie::With, "Body", "bFoldFirstPersonArm", "With the fold, the first-person arm ends at the elbow and FRIK's solve shows on the body's arm." },
        { "Hands", "bHandDamping", Tie::Tunes, "Hands", "fHandDampingRotation", {} },
        { "Hands", "bHandDamping", Tie::Tunes, "Hands", "fHandDampingTranslation", {} },
        { "Hands", "bHandDamping", Tie::With, "Laser", "fSmoothing", "The laser's own smoothing comes on top of steady hands: together the dot lags more." },
        { "Body", "bFrikPosture", Tie::Needs, "Body", "bEnabled", {} },
        { "Body", "bFrikPosture", Tie::Tunes, "Body", "fPostureDegrees", {} },
        { "Body", "bFrikPosture", Tie::Tunes, "Body", "fPostureLookDownShare", {} },
        { "Body", "bFrikPosture", Tie::Tunes, "Body", "fPostureOutsidePowerArmor", {} },
        { "Body", "bFrikPosture", Tie::With, "Body", "fLeanMostDegrees", "The lean and the posture's lean together stay within this." },
        { "Hands", "bTwoHandAnimationGrip", Tie::Needs, "Hands", "bTwoHand", {} },
        { "Hands", "bTwoHandAnimationGrip", Tie::Tunes, "Hands", "fTwoHandAnimationGripMostUnits", {} },
        { "Hands", "bTwoHandAnimationGrip", Tie::With, "Hands", "fTwoHandSeconds", "The off hand swings to the animation's hold over this time." },
        { "Input", "bSmoothTurn", Tie::Tunes, "Input", "fSmoothTurnSpeed", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightTriggerSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftTriggerSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightGripSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftGripSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightASwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightBSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftASwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftBSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightStickClickSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftStickClickSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bRightMenuSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bLeftMenuSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Input", "bSticksSwap", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Activate", "bHandSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Pipboy", "bHandSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Laser", "bHandSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "Reload", "bEjectSwaps", {} },
        { "Hands", "bLeftHanded", Tie::Tunes, "HandHud", "bHandsSwap", {} },
        { "Input", "bSmoothTurn", Tie::Instead, "Input", "iSnapTurnDegrees", {} },
        { "Input", "bSmoothTurn", Tie::Instead, "Input", "fSnapTurnThreshold", {} },
    };

    inline bool Is(std::string_view a_section, std::string_view a_key, std::string_view a_otherSection, std::string_view a_otherKey)
    {
        return config::lower(a_section) == config::lower(a_otherSection) && config::lower(a_key) == config::lower(a_otherKey);
    }

    // Why a setting does nothing as things are set now, or empty if it does: it tunes a switch that's off, a switch that's on replaces
    // it, or it's a switch that needs one that's off. a_isOn(section, key) says whether a switch is on now.
    template <class IsOn>
    std::string IdleBecause(std::string_view a_section, std::string_view a_key, IsOn&& a_isOn)
    {
        auto name = [](std::string_view a_s, std::string_view a_k) { return "[" + std::string(a_s) + "] " + std::string(a_k); };
        for (const auto& r : kRelations) {
            if (r.tie == Tie::Tunes && Is(a_section, a_key, r.otherSection, r.otherKey) && !a_isOn(r.section, r.key))
                return "does nothing while " + name(r.section, r.key) + " is off";
            if (r.tie == Tie::Instead && Is(a_section, a_key, r.otherSection, r.otherKey) && a_isOn(r.section, r.key))
                return "not used while " + name(r.section, r.key) + " is on";
            if (r.tie == Tie::Needs && Is(a_section, a_key, r.section, r.key) && !a_isOn(r.otherSection, r.otherKey))
                return "does nothing while " + name(r.otherSection, r.otherKey) + " is off";
        }
        return {};
    }

    // ---- Calibration ---------------------------------------------------------------------------------------------------------------
    // [Camera] fHeightOffset for playing seated: what lifts the eyes from where they are seated to where they were standing, to the
    // centimetre, never below 0 or above 1.5 m.
    inline float SeatedOffset(float a_standingEyes, float a_seatedEyes)
    {
        return std::clamp(std::round((a_standingEyes - a_seatedEyes) * 100.0f) / 100.0f, 0.0f, 1.5f);
    }

    // The settings the Calibrate page measures, steps or needs, by name: tested to be in NGVR.ini, as the Quick page's are.
    struct Named
    {
        std::string_view section, key;
    };
    inline constexpr Named kCalibrated[]{ { "Body", "fScale" }, { "Body", "bEnabled" }, { "Camera", "fHeightOffset" },
        { "Camera", "bHeightFromHeadset" }, { "Hands", "fArmScale" }, { "Camera", "fWorldScale" }, { "Hands", "fSwungTurnPitchDegrees" },
        { "Hands", "fSwungTurnYawDegrees" }, { "Hands", "fSwungTurnRollDegrees" } };

    // A step of a calibration button, kept within a_least and a_most and to the thousandth, so steps of 0.02 don't drift.
    inline float Stepped(float a_value, float a_step, float a_least, float a_most)
    {
        return std::clamp(std::round((a_value + a_step) * 1000.0f) / 1000.0f, a_least, a_most);
    }

    // The Quick page: the switches that change most how the game plays, each a [Section] key in NGVR.ini that can change while the game runs.
    struct Switch
    {
        std::string_view section, key, label, help;
    };
    inline constexpr Switch kQuick[]{
        { "Hands", "bFrikArms", "FRIK arms", "The shoulders reach after the hands, as FRIK solves an arm." },
        { "Hands", "bHandDamping", "Steady hands", "Takes the shake out of the hands, as FRIK does. Not through a scope." },
        { "Body", "bFrikPosture", "Bend at the hips", "As the head comes down the body leans and the hips go back, as FRIK does." },
        { "Hands", "bTwoHandAnimationGrip", "Off hand from the animation", "The other hand holds a two-handed gun where the game's animation has it." },
        { "Input", "bSmoothTurn", "Smooth turning", "The right stick turns you steadily instead of in snaps." },
        { "Camera", "bNoCameraShake", "No camera shake", "Explosions, a big creature's steps and scenes don't shake your view." },
        { "Hands", "bLeftHanded", "Left-handed", "The gun in the left hand. Which controls change hands with it is on the Controls page." },
    };

    // ---- The Controls page -----------------------------------------------------------------------------------------------------
    // A setting offered as a list instead of as text: its values as NGVR.ini spells them, comma-separated. byIndex: an int setting, the
    // value being the place in the list (iHand: 0 left, 1 right).
    struct Choices
    {
        std::string_view section, key, values;
        bool             byIndex = false;
    };
    // A control or a flick: None, the game's actions in play (ActionsLogic.h kGameplayActions, in its order), then the pad's buttons.
    inline constexpr std::string_view kControlValues =
        "None,Activate,Jump,Sneak,Sprint,ReadyWeapon,PrimaryAttack,SecondaryAttack,Melee,VATS,Pipboy,Pause,TogglePOV,QuickkeyUp,QuickkeyDown,"
        "QuickkeyLeft,QuickkeyRight,Run,ToggleAlwaysRun,AutoMove,Quickkeys,QuickInventory,QuickData,QuickStats,QuickMap,QuickRadio,Quickkey1,"
        "Quickkey2,Quickkey3,Quickkey4,Quickkey5,Quickkey6,Quickkey7,Quickkey8,Quickkey9,Quickkey10,Quickkey11,Quickkey12,Quicksave,Quickload,"
        "A,B,X,Y,LB,RB,LT,RT,Start,Back,LS,RS,DpadUp,DpadDown,DpadLeft,DpadRight";
    inline constexpr Choices kChoices[]{
        { "Input", "sRightTrigger", kControlValues }, { "Input", "sLeftTrigger", kControlValues }, { "Input", "sRightGrip", kControlValues },
        { "Input", "sLeftGrip", kControlValues }, { "Input", "sRightA", kControlValues }, { "Input", "sRightB", kControlValues },
        { "Input", "sLeftA", kControlValues }, { "Input", "sLeftB", kControlValues }, { "Input", "sRightStickClick", kControlValues },
        { "Input", "sLeftStickClick", kControlValues }, { "Input", "sRightMenu", kControlValues }, { "Input", "sLeftMenu", kControlValues },
        { "Input", "sTurnStickUp", kControlValues }, { "Input", "sTurnStickDown", kControlValues }, { "Input", "sLeftStick", "Move,Turn,None" },
        { "Input", "sRightStick", "Move,Turn,None" },
        { "Input", "sMoveRelativeTo", "head,left,right" }, { "Activate", "sHand", "right,left,head" },
        { "Reload", "sEject", "RightA,RightB,RightStick,LeftA,LeftB,LeftStick" }, { "Pipboy", "iHand", "Left,Right", true },
        { "Pipboy", "sMode", "projected,wrist,none" },
        { "Laser", "iHand", "Left,Right", true },
        { "DLSS", "sMode", "DLAA,Quality,Balanced,Performance,UltraPerformance" },
    };

    // ---- The Performance page ---------------------------------------------------------------------------------------------------
    // The settings that change the frame's cost most, by what they spend: a heading, then each with a line on what it trades.
    struct PerfRow
    {
        std::string_view section, key, note;
    };
    struct PerfGroup
    {
        std::string_view       title, about;
        std::span<const PerfRow> rows;
    };
    inline constexpr PerfRow kPerfDlss[]{
        { "DLSS", "bEnable", "DLSS or DLAA makes the eyes from the picture the game drew; off, the game's own picture at its size, no TAA" },
        { "DLSS", "sMode", "how small the game draws before DLSS: DLAA the whole size, then Quality, Balanced, Performance, UltraPerformance" },
        { "DLSS", "bDynamic", "draws smaller while the GPU can't hold the headset's rate (with fRenderFraction 1 and bBorrowRightEye off)" },
        { "DLSS", "fDynamicMin", "the least share of each side bDynamic draws" },
        { "DLSS", "fRenderFraction", "the eyes' targets' size for bDynamic: 1 lets it draw up to the whole size" },
        { "Stereo", "bEdgeAntialias", "with DLSS off, NGVR smooths each eye's edges itself (a pass like FXAA)" },
    };
    inline constexpr PerfRow kPerfGpu[]{
        { "Stereo", "fRenderScale", "each eye's size against the headset's own: the GPU's biggest lever" },
        { "Stereo", "bFoveatedShading", "shades the eyes' edges coarser (needs NGVR's DXVK)" },
        { "Stereo", "bAmbientOcclusion", "the game's ambient occlusion in each eye" },
        { "Stereo", "bScreenSpaceReflections", "the game's screen-space reflections" },
        { "Stereo", "bGodRays", "the game's god rays" },
        { "Stereo", "bBorrowRightEye", "the right eye takes the left's shadows and lighting work where it can: less GPU, a seam at times" },
    };
    inline constexpr PerfRow kPerfCpu[]{
        { "Stereo", "bInterfaceLayersOnce", "the game's interface drawn once a frame rather than for each eye" },
        { "Stereo", "bImageSpaceTailOnce", "the image-space effects' setup made once a frame" },
        { "Game", "iVisQueryJobs", "the occlusion queries' jobs spread over this many threads (0: the game's 4)" },
        { "Game", "sDxvkCachedResources", "DXVK keeps the game's dynamic buffers in cached memory: c saves about 1 ms where the CPU is the limit" },
        { "Stereo", "bSinglePass", "the right eye's G-buffer drawn with the left's draws: less CPU, more GPU, a known ghost" },
    };
    inline constexpr PerfRow kPerfPacing[]{
        { "VR", "bLatePoseWait", "the headset's pose wait made as the world's render starts, so the head drawn is newer" },
        { "VR", "bWaitAtGBuffer", "the wait made later, at the left eye's G-buffer: holds the rate in heavy places, stretches more on quick turns; turned on, a restart if it was off at the start" },
        { "VR", "bWaitWhenLate", "with bWaitAtGBuffer, the later wait only while frames run late without it" },
        { "VR", "bOwnHeadPrediction", "the head's motion told ahead from its own samples where the runtime gives none" },
    };
    inline constexpr PerfRow kPerfMeter[]{
        { "PerfMeter", "bEnabled", "CPU and GPU time, DLSS and reprojections beside the off hand" },
    };
    inline constexpr PerfGroup kPerfGroups[]{
        { "Upscaling", "DLSS draws the eyes smaller and fills them in; it adds GPU time of its own.", kPerfDlss },
        { "GPU", "What the GPU draws for each eye.", kPerfGpu },
        { "CPU", "The render thread's work a frame.", kPerfCpu },
        { "Frame pacing", "When the frame takes the headset's pose.", kPerfPacing },
        { "Meter", "", kPerfMeter },
    };

    inline const Choices* ChoicesOf(std::string_view a_section, std::string_view a_key)
    {
        for (const auto& c : kChoices)
            if (config::lower(c.section) == config::lower(a_section) && config::lower(c.key) == config::lower(a_key)) return &c;
        return nullptr;
    }

    // The list's items, in order.
    inline std::vector<std::string_view> ItemsOf(std::string_view a_values)
    {
        std::vector<std::string_view> out;
        while (!a_values.empty()) {
            const auto comma = a_values.find(',');
            out.push_back(a_values.substr(0, comma));
            a_values = comma == std::string_view::npos ? std::string_view{} : a_values.substr(comma + 1);
        }
        return out;
    }

    // Which item a setting's text is, either case; -1 for none of them. byIndex: the number itself.
    inline int ChosenOf(const Choices& a_c, std::string_view a_text)
    {
        const auto items = ItemsOf(a_c.values);
        if (a_c.byIndex) {
            int i = -1;
            return config::parseInt(a_text, i) && i >= 0 && i < static_cast<int>(items.size()) ? i : -1;
        }
        for (std::size_t i = 0; i < items.size(); ++i)
            if (config::lower(items[i]) == config::lower(config::trim(a_text))) return static_cast<int>(i);
        return -1;
    }

    // What choosing item a_i writes.
    inline std::string ChoiceText(const Choices& a_c, int a_i)
    {
        const auto items = ItemsOf(a_c.values);
        if (a_i < 0 || a_i >= static_cast<int>(items.size())) return {};
        return a_c.byIndex ? std::to_string(a_i) : std::string(items[a_i]);
    }

    // The Controls page's buttons: each VR control by name, with its key and its switch for changing hands left-handed, in
    // Settings::map's order.
    struct ControlRow
    {
        std::string_view label, key, swaps;
    };
    inline constexpr ControlRow kControlRows[12]{
        { "Right trigger", "sRightTrigger", "bRightTriggerSwaps" }, { "Left trigger", "sLeftTrigger", "bLeftTriggerSwaps" },
        { "Right grip", "sRightGrip", "bRightGripSwaps" }, { "Left grip", "sLeftGrip", "bLeftGripSwaps" },
        { "Right A", "sRightA", "bRightASwaps" }, { "Right B", "sRightB", "bRightBSwaps" }, { "Left A (X)", "sLeftA", "bLeftASwaps" },
        { "Left B (Y)", "sLeftB", "bLeftBSwaps" }, { "Right stick click", "sRightStickClick", "bRightStickClickSwaps" },
        { "Left stick click", "sLeftStickClick", "bLeftStickClickSwaps" }, { "Right menu", "sRightMenu", "bRightMenuSwaps" },
        { "Left menu", "sLeftMenu", "bLeftMenuSwaps" },
    };
    // The page's other settings, by group, each a [Section] key.
    inline constexpr Named kStickRows[]{ { "Input", "sLeftStick" }, { "Input", "sRightStick" }, { "Input", "bSticksSwap" }, { "Input", "sTurnStickUp" },
        { "Input", "sTurnStickDown" }, { "Input", "bFlickSkipsLine" }, { "Input", "fFlickThreshold" }, { "Input", "sMoveRelativeTo" }, { "Input", "bSmoothTurn" },
        { "Input", "iSnapTurnDegrees" } };
    inline constexpr Named kHandRows[]{ { "Activate", "sHand" }, { "Activate", "bHandSwaps" }, { "Pipboy", "iHand" }, { "Pipboy", "bHandSwaps" },
        { "Laser", "iHand" }, { "Laser", "bHandSwaps" }, { "Reload", "sEject" }, { "Reload", "bEjectSwaps" }, { "HandHud", "bHandsSwap" },
        { "Quick", "bLeftHandedAtLaser" }, { "Workshop", "bPointerSwaps" } };
}
