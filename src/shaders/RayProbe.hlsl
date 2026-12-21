// the probe's rays and ray-traced AO; CMake's DXC builds it, as d3dcompiler_47 makes no DXIL
#define ROOT "RootConstants(num32BitConstants=32, b0), SRV(t1), UAV(u1), DescriptorTable(SRV(t0), UAV(u0))"

cbuffer Probe : register(b0)
{
    float4 r0, r1, r2, r3;   // clip space to the world less the eye's position, row vectors
    float4 eyeFromAnchor;    // the eye's position less the boxes' anchor
    float4 info;             // drawn width and height, 1 when depth runs 1 near to 0 far, 1 on a frame that counts
    float4 light;            // toward the light, and the shadow ray's length
    float4 mode;             // 1 checks the eye's rays against the game's depth, 2 traces AO at half size, 3 writes it open
};
Texture2D<float> depth : register(t0);
RaytracingAccelerationStructure scene : register(t1);
RWTexture2D<float> mask : register(u0);
RWByteAddressBuffer counts : register(u1);

float3 Rel(float2 a_px, float a_depth)
{
    float2 uv = (a_px + 0.5) / info.xy;
    float4 p = (uv.x * 2 - 1) * r0 + (1 - uv.y * 2) * r1 + a_depth * r2 + r3;
    return p.xyz / p.w;
}

// the eye ray's nearest hit, or -1
float Nearest(float3 a_origin, float3 a_dir, float a_tmax)
{
    RayDesc r;
    r.Origin = a_origin;
    r.Direction = a_dir;
    r.TMin = 1;
    r.TMax = a_tmax;
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, r);
    q.Proceed();
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? q.CommittedRayT() : -1;
}

bool Hit(float3 a_origin, float3 a_dir, float a_tmin, float a_tmax)
{
    RayDesc r;
    r.Origin = a_origin;
    r.Direction = a_dir;
    r.TMin = a_tmin;
    r.TMax = a_tmax;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, r);
    q.Proceed();
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
}

uint Hash(uint a_x)
{
    // the PCG hash's output step, so neighbouring pixels and frames get unrelated rays
    uint s = a_x * 747796405u + 2891336453u;
    uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
    return (w >> 22u) ^ w;
}

// a cosine-weighted direction around the normal
float3 Around(float3 a_n, float2 a_u)
{
    const float r = sqrt(a_u.x), phi = 6.2831853 * a_u.y;
    const float s = a_n.z >= 0 ? 1.0 : -1.0;
    const float a = -1.0 / (s + a_n.z), b = a_n.x * a_n.y * a;
    const float3 t = float3(1 + s * a_n.x * a_n.x * a, s * b, -s * a_n.x), u = float3(b, s + a_n.y * a_n.y * a, -a_n.y);
    return normalize(t * (r * cos(phi)) + u * (r * sin(phi)) + a_n * sqrt(max(0, 1 - a_u.x)));
}

float3 At(int2 a_px)
{
    const int2 px = clamp(a_px, int2(0, 0), int2(info.xy) - 1);
    return Rel(px, depth[px]);
}

// of the two neighbours each way, the one nearer in distance, so an edge never bends the normal
float3 Normal(int2 a_px, float3 a_p)
{
    const float3 l = At(a_px - int2(1, 0)), r = At(a_px + int2(1, 0)), u = At(a_px - int2(0, 1)), d = At(a_px + int2(0, 1));
    const float3 dx = abs(length(l) - length(a_p)) < abs(length(r) - length(a_p)) ? a_p - l : r - a_p;
    const float3 dy = abs(length(u) - length(a_p)) < abs(length(d) - length(a_p)) ? a_p - u : d - a_p;
    float3 n = normalize(cross(dx, dy));
    return dot(n, a_p) > 0 ? -n : n;
}

// [RayTracing] sAskHits: which instances 64 rays from one pixel meet, past both eyes' counts
void Answer(float3 a_from, float3 a_n)
{
    counts.Store3(32, asuint(a_from));
    counts.Store3(44, asuint(a_n));
    for (uint k = 0; k < 64; ++k) {
        RayDesc r;
        r.Origin = a_from;
        r.Direction = Around(a_n, float2((k + 0.5) / 64, frac(k * 0.618034)));
        r.TMin = 0;
        r.TMax = light.x;
        RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
        q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, r);
        q.Proceed();
        const bool met = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
        counts.Store2(64 + k * 8, met ? uint2(q.CommittedInstanceID() | q.CommittedPrimitiveIndex() << 13, asuint(q.CommittedRayT())) : uint2(0xffffffff, 0));
    }
}

