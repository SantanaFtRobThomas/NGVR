#include "Prompts.h"
#include "Forever.h"
#include "Panel.h"
#include "Scaleform/G/GFx_Viewport.h"
#include "MenuRef.h"
#include "Actions.h"
#include "Input.h"
#include "Lockpick.h"
#include "Minigames.h"
#include "InputLogic.h"
#include "PromptsLogic.h"
#include "GfxValue.h"
#include "Config.h"
#include "Headset.h"
#include "Pad.h"
#include "HandHud.h"
#include "HintImages.h"
#include "SideLogic.h"
#include "UiLogic.h"
#include "Vats.h"
#include "Workshop.h"

#include <atomic>
#include <cmath>
#include <chrono>
#include <map>
#include <mutex>
#include <utility>
#include <set>
#include <string>
#include <vector>

namespace ngvr::prompts
{
    namespace
    {
        using GV = Scaleform::GFx::Value;
        using Clock = std::chrono::steady_clock;

        constexpr const char* kFont = "$Controller_Buttons_inverted";   // the game's own, for its pad hints
        constexpr const char* kWordFont = "$MAIN_Font";                 // the game's font for its keys in the laser's mouse mode, such as "R)"

        // called on the UI thread only
        const Marks& CurrentMarks(const Settings& a_s)
        {
            static Marks s_marks = DefaultMarks(Kind::Touch);
            static std::string& s_key = Forever<std::string>();
            const auto* const headset = GetHeadset();
            const std::string runtime = headset ? headset->ControllerType() : std::string();
            const auto set = KindOfSetting(a_s.promptsController);
            const Kind kind = set ? *set : KindOfRuntime(runtime);
            const bool padOn = pad::On();
            std::string key = std::format("{}|{}|{}|{}", static_cast<int>(kind), runtime, a_s.promptsMarks,
                padOn ? std::format("{}|{}|{}|{}|{}{}", a_s.turnPad, a_s.movePad, a_s.turnPadPressOnly, a_s.movePadPressOnly, a_s.stickRoleAt[0], a_s.stickRoleAt[1]) : std::string());
            if (key == s_key) return s_marks;
            s_key = std::move(key);
            s_marks = DefaultMarks(kind);
            if (padOn) {
                pad::Map maps[2];
                pad::HandMaps(maps);
                PadMarks(s_marks, maps);
            }
            int bad = 0;
            ApplyMarks(s_marks, a_s.promptsMarks, &bad);
            REX::INFO("prompts: the controllers' marks are {}'s ({}, the runtime calls them '{}'){}{}", kKindNames[static_cast<int>(kind)],
                set ? "sController" : "auto", runtime, padOn ? ", their pads by region ([Input] sPadRegions)" : "", a_s.promptsMarks.empty() ? std::string() : std::format(", with sMarks over them ({} entries unread)", bad));
            return s_marks;
        }
        constexpr const char* kHolders[2]{ "IconHolderInstance", "SecondaryIconHolderInstance" };
        // read from FallUI's ContainerMenu.swf: BetterButton.setTextByButtonHint draws its key in these fields, not an icon holder
        constexpr const char* kBetterKeys[2]{ "tfKey1", "tfKey2" };

        std::string Text(const GV& a_v)
        {
            switch (a_v.GetType()) {
            case GV::ValueType::kString: return std::string("\"") + a_v.GetString() + "\"";
            case GV::ValueType::kBoolean: return a_v.GetBoolean() ? "true" : "false";
            case GV::ValueType::kInt: return std::to_string(a_v.GetInt());
            case GV::ValueType::kUInt: return std::to_string(a_v.GetUInt());
            case GV::ValueType::kNumber: return std::to_string(a_v.GetNumber());
            case GV::ValueType::kUndefined: return "undefined";
            case GV::ValueType::kNull: return "null";
            default: return "<object>";
            }
        }

        using gfx::Num;

        int ChildCount(const GV& a_obj)
        {
            GV count;
            return a_obj.GetMember("numChildren", &count) ? static_cast<int>(Num(count)) : 0;
        }

        bool ChildAt(GV& a_obj, int a_i, GV& a_out)
        {
            GV index(a_i);
            return a_obj.Invoke("getChildAt", &a_out, &index, 1) && a_out.IsObject();
        }

        std::string NameOf(const GV& a_obj)
        {
            GV name;
            return a_obj.GetMember("name", &name) && name.IsString() ? name.GetString() : "";
        }

        bool Bounds(GV& a_obj, GV& a_space, double (&a_out)[4])
        {
            GV rect;
            if (!a_obj.Invoke("getBounds", &rect, &a_space, 1) || !rect.IsObject()) return false;
            const char* names[4]{ "x", "y", "width", "height" };
            for (int i = 0; i < 4; ++i) {
                GV v;
                rect.GetMember(names[i], &v);
                a_out[i] = Num(v);
            }
            return true;
        }

        bool Hinty(const std::string& a_name)
        {
            const std::string n = Lower(a_name);
            return n.find("button") != std::string::npos || n.find("hint") != std::string::npos || n.find("prompt") != std::string::npos ||
                   n.find("key") != std::string::npos || n.find("xenon") != std::string::npos || n.find("icon") != std::string::npos;
        }

        void LogMembers(const GV& a_obj, const std::string& a_path)
        {
            std::string line;
            a_obj.VisitMembers([&](const char* a_name, const GV& a_val) {
                if (line.size() > 1500) return;
                line += ' ';
                line += a_name;
                line += '=';
                line += Text(a_val);
            });
            for (const char* m : { "text", "htmlText", "currentLabel", "currentFrame", "totalFrames", "ButtonText", "PCKey", "XenonButton", "PSNButton",
                     "ButtonEnabled", "ButtonVisible", "Justification", "SecondaryButtonText", "ButtonHintData", "_ButtonHintData", "buttonHintData",
                     "Data", "data", "_data", "HintData", "_hintData", "DynamicMovieClipName", "ButtonDisabled", "ButtonFlashing", "hasSecondaryButton" }) {
                GV v;
                if (a_obj.GetMember(m, &v) && !v.IsUndefined()) { line += " ."; line += m; line += '='; line += Text(v); }
            }
            REX::INFO("hints: {} {}", a_path, line);
        }

        void Walk(GV& a_obj, GV& a_root, int a_depth, const std::string& a_path, bool a_inHint, int& a_lines)
        {
            if (a_depth > 14 || a_lines > 600) return;
            const int children = ChildCount(a_obj);
            for (int i = 0; i < children; ++i) {
                GV child;
                if (!ChildAt(a_obj, i, child)) continue;
                GV visible;
                child.GetMember("visible", &visible);
                const std::string nameText = NameOf(child).empty() ? "?" : NameOf(child);
                const std::string path = a_path + "." + nameText;
                const bool hint = a_inHint || Hinty(nameText);
                if (hint) {
                    double b[4]{};
                    Bounds(child, a_root, b);
                    REX::INFO("hints: {} visible {} bounds ({:.0f} {:.0f} {:.0f} {:.0f})", path, visible.IsBoolean() && visible.GetBoolean(), b[0], b[1], b[2], b[3]);
                    LogMembers(child, path);
                    ++a_lines;
                    if (const auto& test = GetSettings().glyphTest; !test.empty() && nameText == "Icon_tf" && path.find(".IconHolderInstance.") != std::string::npos) {
                        static const std::string kChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
                        static std::size_t s_next = 0;
                        const std::string html = test.front() == '<' ? test : "<font face=\"" + test + "\">" + kChars[s_next++ % kChars.size()] + "</font>";
                        child.SetMember("htmlText", GV(html.c_str()));
                        GV now;
                        child.GetMember("text", &now);
                        REX::INFO("hints: {} now shows {}", path, Text(now));
                    }
                }
                Walk(child, a_root, a_depth + 1, path, hint, a_lines);
            }
        }


        using Chain = std::vector<std::string>;

        struct MenuHints
        {
            std::vector<Chain>          places;
            struct Written
            {
                std::string   html;
                std::string   drawn;
                std::uint64_t route = 0;
            };
            std::map<std::string, Written> written;
            std::set<std::string>       hidden;
            int                         objects = -1;
            Clock::time_point           nextWalk{};
            Clock::time_point           opened{};
            std::map<std::string, int>  watched;
            std::set<std::string>       boxed;
            std::set<std::string>       over;
            std::map<std::string, std::array<double, 4>> boxAt;
        };

        // menus this small are walked every frame, so a bar filled in after its menu opens is caught at once
        constexpr int  kSmallMenu = 100;
        constexpr auto kWalkEvery = std::chrono::seconds(5);

        std::map<std::string, MenuHints> g_menus;
        route::Uses                      g_route{}, g_keyRoute{};
        std::uint64_t                    g_routeSerial = 0;
        bool                             g_images = false;
        std::atomic<bool>                g_asked{ false };
        // both Tick (a UI task) and the menus' advance hooks use g_menus, from job threads that change frame to frame
        std::mutex                       g_tickMutex;
        bool                             g_afterAdvance = false;
        std::uint32_t                    g_afterFixes = 0, g_startFixes = 0;
        std::uint32_t                    g_writes = 0;   // every write into a movie counts here, so the advance hook captures the movie again

        std::string ImageFor(glyphs::Glyph a_g, std::string_view a_html, const Settings& a_s, double a_fieldHeight = 0)
        {
            if (!g_images || a_g == glyphs::Glyph::None) return {};
            int px = ImagePixels(a_html, a_fieldHeight > 0 ? a_s.promptsFallUiGlyphSize : a_s.promptsNvvrGlyphSize);
            if (a_fieldHeight > 8) px = std::min(px, static_cast<int>(a_fieldHeight - 4));
            return ImageHtml(hintimages::Url(a_g), px);
        }
        int                              g_findLogs = 0;
        int                              g_betterLogs = 0;
        std::set<std::string>            g_betterSeen;
        double                           g_slowestWalk = 0, g_slowestFix = 0;

