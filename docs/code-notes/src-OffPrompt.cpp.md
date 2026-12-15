# Comments from src/OffPrompt.cpp

Every comment taken out of `src/OffPrompt.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "OffPrompt.h"`:

OffPrompt.cpp - [Activate] bBothPrompts. Hands.cpp casts the other hand's line on each of the game's picks, before sHand's, and keeps
what it meets; this reads its name and the game's verb for it on the game's thread, Menu.cpp draws them into its picture, and the
prompt hangs on that hand. Input.cpp gives that hand's lower button to it while it shows.
[Activate] bCardPrompt: the game's own prompt as a card of the same kind, on the hand with the game's pick: what the game's pick
meets, read the same way, shown while the HUD shows its rollover for it (HandHud.cpp ReadRollover), and the HUD's rollover piece left
undrawn meanwhile. The game's Activate stays the game's.

**Line 39**, after `std::uint32_t     handle = 0;`: the reference line is for

**Line 44**, after `bool              same = false;`: [Activate] bBothPromptsSameCard: the other hand's card is the game's

**Line 45**, after `const char*       key;`: its setting, for the logs

**Line 46**, after `const char*       what;`: whose, for the logs

**Line 52**, before `struct Shown`:

[Activate] bCardPrompt: the HUD's rollover and the glyphs of the controls that press the pad's A and X, as the UI thread last
read them.

**Line 59**, after `bool              bench = false;`: [Activate] bCardBenches: the pick's on a workbench, its loot list's buttons the card's

**Line 73**, before `glyphs::Glyph OtherGlyph(const Settings& a_s) { return prompts::AImage(a_s.gunHand == 1 ? 0 : 1); }`:

The other hand's A control's glyph, as the controllers in your hands have it: X on Touch's left, the d-pad's down on the Frame's.

**Line 88**, before `std::string Word(std::string a_key)`:

A button's ButtonText, the translation key ("$PLAY", "$QuickContainerTransfer"), as the word: "Play", "Transfer".

**Line 98**, before `std::string PlayWord(const Shown* a_shown)`:

The game's card's second button, while a control presses X: the HUD's Play while it shows it, or a workbench's Transfer
([Activate] bCardBenches, the loot list's X); else empty.

**Line 108**, before `std::atomic<std::uint64_t> g_bench{ 0 };`:

[Activate] bCardBenches: whether a reference is a workbench (furniture with workbench data: weapons, armor, chemistry, power
armor, cooking, robot), asked on the game's thread and kept for the last one asked as handle << 1 | bench. False till known.

**Line 136**, before `void Read(Card& a_card, std::uint32_t a_handle, glyphs::Glyph a_glyph, const Shown* a_shown)`:

On the game's thread: the reference's name and the game's activate text for it ("Search\nDesk" or "Search"). a_shown: the
game's card's, what the HUD's rollover had, logged beside and taken when the game's text has nothing.

**Line 149**, before `const char* full = ref->GetDisplayFullName();`:

The game's text is the name, then the verb, then any more on lines of their own (obf1: "The locked wall
terminal\nUnlock\n[Novice]"): the name over the button, the rest beside it on one line.

**Line 166**, before `if (a_shown && a_shown->rollover.warned) {`:

[Activate] bCardWarnColour: the HUD shows the name red (a lock beyond the player, someone else's things); the card the same.

**Line 195**, before `bool SameCard(const Settings& a_s, std::uint32_t a_handle)`:

[Activate] bBothPromptsSameCard: the other hand's line on what the game's card is up for, with its second line by X (a workbench's
Transfer, a holotape's Play): the other hand's card is the game's, and not up as its own, so its lower button goes to the game,
whose X that is wherever it's pressed. True while it is.

**Line 225**, before `void Ask(Card& a_card, std::uint32_t a_handle, glyphs::Glyph a_glyph, std::optional<Shown> a_shown)`:

Read again as it changes, and twice a second while it stays (a container emptied, a door opened, changes the verb).

**Line 245**, before `void UpdateGame(const Settings& a_s)`:

[Activate] bCardPrompt, once a frame: the game's pick's find, shown while the HUD's rollover shows it.

**Line 258**, before `const auto glyph = [](std::string_view a_pad) {`:

The controls that press the pad's A (the game's Activate, on whichever hand has the pick) and X (Play), as
the hints show them; none where nothing presses it.

**Line 274**, before `shown.bench = shown.read && r.loot && a_s.pickCardBenches && Bench(handle);`:

[Activate] bCardBenches: at a workbench the game shows the loot list, its own buttons Craft and Transfer, which the HUD's
target piece hung at the pick's point, in the bench (the user's F10 of 2026-11-22 12:29); the card takes it, as FO4VR puts
its prompt on the controller. Without bCardPrompt, only there.

**Line 292**, before `if (s.pickBothNotInWorkshop && workshop::InMode()) { Clear(g_other, "workshop mode ([Activate] bBothPromptsNotInWorkshop)"); return; }`:

[Activate] bBothPromptsNotInWorkshop: nothing there can be activated, and that button is the workshop's. The piece held to place
is what the game's pick meets, wherever the hand points, so a bed's ghost had "(X) Sleep" over the left hand (wbz6).

**Line 346**, before `if (side == gun)`:

On the gun hand, where the HUD's rollover hung ([HandHud.Info] sMount: clear of the ammo count); on the other, where the
other hand's card hangs, so it doesn't jump as the pick goes from one to the other.
Only a piece on a hand: [HandHud.Loot] has the rollover too, but hangs it at the container (sOn=target), and its mount
put on the hand sent the card out of sight (run crd2).
