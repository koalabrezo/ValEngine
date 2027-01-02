// HLSL of renderer.cpp, compiled when the application starts.
#pragma once

static const char* kShader = R"(
cbuffer C : register(b0) {
    row_major float4x4 vp;
    float4 bmin;
    float4 bmax;
    float4 color;
    float4 sun;
    float4 light;  // light: sun, ambient, exposure
};

struct V {
    float4 p : SV_Position;
    float3 w : W;
    float3 n : N;
};

static const float3 N6[6] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };

V vs(uint i : SV_VertexID) {
    static const float2 q[6] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
    uint f = i / 6;
    float2 c = q[i % 6];
    float3 n = N6[f], u;
    float side = (f & 1) ? 0 : 1;
    if (f < 2) u = float3(side, c.x, c.y);
    else if (f < 4) u = float3(c.x, side, c.y);
    else u = float3(c.x, c.y, side);
    V o;
    o.w = lerp(bmin.xyz, bmax.xyz, u);
    o.n = n;
    o.p = mul(vp, float4(o.w, 1));
    return o;
}

float4 ps(V i) : SV_Target {
    if (color.w < -1) return float4(color.rgb, 1);
    float2 g = abs(i.n.x) > .5 ? i.w.yz : abs(i.n.y) > .5 ? i.w.xz : i.w.xy;
    float2 d = abs(frac(g / 100 - .5) - .5) / max(fwidth(g / 100), 1e-5);
    float ln = 1 - saturate(min(d.x, d.y));
    float3 base = color.rgb * (1 + color.w * ln);
    float diffuse = saturate(dot(i.n, normalize(sun.xyz)));
    float3 c = base * (diffuse * light.x * float3(1, .95, .85) * 1.6 + light.y * float3(.8, .9, 1) * (.75 + .25 * i.n.z));
    return float4(c, 1);
}

// Final step. What VALORANT shows on Low: the light in a straight line, cut at white, with a short toe. The game keeps it in a table of
// 32 steps for each color, and the step where white is cut comes out as a slope, from kStep on. Checked against a picture of the
// game: the whole range within 1%. The rhythm mode, which is ours, has a long shoulder up to 16 (softTone).
Texture2D tImg : register(t0), tFlash : register(t1);
SamplerState sFlash : register(s0);
float4 vsF(uint i : SV_VertexID) : SV_Position { return float4(float2((i << 1) & 2, i & 2) * 2 - 1, 0, 1); }

static const float kStep = .746832, kStepShown = .886951, kStepSize = .451613;  // kStepShown: as the monitor takes it
float3 toMonitor(float3 x) { return x < .003131 ? x * 12.92 : 1.055 * pow(max(x, 1e-6), 1 / 2.4) - .055; }
float3 fromMonitor(float3 x) { return x < .04045 ? x / 12.92 : pow((max(x, 0) + .055) / 1.055, 2.4); }

float3 tone(float3 x) {
    float3 m = max(x, .0270874), b = max(.0270874 - x, 0);
    float3 straight = m * 1.03 - b * .11625 / (b + .112864) - .0074;
    float3 slope = fromMonitor(lerp(kStepShown, 1, saturate(log2(max(x, kStep) / kStep) / kStepSize)));
    return saturate(x > kStep ? slope : straight);
}

float3 softTone(float3 x) {
    float3 a = max(x, .323301), m = clamp(x, .0270874, .323301), b = max(.0270874 - x, 0);
    return saturate((a * .701617 - .226833) / (a + .357881) + m * 1.03 - b * .11625 / (b + .112864) - .0054 - .002);
}

// The inverse of tone.
float3 untone(float3 y) {
    float3 q = max(.0205 - y, 0), low = .0270874 - q * .112864 / (.11625 - q);
    float3 high = kStep * exp2(kStepSize * (toMonitor(min(y, 1)) - kStepShown) / (1 - kStepShown));
    return y > kStep * 1.03 - .0074 ? high : y < .0205 ? low : (y + .0074) / 1.03;
}

