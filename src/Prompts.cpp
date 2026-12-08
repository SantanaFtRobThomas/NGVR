// Prompts.cpp - the button prompts in the game's menus and HUD, for the VR controllers.
//
// A hint's icon (BSButtonHint's IconHolderInstance.IconAnimInstance.Icon_tf) shows a pad glyph with the pad connected, and a keyboard
// key such as "R)" in the laser's mouse mode, where the pad is hidden. Each frame, on the UI thread, each icon whose button or key a VR
// control presses gets that control's glyph instead (PromptsLogic.h). The hints are found by a walk over each open menu when the menus
// change and every two seconds; between walks only the display objects that held hints are looked at, by their names from the root,
// so a bar that rebuilds its hints is caught the next frame. What each control shows is the controllers' kind's ([Prompts] sController,
// the runtime's name for them by default) with sMarks over it: a pad glyph, or a word in the hint's own font where the pad has none.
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
        constexpr const char* kWordFont = "$MAIN_Font";                 // its keys' in the laser's mouse mode, "R)": for a word mark

        // The marks for the controllers now: sController's kind, or the runtime's name for them; sMarks over it. Made again when any of
        // those changes, and logged then. The UI thread's.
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
            if (padOn) {   // [Input] sPadRegions: the pads' regions as the controls they press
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
        // [Prompts] bFallUiKeys: FallUI's BetterButton (its container and workshop bars) draws its key in these text fields, not in a
        // BSButtonHint's icon holder (BetterButton.setTextByButtonHint, read from FallUI's ContainerMenu.swf).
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

        // x, y, width, height of a display object in another's space.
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

        // A node's own members: the simple ones by value, the rest by type.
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
                        // One starting '<' is html written as it is, such as an <img>, to see what an icon can draw.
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

        // ---- The glyphs, on the UI thread only ----

        using Chain = std::vector<std::string>;   // names from a menu's root down to a display object

        struct MenuHints
        {
            std::vector<Chain>          places;    // the display objects holding hints (a bar, or a header with its own)
            struct Written
            {
                std::string   html;     // the icon's htmlText as it read after we wrote it
                std::string   drawn;    // and as the game drew it, before
                std::uint64_t route = 0;   // g_routeSerial when written
            };
            std::map<std::string, Written> written;   // by place, hint name and which icon
            std::set<std::string>       hidden;    // [Prompts] bTrueHints: the hints hidden as nothing does them here, by the same names
            int                         objects = -1;   // display objects the last walk went over; -1 before the first
            Clock::time_point           nextWalk{};
            Clock::time_point           opened{};   // its first walk: [Prompts] fNewMenuSeconds counts from it
            std::map<std::string, int>  watched;    // [Prompts] sWatchBars: each watched bar's children as last seen, -1 for none
            std::set<std::string>       boxed;      // [Prompts] bHoverBox: the hints whose box shows, by the same names
            std::set<std::string>       over;       // [Prompts] bLog: the hints the game had bMouseOver on at the last look, box or none
            std::map<std::string, std::array<double, 4>> boxAt;   // each hint's box as drawn on its sprite: the hint's bounds on the menu's stage
        };

        // A menu this small is walked every frame, so a bar that fills in after its menu opens is caught at once; a bigger one as it
        // opens and then every kWalkEvery, one a frame.
        constexpr int  kSmallMenu = 100;
        constexpr auto kWalkEvery = std::chrono::seconds(5);

        std::map<std::string, MenuHints> g_menus;   // the menus on the stack last frame
        // [Prompts] bTrueHints: each control's route (Input.cpp, RouteLogic.h) as of this frame's Tick, and a count of its changes: an
        // icon written by an older route is written again from what the game drew.
        route::Uses                      g_route{}, g_keyRoute{};   // the pad's, and the mouse mode's
        std::uint64_t                    g_routeSerial = 0;
        // [Prompts] bNvvrGlyphs, with the images in the game's loader (HintImages.cpp); a change is a route change, so every icon's
        // written again.
        bool                             g_images = false;
        std::atomic<bool>                g_asked{ false };
        // [Prompts] bFixAfterAdvance: Tick (a UI task) and the menus' advance hooks both use g_menus. The UI's frame job runs on a
        // different job thread from frame to frame (532, then 548, gfl9), the tasks inside it, so they take turns; the lock makes sure.
        std::mutex                       g_tickMutex;
        bool                             g_afterAdvance = false;
        std::uint32_t                    g_afterFixes = 0, g_startFixes = 0;   // bLog: icons written after a menu's advance, at the frame's start
        std::uint32_t                    g_writes = 0;   // anything written into a movie (an icon, a label, a hint hidden or shown): a capture again

        // [Prompts] bNvvrGlyphs: a glyph's image as html, sized to the field whose html this is; empty for none or when they're off.
        // a_fieldHeight: [Prompts] fFallUiGlyphSize, a FallUI key field's own height (its gutters off), the most the image may be; 0 for a
        // hint's icon.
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

        // [Looks] bNoFaceScreen: LooksMenu's own members (its screen, eMode, and its table of what each button does there) are private,
        // out of reach from outside (traits read from LooksMenu.swf). Its FACE hint (BSButtonHint, "$FACE", A, then FaceMode) is public:
        // its ButtonVisible, the hint data's, is true only on the menu's first screen (LooksMenu.UpdateButtons), where A does nothing
        // else. So while it's so, A is given to nothing (Input.cpp, Why::LooksNoFace) and the hint is hidden.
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

        // [Lockpick] bTutorialText: the lock's tutorial box (DLSTRINGS 0x33ac8, the pad's: "Adjust the bobby pin with [RotatePick]"; 0x33b44,
        // the mouse's: "Move the mouse to adjust the bobby pin") says how NGVR's hands work the lock instead. Through the box's bodyText
        // setter (MessageBoxMenu.swf: SetText into Body_tf), so its background fits the text; Body_tf's text if that's not there.
        std::string g_lockBoxMine;
        void FixLockBox(GV& a_root, const Settings& a_s)
        {
            // [Lockpick] bSkip: the same box, opened by the game about a second after a lock's menu even when the skip has closed it
            // (skl1's still: LOCKPICKING over the container): answered by its own OK, MessageBoxMenu's code object onButtonPress(0), as A
            // would, and hidden, before it's drawn (the play log of 2 December: its first frame with draws 20 ms after this walk found it).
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
                if (!answered) minigames::LockTutorialAnswered();   // once: the box stays the game's
                return;
            }
            if (before == g_lockBoxMine) return;
            // Only the tutorial: any other box over the lock keeps its own text. Its header, as the English game has it.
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

        // [Prompts] bFallUiHideBox: the BetterButton round a FallUI button's contents (the hint the walk finds), whose brackets and
        // background stay drawn while only the contents are hidden (fui3: empty "[ ]" in the bar). FallUI's redraw shows it again as its
        // own hint data says (BetterButtonBar.redraw: visible = ButtonVisible), so it's hidden again on each pass while the hint is.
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

        // [Prompts] bLog: one line for each hint as the game draws it, once for each thing it shows: its menu and place, its label, what
        // its icon shows (a pad glyph and its button, or a key), and what NGVR makes of it. The audit of every hint against what its
        // control does (with [Debug] bDryPresses, the presses).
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
            // The route's part, with bTrueHints: how the control's press reaches the game, and why it isn't its setting's.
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

        // One icon of a hint: the glyph its key or pad button should show, and the label moved up to it.
        void FixIcon(GV& a_hint, const char* a_holder, const std::string& a_key, MenuHints& a_menu, const Settings& a_s, bool a_pipboy,
            const std::string& a_menuName)
        {
            GV holder, anim, icon, html;
            const bool better = std::string_view(a_holder).starts_with("tfKey");   // a FallUI BetterButton's key field, the icon itself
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
            // Ours from an older route: worked out again from what the game drew. Anything else is the game's own.
            const std::string before = ours ? mine->second.drawn : now;
            if (!ours && mine != a_menu.written.end()) { a_menu.written.erase(mine); mine = a_menu.written.end(); }
            const Shown shown = ReadShown(before);
            bool moved[12];
            for (int i = 0; i < 12; ++i) moved[i] = a_s.controlHand[i] != hands::kControlHand[i];   // left-handed, a control that swaps
            // A control set to an action is the pad button the game's gameplay map has it on, the glyph the game draws for it.
            std::string map[12];
            for (int i = 0; i < 12; ++i)
                map[i] = actions::PromptPad(i) == 0 && input::PadBitOf(a_s.map[i]) != 0 ? a_s.map[i] : std::string(input::PadNameOf(actions::PadFallback(i)));
            const Marks& marks = CurrentMarks(a_s);
            const bool honest = a_s.promptsTrueHints;
            Control meant = Control::None;
            int slot = -1;
            // By the route Input.cpp presses by; bTrueHints=0: [Input]'s map as it's set, nothing hidden.
            Mark mark = honest ? RoutedMark(shown, g_route, g_keyRoute, marks, &meant, &slot) : WantedMark(shown, map, a_s.laserKeys, marks, a_s.laserHandAt, moved, nullptr, &meant);
            // [Prompts] bFavouriteStickClick: the Pip-Boy's Favorite is the quick menu's click there ([Quick] bFavouriteWheel), not RB.
            bool favourite = false;
            if (a_pipboy && a_s.promptsFavouriteStickClick && a_s.quickEnabled && a_s.quickFavouriteWheel)
                if (Mark fav = FavouriteMark(shown, a_s.quickOpenHand, marks); !fav.None()) { mark = std::move(fav); favourite = true; }
            // [Prompts] bWorkshopExit: the workshop's EXIT, the pad's View that nothing sends there, is the off hand's upper button held.
            if (honest && a_s.promptsWorkshopExit)
                if (Mark exit = WorkshopExitMark(shown, g_route, marks, &meant); !exit.None()) mark = std::move(exit);
            if (a_s.logPrompts) Audit(a_hint, a_holder, a_key, a_menuName, shown, meant, mark, favourite, slot);
            // Hidden while nothing does it here; shown again, as the game has it, once the hint's button is one a control presses.
            const bool primary = std::string_view(a_holder) == kHolders[0] || std::string_view(a_holder) == kBetterKeys[0];
            if (mark.hide) {
                if (ours) mine->second.route = g_routeSerial;   // left as it is while hidden, till the route changes again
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
                GV wanted;   // BSButtonHint's own: whether the game shows it
                a_hint.SetMember("visible", GV(!(a_hint.GetMember("ButtonVisible", &wanted) && wanted.IsBoolean()) || wanted.GetBoolean()));
                ++g_writes;
                REX::INFO("prompts: {}.{} shown again: \"{}\" ([Prompts] bTrueHints)", a_menuName, a_key, shown.text);
            }
            // [Prompts] bNvvrGlyphs: a glyph the game draws that's already the right button is drawn as NVVR's as well.
            if (g_images && mark.None() && shown.glyph && shown.text.size() == 1 && ImageOfGameGlyph(shown.text[0]) != glyphs::Glyph::None)
                mark.glyph = shown.text[0];
            if (g_images && mark.None() && shown.glyph && shown.text == "J") {   // the triggers' pair as drawn: NVVR's LT and RT
                mark.glyph = 'I';
                mark.glyph2 = 'N';
            }
            const glyphs::Glyph image = g_images ? ImageOf(mark) : glyphs::Glyph::None;
            const glyphs::Glyph image2 = g_images && mark.Pair() ? ImageOf(SecondOf(mark)) : glyphs::Glyph::None;
            if (mark.None() && !ours) {
                if (mine != a_menu.written.end()) a_menu.written.erase(mine);
                return;
            }
            double was[4]{}, nowAt[4]{};
            const bool measured = Bounds(holder, a_hint, was);
            // [Prompts] fFallUiGlyphSize: a FallUI key field is as tall as its key's text, so a bigger image is cut off at its edge (the
            // user's play test of 2026-11-21, 10:40). Its own height, without its scale.
            double fieldHeight = 0;
            if (better) {
                GV h, sy;
                if (icon.GetMember("height", &h) && icon.GetMember("scaleY", &sy) && Num(sy) > 0.01) fieldHeight = Num(h) / Num(sy);
            }
            // None from an older route's mark: the game's own put back.
            // A pair (the triggers' J, each half its own control's): both images, both glyphs, or else both as words.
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
            // The label sat right after the old key; it moves by what the icon narrowed or widened.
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

        // [Input] bPowerArmorExitOffHand: in power armor the off hand's lower button is the game's Activate, whose hold gets you out, so
        // the HUD's tutorials there ("Hold (A) to exit Power Armor.") show that button for the pad's A. Each text field under
        // HUDNotificationsGroup_mc.TutorialText_mc, to three levels down (FallUI's shadow copy of it too), each time the game writes it.
        std::map<std::string, std::string> g_tutorialWritten;
        // The game's own text behind each one written, and the route it was written by: written again from it when the route changes (a
        // prompt's control turned over to another by [Input] sPromptControl only once the prompt is up: lvL1, the glyph left at B).
        struct TutorialSource { std::string game; std::uint64_t route = 0; };
        std::map<std::string, TutorialSource> g_tutorialSource;
        int g_tutorialLogs = 0;

        // The mark a hint showing the pad's glyph a_pad would have: through the route Input.cpp presses by, or with bTrueHints=0 [Input]'s
        // map as it's set. Under g_tickMutex.
        // a_route: the route to go by instead of the one now (FixWorkshopBox: the workshop's under its box).
        Mark MarkOfGlyph(char a_pad, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)
        {
            Shown shown;
            shown.ok = true;
            shown.glyph = true;
            shown.text = std::string(1, a_pad);
            if (a_route) return RoutedMark(shown, *a_route, input::Route(true), a_marks);
            if (a_s.promptsTrueHints) return RoutedMark(shown, input::Route(false), input::Route(true), a_marks);
            bool moved[12];
            std::string map[12];
            for (int i = 0; i < 12; ++i) {
                moved[i] = a_s.controlHand[i] != hands::kControlHand[i];
                map[i] = actions::PromptPad(i) == 0 && input::PadBitOf(a_s.map[i]) != 0 ? a_s.map[i] : std::string(input::PadNameOf(actions::PadFallback(i)));
            }
            return WantedMark(shown, map, a_s.laserKeys, a_marks, a_s.laserHandAt, moved);
        }

        // [Prompts] bTutorialGlyphs: a tutorial's glyph as the controls press it. The pad's View is the off hand's upper button with
        // [Workshop] bHoldToEnter ("Hold (View) to open the Workshop menu", the user's F10 of 2026-11-20 23:42:47); any other through the
        // route, as a hint's would be. 0 to leave it: nothing presses it, or a word, which a glyph run can't show.
        char TutorialGlyph(char a_c, const Settings& a_s, const Marks& a_marks, const route::Uses* a_route = nullptr)
        {
            if (!a_s.promptsTutorialGlyphs) return 0;
            // The workshop's box (a_route, FixWorkshopBox): its d-pad arrows ("Move between options with (left) and (right). Press (up) to
            // find the object", the font's t u w as wtb1 read it, T U V W too) are the off hand's stick with bTwoModes, which steps the build
            // menu as the d-pad does (Spawn): drawn as that stick. Nothing presses the d-pad otherwise: left as the game has them.
            const int pointing = a_s.workshopPointerHand >= 0 ? a_s.workshopPointerHand : a_s.controlHand[0];   // as input::RouteNow's
            if (a_route && ((a_c >= 'T' && a_c <= 'W') || (a_c >= 't' && a_c <= 'w'))) {
                if (!a_s.workshopTwoModes) return 0;
                return pointing == 1 ? 'H' : 'M';   // the font's stick clicks: H the left stick, M the right
            }
            // Its "press (A) to build it": with bTwoModes, Spawn places on a trigger, the pad's A tapped: the off hand's, or the pointing
            // hand's with bPlaceOnPointingTrigger (the user, 2 December: "It's press RT (or LT if left handed)"). The box comes up in
            // General, where nothing is pointed at and the route has no trigger for A, so that trigger is named here.
            if (a_route && a_s.workshopTwoModes && a_c == 'A') {
                const int hand = a_s.workshopPlaceOnPointing ? pointing : 1 - pointing;
                return GlyphOfControl(hand == 1 ? Control::RightTrigger : Control::LeftTrigger);
            }
            if (PadOfGlyph(a_c).empty()) return 0;
            if (PadOfGlyph(a_c) == "back" && a_s.workshopHoldToEnter)
                return a_marks[static_cast<int>(a_s.gunHand == 1 ? Control::LeftB : Control::RightB)].glyph;
            const Mark mark = MarkOfGlyph(a_c, a_s, a_marks, a_route);
            return mark.hide ? 0 : mark.glyph;
        }

        void FixTutorialFields(GV& a_obj, const std::string& a_path, int a_depth, const Settings& a_s, int a_off, const route::Uses* a_route = nullptr)
        {
            GV html;
            if (a_obj.GetMember("htmlText", &html) && html.IsString()) {
                std::string before = html.GetString();
                auto& mine = g_tutorialWritten[a_path];
                auto& source = g_tutorialSource[a_path];
                bool redo = false;
                if (before == mine && !mine.empty() && source.route != g_routeSerial && !source.game.empty()) {
                    before = source.game;   // ours from an older route: worked out again from the game's
                    mine.clear();
                    redo = true;
                }
                if (before != mine) {
                    source = { before, g_routeSerial };
                    int changed = 0;
                    const Marks& marks = CurrentMarks(a_s);
                    // [Prompts] bNvvrGlyphs with bTutorialGlyphs: each glyph run drawn as NVVR's image, as the hints' are (wse2, the
                    // workshop's tutorial after leaving workshop mode at Red Rocket).
                    const std::function<std::string(char, bool)> image = g_images && a_s.promptsTutorialGlyphs ?
                        std::function<std::string(char, bool)>([&before, &a_s](char a_c, bool a_mark) {
                            return ImageFor(a_mark ? ImageOfGlyph(a_c) : ImageOfGameGlyph(a_c), before, a_s);
                        }) : nullptr;
                    // The workshop's box with bTwoModes: its d-pad glyphs all become one stick, so each gets its way in words (wtb2's
                    // still read "Move between options with (LS) and (LS). Press (LS)").
                    const std::string from = a_route && a_s.workshopTwoModes ? WithDpadWords(before) : before;
                    const auto after = SwapGlyphRuns(from, [a_off, &marks, &a_s, a_route](char a_c) {
                        if (a_off >= 0)
                            if (const char armor = ArmorActivateGlyph(a_c, a_off, &marks)) return armor;
                        return TutorialGlyph(a_c, a_s, marks, a_route);
                    }, &changed, image);
                    if (a_s.logPrompts && g_tutorialLogs < 40) {
                        ++g_tutorialLogs;
                        REX::INFO("prompts: tutorial {} {}: {}{}", a_path, changed ? std::format("{} glyph(s) changed", changed) : std::string("left"), before,
                            changed ? std::format(" -> {}", after) : std::string());
                    }
                    if (changed || redo) {
                        a_obj.SetMember("htmlText", GV(changed ? after.c_str() : before.c_str()));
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
            if (!armor && !a_s.promptsTutorialGlyphs) return;
            GV group, tutorial;
            if (!a_root.GetMember("HUDNotificationsGroup_mc", &group) || !group.IsDisplayObject()) return;
            if (!group.GetMember("TutorialText_mc", &tutorial) || !tutorial.IsDisplayObject()) return;
            FixTutorialFields(tutorial, "TutorialText_mc", 0, a_s, armor ? 1 - a_s.gunHand : -1);
        }

        // The level-up notice's "Hold (B) to open Perk chart" is PromptMenu's message, a glyph run in its text as the tutorial's are (the
        // user's F10 of 2026-11-22 23:30:01: "(B) is probably the wrong glyph"). FallUI's has it in PromptMenuPanel_mc.MessageHolder_mc.
        void FixPromptMessage(GV& a_root, const Settings& a_s)
        {
            if (!a_s.promptsTutorialGlyphs) return;
            FixTutorialFields(a_root, "PromptMenu", 0, a_s, -1);
        }

        // [Prompts] bTutorialGlyphs: the workshop's first-time box ("Move between options with (LB) and (RB)... press (A) to build it",
        // the user's F10 of 2026-12-02 18:28:03) showed the pad's glyphs. Its glyphs as the workshop's own controls press them once the
        // box is gone (input::WorkshopRoute), not the box's: with a box up, every control is as [Input] maps it for the box. Body_tf's
        // htmlText, as FixLockBox finds it.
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

        // [VATS] bCritPrompt: with bFireCrit, in VATS with the meter full and no critical armed yet, the crit meter's label ("CRIT") shows the
        // controls a press of which arms one: those the route gives to it (Why::VatsCrit, vats::CritTakes), the on hand's first, as the
        // controllers' marks draw them. The game showed no critical hint with the meter full and bFire (vcp1, 2026-11-19), and the user's
        // sHiddenHints hides VATS's button bar (the play test of 2026-11-19, item 2). The label grows to the left. As the game wrote it
        // again once a critical's armed or the meter's spent, VATS closes, or the key's off; written again if the game writes it.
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

        // [Prompts] sHiddenHints: a hint named there by its menu and path is hidden, each frame the game shows it again.
        bool HideHint(GV& a_hint, const std::string& a_menuName, const std::string& a_path, const Settings& a_s)
        {
            if (a_s.hiddenHints.empty()) return false;
            bool hide = ui::NameInList(a_s.hiddenHints, a_path);
            // Menu:LABEL entries: that menu's hint whose label reads LABEL, whatever its place's name. FallUI's bar's buttons are named
            // in the order the movie made them (its PLAYER, the "(LT) PLAYER" of the user's play test of 2026-11-22, was instance426).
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

        // [Prompts] sHiddenHints' Menu.path@Open entries: that element of Menu's movie hidden while the menu Open is open, and shown
        // again once it closes (if it was hidden here). For VATS: ButtonBarMenu.ButtonBarHolder_mc@VATSMenu, the shared button bar's
        // SELECT and CYCLE TARGET, which with the gun's pick and trigger say what VR's controls don't do (the play test, F10 1356).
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

        // a_colour as it shows on a_obj: each of its clips' colour transforms on the way up, not the root's, which BoxLayer's sprite has
        // too. The sleep menu's text is white, made green above it (bed8: the box white on the layer).
        double TintedColour(GV& a_obj, double a_colour)
        {
            const auto packed = static_cast<std::uint32_t>(a_colour);
            double rgb[3]{ static_cast<double>((packed >> 16) & 0xFF), static_cast<double>((packed >> 8) & 0xFF), static_cast<double>(packed & 0xFF) };
            GV at = a_obj;
            for (int depth = 0; depth < 32 && at.IsDisplayObject(); ++depth) {
                GV up, upper, t, ct;
                if (!at.GetMember("parent", &up) || !up.IsDisplayObject() || !up.GetMember("parent", &upper) || !upper.IsDisplayObject()) break;   // at is the root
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

        // The box's layer: a sprite of its own on top of the menu's root, which the mouse passes through. Drawn on the hint's own graphics,
        // the box took the hover off a pointer resting on the hint's edge the frame after it went on, and the game redrew the hint each
        // time (the sleep menu's A OK: bed5 78 hover changes a second there with the box, bed7 2 without it; the user's play test of 6
        // December, "the transition between the menu option and the box-highlighted menu option").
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

        // [Prompts] bHoverBox: a hint the pointer is over (the game's own bMouseOver, which the laser's pointer sets as a mouse's would)
        // has a box round it in its text's colour, fHoverBoxWidth pixels of the menu's stage wide, on BoxLayer's sprite over the hint's
        // place. The game shows the hover only by its glyph font, the inverted one when not over, and NGVR's glyphs and words replace that
        // (the user's play test of 2026-11-22, item 5: "there's no indication I've moused over "done". Perhaps an invert or rectangle
        // around? Do this in general for menus."). Each hint's box is a sprite of its own in the layer, drawn hidden at the start of a frame
        // (a_layer given: the start's pass), and the hover only shows or hides it. Lines drawn after the menu's advance reach the picture a
        // frame late, and a sprite hidden then wasn't captured again: the sleep menu's A OK filled a frame before its box showed, and its
        // box stayed a frame round the emptied glyph (bed10, frames 31 and 22; the user's play test of 6 December, "still a flicker when
        // moving the laser onto an option"). A box whose hint moves while it shows is drawn again there.
        // BoxLayer's sprite fetched the first time a pass needs it: a menu nothing's under the pointer in gets none after its advance, the
        // HUD none at all.
        struct LazyLayer
        {
            Scaleform::GFx::Movie* movie;
            GV&                    root;
            GV                     layer{};
            int                    state = 0;   // 0 not looked for yet, 1 there, -1 none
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
            if (a_s.logPrompts && overNow != a_menu.over.contains(a_key)) {   // whether the hover itself comes and goes, with the box or without
                if (overNow) a_menu.over.insert(a_key); else a_menu.over.erase(a_key);
                REX::INFO("prompts: {}.{} the game's bMouseOver {}{}", a_menuName, a_key, overNow ? "on" : "off", g_afterAdvance ? " (as the menu advanced)" : "");
            }
            const bool on = a_s.promptsHoverBox && overNow;
            const bool was = a_menu.boxed.contains(a_key);
            const bool ahead = a_s.promptsHoverBox && !g_afterAdvance && a_menuName != "HUDMenu";   // the HUD's hints are never under the pointer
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
            std::set<std::string> seen;   // the hints HoverBox looked at this pass
            LazyLayer layers{ a_movie, a_root };
            for (const auto& chain : a_menu.places) {
                GV place;
                if (!Resolve(a_root, chain, place)) continue;
                std::string where;
                for (const auto& n : chain) { where += n; where += '.'; }
                const int n = ChildCount(place);
                // The Pip-Boy's own hints (Favorite, Inspect, Drop) are drawn by ButtonBarMenu while it's open (pyf1), not by PipboyMenu.
                // Only those: the perk chart over the Pip-Boy has its own bar, whose NEXT RANK is RB too, and got the stick click (aud3).
                static const RE::BSFixedString& s_pipboy = Forever<RE::BSFixedString>("PipboyMenu");
                const bool pipboy = a_menuName == "PipboyMenu" || (a_menuName == "ButtonBarMenu" && menus::IsOpen(RE::UI::GetSingleton(), s_pipboy));
                for (int i = 0; i < n; ++i) {
                    GV hint;
                    if (!ChildAt(place, i, hint) || !IsHint(hint)) continue;
                    const std::string name = where + NameOf(hint);
                    if (HideHint(hint, a_menuName, a_menuName + '.' + name, a_s)) continue;
                    seen.insert(name);
                    // The glyph first, then the box round the hint as it then is. The other way round, a hint the pointer had just come
                    // onto was boxed as the game had redrawn it in the advance, with its own glyph (the sleep menu's A OK 50 wide), and
                    // boxed again the next frame once NGVR's glyph had widened it (54): two boxes for one hover (the user's play log of
                    // 8 December 12:41, [Prompts] bLog; one box with this order, bed15). No picture showed the 50 wide box; the blink the
                    // user saw was the small panel's own picture ([UI] iOwnImageHoldFrames).
                    if (IsBetterButton(hint))
                        for (const char* h : kBetterKeys) FixIcon(hint, h, name + '.' + h, a_menu, a_s, pipboy, a_menuName);
                    else
                        for (const char* h : kHolders) FixIcon(hint, h, name + '.' + h, a_menu, a_s, pipboy, a_menuName);
                    HoverBox(a_movie, a_root, layers, hint, a_menu, name, a_s, a_menuName);
                }
            }
            // A boxed hint hidden, gone or replaced since: its box is on the layer, not on it, so it goes here.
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

        // [UI] bSmallPanelFits: the box round what of a display object shows, in a_space's units: its children's that show, four levels
        // down, as getBounds counts hidden ones too. A part that covers the whole visible stage (a dimmed backdrop) is gone into instead.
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

        // A menu named in [UI] sSmallPanelMenus (an entry "Menu:" or "Menu@Other:"), so bSmallPanelFits grows its part to what of it
        // shows: MessageBoxMenu alone was, and Supply Line's Workshop_CaravanMenu has no measured part (the user's play test of 3 December).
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
                    // A menu's first walk is said even with no hints: a bar the walk can't find shows as "none" (the cap: 5000 objects).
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
                    // [Prompts] fNewMenuSeconds: a bar built after the menu opened (FallUI's container's, up to 5 s on: fbx1) is found soon.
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
            // The cost, as it grows: a frame with a big menu's walk, and one with only the small ones' and the hints.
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
        double        g_slowestAfter = 0;   // bLog: the after pass's longest, ms, over the ten seconds

        void AfterAdvanceLog(const Settings& s)
        {
            // bLog, every ten seconds: icons written as each frame started were each a frame drawn with the game's glyph (none with
            // bFixAfterAdvance, gfl17); those written after a menu's advance were caught before the picture.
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

        // [Prompts] bFixAfterAdvance: a hint the mouse goes onto or off redraws itself in its menu's advance (BSButtonHint's bMouseOver
        // setter makes it dirty, and the stage's RENDER event redraws it: BSUIComponent.requestRedraw, onRenderEvent, read in
        // ButtonBarMenu.swf), with the game's glyph and its label back where that glyph has it. So does a hint whose text the game
        // changes. The advance then captures the movie for the picture, so that frame showed the game's glyph, a different size, and
        // the label 4 px off, till the next frame's start wrote NGVR's again (the play test of 2026-11-20, item 18; gfl18, every frame
        // of the game's picture). Here, as the menu has advanced, its hints are written again, and if anything was, the movie's
        // captured again on this thread, the advance's: no frame shows the game's (gfl17). Writing them without that capture left the
        // frames as they were (gfl19).
        // [Prompts] sWatchBars: a bar a menu builds after it opens, looked at each frame as the menu has advanced, before its picture.
        // FallUI's container builds its bar up to 5 s on, and the walks every fNewMenuWalkEvery still let the game's glyphs show for a
        // few frames first (the user's play test of 2026-11-22, item 2: "I can still see a flash of the old ones"). When a watched bar's
        // children change, the menu is walked now, so its hints are fixed in the frame they first show. True if it was.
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
            // [UI] sHideHudElements again here: FallUI shows its torch in this advance, after the UI task's hide (tor2).
            if (a_menu->menuName == "HUDMenu" && handhud::HideListedIn(movie)) movie->Capture(true);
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

        // One per menu class: each its own vtable's original (the template's N).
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

        // The menus hints have been found in (the play logs and the harness's, 2026-11-20). Not LockpickingMenu: Minigames.cpp hooks its
        // advance, and its hint bar takes no laser. SleepWaitMenu, SitWaitMenu, TerminalMenuButtons and Workshop_CaravanMenu since
        // 6 December: the play logs found hints in them too, and the sleep menu's A OK came up a frame at a time with the game's own
        // glyph as the laser went on and off it, its box growing and shrinking round the two sizes (the user's play test of 6 December).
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
        if (mark.None()) return out;   // the pad button's own glyph is the control's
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