        // read from the FACE hint's ButtonVisible, true only on the first screen (LooksMenu.UpdateButtons), as LooksMenu's own members are private
        std::atomic<bool> g_looksFaceUp{ false };

        bool FindFaceHint(GV& a_obj, int a_depth, GV& a_out)
        {
            const int n = ChildCount(a_obj);
            for (int i = 0; i < n; ++i) {
                GV child, text;
                if (!ChildAt(a_obj, i, child)) continue;
                if (child.GetMember("ButtonText", &text) && text.IsString() && std::string_view(text.GetString()) == "$FACE") { a_out = child; return true; }
                if (a_depth < 3 && FindFaceHint(child, a_depth + 1, a_out)) return true;
            }
            return false;
        }

        // tutorial box text: DLSTRINGS 0x33ac8 (pad), 0x33b44 (mouse); set through bodyText (MessageBoxMenu.swf SetText) so its background fits
        std::string g_lockBoxMine;
        void FixLockBox(GV& a_root, const Settings& a_s)
        {
            // the game opens this box about a second after a skipped lock's menu, so it's answered and hidden before drawn
            const bool skipped = minigames::LockSkippedRecently();
            if (!skipped && (!a_s.lockpickTutorialText || !lockpick::BoxUp())) return;
            GV holder = a_root, body, text;
            if (!holder.GetMember("Body_tf", &body) || !body.IsDisplayObject()) {
                bool found = false;
                const int n = ChildCount(a_root);
                for (int i = 0; i < n && !found; ++i) {
                    GV child;
                    if (ChildAt(a_root, i, child) && child.GetMember("Body_tf", &body) && body.IsDisplayObject()) { holder = child; found = true; }
                }
                if (!found) return;
            }
            if (!body.GetMember("text", &text) || !text.IsString()) return;
            const std::string before = text.GetString();
            if (skipped) {
                if (!before.starts_with("LOCKPICKING")) return;   // another box, or its text not in yet: left as it is
                GV code, press(std::uint32_t{ 0 }), result;
                const bool answered = holder.GetMember("BGSCodeObj", &code) && code.IsObject() && code.Invoke("onButtonPress", &result, &press, 1);
                if (answered) {
                    GV off(false);
                    a_root.SetMember("visible", off);
                    minigames::LockTutorialAnswered();
                    ++g_writes;
                }
                REX::INFO("prompts: the lock's tutorial box after a skipped lock {} ([Lockpick] bSkip)",
                    answered ? "answered (its OK) and hidden" : "NOT answered: no BGSCodeObj.onButtonPress; left for the player's A");
                if (!answered) minigames::LockTutorialAnswered();   // tried once only: unanswered, the box is left for the player's A
                return;
            }
            if (before == g_lockBoxMine) return;
            // the header as the English game has it; any other box over the lock keeps its own text
            if (!before.starts_with("LOCKPICKING")) {
                if (g_lockBoxMine != "-") REX::INFO("prompts: a box over the lock that isn't its tutorial, left as it is: \"{}\"", before.substr(0, 80));
                g_lockBoxMine = "-";
                return;
            }
            const std::string want = lockpick::TutorialText();
            const bool setter = holder.SetMember("bodyText", GV(want.c_str()));
            GV after;
            if (!body.GetMember("text", &after) || !after.IsString() || std::string_view(after.GetString()) == before) {
                body.SetMember("text", GV(want.c_str()));
                body.GetMember("text", &after);
            }
            g_lockBoxMine = after.IsString() ? std::string(after.GetString()) : want;
            // its background and button fitted to the text again, as the box does for the game's (MessageBoxMenu.InvalidateMenu)
            GV result;
            const bool fitted = holder.Invoke("InvalidateMenu", &result, nullptr, 0);
            if (!fitted) REX::INFO("prompts: the lock's box has no InvalidateMenu to call: its background stays as the game's text left it");
            ++g_writes;
            REX::INFO("prompts: the lock's box said \"{}\"; now NGVR's text, by {} ([Lockpick] bTutorialText)", before.substr(0, 120), setter && g_lockBoxMine != before ? "its bodyText" : "Body_tf's text");
        }

        void FixLooks(GV& a_root, const Settings& a_s)
        {
            if (!a_s.looksNoFaceScreen) { g_looksFaceUp = false; return; }
            GV menu, bar, hint, wanted, visible;
            bool up = false;
            if (a_root.GetMember("LooksMenu_mc", &menu) && menu.IsDisplayObject() && menu.GetMember("ButtonHintBar_mc", &bar) && bar.IsDisplayObject() &&
                FindFaceHint(bar, 0, hint)) {
                up = hint.GetMember("ButtonVisible", &wanted) && wanted.IsBoolean() && wanted.GetBoolean();
                if (hint.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean()) {
                    hint.SetMember("visible", GV(false));
                    ++g_writes;
                }
            }
            static const RE::BSFixedString& box = Forever<RE::BSFixedString>("MessageBoxMenu");
            if (up && menus::IsOpen(RE::UI::GetSingleton(), box)) up = false;
            if (g_looksFaceUp.exchange(up) != up)
                REX::INFO("prompts: LooksMenu {}([Looks] bNoFaceScreen)", up ? "on its first screen: its FACE hidden and A pressing nothing " : "off its first screen, or a box over it: A as before ");
        }

        bool IsBetterButton(GV& a_obj)
        {
            GV key;
            return GetSettings().promptsFallUiKeys && a_obj.GetMember(kBetterKeys[0], &key) && key.IsDisplayObject();
        }

        // hidden again each pass: FallUI's BetterButtonBar.redraw sets visible = ButtonVisible; hiding only the contents left empty brackets
        void BetterBox(GV& a_hint, bool a_show, const Settings& a_s)
        {
            if (!a_s.promptsFallUiHideBox) return;
            GV box, data, wanted, visible;
            if (!a_hint.GetMember("parent", &box) || !box.IsDisplayObject()) return;
            bool show = a_show;
            if (a_show && box.GetMember("bsHint", &data) && data.IsObject() && data.GetMember("ButtonVisible", &wanted) && wanted.IsBoolean())
                show = wanted.GetBoolean();
            if (box.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean() == show) return;
            box.SetMember("visible", GV(show));
            ++g_writes;
        }

        bool IsHint(GV& a_obj)
        {
            GV holder;
            return (a_obj.GetMember(kHolders[0], &holder) && holder.IsDisplayObject()) || IsBetterButton(a_obj);
        }

        void Find(GV& a_obj, Chain& a_chain, std::vector<Chain>& a_places, int a_depth, int& a_nodes)
        {
            if (a_depth > 14 || a_nodes > 5000) return;
            const int n = ChildCount(a_obj);
            bool holds = false;
            for (int i = 0; i < n; ++i) {
                GV child;
                if (!ChildAt(a_obj, i, child)) continue;
                ++a_nodes;
                if (IsHint(child)) { holds = true; continue; }
                a_chain.push_back(NameOf(child));
                Find(child, a_chain, a_places, a_depth + 1, a_nodes);
                a_chain.pop_back();
            }
            if (holds) a_places.push_back(a_chain);
        }

        bool Resolve(GV& a_root, const Chain& a_chain, GV& a_out)
        {
            a_out = a_root;
            for (const auto& name : a_chain) {
                if (name.empty()) return false;
                GV arg(name.c_str()), next;
                if (!a_out.Invoke("getChildByName", &next, &arg, 1) || !next.IsObject()) return false;
                a_out = next;
            }
            return true;
        }

        void Audit(GV& a_hint, const char* a_holder, const std::string& a_key, const std::string& a_menuName, const Shown& a_shown, Control a_meant,
            const Mark& a_mark, bool a_favourite, int a_slot)
        {
            static std::set<std::string>& s_said = Forever<std::set<std::string>>();
            if (s_said.size() > 600 || (a_holder[0] == 'S' && (!a_shown.ok || a_shown.text.empty()))) return;
            GV label, labelText, visible, wanted;
            std::string text = "?";
            if (a_hint.GetMember("textField_tf", &label) && label.IsDisplayObject() && label.GetMember("text", &labelText) && labelText.IsString()) text = labelText.GetString();
            const bool shownNow = a_hint.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean();
            const bool gameShows = !(a_hint.GetMember("ButtonVisible", &wanted) && wanted.IsBoolean()) || wanted.GetBoolean();
            const std::string what = !a_shown.ok ? std::string("nothing readable") : a_shown.glyph
                ? std::format("glyph {} (the pad's {})", a_shown.text, a_shown.text.size() == 1 && !PadOfGlyph(a_shown.text[0]).empty() ? PadOfGlyph(a_shown.text[0]) : std::string_view("no button"))
                : std::format("key '{}'", a_shown.text);
            const std::string made = a_mark.hide ? std::string("hidden, only taken controls press it")
                : a_mark.None() ? std::string("left as drawn")
                : a_mark.Pair() ? std::format("the pair '{}'", KeyText(a_mark))
                : a_mark.glyph ? std::format("glyph {}", a_mark.glyph) : std::format("'{}'", KeyText(a_mark));
            const auto ctrl = static_cast<int>(a_meant);
            std::string how;
            if (a_slot >= 0 && a_slot < 12) {
                const auto& x = (a_shown.glyph ? g_route : g_keyRoute)[a_slot];
                how = std::format(" by {}{}{}", route::kViaNames[static_cast<int>(x.via)],
                    x.why != route::Why::Setting ? std::format(" ({})", route::kWhyNames[static_cast<int>(x.why)]) : std::string(), x.nearHead ? ", by the head" : "");
            }
            std::string line = std::format("{}.{} {} '{}' shows {}: control {}{}, {}{}{}", a_menuName, a_key, a_holder[0] == 'S' ? "second icon" : "icon", text, what,
                ctrl >= 0 && ctrl < 12 ? kControlNames[ctrl] : std::string_view("none"), how, made, a_favourite ? " (bFavouriteStickClick)" : "",
                gameShows ? (shownNow ? "" : ", hidden") : ", the game hides it");
            if (s_said.insert(line).second) REX::INFO("prompts: audit {}", line);
        }