bool isDrawn(float3 drawn, float3 was) {
    float3 far = abs(sqrt(max(drawn, 0)) - sqrt(was));
    return max(far.r, max(far.g, far.b)) >= .001;
}

// Colors as the screen shows them (see beginScreenColors); on the way back, only where something was drawn.
float4 psToScreen(float4 p : SV_Position) : SV_Target { return float4(tone(max(tImg.Load(int3(p.xy, 0)).rgb * light.z, 0)), 1); }

struct Returned { float4 color : SV_Target0; float noHalo : SV_Target1; };
Returned psFromScreen(float4 p : SV_Position) {
    float3 drawn = tImg.Load(int3(p.xy, 0)).rgb, was = tone(max(tFlash.Load(int3(p.xy, 0)).rgb * light.z, 0));
    if (!isDrawn(drawn, was)) discard;
    Returned r;
    r.color = float4(max(untone(drawn), 0) / light.z, 1);
    r.noHalo = 1;
    return r;
}

// With antialiasing each pixel has several points (samples): the same passes, point by point. tMany: the world; tDrawn: the screen colors
Texture2DMS<float4> tMany : register(t2);
Texture2DMS<float> tManyZ : register(t3);
Texture2DMS<uint2> tManyMark : register(t4);
Texture2DMS<float4> tDrawn : register(t5);

float3 wasAt(int2 at, uint s) { return tone(max(tMany.Load(at, s).rgb * light.z, 0)); }
float4 psToScreenMany(float4 p : SV_Position, uint s : SV_SampleIndex) : SV_Target { return float4(wasAt(int2(p.xy), s), 1); }

float4 psFromScreenMany(float4 p : SV_Position, uint s : SV_SampleIndex) : SV_Target {
    float3 drawn = tDrawn.Load(int2(p.xy), s).rgb;
    if (!isDrawn(drawn, wasAt(int2(p.xy), s))) discard;
    return float4(max(untone(drawn), 0) / light.z, 1);
}

// bmax.w: points in each pixel
float4 psNoHaloMany(float4 p : SV_Position) : SV_Target {
    float covered = 0;
    for (int s = 0; s < int(bmax.w); s++) covered += isDrawn(tDrawn.Load(int2(p.xy), s).rgb, wasAt(int2(p.xy), s)) ? 1 : 0;
    return covered / bmax.w;
}

// The depth and the mask with one point in each pixel, always the same one: between two of them there is no depth to speak of.
struct Flat { float z : SV_Target0; uint2 mark : SV_Target1; };
Flat psFlat(float4 p : SV_Position) {
    Flat r;
    r.z = tManyZ.Load(int2(p.xy), 0);
    r.mark = tManyMark.Load(int2(p.xy), 0);
    return r;
}

float lineAt(float away, float wide) { return exp(-away * away / (wide * wide)); }

// Three hexagons of light on the floor. q: from the middle, in units of a screen of 1080 lines
float platform(float2 q) {
    static const float3 ring[3] = { {780, 240, 18}, {848, 419, 35}, {924, 606, 56} };  // height, how wide and how deep
    float lit = 0;
    for (int k = 0; k < 3; k++) {
        float2 corner[6] = { {-1,0}, {-.52,-.86}, {.52,-.86}, {1,0}, {.56,1.05}, {-.56,1.05} };
        float least = 1e4;
        for (int e = 0; e < 6; e++) {
            float2 from = float2(corner[e].x * ring[k].y, ring[k].x + corner[e].y * ring[k].z);
            float2 to = float2(corner[(e + 1) % 6].x * ring[k].y, ring[k].x + corner[(e + 1) % 6].y * ring[k].z);
            float2 d = to - from, v = q - from;
            least = min(least, length(v - d * saturate(dot(v, d) / dot(d, d))));
        }
        lit += lineAt(least, 1.7) + .32 * lineAt(least, 7);
    }
    return lit;
}

