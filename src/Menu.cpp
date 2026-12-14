#include "Menu.h"
#include "Blit.h"
#include "Body.h"
#include "Camera.h"
#include "PoseMath.h"
#include "Config.h"
#include "Hands.h"
#include "Input.h"
#include "Mcm.h"
#include "InputLogic.h"
#include "KeyboardLogic.h"
#include "MenuLogic.h"
#include "GlyphLogic.h"
#include "NudgeBox.h"
#include "Palette.h"
#include "GunPalette.h"
#include "Panel.h"
#include "GameFont.h"
#include "Quick.h"
#include "Subtitles.h"
#include "OffPrompt.h"
#include "PerfMeter.h"
#include "PerfMeterLogic.h"
#include "QuestMarkers.h"
#include "WeaponTest.h"
#include "UiLogic.h"
#include "Workshop.h"

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <d3d11.h>
#undef ERROR

namespace ngvr::menu
{
    namespace
    {
        std::atomic<bool> g_open{ false };
        std::atomic<bool> g_opening{ false };   // set as it opens: the next Update places it ahead of the head and arms the buttons
        std::atomic<bool> g_quick{ false };     // open as the quick menu's wheel ([Quick]) rather than the settings
        std::atomic<int>  g_quickHand{ 1 };     // the hand the wheel opens ahead of: the one whose click opened it, or [Quick] bLeftHandedAtLaser's
        // [Input] bOwnKeyboard: open as NGVR's keyboard (KeyboardLogic.h), over the game's menu that asked for text. Its answer: 0 none
        // yet, 1 Done with g_keysText, 2 closed without.
        std::atomic<bool> g_keys{ false };
        std::mutex        g_keysMutex;
        keyboard::Typing  g_typing;              // Update's, and OpenKeys' before it opens
        std::string       g_keysTitle, g_keysText;
        std::atomic<int>  g_keysResult{ 0 };
        constexpr int     kKeysHigh = 470;       // the keyboard's part of the picture, from its top

        // ImGui and the picture it draws into: made the first time the menu opens, kept for good.
        bool                    g_ready = false, g_failed = false;
        ID3D11Texture2D*        g_tex = nullptr;
        ID3D11RenderTargetView* g_rtv = nullptr;
        int                     g_w = 0, g_h = 0;           // the menu's part of the picture, from its top left
        constexpr int           kGunStrip = 240;            // [GunPalette]: a strip this wide right of the palette's
        constexpr int           kPaletteStrip = 320;        // [Workshop] bPalette's part: a strip this wide to the right of the menu's
        int                     g_texW = 0;                 // the picture's width, the two together
        int                     g_texH = 0;                 // its height: the menu's, and [PerfMeter]'s band under it
        constexpr int           kMeterBand = 190;           // [PerfMeter]: the band's height
        constexpr int           kMeterWide = 380;           // and the meter's width in it
        ImFont*                 g_quickFont = nullptr;   // [Quick] sFont, in the atlas after the menu's
        std::mutex              g_paletteMutex;
        bool                    g_paletteDrawn = false;  // the picture has the palette in its strip, at g_paletteRect
        ui::Rect                g_paletteRect;
        bool                    g_nudgeDrawn = false;    // [Workshop] bNudgeBox: the picture has the box at the strip's foot, at g_nudgeRect
        ui::Rect                g_nudgeRect;
        bool                    g_gunDrawn = false;      // [GunPalette]: the picture has it in its own strip, at g_gunRect
        ui::Rect                g_gunRect;
        ID3D11ShaderResourceView* g_glyphs = nullptr;    // GlyphLogic.h's atlas, for ImGui's AddImage; null if it couldn't be made
        bool                    g_subtitleDrawn = false;  // [Subtitles] bOwn: the picture has the line at g_subtitleRect, faded to g_subtitleAlpha
        ui::Rect                g_subtitleRect;
        float                   g_subtitleAlpha = 0;
        std::uint64_t           g_subtitleSerial = 0;     // the line's, as drawn: drawn again only when it changes, if alone
        bool                    g_offDrawn = false;       // [Activate] bBothPrompts: the picture has the other hand's prompt at g_offRect
        ui::Rect                g_offRect;
        std::uint64_t           g_offSerial = 0;          // its line's, as drawn
        bool                    g_gameDrawn = false;      // [Activate] bCardPrompt: the picture has the game's prompt's card at g_gameRect
        ui::Rect                g_gameRect;
        std::uint64_t           g_gameSerial = 0;
        bool                    g_labelDrawn = false;     // [QuestMarkers] bPlayerMarkerLabel: the picture has the label at g_labelRect, in the strip
        ui::Rect                g_labelRect;
        float                   g_labelLines = 0;         // its height in lines of its name's text
        std::uint64_t           g_labelSerial = 0;
        bool                    g_testDrawn = false;      // [WeaponTest]: the picture has its panel at g_testRect, at the strip's foot
        ui::Rect                g_testRect;
        std::uint64_t           g_testSerial = 0;
        bool                    g_meterDrawn = false;     // [PerfMeter]: the picture has the meter at g_meterRect, in the band under the menu's part
        ui::Rect                g_meterRect;
        std::uint64_t           g_meterSerial = 0;

        ui::PanelPose g_pose;
        bool          g_placed = false;
        bool          g_drawn = false;   // the picture has this opening's frame in it
        ui::PanelHit  g_hit;
        math::Vec3    g_laserFrom, g_laserTo;
        bool          g_laserShows = false;
        Buttons       g_buttons;
        ui::Cursor    g_cursor;
        bool          g_haveCursor = false;
        ui::ClickHold g_hold;
        std::chrono::steady_clock::time_point g_last{};
        std::string   g_hovered, g_hoveredLogged;   // what the laser is on, for the logs of unattended runs; Update's thread only
        std::atomic<bool> g_clearHovered{ false };  // Close, from any thread, has them cleared on Update's
        float         g_headY = -1;                 // the head's height above the floor this frame, in metres; -1 untracked
        float         g_standingEyes = 0;           // measured standing by the calibration, this session; 0 before


        void Tell(std::string a_text)
        {
            REX::INFO("menu: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = std::move(a_text)] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        void Close(std::string_view a_why)
        {
            if (!g_open.exchange(false)) return;
            if (g_keys.exchange(false)) {
                int none = 0;
                g_keysResult.compare_exchange_strong(none, 2);   // closed without Done
            }
            g_laserShows = false;
            g_clearHovered = true;   // Toggle and CloseQuick come from the input poll, the camera update and tasks, while Update uses them
            REX::INFO("menu: closed ({})", a_why);
        }

        // The hand the wheel opens ahead of, by the one that opened it: left-handed, the laser's ([Quick] bLeftHandedAtLaser).
        int AheadOf(int a_opener)
        {
            const int at = GetSettings().quickAheadOf;
            return at >= 0 ? at : a_opener;
        }

        // A font from the Windows fonts folder, read whole and handed to ImGui, which frees it with the atlas.
        bool AddFont(ImGuiIO& a_io, const std::filesystem::path& a_path, float a_size)
        {
            std::ifstream in(a_path, std::ios::binary);
            if (!in) return false;
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (bytes.empty()) return false;
            void* data = IM_ALLOC(bytes.size());
            std::memcpy(data, bytes.data(), bytes.size());
            return a_io.Fonts->AddFontFromMemoryTTF(data, static_cast<int>(bytes.size()), a_size) != nullptr;
        }

        bool Start(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx)
        {
            if (g_ready) return true;
            if (g_failed || !a_device || !a_ctx) return false;
            // ImGui's renderer delay-loads d3dcompiler_47 (CMakeLists.txt) and calls it from its first NewFrame: a missing one there would
            // be a crash. blit loads the same DLL by hand and says whether it's there.
            if (!blit::Init(a_device)) {
                g_failed = true;
                REX::ERROR("menu: no shader compiler (d3dcompiler_47.dll), so no menu");
                return false;
            }
            const auto& s = GetSettings();
            g_w = s.menuPixelsWide;
            g_h = s.menuPixelsHigh;
            g_texW = g_w + kPaletteStrip + kGunStrip;
            g_texH = g_h + kMeterBand;
            D3D11_TEXTURE2D_DESC d{};
            d.Width = static_cast<UINT>(g_texW); d.Height = static_cast<UINT>(g_texH); d.MipLevels = 1; d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // ImGui's colours are already gamma encoded, as the eyes' are
            d.SampleDesc = { 1, 0 }; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            if (FAILED(a_device->CreateTexture2D(&d, nullptr, &g_tex)) || FAILED(a_device->CreateRenderTargetView(g_tex, nullptr, &g_rtv))) {
                g_failed = true;
                REX::ERROR("menu: its {}x{} picture couldn't be made", g_texW, g_texH);
                return false;
            }

            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;   // nothing written beside the game
            io.LogFilename = nullptr;
            io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
            io.DisplaySize = ImVec2(static_cast<float>(g_texW), static_cast<float>(g_texH));

            std::string font = "ImGui's own";
            wchar_t windows[MAX_PATH]{};
            const UINT n = GetWindowsDirectoryW(windows, MAX_PATH);
            for (std::string_view rest = s.menuFonts; !rest.empty();) {
                const auto comma = rest.find(',');
                const auto name = config::trim(rest.substr(0, comma));
                rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
                if (n == 0 || n >= MAX_PATH || name.empty()) continue;
                const auto path = std::filesystem::path(windows) / L"Fonts" / std::filesystem::path(name);
                if (AddFont(io, path, s.menuFontSize)) { font = path.string(); break; }
            }
            if (io.Fonts->Fonts.empty()) {
                ImFontConfig cfg;
                cfg.SizePixels = s.menuFontSize;
                io.Fonts->AddFontDefault(&cfg);
            }
            // [Quick] sFont: the game's own, after the menu's, so the menu keeps its font.
            if (!s.quickFont.empty()) {
                if (auto ttf = gamefont::Load(s.quickFont); !ttf.empty()) {
                    void* data = IM_ALLOC(ttf.size());
                    std::memcpy(data, ttf.data(), ttf.size());
                    g_quickFont = io.Fonts->AddFontFromMemoryTTF(data, static_cast<int>(ttf.size()), s.menuFontSize);
                }
                if (!g_quickFont) REX::WARN("menu: the quick menu keeps the menu's font: {} couldn't be had", s.quickFont);
            }

            ImGui::StyleColorsDark();
            auto& style = ImGui::GetStyle();
            style.ScaleAllSizes(s.menuFontSize / 13.0f);   // the default style is laid out for its 13-pixel font
            style.WindowRounding = 0;
            style.WindowBorderSize = 0;
            style.Colors[ImGuiCol_WindowBg].w = 1.0f;   // opaque, so the picture goes onto the eyes as it is

            if (!ImGui_ImplDX11_Init(a_device, a_ctx)) {
                g_failed = true;
                REX::ERROR("menu: ImGui's D3D11 renderer didn't start");
                return false;
            }
            // The controllers' glyphs (GlyphLogic.h, NVVR's), painted once.
            {
                std::vector<std::uint8_t> rgba(glyphs::kWidth * glyphs::kHeight * 4);
                glyphs::PaintAtlas(rgba.data());
                D3D11_TEXTURE2D_DESC gd{};
                gd.Width = glyphs::kWidth; gd.Height = glyphs::kHeight; gd.MipLevels = 1; gd.ArraySize = 1;
                gd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; gd.SampleDesc = { 1, 0 }; gd.Usage = D3D11_USAGE_IMMUTABLE;
                gd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                const D3D11_SUBRESOURCE_DATA init{ rgba.data(), glyphs::kWidth * 4, 0 };
                ID3D11Texture2D* tex = nullptr;
                if (SUCCEEDED(a_device->CreateTexture2D(&gd, &init, &tex)) && tex) {
                    if (FAILED(a_device->CreateShaderResourceView(tex, nullptr, &g_glyphs))) g_glyphs = nullptr;
                    tex->Release();
                }
                if (!g_glyphs) REX::WARN("menu: the glyphs' atlas couldn't be made: the triggers are named in words");
            }
            g_ready = true;
            REX::INFO("menu: ImGui {} started; picture {}x{} ({} for the palette), font {} at {:.0f} pixels", ImGui::GetVersion(), g_texW, g_h, kPaletteStrip, font, s.menuFontSize);
            return true;
        }

        // The ImGui frame's draw lists into the picture. ImGui's renderer puts back most of the context it changes, but not the render
        // targets, and it clears the hull, domain and compute shaders without putting them back.
        void Render(ID3D11DeviceContext* a_ctx)
        {
            ID3D11RenderTargetView* rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtvs, &dsv);
            ID3D11HullShader*    hull = nullptr;
            ID3D11DomainShader*  domain = nullptr;
            ID3D11ComputeShader* compute = nullptr;
            a_ctx->HSGetShader(&hull, nullptr, nullptr);
            a_ctx->DSGetShader(&domain, nullptr, nullptr);
            a_ctx->CSGetShader(&compute, nullptr, nullptr);

            const float clear[4]{ 0, 0, 0, 0 };
            a_ctx->ClearRenderTargetView(g_rtv, clear);
            a_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            a_ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtvs, dsv);
            a_ctx->HSSetShader(hull, nullptr, 0);
            a_ctx->DSSetShader(domain, nullptr, 0);
            a_ctx->CSSetShader(compute, nullptr, 0);
            for (auto* v : rtvs) { if (v) v->Release(); }
            if (dsv) dsv->Release();
            if (hull) hull->Release();
            if (domain) domain->Release();
            if (compute) compute->Release();
        }

        // Each item's place on the picture this frame, from its top left to its bottom right, 0..1: logged the first time it's seen,
        // and what [Debug] sFakeInput's RM entries aim the fake hand at (PointOf).
        struct Place { float u0 = 0, v0 = 0, u1 = 0, v1 = 0; };
        std::mutex                   g_placesMutex;
        std::map<std::string, Place> g_places, g_placesBuilding;
        std::vector<std::string>     g_placesLogged;
        std::string                  g_help;   // what the setting under the laser does, from NGVR.ini's comment, shown under the page
        std::string                  g_helpLogged;