        Mark WantedOf(const Shown& a_shown, const Settings& a_s, const Marks& a_marks, Control* a_meant = nullptr)
        {
            bool moved[12];
            std::string map[12];
            for (int i = 0; i < 12; ++i) {
                moved[i] = a_s.controlHand[i] != hands::kControlHand[i];
                map[i] = actions::PromptPad(i) == 0 && input::PadBitOf(a_s.map[i]) != 0 ? a_s.map[i] : std::string(input::PadNameOf(actions::PadFallback(i)));
            }
            return WantedMark(a_shown, map, a_s.laserKeys, a_marks, a_s.laserHandAt, moved, nullptr, a_meant);
        }

        void FixIcon(GV& a_hint, const char* a_holder, const std::string& a_key, MenuHints& a_menu, const Settings& a_s, bool a_pipboy,
            const std::string& a_menuName)
        {
            GV holder, anim, icon, html;
            const bool better = std::string_view(a_holder).starts_with("tfKey");
            if (!a_hint.GetMember(a_holder, &holder) || !holder.IsDisplayObject()) return;
            if (better) icon = holder;
            else {
                if (!holder.GetMember("IconAnimInstance", &anim) || !anim.IsDisplayObject()) return;
                if (!anim.GetMember("Icon_tf", &icon) || !icon.IsDisplayObject()) return;
            }
            if (!icon.GetMember("htmlText", &html) || !html.IsString()) return;
            if (better && a_s.logPrompts && g_betterLogs < 20 && g_betterSeen.insert(a_menuName + '.' + a_key + '=' + html.GetString()).second) {
                ++g_betterLogs;
                REX::INFO("prompts: FallUI's {}.{} reads {} ([Prompts] bFallUiKeys)", a_menuName, a_key, html.GetString());
            }
            const std::string now = html.GetString();
            auto mine = a_menu.written.find(a_key);
            const bool ours = mine != a_menu.written.end() && now == mine->second.html;
            if (ours && mine->second.route == g_routeSerial) return;
            const std::string before = ours ? mine->second.drawn : now;
            if (!ours && mine != a_menu.written.end()) { a_menu.written.erase(mine); mine = a_menu.written.end(); }
            const Shown shown = ReadShown(before);
            const Marks& marks = CurrentMarks(a_s);
            const bool honest = a_s.promptsTrueHints;
            Control meant = Control::None;
            int slot = -1;
            Mark mark = honest ? RoutedMark(shown, g_route, g_keyRoute, marks, &meant, &slot) : WantedOf(shown, a_s, marks, &meant);
            bool favourite = false;
            if (a_pipboy && a_s.promptsFavouriteStickClick && a_s.quickEnabled && a_s.quickFavouriteWheel)
                if (Mark fav = FavouriteMark(shown, a_s.quickOpenHand, marks); !fav.None()) { mark = std::move(fav); favourite = true; }
            if (honest && a_s.promptsWorkshopExit)
                if (Mark exit = WorkshopExitMark(shown, g_route, marks, &meant); !exit.None()) mark = std::move(exit);
            if (a_s.logPrompts) Audit(a_hint, a_holder, a_key, a_menuName, shown, meant, mark, favourite, slot);
            const bool primary = std::string_view(a_holder) == kHolders[0] || std::string_view(a_holder) == kBetterKeys[0];
            if (mark.hide) {
                if (ours) mine->second.route = g_routeSerial;
                if (!primary) return;
                if (better) BetterBox(a_hint, false, a_s);
                GV visible;
                if (a_hint.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean()) {
                    a_hint.SetMember("visible", GV(false));
                    ++g_writes;
                }
                if (a_menu.hidden.insert(a_key).second)
                    REX::INFO("prompts: {}.{} \"{}\" hidden: no control presses it here ([Prompts] bTrueHints)", a_menuName, a_key, shown.text);
                return;
            }
            if (primary && a_menu.hidden.erase(a_key)) {
                if (better) BetterBox(a_hint, true, a_s);
                GV wanted;
                a_hint.SetMember("visible", GV(!(a_hint.GetMember("ButtonVisible", &wanted) && wanted.IsBoolean()) || wanted.GetBoolean()));
                ++g_writes;
                REX::INFO("prompts: {}.{} shown again: \"{}\" ([Prompts] bTrueHints)", a_menuName, a_key, shown.text);
            }
            if (g_images && mark.None() && shown.glyph && shown.text.size() == 1 && ImageOfGameGlyph(shown.text[0]) != glyphs::Glyph::None)
                mark.glyph = shown.text[0];
            if (g_images && mark.None() && shown.glyph && shown.text == "J") {   // the triggers' pair as drawn: NVVR's LT and RT
                mark.glyph = 'I';
                mark.glyph2 = 'N';
            }
            const glyphs::Glyph image = g_images ? ImageOf(mark) : glyphs::Glyph::None;
            const glyphs::Glyph image2 = g_images && mark.Pair() ? ImageOf(SecondOf(mark)) : glyphs::Glyph::None;
            if (mark.None() && !ours) return;
            double was[4]{}, nowAt[4]{};
            const bool measured = Bounds(holder, a_hint, was);
            // a FallUI key field is as tall as its text, so a bigger image is cut off at its edge
            double fieldHeight = 0;
            if (better) {
                GV h, sy;
                if (icon.GetMember("height", &h) && icon.GetMember("scaleY", &sy) && Num(sy) > 0.01) fieldHeight = Num(h) / Num(sy);
            }
            const std::string after = mark.None() ? before
                                      : mark.Pair() ? (image != glyphs::Glyph::None && image2 != glyphs::Glyph::None
                                                          ? WithContent(before, ImageFor(image, before, a_s, fieldHeight) + ImageFor(image2, before, a_s, fieldHeight), kFont)
                                                          : mark.glyph && mark.glyph2 ? WithContent(before, std::string{ mark.glyph, mark.glyph2 }, kFont)
                                                                                      : WithContent(before, KeyText(mark), kWordFont))
                                      : image != glyphs::Glyph::None ? WithContent(before, ImageFor(image, before, a_s, fieldHeight), kFont)
                                      : mark.glyph ? WithGlyph(before, mark.glyph, kFont)
                                                   : WithContent(before, KeyText(mark), kWordFont);
            icon.SetMember("htmlText", GV(after.c_str()));
            GV back;
            if (mark.None()) a_menu.written.erase(a_key);
            else a_menu.written[a_key] = { icon.GetMember("htmlText", &back) && back.IsString() ? std::string(back.GetString()) : after, before, g_routeSerial };
            GV label, x;
            double shift = 0;
            if (measured && Bounds(holder, a_hint, nowAt) && a_hint.GetMember("textField_tf", &label) && label.IsDisplayObject() && label.GetMember("x", &x)) {
                shift = (nowAt[0] + nowAt[2]) - (was[0] + was[2]);
                if (Num(x) >= was[0] + was[2] - 4 && std::abs(shift) > 0.5) label.SetMember("x", GV(Num(x) + shift));
                else shift = 0;
            }
            ++(g_afterAdvance ? g_afterFixes : g_startFixes);
            ++g_writes;
            if (a_s.logPrompts)
                REX::INFO("prompts: {} \"{}\" to {}, its label moved {:.1f}{}{}", a_key, shown.text,
                    mark.None() ? std::string("the game's own again") : mark.Pair() ? std::format("the pair '{}'{}", KeyText(mark), image2 != glyphs::Glyph::None ? " as images" : "")
                    : image != glyphs::Glyph::None ? std::format("image {}", glyphs::Name(image))
                                                      : mark.glyph ? std::format("glyph {}", mark.glyph) : std::format("'{}'", KeyText(mark)), shift,
                    fieldHeight > 0 ? std::format(", in a field {:.1f} high ([Prompts] fFallUiGlyphSize)", fieldHeight) : std::string(),
                    g_afterAdvance ? " (as the menus advanced: [Prompts] bFixAfterAdvance)" : "");
        }

        std::map<std::string, std::string> g_tutorialWritten;
        struct TutorialSource { std::string game; std::uint64_t route = 0; };
        std::map<std::string, TutorialSource> g_tutorialSource;
        std::set<std::size_t> g_tutorialLogged;   // each text once: the HUD's placeholder came back so often it filled a count
        std::map<std::string, std::uint32_t> g_tutorialKeys;
        bool g_tutorialKeysBuilt = false;
        // the HUD's tutorial box would stay up empty, so it's hidden while its text is one we hid
        std::map<std::string, bool> g_tutorialHidden;
        std::optional<bool> g_tutorialWasVisible;

        // the records' own words, so any language's text finds its form
        void BuildTutorialKeys()
        {
            if (g_tutorialKeysBuilt) return;
            g_tutorialKeysBuilt = true;
            int found = 0;
            for (const auto id : kTutorialForms) {
                auto* const message = RE::TESForm::GetFormByID<RE::BGSMessage>(id);
                if (!message) continue;
                RE::BSString text;
                message->GetDescription(text, nullptr);
                const auto key = RecordKey(text.c_str() ? std::string_view(text.c_str()) : std::string_view());
                if (key.empty()) continue;
                const auto [at, added] = g_tutorialKeys.emplace(key, id);
                if (added) ++found;
                else REX::WARN("prompts: tutorial {:06X} reads as {:06X} does, so only that one is reworded", id, at->second);
            }
            REX::INFO("prompts: {} of {} tutorials NGVR words its own way found ([Prompts] bTutorialWords)", found, std::size(kTutorialForms));
        }

