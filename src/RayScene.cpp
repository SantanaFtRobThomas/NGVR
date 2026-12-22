#include "RayScene.h"
#include "RaySceneLogic.h"
#include "Config.h"
#include "Debug.h"

#include <d3d11.h>
#include <d3d12.h>
#undef ERROR

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <vector>

namespace ngvr::rayscene
{
    namespace
    {
        using Flag = RE::BSShaderProperty::EShaderPropertyFlag;
        using PassesFn = void*(RE::BSShaderProperty*, RE::BSGeometry*, std::uint32_t, void*);

        constexpr std::uint64_t kWindow = 600;
        constexpr std::size_t   kMax = 1 << 16;
        // as CommonLibF4's BSGeometry: type 3 a plain BSTriShape, 5 a mesh with LOD bands (cs4's census uses the same two)
        constexpr std::uint8_t kPlainType = 3;
        constexpr std::uint8_t kMeshLodType = 5;

        enum Kind : std::uint8_t { kPlain, kMeshLod, kCombined, kMerged, kMultiIndex, kOther, kKinds };
        constexpr const char* kKindNames[kKinds]{ "plain", "mesh LOD", "combined", "merged-instanced", "multi-index", "other" };
        enum Bit : std::uint16_t { kSkinned = 1, kAlpha = 2, kDecal = 4, kTwoSided = 8, kSettled = 16, kCpuData = 32, kOwnProperty = 64, kBlend = 128,
            kChecked = 256, kCopyFits = 512, kIndicesFit = 1024, kLodAgrees = 2048, kRowsFit = 4096, kColsFit = 8192, kTree = 16384 };
        constexpr std::uint32_t kChecks = 160;   // shapes whose CPU copy is decoded, a census
        constexpr std::uint32_t kCheckVertices = 8192;

        struct Seen
        {
            RE::BSGeometry* geom = nullptr;   // a key only: never read after the frame
            std::uint32_t   tris = 0;
            std::uint32_t   mode = 0;
            std::uint16_t   bits = 0;
            std::uint8_t    kind = kOther;
            std::uint8_t    type = 0;
            std::uint32_t   lodTris = 0;
        };
        std::array<std::atomic<const char*>, 16> g_typeNames{};
        struct LodExample { std::uint32_t tris = 0, bands[3]{}, renderable[4]{}; };
        std::array<LodExample, 6> g_lodExamples{};
        struct MergedExample { std::uint32_t tris = 0, verts = 0, perSlot = 0, start = 0, stride = 0, slotBytes = 0, records = 0, bands[4]{}; };
        std::array<MergedExample, 4> g_mergedExamples{};
        std::atomic<std::uint32_t> g_mergedExampleCount{ 0 };
        std::atomic<std::uint32_t> g_lodExampleCount{ 0 };
        std::atomic<std::uint32_t> g_checks{ 0 };

        // the copy's positions, half or full precision as its vertex description says, all inside the shape's own bound
        bool CopyFits(const RE::BSTriShape& a_shape, const RE::BSGraphics::TriShape& a_data)
        {
            using V = RE::BSGraphics::Vertex;
            auto desc = a_data.vertexDesc;
            const std::uint32_t stride = desc.GetSize();
            const bool full = desc.HasFlag(V::VF_FULLPREC);
            const auto* const bytes = static_cast<const std::uint8_t*>(a_data.vertexBuffer->data) + desc.GetAttributeOffset(V::VA_POSITION);
            const auto& b = a_shape.modelBound;
            const float limit = b.fRadius * 1.01f + 0.5f;
            const std::uint32_t n = std::min<std::uint32_t>(a_shape.numVertices, kCheckVertices);
            if (!stride || !n) return false;
            for (std::uint32_t i = 0; i < n; ++i) {
                float p[3];
                if (full) std::memcpy(p, bytes + static_cast<std::size_t>(i) * stride, sizeof p);
                else {
                    std::uint16_t h[3];
                    std::memcpy(h, bytes + static_cast<std::size_t>(i) * stride, sizeof h);
                    for (int k = 0; k < 3; ++k) p[k] = HalfToFloat(h[k]);
                }
                const float dx = p[0] - b.center.x, dy = p[1] - b.center.y, dz = p[2] - b.center.z;
                if (!(dx * dx + dy * dy + dz * dz <= limit * limit)) return false;
            }
            return true;
        }

        bool IndicesFit(const RE::BSTriShape& a_shape, const RE::BSGraphics::TriShape& a_data)
        {
            const auto* const ix = static_cast<const std::uint16_t*>(a_data.indexBuffer->data);
            const std::uint32_t n = std::min<std::uint32_t>(a_shape.numTriangles * 3, kCheckVertices * 3);
            for (std::uint32_t i = 0; i < n; ++i)
                if (ix[i] >= a_shape.numVertices) return false;
            return n > 0;
        }

        REL::THookVFT<PassesFn>* g_hook = nullptr;
        std::array<Seen, kMax>   g_seen{};
        std::atomic<std::uint32_t> g_count{ 0 };
        std::atomic<bool>        g_armed{ false };
        bool                     g_installed = false;

        // the game fills heap blocks on other threads; a block is usable once settled
        bool Settled(const RE::BSGraphics::Buffer* a_buffer)
        {
            return a_buffer && a_buffer->buffer && a_buffer->heapAllocated && !a_buffer->pendingCopy &&
                   std::atomic_ref<const std::uint32_t>(a_buffer->pendingRequests.load_unchecked()).load(std::memory_order_acquire) == 0;
        }

        std::uint32_t BufferBytes(void* a_buffer)
        {
            D3D11_BUFFER_DESC d{};
            static_cast<ID3D11Buffer*>(a_buffer)->GetDesc(&d);
            return d.ByteWidth;
        }

