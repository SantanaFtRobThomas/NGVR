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
#include <atomic>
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

        // ---- [GunPalette] bStickMenu's state: under g_mutex but the sources and the ready flag ----
        std::mutex                g_sourcesMutex;
        std::vector<ActionSource> g_sources;            // under g_sourcesMutex
        GunActions                g_actions;            // the gun drawn now's, each side from its g_actionsFrom
        std::array<std::string, 4> g_actionsFrom;
        std::uint32_t             g_actionsGun = 0;
        std::atomic<bool>         g_stickReady{ false };
        bool                      g_stickOpen = false;  // the grip held past the hold
        bool                      g_stickShown = false; // up as the stick menu, not the buttons
        StickPick                 g_pick;
        int                       g_lean = -1, g_pickFlash = -1;
        std::chrono::steady_clock::time_point g_pickFlashUntil{};
        constexpr const char*     kSides[4]{ "up", "right", "down", "left" };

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

        // The stick menu: a square fStickMenuMetres across at sStickMenuMount, left of the gun hand as the buttons' column is, but out
        // past the hand (in lps1 sMount's place had the hand over its right side).
        bool StickPoseFrom(const Frame& a_frame, ui::PanelPose& a_pose)
        {
            const auto& s = GetSettings();
            const int gun = GunHand();
            const auto& hand = a_frame.hand[gun];
            if (!hand.tracked || !hand.pose.valid || !(s.gunPaletteStickMetres > 0)) return false;
            const auto m = MountFor(s.gunPaletteStickMount, gun);
            a_pose = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), handhud::Mount{ m.x, m.y, m.z, m.pitch, m.yaw, m.roll }, s.gunPaletteStickMetres,
                s.gunPaletteStickMetres);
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

    namespace
    {
        // The gun's actions, on the game's thread: each side from the first source, in the order they came, that has one there. Kept
        // while the stick menu's open, as the gun's equipped again after an action (its 3D rebuilt) and isn't drawn for a moment.
        void AskActions(std::uint32_t a_gun)
        {
            const auto& s = GetSettings();
            std::vector<ActionSource> sources;
            {
                std::scoped_lock l(g_sourcesMutex);
                sources = g_sources;
            }
            GunActions got{};
            std::array<std::string, 4> from;
            for (const auto& src : sources) {
                if (!a_gun || (src.off && src.off()) || !src.actions) continue;
                GunActions a{};
                if (!src.actions(a_gun, a)) continue;
                for (std::size_t i = 0; i < 4; ++i)
                    if (got[i].label.empty() && !a[i].label.empty()) {
                        got[i] = std::move(a[i]);
                        from[i] = src.id;
                    }
            }
            const bool any = std::ranges::any_of(from, [](const std::string& f) { return !f.empty(); });
            std::scoped_lock l(g_mutex);
            if (g_stickOpen && !any) return;
            const bool changed = got != g_actions || from != g_actionsFrom || a_gun != g_actionsGun;
            g_actions = std::move(got);
            g_actionsFrom = from;
            g_actionsGun = a_gun;
            g_stickReady = any;
            if (!changed || !s.gunPaletteLog) return;
            std::string list;
            for (std::size_t i = 0; i < 4; ++i)
                if (!g_actions[i].label.empty()) list += std::format("{}{} '{}' ({})", list.empty() ? "" : ", ", kSides[i], g_actions[i].label, g_actionsFrom[i]);
            REX::INFO("gun palette: the stick menu for {:08X}: {}", a_gun, any ? list : std::string("no actions"));
        }
    }

    void AddActionSource(ActionSource a_source)
    {
        std::scoped_lock l(g_sourcesMutex);
        const auto at = std::find_if(g_sources.begin(), g_sources.end(), [&](const ActionSource& s) { return s.id == a_source.id; });
        if (at != g_sources.end()) *at = std::move(a_source);
        else g_sources.push_back(std::move(a_source));
    }

    int StickMenuHand()
    {
        const auto& s = GetSettings();
        return s.gunPaletteStickOffHand ? 1 - GunHand() : GunHand();
    }

    bool StickMenuReady() { return GetSettings().gunPaletteStickMenu && g_stickReady; }

    namespace
    {
        std::atomic<bool> g_gripLeftToThrow{ false };
    }
    void SetGripLeftToThrow(bool a_left) { g_gripLeftToThrow = a_left; }
    bool GripLeftToThrow() { return g_gripLeftToThrow; }

    void StickMenu(bool a_open, float a_x, float a_y)
    {
        const auto& s = GetSettings();
        std::uint32_t gun = 0;
        GunAction picked;
        std::string from;
        int side = -1;
        {
            std::scoped_lock l(g_mutex);
            if (a_open != g_stickOpen) {
                g_stickOpen = a_open;
                g_pick = {};
                g_lean = -1;
                if (s.gunPaletteLog) REX::INFO("gun palette: the stick menu {}", a_open ? "opens: the grip held past fStickMenuHoldSeconds" : "closes");
            }
            if (!a_open) return;
            g_lean = StickLean(a_x, a_y, s.flickThreshold);
            side = StepStickPick(g_pick, a_x, a_y, s.flickThreshold);
            if (side < 0) return;
            picked = g_actions[static_cast<std::size_t>(side)];
            from = g_actionsFrom[static_cast<std::size_t>(side)];
            gun = g_actionsGun;
            if (!picked.label.empty()) {
                g_pickFlash = side;
                g_pickFlashUntil = std::chrono::steady_clock::now() + kFlash;
            }
        }
        if (picked.label.empty()) {
            if (s.gunPaletteLog) REX::INFO("gun palette: the stick menu: pushed {}, where there's nothing", kSides[side]);
            return;
        }
        if (s.workshopPaletteHapticStrength > 0 && s.workshopPaletteHapticSeconds > 0)
            if (auto* hs = GetHeadset()) hs->Haptic(StickMenuHand(), s.workshopPaletteHapticSeconds, s.workshopPaletteHapticStrength);
        REX::INFO("gun palette: the stick menu: pushed {}: '{}' ({})", kSides[side], picked.label, from);
        if (auto* task = F4SE::GetTaskInterface())
            task->AddTask([gun, picked, from] {
                ActionSource src;
                {
                    std::scoped_lock l(g_sourcesMutex);
                    const auto at = std::find_if(g_sources.begin(), g_sources.end(), [&](const ActionSource& s) { return s.id == from; });
                    if (at == g_sources.end()) return;
                    src = *at;
                }
                if (src.off && src.off()) {
                    REX::INFO("gun palette: '{}' not done: {} is turned off ([Patches])", picked.label, from);
                    return;
                }
                const std::string said = src.act ? src.act(gun, picked.key) : std::string("no act");
                REX::INFO("gun palette: '{}' for {:08X}: {}", picked.label, gun, said.empty() ? std::string("done") : said);
            });
    }

    void Watch(bool a_drawn)
    {
        const auto& s = GetSettings();
        const bool buttons = s.gunPalette && a_drawn, stick = s.gunPaletteStickMenu && a_drawn;
        if (!stick) {
            std::scoped_lock l(g_mutex);
            if (!g_stickOpen) {
                g_stickReady = false;
                g_actions = {};
                g_actionsFrom = {};
                g_actionsGun = 0;
            }
        }
        if (!buttons) Publish({}, s.gunPalette ? ": no gun drawn" : "");
        if (!buttons && !stick) return;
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
        if (stick) AskActions(gun ? gun.form->GetFormID() : 0);
        if (!buttons) return;
        std::vector<ButtonNow> shown;
        if (gun && handler)
            for (const auto& b : ListNow()) {
                auto* item = handler->LookupForm<RE::AlchemyItem>(b.item.id, b.item.plugin);
                if (!item || CountOf(player, item) == 0) continue;
                if (b.needs && !equipped::Has(gun, handler->LookupForm(b.need.id, b.need.plugin))) continue;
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
        // [GunPalette] bStickMenu: while it's open it's up at sStickMenuMount in the buttons' stead, and nothing's poked.
        const bool stick = g_stickOpen && !a_hidden && !panel::Up() && !workshop::InMode() && StickPoseFrom(a_frame, pose);
        const bool up = stick || (s.gunPalette && count > 0 && !a_hidden && !twoHands && !panel::Up() && !workshop::InMode() && PoseFrom(a_frame, count, pose));
        if (stick != g_stickShown) {
            g_stickShown = stick;
            g_poke = {};
            g_over = -1;
            g_samples.clear();
            if (s.gunPaletteLog) REX::INFO("gun palette: the stick menu {}", stick ? "shown" : "hidden");
        }
        if (up != g_shown) {
            g_shown = up;
            g_poke = {};
            g_over = -1;
            g_samples.clear();
            if (s.gunPaletteLog) REX::INFO("gun palette: {}{}", up ? "up" : "down", !up && twoHands ? " (both hands on the gun)" : "");
        }
        if (!up || stick) return;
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

    namespace
    {
        // The stick menu: a cross of its four sides round the middle, the one the stick leans to lit.
        ui::Rect BuildStick(float a_x, float a_y, float a_w, float a_h)
        {
            GunActions actions;
            int lean = -1, flash = -1;
            {
                std::scoped_lock l(g_mutex);
                actions = g_actions;
                lean = g_lean;
                flash = std::chrono::steady_clock::now() < g_pickFlashUntil ? g_pickFlash : -1;
            }
            const auto& s = GetSettings();
            const float side = std::min(a_w, a_h), cell = side / 3.0f;
            const float pad = cell * 0.06f, round = cell * 0.18f;
            const float size = std::min(ImGui::GetFontSize(), cell * 0.3f);
            const auto look = quick::Look();
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            if (look.glass) dl->AddRectFilled({ a_x, a_y }, { a_x + side, a_y + side }, look.glass, round + pad);
            constexpr float kAt[4][2]{ { 1, 0 }, { 2, 1 }, { 1, 2 }, { 0, 1 } };   // up, right, down, left: column, row
            for (int i = 0; i < 4; ++i) {
                const auto& a = actions[static_cast<std::size_t>(i)];
                const ImVec2 lo{ a_x + cell * kAt[i][0] + pad, a_y + cell * kAt[i][1] + pad }, hi{ a_x + cell * (kAt[i][0] + 1) - pad, a_y + cell * (kAt[i][1] + 1) - pad };
                if (a.label.empty()) {
                    dl->AddRect(lo, hi, look.edge, round, 0, 1.0f);
                    continue;
                }
                const bool lit = i == flash || i == lean;
                dl->AddRectFilled(lo, hi, lit ? look.fillHover : look.fill, round);
                dl->AddRect(lo, hi, look.edge, round, 0, 1.5f);
                quick::DrawLabel(dl, (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (hi.x - lo.x) * 0.92f, size, a.label, lit && s.quickHudStyle ? look.textHover : look.text);
            }
            // The middle: a ring, with a dot towards the side the stick leans to.
            const ImVec2 mid{ a_x + side * 0.5f, a_y + side * 0.5f };
            dl->AddCircle(mid, cell * 0.3f, look.edge, 24, 1.5f);
            if (lean >= 0) dl->AddCircleFilled({ mid.x + (kAt[lean][0] - 1) * cell * 0.3f, mid.y + (kAt[lean][1] - 1) * cell * 0.3f }, cell * 0.08f, look.edge, 12);
            return { a_x, a_y, side, side };
        }
    }

    ui::Rect Build(float a_x, float a_y, float a_w, float a_h)
    {
        bool stick = false;
        {
            std::scoped_lock l(g_mutex);
            stick = g_stickShown;
        }
        if (stick) return BuildStick(a_x, a_y, a_w, a_h);   // which takes the lock itself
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
        if (g_stickShown) return StickPoseFrom(a_frame, a_pose);
        return g_shown && PoseFrom(a_frame, static_cast<int>(g_buttons.size()), a_pose);
    }

    bool TipShown(const Frame& a_frame, math::Vec3& a_tip)
    {
        ui::PanelPose pose;
        math::Vec3 offset;
        {
            std::scoped_lock l(g_mutex);
            if (g_stickShown) return false;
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
