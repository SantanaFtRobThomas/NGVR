#pragma once
// [RayTracing] the geometry the game draws each frame, gathered for ray tracing (docs/RAYTRACING.md, step 2)
#include <cstdint>
#include <string>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D12Device5;
struct ID3D12GraphicsCommandList4;

namespace ngvr::rayscene
{
    // hooks the lighting shader's pass builder, where every lit shape the game draws passes
    bool Install();
    // once a frame: every 600 world renders one frame's shapes are counted by kind and logged
    void OnPresent(std::uint64_t a_worldFrames);
    // keep each eye's drawn shapes for Record from now on; the census needs none of this
    void Capture(bool a_on);
    // at an eye's AO pass: new bottom levels, then the eye's top level, less shapes past a_reach
    [[nodiscard]] std::uint64_t Record(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, int a_slot, const float a_origin[3], float a_reach = 0);
    // at an eye's AO pass with the game's D3D11 context, before Record: merged shapes' records copied back from the card
    void Prepare(ID3D11Device* a_dev, ID3D11DeviceContext* a_ctx);
    // the window's counts for the probe's log line, then cleared
    [[nodiscard]] std::string Window();
}