        void Note(RE::BSShaderProperty* a_property, RE::BSGeometry* a_geom, std::uint32_t a_mode)
        {
            const auto i = g_count.fetch_add(1, std::memory_order_relaxed);
            if (i >= kMax) return;
            Seen s;
            s.mode = a_mode;
            s.type = a_geom->type;
            auto* const tri = a_geom->IsTriShape();
            s.tris = tri ? tri->numTriangles : 0;
            s.kind = a_geom->IsBSMergeInstancedTriShape() ? kMerged
                   : a_geom->IsBSCombinedTriShape()       ? kCombined
                   : a_geom->IsMultiIndexTriShape()       ? kMultiIndex
                   : s.type == kPlainType                 ? kPlain
                   : s.type == kMeshLodType               ? kMeshLod
                                                          : kOther;
            if (a_property->flags.any(Flag::kSkinned) || a_geom->skinInstance) s.bits |= kSkinned;
            if (const auto* const alpha = a_geom->GetAlphaProperty()) {
                if (alpha->GetAlphaTesting()) s.bits |= kAlpha;
                if (alpha->GetAlphaBlending()) s.bits |= kBlend;
            }
            if (a_property->flags.any(Flag::kDecal, Flag::kDynamicDecal)) s.bits |= kDecal;
            if (a_property->flags.any(Flag::kTwoSided)) s.bits |= kTwoSided;
            if (a_property->flags.any(Flag::kTreeAnim)) s.bits |= kTree;
            if (a_geom->properties[1].get() == a_property) s.bits |= kOwnProperty;
            const auto* const shape = tri ? static_cast<const RE::BSGraphics::TriShape*>(a_geom->rendererData) : nullptr;
            if (shape && Settled(shape->vertexBuffer) && Settled(shape->indexBuffer)) s.bits |= kSettled;
            if (shape && shape->vertexBuffer && shape->vertexBuffer->data && !shape->vertexBuffer->invalidCpuData) s.bits |= kCpuData;
            {
                // which way round the rotation applies: the world bound's centre is the model bound's carried by the world transform
                const auto& w = a_geom->world;
                const auto& c = a_geom->modelBound.center;
                const auto& e = w.rotate.entry;
                const RE::NiPoint3 rows = w * c;
                const RE::NiPoint3 cols{ (e[0][0] * c.x + e[1][0] * c.y + e[2][0] * c.z) * w.scale + w.translate.x,
                    (e[0][1] * c.x + e[1][1] * c.y + e[2][1] * c.z) * w.scale + w.translate.y, (e[0][2] * c.x + e[1][2] * c.y + e[2][2] * c.z) * w.scale + w.translate.z };
                const auto& wc = a_geom->worldBound.center;
                const float tol = 0.5f + 1e-4f * (std::abs(wc.x) + std::abs(wc.y) + std::abs(wc.z));
                const auto fits = [&](const RE::NiPoint3& a_p) { return std::abs(a_p.x - wc.x) <= tol && std::abs(a_p.y - wc.y) <= tol && std::abs(a_p.z - wc.z) <= tol; };
                if (fits(rows)) s.bits |= kRowsFit;
                if (fits(cols)) s.bits |= kColsFit;
            }
            if (s.kind == kMeshLod) {
                s.lodTris = static_cast<const RE::BSMeshLODTriShape*>(tri)->lodTriangleCounts[0];
                if (s.lodTris == a_geom->GetRenderableTris(0)) s.bits |= kLodAgrees;
                if (const auto at = g_lodExampleCount.fetch_add(1, std::memory_order_relaxed); at < g_lodExamples.size()) {
                    auto& x = g_lodExamples[at];
                    const auto* const lod = static_cast<const RE::BSMeshLODTriShape*>(tri);
                    x.tris = tri->numTriangles;
                    for (int b = 0; b < 3; ++b) x.bands[b] = lod->lodTriangleCounts[b];
                    for (std::uint32_t m = 0; m < 4; ++m) x.renderable[m] = a_geom->GetRenderableTris(m);
                }
            }
            if (s.kind == kMerged) {
                if (const auto at = g_mergedExampleCount.fetch_add(1, std::memory_order_relaxed); at < g_mergedExamples.size()) {
                    auto& x = g_mergedExamples[at];
                    const auto* const m = static_cast<const RE::BSMergeInstancedTriShape*>(tri);
                    x.tris = tri->numTriangles;
                    x.verts = tri->numVertices;
                    x.perSlot = m->trianglesPerSlot;
                    x.start = m->startIndexSlot;
                    x.stride = m->vertexStride;
                    x.slotBytes = m->shapeIdLookupTable && m->shapeIdLookupTable->buffer ? BufferBytes(m->shapeIdLookupTable->buffer) : 0;
                    x.records = m->shapeDataBuffer ? m->shapeDataBuffer->elementCount : 0;
                    for (int b = 0; b < 4; ++b) x.bands[b] = m->lodTriangleCounts[b];
                }
            }
            auto& name = g_typeNames[s.type & 15];
            if (!name.load(std::memory_order_relaxed))
                if (const auto* const rtti = a_geom->GetRTTI()) name.store(rtti->GetName(), std::memory_order_relaxed);
            const bool plain = s.kind == kPlain || s.kind == kMeshLod;
            if (plain && (s.bits & kCpuData) && shape->indexBuffer && shape->indexBuffer->data && g_checks.fetch_add(1, std::memory_order_relaxed) < kChecks) {
                s.bits |= kChecked;
                if (CopyFits(*tri, *shape)) s.bits |= kCopyFits;
                if (IndicesFit(*tri, *shape)) s.bits |= kIndicesFit;
            }
            g_seen[i].tris = s.tris;
            g_seen[i].mode = s.mode;
            g_seen[i].bits = s.bits;
            g_seen[i].kind = s.kind;
            g_seen[i].type = s.type;
            g_seen[i].lodTris = s.lodTris;
            std::atomic_ref<RE::BSGeometry*>(g_seen[i].geom).store(a_geom, std::memory_order_release);
        }

        // each eye's drawn shapes for Record, unblended, unskinned and not decals; the rest is sorted on the render thread
        std::array<RE::BSGeometry*, kMax> g_shapes{};
        std::atomic<std::uint32_t> g_shapeCount{ 0 };
        std::atomic<bool>          g_capture{ false };
        std::uint32_t              g_taken = 0;

        // a vine's sheet is mostly holes, and whole it blacks out the wall behind; render thread only
        bool LeftOut(const RE::BSGeometry* a_geom)
        {
            const auto* const alpha = a_geom->GetAlphaProperty();
            if (!alpha || !alpha->GetAlphaTesting()) return false;
            const auto& parts = GetSettings().rtAoLeaveOut;
            const auto* const lighting = netimmerse_cast<RE::BSLightingShaderProperty*>(a_geom->properties[1].get());
            const auto* const material = lighting ? static_cast<const RE::BSLightingShaderMaterialBase*>(lighting->material) : nullptr;
            const auto* const diffuse = material ? material->diffuseTexture.get() : nullptr;
            const char* const name = diffuse ? diffuse->name.c_str() : nullptr;
            if (!name || !*name) return false;
            struct Known { RE::BSFixedString name; bool out; };   // holds the name, so its address isn't used again
            static std::unordered_map<const char*, Known> s_known;
            static std::string s_parts;
            if (s_parts != parts || s_known.size() > 4000) {
                s_known.clear();
                s_parts = parts;
            }
            auto it = s_known.find(name);
            if (it == s_known.end()) {
                it = s_known.emplace(name, Known{ diffuse->name, PathHasAny(name, parts) }).first;
                if (!GetSettings().rtAskHits.empty()) REX::INFO("ray scene: cut-out '{}' {} ([RayTracing] sAoLeaveOut)", name, it->second.out ? "left out" : "goes in whole");
            }
            return it->second.out;
        }

        void Keep(RE::BSShaderProperty* a_property, RE::BSGeometry* a_geom)
        {
            if (a_property->flags.any(Flag::kSkinned, Flag::kDecal, Flag::kDynamicDecal, Flag::kTreeAnim) || a_geom->skinInstance) return;
            // alpha-tested shapes go in whole: most are hard surfaces, tree leaves were left out above, and LeftOut drops the plants
            if (const auto* const alpha = a_geom->GetAlphaProperty(); alpha && alpha->GetAlphaBlending()) return;
            const auto i = g_shapeCount.fetch_add(1, std::memory_order_relaxed);
            if (i < kMax) std::atomic_ref<RE::BSGeometry*>(g_shapes[i]).store(a_geom, std::memory_order_release);
        }

        void* HookedPasses(RE::BSShaderProperty* a_self, RE::BSGeometry* a_geom, std::uint32_t a_mode, void* a_accumulator)
        {
            void* const passes = (*g_hook)(a_self, a_geom, a_mode, a_accumulator);
            if (g_armed.load(std::memory_order_relaxed) && a_self && a_geom) Note(a_self, a_geom, a_mode);
            if (g_capture.load(std::memory_order_relaxed) && a_self && a_geom) Keep(a_self, a_geom);
            return passes;
        }

        constexpr int           kSlots = 8;                  // as many as the probe's ring in RayProbe.cpp
        constexpr UINT64        kUploadBytes = 6ull << 20;   // a slot's new meshes, float positions and 16-bit indices
        constexpr UINT64        kScratchBytes = 12ull << 20;
        constexpr UINT          kMaxInstances = 8192;
        constexpr std::uint32_t kBuildTris = 40000;          // a record's new triangles, so a cell's arrival spreads over frames
        constexpr std::uint32_t kBuildMeshes = 96;
        constexpr std::uint64_t kUnseen = 1200;              // records before an unseen mesh's bottom level goes
        constexpr std::uint64_t kGrave = 32;                 // records before a dropped bottom level is released, past the ring's 8 slots

