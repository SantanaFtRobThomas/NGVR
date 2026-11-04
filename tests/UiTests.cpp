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
    CHECK(!ui::NameInList("HUDMenu,CursorMenu", "Cursor"));
    CHECK(!ui::NameInList("HUDMenu,CursorMenu", "PauseMenu"));
    CHECK(!ui::NameInList("", "PauseMenu"));
    const std::string_view world = "HUDMenu,CursorMenu,FaderMenu,ButtonBarMenu";
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{}, world));
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{ "HUDMenu", "FaderMenu" }, world));
    CHECK(ui::NeedsPanel(std::vector<std::string_view>{ "HUDMenu", "PauseMenu", "ButtonBarMenu" }, world));
    CHECK(!ui::NeedsPanel(std::vector<std::string_view>{ "" }, world));
    std::puts("UiTests: ok");
    return 0;
}
