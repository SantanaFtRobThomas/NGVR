# Comments from src/Dialogue.cpp

Every comment taken out of `src/Dialogue.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Dialogue.h"`:

Dialogue.cpp - [UI] bDialogueChoicesStay: a conversation's choices stay up while you look away from the one speaking.

Flat, the game takes the choices away whenever the crosshair leaves the speaker. Its conversation update (0x140baf9c0, Address
Library 2227151) works out each frame whether the player faces the speaker: the camera in its dialogue state (PlayerCamera::
QCameraEquals(kDialogue), ID 2248421, called at +0x679), or the crosshair on the speaker, or the speaker's own flag; and no menu
such as the Pip-Boy open. Facing, it shows the choices (0x141084000) once fAIDelayShowDialogueMenuonFocus has passed; not facing,
it hides them (0x141084110) that frame, and tells DialogueMenu (DialogueLookingAtSpeaker, 0x141083cc0, ID 2249660, at +0x7a0)
as it changes. Before it shows them it asks for the dialogue camera again (+0x891), or the speaker in sight. In VR the crosshair
goes where the head does, so a glance round the room emptied the panel (the user's F10s, 2026-11-19 12:56).

With this on, both questions are answered as the third person's dialogue camera answers them, so the update sees a player who
always faces the speaker, as flat third person's conversations are. The choices stay as they open; a menu over them still hides
them; walking away ends the conversation as the game does (run dlg1e). The looking event was hooked first (dlg1d): it kept
DialogueMenu's flag but not the choices, which the update hid itself.

**Line 30**, after `constexpr std::uint32_t kDialogueState = 0xC;`: RE::CameraState::kDialogue

**Line 36**, before `using Clock = std::chrono::steady_clock;`:

Logged at most every 10 s.
