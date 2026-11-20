#include "NudgeBox.h"
#include "PoseMath.h"
#include "Config.h"
#include "GlyphLogic.h"
#include "HandHudLogic.h"
#include "Menu.h"
#include "Panel.h"
#include "Quick.h"
#include "Workshop.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <string>

namespace ngvr::nudgebox
{
    namespace
    {
        std::atomic<bool> g_shown{ false };

        // The pointing hand (sPointer), or the gun hand when workshop mode points with the head.
        int HandOf(const Settings& a_s) { return a_s.workshopPointerHand >= 0 ? a_s.workshopPointerHand : std::clamp(a_s.gunHand, 0, 1); }
    }

    void Update(bool a_hidden)
    {
        const auto& s = GetSettings();
        // Nudge mode is the setting (the quick menu's Workshop section switches it); workshop::Nudging() is it with something held to
        // nudge. Not while a new thing from the build menu is held that nudge mode leaves to the pointer ([Workshop] bNudgeNew off):
        // the trigger builds it, so "Squeeze to select" would be wrong.
        const bool building = workshop::Taken() && !workshop::Nudging();
        const bool up = s.workshopNudgeBox && s.workshopNudge && !a_hidden && workshop::InMode() && !panel::Up() && !building;
        if (up != g_shown.exchange(up) && s.workshopLog)
            REX::INFO("workshop: the nudge box {} ([Workshop] bNudgeBox)", up ? std::format("up by the {} hand", HandOf(s) == 1 ? "right" : "left") : std::string("down"));
    }

    bool Shown() { return g_shown; }

    float PixelsHigh(float a_w)
    {
        const auto& s = GetSettings();
        return s.workshopNudgeBoxWidth > 0 ? a_w * s.workshopNudgeBoxHeight / s.workshopNudgeBoxWidth : 0;
    }

    ui::Rect Build(float a_x, float a_y, float a_w, float a_h, std::uint64_t a_glyphs)
    {
        if (!(a_w > 0) || !(a_h > 0)) return {};
        const auto& s = GetSettings();
        const auto look = quick::Look();
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImFont* font = menu::QuickFont();
        const float pad = a_h * 0.08f, round = a_h * 0.12f;
        const ImVec2 lo{ a_x + pad * 0.5f, a_y + pad * 0.5f }, hi{ a_x + a_w - pad * 0.5f, a_y + a_h - pad * 0.5f };
        dl->AddRectFilled({ a_x, a_y }, { a_x + a_w, a_y + a_h }, IM_COL32(0, 0, 0, 0));
        dl->AddRectFilled(lo, hi, look.glass ? look.glass : look.fill, round);
        dl->AddRect(lo, hi, look.edgeOn, round, 0, 2.0f);
        const bool taken = workshop::Nudging();
        const std::string first = taken ? std::format("Nudge Mode: {}", workshop::HeldName()) : std::string("Nudge Mode: Nothing Selected.");
        const float inner = (hi.x - lo.x) * 0.92f;
        const float lines = taken ? 1.0f : 2.0f;
        float size = std::min(ImGui::GetFontSize(), (hi.y - lo.y) * 0.78f / lines);
        const auto width = [&](std::string_view t, float sz) { return font->CalcTextSizeA(sz, FLT_MAX, 0, t.data(), t.data() + t.size()).x; };
        // The second line: "Squeeze", the pointing hand's trigger as its glyph, "to select an item". The glyph is a square a line high.
        constexpr std::string_view kBefore = "Squeeze ", kAfter = " to select an item";
        const auto glyph = glyphs::TriggerOf(HandOf(s));
        const std::string glyphWords = a_glyphs ? std::string() : std::format("[{}]", glyphs::Name(glyph));
        const auto secondWidth = [&](float sz) { return width(kBefore, sz) + (a_glyphs ? sz * 1.25f : width(glyphWords, sz)) + width(kAfter, sz); };
        float widest = width(first, size);
        if (!taken) widest = std::max(widest, secondWidth(size));
        if (widest > inner) size *= inner / widest;
        const float mid = (lo.x + hi.x) * 0.5f, top = (lo.y + hi.y) * 0.5f - size * lines * 0.5f;
        dl->AddText(font, size, ImVec2(mid - width(first, size) * 0.5f, top), look.text, first.data(), first.data() + first.size());
        if (!taken) {
            float x = mid - secondWidth(size) * 0.5f;
            const float y = top + size;
            dl->AddText(font, size, ImVec2(x, y), look.text, kBefore.data(), kBefore.data() + kBefore.size());
            x += width(kBefore, size);
            if (a_glyphs) {
                unsigned cx = 0, cy = 0;
                glyphs::Cell(glyph, cx, cy);
                const float g = size * 1.25f, u0 = cx / static_cast<float>(glyphs::kWidth), v0 = cy / static_cast<float>(glyphs::kHeight);
                const float u1 = u0 + glyphs::kPixels / static_cast<float>(glyphs::kWidth), v1 = v0 + glyphs::kPixels / static_cast<float>(glyphs::kHeight);
                dl->AddImage(static_cast<ImTextureID>(a_glyphs), ImVec2(x, y + size * 0.5f - g * 0.5f), ImVec2(x + g, y + size * 0.5f + g * 0.5f), ImVec2(u0, v0), ImVec2(u1, v1), look.text);
                x += g;
            } else {
                dl->AddText(font, size, ImVec2(x, y), look.text, glyphWords.data(), glyphWords.data() + glyphWords.size());
                x += width(glyphWords, size);
            }
            dl->AddText(font, size, ImVec2(x, y), look.text, kAfter.data(), kAfter.data() + kAfter.size());
        }
        return { a_x, a_y, a_w, a_h };
    }

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose)
    {
        if (!g_shown) return false;
        const auto& s = GetSettings();
        const int h = HandOf(s);
        const auto& hand = a_frame.hand[h];
        if (!hand.tracked || !hand.pose.valid) return false;
        const auto* m = s.workshopNudgeBoxMount;
        handhud::Mount mount{ m[0], m[1], m[2], m[3], m[4], m[5] };
        if (h == 0) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }   // set for the right hand, mirrored
        a_pose = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), mount, s.workshopNudgeBoxWidth, s.workshopNudgeBoxHeight);
        if (static bool s_said = false; s.workshopLog && !s_said && a_frame.head.valid) {
            s_said = true;
            const auto at = math::Mul(math::Transpose(MatOf(a_frame.head)), math::Sub(a_pose.centre, PosOf(a_frame.head)));
            REX::INFO("workshop: the nudge box's middle at ({:.2f} {:.2f} {:.2f}) m in the head's axes (x right, y up, z back)", at.x, at.y, at.z);
        }
        return true;
    }
}
