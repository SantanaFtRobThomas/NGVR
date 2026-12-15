# Comments from src/main.cpp

Every comment taken out of `src/main.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "BenchExit.h"`:

main.cpp - NGVR plugin entry: version data for F4SE, initialisation, and the F4SE message listener.

**Line 76**, before `void ApplyGameSettings()`:

[Game] sGameSettings: the game's own INI settings, as name:Section=value separated by commas. Its first letter says its type.

**Line 101**, before `if (auto* threshold = RE::GetINISetting("fSunUpdateThreshold:Display")) {`:

fSunUpdateThreshold:Display is read once, as the sun's shadow light is first made, into the cosine its turn is compared with
(ID 4784981, -1 till then; the constructor at ID 2319332 sets it from the setting, clamped to 0..90 degrees). That's before
GameDataReady, so the threshold set here never counted: the sun's shadows still stepped each half degree, and with
fSunShadowUpdateTime 0 each step was a jump (the user's play test of 4 December, "they lurch every few seconds": at the
game's timescale 20 the sun turns half a degree in 6 s). The cosine follows the setting.
A threshold of 0 is every frame: a cosine of 2, not 1. The game turns the shadow only when the turn's cosine (a float dot of the two
ways) is below it (0x142250c08: jae past the turn), and that dot rounds to 1 till the sun has turned about 0.015 degrees, so
at 1 the shadows still stepped, a few times a second at timescale 20 (the user's play test of 6 December). Above 1 the turn
takes the branch for a big one, both ways set to the new and no blend: the sun's own way every frame.

**Line 125**, before `void ApplyPipboyEffects()`:

[Pipboy] bScreenEffects. bPipboyDisableFX:Pipboy is read as the screen is drawn (re/text.asm 0x140a3dab8): set, the game renders
image-space effect 72 instead of 66, EFFECT_PIPBOY_SCREEN (ImageSpaceManager::RenderEffect, 2316595). What 72 draws is unidentified.

**Line 137**, before `void ApplyAlwaysActive()`:

[Game] bAlwaysActive. The game's main loop asks GetActiveWindow() each pass (0x140c3152e); when its window isn't the active one and
bAlwaysActive:General (0x142f321b8) is 0, it sleeps 50 ms and goes round again (0x140c3158f), drawing nothing. In VR that leaves
the compositor without frames for as long as the player is tabbed out, and SteamVR's compositor then aborted on its transfer-ring
assert (2026-11-16, 22:42 and 22:53, a backtrace of the stuck game). It's a plain INI setting, not a pref, so the prefs file
doesn't read it and the game never writes it back.

**Line 152**, before `void ApplyAutoAimWindow()`:

[Game] fAutoAimScreenPercent. The auto-aim's pick (0x140da2dd0, ID 2233942) takes the actor nearest the view's middle inside
fAutoAimScreenPercentage (the game setting whose value is at 0x142f19410; its Override, at 0x142f19428, when the pick is asked
for one). The value's only read is in the pick (0x140da2efb; the setting's other references are its registration). The pick has
six callers (IDs 2227564, 2237187 twice, 2237188 twice, and one at 0x140c34f88), not traced. The game's auto-aim actor is the
enemy bar's choice (PlayerAutoAimActorEvent, HandHud's rank 1). Flat 6 or 7; FO4VR's own pick (1.2.72, 0x140f7a870) reads
fAutoAimScreenPercentageVR:VRUI, 25.

**Line 173**, before `void InstallQuitMusicFix()`:

[Game] bFixQuitMusicCrash. The game's own exit crashed outdoors: Main::Shutdown deletes the player's region state (the global
0x1430eb310, ID 4796421) before TES::~TES unloads the loaded cells, and an exterior cell's destructor (through 0x140d4d330, ID
4484649) asks TESObjectCELL::GetMusicType (0x1404cb1c0, ID 2200270), which reads that global's +0x50 without a check
(0x1404cb273). It crashed with NGVR's harness alone (bHarnessOnly), so it's the game's. Its code there:
  +0xac  48 8B 05 rel32   mov rax,[global]
  +0xb3  48 8B 78 50      mov rdi,[rax+0x50]     the region state's music type
  +0xb7  48 85 FF         test rdi,rdi
  +0xba  75 14            jne +0xd0              found: use it
  +0xbc                                          not found: the cell's own (worldspace) music