// The room of the Collection, in the colors of the monitor. tImg: what is behind the skin. bmin: 1 / size of the screen; color: how
// much of the picture is seen, how far to the right the room is, the panels at the sides and the platform; sun.x: time
float4 psRoom(float4 p : SV_Position) : SV_Target {
    float high = 1 / bmin.y, unit = high / 1080, left = p.x / unit;
    float2 at = float2(left - .5 / bmin.x / unit, p.y / unit), q = float2(at.x - color.y, at.y);
    float3 c = lerp(float3(.063, .094, .149), float3(.122, .133, .176), smoothstep(20, 330, q.y));
    c += float3(-.004, .055, .094) * exp(-dot((q - float2(-60, 930)) / float2(620, 210), (q - float2(-60, 930)) / float2(620, 210)));
    // thin lines that cross, with a light that runs along them
    for (int k = 0; k < 2; k++) {
        float side = k ? 1 : -1, across = q.x * .72 + side * q.y * .69 + 130, along = q.x * .69 - side * q.y * .72;
        float n = floor(across / 470), away = (frac(across / 470) - .5) * 470;
        float runs = pow(.5 + .5 * sin(along * .0036 + sun.x * .3 * side + n * 2.4), 8);
        c += float3(.04, .14, .2) * lineAt(away, 1) * (.13 + .55 * runs) + float3(.02, .07, .11) * lineAt(away, 8) * runs * .22;
    }
    float2 u = float2(q.x / 2006 + .5, (q.y - 540) / 1128 + .5);  // a little larger than the screen, as in the game
    float4 picture = tImg.SampleLevel(sFlash, u, 0);
    float inside = smoothstep(0, .06, u.x) * smoothstep(0, .06, 1 - u.x);
    c = lerp(c, picture.rgb, picture.a * color.x * inside);
    c += float3(.36, .47, .5) * platform(q) * .33 * color.w * saturate(1.25 - abs(q.x) / 640);
    float2 far = q - float2(0, 560);
    far /= float2(720, far.y < 0 ? 440 : 600);
    float panel = max(smoothstep(.86, 1.2, length(far)), 1 - smoothstep(438, 500, left));
    c = lerp(c, float3(.031, .106, .161), panel * color.z);
    if (sun.y < 1) c = lerp(toMonitor(tone(max(tFlash.Load(int3(p.xy, 0)).rgb * light.z, 0))), c, sun.y);
    // a grain too small to be seen, or the soft shades would show steps
    c += (frac(52.9829189 * frac(dot(p.xy, float2(.06711056, .00583715)))) - .5) / 255;
    return float4(max(untone(fromMonitor(saturate(c))), 0) / light.z, 1);
}

// shade: what the vignette leaves of the light
float3 inMonitor(float3 x, float3 halo, float shade) {
    if (light.w == 1) return x;
    x = (max(x * light.z, 0) + halo) * shade;
    return toMonitor(light.w == 2 ? softTone(x) : tone(x));
}

// many: the average of the points of the pixel, each one already in its final color: before the curve, one point of the sun or of a
// lamp would win over all the others and the edge would stay jagged
float3 finished(int2 at, float3 halo, float shade, bool many) {
    if (!many) return inMonitor(tImg.Load(int3(at, 0)).rgb, halo, shade);
    float3 sum = 0;
    for (int s = 0; s < int(bmax.w); s++) sum += inMonitor(tMany.Load(at, s).rgb, halo, shade);
    return sum / bmax.w;
}

// sun.z: how much more contrast in the middle tones; black, white and the exact middle stay. sun.w: 1, or the power of the gamma
float3 adjusted(float3 c) {
    if (sun.z > 0) {
        float y = dot(c, float3(.3, .59, .11));
        c = saturate(c * (1 + sun.z * (1 - y) * (2 * y - 1)));
    }
    return sun.w == 1 ? c : pow(max(c, 1e-6), sun.w);
}