        char LowerButton(int a_hand) { return GlyphOfControl(a_hand == 1 ? Control::RightA : Control::LeftA); }

        TutorialFlags TutorialFlagsNow(const Settings& a_s)
        {
            TutorialFlags f;
            f.aimUnmapped = actions::InPlay() && route::SlotOfPad(input::Route(false), input::PadBitOf(PadOfGlyph('I'))) < 0;
            f.raiseToBlock = a_s.meleeEnabled && a_s.raiseToBlock;
            f.powerByTrigger = a_s.meleeEnabled && a_s.meleeTriggerPowerAttack && !a_s.meleeTrigger;
            f.gunBash = a_s.meleeEnabled && a_s.meleeGunBash;
            f.throwByHand = a_s.throwEnabled;
            f.reloadByHand = a_s.reloadEnabled;
            static constexpr std::pair<std::string_view, Control> kEject[]{ { "RightA", Control::RightA }, { "RightB", Control::RightB },
                { "LeftA", Control::LeftA }, { "LeftB", Control::LeftB }, { "RightStick", Control::RightStickClick }, { "LeftStick", Control::LeftStickClick } };
            for (const auto& [name, control] : kEject)
                if (SameWord(a_s.reloadEjectAt, name)) f.eject = GlyphOfControl(control);
            f.vatsFire = a_s.vatsFire;
            f.vatsCrit = a_s.vatsFire && a_s.vatsFireCrit && a_s.vatsFireFillsCrit;
            const int gun = a_s.gunHand, off = 1 - a_s.gunHand;
            if (a_s.vatsCritHands == 1) f.critGlyph = LowerButton(gun);
            else if (a_s.vatsCritHands == 2) f.critGlyph = LowerButton(off);
            else {
                f.critGlyph = LowerButton(off);
                f.critGlyph2 = LowerButton(gun);
            }
            for (const auto& use : a_s.map)
                if (a_s.vatsNearHead > 0 && SameWord(use, "VATS")) f.vatsNearFace = true;
            f.musketCrank = a_s.reloadEnabled && Lower(a_s.reloadCrankWeapons).find("fallout4.esm|01dacf") != std::string::npos;
            for (int i = 11; i >= 0; --i) {
                if (SameWord(a_s.map[i], "Pipboy") || SameWord(a_s.map[i], "B")) f.pipboyEnter = GlyphOfSlot(i, a_s.controlHand[i]);
                if (a_s.menuLayout && SameWord(a_s.menuMap[i], "B")) f.pipboyExit = GlyphOfSlot(i, a_s.controlHand[i]);
            }
            return f;
        }

        // runs with g_tickMutex held
        Mark MarkOfGlyph(char a_pad, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)
        {
            Shown shown;
            shown.ok = true;
            shown.glyph = true;
            shown.text = std::string(1, a_pad);
            if (a_route) return RoutedMark(shown, *a_route, input::Route(true), a_marks);
            if (a_s.promptsTrueHints) return RoutedMark(shown, input::Route(false), input::Route(true), a_marks);
            return WantedOf(shown, a_s, a_marks);
        }

        char TutorialGlyph(char a_c, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)
        {
            if (!a_s.promptsTutorialGlyphs) return 0;
            const int pointing = a_s.workshopPointerHand >= 0 ? a_s.workshopPointerHand : a_s.controlHand[0];   // as input::RouteNow's
            // the font's d-pad arrows are t-w and T-W; with bTwoModes the off hand's stick steps the menu instead
            if (a_route && ((a_c >= 'T' && a_c <= 'W') || (a_c >= 't' && a_c <= 'w'))) {
                if (!a_s.workshopTwoModes) return 0;
                return pointing == 1 ? 'H' : 'M';   // the font's stick clicks: H the left stick, M the right
            }
            // the box opens in General, where the route has no trigger for A, so Spawn's placing trigger is named here
            if (a_route && a_s.workshopTwoModes && a_c == 'A') {
                const int hand = a_s.workshopPlaceOnPointing ? pointing : 1 - pointing;
                return GlyphOfControl(hand == 1 ? Control::RightTrigger : Control::LeftTrigger);
            }
            if (PadOfGlyph(a_c).empty()) return 0;
            if (PadOfGlyph(a_c) == "back" && a_s.workshopHoldToEnter)
                return a_marks[static_cast<int>(a_s.gunHand == 1 ? Control::LeftB : Control::RightB)].glyph;
            const Mark mark = MarkOfGlyph(a_c, a_s, a_marks, a_route);
            if (mark.hide) return 0;
            if (mark.glyph == 0 && g_images && ImageOf(mark) == glyphs::Glyph::RGrip) return kRightGripMark;
            if (mark.glyph == 0 && g_images && ImageOf(mark) == glyphs::Glyph::LGrip) return kLeftGripMark;
            return mark.glyph;
        }

        void FixTutorialFields(GV& a_obj, const std::string& a_path, int a_depth, const Settings& a_s, int a_off, const route::Uses* a_route = nullptr)
        {
            GV html;
            const bool hud = a_route == nullptr && a_path.starts_with("TutorialText_mc");
            if (a_obj.GetMember("htmlText", &html) && html.IsString()) {
                std::string before = html.GetString();
                auto& mine = g_tutorialWritten[a_path];
                auto& source = g_tutorialSource[a_path];
                bool redo = false;
                if (before == mine && !mine.empty() && source.route != g_routeSerial && !source.game.empty()) {
                    before = source.game;
                    mine.clear();
                    redo = true;
                }
                if (before != mine) {
                    source = { before, g_routeSerial };
                    const std::string game = before;
                    std::uint32_t form = 0;
                    bool reworded = false, hide = false;
                    if (hud && a_s.promptsTutorialWords && Lower(before).find("controller_buttons") != std::string::npos) {
                        BuildTutorialKeys();
                        if (const auto at = g_tutorialKeys.find(TutorialKey(before)); at != g_tutorialKeys.end()) {
                            form = at->second;
                            if (const auto words = TutorialWords(form, TutorialFlagsNow(a_s))) {
                                reworded = true;
                                if (words->empty()) hide = true;
                                else before = TutorialHtml(before, *words);
                            }
                        }
                    }
                    // a pad button no control presses here; the play route only, as menus answer other buttons
                    std::string unmapped, left;
                    const bool checkUnmapped = hud && a_s.promptsTutorialHideUnmapped && actions::InPlay();
                    const route::Uses play = checkUnmapped ? input::Route(false) : route::Uses{};
                    int changed = 0;
                    const Marks& marks = CurrentMarks(a_s);
                    const std::function<std::string(char, bool)> image = g_images && a_s.promptsTutorialGlyphs ?
                        std::function<std::string(char, bool)>([&before, &a_s](char a_c, bool a_mark) {
                            return ImageFor(a_mark ? ImageOfGlyph(a_c) : ImageOfGameGlyph(a_c), before, a_s);
                        }) : nullptr;
                    // every d-pad glyph becomes the same stick with bTwoModes, so each direction is spelt out in words
                    const std::string from = a_route && a_s.workshopTwoModes ? WithDpadWords(before) : before;
                    const auto after = SwapGlyphRuns(from, [a_off, &marks, &a_s, a_route, checkUnmapped, &play, &unmapped, &left](char a_c) -> char {
                        if (const char control = ControlOfMark(a_c)) return control;
                        if (a_off >= 0)
                            if (const char armor = ArmorActivateGlyph(a_c, a_off, &marks)) return armor;
                        const char glyph = TutorialGlyph(a_c, a_s, marks, a_route);
                        if (glyph == 0) left += a_c;
                        if (checkUnmapped && glyph == 0)
                            if (const auto bits = PadBitsOfGlyph(a_c); bits != 0) {
                                bool any = false;
                                for (std::uint32_t bit = 1; bit <= bits && !any; bit <<= 1)
                                    if ((bits & bit) != 0 && route::SlotOfPad(play, bit) >= 0) any = true;
                                if (!any) unmapped += a_c;
                            }
                        return glyph;
                    }, &changed, image);
                    if (!unmapped.empty()) hide = true;
                    const bool glyphs = Lower(game).find("controller_buttons") != std::string::npos;
                    if (a_s.logPrompts && (form || glyphs || hide) && g_tutorialLogged.size() < 200 && g_tutorialLogged.insert(std::hash<std::string>{}(game)).second) {
                        const std::string what = hide ? !unmapped.empty() ? std::format("hidden, as no control has the pad's {} ([Prompts] bTutorialHideUnmapped)", unmapped)
                                                                          : std::format("hidden, as {:06X} doesn't apply ([Prompts] bTutorialWords)", form)
                                               : reworded ? std::format("{:06X} in NGVR's words ([Prompts] bTutorialWords), {} glyph(s) changed", form, changed)
                                               : changed ? std::format("{} glyph(s) changed", changed) : std::string("left");
                        REX::INFO("prompts: tutorial {} {}{}: {}{}", a_path, what, left.empty() || hide ? std::string() : std::format(", the pad's {} left as drawn", left), game,
                            changed || reworded ? std::format(" -> {}", after) : std::string());
                    }
                    if (hud) g_tutorialHidden[a_path] = hide;
                    if (hide) {
                        a_obj.SetMember("htmlText", GV(""));
                        ++g_writes;
                        GV back;
                        mine = a_obj.GetMember("htmlText", &back) && back.IsString() ? std::string(back.GetString()) : std::string();
                    } else if (changed || redo || reworded) {
                        a_obj.SetMember("htmlText", GV(changed || reworded ? after.c_str() : before.c_str()));
                        ++g_writes;
                        GV back;
                        mine = a_obj.GetMember("htmlText", &back) && back.IsString() ? std::string(back.GetString()) : changed ? after : before;
                    } else {
                        mine = before;
                    }
                }
            }
            if (a_depth >= 3) return;
            const int n = ChildCount(a_obj);
            for (int i = 0; i < n; ++i) {
                GV child;
                if (!ChildAt(a_obj, i, child)) continue;
                FixTutorialFields(child, a_path + '.' + (NameOf(child).empty() ? std::to_string(i) : NameOf(child)), a_depth + 1, a_s, a_off, a_route);
            }
        }

