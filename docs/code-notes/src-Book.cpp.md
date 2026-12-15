# Comments from src/Book.cpp

Every comment taken out of `src/Book.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 20**, after `constexpr std::ptrdiff_t kModel = 0x118;`: BookMenu's model, an NiAVObject (0x141034b50 sets it, the destructor 0x141033085 lets it go)

**Line 29**, after `RE::NiPointer<RE::NiAVObject> g_copy, g_from;`: the copy in the world and the menu's own it follows

**Line 31**, after `hands::Xform                  g_place;`: the copy's root in the world, set as the menu opened

**Line 37**, after `std::atomic<bool>             g_failed{ false };`: the world's cull never reached the copy: the menu's own back

**Line 38**, before `std::atomic<bool>             g_noteChecked{ false };`:

[Book] bNoteOnPanel: a note's text is the menu's movie, which its renderer (Interface3D, "BookMenu", made at 0x141034d1a)
draws into render target 19 (1024 square, in the right eye's pass only, nta7's bind trace) and onto the model's page ("Base Page1:0", matched as
"Base Page1" at 0x141034d74) only where it draws the model itself, into each eye's picture: the copy in the world was blank
paper (cbn1). Pointing the renderer at the copy instead (mode 1 with the copy as its world root, as a terminal's monitor
has it) drew no page at all, even at the terminal's offscreen size 0 (cbn5, cbo1, cbo6). The menu's own model with the world
drawn behind it had the text in the right eye only (cbo8; nor with target 64 kept, cbp2, or bInterfaceLayersOnce 0, cbp1).
So a note is left to the game: its frozen picture on the panel, the text in both eyes (cbn4). A magazine has the page too
(cbq2, a comic in BookMenu), but its cover is the model's own and the copy shows it (zbk2): told apart by its featured item
message, which all 120 of Fallout4.esm's magazines have and none of its 207 other books.

**Line 49**, before `bool                          g_pageRead = false, g_pageOk = false;`:

[Book] bNoteText: the note's copy in the world too, and its text, the menu's movie, laid on the copy's page in each eye, as FO4VR
shows a note's text on a panel in the world (its BookMenu at fBookMenuX, Y and Z:VRUI over WSBookMenuModel). The page's corners
in its own shape's space, read once from its points and texture coordinates, and the part of the texture it spans; then each
update its corners in the world, for the Present thread.

**Line 61**, before `std::atomic<bool>             g_ui{ false };`:

[Book] bNoteOnUi: the note on the panel. The page's texture (the paper), held while it's up; its shape's width over its height.

**Line 67**, before `bool ReadPage(RE::NiAVObject* a_page)`:

The page's four corners as its texture has them: the points nearest the corners of the span of its texture coordinates.

**Line 110**, before `const RE::TESObjectBOOK* MenuBook()`:

The book BookMenu shows: its menu's setup reads its art at +0x188 (0x141034b94) and its text offsets at +0x180 (0x141034dd4).

**Line 116**, before `RE::NiAVObject* FindPage(RE::NiAVObject* a_root, const RE::BSFixedString& a_prefix)`:

The first shape under a_root whose name starts with a_prefix, any case: as the renderer's visitor matches its screen shape
(0x140a3be99, a compare of the prefix's length). The note's isn't named "Base Page1" itself (cbn8: no such object).

**Line 134**, before `void Match(const RE::NiAVObject* a_from, RE::NiAVObject* a_to, bool a_root = false)`:

The menu's tree's transforms and hidden flags onto the copy's, node for node (the copy is its clone), and the fade nodes' fades:
as [Lockpick] bWorld's copies, which the world never brought up from fade 0 otherwise. Not the roots' hidden flags.

**Line 183**, before `void Place()`:

Where FO4VR puts its book: fWorldAhead ahead of the eyes along where they face (level) and fWorldDown below them, facing them
as the menu has it face its own camera (the UI scene's +y away and +z up, as the lockpick's scene: lkx9), at fWorldScale.

**Line 234**, before `ID3D11Texture2D* PaperOf(RE::NiAVObject* a_page, std::string& a_said)`:

The texture a shape's material draws as its colour: its lighting shader's diffuse, as the terminal's glass has it (Terminal.cpp).

**Line 254**, before `void NoteOnUiTick(RE::IMenu* a_menu, RE::NiAVObject* a_model)`:

[Book] bNoteOnUi: a note on the panel. The world drawn behind the menu and its model hidden, as with bNoteText, but no copy in
the world: the page's texture and its text drawn on the panel by Stereo.cpp's PipboyScreen. A page that can't be read leaves
the note to the game.

**Line 316**, after `if (g_note && s.bookNoteOnUi) {`: on the panel, or left to the game if its page can't be read

**Line 347**, before `if (NowMs() - g_madeAt > 500) {`:

The world's cull never reaching the copy (its fade node's frame count still 0 half a second on): the menu's own back, with
its frozen picture, so there's always a book.

**Line 357**, before `hands::Xform local = hands::ToXform(model->local);`:

The menu's turn and size in its scene, about the copy's place in the world: the book flies in on the menu's camera, which
isn't the eyes', so its place in the scene isn't taken.

**Line 366**, after `if (g_note) {`: [Book] bNoteText: the page's corners in the world, as the copy's now placed
