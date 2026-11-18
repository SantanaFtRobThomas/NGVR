// ShaderSwap.h - [Debug] bShaderCensus and sShaderReplace, the first steps towards single-pass stereo (PLAN.md phase 8), which needs
// the game's world shaders rebuilt so one draw fills both eyes. The census logs which vertex shaders the left eye's G-buffer draws
// most, each with its technique (the game's DFPrepass shader's ID and name) and its bytecode written beside the dumps. The swap
// makes one of the game's vertex shaders from other bytecode instead, matched by the game's own bytecode checksum as the game
// creates it, so everything that uses that shader gets the new one.
#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::shaderswap
{
    bool Wanted();                                // bShaderCensus or sShaderReplace
    void HookDevice(ID3D11Device* a_device);      // the device's CreateVertexShader, as the game makes the device
    void CountDraw(ID3D11DeviceContext* a_ctx);   // a draw in the left eye's G-buffer
    void LogCensus(int a_frames);                 // with the stage trace's lines, every 600 frames

    // [Debug] bLogFrameConstants: on one frame, the 300th with the stage trace, read back each eye's per-frame constants (the
    // vertex stage's buffer 12) at its first G-buffer draw, and the per-object constants (buffer 2) of every G-buffer draw, and log
    // how they differ between the eyes: which camera rows differ, and how many of the right eye's object blocks the left eye has.
    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin);
    bool Snooping();
    void SnoopDraw(ID3D11DeviceContext* a_ctx);
}