        void FixTutorial(GV& a_root, const Settings& a_s)
        {
            const bool armor = a_s.powerArmorExitOffHand && RE::PowerArmor::PlayerInPowerArmor();
            if (!armor && !a_s.promptsTutorialGlyphs && !a_s.promptsTutorialWords && !a_s.promptsTutorialHideUnmapped) return;
            GV group, tutorial;
            if (!a_root.GetMember("HUDNotificationsGroup_mc", &group) || !group.IsDisplayObject()) return;
            if (!group.GetMember("TutorialText_mc", &tutorial) || !tutorial.IsDisplayObject()) return;
            FixTutorialFields(tutorial, "TutorialText_mc", 0, a_s, armor ? 1 - a_s.gunHand : -1);
            const bool hidden = std::ranges::any_of(g_tutorialHidden, [](const auto& a_p) { return a_p.second; });
            GV visible;
            if (hidden) {
                if (!g_tutorialWasVisible) g_tutorialWasVisible = tutorial.GetMember("visible", &visible) && visible.IsBoolean() ? visible.GetBoolean() : true;
                tutorial.SetMember("visible", GV(false));
            } else if (g_tutorialWasVisible) {
                tutorial.SetMember("visible", GV(*g_tutorialWasVisible));
                g_tutorialWasVisible.reset();
            }
        }

        // the level-up notice's "Hold (B)" is PromptMenu's message; FallUI's has it in PromptMenuPanel_mc.MessageHolder_mc
        void FixPromptMessage(GV& a_root, const Settings& a_s)
        {
            if (!a_s.promptsTutorialGlyphs) return;
            FixTutorialFields(a_root, "PromptMenu", 0, a_s, -1);
        }

        // glyphs follow input::WorkshopRoute, not the route now: while a box is up every control is mapped for the box
        void FixWorkshopBox(GV& a_root, const Settings& a_s)
        {
            if (!a_s.promptsTutorialGlyphs || !workshop::InMode() || lockpick::BoxUp()) return;
            GV body;
            if (!a_root.GetMember("Body_tf", &body) || !body.IsDisplayObject()) {
                bool found = false;
                const int n = ChildCount(a_root);
                for (int i = 0; i < n && !found; ++i) {
                    GV child;
                    found = ChildAt(a_root, i, child) && child.GetMember("Body_tf", &body) && body.IsDisplayObject();
                }
                if (!found) return;
            }
            const auto route = input::WorkshopRoute();
            FixTutorialFields(body, "MessageBoxMenu.Body_tf", 3, a_s, -1, &route);
        }

        // the game shows no critical hint with the meter full and bFire, and sHiddenHints can hide VATS's button bar
        struct CritLabel
        {
            std::string game, mine, marks, autoSize;
            bool        shown = false;
            int         logs = 0;
        };
        CritLabel g_crit;

        void FixCritLabel(GV& a_root, const Settings& a_s)
        {
            GV group, meter, field, html;
            if (!a_root.GetMember("BottomCenterGroup_mc", &group) || !group.IsDisplayObject()) return;
            if (!group.GetMember("CritMeter_mc", &meter) || !meter.IsDisplayObject()) return;
            if (!meter.GetMember("DisplayText_tf", &field) || !field.IsDisplayObject()) return;
            if (!field.GetMember("htmlText", &html) || !html.IsString()) return;
            const std::string now = html.GetString();
            std::vector<Mark> marks;
            std::string key;
            if (a_s.vatsCritPrompt && vats::CritTakes() && !vats::CritArmed()) {
                const auto route = input::Route(false);
                const Marks& all = CurrentMarks(a_s);
                for (int onHand = 1; onHand >= 0; --onHand)
                    for (int i = 0; i < 12; ++i)
                        if (route[i].why == route::Why::VatsCrit && (route[i].hand == a_s.gunHand) == (onHand == 1)) {
                            marks.push_back(all[i]);
                            key += std::format("control {} {}; ", i, all[i].glyph ? std::format("glyph {}", all[i].glyph) : std::format("'{}'", all[i].text));
                        }
            }
            if (marks.empty()) {
                if (!g_crit.shown) return;
                g_crit.shown = false;
                if (now == g_crit.mine) field.SetMember("htmlText", GV(g_crit.game.c_str()));
                if (!g_crit.autoSize.empty()) field.SetMember("autoSize", GV(g_crit.autoSize.c_str()));
                ++g_writes;
                if (g_crit.logs < 40 && ++g_crit.logs) REX::INFO("prompts: the crit meter's label as the game wrote it again ([VATS] bCritPrompt)");
                return;
            }
            if (g_images) key += "NVVR's glyphs; ";
            if (g_crit.shown && now == g_crit.mine && key == g_crit.marks) return;
            if (!g_crit.shown) {
                GV size;
                g_crit.autoSize = field.GetMember("autoSize", &size) && size.IsString() ? std::string(size.GetString()) : std::string();
            }
            if (!g_crit.shown || now != g_crit.mine) g_crit.game = now;
            const auto image = [&](const Mark& a_m) { return ImageFor(ImageOf(a_m), g_crit.game, a_s); };
            const std::string want = WithMarksBefore(g_crit.game, marks, kFont, g_images ? std::function<std::string(const Mark&)>(image) : nullptr);
            field.SetMember("autoSize", GV("right"));
            field.SetMember("htmlText", GV(want.c_str()));
            ++g_writes;
            GV back;
            g_crit.mine = field.GetMember("htmlText", &back) && back.IsString() ? std::string(back.GetString()) : want;
            g_crit.marks = key;
            g_crit.shown = true;
            if (g_crit.logs < 40 && ++g_crit.logs)
                REX::INFO("prompts: the crit meter's label shows the controls that arm a critical ({}) ([VATS] bCritPrompt): {}", key, g_crit.mine);
        }

        bool HideHint(GV& a_hint, const std::string& a_menuName, const std::string& a_path, const Settings& a_s)
        {
            if (a_s.hiddenHints.empty()) return false;
            bool hide = ui::NameInList(a_s.hiddenHints, a_path);
            // matched by label as FallUI names its bar's buttons in the order the movie made them, such as instance426
            if (!hide && a_s.hiddenHints.find(':') != std::string::npos) {
                const auto labelOf = [&a_hint](const char* a_field) {
                    GV label, text;
                    return a_hint.GetMember(a_field, &label) && label.IsDisplayObject() && label.GetMember("text", &text) && text.IsString() && text.GetString()
                               ? std::string(text.GetString()) : std::string();
                };
                std::string label = labelOf("textField_tf");   // a BSButtonHint's
                if (label.empty()) label = labelOf("tf");       // a FallUI BetterButton's
                hide = !label.empty() && ui::NameInList(a_s.hiddenHints, a_menuName + ':' + label);
            }
            if (!hide) return false;
            GV visible;
            if (a_hint.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean()) {
                a_hint.SetMember("visible", GV(false));
                ++g_writes;
                static std::set<std::string> s_said;
                if (s_said.emplace(a_path).second) REX::INFO("prompts: {} hidden (sHiddenHints)", a_path);
            }
            return true;
        }

        std::set<std::string> g_whileHidden;
        void HideWhileOpen(RE::UI* a_ui, const Settings& a_s)
        {
            if (a_s.hiddenHints.find('@') == std::string::npos && g_whileHidden.empty()) return;
            std::string_view list = a_s.hiddenHints;
            std::set<std::string> wanted;
            while (!list.empty()) {
                const auto end = list.find_first_of(", ");
                const std::string item(list.substr(0, end));
                list.remove_prefix(end == std::string_view::npos ? list.size() : end + 1);
                const auto at = item.find('@'), dot = item.find('.');
                if (at == std::string::npos || dot == std::string::npos || dot > at) continue;
                const std::string open = item.substr(at + 1);
                bool isOpen = false;
                for (const auto& menu : menus::Stack(a_ui))
                    if (menu && open == menu->menuName.c_str()) isOpen = true;
                if (isOpen) wanted.insert(item);
            }
            for (const auto& menu : menus::Stack(a_ui)) {
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                if (!movie) continue;
                const std::string name = menu->menuName.c_str();
                for (const auto& item : wanted)
                    if (item.compare(0, name.size() + 1, name + '.') == 0) {
                        GV element, visible;
                        const std::string path = "root." + item.substr(name.size() + 1, item.find('@') - name.size() - 1);
                        if (!movie->GetVariable(&element, path.c_str()) || !element.IsDisplayObject()) continue;
                        if (element.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean()) {
                            element.SetMember("visible", GV(false));
                            if (g_whileHidden.insert(item).second) REX::INFO("prompts: {} hidden while {} is open (sHiddenHints)", item.substr(0, item.find('@')), item.substr(item.find('@') + 1));
                        }
                    }
                for (auto it = g_whileHidden.begin(); it != g_whileHidden.end();) {
                    if (wanted.contains(*it) || it->compare(0, name.size() + 1, name + '.') != 0) { ++it; continue; }
                    GV element;
                    const std::string path = "root." + it->substr(name.size() + 1, it->find('@') - name.size() - 1);
                    if (movie->GetVariable(&element, path.c_str()) && element.IsDisplayObject()) element.SetMember("visible", GV(true));
                    REX::INFO("prompts: {} shown again (sHiddenHints)", it->substr(0, it->find('@')));
                    it = g_whileHidden.erase(it);
                }
            }
        }

