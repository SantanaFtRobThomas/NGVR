#include "HandHud.h"
#include "Book.h"
#include "Forever.h"
#include "MenuRef.h"
#include "Workshop.h"
#include "Blit.h"
#include "PoseMath.h"
#include "GfxValue.h"
#include "Config.h"
#include "BodyLogic.h"
#include "HandHudLogic.h"
#include "SubtitlesLogic.h"
#include "Hands.h"
#include "OffPrompt.h"
#include "Panel.h"
#include "Vats.h"

#include "Scaleform/G/GFx_Viewport.h"

#include <d3d11_1.h>
#include <atomic>
#include <set>
#include <string>
#undef ERROR

namespace ngvr::handhud
{
    namespace
    {
        using GV = Scaleform::GFx::Value;

        using gfx::Num;

        bool MenuOpen(const std::string& a_menu)
        {
            auto* ui = RE::UI::GetSingleton();
            const RE::BSFixedString name(a_menu);
            return ui && menus::IsOpen(ui, name);
        }

        bool IsHud(const std::string& a_menu) { return _stricmp(a_menu.c_str(), "HUDMenu") == 0; }

        // A step "name[path]": of the array member name, the first element that's visible and whose child at the dotted path is visible.
        // VATSMenu's PartInfos show their part's name only on the part VATS has selected (PartInfo.UpdateElementVisibility sets
        // NameTextField's visible from bSelected, which is private to the movie's code and reads as undefined here, vfl4). With
        // a_hideOthers, every other element is faded right out and the one found made solid ([VATS] bFloatHideOtherParts); the movie
        // moves and shows them by visible, never by alpha.
        bool Selected(GV& a_parent, const std::string& a_name, const std::string& a_shown, GV& a_out, bool a_hideOthers)
        {
            GV list;
            const bool got = a_parent.GetMember(a_name.c_str(), &list);
            static int s_said = 0;
            if (!got || !list.IsArray()) {
                if (GetSettings().vatsLog && s_said < 5) { ++s_said; REX::INFO("hand HUD: {}[{}]: {} (type {})", a_name, a_shown, got ? "not an array" : "no such member", static_cast<int>(list.GetType())); }
                return false;
            }
            // The movie is updated on the UI's job threads, and a reading can come in the middle of its update: every other reading in
            // vfl5 had the boxes, the selected one too, hidden. So the element last found stays the one while a reading finds none.
            static std::uint32_t s_last = UINT32_MAX;
            const std::uint32_t n = list.GetArraySize();
            std::vector<GV> each(n);
            std::uint32_t marked = UINT32_MAX;
            std::string seen;
            for (std::uint32_t i = 0; i < n; ++i) {
                GV visible;
                if (!list.GetElement(i, &each[i]) || !each[i].IsObject()) continue;
                each[i].GetMember("visible", &visible);
                // Its child at a_shown, step by step, and whether that's visible.
                GV at = each[i];
                bool reached = true;
                std::size_t from = 0;
                while (reached && from <= a_shown.size()) {
                    const std::size_t dot = std::min(a_shown.find('.', from), a_shown.size());
                    GV next;
                    reached = at.GetMember(a_shown.substr(from, dot - from).c_str(), &next) && next.IsObject();
                    if (reached) at = next;
                    from = dot + 1;
                }
                GV shown;
                if (reached) at.GetMember("visible", &shown);
                const bool isMarked = reached && shown.IsBoolean() && shown.GetBoolean();
                seen += std::format(" {}:{}/{}", i, reached ? (isMarked ? "shown" : "-") : "none", visible.IsBoolean() ? (visible.GetBoolean() ? "vis" : "hid") : "?");
                if (marked == UINT32_MAX && isMarked && (!visible.IsBoolean() || visible.GetBoolean())) marked = i;
            }
            const std::uint32_t chosen = marked != UINT32_MAX ? marked : (s_last < n && each[s_last].IsObject() ? s_last : UINT32_MAX);
            s_last = chosen;
            if (a_hideOthers)
                for (std::uint32_t i = 0; i < n; ++i) {
                    if (!each[i].IsObject()) continue;
                    GV alpha(i == chosen ? 1.0 : 0.0);
                    each[i].SetMember("alpha", alpha);
                }
            if (chosen != UINT32_MAX) a_out = each[chosen];
            static std::string s_seenWas;
            if (GetSettings().vatsLog && seen != s_seenWas && s_said < 40) {
                ++s_said;
                s_seenWas = seen;
                REX::INFO("hand HUD: {}[{}]: {} of {}:{}", a_name, a_shown, marked != UINT32_MAX ? "found" : chosen != UINT32_MAX ? "none shown, the last kept" : "none shown", n, seen);
            }
            return chosen != UINT32_MAX;
        }

        // An element under the movie's root by its dotted path. A display object added at run time, as bFusionCoreMeter's meter, isn't a
        // member of its parent, so each step that isn't one is looked for among the parent's children by name. A step may be
        // "name[path]" (Selected).
        // Whether a display object has no size: an empty clip, or one off the display list.
        bool Sizeless(GV& a_v)
        {
            GV w, h;
            return a_v.GetMember("width", &w) && a_v.GetMember("height", &h) && Num(w) <= 0 && Num(h) <= 0;
        }

        // A step's member, or with [HandHud] bFindDisplayedChild where that has no size, the display list's child of that name if it has
        // one: FallUI puts its own workshop perk panels in as PerkPanel0_mc and PerkPanel1_mc, and the members of those names are the
        // game's, off the list, measured at (0 -1000 0 0), so WorkshopItem never had them and they were left on the overlay (trd8; the
        // user's play test of 29 November, the trader's "boxes for the perk requirement" cut up on the head HUD).
        bool Step(GV& a_at, const std::string& a_step, GV& a_next)
        {
            GV name(a_step.c_str());
            if (a_at.GetMember(a_step.c_str(), &a_next) && a_next.IsObject()) {
                GV child;
                if (GetSettings().handHudFindDisplayedChild && Sizeless(a_next) && a_at.Invoke("getChildByName", &child, &name, 1) && child.IsObject() && !Sizeless(child)) a_next = child;
                return true;
            }
            return a_at.Invoke("getChildByName", &a_next, &name, 1) && a_next.IsObject();
        }

        bool Find(Scaleform::GFx::Movie* a_movie, const std::string& a_element, GV& a_out, bool a_hideOthers = false)
        {
            const bool picks = a_element.find('[') != std::string::npos;
            const std::string path = "root." + a_element;
            if (!picks && a_movie->GetVariable(&a_out, path.c_str()) && a_out.IsObject() && !(GetSettings().handHudFindDisplayedChild && Sizeless(a_out))) return true;
            GV at;
            if (!a_movie->GetVariable(&at, "root") || !at.IsObject()) return false;
            std::size_t from = 0;
            while (from <= a_element.size()) {
                // A step's [path] can hold dots of its own: the step runs to the dot after its ].
                const std::size_t open = a_element.find('[', from), close = open == std::string::npos ? std::string::npos : a_element.find(']', open);
                std::size_t dot = std::min(a_element.find('.', from), a_element.size());
                if (open != std::string::npos && open < dot && close != std::string::npos) dot = std::min(a_element.find('.', close), a_element.size());
                const std::string step = a_element.substr(from, dot - from);
                GV next;
                const auto bracket = step.find('[');
                if (bracket != std::string::npos && bracket > 0 && step.back() == ']') {
                    if (!Selected(at, step.substr(0, bracket), step.substr(bracket + 1, step.size() - bracket - 2), next, a_hideOthers)) return false;
                } else if (!Step(at, step, next)) {
                    return false;
                }
                at = next;
                from = dot + 1;
            }
            a_out = at;
            return true;
        }

        // An element's bounds in the root's stage units. With [HandHud] bSkipStageCovers, a part that covers the whole stage
        // (CoversStage) is left out: an element that covers it is measured as its children's union instead, and a covering part with
        // no children, a shape, counts for nothing. Logged once for each element it changes.
        Rect ElementBounds(GV& a_v, GV& a_root, const StageMap& a_map, bool a_skipCovers, const std::string& a_what, int a_depth)
        {
            GV rect, x, y, w, h;
            if (!a_v.Invoke("getBounds", &rect, &a_root, 1) || !rect.IsObject()) return {};
            rect.GetMember("x", &x); rect.GetMember("y", &y); rect.GetMember("width", &w); rect.GetMember("height", &h);
            const Rect whole{ static_cast<float>(Num(x)), static_cast<float>(Num(y)), static_cast<float>(Num(w)), static_cast<float>(Num(h)) };
            if (!a_skipCovers || !CoversStage(whole, a_map) || a_depth > 8) return whole;
            GV count;
            const std::int32_t children = a_v.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            Rect u;
            for (std::int32_t i = 0; i < children; ++i) {
                GV child, index(i);
                if (!a_v.Invoke("getChildAt", &child, &index, 1) || !child.IsObject()) continue;
                u = Union(u, ElementBounds(child, a_root, a_map, true, a_what, a_depth + 1));
            }
            if (a_depth == 0) {
                static std::set<std::string> s_said;
                if (s_said.insert(a_what).second)
                    REX::INFO("hand HUD: {} covers the whole stage ({:.0f} {:.0f} {:.0f} {:.0f}); measured without its covering parts: ({:.0f} {:.0f} {:.0f} {:.0f}) ([HandHud] bSkipStageCovers)",
                        a_what, whole.x, whole.y, whole.w, whole.h, u.x, u.y, u.w, u.h);
            }
            return u;
        }

        // Whether a display object shows: visible and not faded out. A text field with no text, or only spaces, doesn't: the subtitles'
        // field holds ' ' between lines, its frame 552 by 138 units over the compass (oot1).
        bool Showing(GV& a_v)
        {
            GV visible, alpha, text;
            a_v.GetMember("visible", &visible);
            a_v.GetMember("alpha", &alpha);
            if ((visible.IsBoolean() && !visible.GetBoolean()) || (!alpha.IsUndefined() && Num(alpha) <= 0.01)) return false;
            if (!a_v.GetMember("text", &text) || !text.IsString()) return true;
            for (const char* c = text.GetString(); *c; ++c)
                if (*c != ' ' && *c != '\t' && *c != '\r' && *c != '\n') return true;
            return false;
        }

        // Whether anything under a display object shows: it, and one of its children all the way down (four levels), or it has none.
        bool AnyShown(GV& a_v, int a_depth = 0)
        {
            if (!Showing(a_v)) return false;
            GV count;
            const std::int32_t children = a_depth < 4 && a_v.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            if (children <= 0) return true;
            for (std::int32_t c = 0; c < children && c < 64; ++c) {
                GV child, index(c);
                if (a_v.Invoke("getChildAt", &child, &index, 1) && child.IsObject() && AnyShown(child, a_depth + 1)) return true;
            }
            return false;
        }

        // The box round what of a display object shows: its children's that show, all the way down, as getBounds counts hidden children
        // too (the active effects' row is 206 units wide with one of its eight icons showing: aef0).
        Rect ShownBox(GV& a_v, GV& a_root, const StageMap& a_map, bool a_skipCovers, const std::string& a_what, int a_depth = 0)
        {
            if (!Showing(a_v)) return {};
            GV count;
            const std::int32_t children = a_depth < 4 && a_v.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            if (children <= 0) return ElementBounds(a_v, a_root, a_map, a_skipCovers, a_what, 1);
            Rect u;
            for (std::int32_t c = 0; c < children && c < 64; ++c) {
                GV child, index(c);
                if (a_v.Invoke("getChildAt", &child, &index, 1) && child.IsObject()) u = Union(u, ShownBox(child, a_root, a_map, a_skipCovers, a_what, a_depth + 1));
            }
            return u;
        }

        // sElements=*: the elements of a_piece's menu that no other piece of that menu names, nor its sLeaveOnOverlay, as paths below the
        // root with their objects. A group another piece names part of is gone into, so its other children are found one by one; a group
        // no piece names any part of is taken whole. Named by any piece, cutting or not, so an element never changes hands as a piece's
        // sShownBy comes and goes.
        void Unclaimed(GV& a_parent, const std::string& a_path, const std::vector<std::string>& a_claimed, int a_depth, std::vector<std::pair<std::string, GV>>& a_out)
        {
            GV count;
            const std::int32_t children = a_parent.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            for (std::int32_t c = 0; c < children && c < 200; ++c) {
                GV child, index(c), name;
                if (!a_parent.Invoke("getChildAt", &child, &index, 1) || !child.IsObject() || !child.GetMember("name", &name) || !name.IsString()) continue;
                const std::string path = a_path.empty() ? std::string(name.GetString()) : a_path + "." + name.GetString();
                const auto claim = ClaimOf(path, a_claimed);
                if (claim == Claim::Taken) a_out.emplace_back(path, child);
                else if (claim == Claim::GoInto && a_depth < 4) Unclaimed(child, path, a_claimed, a_depth + 1, a_out);
            }
        }

        std::vector<std::string> Claimed(const Settings& a_s, std::size_t a_rest)
        {
            std::vector<std::string> out = a_s.hudPieces[a_rest].leaveOnOverlay;
            for (std::size_t j = 0; j < a_s.hudPieces.size(); ++j) {
                if (j == a_rest || _stricmp(a_s.hudPieces[j].menu.c_str(), a_s.hudPieces[a_rest].menu.c_str()) != 0) continue;
                for (const auto& e : a_s.hudPieces[j].elements)
                    if (e.find('[') == std::string::npos && e != "*") out.push_back(e);
            }
            return out;
        }

        // The paths of a_rest's elements that show now, joined: what the between-readings check compares, so one that starts showing is
        // moved off the overlay at once.
        std::string RestShown(const Settings& a_s, std::size_t a_rest, GV& a_root)
        {
            std::vector<std::pair<std::string, GV>> found;
            Unclaimed(a_root, "", Claimed(a_s, a_rest), 0, found);
            std::string out;
            for (auto& [path, v] : found)
                if (AnyShown(v)) { out += path; out += ' '; }
            return out;
        }

        // On the UI thread, for one reading: each piece's menu's movie, looked up once, with its root and how its stage maps to the layer.
        // A menu that isn't open has no movie, and its pieces cut nothing.
        struct MenuMovie
        {
            menus::MenuRef menu;   // keeps the menu, and so its movie, for the reading
            Scaleform::GFx::Movie* movie = nullptr;
            GV root;
            StageMap map{};
        };
        struct Movies
        {
            std::map<std::string, MenuMovie> byName;
            MenuMovie& Of(const std::string& a_menu)
            {
                auto [it, fresh] = byName.try_emplace(a_menu);
                if (!fresh) return it->second;
                auto& m = it->second;
                auto* ui = RE::UI::GetSingleton();
                const RE::BSFixedString name(a_menu);
                m.menu = menus::GetOpen(ui, name);
                m.movie = m.menu ? m.menu->uiMovie.get() : nullptr;
                if (m.movie && (!m.movie->GetVariable(&m.root, "root") || !m.root.IsObject())) m.movie = nullptr;
                if (m.movie) {
                    Scaleform::GFx::Viewport vp;
                    m.movie->GetViewport(&vp);
                    const auto vis = m.movie->GetVisibleFrameRect();
                    m.map = StageMap{ vis.x1, vis.y1, vis.x2, vis.y2, static_cast<float>(vp.left), static_cast<float>(vp.top), static_cast<float>(vp.width), static_cast<float>(vp.height) };
                }
                return m;
            }
        };

