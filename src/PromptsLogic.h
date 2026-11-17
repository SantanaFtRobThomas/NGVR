#pragma once
// PromptsLogic.h - which VR control a button hint means, and the game's own glyph for it. Tested in tests/PromptsTests.cpp.
//
// A hint's icon is one text field (IconHolderInstance.IconAnimInstance.Icon_tf). With the pad connected it holds one character in the
// controller font ($Controller_Buttons, or _inverted), which draws a pad button; with the pad hidden for the laser's mouse mode, it holds
// the key in the main font, as "R)". Read off the font (run bh6, a character a hint): A B C D are A B X Y, E the view button, G and L the
// shoulders, H and M the stick clicks, I and N the triggers, O the menu button, F and K the sticks moved, P to W the d-pad, X and Y
// the triggers again as wide pills; the lower case is the PlayStation set.
#include "UiLogic.h"
#include <cctype>
#include <string>
#include <string_view>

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

    inline std::string Lower(std::string_view a_s)
    {
        std::string out(a_s);
        for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    // The first VR control [Input] maps to this pad button.
    inline Control ControlOfPad(std::string_view a_pad, const std::string (&a_map)[12])
    {
        if (a_pad.empty()) return Control::None;
        for (int i = 0; i < 12; ++i)
            if (Lower(a_map[i]) == a_pad) return static_cast<Control>(i);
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

    // The same html with the controller font and this glyph, its size and colour kept.
    inline std::string WithGlyph(std::string_view a_html, char a_glyph, std::string_view a_font)
    {
        const auto lower = Lower(a_html);
        const auto face = lower.find("face=\"");
        const auto faceEnd = face == std::string::npos ? std::string::npos : a_html.find('"', face + 6);
        const auto open = face == std::string::npos ? std::string::npos : a_html.find('>', face);
        const auto close = open == std::string::npos ? std::string::npos : lower.find("</font>", open);
        if (faceEnd == std::string::npos || close == std::string::npos) return std::string("<font face=\"") + std::string(a_font) + "\">" + a_glyph + "</font>";
        std::string out(a_html.substr(0, face + 6));
        out += a_font;
        out += a_html.substr(faceEnd, open + 1 - faceEnd);
        out += a_glyph;
        out += a_html.substr(close);
        return out;
    }

    // A text field of words with glyphs among them, as the HUD's tutorial ("Hold (A) to exit Power Armor."): each run in the controller
    // font holding one character is given a_swap's glyph for it (a_swap returns 0, or the same, to keep it). The rest of the html, the
    // font tags' size and colour included, is kept as it is. a_changed, if given, counts the runs changed.
    template <class F>
    std::string SwapGlyphRuns(std::string_view a_html, F&& a_swap, int* a_changed = nullptr)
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
                out += now != 0 ? now : was;
                if (now != 0 && now != was) ++changed;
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

    // In power armor with [Input] bPowerArmorExitOffHand, the off hand's lower button is the game's Activate, pad A: a glyph of pad A is
    // that button's (a_offHand 0 the left, X; 1 the right, A). 0 for any other glyph.
    inline char ArmorActivateGlyph(char a_glyph, int a_offHand)
    {
        if (PadOfGlyph(a_glyph) != "a") return 0;
        return GlyphOfControl(a_offHand == 0 ? Control::LeftA : Control::RightA);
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
    inline char FavouriteGlyph(const Shown& a_shown, int a_quickHand)
    {
        if (!a_shown.ok || !a_shown.glyph || a_shown.text.size() != 1 || PadOfGlyph(a_shown.text[0]) != "rb") return 0;
        return a_quickHand == 1 ? 'M' : a_quickHand == 0 ? 'H' : 0;
    }

    inline char Wanted(const Shown& a_shown, const std::string (&a_map)[12], const std::string (&a_keys)[6], int a_laserHand = 1, const bool* a_moved = nullptr)
    {
        if (!a_shown.ok || a_shown.text.empty()) return 0;
        Control c = Control::None;
        const auto moved = [&](Control a_c) { const int i = static_cast<int>(a_c); return a_moved && i >= 0 && i < 12 && a_moved[i] ? OtherHand(a_c) : a_c; };
        if (a_shown.glyph) {
            if (a_shown.text.size() != 1) return 0;
            c = moved(ControlOfPad(PadOfGlyph(a_shown.text[0]), a_map));
        } else {
            const int vk = KeyOfLabel(a_shown.text);
            c = ControlOfKey(vk, a_keys, a_laserHand);
            if (vk != kLeftMouse) c = moved(c);   // the laser's click is on its hand already
        }
        const char g = GlyphOfControl(c);
        // A glyph that draws the button already, as the Pip-Boy's wide trigger pills, stays.
        if (g == 0 || (a_shown.glyph && PadOfGlyph(a_shown.text[0]) == PadOfGlyph(g))) return 0;
        return g;
    }
}
