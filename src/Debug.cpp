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

    namespace
    {
        // [Debug] bLogListener. BSXAudio2AudioListener::SetPosition, slot 1 of CommonLibF4's VTABLE::BSXAudio2AudioListener (ID 366547,
        // 0x142679cb8, whose RTTI in the exe is .?AVBSXAudio2AudioListener@@), 0x141649eb0. Logged after the game's own call, with the
        // orientation the listener then holds.
        REL::THookVFT<void(RE::BSXAudio2AudioListener*, const RE::NiPoint3&)>* g_listenerHook = nullptr;
        std::mutex   g_listenerMutex;
        RE::NiPoint3 g_listenerAt{};
        bool         g_listenerSeen = false;
        void HookedListenerSetPosition(RE::BSXAudio2AudioListener* a_this, const RE::NiPoint3& a_pos)
        {
            (*g_listenerHook)(a_this, a_pos);
            { std::scoped_lock l(g_listenerMutex); g_listenerAt = a_pos; g_listenerSeen = true; }
            if (!GetSettings().logListener) return;
            static auto s_last = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - s_last < std::chrono::seconds(1)) return;
            s_last = now;
            const auto dist = [](const RE::NiPoint3& a, const RE::NiPoint3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); };
            RE::NiPoint3 player{}, camera{};
            if (auto* p = RE::PlayerCharacter::GetSingleton()) player = p->data.location;
            if (auto* c = RE::PlayerCamera::GetSingleton(); c && c->cameraRoot) camera = c->cameraRoot->world.translate;
            const auto& f = a_this->m_frontOrientation;
            const auto& t = a_this->m_topOrientation;
            const auto& x = a_this->m_x3DListener;
            REX::INFO("debug: the sound listener at ({:.1f} {:.1f} {:.1f}), front ({:.2f} {:.2f} {:.2f}) top ({:.2f} {:.2f} {:.2f}); the player at ({:.1f} {:.1f} {:.1f}), {:.1f} off; the camera root at ({:.1f} {:.1f} {:.1f}), {:.1f} off; X3DAudio's: at ({:.1f} {:.1f} {:.1f}), front ({:.2f} {:.2f} {:.2f}) top ({:.2f} {:.2f} {:.2f}) velocity ({:.1f} {:.1f} {:.1f})",
                a_pos.x, a_pos.y, a_pos.z, f.x, f.y, f.z, t.x, t.y, t.z, player.x, player.y, player.z, dist(a_pos, player), camera.x, camera.y, camera.z, dist(a_pos, camera),
                x.position.x, x.position.y, x.position.z, x.orientFront.x, x.orientFront.y, x.orientFront.z, x.orientTop.x, x.orientTop.y, x.orientTop.z, x.velocity.x, x.velocity.y, x.velocity.z);
        }
    }

    namespace
    {
        // [Debug] bLogListener also logs the game's X3DAudioCalculate calls (its import from X3DAudio1_7.dll, Wine's own under Proton):
        // what the game asks for an emitter, its distance curve and scaler, and the volumes that come back. Rate-limited: near emitters
        // (under 400 units) and far ones (over 800) each at most every half second, 60 lines of each.
        using X3DCalculate = void(__stdcall*)(const std::uint8_t*, const REX::W32::X3DAUDIO_LISTENER*, const REX::W32::X3DAUDIO_EMITTER*, std::uint32_t, REX::W32::X3DAUDIO_DSP_SETTINGS*);
        X3DCalculate g_x3dCalculate = nullptr;
        // Set by the explosion log at an explosion's first update, under the X3DAudio hook's mutex.
        std::chrono::steady_clock::time_point                                         g_blastUntil{};
        float                                                                         g_blastDistance = 0.0f;
        int                                                                           g_blastSaid = 0;
        std::unordered_map<const void*, std::chrono::steady_clock::time_point>        g_blastEmitters;
        std::mutex                                                                    g_blastMutex;
        void __stdcall HookedX3DCalculate(const std::uint8_t* a_instance, const REX::W32::X3DAUDIO_LISTENER* a_listener, const REX::W32::X3DAUDIO_EMITTER* a_emitter, std::uint32_t a_flags,
            REX::W32::X3DAUDIO_DSP_SETTINGS* a_dsp)
        {
            g_x3dCalculate(a_instance, a_listener, a_emitter, a_flags, a_dsp);
            if (!a_listener || !a_emitter || !a_dsp) return;
            const auto& l = a_listener->position;
            const auto& e = a_emitter->position;
            const float d = std::sqrt((e.x - l.x) * (e.x - l.x) + (e.y - l.y) * (e.y - l.y) + (e.z - l.z) * (e.z - l.z));
            const int kind = d < 400.0f ? 0 : d > 800.0f ? 1 : -1;
            static std::chrono::steady_clock::time_point s_last[2]{};
            static int s_said[2]{};
            bool blast = false;
            {
                std::scoped_lock l2(g_blastMutex);
                const auto now = std::chrono::steady_clock::now();
                // Within two seconds of an explosion's first update ([Debug] bLogExplosions), every emitter as far off as it (within 60
                // units), each at most every 0.4 s, 30 lines an explosion: the blast's own sounds, whatever the rate limit below.
                if (now < g_blastUntil && std::abs(d - g_blastDistance) < 60.0f && g_blastSaid < 30) {
                    auto& seen = g_blastEmitters[a_emitter];
                    if (seen == std::chrono::steady_clock::time_point{} || now - seen > std::chrono::milliseconds(400)) { seen = now; ++g_blastSaid; blast = true; }
                }
                if (!blast) {
                    if (kind < 0 || s_said[kind] >= 60 || now - s_last[kind] < std::chrono::milliseconds(500)) return;
                    s_last[kind] = now;
                    ++s_said[kind];
                }
            }
            const auto points = [](const REX::W32::X3DAUDIO_DISTANCE_CURVE* a_curve) {
                if (!a_curve || !a_curve->points) return std::string("default");
                std::string out;
                for (std::uint32_t i = 0; i < a_curve->pointCount && i < 8; ++i) out += std::format("{}{:.2f}:{:.2f}", i ? " " : "", a_curve->points[i].distance, a_curve->points[i].dspSetting);
                return out;
            };
            float sum = 0.0f, most = 0.0f;
            const std::uint32_t n = a_dsp->srcChannelCount * a_dsp->dstChannelCount;
            if (a_dsp->matrixCoefficients && (a_flags & 1))
                for (std::uint32_t i = 0; i < n && i < 64; ++i) { sum += a_dsp->matrixCoefficients[i]; most = std::max(most, a_dsp->matrixCoefficients[i]); }
            REX::INFO("debug: X3DAudio, {} {} {:.0f} units off: flags {:#x}, channels {} to {}, scaler {:.1f}, inner radius {:.1f}, curve {}; got matrix sum {:.4f} most {:.4f}, distance {:.1f}, delay {:.4f}, doppler {:.3f}; "
                      "LPF direct {:.3f} (curve {}), LPF reverb {:.3f} (curve {}), reverb {:.3f} (curve {}), LFE curve {}",
                blast ? "the blast's emitter" : "an emitter", static_cast<const void*>(a_emitter), d, a_flags, a_dsp->srcChannelCount, a_dsp->dstChannelCount, a_emitter->curveDistanceScaler,
                a_emitter->innerRadius, points(a_emitter->volumeCurve), sum, most, a_dsp->emitterToListenerDistance, a_dsp->delayTimes && (a_flags & 2) ? a_dsp->delayTimes[0] : -1.0f,
                a_dsp->dopplerFactor, a_dsp->lpfDirectCoefficient, points(a_emitter->lpfDirectCurve), a_dsp->lpfReverbCoefficient, points(a_emitter->lpfReverbCurve), a_dsp->reverbLevel,
                points(a_emitter->reverbCurve), points(a_emitter->lfeCurve));
        }
    }

    namespace
    {
        // [Debug] bLogExplosions. Explosion::Update, slot 0xC7 of CommonLibF4's VTABLE::Explosion (ID 1408942, 0x14257c7f0, whose RTTI in
        // the exe is .?AVExplosion@@), 0x140e265d0. Each explosion logged at its first update and once past half a second of age.
        REL::THookVFT<void(RE::Explosion*, float)>* g_explosionHook = nullptr;
        void HookedExplosionUpdate(RE::Explosion* a_this, float a_delta)
        {
            const float before = a_this ? a_this->age : 0.0f;
            (*g_explosionHook)(a_this, a_delta);
            if (!a_this) return;
            const float age = a_this->age;
            const bool first = a_this->frameCount <= 1 && before == 0.0f;
            if (!first && !(before < 0.5f && age >= 0.5f)) return;
            static int s_said = 0;
            if (s_said++ > 40) return;
            RE::NiPoint3 listener{};
            bool seen = false;
            { std::scoped_lock l(g_listenerMutex); listener = g_listenerAt; seen = g_listenerSeen; }
            const auto& at = a_this->data.location;
            const float dx = at.x - listener.x, dy = at.y - listener.y, dz = at.z - listener.z;
            if (first) {
                std::scoped_lock l(g_blastMutex);
                g_blastUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
                g_blastDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
                g_blastSaid = 0;
                g_blastEmitters.clear();
            }
            auto* const base = a_this->GetObjectReference();
            auto* const expl = base ? base->As<RE::BGSExplosion>() : nullptr;
            const auto id = [](const RE::TESForm* a_form) { return a_form ? a_form->GetFormID() : 0u; };
            std::string handles;
            for (auto& h : a_this->soundHandles) handles += std::format(" {:#x}:{}{}", h.soundID, static_cast<int>(h.state), h.soundID != 0xFFFFFFFF && h.IsPlaying() ? " playing" : "");
            RE::NiPoint3 node = at;
            if (auto* const obj = a_this->Get3D()) node = obj->world.translate;
            REX::INFO("debug: explosion {:08X} ({:08X}) age {:.2f}: at ({:.0f} {:.0f} {:.0f}), its 3D at ({:.0f} {:.0f} {:.0f}), {:.0f} units from the listener{}; sounds {:08X} and {:08X}, level {}; audio lifetime {:.2f}, flags {:#x}; handles{}",
                id(a_this), id(base), age, at.x, at.y, at.z, node.x, node.y, node.z, std::sqrt(dx * dx + dy * dy + dz * dz), seen ? "" : " (none seen yet)", id(expl ? expl->data.sound1 : nullptr),
                id(expl ? expl->data.sound2 : nullptr), expl ? static_cast<int>(expl->data.soundLevel.underlying()) : -1, a_this->audioLifetime, a_this->flags.underlying(), handles.empty() ? " none" : handles);
        }
    }

    void InstallListenerLog()
    {
        const auto& s = GetSettings();
        if (!s.logListener && !s.logExplosions) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("debug: the listener log is only known for 1.11.240"); return; }
        static REL::THookVFT<void(RE::BSXAudio2AudioListener*, const RE::NiPoint3&)> hook{ "BSXAudio2AudioListener::SetPosition",
            REL::Offset{ RE::VTABLE::BSXAudio2AudioListener[0].offset() }, 1, &HookedListenerSetPosition };
        g_listenerHook = &hook;
        REX::INFO("debug: listener log {}", hook.Init() && hook.Enable() ? "on" : "FAILED");
        if (s.logListener) {
            const auto old = REX::FModule::GetExecutingModule().SetImportFunctionPointer("X3DAudioCalculate", "X3DAudio1_7.dll", reinterpret_cast<void*>(&HookedX3DCalculate));
            g_x3dCalculate = reinterpret_cast<X3DCalculate>(old);
            REX::INFO("debug: X3DAudioCalculate import {}", old ? "hooked" : "NOT FOUND");
        }
        if (!s.logExplosions) return;
        static REL::THookVFT<void(RE::Explosion*, float)> explosion{ "Explosion::Update", REL::Offset{ RE::VTABLE::Explosion[0].offset() }, 0xC7, &HookedExplosionUpdate };
        g_explosionHook = &explosion;
        REX::INFO("debug: explosion log {}", explosion.Init() && explosion.Enable() ? "on" : "FAILED");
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
