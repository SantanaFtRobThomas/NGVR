// Subtitles.cpp - the game's subtitles in VR.
//
// [Subtitles] iDialogue and iGeneral: the game's own switches, Settings > Interface > Dialogue Subtitles and General Subtitles, are the
// prefs bDialogueSubtitles:Interface and bGeneralSubtitles:Interface (their names in Fallout4.exe's strings). -1 leaves each as the game
// has it; 0 or 1 sets it at load, kept out of Fallout4Prefs.ini (hands::KeepOutOfPrefs), so the flat game keeps the player's own. With
// Dialogue Subtitles off the game hands the HUD no line and keeps none in its own list (SubtitleManager stayed empty, skp3; it held
// each line with it on, skp4).
//
// [Subtitles] bOwn: FO4VR hangs its subtitles low in front of you, on a panel that turns with the head but lags behind it (its
// world_HMD_info's subtitle strip, 24 to 50 degrees below the eyes, on UprightHmdLagNode). Flat, the line is in the HUD with the rest,
// and in a conversation it sits where XDI's choices do: in the HUD's layer the two overlap (the line 364 534 552 53 in stage units, the
// choices 277 483 721 175) and cross-fade for 0.4 s (skp1, skp2), so it can't be cut out on its own as the hand HUD's pieces are. So NGVR
// draws it itself (Menu.cpp's picture, the game's own font, the HUD's colour), with the speaker's name over it and, while the line can be
// skipped, SKIP with the glyph of the control that presses the pad's A (Prompts' route, NVVR's glyphs) under it. The game's line is read
// from the HUD as each of its advances ends (its text, speaker and fade, as FallUI's HUD has them too), then kept out of the HUD's
// picture: hidden and the movie captured again, and shown again before the next advance, so the HUD's own code always sees it as it
// left it.
//
// [Subtitles] bLog: as each changes, a conversation's state as MenuTopicManager has it (CommonLibF4's names: menuOpen +0x4C, canSkip
// +0x4E, allowInput +0x55, buttonShowTimer +0x38, the speaker's handle +0x14; the singleton is Address Library 4796064, 0x1430e6e50,
// whose +0x4C and +0x4E the game reads together at 0x1404ff05a), DialogueMenu's choices (XDI's List_mc, the game's Menu_mc), the HUD's
// line (BottomCenterGroup_mc.SubtitleText_mc), the game's list of lines being said, and NGVR's panel.
#include "Subtitles.h"

#include "Config.h"
#include "GfxValue.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "MenuRef.h"
#include "PoseMath.h"
#include "SubtitlesLogic.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <format>
#include <mutex>
#include <string>

namespace ngvr::subtitles
{
    namespace
    {
        using GV = Scaleform::GFx::Value;
        using gfx::Num;
        using Clock = std::chrono::steady_clock;

        constexpr const char* kLinePath = "root.BottomCenterGroup_mc.SubtitleText_mc";

        std::atomic<bool> g_asked{ false };

        std::mutex        g_lineMutex;
        Line              g_line;
        bool              g_lineUp = false;
        Clock::time_point g_lineAt{};   // as the HUD last advanced: a line it hasn't advanced over for kStale isn't shown
        constexpr auto    kStale = std::chrono::milliseconds(500);

        bool g_hidden = false;   // the HUD's line hidden by bOwn after an advance, to be shown again before the next (the UI thread's)

        Lag               g_lag;   // the render thread's
        Clock::time_point g_lagAt{};

        void Apply(const char* a_name, int a_value, const char* a_key)
        {
            if (a_value < 0) return;
            auto* setting = RE::GetINISetting(a_name);
            if (!setting) { REX::WARN("subtitles: {} not found; [Subtitles] {} is ignored", a_name, a_key); return; }
            const bool was = setting->GetBinary();
            hands::KeepOutOfPrefs(setting);
            setting->SetBinary(a_value != 0);
            REX::INFO("subtitles: {} was {}, now {} ([Subtitles] {})", a_name, was ? 1 : 0, a_value != 0 ? 1 : 0, a_key);
        }

        std::string Text(GV& a_field)
        {
            GV text;
            if (!a_field.IsObject() || !a_field.GetMember("text", &text) || !text.IsString()) return {};
            std::string s = text.GetString();
            for (auto& c : s) if (c == '\r') c = '\n';
            return s;
        }

        bool Blank(const std::string& a_s) { return a_s.find_first_not_of(" \n\t") == std::string::npos; }

