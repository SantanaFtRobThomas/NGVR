#pragma once
// Menu.h - NGVR's own menu in the headset ([Menu]), for its settings while the game runs. Dear ImGui draws it into a picture of its own,
// which hangs in the room where it opened and is worked by the laser. Three pages: Quick, the switches that change most how the game plays,
// recentring and adjusting the drawn weapon's grip; Calibrate, which measures your height and seated lift and steps the arms' length, the
// world's size and every melee weapon's turn in the hand; and every setting the code reads, by section. With [Menu] bMcm, one more: the
// mods' own MCM menus, read from their files (Mcm.h), each change written at once into the mod's MCM Settings file. Under them, what the
// setting under the laser does, and saving the changes into NGVR.ini.
#include "Headset.h"
#include "MathLogic.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ImFont;

namespace ngvr::menu
{
    // Opens it ahead of the head, or closes it: the hold in Hands.cpp. It won't open over the game's panel.
    void Toggle();
    bool IsOpen();   // any thread, either mode
    // The quick menu ([Quick], Quick.h): the same picture as a wheel, ahead of a_hand as it opens, worked by the same laser. Opens it,
    // or closes it if it's open; any thread. It won't open over the settings or a game menu.
    void ToggleQuick(int a_hand);
    bool QuickOpen();   // any thread
    // The quick menu opened ahead of a_hand if nothing of NGVR's is open, as its stick click would; and closed if it's the quick menu
    // that's open. Any thread.
    void OpenQuick(int a_hand);
    // The same over a game menu, which keeps it open while quick::Assigning() ([Quick] bFavouriteWheel).
    void OpenQuickOver(int a_hand);
    void CloseQuick(std::string_view a_why);
    // The quick menu's font, [Quick] sFont, else the menu's own. On the render thread, while ImGui draws.
    ImFont* QuickFont();
    // Once a frame at Present, on the render thread, with the pose the eyes were drawn from: the laser, the buttons and ImGui's frame,
    // drawn into the menu's picture. ImGui starts the first time the menu opens.
    void Update(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, const Frame& a_frame);
    // Where the item with this label is in the room, the middle of it moved a_du and a_dv of the picture's width and height right and
    // down, while the menu is open and the item on show: for [Debug] sFakeInput's RM entries, which aim the fake hand at it. The labels
    // are as the menu logs them.
    std::optional<math::Vec3> PointOf(std::string_view a_label, float a_du = 0, float a_dv = 0);
    // The picture and the laser over one eye, after everything else, with the same pose.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [Workshop] bPalette over one eye, on the off hand as a_frame has it, with the fingertip's dot while it's near. With the UI's overlay.
    void DrawPalette(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [Workshop] bNudgeBox: the box by the pointing hand, from the picture's strip (NudgeBox.h).
    void DrawNudgeBox(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [PerfMeter]: the meter beside the off hand, from the picture's band under the menu's part (PerfMeter.h).
    void DrawPerfMeter(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [QuestMarkers] bPlayerMarkerLabel: the label under the marker you set on the map, each eye, after the markers.
    void DrawMarkerLabel(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [Subtitles] bOwn: the line, drawn into the picture while the menu's shut, at its place below the eyes (Subtitles.h Pose), over
    // one eye. After everything else, as the menu is, so a conversation's panel doesn't cover it.
    void DrawSubtitles(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [WeaponTest]: its panel, drawn into the picture while the menu's shut, at its place (WeaponTest.h Pose), over one eye.
    void DrawWeaponTest(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // [Activate] bBothPrompts: the other hand's own prompt, drawn into the picture while the menu's shut, on that hand (OffPrompt.h
    // Pose), over one eye.
    void DrawOffPrompt(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);

    // [Input] bOwnKeyboard: NGVR's keyboard (KeyboardLogic.h), open over the game's menu that asked for text, a_text in it, at most
    // a_limit characters (0 none). KeysResult: 0 none yet, 1 Done with a_text, 2 closed without; each answer given once. Any thread.
    void OpenKeys(std::string a_title, std::string a_text, std::uint32_t a_limit);
    int  KeysResult(std::string& a_text);
    void CloseKeys(std::string_view a_why);
    bool KeysOpen();
}
