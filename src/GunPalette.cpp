#include "GunPalette.h"
#include "PoseMath.h"
#include "Config.h"
#include "EquippedWeapon.h"
#include "GunPaletteLogic.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "Palette.h"
#include "PaletteLogic.h"
#include "Panel.h"
#include "Reload.h"
#include "Quick.h"
#include "Workshop.h"

#include <deque>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace ngvr::gunpalette
{
    namespace
    {
        constexpr float kGap = 0.12f;     // of a row, between two buttons: a poke there presses neither
        constexpr float kHover = 0.05f;   // metres in front of it where the fingertip lights the button it's over
        constexpr auto  kFlash = std::chrono::milliseconds(150);
        constexpr auto  kWatchEvery = std::chrono::milliseconds(200);   // how often the game's side looks again at what's carried

        // A point on the palette in metres from its middle: across, up and in front.
        struct OnPanelMetres { float x = 0, y = 0, z = 0; };
        constexpr auto kSpeedOver = std::chrono::milliseconds(40);   // the fingertip's speed is its move over this long: a pose repeated
                                                                    // between updates reads no slower, the tracking's jitter no faster
        constexpr std::size_t kSpeedSamples = 32;

        struct ButtonNow
        {
            std::string   label;
            std::uint32_t item = 0;   // the aid item's form ID in the game now
            bool operator==(const ButtonNow&) const = default;
        };

        std::mutex          g_mutex;
        std::vector<ButtonNow>  g_buttons;   // the game's side's latest: those that show for the gun drawn now
        std::chrono::steady_clock::time_point g_watchedAt{};   // when the game's side last looked: older than kStale, none show
        constexpr auto kStale = std::chrono::milliseconds(500);
        bool                g_shown = false;
        palette::Poke       g_poke;
        int                 g_over = -1;
        int                 g_flash = -1;
        std::chrono::steady_clock::time_point g_flashUntil{};
        math::Vec3          g_tip{ 0, -0.02f, -0.07f };   // the fingertip in the poking controller's axes, this frame
        int                 g_tipFrom = -1;               // 1 the drawn forefinger, 0 [Workshop] sPaletteTip's offset; for the log
        // The fingertip on the palette at its last updates, oldest first, for its speed; cleared when it's off the palette or it's down.
        struct TipSample { OnPanelMetres at; std::chrono::steady_clock::time_point when; };
        std::deque<TipSample> g_samples;

        // The gun's hand has it; the other pokes.
        int GunHand() { return std::clamp(GetSettings().gunHand, 0, 1); }
        int PokingHand() { return 1 - GunHand(); }

        // On the gun hand by sMount, as [HandHud]'s sMount has it, given for the right hand and mirrored on the left.
        bool PoseFrom(const Frame& a_frame, int a_count, ui::PanelPose& a_pose)
        {
            const auto& s = GetSettings();
            const int gun = GunHand();
            const auto& hand = a_frame.hand[gun];
            if (a_count <= 0 || !hand.tracked || !hand.pose.valid) return false;
            const auto m = MountFor(s.gunPaletteMount, gun);
            a_pose = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), handhud::Mount{ m.x, m.y, m.z, m.pitch, m.yaw, m.roll }, s.gunPaletteWidth,
                s.gunPaletteRowMetres * static_cast<float>(a_count));
            return true;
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

        // ---- The game's side ----

        std::string         g_listOf;    // the sButtons g_list was read from
        std::vector<Button> g_list;
        const std::vector<Button>& ListNow()
        {
            const auto& s = GetSettings();
            if (s.gunPaletteButtons != g_listOf) {
                g_listOf = s.gunPaletteButtons;
                std::vector<std::string> bad;
                g_list = ButtonsOf(g_listOf, &bad);
                for (const auto& b : bad) REX::WARN("gun palette: [GunPalette] sButtons: '{}' isn't Label=plugin|id[@plugin|id], or is past the eighth; left out", b);
            }
            return g_list;
        }

        std::uint32_t CountOf(RE::PlayerCharacter* a_player, const RE::TESForm* a_form)
        {
            if (!a_player || !a_player->inventoryList || !a_form) return 0;
            std::uint64_t count = 0;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != a_form) continue;
                std::size_t stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= 4096; stack = stack->nextStack.get()) count += stack->GetCount();
            }
            return static_cast<std::uint32_t>(std::min<std::uint64_t>(count, 0xFFFFFFFFu));
        }

        bool KeywordsHave(const RE::BGSKeywordForm* a_form, const RE::TESForm* a_keyword)
        {
            if (!a_form || !a_keyword || !a_form->keywords) return false;
            for (std::uint32_t i = 0; i < a_form->numKeywords; ++i)
                if (a_form->keywords[i] == a_keyword) return true;
            return false;
        }
        // The gun's keywords as its instance has them, its mods' with its own (Loads of Ammo's scripts ask WornHasKeyword, which reads
        // them); without an instance, its form's. a_need: a keyword, or a form list of them, any of which will do.
        bool GunHas(const equipped::Weapon& a_gun, RE::TESForm* a_need)
        {
            const RE::BGSKeywordForm* keywords = a_gun.instance && a_gun.instance->keywords ? a_gun.instance->keywords : static_cast<const RE::BGSKeywordForm*>(a_gun.form);
            if (auto* list = a_need ? a_need->As<RE::BGSListForm>() : nullptr) {
                for (auto* form : list->arrayOfForms)
                    if (KeywordsHave(keywords, form)) return true;
                return false;
            }
            return KeywordsHave(keywords, a_need);
        }

        void Publish(std::vector<ButtonNow>&& a_now, const char* a_why)
        {
            const auto& s = GetSettings();
            std::scoped_lock l(g_mutex);
            g_watchedAt = std::chrono::steady_clock::now();
            if (a_now == g_buttons) return;
            g_buttons = std::move(a_now);
            if (!s.gunPaletteLog) return;
            std::string names;
            for (const auto& b : g_buttons) names += (names.empty() ? "" : ", ") + b.label;
            REX::INFO("gun palette: buttons {}{}", names.empty() ? std::string("none") : names, a_why);
        }

        // The item used, on the game's thread, as the Pip-Boy uses an aid item: the mod's own script then does the rest (Loads of Ammo's
        // zoom puts its next zoom's mod on the gun and gives the item back).
        void Use(std::uint32_t a_item, std::string a_label)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* manager = RE::ActorEquipManager::GetSingleton();
            auto* item = RE::TESForm::GetFormByID<RE::AlchemyItem>(a_item);
            if (!player || !manager || !item) return;
            if (CountOf(player, item) == 0) {
                REX::INFO("gun palette: poked '{}': {:08X} isn't carried now", a_label, a_item);
                return;
            }
            const RE::BGSObjectInstance instance(item, nullptr);
            // Not applied at once, so its answer isn't whether it was used (Quick.cpp's Use: a Stimpak answered false and was used).
            const bool answered = manager->EquipObject(player, instance, 0, 1, nullptr, false, false, true, false, false);
            REX::INFO("gun palette: poked '{}': used {:08X} '{}' (answered {})", a_label, a_item, RE::TESFullName::GetFullName(*item, false), answered);
        }
    }

    void Watch(bool a_drawn)
    {
        const auto& s = GetSettings();
        if (!s.gunPalette || !a_drawn) {
            Publish({}, s.gunPalette ? ": no gun drawn" : "");
            return;
        }
        static auto s_at = std::chrono::steady_clock::time_point{};
        const auto now = std::chrono::steady_clock::now();
        if (now - s_at < kWatchEvery) {
            std::scoped_lock l(g_mutex);
            g_watchedAt = now;
            return;
        }
        s_at = now;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* handler = RE::TESDataHandler::GetSingleton();
        const auto gun = player ? equipped::InHand(player) : equipped::Weapon{};
        std::vector<ButtonNow> shown;
        if (gun && handler)
            for (const auto& b : ListNow()) {
                auto* item = handler->LookupForm<RE::AlchemyItem>(b.item.id, b.item.plugin);
                if (!item || CountOf(player, item) == 0) continue;
                if (b.needs && !GunHas(gun, handler->LookupForm(b.need.id, b.need.plugin))) continue;
                shown.push_back({ b.label, item->GetFormID() });
            }
        Publish(std::move(shown), gun ? std::format(" for '{}'", RE::TESFullName::GetFullName(*gun.form, false)).c_str() : ": no gun in the hand");
    }

    void Update(const Frame& a_frame, bool a_hidden)
    {
        const auto& s = GetSettings();
        std::scoped_lock l(g_mutex);
        // None while the game's side hasn't looked lately: hands aren't being posed (a load, the main menu).
        const int count = std::chrono::steady_clock::now() - g_watchedAt < kStale ? static_cast<int>(g_buttons.size()) : 0;
        float down = 0;
        // [GunPalette] bHideOnTwoHands: not while both hands hold the gun, when the off hand's moves are the gun's (and [Reload] bWorkPump's
        // stroke).
        const bool twoHands = s.gunPaletteHideOnTwoHands && hands::WristOnTwoHands(down);
        ui::PanelPose pose;
        const bool up = s.gunPalette && count > 0 && !a_hidden && !twoHands && !panel::Up() && !workshop::InMode() && PoseFrom(a_frame, count, pose);
        if (up != g_shown) {
            g_shown = up;
            g_poke = {};
            g_over = -1;
            g_samples.clear();
            if (s.gunPaletteLog) REX::INFO("gun palette: {}{}", up ? "up" : "down", !up && twoHands ? " (both hands on the gun)" : "");
        }
        if (!up) return;
        bool finger = false;
        g_tip = palette::FingerTip(a_frame, PokingHand(), finger);
        if (static_cast<int>(finger) != g_tipFrom) {
            g_tipFrom = finger ? 1 : 0;
            if (s.gunPaletteLog) REX::INFO("gun palette: the fingertip from {}, ({:.3f} {:.3f} {:.3f}) m in the controller's axes", finger ? "the drawn forefinger" : "[Workshop] sPaletteTip", g_tip.x, g_tip.y, g_tip.z);
        }
        math::Vec3 tip;
        if (!TipFrom(a_frame, g_tip, tip)) {
            g_poke.have = false;
            g_over = -1;
            g_samples.clear();
            return;
        }
        const auto at = palette::ToPanel(tip, pose);
        // The fingertip's speed against the palette, which moves with the gun: a hand sweeping past isn't a poke.
        const auto nowAt = std::chrono::steady_clock::now();
        const OnPanelMetres here{ (at.u - 0.5f) * pose.width, (0.5f - at.v) * pose.height, at.depth };
        if (s.gunPaletteLog && !g_samples.empty() && (here.z <= 0) != (g_samples.back().at.z <= 0))
            REX::INFO("gun palette: the fingertip {} the palette's plane, {:.3f} to {:.3f} m", here.z <= 0 ? "through" : "back out of", g_samples.back().at.z, here.z);
        g_samples.push_back({ here, nowAt });
        // The oldest sample still within kSpeedOver, or the newest before it when none is: the move from there to here.
        while (g_samples.size() > kSpeedSamples || (g_samples.size() > 2 && nowAt - g_samples[1].when >= kSpeedOver)) g_samples.pop_front();
        float speed = 0;
        if (g_samples.size() > 1) {
            const auto& from = g_samples.front();
            const float dt = std::chrono::duration<float>(nowAt - from.when).count();
            if (dt > 1e-4f) speed = math::Length(math::Vec3{ here.x - from.at.x, here.y - from.at.y, here.z - from.at.z }) / dt;
        }
        const auto step = palette::StepPoke(g_poke, at, count, kGap, s.workshopPaletteRelease, kHover);
        if (step.over != g_over && s.gunPaletteLog)
            REX::INFO("gun palette: fingertip over {} (u {:.2f} v {:.2f}, {:.3f} m in front)", step.over >= 0 ? g_buttons[static_cast<std::size_t>(step.over)].label : std::string("nothing"), at.u, at.v, at.depth);
        g_over = step.over;
        if (step.pressed < 0) return;
        const ButtonNow pressed = g_buttons[static_cast<std::size_t>(step.pressed)];
        // Not a press while that hand is about something else: its grip held (taking the gun in both hands, a grab, a slide), or a
        // magazine or round in it (bringing one up past the gun); nor one faster than fPokeMostMetresPerSecond. Not reload::OwnsOffHand,
        // which is also a hand just at a slide or the pouch, so a poke near the receiver could be lost. The poke is spent as a press
        // would be: the fingertip goes back out before it can press.
        const bool gripped = (a_frame.hand[PokingHand()].buttons & kGrip) != 0;
        const bool reloading = reload::HoldingMagazine() || reload::HoldingRound();
        const bool fast = s.gunPalettePokeMostSpeed > 0 && speed > s.gunPalettePokeMostSpeed;
        if (gripped || reloading || fast) {
            REX::INFO("gun palette: through '{}', not a press: {}", pressed.label, gripped ? "that hand's grip held" : reloading ? "a magazine or round in that hand" :
                std::format("{:.2f} m/s, faster than [GunPalette] fPokeMostMetresPerSecond", speed));
            return;
        }
        g_flash = step.pressed;
        g_flashUntil = std::chrono::steady_clock::now() + kFlash;
        if (s.workshopPaletteHapticStrength > 0 && s.workshopPaletteHapticSeconds > 0)
            if (auto* hs = GetHeadset()) hs->Haptic(PokingHand(), s.workshopPaletteHapticSeconds, s.workshopPaletteHapticStrength);
        if (s.gunPaletteLog) REX::INFO("gun palette: a press on '{}' at {:.2f} m/s", pressed.label, speed);
        if (auto* task = F4SE::GetTaskInterface())
            task->AddTask([item = pressed.item, label = pressed.label] { Use(item, label); });
    }

    bool Shown()
    {
        std::scoped_lock l(g_mutex);
        return g_shown;
    }

    ui::Rect Build(float a_x, float a_y, float a_w, float a_h)
    {
        std::vector<std::string> labels;
        int over = -1, flash = -1;
        {
            std::scoped_lock l(g_mutex);
            for (const auto& b : g_buttons) labels.push_back(b.label);
            over = g_over;
            flash = std::chrono::steady_clock::now() < g_flashUntil ? g_flash : -1;
        }
        const auto& s = GetSettings();
        const int count = static_cast<int>(labels.size());
        if (count <= 0 || !(s.gunPaletteWidth > 0) || !(s.gunPaletteRowMetres > 0)) return {};
        // Its shape is the panel's: a row a button, fRowMetres high, fWidth wide.
        const float aspect = s.gunPaletteRowMetres * static_cast<float>(count) / s.gunPaletteWidth;
        float w = a_w, h = a_w * aspect;
        if (h > a_h) { h = a_h; w = h / aspect; }
        const float row = h / static_cast<float>(count);
        const float pad = row * kGap * 0.5f, round = row * 0.18f;
        const float size = std::min(ImGui::GetFontSize(), row * 0.42f);
        const auto look = quick::Look();
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (look.glass) dl->AddRectFilled({ a_x, a_y }, { a_x + w, a_y + h }, look.glass, round + pad);   // [Quick] bHudStyleOneGlass
        for (int i = 0; i < count; ++i) {
            const ImVec2 lo{ a_x + pad, a_y + row * static_cast<float>(i) + pad }, hi{ a_x + w - pad, a_y + row * static_cast<float>(i + 1) - pad };
            const bool lit = i == flash || i == over;
            dl->AddRectFilled(lo, hi, lit ? look.fillHover : look.fill, round);
            dl->AddRect(lo, hi, look.edge, round, 0, 1.5f);
            quick::DrawLabel(dl, (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (hi.x - lo.x) * 0.9f, size, labels[static_cast<std::size_t>(i)],
                lit && s.quickHudStyle ? look.textHover : look.text);
        }
        return { a_x, a_y, w, h };
    }

    bool PoseOf(const Frame& a_frame, ui::PanelPose& a_pose)
    {
        std::scoped_lock l(g_mutex);
        return g_shown && PoseFrom(a_frame, static_cast<int>(g_buttons.size()), a_pose);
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
        const auto at = palette::ToPanel(a_tip, pose);
        return at.depth > -0.03f && at.depth < 2 * kHover && at.u > -0.3f && at.u < 1.3f && at.v > -0.2f && at.v < 1.2f;
    }

    bool PokePose(const Frame& a_frame, std::string_view a_label, float a_depth, int& a_hand, math::Vec3& a_pos, math::Mat3& a_rot)
    {
        int index = -1, count = 0;
        math::Vec3 offset;
        {
            std::scoped_lock l(g_mutex);
            count = static_cast<int>(g_buttons.size());
            for (int i = 0; i < count && index < 0; ++i)
                if (SameLabel(a_label, g_buttons[static_cast<std::size_t>(i)].label)) index = i;
            offset = g_tip;
        }
        ui::PanelPose pose;
        if (index < 0 || !PoseFrom(a_frame, count, pose)) return false;
        const auto [u, v] = palette::ButtonMiddle(index, count);
        a_hand = PokingHand();
        palette::ControllerFor(pose, palette::PointAt(pose, u, v), a_depth, offset, a_pos, a_rot);
        return true;
    }
}
