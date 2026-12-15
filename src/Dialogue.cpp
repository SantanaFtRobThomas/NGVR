// the conversation's update (id 2227151, 0x140baf9c0) asks QCameraEquals (id 2248421) at +0x679 and +0x891 whether the player faces the speaker
#include "Dialogue.h"

#include "CallSite.h"
#include "Config.h"

#include <chrono>

namespace ngvr::dialogue
{
    namespace
    {
        using CameraIsFn = bool(RE::PlayerCamera*, std::uint32_t);
        REL::THook<CameraIsFn>* g_facing = nullptr;
        REL::THook<CameraIsFn>* g_showing = nullptr;

        constexpr std::uint32_t kDialogueState = 0xC;   // value of RE::CameraState::kDialogue

        bool Answer(REL::THook<CameraIsFn>* a_hook, RE::PlayerCamera* a_camera, std::uint32_t a_state, const char* a_what)
        {
            const bool real = (*a_hook)(a_camera, a_state);
            if (real || a_state != kDialogueState || !GetSettings().dialogueChoicesStay) return real;
            using Clock = std::chrono::steady_clock;
            static Clock::time_point s_said{};
            const auto now = Clock::now();
            if (now - s_said > std::chrono::seconds(10)) {
                s_said = now;
                REX::INFO("dialogue: the conversation's update asks whether the player faces the speaker ({}): yes ([UI] bDialogueChoicesStay)", a_what);
            }
            return true;
        }

        bool HookedFacing(RE::PlayerCamera* a_camera, std::uint32_t a_state) { return Answer(g_facing, a_camera, a_state, "to keep the choices"); }
        bool HookedShowing(RE::PlayerCamera* a_camera, std::uint32_t a_state) { return Answer(g_showing, a_camera, a_state, "to show them"); }
    }

    void Install()
    {
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("dialogue: the conversation's update is only known for 1.11.240; [UI] bDialogueChoicesStay does nothing");
            return;
        }
        const auto update = REL::ID{ 2227151 }.address();
        const auto cameraIs = REL::ID{ 2248421 }.address();
        for (const std::ptrdiff_t at : { 0x679, 0x891 }) {
            if (!callsite::Is(update + at, cameraIs)) {
                REX::WARN("dialogue: the conversation's update doesn't ask for the camera's state where expected (+{:#x} calls {:#x}, not {:#x}); "
                          "[UI] bDialogueChoicesStay does nothing",
                    at, callsite::Target(update + at), cameraIs);
                return;
            }
        }
        static REL::THook<CameraIsFn> facing{ "the conversation's facing the speaker", REL::ID{ 2227151 }, 0x679, &HookedFacing };
        static REL::THook<CameraIsFn> showing{ "the conversation's showing its choices", REL::ID{ 2227151 }, 0x891, &HookedShowing };
        g_facing = &facing;
        g_showing = &showing;
        facing.Init();
        showing.Init();
        const bool ok = facing.Enable() && showing.Enable();
        REX::INFO("dialogue: the conversation's update: {}, the choices {}", ok ? "hooked" : "FAILED",
            GetSettings().dialogueChoicesStay ? "stay when you look away" : "go when you look away, as flat");
    }
}
