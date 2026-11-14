#include "Palette.h"
#include "Config.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "PaletteLogic.h"
#include "Panel.h"
#include "Quick.h"
#include "Workshop.h"
#include "WorkshopLogic.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace ngvr::palette
{
    namespace
    {
        constexpr float kGap = 0.12f;     // of a row, between two buttons: a poke there presses neither
        constexpr float kHover = 0.05f;   // metres in front of it where the fingertip lights the button it's over
        constexpr auto  kFlash = std::chrono::milliseconds(150);

        std::mutex                    g_mutex;
        bool                          g_shown = false;
        Poke                          g_poke;
        int                           g_over = -1;
        int                           g_flash = -1;
        std::chrono::steady_clock::time_point g_flashUntil{};
        std::string                   g_keysOf;   // the sPaletteButtons g_keys were read from
        std::vector<std::string_view> g_keys;
        math::Vec3                    g_tip{ 0, -0.02f, -0.07f };   // the fingertip in the poking controller's axes, this frame
        int                           g_tipFrom = -1;               // 1 the drawn forefinger, 0 sPaletteTip's offset; for the log
        std::chrono::steady_clock::time_point g_fingerAt{};          // when the drawn forefinger last gave g_tip

        math::Mat3 MatOf(const Pose& a_p)
        {
            math::Mat3 m;
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m.m[r][c] = a_p.rot[r][c];
            return m;
        }
        math::Vec3 PosOf(const Pose& a_p) { return { a_p.pos[0], a_p.pos[1], a_p.pos[2] }; }

        // The laser's hand pokes; the palette's on the other.
        int PokingHand() { return std::clamp(GetSettings().laserHandAt, 0, 1); }
        int OffHand() { return 1 - PokingHand(); }

        std::vector<std::string_view> KeysNow()
        {
            const auto& s = GetSettings();
            if (s.workshopPaletteButtons != g_keysOf) {
                g_keysOf = s.workshopPaletteButtons;
                g_keys = workshop::PaletteButtons(g_keysOf);
            }
            return g_keys;
        }

        // On the off hand by sPaletteMount, as [HandHud]'s sMount has it; mirrored onto the right hand (x, yaw and roll), as HandHud
        // mirrors its pieces, so the default sits on the thumb's side of either.
        bool PoseFrom(const Frame& a_frame, int a_count, ui::PanelPose& a_pose)
        {
            const auto& s = GetSettings();
            const int off = OffHand();
            const auto& hand = a_frame.hand[off];
            if (a_count <= 0 || !hand.tracked || !hand.pose.valid) return false;
            const auto* m = s.workshopPaletteMount;
            handhud::Mount mount{ m[0], m[1], m[2], m[3], m[4], m[5] };
            if (off == 1) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }
            a_pose = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), mount, s.workshopPaletteWidth, s.workshopPaletteRowMetres * static_cast<float>(a_count));
            return true;
        }

        // sPaletteTip's offset in the poking controller's axes, mirrored in x for the left hand.
        math::Vec3 TipOffset(int a_hand)
        {
            const auto* t = GetSettings().workshopPaletteTip;
            return { a_hand == 0 ? -t[0] : t[0], t[1], t[2] };
        }
        // The fingertip in the poking controller's axes this frame. With sPaletteTip=finger, the drawn forefinger's tip, where NGVR poses
        // that hand's fingers: the hand bone from the controller as WorldHand has it, into the room as the last frame had the world, then
        // against the controller. Rigid while the finger keeps its curl, so it's the same whichever frame's controller it's put on.
        // Otherwise, or when there's no drawn finger (a gun's animation has the fingers), sPaletteTip's offset.
        math::Vec3 TipNow(const Frame& a_frame, int a_hand, bool& a_finger)
        {
            a_finger = false;
            const auto& c = a_frame.hand[a_hand];
            if (GetSettings().workshopPaletteTipFinger && c.tracked && c.pose.valid) {
                hands::Xform bone;
                math::Vec3 inHand, room;
                if (hands::WorldHand(a_hand, bone) && hands::FingerTipInHand(a_hand, inHand) && hands::TrackFromWorld(hands::Apply(bone, inHand), room)) {
                    const auto offset = math::Mul(math::Transpose(MatOf(c.pose)), math::Sub(room, PosOf(c.pose)));
                    if (math::Length(offset) < 0.3f) {
                        a_finger = true;
                        return offset;
                    }
                }
            }
            return TipOffset(a_hand);
        }
        bool TipFrom(const Frame& a_frame, const math::Vec3& a_offset, math::Vec3& a_tip)
        {
            const auto& c = a_frame.hand[PokingHand()];
            if (!c.tracked || !c.pose.valid) return false;
            a_tip = math::Add(PosOf(c.pose), math::Mul(MatOf(c.pose), a_offset));
            return true;
        }

        bool SameLabel(std::string_view a_a, std::string_view a_b)
        {
            return a_a.size() == a_b.size() && std::equal(a_a.begin(), a_a.end(), a_b.begin(), [](char x, char y) {
                return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
            });
        }
    }

    void Update(const Frame& a_frame, bool a_hidden)
    {
        const auto& s = GetSettings();
        std::scoped_lock l(g_mutex);
        const auto keys = KeysNow();
        const int count = static_cast<int>(keys.size());
        ui::PanelPose pose;
        const bool up = s.workshopPalette && workshop::InMode() && !a_hidden && !panel::Up() && PoseFrom(a_frame, count, pose);
        if (up != g_shown) {
            g_shown = up;
            g_poke = {};
            g_over = -1;
            if (s.workshopLog) REX::INFO("palette: {}", up ? "up" : "down");
        }
        if (!up) return;
        bool finger = false;
        const auto tipNow = TipNow(a_frame, PokingHand(), finger);
        const auto now = std::chrono::steady_clock::now();
        if (finger) {
            g_tip = tipNow;
            g_fingerAt = now;
        } else if (g_tipFrom == 1 && now - g_fingerAt < std::chrono::milliseconds(250)) {
            finger = true;   // a frame or two without it, as the hand jumps (pal5): the finger's last, not a 5 cm jump to the offset
        } else {
            g_tip = tipNow;
        }
        if (static_cast<int>(finger) != g_tipFrom) {
            g_tipFrom = finger ? 1 : 0;
            if (s.workshopLog) REX::INFO("palette: the fingertip from {}, ({:.3f} {:.3f} {:.3f}) m in the controller's axes", finger ? "the drawn forefinger" : "sPaletteTip", g_tip.x, g_tip.y, g_tip.z);
        }
        math::Vec3 tip;
        if (!TipFrom(a_frame, g_tip, tip)) {
            g_poke.have = false;
            g_over = -1;
            return;
        }
        const auto at = ToPanel(tip, pose);
        const auto step = StepPoke(g_poke, at, count, kGap, s.workshopPaletteRelease, kHover);
        if (step.over != g_over && s.workshopLog) REX::INFO("palette: fingertip over {} (u {:.2f} v {:.2f}, {:.3f} m in front)", step.over >= 0 ? keys[static_cast<std::size_t>(step.over)] : "nothing", at.u, at.v, at.depth);
        g_over = step.over;
        if (step.pressed < 0) return;
        const std::string key(keys[static_cast<std::size_t>(step.pressed)]);
        const bool was = quick::SwitchOn(key);
        REX::INFO("palette: poked {}, {} to {}", key, was ? 1 : 0, was ? 0 : 1);
        ApplySetting("Workshop", key, was ? "0" : "1");
        g_flash = step.pressed;
        g_flashUntil = std::chrono::steady_clock::now() + kFlash;
        if (s.workshopPaletteHapticStrength > 0 && s.workshopPaletteHapticSeconds > 0)
            if (auto* hs = GetHeadset()) hs->Haptic(PokingHand(), s.workshopPaletteHapticSeconds, s.workshopPaletteHapticStrength);
    }

    bool Shown()
    {
        std::scoped_lock l(g_mutex);
        return g_shown;
    }

    ui::Rect Build(float a_x, float a_y, float a_w, float a_h)
    {
        std::vector<std::string_view> keys;
        int over = -1, flash = -1;
        {
            std::scoped_lock l(g_mutex);
            keys = KeysNow();
            over = g_over;
            flash = std::chrono::steady_clock::now() < g_flashUntil ? g_flash : -1;
        }
        const auto& s = GetSettings();
        const int count = static_cast<int>(keys.size());
        if (count <= 0 || !(s.workshopPaletteWidth > 0) || !(s.workshopPaletteRowMetres > 0)) return {};
        // Its shape is the panel's: a row a button, fRowMetres high, fWidth wide.
        const float aspect = s.workshopPaletteRowMetres * static_cast<float>(count) / s.workshopPaletteWidth;
        float w = a_w, h = a_w * aspect;
        if (h > a_h) { h = a_h; w = h / aspect; }
        const float row = h / static_cast<float>(count);
        const float pad = row * kGap * 0.5f, round = row * 0.18f;
        const float size = std::min(ImGui::GetFontSize(), row * 0.42f);
        const auto look = quick::Look();
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        for (int i = 0; i < count; ++i) {
            const auto key = keys[static_cast<std::size_t>(i)];
            const auto* name = workshop::SwitchNamed(key);
            const bool on = quick::SwitchOn(key);
            // Fine turning picks between NGVR's two turning speeds, so it does nothing while the game turns things ([Workshop] fRotateSpeed 0).
            const bool idle = key == "bRotateFine" && !(s.workshopRotateSpeed > 0);
            const ImVec2 lo{ a_x + pad, a_y + row * static_cast<float>(i) + pad }, hi{ a_x + w - pad, a_y + row * static_cast<float>(i + 1) - pad };
            const ImU32 fill = i == flash || i == over ? look.fillHover : on ? look.fillOn : look.fill;
            dl->AddRectFilled(lo, hi, fill, round);
            dl->AddRect(lo, hi, on ? look.edgeOn : look.edge, round, 0, on ? 3.0f : 1.5f);
            const ImU32 text = idle ? look.textDim & 0x80FFFFFFu : (i == flash || i == over) && s.quickHudStyle ? look.textHover : on ? look.text : look.textDim;
            quick::DrawLabel(dl, (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (hi.x - lo.x) * 0.9f, size, name ? name->label : key, text);
        }
        return { a_x, a_y, w, h };
    }

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose)
    {
        std::scoped_lock l(g_mutex);
        return g_shown && PoseFrom(a_frame, static_cast<int>(KeysNow().size()), a_pose);
    }

    bool TipShown(const Frame& a_frame, math::Vec3& a_tip)
    {
        ui::PanelPose pose;
        math::Vec3 offset;
        {
            std::scoped_lock l(g_mutex);
            offset = g_tip;
        }
        if (!PoseOf(a_frame, pose) || !TipFrom(a_frame, offset, a_tip)) return false;
        const auto at = ToPanel(a_tip, pose);
        return at.depth > -0.03f && at.depth < 2 * kHover && at.u > -0.3f && at.u < 1.3f && at.v > -0.2f && at.v < 1.2f;
    }

    bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot)
    {
        const auto keys = workshop::PaletteButtons(GetSettings().workshopPaletteButtons);
        const int count = static_cast<int>(keys.size());
        int index = -1;
        for (int i = 0; i < count && index < 0; ++i) {
            const auto* name = workshop::SwitchNamed(keys[static_cast<std::size_t>(i)]);
            if (SameLabel(a_label, keys[static_cast<std::size_t>(i)]) || (name && SameLabel(a_label, name->label))) index = i;
        }
        ui::PanelPose pose;
        if (index < 0 || !PoseFrom(a_frame, count, pose)) return false;
        const auto [u, v] = ButtonMiddle(index, count);
        a_hand = PokingHand();
        math::Vec3 offset;
        {
            std::scoped_lock l(g_mutex);
            offset = g_tip;
        }
        ControllerFor(pose, PointAt(pose, u, v), a_depth, offset, a_pos, a_rot);
        return true;
    }
}
