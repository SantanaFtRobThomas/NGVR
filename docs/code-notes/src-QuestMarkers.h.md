# Comments from src/QuestMarkers.h

Every comment taken out of `src/QuestMarkers.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

QuestMarkers.h - quest markers in the world ([QuestMarkers]): each eye draws a marker along the line to each of the game's floating
markers' targets, NVVR's way, and the HUD's flat ones are left out.

**Line 15**, before `void Install();`:

At game data, with a headset: hooks the HUD markers' update where it places each floating marker (1.11.240 only).

**Line 17**, before `void Update();`:

Game thread, each frame: [QuestMarkers] bPlayerMarker, the marker you set on the map, which the HUD never floats, from the player.

**Line 19**, before `void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);`:

Render thread, each eye, after the overlay: the markers, on top of everything as the HUD's are.

**Line 22**, before `struct Label`:

[QuestMarkers] bPlayerMarkerLabel: the name and distance under the marker you set on the map; bQuestLabels: under the quest
marker you look at, its target's name. One at a time, the looked-at quest marker's first. Menu.cpp draws the text into its
picture and hangs it where LabelPose says.

**Line 29**, after `std::uint64_t key = 0;`: the marker it's under

**Line 31**, before `bool CurrentLabel(Label& a_out);`:

Any thread: the label while the marker's drawn and the setting's on.

**Line 33**, before `bool LabelPose(const Frame& a_frame, float a_aspect, float a_lines, ui::PanelPose& a_out);`:

Render thread: the label's panel under the marker as a_frame's head sees it, a_aspect (its picture's width over its height)
times as wide as high, a_lines of its name's text high. False while it isn't drawn.
