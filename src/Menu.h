#pragma once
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
    void Toggle();
    bool IsOpen();   // any thread, either mode
    // any thread
    void ToggleQuick(int a_hand);
    bool QuickOpen();   // any thread
    // the stick click's open when nothing of NGVR's is open, but never its close; any thread
    void OpenQuick(int a_hand);
    void OpenQuickOver(int a_hand);
    void CloseQuick(std::string_view a_why);
    // render thread only, while ImGui draws
    ImFont* QuickFont();
    // once a frame at Present on the render thread, with the pose the eyes were drawn from
    void Update(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, const Frame& a_frame);
    // for [Debug] sFakeInput's RM entries; labels as the menu logs them; a_du, a_dv are fractions of the picture's size
    std::optional<math::Vec3> PointOf(std::string_view a_label, float a_du = 0, float a_dv = 0);
    // after everything else over one eye, with the same pose as Update
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawPalette(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawNudgeBox(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawPerfMeter(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // each eye, after the markers
    void DrawMarkerLabel(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    // drawn after everything else, like the menu, so a conversation's panel doesn't cover it
    void DrawSubtitles(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawWeaponTest(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawOffPrompt(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);

    // any thread; a_limit 0 is none; KeysResult: 0 none yet, 1 done with a_text, 2 closed without, each once
    void OpenKeys(std::string a_title, std::string a_text, std::uint32_t a_limit);
    int  KeysResult(std::string& a_text);
    void CloseKeys(std::string_view a_why);
    bool KeysOpen();
}
