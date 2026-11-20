// OffPrompt.cpp - [Activate] bBothPrompts. Hands.cpp casts the other hand's line on each of the game's picks, before sHand's, and keeps
// what it meets; this reads its name and the game's verb for it on the game's thread, Menu.cpp draws them into its picture, and the
// prompt hangs on that hand. Input.cpp gives that hand's lower button to it while it shows.
#include "OffPrompt.h"

#include "Config.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "PoseMath.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>

namespace ngvr::offprompt
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        std::mutex        g_mutex;
        Line              g_line;
        bool              g_has = false;
        std::uint32_t     g_handle = 0;          // the reference g_line is for
        Clock::time_point g_readAt{};
        std::uint64_t     g_serial = 0;
        std::atomic<bool> g_asked{ false };
        std::atomic<bool> g_up{ false };

        RE::NiPointer<RE::TESObjectREFR> Resolve(std::uint32_t a_handle)
        {
            RE::ObjectRefHandle handle;
            static_assert(sizeof handle == sizeof a_handle);
            std::memcpy(&handle, &a_handle, sizeof a_handle);
            return handle.get();
        }

        // The other hand's lower face button: X on the left controller, A on the right.
        glyphs::Glyph OtherGlyph(const Settings& a_s) { return a_s.gunHand == 1 ? glyphs::Glyph::X : glyphs::Glyph::A; }

        void Clear(const char* a_why)
        {
            std::scoped_lock l(g_mutex);
            if (!g_has) return;
            g_has = false;
            g_handle = 0;
            ++g_serial;
            g_up = false;
            if (GetSettings().logActivate) REX::INFO("offprompt: the other hand's prompt gone: {} ([Activate] bBothPrompts)", a_why);
        }

        // On the game's thread: the reference's name and the game's activate text for it ("Search\nDesk" or "Search").
        void Read(std::uint32_t a_handle)
        {
            const auto& s = GetSettings();
            Line line;
            bool ok = false;
            if (auto ref = Resolve(a_handle)) {
                std::string text;
                if (auto* base = ref->GetObjectReference()) {
                    RE::BSString out;
                    if (base->GetActivateText(ref.get(), out) && out.c_str()) text = out.c_str();
                }
                // The game's text is the name, then the verb, then any more on lines of their own (obf1: "The locked wall
                // terminal\nUnlock\n[Novice]"): the name over the button, the rest beside it on one line.
                const char* full = ref->GetDisplayFullName();
                const auto nl = text.find('\n');
                if (nl == std::string::npos) {
                    line.name = full && *full ? full : text;
                    line.verb = text == line.name ? std::string{} : text;
                } else {
                    line.name = text.substr(0, nl);
                    line.verb = text.substr(nl + 1);
                    std::replace(line.verb.begin(), line.verb.end(), '\n', ' ');
                }
                line.glyph = OtherGlyph(s);
                ok = !line.verb.empty() || !line.name.empty();
                std::scoped_lock l(g_mutex);
                const bool changed = !g_has || g_handle != a_handle || g_line.name != line.name || g_line.verb != line.verb || g_line.glyph != line.glyph;
                g_readAt = Clock::now();
                if (ok && changed) {
                    if (s.logActivate)
                        REX::INFO("offprompt: the other hand's line meets {:08X} '{}': '{}' (the game's text '{}') ([Activate] bBothPrompts)", ref->GetFormID(), line.name, line.verb, text);
                    line.serial = ++g_serial;
                    g_line = std::move(line);
                    g_handle = a_handle;
                    g_has = true;
                }
                g_up = g_has;
            }
            if (!ok) Clear("nothing to read");
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        std::uint32_t handle = 0;
        if (!s.pickEitherHand || !s.pickBothPrompts || !hands::OtherHandsRef(handle)) { Clear("the other hand's line meets nothing of its own"); return; }
        {
            std::scoped_lock l(g_mutex);
            // Read again as it changes, and twice a second while it stays (a container emptied, a door opened, changes the verb).
            if (g_has && g_handle == handle && Clock::now() - g_readAt < std::chrono::milliseconds(500)) return;
        }
        if (g_asked.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { g_asked = false; return; }
        task->AddTask([handle] {
            Read(handle);
            g_asked = false;
        });
    }

    bool Current(Line& a_out)
    {
        std::scoped_lock l(g_mutex);
        if (!g_has) return false;
        a_out = g_line;
        return true;
    }

    bool Up() { return g_up.load(); }

    void Activate()
    {
        std::uint32_t handle = 0;
        {
            std::scoped_lock l(g_mutex);
            if (!g_has) return;
            handle = g_handle;
        }
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        task->AddTask([handle] {
            auto ref = Resolve(handle);
            auto* player = RE::PlayerCharacter::GetSingleton();
            const bool done = ref && player && ref->ActivateRef(player, nullptr, 1, false, false, false);
            REX::INFO("offprompt: the other hand's lower button activated {:08X}{} ([Activate] bBothPrompts)", ref ? ref->GetFormID() : 0u, done ? "" : ": REFUSED");
        });
    }

    bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out)
    {
        const auto& s = GetSettings();
        const int side = 1 - std::clamp(s.gunHand, 0, 1);
        const auto& hand = a_frame.hand[side];
        if (!hand.tracked || !hand.pose.valid) return false;
        const auto& m = s.pickBothMount;
        handhud::Mount mount{ m[0], m[1], m[2], m[3], m[4], m[5] };
        if (side == 0) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }   // set for the right hand, mirrored (SideLogic.h)
        a_out = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), mount, a_width, a_height);
        return true;
    }
}
