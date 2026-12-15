#pragma once
#include <cstdint>

namespace ngvr::actions
{
    // the first twelve slots follow Settings::map's order, then the turning stick's flick up and flick down
    inline constexpr int kFlickUp = 12, kFlickDown = 13, kSlots = 14;

    void Hold(int a_slot, bool a_down);

    // unlike Hold, counts the control held whether it goes as an action or not
    void Pressed(int a_slot, bool a_down);

    bool Takes(int a_slot);

    // false until the first event, and always with [Input] bEnabled and [Debug] bLogInputEvents both off
    bool InPlay();

    // a UserEvents::INPUT_CONTEXT_ID (0 play, 3 Pip-Boy, 13 VATS); -1 until the first event, or with bEnabled and bLogInputEvents off
    int TopContext();
    bool Flying();
    inline constexpr int kStackKept = 8;
    int ContextStack(int (&a_out)[kStackKept]);
    std::uint32_t MenuButtons();
    int MenuKey(std::uint32_t a_pad);

    // an XInput bit, with LT as 0x10000 and RT as 0x20000; 0 for none or before the map is read
    std::uint32_t PadFallback(int a_slot);
    std::uint32_t PromptPad(int a_slot);

    bool IsMelee(int a_slot);

    std::uint32_t JumpPadBit();
    bool          Airborne();

    // the workshop takes the pad's Y as Attach Wire and doesn't jump, so Jump goes to PlayerControls alone
    void JumpToPlayer(bool a_down);

    // main thread, each frame; in VATS the pad's own stick events aren't 'Move', so NGVR sends its own
    void Move(bool a_on, float a_x, float a_y);

    // call once, at plugin load
    void Install();
}