        struct PieceState
        {
            Rect  pixels;              // in the layer, padded and clipped; empty when it can't be found
            Rect  stage;               // as the movie has it, padded
            std::vector<Rect> own;     // its elements' own boxes in the layer, padded and clipped
            std::vector<Rect> parts;   // [HandHud] bLeaveOutOthers: pixels less the other pieces' boxes; empty or one: pixels whole
            float fade = 0;
            bool  shown = false;
            // sOn=target: where in the game's world it hangs from, kept while it shows so it stays put as you move.
            math::Vec3 anchor{};
            bool  anchored = false;
            math::Vec3 moveTo{};          // [HandHud] fTargetSettleSeconds: where the pick has gone, waiting to settle
            std::chrono::steady_clock::time_point moveSince{};
            bool  moving = false;
            bool  gone = false;           // fTargetSettleSeconds: the piece has gone, its place kept a moment in case it's back
            std::uint32_t anchorRef = 0;  // [HandHud] bTargetMovesWithRef: what the game's pick met as it was hung, its handle's value
            bool  cardWaiting = false;    // [Activate] fCardWaitSeconds: a rollover piece waiting, since cardWaitSince, for a card to come
            bool  awaitList = false;      // [HandHud] bTargetMovesWithRef: left its place for another reference, since awaitSince, till the list shows again
            std::chrono::steady_clock::time_point awaitSince{};
            std::chrono::steady_clock::time_point cardWaitSince{};
            std::chrono::steady_clock::time_point goneSince{};
            // sOn=body: the heading its frame faces in the room, following the head's past [Body] fYawDeadzoneDegrees.
            float bodyYaw = 0;
            bool  bodyYawSet = false;
            // bCutsWhenCovered under a covering menu: the box is only what of the piece shows, so this is the whole box's width and how far
            // the shown box's middle is from the whole box's, in stage units, so what shows is drawn where it sits in the whole piece. fullW 0
            // otherwise.
            float fullW = 0, shiftX = 0, shiftY = 0;
        };
        std::mutex              g_mutex;
        std::vector<PieceState> g_pieces;
        std::atomic<bool>       g_asked{ false };
        std::vector<char>       g_shownWas;            // UI thread: whether each piece cut at the last reading (1 cut, 0 not), as Cuts has it
        std::vector<std::string> g_restShownWas;       // UI thread: for each sElements=* piece, RestShown at the last reading
        std::vector<std::string> g_childrenWas;        // UI thread: for each bShownChildrenOnly piece, ShownChildren at the last reading
        std::vector<std::map<std::string, Rect>> g_restGrown;   // UI thread: for each sElements=* piece, each element's box since it started showing
        int                     g_coveredWas = -1;     // UI thread: whether a [HandHud] sCoveringMenus menu was open at the last reading (-1 none yet)
        std::chrono::steady_clock::time_point g_nextAsk{}, g_lastDraw{};
        ID3D11Texture2D*        g_piecesTex = nullptr;
        ID3D11Texture2D*        g_rtvOf = nullptr;
        ID3D11RenderTargetView* g_rtv = nullptr;
        ID3D11DeviceContext1*   g_ctx1 = nullptr;
        bool                    g_cut = false;   // the pieces have been taken at least once
        blit::MipCopy           g_piecesMips;
        ID3D11Texture2D*        g_piecesShown = nullptr;   // the pieces as they're drawn

        // An element showing: visible, and not faded right out.
        bool Showing(Scaleform::GFx::Movie* a_movie, const std::string& a_element)
        {
            GV v, visible, alpha;
            if (!Find(a_movie, a_element, v)) return false;
            v.GetMember("visible", &visible);
            v.GetMember("alpha", &alpha);
            return (!visible.IsBoolean() || visible.GetBoolean()) && (alpha.IsUndefined() || Num(alpha) > 0.01);
        }

        // sShownBy met: that element showing, or with ! first, not.
        bool ShownBy(Scaleform::GFx::Movie* a_movie, const std::string& a_shownBy)
        {
            const bool reverse = a_shownBy[0] == '!';
            return Showing(a_movie, reverse ? a_shownBy.substr(1) : a_shownBy) != reverse;
        }

        // On the UI thread: a menu of [HandHud] sHideWithMenus open, or [Book] bNoteOnUi's note on the panel.
        bool HideWithMenu()
        {
            if (book::NoteOnUiShown()) return true;
            for (const auto& name : GetSettings().handHudHideWithMenus)
                if (MenuOpen(name)) return true;
            return false;
        }
        int g_hideWas = -1;                       // UI thread: HideWithMenu at the last reading (-1 none yet)
        std::vector<std::string> g_faded;         // UI thread: the HUD's elements sHideWithMenus (or a piece's sHideWith) faded out, to give back
        // On the UI thread: a menu of the piece's own sHideWith open. Only for the HUD's pieces.
        bool PieceHideWith(const Settings::HudPiece& a_piece)
        {
            if (!IsHud(a_piece.menu)) return false;
            for (const auto& name : a_piece.hideWith)
                if (MenuOpen(name)) return true;
            return false;
        }
        // ---- sOn=enemy: the HUD's enemy bar hung above that enemy, as FO4VR's world_enemyBar ----
        // FO4VR's WSEnemyHealthModel (0x140c814e0 in its exe) places it each frame at the actor its HUDEnemyHealthDisplayEvent names, or
        // VATS's target while VATS is up: that actor's Head1 node, else its place raised by its height, then 45 units up, facing the
        // headset, sized 0.6 plus 0.003 a unit past 40. The flat game's event carries a name and no actor, so the actor is the one of
        // that name: of the actors near (the high process list) with that name, the one nearest where you look, kept
        // while it stays within 5 degrees of the best. In VATS, VATS's target ([VATS] bFloatChance's place), raised over its box.
        std::mutex    g_enemyMutex;
        std::string   g_enemyName;                // UI thread writes: the bar's name text, empty when there's none
        math::Vec3    g_enemyHead;                // main thread writes: the enemy's head in the world
        bool          g_enemyOk = false;
        bool          g_enemyInVats = false;
        std::uint32_t g_enemyId = 0;

        // The game's own HUDEnemyHealthDisplayEvent, read here as FallUI's HUDMenu.swf leaves the bar's text a space (ebr5). Its value, as
        // the flat game's sender (ID 2221048) builds it: the name (as written: Raider), two floats and three flags; the optional's flag at
        // 0x18. The source is the singleton at ID 4802021, its BSTEventSource at +0x10 (its notify, ID 2220923, calls that), made by the
        // HUD's enemy meter as it starts.
        struct EnemyHealthValue
        {
            RE::BSFixedString name;      // 00
            float             first;     // 08
            float             second;    // 0C
            std::uint8_t      flags[3];  // 10
        };
        struct EnemyHealthEvent
        {
            EnemyHealthValue value;     // 00
            bool             has;       // 18
        };
        static_assert(offsetof(EnemyHealthEvent, has) == 0x18);
        std::string g_eventName;        // the game's thread writes: the event's name while it has one

        class EnemyHealthSink final : public RE::BSTEventSink<EnemyHealthEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const EnemyHealthEvent& a_event, RE::BSTEventSource<EnemyHealthEvent>*) override
            {
                std::string name = a_event.has && a_event.value.name.c_str() ? a_event.value.name.c_str() : "";
                {
                    std::scoped_lock l(g_enemyMutex);
                    if (g_eventName == name) return RE::BSEventNotifyControl::kContinue;
                    g_eventName = name;
                }
                if (GetSettings().handHudLog) REX::INFO("hand HUD: the game's enemy bar event: '{}' ({:.2f} {:.2f})", name, a_event.has ? a_event.value.first : 0.0f, a_event.has ? a_event.value.second : 0.0f);
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // Main thread: once the game has made the event's source.
        void ListenForEnemy()
        {
            static bool s_done = false;
            if (s_done) return;
            const auto source = *reinterpret_cast<std::uintptr_t*>(REL::ID{ 4802021 }.address());
            if (!source) return;
            static EnemyHealthSink s_sink;
            reinterpret_cast<RE::BSTEventSource<EnemyHealthEvent>*>(source + 0x10)->RegisterSink(&s_sink);
            s_done = true;
            REX::INFO("hand HUD: listening to the game's enemy bar event (its source at {:#x})", source);
        }

        bool AnyEnemyPiece()
        {
            return std::ranges::any_of(GetSettings().hudPieces, [](const auto& a_piece) { return a_piece.on == "enemy"; });
        }

        // An actor's head: its Head1 body part's node, else the top of its 3D's bound (no more than 64 units over its middle), else its place.
        math::Vec3 HeadOf(RE::Actor* a_actor)
        {
            auto* const root = a_actor->Get3D();
            auto* const parts = a_actor->GetBodyPartData();
            auto* const part = parts ? parts->partArray[RE::BGSBodyPartData::Head1] : nullptr;
            const RE::NiAVObject* node = root && part && !part->nodeName.empty() ? root->GetObjectByName(part->nodeName) : nullptr;
            if (node) return { node->world.translate.x, node->world.translate.y, node->world.translate.z };
            if (root) return { root->worldBound.center.x, root->worldBound.center.y, root->worldBound.center.z + std::min(root->worldBound.fRadius, 64.0f) };
            return { a_actor->data.location.x, a_actor->data.location.y, a_actor->data.location.z };
        }

        // The game's own choice for the enemy bar, which its event leaves out (it carries the name). HUDDataModel (the pointer at ID
        // 4801904) holds the bar's controller at +0x5C0; its update (0x140a331f0) ranks three value sinks, each a BSTValueEventSink of a
        // reference handle with the handle at +8 and whether it has one at +0xC: VATSCommandTargetEvent at +0x00 (rank 0),
        // PlayerAutoAimActorEvent at +0x20 (rank 1, unless it's the same as the pick) and PlayerActivatePickRefEvent at +0x40 (rank 2);
        // 3 is none. The rank kept is at +0xA0. FO4VR (1.2.72, 0x140af3970) ranks the same and puts the chosen actor in its event.
        struct GameChoice
        {
            int           rank = -1;
            std::uint32_t id[3]{};
            bool          has[3]{};
            std::string   name[3];
            RE::BSPointerHandle<RE::TESObjectREFR> handle[3];
            bool operator==(const GameChoice& o) const { return rank == o.rank && std::equal(id, id + 3, o.id) && std::equal(has, has + 3, o.has); }
        };
        bool ReadGameChoice(GameChoice& a_out)
        {
            static REL::Relocation<std::byte**> s_model{ REL::ID{ 4801904 } };
            std::byte* const model = *s_model;
            if (!model) return false;
            const std::byte* const c = model + 0x5C0;
            a_out.rank = *reinterpret_cast<const std::int32_t*>(c + 0xA0);
            for (int i = 0; i < 3; ++i) {
                const std::byte* const sink = c + 0x20 * i;
                a_out.has[i] = *reinterpret_cast<const bool*>(sink + 0xC);
                const auto& handle = *reinterpret_cast<const RE::BSPointerHandle<RE::TESObjectREFR>*>(sink + 0x8);
                a_out.id[i] = 0;
                a_out.name[i].clear();
                a_out.handle[i] = {};
                if (!a_out.has[i]) continue;
                a_out.handle[i] = handle;
                if (auto ref = handle.get()) {
                    a_out.id[i] = ref->GetFormID();
                    const char* full = ref->GetDisplayFullName();
                    a_out.name[i] = full ? full : "";
                }
            }
            return true;
        }
        void LogGameChoice(const std::string& a_name)
        {
            GameChoice g;
            if (!ReadGameChoice(g)) return;
            // A rank's handle reads empty about every other frame while it has one (ebg5): not a change.
            for (int i = 0; i < 3; ++i) if (g.has[i] && !g.id[i]) return;
            static GameChoice s_said;
            static int s_lines = 0;
            if (g == s_said || s_lines >= 200) return;
            s_said = g;
            ++s_lines;
            REX::INFO("hand HUD: the game's choice for the bar '{}': rank {}; VATS {} {:08X} '{}', auto-aim {} {:08X} '{}', pick {} {:08X} '{}'", a_name, g.rank,
                g.has[0], g.id[0], g.name[0], g.has[1], g.id[1], g.name[1], g.has[2], g.id[2], g.name[2]);
        }

