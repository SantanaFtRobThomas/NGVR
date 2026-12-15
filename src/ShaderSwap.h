// ShaderSwap.h - [Debug] bShaderCensus and sShaderReplace, the first steps towards single-pass stereo (PLAN.md phase 8), which needs
// the game's world shaders rebuilt so one draw fills both eyes. The census logs which vertex shaders the left eye's G-buffer draws
// most, each with its technique (the game's DFPrepass shader's ID and name) and its bytecode written beside the dumps. The swap
// makes one of the game's vertex shaders from other bytecode instead, matched by the game's own bytecode checksum as the game
// creates it, so everything that uses that shader gets the new one.
#pragma once

#include <vector>

struct ID3D11Buffer;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;

namespace ngvr::shaderswap
{
    bool Wanted();                                // bShaderCensus or sShaderReplace
    void HookDevice(ID3D11Device* a_device);      // the device's CreateVertexShader, as the game makes the device
    void CountDraw(ID3D11DeviceContext* a_ctx);   // a draw in the left eye's G-buffer
    void LogCensus(int a_frames);                 // with the stage trace's lines, every 600 frames

    // [Debug] bLogFrameConstants: on one frame, the 300th with the stage trace, read back each eye's per-frame constants (the
    // vertex stage's buffer 12) at its first G-buffer draw, and the per-object constants (buffer 2) of every G-buffer draw, and log
    // how they differ between the eyes: which camera rows differ, and how many of the right eye's object blocks the left eye has.
    // The same frame, every G-buffer stage of both eyes: each draw's buffer 12 (which buffer, at which offset), and the game's CPU camera
    // state (BSGraphics::State's cameraState and cameraDataCache) at each stage's start; logged as where each eye binds it, and which of buffer 12's
    // rows are which CPU field. a_stage is the stage trace's name for it. With [Debug] iRightCameraBlock, every frame: where each eye's
    // G-buffer starts and ends, for the camera block made for the right eye from the left eye's.
    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin, const char* a_stage);
    bool Snooping();
    // [Debug] iRightCameraBlock: the two eyes' difference as NGVR places them this frame, given at the left eye's placing (so it's known
    // before either eye renders, as a single pass needs): the right eye's projection x and y offsets less the left's (NiFrustum's
    // -(right+left)/(right-left), the same for top and bottom), and the right eye's place less the left's, in game units.
    void EyesAhead(float a_dOffsetX, float a_dOffsetY, const float a_dPos[3]);
    void SnoopDraw(ID3D11DeviceContext* a_ctx);

    // [Debug] iSinglePassTest (with sSinglePassShader, iRightCameraBlock=1 and bTraceStages): on a test frame, each G-buffer draw of the
    // game's shader that sSinglePassShader doubles is drawn again by NGVR, after the game's: in the left eye's G-buffer once with its
    // instances doubled into side targets twice the eye's width, and in each eye's as the eye draws it into reference targets of the
    // eye's size. At the right eye's G-buffer end the side halves are read back against the references and the differences logged.
    // The context's calls below NGVR's hooks of them (null: the context's own), so NGVR's draws pass none of its own hooks.
    struct Originals
    {
        void* drawIndexed = nullptr;            // DrawIndexed
        void* drawIndexedInstanced = nullptr;   // DrawIndexedInstanced
        void* omSet = nullptr;                  // OMSetRenderTargets
        void* setDepth = nullptr;               // OMSetDepthStencilState
        void* draw = nullptr;                   // Draw
        void* drawInstanced = nullptr;          // DrawInstanced
    };
    enum class DrawKind { Indexed, Plain, IndexedInstanced, Instanced };
    struct DrawArgs
    {
        DrawKind kind = DrawKind::Indexed;
        unsigned count = 0, instances = 0, start = 0;
        int base = 0;
        unsigned startInstance = 0;
    };
    bool SideWanted();   // a test frame's G-buffer is drawing
    void DrawAgain(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);
    // After each of the game's draws on a test frame. Modes 1 to 4: the doubled shader's indexed draws drawn again, its other calls
    // counted. Mode 5: every draw replayed, the right eye's half with the game's own shader and the right eye's block at buffer 12.
    void SideAfter(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);

    // [Debug] iSinglePassReplay (with iRightCameraBlock=1): each of the left eye's G-buffer draws made again right after the game's, with
    // the vertex stage's buffer 12 set to the right eye's made block and the viewport set, then both put back, for the main thread's
    // cost of a lean replay (bTraceStages' prepass time). 2 = the sets without the draw.
    bool ReplayWanted();
    void NoteTargets(unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv);   // the game's OMSetRenderTargets
    void Replay(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);

    // [Stereo] bSinglePass's camera blocks (OnePass.cpp), caught as for iRightCameraBlock: NGVR's buffer holding the right eye's block,
    // made at each of the left eye's uploads of buffer 12; the game's buffer 12; whether both are there with this frame's blocks made;
    // what the game (or NGVR) last put in buffer 12.
    ID3D11Buffer* RightBlockBuffer();
    ID3D11Buffer* GameBlockBuffer();
    bool BlocksReady();
    const std::vector<float>& GameBlockNow();
    // At the right eye's G-buffer, skipped: the block its own last upload would have left in buffer 12, made from the left eye's last
    // (empty if none), with a_write written into the game's buffer; with a_keep, this frame's made blocks kept for the next frame's
    // previous rows, as the right eye's G-buffer end does.
    std::vector<float> FinishRightBlocks(ID3D11DeviceContext* a_ctx, bool a_write, bool a_keep);
}
