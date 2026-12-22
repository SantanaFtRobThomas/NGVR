#include "ControlsLog.h"

#include "Input.h"

namespace ngvr::controlslog
{
    void OnPresent(bool a_tell)
    {
        auto* const manager = RE::BSInputEnableManager::GetSingleton();
        auto* const controls = RE::PlayerControls::GetSingleton();
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!manager || !controls || !player || !player->parentCell) return;
        constexpr std::uint32_t kWatched = 0x4c7;   // movement, looking, activate, fighting, sneaking, jumping
        // the game asks for a forced flag first, then the layers' (0x141668c20)
        const auto forced = manager->forceEnableInputUserEventsFlags.underlying(), byLayers = manager->cachedInputUserEventsFlags.underlying();
        const auto flags = forced | byLayers;
        const bool blocked = controls->blockPlayerInput;
        static std::uint32_t s_flags = kWatched;
        static bool s_blocked = false;
        const bool changed = (flags & kWatched) != s_flags || blocked != s_blocked;
        if (!changed && !a_tell) return;
        s_flags = flags & kWatched;
        s_blocked = blocked;
        std::string holders;
        if ((byLayers & kWatched) != kWatched) {
            RE::BSAutoLock lock(manager->layerLock);
            const auto n = std::min({ manager->layers.size(), manager->debugNames.size(), manager->layerWrappers.size() });
            for (std::uint32_t i = 0; i < n; ++i) {
                const auto* const wrapper = manager->layerWrappers[i].get();
                if (!wrapper || wrapper->refCount <= 1) continue;   // the manager's own hold: a free slot, which the game skips too
                const auto layer = manager->layers[i].inputUserEvents.underlying();
                if ((layer & kWatched) != kWatched) holders += std::format(" {} '{}' {:#x}", i, manager->debugNames[i].c_str(), layer);
            }
        }
        const auto on = [&](std::uint32_t a_bit) { return (flags & a_bit) != 0 ? "on" : "OFF"; };
        std::string stick;
        if (a_tell) {
            const auto peak = input::TakeMovePeak();
            stick = std::format("; the walking stick's furthest push {:.2f}, {:.2f} to the game's pad", peak.raw, peak.pad);
        }
        REX::INFO("controls: the game has walking {}, looking {}, activating {}, fighting {}, sneaking {}, jumping {} (forced on {:#x}, by the layers {:#x}), all input {}{}{}{}", on(1), on(2), on(4), on(0x40), on(0x80), on(0x400),
            forced, byLayers, blocked ? "BLOCKED" : "let through", holders.empty() ? "" : "; layers holding some off:", holders, stick);
    }
}
