#pragma once

#include <vector>

struct ID3D11Buffer;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;

namespace ngvr::shaderswap
{
    bool Wanted();
    void HookDevice(ID3D11Device* a_device);      // the device's CreateVertexShader, as the game makes the device
    void CountDraw(ID3D11DeviceContext* a_ctx);   // a draw in the left eye's G-buffer
    void LogCensus(int a_frames);

    void GBufferStage(ID3D11DeviceContext* a_ctx, int a_eye, bool a_begin, const char* a_stage);
    bool Snooping();
    // given at the left eye's placing, so it's known before either eye renders, as a single pass needs
    void EyesAhead(float a_dOffsetX, float a_dOffsetY, const float a_dPos[3]);
    void SnoopDraw(ID3D11DeviceContext* a_ctx);

    // the context's calls under NGVR's hooks, so NGVR's own draws skip its hooks; null means the context's own
    struct Originals
    {
        void* drawIndexed = nullptr;
        void* drawIndexedInstanced = nullptr;
        void* omSet = nullptr;
        void* setDepth = nullptr;
        void* draw = nullptr;
        void* drawInstanced = nullptr;
    };
    enum class DrawKind { Indexed, Plain, IndexedInstanced, Instanced };
    struct DrawArgs
    {
        DrawKind kind = DrawKind::Indexed;
        unsigned count = 0, instances = 0, start = 0;
        int base = 0;
        unsigned startInstance = 0;
    };
    bool SideWanted();
    void DrawAgain(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);
    void SideAfter(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);

    bool ReplayWanted();
    void NoteTargets(unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv);   // the game's OMSetRenderTargets
    void Replay(ID3D11DeviceContext* a_ctx, const DrawArgs& a_args, const Originals& a_originals);

    ID3D11Buffer* RightBlockBuffer();
    ID3D11Buffer* GameBlockBuffer();
    bool BlocksReady();
    const std::vector<float>& GameBlockNow();
    // the right eye's G-buffer skipped: rebuilds what its own last upload would have left in buffer 12
    std::vector<float> FinishRightBlocks(ID3D11DeviceContext* a_ctx, bool a_write, bool a_keep);
}
