#include "Debug.h"

#include <charconv>
#include "Config.h"

namespace ngvr
{
    namespace
    {
        std::atomic<bool>     g_started{ false }, g_quit{ false };
        std::atomic<int>      g_menuFrames{ 0 };
        std::chrono::steady_clock::time_point g_startTime;
        std::atomic<bool>     g_loadedPending{ false };
        std::chrono::steady_clock::time_point g_loadedTime;

        void RunCommands(const std::string& a_list)
        {
            std::string_view rest = a_list;
            while (!rest.empty()) {
                const auto semi = rest.find(';');
                auto cmd = config::trim(rest.substr(0, semi));
                rest.remove_prefix(semi == std::string_view::npos ? rest.size() : semi + 1);
                if (cmd.empty()) continue;
                // "ngvr.showmenu Name": the menu opened as the game opens it, through the UI message queue (AddMessage, Address Library
                // 2284929, 0x141a89630; its queue the pointer at 4796377, 0x1430e8b20: the game's call at 0x1402d42c1 loads it into rcx,
                // a menu name into rdx and 1, show, into r8d). For menus no console command opens, such as the console itself.
                if (constexpr std::string_view show = "ngvr.showmenu "; cmd.starts_with(show)) {
                    const std::string name(config::trim(cmd.substr(show.size())));
                    const bool queued = QueueMenuMessage(name.c_str(), 1);
                    REX::INFO("debug: showing the menu '{}'{}", name, queued ? "" : ": no message queue");
                    continue;
                }
                REX::INFO("debug: console '{}'", cmd);
                RE::Console::ExecuteCommand(std::string(cmd).c_str());
            }
        }
    }

    namespace
    {
        // [Debug] bLogConsole: ConsoleLog's printf (Address Library 2248591, 0x14103c0c0 in 1.11.240; CommonLibF4's ConsoleLog::Print) hands
        // its finished line to AddString (2248593) at +0xA0. The console commands' own output goes through it, e.g. StartWorkshop's
        // "Started Workshop mode on Workshop %s(%08x)." (re/text.asm 0x14060035d to 0x14060036d).
        REL::THook<void(void*, const char*)>* g_consoleHook = nullptr;
        void HookedConsoleLine(void* a_log, const char* a_line)
        {
            if (a_line) {
                std::string_view line{ a_line };
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.remove_suffix(1);
                REX::INFO("console: {}", line);
            }
            (*g_consoleHook)(a_log, a_line);
        }
    }

    // Through the UI message queue: AddMessage, Address Library 2284929, 0x141a89630; its queue the pointer at 4796377, 0x1430e8b20 (the
    // game's call at 0x1402d42c1 loads it into rcx, a menu name into rdx and 1, show, into r8d).
    bool QueueMenuMessage(const char* a_menu, int a_type)
    {
        auto* const queue = *reinterpret_cast<RE::UIMessageQueue**>(REL::ID{ 4796377 }.address());
        if (!queue) return false;
        using AddMessage = void (*)(RE::UIMessageQueue*, const RE::BSFixedString&, RE::UI_MESSAGE_TYPE);
        static REL::Relocation<AddMessage> add{ REL::ID{ 2284929 } };
        add(queue, RE::BSFixedString(a_menu), static_cast<RE::UI_MESSAGE_TYPE>(a_type));
        return true;
    }

