# Comments from src/Keyboard.cpp

Every comment taken out of `src/Keyboard.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 17**, before `struct TextRequest`:

The request, as BSPCVirtualKeyboardDevice's show (vtable slot 6, 0x141677000) reads it: the text there now at +0 (Steam's
pchExistingText), the callback for Done at +8, the one for a close at +0x18, their first argument at +0x20, the length limit
at +0x28 (unCharMax). Flat's Steam handler (0x1411c4440) calls done(user, text) when the text was submitted, and
cancel(nullptr, nullptr) when it wasn't. The user data is the menu that asked. The weapon bench's (ExamineMenu, built at
0x140a5ee99, measured in kbd1): done 0x140a5fd00 keeps the text in the menu (+0x5f1) and flags it (+0x5ec) for the menu to
take; cancel 0x140a5fd60 does nothing without its menu, and with it calls the movie's CancelVirtualKeyboardNameEdit with the
old name (the edit over, the name as it was). SPECIALMenu's (the character's name, built at 0x140afe38d): done 0x140afe5d0,
cancel 0x140afe5f0, the same way.

**Line 42**, after `std::string menu;`: the open menu that asked (its IMenu is user)

**Line 47**, after `std::atomic<bool> g_own{ false };`: [Input] bOwnKeyboard: the one up is NGVR's (Menu.cpp), not the headset's

**Line 49**, before `std::mutex        g_rawLock;`:

[Input] bOwnKeyboard: the controllers as they were before the hold, for NGVR's keyboard, which the laser and trigger type on: the
newest frame's, which SetLatestFrame numbers only after the hold (kbo1: a frame's own number never matched, no key pressed).

**Line 55**, before `menus::MenuRef OpenMenuOf(const void* a_user)`:

The open menu whose IMenu is a_user, held; none for none.

**Line 70**, before `void Give(const Asked& a_asked, int a_result, const std::string& a_text)`:

On the UI's thread (F4SE's UI tasks, where the menus' movies are called): the answer given to the menu that asked, if it's
still the one open.

**Line 80**, before `const bool bench = reinterpret_cast<std::uintptr_t>(a_asked.done) == REL::Offset{ 0xa5fd00 }.address();`:

The bench's done only keeps the text and flags it; the menu's next frame (AdvanceMovie, 0x140a5e23f) ends the edit with
the movie's AbortTextEditing, and the edit's end renames only when the movie's name field holds a new name
(ExamineMenu.swf's enteringText setter, SetName with the field's text; the SetName handler at 0x140a5ec34 renames
with it). Nothing typed there, so the field gets the text first, through the movie's own onVirtualKeyboardResult,
as FO4VR's bench does (Fallout4VR.exe 0x140b38683, then AbortTextEditing at 0x140b386da). kbd1: without this, Done
left the old name. A laser over another row as the keyboard goes doesn't take the name away: the bench's AdvanceMovie
ends the edit before its movie handles the mouse queued meanwhile (exr9 still, exr10 moving: the edited rifle renamed,
then the row under the laser selected).

**Line 99**, before `const auto cancel = reinterpret_cast<std::uintptr_t>(a_asked.cancel);`:

Closed without Done. The weapon bench's and SPECIALMenu's cancels end the name edit with the old name only when they're
given their menu; flat's Steam handler gives them none (a Steam Deck's closed keyboard leaves the edit open). Any other
asker's, as flat's handler calls it.

**Line 111**, before `static REL::Relocation<std::byte* (*)()> s_steam{ REL::Offset{ 0x11c3f70 } };`:

The function asks Steam only while the BSSteamSystemUtility (its getter 0x1411c3f70) has byte +0x1f8 set: what
ISteamUtils010::IsSteamRunningOnSteamDeck answered as it started (0x1411c45f4; "Steam Deck found!").

**Line 133**, after `menu::OpenKeys(description, text, a_request->limit);`: [Input] bOwnKeyboard

**Line 168**, before `const float escape = GetSettings().keyboardGripsClose;`:

[Input] fKeyboardGripsClose: both grips held this long while the keyboard is up take it down, as a close: the way out if the
runtime never says it went.
