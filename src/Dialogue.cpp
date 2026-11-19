// Dialogue.cpp - [UI] bDialogueChoicesStay: a conversation's choices stay up while you look away from the one speaking.
//
// Flat, the game takes the choices away whenever the crosshair leaves the speaker. Its conversation update (0x140baf9c0, Address
// Library 2227151) works out each frame whether the player faces the speaker: the camera in its dialogue state (PlayerCamera::
// QCameraEquals(kDialogue), ID 2248421, called at +0x679), or the crosshair on the speaker, or the speaker's own flag; and no menu
// such as the Pip-Boy open. Facing, it shows the choices (0x141084000) once fAIDelayShowDialogueMenuonFocus has passed; not facing,
// it hides them (0x141084110) that frame, and tells DialogueMenu (DialogueLookingAtSpeaker, 0x141083cc0, ID 2249660, at +0x7a0)
// as it changes. Before it shows them it asks for the dialogue camera again (+0x891), or the speaker in sight. In VR the crosshair
// goes where the head does, so a glance round the room emptied the panel (the user's F10s, 2026-11-19 12:56).
//
// With this on, both questions are answered as the third person's dialogue camera answers them, so the update sees a player who
// always faces the speaker, as flat third person's conversations are. The choices stay as they open; a menu over them still hides
// them; walking away ends the conversation as the game does (run dlg1e). The looking event was hooked first (dlg1d): it kept
// DialogueMenu's flag but not the choices, which the update hid itself.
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

        constexpr std::uint32_t kDialogueState = 0xC;   // RE::CameraState::kDialogue

        bool Answer(REL::THook<CameraIsFn>* a_hook, RE::PlayerCamera* a_camera, std::uint32_t a_state, const char* a_what)
        {
            const bool real = (*a_hook)(a_camera, a_state);
            if (real || a_state != kDialogueState || !GetSettings().dialogueChoicesStay) return real;
            // Logged at most every 10 s.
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