        // skips the root's colour transform, which BoxLayer's sprite gets too; the sleep menu's white text is tinted green above it
        double TintedColour(GV& a_obj, double a_colour)
        {
            const auto packed = static_cast<std::uint32_t>(a_colour);
            double rgb[3]{ static_cast<double>((packed >> 16) & 0xFF), static_cast<double>((packed >> 8) & 0xFF), static_cast<double>(packed & 0xFF) };
            GV at = a_obj;
            for (int depth = 0; depth < 32 && at.IsDisplayObject(); ++depth) {
                GV up, upper, t, ct;
                if (!at.GetMember("parent", &up) || !up.IsDisplayObject() || !up.GetMember("parent", &upper) || !upper.IsDisplayObject()) break;
                if (at.GetMember("transform", &t) && t.IsObject() && t.GetMember("colorTransform", &ct) && ct.IsObject()) {
                    const char* names[6]{ "redMultiplier", "greenMultiplier", "blueMultiplier", "redOffset", "greenOffset", "blueOffset" };
                    double v[6]{ 1, 1, 1, 0, 0, 0 };
                    for (int i = 0; i < 6; ++i) {
                        GV n;
                        if (ct.GetMember(names[i], &n) && n.IsNumber()) v[i] = n.GetNumber();
                    }
                    for (int i = 0; i < 3; ++i) rgb[i] = std::clamp(rgb[i] * v[i] + v[i + 3], 0.0, 255.0);
                }
                at = up;
            }
            return static_cast<double>((static_cast<std::uint32_t>(rgb[0]) << 16) | (static_cast<std::uint32_t>(rgb[1]) << 8) | static_cast<std::uint32_t>(rgb[2]));
        }

        // own sprite for the box: drawn on the hint's graphics it took the hover off a pointer at the edge
        bool BoxLayer(Scaleform::GFx::Movie* a_movie, GV& a_root, GV& a_layer)
        {
            const GV name("ngvrHoverBox");
            if (a_root.Invoke("getChildByName", &a_layer, &name, 1) && a_layer.IsDisplayObject()) {
                GV count;
                if (a_root.GetMember("numChildren", &count) && count.IsNumber()) {
                    const GV args[2]{ a_layer, GV(count.GetNumber() - 1) };
                    a_root.Invoke("setChildIndex", nullptr, args, 2);   // over whatever the menu added since
                }
                return true;
            }
            if (!a_movie) return false;
            a_movie->CreateObject(&a_layer, "flash.display.Sprite");
            if (!a_layer.IsDisplayObject()) return false;
            a_layer.SetMember("name", name);
            a_layer.SetMember("mouseEnabled", GV(false));
            a_layer.SetMember("mouseChildren", GV(false));
            return a_root.Invoke("addChild", nullptr, &a_layer, 1);
        }

        // fetched the first time a pass needs it, so the HUD and menus with nothing under the pointer get none
        struct LazyLayer
        {
            Scaleform::GFx::Movie* movie;
            GV&                    root;
            GV                     layer{};
            int                    state = 0;
            GV* Get()
            {
                if (state == 0) state = BoxLayer(movie, root, layer) ? 1 : -1;
                return state == 1 ? &layer : nullptr;
            }
        };

        void HoverBox(Scaleform::GFx::Movie* a_movie, GV& a_root, LazyLayer& a_layers, GV& a_hint, MenuHints& a_menu, const std::string& a_key, const Settings& a_s,
            const std::string& a_menuName)
        {
            GV over;
            const bool overNow = a_hint.GetMember("bMouseOver", &over) && over.IsBoolean() && over.GetBoolean();
            if (a_s.logPrompts && overNow != a_menu.over.contains(a_key)) {
                if (overNow) a_menu.over.insert(a_key); else a_menu.over.erase(a_key);
                REX::INFO("prompts: {}.{} the game's bMouseOver {}{}", a_menuName, a_key, overNow ? "on" : "off", g_afterAdvance ? " (as the menu advanced)" : "");
            }
            const bool on = a_s.promptsHoverBox && overNow;
            const bool was = a_menu.boxed.contains(a_key);
            // drawn ahead, hidden, as lines drawn after the advance reach the picture a frame late; the HUD's are never hovered
            const bool ahead = a_s.promptsHoverBox && !g_afterAdvance && a_menuName != "HUDMenu";
            if (!on && !was && !ahead) return;
            GV* a_layer = a_layers.Get();
            if (!a_layer) return;
            const std::string boxName = "box " + a_key;
            const GV nameValue(boxName.c_str());
            GV box;
            bool made = false;
            if (!a_layer->Invoke("getChildByName", &box, &nameValue, 1) || !box.IsDisplayObject()) {
                if (!a_movie) return;
                GV count;
                if (a_layer->GetMember("numChildren", &count) && count.IsNumber() && count.GetNumber() >= 64) {   // hints the menu has since replaced
                    const GV first(0.0);
                    for (int i = static_cast<int>(count.GetNumber()); i > 0; --i) a_layer->Invoke("removeChildAt", nullptr, &first, 1);
                    a_menu.boxAt.clear();
                    a_menu.boxed.clear();
                }
                a_movie->CreateObject(&box, "flash.display.Sprite");
                if (!box.IsDisplayObject()) return;
                box.SetMember("name", nameValue);
                box.SetMember("visible", GV(false));
                box.SetMember("mouseEnabled", GV(false));
                a_layer->Invoke("addChild", nullptr, &box, 1);
                a_menu.boxAt.erase(a_key);
                made = true;
            }
            double b[4]{};
            if ((on || ahead) && Bounds(a_hint, a_root, b) && b[2] > 0 && b[3] > 0) {
                const auto drawnAt = a_menu.boxAt.find(a_key);
                bool moved = drawnAt == a_menu.boxAt.end();
                for (int i = 0; i < 4 && !moved; ++i) moved = std::fabs(b[i] - drawnAt->second[i]) >= 0.5;
                GV g;
                if (moved && box.GetMember("graphics", &g) && g.IsObject()) {
                    double colour = 0xFFFFFF;
                    GV tf, c;
                    if (a_hint.GetMember("textField_tf", &tf) && tf.IsDisplayObject() && tf.GetMember("textColor", &c) && c.IsNumber()) colour = c.GetNumber();
                    colour = TintedColour(tf.IsDisplayObject() ? tf : a_hint, colour);
                    const double w = a_s.promptsHoverBoxWidth, pad = w + 1.0;
                    const GV style[3]{ GV(w), GV(colour), GV(1.0) };
                    const GV rect[4]{ GV(b[0] - pad), GV(b[1] - pad), GV(b[2] + 2 * pad), GV(b[3] + 2 * pad) };
                    g.Invoke("clear", nullptr, nullptr, 0);
                    const bool drawn = g.Invoke("lineStyle", nullptr, style, 3) && g.Invoke("drawRect", nullptr, rect, 4);
                    a_menu.boxAt[a_key] = { b[0], b[1], b[2], b[3] };
                    if (was) ++g_writes;
                    if (a_s.logPrompts || !drawn)
                        REX::INFO("prompts: {}.{}: its box {} round ({:.0f} {:.0f} {:.0f} {:.0f}) of the menu's stage in {:#08x}, {}{} ([Prompts] bHoverBox)", a_menuName, a_key,
                            drawn ? "drawn" : "NOT drawn", b[0], b[1], b[2], b[3], static_cast<std::uint32_t>(colour), made ? "new, " : "", was ? "showing" : on ? "showing now" : "hidden");
                }
            }
            if (on == was) return;
            box.SetMember("visible", GV(on));
            if (on) a_menu.boxed.insert(a_key); else a_menu.boxed.erase(a_key);
            ++g_writes;
            if (a_s.logPrompts)
                REX::INFO("prompts: {}.{} {} the pointer: its box {}{} ([Prompts] bHoverBox)", a_menuName, a_key, on ? "under" : "no longer under", on ? "shown" : "hidden",
                    g_afterAdvance ? " as the menu advanced" : "");
        }