        bool SameName(std::string_view a_bar, const char* a_full)
        {
            // The HUD shows the name in capitals (RAIDER), the actor has it as written (Raider).
            return a_full && std::ranges::equal(a_bar, std::string_view(a_full), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
        }

        // [HandHud] bEnemyGameChoice: the actor the game ranked first for its bar (see GameChoice), when it's an actor with the bar's name.
        // The rank's handle can be empty for a frame while the bar stays, so the last one is kept while it has the bar's name. 0 = none.
        RE::BSPointerHandle<RE::TESObjectREFR> g_chosenLast;   // main thread: the last actor GameChosenEnemy took, cleared when the bar goes
        std::uint32_t GameChosenEnemy(const std::string& a_name, math::Vec3& a_head)
        {
            auto& s_last = g_chosenLast;
            GameChoice g;
            RE::BSPointerHandle<RE::TESObjectREFR> chosen;
            if (ReadGameChoice(g) && g.rank >= 0 && g.rank < 3 && g.has[g.rank]) chosen = g.handle[g.rank];
            for (const auto& h : { chosen, s_last }) {
                auto ref = h.get();
                auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
                if (!actor || !SameName(a_name, actor->GetDisplayFullName())) continue;
                s_last = h;
                a_head = HeadOf(actor);
                return actor->GetFormID();
            }
            s_last = {};
            return 0;
        }

        // Main thread, each frame while an enemy piece is in sPieces.
        void FindEnemy()
        {
            const auto& s = GetSettings();
            math::Vec3 head;
            ListenForEnemy();
            if (vats::MenuUp() && vats::TargetHead(head)) {
                std::scoped_lock l(g_enemyMutex);
                g_enemyHead = head;
                g_enemyOk = true;
                g_enemyInVats = true;
                return;
            }
            std::string name;
            {
                std::scoped_lock l(g_enemyMutex);
                // The event's name first; the bar's text where there's none (a HUD that writes it, as the game's own).
                name = !g_eventName.empty() ? g_eventName : g_enemyName;
                if (name.find_first_not_of(' ') == std::string::npos) name.clear();
                g_enemyInVats = false;
            }
            if (!name.empty()) LogGameChoice(name);
            else g_chosenLast = {};
            if (s.handHudEnemyGameChoice && !name.empty()) {
                math::Vec3 at;
                if (const std::uint32_t id = GameChosenEnemy(name, at)) {
                    static std::uint32_t s_saidId = 0;
                    if (id != s_saidId) {
                        s_saidId = id;
                        REX::INFO("hand HUD: the enemy bar's '{}' is {:08X}, the game's own choice, its head at ({:.0f} {:.0f} {:.0f})", name, id, at.x, at.y, at.z);
                    }
                    std::scoped_lock l(g_enemyMutex);
                    g_enemyId = id;
                    g_enemyOk = true;
                    g_enemyHead = at;
                    return;
                }
            }
            hands::Xform eyes;
            auto* const lists = RE::ProcessLists::GetSingleton();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            std::uint32_t bestId = 0, keptId = 0;
            math::Vec3 bestHead, keptHead;
            float best = 1e9f, kept = 1e9f;
            if (!name.empty() && lists && me && hands::WorldHead(eyes)) {
                const math::Vec3 ahead = math::Scale(math::Column(eyes.r, 2), -1);
                std::uint32_t lastId;
                {
                    std::scoped_lock l(g_enemyMutex);
                    lastId = g_enemyId;
                }
                for (const auto& h : lists->highActorHandles) {
                    auto a = h.get();
                    if (!a || a.get() == me) continue;
                    if (!SameName(name, a->GetDisplayFullName())) continue;
                    const math::Vec3 at = HeadOf(a.get());
                    const math::Vec3 to = math::Sub(at, eyes.t);
                    const float len = math::Length(to);
                    if (!(len > 1)) continue;
                    const float deg = std::acos(std::clamp(math::Dot(to, ahead) / len, -1.0f, 1.0f)) * 57.29578f;
                    if (deg < best) { best = deg; bestId = a->GetFormID(); bestHead = at; }
                    if (a->GetFormID() == lastId) { kept = deg; keptId = lastId; keptHead = at; }
                }
            }
            if (keptId && kept <= best + 5.0f) { bestId = keptId; bestHead = keptHead; }
            static std::uint32_t s_saidId = 0xFFFFFFFF;
            static std::string s_saidName;
            if (bestId != s_saidId || name != s_saidName) {
                s_saidId = bestId;
                s_saidName = name;
                if (bestId) REX::INFO("hand HUD: the enemy bar's '{}' is {:08X}, its head at ({:.0f} {:.0f} {:.0f}), {:.1f} degrees from where you look", name, bestId, bestHead.x, bestHead.y, bestHead.z, best);
                else if (!name.empty()) REX::INFO("hand HUD: no actor near is named '{}', the enemy bar's", name);
            }
            std::scoped_lock l(g_enemyMutex);
            g_enemyId = bestId;
            g_enemyOk = bestId != 0;
            g_enemyHead = bestHead;
        }

        bool EnemyAnchor(math::Vec3& a_at, math::Vec3& a_head, bool& a_inVats)
        {
            const auto& s = GetSettings();
            std::scoped_lock l(g_enemyMutex);
            if (!g_enemyOk) return false;
            a_head = g_enemyHead;
            a_at = { g_enemyHead.x, g_enemyHead.y, g_enemyHead.z + s.handHudEnemyUp };
            a_inVats = g_enemyInVats;
            return true;
        }

        std::vector<char> g_pieceHideWas;         // UI thread: PieceHideWith of each piece at the last reading
        std::vector<char> PieceHides(const Settings& s)   // the caller's settings, so its indexing of hudPieces matches
        {
            std::vector<char> out(s.hudPieces.size(), 0);
            for (std::size_t i = 0; i < s.hudPieces.size(); ++i) out[i] = PieceHideWith(s.hudPieces[i]) ? 1 : 0;
            return out;
        }

        // On the UI thread: a menu of [HandHud] sCoveringMenus open, drawn over the places the HUD's pieces are cut from.
        bool Covered()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) return false;
            for (const auto& name : GetSettings().handHudCovering) {
                const RE::BSFixedString menu(name);
                if (menus::IsOpen(ui, menu)) return true;
            }
            return false;
        }

        // In power armor the HUD is another movie laid out its own way: all of it stays on the overlay. With [HandHud] bPowerArmorAsNormal
        // the HUD's pieces cut as they do outside it (ReadBounds keeps them showing). Its menu open isn't enough: the game leaves it open
        // after you get out, which kept the fusion core meter on the wrist (the user's 12:50 play test, 2026-11-12).
        bool InPowerArmor() { return panel::InPowerArmorNow(); }
        bool OtherHud() { return !GetSettings().handHudPowerArmorNormal && InPowerArmor(); }

        // On the UI thread: whether a piece cuts at all now. Its menu is open, and its sWithMenu, and its sShownBy is met. The HUD's own pieces
        // also cut nothing under a covering menu or in power armor.
        bool Cuts(const Settings::HudPiece& a_piece, Movies& a_movies, bool a_covered, bool a_otherHud)
        {
            if (IsHud(a_piece.menu) && ((a_covered && !a_piece.cutsWhenCovered) || a_otherHud)) return false;
            if (!a_piece.withMenu.empty() && !MenuOpen(a_piece.withMenu)) return false;
            auto* movie = a_movies.Of(a_piece.menu).movie;
            return movie && (a_piece.shownBy.empty() || ShownBy(movie, a_piece.shownBy));
        }

        // On the UI thread, between readings: whether any piece has started or stopped cutting since the last, by its sShownBy or its menus, or a
        // covering menu has opened or closed, so the next reading comes at once. The quick container's list took up to fRefreshSeconds to move
        // off the overlay, and the user saw the old cut flash up.
        // [HandHud] bReadOnShownChildren: which of a bShownChildrenOnly piece's children show, and where, as text. FallUI's workshop bar
        // shows and hides its buttons as you point and hold; between readings the box was the last one's, so a button that came up
        // outside it was drawn on the body's overlay till the next (the user's play test of 2026-11-20, item 3: "sometimes it shows
        // briefly on the body or head HUD before moving to the hand").
        std::string ShownChildren(Scaleform::GFx::Movie* a_movie, const std::vector<std::string>& a_elements)
        {
            std::string out;
            for (const auto& element : a_elements) {
                GV v, count;
                if (!Find(a_movie, element, v)) { out += "-|"; continue; }
                const std::int32_t children = v.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
                for (std::int32_t c = 0; c < children; ++c) {
                    GV child, index(c), visible, alpha, x, y, w;
                    if (!v.Invoke("getChildAt", &child, &index, 1) || !child.IsObject()) continue;
                    child.GetMember("visible", &visible);
                    child.GetMember("alpha", &alpha);
                    if ((visible.IsBoolean() && !visible.GetBoolean()) || (!alpha.IsUndefined() && Num(alpha) <= 0.01)) continue;
                    child.GetMember("x", &x);
                    child.GetMember("y", &y);
                    child.GetMember("width", &w);
                    out += std::format("{}:{:.0f},{:.0f},{:.0f};", c, Num(x), Num(y), Num(w));
                }
                out += '|';
            }
            return out;
        }

        bool ShownByChanged()
        {
            const auto& s = GetSettings();
            const bool covered = Covered();
            if ((covered ? 1 : 0) != g_coveredWas) return true;
            if ((HideWithMenu() ? 1 : 0) != g_hideWas) return true;
            if (PieceHides(s) != g_pieceHideWas) return true;
            if (g_shownWas.size() != s.hudPieces.size()) return true;
            Movies movies;
            const bool otherHud = OtherHud();
            for (std::size_t i = 0; i < s.hudPieces.size(); ++i)
                if ((Cuts(s.hudPieces[i], movies, covered, otherHud) ? 1 : 0) != g_shownWas[i]) return true;
            for (std::size_t i = 0; i < s.hudPieces.size(); ++i) {
                if (!s.hudPieces[i].rest || !g_shownWas[i]) continue;
                auto& m = movies.Of(s.hudPieces[i].menu);
                if (m.movie && RestShown(s, i, m.root) != (i < g_restShownWas.size() ? g_restShownWas[i] : std::string())) return true;
            }
            if (s.handHudReadOnShownChildren)
                for (std::size_t i = 0; i < s.hudPieces.size(); ++i) {
                    if (!s.hudPieces[i].shownChildrenOnly || !g_shownWas[i]) continue;
                    auto& m = movies.Of(s.hudPieces[i].menu);
                    if (!m.movie || i >= g_childrenWas.size()) continue;
                    if (ShownChildren(m.movie, s.hudPieces[i].elements) != g_childrenWas[i]) {
                        static int s_said = 0;
                        if (s_said++ < 20) REX::INFO("hand HUD: {}'s shown children changed between readings: reading now ([HandHud] bReadOnShownChildren)", s.hudPieces[i].name);
                        return true;
                    }
                }
            return false;
        }

        // bFusionCoreMeter: the core in the power armor and the cores carried. The game's own AP meter class, so it looks as the AP meter does
        // and takes the power armor colour with the rest of the HUD; added to RightMeters_mc beside it, its bar the core's charge and its label
        // sFusionCoreLabel and the count. Hidden out of power armor. Its piece, FusionCore, cuts it.
        constexpr const char* kFusionCoreName = "NGVRFusionCore_mc";
        void FusionCoreMeter(Scaleform::GFx::Movie* a_hud, bool a_show)
        {
            const auto& s = GetSettings();
            GV parent, meter, name(kFusionCoreName);
            if (!a_hud->GetVariable(&parent, "root.RightMeters_mc") || !parent.IsObject()) return;
            static bool s_warned = false;
            if (!parent.Invoke("getChildByName", &meter, &name, 1) || !meter.IsObject()) {
                if (!a_show) return;
                a_hud->CreateObject(&meter, "ActionPointMeter");
                GV added;
                if (!meter.IsObject() || !meter.SetMember("name", name) || !parent.Invoke("addChild", &added, &meter, 1)) {
                    if (!s_warned) REX::WARN("hand HUD: the fusion core meter couldn't be made from the HUD's ActionPointMeter class");
                    s_warned = true;
                    return;
                }
                REX::INFO("hand HUD: the fusion core meter made, as RightMeters_mc.{}", kFusionCoreName);
            }
            GV shown(a_show);
            meter.SetMember("visible", shown);
            if (!a_show) return;
            GV ap, x, y, solid(1.0);
            if (a_hud->GetVariable(&ap, "root.RightMeters_mc.ActionPointMeter_mc") && ap.IsObject() && ap.GetMember("x", &x) && ap.GetMember("y", &y)) {
                GV atX(Num(x) + s.handHudFusionCoreOffset[0]), atY(Num(y) + s.handHudFusionCoreOffset[1]);
                meter.SetMember("x", atX);
                meter.SetMember("y", atY);
            }
            // The game tints its own elements, not one added among them: run pah4's meter was white beside the amber AP bar. Nor is the tint a
            // colour transform or a filter on the AP meter that could be copied (pah5: none). So the meter is tinted with the power armor's
            // colour, the Pip-Boy settings fPAEffectColorR, G and B, which the game's elements take in power armor.
            {
                static RE::Setting* const rgb[3]{ RE::GetINISetting("fPAEffectColorR:Pipboy"), RE::GetINISetting("fPAEffectColorG:Pipboy"), RE::GetINISetting("fPAEffectColorB:Pipboy") };
                double colour[3]{ 1, 0.82, 0.41 };
                for (int i = 0; i < 3; ++i)
                    if (rgb[i] && rgb[i]->GetType() == RE::Setting::SETTING_TYPE::kFloat) colour[i] = std::clamp(static_cast<double>(rgb[i]->GetFloat()), 0.0, 1.0);
                GV args[8]{ GV(colour[0]), GV(colour[1]), GV(colour[2]), GV(1.0), GV(0.0), GV(0.0), GV(0.0), GV(0.0) };
                GV tint, ourForm;
                a_hud->CreateObject(&tint, "flash.geom.ColorTransform", args, 8);
                if (tint.IsObject() && meter.GetMember("transform", &ourForm) && ourForm.IsObject()) ourForm.SetMember("colorTransform", tint);
                static bool s_said = false;
                if (!s_said) {
                    s_said = true;
                    REX::INFO("hand HUD: the fusion core meter tinted {:.2f} {:.2f} {:.2f} (fPAEffectColor{}){}", colour[0], colour[1], colour[2],
                        rgb[0] && rgb[1] && rgb[2] ? "" : ": a setting not found, defaults kept", tint.IsObject() ? "" : "; no ColorTransform made");
                }
            }
            meter.SetMember("alpha", solid);
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* avs = RE::ActorValue::GetSingleton();
            if (!player || !avs || !avs->powerArmorBattery) return;
            const float most = player->GetPermanentActorValue(*avs->powerArmorBattery);
            const float now = player->GetActorValue(*avs->powerArmorBattery);
            const float fraction = std::clamp(now / (most > 0 ? most : 100.0f), 0.0f, 1.0f);
            // Cores carried: what the game's own test calls a battery (an AMMO, MISC or ALCH with the power armor battery keyword), so a
            // mod's cores count too.
            auto* core = RE::PowerArmor::GetDefaultBatteryObject();
            std::uint32_t count = 0;
            if (player->inventoryList) {
                const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
                for (const auto& item : player->inventoryList->data) if (item.object && RE::PowerArmor::IsPowerArmorBattery(item.object)) count += item.GetCount();
            }
            GV bar, label;
            if (meter.GetMember("MeterBar_mc", &bar) && bar.IsObject()) {
                GV percent(static_cast<double>(fraction));
                bar.SetMember("Percent", percent);
            }
            const std::string text = s.handHudFusionCoreLabel.empty() ? std::to_string(count) : s.handHudFusionCoreLabel + " " + std::to_string(count);
            if (meter.GetMember("DisplayText_tf", &label) && label.IsObject()) {
                GV grow("left"), said(text.c_str());
                label.SetMember("autoSize", grow);
                label.SetMember("text", said);
            }
            static int s_percentWas = -1;
            static std::uint32_t s_countWas = UINT32_MAX;
            const int percent = static_cast<int>(std::lround(fraction * 100));
            if (percent != s_percentWas || count != s_countWas) {
                REX::INFO("hand HUD: fusion core at {} % (PowerArmorBattery {:.1f} of {:.1f}); {} carried (the default core {:08X})", percent, now, most, count, core ? core->GetFormID() : 0);
                s_percentWas = percent;
                s_countWas = count;
            }
        }

