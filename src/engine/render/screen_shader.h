// HLSL of screen.cpp, compiled when the application starts.
#pragma once

static const char kShader[] = R"(
// corner, right, down: the rectangle in the world; q: exposure, 1 for an image without transparency, whose edges fade, and
// how much of the image is left out at each side
cbuffer C : register(b0) {
    row_major float4x4 vp;
    float4 corner, right, down, q;
};

struct V {
    float4 p : SV_Position;
    float2 uv : U;
    float2 at : A;  // place on the screen, from 0 to 1
};

V vs(uint i : SV_VertexID) {
    V o;
    o.at = float2(i & 1, i >> 1);
    o.p = mul(vp, float4(corner.xyz + right.xyz * o.at.x + down.xyz * o.at.y, 1));
    o.uv = q.zw + o.at * (1 - 2 * q.zw);
    return o;
}

Texture2D tImage : register(t0);
SamplerState sa : register(s0);

// The inverse of softTone (renderer_shader.h), so the video reaches the monitor with its own colors.
float4 ps(V i) : SV_Target {
    float4 t = tImage.Sample(sa, i.uv);
    float a = q.y > 0 ? 1 : t.a, seen = 1;
    if (q.y > 0) {
        // like a feathered mask with round corners; .30 of the height at each side
        float2 inside = min(i.at, 1 - i.at) * float2(16. / 9, 1);
        seen = smoothstep(0, 1, 1 - length(saturate(1 - inside / .30)));
    }
    if (a <= 0) discard;
    float3 c = min(t.rgb / a, .985) * seen * (q.y > 0 ? q.y : 1.0);  // q.y: video brightness (1 - Background Dim) when opaque
    float3 y = c < .04045 ? c / 12.92 : pow((c + .055) / 1.055, 2.4);
    float3 k = max(y - .3256, 0), high = (.226833 + .357881 * k) / (.701617 - k);
    float3 b = max(.0204999 - y, 0), low = .0270874 - .112864 * b / (.11625 - b);
    float3 x = y > .3256 ? high : y < .0204999 ? low : (y + .0074) / 1.03;
    return float4(max(x, 0) / q.x * a * saturate(seen * 6), a * seen);  // the curve gives a little light even to black
}
)";
