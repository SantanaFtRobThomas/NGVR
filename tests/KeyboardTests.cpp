// KeyboardLogic.h: [Input] bKeyboard's hold on the controllers, and [Debug] sFakeKeyboard's answer.
#include "KeyboardLogic.h"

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

    std::printf("KeyboardTests passed\n");
    return 0;
}