        // On the UI thread. Each piece: the union of its elements, as the movie has them now.
        // sStageMove: a piece's elements moved on their movie's stage by its offset, so its box takes in no other piece's. Set each reading
        // from where the game last put them: a place other than the one set here is the game's own new one (a menu's movie made again as
        // it opens), and the offset goes from there.
        struct StageMoved { double x = 0, y = 0, setX = 0, setY = 0; bool known = false; };
        std::map<std::string, StageMoved> g_stageMoved;
        std::set<std::string> g_stageHidden;   // sStageHide: menu.element hidden by MoveOnStage
        void MoveOnStage(Scaleform::GFx::Movie* a_movie, const Settings::HudPiece& a_piece)
        {
            if (!a_movie || (a_piece.stageMove[0] == 0 && a_piece.stageMove[1] == 0)) return;
            for (const auto& element : a_piece.elements) {
                GV v, x, y;
                if (!Find(a_movie, element, v) || !v.GetMember("x", &x) || !v.GetMember("y", &y)) continue;
                auto& m = g_stageMoved[a_piece.menu + "." + element];
                const double nowX = Num(x), nowY = Num(y);
                if (!m.known || std::abs(nowX - m.setX) > 0.01 || std::abs(nowY - m.setY) > 0.01) {
                    static int s_lines = 0;
                    if (s_lines < 20) {
                        ++s_lines;
                        REX::INFO("hand HUD: {}'s {} moved on its stage from ({:.0f} {:.0f}) by ({:.0f} {:.0f}) ([HandHud.{}] sStageMove)", a_piece.name, element, nowX, nowY,
                            a_piece.stageMove[0], a_piece.stageMove[1], a_piece.name);
                    }
                    m = { nowX, nowY, nowX + a_piece.stageMove[0], nowY + a_piece.stageMove[1], true };
                }
                GV toX(m.setX), toY(m.setY);
                v.SetMember("x", toX);
                v.SetMember("y", toY);
            }
            // sStageHide: hidden while they're moved, and given back with them (PutBackOnStage).
            for (const auto& element : a_piece.stageHide) {
                GV v, shown;
                if (!Find(a_movie, element, v) || !v.GetMember("visible", &shown) || !shown.IsBoolean() || !shown.GetBoolean()) continue;
                GV off(false);
                v.SetMember("visible", off);
                g_stageHidden.insert(a_piece.menu + "." + element);
                static int s_lines = 0;
                if (s_lines++ < 10) REX::INFO("hand HUD: {}'s {} hidden while its elements are moved on the stage ([HandHud.{}] sStageHide)", a_piece.name, element, a_piece.name);
            }
        }
        // A piece that doesn't cut this reading has its elements put back where the game had them, so what stays on the overlay is
        // where the game draws it.
        void PutBackOnStage(Scaleform::GFx::Movie* a_movie, const Settings::HudPiece& a_piece)
        {
            if (!a_movie || (a_piece.stageMove[0] == 0 && a_piece.stageMove[1] == 0)) return;
            for (const auto& element : a_piece.elements) {
                const auto it = g_stageMoved.find(a_piece.menu + "." + element);
                if (it == g_stageMoved.end() || !it->second.known) continue;
                auto& m = it->second;
                m.known = false;
                GV v, x, y;
                if (!Find(a_movie, element, v) || !v.GetMember("x", &x) || !v.GetMember("y", &y)) continue;
                if (std::abs(Num(x) - m.setX) > 0.01 || std::abs(Num(y) - m.setY) > 0.01) continue;   // the game's placed it since
                GV backX(m.x), backY(m.y);
                v.SetMember("x", backX);
                v.SetMember("y", backY);
            }
            for (const auto& element : a_piece.stageHide) {
                if (!g_stageHidden.erase(a_piece.menu + "." + element)) continue;
                GV v;
                if (!Find(a_movie, element, v)) continue;
                GV on(true);
                v.SetMember("visible", on);
            }
        }

