#pragma once
// Subtitles.h - the game's subtitles in VR: turned on or off over the game's own settings, drawn by NGVR on a panel of its own below
// your view as FO4VR hangs them, with a SKIP prompt under a line the right A can skip, and logged.
#include "Headset.h"
#include "Prompts.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>

namespace ngvr::subtitles
{
    void OnGameData();   // [Subtitles] iDialogue and iGeneral over the game's bDialogueSubtitles and bGeneralSubtitles
    void Install();      // at plugin load: HUDMenu's AdvanceMovie hooked, for bOwn and bLog (each read as it runs)
    void Update();       // once a frame, on the render thread

    // [Subtitles] bOwn: the line the HUD shows now, as the game has it, for NGVR's panel.
    struct Line
    {
        std::string      speaker;   // empty for the player's own line
        std::string      text;
        float            alpha = 0;   // the HUD's fade
        bool             skip = false;   // a press of the pad's A skips it (SubtitlesLogic.h Skippable), and bSkipPrompt
        prompts::PadMark mark;           // the control that presses the pad's A here
        std::string      skipLabel;      // sSkipLabel, translated
        std::uint64_t    serial = 0;     // changes as any of the above does
    };
    bool Current(Line& a_out);   // any thread: false while there's no line to show
    // Any thread: a conversation is open (MenuTopicManager +0x4C), and a_linePlays whether a line is being spoken, not the choices up
    // (+0x4E 0), so the game's skip (the pad's A) skips it rather than picking the bottom choice.
    bool InConversation(bool& a_linePlays);

    // The panel's place this frame: sMount in the lagging upright frame at the eyes. a_width and a_height in metres.
    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out);
}
