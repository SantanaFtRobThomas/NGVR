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
#include "DxgiFactory.h"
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
        // cosine id 4784981 is cached before GameDataReady, so write it; 0 gives 2 as the float dot rounds to 1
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

    // read as the screen draws (0x140a3dab8): set, image-space effect 72 replaces 66, EFFECT_PIPBOY_SCREEN (RenderEffect, id 2316595)
    void ApplyPipboyEffects()
    {
        if (ngvr::GetSettings().pipboyScreenEffects) return;
        auto* setting = RE::GetINISetting("bPipboyDisableFX:Pipboy");
        if (!setting) { REX::WARN("pipboy: bPipboyDisableFX:Pipboy not found; [Pipboy] bScreenEffects=0 is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(true);
        REX::INFO("pipboy: its screen effect is off ([Pipboy] bScreenEffects=0)");
    }

    // with bAlwaysActive:General 0 an unfocused game's main loop draws nothing (0x140c3158f) and SteamVR aborted; not a pref, never written back
    void ApplyAlwaysActive()
    {
        if (!ngvr::GetSettings().alwaysActive) return;
        auto* setting = RE::GetINISetting("bAlwaysActive:General");
        if (!setting) { REX::WARN("always active: bAlwaysActive:General not found; [Game] bAlwaysActive is ignored"); return; }
        const bool was = setting->GetBinary();
        setting->SetBinary(true);
        REX::INFO("always active: the game keeps running when its window isn't the active one ([Game] bAlwaysActive; it was {})", was ? 1 : 0);
    }

    // only read in the auto-aim pick (id 2233942, 0x140da2efb); flat is 6 or 7, FO4VR 1.2.72's pick (0x140f7a870) uses 25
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

    // the exit deletes region state id 4796421 before cells unload, and GetMusicType (id 2200270, 0x1404cb273) reads its +0x50 unchecked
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

    // the exit nulls VATS (0x1430f9fd0) before cells unload, a sitter's update calls GetUpdateMult on it; 1.0 is its normal-rate answer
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

    // data handler id 4796135 starts null; the menu's DLC check says loaded, else every DLC owner sees a reset prompt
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

        // the original's first instruction (mov [rsp+8],rbx), then on at +5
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

    // a pref with no section, found listing INIPrefSettingCollection; cutting the crosshair from the overlay missed it whenever it moved
    void ApplyCrosshair()
    {
        if (!ngvr::GetSettings().hideCrosshair) return;
        auto* setting = RE::GetINISetting("bCrosshairEnabled");
        if (!setting) { REX::WARN("crosshair: bCrosshairEnabled not found; [UI] bHideCrosshair is ignored"); return; }
        ngvr::hands::KeepOutOfPrefs(setting);
        setting->SetBinary(false);
        REX::INFO("crosshair: off ([UI] bHideCrosshair)");
    }

    // read once at renderer start (id 2194784, before GameDataReady) into byte id 4796957, so the byte is cleared too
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

    // all seven readers (e.g. pick-up 0x140d63298) test the default object's keyword, so a keyword nothing carries features nothing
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
        // legendaries get the keyword only from their mod (73 OMODs), never the base form, so they're still skipped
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
            if (REX::W32::GetModuleHandleW(L"XDI.dll")) REX::INFO("xdi: Extended Dialogue Interface is loaded");
            else REX::WARN("xdi: Extended Dialogue Interface (XDI.dll) isn't loaded: conversations use the game's own wheel, which NGVR isn't made for; the guide has the link");
            break;
        case F4SE::MessagingInterface::kPostPostLoad:
            ngvr::api::OnPostPostLoad();
            break;
        case F4SE::MessagingInterface::kGameDataReady: {
            // first Address Library use: the log proves the database loaded and the singletons resolve
            const auto* main = RE::Main::GetSingleton();
            const auto* cam = RE::PlayerCamera::GetSingleton();
            const auto* rd = RE::BSGraphics::GetRendererData();
            REX::INFO("message: GameDataReady; Main {:p} hwnd {:p}, PlayerCamera {:p}, RendererData {:p} device {:p} swapchain {:p}",
                static_cast<const void*>(main), main ? static_cast<void*>(main->hwnd) : nullptr, static_cast<const void*>(cam),
                static_cast<const void*>(rd), rd ? static_cast<void*>(rd->device) : nullptr, rd ? static_cast<void*>(rd->renderWindow[0].swapChain) : nullptr);
            if (rd) ngvr::dlss::OnDevice(reinterpret_cast<ID3D11Device*>(rd->device), reinterpret_cast<void**>(const_cast<decltype(rd->renderWindow[0].swapChain)*>(&rd->renderWindow[0].swapChain)));
            ApplyGameSettings();
            ApplyAlwaysActive();
            ngvr::NoteGameDataReady();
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
            ngvr::gamereticle::Register();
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
    // read before F4SE::Init, which rotates the old logs as it opens the new one
    const int logHistory = ngvr::PeekLogHistory();
    // call-site hooks need trampoline space; 14 bytes each, ~80 of them
    F4SE::Init(a_f4se, { .logName = "NGVR", .logRotate = static_cast<std::size_t>(logHistory), .trampoline = true, .trampolineSize = 8192 });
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
    ngvr::WatchSettingsFile();
    ngvr::dxvkconfig::Apply();   // [Game] sDxvkCachedResources; before anything that may make a DXGI factory
    // before the renderer exists, so the eye size is known when the render targets are made
    ngvr::InitHeadset();
    ngvr::dlss::Init();   // before the game's D3D calls, as Streamline asks
    ngvr::dxgifactory::Install();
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
    ngvr::occluderfill::Install();
    ngvr::visquery::Install();
    ngvr::fpcull::Install();
    ngvr::effectclears::Install();
    ngvr::forever::AtLoad(ngvr::GetSettings().fixQuitHang);
    REX::INFO("quit hang fix: {}", ngvr::GetSettings().fixQuitHang ? "what NGVR holds of the game is never let go" : "off, so what NGVR holds of the game is let go at the unload");
    ngvr::InstallConsoleLog();
    ngvr::InstallListenerLog();
    ngvr::keyboard::Install();
    ngvr::benchexit::Install();
    ngvr::minigames::Install();
    ngvr::book::Install();
    ngvr::prompts::Install();
    ngvr::subtitles::Install();   // [Subtitles] bOwn: after Prompts', so its own hook on HUDMenu's advance runs inside this one
    if (s.scopeSightedForScripts) {
        const auto* papyrus = F4SE::GetPapyrusInterface();
        if (!papyrus || !papyrus->Register(ngvr::scope::RegisterPapyrus)) REX::ERROR("scope: no Papyrus interface; [Scope] bSightedForScripts does nothing");
    }
    REX::INFO("NGVR loaded");
    return true;
}