        void ReadBounds()
        {
            const auto& s = GetSettings();
            Movies movies;
            auto* hud = movies.Of("HUDMenu").movie;
            if (AnyEnemyPiece()) {
                GV field, text;
                std::string now;
                if (hud && hud->GetVariable(&field, ("root." + s.handHudEnemyName).c_str()) && field.IsObject() && field.GetMember("text", &text) && text.IsString())
                    now = text.GetString();
                std::scoped_lock l(g_enemyMutex);
                g_enemyName = now;
            }
            // The game fills HP's bar at the first change in health, as it fades in, so it's empty on a hand until then.
            if (hud && s.handHudFillHealth) {
                GV bar, percent;
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* avs = RE::ActorValue::GetSingleton();
                if (player && avs && avs->health && hud->GetVariable(&bar, "root.LeftMeters_mc.HPMeter_mc.MeterBar_mc") && bar.IsObject() && bar.GetMember("Percent", &percent) && Num(percent) <= 0) {
                    const float max = player->GetPermanentActorValue(*avs->health);
                    const float now = player->GetActorValue(*avs->health);
                    if (max > 0 && now > 0) {
                        GV fraction(static_cast<double>(std::clamp(now / max, 0.0f, 1.0f)));
                        bar.SetMember("Percent", fraction);
                        REX::INFO("hand HUD: HP's bar filled to {:.2f}", now / max);
                    }
                }
            }
            // bPowerArmorAsNormal: the game hides these in power armor for gauges of its own that never reach the headset. Kept showing at
            // each reading, and the power armor's movie (a compass the HUD's own now doubles) hidden.
            if (s.handHudPowerArmorNormal) {
                const bool armor = InPowerArmor();
                static int s_was = -1;
                // bPowerArmorShowInPipboy off: not while the Pip-Boy is up, where the compass would wipe the middle of its hints' row.
                static const RE::BSFixedString& s_pipboy = Forever<RE::BSFixedString>("PipboyMenu");
                auto* ui = RE::UI::GetSingleton();
                const bool pipboyUp = ui && menus::IsOpen(ui, s_pipboy);
                const bool keepShowing = !pipboyUp || s.handHudPowerArmorShowInPipboy;
                if (static int s_kept = -1; armor && (keepShowing ? 1 : 0) != s_kept) {
                    s_kept = keepShowing ? 1 : 0;
                    if (s_kept == 0 || pipboyUp) REX::INFO("hand HUD: in power armor with the Pip-Boy up: sPowerArmorShow's elements {}", keepShowing ? "kept showing" : "left to the game ([HandHud] bPowerArmorShowInPipboy)");
                }
                if (armor) {
                    if (hud && keepShowing)
                        for (const auto& element : s.handHudPowerArmorShow) {
                            GV v, on(true), solid(1.0);
                            if (!Find(hud, element, v)) continue;
                            v.SetMember("visible", on);
                            v.SetMember("alpha", solid);
                        }
                    // bFusionCoreInPipboy off: not while the Pip-Boy is up, where it sat on the panel's lower right corner (F10 140213, pcr5).
                    if (hud && s.handHudFusionCore) FusionCoreMeter(hud, !pipboyUp || s.handHudFusionCoreInPipboy);
                    if (auto* armorMovie = movies.Of("PowerArmorHUDMenu").movie) {
                        GV root, off(false);
                        if (armorMovie->GetVariable(&root, "root") && root.IsObject()) root.SetMember("visible", off);
                    }
                }
                if ((armor ? 1 : 0) != s_was) {
                    if (!armor && hud && s.handHudFusionCore) FusionCoreMeter(hud, false);
                    if (s_was >= 0 || armor) {
                        auto* player = RE::PlayerCharacter::GetSingleton();
                        auto* avs = RE::ActorValue::GetSingleton();
                        const float battery = player && avs && avs->powerArmorBattery ? player->GetActorValue(*avs->powerArmorBattery) : -1;
                        REX::INFO("hand HUD: {}; PowerArmorBattery {:.1f}", armor ? "in power armor: the HUD kept as outside it, the power armor's movie hidden" : "out of power armor", battery);
                    }
                    s_was = armor ? 1 : 0;
                }
            }
            if (hud && s.logActivate) {
                GV name, text;
                static std::string s_was = "?";
                std::string now;
                if (hud->GetVariable(&name, "root.CenterGroup_mc.RolloverWidget_mc.RolloverName_tf") && name.IsObject() && name.GetMember("text", &text) && text.IsString()) now = text.GetString();
                if (now != s_was) { s_was = now; REX::INFO("hand HUD: the prompt says '{}'", now); }
            }
            std::vector<PieceState> fresh(s.hudPieces.size());
            g_shownWas.assign(s.hudPieces.size(), 0);
            g_childrenWas.assign(s.hudPieces.size(), std::string());
            const bool otherHud = OtherHud();
            // A covering menu, the workshop's, draws where the HUD's pieces are: they'd cut its BUILD and CANCEL hints out for a hand (run wq14).
            const bool covered = Covered();
            if ((covered ? 1 : 0) != g_coveredWas) {
                if (g_coveredWas >= 0) REX::INFO("hand HUD: {}", covered ? "a covering menu is open: the HUD's pieces cut nothing" : "no covering menu open: the HUD's pieces cut again");
                g_coveredWas = covered ? 1 : 0;
            }
            // sHideWithMenus: while one's open the HUD's own pieces' elements are faded out; once none is, the ones faded are given back.
            const bool hide = HideWithMenu();
            if ((hide ? 1 : 0) != g_hideWas) {
                if (g_hideWas >= 0 || hide) REX::INFO("hand HUD: {}", hide ? "a menu of [HandHud] sHideWithMenus is open: the HUD's pieces faded out" : "no menu of sHideWithMenus open: the HUD's pieces given back");
                g_hideWas = hide ? 1 : 0;
            }
            // A piece's own sHideWith: that piece alone faded out while one of its menus is open.
            const auto pieceHides = PieceHides(s);
            if (pieceHides != g_pieceHideWas) {
                for (std::size_t i = 0; i < pieceHides.size(); ++i)
                    if (pieceHides[i] != (i < g_pieceHideWas.size() ? g_pieceHideWas[i] : 0))
                        REX::INFO("hand HUD: {} {}", s.hudPieces[i].name, pieceHides[i] ? "faded out: a menu of its sHideWith is open" : "given back: no menu of its sHideWith open");
                g_pieceHideWas = pieceHides;
            }
            if (!g_faded.empty()) {
                // Give back what's faded and no longer meant to be: all of it with no hiding at all, else what no hidden piece has.
                std::vector<std::string> keep;
                for (std::size_t i = 0; i < s.hudPieces.size(); ++i)
                    if ((hide && IsHud(s.hudPieces[i].menu)) || pieceHides[i])
                        for (const auto& element : s.hudPieces[i].elements) keep.push_back(element);
                auto* hudMovie = movies.Of("HUDMenu").movie;
                std::erase_if(g_faded, [&](const std::string& a_element) {
                    if (std::ranges::find(keep, a_element) != keep.end()) return false;
                    GV v, solid(1.0);
                    if (hudMovie && Find(hudMovie, a_element, v)) v.SetMember("alpha", solid);
                    return true;
                });
            }
            for (std::size_t i = 0; i < s.hudPieces.size(); ++i) {
                const auto& piece = s.hudPieces[i];
                // sElements=* fades nothing and isn't faded: in dialogue the subtitles stay, on the body.
                if (!piece.rest && ((hide && IsHud(piece.menu)) || pieceHides[i])) {
                    if (auto* hudMovie = movies.Of(piece.menu).movie)
                        for (const auto& element : piece.elements) {
                            GV v, none(0.0);
                            if (!Find(hudMovie, element, v)) continue;
                            v.SetMember("alpha", none);
                            if (std::ranges::find(g_faded, element) == g_faded.end()) g_faded.push_back(element);
                        }
                    continue;
                }
                // sShownBy: only while that element shows (or, with !, while it doesn't), and only while the piece's menus are open. Otherwise
                // nothing is cut, so the pieces round it keep theirs.
                if (!Cuts(piece, movies, covered, otherHud)) {
                    PutBackOnStage(movies.Of(piece.menu).movie, piece);
                    continue;
                }
                g_shownWas[i] = 1;
                auto& m = movies.Of(piece.menu);
                auto* movie = m.movie;
                MoveOnStage(movie, piece);
                if (piece.shownChildrenOnly && movie) g_childrenWas[i] = ShownChildren(movie, piece.elements);
                auto& root = m.root;
                const auto& map = m.map;
                for (const auto& element : piece.alwaysOn) {
                    GV v, on(true), solid(1.0);
                    if (!Find(movie, element, v)) continue;
                    v.SetMember("visible", on);
                    v.SetMember("alpha", solid);
                }
                const float restPad = piece.pad >= 0 ? piece.pad : s.handHudPad;
                if (piece.rest) {
                    // sElements=*: each element no other piece names that shows, cut and drawn on its own, where it sits on the stage.
                    std::vector<std::pair<std::string, GV>> found;
                    Unclaimed(root, "", Claimed(s, i), 0, found);
                    Rect all;
                    std::string shown, measured;
                    // Each element's box grows while it shows: the limb condition Vault Boy sways, and what of it swung past the box of
                    // the last reading stayed on the overlay, its crutch and foot fixed to the headset (cbr1).
                    g_restGrown.resize(s.hudPieces.size());
                    std::map<std::string, Rect> grown;
                    for (auto& [path, v] : found) {
                        if (!AnyShown(v)) continue;
                        shown += path;
                        shown += ' ';
                        Rect box = ShownBox(v, root, map, s.handHudSkipStageCovers, piece.name + "." + path);
                        if (Empty(box) || CoversStage(box, map)) continue;
                        if (const auto was = g_restGrown[i].find(path); was != g_restGrown[i].end()) {
                            const Rect both = Union(was->second, box);
                            if (!CoversStage(both, map)) box = both;
                        }
                        grown[path] = box;
                        const Rect px = Clipped(ToPixels(Padded(box, restPad), map), map.left + map.width, map.top + map.height);
                        if (Empty(px)) continue;
                        all = Union(all, Padded(box, restPad));
                        fresh[i].own.push_back(px);
                        measured += std::format(" {} ({:.0f} {:.0f} {:.0f} {:.0f})", path, box.x, box.y, box.w, box.h);
                    }
                    g_restGrown[i] = std::move(grown);
                    g_restShownWas.resize(s.hudPieces.size());
                    static int s_restLines = 0;
                    if (shown != g_restShownWas[i] && s_restLines < 60) {
                        ++s_restLines;
                        REX::INFO("hand HUD: {} takes what no other piece names: {}", piece.name, measured.empty() ? std::string(" nothing shows") : measured);
                    }
                    g_restShownWas[i] = shown;
                    if (fresh[i].own.empty()) continue;
                    fresh[i].pixels = Clipped(ToPixels(all, map), map.left + map.width, map.top + map.height);
                    fresh[i].stage = FromPixels(fresh[i].pixels, map);
                    fresh[i].parts = fresh[i].own;
                    // Placed by the stage's middle: sMount is where the middle of the overlay's picture goes.
                    fresh[i].fullW = map.x2 - map.x1;
                    fresh[i].shiftX = (fresh[i].stage.x + fresh[i].stage.w / 2) - (map.x1 + map.x2) / 2;
                    fresh[i].shiftY = (fresh[i].stage.y + fresh[i].stage.h / 2) - (map.y1 + map.y2) / 2;
                    continue;
                }
                Rect u;
                // bCutsWhenCovered: under a covering menu (the workshop's), the piece cuts only the box round what of it shows, so it takes
                // none of what that menu draws round it. The quest card ("Out of Time") stayed head-locked in workshop mode while the HUD's
                // pieces cut nothing there (the user, 2026-11-19).
                const bool tight = covered && piece.cutsWhenCovered && IsHud(piece.menu);
                Rect tightU;
                const bool hideOthers = piece.on == "vats" && s.vatsFloatHideOthers;
                const float pad = piece.pad >= 0 ? piece.pad : s.handHudPad;
                for (const auto& element : piece.elements) {
                    GV v;
                    const bool found = Find(movie, element, v, hideOthers);
                    // [HandHud] bLog: each element as it's found or not, and its box, as they change, 80 lines.
                    if (s.handHudLog) {
                        static std::map<std::string, std::string> s_elementSaid;
                        static int s_elementLines = 0;
                        GV rect, x, y, w, h, visible;
                        std::string text = "not found";
                        if (found) {
                            v.GetMember("visible", &visible);
                            text = "found, no bounds";
                            if (v.Invoke("getBounds", &rect, &root, 1) && rect.IsObject()) {
                                rect.GetMember("x", &x); rect.GetMember("y", &y); rect.GetMember("width", &w); rect.GetMember("height", &h);
                                text = std::format("at ({:.0f} {:.0f} {:.0f} {:.0f}) visible {}", Num(x), Num(y), Num(w), Num(h), visible.IsBoolean() ? (visible.GetBoolean() ? "true" : "false") : "?");
                            }
                        }
                        auto& said = s_elementSaid[piece.name + "." + element];
                        if (said != text && s_elementLines < 80) {
                            ++s_elementLines;
                            said = text;
                            REX::INFO("hand HUD: {}'s {}: {} ([HandHud] bLog)", piece.name, element, text);
                        }
                    }
                    if (!found) continue;
                    Rect box = ElementBounds(v, root, map, s.handHudSkipStageCovers, piece.name + "." + element, 0);
                    const Rect whole = box;
                    if (piece.shownChildrenOnly || tight) {
                        // bShownChildrenOnly: the box round the children that show. FallUI's workshop button bar keeps its hidden buttons
                        // in place, four of them below the stage, so its whole box is 535 units wide with EXIT at one end (wfu2).
                        GV count;
                        const std::int32_t children = v.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
                        Rect shown;
                        for (std::int32_t c = 0; c < children; ++c) {
                            GV child, index(c), visible, alpha;
                            if (!v.Invoke("getChildAt", &child, &index, 1) || !child.IsObject()) continue;
                            child.GetMember("visible", &visible);
                            child.GetMember("alpha", &alpha);
                            if ((visible.IsBoolean() && !visible.GetBoolean()) || (!alpha.IsUndefined() && Num(alpha) <= 0.01)) continue;
                            shown = Union(shown, ElementBounds(child, root, map, s.handHudSkipStageCovers, piece.name + "." + element, 1));
                        }
                        if (children > 0 && piece.shownChildrenOnly) box = shown;
                        if (tight) tightU = Union(tightU, children > 0 ? shown : whole);
                    }
                    u = Union(u, box);
                    // bLeaveOutOthers: only an element on show has its box kept from, or left out of, the other pieces.
                    GV visible, alpha;
                    v.GetMember("visible", &visible);
                    v.GetMember("alpha", &alpha);
                    const bool showing = (!visible.IsBoolean() || visible.GetBoolean()) && (alpha.IsUndefined() || Num(alpha) > 0.01);
                    if (!Empty(box) && showing) fresh[i].own.push_back(Clipped(ToPixels(Padded(box, pad), map), map.left + map.width, map.top + map.height));
                }
                if (Empty(u) && piece.region[2] > 0 && piece.region[3] > 0) u = FromFractions(piece.region, map);
                static std::vector<char> s_tightSaid;
                static int s_tightLines = 0;
                s_tightSaid.resize(s.hudPieces.size());
                if (tight) {
                    const bool showing = !Empty(tightU);
                    if (showing != (s_tightSaid[i] != 0) && s_tightLines < 40) {
                        ++s_tightLines;
                        REX::INFO("hand HUD: {} under a covering menu: {} ([HandHud] bCutsWhenCovered)", piece.name, showing ?
                            std::format("cuts what of it shows, ({:.0f} {:.0f} {:.0f} {:.0f}) of ({:.0f} {:.0f} {:.0f} {:.0f}) on the stage", tightU.x, tightU.y, tightU.w, tightU.h, u.x, u.y, u.w, u.h) :
                            std::string("nothing of it shows, nothing cut"));
                    }
                    s_tightSaid[i] = showing ? 1 : 0;
                    fresh[i].own.clear();
                    if (Empty(tightU) || Empty(u)) continue;   // nothing of it shows: nothing cut
                    fresh[i].fullW = u.w + 2 * pad;
                    fresh[i].shiftX = (tightU.x + tightU.w / 2) - (u.x + u.w / 2);
                    fresh[i].shiftY = (tightU.y + tightU.h / 2) - (u.y + u.h / 2);
                    u = tightU;
                    fresh[i].own.push_back(Clipped(ToPixels(Padded(u, pad), map), map.left + map.width, map.top + map.height));
                } else {
                    s_tightSaid[i] = 0;
                }
                fresh[i].stage = Padded(u, pad);
                fresh[i].pixels = Clipped(ToPixels(fresh[i].stage, map), map.left + map.width, map.top + map.height);
                // What's left after the cut at the layer's edge, so the piece keeps the shape of what it shows: the workshop's stats bar
                // sits at the top of its stage, its padding was cut to the layer's row 0, and the piece, sized by the uncut box, came out
                // stretched up and down (the user's play test, 2026-11-13, F10 163135; whg0: (20 0 1255 64) in the layer).
                if (!Empty(fresh[i].pixels)) fresh[i].stage = FromPixels(fresh[i].pixels, map);
            }
            // sElements=*: each part without the other pieces' elements it takes in, where they're smaller, so none is drawn twice. The
            // subtitles' box (364 534 552 162) takes in the compass and the crit meter.
            for (std::size_t i = 0; i < fresh.size(); ++i) {
                if (!s.hudPieces[i].rest || fresh[i].own.empty() || !s.handHudRestLeavesOthers) continue;
                std::vector<Rect> others;
                for (std::size_t j = 0; j < fresh.size(); ++j) {
                    if (j == i || Empty(fresh[j].pixels) || s.hudPieces[j].on == "overlay") continue;
                    others.insert(others.end(), fresh[j].own.begin(), fresh[j].own.end());
                }
                std::vector<Rect> parts;
                for (const auto& own : fresh[i].own)
                    for (const auto& part : PartsLeftOut(own, { own }, others)) parts.push_back(part);
                static int s_trimLines = 0;
                static std::size_t s_trimSaid = 0;
                if (parts.size() != fresh[i].own.size() && parts.size() != s_trimSaid && s_trimLines < 20) {
                    s_trimSaid = parts.size();
                    ++s_trimLines;
                    REX::INFO("hand HUD: {}'s {} parts leave out the other pieces' elements they take in: {} parts", s.hudPieces[i].name, fresh[i].own.size(), parts.size());
                }
                fresh[i].parts = std::move(parts);
                if (fresh[i].parts.empty()) fresh[i].pixels = {};   // all of it another piece's: nothing cut, nothing drawn
            }
            // [HandHud] bLeaveOutOthers: each piece without the other pieces' elements its box takes in, but where its own are too.
            if (s.handHudLeaveOutOthers) {
                for (std::size_t i = 0; i < fresh.size(); ++i) {
                    const auto& on = s.hudPieces[i].on;
                    if (Empty(fresh[i].pixels) || on == "hide" || on == "overlay" || s.hudPieces[i].rest) continue;
                    std::vector<Rect> others;
                    for (std::size_t j = 0; j < fresh.size(); ++j) {
                        if (j == i || Empty(fresh[j].pixels) || s.hudPieces[j].on == "overlay") continue;
                        others.insert(others.end(), fresh[j].own.begin(), fresh[j].own.end());
                    }
                    fresh[i].parts = PartsLeftOut(fresh[i].pixels, fresh[i].own, others);
                }
            }
            // Each piece's place, the first time it's found, and again as its size changes (the workshop's hints were found 42 units
            // wide as workshop mode opened, and later showed only ") EX": the user's F10 of 18 Nov 18:28:58), ten lines a piece.
            static std::vector<char> s_logged;
            static std::vector<Rect> s_sizeSaid;
            static std::vector<int> s_sizeLines;
            static std::vector<std::size_t> s_partsSaid;
            static int s_partsLines = 0;
            s_logged.resize(fresh.size());
            s_sizeSaid.resize(fresh.size());
            s_sizeLines.resize(fresh.size());
            s_partsSaid.resize(fresh.size(), 1);
            std::scoped_lock l(g_mutex);
            g_pieces.resize(fresh.size());
            for (std::size_t i = 0; i < fresh.size(); ++i) {
                g_pieces[i].stage = fresh[i].stage;
                g_pieces[i].pixels = fresh[i].pixels;
                g_pieces[i].parts = fresh[i].parts;
                g_pieces[i].fullW = fresh[i].fullW;
                g_pieces[i].shiftX = fresh[i].shiftX;
                g_pieces[i].shiftY = fresh[i].shiftY;
                // [HandHud] bLog: each piece's parts, as they change, 80 lines.
                if (s.handHudLog) {
                    static std::vector<std::string> s_partsText;
                    static int s_partsTextLines = 0;
                    s_partsText.resize(fresh.size());
                    std::string text;
                    for (const auto& r : fresh[i].parts) text += std::format(" ({:.0f} {:.0f} {:.0f} {:.0f})", r.x, r.y, r.w, r.h);
                    std::string own;
                    for (const auto& r : fresh[i].own) own += std::format(" ({:.0f} {:.0f} {:.0f} {:.0f})", r.x, r.y, r.w, r.h);
                    if (text + own != s_partsText[i] && s_partsTextLines < 80) {
                        ++s_partsTextLines;
                        s_partsText[i] = text + own;
                        REX::INFO("hand HUD: {}'s parts in the layer:{}; its elements' boxes:{} ([HandHud] bLog)", s.hudPieces[i].name,
                            text.empty() ? std::string{ " the whole box" } : text, own.empty() ? std::string{ " none" } : own);
                    }
                }
                const std::size_t parts = std::max<std::size_t>(fresh[i].parts.size(), 1);
                if (parts != s_partsSaid[i] && !Empty(fresh[i].pixels) && s_partsLines < 40 && !s.hudPieces[i].rest) {
                    ++s_partsLines;
                    s_partsSaid[i] = parts;
                    REX::INFO("hand HUD: {} at ({:.0f} {:.0f} {:.0f} {:.0f}) {} ([HandHud] bLeaveOutOthers)", s.hudPieces[i].name, fresh[i].pixels.x, fresh[i].pixels.y,
                        fresh[i].pixels.w, fresh[i].pixels.h, parts > 1 ? std::format("leaves out the other pieces' elements it takes in: drawn as {} parts", parts) : std::string("takes in no other piece's elements now"));
                }
                const bool resized = s_logged[i] && !Empty(fresh[i].pixels) && s_sizeLines[i] < 10 &&
                                     (std::abs(fresh[i].pixels.w - s_sizeSaid[i].w) > 8 || std::abs(fresh[i].pixels.h - s_sizeSaid[i].h) > 8);
                if ((!s_logged[i] || resized) && !Empty(fresh[i].pixels)) {
                    if (resized) ++s_sizeLines[i];
                    s_logged[i] = 1;
                    s_sizeSaid[i] = fresh[i].pixels;
                    REX::INFO("hand HUD: {} is at ({:.0f} {:.0f} {:.0f} {:.0f}) in the layer, from {}, on {}", s.hudPieces[i].name, fresh[i].pixels.x, fresh[i].pixels.y, fresh[i].pixels.w, fresh[i].pixels.h,
                        s.hudPieces[i].menu, s.hudPieces[i].on);
                }
            }
        }