// bmin: 1 / size of the screen; bmax: size of the image of the world, and whether it is another one; sun.xy: how far the edges are
// for the vignette, which is the one of Unreal (light falls with the fourth power of the cosine); 0: none
float3 finalImage(float4 p, bool many) {
    float3 halo = light.y > 0 ? tFlash.SampleLevel(sFlash, p.xy * bmin.xy, 0).rgb * light.y : 0;
    float2 away = (p.xy * bmin.xy * 2 - 1) * sun.xy;
    float falls = 1 / (1 + dot(away, away)), shade = falls * falls;
    if (bmax.z == 0) return adjusted(finished(int2(p.xy), halo, shade, many));
    // each point in its final color before they are mixed: a bright one would keep its edge jagged
    float2 at = p.xy * bmin.xy * bmax.xy - .5, f = frac(at);
    int2 a = int2(floor(at)), last = int2(bmax.xy) - 1;
    float3 c[4];
    for (int k = 0; k < 4; k++) c[k] = finished(clamp(a + int2(k & 1, k >> 1), 0, last), halo, shade, many);
    return adjusted(lerp(lerp(c[0], c[1], f.x), lerp(c[2], c[3], f.x), f.y));
}

float4 psF(float4 p : SV_Position) : SV_Target { return float4(finalImage(p, false), 1); }
float4 psFMany(float4 p : SV_Position) : SV_Target { return float4(finalImage(p, true), 1); }

// Each point away from the average of its four neighbors, and less where they are already near black or white: the way of AMD's CAS,
// at its mildest. It works on the colors of the monitor.
float4 psSharpen(float4 p : SV_Position) : SV_Target {
    static const int2 side[4] = { {-1,0}, {1,0}, {0,-1}, {0,1} };
    uint wide, high;
    tImg.GetDimensions(wide, high);
    int2 at = int2(p.xy), last = int2(wide, high) - 1;
    float3 c = tImg.Load(int3(at, 0)).rgb, least = c, most = c, sum = 0;
    for (int k = 0; k < 4; k++) {
        float3 one = tImg.Load(int3(clamp(at + side[k], 0, last), 0)).rgb;
        least = min(least, one);
        most = max(most, one);
        sum += one;
    }
    float3 takes = -.125 * sqrt(saturate(min(least, 1 - most) / max(most, 1e-4)));
    return float4(saturate((c + sum * takes) / (1 + 4 * takes)), 1);
}

// The screen on the window, whatever the shape of each one. bmin: 1 / size of the picture in the window; bmax: where it starts
float4 psStretch(float4 p : SV_Position) : SV_Target { return float4(tImg.SampleLevel(sFlash, (p.xy - bmax.xy) * bmin.xy, 0).rgb, 1); }

// Halo around bright things (bloom), with Unreal's gaussian math. bmin: 1 / target size; bmax: blur step and radius; color: tint
// of the stage; sun.x: there is a smaller stage to add.
float4 psDownscale(float4 p : SV_Position) : SV_Target {
    // half the size, average of 16 points. The first time it separates what glows, with the Ascent threshold (-0.5)
    float2 u = p.xy * bmin.xy, q = bmin.xy * .25;
    float3 c = 0;
    for (int k = 0; k < 4; k++) {
        float2 at = u + q * float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1);
        float3 one = tImg.SampleLevel(sFlash, at, 0).rgb;
        if (light.x > 0) one = lerp(one, min(one, .3), tFlash.SampleLevel(sFlash, at, 0).r);  // no halo: as a plain wall
        c += one * .25;
    }
    if (light.x > 0) {
        c = min(max(c * light.z, 0), 1000);
        c *= saturate((dot(c, float3(.3, .59, .11)) + .5) * .5);
    }
    return float4(c, 1);
}

float4 psBlur(float4 p : SV_Position) : SV_Target {
    float2 u = p.xy * bmin.xy;
    float3 c = 0;
    float t = 0;
    int n = int(ceil(bmax.z));
    for (int k = -n; k <= n; k++) {
        float d = k / bmax.z, g = exp(-16.7 * d * d);
        c += tImg.SampleLevel(sFlash, u + bmax.xy * k, 0).rgb * g;
        t += g;
    }
    c *= color.rgb / t;
    if (sun.x > 0) c += tFlash.SampleLevel(sFlash, u, 0).rgb;
    return float4(c, 1);
}
)";
