// two rays a pixel, eye to boxes and surface to light; CMake's DXC builds it, as d3dcompiler_47 makes no DXIL
#define ROOT "RootConstants(num32BitConstants=32, b0), SRV(t1), UAV(u1), DescriptorTable(SRV(t0), UAV(u0))"

cbuffer Probe : register(b0)
{
    float4 r0, r1, r2, r3;   // clip space to the world less the eye's position, row vectors
    float4 eyeFromAnchor;    // the eye's position less the boxes' anchor
    float4 info;             // drawn width and height, 1 when depth runs 1 near to 0 far, 1 on a frame that counts
    float4 light;            // toward the light, and the shadow ray's length
    float4 pad;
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

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 a_id : SV_DispatchThreadID)
{
    const bool inside = all(a_id.xy < (uint2)info.xy);
    const float d = inside ? depth[a_id.xy] : 0;
    const bool sky = info.z > 0 ? d <= 0 : d >= 1;
    // depth 0.5 is finite either way round, so it gives the pixel's direction even for the sky
    const float3 dir = normalize(Rel(a_id.xy, 0.5));
    const float3 surface = sky ? float3(0, 0, 0) : Rel(a_id.xy, d);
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