        void FixMenu(Scaleform::GFx::Movie* a_movie, GV& a_root, MenuHints& a_menu, const Settings& a_s, const std::string& a_menuName)
        {
            std::set<std::string> seen;
            LazyLayer layers{ a_movie, a_root };
            for (const auto& chain : a_menu.places) {
                GV place;
                if (!Resolve(a_root, chain, place)) continue;
                std::string where;
                for (const auto& n : chain) { where += n; where += '.'; }
                const int n = ChildCount(place);
                // the Pip-Boy's hints are drawn by ButtonBarMenu while it's open; the perk chart over it has its own bar
                static const RE::BSFixedString& s_pipboy = Forever<RE::BSFixedString>("PipboyMenu");
                const bool pipboy = a_menuName == "PipboyMenu" || (a_menuName == "ButtonBarMenu" && menus::IsOpen(RE::UI::GetSingleton(), s_pipboy));
                for (int i = 0; i < n; ++i) {
                    GV hint;
                    if (!ChildAt(place, i, hint) || !IsHint(hint)) continue;
                    const std::string name = where + NameOf(hint);
                    if (HideHint(hint, a_menuName, a_menuName + '.' + name, a_s)) continue;
                    seen.insert(name);
                    // glyph before box: box first, a newly hovered hint was boxed at the game's glyph width, then again at NGVR's
                    if (IsBetterButton(hint))
                        for (const char* h : kBetterKeys) FixIcon(hint, h, name + '.' + h, a_menu, a_s, pipboy, a_menuName);
                    else
                        for (const char* h : kHolders) FixIcon(hint, h, name + '.' + h, a_menu, a_s, pipboy, a_menuName);
                    HoverBox(a_movie, a_root, layers, hint, a_menu, name, a_s, a_menuName);
                }
            }
            // boxes live on the layer, not the hint, so a hidden, gone or replaced hint's box is hidden here
            for (auto it = a_menu.boxed.begin(); it != a_menu.boxed.end();) {
                if (seen.contains(*it)) { ++it; continue; }
                const std::string boxName = "box " + *it;
                const GV nameValue(boxName.c_str());
                GV box;
                GV* layer = layers.Get();
                if (layer && layer->Invoke("getChildByName", &box, &nameValue, 1) && box.IsDisplayObject()) {
                    box.SetMember("visible", GV(false));
                    ++g_writes;
                }
                if (a_s.logPrompts) REX::INFO("prompts: {}.{} not in the menu's hints now: its box hidden ([Prompts] bHoverBox)", a_menuName, *it);
                it = a_menu.boxed.erase(it);
            }
        }

        // children that show, four levels down, because getBounds counts hidden ones too; a full-stage backdrop is gone into instead
        bool ShowsOf(GV& a_v, GV& a_space, const double (&a_stage)[4], double (&a_box)[4], int a_depth = 0)
        {
            GV visible, alpha;
            a_v.GetMember("visible", &visible);
            a_v.GetMember("alpha", &alpha);
            if ((visible.IsBoolean() && !visible.GetBoolean()) || (!alpha.IsUndefined() && Num(alpha) <= 0.01)) return false;
            double b[4];
            if (!Bounds(a_v, a_space, b) || !(b[2] > 0) || !(b[3] > 0)) return false;
            const bool covers = b[2] >= 0.9 * a_stage[2] && b[3] >= 0.9 * a_stage[3];
            const int n = a_depth < 4 ? ChildCount(a_v) : 0;
            if (n <= 0) {
                if (covers) return false;
                a_box[0] = b[0], a_box[1] = b[1], a_box[2] = b[0] + b[2], a_box[3] = b[1] + b[3];
                return true;
            }
            bool any = false;
            for (int i = 0; i < n && i < 64; ++i) {
                GV child;
                double c[4];
                if (!ChildAt(a_v, i, child) || !ShowsOf(child, a_space, a_stage, c, a_depth + 1)) continue;
                if (!any) std::copy(std::begin(c), std::end(c), a_box);
                else a_box[0] = std::min(a_box[0], c[0]), a_box[1] = std::min(a_box[1], c[1]), a_box[2] = std::max(a_box[2], c[2]), a_box[3] = std::max(a_box[3], c[3]);
                any = true;
            }
            return any;
        }

        bool SmallPanelListed(std::string_view a_list, std::string_view a_name)
        {
            while (!a_list.empty()) {
                const auto end = a_list.find(';');
                auto entry = a_list.substr(0, end);
                a_list.remove_prefix(end == std::string_view::npos ? a_list.size() : end + 1);
                while (!entry.empty() && entry.front() == ' ') entry.remove_prefix(1);
                if (entry.size() > a_name.size() && entry.starts_with(a_name) && (entry[a_name.size()] == ':' || entry[a_name.size()] == '@')) return true;
            }
            return false;
        }

        void NoteShows(Scaleform::GFx::Movie* a_movie, GV& a_root, const std::string& a_name)
        {
            Scaleform::GFx::Viewport vp;
            a_movie->GetViewport(&vp);
            const auto vis = a_movie->GetVisibleFrameRect();
            const double stage[4]{ vis.x1, vis.y1, vis.x2 - vis.x1, vis.y2 - vis.y1 };
            double box[4];
            if (!(stage[2] > 0) || !(stage[3] > 0) || vp.bufferWidth <= 0 || vp.bufferHeight <= 0 || !ShowsOf(a_root, a_root, stage, box)) return;
            const double sx = vp.width / stage[2], sy = vp.height / stage[3];
            const float part[4]{ static_cast<float>((vp.left + (box[0] - stage[0]) * sx) / vp.bufferWidth), static_cast<float>((vp.top + (box[1] - stage[1]) * sy) / vp.bufferHeight),
                static_cast<float>((vp.left + (box[2] - stage[0]) * sx) / vp.bufferWidth), static_cast<float>((vp.top + (box[3] - stage[1]) * sy) / vp.bufferHeight) };
            panel::NoteMenuShows(a_name, part);
        }

