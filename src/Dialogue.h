#pragma once
// Dialogue.h - [UI] bDialogueChoicesStay: a conversation's choices stay up while you look away from the one speaking.

namespace ngvr::dialogue
{
    void Install();   // at game data ready: the hook goes in whatever the setting, and reads it each time the game asks
}
