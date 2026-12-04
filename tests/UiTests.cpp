// UiTests.cpp - the flat panel's placement on an eye, and which menus call for it.
#include "UiLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) < eps; }

int main()
{
    using namespace ngvr;
    const auto l = math::EyeTangentsFromRaw(-1.1504f, 1.0f, -1.1918f, 1.1106f);
    const auto r = math::EyeTangentsFromRaw(-1.0f, 1.1504f, -1.1918f, 1.1106f);
    const float ew = 2624, eh = 2860, depth = 2, width = 2.4f, aspect = 16.0f / 9.0f;
    const auto pl = ui::PanelOnEye(l, -0.0315f, depth, width, aspect, ew, eh);
    const auto pr = ui::PanelOnEye(r, 0.0315f, depth, width, aspect, ew, eh);

    // The panel's angular width, and the shape it keeps: the same width and height over tangents, whatever the eye's shape.
    const float tanPerPxX = (l.right - l.left) / ew, tanPerPxY = (l.up - l.down) / eh;
    CHECK(Near(pl.w * tanPerPxX, width / depth));
    CHECK(Near(pl.h * tanPerPxY, width / depth / aspect));
    CHECK(Near(pl.w, pr.w));
    CHECK(Near(pl.h, pr.h));

    // Each eye's line of sight to the panel's centre meets at the panel: the eyes converge at its depth, and never diverge.
    const float cl = l.left + (pl.x + pl.w * 0.5f) * tanPerPxX, cr = r.left + (pr.x + pr.w * 0.5f) * tanPerPxX;
    CHECK(Near(-0.0315f + cl * depth, 0));
    CHECK(Near(0.0315f + cr * depth, 0));
    CHECK(cl > cr);

    // Vertically level between the eyes, centred on the axis.
    CHECK(Near(pl.y, pr.y));
    CHECK(Near(l.up - (pl.y + pl.h * 0.5f) * tanPerPxY, 0));

    // A panel with no depth is parallel in the two eyes and still has a size.
    const auto fl = ui::PanelOnEye(l, -0.0315f, 0, width, aspect, ew, eh);
    CHECK(fl.w > 0 && fl.h > 0);
    CHECK(Near(l.left + (fl.x + fl.w * 0.5f) * tanPerPxX, 0));

    // Menu names.
    CHECK(ui::NameInList("HUDMenu,CursorMenu", "CursorMenu"));
    CHECK(ui::NameInList("HUDMenu, CursorMenu", "CursorMenu"));
    CHECK(ui::NameInList("HUDMenu CursorMenu", "HUDMenu"));
    {   // sMouseMenus: a menu whole, or a menu while an element of it shows
        std::vector<std::string> e;
        CHECK(ui::MouseMenuEntries("LevelUpMenu,PipboyMenu.Menu_mc.Map_mc", "LevelUpMenu", e) && e.empty());
        CHECK(!ui::MouseMenuEntries("LevelUpMenu,PipboyMenu.Menu_mc.Map_mc", "PipboyMenu", e) && e.size() == 1 && e[0] == "Menu_mc.Map_mc");
        CHECK(!ui::MouseMenuEntries("LevelUpMenu, PipboyMenuX.a", "PipboyMenu", e) && e.empty());
        CHECK(!ui::MouseMenuEntries("PipboyMenu.", "PipboyMenu", e) && e.empty());
        CHECK(!ui::MouseMenuEntries("", "PipboyMenu", e) && !ui::MouseMenuEntries("LevelUpMenu", "", e));
        CHECK(ui::MouseMenuEntries("PipboyMenu.a,PipboyMenu,PipboyMenu.b", "PipboyMenu", e) && e.size() == 2);
    }
    CHECK(!ui::NameInList("HUDMenu,CursorMenu", "Cursor"));
    CHECK(!ui::NameInList("HUDMenu,CursorMenu", "PauseMenu"));
    CHECK(!ui::NameInList("", "PauseMenu"));
    const std::string_view world = "HUDMenu,CursorMenu,FaderMenu,ButtonBarMenu";
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{}, world));
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{ "HUDMenu", "FaderMenu" }, world));
    CHECK(ui::NeedsPanel(std::vector<std::string_view>{ "HUDMenu", "PauseMenu", "ButtonBarMenu" }, world));
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{ "" }, world));
    {   // By flags (bPanelOnlyForInput): the flags logged for each (panel: ... flags).
        using M = std::vector<ui::MenuUp>;
        const ui::MenuUp hud{ "HUDMenu", 0x80c840 }, pause{ "PauseMenu", 0x1 }, pipboy{ "PipboyMenu", 0xa4a145 }, loading{ "LoadingMenu", 0x8ac1 };
        const ui::MenuUp notice{ "SomeModNotice", 0x840 }, dialogue{ "DialogueMenu", 0x8 }, modal{ "MessageBoxMenu", 0x10 }, cursor{ "SomeCursorMenu", 0x4 };
        CHECK(!ui::NeedsPanel(M{ hud }, world, true));
        CHECK(ui::NeedsPanel(M{ hud, pause }, world, true));
        CHECK(ui::NeedsPanel(M{ hud, pipboy }, world, true) && ui::NeedsPanel(M{ loading }, world, true));
        CHECK(ui::NeedsPanel(M{ dialogue }, world, true) && ui::NeedsPanel(M{ modal }, world, true) && ui::NeedsPanel(M{ cursor }, world, true));
        CHECK(!ui::NeedsPanel(M{ hud, notice }, world, true));    // no input: stays with the HUD
        CHECK(ui::NeedsPanel(M{ hud, notice }, world, false));    // the old way: anything unlisted
        CHECK(!ui::NeedsPanel(M{ { "PauseMenu", 0x1 } }, "PauseMenu", true));   // a listed one never
        CHECK(!ui::NeedsPanel(M{ { "", 0x1 } }, world, true));
        // Measured (mfr7, lvq): the benches' menu takes input by its update's cursor alone; the level-up notice takes none; a menu
        // with only an input context of its own takes input.
        const ui::MenuUp examine{ "ExamineMenu", 0x80ca540, ui::kNoInputContext }, prompt{ "PromptMenu", 0x8cc840, ui::kNoInputContext };
        CHECK(ui::TakesInput(examine) && ui::NeedsPanel(M{ hud, examine }, world, true));
        CHECK(!ui::TakesInput(prompt) && !ui::NeedsPanel(M{ hud, prompt }, world, true));
        CHECK(ui::TakesInput({ "SomeMenu", 0x840, 0x18 }) && !ui::TakesInput({ "SomeMenu", 0x840 }));
        CHECK(!ui::TakesInput(hud) && !ui::TakesInput({ "FaderMenu", 0x842 }) && !ui::TakesInput({ "VignetteMenu", 0x840 }));
        // [UI] sInputMenus: the conversation's flags as logged in the user's play (2026-11-12) take no input, unless it's listed.
        const ui::MenuUp talk{ "DialogueMenu", 0x18840, ui::kNoInputContext }, talkListed{ "DialogueMenu", 0x18840, ui::kNoInputContext, true };
        CHECK(!ui::TakesInput(talk) && !ui::NeedsPanel(M{ hud, talk }, world, true));
        CHECK(ui::TakesInput(talkListed) && ui::NeedsPanel(M{ hud, talkListed }, world, true));
        CHECK(!ui::NeedsPanel(M{ hud, talkListed }, std::string(world) + ",DialogueMenu", true));   // a world menu still wins
        // [UI] bConsoleSmallPanel: the console's flags 0x8c7 (con3); alone, or with only menus that don't need the panel.
        const ui::MenuUp console{ "Console", 0x8c7 };
        CHECK(ui::OnlyConsoleNeedsPanel(M{ hud, console }, world, true) && ui::OnlyConsoleNeedsPanel(M{ hud, notice, console }, world, true));
        CHECK(!ui::OnlyConsoleNeedsPanel(M{ hud, pause, console }, world, true) && !ui::OnlyConsoleNeedsPanel(M{ hud }, world, true));
        CHECK(!ui::OnlyConsoleNeedsPanel(M{ hud, notice, console }, world, false));   // the old way: the notice needs it too
        // [UI] sSmallPanelMenus: the workshop's "Scrap ...?" (ExamineConfirmMenu) alone over workshop mode, the user's 163321.
        const ui::MenuUp confirm{ "ExamineConfirmMenu", 0x8459 };   // its flags as logged
        float part[4]{};
        std::string which;
        const std::string_view list = "Console:0,0.58,1,0.42; ExamineConfirmMenu:0.3,0.32,0.4,0.36";
        CHECK(ui::SmallPanelPart(list, M{ hud, confirm }, world, true, part, which) && which == "ExamineConfirmMenu");
        CHECK(std::abs(part[0] - 0.3f) < 1e-5f && std::abs(part[3] - 0.68f) < 1e-5f);
        CHECK(!ui::SmallPanelPart(list, M{ hud, pause, confirm }, world, true, part, which));   // the pause menu needs the panel too
        CHECK(ui::SmallPanelPart(list, M{ hud, console }, world, true, part, which) && which == "Console");
        CHECK(!ui::SmallPanelPart("ExamineConfirmMenu:0.3,0.3", M{ hud, confirm }, world, true, part, which));   // too few numbers
        CHECK(!ui::SmallPanelPart("", M{ hud, confirm }, world, true, part, which));
        // "Menu@Other": the workshop's "Store ...?" box (MessageBoxMenu, wsx1) only while WorkshopMenu is up too.
        const ui::MenuUp box{ "MessageBoxMenu", 0x8459 }, workshop{ "WorkshopMenu", 0 };
        const std::string_view boxes = "MessageBoxMenu@WorkshopMenu:0.3,0.35,0.4,0.3";
        CHECK(ui::SmallPanelPart(boxes, M{ hud, workshop, box }, world, true, part, which) && which == "MessageBoxMenu");
        CHECK(std::abs(part[1] - 0.35f) < 1e-5f && std::abs(part[3] - 0.65f) < 1e-5f);
        CHECK(!ui::SmallPanelPart(boxes, M{ hud, box }, world, true, part, which));                // not over the workshop: the whole panel
        CHECK(!ui::SmallPanelPart("MessageBoxMenu@:0.3,0.35,0.4,0.3", M{ hud, workshop, box }, world, true, part, which));
        CHECK(!ui::SmallPanelPart("@WorkshopMenu:0.3,0.35,0.4,0.3", M{ hud, workshop, box }, world, true, part, which));
    }
    std::puts("UiTests: ok");
    {   // The panel in the room: upright, ahead, at the head's height, whatever the head's pitch.
        const math::Vec3 head{ 0.1f, 1.5f, 0.2f };
        auto p = ui::PlacePanel(head, math::Normalized({ 0, -0.8f, -0.6f }), 2, 0, 2.4f, 2);   // looking down and ahead
        CHECK(Near(p.centre.x, 0.1f)); CHECK(Near(p.centre.y, 1.5f)); CHECK(Near(p.centre.z, -1.8f));
        CHECK(Near(p.right.x, 1)); CHECK(Near(p.up.y, 1)); CHECK(Near(p.height, 1.2f));
        auto q = ui::PlacePanel(head, { 0, -1, 0 }, 2, 0.5f, 2.4f, 2);                          // straight down has no heading
        CHECK(Near(q.centre.z, -1.8f)); CHECK(Near(q.centre.y, 2.0f));
        auto side = ui::PlacePanel({}, { 1, 0, 0 }, 2, 0, 2, 1);                                 // facing +x: right is +z
        CHECK(Near(side.centre.x, 2)); CHECK(Near(side.right.z, 1));
        float pu = 0.5f, pv = 0.25f;   // the middle of the console's part (sConsoleRegion 0,0.58,1,0.42), a quarter down it
        ui::FromPart({ 0, 0.58f, 1, 1 }, pu, pv);
        CHECK(Near(pu, 0.5f)); CHECK(Near(pv, 0.685f));
        const auto strip = ui::SubPanel(p, { 0, 0.58f, 1, 1 });   // the strip under the middle, the panel's width
        CHECK(Near(strip.width, 2.4f)); CHECK(Near(strip.height, 1.2f * 0.42f)); CHECK(Near(strip.centre.y, 1.5f - 1.2f * 0.29f));

        math::Vec3 c[4];
        ui::PanelCorners(p, c);
        CHECK(c[0].x < c[1].x); CHECK(c[0].y > c[2].y);                                          // top left is left of top right, above bottom left
        CHECK(Near(c[3].x - c[2].x, 2.4f)); CHECK(Near(c[0].y - c[2].y, 1.2f));
    }
    {   // Into an eye's clip space: agrees with the image-plane formula the HUD uses, in both eyes.
        const math::Mat3 I;
        const math::Vec3 ahead{ 0, 0, -2 };
        const auto clipL = ui::ToEyeClip(ahead, {}, I, { -0.0315f, 0, 0 }, I, l);
        const auto clipR = ui::ToEyeClip(ahead, {}, I, { 0.0315f, 0, 0 }, I, r);
        const auto il = math::PointAheadInEye(l, -0.0315f, 2), ir = math::PointAheadInEye(r, 0.0315f, 2);
        CHECK(Near(clipL.w, 2));
        CHECK(Near((clipL.x / clipL.w + 1) * 0.5f, il.u, 1e-3f)); CHECK(Near((1 - clipL.y / clipL.w) * 0.5f, il.v, 1e-3f));
        CHECK(Near((clipR.x / clipR.w + 1) * 0.5f, ir.u, 1e-3f)); CHECK(Near((1 - clipR.y / clipR.w) * 0.5f, ir.v, 1e-3f));
        // A head turned 90 degrees left (its forward is -x) sees a point at -x straight ahead, and a point at -z off to its right.
        math::Mat3 left; left.m[0][0] = 0; left.m[0][2] = 1; left.m[2][0] = -1; left.m[2][2] = 0;   // columns: x -> -z, z -> +x
        const auto seen = ui::ToEyeClip({ -2, 0, 0 }, {}, left, {}, I, { -1, 1, 1, -1 });
        CHECK(Near(seen.x, 0)); CHECK(Near(seen.y, 0)); CHECK(Near(seen.w, 2));
        const auto off = ui::ToEyeClip({ 0, 0, -2 }, {}, left, {}, I, { -1, 1, 1, -1 });
        CHECK(off.x > 1.9f); CHECK(Near(off.w, 0));
        const auto behind = ui::ToEyeClip({ 0, 0, 2 }, {}, I, {}, I, { -1, 1, 1, -1 });
        CHECK(behind.w < 0);
    }
    {   // The beam: a strip of the right width, from the hand to the end, side-on to the viewer.
        math::Vec3 b[4];
        ui::BeamCorners({ 0, 0, 0 }, { 0, 0, -2 }, { 0, 1, 0 }, 0.01f, b);
        CHECK(Near(std::fabs(b[1].x - b[0].x), 0.02f, 1e-4f));
        CHECK(Near(b[0].z, -2)); CHECK(Near(b[2].z, 0));
        CHECK(Near(b[0].y, 0));
    }
    {   // The laser's direction and where it hits.
        const math::Mat3 I;
        const auto d0 = ui::LaserDirection(I, 0);
        CHECK(Near(d0.z, -1)); CHECK(Near(d0.y, 0));
        const auto d30 = ui::LaserDirection(I, 30);
        CHECK(Near(d30.y, 0.5f)); CHECK(Near(d30.z, -0.866f));

        const auto p = ui::PlacePanel({ 0, 1.6f, 0 }, { 0, 0, -1 }, 2, 0, 2.4f, 16.0f / 9.0f);
        auto centre = ui::HitPanel({ 0, 1.6f, 0 }, { 0, 0, -1 }, p);
        CHECK(centre.hit); CHECK(Near(centre.u, 0.5f)); CHECK(Near(centre.v, 0.5f)); CHECK(Near(centre.distance, 2));
        // the top left corner, from a hand off to one side and below
        const math::Vec3 hand{ 0.2f, 1.3f, -0.25f }, corner{ -1.19f, 1.6f + 0.67f, -2 };
        auto tl = ui::HitPanel(hand, math::Normalized(math::Sub(corner, hand)), p);
        CHECK(tl.hit); CHECK(tl.u < 0.01f); CHECK(tl.v < 0.01f);
        // off the panel, away from it, and from behind it: no hit
        CHECK(!ui::HitPanel({ 0, 1.6f, 0 }, math::Normalized({ 1, 0, -1 }), p).hit);
        CHECK(!ui::HitPanel({ 0, 1.6f, 0 }, { 0, 0, 1 }, p).hit);
        CHECK(!ui::HitPanel({ 0, 1.6f, -3 }, { 0, 0, 1 }, p).hit);
        // to the side, ahead: u past 1, and not a hit, but the numbers still say where
        auto past = ui::HitPanel({ 0, 1.6f, 0 }, math::Normalized({ 2, 0, -2 }), p);
        CHECK(!past.hit); CHECK(past.u > 1);
    }
    {   // [UI] fPanelCurve: a panel bent round an upright axis towards the viewer.
        auto p = ui::PlacePanel({ 0, 1.6f, 0 }, { 0, 0, -1 }, 2, 0, 2.0f, 2.0f);   // 2 m wide, 1 m high, 2 m ahead
        p.curve = 1.0f;   // radius 2: the axis is the head's own upright line
        CHECK(Near(math::Length(math::Sub(ui::PanelPoint(p, 0.5f, 0.5f), p.centre)), 0));
        for (const float u : { 0.0f, 0.25f, 1.0f }) {   // every point 2 m from the head across
            const auto q = ui::PanelPoint(p, u, 0.5f);
            CHECK(Near(std::hypot(q.x, q.z), 2.0f, 1e-4f));
        }
        CHECK(ui::PanelPoint(p, 0, 0.5f).x < 0 && ui::PanelPoint(p, 0, 0.5f).z > -2);   // the left edge comes towards the viewer
        CHECK(Near(ui::PanelPoint(p, 0.5f, 0).y, 2.1f));
        // straight ahead and at the left edge's point: the u and v it was made from
        auto c = ui::HitPanel({ 0, 1.6f, 0 }, { 0, 0, -1 }, p);
        CHECK(c.hit); CHECK(Near(c.u, 0.5f)); CHECK(Near(c.v, 0.5f)); CHECK(Near(c.distance, 2));
        const math::Vec3 hand{ 0.2f, 1.3f, -0.25f };
        for (const auto [u, v] : { std::pair{ 0.1f, 0.2f }, std::pair{ 0.8f, 0.9f }, std::pair{ 0.5f, 0.05f } }) {
            const auto h = ui::HitPanel(hand, math::Normalized(math::Sub(ui::PanelPoint(p, u, v), hand)), p);
            CHECK(h.hit); CHECK(Near(h.u, u, 1e-4f)); CHECK(Near(h.v, v, 1e-4f));
        }
        CHECK(!ui::HitPanel({ 0, 1.6f, 0 }, { 0, 0, 1 }, p).hit);     // behind the head: the cylinder's other side is off the arc
        CHECK(!ui::HitPanel({ 0, 1.6f, -3 }, { 0, 0, 1 }, p).hit);    // from behind the panel
        // a part of it: on the same curve, its centre and right the curve's there, and hits on it the whole panel's
        const ui::PanelRect part{ 0.6f, 0.1f, 1.0f, 0.5f };
        const auto sub = ui::SubPanel(p, part);
        CHECK(Near(sub.curve, 0.4f));
        CHECK(Near(math::Length(math::Sub(sub.centre, ui::PanelPoint(p, 0.8f, 0.3f))), 0, 1e-4f));
        CHECK(Near(math::Length(math::Sub(ui::PanelPoint(sub, 0, 0), ui::PanelPoint(p, 0.6f, 0.1f))), 0, 1e-4f));
        CHECK(Near(math::Length(math::Sub(ui::PanelPoint(sub, 1, 1), ui::PanelPoint(p, 1.0f, 0.5f))), 0, 1e-4f));
        auto hs = ui::HitPanel(hand, math::Normalized(math::Sub(ui::PanelPoint(p, 0.7f, 0.4f), hand)), sub);
        CHECK(hs.hit);
        ui::FromPart(part, hs.u, hs.v);
        CHECK(Near(hs.u, 0.7f, 1e-4f)); CHECK(Near(hs.v, 0.4f, 1e-4f));
        // the strips: ends on the curve, one a flat panel at a time
        CHECK(ui::StripCount(p, 3.0f) == 20);
        float u0 = 0, u1 = 0;
        const auto st = ui::Strip(p, 4, 20, u0, u1);
        CHECK(Near(u0, 0.2f)); CHECK(Near(u1, 0.25f)); CHECK(st.curve == 0);
        math::Vec3 sc[4];
        ui::PanelCorners(st, sc);
        CHECK(Near(math::Length(math::Sub(sc[0], ui::PanelPoint(p, 0.2f, 0))), 0, 1e-4f));
        CHECK(Near(math::Length(math::Sub(sc[3], ui::PanelPoint(p, 0.25f, 1))), 0, 1e-4f));
        // flat: one strip, the panel itself
        auto flat = p; flat.curve = 0;
        CHECK(ui::StripCount(flat) == 1);
        const auto whole = ui::Strip(flat, 0, 1, u0, u1);
        CHECK(Near(whole.width, 2)); CHECK(Near(math::Length(math::Sub(whole.centre, flat.centre)), 0));
    }
    {   // [Pipboy] fWristGrow: brought into view, looked at and facing the head.
        ui::PanelPose w;
        w.centre = { 0, 1.2f, -0.4f }; w.right = { 1, 0, 0 }; w.width = 0.2f; w.height = 0.15f;
        const math::Vec3 head{ 0, 1.6f, 0 };
        const auto toW = math::Normalized(math::Sub(w.centre, head));
        w.up = math::Normalized(math::Cross(w.right, toW));   // its face, right x up, back along toW to the head
        CHECK(Near(ui::InViewShare(w, head, toW, 12, 35), 1));
        CHECK(Near(ui::InViewShare(w, head, { 0, 0, -1 }, 12, 35), 0));            // 45 degrees above it: not looked at
        const float a = math::Rad(20), c = std::cos(a), sn = std::sin(a);           // 20 degrees off: part grown
        const auto off = math::Normalized(math::Add(math::Scale(toW, c), math::Scale(w.right, sn)));
        const float part = ui::InViewShare(w, head, off, 12, 35);
        CHECK(part > 0.3f && part < 0.9f);
        auto back = w; back.up = math::Scale(w.up, -1);                             // its face turned away
        CHECK(Near(ui::InViewShare(back, head, toW, 12, 35), 0));
        const auto g = ui::Grown(w, head, 2, 0.25f);
        CHECK(Near(g.width, 0.4f)); CHECK(Near(g.height, 0.3f));
        CHECK(Near(math::Length(math::Sub(g.centre, head)), 0.75f * math::Length(math::Sub(w.centre, head)), 1e-4f));
    }
    {   // Smoothing: a small move is damped, a big one and the first one apply at once.
        const ui::Cursor a{ 100, 100 }, b{ 110, 100 }, far{ 400, 100 };
        CHECK(Near(ui::SmoothCursor(a, b, 0.5f, 40, true).x, 105));
        CHECK(Near(ui::SmoothCursor(a, far, 0.5f, 40, true).x, 400));
        CHECK(Near(ui::SmoothCursor(a, b, 0.5f, 40, false).x, 110));
        CHECK(Near(ui::SmoothCursor(a, b, 0, 40, true).x, 110));
    }
    {   // The click hold: still through the press and the release, then free; a big move breaks it.
        ui::ClickHold h;
        CHECK(Near(ui::HoldForClick(h, { 100, 100 }, false, 12).x, 100));
        CHECK(Near(ui::HoldForClick(h, { 103, 100 }, true, 12).x, 100));   // the pull tips the hand; the press stays at the last spot
        CHECK(Near(ui::HoldForClick(h, { 108, 100 }, true, 12).x, 100));
        CHECK(Near(ui::HoldForClick(h, { 108, 100 }, false, 12).x, 100));  // the release lands on the same spot
        CHECK(Near(ui::HoldForClick(h, { 108, 100 }, false, 12).x, 108));  // then the cursor is free
        ui::ClickHold d;
        ui::HoldForClick(d, { 100, 100 }, false, 12);
        ui::HoldForClick(d, { 100, 100 }, true, 12);
        CHECK(Near(ui::HoldForClick(d, { 150, 100 }, true, 12).x, 150));   // a drag
        CHECK(Near(ui::HoldForClick(d, { 160, 100 }, false, 12).x, 160));
        ui::ClickHold off;
        ui::HoldForClick(off, { 100, 100 }, false, 0);
        CHECK(Near(ui::HoldForClick(off, { 103, 100 }, true, 0).x, 103));  // slop 0: no hold at all
    }

    {   // The hover gate: a menu that comes up keeps its choice; tremor inside the slop says nothing; a real move is heard every frame,
        // then it settles after staying within half the slop; a stick's step settles it at once; slop 0 passes everything.
        ui::HoverGate g;
        CHECK(!ui::PassHover(g, { 100, 100 }, 8, 0.011f, 0.25f));   // first sight
        CHECK(!ui::PassHover(g, { 104, 103 }, 8, 0.011f, 0.25f));   // 5 px of tremor
        CHECK(!ui::PassHover(g, { 97, 99 }, 8, 0.011f, 0.25f));
        CHECK(ui::PassHover(g, { 110, 100 }, 8, 0.011f, 0.25f));    // 10 px: moving
        CHECK(ui::PassHover(g, { 111, 101 }, 8, 0.011f, 0.25f));    // heard while it settles
        for (int i = 0; i < 21; ++i) ui::PassHover(g, { 112, 100 }, 8, 0.011f, 0.25f);
        CHECK(ui::PassHover(g, { 112, 101 }, 8, 0.011f, 0.25f));    // 0.25 s within 4 px: settles, this frame still heard
        CHECK(!ui::PassHover(g, { 115, 104 }, 8, 0.011f, 0.25f));   // still now, at 112
        CHECK(ui::PassHover(g, { 121, 100 }, 8, 0.011f, 0.25f));    // 9 px from where it settled
        ui::Park(g, { 121, 100 });                                  // the stick stepped
        CHECK(!ui::PassHover(g, { 126, 100 }, 8, 0.011f, 0.25f));
        CHECK(ui::PassHover(g, { 130, 100 }, 8, 0.011f, 0.25f));
        ui::HoverGate off;
        CHECK(ui::PassHover(off, { 100, 100 }, 0, 0.011f, 0.25f));
        CHECK(ui::PassHover(off, { 100, 100 }, 0, 0.011f, 0.25f));
    }

    {   // A stick to steps: on the push, then after the delay, then at the repeat rate; a release starts over; the other way at once.
        ui::StickStep st;
        CHECK(ui::StepFromStick(st, 0.2f, 0.01f) == 0);
        CHECK(ui::StepFromStick(st, 0.9f, 0.01f) == 1);
        CHECK(ui::StepFromStick(st, 0.9f, 0.2f) == 0);
        CHECK(ui::StepFromStick(st, 0.9f, 0.2f) == 1);    // 0.40 s past the 0.35 s delay
        CHECK(ui::StepFromStick(st, 0.9f, 0.05f) == 0);
        CHECK(ui::StepFromStick(st, -0.9f, 0.01f) == -1);
        CHECK(ui::StepFromStick(st, 0.0f, 0.01f) == 0);
        CHECK(ui::StepFromStick(st, -0.9f, 0.01f) == -1);
    }
    {   // Key names.
        CHECK(ui::VirtualKey("Esc") == 0x1B); CHECK(ui::VirtualKey("esc") == 0x1B);
        CHECK(ui::VirtualKey("e") == 'E'); CHECK(ui::VirtualKey("7") == '7');
        CHECK(ui::VirtualKey("Tab") == 0x09); CHECK(ui::VirtualKey("Down") == 0x28);
        CHECK(ui::VirtualKey("None") == 0); CHECK(ui::VirtualKey("") == 0); CHECK(ui::VirtualKey("Nonsense") == 0);
    }
    {   // A rectangle of a panel: where it lands, and that the laser agrees with it.
        const auto p = ui::PlacePanel({ 0, 0, 0 }, { 0, 0, -1 }, 2, 0, 2, 1);
        const auto q = ui::SubPanel(p, { 0.25f, 0.5f, 0.75f, 1.0f });
        CHECK(Near(q.width, 1)); CHECK(Near(q.height, 1));
        CHECK(Near(q.centre.x, 0)); CHECK(Near(q.centre.y, -0.5f)); CHECK(Near(q.centre.z, -2));
        const auto hit = ui::HitPanel({ 0, 0, 0 }, math::Normalized(math::Sub(q.centre, math::Vec3{ 0, 0, 0 })), p);
        CHECK(Near(hit.u, 0.5f)); CHECK(Near(hit.v, 0.75f));
    }
    {   // A screen centred on a panel.
        auto centred = ui::CentredRect(0.1f, 0.8f, 1.25f, 2.0f);
        CHECK(Near(centred.v0, 0.1f)); CHECK(Near(centred.v1, 0.9f));
        CHECK(Near(centred.u1 - centred.u0, 0.5f)); CHECK(Near(centred.u0 + centred.u1, 1.0f));
        auto wide = ui::CentredRect(0.1f, 0.8f, 4.0f, 1.0f);                // would be 3.2 of the panel across: fits, and centres in the 0.8
        CHECK(Near(wide.u0, 0)); CHECK(Near(wide.u1, 1)); CHECK(Near(wide.v1 - wide.v0, 0.25f)); CHECK(Near(wide.v0 + wide.v1, 1.0f));
    }
    {   // The Pip-Boy's frame.
        ui::Frame f;   // aspect 1.25, margin 0.12, bulge 0.06, border 0.02
        CHECK(Near(ui::FrameHalfWidth(f, 0), 1.31f)); CHECK(Near(ui::FrameHalfWidth(f, 1), 1.25f)); CHECK(Near(ui::FrameHalfWidth(f, -3), 1.25f));
        CHECK(Near(ui::FrameHalfHeight(f, 0), 1.06f)); CHECK(Near(ui::FrameHalfHeight(f, 1.25f), 1.0f));
        auto [u, v] = ui::ScreenUvOnFrame(f, 0.5f, 0.5f);
        CHECK(Near(u, 0.5f)); CHECK(Near(v, 0.5f));                           // the middle is the middle
        // the inside of the outline at the middle of the right side is the picture's right edge
        const float edgeU = 0.5f + 0.5f * (ui::FrameHalfWidth(f, 0) - f.border) / (f.aspect + f.margin);
        std::tie(u, v) = ui::ScreenUvOnFrame(f, edgeU, 0.5f);
        CHECK(Near(u, 1.0f)); CHECK(Near(v, 0.5f));
        std::tie(u, v) = ui::ScreenUvOnFrame(f, 0.0f, 0.0f);                 // the quad's corner is off the picture
        CHECK(u < 0 && v < 0);
        // the quad holds the screen's rectangle with a margin of its half-height on each side, as much across in metres as up
        const auto fr = ui::FrameRect({ 0.25f, 0.1f, 0.75f, 0.9f }, 0.12f, 2.0f);
        CHECK(Near(fr.v0, 0.1f - 0.048f)); CHECK(Near(fr.v1, 0.9f + 0.048f)); CHECK(Near(fr.u0, 0.25f - 0.024f)); CHECK(Near(fr.u1, 0.75f + 0.024f));
    }
    {   // Which menu the player is using.
                const std::string passive = "ButtonBarMenu, CursorMenu";
        CHECK(ui::OnTopOfStack({ "HUDMenu", "PipboyMenu", "ButtonBarMenu", "CursorMenu" }, "PipboyMenu", passive));
        CHECK(!ui::OnTopOfStack({ "HUDMenu", "PipboyMenu", "PauseMenu", "ButtonBarMenu", "CursorMenu" }, "PipboyMenu", passive));
        CHECK(!ui::OnTopOfStack({ "HUDMenu", "ButtonBarMenu" }, "PipboyMenu", passive));
        CHECK(ui::OnTopOfStack({ "SomethingLow", "PipboyMenu" }, "PipboyMenu", passive));
    }
    {   // Strapped to a hand: follows the hand's position and turn, and its own turn is about the hand's axes.
        const math::Mat3 I;
        auto a = ui::WristPanel({ 1, 2, 3 }, I, { 0, 0.1f, 0 }, 0, 0, 0, 0.2f, 1.25f);
        CHECK(Near(a.centre.x, 1)); CHECK(Near(a.centre.y, 2.1f)); CHECK(Near(a.centre.z, 3));
        CHECK(Near(a.right.x, 1)); CHECK(Near(a.up.y, 1)); CHECK(Near(a.width, 0.2f)); CHECK(Near(a.height, 0.16f));
        auto tipped = ui::WristPanel({}, I, {}, 90, 0, 0, 1, 1);            // pitched 90 about x: up becomes +z
        CHECK(Near(tipped.up.z, 1)); CHECK(Near(tipped.right.x, 1));
        auto rolled = ui::WristPanel({}, I, {}, 0, 0, 90, 1, 1);            // rolled 90 about z: right becomes +y
        CHECK(Near(rolled.right.y, 1)); CHECK(Near(rolled.up.x, -1));
        math::Mat3 left; left.m[0][0] = 0; left.m[0][2] = 1; left.m[2][0] = -1; left.m[2][2] = 0;   // the hand turned 90 left
        auto turned = ui::WristPanel({}, left, { 0.1f, 0, 0 }, 0, 0, 0, 1, 1);
        CHECK(Near(turned.centre.z, -0.1f)); CHECK(Near(turned.right.z, -1));
    }
    {
        // The UI's size: this machine's eye, the fake headset's, no eye-sized targets.
        auto a = ui::GameSizeFor(2560, 1280, 720, 2144, 2337);
        CHECK(a.w == 2144 && a.h == 1208);
        a = ui::GameSizeFor(2560, 1280, 720, 1600, 1600);
        CHECK(a.w == 1600 && a.h == 904);
        a = ui::GameSizeFor(2560, 1280, 720, 0, 0);
        CHECK(a.w == 2560 && a.h == 1440);
        // Off, already that big, or an eye no bigger than the window.
        CHECK(ui::GameSizeFor(0, 1280, 720, 2144, 2337).w == 0);
        CHECK(ui::GameSizeFor(1280, 1280, 720, 2144, 2337).w == 0);
        CHECK(ui::GameSizeFor(2560, 1280, 720, 1024, 1024).w == 0);
        // A wide, short eye limits the height, and the width follows it.
        a = ui::GameSizeFor(2560, 1280, 720, 2000, 800);
        CHECK(a.w == 1416 && a.h == 800);
        // Rounding up never passes the eye.
        a = ui::GameSizeFor(2560, 1280, 720, 2144, 1205);
        CHECK(a.h <= 1205 && a.h % 8 == 0 && a.w % 8 == 0);
        // Every side divides by 8.
        a = ui::GameSizeFor(2563, 1366, 768, 0, 0);
        CHECK(a.w % 8 == 0 && a.h % 8 == 0);
    }
    {
        // [HandHud] fTargetMinDegrees: a 0.4 m loot list at 1 m is 22.6 degrees across, wide enough for 16.
        CHECK(ui::GrowToDegrees(0.4f, 1.0f, 16.0f) == 1.0f);
        // At 3 m it's 7.6 degrees: it grows to 16, and no more.
        const float g = ui::GrowToDegrees(0.4f, 3.0f, 16.0f);
        CHECK(g > 1.0f);
        CHECK(Near(2.0f * std::atan(0.4f * g * 0.5f / 3.0f) * 180.0f / 3.14159265f, 16.0f));
        // 0 turns it off; a zero width or distance never grows.
        CHECK(ui::GrowToDegrees(0.4f, 3.0f, 0.0f) == 1.0f);
        CHECK(ui::GrowToDegrees(0.0f, 3.0f, 16.0f) == 1.0f);
        CHECK(ui::GrowToDegrees(0.4f, 0.0f, 16.0f) == 1.0f);
    }
    {
        // [UI] bSmallPanelFits: the user's MessageBoxMenu@WorkshopMenu part, u 0.27..0.73 v 0.35..0.67, and the workshop tutorial's box
        // measured at u 0.29..0.71 v 0.20..0.82 (tuf2): it grows up and down to hold the box with the margin, and keeps its sides.
        float part[4]{ 0.27f, 0.35f, 0.73f, 0.67f };
        const float shows[4]{ 0.29f, 0.20f, 0.71f, 0.82f };
        CHECK(ui::GrowPart(part, shows, 0.01f));
        CHECK(Near(part[0], 0.27f) && Near(part[1], 0.19f) && Near(part[2], 0.73f) && Near(part[3], 0.83f));
        // Already holding it: unchanged.
        CHECK(!ui::GrowPart(part, shows, 0.01f));
        // Never past the screen's edges.
        float edge[4]{ 0.1f, 0.1f, 0.9f, 0.9f };
        const float wide[4]{ 0.0f, 0.05f, 1.0f, 0.95f };
        CHECK(ui::GrowPart(edge, wide, 0.02f));
        CHECK(edge[0] == 0.0f && edge[2] == 1.0f && Near(edge[1], 0.03f) && Near(edge[3], 0.97f));
        // Nothing measured (an empty box) changes nothing.
        float same[4]{ 0.3f, 0.3f, 0.7f, 0.7f };
        const float none[4]{ 0, 0, 0, 0 };
        CHECK(!ui::GrowPart(same, none, 0.01f) && same[0] == 0.3f && same[3] == 0.7f);
    }
    {   // The laser's menus: seated at Power Noodles (the user's log of 4 December, 12:23:06) the stack was HUDMenu DialogueMenu SitWaitMenu
        // ButtonBarMenu. SitWaitMenu is a world menu, so the laser passes over it to the conversation, with the hints above.
        const std::string_view passive = "ButtonBarMenu,CursorMenu,FaderMenu,HUDMessagesMenu,VignetteMenu,PromptMenu";
        const std::string_view worldMenus = "HUDMenu,PowerArmorHUDMenu,CursorMenu,FaderMenu,ButtonBarMenu,ScopeMenu,VignetteMenu,MultiActivateMenu,WorkshopMenu,PromptMenu,GenericMenu,SitWaitMenu";
        using S = std::vector<std::string>;
        CHECK((ui::PointedMenus(S{ "HUDMenu", "DialogueMenu", "SitWaitMenu", "ButtonBarMenu" }, passive, worldMenus) == S{ "ButtonBarMenu", "DialogueMenu" }));
        // Without SitWaitMenu among the world menus, as before: it stops the list.
        CHECK((ui::PointedMenus(S{ "HUDMenu", "DialogueMenu", "SitWaitMenu", "ButtonBarMenu" }, passive, "HUDMenu,ButtonBarMenu") == S{ "ButtonBarMenu", "SitWaitMenu" }));
        // A menu in use on top: it alone, with nothing below.
        CHECK((ui::PointedMenus(S{ "HUDMenu", "SitWaitMenu", "PauseMenu", "ButtonBarMenu" }, passive, worldMenus) == S{ "ButtonBarMenu", "PauseMenu" }));
        // The message box over the workshop: the box; the workshop below isn't reached.
        CHECK((ui::PointedMenus(S{ "HUDMenu", "WorkshopMenu", "MessageBoxMenu", "CursorMenu" }, passive, worldMenus) == S{ "MessageBoxMenu" }));
        // Only world menus: the top one is in use, as before (seated alone; the workshop).
        CHECK((ui::PointedMenus(S{ "HUDMenu", "SitWaitMenu", "ButtonBarMenu" }, passive, worldMenus) == S{ "ButtonBarMenu", "SitWaitMenu" }));
        CHECK((ui::PointedMenus(S{ "HUDMenu", "WorkshopMenu", "CursorMenu" }, passive, worldMenus) == S{ "WorkshopMenu" }));
    }
    return 0;
}
