// MenuTests.cpp - the menu's hold, the presses it counts, the laser on its picture, its numbers, why a setting is idle, the calibration's
// sums, and that the Quick page's switches are in NGVR.ini.
#include "ActionsLogic.h"
#include "ConfigLogic.h"
#include "Headset.h"
#include "InputLogic.h"
#include "MenuLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <iterator>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ngvr::menu;

    {   // fires once, on the frame the hold reaches its time, and again only after a release
        Hold h;
        int fired = 0, firedAt = -1;
        for (int f = 0; f < 300; ++f) {   // 3 s at 100 frames a second, held throughout
            if (StepHold(h, true, 0.01f, 2.0f)) { ++fired; firedAt = f; }
        }
        CHECK(fired == 1);
        CHECK(firedAt >= 199 && firedAt <= 201);
        CHECK(!StepHold(h, false, 0.01f, 2.0f));
        CHECK(!h.down && !h.fired && h.held == 0);
        for (int f = 0; f < 250; ++f) { if (StepHold(h, true, 0.01f, 2.0f)) ++fired; }
        CHECK(fired == 2);
        // let go just short of the time: nothing, and the next hold starts from nothing
        Hold s;
        for (int f = 0; f < 150; ++f) CHECK(!StepHold(s, true, 0.01f, 2.0f));
        CHECK(!StepHold(s, false, 0.01f, 2.0f));
        for (int f = 0; f < 150; ++f) CHECK(!StepHold(s, true, 0.01f, 2.0f));
        // 0 seconds: never
        Hold n;
        for (int f = 0; f < 50; ++f) CHECK(!StepHold(n, true, 0.01f, 0.0f));
    }

    {   // a button down as the menu opens is nothing until let go and pressed again
        constexpr std::uint32_t kTrigger = 8, kStick = 16, kB = 2;
        Buttons b;
        const std::uint32_t opening[2]{ kStick, kStick | kTrigger };
        Arm(b, opening);
        Step s = StepButtons(b, opening);
        CHECK(s.pressed[1] == 0 && s.held[1] == 0 && s.held[0] == 0);
        const std::uint32_t stillTrigger[2]{ 0, kTrigger };
        s = StepButtons(b, stillTrigger);
        CHECK(s.held[1] == 0 && s.pressed[1] == 0);   // the trigger held through the opening
        const std::uint32_t none[2]{ 0, 0 };
        s = StepButtons(b, none);
        CHECK(s.held[1] == 0);
        s = StepButtons(b, stillTrigger);
        CHECK(s.pressed[1] == kTrigger && s.held[1] == kTrigger);   // pressed again: a click
        s = StepButtons(b, stillTrigger);
        CHECK(s.pressed[1] == 0 && s.held[1] == kTrigger);           // held: no second press
        const std::uint32_t triggerAndB[2]{ 0, kTrigger | kB };
        s = StepButtons(b, triggerAndB);
        CHECK(s.pressed[1] == kB && s.held[1] == (kTrigger | kB));
    }

    {   // the hit in the picture's pixels, kept on it
        auto p = ToPixels(0.25f, 0.5f, 1100, 900);
        CHECK(std::abs(p.x - 275.0f) < 1e-3f && std::abs(p.y - 450.0f) < 1e-3f);
        p = ToPixels(-0.2f, 1.3f, 1100, 900);
        CHECK(p.x == 0.0f && p.y == 900.0f);
    }

    {   // the stick as the wheel
        CHECK(WheelNotches(0.1f, 0.2f, 6.0f, 0.01f) == 0.0f);
        CHECK(std::abs(WheelNotches(1.0f, 0.2f, 6.0f, 0.5f) - 0.6f) < 1e-5f);   // a long frame counts as a tenth of a second
        CHECK(std::abs(WheelNotches(-0.5f, 0.2f, 6.0f, 0.02f) + 0.06f) < 1e-5f);
    }

    {   // numbers on the page of every setting
        CHECK(DecimalsOf("0.6") == 2 && DecimalsOf("0.004") == 3 && DecimalsOf("2") == 2 && DecimalsOf("1e-07") == 2 && DecimalsOf("0.1234567") == 5);
        CHECK(FloatText(0.6000001, 2) == "0.6");
        CHECK(FloatText(2.0, 3) == "2");
        CHECK(FloatText(-0.0001, 2) == "0");
        CHECK(FloatText(0.0049, 3) == "0.005");
        CHECK(FloatText(105.25, 2) == "105.25");
        CHECK(FloatText(-1.5, 2) == "-1.5");
        CHECK(std::abs(DragSpeed(0.6f, 2) - 0.01f) < 1e-6f);   // the floor: a hundredth a pixel
        CHECK(std::abs(DragSpeed(120.0f, 2) - 0.48f) < 1e-5f);
        CHECK(std::abs(DragSpeed(0.0f, 0) - 0.05f) < 1e-6f);
        CHECK(SameValue("float", "0.60", "0.6") && !SameValue("float", "0.61", "0.6"));
        CHECK(SameValue("bool", "On", "1") && !SameValue("bool", "0", "1"));
        CHECK(SameValue("int", " 7", "7") && !SameValue("int", "7", "8"));
        CHECK(SameValue("string", "a b", "a b") && !SameValue("string", "A", "a"));
        CHECK(SameValue("float", "abc", "abc") && !SameValue("float", "abc", "0"));
    }

    {   // grouped by section, in reading order, Debug last, each setting once
        using ngvr::config::Record;
        std::vector<Record> r{ { "Debug", "bLog", "bool", "0", "0" }, { "Hands", "bA", "bool", "0", "0" }, { "Body", "fB", "float", "1", "1" },
            { "hands", "fC", "float", "1", "1" }, { "Hands", "BA", "bool", "0", "1" }, { "Body", "fD", "float", "1", "1" } };
        const auto s = BySection(r);
        CHECK(s.size() == 3);
        CHECK(s[0].name == "Hands" && s[0].rows == std::vector<std::size_t>({ 1, 3 }));
        CHECK(s[1].name == "Body" && s[1].rows == std::vector<std::size_t>({ 2, 5 }));
        CHECK(s[2].name == "Debug" && s[2].rows == std::vector<std::size_t>({ 0 }));
        // developers' settings: listed only when asked for, and a section left with none goes
        r[0].dev = r[3].dev = true;
        const auto p = BySection(r, false);
        CHECK(p.size() == 2);
        CHECK(p[0].name == "Hands" && p[0].rows == std::vector<std::size_t>({ 1 }));
        CHECK(p[1].name == "Body" && p[1].rows == std::vector<std::size_t>({ 2, 5 }));
        CHECK(BySection(r, true).size() == 3);
    }

    CHECK(Locked("Menu", "bEnabled") && Locked("menu", "BENABLED") && !Locked("Menu", "fWidth") && !Locked("Hands", "bEnabled"));

    {   // why a setting does nothing now
        std::map<std::string, bool> on{ { "Hands.bHandDamping", false }, { "Input.bSmoothTurn", true }, { "Body.bEnabled", false }, { "Hands.bTwoHand", true } };
        auto isOn = [&](std::string_view a_s, std::string_view a_k) { const auto f = on.find(std::string(a_s) + "." + std::string(a_k)); return f != on.end() && f->second; };
        CHECK(IdleBecause("Hands", "fHandDampingRotation", isOn) == "does nothing while [Hands] bHandDamping is off");
        CHECK(IdleBecause("Input", "iSnapTurnDegrees", isOn) == "not used while [Input] bSmoothTurn is on");
        CHECK(IdleBecause("Input", "fSmoothTurnSpeed", isOn).empty());
        CHECK(IdleBecause("body", "BFRIKPOSTURE", isOn) == "does nothing while [Body] bEnabled is off");
        CHECK(IdleBecause("Hands", "bTwoHandAnimationGrip", isOn).empty());
        CHECK(IdleBecause("Laser", "fSmoothing", isOn).empty());   // With: never idle
        CHECK(IdleBecause("Hands", "fGripUp", isOn).empty());
        on["Hands.bHandDamping"] = true; on["Input.bSmoothTurn"] = false; on["Body.bEnabled"] = true;
        CHECK(IdleBecause("Hands", "fHandDampingRotation", isOn).empty());
        CHECK(IdleBecause("Input", "iSnapTurnDegrees", isOn).empty());
        CHECK(IdleBecause("Input", "fSmoothTurnSpeed", isOn) == "does nothing while [Input] bSmoothTurn is off");
        CHECK(IdleBecause("Body", "bFrikPosture", isOn).empty());
        // every switch is a Quick switch, and every switch a Needs names is a switch
        for (const auto& r : kRelations) {
            CHECK(std::any_of(std::begin(kQuick), std::end(kQuick), [&](const Switch& a_q) { return Is(a_q.section, a_q.key, r.section, r.key); }));
            if (r.tie == Tie::Needs) CHECK(r.otherKey.front() == 'b');
            CHECK((r.tie == Tie::With) == !r.note.empty());
        }
    }

    {   // calibration
        CHECK(std::abs(SeatedOffset(1.62f, 1.17f) - 0.45f) < 1e-5f);
        CHECK(std::abs(SeatedOffset(1.6f, 1.1549f) - 0.45f) < 1e-5f);   // to the centimetre
        CHECK(SeatedOffset(1.5f, 1.6f) == 0.0f);                         // standing taller than before: nothing
        CHECK(SeatedOffset(1.9f, 0.1f) == 1.5f);
        float v = 1.0f;
        for (int i = 0; i < 50; ++i) v = Stepped(v, 0.02f, 0.5f, 2.0f);
        CHECK(std::abs(v - 2.0f) < 1e-6f);                                // kept within, and exact after 50 steps
        v = 1.0f;
        for (int i = 0; i < 7; ++i) v = Stepped(v, -0.02f, 0.5f, 2.0f);
        CHECK(std::abs(v - 0.86f) < 1e-6f);
        CHECK(FloatText(Stepped(0.98f, 0.02f, 0.5f, 2.0f), 3) == "1");
    }

    {   // after the menu closes, the game's pad comes back when nothing is pressed: fingers resting on controls don't count
        using namespace ngvr;
        CHECK(!AnyPressed(kStickTouch | kTriggerTouch, kStickTouch | kATouch | kBTouch | kTriggerTouch));
        CHECK(!AnyPressed(0, 0));
        CHECK(AnyPressed(kStickTouch | kTrigger, 0) && AnyPressed(0, kGrip) && AnyPressed(kMenu, kATouch) && AnyPressed(0, kStickClick));
    }

    CHECK(IsOn("1") && IsOn("TRUE") && IsOn("on") && IsOn("Yes"));
    CHECK(!IsOn("0") && !IsOn("") && !IsOn("false") && !IsOn("2"));

    {   // every switch on the Quick page is in the shipped NGVR.ini, as a switch, and off: the repo's defaults stay off until proven
        std::ifstream in(NGVR_SOURCE_DIR "/NGVR.ini", std::ios::binary);
        CHECK(in.good());
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        ngvr::config::Values v;
        v.parse(text);
        for (const auto& t : kQuick) {
            const auto* value = v.find(t.section, t.key);
            if (!value) std::printf("missing [%.*s] %.*s\n", static_cast<int>(t.section.size()), t.section.data(), static_cast<int>(t.key.size()), t.key.data());
            CHECK(value != nullptr);
            CHECK(*value == "0" || *value == "1");
            CHECK(t.key.front() == 'b');
            CHECK(!t.label.empty() && !t.help.empty());
        }
        CHECK(v.find("Menu", "bEnabled") && *v.find("Menu", "bEnabled") == "0");
        for (const auto& c : kCalibrated) {   // and every setting the Calibrate page names
            if (!v.find(c.section, c.key)) std::printf("missing [%.*s] %.*s\n", static_cast<int>(c.section.size()), c.section.data(), static_cast<int>(c.key.size()), c.key.data());
            CHECK(v.find(c.section, c.key) != nullptr);
        }
        for (const auto& r : kRelations) {   // and every setting a relation names is in it too
            if (!v.find(r.otherSection, r.otherKey)) std::printf("missing [%.*s] %.*s\n", static_cast<int>(r.otherSection.size()), r.otherSection.data(), static_cast<int>(r.otherKey.size()), r.otherKey.data());
            CHECK(v.find(r.section, r.key) && v.find(r.otherSection, r.otherKey));
        }
        // The Controls page: every setting it shows is in the file, and a list's value there is one of its items.
        const auto has = [&](std::string_view a_section, std::string_view a_key) {
            const bool there = v.find(a_section, a_key) != nullptr;
            if (!there) std::printf("missing [%.*s] %.*s\n", static_cast<int>(a_section.size()), a_section.data(), static_cast<int>(a_key.size()), a_key.data());
            return there;
        };
        for (const auto& c : kControlRows) CHECK(has("Input", c.key) && has("Input", c.swaps));
        for (const auto& n : kStickRows) CHECK(has(n.section, n.key));
        for (const auto& n : kHandRows) CHECK(has(n.section, n.key));
        for (const auto& c : kChoices) {
            CHECK(has(c.section, c.key));
            const int chosen = ChosenOf(c, *v.find(c.section, c.key));
            if (chosen < 0) std::printf("[%.*s] %.*s isn't one of its choices\n", static_cast<int>(c.section.size()), c.section.data(), static_cast<int>(c.key.size()), c.key.data());
            CHECK(chosen >= 0);
        }
    }

    {   // a list's items, which one a setting is, and what choosing one writes
        const auto* trigger = ChoicesOf("input", "SRIGHTTRIGGER");
        CHECK(trigger && !trigger->byIndex);
        CHECK(ItemsOf("A,B,None").size() == 3 && ItemsOf("A,B,None")[2] == "None" && ItemsOf("").empty());
        CHECK(ChosenOf(*trigger, "rt") == 47 && ChosenOf(*trigger, " RT ") == 47 && ChosenOf(*trigger, "Q") == -1);
        CHECK(ChoiceText(*trigger, 47) == "RT" && ChoiceText(*trigger, 99).empty());
        CHECK(ChosenOf(*trigger, "jump") == 2 && ChoiceText(*trigger, 2) == "Jump" && ChosenOf(*trigger, "none") == 0);
        // A control's list: None, every action of ActionsLogic's in its order, then every pad button.
        const auto items = ItemsOf(trigger->values);
        constexpr auto actions = std::size(ngvr::actions::kGameplayActions);
        CHECK(items.size() == 1 + actions + 16 && items[0] == "None");
        for (std::size_t i = 0; i < actions; ++i) CHECK(items[1 + i] == ngvr::actions::kGameplayActions[i]);
        for (std::size_t i = 1 + actions; i < items.size(); ++i) CHECK(ngvr::input::PadBitOf(ngvr::config::lower(items[i])) != 0);
        for (const char* key : { "sLeftGrip", "sLeftMenu", "sTurnStickUp", "sTurnStickDown" }) CHECK(ChoicesOf("Input", key)->values == trigger->values);
        const auto* wrist = ChoicesOf("Pipboy", "iHand");
        CHECK(wrist && wrist->byIndex && ChosenOf(*wrist, "1") == 1 && ChosenOf(*wrist, "2") == -1 && ChoiceText(*wrist, 0) == "0");
        CHECK(ChoicesOf("Input", "fStickDeadzone") == nullptr);
        // The Pip-Boy's mode, picked in the menu and live (play-test item 10 of 2026-11-20).
        const auto* mode = ChoicesOf("Pipboy", "sMode");
        CHECK(mode && !mode->byIndex && ChosenOf(*mode, "Wrist") == 1 && ChoiceText(*mode, 0) == "projected" && ChoiceText(*mode, 2) == "none");
    }

    std::printf("MenuTests: all passed\n");
    return 0;
}