        struct Key
        {
            const void*   vb = nullptr;
            const void*   ib = nullptr;
            const void*   vdata = nullptr;
            const void*   idata = nullptr;
            std::uint64_t desc = 0;
            std::uint32_t tris = 0;
            std::uint32_t verts = 0;
            const void*   records = nullptr;   // a merged shape's placements, as two may share one mesh's buffers
            bool operator==(const Key&) const = default;
        };
        struct KeyHash
        {
            std::size_t operator()(const Key& a_k) const noexcept
            {
                std::size_t h = 1469598103934665603ull;
                for (const std::uint64_t v : { reinterpret_cast<std::uint64_t>(a_k.vb), reinterpret_cast<std::uint64_t>(a_k.ib), reinterpret_cast<std::uint64_t>(a_k.vdata),
                         reinterpret_cast<std::uint64_t>(a_k.idata), a_k.desc, static_cast<std::uint64_t>(a_k.tris) << 32 | a_k.verts, reinterpret_cast<std::uint64_t>(a_k.records) })
                    h = (h ^ v) * 1099511628211ull;
                return h;
            }
        };
        struct Mesh
        {
            ID3D12Resource* blas = nullptr;
            std::uint64_t   lastSeen = 0;
            std::uint32_t   tris = 0;
            std::uint64_t   bytes = 0;
            std::vector<float> corners;   // nine floats a triangle, only with sAskHits
        };
        struct SlotRes
        {
            ID3D12Resource*                 upload = nullptr;
            std::uint8_t*                   mapped = nullptr;
            ID3D12Resource*                 scratch = nullptr;
            ID3D12Resource*                 instances = nullptr;
            D3D12_RAYTRACING_INSTANCE_DESC* inst = nullptr;
            ID3D12Resource*                 tlas = nullptr;
            ID3D12Resource*                 tlasScratch = nullptr;
            bool                            ready = false;
        };
        struct Counts
        {
            std::uint64_t records = 0, shapes = 0, instances = 0, builtMeshes = 0, builtTris = 0, deferred = 0, notUsable = 0, kinds = 0, badIndices = 0, full = 0,
                          overflow = 0, failed = 0, misfit = 0, waiting = 0, mergedBuilt = 0, refused = 0, beyond = 0, kept = 0;
        };

        std::unordered_map<Key, Mesh, KeyHash>                g_meshes;
        std::vector<std::pair<ID3D12Resource*, std::uint64_t>> g_grave;
        SlotRes                                               g_slotRes[kSlots];
        std::uint64_t                                         g_records = 0;
        bool                                                  g_gpuFailed = false;
        Counts                                                g_win;
        std::vector<RE::BSGeometry*>                          g_take;

        using Clock = std::chrono::steady_clock;
        struct Remembered
        {
            Key               key;
            RE::NiTransform   world;
            float             centre[3]{}, radius = 0;
            Clock::time_point drawn{};
            std::uint64_t     record = 0;
            bool              still = false;   // a gun or a door on the move would leave its shade behind
        };
        bool SamePlace(const RE::NiTransform& a_a, const RE::NiTransform& a_b)
        {
            const auto &p = a_a.translate, &q = a_b.translate;
            if (std::abs(p.x - q.x) > 0.1f || std::abs(p.y - q.y) > 0.1f || std::abs(p.z - q.z) > 0.1f || a_a.scale != a_b.scale) return false;
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c)
                    if (std::abs(a_a.rotate.entry[r][c] - a_b.rotate.entry[r][c]) > 0.001f) return false;
            return true;
        }
        std::unordered_map<const void*, Remembered> g_placed;   // by shape: where each stood as it was last drawn; the key is never read through

        UINT64 Align(UINT64 a_v, UINT64 a_to) { return (a_v + a_to - 1) / a_to * a_to; }