    void InstallConsoleLog()
    {
        if (!GetSettings().logConsole) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("debug: the console log is only known for 1.11.240"); return; }
        const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2248591 } }.address() + 0xA0;
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(site);
        const auto called = site + 5 + *reinterpret_cast<const std::int32_t*>(bytes + 1);
        if (bytes[0] != 0xE8 || called != REL::Relocation<std::uintptr_t>{ REL::ID{ 2248593 } }.address()) { REX::WARN("debug: the console's print isn't where expected; no console log"); return; }
        static REL::THook<void(void*, const char*)> hook{ "console log", REL::ID{ 2248591 }, 0xA0, &HookedConsoleLine };
        g_consoleHook = &hook;
        REX::INFO("debug: console log {}", hook.Init() && hook.Enable() ? "on" : "FAILED");
    }

    std::atomic<bool> g_loadedEver{ false };
    void DebugGameLoaded()
    {
        g_loadedTime = std::chrono::steady_clock::now();
        g_loadedEver = true;
        if (GetSettings().loadedCommands.empty()) return;
        g_loadedPending = true;
    }

    float DebugSecondsSinceLoad()
    {
        if (!g_loadedEver) return -1;
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count();
    }

    void DebugFrame()
    {
        const auto& s = GetSettings();
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        if (g_loadedPending && std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= s.loadedDelaySeconds) {
            g_loadedPending = false;
            REX::INFO("debug: game loaded {} s ago; running [Debug] sLoadedCommands", s.loadedDelaySeconds);
            task->AddTask([cmds = s.loadedCommands] { RunCommands(cmds); });
        }
        static bool s_laterDone = false;
        if (!s_laterDone && !s.laterCommands.empty() && g_loadedEver && std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= s.laterDelaySeconds) {
            s_laterDone = true;
            REX::INFO("debug: game loaded {} s ago; running [Debug] sLaterCommands", s.laterDelaySeconds);
            task->AddTask([cmds = s.laterCommands] { RunCommands(cmds); });
        }
        // Commands at their own times, for what has to happen in order while the fake input plays: "30:player.equipitem 463F|40:player.equipitem 4822".
        static std::size_t s_timedAt = 0;
        if (g_loadedEver && s_timedAt < s.timedCommands.size()) {
            const std::string_view rest = std::string_view{ s.timedCommands }.substr(s_timedAt);
            const auto colon = rest.find(':');
            if (colon == std::string_view::npos) s_timedAt = s.timedCommands.size();
            else {
                float when = 0;
                std::from_chars(rest.data(), rest.data() + colon, when);
                if (std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= when) {
                    const auto bar = rest.find('|');
                    const std::string command{ rest.substr(colon + 1, bar == std::string_view::npos ? std::string_view::npos : bar - colon - 1) };
                    s_timedAt = bar == std::string_view::npos ? s.timedCommands.size() : s_timedAt + bar + 1;
                    REX::INFO("debug: at {} s, {}", when, command);
                    task->AddTask([command] { RunCommands(command); });
                }
            }
        }
        // Settings changed at their own times, as the menu changes them: "15:Body.bFrikPosture=1|20:Hands.bHandDamping=0".
        static std::size_t s_settingAt = 0;
        if (g_loadedEver && s_settingAt < s.timedSettings.size()) {
            const std::string_view rest = std::string_view{ s.timedSettings }.substr(s_settingAt);
            const auto colon = rest.find(':');
            if (colon == std::string_view::npos) s_settingAt = s.timedSettings.size();
            else {
                float when = 0;
                std::from_chars(rest.data(), rest.data() + colon, when);
                if (std::chrono::duration<float>(std::chrono::steady_clock::now() - g_loadedTime).count() >= when) {
                    const auto bar = rest.find('|');
                    const std::string_view change = rest.substr(colon + 1, bar == std::string_view::npos ? std::string_view::npos : bar - colon - 1);
                    s_settingAt = bar == std::string_view::npos ? s.timedSettings.size() : s_settingAt + bar + 1;
                    const auto dot = change.find('.'), eq = change.find('=');
                    REX::INFO("debug: at {} s, the setting {}", when, change);
                    if (dot != std::string_view::npos && eq != std::string_view::npos && dot < eq)
                        ApplySetting(change.substr(0, dot), change.substr(dot + 1, eq - dot - 1), change.substr(eq + 1));
                    else REX::WARN("debug: '{}' isn't Section.key=value", change);
                    if (s_settingAt >= s.timedSettings.size() && s.saveTimedSettings) SaveSettings();
                }
            }
        }
        if (s.startupCommands.empty() && s.quitAfterSeconds <= 0) return;
        if (!g_started) {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->GetMenuOpen(RE::BSFixedString("MainMenu"))) { g_menuFrames = 0; return; }
            if (++g_menuFrames < s.startupDelayFrames) return;
            g_started = true;
            g_startTime = std::chrono::steady_clock::now();
            REX::INFO("debug: main menu up for {} frames; running [Debug] sStartupCommands", s.startupDelayFrames);
            task->AddTask([cmds = s.startupCommands] { RunCommands(cmds); });
            return;
        }
        if (s.quitAfterSeconds > 0 && !g_quit) {
            const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_startTime).count();
            if (elapsed >= s.quitAfterSeconds) {
                g_quit = true;
                REX::INFO("debug: {:.0f} s since the startup commands; quitting (qqq)", elapsed);
                task->AddTask([] { RE::Console::ExecuteCommand("qqq"); });
            }
        }
    }
}
