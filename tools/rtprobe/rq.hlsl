// rtprobe's rays: mode 0 primary hits from a camera, 1 one ambient-occlusion ray, 2 one sun-shadow ray, each per pixel
RaytracingAccelerationStructure scene : register(t0);
ByteAddressBuffer verts : register(t1);
RWStructuredBuffer<float4> gpos : register(u0);
RWStructuredBuffer<float4> gnrm : register(u1);
RWStructuredBuffer<float> outv : register(u2);
RWStructuredBuffer<uint> counts : register(u3);

cbuffer C : register(b0)
{
    uint W;
    uint H;
    uint mode;
    uint seed;
    float3 cam;
    float aoRange;
    float3 sun;
    uint grid;
    uint vertsPerBlas;
    uint3 pad;
};

uint Hash(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}

float Rand(inout uint s)
{
    s = Hash(s);
    return float(s & 0xffffff) / 16777216.0;
}

float3 Vert(uint blas, uint i) { return asfloat(verts.Load3((blas * vertsPerBlas + i) * 12)); }

// only the seed 0 pass counts, so the timed passes carry no atomics
void Count(uint slot, bool hit)
{
    if (seed != 0) return;
    const uint n = WaveActiveCountBits(hit);
    if (WaveIsFirstLane() && n) InterlockedAdd(counts[slot], n);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= W || id.y >= H) return;
    const uint idx = id.y * W + id.x;
    if (mode == 0) {
        const float2 uv = (float2(id.xy) + 0.5) / float2(W, H) * 2.0 - 1.0;
        const float3 dir = normalize(float3(uv.x, 1.0, -uv.y * float(H) / float(W) - 0.1));
        RayDesc r;
        r.Origin = cam;
        r.Direction = dir;
        r.TMin = 1.0;
        r.TMax = 100000.0;
        RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
        q.TraceRayInline(scene, 0, 0xff, r);
        q.Proceed();
        float4 p = 0, n = 0;
        const bool hit = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
        if (hit) {
            const uint blas = q.CommittedInstanceID(), prim = q.CommittedPrimitiveIndex();
            const uint quad = prim / 2, row = quad / grid, col = quad % grid;
            const uint v00 = row * (grid + 1) + col, v10 = v00 + 1, v01 = v00 + grid + 1, v11 = v01 + 1;
            const uint3 tri = (prim & 1) == 0 ? uint3(v00, v10, v11) : uint3(v00, v11, v01);
            const float3 a = Vert(blas, tri.x), b = Vert(blas, tri.y), c = Vert(blas, tri.z);
            float3 wn = normalize(mul((float3x3)q.CommittedObjectToWorld3x4(), cross(b - a, c - a)));
            if (dot(wn, dir) > 0) wn = -wn;
            p = float4(cam + dir * q.CommittedRayT(), 1);
            n = float4(wn, 0);
        }
        Count(0, hit);
        gpos[idx] = p;
        gnrm[idx] = n;
        return;
    }
    const float4 p = gpos[idx];
    if (p.w == 0) {
        outv[idx] = 1;
        return;
    }
    const float3 n = gnrm[idx].xyz;
    float3 dir = sun;
    if (mode == 1) {
        uint s = idx * 9781 + seed * 6271 + 1;
        const float u1 = Rand(s), u2 = Rand(s);
        const float rr = sqrt(u1), phi = 6.2831853 * u2;
        const float3 t = normalize(abs(n.z) < 0.9 ? cross(n, float3(0, 0, 1)) : cross(n, float3(1, 0, 0)));
        const float3 bt = cross(n, t);
        dir = normalize(t * rr * cos(phi) + bt * rr * sin(phi) + n * sqrt(max(0.0, 1.0 - u1)));
    }
    RayDesc r;
    r.Origin = p.xyz + n * 0.5;
    r.Direction = dir;
    r.TMin = 0.5;
    r.TMax = mode == 1 ? aoRange : 100000.0;
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_CLOSEST_HIT_SHADER> q;
    q.TraceRayInline(scene, 0, 0xff, r);
    q.Proceed();
    const bool hit = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
    Count(mode, hit);
    outv[idx] = hit ? 0.0 : 1.0;
}
