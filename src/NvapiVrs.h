#pragma once
// The declarations below follow nvapi.h and nvapi_interface.h of https://github.com/NVIDIA/nvapi (51e5aae), under this notice:
//
// SPDX-FileCopyrightText: Copyright (c) 2019-2026 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
// SPDX-License-Identifier: MIT
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
// modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

// functions are asked for by id through nvapi_QueryInterface, so no .lib links
#include <cstdint>
#include <dxgiformat.h>

namespace ngvr::nvapi
{
    using Status = int;
    constexpr Status kOk = 0;

    constexpr std::uint32_t kInitialize = 0x0150e828;
    constexpr std::uint32_t kGetGraphicsCapabilities = 0x52b1499a;
    constexpr std::uint32_t kSetViewportsPixelShadingRates = 0x34f7938f;
    constexpr std::uint32_t kCreateShadingRateResourceView = 0x99ca2dff;
    constexpr std::uint32_t kSetShadingRateResourceView = 0x1b0c2f83;

    // as NV_D3D1x_GRAPHICS_CAPS_V2, the version the driver is asked to fill
    struct GraphicsCaps
    {
        std::uint32_t exclusiveScissorRects : 1;
        std::uint32_t variablePixelRateShading : 1;
        std::uint32_t fastUavClear : 1;
        std::uint32_t reservedBits : 29;
        std::uint16_t sm[4];
        std::uint32_t reserved[13];
    };

    // as NV_D3D11_VIEWPORT_SHADING_RATE_DESC_V1: the rate image's texels index the table
    struct ViewportRates
    {
        bool enable;
        int table[16];
    };

    // as NV_D3D11_VIEWPORTS_SHADING_RATE_DESC_V1; a count of 0 turns rates off in every viewport
    struct ViewportsRates
    {
        std::uint32_t version;
        std::uint32_t count;
        ViewportRates* viewports;
    };

    // as NV_D3D11_SHADING_RATE_RESOURCE_VIEW_DESC_V1, with its union's larger member
    struct RateViewDesc
    {
        std::uint32_t version;
        DXGI_FORMAT format;
        int dimension;
        std::uint32_t mipSlice;
        std::uint32_t firstArraySlice;
        std::uint32_t arraySize;
    };
    constexpr int kTexture2D = 4;
    constexpr std::uint32_t kMaxViewports = 16;

    // as MAKE_NVAPI_VERSION: the driver checks each struct's size through it
    template <class T>
    constexpr std::uint32_t Version(std::uint32_t a_version) { return static_cast<std::uint32_t>(sizeof(T)) | (a_version << 16); }

    static_assert(sizeof(GraphicsCaps) == 64 && sizeof(ViewportRates) == 68 && sizeof(ViewportsRates) == 16 && sizeof(RateViewDesc) == 24);
}
