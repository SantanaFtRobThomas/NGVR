#include "Menu.h"
#include "Blit.h"
#include "Camera.h"
#include "Config.h"
#include "Hands.h"
#include "MenuLogic.h"
#include "Panel.h"
#include "UiLogic.h"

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

        // ImGui and the picture it draws into: made the first time the menu opens, kept for good.
        bool                    g_ready = false, g_failed = false;
        ID3D11Texture2D*        g_tex = nullptr;
        ID3D11RenderTargetView* g_rtv = nullptr;
        int                     g_w = 0, g_h = 0;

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
        std::string   g_hovered, g_hoveredLogged;   // what the laser is on, for the logs of unattended runs

        math::Mat3 MatOf(const Pose& a_p)
        {
            math::Mat3 m;
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m.m[r][c] = a_p.rot[r][c];
            return m;
        }
        math::Vec3 PosOf(const Pose& a_p) { return { a_p.pos[0], a_p.pos[1], a_p.pos[2] }; }

        void Tell(std::string a_text)
        {
            REX::INFO("menu: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = std::move(a_text)] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        void Close(std::string_view a_why)
        {
            if (!g_open.exchange(false)) return;
            g_laserShows = false;
            g_hovered.clear();
            g_hoveredLogged.clear();
            REX::INFO("menu: closed ({})", a_why);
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
            D3D11_TEXTURE2D_DESC d{};
            d.Width = static_cast<UINT>(g_w); d.Height = static_cast<UINT>(g_h); d.MipLevels = 1; d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // ImGui's colours are already gamma encoded, as the eyes' are
            d.SampleDesc = { 1, 0 }; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            if (FAILED(a_device->CreateTexture2D(&d, nullptr, &g_tex)) || FAILED(a_device->CreateRenderTargetView(g_tex, nullptr, &g_rtv))) {
                g_failed = true;
                REX::ERROR("menu: its {}x{} picture couldn't be made", g_w, g_h);
                return false;
            }

            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;   // nothing written beside the game
            io.LogFilename = nullptr;
            io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
            io.DisplaySize = ImVec2(static_cast<float>(g_w), static_cast<float>(g_h));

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
            g_ready = true;
            REX::INFO("menu: ImGui {} started; picture {}x{}, font {} at {:.0f} pixels", ImGui::GetVersion(), g_w, g_h, font, s.menuFontSize);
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

        std::vector<std::string> g_placesLogged;   // each item's place on the picture, logged once: what an unattended run aims at

        void Hovered(std::string_view a_what)
        {
            if (ImGui::IsItemHovered()) g_hovered = a_what;
            if (std::find(g_placesLogged.begin(), g_placesLogged.end(), a_what) != g_placesLogged.end()) return;
            g_placesLogged.emplace_back(a_what);
            const auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            const float w = static_cast<float>(g_w), h = static_cast<float>(g_h);
            REX::INFO("menu: '{}' is at u {:.3f}..{:.3f} v {:.3f}..{:.3f}", a_what, lo.x / w, hi.x / w, lo.y / h, hi.y / h);
        }

        // The page. Each switch shows the setting as it is now, so a change from anywhere else shows here too.
        void Build()
        {
            const auto& io = ImGui::GetIO();
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::Begin("NGVR", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
            ImGui::TextUnformatted("NGVR");
            ImGui::SameLine();
            ImGui::TextDisabled("hold both sticks in to close, or right B");
            ImGui::SeparatorText("Quick");
            for (const auto& t : kQuick) {
                const auto text = SettingText(t.section, t.key);
                const std::string label(t.label);
                bool on = text && IsOn(*text);
                ImGui::BeginDisabled(!text);
                if (ImGui::Checkbox(label.c_str(), &on)) {
                    REX::INFO("menu: clicked '{}'", label);
                    ApplySetting(t.section, t.key, on ? "1" : "0");
                }
                Hovered(label);
                ImGui::EndDisabled();
                ImGui::Indent();
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%.*s", static_cast<int>(t.help.size()), t.help.data());
                ImGui::PopTextWrapPos();
                ImGui::Unindent();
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
            ImGui::Separator();
            const auto changed = ChangedSettings();
            if (changed) ImGui::Text("%zu %s changed, not yet saved into NGVR.ini", changed, changed == 1 ? "setting" : "settings");
            else ImGui::TextDisabled("Nothing changed since NGVR.ini was read or saved");
            ImGui::BeginDisabled(changed == 0);
            if (ImGui::Button("Save")) { REX::INFO("menu: clicked 'Save'"); SaveSettings(); }
            Hovered("Save");
            ImGui::SameLine();
            if (ImGui::Button("Revert")) { REX::INFO("menu: clicked 'Revert'"); RevertSettings(); }
            Hovered("Revert");
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Close")) { REX::INFO("menu: clicked 'Close'"); Close("its button"); }
            Hovered("Close");
            ImGui::End();
        }
    }

    void Toggle()
    {
        if (g_open) { Close("the hold"); return; }
        if (panel::Up()) { Tell("Close the game's menu first"); return; }
        g_opening = true;
        g_open = true;
        REX::INFO("menu: opening");
    }

    bool IsOpen() { return g_open; }

    void Update(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, const Frame& a_frame)
    {
        if (!g_open) return;
        const auto& s = GetSettings();
        if (!s.menuEnabled) { Close("[Menu] bEnabled is off"); return; }
        if (panel::Up()) { Close("a game menu came up"); return; }
        if (!Start(a_device, a_ctx)) { Close("it couldn't start"); return; }
        const auto now = std::chrono::steady_clock::now();
        const float dt = g_last.time_since_epoch().count() ? std::chrono::duration<float>(now - g_last).count() : 1.0f / 72.0f;
        g_last = now;
        const std::uint32_t buttons[2]{ a_frame.hand[0].buttons, a_frame.hand[1].buttons };
        if (g_opening.exchange(false)) {
            g_placed = false;
            g_drawn = false;
            g_haveCursor = false;
            g_hold = {};
            Arm(g_buttons, buttons);
        }
        if (!g_placed && a_frame.head.valid) {
            const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
            g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.menuDepth, s.menuLift, s.menuWidth, static_cast<float>(g_w) / static_cast<float>(g_h));
            g_placed = true;
            REX::INFO("menu: open, {:.2f} m wide at ({:.2f} {:.2f} {:.2f})", s.menuWidth, g_pose.centre.x, g_pose.centre.y, g_pose.centre.z);
        }
        if (!g_placed) return;
        const Step step = StepButtons(g_buttons, buttons);
        if (step.pressed[1] & kB) { Close("right B"); return; }

        // The laser, from [Laser] iHand, as the game's panel has it.
        const int hand = s.laserHand == 0 ? 0 : 1;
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
        // [Laser] fSmoothing, fSnapPixels and fClickSlopPixels, taken here as the menu picture's pixels.
        if (g_hit.hit) {
            const auto px = ToPixels(g_hit.u, g_hit.v, g_w, g_h);
            g_cursor = ui::SmoothCursor(g_cursor, ui::Cursor{ px.x, px.y }, s.laserSmoothing, s.laserSnapPixels, g_haveCursor);
            g_haveCursor = true;
            const auto at = ui::HoldForClick(g_hold, g_cursor, down, s.laserClickSlop);
            io.AddMousePosEvent(at.x, at.y);
        } else {
            g_haveCursor = false;
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
        io.AddMouseButtonEvent(0, down);
        if (const float wheel = WheelNotches(a_frame.hand[1].stickY, s.stickDeadzone, s.menuScrollSpeed, dt); wheel != 0) io.AddMouseWheelEvent(0, wheel);

        io.DisplaySize = ImVec2(static_cast<float>(g_w), static_cast<float>(g_h));
        io.DeltaTime = std::clamp(dt, 1e-4f, 0.1f);
        g_hovered.clear();
        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
        Build();
        ImGui::Render();
        Render(a_ctx);
        g_drawn = true;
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
        blit::DrawQuad(a_ctx, g_tex, a_eye, clip, false, false);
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
}
