# Comments from src/Debug.cpp

Every comment taken out of `src/Debug.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 31**, before `RE::TESObjectREFR* NearestOf(std::uint32_t a_base, float& a_distance)`:

The player's nearest reference of a base form within 20 m, neither deleted nor disabled, and how far; null for none. With a_base
0, the nearest living actor other than the player, whatever its base. A leveled actor's base is a form made at its spawn, so no
ID a script can name: it matches by the base it was placed from too (ExtraLeveledCreature's original base), so "ngvr.prid
FE009A20" finds the test cell's grenadier placed by placeatme.

**Line 106**, before `void DumpTerminals()`:

ngvr.terminal: see RunCommands.

**Line 134**, before `bool Readable(const void* a_p, std::size_t a_size)`:

ngvr.bookmenu: the 3D objects BookMenu holds, as its fields point to them or one step further, with the RTTI name each
object's vtable's complete object locator gives (so nothing is called on a pointer that isn't one), their names, places and
parents: where the book's model is and what draws it.
a_size bytes from a_p committed and readable (not no-access or a guard page, 0x101)

**Line 168**, before `const auto describe = [](const std::string& a_where, const void* a_p, const std::string& a_type) {`:

Only types that are NiAVObjects by their names (a node, a shape, a camera), so nothing virtual is called on anything else.

**Line 208**, before `using Cone_t = bool(void*, void*, void*, float, void*, std::uint8_t);`:

And, once blocking is forced, the hit's cone test (2240613, called from the hit's block step 2236862 +0x47E: is the attacker inside
fCombatHitConeAngle of the target?), logged: with the target blocking, a hit is blocked (HitData flag 1) only when it passes.

**Line 222**, before `void HookCone()`:

The cone test's hook, once, at the first ngvr.blockfor (unless "nocone").

**Line 242**, before `if (cmd == "ngvr.where") { where::Log("console"); continue; }`:

"ngvr.showmenu Name": the menu opened as the game opens it, through the UI message queue (AddMessage, Address Library
2284929, 0x141a89630; its queue the pointer at 4796377, 0x1430e8b20: the game's call at 0x1402d42c1 loads it into rcx,
a menu name into rdx and 1, show, into r8d). For menus no console command opens, such as the console itself.
"ngvr.where": [Debug] bWhereOnF10's lines, as F10 logs them (Where.cpp), whatever that setting.

**Line 247**, before `if (constexpr std::string_view gm = "ngvr.gunmod "; cmd.starts_with(gm)) {`:

"ngvr.gunmod plugin|id [off]" (or the load order's form id, hex, as sTimedCommands' '|' can't be in it): that weapon mod
attached to (or taken off) the equipped copy of the gun in hand, however many copies are carried (GunMods.h);
"ngvr.gunmods": the gun's stacks and their mods.

**Line 263**, before `if (constexpr std::string_view qm = "ngvr.queuemod "; cmd.starts_with(qm)) {`:

"ngvr.queuemod HEX [off]": that weapon mod queued for the gun in hand as NGVR's API's QueueGunMod queues it ([Reload]
bQueuedModsWait); "ngvr.queuemod 0" takes it back.

**Line 280**, before `if (cmd == "ngvr.equipother") {`:

"ngvr.equipother": another carried stack of the gun in hand's base form equipped, as the quick menu equips a stack: two
copies of one gun built differently swapped (the user's two Colt N99s, 30 November, 14).

**Line 316**, before `if (constexpr std::string_view wt = "ngvr.wt "; cmd.starts_with(wt)) {`:

"ngvr.wt ACTION": [WeaponTest]'s keys from a script, on this thread as the keys' work is (WeaponTest.h lists them).

**Line 322**, before `if (constexpr std::string_view fav = "ngvr.fav "; cmd.starts_with(fav)) {`:

"ngvr.fav FormID index": the first carried stack of that base form made quick key index (0 to 11, the game's
FAVORITE_SLOT), any other stack with that key cleared, as the Pip-Boy's favouriting does to the stacks' ExtraFavorite;
for tests of [Quick]'s Favourites. The stack needs extra data (a weapon has its instance's). It shows on the wheel, but
the game's use of the key doesn't see it (UseQuickkeyItem answered false, run qfv3): it finds the key's item through the
inventory interface, which the Pip-Boy's own favouriting updates. For that, ngvr.favcross and the Pip-Boy.

**Line 350**, before `if (cmd == "ngvr.favcross") { quick::OpenFavouritesCross("the console"); continue; }`:

"ngvr.favcross": the Pip-Boy's inventory shows its favourites cross for the item picked in its list, as its $FAV button
does (quick::OpenFavouritesCross), whatever [Quick] says. For tests of [Quick] bFavouriteWheel.

**Line 359**, before `if (constexpr std::string_view act = "ngvr.act "; cmd.starts_with(act)) {`:

"ngvr.act EditorID": the player performs that action (Actor::PerformAction, as the game's handlers do, by the action's
editor ID, such as ActionLeftAttack), and the player's blocking (Actor::GetBlocking, its graph variable) is logged about
every 0.1 s for 3 s after. For telling the game's own block from what NGVR does to it, in [General] bHarnessOnly runs too.

**Line 372**, before `if (constexpr std::string_view bf = "ngvr.blockfor "; cmd.starts_with(bf)) {`:

"ngvr.blockfor S": the player is blocking, as far as anything asks, for S seconds (0 stops it): block::ForceFor (Block.cpp).
"ngvr.hpwatch S": each drop of the player's health logged for S seconds, with NGVR's block and the player's blocking then.

**Line 378**, after `g_noCone = n.ends_with("nocone");`: "ngvr.blockfor S nocone": the cone test left unhooked, for a control

**Line 393**, before `if (cmd == "ngvr.refflags") {`:

"ngvr.refflags": how many of the references within 14 m have form flag 0x400 (persistent), by their base's form type and
by the plugins that made them and win, and the first few loose things (MISC) with their flags; for [Grab] bSmashGlass's
persistence rule (rfl2 to rfl4).

**Line 408**, before `const auto* const first = a_ref->GetFile(0);`:

By the plugin that made it (its first file) and the one whose record wins (its last), with their flags.

**Line 428**, before `if (constexpr std::string_view prid = "ngvr.prid "; cmd.starts_with(prid)) {`:

"ngvr.prid FormID": the console's prid on the nearest reference of that base form within 20 m, so the console lines
after it (setpos, setangle, getangle) act on something the test built, whose ID the script can't know. "ngvr.prid
actor": the nearest living actor other than the player, such as a leveled raider placed by placeatme.

**Line 444**, before `if (constexpr std::string_view withref = "ngvr.withref "; cmd.starts_with(withref)) {`:

"ngvr.withref FormID command": the console command with each "{ref}" in it the ID of the nearest reference of that
base form, as ngvr.prid finds it, for a command that names a reference the script can't know: "ngvr.withref 237B66
player.pushactoraway {ref} 3" knocks a settler placed by placeatme over with the game's own command.

**Line 466**, before `if (constexpr std::string_view rewire = "ngvr.rewire "; cmd.starts_with(rewire)) {`:

"ngvr.rewire FormID": each wire of the nearest reference of that base form (the references in its ExtraPowerLinks)
rebuilt as the game rebuilds a bendable spline, collision included (TESObjectREFR::RebuildBendableSpline, Address
Library 2201119), for tests of what a direct move does to a wire.

**Line 488**, before `if (constexpr std::string_view nudge = "ngvr.nudge "; cmd.starts_with(nudge)) {`:

"ngvr.nudge name": a nudge, as the nudge wheel's button of that name does (Workshop.h Nudge: +x, -yaw, drop, step...).

**Line 495**, before `if (constexpr std::string_view pick = "ngvr.pickup "; cmd.starts_with(pick)) {`:

"ngvr.pickup FormID": the player activates the nearest reference of that base form within 20 m, as a press of
activate on it would, for tests of what a pick-up brings up. The console's placeatme doesn't say which reference
it made.

**Line 520**, before `if (constexpr std::string_view ontop = "ngvr.ontop "; cmd.starts_with(ontop)) {`:

"ngvr.ontop FormID OtherFormID units": the nearest reference of the first base form is set this many units above the
nearest of the second, by the console's own setpos on each, for tests of what rests on a held thing.

**Line 556**, before `if (cmd == "ngvr.terminal") {`:

"ngvr.terminal": each terminal within 4 m, its shapes, and the points of those with "Screen" in their names as the game
keeps them on the CPU, position and uv, for working out where the laser meets a terminal's monitor.

**Line 562**, before `if (cmd == "ngvr.cullfp") {`:

"ngvr.cullfp": the first person's root culled, as whatever hid the user's hands and gun for good left it, for tests of
[Scope] fUnstickFirstPersonSeconds.

**Line 571**, before `if (cmd == "ngvr.cullfpraw") {`:

"ngvr.cullfpraw": the first person's root's culled bit set straight in its flags word, not by SetAppCulled, as another
thread's late write-back leaves it, for tests of [Game] bGuardFirstPersonCull.

**Line 584**, before `if (constexpr std::string_view bk = "ngvr.book "; cmd.starts_with(bk)) {`:

"ngvr.book FormID": a book's flags (0x10 teaches a perk, 0x8 read, by Skyrim's layout), the perk it teaches and the
player's rank in it, for whether a take gave the perk (the user's 2101 F10: "doesn't show the perk text").

**Line 608**, before `REL::THook<void(void*, const char*)>* g_consoleHook = nullptr;`:

[Debug] bLogConsole: ConsoleLog's printf (Address Library 2248591, 0x14103c0c0 in 1.11.240; CommonLibF4's ConsoleLog::Print) hands
its finished line to AddString (2248593) at +0xA0. The console commands' own output goes through it, e.g. StartWorkshop's
"Started Workshop mode on Workshop %s(%08x)." (re/text.asm 0x14060035d to 0x14060036d).

**Line 623**, before `bool QueueMenuMessage(const char* a_menu, int a_type)`:

Through the UI message queue: AddMessage, Address Library 2284929, 0x141a89630; its queue the pointer at 4796377, 0x1430e8b20 (the
game's call at 0x1402d42c1 loads it into rcx, a menu name into rdx and 1, show, into r8d).

**Line 648**, before `REL::THookVFT<void(RE::BSXAudio2AudioListener*, const RE::NiPoint3&)>* g_listenerHook = nullptr;`:

[Debug] bLogListener. BSXAudio2AudioListener::SetPosition, slot 1 of CommonLibF4's VTABLE::BSXAudio2AudioListener (ID 366547,
0x142679cb8, whose RTTI in the exe is .?AVBSXAudio2AudioListener@@), 0x141649eb0. Logged after the game's own call, with the
orientation the listener then holds.

**Line 679**, before `using X3DCalculate = void(__stdcall*)(const std::uint8_t*, const REX::W32::X3DAUDIO_LISTENER*, const REX::W32::X3DAUDIO_EMITTER*, std::uint32_t, REX::`:

[Debug] bLogListener also logs the game's X3DAudioCalculate calls (its import from X3DAudio1_7.dll, Wine's own under Proton):
what the game asks for an emitter, its distance curve and scaler, and the volumes that come back. Rate-limited: near emitters
(under 400 units) and far ones (over 800) each at most every half second, 60 lines of each.

**Line 684**, before `std::chrono::steady_clock::time_point                                         g_blastUntil{};`:

Set by the explosion log at an explosion's first update, under the X3DAudio hook's mutex.

**Line 705**, before `if (now < g_blastUntil && std::abs(d - g_blastDistance) < 60.0f && g_blastSaid < 30) {`:

Within two seconds of an explosion's first update ([Debug] bLogExplosions), every emitter as far off as it (within 60
units), each at most every 0.4 s, 30 lines an explosion: the blast's own sounds, whatever the rate limit below.

**Line 738**, before `struct VoiceLog`:

[Debug] bLogExplosions with bLogListener: each game sound's attenuation update for the 2 s after a blast, for the sounds among the
blasts' handles or as far off as one of them (within 60 units). That update is slot 0x0C of BSXAudio2GameSound's vtable
(CommonLibF4 VTABLE ID 40050, 0x142679e28, whose RTTI in the exe is .?AVBSXAudio2GameSound@@), 0x14164e490, CommonLibF4's Unk_0C:
it sets the effective distance (+0xA8), puts 10000 millibels in +0xB8 when that is past the sound's reach, calls X3DAudio and
puts the result on its XAudio2 voice (+0x220). Logged: those, the descriptor and fade attenuations (+0xB4, +0xB6), +0xBA, the
volume (+0xA4), and what the game last put on the voice. The voice methods are slots of Wine's XAudio2SourceVoice_Vtbl for
XAUDIO2_VER 7 (dlls/xaudio2_7/xaudio_dll.c); 10, 12 and 16 also match the game's own calls in 0x14164e490 and SetVolumeImpl
(slot 0x17, 0x14164fc90): 10 SetOutputFilterParameters ([vtable+0x50] with a low-pass of 2 sin(pi/6 x LPF direct)), 12 SetVolume
([vtable+0x60], the volume and 0), 16 SetOutputMatrix ([vtable+0x80], X3DAudio's matrix); 19 Start and 20 Stop. Those slots of the
first voice's vtable are swapped for loggers. (GetState, 25, gave 0 samples played for voices heard playing, so it isn't read.)

**Line 751**, after `std::array<std::pair<const void*, float>, 4>  sends{};`: destination voice, the sum of the matrix put on it

**Line 755**, after `int                                           wma = -1;`: its last buffer: 1 xWMA, 0 PCM

**Line 756**, after `std::string                                   other;`: the other setters: name, count and last arguments

**Line 771**, after `using VoiceSetOutputFilter = long(__stdcall*)(void*, void*, const float*, std::uint32_t);`: XAUDIO2_FILTER_PARAMETERS: type, frequency, 1/Q

**Line 782**, after `if (pcm && GetSettings().soundTest == 2) a_volume = 0.0f;`: [Debug] iSoundTest 2: PCM voices muted, only xWMA ones heard

**Line 801**, after `if (GetSettings().soundTest == 1) return 0;`: [Debug] iSoundTest 1: the game's output low-pass dropped

**Line 804**, before `void* g_voiceOther[32]{};`:

The other setters, each counted and its last arguments kept: 1 SetOutputVoices, 2 SetEffectChain, 3 EnableEffect, 4 DisableEffect,
6 SetEffectParameters, 8 SetFilterParameters, 14 SetChannelVolumes, 21 SubmitSourceBuffer, 26 SetFrequencyRatio.

**Line 853**, before `long __stdcall HookedVoiceSubmitSourceBuffer(void* a_voice, const std::uint32_t* a_buffer, const std::uint32_t* a_wma)`:

21 SubmitSourceBuffer: XAUDIO2_BUFFER {flags, bytes, data, play begin, play length, loop begin, loop length, loop count, context}
and, for xWMA, XAUDIO2_BUFFER_WMA {cumulative bytes per packet, packet count}.

**Line 909**, before `std::vector<std::uint32_t> g_blastSoundIDs;`:

The blasts of the current 2 s window: their handles' sound IDs and their distances, under g_blastMutex.

**Line 951**, before `REL::THookVFT<void(RE::Explosion*, float)>* g_explosionHook = nullptr;`:

[Debug] bLogExplosions. Explosion::Update, slot 0xC7 of CommonLibF4's VTABLE::Explosion (ID 1408942, 0x14257c7f0, whose RTTI in
the exe is .?AVExplosion@@), 0x140e265d0. Each explosion logged at its first update and once past half a second of age.

**Line 972**, after `if (now >= g_blastUntil) { g_blastSaid = 0; g_blastEmitters.clear(); g_blastSoundIDs.clear(); g_blastDistances.clear(); }`: a new window

**Line 1056**, before `static bool s_loaded = false;`:

A new game from the console sends no load message (Stereo.cpp starts the timer at its first world frame): the first frame
with the player in a cell and neither the main menu nor the loading menu up stands for it.

**Line 1077**, before `auto** const vtable = *reinterpret_cast<void***>(rd->renderWindow[0].swapChain);`:

IDXGISwapChain's virtual table: IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7, Present 8 (as InstallPresentHook).

**Line 1093**, before `if (const auto now = std::chrono::steady_clock::now(); now < g_hpWatchUntil) {`:

ngvr.hpwatch: each drop of the player's health, with NGVR's block and the player's blocking then.

**Line 1106**, before `if (const auto now = std::chrono::steady_clock::now(); now < g_actWatchUntil) {`:

ngvr.act's watch: the player's blocking, about every 0.1 s.

**Line 1127**, before `static std::size_t s_timedAt = 0;`:

Commands at their own times, for what has to happen in order while the fake input plays: "30:player.equipitem 463F|40:player.equipitem 4822".

**Line 1145**, before `static std::size_t s_settingAt = 0;`:

Settings changed at their own times, as the menu changes them: "15:Body.bFrikPosture=1|20:Hands.bHandDamping=0".
