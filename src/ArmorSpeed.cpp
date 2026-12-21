#include "ArmorSpeed.h"

#include "Config.h"
#include "Camera.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <string>

// power armor's way follows the game's whole clock, not the player's animation delta, so the time multiplier speeds it
namespace ngvr::armorspeed
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        std::atomic<bool> g_active{ false };
        Clock::time_point g_since{};
        float g_set = 1.0f;
        bool g_capped = false;   // the time limit ended it: not again until camera state 9 is over, else it starts again the next frame
        bool g_seat = false;
        constexpr RE::TESFormID kFurnitureTypePowerArmor = 0x3430B;
        constexpr double kMaxSeconds = 2.5;
        constexpr double kSeatMaxSeconds = 4.0;

        // slot 0x9F is TESObjectREFR::UpdateAnimation; a seat's way is the player's animation, so scaling its delta leaves voices alone
        using UpdateAnimation_t = void(RE::TESObjectREFR*, float);
        UpdateAnimation_t* g_updateAnimationOld = nullptr;
        std::atomic<float> g_animationSpeed{ 1.0f };
        std::atomic<bool> g_animationSeen{ false };
        bool g_animationOn = false;
        Clock::time_point g_animationSince{};
        bool g_animationCapped = false;

        // [Camera] sSkipFurnitureKeywords: the player's animation sped up while in such furniture, the view black
        std::atomic<float> g_skipSpeed{ 1.0f };
        std::atomic<bool> g_skipBlack{ false };
        std::atomic<std::int64_t> g_skipEnd{ 0 };
        bool g_skipOn = false, g_skipCapped = false;
        Clock::time_point g_skipSince{};
        constexpr double kSkipMaxSeconds = 5.0;

        std::atomic<float> g_drawSpeed{ 1.0f };
        std::atomic<std::int64_t> g_drawSince{ 0 };
        constexpr double kDrawMaxSeconds = 1.0;

        void DrawBack(const char* a_why)
        {
            if (g_drawSpeed.exchange(1.0f) == 1.0f) return;
            const double secs = std::chrono::duration<double>(Clock::now().time_since_epoch() - Clock::duration(g_drawSince.load())).count();
            static int s_said = 0;
            if (s_said < 40) {
                ++s_said;
                REX::INFO("hands: the draw's animation back to x1 after {:.2f} s: {} ([Hands] fEquipAnimationSpeed)", secs, a_why);
            }
        }

        void HookedUpdateAnimation(RE::TESObjectREFR* a_this, float a_delta)
        {
            const float seat = g_animationSpeed.load(std::memory_order_relaxed) * g_skipSpeed.load(std::memory_order_relaxed);
            float draw = g_drawSpeed.load(std::memory_order_relaxed);
            if ((seat != 1.0f || draw != 1.0f) && a_this == RE::PlayerCharacter::GetSingleton()) {
                if (draw != 1.0f && std::chrono::duration<double>(Clock::now().time_since_epoch() - Clock::duration(g_drawSince.load())).count() > kDrawMaxSeconds) {
                    DrawBack("the time limit");
                    draw = 1.0f;
                }
                if (seat != 1.0f && !g_animationSeen.exchange(true)) REX::INFO("armor speed: the player's animation delta {:.4f} s x {:.2f} ([Camera] bSitSpeedAnimationOnly)", a_delta, seat);
                a_delta *= seat * draw;
            }
            g_updateAnimationOld(a_this, a_delta);
        }

        void HookUpdateAnimation(RE::PlayerCharacter* a_player)
        {
            static std::atomic<bool> s_tried{ false };
            if (!a_player || s_tried.exchange(true)) return;
            auto** const vtable = *reinterpret_cast<void***>(a_player);
            constexpr std::size_t kSlot = 0x9F;
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(&vtable[kSlot], sizeof(void*), 0x04, &old)) { REX::WARN("armor speed: couldn't hook the player's animation update ([Camera] bSitSpeedAnimationOnly)"); return; }
            g_updateAnimationOld = reinterpret_cast<UpdateAnimation_t*>(vtable[kSlot]);
            vtable[kSlot] = reinterpret_cast<void*>(&HookedUpdateAnimation);
            REX::W32::VirtualProtect(&vtable[kSlot], sizeof(void*), old, &old);
            REX::INFO("armor speed: the player's animation update hooked ({:#x}) ([Camera] bSitSpeedAnimationOnly, [Hands] fEquipAnimationSpeed)",
                reinterpret_cast<std::uintptr_t>(g_updateAnimationOld) - REX::FModule::GetExecutingModule().GetBaseAddress());
        }

        bool InListedFurniture(RE::PlayerCharacter* a_player, const std::string& a_list)
        {
            auto* process = a_player ? a_player->currentProcess : nullptr;
            auto* middle = process ? process->middleHigh : nullptr;
            if (!middle || a_list.empty()) return false;
            for (const auto* handle : { &middle->currentFurniture, &middle->occupiedFurniture }) {
                const auto ref = handle->get();
                auto* base = ref ? ref->GetObjectReference() : nullptr;
                if (FurnitureHasListedKeyword(base ? base->As<RE::BGSKeywordForm>() : nullptr, a_list)) return true;
            }
            return false;
        }

        bool InArmorFurniture(RE::PlayerCharacter* a_player)
        {
            auto* process = a_player ? a_player->currentProcess : nullptr;
            auto* middle = process ? process->middleHigh : nullptr;
            if (!middle) return false;
            // the way in has the frame as currentFurniture, the way out as occupiedFurniture
            for (const auto* handle : { &middle->currentFurniture, &middle->occupiedFurniture }) {
                const auto ref = handle->get();
                auto* base = ref ? ref->GetObjectReference() : nullptr;
                auto* keywords = base ? base->As<RE::BGSKeywordForm>() : nullptr;
                if (keywords && keywords->HasKeywordID(kFurnitureTypePowerArmor)) return true;
            }
            return false;
        }

        void Release(const char* a_why, bool a_reset)
        {
            auto* timer = RE::BSTimer::GetSingleton();
            const float was = RE::BSTimer::QGlobalTimeMultiplier();
            if (a_reset && timer) timer->SetGlobalTimeMultiplier(1.0f, true);
            g_active = false;
            const double held = std::chrono::duration<double>(Clock::now() - g_since).count();
            REX::INFO("armor speed: {}{} after {:.2f} s: the game's time multiplier {:.2f} -> {:.2f}{}", g_seat ? "the seat's: " : "", a_why, held, was,
                RE::BSTimer::QGlobalTimeMultiplier(), a_reset ? "" : " (left as something else set it)");
        }
    }

    bool Active() { return g_active.load(std::memory_order_relaxed) && !g_seat; }

    void DrawFaster(bool a_on, const char* a_why)
    {
        const float speed = GetSettings().equipAnimationSpeed;
        if (!a_on || speed <= 1.0f) { DrawBack(a_why); return; }
        HookUpdateAnimation(RE::PlayerCharacter::GetSingleton());
        if (!g_updateAnimationOld) return;
        g_drawSince = Clock::now().time_since_epoch().count();
        g_drawSpeed = speed;
        static int s_said = 0;
        if (s_said < 40) {
            ++s_said;
            REX::INFO("hands: {}: the player's animation x{:.2f} till the draw's done ([Hands] fEquipAnimationSpeed)", a_why, speed);
        }
    }

    namespace
    {
        std::atomic<bool> g_way{ false };
        std::atomic<std::int64_t> g_wayStart{ 0 }, g_wayEnd{ 0 };
        std::atomic<std::int64_t> g_heldSince{ 0 }, g_holdFade{ 0 };
        bool g_holdLatched = false;
        std::atomic<float> g_lastHold{ -1 };
        constexpr double kHoldWaitSeconds = 1.5;   // a hold's fade with no way out by then (the armor won't let you out here) comes back
        std::int64_t Now() { return Clock::now().time_since_epoch().count(); }
        double Seconds(std::int64_t a_ticks) { return std::chrono::duration<double>(Clock::duration(a_ticks)).count(); }

        float ArmorFadeAlpha()
        {
            const float fade = GetSettings().powerArmorFadeSeconds;
            if (fade <= 0) return 0;
            const auto now = Now();
            if (g_way) return static_cast<float>(std::clamp(Seconds(now - g_wayStart) / fade, 0.0, 1.0));
            if (const auto hold = g_holdFade.load(); hold != 0) return static_cast<float>(std::clamp(Seconds(now - hold) / fade, 0.0, 1.0));
            const auto end = g_wayEnd.load();
            if (end == 0) return 0;
            // black a moment longer while the view lets go and settles where the body now is
            const double after = Seconds(now - end) - fade * 0.5;
            return after < 0 ? 1.0f : static_cast<float>(std::clamp(1.0 - after / fade, 0.0, 1.0));
        }
    }

    float FadeAlpha()
    {
        const float seat = SeatFadeAlpha();
        const float armor = ArmorFadeAlpha();
        float skip = 0;
        if (g_skipBlack.load()) skip = 1;
        else if (const auto end = g_skipEnd.load(); end != 0 && GetSettings().skipFurnitureFade > 0)
            skip = static_cast<float>(std::clamp(1.0 - Seconds(Now() - end) / GetSettings().skipFurnitureFade, 0.0, 1.0));
        return std::max({ seat, armor, skip });
    }

    void UpdateSkip()
    {
        const auto& s = GetSettings();
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (s.skipFurnitureSpeed <= 1.0f && !g_skipOn) return;
        const bool in = s.skipFurnitureSpeed > 1.0f && InListedFurniture(player, s.skipFurnitureKeywords);
        if (in && !g_skipOn && !g_skipCapped) {
            HookUpdateAnimation(player);
            if (!g_updateAnimationOld) return;
            g_skipOn = true;
            g_skipSince = Clock::now();
            g_skipSpeed = s.skipFurnitureSpeed;
            g_skipBlack = s.skipFurnitureFade > 0;
            g_skipEnd = 0;
            REX::INFO("armor speed: into furniture on sSkipFurnitureKeywords: the player's animation x{:.0f}{} ([Camera] fSkipFurnitureSpeed)", s.skipFurnitureSpeed,
                g_skipBlack ? ", the view black" : "");
        } else if (g_skipOn) {
            const double held = std::chrono::duration<double>(Clock::now() - g_skipSince).count();
            // the Pip-Boy the pickup opens shows at once; the rest of the furniture plays on behind it
            auto* const ui = RE::UI::GetSingleton();
            if (g_skipBlack && ui && ui->GetMenuOpen("PipboyMenu")) {
                g_skipBlack = false;
                g_skipEnd = Now();
                REX::INFO("armor speed: the Pip-Boy opened {:.2f} s into the skipped furniture: the view back", held);
            }
            if (!in || held > kSkipMaxSeconds) {
                g_skipCapped = in;
                g_skipOn = false;
                g_skipSpeed = 1.0f;
                if (g_skipBlack.exchange(false)) g_skipEnd = Now();
                REX::INFO("armor speed: the skipped furniture's animation back to x1 after {:.2f} s: {}", held, in ? "the time limit" : "out of the furniture");
            }
        }
        if (!in) g_skipCapped = false;
    }

    void NoteActivateHeld(bool a_held)
    {
        if (const auto since = g_heldSince.load(); !a_held && since != 0) {
            g_lastHold = static_cast<float>(Seconds(Now() - since));
            g_heldSince = 0;
        } else if (a_held && since == 0) {
            g_lastHold = -1;
            g_heldSince = Now();
        }
    }

    void Update(const RE::PlayerCamera* a_cam)
    {
        UpdateSkip();
        const float speed = GetSettings().powerArmorTransitionSpeed;
        const float seatSpeed = GetSettings().sitTransitionSpeed;
        const bool seatWayAny = GetSettings().fadeIntoSitting && seatSpeed > 1.0f && SeatWayInBlack();
        const bool animationOnly = GetSettings().sitSpeedAnimationOnly;
        if (animationOnly || g_animationOn) {
            if (animationOnly && seatWayAny) HookUpdateAnimation(RE::PlayerCharacter::GetSingleton());
            const bool want = animationOnly && seatWayAny && g_updateAnimationOld && !g_animationCapped;
            if (want && !g_animationOn) {
                g_animationOn = true;
                g_animationSince = Clock::now();
                g_animationSeen = false;
                g_animationSpeed = seatSpeed;
                REX::INFO("armor speed: into or out of a seat in the black: the player's animation x{:.2f}, the game's clock as it was ([Camera] fSitTransitionSpeed, bSitSpeedAnimationOnly)", seatSpeed);
            } else if (g_animationOn && (!want || std::chrono::duration<double>(Clock::now() - g_animationSince).count() > kSeatMaxSeconds)) {
                const bool capped = want;
                g_animationOn = false;
                g_animationSpeed = 1.0f;
                g_animationCapped = capped;
                REX::INFO("armor speed: the seat's animation back to x1 after {:.2f} s: {}", std::chrono::duration<double>(Clock::now() - g_animationSince).count(),
                    capped ? "the time limit" : "the way into or out of the seat is out of the black");
            }
        }
        if (!seatWayAny) g_animationCapped = false;
        const bool seatWay = seatWayAny && !animationOnly;
        const bool furniture = a_cam && a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFurniture;
        if (GetSettings().powerArmorFadeSeconds > 0) {
            const bool way = furniture && InArmorFurniture(RE::PlayerCharacter::GetSingleton());
            const float holdFor = GetSettings().powerArmorFadeHold;
            const auto since = g_heldSince.load();
            if (since == 0) g_holdLatched = false;
            if (holdFor > 0 && !g_way && !g_holdLatched && since != 0 && Seconds(Now() - since) >= holdFor) {
                g_holdFade = Now();
                g_holdLatched = true;
                REX::INFO("armor speed: Activate held {:.2f} s in power armor: fading to black ([Camera] fPowerArmorFadeHoldSeconds)", holdFor);
            }
            // released before the game's own exit hold (fPowerArmorExitDelay), no way out comes, so fade back at once
            static RE::Setting* const s_exitDelay = RE::GetINISetting("fPowerArmorExitDelay:Controls");
            const float exitDelay = s_exitDelay && s_exitDelay->GetType() == RE::Setting::SETTING_TYPE::kFloat ? s_exitDelay->GetFloat() : 0.4f;
            const float lastHold = g_lastHold.load();
            const bool short_ = since == 0 && lastHold >= 0 && lastHold < exitDelay;
            if (const auto hold = g_holdFade.load(); hold != 0 && !way && !g_way && (short_ || Seconds(Now() - hold) > kHoldWaitSeconds)) {
                g_holdFade = 0;
                g_wayEnd = Now();
                REX::INFO("armor speed: {}: fading back in ([Camera] fPowerArmorFadeHoldSeconds)",
                    short_ ? std::format("let go after {:.2f} s, before the game's {:.2f} s hold", lastHold, exitDelay) : std::string("no way out 1.5 s after the hold"));
            }
            if (way != g_way) {
                if (way) g_wayStart = g_holdFade != 0 ? g_holdFade.load() : Now();   // the hold's fade carries on
                else g_wayEnd = Now();
                g_holdFade = 0;
                g_way = way;
                REX::INFO("armor speed: the way {} ([Camera] fPowerArmorFadeSeconds)", way ? "into or out of power armor starts: fading to black" : "is over: fading back in");
            }
        }
        if (g_active) {
            if (std::abs(RE::BSTimer::QGlobalTimeMultiplier() - g_set) > 0.001f || std::abs(RE::BSTimer::QGlobalTimeMultiplierTarget() - g_set) > 0.001f)
                Release("the multiplier changed by something else", false);
            else if (g_seat ? !seatWay : !furniture)
                Release(g_seat ? "the way into or out of the seat is out of the black" : "camera state 9 over", true);
            else if (std::chrono::duration<double>(Clock::now() - g_since).count() > (g_seat ? kSeatMaxSeconds : kMaxSeconds)) {
                Release("the time limit", true);
                g_capped = true;
            }
            return;
        }
        if (!furniture && !seatWay) g_capped = false;
        if (g_capped || !(seatWay || (speed > 1.0f && furniture))) return;
        if (std::abs(RE::BSTimer::QGlobalTimeMultiplier() - 1.0f) > 0.001f || std::abs(RE::BSTimer::QGlobalTimeMultiplierTarget() - 1.0f) > 0.001f) {
            static bool s_said = false;
            if (!s_said) REX::INFO("armor speed: {} with the game's time multiplier at {:.2f} (target {:.2f}), not 1: left alone", seatWay ? "a seat's way" : "camera state 9",
                RE::BSTimer::QGlobalTimeMultiplier(), RE::BSTimer::QGlobalTimeMultiplierTarget());
            s_said = true;
            return;
        }
        const bool armor = speed > 1.0f && furniture && InArmorFurniture(RE::PlayerCharacter::GetSingleton());
        if (!armor && !seatWay) return;
        auto* timer = RE::BSTimer::GetSingleton();
        if (!timer) return;
        const float to = armor ? speed : seatSpeed;
        timer->SetGlobalTimeMultiplier(to, true);
        g_set = to;
        g_seat = !armor;
        g_since = Clock::now();
        g_active = true;
        REX::INFO("armor speed: {}, the game's time multiplier 1 -> {:.2f} ([Camera] {})", armor ? "into or out of power armor" : "into or out of a seat in the black",
            RE::BSTimer::QGlobalTimeMultiplier(), armor ? "fPowerArmorTransitionSpeed" : "fSitTransitionSpeed");
    }
}