The patch jumps from +0xac to code that does the same but takes "not found" when the global is null.

**Line 229**, before `void InstallQuitVatsFix()`:

[Game] bFixQuitVatsCrash. The next fault in the same exit (batch-650, Boston Common, with bFixQuitMusicCrash on): Main::Shutdown
deletes VATS (its singleton 0x1430f9fd0 goes null) before TES::~TES unloads the cells. Unloading a chair's 3D frees its markers,
the NPC sitting in it stops interacting (Actor::StopInteractingQuick) and its animation graph updates at once, and
Actor::UpdateActor3DPosition (call at 0x140cabe47) passes that null singleton to VATS::GetUpdateMult (0x140e5bb10, ID 2237204),
which reads this+0xa0 (0x140e5bb41) or this+0x40. The function's first six bytes, three pushes, move into a cave that returns
1.0, the function's own answer outside VATS with time at its normal rate, when this is null:
  +0x00  40 55 41 54 41 56   push rbp; push r12; push r14
  +0x06  48 83 EC 50         sub rsp,0x50 ...   where the cave jumps back

**Line 268**, before `namespace earlylookup`:

[Game] bFixEarlyPluginLookup. Three of the user's starts crashed at the main menu, 10 to 13 s in (13, 15 and 26 November), in
the game's look-up of a loaded plugin by name (0x1402e6910, ID 4476758), which reads its data handler's file list (+0xfb0)
without checking the handler: its global (0x1430e7100, ID 4796135) was still null. Two online answers ask before the game has
made it: Bethesda.net's mod list (the caller at 0x140a87da5, which takes null as not loaded) and the main menu's check of the
owned DLC (MainMenu's Call, 0x141070050 ID 2249302, the call at +0x450), which asks "$ChangedDLC_ConfirmReset" for an owned DLC
whose plugin isn't loaded. With the fix, a look-up with no handler answers not loaded, except the main menu's DLC check, which
is answered loaded: with no handler yet the game can't know, and the reset prompt would be wrong for everyone with the DLC.

**Line 311**, before `std::uint8_t cave[]{ 0x48, 0x89, 0x5C, 0x24, 0x08, 0xE9, 0, 0, 0, 0,`:

The original: its first instruction (mov [rsp+8],rbx), then on at +5.

**Line 331**, before `void ApplyCrosshair()`:

[UI] bHideCrosshair. The game's own switch, the Display menu's Crosshair: a pref named plain "bCrosshairEnabled", with no section
(found by listing INIPrefSettingCollection at load). Off, the HUD draws no crosshair and still shows the loot list and prompts.
Cutting the crosshair's rectangle from the overlay ([HandHud]) missed it whenever it moved out of the rectangle read last.

**Line 344**, before `void ApplyScreenBlood()`:

[Game] bNoScreenBlood: the game's screen blood splatter, drawn over the whole picture when the player is hurt; the same in both eyes,
it sits at infinity. bBloodSplatterEnabled:ScreenSplatter is read once, by the splatter's init as the renderer starts (re/text.asm
0x140376500, ID 2194784), into a byte (ID 4796957) that adding a splatter (0x140376340, 2194782) checks first. That init runs
before GameDataReady, so the setting is too late alone: the byte is cleared too.

**Line 361**, before `void ApplyFeaturedItems()`:

