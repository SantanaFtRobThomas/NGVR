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
                REX::INFO("debug: console '{}'", cmd);
                RE::Console::ExecuteCommand(std::string(cmd).c_str());
            }
        }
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