        void Tick()
        {
            const auto& s = GetSettings();
            auto* ui = RE::UI::GetSingleton();
            if (!ui) return;
            std::scoped_lock tickLock(g_tickMutex);
            const auto start = Clock::now();
            if (s.promptsTrueHints) {
                const auto route = input::Route(false), keys = input::Route(true);
                if (route != g_route || keys != g_keyRoute) {
                    g_route = route;
                    g_keyRoute = keys;
                    ++g_routeSerial;
                }
            }
            if (const bool images = s.promptsNvvrGlyphs && hintimages::Ready(); images != g_images) {
                g_images = images;
                ++g_routeSerial;
                REX::INFO("prompts: the hints' glyphs are {} ([Prompts] bNvvrGlyphs)", images ? "NVVR's images" : "the game's font");
            }
            std::map<std::string, MenuHints> kept;
            std::string found;
            bool bigWalked = false, walked = false, looks = false;
            for (const auto& menu : menus::Stack(ui)) {
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                if (!movie) continue;
                GV root;
                if (!movie->GetVariable(&root, "root") || !root.IsObject()) continue;
                const std::string name = menu->menuName.c_str();
                auto at = g_menus.find(name);
                MenuHints hints = at != g_menus.end() ? std::move(at->second) : MenuHints{};
                const bool small = hints.objects >= 0 && hints.objects <= kSmallMenu;
                if (hints.objects < 0 || small || (!bigWalked && start >= hints.nextWalk)) {
                    if (!small && hints.objects >= 0) bigWalked = true;
                    walked = true;
                    std::vector<Chain> places;
                    Chain chain;
                    int nodes = 0;
                    Find(root, chain, places, 0, nodes);
                    if (places != hints.places || hints.objects < 0) {
                        found += ' ' + name + " (" + std::to_string(nodes) + (nodes > 5000 ? " objects, the cap):" : " objects):");
                        for (const auto& p : places) {
                            found += ' ';
                            for (const auto& n : p) { found += n; found += '.'; }
                        }
                        if (places.empty()) found += " none";
                    }
                    hints.places = std::move(places);
                    if (hints.objects < 0) hints.opened = start;
                    hints.objects = nodes;
                    // a bar built after its menu opens is found soon: FallUI's container builds its bar up to 5 s on
                    const bool young = s.promptsNewMenuSeconds > 0 && start - hints.opened < std::chrono::duration<float>(s.promptsNewMenuSeconds);
                    hints.nextWalk = start + (young ? std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(s.promptsNewMenuWalkEvery))
                                                    : Clock::duration(kWalkEvery));
                }
                FixMenu(movie, root, hints, s, name);
                if (name == "HUDMenu") {
                    FixTutorial(root, s);
                    FixCritLabel(root, s);
                }
                if (name == "LooksMenu") { FixLooks(root, s); looks = true; }
                if (name == "PromptMenu") FixPromptMessage(root, s);
                if (name == "MessageBoxMenu") {
                    FixLockBox(root, s);
                    FixWorkshopBox(root, s);
                }
                if (s.smallPanelFits && (name == "MessageBoxMenu" || SmallPanelListed(s.smallPanelMenus, name))) NoteShows(movie, root, name);
                kept[name] = std::move(hints);
            }
            g_menus = std::move(kept);
            if (!looks && g_looksFaceUp.exchange(false)) REX::INFO("prompts: LooksMenu gone: A as before ([Looks] bNoFaceScreen)");
            HideWhileOpen(ui, s);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            if (!found.empty() && g_findLogs < 40) {
                ++g_findLogs;
                REX::INFO("prompts: hints found in{}; that frame took {:.2f} ms", found, ms);
            }
            double& slowest = bigWalked ? g_slowestWalk : g_slowestFix;
            if (ms > slowest * 1.25 && ms > 0.1) {
                slowest = ms;
                REX::INFO("prompts: slowest frame {} so far, {:.2f} ms", bigWalked ? "with a big menu's walk" : walked ? "with new or small menus walked" : "without a walk", ms);
            }
        }
    }

    bool LooksFaceUp() { return g_looksFaceUp.load(); }

    void Update()
    {
        if (!GetSettings().promptsEnabled || g_asked.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { g_asked = false; return; }
        task->AddUITask([] { Tick(); g_asked = false; });
    }

    namespace
    {
        std::uint32_t g_recaptures = 0;
        double        g_slowestAfter = 0;

        void AfterAdvanceLog(const Settings& s)
        {
            if (!s.logPrompts) return;
            static auto s_since = std::chrono::steady_clock::now();
            if (const auto now = std::chrono::steady_clock::now(); now - s_since >= std::chrono::seconds(10)) {
                s_since = now;
                if (g_afterFixes || g_startFixes || g_recaptures)
                    REX::INFO("prompts: in 10 s, {} icons written after their menu's advance and {} captures again, the longest pass {:.2f} ms; {} icons at the frames' start ([Prompts] bFixAfterAdvance)",
                        g_afterFixes, g_recaptures, g_slowestAfter, g_startFixes);
                g_afterFixes = g_startFixes = g_recaptures = 0;
                g_slowestAfter = 0;
            }
        }

        // the timed walks let FallUI's late container bar show the game's glyphs for a few frames first
        bool WatchBars(GV& a_root, MenuHints& a_menu, const Settings& a_s, const std::string& a_name)
        {
            static std::string s_from = "\x01";
            static std::vector<std::pair<std::string, Chain>> s_bars;
            if (a_s.promptsWatchBars != s_from) {
                s_from = a_s.promptsWatchBars;
                s_bars.clear();
                std::string_view list = s_from;
                while (!list.empty()) {
                    const auto end = list.find_first_of(", ");
                    const std::string_view item = list.substr(0, end);
                    list.remove_prefix(end == std::string_view::npos ? list.size() : end + 1);
                    const auto dot = item.find('.');
                    if (dot == std::string_view::npos || dot == 0) continue;
                    Chain chain;
                    for (std::string_view rest = item.substr(dot + 1); !rest.empty();) {
                        const auto d = rest.find('.');
                        chain.emplace_back(rest.substr(0, d));
                        rest.remove_prefix(d == std::string_view::npos ? rest.size() : d + 1);
                    }
                    if (!chain.empty()) s_bars.emplace_back(std::string(item.substr(0, dot)), std::move(chain));
                }
            }
            bool changed = false;
            std::string which;
            int count = 0;
            for (const auto& [menu, chain] : s_bars) {
                if (menu != a_name) continue;
                GV bar;
                const int n = Resolve(a_root, chain, bar) ? ChildCount(bar) : -1;
                std::string key;
                for (const auto& c : chain) { key += c; key += '.'; }
                auto& was = a_menu.watched.try_emplace(key, -1).first->second;
                if (was == n) continue;
                was = n;
                if (n > 0) { changed = true; which = key; count = n; }
            }
            if (!changed) return false;
            const auto start = Clock::now();
            std::vector<Chain> places;
            Chain chain;
            int nodes = 0;
            Find(a_root, chain, places, 0, nodes);
            a_menu.places = std::move(places);
            a_menu.objects = nodes;
            static int s_said = 0;
            if (s_said++ < 40)
                REX::INFO("prompts: {}'s watched bar {} has {} now: walked at once, {} places in {} objects, {:.2f} ms ([Prompts] sWatchBars)", a_name, which, count,
                    a_menu.places.size(), nodes, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
            return true;
        }

        void AfterMenuAdvance(RE::IMenu* a_menu)
        {
            const auto& s = GetSettings();
            auto* movie = a_menu ? a_menu->uiMovie.get() : nullptr;
            if (!movie || !s.promptsEnabled) return;
            // [UI] sHideHudElements again here: FallUI shows its torch in this advance, after the UI task's hide
            if (a_menu->menuName == "HUDMenu") {
                const bool hid = handhud::HideListedIn(movie), faded = handhud::KeepFaded(movie);
                if (hid || faded) movie->Capture(true);
            }
            const auto start = Clock::now();
            std::scoped_lock tickLock(g_tickMutex);
            const auto at = g_menus.find(a_menu->menuName.c_str());
            if (at == g_menus.end()) return;
            const bool hud = at->first == "HUDMenu";
            GV root;
            if (!s.promptsWatchBars.empty() && movie->GetVariable(&root, "root") && root.IsObject()) WatchBars(root, at->second, s, at->first);
            if (at->second.places.empty() && !hud && at->first != "PromptMenu") return;
            if (!root.IsObject() && (!movie->GetVariable(&root, "root") || !root.IsObject())) return;
            g_afterAdvance = true;
            const auto writes = g_writes;
            FixMenu(movie, root, at->second, s, at->first);
            if (at->first == "LooksMenu") FixLooks(root, s);
            if (at->first == "PromptMenu") FixPromptMessage(root, s);
            if (hud) {
                FixTutorial(root, s);
                FixCritLabel(root, s);
            }
            g_afterAdvance = false;
            if (g_writes != writes) {
                movie->Capture(true);
                ++g_recaptures;
            }
            if (s.logPrompts) {
                g_slowestAfter = std::max(g_slowestAfter, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
                AfterAdvanceLog(s);
            }
        }

        // one instantiation per menu class, so each keeps its own vtable's original in its statics
        template <int N>
        struct AdvanceHook
        {
            static inline REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)>* hook = nullptr;
            static inline const char* menu = nullptr;
            static void Hooked(RE::IMenu* a_menu, float a_delta, std::uint64_t a_time)
            {
                (*hook)(a_menu, a_delta, a_time);
                static std::atomic<bool> s_said{ false };
                if (a_menu && !s_said.exchange(true))
                    REX::INFO("prompts: {}'s advance hooked, first for '{}' ([Prompts] bFixAfterAdvance)", menu, a_menu->menuName.c_str());
                AfterMenuAdvance(a_menu);
            }
            static bool Install(const char* a_menu, REL::ID a_vtable)
            {
                static const std::string name = std::string(a_menu) + "::AdvanceMovie";
                static REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)> h{ name.c_str(), a_vtable, 4, &Hooked };
                hook = &h;
                menu = a_menu;
                return h.Init() && h.Enable();
            }
        };

        // not LockpickingMenu: Minigames.cpp hooks its advance, and its hint bar takes no laser
        struct AdvanceMenu
        {
            const char* name;
            REL::ID     vtable;
        };
        const AdvanceMenu kAdvanceMenus[] = {
            { "ButtonBarMenu", RE::VTABLE::ButtonBarMenu[0] }, { "PipboyMenu", RE::VTABLE::PipboyMenu[0] }, { "MainMenu", RE::VTABLE::MainMenu[0] },
            { "PauseMenu", RE::VTABLE::PauseMenu[0] }, { "HUDMenu", RE::VTABLE::HUDMenu[0] }, { "VATSMenu", RE::VTABLE::VATSMenu[0] },
            { "WorkshopMenu", RE::VTABLE::WorkshopMenu[0] }, { "ExamineMenu", RE::VTABLE::ExamineMenu[0] },
            { "ExamineConfirmMenu", RE::VTABLE::ExamineConfirmMenu[0] }, { "DialogueMenu", RE::VTABLE::DialogueMenu[0] },
            { "LevelUpMenu", RE::VTABLE::LevelUpMenu[0] }, { "RobotModMenu", RE::VTABLE::RobotModMenu[0] }, { "ContainerMenu", RE::VTABLE::ContainerMenu[0] },
            { "CookingMenu", RE::VTABLE::CookingMenu[0] }, { "LooksMenu", RE::VTABLE::LooksMenu[0] }, { "BarterMenu", RE::VTABLE::BarterMenu[0] },
            { "SleepWaitMenu", RE::VTABLE::SleepWaitMenu[0] }, { "SitWaitMenu", RE::VTABLE::SitWaitMenu[0] },
            { "TerminalMenuButtons", RE::VTABLE::TerminalMenuButtons[0] }, { "Workshop_CaravanMenu", RE::VTABLE::Workshop_CaravanMenu[0] },
        };

        template <std::size_t... I>
        std::string InstallAdvanceHooks(std::index_sequence<I...>)
        {
            std::string failed;
            ((AdvanceHook<I>::Install(kAdvanceMenus[I].name, kAdvanceMenus[I].vtable) ? void() : void(failed += std::string(" ") + kAdvanceMenus[I].name)), ...);
            return failed;
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.promptsEnabled || !s.promptsFixAfterAdvance) return;
        constexpr std::size_t n = sizeof(kAdvanceMenus) / sizeof(kAdvanceMenus[0]);
        const std::string failed = InstallAdvanceHooks(std::make_index_sequence<n>{});
        REX::INFO("prompts: {} menus' AdvanceMovie hooked for [Prompts] bFixAfterAdvance{}", n, failed.empty() ? std::string() : ", FAILED for" + failed);
    }

    PadMark MarkOfPad(std::string_view a_pad)
    {
        PadMark out;
        const char pad = GlyphOfName(a_pad);
        out.glyph = ImageOfGlyph(pad);
        if (out.glyph == glyphs::Glyph::None) out.word = std::string(a_pad);
        const auto& s = GetSettings();
        if (!pad || !s.promptsEnabled) return out;
        std::scoped_lock tickLock(g_tickMutex);
        const Mark mark = MarkOfGlyph(pad, s, CurrentMarks(s));
        if (mark.hide) { out.hidden = true; return out; }
        if (mark.None()) return out;
        out.glyph = ImageOf(mark);
        out.word = out.glyph != glyphs::Glyph::None ? std::string() : !mark.text.empty() ? mark.text : std::string(a_pad);
        return out;
    }

    glyphs::Glyph AImage(int a_hand)
    {
        const auto& s = GetSettings();
        const auto* const headset = GetHeadset();
        const auto set = KindOfSetting(s.promptsController);
        Marks marks = DefaultMarks(set ? *set : KindOfRuntime(headset ? headset->ControllerType() : std::string()));
        if (pad::On()) {
            pad::Map maps[2];
            pad::HandMaps(maps);
            PadMarks(marks, maps);
        }
        ApplyMarks(marks, s.promptsMarks);
        return ImageOf(marks[static_cast<int>(a_hand == 0 ? Control::LeftA : Control::RightA)]);
    }

    void DumpHints()
    {
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        task->AddUITask([] {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) return;
            for (const auto& menu : menus::Stack(ui)) {
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                if (!movie) continue;
                GV root;
                if (!movie->GetVariable(&root, "root") || !root.IsObject()) continue;
                REX::INFO("hints: menu {}", menu->menuName.c_str());
                int lines = 0;
                Walk(root, root, 0, menu->menuName.c_str(), false, lines);
            }
        });
    }
}
