// UiLogic.h - the flat panel: where it lands on an eye, and which menus call for it. Pure logic; tests/UiTests.cpp.
#pragma once
#include "MathLogic.h"

#include <string_view>

namespace ngvr::ui
{
    struct Rect { float x = 0, y = 0, w = 0, h = 0; };   // pixels, from the image's top left

    // A flat panel a_width metres wide and a_depth metres straight ahead of the head, on an eye image of a_eyeW x a_eyeH
    // pixels. a_aspect is the panel's width over its height. The width is an angle, so the panel keeps its shape on an eye
    // whatever that eye's own shape, and its centre is where the eye's line of sight to it lands (not the image's centre).
    inline Rect PanelOnEye(const math::EyeTangents& a_eye, float a_eyeOffsetX, float a_depth, float a_width, float a_aspect, float a_eyeW, float a_eyeH)
    {
        const auto centre = math::PointAheadInEye(a_eye, a_eyeOffsetX, a_depth);
        const float distance = a_depth > 0 ? a_depth : 2.0f;   // infinitely far has no size of its own: size it as at 2 m
        const float tanW = a_width / distance, tanH = a_aspect > 0 ? tanW / a_aspect : tanW;
        const float w = tanW * a_eyeW / (a_eye.right - a_eye.left), h = tanH * a_eyeH / (a_eye.up - a_eye.down);
        return { centre.u * a_eyeW - w * 0.5f, centre.v * a_eyeH - h * 0.5f, w, h };
    }

    // a_list holds names separated by commas or spaces. Case matters, as it does in the game's menu names.
    inline bool NameInList(std::string_view a_list, std::string_view a_name)
    {
        while (!a_list.empty()) {
            const auto end = a_list.find_first_of(", ");
            const auto item = a_list.substr(0, end);
            if (!item.empty() && item == a_name) return true;
            a_list.remove_prefix(end == std::string_view::npos ? a_list.size() : end + 1);
        }
        return false;
    }

    // True when the stack holds a menu that isn't one of a_worldMenus: those leave the world on show, anything else needs
    // the panel. a_names: anything iterable whose items convert to string_view.
    template <class Names>
    bool NeedsPanel(const Names& a_names, std::string_view a_worldMenus)
    {
        for (const auto& name : a_names) {
            const std::string_view n{ name };
            if (!n.empty() && !NameInList(a_worldMenus, n)) return true;
        }
        return false;
    }
}
