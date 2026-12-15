# Comments from src/GunPalette.cpp

Every comment taken out of `src/GunPalette.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 34**, after `constexpr auto  kWatchEvery = std::chrono::milliseconds(200);`: how often the game's side looks again at what's carried

**Line 36**, before `struct OnPanelMetres { float x = 0, y = 0, z = 0; };`:

A point on the palette in metres from its middle: across, up and in front.

**Line 38**, after `constexpr auto kSpeedOver = std::chrono::milliseconds(40);`: the fingertip's speed is its move over this long: a pose repeated

**Line 39**, before `constexpr std::size_t kSpeedSamples = 32;`:

between updates reads no slower, the tracking's jitter no faster

**Line 50**, after `std::vector<ButtonNow>  g_buttons;`: the game's side's latest: those that show for the gun drawn now

**Line 51**, after `std::chrono::steady_clock::time_point g_watchedAt{};`: when the game's side last looked: older than kStale, none show

**Line 60**, before `struct TipSample { OnPanelMetres at; std::chrono::steady_clock::time_point when; };`:

The fingertip on the palette at its last updates, oldest first, for its speed; cleared when it's off the palette or it's down.

**Line 64**, before `std::mutex                g_sourcesMutex;`:

---- [GunPalette] bStickMenu's state: under g_mutex but the sources and the ready flag ----

**Line 67**, after `GunActions                g_actions;`: the gun drawn now's, each side from its g_actionsFrom

**Line 71**, after `bool                      g_stickOpen = false;`: the grip held past the hold

**Line 72**, after `bool                      g_stickShown = false;`: up as the stick menu, not the buttons

**Line 78**, before `int GunHand() { return std::clamp(GetSettings().gunHand, 0, 1); }`:

The gun's hand has it; the other pokes.

**Line 82**, before `bool PoseFrom(const Frame& a_frame, int a_count, ui::PanelPose& a_pose)`:

On the gun hand by sMount, as [HandHud]'s sMount has it, given for the right hand and mirrored on the left.

**Line 95**, before `bool StickPoseFrom(const Frame& a_frame, ui::PanelPose& a_pose)`:

The stick menu: a square fStickMenuMetres across at sStickMenuMount, left of the gun hand as the buttons' column is, but out
past the hand (in lps1 sMount's place had the hand over its right side).

**Line 124**, before `std::string         g_listOf;    // the sButtons g_list was read from`:

---- The game's side ----

**Line 126**, after `std::string         g_listOf;`: the sButtons g_list was read from

**Line 166**, before `void Use(std::uint32_t a_item, std::string a_label)`:

The item used, on the game's thread, as the Pip-Boy uses an aid item: the mod's own script then does the rest (Loads of Ammo's
zoom puts its next zoom's mod on the gun and gives the item back).

**Line 179**, before `const bool answered = manager->EquipObject(player, instance, 0, 1, nullptr, false, false, true, false, false);`:

Not applied at once, so its answer isn't whether it was used (Quick.cpp's Use: a Stimpak answered false and was used).

**Line 187**, before `void AskActions(std::uint32_t a_gun)`:

The gun's actions, on the game's thread: each side from the first source, in the order they came, that has one there. Kept
while the stick menu's open, as the gun's equipped again after an action (its 3D rebuilt) and isn't drawn for a moment.

**Line 343**, before `const int count = std::chrono::steady_clock::now() - g_watchedAt < kStale ? static_cast<int>(g_buttons.size()) : 0;`:

None while the game's side hasn't looked lately: hands aren't being posed (a load, the main menu).

**Line 346**, before `const bool twoHands = s.gunPaletteHideOnTwoHands && hands::WristOnTwoHands(down);`:

[GunPalette] bHideOnTwoHands: not while both hands hold the gun, when the off hand's moves are the gun's (and [Reload] bWorkPump's
stroke).

**Line 350**, before `const bool stick = g_stickOpen && !a_hidden && !panel::Up() && !workshop::InMode() && StickPoseFrom(a_frame, pose);`:

[GunPalette] bStickMenu: while it's open it's up at sStickMenuMount in the buttons' stead, and nothing's poked.

**Line 382**, before `const auto nowAt = std::chrono::steady_clock::now();`:

The fingertip's speed against the palette, which moves with the gun: a hand sweeping past isn't a poke.

**Line 388**, before `while (g_samples.size() > kSpeedSamples || (g_samples.size() > 2 && nowAt - g_samples[1].when >= kSpeedOver)) g_samples.pop_front();`:

The oldest sample still within kSpeedOver, or the newest before it when none is: the move from there to here.

**Line 402**, before `const bool gripped = (a_frame.hand[PokingHand()].buttons & kGrip) != 0;`:

Not a press while that hand is about something else: its grip held (taking the gun in both hands, a grab, a slide), or a
magazine or round in it (bringing one up past the gun); nor one faster than fPokeMostMetresPerSecond. Not reload::OwnsOffHand,
which is also a hand just at a slide or the pouch, so a poke near the receiver could be lost. The poke is spent as a press
would be: the fingertip goes back out before it can press.

**Line 431**, before `ui::Rect BuildStick(float a_x, float a_y, float a_w, float a_h)`:

The stick menu: a cross of its four sides round the middle, the one the stick leans to lit.

**Line 462**, before `const ImVec2 mid{ a_x + side * 0.5f, a_y + side * 0.5f };`:

The middle: a ring, with a dot towards the side the stick leans to.

**Line 489**, before `const float aspect = s.gunPaletteRowMetres * static_cast<float>(count) / s.gunPaletteWidth;`:

Its shape is the panel's: a row a button, fRowMetres high, fWidth wide.

**Line 498**, after `if (look.glass) dl->AddRectFilled({ a_x, a_y }, { a_x + w, a_y + h }, look.glass, round + pad);`: [Quick] bHudStyleOneGlass
