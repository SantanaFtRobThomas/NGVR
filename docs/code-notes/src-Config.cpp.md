# Comments from src/Config.cpp

Every comment taken out of `src/Config.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 22**, before `std::mutex                                   g_settingsMutex;   // held by whoever makes a new set: a load, a change, a save`:

Every set of settings published, kept for the life of the process: a reader takes the newest and may hold it through a frame
while a newer one comes in. Each is a few kilobytes, and a new one comes only when a setting is changed.

**Line 28**, after `config::Values                               g_values;`: the file as read, with the changes since

**Line 30**, after `std::vector<std::string>                     g_changed;`: "Section.key" as the code spells it, changed since the file was read

**Line 31**, after `config::Values                               g_fileValues;`: [General] bWatchFile: the file as NGVR last read or wrote it

**Line 32**, after `std::filesystem::file_time_type              g_fileTime{};`: and its time then

**Line 33**, after `std::atomic<bool>                            g_gameDataReady{ false };`: NoteGameDataReady: before it, a change applies nothing

**Line 35**, before `constexpr std::string_view kAtLoad[] = {`:

Settings read only as the game starts: hooks put in or not, render targets made at their size, game settings set once. A change to
one is kept and saved, but takes a restart. From where each is read (Install*, Init, OnGameData, the render targets' creation).

**Line 55**, before `void Publish(Settings a_settings, std::vector<config::Record> a_records)`:

Under g_settingsMutex.

**Line 75**, before `std::string OtherSide(const std::string& a_text)`:

"right" for "left" and back, keeping the case of the first letter; anything else as it is.

**Line 89**, before `void Placed(Settings& s)`:

Where each thing is with [Hands] bLeftHanded and each one's switch (SideLogic.h).

**Line 138**, before `s.patchesEnabled = r.getBool("Patches", "bEnabled", s.patchesEnabled);`:

[Patches] first: the lists of guns read below take what compatibility patches gave them (Api.cpp), before the INI's own.

**Line 388**, before `const auto layers = [&](const char* a_key, std::vector<int>& a_out) {`:

A list of layers, or what it was if the setting isn't there.

**Line 1159**, before `s.handHudTargetMove = r.getFloat("HandHud", "fTargetMoveMetres", s.handHudTargetMove);`:

Each piece's defaults; [HandHud.<name>] overrides them, and a name of your own in sPieces starts from nothing.

**Line 1175**, before `static constexpr const char* kWorkshopStats = "WorkshopBase_mc.HappyBarBackground1_mc,WorkshopBase_mc.HappyBarBackground2_mc,WorkshopBase_mc.HappyBarB`:

The workshop's parts, cut from its own movie, and its hints from the button bar's while the workshop is open. Not in sPieces by
default. Left: the settlement's figures and the item row with its path, as FO4VR's left wand. Right: the item and what it needs,
and the hints, as its right. The units halve the HUD's, as the workshop's parts are wide. Mounts untried on a headset.

**Line 1190**, before `{ "Crosshair", "CenterGroup_mc.HUDCrosshair_mc,CenterGroup_mc.HitIndicator_mc", "hide", "0,0,0,0,0,0", 0, "", 0 },`:

The hit marks round the crosshair (HitIndicator_mc) go with it, hidden: on the overlay they were marks fixed to the headset
(the user, 2026-12-01, playtest 30c Q1: "It should be completely suppressed").

**Line 1199**, before `{ "WorkshopHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.00025f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "Works`:

The game's hints only while its bar shows: FallUI hides it and keeps its own in the workshop's movie, the next piece. Before,
the empty bar's box framed a slice of FallUI's, ") EX" on the wrist (the user's play test, 2026-11-19, item 8; wfu3, wfu2).

**Line 1203**, before `{ "SitWaitHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.0005f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "SitWait`:

The hint while you sit (WAIT), with SitWaitMenu among [UI] sWorldMenus (the user's play test of 3 December, F10 12:31:57). Twice
the workshop hints' size: the bar is 94 units across, 2.4 cm at theirs, "too small" (the user's play test of 4 December), 4.7
cm now (sitw0); 0.0005 is the user's own choice for [HandHud.WorkshopHints].

**Line 1207**, before `{ "VertibirdHints", "ButtonBarHolder_mc", "right", "0,0.059,0.129,-70,0,0", 0.0005f, "ButtonBarHolder_mc.ButtonHintBar_mc", 0, "ButtonBarMenu", "Verti`:

LAND, while a vertibird flies you, in the same place: FO4VR has it on the gun hand too, on its touchpad.

**Line 1209**, before `{ "VatsChance", "MenuInstance.PartInfos[GraphicInstance.TintedContainer.AnimationInstance.Name]", "vats", "0,0,0,0,0,0", 0.004f, "", 0, "VATSMenu" },`:

[VATS] bFloatChance's: the part box VATS has selected, hung above the target. Added to sPieces by that setting.

**Line 1211**, before `{ "EnemyBar", "TopCenterGroup_mc.EnemyHealthMeter_mc", "enemy", "0,0,0,0,0,0", 0.004f, "TopCenterGroup_mc.EnemyHealthMeter_mc", 0 },`:

The enemy's name and health bar, hung above that enemy (sOn=enemy), as FO4VR's world_enemyBar. Not in sPieces by default.

**Line 1213**, before `{ "Prompt", "PromptMenuPanel_mc", "body", "0,0.2,-2,0,0,0", 0.002f, "", 0, "PromptMenu" },`:

The level-up notice ("You've reached level 2. Hold (B) to open Perk chart"), PromptMenu's panel, whole ahead of the body. Left
on the overlay, the HUD's pieces whose boxes it crossed took parts of it away: it showed in three bits (the user's F10 of
2026-11-22 23:30:01, lvx1). Not in sPieces by default.

**Line 1217**, before `{ "Rest", "*", "body", "0,0,-2,0,0,0", 0.002f, "", 0 },`:

Everything else of the HUD (sElements=*), ahead of the body: each element that shows where the overlay had it, 2 m ahead
at the overlay's size (fHudScale 0.6 on a Quest 2, 0.002 m a unit), turning with the body. Not in sPieces by default.

**Line 1254**, before `piece.leaveOnOverlay = stringList(r.getString(section, "sLeaveOnOverlay", piece.rest ?`:

The HUD's floating quest markers and grenade warnings are placed over their targets as the overlay shows them, and the
damage and hit marks round its middle: those stay on the overlay. The Crosshair piece takes the hit marks (hidden) by
default; an INI whose Crosshair names only the crosshair leaves them here, on the overlay as before, not on the body.

**Line 1260**, before `floatsInto(r.getString(section, "sStageMove", name == "Prompt" ? "0,400" : name == "Notifications" ? "0,48" : "0,0"), piece.stageMove, 2);`:

The level-up prompt's panel sits inside the notifications' box: a long notice ran under it, its end cut with the prompt
(the user's play test of 26 November, item 1; lvR1). Moved down the stage, below that box and above the subtitles.
The feed's first line sits at the top of the stage, under the workshop's stats bar (0 to 73): its piece and the bar's
each left the other's boxes out, and a line in workshop mode came out as a strip of letters (the user's play test of 29
November, F10 15:14:28; wsx1: the feed's box (69 36 442 53)). 48 units down clears the bar.

**Line 1266**, before `piece.stageHide = stringList(r.getString(section, "sStageHide", name == "Prompt" ? "FallUIShadow_textField" : ""));`:

FallUI draws the prompt's text a second time, as its shadow, in a sprite of its own beside the panel. It stayed where
the panel had been when sStageMove moved it, on the overlay, fixed to the headset (the play test of 27 November; lvG1);
moved with the panel, its sprite went but what it draws didn't (lvG2). So it's hidden while the panel's moved.

**Line 1278**, before `s.inspectLayerMenus.clear();`:

"Menu:target" gives that menu a render target of its own; a bare name uses iInspectLayer.

**Line 1723**, after `{`: [Pipboy] sPowerArmorCrop: four fractions, u0 v0 u1 v1, each pair in order; anything else, the whole texture

**Line 1932**, before `static const char* controls[12]{ "sRightTrigger", "sLeftTrigger", "sRightGrip", "sLeftGrip", "sRightA", "sRightB", "sLeftA", "sLeftB", "sRightStickCli`:

VR control -> gamepad button. The order matches Input.cpp's kControls.

**Line 2215**, before `if (s.zPrePass) { REX::WARN("config: [Stereo] bSinglePass needs bZPrePass=0 (the G-buffer writing depth): off"); s.singlePass = false; }`:

One pass draws the right eye's G-buffer from the left eye's, with no G-buffer stage of its own: what works in that stage
can't run with it.

**Line 2274**, before `std::string unusedPieces;`:

A key under the wrong section, or misspelt, is read by nothing: said, with where it belongs if it's anywhere.

**Line 2337**, before `const std::string section = rec->section, key = rec->key, now = rec->valueText;`:

Copied out: Publish replaces g_records, which known points into.

**Line 2406**, before `if (!g_gameDataReady.load(std::memory_order_acquire)) {`:

A launcher's file put back as the game starts (quickload.sh, ~1.5 s after the load: on 3 Dec its run's start and settings were
undone 5 s in, 254 of them): the file's state from here, so a later save applies only what was changed in it.

**Line 2449**, before `bool refused = false;`:

A value that doesn't read as its type keeps the one before, as ApplySetting refuses it.