[UI] bSkipFeaturedItems: the screen a legendary item opens when it's first picked up (the inspect screen, the item turning beside
Vault Boy, the game paused) comes from the default object FeaturedItem_DO, a keyword "to indicate a reference is a featured item,
triggering the inspect menu the first time the player activates it" (its description in Fallout4.exe). Its BGSDefaultObject is
made at 0x140085f30 by the constructor CommonLibF4 names (BGSDefaultObject::ctor, 2197003, 0x14041d860), and the game's seven
readers (re/text.asm, e.g. the pick-up at 0x140d63298) all take its form (+0x20, 0x1431ee278) and ask a reference whether it has
that keyword. Pointed at a new keyword that nothing carries, nothing is ever featured; the item is picked up as any other.

**Line 378**, before `std::string kept;`:

[UI] sFeaturedKeep: base forms of these types that carry the keyword themselves are given the new one too, so they keep their
screen. A legendary item has it only from its legendary mod, never its base form (73 OMODs carry it), so it's still skipped.
Fallout4.esm's own: BOOK 127 (the perk magazines, whose screen is where their perk's text shows: the user's 2101 F10 had the
comic in BookMenu with no text), MISC 55 (the bobbleheads, quest items), WEAP 10 (the Deliverer, the Cryolator), ARMO 8, ALCH 3.

**Line 409**, before `void ApplyWeaponKeywords()`:

[Game] sWeaponKeywords: keywords given to or taken from weapons once the game's data is ready, "weapon+keyword" or "weapon-keyword",
each plugin|id. The main quest's Institute rifle (05a665) carries s_40_RifleLaser, which no sound keyword map in any plugin names, so
it fired with no sound (the user's weapon test, 2026-11-22; run sndi26 against the other Institute rifle's sndi27); s_40_LaserInstitute
is its twin's. The Animatronic Alien Blaster's s_40_DLC04_AnimatronicTurret maps only the turret's NPC fire, a loop that went on
after the shot (sndaa); it takes the Alien Blaster's s_40_PistolAlienBlaster instead.

**Line 424**, before `std::size_t at = pair.find('|');`:

The weapon's id ends at the first character after its '|' that isn't a hex digit or a space: '+' gives, '-' takes away.

**Line 453**, after `ngvr::api::OnPostPostLoad();`: what compatibility patches gave at their PostLoad, into the settings (Api.cpp)

**Line 456**, before `const auto* main = RE::Main::GetSingleton();`:

First use of Address Library IDs: proves the database loaded and the singletons resolve.

**Line 466**, after `ngvr::NoteGameDataReady();`: [General] bWatchFile: a change to NGVR.ini from here applies

**Line 480**, after `ngvr::gamereticle::Register();`: [Scope] bGameReticle's menu

**Line 541**, before `const int logHistory = ngvr::PeekLogHistory();`:

[Debug] iLogHistory: the earlier logs kept as NGVR.1.log and on, rotated as the log opens, so read before it is.

**Line 562**, after `ngvr::WatchSettingsFile();`: [General] bWatchFile: NGVR.ini saved while the game runs is read again

**Line 564**, before `ngvr::InitHeadset();`:

The headset is opened now, before the renderer exists, so its eye size is known when the render targets are made.

**Line 566**, after `ngvr::dlss::Init();`: Streamline asks to start before the game's D3D calls

**Line 594**, after `ngvr::occluderfill::Install();`: [Game] bFastOccluderFill

**Line 595**, after `ngvr::visquery::Install();`: [Debug] bTraceVisQuery

**Line 596**, after `ngvr::fpcull::Install();`: [Game] bGuardFirstPersonCull, [Debug] bLogFirstPersonCull

**Line 597**, after `ngvr::effectclears::Install();`: [Game] bFastEffectClears

**Line 602**, after `ngvr::keyboard::Install();`: [Input] bKeyboard, and [Debug] bLogTextInput's log

**Line 603**, after `ngvr::benchexit::Install();`: [UI] bBenchQuickExit

**Line 604**, after `ngvr::minigames::Install();`: [Lockpick] bSkip, [Terminal] bSkipHacking

**Line 605**, after `ngvr::book::Install();`: [Book] bWorld

**Line 606**, after `ngvr::prompts::Install();`: [Prompts] bFixAfterAdvance
