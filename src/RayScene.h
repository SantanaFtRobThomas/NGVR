#pragma once
// [RayTracing] the geometry the game draws each frame, gathered for ray tracing (docs/RAYTRACING.md, step 2)
#include "RayProbeLogic.h"
#include <cstdint>
#include <span>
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
    struct View
    {
        rayprobe::SidePlanes planes;
        float                eye[3]{};
        float                clipToRel[16]{};   // row vectors, for [RayTracing] sAskHits
    };
    // at an eye's AO pass; a_views adds shapes lately drawn, out of sight but within a_near of it
    [[nodiscard]] std::uint64_t Record(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, int a_slot, const float a_origin[3], float a_reach = 0,
        std::span<const View> a_views = {}, float a_near = 0);
    // [RayTracing] sAskHits: the point of the left eye's picture the last Record asks about
    [[nodiscard]] bool Asking(float a_at[2]);
    // the card's answer: the rays' start and normal, then 64 instance indices and distances; nullptr when it didn't come
    void Answered(const void* a_card);
    // at an eye's AO pass with the game's D3D11 context, before Record: merged shapes' records copied back from the card
    void Prepare(ID3D11Device* a_dev, ID3D11DeviceContext* a_ctx);
    // the window's counts for the probe's log line, then cleared
    [[nodiscard]] std::string Window();
}