// mode.yzw: half size, reach; light: radius, frame, rays, the lift a unit of distance
void Ao(uint2 a_h)
{
    if (any(a_h >= (uint2)mode.yz)) return;
    const int2 px = min(int2(a_h * 2), int2(info.xy) - 1);
    const float d = depth[px];
    const bool sky = info.z > 0 ? d <= 0 : d >= 1;
    if (sky || mode.x > 2.5) {
        mask[a_h] = 1;
        return;
    }
    const float3 p = Rel(px, d);
    const float seen = length(p);
    if (seen >= mode.w) {
        mask[a_h] = 1;
        return;
    }
    const float3 n = Normal(px, p);
    const float lift = 1 + light.w * seen;
    const uint rays = (uint)light.z, asked = (uint)eyeFromAnchor.w;
    if (asked > 0 && all(a_h == uint2((asked - 1) & 4095, (asked - 1) >> 12))) Answer(p + eyeFromAnchor.xyz + n * lift, n);
    uint hits = 0;
    // the R2 sequence from a place of each pixel's own covers the hemisphere evenly within a few frames
    const uint first = Hash(a_h.x + Hash(a_h.y));
    const uint2 start = uint2(first, Hash(first));
    for (uint k = 0; k < rays; ++k) {
        const float2 u = float2(start + ((uint)light.y * rays + k) * uint2(3242174889u, 2447445414u)) / 4294967296.0;
        hits += Hit(p + eyeFromAnchor.xyz + n * lift, Around(n, u), 0, light.x) ? 1 : 0;
    }
    if (info.w > 0) {
        const uint ground = WaveActiveCountBits(true), cast = WaveActiveSum(rays), hit = WaveActiveSum(hits);
        if (WaveIsFirstLane()) {
            counts.InterlockedAdd(0, ground);
            counts.InterlockedAdd(4, hit);
            counts.InterlockedAdd(8, cast);
        }
    }
    mask[a_h] = lerp(1 - (float)hits / rays, 1, saturate((seen - 0.8 * mode.w) / (0.2 * mode.w)));
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 a_id : SV_DispatchThreadID)
{
    if (mode.x > 1.5) {
        Ao(a_id.xy);
        return;
    }
    const bool inside = all(a_id.xy < (uint2)info.xy);
    const float d = inside ? depth[a_id.xy] : 0;
    const bool sky = info.z > 0 ? d <= 0 : d >= 1;
    // depth 0.5 is finite either way round, so it gives the pixel's direction even for the sky
    const float3 dir = normalize(Rel(a_id.xy, 0.5));
    const float3 surface = sky ? float3(0, 0, 0) : Rel(a_id.xy, d);
    if (mode.x > 0) {
        // wide: where the sizes are right, a hit is within 0.04% of the game's surface
        const float seen = length(surface), slack = 4 + 0.02 * seen;
        const float t = inside && !sky ? Nearest(eyeFromAnchor.xyz, dir, 1.1 * seen + slack) : -1;
        const bool agree = t >= 0 && abs(t - seen) <= slack, nearer = t >= 0 && t < seen - slack;
        if (info.w > 0) {
            const uint ground = WaveActiveCountBits(inside && !sky), agreed = WaveActiveCountBits(agree), extra = WaveActiveCountBits(nearer);
            if (WaveIsFirstLane()) {
                counts.InterlockedAdd(0, ground);
                counts.InterlockedAdd(4, agreed);
                counts.InterlockedAdd(8, extra);
            }
        }
        // mid grey on the game's surface, a tenth darker for each 2% nearer; white where nothing was met
        if (inside) mask[a_id.xy] = sky || t < 0 ? 1.0 : clamp(0.5 + 5 * (t - seen) / seen, 0.0, 0.9);
        return;
    }
    // the eye's ray stops at the game's surface, so the game's nearer geometry hides a box
    const bool box = inside && Hit(eyeFromAnchor.xyz, dir, 1, sky ? 1e7 : length(surface) - 1);
    const bool shade = inside && !sky && !box && Hit(surface + eyeFromAnchor.xyz, light.xyz, 2, light.w);
    if (info.w > 0) {
        const uint ground = WaveActiveCountBits(inside && !sky), shaded = WaveActiveCountBits(shade), boxes = WaveActiveCountBits(box);
        if (WaveIsFirstLane()) {
            counts.InterlockedAdd(0, ground);
            counts.InterlockedAdd(4, shaded);
            counts.InterlockedAdd(8, boxes);
        }
    }
    if (inside) mask[a_id.xy] = box ? 0.0 : shade ? 0.4 : 1.0;
}
