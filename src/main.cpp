// main.cpp - NGVR plugin entry: version data for F4SE, initialisation, and the F4SE message listener.
#include "BenchExit.h"
#include <intrin.h>
#include "Minigames.h"
#include "Book.h"
#include "Camera.h"
#include "Config.h"
#include "UiLogic.h"
#include "Forever.h"
#include "Shake.h"
#include "Lamp.h"
#include "Particles.h"
#include "Throw.h"
#include "Vats.h"
#include "ShaderPatch.h"
#include "Dlss.h"
#include "ConfigLogic.h"
#include "Debug.h"
#include "GameState.h"
#include "GameSpeed.h"
#include "Headset.h"
#include "Input.h"
#include "Actions.h"
#include "Api.h"
#include "AimBlock.h"
#include "TargetLock.h"
#include "Panel.h"
#include "Hands.h"
#include "RenderTargets.h"
#include "UiSize.h"
#include "Stereo.h"
#include "Melee.h"
#include "SoftBody.h"
#include "Aggression.h"
#include "HeldWalk.h"
#include "GetUp.h"
#include "Grab.h"
#include "GunLaser.h"
#include "Reload.h"
#include "QuickLogic.h"
#include "Physics.h"
#include "Workshop.h"
#include "GameReticle.h"
#include "AimLog.h"
#include "Markers.h"
#include "QuestMarkers.h"
#include "Dialogue.h"
#include "Scope.h"
#include "Stealth.h"
#include "Keyboard.h"
#include "Prompts.h"
#include "Subtitles.h"
#include "OccluderFill.h"
#include "VisQuery.h"
#include "FirstPersonCull.h"
#include "EffectClears.h"
#include "DxvkConfig.h"
#include <algorithm>
#include <cmath>

F4SE_PLUGIN_VERSION = []() noexcept {
    F4SE::PluginVersionData v{};
    v.PluginVersion({ NGVR_VERSION_MAJOR, NGVR_VERSION_MINOR, NGVR_VERSION_PATCH, 0 });
    v.PluginName("NGVR");
    v.AuthorName("NGVR contributors");
    v.UsesAddressLibrary(true);
    v.UsesAddressLibraryNG(true);
    v.IsLayoutDependent(true);
    v.IsLayoutDependentNG(true);
    v.CompatibleVersions({ F4SE::RUNTIME_LATEST });
    return v;
}();