        ID3D12Resource* Committed(ID3D12Device5* a_dev, UINT64 a_size, D3D12_HEAP_TYPE a_heap, D3D12_RESOURCE_FLAGS a_flags, D3D12_RESOURCE_STATES a_state)
        {
            D3D12_HEAP_PROPERTIES hp{};
            hp.Type = a_heap;
            D3D12_RESOURCE_DESC d{};
            d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            d.Width = a_size;
            d.Height = 1;
            d.DepthOrArraySize = 1;
            d.MipLevels = 1;
            d.SampleDesc.Count = 1;
            d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            d.Flags = a_flags;
            ID3D12Resource* r = nullptr;
            return SUCCEEDED(a_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, a_state, nullptr, IID_PPV_ARGS(&r))) ? r : nullptr;
        }

        bool MakeSlot(ID3D12Device5* a_dev, SlotRes& a_s)
        {
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS in{};
            in.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
            in.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
            in.NumDescs = kMaxInstances;
            in.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO pre{};
            a_dev->GetRaytracingAccelerationStructurePrebuildInfo(&in, &pre);
            constexpr auto uav = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            a_s.upload = Committed(a_dev, kUploadBytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ);
            a_s.scratch = Committed(a_dev, kScratchBytes, D3D12_HEAP_TYPE_DEFAULT, uav, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            a_s.instances = Committed(a_dev, sizeof(D3D12_RAYTRACING_INSTANCE_DESC) * kMaxInstances, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ);
            a_s.tlas = Committed(a_dev, pre.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, uav, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
            a_s.tlasScratch = Committed(a_dev, pre.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, uav, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            D3D12_RANGE none{ 0, 0 };
            if (!a_s.upload || !a_s.scratch || !a_s.instances || !a_s.tlas || !a_s.tlasScratch || FAILED(a_s.upload->Map(0, &none, reinterpret_cast<void**>(&a_s.mapped))) ||
                FAILED(a_s.instances->Map(0, &none, reinterpret_cast<void**>(&a_s.inst)))) {
                REX::WARN("ray scene: a slot's buffers couldn't be made, so the game's geometry isn't traced");
                return false;
            }
            a_s.ready = true;
            return true;
        }

        enum class Built { kOk, kFull, kBadIndices, kMisfit, kFailed };

        // one geometry's bottom level, its inputs already in the slot's upload space
        Built Commit(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, SlotRes& a_s, const D3D12_RAYTRACING_GEOMETRY_DESC& a_g, UINT64 a_bytes, UINT64& a_upload,
            UINT64& a_scratch, Mesh& a_mesh, std::uint32_t a_tris)
        {
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS in{};
            in.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
            in.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
            in.NumDescs = 1;
            in.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            in.pGeometryDescs = &a_g;
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO pre{};
            a_dev->GetRaytracingAccelerationStructurePrebuildInfo(&in, &pre);
            const UINT64 scratch = Align(pre.ScratchDataSizeInBytes, 256);
            if (a_scratch + scratch > kScratchBytes) return Built::kFull;
            a_mesh.blas = Committed(a_dev, Align(pre.ResultDataMaxSizeInBytes, 256), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
            if (!a_mesh.blas) return Built::kFailed;
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
            b.Inputs = in;
            b.DestAccelerationStructureData = a_mesh.blas->GetGPUVirtualAddress();
            b.ScratchAccelerationStructureData = a_s.scratch->GetGPUVirtualAddress() + a_scratch;
            a_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
            a_upload += a_bytes;
            a_scratch += scratch;
            a_mesh.tris = a_tris;
            a_mesh.bytes = pre.ResultDataMaxSizeInBytes;
            return Built::kOk;
        }

        // the vertex's position in the mesh's own space, half or full precision as its description says
        void Position(const std::uint8_t* a_v, bool a_full, float a_out[3])
        {
            if (a_full) {
                std::memcpy(a_out, a_v, 12);
                return;
            }
            std::uint16_t h[3];
            std::memcpy(h, a_v, sizeof h);
            for (int k = 0; k < 3; ++k) a_out[k] = HalfToFloat(h[k]);
        }

        // the mesh's positions as floats and its indices into the slot's upload space, then its bottom level
        Built Build(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, SlotRes& a_s, const RE::BSTriShape& a_shape, const RE::BSGraphics::TriShape& a_data,
            std::uint32_t a_tris, UINT64& a_upload, UINT64& a_scratch, Mesh& a_mesh)
        {
            using V = RE::BSGraphics::Vertex;
            auto desc = a_data.vertexDesc;
            const std::uint32_t stride = desc.GetSize();
            const std::uint32_t verts = a_shape.numVertices;
            if (!stride || !desc.HasFlag(V::VF_VERTEX)) return Built::kFailed;
            const bool full = desc.HasFlag(V::VF_FULLPREC);
            const UINT64 vbytes = Align(static_cast<UINT64>(verts) * 12, 16), ibytes = Align(static_cast<UINT64>(a_tris) * 6, 16);
            if (a_upload + vbytes + ibytes > kUploadBytes) return Built::kFull;
            auto* const pos = reinterpret_cast<float*>(a_s.mapped + a_upload);
            const auto* const src = static_cast<const std::uint8_t*>(a_data.vertexBuffer->data) + desc.GetAttributeOffset(V::VA_POSITION);
            for (std::uint32_t i = 0; i < verts; ++i) Position(src + static_cast<std::size_t>(i) * stride, full, pos + i * 3);
            auto* const idx = reinterpret_cast<std::uint16_t*>(a_s.mapped + a_upload + vbytes);
            const auto* const six = static_cast<const std::uint16_t*>(a_data.indexBuffer->data);
            for (std::uint32_t j = 0; j < a_tris * 3; ++j) {
                if (six[j] >= verts) return Built::kBadIndices;
                idx[j] = six[j];
            }
            if (!GetSettings().rtAskHits.empty())
                for (std::uint32_t j = 0; j < a_tris * 3; ++j) a_mesh.corners.insert(a_mesh.corners.end(), pos + six[j] * 3, pos + six[j] * 3 + 3);
            const D3D12_GPU_VIRTUAL_ADDRESS va = a_s.upload->GetGPUVirtualAddress() + a_upload;
            D3D12_RAYTRACING_GEOMETRY_DESC g{};
            g.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
            g.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
            g.Triangles.IndexFormat = DXGI_FORMAT_R16_UINT;
            g.Triangles.IndexCount = a_tris * 3;
            g.Triangles.IndexBuffer = va + vbytes;
            g.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
            g.Triangles.VertexCount = verts;
            g.Triangles.VertexBuffer = { va, 12 };
            return Commit(a_dev, a_list, a_s, g, vbytes + ibytes, a_upload, a_scratch, a_mesh, a_tris);
        }

        // rows, then position and scale, as cs4's occluder reads them; BuildMerged checks every placed vertex against the bound
        constexpr UINT kRecordBytes = 80;
        std::uint64_t g_orderFits[4]{};   // merged shapes by which ways round all their vertices fit the bound: neither, basis rows, matrix rows, both

        // the record's three rows, position and scale, applied as basis rows (a_order 0) or as matrix rows (1)
        void Placed(const float* a_r, const float a_p[3], int a_order, float a_out[3])
        {
            for (int k = 0; k < 3; ++k) {
                const float rotated = a_order == 0 ? a_p[0] * a_r[k] + a_p[1] * a_r[4 + k] + a_p[2] * a_r[8 + k] : a_p[0] * a_r[k * 4] + a_p[1] * a_r[k * 4 + 1] + a_p[2] * a_r[k * 4 + 2];
                a_out[k] = rotated * a_r[15] + a_r[12 + k];
            }
        }

        // each slot of trianglesPerSlot triangles is a shared mesh placed by its record, written out as bare triangles
        Built BuildMerged(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, SlotRes& a_s, const RE::BSMergeInstancedTriShape& a_shape,
            const RE::BSGraphics::TriShape& a_data, const std::vector<float>& a_records, std::uint32_t a_tris, UINT64& a_upload, UINT64& a_scratch, Mesh& a_mesh)
        {
            using V = RE::BSGraphics::Vertex;
            auto desc = a_data.vertexDesc;
            const std::uint32_t stride = a_shape.vertexStride, perSlot = a_shape.trianglesPerSlot, verts = a_shape.numVertices;
            const std::size_t records = a_records.size() / (kRecordBytes / 4);
            const auto* const lookup = a_shape.shapeIdLookupTable ? static_cast<const std::uint16_t*>(a_shape.shapeIdLookupTable->data) : nullptr;
            if (!stride || !perSlot || !records || !lookup || a_shape.shapeIdLookupTable->invalidCpuData) return Built::kFailed;
            const bool full = desc.HasFlag(V::VF_FULLPREC);
            const UINT64 bytes = Align(static_cast<UINT64>(a_tris) * 36, 16);
            if (a_upload + bytes > kUploadBytes) return Built::kFull;
            auto* const out = reinterpret_cast<float*>(a_s.mapped + a_upload);
            const auto* const src = static_cast<const std::uint8_t*>(a_data.vertexBuffer->data) + desc.GetAttributeOffset(V::VA_POSITION);
            const auto* const six = static_cast<const std::uint16_t*>(a_data.indexBuffer->data);
            const auto& b = a_shape.modelBound;
            const float limit = b.fRadius * 1.01f + 1.0f;
            // basis rows, cs4's order, are what gets built: a sphere's test can't always tell the two apart
            int fitBits = 0;
            for (const int order : { 1, 0 }) {
                bool fits = true;
                for (std::uint32_t t = 0; t < a_tris && fits; ++t) {
                    const std::uint16_t record = lookup[t / perSlot];
                    if (record >= records) return Built::kBadIndices;
                    for (int k = 0; k < 3; ++k) {
                        const std::uint16_t v = six[t * 3 + k];
                        if (v >= verts) return Built::kBadIndices;
                        float p[3];
                        Position(src + static_cast<std::size_t>(v) * stride, full, p);
                        float* const o = out + (static_cast<std::size_t>(t) * 3 + k) * 3;
                        Placed(a_records.data() + static_cast<std::size_t>(record) * (kRecordBytes / 4), p, order, o);
                        const float dx = o[0] - b.center.x, dy = o[1] - b.center.y, dz = o[2] - b.center.z;
                        fits = fits && dx * dx + dy * dy + dz * dz <= limit * limit;
                    }
                }
                fitBits |= fits ? (order == 0 ? 1 : 2) : 0;
                if (order == 0) ++g_orderFits[fitBits];
                if (fits && order == 0) {
                    if (!GetSettings().rtAskHits.empty()) a_mesh.corners.assign(out, out + static_cast<std::size_t>(a_tris) * 9);
                    D3D12_RAYTRACING_GEOMETRY_DESC g{};
                    g.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
                    g.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
                    g.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
                    g.Triangles.VertexCount = a_tris * 3;
                    g.Triangles.VertexBuffer = { a_s.upload->GetGPUVirtualAddress() + a_upload, 12 };
                    return Commit(a_dev, a_list, a_s, g, bytes, a_upload, a_scratch, a_mesh, a_tris);
                }
            }
            return Built::kMisfit;
        }

        // merged shapes whose records are on their way back from the card, and those already back
        struct Readback
        {
            Key           key;
            ID3D11Buffer* src = nullptr;   // held until copied, so the game can't free it first
            ID3D11Buffer* staging = nullptr;
            UINT          bytes = 0;
            bool          done = false;
        };
        std::vector<Readback>                                 g_readbacks;
        std::unordered_set<Key, KeyHash>                      g_refused;   // meshes a build turned down, not tried again
        std::unordered_map<Key, std::vector<float>, KeyHash>  g_mergedRecords;
        constexpr std::size_t                                 kReadbacks = 96;

        void Want(const Key& a_key, const RE::BSMergeInstancedTriShape& a_shape)
        {
            if (g_readbacks.size() >= kReadbacks || std::ranges::any_of(g_readbacks, [&](const Readback& a_r) { return a_r.key == a_key; })) return;
            const auto* const sb = a_shape.shapeDataBuffer;
            if (!sb || !sb->buffer || std::atomic_ref<const std::uint32_t>(sb->pendingRequests.load_unchecked()).load(std::memory_order_acquire) != 0) return;
            Readback r;
            r.key = a_key;
            r.src = reinterpret_cast<ID3D11Buffer*>(sb->buffer);
            r.src->AddRef();
            g_readbacks.push_back(r);
        }

        // the rotation's columns as rows: each world bound's centre came out that way, not as NiTransform's operator* has it
        void Place(D3D12_RAYTRACING_INSTANCE_DESC& a_d, const RE::NiTransform& a_w, const float a_origin[3], const Mesh& a_mesh, std::uint32_t a_index)
        {
            const auto& e = a_w.rotate.entry;
            const float t[3]{ a_w.translate.x, a_w.translate.y, a_w.translate.z };
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) a_d.Transform[r][c] = e[c][r] * a_w.scale;
                a_d.Transform[r][3] = static_cast<float>(static_cast<double>(t[r]) - a_origin[r]);
            }
            a_d.InstanceID = a_index;
            a_d.InstanceMask = 0xff;
            a_d.InstanceContributionToHitGroupIndex = 0;
            a_d.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE | D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_OPAQUE;
            a_d.AccelerationStructure = a_mesh.blas->GetGPUVirtualAddress();
        }

        // sAskHits: which shapes a ray meets, traced here on the CPU with what went into the scene
        struct Asked
        {
            const RE::BSGeometry* shape = nullptr;   // nullptr for one remembered, its name gone with it
            const Mesh*           mesh = nullptr;
            float                 rows[3][4]{};
        };
        std::vector<Asked> g_asked;
        void NoteAsked(const RE::BSGeometry* a_shape, const Mesh& a_mesh, const D3D12_RAYTRACING_INSTANCE_DESC& a_d)
        {
            Asked a{ a_shape, &a_mesh };
            std::memcpy(a.rows, a_d.Transform, sizeof a.rows);
            g_asked.push_back(a);
        }
        struct Met
        {
            float       t = 0;
            std::size_t asked = 0;
            float       normal[3]{};
        };
        // each shape's nearest crossing, nearest first
        std::vector<Met> Meet(const float a_from[3], const float a_dir[3], float a_far)
        {
            std::vector<Met> out;
            for (std::size_t s = 0; s < g_asked.size(); ++s) {
                const auto& a = g_asked[s];
                Met best{ a_far, s };
                bool any = false;
                const auto& c = a.mesh->corners;
                for (std::size_t i = 0; i + 8 < c.size(); i += 9) {
                    float p[3][3];
                    for (int k = 0; k < 3; ++k)
                        for (int r = 0; r < 3; ++r) p[k][r] = a.rows[r][0] * c[i + k * 3] + a.rows[r][1] * c[i + k * 3 + 1] + a.rows[r][2] * c[i + k * 3 + 2] + a.rows[r][3] - a_from[r];
                    float e1[3], e2[3];
                    for (int r = 0; r < 3; ++r) { e1[r] = p[1][r] - p[0][r]; e2[r] = p[2][r] - p[0][r]; }
                    const float h[3]{ a_dir[1] * e2[2] - a_dir[2] * e2[1], a_dir[2] * e2[0] - a_dir[0] * e2[2], a_dir[0] * e2[1] - a_dir[1] * e2[0] };
                    const float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
                    if (std::abs(det) < 1e-8f) continue;
                    const float f = 1 / det, u = -f * (p[0][0] * h[0] + p[0][1] * h[1] + p[0][2] * h[2]);
                    if (u < 0 || u > 1) continue;
                    const float q[3]{ p[0][2] * e1[1] - p[0][1] * e1[2], p[0][0] * e1[2] - p[0][2] * e1[0], p[0][1] * e1[0] - p[0][0] * e1[1] };
                    const float v = f * (a_dir[0] * q[0] + a_dir[1] * q[1] + a_dir[2] * q[2]);
                    if (v < 0 || u + v > 1) continue;
                    const float t = f * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
                    if (t <= 0 || t >= best.t) continue;
                    best.t = t;
                    any = true;
                    const float n[3]{ e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
                    const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    for (int r = 0; r < 3; ++r) best.normal[r] = len > 0 ? n[r] / len : 0;
                }
                if (any) out.push_back(best);
            }
            std::ranges::sort(out, {}, &Met::t);
            return out;
        }
        std::string Who(const Asked& a_a)
        {
            if (!a_a.shape) return "a remembered shape";
            std::string up;
            for (const RE::NiAVObject* o = a_a.shape; o && up.size() < 160; o = o->parent) up += std::format("{}'{}'", up.empty() ? "" : " in ", o->name.c_str() ? o->name.c_str() : "");
            const auto& b = a_a.shape->worldBound;
            std::string bands;
            auto* const shape = const_cast<RE::BSGeometry*>(a_a.shape);
            if (const auto* const m = shape->IsBSMergeInstancedTriShape()) {
                const auto& c = m->lodTriangleCounts;
                bands = std::format(", merged {}/{}/{}/{}, start {}", c[0], c[1], c[2], c[3], m->startIndexSlot);
            } else if (a_a.shape->type == kMeshLodType) {
                const auto& c = static_cast<const RE::BSMeshLODTriShape*>(a_a.shape)->lodTriangleCounts;
                bands = std::format(", bands {}/{}/{}", c[0], c[1], c[2]);
            }
            const auto* const prop = static_cast<const RE::BSShaderProperty*>(a_a.shape->properties[1].get());
            return std::format("{} (type {}, {} triangles{}, shader flags {:X}, flags {:X}, bound {:.0f} about ({:.0f} {:.0f} {:.0f}))", up, static_cast<int>(a_a.shape->type), a_a.mesh->tris, bands,
                prop ? prop->flags.underlying() : 0, a_a.shape->flags.flags, b.fRadius, b.center.x, b.center.y, b.center.z);
        }
        std::size_t g_askPoint = 0;   // one point a frame
        bool        g_asking = false;
        float       g_askAt[2]{};
        bool NextAsked()
        {
            const auto& ask = GetSettings().rtAskHits;
            std::size_t at = ask.find('|');
            for (std::size_t i = 0; i < g_askPoint && at != std::string::npos; ++i) at = ask.find(';', at + 1);
            return at != std::string::npos && std::sscanf(ask.c_str() + at + 1, "%f,%f", &g_askAt[0], &g_askAt[1]) == 2;
        }
        void AnswerAsked(const View& a_view, const float a_origin[3], float a_radius)
        {
            {
                const float u = g_askAt[0], v = g_askAt[1];
                const float clip[4]{ u * 2 - 1, 1 - v * 2, 0.5f, 1 };
                float p[4]{}, from[3], dir[3];
                for (int c = 0; c < 4; ++c)
                    for (int k = 0; k < 4; ++k) p[c] += clip[k] * a_view.clipToRel[k * 4 + c];
                for (int k = 0; k < 3; ++k) { from[k] = a_view.eye[k] - a_origin[k]; dir[k] = p[k] / p[3]; }
                const float len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
                for (float& d : dir) d /= len;
                const auto line = Meet(from, dir, 5000);
                if (line.empty()) {
                    REX::INFO("ray scene: at {:.3f},{:.3f} nothing", u, v);
                    return;
                }
                std::string all;
                for (std::size_t i = 0; i < line.size() && i < 8; ++i) all += std::format("; {:.1f} {}", line[i].t, Who(g_asked[line[i].asked]));
                REX::INFO("ray scene: at {:.3f},{:.3f}, along the eye's line{} ([RayTracing] sAskHits)", u, v, all);
                // the AO's rays from each surface the line meets near the first
                for (std::size_t i = 0; i < line.size() && i < 4 && line[i].t < line[0].t + 200; ++i) {
                    float n[3];
                    const float facing = line[i].normal[0] * dir[0] + line[i].normal[1] * dir[1] + line[i].normal[2] * dir[2];
                    for (int k = 0; k < 3; ++k) n[k] = facing > 0 ? -line[i].normal[k] : line[i].normal[k];
                    float start[3];
                    for (int k = 0; k < 3; ++k) start[k] = from[k] + dir[k] * line[i].t + n[k] * 0.004f * line[i].t;
                    std::map<std::size_t, std::pair<int, float>> who;
                    constexpr int kRays = 64;
                    int hit = 0;
                    for (int r = 0; r < kRays; ++r) {
                        const float z = 1 - 2 * (r + 0.5f) / kRays, a = 2.39996f * r, s = std::sqrt(1 - z * z);
                        float d[3]{ n[0] + s * std::cos(a), n[1] + s * std::sin(a), n[2] + z };
                        const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                        if (l < 1e-3f) continue;
                        for (float& x : d) x /= l;
                        const auto met = Meet(start, d, a_radius);
                        if (met.empty()) continue;
                        ++hit;
                        auto& w = who[met[0].asked];
                        w.second = w.first ? std::min(w.second, met[0].t) : met[0].t;
                        ++w.first;
                    }
                    std::string by;
                    for (const auto& [s, w] : who) by += std::format("; {} by {} (nearest {:.1f})", w.first, Who(g_asked[s]), w.second);
                    REX::INFO("ray scene:   from the surface at {:.1f}, {} of {} AO rays met{}", line[i].t, hit, kRays, by);
                }
            }
        }

        void Evict()
        {
            for (auto it = g_meshes.begin(); it != g_meshes.end();) {
                if (g_records - it->second.lastSeen > kUnseen) {
                    g_grave.emplace_back(it->second.blas, g_records);
                    it = g_meshes.erase(it);
                } else ++it;
            }
            std::erase_if(g_grave, [](const auto& a_g) {
                if (g_records - a_g.second <= kGrave) return false;
                a_g.first->Release();
                return true;
            });
        }

        void Census()
        {
            const auto n = std::min<std::uint32_t>(g_count.load(std::memory_order_acquire), kMax);
            std::vector<Seen> seen;
            seen.reserve(n);
            std::map<std::uint32_t, std::uint32_t> modes;
            std::array<std::uint32_t, 16> types{};
            for (std::uint32_t i = 0; i < n; ++i) {
                const auto* const geom = std::atomic_ref<RE::BSGeometry*>(g_seen[i].geom).load(std::memory_order_acquire);
                if (!geom) continue;
                seen.push_back(g_seen[i]);
                ++modes[g_seen[i].mode];
            }
            const std::size_t calls = seen.size();
            std::ranges::sort(seen, {}, [](const Seen& a_s) { return a_s.geom; });
            const auto [first, last] = std::ranges::unique(seen, {}, [](const Seen& a_s) { return a_s.geom; });
            seen.erase(first, last);
            std::array<std::uint32_t, kKinds> count{};
            std::array<std::uint64_t, kKinds> tris{};
            std::uint32_t skinned = 0, alpha = 0, blend = 0, decal = 0, two = 0, settled = 0, cpu = 0, own = 0, takeShapes = 0, checked = 0, fits = 0, indices = 0, lods = 0, lodAgree = 0, rowsFit = 0, colsFit = 0, statics = 0, trees = 0;
            std::uint64_t takeTris = 0, lodTris = 0;
            for (const auto& s : seen) {
                ++count[s.kind];
                tris[s.kind] += s.tris;
                ++types[s.type & 15];
                skinned += (s.bits & kSkinned) != 0;
                alpha += (s.bits & kAlpha) != 0;
                blend += (s.bits & kBlend) != 0;
                trees += (s.bits & kTree) != 0;
                checked += (s.bits & kChecked) != 0;
                fits += (s.bits & kCopyFits) != 0;
                indices += (s.bits & kIndicesFit) != 0;
                lods += s.kind == kMeshLod;
                lodAgree += (s.bits & kLodAgrees) != 0;
                lodTris += s.lodTris;
                if (s.kind == kPlain || s.kind == kMeshLod) {
                    ++statics;
                    rowsFit += (s.bits & kRowsFit) != 0;
                    colsFit += (s.bits & kColsFit) != 0;
                }
                decal += (s.bits & kDecal) != 0;
                two += (s.bits & kTwoSided) != 0;
                settled += (s.bits & kSettled) != 0;
                cpu += (s.bits & kCpuData) != 0;
                own += (s.bits & kOwnProperty) != 0;
                const bool take = (s.kind == kPlain || s.kind == kMeshLod) && (s.bits & kSettled) && !(s.bits & (kSkinned | kBlend | kDecal | kTree));
                takeShapes += take;
                takeTris += take ? s.tris : 0;
            }
            std::string line = std::format("ray scene: one frame's lit shapes: {} calls, {} shapes, {} with the shape's own property ([RayTracing] iProbe); render modes", calls, seen.size(), own);
            for (const auto& [mode, c] : modes) line += std::format(" {:#x}:{}", mode, c);
            line += "; type values";
            for (std::size_t t = 0; t < types.size(); ++t) {
                const char* const name = g_typeNames[t].load(std::memory_order_relaxed);
                if (types[t]) line += std::format(" {}:{} ({})", t, types[t], name ? name : "?");
            }
            for (int k = 0; k < kKinds; ++k) line += std::format("; {} {} ({} triangles)", kKindNames[k], count[k], tris[k]);
            line += std::format("; of all: skinned {}, alpha-tested {}, blended {}, tree leaves {}, decals {}, two-sided {}, buffers settled {}, CPU vertex copy {}", skinned, alpha, blend, trees, decal, two,
                settled, cpu);
            line += std::format("; CPU copies decoded {}: inside the shape's bound {}, indices inside its vertices {}", checked, fits, indices);
            line += std::format("; world bound's centre from the model bound's, of {} plain and mesh LOD: by rows {}, by columns {}", statics, rowsFit, colsFit);
            line += std::format("; mesh LOD's first band {} triangles, matching GetRenderableTris(0) in {} of {}; examples (triangles, bands, renderable in modes 0 to 3)", lodTris, lodAgree, lods);
            for (std::uint32_t i = 0; i < std::min<std::uint32_t>(g_lodExampleCount.load(std::memory_order_relaxed), static_cast<std::uint32_t>(g_lodExamples.size())); ++i) {
                const auto& x = g_lodExamples[i];
                line += std::format(" {}:{}/{}/{}:{}/{}/{}/{}", x.tris, x.bands[0], x.bands[1], x.bands[2], x.renderable[0], x.renderable[1], x.renderable[2], x.renderable[3]);
            }
            line += "; merged examples (triangles, vertices, a slot's triangles, first slot, stride, slot table bytes, records, bands)";
            for (std::uint32_t i = 0; i < std::min<std::uint32_t>(g_mergedExampleCount.load(std::memory_order_relaxed), static_cast<std::uint32_t>(g_mergedExamples.size())); ++i) {
                const auto& x = g_mergedExamples[i];
                line += std::format(" {}/{}/{}/{}/{}/{}/{}:{}/{}/{}/{}", x.tris, x.verts, x.perSlot, x.start, x.stride, x.slotBytes, x.records, x.bands[0], x.bands[1], x.bands[2], x.bands[3]);
            }
            line += std::format("; what the scene takes, plain and mesh LOD, settled, unblended, unskinned, no decals or leaves: {} shapes, {} triangles", takeShapes, takeTris);
            if (g_count.load(std::memory_order_relaxed) > kMax) line += std::format("; {} calls past the {} kept", g_count.load(std::memory_order_relaxed) - kMax, kMax);
            REX::INFO("{}", line);
        }
    }

    bool Install()
    {
        if (g_installed) return true;
        // slot 0x2B is GetRenderPasses in CommonLibF4's BSShaderProperty; Note checks each call's shape names the property as its own
        static REL::THookVFT<PassesFn> hook{ "BSLightingShaderProperty GetRenderPasses", REL::Offset{ RE::VTABLE::BSLightingShaderProperty[0].offset() }, 0x2B, &HookedPasses };
        g_hook = &hook;
        hook.Init();
        g_installed = hook.Enable();
        REX::INFO("ray scene: the lighting shader's pass hook {}", g_installed ? "installed" : "FAILED");
        return g_installed;
    }

    void Capture(bool a_on) { g_capture.store(a_on, std::memory_order_relaxed); }

    std::uint64_t Record(ID3D12Device5* a_dev, ID3D12GraphicsCommandList4* a_list, int a_slot, const float a_origin[3], float a_reach, std::span<const View> a_views, float a_near)
    {
        if (!g_capture.load(std::memory_order_relaxed) || g_gpuFailed || a_slot < 0 || a_slot >= kSlots || !a_dev || !a_list) return 0;
        auto& slot = g_slotRes[a_slot];
        if (!slot.ready && !MakeSlot(a_dev, slot)) {
            g_gpuFailed = true;
            return 0;
        }
        ++g_records;
        ++g_win.records;
        if (g_records % 64 == 0) Evict();
        const auto n = std::min<std::uint32_t>(g_shapeCount.load(std::memory_order_acquire), kMax);
        g_take.clear();
        for (std::uint32_t i = g_taken; i < n; ++i)
            if (auto* const g = std::atomic_ref<RE::BSGeometry*>(g_shapes[i]).load(std::memory_order_acquire)) g_take.push_back(g);
        g_taken = n;
        std::ranges::sort(g_take);
        g_take.erase(std::ranges::unique(g_take).begin(), g_take.end());
        g_win.shapes += g_take.size();

        const auto now = Clock::now();
        const float keep = GetSettings().rtKeepShapes;
        const bool ask = !a_views.empty() && !GetSettings().rtAskHits.empty() && DebugSecondsSinceLoad() >= static_cast<float>(std::atof(GetSettings().rtAskHits.c_str())) && NextAsked();
        g_asked.clear();
        UINT64 upload = 0, scratch = 0;
        std::uint32_t newTris = 0, newMeshes = 0, count = 0;
        for (auto* const g : g_take) {
            auto* const tri = g->IsTriShape();
            const auto* const data = tri ? static_cast<const RE::BSGraphics::TriShape*>(g->rendererData) : nullptr;
            if (!data || !Settled(data->vertexBuffer) || !Settled(data->indexBuffer) || !data->vertexBuffer->data || data->vertexBuffer->invalidCpuData ||
                !data->indexBuffer->data || data->indexBuffer->invalidCpuData) {
                ++g_win.notUsable;
                continue;
            }
            if (LeftOut(g)) continue;
            if (a_reach > 0) {
                const auto& wb = g->worldBound;
                const float dx = wb.center.x - a_origin[0], dy = wb.center.y - a_origin[1], dz = wb.center.z - a_origin[2];
                const float out = a_reach + wb.fRadius;
                if (dx * dx + dy * dy + dz * dz > out * out) {
                    ++g_win.beyond;
                    continue;
                }
            }
            auto* const merged = g->IsBSMergeInstancedTriShape();
            if (!merged && ((g->type != kPlainType && g->type != kMeshLodType) || g->IsBSCombinedTriShape() || g->IsMultiIndexTriShape())) {
                ++g_win.kinds;
                continue;
            }
            const std::uint32_t tris = tri->numTriangles;   // a mesh LOD's every band, until the census shows how its bands sit
            const Key key{ data->vertexBuffer, data->indexBuffer, data->vertexBuffer->data, data->indexBuffer->data, data->vertexDesc.desc, tris, tri->numVertices,
                merged && merged->shapeDataBuffer ? merged->shapeDataBuffer->buffer : nullptr };
            if (!tris || !key.verts) continue;
            auto it = g_meshes.find(key);
            if (it == g_meshes.end() && g_refused.contains(key)) {
                ++g_win.refused;
                continue;
            }
            if (it == g_meshes.end()) {
                if (newMeshes >= kBuildMeshes || (newMeshes && newTris + tris > kBuildTris)) {
                    ++g_win.deferred;
                    continue;
                }
                Mesh mesh;
                Built built = Built::kFailed;
                if (merged) {
                    const auto records = g_mergedRecords.find(key);
                    if (records == g_mergedRecords.end()) {
                        Want(key, *merged);
                        ++g_win.waiting;
                        continue;
                    }
                    built = BuildMerged(a_dev, a_list, slot, *merged, *data, records->second, tris, upload, scratch, mesh);
                    if (built != Built::kFull) g_mergedRecords.erase(records);
                    g_win.mergedBuilt += built == Built::kOk;
                } else built = Build(a_dev, a_list, slot, *tri, *data, tris, upload, scratch, mesh);
                if (built != Built::kOk && built != Built::kFull) {
                    if (g_refused.size() > 20000) g_refused.clear();
                    g_refused.insert(key);
                }
                switch (built) {
                case Built::kOk: break;
                case Built::kFull: ++g_win.full; continue;
                case Built::kBadIndices: ++g_win.badIndices; continue;
                case Built::kMisfit: ++g_win.misfit; continue;
                case Built::kFailed: ++g_win.failed; continue;
                }
                newTris += tris;
                ++newMeshes;
                it = g_meshes.emplace(key, mesh).first;
            }
            it->second.lastSeen = g_records;
            if (count >= kMaxInstances) {
                ++g_win.overflow;
                continue;
            }
            Place(slot.inst[count], g->world, a_origin, it->second, count);
            ++count;
            if (ask) NoteAsked(g, it->second, slot.inst[count - 1]);
            if (keep > 0) {
                const auto& wb = g->worldBound;
                Remembered& was = g_placed[g];
                const bool still = was.record && SamePlace(was.world, g->world);
                was = { key, g->world, { wb.center.x, wb.center.y, wb.center.z }, wb.fRadius, now, g_records, still };
            }
        }
        // a shape turned past the edge of sight isn't drawn, and took its shade off what still was
        if (keep <= 0) g_placed.clear();
        else if (!a_views.empty()) {
            std::erase_if(g_placed, [&](const auto& a_p) {
                const Remembered& p = a_p.second;
                if (p.record == g_records) return false;
                if (!p.still || std::chrono::duration<float>(now - p.drawn).count() > keep) return true;
                bool beside = false;
                for (const View& v : a_views) {
                    const float at[3]{ p.centre[0] - v.eye[0], p.centre[1] - v.eye[1], p.centre[2] - v.eye[2] };
                    if (v.planes.Whole(at, p.radius)) return true;   // in plain view and not drawn: moved, taken or hidden
                    beside = beside || v.planes.Any(at, p.radius + a_near);
                }
                const auto it = beside && count < kMaxInstances ? g_meshes.find(p.key) : g_meshes.end();
                if (it == g_meshes.end()) return false;
                it->second.lastSeen = g_records;
                Place(slot.inst[count], p.world, a_origin, it->second, count);
                ++count;
                if (ask) NoteAsked(nullptr, it->second, slot.inst[count - 1]);
                ++g_win.kept;
                return false;
            });
        }
        g_asking = ask;
        if (ask) {
            ++g_askPoint;
            AnswerAsked(a_views[0], a_origin, a_near);
        }
        g_win.builtMeshes += newMeshes;
        g_win.builtTris += newTris;
        g_win.instances += count;
        D3D12_RESOURCE_BARRIER uav{};
        uav.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        if (newMeshes) a_list->ResourceBarrier(1, &uav);
        if (!count) return 0;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
        b.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
        b.Inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;   // big merged shapes overlap, so the rays pay for a loose top level
        b.Inputs.NumDescs = count;
        b.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        b.Inputs.InstanceDescs = slot.instances->GetGPUVirtualAddress();
        b.DestAccelerationStructureData = slot.tlas->GetGPUVirtualAddress();
        b.ScratchAccelerationStructureData = slot.tlasScratch->GetGPUVirtualAddress();
        a_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
        a_list->ResourceBarrier(1, &uav);
        return slot.tlas->GetGPUVirtualAddress();
    }

    bool Asking(float a_at[2])
    {
        std::copy(std::begin(g_askAt), std::end(g_askAt), a_at);
        return g_asking;
    }

    void Answered(const void* a_card)
    {
        g_asking = false;
        if (!a_card) {
            REX::INFO("ray scene:   the card's answer didn't come back");
            return;
        }
        float start[8];
        std::memcpy(start, a_card, sizeof start);
        struct Hits { int n = 0; float nearest = 0; std::uint32_t low = ~0u, high = 0; };
        std::map<std::uint32_t, Hits> who;
        int hit = 0;
        for (int k = 0; k < 64; ++k) {
            std::uint32_t id;
            float t;
            std::memcpy(&id, static_cast<const std::uint8_t*>(a_card) + 32 + k * 8, 4);
            std::memcpy(&t, static_cast<const std::uint8_t*>(a_card) + 36 + k * 8, 4);
            if (id == 0xffffffffu) continue;
            ++hit;
            auto& w = who[id & 8191];
            w.nearest = w.n ? std::min(w.nearest, t) : t;
            ++w.n;
            w.low = std::min(w.low, id >> 13);
            w.high = std::max(w.high, id >> 13);
        }
        std::string by;
        for (const auto& [id, w] : who)
            by += std::format("; {} by {}: {} (nearest {:.1f}, its triangles {} to {})", w.n, id, id < g_asked.size() ? Who(g_asked[id]) : std::string("no such instance"), w.nearest, w.low, w.high);
        REX::INFO("ray scene:   the card, from ({:.1f} {:.1f} {:.1f}), {:.1f} away, normal ({:.2f} {:.2f} {:.2f}): {} of 64 met{}", start[0], start[1], start[2],
            std::sqrt(start[0] * start[0] + start[1] * start[1] + start[2] * start[2]), start[3], start[4], start[5], hit, by);
    }

    void Prepare(ID3D11Device* a_dev, ID3D11DeviceContext* a_ctx)
    {
        if (!g_capture.load(std::memory_order_relaxed) || !a_dev || !a_ctx) return;
        int copies = 0;
        for (auto& r : g_readbacks) {
            if (!r.staging) {
                if (copies >= 16) continue;
                D3D11_BUFFER_DESC sd{};
                r.src->GetDesc(&sd);
                D3D11_BUFFER_DESC d{};
                d.ByteWidth = sd.ByteWidth;
                d.Usage = D3D11_USAGE_STAGING;
                d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (sd.StructureByteStride == kRecordBytes && sd.ByteWidth >= kRecordBytes && SUCCEEDED(a_dev->CreateBuffer(&d, nullptr, &r.staging))) {
                    const D3D11_BOX box{ 0, 0, 0, sd.ByteWidth, 1, 1 };
                    a_ctx->CopySubresourceRegion(r.staging, 0, 0, 0, 0, r.src, 0, &box);
                    r.bytes = sd.ByteWidth;
                    ++copies;
                } else {
                    static bool s_said = false;
                    if (!s_said) { s_said = true; REX::WARN("ray scene: a merged shape's records are {} bytes each, not {}, so merged shapes aren't traced", sd.StructureByteStride, kRecordBytes); }
                    r.done = true;
                }
                r.src->Release();
                r.src = nullptr;
                continue;
            }
            D3D11_MAPPED_SUBRESOURCE m{};
            const HRESULT hr = a_ctx->Map(r.staging, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m);
            if (hr == DXGI_ERROR_WAS_STILL_DRAWING) continue;
            if (SUCCEEDED(hr)) {
                auto& v = g_mergedRecords[r.key];
                v.resize(r.bytes / 4);
                std::memcpy(v.data(), m.pData, r.bytes);
                a_ctx->Unmap(r.staging, 0);
            }
            r.done = true;
        }
        std::erase_if(g_readbacks, [](Readback& a_r) {
            if (!a_r.done) return false;
            if (a_r.src) a_r.src->Release();
            if (a_r.staging) a_r.staging->Release();
            return true;
        });
        // records a shape never came back for
        if (g_mergedRecords.size() > 4 * kReadbacks) g_mergedRecords.clear();
    }

    std::string Window()
    {
        std::uint64_t tris = 0, bytes = 0;
        for (const auto& [key, mesh] : g_meshes) {
            tris += mesh.tris;
            bytes += mesh.bytes;
        }
        const auto& w = g_win;
        const double per = w.records ? 1.0 / static_cast<double>(w.records) : 0.0;
        auto line = std::format("; scene: {} meshes kept, {} triangles, {} MB of bottom levels; a top level {:.0f} shapes, {:.0f} instances, {:.0f} of them out of sight; this window {} meshes built ({} triangles, {} merged), "
                                "{} put off to a later frame, {} waiting for merged records, unusable {} (buffers), {} (kinds), {} (indices), {} (outside the bound), {} (upload or scratch full), "
                                "{} (other), {} turned down before, {} past {} instances, {} beyond the AO's reach; merged shapes inside their bounds only as basis rows (cs4's order, built) {}, only as matrix rows {}, both {}, neither {}",
            g_meshes.size(), tris, bytes >> 20, w.shapes * per, w.instances * per, w.kept * per, w.builtMeshes, w.builtTris, w.mergedBuilt, w.deferred, w.waiting, w.notUsable, w.kinds, w.badIndices,
            w.misfit, w.full, w.failed, w.refused, w.overflow, kMaxInstances, w.beyond, g_orderFits[1], g_orderFits[2], g_orderFits[3], g_orderFits[0]);
        g_win = {};
        return line;
    }

    void OnPresent(std::uint64_t a_worldFrames)
    {
        if (!g_installed) return;
        if (g_capture.load(std::memory_order_relaxed)) {
            const auto kept = std::min<std::uint32_t>(g_shapeCount.load(std::memory_order_relaxed), kMax);
            for (std::uint32_t i = 0; i < kept; ++i) std::atomic_ref<RE::BSGeometry*>(g_shapes[i]).store(nullptr, std::memory_order_relaxed);
            g_shapeCount.store(0, std::memory_order_release);
            g_taken = 0;
        }
        static std::uint64_t s_last = a_worldFrames;
        if (g_armed.load(std::memory_order_relaxed)) {
            g_armed.store(false, std::memory_order_relaxed);
            Census();
            s_last = a_worldFrames;
            return;
        }
        if (a_worldFrames - s_last < kWindow) return;
        const auto n = std::min<std::uint32_t>(g_count.load(std::memory_order_relaxed), kMax);
        for (std::uint32_t i = 0; i < n; ++i) std::atomic_ref<RE::BSGeometry*>(g_seen[i].geom).store(nullptr, std::memory_order_relaxed);
        g_count.store(0, std::memory_order_release);
        g_checks.store(0, std::memory_order_relaxed);
        g_lodExampleCount.store(0, std::memory_order_relaxed);
        g_mergedExampleCount.store(0, std::memory_order_relaxed);
        g_armed.store(true, std::memory_order_release);
    }
}
