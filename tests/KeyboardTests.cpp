// KeyboardLogic.h: [Input] bKeyboard's hold on the controllers, and [Debug] sFakeKeyboard's answer.
#include "KeyboardLogic.h"

#include <algorithm>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

using namespace ngvr::keyboard;

int main()
{
    constexpr std::uint32_t A = 1u << 0, B = 1u << 1, Trigger = 1u << 3, Touch = 1u << 7;

    // Up: nothing reaches the game, whatever's pressed; a touch bit (not a press) is left.
    Hold h;
    Pad p{ A | Trigger | Touch, 1.0f, 0.5f, 0.9f, 0.0f };
    Filter(h, p, 1, true);
    CHECK(p.buttons == Touch && p.trigger == 0 && p.grip == 0 && p.stickX == 0 && p.stickY == 0);
    CHECK(Holding(h));

    // Gone, the trigger (that pressed Done) still held: still held back, and so is the stick still out.
    Pad q{ Trigger, 1.0f, 0.0f, 0.9f, 0.0f };
    Filter(h, q, 1, false);
    CHECK(q.buttons == 0 && q.trigger == 0 && q.stickX == 0);

    // Let go and back to the middle: free, and a fresh press after that reaches the game.
    Pad r{ 0, 0.0f, 0.0f, 0.1f, 0.0f };
    Filter(h, r, 1, false);
    CHECK(!Holding(h));
    Pad s{ Trigger | B, 1.0f, 0.0f, 0.0f, 0.0f };
    Filter(h, s, 1, false);
    CHECK(s.buttons == (Trigger | B) && s.trigger == 1.0f);

    // A button not held while it was up isn't held back after.
    Hold h2;
    Pad up{ A, 0, 0, 0, 0 };
    Filter(h2, up, 0, true);
    Pad after{ A | B, 0, 0, 0, 0 };
    Filter(h2, after, 0, false);
    CHECK(after.buttons == B);
    Pad released{ 0, 0, 0, 0, 0 };
    Filter(h2, released, 0, false);
    Pad again{ A, 0, 0, 0, 0 };
    Filter(h2, again, 0, false);
    CHECK(again.buttons == A);

    // The other hand is its own.
    Hold h3;
    Pad left{ A, 0, 0, 0, 0 }, right{ 0, 0, 0, 0, 0 };
    Filter(h3, left, 0, true);
    Filter(h3, right, 1, true);
    Pad right2{ A, 0, 0, 0, 0 };
    Filter(h3, right2, 1, false);
    CHECK(right2.buttons == A);

    // [Debug] sFakeKeyboard.
    CHECK(!ParseFake("").on);
    CHECK(!ParseFake("x:Name").on);
    CHECK(!ParseFake("-1:Name").on);
    {
        const auto f = ParseFake("2.5:NGVR Rifle");
        CHECK(f.on && f.done && f.seconds == 2.5f && f.text == "NGVR Rifle");
    }
    {
        const auto f = ParseFake("3");
        CHECK(f.on && !f.done && f.seconds == 3.0f && f.text.empty());
    }
    {
        const auto f = ParseFake("1:a:b");
        CHECK(f.on && f.done && f.text == "a:b");
    }

    // [Input] fKeyboardDistance: ahead of the head along its heading, below it by the drop, facing it.
    {
        const float head[3][4]{ { 1, 0, 0, 1 }, { 0, 1, 0, 1.6f }, { 0, 0, 1, 2 } };   // at (1 1.6 2) looking along -Z
        float m[3][4]{};
        CHECK(KeyboardPlace(head, 0.6f, 0.3f, m));
        CHECK(std::fabs(m[0][3] - 1) < 1e-5f && std::fabs(m[1][3] - 1.3f) < 1e-5f && std::fabs(m[2][3] - 1.4f) < 1e-5f);
        CHECK(std::fabs(m[0][0] - 1) < 1e-5f && std::fabs(m[2][2] - 1) < 1e-5f && std::fabs(m[1][1] - 1) < 1e-5f);   // unturned
        CHECK(!KeyboardPlace(head, 0, 0.3f, m));
    }
    {
        // Turned 90 degrees left (looking along -X) and pitched 30 degrees: still level, ahead along -X, facing back along +X.
        const float co = std::cos(0.5236f), si = std::sin(0.5236f);
        const float head[3][4]{ { 0, si, co, 0 }, { 0, co, -si, 1.5f }, { -1, 0, 0, 0 } };
        float m[3][4]{};
        CHECK(KeyboardPlace(head, 1.0f, 0.0f, m));
        CHECK(std::fabs(m[0][3] + 1) < 1e-4f && std::fabs(m[2][3]) < 1e-4f && std::fabs(m[1][3] - 1.5f) < 1e-4f);
        CHECK(std::fabs(m[0][2] - 1) < 1e-4f && std::fabs(m[1][2]) < 1e-4f);   // its +Z back toward the head
        CHECK(std::fabs(m[1][1] - 1) < 1e-5f);
    }
    {
        // Looking straight down (its -Z is -Y): its top (+Y) points ahead, and that is the heading.
        const float head[3][4]{ { 1, 0, 0, 0 }, { 0, 0, 1, 1.5f }, { 0, -1, 0, 0 } };
        float m[3][4]{};
        CHECK(KeyboardPlace(head, 0.5f, 0.0f, m));
        CHECK(std::isfinite(m[0][3]) && std::fabs(m[1][1] - 1) < 1e-5f);
        CHECK(std::fabs(std::fabs(m[0][3]) + std::fabs(m[2][3]) - 0.5f) < 1e-4f);
    }

    // [Input] bOwnKeyboard: typing, shift for one key, caps for letters, Back by whole characters, the limit in characters.
    {
        const auto& rows = Layout();
        const auto find = [&](std::string_view a_lower) -> const KeyDef& {
            for (const auto& row : rows) for (const auto& k : row) if (a_lower == k.lower) return k;
            return rows[0][0];
        };
        Typing t;
        t.text = "Gun";
        t.limit = 6;
        CHECK(Press(t, find("s")) == 0 && t.text == "Guns");
        CHECK(Press(t, find("Shift")) == 0 && t.shift);
        CHECK(Face(find("1"), t) == "!" && Face(find("a"), t) == "A");
        CHECK(Press(t, find("1")) == 0 && t.text == "Guns!" && !t.shift);
        CHECK(Press(t, find("Caps")) == 0 && t.caps);
        CHECK(Face(find("a"), t) == "A" && Face(find("1"), t) == "1");
        t.shift = true;
        CHECK(Face(find("a"), t) == "a");   // shift with caps: small
        t.shift = false;
        CHECK(Press(t, find("x")) == 0 && t.text == "Guns!X");
        CHECK(Press(t, find("y")) == 0 && t.text == "Guns!X");   // at the limit
        CHECK(Press(t, find("Back")) == 0 && t.text == "Guns!");
        t.text = "Caf\xC3\xA9";   // the last a two-byte character
        CHECK(Chars(t.text) == 4);
        CHECK(Press(t, find("Back")) == 0 && t.text == "Caf");
        CHECK(Press(t, find("Space")) == 0 && t.text == "Caf ");
        CHECK(Press(t, find("Clear")) == 0 && t.text.empty());
        CHECK(Press(t, find("Back")) == 0 && t.text.empty());
        CHECK(Press(t, find("Done")) == 1 && Press(t, find("Cancel")) == 2);
        t.limit = 0;
        for (int i = 0; i < 100; ++i) Press(t, find("z"));
        CHECK(Chars(t.text) == 100);
        CHECK(KeyLabel(2, 5) == "key 2.5");
        // Every key has both faces, and the rows' widths are near each other, the space bar's row too.
        float widest = 0, narrowest = 1e9f;
        for (const auto& row : rows) {
            float w = 0;
            for (const auto& k : row) { CHECK(k.lower && k.upper && k.width > 0); w += k.width; }
            widest = std::max(widest, w); narrowest = std::min(narrowest, w);
        }
        CHECK(widest - narrowest < 1.5f);
    }

    std::printf("KeyboardTests passed\n");
    return 0;
}