        std::string Logged(std::string a_s)
        {
            for (auto& c : a_s) if (c == '\n') c = '|';
            return a_s;
        }

        // An element's showing (visible, alpha) and bounds in its root's stage units, or "-" if the movie hasn't it.
        std::string Shape(Scaleform::GFx::Movie* a_movie, const char* a_path)
        {
            GV v, root, vis, alpha, rect, x, y, w, h;
            if (!a_movie || !a_movie->GetVariable(&v, a_path) || !v.IsObject()) return "-";
            a_movie->GetVariable(&root, "root");
            v.GetMember("visible", &vis);
            v.GetMember("alpha", &alpha);
            // Shown is visible and not faded right out: the log changes as it comes and goes, not at each step of a fade.
            std::string out = vis.IsBoolean() && vis.GetBoolean() && Num(alpha, 1) > 0 ? "shown" : "hidden";
            if (root.IsObject() && v.Invoke("getBounds", &rect, &root, 1) && rect.IsObject()) {
                rect.GetMember("x", &x); rect.GetMember("y", &y); rect.GetMember("width", &w); rect.GetMember("height", &h);
                out += std::format(" ({:.0f} {:.0f} {:.0f} {:.0f})", Num(x), Num(y), Num(w), Num(h));
            }
            return out;
        }

        Scaleform::GFx::Movie* MovieOf(RE::UI* a_ui, const char* a_menu, menus::MenuRef& a_hold)
        {
            a_hold = menus::GetOpen(a_ui, RE::BSFixedString(a_menu));
            return a_hold ? a_hold->uiMovie.get() : nullptr;
        }

