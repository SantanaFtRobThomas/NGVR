#pragma once
#include "InputLogic.h"
#include "RouteLogic.h"
#include "UiLogic.h"
#include "GlyphLogic.h"
#include "PadLogic.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::prompts
{
    // must match Settings::map's order, [Input] sRightTrigger to sLeftMenu
    enum class Control : int
    {
        RightTrigger, LeftTrigger, RightGrip, LeftGrip, RightA, RightB, LeftA, LeftB, RightStickClick, LeftStickClick, RightMenu, LeftMenu,
        None
    };

    // letters read off the controller font; X and Y are the triggers as wide pills, lower case the PlayStation set
    inline std::string_view PadOfGlyph(char a_c)
    {
        switch (a_c) {
        case 'A': return "a";
        case 'B': return "b";
        case 'C': return "x";
        case 'D': return "y";
        case 'E': return "back";
        case 'G': return "lb";
        case 'L': return "rb";
        case 'H': return "ls";
        case 'M': return "rs";
        case 'I': case 'J': case 'Y': return "lt";
        case 'N': case 'X': return "rt";
        case 'O': return "start";
        default: return "";
        }
    }

    // the font's d-pad: W V T U (w v t u) each way, s the cross ([_Dpad_None]); others by PadOfGlyph
    inline std::uint32_t PadBitsOfGlyph(char a_c)
    {
        switch (a_c) {
        case 'W': case 'w': return input::PadBitOf("dpadup");
        case 'V': case 'v': return input::PadBitOf("dpaddown");
        case 'T': case 't': return input::PadBitOf("dpadleft");
        case 'U': case 'u': return input::PadBitOf("dpadright");
        case 's': return input::PadBitOf("dpadup") | input::PadBitOf("dpaddown") | input::PadBitOf("dpadleft") | input::PadBitOf("dpadright");
        default: return input::PadBitOf(PadOfGlyph(a_c));
        }
    }

    // the font has no glyph for the grips, so they get 0
    inline char GlyphOfControl(Control a_c)
    {
        switch (a_c) {
        case Control::RightA: return 'A';
        case Control::RightB: return 'B';
        case Control::LeftA: return 'C';
        case Control::LeftB: return 'D';
        case Control::RightTrigger: return 'N';
        case Control::LeftTrigger: return 'I';
        case Control::RightStickClick: return 'M';
        case Control::LeftStickClick: return 'H';
        case Control::RightMenu: case Control::LeftMenu: return 'O';
        default: return 0;
        }
    }

    // the Frame's marks follow SteamVR's legacy_bindings_frame_controller.json in drivers/frame_controller
    enum class Kind : int { Touch, Index, Vive, WindowsMR, Frame };
    inline constexpr std::array<std::string_view, 5> kKindNames{ "Touch", "Index", "Vive", "WindowsMR", "Frame" };

    struct Mark
    {
        char        glyph = 0;
        std::string text;
        bool        hide = false;
        char        glyph2 = 0;
        std::string text2;
        glyphs::Glyph image = glyphs::Glyph::None;
        bool None() const { return glyph == 0 && text.empty() && !hide; }
        bool Pair() const { return glyph2 != 0 || !text2.empty(); }
        bool operator==(const Mark&) const = default;
    };
    using Marks = std::array<Mark, 12>;

    inline constexpr std::array<std::string_view, 12> kControlNames{ "RightTrigger", "LeftTrigger", "RightGrip", "LeftGrip", "RightA", "RightB", "LeftA",
        "LeftB", "RightStickClick", "LeftStickClick", "RightMenu", "LeftMenu" };

    inline std::string Lower(std::string_view a_s)
    {
        std::string out(a_s);
        for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    using pad::SameWord;
    using pad::Trim;

    // names from OpenVR's Prop_ControllerType_String or OpenXR's interaction profile path
    inline Kind KindOfRuntime(std::string_view a_name)
    {
        const auto l = Lower(a_name);
        const auto has = [&](std::string_view w) { return l.find(w) != std::string::npos; };
        if (has("frame_controller")) return Kind::Frame;
        if (has("knuckles") || has("index_controller")) return Kind::Index;
        if (has("vive_controller")) return Kind::Vive;   // not "vive_cosmos_controller", which has letters
        if (has("holographic") || has("microsoft/motion_controller")) return Kind::WindowsMR;
        return Kind::Touch;
    }
    inline std::optional<Kind> KindOfSetting(std::string_view a_s)
    {
        for (std::size_t i = 0; i < kKindNames.size(); ++i)
            if (SameWord(Trim(a_s), kKindNames[i])) return static_cast<Kind>(i);
        return std::nullopt;
    }

    inline Marks DefaultMarks(Kind a_k)
    {
        Marks m;
        const auto g = [&](Control c, char ch) { m[static_cast<int>(c)].glyph = ch; };
        const auto t = [&](Control c, const char* s) { m[static_cast<int>(c)].text = s; };
        g(Control::RightTrigger, 'N');
        g(Control::LeftTrigger, 'I');
        t(Control::RightGrip, "R GRIP");
        t(Control::LeftGrip, "L GRIP");
        if (a_k == Kind::Touch || a_k == Kind::Index) {
            g(Control::RightA, 'A');
            g(Control::RightB, 'B');
            g(Control::LeftA, a_k == Kind::Index ? 'A' : 'C');
            g(Control::LeftB, a_k == Kind::Index ? 'B' : 'D');
            g(Control::RightStickClick, 'M');
            g(Control::LeftStickClick, 'H');
            g(Control::RightMenu, 'O');
            g(Control::LeftMenu, 'O');
        } else if (a_k == Kind::Frame) {
            g(Control::RightA, 'A');
            g(Control::RightB, 'B');
            g(Control::LeftA, 'V');
            g(Control::LeftB, 'W');
            g(Control::RightStickClick, 'M');
            g(Control::LeftStickClick, 'H');
            g(Control::RightMenu, 'O');
            g(Control::LeftMenu, 'E');
        } else {
            t(Control::RightB, "R MENU");
            t(Control::LeftB, "L MENU");
            if (a_k == Kind::Vive) {
                t(Control::RightStickClick, "R PAD");
                t(Control::LeftStickClick, "L PAD");
            } else {
                g(Control::RightStickClick, 'M');
                g(Control::LeftStickClick, 'H');
            }
        }
        return m;
    }

    inline void PadMarks(Marks& a_marks, const pad::Map (&a_maps)[2])
    {
        using pad::Does;
        using pad::Region;
        for (int h = 0; h < 2; ++h) {
            const bool right = h == 1;
            const std::pair<Does, Control> controls[]{ { Does::A, right ? Control::RightA : Control::LeftA }, { Does::B, right ? Control::RightB : Control::LeftB },
                { Does::Menu, right ? Control::RightMenu : Control::LeftMenu }, { Does::StickClick, right ? Control::RightStickClick : Control::LeftStickClick } };
            for (const auto& [does, control] : controls) {
                Mark& slot = a_marks[static_cast<int>(control)];
                const unsigned bits = pad::RegionsDoing(a_maps[h], does);
                if (bits == 0) {
                    if (does == Does::A || does == Does::StickClick) slot = Mark{};
                    continue;
                }
                if ((does == Does::B || does == Does::Menu) && !slot.None()) continue;
                Mark m;
                const auto bit = [](Region r) { return 1u << static_cast<int>(r); };
                if (bits == bit(Region::Centre)) {
                    m.text = right ? "R PAD" : "L PAD";
                    m.image = right ? glyphs::Glyph::RPadCentre : glyphs::Glyph::LPadCentre;
                } else if (bits == pad::kEdgeBits) {
                    m.text = right ? "R PAD EDGE" : "L PAD EDGE";
                    m.image = right ? glyphs::Glyph::RPadEdge : glyphs::Glyph::LPadEdge;
                } else if (bits == bit(Region::Up)) {
                    m.glyph = 'W';
                    m.image = glyphs::Glyph::PadUp;
                } else if (bits == bit(Region::Down)) {
                    m.glyph = 'V';
                    m.image = glyphs::Glyph::PadDown;
                } else if (bits == bit(Region::Left)) {
                    m.glyph = 'T';
                    m.image = glyphs::Glyph::PadLeft;
                } else if (bits == bit(Region::Right)) {
                    m.glyph = 'U';
                    m.image = glyphs::Glyph::PadRight;
                } else {
                    m.text = right ? "R PAD" : "L PAD";
                    m.image = right ? glyphs::Glyph::RPad : glyphs::Glyph::LPad;
                }
                slot = m;
            }
        }
    }

    inline char GlyphOfName(std::string_view a_name)
    {
        static constexpr std::pair<std::string_view, char> kNames[]{ { "A", 'A' }, { "B", 'B' }, { "X", 'C' }, { "Y", 'D' }, { "LB", 'G' }, { "RB", 'L' },
            { "LT", 'I' }, { "RT", 'N' }, { "LS", 'H' }, { "RS", 'M' }, { "Menu", 'O' }, { "Start", 'O' }, { "View", 'E' }, { "Back", 'E' },
            { "DUp", 'W' }, { "DDown", 'V' }, { "DLeft", 'T' }, { "DRight", 'U' }, { "DpadUp", 'W' }, { "DpadDown", 'V' }, { "DpadLeft", 'T' },
            { "DpadRight", 'U' } };
        for (const auto& [n, c] : kNames)
            if (SameWord(a_name, n)) return c;
        return 0;
    }

    inline void ApplyMarks(Marks& a_marks, std::string_view a_text, int* a_bad = nullptr)
    {
        int bad = 0;
        while (!a_text.empty()) {
            const auto comma = a_text.find(',');
            const auto entry = Trim(a_text.substr(0, comma));
            a_text = comma == std::string_view::npos ? std::string_view{} : a_text.substr(comma + 1);
            if (entry.empty()) continue;
            const auto eq = entry.find('=');
            if (eq == std::string_view::npos) { ++bad; continue; }
            const auto name = Trim(entry.substr(0, eq));
            const auto what = Trim(entry.substr(eq + 1));
            int index = -1;
            for (std::size_t i = 0; i < kControlNames.size(); ++i)
                if (SameWord(name, kControlNames[i])) index = static_cast<int>(i);
            if (index < 0 || what.empty() || what.find_first_of("<>&\"") != std::string_view::npos) { ++bad; continue; }
            Mark m;
            if (SameWord(what, "None")) {
            } else if (const char g = GlyphOfName(what)) {
                m.glyph = g;
            } else {
                m.text = std::string(what);
            }
            a_marks[index] = m;
        }
        if (a_bad) *a_bad = bad;
    }

    inline Control ControlOfPad(std::string_view a_pad, const std::string (&a_map)[12], const bool* a_taken = nullptr)
    {
        if (a_pad.empty()) return Control::None;
        for (int i = 0; i < 12; ++i)
            if (Lower(a_map[i]) == a_pad && !(a_taken && a_taken[i])) return static_cast<Control>(i);
        return Control::None;
    }

    constexpr int kLeftMouse = 0x01;   // same as VK_LBUTTON

    // the Pip-Boy's map names the left mouse button "Mouse1)" on its place marker hint
    inline int KeyOfLabel(std::string_view a_label)
    {
        while (!a_label.empty() && (a_label.back() == ' ' || a_label.back() == ')')) a_label.remove_suffix(1);
        while (!a_label.empty() && a_label.front() == ' ') a_label.remove_prefix(1);
        if (a_label.empty()) return 0;
        const auto lower = Lower(a_label);
        if (lower == "escape") return 0x1B;
        if (lower == "mouse1") return kLeftMouse;
        return ui::VirtualKey(a_label);
    }

    inline Control ControlOfKey(int a_vk, const std::string (&a_keys)[6], int a_laserHand = 1)
    {
        static constexpr Control kOrder[6]{ Control::RightA, Control::RightB, Control::LeftA, Control::LeftB, Control::RightMenu, Control::LeftMenu };
        if (a_vk == 0) return Control::None;
        if (a_vk == kLeftMouse) return a_laserHand == 0 ? Control::LeftTrigger : Control::RightTrigger;
        for (int i = 0; i < 6; ++i)
            if (ui::VirtualKey(a_keys[i]) == a_vk) return kOrder[i];
        return Control::None;
    }

    // parsed from Icon_tf's htmlText, which the game writes as <TEXTFORMAT><P><FONT FACE SIZE COLOR>R)</FONT></P></TEXTFORMAT>
    struct Shown
    {
        bool        ok = false;
        bool        glyph = false;
        std::string text;
    };

    inline Shown ReadShown(std::string_view a_html)
    {
        Shown s;
        const auto face = Lower(a_html).find("face=\"");
        if (face == std::string::npos) return s;
        const auto faceEnd = a_html.find('"', face + 6);
        const auto open = a_html.find('>', face);
        const auto close = Lower(a_html).find("</font>", open == std::string_view::npos ? 0 : open);
        if (faceEnd == std::string_view::npos || open == std::string_view::npos || close == std::string::npos || close < open) return s;
        s.ok = true;
        s.glyph = Lower(a_html.substr(face + 6, faceEnd - face - 6)).find("controller_buttons") != std::string::npos;
        s.text = std::string(a_html.substr(open + 1, close - open - 1));
        return s;
    }

    inline std::string WithContent(std::string_view a_html, std::string_view a_content, std::string_view a_font)
    {
        const auto lower = Lower(a_html);
        const auto face = lower.find("face=\"");
        const auto faceEnd = face == std::string::npos ? std::string::npos : a_html.find('"', face + 6);
        const auto open = face == std::string::npos ? std::string::npos : a_html.find('>', face);
        const auto close = open == std::string::npos ? std::string::npos : lower.find("</font>", open);
        if (faceEnd == std::string::npos || close == std::string::npos) return std::string("<font face=\"") + std::string(a_font) + "\">" + std::string(a_content) + "</font>";
        std::string out(a_html.substr(0, face + 6));
        out += a_font;
        out += a_html.substr(faceEnd, open + 1 - faceEnd);
        out += a_content;
        out += a_html.substr(close);
        return out;
    }
    inline std::string WithGlyph(std::string_view a_html, char a_glyph, std::string_view a_font) { return WithContent(a_html, std::string_view(&a_glyph, 1), a_font); }
    inline std::string KeyText(const Mark& a_m)
    {
        if (!a_m.Pair()) return a_m.text + ")";
        const auto half = [](char a_g, const std::string& a_t) {
            if (!a_t.empty()) return a_t;
            std::string pad(PadOfGlyph(a_g));
            for (auto& c : pad) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            return pad;
        };
        return half(a_m.glyph, a_m.text) + "/" + half(a_m.glyph2, a_m.text2) + ")";
    }
    inline Mark SecondOf(const Mark& a_m)
    {
        Mark m;
        m.glyph = a_m.glyph2;
        m.text = a_m.text2;
        return m;
    }

    // the font has no grips, so a tutorial's grip is one of these, drawn only as a picture
    inline constexpr char kRightGripMark = '\x1e', kLeftGripMark = '\x1f';
    inline glyphs::Glyph ImageOfGlyph(char a_glyph)
    {
        switch (a_glyph) {
        case kRightGripMark: return glyphs::Glyph::RGrip;
        case kLeftGripMark: return glyphs::Glyph::LGrip;
        case 'A': return glyphs::Glyph::A;
        case 'B': return glyphs::Glyph::B;
        case 'C': return glyphs::Glyph::X;
        case 'D': return glyphs::Glyph::Y;
        case 'I': return glyphs::Glyph::LT;
        case 'N': return glyphs::Glyph::RT;
        case 'H': return glyphs::Glyph::LS;
        case 'M': return glyphs::Glyph::RS;
        case 'W': return glyphs::Glyph::DUp;
        case 'V': return glyphs::Glyph::DDown;
        case 'T': return glyphs::Glyph::DLeft;
        case 'U': return glyphs::Glyph::DRight;
        default: return glyphs::Glyph::None;
        }
    }
    // not T U V W, the game's direction arrows: NVVR's d-pad cross would show a button Touch lacks
    inline glyphs::Glyph ImageOfGameGlyph(char a_glyph) { return a_glyph >= 'T' && a_glyph <= 'W' ? glyphs::Glyph::None : ImageOfGlyph(a_glyph); }
    inline glyphs::Glyph ImageOf(const Mark& a_m)
    {
        if (a_m.hide) return glyphs::Glyph::None;
        if (a_m.image != glyphs::Glyph::None) return a_m.image;
        if (a_m.glyph) return ImageOfGlyph(a_m.glyph);
        static constexpr std::pair<std::string_view, glyphs::Glyph> kWords[]{ { "R GRIP", glyphs::Glyph::RGrip }, { "L GRIP", glyphs::Glyph::LGrip },
            { "R MENU", glyphs::Glyph::RMenu }, { "L MENU", glyphs::Glyph::LMenu }, { "R PAD", glyphs::Glyph::RPad }, { "L PAD", glyphs::Glyph::LPad } };
        for (const auto& [word, g] : kWords)
            if (SameWord(a_m.text, word)) return g;
        return glyphs::Glyph::None;
    }
    inline int FontSizeOf(std::string_view a_html, int a_default)
    {
        const auto at = Lower(a_html).find("size=\"");
        if (at == std::string::npos) return a_default;
        int v = 0;
        for (std::size_t i = at + 6; i < a_html.size() && a_html[i] >= '0' && a_html[i] <= '9' && v < 10000; ++i) v = v * 10 + (a_html[i] - '0');
        return v > 0 ? v : a_default;
    }
    // the address must be one the game's image loader knows: Scaleform's <img> in a text field
    inline std::string ImageHtml(std::string_view a_url, int a_pixels) { return std::format("<img src=\"{}\" width=\"{}\" height=\"{}\">", a_url, a_pixels, a_pixels); }
    inline int ImagePixels(std::string_view a_html, float a_scale) { return std::max(4, static_cast<int>(FontSizeOf(a_html, 20) * a_scale + 0.5f)); }

    // an image alone in its run drew every following letter as the image, so it joins the next run's start
    template <class F>
    std::string SwapGlyphRuns(std::string_view a_html, F&& a_swap, int* a_changed = nullptr, const std::function<std::string(char, bool)>& a_image = nullptr)
    {
        const auto lower = Lower(a_html);
        std::string out;
        out.reserve(a_html.size());
        std::size_t at = 0;
        int changed = 0;
        for (;;) {
            const auto tag = lower.find("<font", at);
            const auto tagEnd = tag == std::string::npos ? std::string::npos : lower.find('>', tag);
            if (tagEnd == std::string::npos) break;
            const auto close = lower.find("</font>", tagEnd);
            const bool glyph = lower.substr(tag, tagEnd - tag).find("controller_buttons") != std::string::npos;
            if (glyph && close == tagEnd + 2) {
                const char was = a_html[tagEnd + 1];
                const char now = a_swap(was);
                out.append(a_html.substr(at, tagEnd + 1 - at));
                const std::string image = a_image ? a_image(now != 0 ? now : was, now != 0) : std::string();
                if ((now != 0 && now != was) || !image.empty()) ++changed;
                const auto next = close + 7;
                const auto nextEnd = image.empty() || lower.compare(next, 5, "<font") != 0 ? std::string::npos : lower.find('>', next);
                if (nextEnd != std::string::npos && lower.substr(next, nextEnd - next).find("controller_buttons") == std::string::npos) {
                    out.resize(out.size() - (tagEnd + 1 - tag));
                    out.append(a_html.substr(next, nextEnd + 1 - next));
                    out += image;
                    at = nextEnd + 1;
                    continue;
                }
                if (!image.empty()) out += image;
                else out += now != 0 ? now : was;
                at = tagEnd + 2;
            } else {
                out.append(a_html.substr(at, tagEnd + 1 - at));
                at = tagEnd + 1;
            }
        }
        out.append(a_html.substr(at));
        if (a_changed) *a_changed = changed;
        return out;
    }

    // the font's T U V W (and t u v w) are left, right, down and up
    inline std::string WithDpadWords(std::string_view a_html)
    {
        const auto lower = Lower(a_html);
        std::string out;
        out.reserve(a_html.size() + 32);
        std::size_t at = 0;
        for (;;) {
            const auto tag = lower.find("<font", at);
            const auto tagEnd = tag == std::string::npos ? std::string::npos : lower.find('>', tag);
            if (tagEnd == std::string::npos) break;
            const auto close = lower.find("</font>", tagEnd);
            const bool glyph = lower.substr(tag, tagEnd - tag).find("controller_buttons") != std::string::npos;
            if (glyph && close == tagEnd + 2) {
                const char c = lower[tagEnd + 1];
                const char* const word = c == 't' ? "LEFT" : c == 'u' ? "RIGHT" : c == 'v' ? "DOWN" : c == 'w' ? "UP" : nullptr;
                const auto next = close + 7;
                const auto nextEnd = lower.compare(next, 5, "<font") != 0 ? std::string::npos : lower.find('>', next);
                const bool words = nextEnd != std::string::npos && lower.substr(next, nextEnd - next).find("controller_buttons") == std::string::npos;
                if (word && words) {
                    out.append(a_html.substr(at, nextEnd + 1 - at));
                    out += ' ';
                    out += word;
                    at = nextEnd + 1;
                } else {
                    out.append(a_html.substr(at, next - at));
                    at = next;
                }
            } else {
                out.append(a_html.substr(at, tagEnd + 1 - at));
                at = tagEnd + 1;
            }
        }
        out.append(a_html.substr(at));
        return out;
    }

    inline std::string WithMarksBefore(std::string_view a_html, const std::vector<Mark>& a_marks, std::string_view a_glyphFont,
        const std::function<std::string(const Mark&)>& a_image = nullptr)
    {
        std::string runs;
        for (const auto& m : a_marks) {
            if (std::string image = a_image ? a_image(m) : std::string(); !image.empty()) runs += image;
            else if (m.glyph) runs += std::string("<font face=\"") + std::string(a_glyphFont) + "\">" + m.glyph + "</font>";
            else if (!m.text.empty()) runs += KeyText(m);
            else continue;
            runs += ' ';
        }
        const auto face = Lower(a_html).find("face=\"");
        const auto open = face == std::string::npos ? std::string::npos : a_html.find('>', face);
        if (runs.empty() || open == std::string_view::npos) return std::string(a_html);
        std::string out(a_html.substr(0, open + 1));
        out += runs;
        out += a_html.substr(open + 1);
        return out;
    }

    inline char ArmorActivateGlyph(char a_glyph, int a_offHand, const Marks* a_marks = nullptr)
    {
        if (PadOfGlyph(a_glyph) != "a") return 0;
        const Control c = a_offHand == 0 ? Control::LeftA : Control::RightA;
        return a_marks ? (*a_marks)[static_cast<int>(c)].glyph : GlyphOfControl(c);
    }

    // the route's own table, so a hint's hand can't drift from the hand Input.cpp presses by
    inline Control OtherHand(Control a_c)
    {
        const int i = static_cast<int>(a_c);
        return i >= 0 && i < 12 ? static_cast<Control>(route::kTwin[i]) : a_c;
    }

    inline Mark FavouriteMark(const Shown& a_shown, int a_quickHand, const Marks& a_marks)
    {
        if (!a_shown.ok || !a_shown.glyph || a_shown.text.size() != 1 || PadOfGlyph(a_shown.text[0]) != "rb") return {};
        if (a_quickHand != 0 && a_quickHand != 1) return {};
        return a_marks[static_cast<int>(a_quickHand == 1 ? Control::RightStickClick : Control::LeftStickClick)];
    }
    inline char FavouriteGlyph(const Shown& a_shown, int a_quickHand) { return FavouriteMark(a_shown, a_quickHand, DefaultMarks(Kind::Touch)).glyph; }

    inline Mark WantedMark(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], const Marks& a_marks, int a_laserHand = 1,
        const bool* a_moved = nullptr, const bool* a_taken = nullptr, Control* a_control = nullptr)
    {
        if (a_control) *a_control = Control::None;
        if (!a_shown.ok || a_shown.text.empty()) return {};
        Control c = Control::None;
        const auto moved = [&](Control a_c) { const int i = static_cast<int>(a_c); return a_moved && i >= 0 && i < 12 && a_moved[i] ? OtherHand(a_c) : a_c; };
        if (a_shown.glyph) {
            if (a_shown.text.size() != 1) return {};
            const auto pad = PadOfGlyph(a_shown.text[0]);
            c = moved(ControlOfPad(pad, a_map, a_taken));
            if (c == Control::None && a_taken && ControlOfPad(pad, a_map) != Control::None) {
                Mark gone;
                gone.hide = true;
                return gone;
            }
        } else {
            const int vk = KeyOfLabel(a_shown.text);
            c = ControlOfKey(vk, a_keys, a_laserHand);
            if (vk != kLeftMouse) c = moved(c);   // the laser's click is on its hand already
        }
        const int i = static_cast<int>(c);
        if (i < 0 || i >= 12) return {};
        if (a_control) *a_control = c;
        const Mark& m = a_marks[i];
        // compared by pad button, so a glyph already drawing it stays, such as the Pip-Boy's wide trigger pills
        if (m.glyph && a_shown.glyph && PadOfGlyph(a_shown.text[0]) == PadOfGlyph(m.glyph)) return {};
        if (!m.text.empty() && !a_shown.glyph && a_shown.text == KeyText(m)) return {};
        return m;
    }
    inline Control ControlOfSlot(int a_slot, int a_hand)
    {
        return a_slot < 0 || a_slot >= 12 ? Control::None : static_cast<Control>(route::PlaceOf(a_slot, a_hand));
    }

    // a glyph goes by the pad's route, a key by the mouse mode's: the game swaps them a moment late
    inline Mark RoutedMark(const Shown& a_shown, const route::Uses& a_pad, const route::Uses& a_keys, const Marks& a_marks, Control* a_control = nullptr,
        int* a_slot = nullptr)
    {
        const route::Uses& a_u = a_shown.glyph ? a_pad : a_keys;
        if (a_control) *a_control = Control::None;
        if (a_slot) *a_slot = -1;
        if (!a_shown.ok || a_shown.text.empty()) return {};
        // each half by its own route: sGripTriggerMenus puts the triggers on the grips there, so both grips show
        if (a_shown.glyph && a_shown.text == "J") {
            Shown left = a_shown, right = a_shown;
            left.text = "I";
            right.text = "N";
            Control cr = Control::None;
            int sr = -1;
            Mark l = RoutedMark(left, a_pad, a_keys, a_marks, a_control, a_slot), r = RoutedMark(right, a_pad, a_keys, a_marks, &cr, &sr);
            if (a_control && *a_control == Control::None) *a_control = cr;
            if (a_slot && *a_slot < 0) *a_slot = sr;
            if (l.None() && r.None()) return {};
            if (l.hide && r.hide) return l;
            if (l.hide) return r.None() ? Mark{ 'N' } : r;
            if (r.hide) return l.None() ? Mark{ 'I' } : l;
            if (l.None()) l.glyph = 'I';
            if (r.None()) r.glyph = 'N';
            l.glyph2 = r.glyph;
            l.text2 = r.text;
            return l;
        }
        int slot = -1;
        if (a_shown.glyph) {
            if (a_shown.text.size() != 1) return {};
            const std::uint32_t bit = input::PadBitOf(PadOfGlyph(a_shown.text[0]));
            if (bit == 0) return {};
            slot = route::SlotOfPad(a_u, bit);
            if (slot < 0) {
                for (const auto& x : a_u)
                    if (x.nominal == bit) {
                        Mark gone;
                        gone.hide = true;
                        return gone;
                    }
                return {};
            }
        } else {
            const int vk = KeyOfLabel(a_shown.text);
            if (vk == kLeftMouse) {
                for (int i = 0; i < 12 && slot < 0; ++i)
                    if (a_u[i].via == route::Via::Click) slot = i;
            } else {
                slot = route::SlotOfKey(a_u, vk);
            }
            if (slot < 0) return {};
        }
        const Control c = ControlOfSlot(slot, a_u[slot].hand);
        const int i = static_cast<int>(c);
        if (i < 0 || i >= 12) return {};
        if (a_control) *a_control = c;
        if (a_slot) *a_slot = slot;
        const Mark& m = a_marks[i];
        if (m.glyph && a_shown.glyph && PadOfGlyph(a_shown.text[0]) == PadOfGlyph(m.glyph)) return {};
        if (!m.text.empty() && !a_shown.glyph && a_shown.text == KeyText(m)) return {};
        return m;
    }

    // no control sends View (E) in the workshop, so EXIT kept the pad's glyph; its leaving button is routed WorkshopBack
    inline Mark WorkshopExitMark(const Shown& a_shown, const route::Uses& a_pad, const Marks& a_marks, Control* a_control = nullptr)
    {
        if (!a_shown.ok || !a_shown.glyph || a_shown.text.size() != 1 || PadOfGlyph(a_shown.text[0]) != "back") return {};
        for (int slot = 0; slot < 12; ++slot) {
            if (a_pad[static_cast<std::size_t>(slot)].why != route::Why::WorkshopBack) continue;
            const Control c = ControlOfSlot(slot, a_pad[static_cast<std::size_t>(slot)].hand);
            const int i = static_cast<int>(c);
            if (i < 0 || i >= 12) return {};
            if (a_control) *a_control = c;
            return a_marks[i];
        }
        return {};
    }

    inline char Wanted(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], int a_laserHand = 1, const bool* a_moved = nullptr)
    {
        return WantedMark(a_shown, a_map, a_keys, DefaultMarks(Kind::Touch), a_laserHand, a_moved).glyph;
    }

    // a tutorial's words, each button one \x01, no spaces, lower case: the shown text and its record compare alike
    inline std::string TutorialKey(std::string_view a_html)
    {
        const auto lower = Lower(a_html);
        std::string out;
        bool glyphs = false;
        for (std::size_t i = 0; i < lower.size();) {
            const char c = lower[i];
            if (c == '<') {
                const auto end = lower.find('>', i);
                if (end == std::string::npos) break;
                const std::string_view tag(lower.data() + i, end - i);
                if (tag.starts_with("<font")) glyphs = tag.find("controller_buttons") != std::string_view::npos;
                else if (tag.starts_with("</font")) glyphs = false;
                i = end + 1;
                continue;
            }
            if (glyphs) {
                if (out.empty() || out.back() != '\x01') out += '\x01';
                ++i;
                continue;
            }
            if (c == '&') {
                static constexpr std::pair<std::string_view, char> kEntities[]{ { "&apos;", '\'' }, { "&quot;", '"' }, { "&amp;", '&' }, { "&lt;", '<' },
                    { "&gt;", '>' }, { "&nbsp;", ' ' } };
                bool found = false;
                for (const auto& [name, ch] : kEntities)
                    if (lower.compare(i, name.size(), name) == 0) {
                        if (ch != ' ') out += ch;
                        i += name.size();
                        found = true;
                        break;
                    }
                if (found) continue;
            }
            // a keyboard's buttons stay as "[e]" in the text
            if (c == '[') {
                const auto end = lower.find(']', i);
                if (end != std::string::npos && end - i <= 4 && end > i + 1) {
                    if (out.empty() || out.back() != '\x01') out += '\x01';
                    i = end + 1;
                    continue;
                }
            }
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') out += c;
            ++i;
        }
        return out;
    }

    // a message record's text as TutorialKey has the shown one: each [Token] one \x01
    inline std::string RecordKey(std::string_view a_text)
    {
        std::string out;
        for (std::size_t i = 0; i < a_text.size();) {
            const char c = a_text[i];
            if (c == '[') {
                const auto end = a_text.find(']', i);
                if (end != std::string_view::npos) {
                    if (out.empty() || out.back() != '\x01') out += '\x01';
                    i = end + 1;
                    continue;
                }
            }
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') out += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            ++i;
        }
        return out;
    }

    // glyph letters of VR controls, as GlyphOfControl gives them; carried through the swap as kControlMark plus the index
    inline constexpr std::string_view kControlGlyphs = "ABCDNIMHO";
    inline constexpr char kControlMark = '\x10';
    inline char ControlOfMark(char a_c)
    {
        const int i = a_c - kControlMark;
        return i >= 0 && i < static_cast<int>(kControlGlyphs.size()) ? kControlGlyphs[i] : 0;
    }

    // our words in the shown text's fonts: "[X]" the pad's glyph X, swapped as any other; "{X}" a control's own
    inline std::string TutorialHtml(std::string_view a_shown, std::string_view a_text)
    {
        const auto lower = Lower(a_shown);
        std::string prefix, words, glyph;
        for (std::size_t at = 0;;) {
            const auto tag = lower.find("<font", at);
            if (tag == std::string::npos) break;
            const auto end = lower.find('>', tag);
            if (end == std::string::npos) break;
            if (prefix.empty() && words.empty() && glyph.empty()) prefix = std::string(a_shown.substr(0, tag));
            const bool isGlyph = lower.substr(tag, end - tag).find("controller_buttons") != std::string::npos;
            auto& slot = isGlyph ? glyph : words;
            if (slot.empty()) slot = std::string(a_shown.substr(tag, end + 1 - tag));
            at = end + 1;
        }
        if (words.empty()) words = "<FONT FACE=\"$MAIN_Font\" SIZE=\"19\" COLOR=\"#FFFFFF\">";
        if (glyph.empty()) glyph = "<FONT FACE=\"$Controller_Buttons_Inverted\" SIZE=\"26\" COLOR=\"#FFFFFF\">";
        if (prefix.empty()) prefix = "<TEXTFORMAT LEADING=\"1\"><P ALIGN=\"LEFT\">";
        std::string out = prefix, run;
        const auto flush = [&] {
            if (run.empty()) return;
            out += words;
            out += run;
            out += "</FONT>";
            run.clear();
        };
        for (std::size_t i = 0; i < a_text.size(); ++i) {
            const char c = a_text[i];
            if ((c == '[' || c == '{') && i + 2 < a_text.size() && a_text[i + 2] == (c == '[' ? ']' : '}')) {
                const auto at = kControlGlyphs.find(a_text[i + 1]);
                flush();
                out += glyph;
                out += c == '[' || at == std::string_view::npos ? a_text[i + 1] : static_cast<char>(kControlMark + at);
                out += "</FONT>";
                i += 2;
                continue;
            }
            switch (c) {
            case '&': run += "&amp;"; break;
            case '<': run += "&lt;"; break;
            case '>': run += "&gt;"; break;
            case '\'': run += "&apos;"; break;
            default: run += c;
            }
        }
        flush();
        out += "</P></TEXTFORMAT>";
        return out;
    }

    // what the tutorials' rewrites ask of the settings; Prompts.cpp fills it
    struct TutorialFlags
    {
        bool aimUnmapped = false;     // no control has the pad's LT in play, so nothing aims or blocks by button
        bool raiseToBlock = false;    // [Melee] bEnabled and bRaiseToBlock
        bool powerByTrigger = false;  // [Melee] bEnabled and bTriggerPowerAttack, without bTriggerSwings
        bool gunBash = false;         // [Melee] bEnabled and bGunBash
        bool throwByHand = false;     // [Throw] bEnabled
        bool reloadByHand = false;    // [Reload] bEnabled
        char eject = 0;               // the glyph of [Reload] sEject's control, 0 for none
        bool vatsFire = false;        // [VATS] bFire
        bool vatsCrit = false;        // bFire, bFireCrit and bFireFillsCrit
        char critGlyph = 0, critGlyph2 = 0;   // the lower buttons that spend the meter
        bool vatsNearFace = false;    // [Input] fVatsNearHeadMetres over 0 with a control set to VATS
        char pipboyEnter = 0, pipboyExit = 0;   // the play control with Pipboy, the menu layout's B: one pad B to the game
        bool musketCrank = false;     // [Reload] bEnabled with the Laser Musket on sCrankWeapons
    };

    // a control slot's glyph on the hand it's on (Config's controlHand), 0 for a grip
    inline char GlyphOfSlot(int a_slot, int a_hand)
    {
        switch (a_slot) {
        case 0: case 1: return a_hand == 1 ? 'N' : 'I';
        case 4: case 6: return a_hand == 1 ? 'A' : 'C';
        case 5: case 7: return a_hand == 1 ? 'B' : 'D';
        case 8: case 9: return a_hand == 1 ? 'M' : 'H';
        case 10: case 11: return 'O';
        default: return 0;
        }
    }

    // the game's tutorials (Fallout4.esm) that NGVR words its own way
    inline constexpr std::uint32_t kTutorialForms[]{ 0x1A54A0, 0x1A6604, 0x1E05BC, 0x1A54A2, 0x1A660B, 0x1B0651, 0x1FDE75, 0x056986, 0x1E05BD,
        0x0AB6AB, 0x1E05D2, 0x1E04CB, 0x1E04CE, 0x1E04CA, 0x206148, 0x044A61, 0x01E5C0, 0x1AFD73 };

    // nullopt keeps the game's words, "" hides the tutorial
    inline std::optional<std::string> TutorialWords(std::uint32_t a_form, const TutorialFlags& a_f)
    {
        const std::string eject = a_f.eject ? std::format("{{{}}}", a_f.eject) : std::string("the eject button");
        const std::string reload = std::format("press {} to drop the magazine, then reach over your shoulder with your other hand and grip to take a "
                                               "fresh one, and bring it to the gun.", eject);
        const std::string crit = a_f.critGlyph2 ? std::format("{{{}}} or {{{}}}", a_f.critGlyph, a_f.critGlyph2) : std::format("{{{}}}", a_f.critGlyph);
        switch (a_form) {
        case 0x1A54A0:   // the record TutorialBlockMessage, "Press [SecondaryAttack] to block."
            if (a_f.raiseToBlock) return "Hold your weapon across your face to block.";
            break;
        case 0x1A6604:   // the record TutorialIronSights
            if (a_f.aimUnmapped) return "Raise your gun to your eye and look down its sights to aim.";
            break;
        case 0x1E05BC:   // the record TutorialIronSightsNoGun
            if (a_f.aimUnmapped) return "With a gun equipped, raise it to your eye and look down its sights to aim.";
            break;
        case 0x1A54A2:   // the record TutorialPowerAttackMessage, "Press [Melee] to power attack."
            if (a_f.powerByTrigger) return "Hold your weapon hand's trigger as you swing to power attack.";
            break;
        case 0x1A660B:   // the record TutorialWeaponBashMessage
            if (a_f.gunBash) return "To hit with a gun, swing it like a club.";
            break;
        case 0x1B0651:   // the record TutorialGrenades01
            if (a_f.throwByHand)
                return "Equip grenades or mines in the Pip-Boy, then grip over your shoulder with your gun hand to take one. Pull a grenade's pin "
                       "with your other hand, swing and let go.";
            break;
        case 0x1FDE75:   // the record TutorialGrenadesReminder
            if (a_f.throwByHand)
                return "Grip over your shoulder with your gun hand to take a grenade or mine. Pull a grenade's pin with your other hand, swing and "
                       "let go.";
            break;
        case 0x056986:   // the record TutorialReloadMessage
            if (a_f.reloadByHand) return "To reload a gun with a magazine, " + reload;
            break;
        case 0x1E05BD:   // the record TutorialReloadNoGunMessage
            if (a_f.reloadByHand) return "While wielding a gun with a magazine, " + reload;
            break;
        case 0x0AB6AB:   // the record TutorialEnterVATSMessage, "Press [VATS] to target enemies in V.A.T.S."
            if (a_f.vatsNearFace) return "Press [G] with that hand near your face to target enemies in V.A.T.S.";
            break;
        case 0x1E05D2:   // the record TutorialEnterVATSMessageNoGun
            if (a_f.vatsNearFace) return "Approach an enemy and press [G] with that hand near your face to use V.A.T.S.";
            break;
        case 0x1E04CB:   // the record TutorialVATS01, marking targets with [Pick]
            if (a_f.vatsFire) return "In V.A.T.S. time almost stops. Aim your gun by hand and pull the trigger to fire. Each shot costs Action Points.";
            break;
        case 0x1E04CE:   // the record TutorialVATS02, switching targets and executing the queue
            if (a_f.vatsFire) return "";
            break;
        case 0x1E04CA:   // the record TutorialVATS04, the Crit meter with [Jump]
            if (a_f.vatsCrit && a_f.critGlyph)
                return std::format("Hits in V.A.T.S. fill your Crit meter. Once it's full, press {} to make your next shot a critical.", crit);
            if (a_f.vatsFire) return "";
            break;
        case 0x044A61:   // the record TutorialExitPipboyMessage, "Press [Cancel] to exit the Pip-Boy. To enter, press [Pipboy]."
            if (a_f.pipboyEnter && a_f.pipboyExit) return std::format("Press {{{}}} to exit the Pip-Boy. To enter, press {{{}}}.", a_f.pipboyExit, a_f.pipboyEnter);
            break;
        case 0x01E5C0:   // the record TutorialPipboyMessage, shown in play or in the Pip-Boy, whose routes differ
            if (a_f.pipboyEnter) return std::format("Press {{{}}} to bring up the Pip-Boy.", a_f.pipboyEnter);
            break;
        case 0x1AFD73:   // the record TutorialLaserMusket01, "charged by pressing [ReadyWeapon] repeatedly"
            if (a_f.musketCrank)
                return "Charge a Laser Musket by turning its crank: take it with your other hand's grip and turn it. Each whole turn charges "
                       "one shot, and more charges do more damage.";
            break;
        case 0x206148:   // the record TutorialVanityCam: no third-person view to turn in VR, and bHoldToEnter gives Back to the workshop
            return "";
        default: break;
        }
        return std::nullopt;
    }
}