        // The records and comments the page shows: taken again when the settings change, or the file is saved or read again.
        const Settings*                    g_recordsOf = nullptr;
        std::vector<config::Record>        g_records;
        std::vector<Section>               g_sections;
        std::map<std::string, std::size_t> g_index;     // "section.key" in lower case to its record
        std::map<std::string, std::string> g_comments;
        bool                               g_commentsStale = true;
        std::string                        g_editing;   // the number being dragged, "Section.key", and its value so far
        double                             g_editValue = 0;

        const ImVec4 kChanged{ 1.0f, 0.82f, 0.35f, 1.0f };   // a setting changed and not yet saved

        void Hovered(std::string_view a_what, std::string_view a_help = {})
        {
            if (ImGui::IsItemHovered()) g_hovered = a_what;
            if (!a_help.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) g_help = a_help;   // a greyed item says why
            if (!ImGui::IsItemVisible()) return;   // scrolled out of its page
            const auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            const float w = static_cast<float>(g_w), h = static_cast<float>(g_keys ? kKeysHigh : g_h);   // the part of the picture shown
            const Place p{ lo.x / w, lo.y / h, hi.x / w, hi.y / h };
            g_placesBuilding[std::string(a_what)] = p;
            if (std::find(g_placesLogged.begin(), g_placesLogged.end(), a_what) != g_placesLogged.end()) return;
            g_placesLogged.emplace_back(a_what);
            REX::INFO("menu: '{}' is at u {:.3f}..{:.3f} v {:.3f}..{:.3f}", a_what, p.u0, p.u1, p.v0, p.v1);
        }

        void Refresh()
        {
            if (const auto* now = &GetSettings(); now != g_recordsOf) {
                g_recordsOf = now;
                g_records = GetSettingRecords();
                g_sections = BySection(g_records, GetSettings().menuShowDevSettings);
                std::size_t listed = 0, dev = 0;
                for (const auto& sec : g_sections) listed += sec.rows.size();
                for (const auto& r : g_records) dev += r.dev ? 1 : 0;
                if (static std::size_t s_listed = 0; listed != s_listed) {
                    s_listed = listed;
                    REX::INFO("menu: All settings lists {} in {} sections; {} developers' setting(s) {}", listed, g_sections.size(), dev,
                        GetSettings().menuShowDevSettings ? "among them ([Menu] bShowDevSettings)" : "left off");
                }
                g_index.clear();
                for (std::size_t i = 0; i < g_records.size(); ++i) g_index.try_emplace(config::lower(g_records[i].section) + "." + config::lower(g_records[i].key), i);
            }
            if (g_commentsStale) {
                g_commentsStale = false;
                std::ifstream in(SettingsPath(), std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                g_comments = config::Comments(text);
            }
        }

        const config::Record* Find(std::string_view a_section, std::string_view a_key)
        {
            const auto at = g_index.find(config::lower(a_section) + "." + config::lower(a_key));
            return at == g_index.end() ? nullptr : &g_records[at->second];
        }
        bool OnNow(std::string_view a_section, std::string_view a_key)
        {
            const auto* r = Find(a_section, a_key);
            return r && IsOn(r->valueText);
        }
        std::string IdleNow(std::string_view a_section, std::string_view a_key) { return IdleBecause(a_section, a_key, OnNow); }

        // How a setting works alongside a Quick switch, when kRelations says so: on the page of every setting too.
        std::string_view NoteFor(std::string_view a_section, std::string_view a_key)
        {
            for (const auto& r : kRelations)
                if (r.tie == Tie::With && Is(a_section, a_key, r.otherSection, r.otherKey)) return r.note;
            return {};
        }

        // A setting that does nothing as things are set: drawn faint, and still works, so it can be set before what it waits on.
        void Faint() { ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f); }
        void Unfaint() { ImGui::PopStyleVar(); }

        // What a setting does, for the line under the page: its name, then a_facts (its default, a restart), then NGVR.ini's comment, so
        // the short facts aren't the part a long comment pushes out of sight.
        std::string HelpFor(std::string_view a_section, std::string_view a_key, std::string_view a_facts = {})
        {
            const auto c = g_comments.find(config::lower(a_section) + "." + config::lower(a_key));
            return std::format("[{}] {}{}: {}", a_section, a_key, a_facts, c == g_comments.end() || c->second.empty() ? "no comment in NGVR.ini" : c->second);
        }

        void Set(const config::Record& a_r, const std::string& a_value)
        {
            REX::INFO("menu: set [{}] {} to {}", a_r.section, a_r.key, a_value);
            ApplySetting(a_r.section, a_r.key, a_value);
        }

        // A list's setting as a drop-down, each item a place of its own for sFakeInput to point at, as "Input.sRightTrigger=RB".
        void ChoiceCombo(const config::Record& a_r, const Choices& a_c)
        {
            const auto items = ItemsOf(a_c.values);
            const int now = ChosenOf(a_c, a_r.valueText);
            const std::string shown = now >= 0 ? std::string(items[static_cast<std::size_t>(now)]) : a_r.valueText;
            const bool control = a_c.values == kControlValues;   // None, the game's actions, the pad's buttons: a line between each
            if (!ImGui::BeginCombo("##v", shown.c_str(), control ? ImGuiComboFlags_HeightLarge : 0)) return;
            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                const std::string item(items[static_cast<std::size_t>(i)]);
                if (control && (i == 1 || (i > 1 && input::PadBitOf(config::lower(item)) != 0 && input::PadBitOf(config::lower(items[static_cast<std::size_t>(i - 1)])) == 0)))
                    ImGui::Separator();
                if (ImGui::Selectable(item.c_str(), i == now) && i != now) Set(a_r, ChoiceText(a_c, i));
                if (i == now) ImGui::SetItemDefaultFocus();   // opened scrolled to it
                Hovered(a_r.section + "." + a_r.key + "=" + item);
            }
            ImGui::EndCombo();
        }

