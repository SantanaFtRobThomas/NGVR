#include "ArmorSpeed.h"

#include "Config.h"

#include <atomic>
#include <chrono>

// [Camera] fPowerArmorTransitionSpeed. The way into and out of power armor is the player's furniture animation, played in camera
// state 9 (furniture): 3.1 s in and 3.0 s out in the harness from the press (pxs0, pxs2, pat1), 8.4 s and 3.4 s in the user's log with
// the walk up. Speeding only the player's animation (TESObjectREFR::UpdateAnimation's delta, pat4 and pat8) left both at 3.1 s and
// 3.0 s, so it's not the player's clock that times them. The game's whole clock does: at 8 (sgtm 8, pxs1, pxs3) they took 0.74 s and
// 1.05 s. So while it lasts the game's time multiplier (BSTimer::SetGlobalTimeMultiplier, what sgtm sets) is this, and the same game
// time passes as ever, in less of yours: the world runs fast for that moment. It starts only when the camera's in state 9 in a power
// armor frame (its base has the keyword FurnitureTypePowerArmor, Fallout4.esm 0x3430B, on 52 FURN records; chairs and benches don't),
// being entered or occupied, and only with the multiplier and its target both at 1, so never in VATS or another slow time. It ends,
// back to 1, when the state does, after fMaxSeconds of real time whatever happens, or if anything else changed the multiplier meanwhile
// (then it's left as that set it).
namespace ngvr::armorspeed
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        std::atomic<bool> g_active{ false };
        Clock::time_point g_since{};
        float g_set = 1.0f;
        constexpr RE::TESFormID kFurnitureTypePowerArmor = 0x3430B;
        constexpr double kMaxSeconds = 2.5;

        bool InArmorFurniture(RE::PlayerCharacter* a_player)
        {
            auto* process = a_player ? a_player->currentProcess : nullptr;
            auto* middle = process ? process->middleHigh : nullptr;
            if (!middle) return false;
            // The way in has the frame as the furniture being entered (currentFurniture), the way out as the one occupied.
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
            REX::INFO("armor speed: {} after {:.2f} s: the game's time multiplier {:.2f} -> {:.2f}{}", a_why, held, was,
                RE::BSTimer::QGlobalTimeMultiplier(), a_reset ? "" : " (left as something else set it)");
        }
    }

    bool Active() { return g_active.load(std::memory_order_relaxed); }

    void Update(const RE::PlayerCamera* a_cam)
    {
        const float speed = GetSettings().powerArmorTransitionSpeed;
        const bool furniture = a_cam && a_cam->currentState && a_cam->currentState->id.get() == RE::CameraState::kFurniture;
        if (g_active) {
            if (std::abs(RE::BSTimer::QGlobalTimeMultiplier() - g_set) > 0.001f || std::abs(RE::BSTimer::QGlobalTimeMultiplierTarget() - g_set) > 0.001f)
                Release("the multiplier changed by something else", false);
            else if (!furniture)
                Release("camera state 9 over", true);
            else if (std::chrono::duration<double>(Clock::now() - g_since).count() > kMaxSeconds)
                Release("the time limit", true);
            return;
        }
        if (speed <= 1.0f || !furniture) return;
        if (std::abs(RE::BSTimer::QGlobalTimeMultiplier() - 1.0f) > 0.001f || std::abs(RE::BSTimer::QGlobalTimeMultiplierTarget() - 1.0f) > 0.001f) {
            static bool s_said = false;
            if (!s_said) REX::INFO("armor speed: camera state 9 with the game's time multiplier at {:.2f} (target {:.2f}), not 1: left alone",
                RE::BSTimer::QGlobalTimeMultiplier(), RE::BSTimer::QGlobalTimeMultiplierTarget());
            s_said = true;
            return;
        }
        if (!InArmorFurniture(RE::PlayerCharacter::GetSingleton())) return;
        auto* timer = RE::BSTimer::GetSingleton();
        if (!timer) return;
        timer->SetGlobalTimeMultiplier(speed, true);
        g_set = speed;
        g_since = Clock::now();
        g_active = true;
        REX::INFO("armor speed: into or out of power armor, the game's time multiplier 1 -> {:.2f} ([Camera] fPowerArmorTransitionSpeed)",
            RE::BSTimer::QGlobalTimeMultiplier());
    }
}