        void DumpTree(GV& a_obj, GV& a_root, int a_depth, int a_maxDepth, const std::string& a_path, const std::string& a_tag)
        {
            GV count;
            const std::int32_t children = a_obj.GetMember("numChildren", &count) ? static_cast<std::int32_t>(Num(count)) : 0;
            for (std::int32_t i = 0; i < children; ++i) {
                GV child, index(i);
                if (!a_obj.Invoke("getChildAt", &child, &index, 1) || child.IsUndefined()) continue;
                GV name, visible, alpha, rect, x, y, w, h;
                child.GetMember("name", &name);
                child.GetMember("visible", &visible);
                child.GetMember("alpha", &alpha);
                const std::string nameText = name.IsString() ? name.GetString() : "?";
                float bx = 0, by = 0, bw = 0, bh = 0;
                if (child.Invoke("getBounds", &rect, &a_root, 1) && rect.IsObject()) {
                    rect.GetMember("x", &x); rect.GetMember("y", &y); rect.GetMember("width", &w); rect.GetMember("height", &h);
                    bx = static_cast<float>(Num(x)); by = static_cast<float>(Num(y)); bw = static_cast<float>(Num(w)); bh = static_cast<float>(Num(h));
                }
                // Its class, as AS3's toString gives it ("[object HUDMeter]"), and a text field's text.
                GV what, text;
                const std::string kind = child.Invoke("toString", &what) && what.IsString() ? what.GetString() : "?";
                const std::string said = child.GetMember("text", &text) && text.IsString() ? std::string(" text '") + text.GetString() + "'" : "";
                REX::INFO("{}: {}{}.{} bounds ({:.0f} {:.0f} {:.0f} {:.0f}) visible {} alpha {:.2f} {}{}", a_tag, std::string(static_cast<std::size_t>(a_depth) * 2, ' '), a_path, nameText, bx, by, bw, bh,
                    visible.IsBoolean() && visible.GetBoolean(), Num(alpha), kind, said);
                if (a_depth < a_maxDepth) DumpTree(child, a_root, a_depth + 1, a_maxDepth, a_path + "." + nameText, a_tag);
            }
        }
    }

    // [UI] bHideCrosshairElement: on the UI thread, each frame. With bHideCrosshair the game's pref keeps the HUD's crosshair off, but in
    // power armor the game shows it anyway: every HUD dump of a run in armor had HUDCrosshair_mc visible at alpha 1 with the pref off
    // (phc0, 8 of 8), against visible false in every other run with it off (about 140). The hand HUD's crosshair piece cuts it from the
    // overlay at each reading, and the user saw it for a moment as power armor's tutorial showed (the play test of 27 November), when the
    // HUD moved between readings. So its picture, CrosshairBase_mc, is faded out: the game fades and shows HUDCrosshair_mc itself, by its
    // alpha and visible, and not the child. Logged once each time the game shows the element, with the menus open then.
    void HideCrosshairElement()
    {
        const auto& s = GetSettings();
        const bool want = s.hideCrosshair && s.hideCrosshairElement;
        static bool s_faded = false, s_shownWas = false;
        if (!want && !s_faded) return;
        Movies movies;
        auto* hud = movies.Of("HUDMenu").movie;
        GV element, picture, alpha;
        if (!hud || !hud->GetVariable(&element, "root.CenterGroup_mc.HUDCrosshair_mc") || !element.IsObject() || !element.GetMember("CrosshairBase_mc", &picture) ||
            !picture.IsObject())
            return;
        if (!want) {
            picture.SetMember("alpha", GV(1.0));
            s_faded = false;
            REX::INFO("crosshair: its picture shown again ([UI] bHideCrosshairElement off)");
            return;
        }
        if (picture.GetMember("alpha", &alpha) && Num(alpha) > 0) {
            picture.SetMember("alpha", GV(0.0));
            static int s_again = 0;
            if (!s_faded) REX::INFO("crosshair: its picture faded out ([UI] bHideCrosshairElement)");
            else if (s_again < 10 && ++s_again)
                REX::INFO("crosshair: its picture was faded in again by something else, alpha {:.2f}: out again{}", Num(alpha), s_again == 10 ? " (said 10 times, no more)" : "");
            s_faded = true;
        }
        GV visible, shownAlpha;
        const bool shown = element.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean() && element.GetMember("alpha", &shownAlpha) &&
            Num(shownAlpha) > 0;
        if (shown != s_shownWas) {
            s_shownWas = shown;
            static int s_said = 0;
            if (s_said < 40) {
                ++s_said;
                std::string open;
                if (auto* ui = RE::UI::GetSingleton())
                    for (const auto& entry : ui->menuStack)
                        if (entry) open += std::format(" {}", entry->menuName.c_str());
                REX::INFO("crosshair: the game {} its crosshair{}; its picture stays faded out; menus:{}", shown ? "shows" : "hides",
                    shown ? std::format(" (alpha {:.2f})", Num(shownAlpha)) : std::string(), open);
            }
        }
    }

    // [UI] sHideHudElements: elements of the HUD movie faded out, on the UI thread each time the crosshair's picture is (each frame with
    // the hand HUD's Rest piece). FallUI's HUD shows a torch while the Pip-Boy light's on, RightMeters_mc.FlashLightWidget_mc (in its
    // HUDMenu.swf), which no piece takes, so it was on the body's HUD with the rest: "remove the torch icon from the body HUD, it's
    // obvious when it's on" (the user's play test of 27 November). One the movie doesn't have, as with the game's own HUD, is passed over.
    // Its visible is set false as well. FallUI fades the torch in and shows it again in the HUD's own advance, after this runs as a UI
    // task: it was drawn dimmed but there (tor1's still, green 63-94 against the ground's 53; the user's play test of 3 December, F10
    // 12:35:55: "still there but right on the edge of the view"), and with visible set false too (tor2: 90 two seconds after the light
    // came on). So it's done again after the HUD's advance ([Prompts] bFixAfterAdvance's hook), the movie captured again. True if it
    // wrote anything.
    bool HideListedIn(Scaleform::GFx::Movie* a_hud)
    {
        const auto& s = GetSettings();
        if (s.hideHudElements.empty() || !a_hud) return false;
        auto* const hud = a_hud;
        bool wrote = false;
        static std::vector<std::string> s_said;
        for (const auto& path : s.hideHudElements) {
            GV element, alpha, visible;
            if (!hud->GetVariable(&element, ("root." + path).c_str()) || !element.IsObject()) continue;
            const bool lit = element.GetMember("alpha", &alpha) && Num(alpha) > 0;
            const bool shown = element.GetMember("visible", &visible) && visible.IsBoolean() && visible.GetBoolean();
            if (!lit && !shown) continue;
            if (lit) element.SetMember("alpha", GV(0.0));
            if (shown) element.SetMember("visible", GV(false));
            wrote = true;
            if (s_said.size() < 20 && std::ranges::find(s_said, path) == s_said.end()) {
                s_said.push_back(path);
                REX::INFO("hud: '{}' hidden, its alpha was {:.2f}, visible {} ([UI] sHideHudElements)", path, Num(alpha), shown);
            }
        }
        return wrote;
    }

    void HideListedElements()
    {
        Movies movies;
        HideListedIn(movies.Of("HUDMenu").movie);
    }

    void HideElements()
    {
        HideCrosshairElement();
        HideListedElements();
    }

    bool ElementShowing(const std::string& a_menu, const std::string& a_element)
    {
        Movies movies;
        auto* movie = movies.Of(a_menu).movie;
        return movie && Showing(movie, a_element);
    }

    bool ReadRollover(Rollover& a_out)
    {
        static const std::string widget = "CenterGroup_mc.RolloverWidget_mc";
        Movies movies;
        auto* movie = movies.Of("HUDMenu").movie;
        GV w;
        if (!movie || !Find(movie, widget, w)) return false;
        a_out.shows = Showing(movie, widget);
        a_out.loot = Showing(movie, "CenterGroup_mc.QuickContainerWidget_mc");
        const auto text = [](GV& a_obj, const char* a_member, std::string& a_to) {
            GV v;
            if (a_obj.GetMember(a_member, &v) && v.IsString() && v.GetString()) a_to = v.GetString();
        };
        const auto button = [&](GV& a_widget, const char* a_name, bool& a_visible, std::string& a_text) {
            GV b, v;
            if (!a_widget.GetMember(a_name, &b) || !b.IsObject()) return;
            a_visible = b.GetMember("ButtonVisible", &v) && v.IsBoolean() && v.GetBoolean();
            text(b, "ButtonText", a_text);
        };
        GV name;
        if (w.GetMember("RolloverName_tf", &name) && name.IsDisplayObject()) text(name, "text", a_out.name);
        // [Activate] bCardWarnColour: the colour the game gives the name, the widget's colour transform times the name's own.
        const auto multipliers = [](GV& a_obj, float (&a_to)[3]) {
            GV t, c, v;
            if (!a_obj.GetMember("transform", &t) || !t.IsObject() || !t.GetMember("colorTransform", &c) || !c.IsObject()) return false;
            const char* names[3]{ "redMultiplier", "greenMultiplier", "blueMultiplier" };
            for (int i = 0; i < 3; ++i) {
                if (!c.GetMember(names[i], &v) || !v.IsNumber()) return false;
                a_to[i] = static_cast<float>(v.GetNumber());
            }
            return true;
        };
        if (float own[3]{ 1, 1, 1 }; GetSettings().pickCardWarnColour && name.IsDisplayObject() && multipliers(name, own)) {
            float outer[3]{ 1, 1, 1 };
            multipliers(w, outer);
            // FallUI puts its colour on the widget or on the name itself (rwc1): warned when the two together aren't the HUD's colour.
            const float* hud = panel::HudShows();
            for (int i = 0; i < 3; ++i) a_out.tint[i] = std::clamp(own[i] * outer[i], 0.0f, 1.0f);
            a_out.warned = std::fabs(a_out.tint[0] - hud[0]) > 0.12f || std::fabs(a_out.tint[1] - hud[1]) > 0.12f || std::fabs(a_out.tint[2] - hud[2]) > 0.12f;
        }
        button(w, "ActivateButton", a_out.activate, a_out.activateText);
        button(w, "PlayHolotapeButton", a_out.play, a_out.playText);
        // [Activate] bCardBenches: the loot list's buttons, a workbench's Craft and Transfer.
        if (GV q; a_out.loot && Find(movie, "CenterGroup_mc.QuickContainerWidget_mc", q)) {
            button(q, "AButton", a_out.lootA, a_out.lootAText);
            button(q, "XButton", a_out.lootX, a_out.lootXText);
        }
        // [Debug] bLogRolloverColours (dev): what colours the HUD's rollover has as it changes, to learn how the game shows a prompt red.
        if (static std::string s_was; GetSettings().logRolloverColours && a_out.name + "|" + a_out.activateText != s_was) {
            s_was = a_out.name + "|" + a_out.activateText;
            const auto num = [](GV& a_obj, const char* a_member) { GV v; return a_obj.GetMember(a_member, &v) && v.IsNumber() ? std::format("{}", v.GetNumber()) : std::string("-"); };
            const auto str = [](GV& a_obj, const char* a_member) { GV v; return a_obj.GetMember(a_member, &v) && v.IsString() && v.GetString() ? std::string(v.GetString()) : std::string("-"); };
            const auto ct = [&](GV& a_obj) {
                GV t, c;
                if (!a_obj.GetMember("transform", &t) || !t.IsObject() || !t.GetMember("colorTransform", &c) || !c.IsObject()) return std::string("-");
                return std::format("x({} {} {}) +({} {} {})", num(c, "redMultiplier"), num(c, "greenMultiplier"), num(c, "blueMultiplier"), num(c, "redOffset"),
                    num(c, "greenOffset"), num(c, "blueOffset"));
            };
            std::string out = std::format("hand HUD: rollover '{}' '{}': widget {}", a_out.name, a_out.activateText, ct(w));
            if (GV n; w.GetMember("RolloverName_tf", &n) && n.IsDisplayObject())
                out += std::format("; name textColor {} {} html '{}'", num(n, "textColor"), ct(n), str(n, "htmlText"));
            if (GV bar; w.GetMember("ButtonHintBar_mc", &bar) && bar.IsDisplayObject()) {
                out += std::format("; bar {}", ct(bar));
                GV count;
                const int children = bar.GetMember("numChildren", &count) && count.IsNumber() ? static_cast<int>(count.GetNumber()) : 0;
                for (int i = 0; i < children && i < 6; ++i) {
                    GV child, arg(static_cast<double>(i));
                    if (!bar.Invoke("getChildAt", &child, &arg, 1) || !child.IsDisplayObject()) continue;
                    out += std::format("; child {} {}", i, ct(child));
                    if (GV tf; child.GetMember("textField_tf", &tf) && tf.IsDisplayObject())
                        out += std::format(" text '{}' textColor {} {} html '{}'", str(tf, "text"), num(tf, "textColor"), ct(tf), str(tf, "htmlText"));
                }
            }
            REX::INFO("{} ([Debug] bLogRolloverColours)", out);
        }
        return true;
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.handHudEnabled || s.hudPieces.empty()) {
            // [UI] bHideCrosshairElement and sHideHudElements with no hand HUD: their own task.
            static std::atomic<bool> s_crossAsked{ false };
            if (((s.hideCrosshair && s.hideCrosshairElement) || !s.hideHudElements.empty()) && !s_crossAsked.exchange(true)) {
                auto* task = F4SE::GetTaskInterface();
                if (task) task->AddUITask([] { HideElements(); s_crossAsked = false; });
                else s_crossAsked = false;
            }
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (AnyEnemyPiece()) FindEnemy();
        if (g_asked.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { g_asked = false; return; }
        // [VATS] bFloatChance: the part boxes move with the view each frame, so while VATS is up the pieces are read each frame.
        const bool everyFrame = s.vatsFloatChance && vats::MenuUp();
        if (now >= g_nextAsk || everyFrame) {
            g_nextAsk = now + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(std::max(s.handHudRefresh, 0.02f)));
            task->AddUITask([] { HideElements(); ReadBounds(); g_asked = false; });
            return;
        }
        // Between readings, only what can start or stop a piece cutting is looked at: sShownBy, a piece's menus, a covering menu.
        const bool anyChange = std::ranges::any_of(s.hudPieces, [](const auto& a_piece) { return !a_piece.shownBy.empty() || !a_piece.withMenu.empty() || !IsHud(a_piece.menu) || a_piece.rest; });
        const bool anyHideWith = std::ranges::any_of(s.hudPieces, [](const auto& a_piece) { return !a_piece.hideWith.empty(); });
        if (!anyChange && !anyHideWith && s.handHudCovering.empty() && s.handHudHideWithMenus.empty() && !s.bookNoteOnUi) {
            if ((s.hideCrosshair && s.hideCrosshairElement) || !s.hideHudElements.empty()) task->AddUITask([] { HideElements(); g_asked = false; });
            else g_asked = false;
            return;
        }
        task->AddUITask([] {
            HideElements();
            if (ShownByChanged()) {
                static int s_said = 0;
                if (s_said++ < 10) REX::INFO("hand HUD: a piece's sShownBy or menus, or a covering menu, changed; reading now");
                ReadBounds();
            }
            g_asked = false;
        });
    }

    // [VATS] bLog: how many pixels of a_box in a_tex have alpha over 16 of 255; -1 when the format isn't 8 bits a channel.
    static long Lit(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, const D3D11_BOX& a_box)
    {
        D3D11_TEXTURE2D_DESC td{};
        a_tex->GetDesc(&td);
        const bool eight = td.Format == DXGI_FORMAT_R8G8B8A8_UNORM || td.Format == DXGI_FORMAT_B8G8R8A8_UNORM || td.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
                           td.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || td.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS || td.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS;
        if (!eight) {
            static bool s_said = false;
            if (!s_said) { s_said = true; REX::INFO("hand HUD: format {} isn't read back here", static_cast<int>(td.Format)); }
            return -1;
        }
        D3D11_TEXTURE2D_DESC sd{};
        sd.Width = a_box.right - a_box.left; sd.Height = a_box.bottom - a_box.top; sd.MipLevels = 1; sd.ArraySize = 1; sd.Format = td.Format;
        sd.SampleDesc.Count = 1; sd.Usage = D3D11_USAGE_STAGING; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Texture2D* staging = nullptr;
        if (td.SampleDesc.Count != 1 || FAILED(a_device->CreateTexture2D(&sd, nullptr, &staging))) return -1;
        a_ctx->CopySubresourceRegion(staging, 0, 0, 0, 0, a_tex, 0, &a_box);
        long lit = 0;
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
            for (UINT y = 0; y < sd.Height; ++y) {
                const auto* row = static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch;
                for (UINT x = 0; x < sd.Width; ++x) lit += row[x * 4 + 3] > 16 ? 1 : 0;
            }
            a_ctx->Unmap(staging, 0);
        }
        staging->Release();
        return lit;
    }

    void TakePieces(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_layer)
    {
        const auto& s = GetSettings();
        if (!s.handHudEnabled || !a_ctx || !a_device || !a_layer) return;
        std::scoped_lock l(g_mutex);
        if (g_pieces.empty()) return;
        D3D11_TEXTURE2D_DESC ld{}, pd{};
        a_layer->GetDesc(&ld);
        if (g_piecesTex) {
            g_piecesTex->GetDesc(&pd);
            if (pd.Width != ld.Width || pd.Height != ld.Height || pd.Format != ld.Format) { g_piecesTex->Release(); g_piecesTex = nullptr; }
        }
        if (!g_piecesTex) {
            auto d = ld;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            d.CPUAccessFlags = 0;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.MiscFlags = 0;
            if (FAILED(a_device->CreateTexture2D(&d, nullptr, &g_piecesTex))) { REX::WARN("hand HUD: can't make the pieces' texture"); return; }
        }
        if (g_rtvOf != a_layer) {
            if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
            if (FAILED(a_device->CreateRenderTargetView(a_layer, nullptr, &g_rtv))) { REX::WARN("hand HUD: can't clear the layer's pieces"); g_rtv = nullptr; }
            g_rtvOf = a_layer;
        }
        if (!g_ctx1 && FAILED(a_ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&g_ctx1)))) { g_ctx1 = nullptr; REX::WARN("hand HUD: no ClearView: the pieces stay on the overlay too"); }
        std::vector<D3D11_RECT> holes;
        holes.reserve(g_pieces.size());
        for (std::size_t i = 0; i < g_pieces.size() && i < s.hudPieces.size(); ++i) {
            if (s.hudPieces[i].on == "overlay" || Empty(g_pieces[i].pixels)) continue;
            // sElements=*: each part on its own, so what's between them stays on the overlay (the quest markers, the other menus).
            const bool byPart = s.hudPieces[i].rest;
            for (std::size_t p = 0; p < (byPart ? g_pieces[i].parts.size() : 1); ++p) {
                const auto& r = byPart ? g_pieces[i].parts[p] : g_pieces[i].pixels;
                if (Empty(r)) continue;
                const LONG x0 = static_cast<LONG>(std::floor(r.x)), y0 = static_cast<LONG>(std::floor(r.y));
                const LONG x1 = std::min(static_cast<LONG>(std::ceil(r.x + r.w)), static_cast<LONG>(ld.Width)), y1 = std::min(static_cast<LONG>(std::ceil(r.y + r.h)), static_cast<LONG>(ld.Height));
                if (x1 <= x0 || y1 <= y0) continue;
                if (s.hudPieces[i].on != "hide") {
                    const D3D11_BOX box{ static_cast<UINT>(x0), static_cast<UINT>(y0), 0, static_cast<UINT>(x1), static_cast<UINT>(y1), 1 };
                    a_ctx->CopySubresourceRegion(g_piecesTex, 0, static_cast<UINT>(x0), static_cast<UINT>(y0), 0, a_layer, 0, &box);
                    // [VATS] bLog: once a second, how much of the VATS piece's cut has anything in it (alpha over 16 of 255, 8-bit layers).
                    static std::chrono::steady_clock::time_point s_checked{};
                    const auto now = std::chrono::steady_clock::now();
                    if (s.vatsLog && s.hudPieces[i].on == "vats" && now - s_checked > std::chrono::seconds(1)) {
                        s_checked = now;
                        const auto lit = Lit(a_ctx, a_device, a_layer, box);
                        if (lit >= 0) REX::INFO("hand HUD: {}'s cut ({} {} {} {}): {} of {} pixels with something in them", s.hudPieces[i].name, x0, y0, x1 - x0, y1 - y0, lit, (x1 - x0) * (y1 - y0));
                    }
                }
                holes.push_back({ x0, y0, x1, y1 });
            }
        }
        if (g_ctx1 && g_rtv && !holes.empty()) {
            const float none[4]{ 0, 0, 0, 0 };
            g_ctx1->ClearView(g_rtv, none, holes.data(), static_cast<UINT>(holes.size()));
        }
        g_piecesShown = blit::WithMips(a_ctx, g_piecesTex, g_piecesMips);
        g_cut = true;
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        const auto& s = GetSettings();
        auto* hs = GetHeadset();
        if (!s.handHudEnabled || !hs || !a_ctx || !a_eye || !g_piecesShown || !g_cut || !a_frame.head.valid) return;
        const auto& e = hs->Eye(a_eyeIndex);
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        const auto now = std::chrono::steady_clock::now();
        const float dt = a_eyeIndex == 0 && g_lastDraw.time_since_epoch().count() ? std::chrono::duration<float>(now - g_lastDraw).count() : 0.0f;
        if (a_eyeIndex == 0) g_lastDraw = now;
        // [HandHud] bOneBodyYaw: the body's heading for sOn=body pieces, one for them all, stepped each frame the pieces are drawn, whether a
        // body piece shows or not.
        // Each piece's own, stepped only while it showed, set the level-up's prompt ahead of the head as it came up and the notices where
        // the body had been when they last showed, so the two crossed till the head's turn passed the deadzone (the user's play test of
        // 27 November, F10 11:01:43).
        static float s_bodyYaw = 0;
        static bool  s_bodyYawSet = false;
        if (s.handHudOneBodyYaw && a_eyeIndex == 0) {
            const auto f = math::Mul(headRot, math::Vec3{ 0, 0, -1 });
            if (std::abs(f.x) + std::abs(f.z) > 1e-4f) {
                const float headYaw = std::atan2(f.x, -f.z);
                s_bodyYaw = s_bodyYawSet ? body::StepHeading(s_bodyYaw, headYaw, math::Rad(s.bodyYawDeadzoneDegrees), math::Rad(s.bodyYawDegreesPerSecond), dt) : headYaw;
                s_bodyYawSet = true;
            }
        }
        // sOn=lag: one level heading for those pieces, turned as [Subtitles] bOwn's panel is: still while the head is within fLagMinDegrees
        // of it, then catching up (fLagAcceleration, up to fLagMaxSpeed), never more than fLagMaxDegrees behind. So a notice comes back ahead
        // of the eyes once the head stops, where sOn=body's stays till a turn passes the body's deadzone (the user's F10 of 30 November,
        // 22:19:35: the notices on the body at the lens's edge). FO4VR's own notices (fvui1, 1 December) stayed where they were on turns
        // of 10 and 30 degrees and were dragged about 45 degrees behind on 60 and 120, with no return in the 2.1 s watched.
        static subtitles::Lag s_hudLag;
        if (a_eyeIndex == 0) {
            const auto f = math::Mul(headRot, math::Vec3{ 0, 0, -1 });
            if (std::abs(f.x) + std::abs(f.z) > 1e-4f)
                subtitles::StepLag(s_hudLag, std::atan2(f.x, -f.z), math::Rad(s.subtitlesLagMin), math::Rad(s.subtitlesLagMax), math::Rad(s.subtitlesLagAccel),
                    math::Rad(s.subtitlesLagSpeed), dt);
        }
        const bool cardUp = offprompt::Up(offprompt::Which::Game);
        std::scoped_lock l(g_mutex);
        for (std::size_t i = 0; i < g_pieces.size() && i < s.hudPieces.size(); ++i) {
            const auto& piece = s.hudPieces[i];
            auto& state = g_pieces[i];
            if (Empty(state.pixels) || piece.on == "hide" || piece.on == "overlay") {
                // [HandHud] fTargetSettleSeconds: a target piece's place is kept through a gap shorter than that, so the game's list closing
                // and opening again as its pick flips at the gap between two containers doesn't set it down afresh wherever the line is
                // then (the user's log of 2026-11-22: 17:14:02.681 and 17:14:17.848, each just after the list came back).
                const bool keep = piece.on == "target" && s.handHudTargetSettle > 0 && state.anchored &&
                    (!state.gone || std::chrono::duration<float>(now - state.goneSince).count() < s.handHudTargetSettle);
                if (keep && !state.gone) { state.gone = true; state.goneSince = now; }
                if (!keep) state.anchored = state.moving = state.gone = false;
                state.cardWaiting = false;
                state.awaitList = false;   // [HandHud] bTargetMovesWithRef: the old list went; the new one is set down afresh
                continue;
            }
            if (state.gone) {
                state.gone = false;
                if (s.handHudLog)   // either eye: the one that sees it back first
                    REX::INFO("hand HUD: {} back after {:.0f} ms: its place kept ([HandHud] fTargetSettleSeconds {:.2f})", piece.name,
                        std::chrono::duration<float, std::milli>(now - state.goneSince).count(), s.handHudTargetSettle);
            }
            // [Activate] bCardPrompt: the HUD's rollover is the game's prompt card's while that's up (OffPrompt.cpp).
            const bool rollover = std::ranges::any_of(piece.elements, [](const std::string& e) { return e.find("RolloverWidget_mc") != std::string::npos; });
            if (cardUp && rollover) {
                state.shown = false;
                state.fade = 0;
                state.cardWaiting = false;
                continue;
            }
            // [Activate] fCardWaitSeconds: one coming up waits for a card that may be on its way (the weapons bench's loot list hung there
            // 15 ms before its card was read: bcs1, 21:40:12.598 and .613).
            if (rollover && (s.pickCardPrompt || s.pickCardBenches) && s.pickCardWait > 0) {
                if (!state.cardWaiting && state.fade <= 0.001f) {
                    state.cardWaiting = true;
                    state.cardWaitSince = now;
                }
                if (state.cardWaiting && std::chrono::duration<float>(now - state.cardWaitSince).count() < s.pickCardWait) continue;
            }
            // [Workshop] bTwoModes: a Spawn-only piece (bInGeneralMode=0) is still cut from the overlay in General, so it's gone from both.
            if (!piece.inGeneralMode && workshop::HidesSpawnPieces()) continue;
            math::Vec3 framePos = headPos;
            math::Mat3 frameRot = headRot;
            bool there = true;
            // sOn=pick: the hand whose line the game's pick took ([Activate] bEitherHand), its sMount set for the right hand and mirrored on the left.
            const bool onPick = piece.on == "pick";
            const bool onHand = piece.on == "left" || piece.on == "right" || onPick;
            bool mirrored = s.handHudMirrored;
            float grow = 1.0f;
            if (piece.on == "vats") {
                // [VATS] bFloatChance: above the target's head, facing you, and larger the further it is, as FO4VR's VATS panel.
                math::Vec3 at, head, headTrack;
                there = vats::FloatAnchor(at, head) && hands::TrackFromWorld(at, framePos) && hands::TrackFromWorld(head, headTrack);
                if (there) {
                    frameRot = FacingFrom(framePos, headPos, true);
                    const float units = math::Length(math::Sub(headTrack, headPos)) * math::kUnitsPerMetre * s.worldScale;
                    grow = s.vatsFloatScale + std::max(0.0f, units - s.vatsFloatScaleFrom) * s.vatsFloatScalePerUnit;
                    static std::chrono::steady_clock::time_point s_said{};
                    if (s.vatsLog && a_eyeIndex == 0 && now - s_said > std::chrono::seconds(1)) {
                        s_said = now;
                        REX::INFO("hand HUD: {} hangs {:.2f} m from the eyes, the head {:.0f} units away: size x{:.2f}, {:.3f} m across ({:.0f} stage units)", piece.name,
                            math::Length(math::Sub(framePos, headPos)), units, grow, (piece.width > 0 ? piece.width : state.stage.w * (piece.metresPerUnit > 0 ? piece.metresPerUnit : s.handHudUnit)) * grow,
                            state.stage.w);
                    }
                }
            } else if (piece.on == "enemy") {
                // Above the enemy the HUD's bar is for, facing you, larger the further it is, as FO4VR's world_enemyBar. In VATS, over VATS's box.
                math::Vec3 at, head, headTrack;
                bool inVats = false;
                there = EnemyAnchor(at, head, inVats) && hands::TrackFromWorld(at, framePos) && hands::TrackFromWorld(head, headTrack);
                if (there) {
                    frameRot = FacingFrom(framePos, headPos, true);
                    const float units = math::Length(math::Sub(headTrack, headPos)) * math::kUnitsPerMetre * s.worldScale;
                    grow = s.handHudEnemyScale + std::max(0.0f, units - s.handHudEnemyScaleFrom) * s.handHudEnemyScalePerUnit;
                    if (inVats) framePos = math::Add(framePos, math::Scale(math::Column(frameRot, 1), s.handHudEnemyAboveVats * grow));
                    static std::chrono::steady_clock::time_point s_said{};
                    if (s.handHudLog && a_eyeIndex == 0 && now - s_said > std::chrono::seconds(1)) {
                        s_said = now;
                        REX::INFO("hand HUD: {} hangs {:.2f} m from the eyes, the head {:.0f} units away{}: size x{:.2f}, {:.3f} m across", piece.name,
                            math::Length(math::Sub(framePos, headPos)), units, inVats ? " (VATS's target, over its box)" : "", grow,
                            (piece.width > 0 ? piece.width : state.stage.w * (piece.metresPerUnit > 0 ? piece.metresPerUnit : s.handHudUnit)) * grow);
                    }
                }
            } else if (piece.on == "target") {
                // Beside what the pick met when it came up, facing you. It moves only when the pick goes further than fTargetMoveMetres from
                // there, as to another container, so running the pointer over one doesn't drag it about.
                if (a_eyeIndex == 0) {
                    math::Vec3 pick;
                    const float moveUnits = s.handHudTargetMove * math::kUnitsPerMetre * s.worldScale;
                    // [HandHud] bTargetMovesWithRef: the game's pick on something else than when it was hung leaves the place at once, and the
                    // piece is set down afresh where the pick is when the game's list shows again, now the new one's: from the filing cabinet
                    // to the toolbox, TOOLBOX showed on the cabinet a moment (the user's play test of 2026-11-22c, item 8). The game takes its
                    // list down 0.1 s after its pick changes and brings the new one up 0.3 s later (tmw0: the pick on 0021849F at 7.28 s, the
                    // list gone 7.39, up 7.68), so moved at once the old list showed at the new one a moment (tmw3); this waits for it. A list
                    // that stays up past fTargetNewListSeconds is still the game's: set down where the pick is then (tmw4 had one at 0.43 s,
                    // hidden 0.5 s with the list up). The settle is still for the pick's point alone moving off, as through a gap.
                    // Only past 5 cm: at the gap between two lockers the game's pick flips between them every few milliseconds with the
                    // point where it was, and 131 of the 132 moves it made at once in a sweep (tmw1) were under 2 units. The reference it hung
                    // by stays the one it was hung by meanwhile, so the move on past the gap counts.
                    const std::uint32_t ref = s.handHudTargetMovesWithRef ? hands::PickRef() : 0u;
                    const bool havePick = hands::PickPoint(pick);
                    const float off = state.anchored && havePick ? math::Length(math::Sub(pick, state.anchor)) : 0.0f;
                    const bool otherRef = state.anchored && havePick && ref != 0 && ref != state.anchorRef;
                    const bool newRef = otherRef && off > 0.05f * math::kUnitsPerMetre * s.worldScale;
                    if (newRef) {
                        if (s.handHudLog)
                            REX::INFO("hand HUD: {} leaves its place: the game's pick is on another reference ({:08X} to {:08X}), {:.0f} units off; set down "
                                      "afresh as the game's list shows again ([HandHud] bTargetMovesWithRef)", piece.name, state.anchorRef, ref, off);
                        state.awaitList = true;
                        state.awaitSince = now;
                        state.anchored = false;
                        state.moving = false;
                    }
                    if (state.awaitList && std::chrono::duration<float>(now - state.awaitSince).count() >= s.handHudTargetNewList) {
                        state.awaitList = false;
                        if (s.handHudLog) REX::INFO("hand HUD: {} set down where the pick is: the game's list stayed up {:.2f} s, so it's that one's ([HandHud] fTargetNewListSeconds)", piece.name, s.handHudTargetNewList);
                    }
                    bool move = havePick && !state.awaitList && (!state.anchored || off > moveUnits);
                    // [HandHud] fTargetSettleSeconds: a move waits till the pick has stayed by its new point that long. Swept over the test
                    // cell's lockers, the list hung 3.5 m off for 55 ms and came back (the user's log of 2026-11-22, 17:14:02.626 and .681;
                    // play test item 4: "it looks like it's drawing something briefly when I sweep"), likely the line through a gap.
                    if (move && state.anchored && s.handHudTargetSettle > 0) {
                        if (!state.moving || math::Length(math::Sub(pick, state.moveTo)) > moveUnits) {
                            state.moving = true;
                            state.moveTo = pick;
                            state.moveSince = now;
                        }
                        move = std::chrono::duration<float>(now - state.moveSince).count() >= s.handHudTargetSettle;
                    } else if (!move) {
                        if (state.moving && s.handHudLog)
                            REX::INFO("hand HUD: {} stays: the pick went {:.0f} units off for less than [HandHud] fTargetSettleSeconds {:.2f}", piece.name,
                                math::Length(math::Sub(state.moveTo, state.anchor)), s.handHudTargetSettle);
                        state.moving = false;
                    }
                    if (move) {
                        state.moving = false;
                        state.anchor = pick;
                        state.anchored = true;
                        state.anchorRef = ref;
                        math::Vec3 track;
                        const bool known = hands::TrackFromWorld(pick, track);
                        static int s_said = 0;
                        if (s_said++ < 20 || s.handHudLog) REX::INFO("hand HUD: {} hangs from ({:.1f} {:.1f} {:.1f}) in the world, ({:.2f} {:.2f} {:.2f}) m in the room{}; the head at ({:.2f} {:.2f} {:.2f})",
                            piece.name, pick.x, pick.y, pick.z, track.x, track.y, track.z, known ? "" : " (not yet known)", headPos.x, headPos.y, headPos.z);
                    }
                }
                there = state.anchored && hands::TrackFromWorld(state.anchor, framePos);
                if (there) frameRot = FacingFrom(framePos, headPos, s.handHudTargetTilt);
            } else if (piece.on == "body" || piece.on == "lag") {
                // Ahead of the body, not the head: at the eyes, upright, turned as the body turns, which follows the head only past
                // [Body] fYawDeadzoneDegrees, no faster than fYawDegreesPerSecond. So a look to it doesn't carry it off, as on the panel
                // (the user's play test: FallUI's feed and the tutorial line were locked to the headset, and couldn't be read).
                // sOn=lag: the same, turned by the lagged heading above instead.
                const auto f = math::Mul(headRot, math::Vec3{ 0, 0, -1 });
                if (piece.on == "lag") {
                    there = s_hudLag.set;
                    state.bodyYaw = s_hudLag.yaw;
                    state.bodyYawSet = s_hudLag.set;
                } else if (s.handHudOneBodyYaw && s_bodyYawSet) {
                    state.bodyYaw = s_bodyYaw;
                    state.bodyYawSet = true;
                } else if (std::abs(f.x) + std::abs(f.z) > 1e-4f) {
                    const float headYaw = std::atan2(f.x, -f.z);   // forward is (sin a, 0, -cos a)
                    if (a_eyeIndex == 0 || !state.bodyYawSet) {
                        state.bodyYaw = state.bodyYawSet ? body::StepHeading(state.bodyYaw, headYaw, math::Rad(s.bodyYawDeadzoneDegrees), math::Rad(s.bodyYawDegreesPerSecond), dt) : headYaw;
                        state.bodyYawSet = true;
                    }
                }
                const float c = std::cos(state.bodyYaw), sn = std::sin(state.bodyYaw);
                frameRot = math::Mat3{};
                frameRot.m[0][0] = c;  frameRot.m[2][0] = sn;   // right
                frameRot.m[1][1] = 1;                           // up
                frameRot.m[0][2] = -sn; frameRot.m[2][2] = c;   // back
            } else if (onHand) {
                int side = piece.on == "right" ? 1 : 0;
                if (onPick) {
                    const int pick = hands::PickHand();
                    side = pick >= 0 ? pick : std::clamp(s.gunHand, 0, 1);
                    mirrored = side == 0;
                }
                const auto& hand = a_frame.hand[onPick ? side : (s.handHudMirrored ? 1 - side : side)];   // left-handed with [HandHud] bHandsSwap: the other hand
                there = hand.tracked && hand.pose.valid;
                framePos = PosOf(hand.pose);
                frameRot = MatOf(hand.pose);
            }
            if (!there) { state.shown = false; state.fade = 0; continue; }
            const float unit = piece.metresPerUnit > 0 ? piece.metresPerUnit : s.handHudUnit;
            // bCutsWhenCovered's shown box: at the whole piece's scale, so an fWidth is the whole box's.
            const float perUnit = piece.width > 0 && state.fullW > 0 ? piece.width / state.fullW : unit;
            // a_beside: how many times further the mount's sideways and upward steps go, so a target piece grown by fTargetMinDegrees
            // stays beside what it's for rather than over it.
            const auto poseAt = [&](float a_grow, float a_beside) {
                const float width = (piece.width > 0 && state.fullW <= 0 ? piece.width : state.stage.w * perUnit) * a_grow;
                const float height = state.stage.w > 0 ? width * state.stage.h / state.stage.w : 0;
                Mount mount{ piece.mount[0] * a_beside, piece.mount[1] * a_beside, piece.mount[2], piece.mount[3], piece.mount[4], piece.mount[5] };
                if (onHand && mirrored) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }   // as SideLogic.h's MirrorMount
                auto p = PieceOn(framePos, frameRot, mount, width, height);
                if (state.fullW > 0)
                    p.centre = math::Add(p.centre, math::Add(math::Scale(p.right, state.shiftX * perUnit * a_grow), math::Scale(p.up, -state.shiftY * perUnit * a_grow)));
                // A target piece brought towards you stops at fTargetNearestMetres, when the thing is close already.
                if (piece.on == "target" && s.handHudTargetNearest > 0) {
                    const auto out = math::Sub(p.centre, headPos);
                    const float away = math::Length(out);
                    if (away > 1e-4f && away < s.handHudTargetNearest) p.centre = math::Add(headPos, math::Scale(out, s.handHudTargetNearest / away));
                }
                return p;
            };
            auto pose = poseAt(grow, 1.0f);
            // [HandHud] bFaceEyes: a piece ahead of the body turned to face the eyes (HandHudLogic.h).
            if (s.handHudFaceEyes && (piece.on == "body" || piece.on == "lag")) TurnToFace(pose, headPos);
            // [HandHud] fTargetMinDegrees: a target piece far off grows till it's that wide as the eyes see it, as FO4VR's dynamic scale
            // grows its world-placed bars with distance (its loot list rides on the hand instead, so is always near).
            if (piece.on == "target" && s.handHudTargetMinDegrees > 0) {
                const float more = ui::GrowToDegrees(pose.width, math::Length(math::Sub(pose.centre, headPos)), s.handHudTargetMinDegrees);
                if (more > 1.0f) pose = poseAt(grow * more, more);
                if (a_eyeIndex == 0) {
                    static float s_said = -1.0f;
                    if (std::abs(more - s_said) > 0.1f) {
                        s_said = more;
                        REX::INFO("hand HUD: {} {:.2f} m from the eyes, {:.3f} m across, {:.1f} degrees: grown x{:.2f} ([HandHud] fTargetMinDegrees {:.1f})", piece.name,
                            math::Length(math::Sub(pose.centre, headPos)), pose.width, math::Deg(2.0f * std::atan(pose.width * 0.5f / std::max(math::Length(math::Sub(pose.centre, headPos)), 1e-3f))),
                            more, s.handHudTargetMinDegrees);
                    }
                }
            }
            if (a_eyeIndex == 0) {
                bool show = true;
                if (onHand && s.handHudGlance) {
                    const auto toEye = math::Sub(headPos, pose.centre);
                    const auto normal = math::Cross(pose.right, pose.up);
                    show = WithinCone(normal, toEye, s.handHudGlanceEnter, s.handHudGlanceLeave, state.shown);
                    if (show && s.handHudLook > 0) show = WithinCone(math::Mul(headRot, math::Vec3{ 0, 0, -1 }), math::Sub(pose.centre, headPos), s.handHudLook, s.handHudLook + 10.0f, state.shown);
                }
                state.shown = show;
                state.fade = StepFade(state.fade, show, dt, onHand && s.handHudGlance ? s.handHudFade : 0.0f);
            }
            if (state.fade <= 0.001f) continue;
            math::Vec3 corners[4];
            float clip[4][4];
            ui::PanelCorners(pose, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            const float src[4]{ state.pixels.x, state.pixels.y, state.pixels.w, state.pixels.h };
            if (piece.on == "vats" && s.vatsLog && a_eyeIndex == 0) {
                static std::chrono::steady_clock::time_point s_said{};
                if (now - s_said > std::chrono::seconds(1)) {
                    s_said = now;
                    REX::INFO("hand HUD: {} in the left eye: clip ({:.2f} {:.2f} w {:.2f}) ({:.2f} {:.2f} w {:.2f}), fade {:.2f}, alpha {:.2f}, source ({:.0f} {:.0f} {:.0f} {:.0f})", piece.name,
                        clip[0][0], clip[0][1], clip[0][3], clip[2][0], clip[2][1], clip[2][3], state.fade, piece.alpha, src[0] , src[1], src[2], src[3]);
                }
            }
            // sElements=* draws by its parts always: its box is the union of parts that may have been trimmed.
            if (state.parts.size() <= 1 && !piece.rest) {
                blit::DrawQuad(a_ctx, g_piecesShown, a_eye, clip, true, false, src, state.fade * piece.alpha, true);
                continue;
            }
            // bLeaveOutOthers: each part where it sits on the piece, its corners between the piece's in clip space (the quad is flat).
            for (const auto& part : state.parts) {
                const float u0 = (part.x - src[0]) / src[2], u1 = (part.x + part.w - src[0]) / src[2];
                const float v0 = (part.y - src[1]) / src[3], v1 = (part.y + part.h - src[1]) / src[3];
                float sub[4][4];
                const auto at = [&](float a_u, float a_v, float* a_out) {
                    for (int k = 0; k < 4; ++k) {
                        const float top = clip[0][k] + (clip[1][k] - clip[0][k]) * a_u, bottom = clip[2][k] + (clip[3][k] - clip[2][k]) * a_u;
                        a_out[k] = top + (bottom - top) * a_v;
                    }
                };
                at(u0, v0, sub[0]);
                at(u1, v0, sub[1]);
                at(u0, v1, sub[2]);
                at(u1, v1, sub[3]);
                const float partSrc[4]{ part.x, part.y, part.w, part.h };
                blit::DrawQuad(a_ctx, g_piecesShown, a_eye, sub, true, false, partSrc, state.fade * piece.alpha, true);
            }
        }
    }

    void SetMovieValues()
    {
        const auto& s = GetSettings();
        static std::atomic<bool> s_pending{ false };
        if (s.movieSet.empty() || s_pending.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { s_pending = false; return; }
        task->AddUITask([] {
            static int s_said = 0;
            auto* ui = RE::UI::GetSingleton();
            for (const auto& entry : GetSettings().movieSet) {
                // "Menu|path.member=value": the path below the menu's root, its member, and true, false, a number or else a string.
                const auto bar = entry.find('|'), eq = entry.find('=');
                const auto dot = eq == std::string::npos ? std::string::npos : entry.rfind('.', eq);
                if (bar == std::string::npos || dot == std::string::npos || dot < bar) {
                    if (s_said < 20) { ++s_said; REX::WARN("debug: [Debug] sMovieSet '{}' isn't Menu|path.member=value", entry); }
                    continue;
                }
                const RE::BSFixedString name(entry.substr(0, bar));
                auto menu = menus::GetOpen(ui, name);
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                if (!movie) continue;
                const std::string path = entry.substr(bar + 1, dot - bar - 1), member = entry.substr(dot + 1, eq - dot - 1), text = entry.substr(eq + 1);
                GV at;
                if (!Find(movie, path, at)) continue;
                GV value;
                float number = 0;
                if (text == "true" || text == "false") value = GV(text == "true");
                else if (config::parseFloat(text, number)) value = GV(static_cast<double>(number));
                else value = GV(text.c_str());
                GV before;
                at.GetMember(member.c_str(), &before);
                const bool done = at.SetMember(member.c_str(), value);
                if (s_said < 20) {
                    ++s_said;
                    REX::INFO("debug: [Debug] sMovieSet {}: {} (it was type {} value {})", entry, done ? "set" : "refused", static_cast<int>(before.GetType()), Num(before));
                }
            }
            s_pending = false;
        });
    }

    void DumpMovie(const std::string& a_menu, int a_maxDepth)
    {
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        task->AddUITask([a_menu, a_maxDepth] {
            const bool hud = a_menu == "HUDMenu";
            const std::string tag = hud ? "hud movie" : "movie " + a_menu;
            auto* ui = RE::UI::GetSingleton();
            const RE::BSFixedString name(a_menu);
            auto menu = menus::GetOpen(ui, name);
            auto* movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) { REX::INFO("{}: not open", tag); return; }
            REX::INFO("{}: menu flags {:#x}, depth {}, custom renderer '{}', can be visible {}", tag, menu->menuFlags.underlying(), static_cast<int>(menu->depthPriority),
                menu->customRendererName.c_str(), menu->menuCanBeVisible);
            Scaleform::GFx::Viewport vp;
            movie->GetViewport(&vp);
            const auto vis = movie->GetVisibleFrameRect();
            GV root;
            if (!movie->GetVariable(&root, "root") || !root.IsObject()) { REX::INFO("{}: no root", tag); return; }
            GV rootCount;
            root.GetMember("numChildren", &rootCount);
            REX::INFO("{}: root type {}, numChildren type {} value {}", tag, static_cast<int>(root.GetType()), static_cast<int>(rootCount.GetType()), Num(rootCount));
            REX::INFO("{}: viewport buffer {}x{} at ({} {}) size {}x{}; visible frame ({:.0f} {:.0f}) to ({:.0f} {:.0f})", tag, vp.bufferWidth, vp.bufferHeight, vp.left, vp.top, vp.width, vp.height, vis.x1, vis.y1, vis.x2, vis.y2);
            if (hud) for (const char* path : { "root.LeftMeters_mc.HPMeter_mc.MeterBar_mc", "root.RightMeters_mc.ActionPointMeter_mc.MeterBar_mc" }) {
                GV bar, percent, last, inner;
                if (!movie->GetVariable(&bar, path)) continue;
                bar.GetMember("Percent", &percent);
                bar.GetMember("LastPercent", &last);
                REX::INFO("hud movie: {}: Percent type {} value {}, LastPercent type {} value {}", path, static_cast<int>(percent.GetType()), Num(percent), static_cast<int>(last.GetType()), Num(last));
            }
            DumpTree(root, root, 0, a_maxDepth, "root", tag);
        });
    }
}