        // A setting's value, a box for a switch, a drop-down for a list and a drag for a number, set as the drag lets go.
        void ValueCell(const config::Record& a_r, const std::string& name, const std::string& help)
        {
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (Locked(a_r.section, a_r.key)) {
                ImGui::BeginDisabled();
                bool on = IsOn(a_r.valueText);
                ImGui::Checkbox("##v", &on);
                ImGui::EndDisabled();
            } else if (const auto* choices = ChoicesOf(a_r.section, a_r.key)) {
                ChoiceCombo(a_r, *choices);
            } else if (a_r.type == "bool") {
                bool on = IsOn(a_r.valueText);
                if (ImGui::Checkbox("##v", &on)) Set(a_r, on ? "1" : "0");
            } else if (a_r.type == "int" || a_r.type == "float") {
                const bool isInt = a_r.type == "int";
                const int decimals = isInt ? 0 : DecimalsOf(a_r.defaultText);
                float def = 0, now = 0;
                config::parseFloat(a_r.defaultText, def);
                config::parseFloat(a_r.valueText, now);
                double v = g_editing == name ? g_editValue : now;
                bool moved = false;
                if (isInt) {
                    int i = static_cast<int>(std::lround(v));
                    moved = ImGui::DragInt("##v", &i, DragSpeed(def, 0), 0, 0, "%d", ImGuiSliderFlags_NoInput);
                    v = i;
                } else {
                    float f = static_cast<float>(v);
                    const auto format = std::format("%.{}f", decimals);
                    moved = ImGui::DragFloat("##v", &f, DragSpeed(def, decimals), 0, 0, format.c_str(), ImGuiSliderFlags_NoInput);
                    v = f;
                }
                if (moved) { g_editing = name; g_editValue = v; }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    Set(a_r, isInt ? std::to_string(static_cast<int>(std::lround(v))) : FloatText(v, decimals));
                    g_editing.clear();
                } else if (g_editing == name && !ImGui::IsItemActive()) {
                    g_editing.clear();
                }
            } else if (a_r.valueText.empty()) {
                ImGui::TextDisabled("empty");
            } else {
                ImGui::TextUnformatted(a_r.valueText.c_str());
            }
            Hovered(name, help);
        }

        // One setting: its name, yellow while changed and not saved, "restart" if it's read only at the start; its value, a box for a
        // switch and a drag for a number, set as the drag lets go; and a button back to the code's default when it's not there.
        void Row(const config::Record& a_r, const std::vector<std::string>& a_changed, std::string_view a_note = {})
        {
            const std::string name = a_r.section + "." + a_r.key;
            const auto idle = IdleNow(a_r.section, a_r.key);
            std::string facts = idle.empty() ? std::string{} : ", " + idle;
            if (!a_note.empty()) facts += std::format(". {}", a_note);
            facts += std::format(", default {}", a_r.defaultText.empty() ? "empty" : a_r.defaultText);
            if (a_r.atLoad) facts += ", takes effect at the next start";
            if (a_r.type == "string" && !ChoicesOf(a_r.section, a_r.key)) facts += ", text: change it in NGVR.ini";
            if (Locked(a_r.section, a_r.key)) facts += ", not changed from here: off, it would shut this menu with no way back to it";
            const std::string help = HelpFor(a_r.section, a_r.key, facts);
            ImGui::PushID(name.c_str());
            ImGui::TableNextRow();
            if (!idle.empty()) Faint();
            ImGui::TableSetColumnIndex(0);
            const bool changed = std::any_of(a_changed.begin(), a_changed.end(), [&](const std::string& a_n) { return config::lower(a_n) == config::lower(name); });
            if (changed) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
            ImGui::TextUnformatted(a_r.key.c_str());
            if (changed) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) g_help = help;
            if (a_r.atLoad) { ImGui::SameLine(); ImGui::TextDisabled("restart"); }

            ImGui::TableSetColumnIndex(1);
            ValueCell(a_r, name, help);

            ImGui::TableSetColumnIndex(2);
            if (!Locked(a_r.section, a_r.key) && !SameValue(a_r.type, a_r.valueText, a_r.defaultText)) {
                if (ImGui::SmallButton("Default")) Set(a_r, a_r.defaultText);
                Hovered(name + " default", help);
            }
            if (!idle.empty()) Unfaint();
            ImGui::PopID();
        }

        // The settings in a_rows as a page's table.
        template <class Rows>
        void Table(const char* a_id, const Rows& a_rows, const std::vector<std::string>& a_changed)
        {
            if (!ImGui::BeginTable(a_id, 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) return;
            ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 0.52f);
            ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.30f);
            ImGui::TableSetupColumn("default", ImGuiTableColumnFlags_WidthStretch, 0.18f);
            for (const auto& [record, note] : a_rows) Row(*record, a_changed, note);
            ImGui::EndTable();
        }

        // Every setting the code reads, by section, each section folded until opened.
        void AllPage(float a_height)
        {
            ImGui::BeginChild("all", ImVec2(0, a_height));
            const auto changed = ChangedSettingNames();
            for (const auto& section : g_sections) {
                const bool open = ImGui::CollapsingHeader(section.name.c_str());
                if (ImGui::IsItemToggledOpen()) REX::INFO("menu: {} [{}]", open ? "opened" : "folded", section.name);
                Hovered(section.name);
                if (!open) continue;
                std::vector<std::pair<const config::Record*, std::string_view>> rows;
                for (const auto i : section.rows) rows.emplace_back(&g_records[i], NoteFor(g_records[i].section, g_records[i].key));
                Table(section.name.c_str(), rows, changed);
            }
            ImGui::EndChild();
        }

        // Under a Quick switch: what it needs, with a button to turn that on; what it replaces; and, folded, the settings that tune it
        // and those it works with (kRelations).
        void Ties(const Switch& a_t, const std::string& a_label, const std::vector<std::string>& a_changed)
        {
            std::vector<std::pair<const config::Record*, std::string_view>> rows;
            std::string instead;
            for (const auto& r : kRelations) {
                if (!Is(r.section, r.key, a_t.section, a_t.key)) continue;
                const auto* other = Find(r.otherSection, r.otherKey);
                if (!other) continue;
                const std::string otherName = std::format("[{}] {}", other->section, other->key);
                if (r.tie == Tie::Needs) {
                    ImGui::PushID(otherName.c_str());
                    ImGui::TextDisabled("Needs %s:", otherName.c_str());
                    ImGui::SameLine();
                    if (OnNow(r.otherSection, r.otherKey)) ImGui::TextDisabled("on");
                    else {
                        ImGui::TextColored(kChanged, "off");
                        if (!other->atLoad) {   // a button whose effect waited for a restart would mislead
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Turn on")) Set(*other, "1");
                            Hovered(other->section + "." + other->key + " turn on", HelpFor(other->section, other->key, ", which this needs"));
                        }
                    }
                    ImGui::PopID();
                } else if (r.tie == Tie::Instead) {
                    instead += instead.empty() ? otherName : ", " + otherName;
                } else {
                    rows.emplace_back(other, r.note);
                }
            }
            if (!instead.empty()) ImGui::TextDisabled("Instead of %s", instead.c_str());
            if (rows.empty()) return;
            const bool open = ImGui::TreeNode("tune", "Its settings");
            Hovered(a_label + " settings");
            if (!open) return;
            Table("tune", rows, a_changed);
            ImGui::TreePop();
        }

        // The switches that change most how the game plays, each with what it does and how it bears on others, then recentring and
        // adjusting the grip.
        void QuickPage(float a_height)
        {
            ImGui::BeginChild("quick", ImVec2(0, a_height));
            const auto changed = ChangedSettingNames();
            for (const auto& t : kQuick) {
                const auto text = SettingText(t.section, t.key);
                const std::string label(t.label);
                const auto idle = IdleNow(t.section, t.key);
                bool on = text && IsOn(*text);
                ImGui::PushID(label.c_str());
                if (!idle.empty()) Faint();
                ImGui::BeginDisabled(!text);
                if (ImGui::Checkbox(label.c_str(), &on)) {
                    REX::INFO("menu: clicked '{}'", label);
                    ApplySetting(t.section, t.key, on ? "1" : "0");
                }
                Hovered(label, HelpFor(t.section, t.key, idle.empty() ? std::string{} : ", " + idle));
                ImGui::EndDisabled();
                ImGui::Indent();
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%.*s", static_cast<int>(t.help.size()), t.help.data());
                ImGui::PopTextWrapPos();
                if (!idle.empty()) Unfaint();
                Ties(t, label, changed);
                ImGui::Unindent();
                ImGui::PopID();
            }
            ImGui::Separator();
            if (ImGui::Button("Recentre")) { REX::INFO("menu: clicked 'Recentre'"); RequestRecentre(); }
            Hovered("Recentre");
            ImGui::SameLine();
            if (ImGui::Button("Adjust this weapon's grip")) {
                REX::INFO("menu: clicked 'Adjust this weapon's grip'");
                hands::AskToAdjust();
                Close("adjusting the grip");
            }
            Hovered("Adjust this weapon's grip");
            ImGui::EndChild();
        }

        float NumberNow(std::string_view a_section, std::string_view a_key)
        {
            float v = 0;
            if (const auto* r = Find(a_section, a_key)) config::parseFloat(r->valueText, v);
            return v;
        }

        void SetNamed(std::string_view a_section, std::string_view a_key, const std::string& a_value)
        {
            if (const auto* r = Find(a_section, a_key)) Set(*r, a_value);
        }

        // Two buttons that step a number down (a_less) and up (a_more), and where it is: for steps where the hand that isn't pointing is busy, holding an
        // arm out, and a drag would be awkward.
        void Steppers(const char* a_less, const char* a_more, std::string_view a_section, std::string_view a_key, float a_step, float a_least, float a_most)
        {
            const auto* r = Find(a_section, a_key);
            if (!r) return;
            const float now = NumberNow(a_section, a_key);
            const std::string name = r->section + "." + r->key;
            const auto help = HelpFor(r->section, r->key, std::format(", default {}", r->defaultText));
            ImGui::PushID(name.c_str());
            if (ImGui::Button(a_less)) Set(*r, FloatText(Stepped(now, -a_step, a_least, a_most), 3));
            Hovered(a_less, help);
            ImGui::SameLine();
            if (ImGui::Button(a_more)) Set(*r, FloatText(Stepped(now, a_step, a_least, a_most), 3));
            Hovered(a_more, help);
            ImGui::SameLine();
            ImGui::Text("%s %s", r->key.c_str(), r->valueText.c_str());
            if (!SameValue(r->type, r->valueText, r->defaultText)) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Default")) Set(*r, r->defaultText);
                Hovered(name + " default", help);
            }
            ImGui::PopID();
        }

        // Guided calibration: each step says what to do, measures or steps a setting, and shows the result. As every change here,
        // nothing is in NGVR.ini until Save.
        void CalibratePage(float a_height)
        {
            ImGui::BeginChild("calibrate", ImVec2(0, a_height));
            ImGui::PushTextWrapPos(0.0f);

            ImGui::SeparatorText("1. Your height");
            ImGui::TextUnformatted("Stand straight as you'll play, and look ahead.");
            ImGui::BeginDisabled(g_headY < 0);
            if (ImGui::Button("Measure standing")) {
                g_standingEyes = g_headY;
                REX::INFO("menu: standing, the eyes {:.2f} m above the floor; recentring", g_standingEyes);
                // Standing, nothing lifts the eyes: with a seated lift left on, the body would measure itself from your height plus it.
                if (NumberNow("Camera", "fHeightOffset") != 0) SetNamed("Camera", "fHeightOffset", "0");
                RequestRecentre();
            }
            Hovered("Measure standing", "Recentres, so the body measures its size from your head, and keeps how high your eyes are for the seated step. "
                "Puts [Camera] fHeightOffset back to 0, if a seated lift is in it.");
            ImGui::EndDisabled();
            if (g_headY >= 0) { ImGui::SameLine(); ImGui::TextDisabled("your eyes are %.2f m up", g_headY); }
            const float kept = NumberNow("Body", "fScale"), scale = body::Scale();
            if (!OnNow("Body", "bEnabled")) {
                ImGui::TextDisabled("The body is off ([Body] bEnabled), so it has no size to keep.");
            } else if (kept > 0) {
                ImGui::Text("The body's size is kept at %.3f.", kept);
                if (ImGui::Button("Measure each recentre")) SetNamed("Body", "fScale", "0");
                Hovered("Measure each recentre", HelpFor("Body", "fScale", ", which this sets to 0"));
            } else if (scale > 0) {
                ImGui::Text("The body measured %.3f from your head at the last recentre.", scale);
                if (ImGui::Button("Keep this size")) SetNamed("Body", "fScale", FloatText(scale, 3));
                Hovered("Keep this size", HelpFor("Body", "fScale", ", which this sets, so a recentre seated or crouched doesn't shrink the body"));
            }

            ImGui::SeparatorText("2. Playing seated");
            const float offset = NumberNow("Camera", "fHeightOffset");
            if (!OnNow("Camera", "bHeightFromHeadset")) {
                ImGui::TextDisabled("Needs [Camera] bHeightFromHeadset: the game's own eye height is in use.");
            } else if (g_standingEyes <= 0) {
                ImGui::TextDisabled("Measure standing first, then sit.");
            } else {
                ImGui::TextUnformatted("Sit as you'll play, and look ahead.");
                ImGui::BeginDisabled(g_headY < 0);
                if (ImGui::Button("Measure seated")) {
                    REX::INFO("menu: seated, the eyes {:.2f} m above the floor, {:.2f} below standing; recentring", g_headY, g_standingEyes - g_headY);
                    SetNamed("Camera", "fHeightOffset", FloatText(SeatedOffset(g_standingEyes, g_headY), 2));
                    RequestRecentre();
                }
                Hovered("Measure seated", HelpFor("Camera", "fHeightOffset", ", which this sets to lift your eyes to where they were standing"));
                ImGui::EndDisabled();
            }
            // By eye, live: each step moves the view at once, so it can be set against something whose height is known. The user,
            // 2026-11-07: "I had to just adjust the height offset manually to get the height right; an interactive calibration mode would be
            // the best."
            if (OnNow("Camera", "bHeightFromHeadset")) {
                ImGui::TextUnformatted("Or by eye: look at something whose height you know, such as a door handle, a counter or a doorway, and step "
                    "until it sits where it would. Each step moves your eyes 2 cm at once.");
                Steppers("Lower eyes", "Higher eyes", "Camera", "fHeightOffset", 0.02f, -0.5f, 1.5f);
                // On the steppers' row: below it, the page's fold hid it (ht1).
                if (g_headY >= 0) { ImGui::SameLine(); ImGui::TextDisabled("eyes %.2f m up", g_headY + NumberNow("Camera", "fHeightOffset")); }
            }
            if (offset != 0) {
                ImGui::Text("The game lifts your eyes %.2f m.", offset);
                ImGui::SameLine();
                if (ImGui::Button("Standing again")) { SetNamed("Camera", "fHeightOffset", "0"); RequestRecentre(); }
                Hovered("Standing again", HelpFor("Camera", "fHeightOffset", ", which this sets to 0"));
            }

            ImGui::SeparatorText("3. Arms");
            ImGui::TextUnformatted("Hold an arm straight out ahead. If its elbow stays bent, make the arms longer; if the hand pulls away from the arm, shorter.");
            Steppers("Shorter arms", "Longer arms", "Hands", "fArmScale", 0.02f, 0.5f, 2.0f);

            ImGui::SeparatorText("4. World size");
            ImGui::TextUnformatted("If things look too big, make the world smaller; too small, bigger. A smaller world makes you taller in it and your eyes wider apart.");
            Steppers("Bigger world", "Smaller world", "Camera", "fWorldScale", 0.02f, 0.5f, 2.0f);   // a larger scale is a smaller world

            ImGui::SeparatorText("5. Grip");
            ImGui::TextUnformatted("With a weapon drawn: the sticks move it, right A saves it for that weapon, right B cancels.");
            if (ImGui::Button("Adjust this weapon's grip")) {
                REX::INFO("menu: clicked 'Adjust this weapon's grip'");
                hands::AskToAdjust();
                Close("adjusting the grip");
            }
            Hovered("Adjust this weapon's grip");

            // [Hands] fSwungTurn*Degrees: every melee weapon at once, where the grip above is one weapon's (and moves the hand with it).
            ImGui::SeparatorText("6. Melee weapons in the hand");
            ImGui::TextUnformatted("With a melee weapon drawn: turn every melee weapon in your fist at once. The hand stays where it is.");
            Steppers("Tip forward", "Tip back", "Hands", "fSwungTurnPitchDegrees", 5.0f, -90.0f, 90.0f);
            Steppers("Swing out", "Swing in", "Hands", "fSwungTurnYawDegrees", 5.0f, -90.0f, 90.0f);   // in: across the body
            Steppers("Lean out", "Lean in", "Hands", "fSwungTurnRollDegrees", 5.0f, -90.0f, 90.0f);

            ImGui::PopTextWrapPos();
            ImGui::EndChild();
        }

        // The Controls page: left-handed, each button with what it presses on the pad and whether it changes hands left-handed, the
        // sticks, and the settings that name a hand. The same settings as the INI's, so either changes the other.
        // The settings that change the frame's cost most (MenuLogic.h kPerfGroups), each group under its heading; "restart" on those read
        // only as the game starts.
        void PerformancePage(float a_height)
        {
            ImGui::BeginChild("performance", ImVec2(0, a_height));
            const auto changed = ChangedSettingNames();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("Those marked restart take effect at the next start; the rest at once. Save to keep them.");
            ImGui::PopTextWrapPos();
            using Rows = std::vector<std::pair<const config::Record*, std::string_view>>;
            for (const auto& g : kPerfGroups) {
                Rows rows;
                for (const auto& r : g.rows)
                    if (const auto* rec = Find(r.section, r.key)) rows.emplace_back(rec, r.note);
                if (rows.empty()) continue;
                const std::string title(g.title);
                ImGui::SeparatorText(title.c_str());
                if (!g.about.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%.*s", static_cast<int>(g.about.size()), g.about.data());
                    ImGui::PopTextWrapPos();
                }
                Table(("perf " + title).c_str(), rows, changed);
            }
            ImGui::EndChild();
        }

        void ControlsPage(float a_height)
        {
            ImGui::BeginChild("controls", ImVec2(0, a_height));
            const auto changed = ChangedSettingNames();
            using Rows = std::vector<std::pair<const config::Record*, std::string_view>>;
            const auto rowsOf = [&](const auto& a_named) {
                Rows rows;
                for (const auto& n : a_named)
                    if (const auto* r = Find(n.section, n.key)) rows.emplace_back(r, NoteFor(r->section, r->key));
                return rows;
            };
            const Named handed[]{ { "Hands", "bLeftHanded" } };
            Table("handed", rowsOf(handed), changed);

            ImGui::SeparatorText("Buttons");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("What each presses on the game's pad, and whether it moves to the other hand left-handed.");
            ImGui::PopTextWrapPos();
            const auto isChanged = [&](const config::Record& a_r) {
                const std::string n = a_r.section + "." + a_r.key;
                return std::any_of(changed.begin(), changed.end(), [&](const std::string& a_n) { return config::lower(a_n) == config::lower(n); });
            };
            if (ImGui::BeginTable("buttons", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("control", ImGuiTableColumnFlags_WidthStretch, 0.34f);
                ImGui::TableSetupColumn("presses", ImGuiTableColumnFlags_WidthStretch, 0.30f);
                ImGui::TableSetupColumn("swaps", ImGuiTableColumnFlags_WidthStretch, 0.18f);
                ImGui::TableSetupColumn("default", ImGuiTableColumnFlags_WidthStretch, 0.18f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(1); ImGui::TextDisabled("presses");
                ImGui::TableSetColumnIndex(2); ImGui::TextDisabled("swaps");
                for (const auto& c : kControlRows) {
                    const auto* key = Find("Input", c.key);
                    const auto* swaps = Find("Input", c.swaps);
                    if (!key || !swaps) continue;
                    const std::string keyName = key->section + "." + key->key, swapsName = swaps->section + "." + swaps->key;
                    const auto idle = IdleNow(swaps->section, swaps->key);
                    const std::string keyHelp = HelpFor(key->section, key->key, std::format(", default {}", key->defaultText));
                    const std::string swapsHelp = HelpFor(swaps->section, swaps->key, std::format("{}, default {}", idle.empty() ? std::string{} : ", " + idle, swaps->defaultText));
                    ImGui::PushID(keyName.c_str());
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    const bool changedNow = isChanged(*key) || isChanged(*swaps);
                    if (changedNow) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
                    ImGui::TextUnformatted(c.label.data(), c.label.data() + c.label.size());
                    if (changedNow) ImGui::PopStyleColor();
                    if (ImGui::IsItemHovered()) g_help = keyHelp;
                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushID("key");
                    ValueCell(*key, keyName, keyHelp);
                    ImGui::PopID();
                    ImGui::TableSetColumnIndex(2);
                    ImGui::PushID("swaps");
                    if (!idle.empty()) Faint();
                    ValueCell(*swaps, swapsName, swapsHelp);
                    if (!idle.empty()) Unfaint();
                    ImGui::PopID();
                    ImGui::TableSetColumnIndex(3);
                    if (!SameValue(key->type, key->valueText, key->defaultText) || !SameValue(swaps->type, swaps->valueText, swaps->defaultText)) {
                        if (ImGui::SmallButton("Default")) {
                            const std::string keyDefault = key->defaultText, swapsDefault = swaps->defaultText;
                            const config::Record keyRecord = *key, swapsRecord = *swaps;   // Set replaces the records these point into
                            Set(keyRecord, keyDefault);
                            Set(swapsRecord, swapsDefault);
                        }
                        Hovered(keyName + " default", keyHelp);
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }

            ImGui::SeparatorText("Sticks");
            Table("sticks", rowsOf(kStickRows), changed);
            ImGui::SeparatorText("What names a hand");
            Table("hands", rowsOf(kHandRows), changed);
            ImGui::EndChild();
        }

        // ---- The MCM tab ([Menu] bMcm): the mods' own MCM menus, read from their files (Mcm.h) ----------------------------------------

        std::atomic<bool> g_mcmStale{ true };   // read the mods' files again as the tab next shows: set as the menu opens
        std::string       g_mcmMod;             // the mod chosen, by its modName, and its page
        std::size_t       g_mcmPage = 0;
        std::string       g_mcmNote;            // a change that wasn't written, and why to look in the log
        std::map<std::string, bool> g_mcmFolds;  // switches with no setting (FallUI's "Unfold settings"): they only show what's under them

        // A switch with no setting of its own only folds the controls its group shows, as in MCM's menu: kept here, never written.
        bool McmIsFold(const mcm::Item& a_item) { return a_item.control == mcm::Control::Switcher && a_item.id.empty(); }
        std::string McmFoldKey(const mcm::Mod& a_mod, std::size_t a_page, std::size_t a_item) { return std::format("{}/{}/{}", a_mod.config.modName, a_page, a_item); }

        // A control's value, written at once into the mod's Settings file.
        void McmSet(std::size_t a_mod, const mcm::Item& a_item, const std::string& a_value)
        {
            const auto& mod = mcm::Mods()[a_mod];
            REX::INFO("menu: set MCM {} {} to '{}'", mod.config.modName, a_item.id, a_value);
            g_mcmNote = mcm::Set(a_mod, a_item, a_value) ? std::string{} : std::format("{} wasn't written to {}: NGVR.log says why", a_item.id, mod.settingsFile.empty() ? "its file" : mod.settingsFile);
        }

        // Why a control is shown and not changed from here, or nothing if it can be.
        std::string McmFixedBecause(const mcm::Mod& a_mod, const mcm::Item& a_item)
        {
            using C = mcm::Control;
            if (McmIsFold(a_item)) return {};
            switch (a_item.control) {
            case C::Hotkey: return "a key: set it in MCM's own menu";
            case C::Button: return "a button runs the mod's script: use MCM's own menu";
            case C::Positioner: return "moved on the screen in MCM's own menu";
            case C::TextInput: return "text: change it in the mod's MCM\\Settings file";
            case C::Other: return std::format("a '{}' control, not handled here", a_item.type);
            default: break;
            }
            if (a_item.source == mcm::Source::Other || (a_item.source == mcm::Source::None && a_item.control != C::Text))
                return std::format("kept in the game ({}): set it in MCM's own menu", a_item.sourceType.empty() ? "no setting named" : a_item.sourceType);
            if (!a_mod.writeProblem.empty()) return "shown, not changed: " + a_mod.writeProblem;
            return {};
        }

        // An option's or a stepper's choices, translated.
        std::vector<std::string> McmOptions(const mcm::Mod& a_mod, const mcm::Item& a_item)
        {
            std::vector<std::string> out;
            for (const auto& o : a_item.options) out.push_back(mcm::Words(a_mod, o));
            return out;
        }

        // One control's value cell: a box for a switch, a slider for a range, a drop-down for a list or a stepper, a drag for a number.
        void McmValue(std::size_t a_modIndex, const mcm::Item& a_item, const std::string& a_name, const std::string& a_help, const std::string& a_fixed,
            const std::string& a_foldKey)
        {
            using C = mcm::Control;
            const auto& mod = mcm::Mods()[a_modIndex];
            const auto value = mcm::ValueOf(mod, a_item);
            const auto def = mcm::DefaultOf(mod, a_item);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (!a_fixed.empty()) ImGui::BeginDisabled();
            if (McmIsFold(a_item)) {
                bool& open = g_mcmFolds[a_foldKey];
                if (ImGui::Checkbox("##v", &open)) REX::INFO("menu: MCM: {} {}", open ? "unfolded" : "folded", a_name);
            } else if (a_item.control == C::Switcher) {
                bool on = mcm::On(value);
                if (ImGui::Checkbox("##v", &on) && a_fixed.empty()) McmSet(a_modIndex, a_item, on ? "1" : "0");
            } else if (a_item.control == C::Stepper || a_item.control == C::Dropdown) {
                const auto options = McmOptions(mod, a_item);
                const bool byText = a_item.source == mcm::Source::ModString;   // the choice's own text kept, not its place in the list
                float f = 0;
                int now = -1;
                if (byText) {
                    for (std::size_t i = 0; i < a_item.options.size(); ++i)
                        if (config::lower(a_item.options[i]) == config::lower(value)) now = static_cast<int>(i);
                } else if (config::parseFloat(value, f)) {
                    now = static_cast<int>(std::lround(f));
                }
                const std::string shown = now >= 0 && now < static_cast<int>(options.size()) ? options[static_cast<std::size_t>(now)] : value;
                if (ImGui::BeginCombo("##v", shown.c_str())) {
                    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
                        const auto& o = options[static_cast<std::size_t>(i)];
                        if (ImGui::Selectable(o.c_str(), i == now) && i != now && a_fixed.empty())
                            McmSet(a_modIndex, a_item, byText ? a_item.options[static_cast<std::size_t>(i)] : std::to_string(i));
                        if (i == now) ImGui::SetItemDefaultFocus();
                        Hovered(a_name + "=" + o, a_help);
                    }
                    ImGui::EndCombo();
                }
            } else if (a_item.control == C::DropdownFiles) {
                if (ImGui::BeginCombo("##v", value.empty() ? "none" : value.c_str(), ImGuiComboFlags_HeightLarge)) {
                    const auto files = mcm::FilesFor(a_item);   // listed only while the list is open
                    if (files.empty()) ImGui::TextDisabled("no files in %s", a_item.path.c_str());
                    for (const auto& f : files) {
                        const bool chosen = config::lower(f) == config::lower(value);
                        if (ImGui::Selectable(f.c_str(), chosen) && !chosen && a_fixed.empty()) McmSet(a_modIndex, a_item, f);
                        if (chosen) ImGui::SetItemDefaultFocus();
                        Hovered(a_name + "=" + f, a_help);
                    }
                    ImGui::EndCombo();
                }
            } else if (a_item.control == C::Slider || a_item.control == C::TextInputInt || a_item.control == C::TextInputFloat) {
                const bool isInt = a_item.source == mcm::Source::ModInt || a_item.control == C::TextInputInt;
                float now = 0;
                config::parseFloat(value.empty() ? def : value, now);
                double v = g_editing == a_name ? g_editValue : now;
                int decimals = isInt ? 0 : std::max(mcm::DecimalsIn(def), a_item.step ? mcm::DecimalsOfStep(*a_item.step) : 0);
                if (!isInt && decimals == 0 && !a_item.step) decimals = 2;   // a float with nothing saying how fine: two places
                const auto format = std::format("%.{}f", decimals);
                const bool ranged = a_item.control == C::Slider && a_item.min && a_item.max && *a_item.max > *a_item.min;
                bool moved = false;
                if (ranged) {
                    float f = static_cast<float>(v);
                    moved = ImGui::SliderFloat("##v", &f, static_cast<float>(*a_item.min), static_cast<float>(*a_item.max), format.c_str(),
                        ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
                    v = f;
                } else {
                    float f = static_cast<float>(v), d = 0;
                    config::parseFloat(def, d);
                    moved = ImGui::DragFloat("##v", &f, DragSpeed(d, decimals), 0, 0, format.c_str(), ImGuiSliderFlags_NoInput);
                    v = f;
                }
                if (moved) { g_editing = a_name; g_editValue = v; }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    const auto snapped = mcm::Snapped(v, a_item.min, a_item.max, a_item.step);
                    const auto text = mcm::NumberText(snapped, isInt ? mcm::Source::ModInt : mcm::Source::ModFloat, a_item.step, def);
                    if (a_fixed.empty() && text != value) McmSet(a_modIndex, a_item, text);
                    g_editing.clear();
                } else if (g_editing == a_name && !ImGui::IsItemActive()) {
                    g_editing.clear();
                }
            } else if (value.empty()) {
                ImGui::TextDisabled("empty");
            } else {
                ImGui::TextUnformatted(value.c_str());
            }
            if (!a_fixed.empty()) ImGui::EndDisabled();
            Hovered(a_name, a_help);
        }

        // The mods down the left, each chosen one's pages under it; the page's controls on the right, hidden as its groups say.
        void McmPage(float a_height)
        {
            if (g_mcmStale.exchange(false)) { mcm::Load(); g_mcmNote.clear(); }
            const auto& mods = mcm::Mods();
            std::vector<std::size_t> shown;   // as MCM, a menu whose plugins aren't loaded isn't listed
            for (std::size_t i = 0; i < mods.size(); ++i)
                if (mods[i].missingPlugins.empty()) shown.push_back(i);
            if (shown.empty()) {
                ImGui::BeginChild("mcm", ImVec2(0, a_height));
                ImGui::TextWrapped("No MCM menus in %s\\Config.", GetSettings().mcmFolder.c_str());
                ImGui::EndChild();
                return;
            }
            std::size_t modIndex = shown.front();
            for (const auto i : shown)
                if (mods[i].config.modName == g_mcmMod) modIndex = i;
            if (mods[modIndex].config.modName != g_mcmMod) { g_mcmMod = mods[modIndex].config.modName; g_mcmPage = 0; }

            const float listWidth = ImGui::GetContentRegionAvail().x * 0.32f;
            ImGui::BeginChild("mcm mods", ImVec2(listWidth, a_height), ImGuiChildFlags_Borders);
            for (const auto i : shown) {
                const auto& m = mods[i];
                const auto name = m.problem.empty() ? mcm::Words(m, m.config.displayName) : m.folder;
                ImGui::PushID(m.config.modName.c_str());
                if (ImGui::Selectable(name.c_str(), i == modIndex) && i != modIndex) {
                    g_mcmMod = m.config.modName;
                    g_mcmPage = 0;
                    g_editing.clear();
                    REX::INFO("menu: MCM: {}", m.config.modName);
                }
                Hovered("MCM mod=" + m.config.modName, m.problem.empty() ? std::string{} : "MCM " + m.folder + ": " + m.problem);
                if (i == modIndex && m.problem.empty() && m.config.pages.size() > 1) {
                    ImGui::Indent();
                    for (std::size_t p = 0; p < m.config.pages.size(); ++p) {
                        const auto pageName = mcm::Words(m, m.config.pages[p].name);
                        ImGui::PushID(static_cast<int>(p));
                        if (ImGui::Selectable(pageName.empty() ? "(page)" : pageName.c_str(), p == g_mcmPage) && p != g_mcmPage) {
                            g_mcmPage = p;
                            g_editing.clear();
                            REX::INFO("menu: MCM: {} page {}", m.config.modName, m.config.pages[p].name);
                        }
                        Hovered("MCM page=" + m.config.pages[p].name);
                        ImGui::PopID();
                    }
                    ImGui::Unindent();
                }
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::SameLine();

            const auto& mod = mods[modIndex];
            ImGui::BeginChild("mcm page", ImVec2(0, a_height));
            if (!mod.problem.empty()) {
                ImGui::TextWrapped("%s's MCM menu couldn't be read: %s", mod.folder.c_str(), mod.problem.c_str());
                ImGui::EndChild();
                return;
            }
            if (g_mcmPage >= mod.config.pages.size()) g_mcmPage = 0;
            const auto& page = mod.config.pages[g_mcmPage];
            if (!g_mcmNote.empty()) ImGui::TextColored(kChanged, "%s", g_mcmNote.c_str());
            if (!mod.writeProblem.empty()) ImGui::TextColored(kChanged, "Shown, not changed: %s", mod.writeProblem.c_str());
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("Written at once into %s. The mod reads it when it does: FallUI as its menus open, others at the next start.",
                mod.settingsFile.c_str());
            ImGui::PopTextWrapPos();

            const auto groups = mcm::Groups(page, [&](const mcm::Item& a_it) {
                if (!McmIsFold(a_it)) return mcm::ValueOf(mod, a_it);
                const auto f = g_mcmFolds.find(McmFoldKey(mod, g_mcmPage, static_cast<std::size_t>(&a_it - page.items.data())));
                return std::string(f != g_mcmFolds.end() && f->second ? "1" : "0");
            });
            int table = 0;
            bool inTable = false;
            const auto endTable = [&] { if (inTable) { ImGui::EndTable(); inTable = false; } };
            const auto beginTable = [&] {
                if (inTable) return true;
                inTable = ImGui::BeginTable(std::format("c{}", table++).c_str(), 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg);
                if (inTable) {
                    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 0.52f);
                    ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.30f);
                    ImGui::TableSetupColumn("default", ImGuiTableColumnFlags_WidthStretch, 0.18f);
                }
                return inTable;
            };
            using C = mcm::Control;
            for (std::size_t n = 0; n < page.items.size(); ++n) {
                const auto& it = page.items[n];
                if (!mcm::Shown(it.condition, groups)) continue;
                if (it.control == C::Image || it.control == C::HiddenSwitcher || it.control == C::Empty) continue;
                // A table holds each run of controls; a heading, a gap or a text ends it. Begun and ended outside the control's ID, as a
                // table keeps its own on ImGui's ID stack.
                const bool row = it.control != C::Section && it.control != C::Spacer && it.control != C::Text;
                if (!row) endTable();
                else if (!beginTable()) continue;
                ImGui::PushID(static_cast<int>(n));
                const auto label = mcm::Words(mod, it.text, it.html);
                if (it.control == C::Section) {
                    ImGui::SeparatorText(label.c_str());
                } else if (it.control == C::Spacer) {
                    ImGui::Dummy(ImVec2(0, ImGui::GetTextLineHeight() * static_cast<float>(std::max(it.lines, 1)) * 0.5f));
                } else if (it.control == C::Text) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextUnformatted(label.c_str());
                    ImGui::PopTextWrapPos();
                } else {
                    const std::string name = "MCM." + mod.config.modName + "." + (it.id.empty() ? std::format("#{}", n) : it.id);
                    const auto fixed = McmFixedBecause(mod, it);
                    const auto def = mcm::DefaultOf(mod, it);
                    std::string facts = def.empty() ? std::string{} : ", default " + def;
                    if (!it.key.empty()) facts += std::format(", [{}] {} in {}", it.section, it.key, mod.settingsFile);
                    if (McmIsFold(it)) facts += ", shows or hides the settings it governs, not saved";
                    if (!fixed.empty()) facts += ", " + fixed;
                    const auto helpText = mcm::Words(mod, it.help, true);
                    const auto help = std::format("{}{}{}", label.empty() ? it.id : label, facts, helpText.empty() ? std::string{} : ": " + helpText);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextUnformatted(label.empty() ? it.id.c_str() : label.c_str());
                    ImGui::PopTextWrapPos();
                    if (ImGui::IsItemHovered()) g_help = help;
                    ImGui::TableSetColumnIndex(1);
                    McmValue(modIndex, it, name, help, fixed, McmFoldKey(mod, g_mcmPage, n));
                    ImGui::TableSetColumnIndex(2);
                    const auto value = mcm::ValueOf(mod, it);
                    if (fixed.empty() && !def.empty() && !SameValue(it.source == mcm::Source::ModString ? "string" : "float", value, def)) {
                        if (ImGui::SmallButton("Default")) McmSet(modIndex, it, def);
                        Hovered(name + " default", help);
                    }
                }
                ImGui::PopID();
            }
            endTable();
            ImGui::EndChild();
        }

        // The menu: its pages, then what the setting under the laser does, and saving.
        void Build()
        {
            const auto& style = ImGui::GetStyle();
            Refresh();
            g_help.clear();
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(static_cast<float>(g_w), static_cast<float>(g_h)));   // the picture's palette strip left out
            ImGui::Begin("NGVR", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
            ImGui::TextUnformatted("NGVR");
            ImGui::SameLine();
            ImGui::TextDisabled("hold both sticks in to close, or right B");
            const float helpHeight = ImGui::GetTextLineHeightWithSpacing() * 3;
            const float footer = style.ItemSpacing.y * 2 + 1 + helpHeight + style.ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
            if (ImGui::BeginTabBar("pages")) {
                const bool quick = ImGui::BeginTabItem("Quick");
                Hovered("Quick");
                if (quick) { QuickPage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                const bool calibrate = ImGui::BeginTabItem("Calibrate");
                Hovered("Calibrate");
                if (calibrate) { CalibratePage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                const bool controls = ImGui::BeginTabItem("Controls");
                Hovered("Controls");
                if (controls) { ControlsPage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                const bool performance = ImGui::BeginTabItem("Performance");
                Hovered("Performance");
                if (performance) { PerformancePage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                const bool all = ImGui::BeginTabItem("All settings");
                Hovered("All settings");
                if (all) { AllPage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                if (GetSettings().mcmEnabled) {
                    const bool mcmTab = ImGui::BeginTabItem("MCM");
                    Hovered("MCM");
                    if (mcmTab) { McmPage(ImGui::GetContentRegionAvail().y - footer); ImGui::EndTabItem(); }
                }
                ImGui::EndTabBar();
            }
            ImGui::Separator();
            ImGui::BeginChild("help", ImVec2(0, helpHeight));
            ImGui::PushTextWrapPos(0.0f);
            if (g_help.empty()) ImGui::TextDisabled("Point at a setting to read what it does.");
            else ImGui::TextUnformatted(g_help.c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndChild();
            const auto changed = ChangedSettings();
            ImGui::BeginDisabled(changed == 0);
            if (ImGui::Button("Save")) { REX::INFO("menu: clicked 'Save'"); SaveSettings(); g_commentsStale = true; }
            Hovered("Save");
            ImGui::SameLine();
            if (ImGui::Button("Revert")) { REX::INFO("menu: clicked 'Revert'"); RevertSettings(); g_commentsStale = true; }
            Hovered("Revert");
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Close")) { REX::INFO("menu: clicked 'Close'"); Close("its button"); }
            Hovered("Close");
            ImGui::SameLine();
            if (changed) ImGui::TextColored(kChanged, "%zu %s not saved", changed, changed == 1 ? "change" : "changes");
            else ImGui::TextDisabled("Nothing changed");
            ImGui::End();
            std::scoped_lock l(g_placesMutex);
            g_places.swap(g_placesBuilding);
            g_placesBuilding.clear();
        }

        void PaletteDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_paletteDrawn = a_drawn;
            g_paletteRect = a_rect;
        }

        void NudgeDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_nudgeDrawn = a_drawn;
            g_nudgeRect = a_rect;
        }

        void GunDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_gunDrawn = a_drawn;
            g_gunRect = a_rect;
        }

        // The strip beside the menu, inside an ImGui frame: [Workshop] bPalette from its top, [Workshop] bNudgeBox at its foot, the
        // palette kept above the box.
        void BuildStrip(bool a_palette, bool a_box)
        {
            const float strip = static_cast<float>(kPaletteStrip), h = static_cast<float>(g_h);
            const float boxH = a_box ? std::min(nudgebox::PixelsHigh(strip), h / 3) : 0;
            const auto paletteRect = a_palette ? palette::Build(static_cast<float>(g_w), 0, strip, h - (a_box ? boxH + 8 : 0)) : ui::Rect{};
            const auto boxRect = a_box ? nudgebox::Build(static_cast<float>(g_w), h - boxH, strip, boxH, reinterpret_cast<std::uint64_t>(g_glyphs)) : ui::Rect{};
            PaletteDrawn(a_palette, paletteRect);
            NudgeDrawn(a_box && boxRect.w > 0, boxRect);
            // [GunPalette] in its own strip, right of that one: it's up with the gun drawn, when the workshop's pieces aren't.
            const bool gun = gunpalette::Shown();
            const auto gunRect = gun ? gunpalette::Build(static_cast<float>(g_w + kPaletteStrip), 0, static_cast<float>(kGunStrip), h) : ui::Rect{};
            GunDrawn(gun && gunRect.w > 0, gunRect);
        }

        void SubtitleDrawn(bool a_drawn, ui::Rect a_rect = {}, float a_alpha = 0)
        {
            std::scoped_lock l(g_paletteMutex);
            g_subtitleDrawn = a_drawn;
            g_subtitleRect = a_rect;
            g_subtitleAlpha = a_alpha;
        }

        void OffDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_offDrawn = a_drawn;
            g_offRect = a_rect;
        }

        void GameDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_gameDrawn = a_drawn;
            g_gameRect = a_rect;
        }

        void LabelDrawn(bool a_drawn, ui::Rect a_rect = {}, float a_lines = 0)
        {
            std::scoped_lock l(g_paletteMutex);
            g_labelDrawn = a_drawn;
            g_labelRect = a_rect;
            g_labelLines = a_lines;
        }

        void TestDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_testDrawn = a_drawn;
            g_testRect = a_rect;
        }

        void MeterDrawn(bool a_drawn, ui::Rect a_rect = {})
        {
            std::scoped_lock l(g_paletteMutex);
            g_meterDrawn = a_drawn;
            g_meterRect = a_rect;
        }

        // [PerfMeter]: CPU and GPU, each its milliseconds and a bar of the headset's period (a tick at the period's end), then the frame
        // rate and the refreshes reprojected, then DLSS and the wait, in the game's font and the HUD's colour on dark glass, in the band
        // under the menu's part of the picture. Its box.
        ui::Rect BuildMeter(const perfmeter::Shown& a_m)
        {
            const auto& s = GetSettings();
            ImFont* font = QuickFont();
            const float x0 = 0, y0 = static_cast<float>(g_h), w = static_cast<float>(kMeterWide), h = static_cast<float>(kMeterBand);
            const int rows = 4 + (a_m.wait.empty() ? 0 : 1) + (a_m.atMenus > 0 ? 1 : 0);
            const float size = std::min(s.menuFontSize * 0.75f, h / (static_cast<float>(rows) * 1.12f + 0.8f)), pad = size * 0.4f, row = size * 1.12f;
            const float* hud = panel::HudShows();
            const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            const ImU32 text = IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), 255), dim = IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), 170);
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled({ x0, y0 }, { x0 + w, y0 + h }, IM_COL32(8, 12, 10, 205), size * 0.35f);
            float y = y0 + pad;
            const float label = font->CalcTextSizeA(size, FLT_MAX, 0, "GPU ").x, number = font->CalcTextSizeA(size, FLT_MAX, 0, "00.0 ms ").x;
            const auto bar = [&](const char* a_name, float a_ms) {
                dl->AddText(font, size, { x0 + pad, y }, text, a_name);
                if (a_ms < 0) { dl->AddText(font, size, { x0 + pad + label, y }, dim, "-"); y += row; return; }
                const auto ms = std::format("{:.1f} ms", a_ms);
                dl->AddText(font, size, { x0 + pad + label, y }, text, ms.c_str());
                const float bx = x0 + pad + label + number, bw = w - (bx - x0) - pad, by = y + size * 0.2f, bh = size * 0.62f;
                const float fill = perfmeter::Fill(a_ms, a_m.periodMs), full = bw / 1.25f;   // the bar runs to 125% of the period
                const auto band = perfmeter::BandOf(fill);
                const ImU32 colour = band == perfmeter::Band::kOver ? IM_COL32(235, 70, 55, 255) : band == perfmeter::Band::kTight ? IM_COL32(240, 180, 50, 255) : IM_COL32(90, 210, 110, 255);
                dl->AddRectFilled({ bx, by }, { bx + bw, by + bh }, IM_COL32(255, 255, 255, 30), 2.0f);
                dl->AddRectFilled({ bx, by }, { bx + full * fill, by + bh }, colour, 2.0f);
                dl->AddLine({ bx + full, by - 2 }, { bx + full, by + bh + 2 }, text, 2.0f);
                y += row;
            };
            bar("CPU", a_m.cpuMs);
            bar("GPU", a_m.gpuMs);
            const float fps = a_m.frameMs > 0 ? 1000.0f / a_m.frameMs : 0, hz = a_m.periodMs > 0 ? 1000.0f / a_m.periodMs : 0;
            const auto rate = std::format("{:.0f} of {:.0f} fps, {} reprojected in {:.0f} s", fps, hz, a_m.reprojected, a_m.seconds);
            dl->AddText(font, size, { x0 + pad, y }, a_m.reprojected > 0 ? IM_COL32(240, 180, 50, 255) : text, rate.c_str());
            y += row;
            if (a_m.atMenus > 0) {   // [PerfMeter] bMenusApart
                const auto menus = std::format("{} more at menus and loads", a_m.atMenus);
                dl->AddText(font, size, { x0 + pad, y }, dim, menus.c_str());
                y += row;
            }
            dl->AddText(font, size, { x0 + pad, y }, dim, a_m.dlss.c_str());
            y += row;
            if (!a_m.wait.empty()) { dl->AddText(font, size, { x0 + pad, y }, dim, a_m.wait.c_str()); y += row; }
            return ui::Rect{ x0, y0, w, std::min(h, y - y0 + pad) };
        }

        // [Activate] bBothPrompts: the other hand's prompt in the picture's lower left, as the game's own on the hand has it: what it is,
        // and under it the other hand's lower button and the game's word for what it does, in the game's font and the HUD's colour,
        // on dark glass. Its box. a_top: its top in the picture, as a share of its height. [Activate] bCardPrompt's card for the game's
        // prompt is the same, lower down, with a second line for a second button.
        ui::Rect BuildOffPrompt(const offprompt::Line& a_line, float a_top = 0.55f)
        {
            const auto& s = GetSettings();
            ImFont* font = QuickFont();
            const float size = s.menuFontSize, under = size * 0.85f, pad = size * 0.4f, glyph = size * 1.1f, gap = size * 0.3f;
            const float* hud = a_line.warned ? a_line.tint : panel::HudShows();   // [Activate] bCardWarnColour: the HUD's red where it shows it
            const auto in = [&](float a_alpha) {
                const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                return IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), byte(a_alpha));
            };
            const auto measure = [&](float a_size, const std::string& a_text) { return font->CalcTextSizeA(a_size, FLT_MAX, 0, a_text.c_str()).x; };
            // A button's row: its glyph (its name where the glyphs aren't there; nothing for none) and the word.
            struct Row
            {
                glyphs::Glyph g;
                const std::string* word;
                bool image;
                std::string mark;
                float markW, w;
            };
            const auto rowOf = [&](glyphs::Glyph a_g, const std::string& a_word) {
                Row r{ a_g, &a_word, a_g != glyphs::Glyph::None && g_glyphs != nullptr, {}, 0, 0 };
                if (!r.image && a_g != glyphs::Glyph::None) r.mark = glyphs::Name(a_g);
                r.markW = r.image ? glyph : r.mark.empty() ? 0 : measure(under, r.mark);
                r.w = a_word.empty() ? 0 : r.markW + (r.markW > 0 ? gap : 0) + measure(under, a_word);
                return r;
            };
            const Row rows[2]{ rowOf(a_line.glyph, a_line.verb), rowOf(a_line.glyph2, a_line.verb2) };
            const float nameW = a_line.name.empty() ? 0 : measure(size, a_line.name);
            float widest = nameW;
            int count = 0;
            for (const auto& r : rows)
                if (!r.word->empty()) { widest = std::max(widest, r.w); ++count; }
            const float w = std::min(widest + 2 * pad, static_cast<float>(g_w));
            const float h = pad + (a_line.name.empty() ? 0 : size) + count * (size * 0.2f + glyph) + pad;
            const float top = std::floor(static_cast<float>(g_h) * a_top);   // below the subtitle's line, which takes the top left
            auto* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled(ImVec2(0, top), ImVec2(w, top + h), IM_COL32(0, 0, 0, static_cast<int>(s.subtitlesBackdrop * 255.0f + 0.5f)), size * 0.35f);
            float y = top + pad;
            if (!a_line.name.empty()) {
                dl->AddText(font, size, ImVec2((w - nameW) / 2, y), in(1.0f), a_line.name.c_str());
                y += size + size * 0.2f;
            }
            for (const auto& r : rows) {
                if (r.word->empty()) continue;
                float x = (w - r.w) / 2;
                if (r.image) {
                    unsigned cx = 0, cy = 0;
                    glyphs::Cell(r.g, cx, cy);
                    const float u0 = cx / static_cast<float>(glyphs::kWidth), v0 = cy / static_cast<float>(glyphs::kHeight);
                    const float u1 = u0 + glyphs::kPixels / static_cast<float>(glyphs::kWidth), v1 = v0 + glyphs::kPixels / static_cast<float>(glyphs::kHeight);
                    dl->AddImage(reinterpret_cast<ImTextureID>(g_glyphs), ImVec2(x, y), ImVec2(x + glyph, y + glyph), ImVec2(u0, v0), ImVec2(u1, v1), in(1.0f));
                } else if (!r.mark.empty()) {
                    dl->AddText(font, under, ImVec2(x, y + (glyph - under) / 2), in(1.0f), r.mark.c_str());
                }
                if (r.markW > 0) x += r.markW + gap;
                dl->AddText(font, under, ImVec2(x, y + (glyph - under) / 2), in(0.9f), r.word->c_str());
                y += glyph + size * 0.2f;
            }
            return ui::Rect{ 0, top, w, h };
        }

        // [QuestMarkers] bPlayerMarkerLabel: the marker's name and, under it, its distance, dimmer, each centred, in the game's font and
        // the HUD's colour, on dark glass, at the top of the strip beside the menu's part (the subtitle and the cards can take the whole of
        // that part; the strip is the workshop's, and the label isn't drawn while it's up). Text too wide for the strip is made smaller.
        // Its box, and its height in lines of the name's text as first sized.
        ui::Rect BuildMarkerLabel(const questmarkers::Label& a_label, float& a_lines)
        {
            const auto& s = GetSettings();
            ImFont* font = QuickFont();
            const float strip = static_cast<float>(kPaletteStrip), x0 = static_cast<float>(g_w);
            float size = s.menuFontSize, under = size * 0.8f, pad = size * 0.35f;
            const auto measure = [&](float a_size, const std::string& a_text) { return a_text.empty() ? 0.0f : font->CalcTextSizeA(a_size, FLT_MAX, 0, a_text.c_str()).x; };
            float widest = std::max(measure(size, a_label.name), measure(under, a_label.distance));
            const float room = strip - 2 * pad;
            if (widest > room && widest > 0) {
                const float k = room / widest;
                size *= k; under *= k; widest *= k;
            }
            const float* hud = panel::HudShows();
            const auto in = [&](float a_alpha) {
                const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                return IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), byte(a_alpha));
            };
            const bool two = !a_label.distance.empty() && !a_label.name.empty();
            const float w = std::min(widest + 2 * pad, strip);
            const float h = pad + (a_label.name.empty() ? 0 : size) + (two ? size * 0.15f : 0) + (a_label.distance.empty() ? 0 : under) + pad;
            const float left = x0 + (strip - w) / 2;
            auto* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled(ImVec2(left, 0), ImVec2(left + w, h), IM_COL32(0, 0, 0, static_cast<int>(s.subtitlesBackdrop * 255.0f + 0.5f)), size * 0.35f);
            float y = pad;
            if (!a_label.name.empty()) {
                dl->AddText(font, size, ImVec2(left + (w - measure(size, a_label.name)) / 2, y), in(1.0f), a_label.name.c_str());
                y += size + (two ? size * 0.15f : 0);
            }
            if (!a_label.distance.empty()) dl->AddText(font, under, ImVec2(left + (w - measure(under, a_label.distance)) / 2, y), in(0.85f), a_label.distance.c_str());
            // The panel's height in lines of the name at the menu's own size, so a name made smaller for the strip stays smaller in the world.
            a_lines = h / s.menuFontSize;
            return ui::Rect{ left, 0, w, h };
        }

        // [WeaponTest]: its lines, left-aligned, in the game's font and the HUD's colour on dark glass, at the foot of the strip (the
        // nudge box's place: not drawn while the workshop has the strip); a line saying the build differs in orange. Lines too wide for
        // the strip are all made smaller together. Its box.
        ui::Rect BuildTestPanel(const std::vector<std::string>& a_lines)
        {
            const auto& s = GetSettings();
            ImFont* font = QuickFont();
            const float strip = static_cast<float>(kPaletteStrip), x0 = static_cast<float>(g_w);
            float size = s.menuFontSize * 0.75f, pad = size * 0.4f;
            const auto measure = [&](float a_size, const std::string& a_text) { return a_text.empty() ? 0.0f : font->CalcTextSizeA(a_size, FLT_MAX, 0, a_text.c_str()).x; };
            const float* hud = panel::HudShows();
            const auto in = [&](float a_alpha) {
                const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                return IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), byte(a_alpha));
            };
            const float room = strip - 2 * pad;
            // [WeaponTest] bWrapLines: a line wider than the panel goes on in rows under it, broken between words, at the text's size. Shrunk
            // to fit instead, a long NOK note under "last" made every line too small to read (the user's F10 of 2026-11-22 23:19).
            std::vector<std::pair<std::string, ImU32>> rows;
            for (std::size_t i = 0; i < a_lines.size(); ++i) {
                const auto& line = a_lines[i];
                const ImU32 colour = line.starts_with("BUILD DIFFERS") ? IM_COL32(255, 150, 60, 255) : in(i == 0 ? 1.0f : i + 1 == a_lines.size() ? 0.7f : 0.92f);
                if (!s.weaponTestWrapLines || measure(size, line) <= room) { rows.emplace_back(line, colour); continue; }
                std::string row;
                std::size_t at = 0;
                while (at < line.size()) {
                    const std::size_t space = line.find(' ', at);
                    const std::size_t end = space == std::string::npos ? line.size() : space;
                    const std::string word = line.substr(at, end - at);
                    const std::string longer = row.empty() ? word : row + " " + word;
                    if (!row.empty() && measure(size, longer) > room) {
                        rows.emplace_back(row, colour);
                        row = "  " + word;
                    } else {
                        row = longer;
                    }
                    at = end == line.size() ? end : end + 1;
                }
                if (!row.empty()) rows.emplace_back(row, colour);
            }
            float widest = 0;
            for (const auto& row : rows) widest = std::max(widest, measure(size, row.first));
            if (widest > room && widest > 0) {   // a word wider than the panel, or bWrapLines off
                const float k = room / widest;
                size *= k;
                widest *= k;
            }
            const float w = std::min(widest + 2 * pad, strip);
            const float h = std::min(pad * 2 + size * static_cast<float>(rows.size()), static_cast<float>(g_h));
            const float top = static_cast<float>(g_h) - h;
            auto* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled(ImVec2(x0, top), ImVec2(x0 + w, top + h), IM_COL32(0, 0, 0, static_cast<int>(std::max(s.subtitlesBackdrop, 0.6f) * 255.0f + 0.5f)), size * 0.35f);
            float y = top + pad;
            for (const auto& [row, colour] : rows) {
                dl->AddText(font, size, ImVec2(x0 + pad, y), colour, row.c_str());
                y += size;
            }
            return ui::Rect{ x0, top, w, h };
        }

        // [Subtitles] bOwn: the line in the picture's top left, as the HUD has it: the speaker's name over it, dimmer, each line centred and
        // wrapped to the picture's width, in the game's font ([Quick] sFont) and the HUD's colour, on dark glass; under it, while it can be
        // skipped, the glyph of the control that skips it and SKIP. Its box.
        ui::Rect BuildSubtitle(const subtitles::Line& a_line)
        {
            const auto& s = GetSettings();
            ImFont* font = QuickFont();
            const float size = s.menuFontSize, under = size * 0.8f, pad = size * 0.45f, wrap = static_cast<float>(g_w) - 2 * pad;
            const float* hud = panel::HudShows();
            const auto in = [&](float a_alpha) {
                const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                return IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), byte(a_alpha));
            };
            const auto measure = [&](float a_size, const char* a_from, const char* a_to) { return font->CalcTextSizeA(a_size, FLT_MAX, 0, a_from, a_to).x; };
            // The line broken where it wraps and where it says.
            std::vector<std::pair<const char*, const char*>> lines;
            const char* p = a_line.text.c_str();
            const char* const end = p + a_line.text.size();
            while (p < end) {
                const char* eol = font->CalcWordWrapPositionA(size / font->FontSize, p, end, wrap);
                if (const void* nl = std::memchr(p, '\n', static_cast<std::size_t>(eol - p))) eol = static_cast<const char*>(nl);
                if (eol <= p) eol = p + 1;
                const char* last = eol;
                while (last > p && last[-1] == ' ') --last;
                lines.emplace_back(p, last);
                p = eol;
                while (p < end && (*p == ' ' || *p == '\n')) ++p;
            }
            const bool speaker = s.subtitlesSpeaker && !a_line.speaker.empty();
            const bool skip = a_line.skip && !a_line.skipLabel.empty();
            const bool image = skip && a_line.mark.glyph != glyphs::Glyph::None && g_glyphs;
            const std::string mark = skip && !image ? (a_line.mark.word.empty() ? std::string(glyphs::Name(a_line.mark.glyph)) : a_line.mark.word) : std::string();
            // A glyph with a word after it ([Input] bFlickSkipsLine's stick and DOWN).
            const std::string after = skip && image ? a_line.mark.word : std::string();
            const float glyph = size * 1.1f, gap = size * 0.3f;
            const float markW = image ? glyph + (after.empty() ? 0.0f : gap * 0.5f + measure(under, after.c_str(), nullptr)) : skip ? measure(under, mark.c_str(), nullptr) : 0;
            const float rowW = skip ? markW + gap + measure(under, a_line.skipLabel.c_str(), nullptr) : 0;
            float widest = std::max(rowW, speaker ? measure(under, a_line.speaker.c_str(), nullptr) : 0.0f);
            for (const auto& [a, b] : lines) widest = std::max(widest, measure(size, a, b));
            const float w = std::min(widest + 2 * pad, static_cast<float>(g_w));
            const float h = pad + (speaker ? under + size * 0.15f : 0) + size * static_cast<float>(lines.size()) + (skip ? size * 0.3f + glyph : 0) + pad;
            auto* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled(ImVec2(0, 0), ImVec2(w, h), IM_COL32(0, 0, 0, static_cast<int>(s.subtitlesBackdrop * 255.0f + 0.5f)), size * 0.35f);
            float y = pad;
            if (speaker) {
                dl->AddText(font, under, ImVec2((w - measure(under, a_line.speaker.c_str(), nullptr)) / 2, y), in(0.75f), a_line.speaker.c_str());
                y += under + size * 0.15f;
            }
            for (const auto& [a, b] : lines) {
                dl->AddText(font, size, ImVec2((w - measure(size, a, b)) / 2, y), in(1.0f), a, b);
                y += size;
            }
            if (skip) {
                y += size * 0.3f;
                float x = (w - rowW) / 2;
                if (image) {
                    unsigned cx = 0, cy = 0;
                    glyphs::Cell(a_line.mark.glyph, cx, cy);
                    const float u0 = cx / static_cast<float>(glyphs::kWidth), v0 = cy / static_cast<float>(glyphs::kHeight);
                    const float u1 = u0 + glyphs::kPixels / static_cast<float>(glyphs::kWidth), v1 = v0 + glyphs::kPixels / static_cast<float>(glyphs::kHeight);
                    dl->AddImage(reinterpret_cast<ImTextureID>(g_glyphs), ImVec2(x, y), ImVec2(x + glyph, y + glyph), ImVec2(u0, v0), ImVec2(u1, v1), in(1.0f));
                    if (!after.empty()) dl->AddText(font, under, ImVec2(x + glyph + gap * 0.5f, y + (glyph - under) / 2), in(1.0f), after.c_str());
                } else {
                    dl->AddText(font, under, ImVec2(x, y + (glyph - under) / 2), in(1.0f), mark.c_str());
                }
                x += markW + gap;
                dl->AddText(font, under, ImVec2(x, y + (glyph - under) / 2), in(0.9f), a_line.skipLabel.c_str());
            }
            return ui::Rect{ 0, 0, w, h };
        }

        // [Workshop] bPalette or bNudgeBox, or [Subtitles] bOwn's line, with no menu open: a frame of its own, with them alone in it.
        void PaletteFrame(ID3D11DeviceContext* a_ctx, bool a_palette, bool a_box, const subtitles::Line* a_line = nullptr, const offprompt::Line* a_off = nullptr,
            const offprompt::Line* a_game = nullptr, const questmarkers::Label* a_label = nullptr, const weapontest::Status* a_test = nullptr,
            const perfmeter::Shown* a_meter = nullptr)
        {
            const auto now = std::chrono::steady_clock::now();
            const float dt = g_last.time_since_epoch().count() ? std::chrono::duration<float>(now - g_last).count() : 1.0f / 72.0f;
            g_last = now;
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            io.AddMouseButtonEvent(0, false);
            io.DisplaySize = ImVec2(static_cast<float>(g_texW), static_cast<float>(g_texH));
            io.DeltaTime = std::clamp(dt, 1e-4f, 0.1f);
            ImGui_ImplDX11_NewFrame();
            ImGui::NewFrame();
            BuildStrip(a_palette, a_box);
            if (a_line) SubtitleDrawn(true, BuildSubtitle(*a_line), a_line->alpha);
            else SubtitleDrawn(false);
            if (a_off) OffDrawn(true, BuildOffPrompt(*a_off));
            else OffDrawn(false);
            if (a_game) GameDrawn(true, BuildOffPrompt(*a_game, 0.76f));
            else GameDrawn(false);
            if (a_label && !a_palette && !a_box) {
                float lines = 0;
                const auto rect = BuildMarkerLabel(*a_label, lines);
                LabelDrawn(true, rect, lines);
            } else {
                LabelDrawn(false);
            }
            if (a_test && !a_palette && !a_box) TestDrawn(true, BuildTestPanel(a_test->lines));
            else TestDrawn(false);
            if (a_meter) MeterDrawn(true, BuildMeter(*a_meter));
            else MeterDrawn(false);
            ImGui::Render();
            Render(a_ctx);
        }
    }

    namespace
    {
        // [Input] bOwnKeyboard: the keyboard in the picture's top kKeysHigh rows: what it's for, the text with a caret, and the keys, each
        // an ImGui button the laser clicks (KeyboardLogic.h Press), Shift and Caps lit while on. Done or Cancel closes it with the answer.
        void BuildKeys()
        {
            const auto& style = ImGui::GetStyle();
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(static_cast<float>(g_w), static_cast<float>(kKeysHigh)));
            ImGui::Begin("NGVR keyboard", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
            keyboard::Typing t;
            std::string title;
            { std::scoped_lock l(g_keysMutex); t = g_typing; title = g_keysTitle; }
            ImGui::TextDisabled("%s", title.c_str());
            if (t.limit > 0) {
                ImGui::SameLine();
                ImGui::TextDisabled("  %zu of %u", keyboard::Chars(t.text), t.limit);
            }
            const float line = ImGui::GetTextLineHeightWithSpacing();
            ImGui::BeginChild("typed", ImVec2(0, line + style.WindowPadding.y * 2), true);
            const std::string shown = t.text + "_";
            ImGui::TextUnformatted(shown.c_str());
            ImGui::EndChild();
            const auto& rows = keyboard::Layout();
            float units = 0;
            for (const auto& k : rows[0]) units += k.width;
            const float across = static_cast<float>(g_w) - 2 * style.WindowPadding.x;
            const float unit = (across - (static_cast<float>(rows[0].size()) - 1) * style.ItemSpacing.x) / units;
            const float keyH = std::max(line, (ImGui::GetContentRegionAvail().y - (static_cast<float>(rows.size()) - 1) * style.ItemSpacing.y) / static_cast<float>(rows.size()));
            int answer = 0;
            for (std::size_t r = 0; r < rows.size(); ++r) {
                for (std::size_t c = 0; c < rows[r].size(); ++c) {
                    const auto& k = rows[r][c];
                    if (c) ImGui::SameLine();
                    const bool lit = (k.kind == keyboard::KeyKind::Shift && t.shift) || (k.kind == keyboard::KeyKind::Caps && t.caps);
                    if (lit) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
                    const std::string label = std::string(keyboard::Face(k, t)) + "##" + keyboard::KeyLabel(r, c);
                    const float w = unit * k.width + (k.width - 1) * style.ItemSpacing.x;
                    if (ImGui::Button(label.c_str(), ImVec2(w, keyH)) && answer == 0) {
                        answer = keyboard::Press(t, k);
                        REX::INFO("menu: keyboard key '{}' ({}): '{}'", keyboard::Face(k, g_typing), keyboard::KeyLabel(r, c), t.text);
                    }
                    if (lit) ImGui::PopStyleColor();
                    Hovered(keyboard::KeyLabel(r, c));
                }
            }
            ImGui::End();
            {
                std::scoped_lock l(g_keysMutex);
                g_typing = t;
                if (answer == 1) g_keysText = t.text;
            }
            if (answer == 1) {
                g_keysResult = 1;
                Close("its Done");
            } else if (answer == 2) {
                Close("its Cancel");
            }
            std::scoped_lock l(g_placesMutex);
            g_places.swap(g_placesBuilding);
            g_placesBuilding.clear();
        }
    }

    void OpenKeys(std::string a_title, std::string a_text, std::uint32_t a_limit)
    {
        {
            std::scoped_lock l(g_keysMutex);
            g_typing = keyboard::Typing{ std::move(a_text), a_limit };
            g_keysTitle = std::move(a_title);
            g_keysText.clear();
        }
        if (g_open) Close("the keyboard's opening over it");
        g_keysResult = 0;
        g_quick = false;
        g_keys = true;
        g_opening = true;
        g_open = true;
        REX::INFO("menu: opening the keyboard ([Input] bOwnKeyboard)");
    }

    int KeysResult(std::string& a_text)
    {
        const int result = g_keysResult.exchange(0);
        if (result == 1) { std::scoped_lock l(g_keysMutex); a_text = g_keysText; }
        return result;
    }

    void CloseKeys(std::string_view a_why)
    {
        if (g_open && g_keys) Close(a_why);
        g_keysResult = 0;   // taken down from outside: no answer to give
    }

    bool KeysOpen() { return g_open && g_keys; }

    void Toggle()
    {
        if (g_open) { Close("the hold"); return; }
        if (panel::Up()) { Tell("Close the game's menu first"); return; }
        g_quick = false;
        g_keys = false;
        g_mcmStale = true;   // the mods' MCM files read again as its tab shows: they may have changed since
        g_opening = true;
        g_open = true;
        REX::INFO("menu: opening");
    }

    bool IsOpen() { return g_open; }

    void ToggleQuick(int a_hand)
    {
        if (g_open) {
            if (g_quick) Close("the stick click");
            return;   // not over the settings
        }
        if (!GetSettings().quickEnabled) return;
        if (panel::Up()) {
            // [Quick] bFavouriteWheel: in the Pip-Boy, the click favourites the item picked in the inventory, as RB would; the cross that
            // shows opens the wheel (quick::WatchFavouriting). The click never reaches the game, so it can't press RB twice.
            if (GetSettings().quickFavouriteWheel) quick::OpenFavouritesCross("the quick menu's click");   // it checks for the Pip-Boy, on the UI thread
            return;
        }
        g_quick = true;
        const int at = AheadOf(a_hand);
        g_quickHand = at;
        g_opening = true;
        g_open = true;
        REX::INFO("menu: opening the quick menu ahead of the {} hand", at == 0 ? "left" : "right");
    }

    bool QuickOpen() { return g_open && g_quick; }

    void OpenQuick(int a_hand)
    {
        if (!g_open) ToggleQuick(a_hand);
    }

    void OpenQuickOver(int a_hand)
    {
        if (g_open || !GetSettings().quickEnabled) return;
        g_quick = true;
        const int at = AheadOf(a_hand);
        g_quickHand = at;
        g_opening = true;
        g_open = true;
        REX::INFO("menu: opening the quick menu over the game's menu, ahead of the {} hand", at == 0 ? "left" : "right");
    }

    void CloseQuick(std::string_view a_why)
    {
        if (g_open && g_quick) Close(a_why);
    }

    ImFont* QuickFont() { return g_quickFont ? g_quickFont : ImGui::GetFont(); }

    std::optional<math::Vec3> PointOf(std::string_view a_label, float a_du, float a_dv)
    {
        if (!g_open || !g_placed) return std::nullopt;
        Place p;
        {
            std::scoped_lock l(g_placesMutex);
            const auto at = g_places.find(std::string(a_label));
            if (at == g_places.end()) return std::nullopt;
            p = at->second;
        }
        const float u = (p.u0 + p.u1) * 0.5f + a_du, v = (p.v0 + p.v1) * 0.5f + a_dv;
        return math::Add(g_pose.centre, math::Add(math::Scale(g_pose.right, (u - 0.5f) * g_pose.width), math::Scale(g_pose.up, (0.5f - v) * g_pose.height)));
    }

    void Update(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, const Frame& a_frame)
    {
        if (g_clearHovered.exchange(false)) { g_hovered.clear(); g_hoveredLogged.clear(); }
        quick::WatchFavouriting();   // [Quick] bFavouriteWheel
        // [Workshop] bPalette first: it's up with or without a menu, but not while the settings menu has the whole picture.
        palette::Update(a_frame, g_open && !g_quick);
        nudgebox::Update(g_open && !g_quick);
        gunpalette::Update(a_frame, g_open);   // [GunPalette]: not with NGVR's menu or the quick menu open
        const bool paletteUp = palette::Shown(), boxUp = nudgebox::Shown(), gunUp = gunpalette::Shown();
        if (!g_open) {
            subtitles::Line line;
            const bool subtitle = subtitles::Current(line);
            offprompt::Line offLine, gameLine;   // [Activate] bBothPrompts, bCardPrompt
            const bool off = offprompt::Current(offLine);
            const bool game = offprompt::Current(gameLine, offprompt::Which::Game);
            // [QuestMarkers] bPlayerMarkerLabel, in the strip: not while the workshop's palette or nudge box has it.
            questmarkers::Label labelLine;
            const bool label = !paletteUp && !boxUp && questmarkers::CurrentLabel(labelLine);
            // [WeaponTest]'s panel, at the strip's foot: likewise.
            weapontest::Status testLines;
            const bool test = !paletteUp && !boxUp && weapontest::Current(testLines);
            // [PerfMeter]: beside the off hand, where the palette goes, so not while it's up, nor with a game menu up
            perfmeter::Shown meterNow;
            const bool meter = perfmeter::Current(meterNow, paletteUp || panel::Up());
            bool others = false;   // the picture still has a palette or nudge box that's now gone: drawn again, without them
            { std::scoped_lock l(g_paletteMutex); others = g_paletteDrawn || g_nudgeDrawn || g_gunDrawn; }
            // Drawn already: each of the line and the prompt as it was drawn, or gone and not drawn.
            const bool lineSame = subtitle ? g_subtitleDrawn && line.serial == g_subtitleSerial : !g_subtitleDrawn;
            const bool offSame = off ? g_offDrawn && offLine.serial == g_offSerial : !g_offDrawn;
            const bool gameSame = game ? g_gameDrawn && gameLine.serial == g_gameSerial : !g_gameDrawn;
            const bool labelSame = label ? g_labelDrawn && labelLine.serial == g_labelSerial : !g_labelDrawn;
            const bool testSame = test ? g_testDrawn && testLines.serial == g_testSerial : !g_testDrawn;
            const bool meterSame = meter ? g_meterDrawn && meterNow.serial == g_meterSerial : !g_meterDrawn;
            if ((subtitle || off || game || label || test || meter) && !paletteUp && !boxUp && !gunUp && !others && lineSame && offSame && gameSame && labelSame && testSame && meterSame) return;
            g_subtitleSerial = subtitle ? line.serial : 0;
            g_offSerial = off ? offLine.serial : 0;
            g_gameSerial = game ? gameLine.serial : 0;
            g_labelSerial = label ? labelLine.serial : 0;
            g_testSerial = test ? testLines.serial : 0;
            g_meterSerial = meter ? meterNow.serial : 0;
            if ((paletteUp || boxUp || gunUp || subtitle || off || game || label || test || meter) && Start(a_device, a_ctx))
                PaletteFrame(a_ctx, paletteUp, boxUp, subtitle ? &line : nullptr, off ? &offLine : nullptr, game ? &gameLine : nullptr, label ? &labelLine : nullptr,
                    test ? &testLines : nullptr, meter ? &meterNow : nullptr);
            else { PaletteDrawn(false); NudgeDrawn(false); GunDrawn(false); SubtitleDrawn(false); OffDrawn(false); GameDrawn(false); LabelDrawn(false); TestDrawn(false); MeterDrawn(false); }
            return;
        }
        SubtitleDrawn(false);
        OffDrawn(false);
        GameDrawn(false);
        LabelDrawn(false);
        TestDrawn(false);
        MeterDrawn(false);
        const auto& s = GetSettings();
        const bool quick = g_quick;
        const bool keys = g_keys;   // [Input] bOwnKeyboard: over the game's menu that asked for text, so not closed by it
        if (!quick && !keys && !s.menuEnabled) { Close("[Menu] bEnabled is off"); return; }
        if (quick && !s.quickEnabled) { Close("[Quick] bEnabled is off"); return; }
        if (panel::Up() && !(quick && quick::Assigning()) && !keys) { Close("a game menu came up"); return; }
        if (!Start(a_device, a_ctx)) { Close("it couldn't start"); return; }
        const auto now = std::chrono::steady_clock::now();
        const float dt = g_last.time_since_epoch().count() ? std::chrono::duration<float>(now - g_last).count() : 1.0f / 72.0f;
        g_last = now;
        const std::uint32_t buttons[2]{ a_frame.hand[0].buttons, a_frame.hand[1].buttons };
        g_headY = a_frame.head.valid ? a_frame.head.pos[1] : -1.0f;
        if (g_opening.exchange(false)) {
            g_placed = false;
            g_drawn = false;
            g_haveCursor = false;
            g_hold = {};
            Arm(g_buttons, buttons);
        }
        // The quick menu's wheel is the picture's top left square, drawn over the world with its alpha.
        const int side = std::min(g_w, g_h);
        if (!g_placed && a_frame.head.valid) {
            const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
            if (quick) {
                // [Quick] fDepth ahead of the hand that opened it (left-handed the laser's, AheadOf) along the head's heading, fLift above it,
                // facing the head, as PALM puts its wheel ahead of the opening hand.
                const auto& hand = a_frame.hand[std::clamp(g_quickHand.load(), 0, 1)];
                const auto from = hand.pose.valid ? PosOf(hand.pose) : PosOf(a_frame.head);
                g_pose = ui::PlacePanel(from, forward, s.quickDepth, s.quickLift, s.quickWidth, 1.0f);
                quick::Opened();
            } else if (keys) {
                // [Input] bOwnKeyboard: where SteamVR's would be, fKeyboardDistance ahead along the heading and fKeyboardDrop below the eyes.
                g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.keyboardDistance > 0 ? s.keyboardDistance : 0.6f, -s.keyboardDrop, s.keyboardOwnWidth,
                    static_cast<float>(g_w) / static_cast<float>(kKeysHigh));
                // Tilted back to face the eyes, its top edge further away, as a keyboard on a desk is to you.
                const auto toEyes = math::Normalized(math::Sub(PosOf(a_frame.head), g_pose.centre));
                g_pose.up = math::Normalized(math::Cross(toEyes, g_pose.right));
                if (g_pose.up.y < 0) g_pose.up = math::Scale(g_pose.up, -1.0f);
            } else {
                g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.menuDepth, s.menuLift, s.menuWidth, static_cast<float>(g_w) / static_cast<float>(g_h));
            }
            g_placed = true;
            REX::INFO("menu: open, {:.2f} m wide at ({:.2f} {:.2f} {:.2f})", quick ? s.quickWidth : s.menuWidth, g_pose.centre.x, g_pose.centre.y, g_pose.centre.z);
        }
        if (!g_placed) return;
        // [Menu] fWidth takes effect at once, about the middle; fDepth and fLift at the next opening, so it doesn't move away as it's used.
        g_pose.width = quick ? s.quickWidth : keys ? s.keyboardOwnWidth : s.menuWidth;
        g_pose.height = quick ? s.quickWidth : keys ? s.keyboardOwnWidth * static_cast<float>(kKeysHigh) / static_cast<float>(g_w)
                                                    : s.menuWidth * static_cast<float>(g_h) / static_cast<float>(g_w);
        const Step step = StepButtons(g_buttons, buttons);
        if (step.pressed[1] & kB) {
            // [Workshop] bNudgeBLeaves: in workshop mode with nudge mode on, the right B that shuts the quick menu switches nudge mode off
            // too (Workshop.cpp then puts down what's held, bNudgeOffPlaces). The user's play test, 2026-11-19, item 7.
            if (quick && s.workshopNudgeBLeaves && workshop::Nudging() && workshop::InMode()) {
                ApplySetting("Workshop", "bNudge", "0");
                REX::INFO("menu: the quick menu's right B: nudge mode off ([Workshop] bNudgeBLeaves)");
            }
            Close("right B");
            return;
        }

        // The laser, from [Laser] iHand, as the game's panel has it.
        const int hand = s.laserHandAt;
        const auto& c = a_frame.hand[hand];
        auto& io = ImGui::GetIO();
        g_laserShows = c.tracked && c.pose.valid;
        g_hit = {};
        if (g_laserShows) {
            g_laserFrom = PosOf(c.pose);
            const auto dir = ui::LaserDirection(MatOf(c.pose), s.laserPitch);
            g_hit = ui::HitPanel(g_laserFrom, dir, g_pose);
            g_laserTo = math::Add(g_laserFrom, math::Scale(dir, g_hit.hit ? g_hit.distance : s.laserMissLength));
        }
        const bool down = (step.held[hand] & kTrigger) != 0;
        if (quick) {
            // The wheel takes the laser's point on it and the trigger's press itself: no ImGui window, only its draw list.
            if (g_hit.hit) {
                const auto px = ToPixels(g_hit.u, g_hit.v, side, side);
                g_cursor = ui::SmoothCursor(g_cursor, ui::Cursor{ px.x, px.y }, s.laserSmoothing, s.laserSnapPixels, g_haveCursor);
                g_haveCursor = true;
            } else {
                g_haveCursor = false;
            }
            std::optional<std::pair<float, float>> at;
            if (g_hit.hit) at = std::pair{ g_cursor.x / static_cast<float>(side), g_cursor.y / static_cast<float>(side) };
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            io.AddMouseButtonEvent(0, false);
            io.DisplaySize = ImVec2(static_cast<float>(g_texW), static_cast<float>(g_texH));
            io.DeltaTime = std::clamp(dt, 1e-4f, 0.1f);
            ImGui_ImplDX11_NewFrame();
            ImGui::NewFrame();
            const auto wheel = quick::Build(static_cast<float>(side), at, (step.pressed[hand] & kTrigger) != 0);
            BuildStrip(paletteUp, boxUp);
            ImGui::Render();
            Render(a_ctx);
            g_drawn = true;
            {
                std::scoped_lock l(g_placesMutex);
                g_places.clear();
                for (const auto& [label, p] : wheel.places) {
                    g_places[label] = Place{ p.u0, p.v0, p.u1, p.v1 };
                    if (std::find(g_placesLogged.begin(), g_placesLogged.end(), label) != g_placesLogged.end()) continue;
                    g_placesLogged.push_back(label);
                    REX::INFO("menu: '{}' is at u {:.3f}..{:.3f} v {:.3f}..{:.3f}", label, p.u0, p.u1, p.v0, p.v1);
                }
            }
            g_hovered = wheel.hovered;
            if (wheel.close) { Close(wheel.hovered == "Cancel" ? "Cancel" : "a choice"); return; }
            if (g_hovered != g_hoveredLogged) {
                g_hoveredLogged = g_hovered;
                REX::INFO("menu: laser on '{}', u {:.3f} v {:.3f}", g_hovered, g_hit.u, g_hit.v);
            }
            return;
        }
        // [Laser] fSmoothing, fSnapPixels and fClickSlopPixels, taken here as the menu picture's pixels.
        if (g_hit.hit) {
            const auto px = ToPixels(g_hit.u, g_hit.v, g_w, keys ? kKeysHigh : g_h);
            g_cursor = ui::SmoothCursor(g_cursor, ui::Cursor{ px.x, px.y }, s.laserSmoothing, s.laserSnapPixels, g_haveCursor);
            g_haveCursor = true;
            const auto at = ui::HoldForClick(g_hold, g_cursor, down, s.laserClickSlop);
            io.AddMousePosEvent(at.x, at.y);
        } else {
            g_haveCursor = false;
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
        io.AddMouseButtonEvent(0, down);
        if (const float wheel = WheelNotches(input::StickWith(a_frame, input::StickRole::Turn).y, s.stickDeadzone, s.menuScrollSpeed, dt); wheel != 0) io.AddMouseWheelEvent(0, wheel);

        io.DisplaySize = ImVec2(static_cast<float>(g_texW), static_cast<float>(g_texH));
        io.DeltaTime = std::clamp(dt, 1e-4f, 0.1f);
        g_hovered.clear();
        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
        if (keys) BuildKeys();
        else Build();
        ImGui::Render();
        Render(a_ctx);
        g_drawn = true;
        PaletteDrawn(false);
        NudgeDrawn(false);
        GunDrawn(false);
        if (g_open && g_help != g_helpLogged) {
            g_helpLogged = g_help;
            if (!g_help.empty()) REX::INFO("menu: help: {}", g_help.substr(0, 200));
        }
        if (g_open && g_hovered != g_hoveredLogged) {   // a button may have closed it
            g_hoveredLogged = g_hovered;
            REX::INFO("menu: laser on '{}', u {:.3f} v {:.3f}", g_hovered, g_hit.u, g_hit.v);
        }
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_open || !g_ready || !g_placed || !g_drawn || !a_eye || !hs) return;
        const auto& s = GetSettings();
        const auto& e = hs->Eye(a_eyeIndex);
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(g_pose, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        if (g_quick) {
            const float side = static_cast<float>(std::min(g_w, g_h));
            const float square[4]{ 0, 0, side, side };
            // ImGui draws over a target cleared to nothing (above), so the picture is premultiplied: blended as it is, its colours are ImGui's.
            blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, square, 1.0f, false, nullptr, true);
        } else {
            const float menu[4]{ 0, 0, static_cast<float>(g_w), static_cast<float>(g_keys ? kKeysHigh : g_h) };   // not the palette's strip
            blit::DrawQuad(a_ctx, g_tex, a_eye, clip, false, false, menu);
        }
        if (!g_laserShows) return;
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        ui::BeamCorners(g_laserFrom, g_laserTo, eyePos, s.laserBeamWidth * 0.5f, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        if (g_hit.hit) {
            ui::PanelPose dot = g_pose;
            dot.centre = g_laserTo;
            dot.width = dot.height = s.laserDotSize * std::clamp(g_hit.distance / std::max(s.menuDepth, 0.1f), 0.05f, 2.0f);   // [Laser] fDotSize is its size at the menu's own depth
            ui::PanelCorners(dot, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        }
    }

    void DrawSubtitles(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        ui::Rect rect;
        float alpha = 0;
        {
            std::scoped_lock l(g_paletteMutex);
            if (!g_subtitleDrawn) return;
            rect = g_subtitleRect;
            alpha = g_subtitleAlpha;
        }
        if (!(rect.w > 0 && rect.h > 0 && g_w > 0) || alpha <= 0) return;
        const auto& s = GetSettings();
        const float width = s.subtitlesWidth * rect.w / static_cast<float>(g_w);
        ui::PanelPose pose;
        if (!subtitles::Pose(a_frame, a_eyeIndex, width, width * rect.h / rect.w, pose)) return;
        const auto& e = hs->Eye(a_eyeIndex);
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(pose, corners);
        panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), e, clip);
        const float src[4]{ rect.x, rect.y, rect.w, rect.h };
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, alpha, false, nullptr, true);
    }

    void DrawOffPrompt(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        // [Activate] bBothPrompts' card on the other hand, and bCardPrompt's for the game's prompt on the hand with the pick.
        for (const auto which : { offprompt::Which::Other, offprompt::Which::Game }) {
            ui::Rect rect;
            {
                std::scoped_lock l(g_paletteMutex);
                if (!(which == offprompt::Which::Game ? g_gameDrawn : g_offDrawn)) continue;
                rect = which == offprompt::Which::Game ? g_gameRect : g_offRect;
            }
            // Shows, not Up: bBothPromptsSameCard's card on the other hand isn't up as its own, so it wasn't drawn (bcs1: with the right
            // hand on the bench too, the left's card never showed; the user's play test of 2026-11-22c, item 9).
            if (!(rect.w > 0 && rect.h > 0 && g_w > 0) || !offprompt::Shows(which)) continue;
            const auto& s = GetSettings();
            const float width = s.pickBothWidth * rect.w / static_cast<float>(g_w);
            ui::PanelPose pose;
            if (!offprompt::Pose(a_frame, width, width * rect.h / rect.w, pose, which)) continue;
            const auto& e = hs->Eye(a_eyeIndex);
            math::Vec3 corners[4];
            float clip[4][4];
            ui::PanelCorners(pose, corners);
            panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), e, clip);
            const float src[4]{ rect.x, rect.y, rect.w, rect.h };
            blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, 1.0f, false, nullptr, true);
        }
    }

    void DrawMarkerLabel(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        ui::Rect rect;
        float lines = 0;
        {
            std::scoped_lock l(g_paletteMutex);
            if (!g_labelDrawn) return;
            rect = g_labelRect;
            lines = g_labelLines;
        }
        if (!(rect.w > 0 && rect.h > 0 && lines > 0)) return;
        ui::PanelPose pose;
        if (!questmarkers::LabelPose(a_frame, rect.w / rect.h, lines, pose)) return;
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(pose, corners);
        panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), hs->Eye(a_eyeIndex), clip);
        const float src[4]{ rect.x, rect.y, rect.w, rect.h };
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, GetSettings().questMarkerAlpha, false, nullptr, true);
        static bool s_said = false;
        if (!s_said && a_eyeIndex == 0) {
            s_said = true;
            REX::INFO("quest markers: the label drawn {:.2f} m wide, {:.2f} m high, {:.1f} m off ([QuestMarkers] bPlayerMarkerLabel)", pose.width, pose.height,
                math::Length(math::Sub(pose.centre, PosOf(a_frame.head))));
        }
    }

    void DrawWeaponTest(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        ui::Rect rect;
        {
            std::scoped_lock l(g_paletteMutex);
            if (!g_testDrawn) return;
            rect = g_testRect;
        }
        if (!(rect.w > 0 && rect.h > 0)) return;
        const float width = GetSettings().weaponTestWidth * rect.w / static_cast<float>(kPaletteStrip);
        ui::PanelPose pose;
        if (!weapontest::Pose(a_frame, a_eyeIndex, width, width * rect.h / rect.w, pose)) return;
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(pose, corners);
        panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), hs->Eye(a_eyeIndex), clip);
        const float src[4]{ rect.x, rect.y, rect.w, rect.h };
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, 1.0f, false, nullptr, true);
        static bool s_said = false;
        if (!s_said && a_eyeIndex == 0) {
            s_said = true;
            REX::INFO("weapon test: the panel drawn {:.2f} m wide, {:.2f} m high, {:.2f} m off", pose.width, pose.height, math::Length(math::Sub(pose.centre, PosOf(a_frame.head))));
        }
    }

    void DrawPerfMeter(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        ui::Rect rect;
        {
            std::scoped_lock l(g_paletteMutex);
            if (!g_meterDrawn) return;
            rect = g_meterRect;
        }
        if (!(rect.w > 0 && rect.h > 0)) return;
        const float width = GetSettings().perfMeterWidth;
        ui::PanelPose pose;
        if (!perfmeter::PoseOf(a_frame, width, width * rect.h / rect.w, pose)) return;
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(pose, corners);
        panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), hs->Eye(a_eyeIndex), clip);
        const float src[4]{ rect.x, rect.y, rect.w, rect.h };
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, 1.0f, false, nullptr, true);
    }

    void DrawNudgeBox(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        ui::Rect rect;
        {
            std::scoped_lock l(g_paletteMutex);
            if (!g_nudgeDrawn) return;
            rect = g_nudgeRect;
        }
        ui::PanelPose pose;
        if (!(rect.w > 0 && rect.h > 0) || !nudgebox::PoseOf(a_frame, pose)) return;
        math::Vec3 corners[4];
        float clip[4][4];
        ui::PanelCorners(pose, corners);
        panel::EyeClip(corners, PosOf(a_frame.head), MatOf(a_frame.head), hs->Eye(a_eyeIndex), clip);
        const float src[4]{ rect.x, rect.y, rect.w, rect.h };
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, 1.0f, false, nullptr, true);
    }

    void DrawPalette(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        auto* hs = GetHeadset();
        if (!g_ready || !a_eye || !hs || !a_frame.head.valid) return;
        bool workshopDrawn = false, gunDrawn = false;
        ui::Rect workshopRect, gunRect;
        {
            std::scoped_lock l(g_paletteMutex);
            workshopDrawn = g_paletteDrawn;
            workshopRect = g_paletteRect;
            gunDrawn = g_gunDrawn;
            gunRect = g_gunRect;
        }
        const auto& s = GetSettings();
        const auto& e = hs->Eye(a_eyeIndex);
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        // [Workshop] bPalette's on the off hand, [GunPalette]'s on the gun hand, each from its part of the picture.
        const auto one = [&](const ui::Rect& a_rect, bool (*a_poseOf)(const Frame&, ui::PanelPose&), bool (*a_tipShown)(const Frame&, math::Vec3&)) {
            ui::PanelPose pose;
            if (!(a_rect.w > 0 && a_rect.h > 0) || !a_poseOf(a_frame, pose)) return;
            math::Vec3 corners[4];
            float clip[4][4];
            ui::PanelCorners(pose, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            const float src[4]{ a_rect.x, a_rect.y, a_rect.w, a_rect.h };
            blit::DrawQuad(a_ctx, g_tex, a_eye, clip, true, false, src, 1.0f, false, nullptr, true);
            // The fingertip as a dot while it's near, so you can see where a poke will land.
            math::Vec3 tip;
            if (!(s.workshopPaletteTipDot > 0) || !a_tipShown(a_frame, tip)) return;
            ui::PanelPose dot = pose;
            dot.centre = tip;
            dot.width = dot.height = s.workshopPaletteTipDot;
            ui::PanelCorners(dot, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        };
        if (workshopDrawn) one(workshopRect, &palette::PoseOf, &palette::TipShown);
        if (gunDrawn) one(gunRect, &gunpalette::PoseOf, &gunpalette::TipShown);
    }
}
