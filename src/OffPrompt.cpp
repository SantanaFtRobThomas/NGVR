// OffPrompt.cpp - [Activate] bBothPrompts. Hands.cpp casts the other hand's line on each of the game's picks, before sHand's, and keeps
// what it meets; this reads its name and the game's verb for it on the game's thread, Menu.cpp draws them into its picture, and the
// prompt hangs on that hand. Input.cpp gives that hand's lower button to it while it shows.
// [Activate] bCardPrompt: the game's own prompt as a card of the same kind, on the hand with the game's pick: what the game's pick
// meets, read the same way, shown while the HUD shows its rollover for it (HandHud.cpp ReadRollover), and the HUD's rollover piece left
// undrawn meanwhile. The game's Activate stays the game's.
#include "OffPrompt.h"

#include "Config.h"
#include "HandHud.h"
#include "HandHudLogic.h"
#include "Hands.h"
#include "PoseMath.h"
#include "Prompts.h"
#include "Workshop.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace ngvr::offprompt
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        struct Card
        {
            Card(const char* a_key, const char* a_what) : key(a_key), what(a_what) {}
            std::mutex        mutex;
            Line              line;
            bool              has = false;
            std::uint32_t     handle = 0;          // the reference line is for
            Clock::time_point readAt{};
            std::uint64_t     serial = 0;
            std::atomic<bool> asked{ false };
            std::atomic<bool> up{ false };
            bool              same = false;   // [Activate] bBothPromptsSameCard: the other hand's card is the game's
            const char*       key;    // its setting, for the logs
            const char*       what;   // whose, for the logs
        };
        Card g_other("[Activate] bBothPrompts", "the other hand's");
        Card g_game("[Activate] bCardPrompt", "the game's");
        Card& Of(Which a_which) { return a_which == Which::Game ? g_game : g_other; }

        // [Activate] bCardPrompt: the HUD's rollover and the glyphs of the controls that press the pad's A and X, as the UI thread last
        // read them.
        struct Shown
        {
            bool              read = false;
            handhud::Rollover rollover;
            glyphs::Glyph     activate = glyphs::Glyph::None, play = glyphs::Glyph::None;
            bool              bench = false;   // [Activate] bCardBenches: the pick's on a workbench, its loot list's buttons the card's
        };
        std::mutex        g_shownMutex;
        Shown             g_shown;
        std::atomic<bool> g_shownAsked{ false };

        RE::NiPointer<RE::TESObjectREFR> Resolve(std::uint32_t a_handle)
        {
            RE::ObjectRefHandle handle;
            static_assert(sizeof handle == sizeof a_handle);
            std::memcpy(&handle, &a_handle, sizeof a_handle);
            return handle.get();
        }

        // The other hand's A control's glyph, as the controllers in your hands have it: X on Touch's left, the d-pad's down on the Frame's.
        glyphs::Glyph OtherGlyph(const Settings& a_s) { return prompts::AImage(a_s.gunHand == 1 ? 0 : 1); }

        void Clear(Card& a_card, const char* a_why)
        {
            std::scoped_lock l(a_card.mutex);
            if (!a_card.has) return;
            a_card.has = false;
            a_card.handle = 0;
            a_card.same = false;
            ++a_card.serial;
            a_card.up = false;
            if (GetSettings().logActivate) REX::INFO("offprompt: {} prompt gone: {} ({})", a_card.what, a_why, a_card.key);
        }

        // A button's ButtonText, the translation key ("$PLAY", "$QuickContainerTransfer"), as the word: "Play", "Transfer".
        std::string Word(std::string a_key)
        {
            if (a_key.empty() || a_key[0] != '$') return a_key;
            a_key.erase(0, 1);
            if (a_key.starts_with("QuickContainer") && a_key.size() > 14) a_key.erase(0, 14);
            for (std::size_t i = 1; i < a_key.size(); ++i) a_key[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(a_key[i])));
            return a_key;
        }

        // The game's card's second button, while a control presses X: the HUD's Play while it shows it, or a workbench's Transfer
        // ([Activate] bCardBenches, the loot list's X); else empty.
        std::string PlayWord(const Shown* a_shown)
        {
            if (!a_shown || a_shown->play == glyphs::Glyph::None) return {};
            if (a_shown->rollover.play) return Word(a_shown->rollover.playText);
            if (a_shown->bench && a_shown->rollover.lootX) return Word(a_shown->rollover.lootXText);
            return {};
        }

        // [Activate] bCardBenches: whether a reference is a workbench (furniture with workbench data: weapons, armor, chemistry, power
        // armor, cooking, robot), asked on the game's thread and kept for the last one asked as handle << 1 | bench. False till known.
        std::atomic<std::uint64_t> g_bench{ 0 };
        std::atomic<bool>          g_benchAsked{ false };
        bool Bench(std::uint32_t a_handle)
        {
            const auto known = g_bench.load();
            if (known >> 1 == a_handle) return known & 1;
            if (g_benchAsked.exchange(true)) return false;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { g_benchAsked = false; return false; }
            task->AddTask([a_handle] {
                bool bench = false;
                int type = 0;
                auto ref = Resolve(a_handle);
                if (auto* base = ref ? ref->GetObjectReference() : nullptr; base && base->GetFormType() == RE::ENUM_FORM_ID::kFURN) {
                    type = static_cast<int>(static_cast<RE::TESFurniture*>(base)->wbData.type.get());
                    bench = type != 0;
                }
                g_bench = static_cast<std::uint64_t>(a_handle) << 1 | (bench ? 1u : 0u);
                g_benchAsked = false;
                if (GetSettings().logActivate)
                    REX::INFO("offprompt: the game's pick meets {:08X}: {} ([Activate] bCardBenches)", ref ? ref->GetFormID() : 0u,
                        bench ? std::format("a workbench, type {}", type) : std::string("not a workbench"));
            });
            return false;
        }

        // On the game's thread: the reference's name and the game's activate text for it ("Search\nDesk" or "Search"). a_shown: the
        // game's card's, what the HUD's rollover had, logged beside and taken when the game's text has nothing.
        void Read(Card& a_card, std::uint32_t a_handle, glyphs::Glyph a_glyph, const Shown* a_shown)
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
                if (a_shown && line.verb.empty() && !a_shown->rollover.activateText.empty()) line.verb = a_shown->rollover.activateText;
                if (a_shown && line.verb.empty() && a_shown->bench && a_shown->rollover.lootA) line.verb = Word(a_shown->rollover.lootAText);
                line.verb2 = PlayWord(a_shown);
                if (!line.verb2.empty()) line.glyph2 = a_shown->play;
                line.glyph = a_glyph;
                // [Activate] bCardWarnColour: the HUD shows the name red (a lock beyond the player, someone else's things); the card the same.
                if (a_shown && a_shown->rollover.warned) {
                    line.warned = true;
                    std::copy(std::begin(a_shown->rollover.tint), std::end(a_shown->rollover.tint), line.tint);
                }
                ok = !line.verb.empty() || !line.name.empty();
                std::scoped_lock l(a_card.mutex);
                const bool changed = !a_card.has || a_card.handle != a_handle || a_card.line.name != line.name || a_card.line.verb != line.verb ||
                                     a_card.line.glyph != line.glyph || a_card.line.verb2 != line.verb2 || a_card.line.glyph2 != line.glyph2 ||
                                     a_card.line.warned != line.warned || !std::equal(std::begin(line.tint), std::end(line.tint), a_card.line.tint);
                a_card.readAt = Clock::now();
                if (ok && changed) {
                    if (s.logActivate)
                        REX::INFO("offprompt: {} line meets {:08X} '{}': '{}' by {}{} (the game's text '{}'{}) ({}){}", a_card.what, ref->GetFormID(), line.name, line.verb,
                            glyphs::Name(line.glyph), line.verb2.empty() ? std::string() : std::format(", '{}' by {}", line.verb2, glyphs::Name(line.glyph2)), text,
                            a_shown ? std::format("; the HUD's rollover '{}': '{}'", a_shown->rollover.name, a_shown->rollover.activateText) : std::string(), a_card.key,
                            line.warned ? std::format("; in the HUD's warning colour {:.2f} {:.2f} {:.2f} ([Activate] bCardWarnColour)", line.tint[0], line.tint[1], line.tint[2])
                                        : std::string());
                    line.serial = ++a_card.serial;
                    a_card.line = std::move(line);
                    a_card.handle = a_handle;
                    a_card.has = true;
                    a_card.same = false;
                }
                a_card.up = a_card.has;
            }
            if (!ok) Clear(a_card, "nothing to read");
        }

        // [Activate] bBothPromptsSameCard: the other hand's line on what the game's card is up for, with its second line by X (a workbench's
        // Transfer, a holotape's Play): the other hand's card is the game's, and not up as its own, so its lower button goes to the game,
        // whose X that is wherever it's pressed. True while it is.
        bool SameCard(const Settings& a_s, std::uint32_t a_handle)
        {
            if (!a_s.pickBothSameCard) return false;
            Line game;
            {
                std::scoped_lock l(g_game.mutex);
                if (!g_game.has || g_game.handle != a_handle || g_game.line.verb2.empty() || !g_game.up) return false;
                game = g_game.line;
            }
            std::scoped_lock l(g_other.mutex);
            const bool changed = !g_other.has || !g_other.same || g_other.handle != a_handle || g_other.line.name != game.name || g_other.line.verb != game.verb ||
                                 g_other.line.verb2 != game.verb2 || g_other.line.glyph != game.glyph || g_other.line.glyph2 != game.glyph2;
            if (changed) {
                if (a_s.logActivate)
                    REX::INFO("offprompt: {} line meets {:08X} as the game's does, '{}' with '{}' by {}: the game's card on it too, its lower button the game's ({})",
                        g_other.what, a_handle, game.name, game.verb2, glyphs::Name(game.glyph2), "[Activate] bBothPromptsSameCard");
                game.serial = ++g_other.serial;
                g_other.line = std::move(game);
                g_other.handle = a_handle;
                g_other.has = true;
                g_other.same = true;
                g_other.readAt = Clock::now();
            }
            g_other.up = false;
            return true;
        }

        // Read again as it changes, and twice a second while it stays (a container emptied, a door opened, changes the verb).
        void Ask(Card& a_card, std::uint32_t a_handle, glyphs::Glyph a_glyph, std::optional<Shown> a_shown)
        {
            {
                std::scoped_lock l(a_card.mutex);
                if (a_card.has && !a_card.same && a_card.handle == a_handle && a_card.line.glyph == a_glyph && Clock::now() - a_card.readAt < std::chrono::milliseconds(500) &&
                    (!a_shown || (a_shown->rollover.warned == a_card.line.warned &&
                                     (!a_card.line.warned || std::equal(std::begin(a_card.line.tint), std::end(a_card.line.tint), a_shown->rollover.tint))))) {
                    if (PlayWord(a_shown ? &*a_shown : nullptr) == a_card.line.verb2) return;
                }
            }
            if (a_card.asked.exchange(true)) return;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { a_card.asked = false; return; }
            task->AddTask([&a_card, a_handle, a_glyph, a_shown] {
                Read(a_card, a_handle, a_glyph, a_shown ? &*a_shown : nullptr);
                a_card.asked = false;
            });
        }

        // [Activate] bCardPrompt, once a frame: the game's pick's find, shown while the HUD's rollover shows it.
        void UpdateGame(const Settings& a_s)
        {
            std::uint32_t handle = 0;
            int side = -1;
            if (!a_s.pickCardPrompt && !a_s.pickCardBenches) { Clear(g_game, "off"); return; }
            if (!g_shownAsked.exchange(true)) {
                auto* task = F4SE::GetTaskInterface();
                if (!task) g_shownAsked = false;
                else
                    task->AddUITask([] {
                        Shown now;
                        now.read = handhud::ReadRollover(now.rollover);
                        // The controls that press the pad's A (the game's Activate, on whichever hand has the pick) and X (Play), as
                        // the hints show them; none where nothing presses it.
                        const auto glyph = [](std::string_view a_pad) {
                            const auto mark = prompts::MarkOfPad(a_pad);
                            return mark.hidden ? glyphs::Glyph::None : mark.glyph;
                        };
                        now.activate = glyph("A");
                        now.play = glyph("X");
                        { std::scoped_lock l(g_shownMutex); g_shown = std::move(now); }
                        g_shownAsked = false;
                    });
            }
            if (!hands::GameHandsRef(handle, side)) { Clear(g_game, "the game's pick meets nothing"); return; }
            Shown shown;
            { std::scoped_lock l(g_shownMutex); shown = g_shown; }
            const auto& r = shown.rollover;
            // [Activate] bCardBenches: at a workbench the game shows the loot list, its own buttons Craft and Transfer, which the HUD's
            // target piece hung at the pick's point, in the bench (the user's F10 of 2026-11-22 12:29); the card takes it, as FO4VR puts
            // its prompt on the controller. Without bCardPrompt, only there.
            shown.bench = shown.read && r.loot && a_s.pickCardBenches && Bench(handle);
            if (!a_s.pickCardPrompt && !shown.bench) { Clear(g_game, "not a workbench ([Activate] bCardBenches without bCardPrompt)"); return; }
            if (!shown.read || (!shown.bench && (!r.shows || !r.activate || r.loot))) {
                Clear(g_game, !shown.read ? "the HUD's rollover can't be read" : r.loot ? "the loot list shows instead" : "the HUD shows no rollover");
                return;
            }
            Ask(g_game, handle, shown.activate, shown);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        UpdateGame(s);
        std::uint32_t handle = 0;
        // [Activate] bBothPromptsNotInWorkshop: nothing there can be activated, and that button is the workshop's. The piece held to place
        // is what the game's pick meets, wherever the hand points, so a bed's ghost had "(X) Sleep" over the left hand (wbz6).
        if (s.pickBothNotInWorkshop && workshop::InMode()) { Clear(g_other, "workshop mode ([Activate] bBothPromptsNotInWorkshop)"); return; }
        if (!s.pickEitherHand || !s.pickBothPrompts || !hands::OtherHandsRef(handle)) { Clear(g_other, "the other hand's line meets nothing of its own"); return; }
        if (SameCard(s, handle)) return;
        Ask(g_other, handle, OtherGlyph(s), std::nullopt);
    }

    bool Current(Line& a_out, Which a_which)
    {
        auto& card = Of(a_which);
        std::scoped_lock l(card.mutex);
        if (!card.has) return false;
        a_out = card.line;
        return true;
    }

    bool Up(Which a_which) { return Of(a_which).up.load(); }

    bool Shows(Which a_which)
    {
        auto& card = Of(a_which);
        if (card.up.load()) return true;
        std::scoped_lock l(card.mutex);
        return card.has && card.same;
    }

    void Activate()
    {
        std::uint32_t handle = 0;
        {
            std::scoped_lock l(g_other.mutex);
            if (!g_other.has) return;
            handle = g_other.handle;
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

    bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out, Which a_which)
    {
        const auto& s = GetSettings();
        const int gun = std::clamp(s.gunHand, 0, 1);
        int side = 1 - gun;
        const float* m = s.pickBothMount;
        if (a_which == Which::Game) {
            side = hands::PickHand();
            if (side < 0) side = gun;
            // On the gun hand, where the HUD's rollover hung ([HandHud.Info] sMount: clear of the ammo count); on the other, where the
            // other hand's card hangs, so it doesn't jump as the pick goes from one to the other.
            // Only a piece on a hand: [HandHud.Loot] has the rollover too, but hangs it at the container (sOn=target), and its mount
            // put on the hand sent the card out of sight (run crd2).
            if (side == gun)
                for (const auto& piece : s.hudPieces)
                    if ((piece.on == "pick" || piece.on == "right" || piece.on == "left") &&
                        std::ranges::any_of(piece.elements, [](const std::string& e) { return e.find("RolloverWidget_mc") != std::string::npos; })) { m = piece.mount; break; }
        }
        const auto& hand = a_frame.hand[side];
        if (!hand.tracked || !hand.pose.valid) return false;
        handhud::Mount mount{ m[0], m[1], m[2], m[3], m[4], m[5] };
        if (side == 0) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }   // set for the right hand, mirrored (SideLogic.h)
        a_out = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), mount, a_width, a_height);
        return true;
    }
}
