#pragma once
// PromptsLogic.h - which VR control a button hint means, and the game's own glyph for it. Tested in tests/PromptsTests.cpp.
//
// A hint's icon is one text field (IconHolderInstance.IconAnimInstance.Icon_tf). With the pad connected it holds one character in the
// controller font ($Controller_Buttons, or _inverted), which draws a pad button; with the pad hidden for the laser's mouse mode, it holds
// the key in the main font, as "R)". Read off the font (run bh6, a character a hint): A B C D are A B X Y, E the view button, G and L the
// shoulders, H and M the stick clicks, I and N the triggers, O the menu button, F and K the sticks moved, X and Y the triggers again as
// wide pills; the lower case is the PlayStation set. T U V W are Left, Right, Down and Up, the d-pad's directions drawn as arrows in a
// ring (V seen in glF0), and P Q R S are positive, negative, question and neutral (BSButtonHint's NameToTextMap, MainMenu.swf).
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
    // The VR controls, in the order of Settings::map ([Input] sRightTrigger to sLeftMenu).
    enum class Control : int
    {
        RightTrigger, LeftTrigger, RightGrip, LeftGrip, RightA, RightB, LeftA, LeftB, RightStickClick, LeftStickClick, RightMenu, LeftMenu,
        None
    };

    // The pad button a glyph of the controller font draws, by the name [Input] gives it ("a", "rb", "start"), or "" for none of them.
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

    // The game's glyph for a VR control: the Quest's own letters (its left A and B are X and Y), its triggers, stick clicks and menu
    // button. 0 for the grips, which the font has nothing for.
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

    // [Prompts] sController: the kind of controllers in your hands, which decides what each control's hint shows. Touch has A and B on
    // the right, X and Y on the left (Quest, Rift, Vive Cosmos and Focus, Reverb G2, and any the runtime names that isn't known here);
    // Index has A and B on each hand; Vive's wands have a menu button over a pad and no A; Windows' first motion controllers a menu button,
    // a pad and a stick, and no A. Frame (the Steam Frame's) has A B X Y all on the right and a d-pad on the left: SteamVR's legacy
    // binding for it (drivers/frame_controller, legacy_bindings_frame_controller.json) gives the right's A as A and its B, X and Y all
    // as B, the left's d-pad down as A and its up, left and right as B, and either bumper as that hand's trigger.
    enum class Kind : int { Touch, Index, Vive, WindowsMR, Frame };
    inline constexpr std::array<std::string_view, 5> kKindNames{ "Touch", "Index", "Vive", "WindowsMR", "Frame" };

    // What a control's hint shows: one character of the game's controller font, its pad glyphs; or where those have nothing for the
    // button, a word in the hint's own font, shown as the game shows a key ("R GRIP)"). Neither: the hint's left as the game drew it.
    struct Mark
    {
        char        glyph = 0;
        std::string text;
        bool        hide = false;   // [Prompts] bTrueHints: no control does it here, so the hint goes (WantedMark)
        // The font's pair glyph J, LT and RT together (the robot workbench's ROTATE): the right trigger's half, where the halves are
        // different controls' (RoutedMark); glyph and text are then the left trigger's half. Empty for one button.
        char        glyph2 = 0;
        std::string text2;
        // [Prompts] bNvvrGlyphs: the image instead of the glyph's or the word's (ImageOf), where neither says it: a pad's region pressed.
        glyphs::Glyph image = glyphs::Glyph::None;
        bool None() const { return glyph == 0 && text.empty() && !hide; }
        bool Pair() const { return glyph2 != 0 || !text2.empty(); }
        bool operator==(const Mark&) const = default;
    };
    using Marks = std::array<Mark, 12>;   // by Control, in Settings::map's order

    inline constexpr std::array<std::string_view, 12> kControlNames{ "RightTrigger", "LeftTrigger", "RightGrip", "LeftGrip", "RightA", "RightB", "LeftA",
        "LeftB", "RightStickClick", "LeftStickClick", "RightMenu", "LeftMenu" };

    inline std::string Lower(std::string_view a_s)
    {
        std::string out(a_s);
        for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    inline std::string_view Trim(std::string_view a_s)
    {
        while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) a_s.remove_prefix(1);
        while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t' || a_s.back() == '\r')) a_s.remove_suffix(1);
        return a_s;
    }
    inline bool SameWord(std::string_view a, std::string_view b)
    {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    }

    // The kind from what the runtime calls the controllers: OpenVR's Prop_ControllerType_String ("oculus_touch", "knuckles",
    // "vive_controller", "holographic_controller", "frame_controller") or OpenXR's interaction profile
    // ("/interaction_profiles/valve/index_controller", "/interaction_profiles/valve/frame_controller_valve").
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
    // [Prompts] sController's word; nullopt for "auto", empty, or a word it doesn't know: the runtime's then.
    inline std::optional<Kind> KindOfSetting(std::string_view a_s)
    {
        for (std::size_t i = 0; i < kKindNames.size(); ++i)
            if (SameWord(Trim(a_s), kKindNames[i])) return static_cast<Kind>(i);
        return std::nullopt;
    }

    // The marks a kind has: the pad's glyphs where its buttons are the pad's (the triggers, Touch's letters, the stick clicks, the menu
    // button), words where they aren't (the grips; the wands' menu button and pad). Vive's and Windows' A is no button: left alone. The
    // Frame's right B is B (X and Y press it too), its left A and B the d-pad's down and up (left and right press B too), its left menu
    // the view button.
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

    // [Input] sPadRegions: each hand's pad (a_maps by hand, 0 left) as the controls its regions press, over a kind's marks. A control a
    // region presses is marked as that region: the centre "R PAD" (NVVR's image the centre pressed), the band round it "R PAD EDGE" (the
    // band), one quarter the game's arrow in a ring that way (the quarter), more than that "R PAD" (the whole pad). The hand's A and stick
    // click no region presses have no mark; its B and menu button keep the button's own (the wands' menu button is B).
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

    // A pad button's name, as [Prompts] sMarks gives it, to its glyph: A B X Y, LB RB, LT RT, LS RS (the stick clicks), Menu, View, and
    // the d-pad's DUp DDown DLeft DRight. 0 if it's none of them.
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

    // [Prompts] sMarks over a kind's marks: "Control=what, ...". Control is one of kControlNames; what is a pad button's name (GlyphOfName)
    // for its glyph, None to leave the hint as the game drew it, or any other word, shown as the game shows a key. An entry it can't
    // read is left out, and counted in a_bad.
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

    // The first VR control [Input] maps to this pad button. a_taken, if given: for each control in Settings::map's order, whether its
    // press never reaches the game now (InputLogic.h ReachesGame); those are passed over.
    inline Control ControlOfPad(std::string_view a_pad, const std::string (&a_map)[12], const bool* a_taken = nullptr)
    {
        if (a_pad.empty()) return Control::None;
        for (int i = 0; i < 12; ++i)
            if (Lower(a_map[i]) == a_pad && !(a_taken && a_taken[i])) return static_cast<Control>(i);
        return Control::None;
    }

    constexpr int kLeftMouse = 0x01;   // VK_LBUTTON

    // The key a hint names in the mouse mode, "R)" or "TAB)", as a virtual key; 0 if it isn't one. The left mouse button, as the Pip-Boy's map
    // names it ("Mouse1)", place marker), is kLeftMouse.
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

    // The VR control that sends this key in the mouse mode ([Laser] sRightA, sRightB, sLeftA, sLeftB, sRightMenu, sLeftMenu). The left mouse
    // button is the laser's click: the trigger on [Laser] iHand's hand (0 left).
    inline Control ControlOfKey(int a_vk, const std::string (&a_keys)[6], int a_laserHand = 1)
    {
        static constexpr Control kOrder[6]{ Control::RightA, Control::RightB, Control::LeftA, Control::LeftB, Control::RightMenu, Control::LeftMenu };
        if (a_vk == 0) return Control::None;
        if (a_vk == kLeftMouse) return a_laserHand == 0 ? Control::LeftTrigger : Control::RightTrigger;
        for (int i = 0; i < 6; ++i)
            if (ui::VirtualKey(a_keys[i]) == a_vk) return kOrder[i];
        return Control::None;
    }

    // An Icon_tf's htmlText, as the game writes it: <TEXTFORMAT ...><P ...><FONT FACE="..." SIZE="20" COLOR="#FFFFFF" ...>R)</FONT></P></TEXTFORMAT>.
    struct Shown
    {
        bool        ok = false;
        bool        glyph = false;   // in the controller font
        std::string text;            // what's between the font tags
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

    // The same html with this font and these characters between its tags, its size and colour kept.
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
    // The same html with the controller font and this glyph.
    inline std::string WithGlyph(std::string_view a_html, char a_glyph, std::string_view a_font) { return WithContent(a_html, std::string_view(&a_glyph, 1), a_font); }
    // What a word mark shows: the word as the game shows a key, "R GRIP)". A pair, its halves split by a slash: "L GRIP/R GRIP)", a
    // glyph half by its pad button's name ("LT/R GRIP)").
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
    // A pair's right trigger half as a mark of its own.
    inline Mark SecondOf(const Mark& a_m)
    {
        Mark m;
        m.glyph = a_m.glyph2;
        m.text = a_m.text2;
        return m;
    }

    // [Prompts] bNvvrGlyphs: the controllers' glyph (GlyphLogic.h, the user's NVVR design) drawn for a pad glyph of the game's controller
    // font: A B X Y, the triggers, the stick clicks as the sticks, the d-pad's arms. None for the rest (the bumpers, menu, view, the
    // Pip-Boy's trigger pills), which keep the font's.
    inline glyphs::Glyph ImageOfGlyph(char a_glyph)
    {
        switch (a_glyph) {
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
    // [Prompts] bNvvrGlyphs: a glyph the game draws itself, no control's mark in its place, drawn as NVVR's image all the same where it's
    // already the right button: as ImageOfGlyph, but not T U V W. The game draws its directions with those, an arrow in a ring, which
    // a d-pad's cross would make a button a Touch controller hasn't; NVVR's d-pad is for a control's mark (the Frame's, sMarks' DUp).
    inline glyphs::Glyph ImageOfGameGlyph(char a_glyph) { return a_glyph >= 'T' && a_glyph <= 'W' ? glyphs::Glyph::None : ImageOfGlyph(a_glyph); }
    // A mark's: its glyph's, or the words for the buttons the pad has none for as theirs: the grips, the wands' (and Windows') menu
    // buttons, the wands' pads. A hidden mark and any other word: none.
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
    // The first font size in a text field's html (its SIZE="20"), or a_default.
    inline int FontSizeOf(std::string_view a_html, int a_default)
    {
        const auto at = Lower(a_html).find("size=\"");
        if (at == std::string::npos) return a_default;
        int v = 0;
        for (std::size_t i = at + 6; i < a_html.size() && a_html[i] >= '0' && a_html[i] <= '9' && v < 10000; ++i) v = v * 10 + (a_html[i] - '0');
        return v > 0 ? v : a_default;
    }
    // An image as a text field's html shows it inline, a_pixels square: Scaleform's <img>, its address one the game's image loader knows.
    inline std::string ImageHtml(std::string_view a_url, int a_pixels) { return std::format("<img src=\"{}\" width=\"{}\" height=\"{}\">", a_url, a_pixels, a_pixels); }
    // How big the image is in a field whose html this is: its text's size times a_scale, at least 4 pixels.
    inline int ImagePixels(std::string_view a_html, float a_scale) { return std::max(4, static_cast<int>(FontSizeOf(a_html, 20) * a_scale + 0.5f)); }

    // A text field of words with glyphs among them, as the HUD's tutorial ("Hold (A) to exit Power Armor."): each run in the controller
    // font holding one character is given a_swap's glyph for it (a_swap returns 0, or the same, to keep it). The rest of the html, the
    // font tags' size and colour included, is kept as it is. a_changed, if given, counts the runs changed. a_image, if given, is the html
    // a run's glyph (after the swap) is drawn as instead, or empty for the glyph itself ([Prompts] bNvvrGlyphs); its second argument is
    // true where a_swap gave that glyph (returned one), false for the game's own (ImageOfGameGlyph then). An image whose run is
    // followed at once by another font run goes at the start of that run, its own run dropped: an image in a run of its own with the
    // words in the next drew every letter after it as the image (wse2), while an image with words after it in one run draws right (the
    // crit label's).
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
                    out.resize(out.size() - (tagEnd + 1 - tag));   // this run's own tag back out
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

    // The workshop's first-time box with [Workshop] bTwoModes: its d-pad glyphs become the off hand's stick, one glyph for all four, so
    // each d-pad run is followed by the way to push it, as [Input] bFlickSkipsLine's SKIP is (its glyph, and DOWN). The font's T U V W (t
    // u v w too) are left, right, down and up. The word goes at the start of the words' run after the glyph, in their font: a word in no
    // run of its own after a glyph drawn as NVVR's image ([Prompts] bNvvrGlyphs) was drawn as that image, every letter after it too (wtb3).
    // A glyph with no words' run after it gets no word. The rest of the html is kept as it is.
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

    // [VATS] bCritPrompt: a label's html (the crit meter's "CRIT") with these marks before its words, each a glyph in a_glyphFont or a word
    // as the game shows a key, then a space. They go inside the label's font tag, so its size and colour are theirs. The html as it is
    // when no mark shows anything or it has no font tag.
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

    // In power armor with [Input] bPowerArmorExitOffHand, the off hand's lower button is the game's Activate, pad A: a glyph of pad A is
    // that button's (a_offHand 0 the left, X; 1 the right, A). 0 for any other glyph.
    // a_marks: the controllers' marks (null: Touch's glyphs); a word mark there leaves the glyph, which this text field can't change.
    inline char ArmorActivateGlyph(char a_glyph, int a_offHand, const Marks* a_marks = nullptr)
    {
        if (PadOfGlyph(a_glyph) != "a") return 0;
        const Control c = a_offHand == 0 ? Control::LeftA : Control::RightA;
        return a_marks ? (*a_marks)[static_cast<int>(c)].glyph : GlyphOfControl(c);
    }

    // The glyph a hint should show instead of what it shows, or 0 to leave it. A pad glyph goes through [Input] to the VR control that
    // presses that button; a key goes through [Laser] to the VR control that sends it. Nothing pressing it, or the grips: left alone.
    // The same control on the other hand: what a control that swaps hands left-handed ([Input] bRightTriggerSwaps and the rest) is pressed
    // with. The order is Settings::map's, as SideLogic.h's kControlTwin.
    inline Control OtherHand(Control a_c)
    {
        static constexpr int kTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };
        const int i = static_cast<int>(a_c);
        return i >= 0 && i < 12 ? static_cast<Control>(kTwin[i]) : a_c;
    }

    // a_laserHand: the hand the laser is on now. a_moved: for each control in Settings::map's order, whether it's on the other hand now;
    // null for none.
    // [Prompts] bFavouriteStickClick: the Pip-Boy's Favorite hint, the pad's RB, as the stick click that opens the quick menu (a_quickHand,
    // 0 left, 1 right), which favourites there with [Quick] bFavouriteWheel. 0 for any other hint, or with no such click.
    inline Mark FavouriteMark(const Shown& a_shown, int a_quickHand, const Marks& a_marks)
    {
        if (!a_shown.ok || !a_shown.glyph || a_shown.text.size() != 1 || PadOfGlyph(a_shown.text[0]) != "rb") return {};
        if (a_quickHand != 0 && a_quickHand != 1) return {};
        return a_marks[static_cast<int>(a_quickHand == 1 ? Control::RightStickClick : Control::LeftStickClick)];
    }
    inline char FavouriteGlyph(const Shown& a_shown, int a_quickHand) { return FavouriteMark(a_shown, a_quickHand, DefaultMarks(Kind::Touch)).glyph; }

    // The mark a hint should show instead of what it shows, or none to leave it. a_marks: the controllers' (DefaultMarks, sMarks).
    // [Prompts] bTrueHints, one rule for every hint: it shows the control that does it here, or goes. a_taken: the controls whose press
    // never reaches the game now (InputLogic.h ReachesGame), such as the quick menu's stick click: a pad button only they press is
    // pressed by nothing, and its hint is hidden (hide), as the Pip-Boy's Inspect on the right stick's click (the user's play test,
    // 18 Nov, item 7). A key no control sends stays as the game drew it: the laser's click on the hint itself didn't do the perk
    // chart's NEXT RANK, as pointing at the hint bar unhovers the perk (pkk2).
    // a_control, if given: the control the hint means, None if none (for [Prompts] bLog's audit line).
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
        // A glyph that draws the button already, as the Pip-Boy's wide trigger pills, stays; so does a word shown already.
        if (m.glyph && a_shown.glyph && PadOfGlyph(a_shown.text[0]) == PadOfGlyph(m.glyph)) return {};
        if (!m.text.empty() && !a_shown.glyph && a_shown.text == KeyText(m)) return {};
        return m;
    }
    // Settings::map's control a_slot, on hand a_hand now, as the control in that place: a control moved to the other hand (left-handed,
    // [Input] bRightTriggerSwaps and the rest) is its twin there.
    inline Control ControlOfSlot(int a_slot, int a_hand)
    {
        static constexpr int kHome[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };   // SideLogic.h kControlHand
        if (a_slot < 0 || a_slot >= 12) return Control::None;
        const auto c = static_cast<Control>(a_slot);
        return a_hand == kHome[a_slot] ? c : OtherHand(c);
    }

    // [Prompts] bTrueHints, by the route (RouteLogic.h: what Input.cpp presses by, and the mouse mode's keys and click): the mark of
    // the control whose press reaches the game as the hint's pad button or key now. A pad glyph is looked up in a_pad, the pad's
    // route, a key in a_keys, the mouse mode's: the game draws keys only once it sees no pad, a moment after NGVR's mouse mode starts
    // (hbr16), and glyphs again a moment after it ends. A pad button a control is set to, but none reaches
    // the game with here, is hidden (the quick menu's stick click, the workshop's grips in its two modes, the laser's trigger where it
    // clicks); one no control is set to, and a key none sends, stay as the game drew them. a_control, a_slot, if given: the control
    // meant, and its place in Settings::map (-1: none).
    inline Mark RoutedMark(const Shown& a_shown, const route::Uses& a_pad, const route::Uses& a_keys, const Marks& a_marks, Control* a_control = nullptr,
        int* a_slot = nullptr)
    {
        const route::Uses& a_u = a_shown.glyph ? a_pad : a_keys;
        if (a_control) *a_control = Control::None;
        if (a_slot) *a_slot = -1;
        if (!a_shown.ok || a_shown.text.empty()) return {};
        // The pair glyph J, LT and RT as one (the robot workbench's ROTATE): each half by its own route. [Input] sGripTriggerMenus puts
        // the triggers on the grips there, so the hint shows both grips, not the left alone (the user's play test of 2026-11-22: "Make
        // it LGrab and RGrab"). A half as drawn already keeps its trigger's glyph; a half nothing presses is left out.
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

    // [Prompts] bWorkshopExit: the workshop's EXIT is the pad's View (E), which no control sends there, so it kept the game's own glyph (the
    // user's play test of 29 November: "the exit prompt is showing the xbox menu button. Why?"). With [Workshop] bOffHandBack or bTwoModes
    // the off hand's upper button, held fLeaveHoldSeconds, leaves (Input.cpp): the route marks it WorkshopBack, and the hint shows it.
    // None to leave it: not View, or that button isn't the workshop's now. a_control, if given: the control.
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

    // Touch's glyphs alone, the grips left: as before sController.
    inline char Wanted(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], int a_laserHand = 1, const bool* a_moved = nullptr)
    {
        return WantedMark(a_shown, a_map, a_keys, DefaultMarks(Kind::Touch), a_laserHand, a_moved).glyph;
    }
}