namespace
{
    // [Game] sGameSettings: the game's own INI settings, as name:Section=value separated by commas. Its first letter says its type.
    void ApplyGameSettings()
    {
        std::string_view rest = ngvr::GetSettings().gameSettings;
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const auto item = ngvr::config::trim(rest.substr(0, comma));
            rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
            const auto eq = item.rfind('=');
            if (item.empty() || eq == std::string_view::npos) continue;
            const auto name = ngvr::config::trim(item.substr(0, eq));
            const auto value = ngvr::config::trim(item.substr(eq + 1));
            auto* setting = RE::GetINISetting(name);
            if (!setting) { REX::WARN("game setting {}: the game has no such setting", name); continue; }
            ngvr::hands::KeepOutOfPrefs(setting);
            float f = 0;
            int i = 0;
            bool ok = false;
            if (name[0] == 'b' && ngvr::config::parseInt(value, i)) { setting->SetBinary(i != 0); ok = true; }
            else if (name[0] == 'f' && ngvr::config::parseFloat(value, f)) { setting->SetFloat(f); ok = true; }
            else if (name[0] == 'i' && ngvr::config::parseInt(value, i)) { setting->SetInt(i); ok = true; }
            else if (name[0] == 'u' && ngvr::config::parseInt(value, i)) { setting->SetUInt(static_cast<std::uint32_t>(i)); ok = true; }
            if (ok) REX::INFO("game setting {} = {}", name, value);
            else REX::WARN("game setting {}: can't set it to '{}'", name, value);
        }
        // fSunUpdateThreshold:Display is read once, as the sun's shadow light is first made, into the cosine its turn is compared with
        // (ID 4784981, -1 till then; the constructor at ID 2319332 sets it from the setting, clamped to 0..90 degrees). That's before
        // GameDataReady, so the threshold set here never counted: the sun's shadows still stepped each half degree, and with
        // fSunShadowUpdateTime 0 each step was a jump (the user's play test of 4 December, "they lurch every few seconds": at the
        // game's timescale 20 the sun turns half a degree in 6 s). The cosine follows the setting.
        // A threshold of 0 is every frame: a cosine of 2, not 1. The game turns the shadow only when the turn's cosine (a float dot of the two
        // ways) is below it (0x142250c08: jae past the turn), and that dot rounds to 1 till the sun has turned about 0.015 degrees, so
        // at 1 the shadows still stepped, a few times a second at timescale 20 (the user's play test of 6 December). Above 1 the turn
        // takes the branch for a big one, both ways set to the new and no blend: the sun's own way every frame.
        if (auto* threshold = RE::GetINISetting("fSunUpdateThreshold:Display")) {
            static REL::Relocation<float*> s_cos{ REL::ID{ 4784981 } };
            const float was = *s_cos;
            const float degrees = std::clamp(threshold->GetFloat(), 0.0f, 90.0f);
            const float now = degrees <= 0.0f ? 2.0f : std::cos(degrees * 0.017453292f);
            if (was < 0.0f)
                REX::INFO("game setting fSunUpdateThreshold:Display: the sun's light isn't made yet, so it reads the setting itself");
            else if (std::fabs(now - was) > 1e-7f) {
                *s_cos = now;
                REX::INFO("game setting fSunUpdateThreshold:Display {}: the sun's shadows turn past cosine {:.7f} now, not {:.7f} as it was read at the start",
                    threshold->GetFloat(), now, was);
            }
        }
    }

    // [Pipboy] bScreenEffects. bPipboyDisableFX:Pipboy is read as the screen is drawn (re/text.asm 0x140a3dab8): set, the game renders
    // image-space effect 72 instead of 66, EFFECT_PIPBOY_SCREEN (ImageSpaceManager::RenderEffect, 2316595). What 72 draws is unidentified.
    void ApplyPipboyEffects()
    {
        if (ngvr::GetSettings().pipboyScreenEffects) return;
        auto* setting = RE::GetINISetting("bPipboyDisableFX:Pipboy");
        if (!setting) { REX::WARN("pipboy: bPipboyDisableFX:Pipboy not found; [Pipboy] bScreenEffects=0 is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(true);
        REX::INFO("pipboy: its screen effect is off ([Pipboy] bScreenEffects=0)");
    }

    // [Game] bAlwaysActive. The game's main loop asks GetActiveWindow() each pass (0x140c3152e); when its window isn't the active one and
    // bAlwaysActive:General (0x142f321b8) is 0, it sleeps 50 ms and goes round again (0x140c3158f), drawing nothing. In VR that leaves
    // the compositor without frames for as long as the player is tabbed out, and SteamVR's compositor then aborted on its transfer-ring
    // assert (2026-11-16, 22:42 and 22:53, a backtrace of the stuck game). It's a plain INI setting, not a pref, so the prefs file
    // doesn't read it and the game never writes it back.
    void ApplyAlwaysActive()
    {
        if (!ngvr::GetSettings().alwaysActive) return;
        auto* setting = RE::GetINISetting("bAlwaysActive:General");
        if (!setting) { REX::WARN("always active: bAlwaysActive:General not found; [Game] bAlwaysActive is ignored"); return; }
        const bool was = setting->GetBinary();
        setting->SetBinary(true);
        REX::INFO("always active: the game keeps running when its window isn't the active one ([Game] bAlwaysActive; it was {})", was ? 1 : 0);
    }

    // [Game] fAutoAimScreenPercent. The auto-aim's pick (0x140da2dd0, ID 2233942) takes the actor nearest the view's middle inside
    // fAutoAimScreenPercentage (the game setting whose value is at 0x142f19410; its Override, at 0x142f19428, when the pick is asked
    // for one). The value's only read is in the pick (0x140da2efb; the setting's other references are its registration). The pick has
    // six callers (IDs 2227564, 2237187 twice, 2237188 twice, and one at 0x140c34f88), not traced. The game's auto-aim actor is the
    // enemy bar's choice (PlayerAutoAimActorEvent, HandHud's rank 1). Flat 6 or 7; FO4VR's own pick (1.2.72, 0x140f7a870) reads
    // fAutoAimScreenPercentageVR:VRUI, 25.
    void ApplyAutoAimWindow()
    {
        const float want = ngvr::GetSettings().autoAimScreenPercent;
        if (!(want > 0)) return;
        auto* const gmst = RE::GameSettingCollection::GetSingleton();
        auto* const setting = gmst ? gmst->GetSetting("fAutoAimScreenPercentage") : nullptr;
        if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kFloat) {
            REX::WARN("auto-aim: fAutoAimScreenPercentage not found; [Game] fAutoAimScreenPercent is ignored");
            return;
        }
        const float was = setting->GetFloat();
        setting->SetFloat(want);
        REX::INFO("auto-aim: its window is {} percent of the view ([Game] fAutoAimScreenPercent; the game's was {})", want, was);
    }

    // [Game] bFixQuitMusicCrash. The game's own exit crashed outdoors: Main::Shutdown deletes the player's region state (the global
    // 0x1430eb310, ID 4796421) before TES::~TES unloads the loaded cells, and an exterior cell's destructor (through 0x140d4d330, ID
    // 4484649) asks TESObjectCELL::GetMusicType (0x1404cb1c0, ID 2200270), which reads that global's +0x50 without a check
    // (0x1404cb273). It crashed with NGVR's harness alone (bHarnessOnly), so it's the game's. Its code there:
    //   +0xac  48 8B 05 rel32   mov rax,[global]
    //   +0xb3  48 8B 78 50      mov rdi,[rax+0x50]     the region state's music type
    //   +0xb7  48 85 FF         test rdi,rdi
    //   +0xba  75 14            jne +0xd0              found: use it
    //   +0xbc                                          not found: the cell's own (worldspace) music
    // The patch jumps from +0xac to code that does the same but takes "not found" when the global is null.
    void InstallQuitMusicFix()
    {
        if (!ngvr::GetSettings().fixQuitMusicCrash) return;
        const std::uintptr_t fn = REL::ID{ 2200270 }.address();
        const std::uintptr_t global = REL::ID{ 4796421 }.address();
        const std::uintptr_t at = fn + 0xac, notFound = fn + 0xbc, found = fn + 0xd0;
        static constexpr std::uint8_t kExpect[]{ 0x48, 0x8B, 0x05, 0, 0, 0, 0, 0x48, 0x8B, 0x78, 0x50, 0x48, 0x85, 0xFF, 0x75, 0x14 };
        const auto* code = reinterpret_cast<const std::uint8_t*>(at);
        std::int32_t rel = 0;
        std::memcpy(&rel, code + 3, sizeof rel);
        bool same = at + 7 + static_cast<std::intptr_t>(rel) == global;
        for (std::size_t i = 0; i < sizeof kExpect && same; ++i) same = (i >= 3 && i < 7) || code[i] == kExpect[i];
        if (!same) { REX::WARN("quit music fix: TESObjectCELL::GetMusicType isn't as expected, so [Game] bFixQuitMusicCrash does nothing"); return; }

        std::uint8_t cave[]{
            0x48, 0xA1, 0, 0, 0, 0, 0, 0, 0, 0,   // mov rax,[global] (absolute)
            0x48, 0x85, 0xC0,                     // test rax,rax
            0x74, 0x12,                           // je .gone
            0x48, 0x8B, 0x78, 0x50,               // mov rdi,[rax+0x50]
            0x48, 0x85, 0xFF,                     // test rdi,rdi
            0x0F, 0x85, 0, 0, 0, 0,               // jne found
            0xE9, 0, 0, 0, 0,                     // jmp notFound
            0x31, 0xFF,                           // .gone: xor edi,edi
            0xE9, 0, 0, 0, 0,                     // jmp notFound
        };
        auto* mem = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(sizeof cave));
        const auto base = reinterpret_cast<std::uintptr_t>(mem);
        const auto put32 = [&](std::size_t a_offset, std::uintptr_t a_target) {
            const auto r = static_cast<std::int32_t>(static_cast<std::intptr_t>(a_target) - static_cast<std::intptr_t>(base + a_offset + 4));
            std::memcpy(cave + a_offset, &r, sizeof r);
        };
        std::memcpy(cave + 2, &global, sizeof global);
        put32(24, found);
        put32(29, notFound);
        put32(36, notFound);
        std::memcpy(mem, cave, sizeof cave);

        std::uint8_t jump[16];
        std::memset(jump, 0xCC, sizeof jump);
        jump[0] = 0xE9;
        const auto r = static_cast<std::int32_t>(static_cast<std::intptr_t>(base) - static_cast<std::intptr_t>(at + 5));
        std::memcpy(jump + 1, &r, sizeof r);
        if (!REL::WriteSafe(at, jump, sizeof jump)) { REX::WARN("quit music fix: couldn't write TESObjectCELL::GetMusicType"); return; }
        REX::INFO("quit music fix: TESObjectCELL::GetMusicType no longer reads the player's region state once the exit has deleted it");
    }

    // [Game] bFixQuitVatsCrash. The next fault in the same exit (batch-650, Boston Common, with bFixQuitMusicCrash on): Main::Shutdown
    // deletes VATS (its singleton 0x1430f9fd0 goes null) before TES::~TES unloads the cells. Unloading a chair's 3D frees its markers,
    // the NPC sitting in it stops interacting (Actor::StopInteractingQuick) and its animation graph updates at once, and
    // Actor::UpdateActor3DPosition (call at 0x140cabe47) passes that null singleton to VATS::GetUpdateMult (0x140e5bb10, ID 2237204),
    // which reads this+0xa0 (0x140e5bb41) or this+0x40. The function's first six bytes, three pushes, move into a cave that returns
    // 1.0, the function's own answer outside VATS with time at its normal rate, when this is null:
    //   +0x00  40 55 41 54 41 56   push rbp; push r12; push r14
    //   +0x06  48 83 EC 50         sub rsp,0x50 ...   where the cave jumps back
    void InstallQuitVatsFix()
    {
        if (!ngvr::GetSettings().fixQuitVatsCrash) return;
        const std::uintptr_t fn = REL::ID{ 2237204 }.address();
        static constexpr std::uint8_t kExpect[]{ 0x40, 0x55, 0x41, 0x54, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x50, 0x45, 0x33, 0xE4, 0x4C, 0x8B, 0xF2, 0x48, 0x8B, 0xE9 };
        if (std::memcmp(reinterpret_cast<const void*>(fn), kExpect, sizeof kExpect) != 0) {
            REX::WARN("quit VATS fix: VATS::GetUpdateMult isn't as expected, so [Game] bFixQuitVatsCrash does nothing");
            return;
        }
        std::uint8_t cave[]{
            0x48, 0x85, 0xC9,                     // test rcx,rcx
            0x74, 0x0B,                           // je .none
            0x40, 0x55, 0x41, 0x54, 0x41, 0x56,   // the three pushes
            0xE9, 0, 0, 0, 0,                     // jmp fn+6
            0xB8, 0x00, 0x00, 0x80, 0x3F,         // .none: mov eax,1.0f
            0x66, 0x0F, 0x6E, 0xC0,               // movd xmm0,eax
            0xC3,                                 // ret
        };
        auto* mem = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(sizeof cave));
        const auto base = reinterpret_cast<std::uintptr_t>(mem);
        const auto back = static_cast<std::int32_t>(static_cast<std::intptr_t>(fn + 6) - static_cast<std::intptr_t>(base + 16));
        std::memcpy(cave + 12, &back, sizeof back);
        std::memcpy(mem, cave, sizeof cave);

        std::uint8_t jump[6]{ 0xE9, 0, 0, 0, 0, 0x90 };
        const auto r = static_cast<std::int32_t>(static_cast<std::intptr_t>(base) - static_cast<std::intptr_t>(fn + 5));
        std::memcpy(jump + 1, &r, sizeof r);
        if (!REL::WriteSafe(fn, jump, sizeof jump)) { REX::WARN("quit VATS fix: couldn't write VATS::GetUpdateMult"); return; }
        REX::INFO("quit VATS fix: VATS::GetUpdateMult answers 1 once the exit has deleted VATS");
    }

    // [Game] bFixEarlyPluginLookup. Three of the user's starts crashed at the main menu, 10 to 13 s in (13, 15 and 26 November), in
    // the game's look-up of a loaded plugin by name (0x1402e6910, ID 4476758), which reads its data handler's file list (+0xfb0)
    // without checking the handler: its global (0x1430e7100, ID 4796135) was still null. Two online answers ask before the game has
    // made it: Bethesda.net's mod list (the caller at 0x140a87da5, which takes null as not loaded) and the main menu's check of the
    // owned DLC (MainMenu's Call, 0x141070050 ID 2249302, the call at +0x450), which asks "$ChangedDLC_ConfirmReset" for an owned DLC
    // whose plugin isn't loaded. With the fix, a look-up with no handler answers not loaded, except the main menu's DLC check, which
    // is answered loaded: with no handler yet the game can't know, and the reset prompt would be wrong for everyone with the DLC.
    namespace earlylookup
    {
        using Lookup = const void* (*)(const void*, const char*);
        Lookup g_original = nullptr;
        std::uintptr_t g_menuCheckReturn = 0;
        std::atomic<int> g_early{ 0 };
        constinit std::uint8_t g_loaded = 0;   // what the main menu's check gets: it only tests the answer for null

        const void* Detour(const void* a_handler, const char* a_name)
        {
            if (a_handler) return g_original(a_handler, a_name);
            const bool menu = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == g_menuCheckReturn;
            if (g_early.fetch_add(1) < 16)
                REX::WARN("early plugin lookup fix: the game looked for '{}' before its data handler existed; answered {} ([Game] bFixEarlyPluginLookup)",
                    a_name ? a_name : "", menu ? "loaded, the main menu's DLC check" : "not loaded");
            return menu ? &g_loaded : nullptr;
        }
    }

    void InstallEarlyPluginLookupFix()
    {
        if (!ngvr::GetSettings().fixEarlyPluginLookup) return;
        const std::uintptr_t fn = REL::ID{ 4476758 }.address();
        const std::uintptr_t menuCall = REL::ID{ 2249302 }.address() + 0x450;
        static constexpr std::uint8_t kExpect[]{ 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF2 };
        static constexpr std::uint8_t kMenu[]{ 0x48, 0x85, 0xC0, 0x0F, 0x95, 0x45, 0x6F };   // after the call: test rax,rax; setne [rbp+0x6f]
        const auto* call = reinterpret_cast<const std::uint8_t*>(menuCall);
        std::int32_t rel = 0;
        std::memcpy(&rel, call + 1, sizeof rel);
        const bool menuSame = call[0] == 0xE8 && menuCall + 5 + static_cast<std::intptr_t>(rel) == fn && std::memcmp(call + 5, kMenu, sizeof kMenu) == 0;
        if (std::memcmp(reinterpret_cast<const void*>(fn), kExpect, sizeof kExpect) != 0) {
            REX::WARN("early plugin lookup fix: the game's look-up of a plugin by name isn't as expected, so [Game] bFixEarlyPluginLookup does nothing");
            return;
        }
        earlylookup::g_menuCheckReturn = menuSame ? menuCall + 5 : 0;

        // The original: its first instruction (mov [rsp+8],rbx), then on at +5.
        std::uint8_t cave[]{ 0x48, 0x89, 0x5C, 0x24, 0x08, 0xE9, 0, 0, 0, 0,
            0xFF, 0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };   // and the jump to the detour, which may be far
        auto* mem = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(sizeof cave));
        const auto base = reinterpret_cast<std::uintptr_t>(mem);
        const auto back = static_cast<std::int32_t>(static_cast<std::intptr_t>(fn + 5) - static_cast<std::intptr_t>(base + 10));
        std::memcpy(cave + 6, &back, sizeof back);
        const auto detour = reinterpret_cast<std::uintptr_t>(&earlylookup::Detour);
        std::memcpy(cave + 16, &detour, sizeof detour);
        std::memcpy(mem, cave, sizeof cave);
        earlylookup::g_original = reinterpret_cast<earlylookup::Lookup>(base);

        std::uint8_t jump[5]{ 0xE9, 0, 0, 0, 0 };
        const auto r = static_cast<std::int32_t>(static_cast<std::intptr_t>(base + 10) - static_cast<std::intptr_t>(fn + 5));
        std::memcpy(jump + 1, &r, sizeof r);
        if (!REL::WriteSafe(fn, jump, sizeof jump)) { REX::WARN("early plugin lookup fix: couldn't write the look-up"); return; }
        REX::INFO("early plugin lookup fix: a look-up of a plugin before the game's data handler exists answers, not crashes{}",
            menuSame ? "" : " (the main menu's DLC check wasn't found, so it's answered not loaded too)");
    }

    // [UI] bHideCrosshair. The game's own switch, the Display menu's Crosshair: a pref named plain "bCrosshairEnabled", with no section
    // (found by listing INIPrefSettingCollection at load). Off, the HUD draws no crosshair and still shows the loot list and prompts.
    // Cutting the crosshair's rectangle from the overlay ([HandHud]) missed it whenever it moved out of the rectangle read last.
    void ApplyCrosshair()
    {
        if (!ngvr::GetSettings().hideCrosshair) return;
        auto* setting = RE::GetINISetting("bCrosshairEnabled");
        if (!setting) { REX::WARN("crosshair: bCrosshairEnabled not found; [UI] bHideCrosshair is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(false);
        REX::INFO("crosshair: off ([UI] bHideCrosshair)");
    }

    // [Game] bNoScreenBlood: the game's screen blood splatter, drawn over the whole picture when the player is hurt; the same in both eyes,
    // it sits at infinity. bBloodSplatterEnabled:ScreenSplatter is read once, by the splatter's init as the renderer starts (re/text.asm
    // 0x140376500, ID 2194784), into a byte (ID 4796957) that adding a splatter (0x140376340, 2194782) checks first. That init runs
    // before GameDataReady, so the setting is too late alone: the byte is cleared too.
    void ApplyScreenBlood()
    {
        if (!ngvr::GetSettings().noScreenBlood) return;
        if (auto* setting = RE::GetINISetting("bBloodSplatterEnabled:ScreenSplatter")) {
            ngvr::hands::KeepOutOfPrefs(setting);
            setting->SetBinary(false);
        }
        auto* const enabled = reinterpret_cast<std::uint8_t*>(REL::ID{ 4796957 }.address());
        const bool was = *enabled != 0;
        *enabled = 0;
        REX::INFO("screen blood: off, the game's splatter {} ([Game] bNoScreenBlood)", was ? "was on" : "already off");
    }

    // [UI] bSkipFeaturedItems: the screen a legendary item opens when it's first picked up (the inspect screen, the item turning beside
    // Vault Boy, the game paused) comes from the default object FeaturedItem_DO, a keyword "to indicate a reference is a featured item,
    // triggering the inspect menu the first time the player activates it" (its description in Fallout4.exe). Its BGSDefaultObject is
    // made at 0x140085f30 by the constructor CommonLibF4 names (BGSDefaultObject::ctor, 2197003, 0x14041d860), and the game's seven
    // readers (re/text.asm, e.g. the pick-up at 0x140d63298) all take its form (+0x20, 0x1431ee278) and ask a reference whether it has
    // that keyword. Pointed at a new keyword that nothing carries, nothing is ever featured; the item is picked up as any other.
    void ApplyFeaturedItems()
    {
        if (!ngvr::GetSettings().skipFeaturedItems) { REX::INFO("featured items: [UI] bSkipFeaturedItems=0, a legendary item's first pick-up shows its screen"); return; }
        auto* list = RE::BGSDefaultObject::GetSingleton();
        RE::BGSDefaultObject* featured = nullptr;
        if (list) for (auto* d : *list) if (d && d->formEditorID == "FeaturedItem_DO") { featured = d; break; }
        if (!featured) { REX::WARN("featured items: no default object FeaturedItem_DO; [UI] bSkipFeaturedItems is ignored"); return; }
        auto* factory = RE::IFormFactory::GetFormFactories()[std::to_underlying(RE::ENUM_FORM_ID::kKYWD)];
        auto* none = factory ? factory->DoCreate() : nullptr;
        if (!none || none->GetFormType() != RE::ENUM_FORM_ID::kKYWD) { REX::WARN("featured items: couldn't make a keyword; [UI] bSkipFeaturedItems is ignored"); return; }
        const auto* was = featured->form;
        // [UI] sFeaturedKeep: base forms of these types that carry the keyword themselves are given the new one too, so they keep their
        // screen. A legendary item has it only from its legendary mod, never its base form (73 OMODs carry it), so it's still skipped.
        // Fallout4.esm's own: BOOK 127 (the perk magazines, whose screen is where their perk's text shows: the user's 2101 F10 had the
        // comic in BookMenu with no text), MISC 55 (the bobbleheads, quest items), WEAP 10 (the Deliverer, the Cryolator), ARMO 8, ALCH 3.
        std::string kept;
        if (auto* const handler = RE::TESDataHandler::GetSingleton(); handler && was) {
            const auto* const keyword = static_cast<const RE::BGSKeyword*>(was);
            const auto give = [&](auto* a_type, const char* a_name) {
                using T = std::remove_pointer_t<decltype(a_type)>;
                if (!ngvr::ui::NameInList(ngvr::GetSettings().featuredKeep, a_name)) return;
                int n = 0;
                for (auto* form : handler->GetFormArray<T>()) {
                    auto* const keywords = form ? static_cast<RE::BGSKeywordForm*>(form) : nullptr;
                    if (keywords && keywords->HasKeyword(keyword)) {
                        keywords->AddKeyword(static_cast<RE::BGSKeyword*>(none));
                        ++n;
                    }
                }
                kept += std::format("{}{} {}", kept.empty() ? "" : ", ", a_name, n);
            };
            give(static_cast<RE::TESObjectBOOK*>(nullptr), "BOOK");
            give(static_cast<RE::TESObjectMISC*>(nullptr), "MISC");
            give(static_cast<RE::AlchemyItem*>(nullptr), "ALCH");
            give(static_cast<RE::TESObjectWEAP*>(nullptr), "WEAP");
            give(static_cast<RE::TESObjectARMO*>(nullptr), "ARMO");
        }
        featured->form = none;
        REX::INFO("featured items: FeaturedItem_DO at {:p} was {:08X}, now a keyword only base forms of [UI] sFeaturedKeep carry ({}) ([UI] bSkipFeaturedItems)",
            static_cast<const void*>(featured), was ? was->GetFormID() : 0u, kept.empty() ? "none" : kept);
    }

    // [Game] sWeaponKeywords: keywords given to or taken from weapons once the game's data is ready, "weapon+keyword" or "weapon-keyword",
    // each plugin|id. The main quest's Institute rifle (05a665) carries s_40_RifleLaser, which no sound keyword map in any plugin names, so
    // it fired with no sound (the user's weapon test, 2026-11-22; run sndi26 against the other Institute rifle's sndi27); s_40_LaserInstitute
    // is its twin's. The Animatronic Alien Blaster's s_40_DLC04_AnimatronicTurret maps only the turret's NPC fire, a loop that went on
    // after the shot (sndaa); it takes the Alien Blaster's s_40_PistolAlienBlaster instead.
    void ApplyWeaponKeywords()
    {
        const std::string& list = ngvr::GetSettings().weaponKeywords;
        auto* const handler = RE::TESDataHandler::GetSingleton();
        if (list.empty() || !handler) return;
        std::string_view rest = list;
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const std::string_view pair = rest.substr(0, comma);
            rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
            // The weapon's id ends at the first character after its '|' that isn't a hex digit or a space: '+' gives, '-' takes away.
            std::size_t at = pair.find('|');
            if (at != std::string_view::npos)
                for (++at; at < pair.size() && (std::isxdigit(static_cast<unsigned char>(pair[at])) || pair[at] == ' '); ++at) {}
            const char op = at < pair.size() ? pair[at] : 0;
            const auto w = op ? ngvr::quick::FormKeysOf(pair.substr(0, at)) : std::vector<ngvr::quick::FormKey>{};
            const auto k = op ? ngvr::quick::FormKeysOf(pair.substr(at + 1)) : std::vector<ngvr::quick::FormKey>{};
            auto* const weapon = w.size() == 1 ? handler->LookupForm<RE::TESObjectWEAP>(w[0].id, w[0].plugin) : nullptr;
            auto* const keyword = k.size() == 1 ? handler->LookupForm<RE::BGSKeyword>(k[0].id, k[0].plugin) : nullptr;
            if ((op != '+' && op != '-') || !weapon || !keyword) {
                REX::WARN("weapons: '{}' in [Game] sWeaponKeywords: {}", pair, op != '+' && op != '-' ? "no + or - after the weapon" : !weapon ? "no such weapon" : "no such keyword");
                continue;
            }
            auto* const keywords = static_cast<RE::BGSKeywordForm*>(weapon);
            const bool had = keywords->HasKeyword(keyword);
            if (op == '+' && !had) keywords->AddKeyword(keyword);
            if (op == '-' && had) keywords->RemoveKeyword(keyword);
            REX::INFO("weapons: '{}' {:08X} {} '{}' {:08X} ([Game] sWeaponKeywords)", RE::TESFullName::GetFullName(*weapon), weapon->GetFormID(),
                op == '+' ? (had ? "has already" : "given the keyword") : (had ? "has the keyword taken away" : "never had"), keyword->formEditorID.c_str(), keyword->GetFormID());
        }
    }

    void OnMessage(F4SE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case F4SE::MessagingInterface::kPostLoad:
            REX::INFO("message: PostLoad (all plugins loaded)");
            break;
        case F4SE::MessagingInterface::kPostPostLoad:
            ngvr::api::OnPostPostLoad();   // what compatibility patches gave at their PostLoad, into the settings (Api.cpp)
            break;
        case F4SE::MessagingInterface::kGameDataReady: {
            // First use of Address Library IDs: proves the database loaded and the singletons resolve.
            const auto* main = RE::Main::GetSingleton();
            const auto* cam = RE::PlayerCamera::GetSingleton();
            const auto* rd = RE::BSGraphics::GetRendererData();
            REX::INFO("message: GameDataReady; Main {:p} hwnd {:p}, PlayerCamera {:p}, RendererData {:p} device {:p} swapchain {:p}",
                static_cast<const void*>(main), main ? static_cast<void*>(main->hwnd) : nullptr, static_cast<const void*>(cam),
                static_cast<const void*>(rd), rd ? static_cast<void*>(rd->device) : nullptr, rd ? static_cast<void*>(rd->renderWindow[0].swapChain) : nullptr);
            if (rd) ngvr::dlss::OnDevice(reinterpret_cast<ID3D11Device*>(rd->device), reinterpret_cast<void**>(const_cast<decltype(rd->renderWindow[0].swapChain)*>(&rd->renderWindow[0].swapChain)));
            ApplyGameSettings();
            ApplyAlwaysActive();
            ngvr::NoteGameDataReady();   // [General] bWatchFile: a change to NGVR.ini from here applies
            ApplyAutoAimWindow();
            ApplyPipboyEffects();
            ApplyCrosshair();
            ApplyScreenBlood();
            ApplyFeaturedItems();
            ApplyWeaponKeywords();
            ngvr::subtitles::OnGameData();
            ngvr::hands::OnGameData();
            ngvr::melee::InstallHooks();
            ngvr::softbody::InstallHooks();
            ngvr::physics::InstallHooks();
            ngvr::grab::InstallHooks();
            ngvr::workshop::OnGameData();
            ngvr::gamereticle::Register();   // [Scope] bGameReticle's menu
            ngvr::aimlog::OnGameData();
            if (ngvr::GetHeadset()) {
                ngvr::InstallPresentHook();
                ngvr::InstallCameraHook();
                ngvr::markers::Install();
                ngvr::questmarkers::Install();
                ngvr::dialogue::Install();
            }
            break;
        }
        case F4SE::MessagingInterface::kPreSaveGame:
            REX::INFO("message: PreSaveGame");
            ngvr::workshop::OnSaving(true);
            ngvr::grab::OnSaving(true);
            break;
        case F4SE::MessagingInterface::kPostSaveGame:
            REX::INFO("message: PostSaveGame");
            ngvr::workshop::OnSaving(false);
            ngvr::grab::OnSaving(false);
            break;
        case F4SE::MessagingInterface::kPreLoadGame:
            REX::INFO("message: PreLoadGame");
            ngvr::workshop::OnLoadStarting();
            ngvr::g_gameLoading = true;
            ngvr::physics::OnLoadStarting();
            ngvr::grab::OnLoadStarting();
            ngvr::reload::OnLoadStarting();
            ngvr::throwing::OnLoadStarting();
            ngvr::softbody::OnLoadStarting();
            ngvr::aggression::OnLoadStarting();
            ngvr::heldwalk::OnLoadStarting();
            ngvr::getup::OnLoadStarting();
            break;
        case F4SE::MessagingInterface::kPostLoadGame:
            REX::INFO("message: PostLoadGame");
            ngvr::g_gameLoading = false;
            ngvr::physics::OnLoadDone();
            ngvr::grab::OnLoadDone();
            ngvr::reload::OnLoadDone();
            ngvr::DebugGameLoaded();
            if (ngvr::GetSettings().recentreOnLoad) ngvr::RequestRecentre(true);
            break;
        case F4SE::MessagingInterface::kNewGame:
            REX::INFO("message: NewGame");
            ngvr::g_gameLoading = false;
            ngvr::grab::OnNewGame();
            ngvr::physics::OnLoadDone();
            ngvr::grab::OnLoadDone();
            ngvr::reload::OnLoadDone();
            ngvr::DebugGameLoaded();
            if (ngvr::GetSettings().recentreOnLoad) ngvr::RequestRecentre(true);
            break;
        default:
            break;
        }
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    // [Debug] iLogHistory: the earlier logs kept as NGVR.1.log and on, rotated as the log opens, so read before it is.
    const int logHistory = ngvr::PeekLogHistory();
    F4SE::Init(a_f4se, { .logName = "NGVR", .logRotate = static_cast<std::size_t>(logHistory), .trampoline = true, .trampolineSize = 8192 });  // call-site hooks need trampoline space; 14 bytes each, ~80 of them
    if (logHistory > 0) REX::INFO("log: the last {} logs kept, NGVR.1.log the newest ([Debug] iLogHistory)", logHistory);
    REX::INFO("NGVR {} loading; game {} runtime index {}", NGVR_VERSION_STRING,
        REX::FModule::GetExecutingModule().GetFileVersion(), static_cast<int>(REX::FModule::GetRuntimeIndex()));

    const auto& s = ngvr::LoadSettings();
    if (!s.enabled) {
        REX::INFO("[General] bEnabled=0: NGVR does nothing this run");
        return true;
    }
    if (s.harnessOnly) {
        REX::INFO("[General] bHarnessOnly=1: only the test harness this run");
        ngvr::InstallConsoleLog();   // [Debug] bLogConsole: the console's answers, so a flat control run can read the game's state
        F4SE::GetMessagingInterface()->RegisterListener([](F4SE::MessagingInterface::Message* a_msg) {
            if (a_msg->type == F4SE::MessagingInterface::kGameDataReady) ngvr::InstallHarnessPresentHook();
        });
        return true;
    }
    F4SE::GetMessagingInterface()->RegisterListener(OnMessage);
    ngvr::WatchSettingsFile();   // [General] bWatchFile: NGVR.ini saved while the game runs is read again
    ngvr::dxvkconfig::Apply();   // [Game] sDxvkCachedResources; before anything that may make a DXGI factory
    // The headset is opened now, before the renderer exists, so its eye size is known when the render targets are made.
    ngvr::InitHeadset();
    ngvr::dlss::Init();   // Streamline asks to start before the game's D3D calls
    ngvr::shaderpatch::Install();
    ngvr::hands::InstallPrefsGuard();   // before anything changes a game setting
    ngvr::uisize::Install();
    ngvr::InstallRenderTargetHooks();
    ngvr::InstallInputHooks();
    ngvr::aimblock::Install();
    ngvr::targetlock::Install();
    ngvr::shake::Install();
    ngvr::stealth::Install();
    ngvr::actions::Install();
    ngvr::panel::InstallHooks();
    ngvr::hands::InstallHooks();
    ngvr::laser::Install();      // the gun stick menu's laser switch, before the patches give theirs
    ngvr::vats::Install();       // before throwing's: its launch hook is also [VATS] bFireCrit's
    ngvr::throwing::Install();
    ngvr::lamp::Install();
    ngvr::particles::Install();
    ngvr::reload::InstallHooks();
    ngvr::panel::InstallMenuBlurPatch();
    ngvr::panel::InstallNoTestCard();
    ngvr::InstallGameSpeedPatches();
    ngvr::InstallPhysicsStepPatches();
    ngvr::InstallFractionalStep();
    ngvr::workshop::InstallPatches();
    InstallQuitMusicFix();
    InstallQuitVatsFix();
    InstallEarlyPluginLookupFix();
    ngvr::occluderfill::Install();   // [Game] bFastOccluderFill
    ngvr::visquery::Install();       // [Debug] bTraceVisQuery
    ngvr::fpcull::Install();         // [Game] bGuardFirstPersonCull, [Debug] bLogFirstPersonCull
    ngvr::effectclears::Install();   // [Game] bFastEffectClears
    ngvr::forever::AtLoad(ngvr::GetSettings().fixQuitHang);
    REX::INFO("quit hang fix: {}", ngvr::GetSettings().fixQuitHang ? "what NGVR holds of the game is never let go" : "off, so what NGVR holds of the game is let go at the unload");
    ngvr::InstallConsoleLog();
    ngvr::InstallListenerLog();
    ngvr::keyboard::Install();   // [Input] bKeyboard, and [Debug] bLogTextInput's log
    ngvr::benchexit::Install();   // [UI] bBenchQuickExit
    ngvr::minigames::Install();   // [Lockpick] bSkip, [Terminal] bSkipHacking
    ngvr::book::Install();        // [Book] bWorld
    ngvr::prompts::Install();     // [Prompts] bFixAfterAdvance
    ngvr::subtitles::Install();   // [Subtitles] bOwn: after Prompts', so its own hook on HUDMenu's advance runs inside this one
    if (s.scopeSightedForScripts) {
        const auto* papyrus = F4SE::GetPapyrusInterface();
        if (!papyrus || !papyrus->Register(ngvr::scope::RegisterPapyrus)) REX::ERROR("scope: no Papyrus interface; [Scope] bSightedForScripts does nothing");
    }
    REX::INFO("NGVR loaded");
    return true;
}