        // sSkipLabel: a $ name is looked up in the game's translations ($SKIP is the game's own, "SKIP" in English), else shown as it is.
        std::string Translated(const std::string& a_label)
        {
            if (a_label.size() < 2 || a_label[0] != '$') return a_label;
            static std::string s_for, s_got;
            if (a_label == s_for) return s_got;
            std::string got = a_label.substr(1);
            if (auto* manager = RE::BSScaleformManager::GetSingleton())
                if (auto* translator = manager->GetTranslator()) {
                    const std::wstring key(a_label.begin(), a_label.end());
                    const auto& map = translator->translator.translationMap;
                    if (const auto it = map.find(RE::BSFixedStringWCS(key.c_str())); it != map.end()) {
                        const std::wstring_view w = it->second.c_str();
                        const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
                        if (n > 0) {
                            got.assign(static_cast<std::size_t>(n), '\0');
                            WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), got.data(), n, nullptr, nullptr);
                        }
                    }
                    translator->Release();
                }
            REX::INFO("subtitles: [Subtitles] sSkipLabel {} reads '{}'", a_label, got);
            s_for = a_label;
            s_got = got;
            return got;
        }

        // The conversation: open (+0x4C), and the choices' flag (+0x4E, 0 while a line plays).
        bool Conversation(std::uint8_t& a_choices)
        {
            const auto* topics = RE::MenuTopicManager::GetSingleton();
            if (!topics) { a_choices = 1; return false; }
            const auto* raw = reinterpret_cast<const std::uint8_t*>(topics);
            a_choices = raw[0x4E];
            return raw[0x4C] != 0;
        }

        // As HUDMenu's advance ends: the line it shows, for NGVR's panel; then the HUD's own kept out of its picture.
        void AfterHudAdvance(RE::IMenu* a_menu)
        {
            const auto& s = GetSettings();
            auto* movie = a_menu ? a_menu->uiMovie.get() : nullptr;
            GV clip, line, speaker, visible, alpha;
            if (!movie || !movie->GetVariable(&clip, kLinePath) || !clip.IsObject()) {
                std::scoped_lock l(g_lineMutex);
                g_lineUp = false;
                return;
            }
            clip.GetMember("SubtitleText_tf", &line);
            clip.GetMember("SpeakerName_tf", &speaker);
            clip.GetMember("visible", &visible);
            clip.GetMember("alpha", &alpha);
            Line now;
            now.text = Text(line);
            now.speaker = Text(speaker);
            if (Blank(now.speaker)) now.speaker.clear();
            const bool shown = visible.IsBoolean() && visible.GetBoolean() && !Blank(now.text);
            now.alpha = shown ? static_cast<float>(std::clamp(Num(alpha, 1), 0.0, 1.0)) : 0.0f;
            std::uint8_t choices = 1;
            const bool talking = Conversation(choices);
            now.skip = s.subtitlesSkipPrompt && Skippable(talking, now.alpha > 0, choices);
            if (now.skip) {
                if (s.flickSkipsLine) {
                    // [Input] bFlickSkipsLine: the flick down of the turning stick skips, and no control is the pad's A: its glyph, and DOWN.
                    now.mark = {};
                    now.mark.glyph = s.stickRoleAt[1] == 2 || s.stickRoleAt[0] != 2 ? glyphs::Glyph::RS : glyphs::Glyph::LS;
                    now.mark.word = "DOWN";
                } else {
                    now.mark = prompts::MarkOfPad("A");
                }
                now.skipLabel = Translated(s.subtitlesSkipLabel);
                if (now.mark.hidden) now.skip = false;
            }
            {
                std::scoped_lock l(g_lineMutex);
                const bool same = g_line.text == now.text && g_line.speaker == now.speaker && g_line.skip == now.skip && g_line.alpha == now.alpha &&
                                  g_line.mark.glyph == now.mark.glyph && g_line.mark.word == now.mark.word && g_line.skipLabel == now.skipLabel;
                now.serial = same ? g_line.serial : g_line.serial + 1;
                g_line = std::move(now);
                g_lineUp = g_line.alpha > 0;
                g_lineAt = Clock::now();
            }
            if (shown) {
                clip.SetMember("visible", GV(false));
                g_hidden = true;
                movie->Capture(true);
            }
        }

        // Before HUDMenu's advance: the line shown again where bOwn hid it, so the HUD's code sees what it left.
        void BeforeHudAdvance(RE::IMenu* a_menu)
        {
            g_hidden = false;
            auto* movie = a_menu ? a_menu->uiMovie.get() : nullptr;
            GV clip;
            if (movie && movie->GetVariable(&clip, kLinePath) && clip.IsObject()) clip.SetMember("visible", GV(true));
        }

        REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)>* g_advance = nullptr;

        void HookedAdvance(RE::IMenu* a_menu, float a_delta, std::uint64_t a_time)
        {
            if (g_hidden) BeforeHudAdvance(a_menu);
            (*g_advance)(a_menu, a_delta, a_time);
            if (GetSettings().subtitlesOwn) AfterHudAdvance(a_menu);
            else {
                std::scoped_lock l(g_lineMutex);
                g_lineUp = false;
            }
        }

        void Tick()
        {
            const auto& s = GetSettings();
            if (!s.subtitlesLog) return;
            auto* ui = RE::UI::GetSingleton();
            if (!ui) return;
            const auto* topics = RE::MenuTopicManager::GetSingleton();
            const auto* raw = reinterpret_cast<const std::uint8_t*>(topics);
            std::string state = "no topic manager";
            float timer = 0;
            if (topics) {
                timer = topics->buttonShowTimer;
                state = std::format("topics open {} shut {} skip {} input {} speaker {}", raw[0x4C], raw[0x4D], raw[0x4E], raw[0x55],
                    static_cast<bool>(topics->speaker) ? "yes" : "none");
            }
            menus::MenuRef dialogueHold, hudHold;
            auto* dialogue = MovieOf(ui, "DialogueMenu", dialogueHold);
            auto* hud = MovieOf(ui, "HUDMenu", hudHold);
            state += std::format("; DialogueMenu {}", dialogue ? "up" : "down");
            if (dialogue) state += std::format(", List_mc {}, Menu_mc {}", Shape(dialogue, "root.List_mc"), Shape(dialogue, "root.Menu_mc"));
            if (hud) {
                GV line, speaker;
                hud->GetVariable(&line, "root.BottomCenterGroup_mc.SubtitleText_mc.SubtitleText_tf");
                hud->GetVariable(&speaker, "root.BottomCenterGroup_mc.SubtitleText_mc.SpeakerName_tf");
                state += std::format("; the HUD's line {} '{}' by '{}', field {}", Shape(hud, kLinePath), Logged(Text(line)), Logged(Text(speaker)),
                    Shape(hud, "root.BottomCenterGroup_mc.SubtitleText_mc.SubtitleText_tf"));
            }
            // The game's own list of lines being said (SubtitleManager, Address Library 4796374; its lock 2701704, 0x143313598, which
            // the manager's functions take, as 0x14107e1b0 does at +0x2f): each line's speaker, text, priority and topic.
            if (auto* lines = RE::SubtitleManager::GetSingleton()) {
                static REL::Relocation<RE::BSReadWriteLock*> lock{ REL::ID{ 2701704 } };
                RE::BSAutoReadLock l{ *lock };
                state += std::format("; the game's lines {}:", lines->subtitlePriorityArray.size());
                for (const auto& line : lines->subtitlePriorityArray) {
                    auto who = line.speaker.get();
                    const char* name = who ? who->GetDisplayFullName() : nullptr;
                    state += std::format(" ['{}' by {} priority {} topic {:08X}]", line.subtitleText.c_str(), name && *name ? name : "?",
                        static_cast<int>(line.priority.get()), line.topicInfo ? line.topicInfo->GetFormID() : 0u);
                }
            }
            {
                std::scoped_lock l(g_lineMutex);
                if (g_lineUp)
                    state += std::format("; NGVR's panel: '{}' by '{}', skip {} ({}{})", Logged(g_line.text), g_line.speaker, g_line.skip,
                        glyphs::Name(g_line.mark.glyph), g_line.mark.word.empty() ? "" : " " + g_line.mark.word);
            }
            static std::string s_last;
            static auto s_since = Clock::now();
            if (state == s_last) return;
            const auto now = Clock::now();
            REX::INFO("subtitles: {} (the choices' timer {:.2f}; {:.2f} s since the last change) ([Subtitles] bLog)", state, timer,
                std::chrono::duration<double>(now - s_since).count());
            s_last = state;
            s_since = now;
        }
    }

    void OnGameData()
    {
        const auto& s = GetSettings();
        Apply("bDialogueSubtitles:Interface", s.subtitlesDialogue, "iDialogue");
        Apply("bGeneralSubtitles:Interface", s.subtitlesGeneral, "iGeneral");
    }

    void Install()
    {
        static REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)> hook{ "HUDMenu::AdvanceMovie (subtitles)", RE::VTABLE::HUDMenu[0], 4, &HookedAdvance };
        if (g_advance) return;
        g_advance = &hook;
        const bool ok = hook.Init() && hook.Enable();
        REX::INFO("subtitles: HUDMenu's AdvanceMovie {} for [Subtitles] bOwn", ok ? "hooked" : "FAILED to hook");
    }

    void Update()
    {
        if (!GetSettings().subtitlesLog || g_asked.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { g_asked = false; return; }
        task->AddUITask([] { Tick(); g_asked = false; });
    }

    bool InConversation(bool& a_linePlays)
    {
        std::uint8_t choices = 1;
        const bool open = Conversation(choices);
        a_linePlays = open && choices == 0;
        return open;
    }

    bool Current(Line& a_out)
    {
        std::scoped_lock l(g_lineMutex);
        if (!g_lineUp || !GetSettings().subtitlesOwn || Clock::now() - g_lineAt > kStale) return false;
        a_out = g_line;
        return true;
    }

    bool Pose(const Frame& a_frame, int a_eyeIndex, float a_width, float a_height, ui::PanelPose& a_out)
    {
        if (!a_frame.head.valid) return false;
        const auto& s = GetSettings();
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        const auto f = math::Mul(headRot, math::Vec3{ 0, 0, -1 });
        if (a_eyeIndex == 0 || !g_lag.set) {
            const auto now = Clock::now();
            // A panel that's been away a while starts where you look.
            if (g_lag.set && now - g_lagAt > std::chrono::seconds(1)) g_lag.set = false;
            const float dt = g_lag.set ? std::chrono::duration<float>(now - g_lagAt).count() : 0.0f;
            g_lagAt = now;
            if (std::abs(f.x) + std::abs(f.z) > 1e-4f)
                StepLag(g_lag, std::atan2(f.x, -f.z), math::Rad(s.subtitlesLagMin), math::Rad(s.subtitlesLagMax), math::Rad(s.subtitlesLagAccel),
                    math::Rad(s.subtitlesLagSpeed), dt);
        }
        const float c = std::cos(g_lag.yaw), sn = std::sin(g_lag.yaw);
        math::Mat3 frameRot{};
        frameRot.m[0][0] = c;   frameRot.m[2][0] = sn;   // right
        frameRot.m[1][1] = 1;                            // up
        frameRot.m[0][2] = -sn; frameRot.m[2][2] = c;    // back
        const auto& m = s.subtitlesMount;
        a_out = handhud::PieceOn(headPos, frameRot, handhud::Mount{ m[0], m[1], m[2], m[3], m[4], m[5] }, a_width, a_height);
        return true;
    }
}
