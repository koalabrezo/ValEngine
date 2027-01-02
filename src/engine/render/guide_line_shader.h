// HLSL of guide_line.cpp, compiled when the application starts.
#pragma once

static const char kShader[] = R"(
// q: exposure, length of the line, what a pixel measures at 1 cm
cbuffer C : register(b0) {
    row_major float4x4 vp;
    float4 eye;
    float4 q;
};

struct V {
    float4 p : SV_Position;
    float2 uv : U;
    float core : K;
};

static const float kWide = 9, kCore = 2.6;  // cm to each side, with its glow and without it

V vs(float3 p : P, float3 side : S, float2 t : T) {
    V o;
    float away = distance(p, eye.xyz);
    // from afar it stays a few pixels wide
    float wide = max(kWide, away * q.z * 3.5);
    p += side * t.x * wide;
    // a little closer to the eye than the floor, which is not as flat as its collision
    p += (eye.xyz - p) * min(.006, 5 / max(away, 1));
    o.p = mul(vp, float4(p, 1));
    o.uv = t;
    o.core = max(kCore / wide, .3);
    return o;
}

float4 ps(V i) : SV_Target {
    float x = abs(i.uv.x), soft = max(fwidth(i.uv.x), .02);
    float core = 1 - smoothstep(i.core - soft, i.core + soft, x);
    float glow = (1 - x) * (1 - x) * .35;
    // it starts and ends softly
    float ends = smoothstep(0, 60, i.uv.y) * smoothstep(0, 40, q.y - i.uv.y);
    float a = saturate(max(core * .92, glow)) * ends;
    return float4(lerp(float3(.03, .62, .22), float3(.09, .95, .34), core) / q.x, a);
}
)";
