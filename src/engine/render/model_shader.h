// HLSL of model.cpp, compiled when the application starts.
#pragma once
#include "engine/render/model.h"

const char* const kFxModel = R"(
cbuffer Q : register(b0) {
    row_major float4x4 vp;
    float4 eye, sun, light;
    float4 mark[128];
};

cbuffer O : register(b1) { row_major float4x4 bone[160]; };
cbuffer M : register(b2) { float4 tint, uses; };
Texture2D tColor : register(t0);
Texture2D tNor : register(t1);
Texture2D tMra : register(t2);
Texture2D tAem : register(t3);
SamplerState s0 : register(s0);

struct V {
    float4 p : SV_Position;
    float3 w : W;
    float3 n : N;
    float2 uv : T;
};

V vs(float3 p : P, float3 n : N, float2 uv : T, uint4 o : O, float4 k : K) {
    row_major float4x4 m = bone[o.x] * k.x + bone[o.y] * k.y + bone[o.z] * k.z + bone[o.w] * k.w;
    V r;
    r.w = mul(float4(p, 1), m).xyz;
    r.n = mul(n, (float3x3)m);
    r.uv = uv;
    r.p = mul(vp, float4(r.w, 1));
    return r;
}

float4 ps(V i) : SV_Target {
    float4 t = uses.x > 0 ? tColor.Sample(s0, i.uv) : 1;
    if(light.w==14){float pattern=tAem.Sample(s0,i.uv).r;float threshold=lerp(-.05f,1.05f,eye.w);clip(threshold-pattern);float edge=1-smoothstep(.005,.055,threshold-pattern);if(edge>.005)return float4(lerp(t.rgb,float3(40,11.157317,0),edge),1);}
    if(light.w==8){
        // PP_Vampire_BloodVision_onEnemy: authored red enemy and dark indigo colors, applied only to visible body surfaces.
        float facing=saturate(abs(dot(normalize(i.n),normalize(eye.xyz-i.w))));
        float f=pow(facing,2);float3 dark=float3(.005625,0,.088542),bright=float3(10,.081616,0);
        return float4(lerp(dark,bright,.16+.66*f)*(.55+.45*dot(t.rgb,float3(.2126,.7152,.0722))),1);
    }
    if(light.w==6||light.w==7){
        // The local Vampire hand materials supply the real skin UV, finger/phase mask, tattoo and vein/flow maps.
        // Evaluate the authored Fresnel/finger/tattoo colors on the native renderer, rather than applying a flat color to anatomy.
        float fres=pow(saturate(1-abs(dot(normalize(i.n),normalize(eye.xyz-i.w)))),2);
        float4 m=tNor.Sample(s0,i.uv),tat=tMra.Sample(s0,i.uv);
        float vein=tAem.Sample(s0,i.uv*2+float2(0,eye.w*.2)).r;
        float tattoo=max(tat.r,max(tat.g,tat.b));
        float fingers=max(m.r,max(m.g,m.b));
        if(light.w==6){
            float3 base=t.rgb*.025+float3(.012,.001,.028);
            float mask=smoothstep(.2,.7,1-fingers),ink=tattoo;
            return float4(base+float3(1,.098039,.3)*fres*.36+float3(2,.1,.5)*mask*.035+float3(10,.5,5)*ink*.014+float3(4,.794,2)*vein*.01,1);
        }
        float3 base=t.rgb*.08+float3(.025,.002,.052);
        return float4(base+float3(1,.1,2)*tattoo*1.4+float3(5,.25,1.25)*fingers*.22+float3(.31,.01,.8)*fres*(.65+.25*vein),1);
    }
    if(light.w==12){
        // Harbor wall: original moving water, gold threads, sand and authored water color LUT.
        float time=eye.w;float2 uv=float2((i.w.x+i.w.y)/950,i.uv.y);
        float4 water=tColor.Sample(s0,uv*float2(1.15,1.8)+float2(-.04,.4)*time);
        float4 thread=tNor.Sample(s0,uv*float2(.7,1.1)+float2(.1,-.12)*time);
        float4 sand=tMra.Sample(s0,uv*float2(1.1,1.2)+float2(.025,.17)*time);
        float flow=saturate((water.r+water.g+water.b)/3);float gold=pow(saturate(max(thread.r,thread.g)),5);
        float top=.05+.08*(water.g-.5);clip(i.uv.y-top);
        float3 lut=tAem.Sample(s0,float2(saturate(flow),.5)).rgb;
        float3 base=lerp(float3(.015,.16,.20),float3(.045,.44,.47),flow*.8+.2);
        base=lerp(base,lut,.35)+float3(.918849,1.452879,1.5)*pow(flow,4)*.16;
        base+=float3(50,20.708334,2.5)*gold*.018;
        float foam=(1-smoothstep(top,top+.10,i.uv.y))*water.r;
        base+=float3(.75,.75,.75)*foam*.55+float3(.734,.435262,.19084)*sand.r*pow(saturate(i.uv.y),4)*.18;
        return float4(base,1);
    }
    if(light.w==13){
        float shade=.55+.45*abs(normalize(i.n).z);float mask=uses.x>0?max(t.r,max(t.g,t.b)):1;
        float3 color=lerp(float3(.015,.06,.08),float3(.035,.32,.34),shade)*(.65+.35*mask);
        color+=float3(.026,.15,.16)*pow(saturate(1-abs(dot(normalize(i.n),normalize(eye.xyz-i.w)))),2);
        return float4(color,1);
    }
    if(light.w==11){float rim=pow(1-saturate(abs(dot(normalize(i.n),normalize(eye.xyz-i.w)))),2);float pattern=.3+.7*step(.45,frac(i.w.z*.08));return float4(float3(.025,.48,.39)*pattern+float3(.15,1.25,.65)*rim,1);}
    if(light.w==9||light.w==10){
        // The Viper WallMesh uses authored smoke pan, mask, dissolve and top gradient. Pit uses its original belt textures.
        float time=eye.w;float2 uv=float2((i.w.x+i.w.y)/650,i.uv.y);
        float flow=tColor.Sample(s0,uv*float2(1.7,1.35)+float2(.035,.38)*time).r;
        float eddy=tNor.Sample(s0,uv*float2(.85,2)+float2(-.06,.18)*time).g;
        float noise=tMra.Sample(s0,uv*float2(.95,1.7)+float2(.04,.28)*time).r;
        float mask=tAem.Sample(s0,uv*float2(1.3,1.5)+float2(.01,.2)*time).r;
        float boundary=.27+.14*(noise-.5)+.12*(mask-.5);
        clip(i.uv.y-boundary);
        float top=1-smoothstep(boundary,boundary+.13,i.uv.y);
        float swirl=saturate(.6*flow+.4*eddy),depth=saturate(.75*swirl+.25*noise);
        if(light.w==10){float3 dark=float3(.006899,.07,.046425),leaf=float3(.112675,.65,.101521);return float4(lerp(dark,leaf,depth*.75)+float3(.044463,.4,.340005)*top*.3,1);}
        float3 low=float3(.002388,.06,.045509),green=float3(.02625,.35,.10459),bright=float3(.15594,1.25,.306078);
        return float4(lerp(low,green,depth*.85)+bright*(top*.55+pow(saturate(flow),4)*.16),1);
    }
    if(light.w==5){
        // Phoenix_Q_wallNew: actual wall smoke/dissolve/light/flame texture inputs and authored warm values.
        const float time=eye.w;
        float2 uv=float2(i.w.x+i.w.y,0)/1000 + float2(0,i.uv.y);
        float n=tColor.Sample(s0,uv*float2(1.2,1.35)+float2(-.1,.7)*time).r;
        float mask=tMra.Sample(s0,uv*float2(.4,2.5)+float2(-.4,.6)*time).r;
        float flames=tAem.Sample(s0,uv*float2(1.5,.5)+float2(.02,-.45)*time).r;
        float lit=tNor.Sample(s0,uv*float2(1.2,1.2)+float2(.02,-.7)*time).r;
        float body=smoothstep(.38,.63,i.uv.y+(.15*(mask-.5)));
        clip(body-.28);
        float3 dark=float3(.375,.064483,.061875),warm=float3(.75,.17096,.15);
        float3 base=lerp(dark*.5,warm*.85,n);
        base+=lerp(float3(.5,.05,.1),float3(1.5,.267666,.1125),lit)*n*.65;
        base+=float3(5,1.185625,.5)*pow(saturate(flames),2)*pow(saturate(i.uv.y),6)*.75;
        return float4(base,1);
    }
    if(light.w==4){
        // Original TargetView "OmenFunLand" mesh and its Level_Mask, using the authored Design_color and smoke tones.
        // The cooked graph is not native D3D bytecode in this engine; this branch evaluates the mask and tone locally.
        float3 design=tint.rgb;float3 smokeA=float3(.132401,.131258,.4),smokeB=float3(.0525,.04,.2);
        float3 n=normalize(i.n);float mask=uses.x>0?max(t.r,max(t.g,t.b)):1;
        float shade=.6+.4*abs(n.z);float3 col=lerp(smokeB,smokeA,shade)*(.5+.5*mask);
        col=lerp(col,design,max(t.r,0)*.65);return float4(col,1);
    }
    if (uses.w == 1) clip(t.a - .33);
    float3 n = normalize(i.n), v = normalize(eye.xyz - i.w);
    if (uses.y > 0) {
        float2 q = tNor.Sample(s0, i.uv).xy * 2 - 1;
        float3 dp1 = ddx(i.w), dp2 = ddy(i.w);
        float2 d1 = ddx(i.uv), d2 = ddy(i.uv);
        float3 a = cross(dp2, n), b = cross(n, dp1), T = a * d1.x + b * d2.x, B = a * d1.y + b * d2.y;
        float k = max(dot(T, T), dot(B, B));
        if (k > 1e-14) n = normalize(T * q.x / sqrt(k) + B * q.y / sqrt(k) + n * sqrt(saturate(1 - dot(q, q))));
    }
    float3 m = uses.z > 0 ? tMra.Sample(s0, i.uv).rgb : float3(0, .55, .5), color = t.rgb * tint.rgb,
        aem = tint.a > 0 ? tAem.Sample(s0, i.uv).rgb : float3(1, 0, 0), H = normalize(sun.xyz + v);
    float a2 = pow(clamp(m.g, .15, 1), 4), nh = saturate(dot(n, H)), D = a2 / (3.14159 * pow(nh * nh * (a2 - 1) + 1, 2));
    float3 F0 = lerp(uses.z > 1 ? .08 * m.b : .04, color, m.r);
    float3 sky = lerp(float3(.42, .36, .32), float3(.62, .68, .82), n.z * .5 + .5),
        solar = float3(1, .72, .42) * saturate(dot(n, sun.xyz)) * sun.w * light.x * 1.6;
    float3 ref = reflect(-v, n), amb = lerp(float3(.20, .17, .15), float3(.75, .85, 1.05), smoothstep(-.35, .55, ref.z));
    float fr = pow(1 - saturate(dot(n, v)), 5) * (1 - m.g);
    float3 c = color * (1 - m.r) * (sky * light.y * 1.1 * aem.r + solar) + F0 * min(D, 8) * .25 * solar
        + (F0 * .65 + (1 - F0) * fr * .25) * lerp(sky, amb, 1 - m.g) * light.y * aem.r + t.rgb * aem.g * 2
        + (tint.a < 0 ? tint.rgb * 1.5 : 0);
    return float4(c * 1.1, 1);
}

struct VM {
    float4 p : SV_Position;
    float2 q : T;
};

VM vsM(uint v : SV_VertexID, uint i : SV_InstanceID) {
    // shot mark: a 5 uu square resting on the surface
    float3 n = mark[i * 2 + 1].xyz, a = normalize(cross(n, abs(n.z) < .9 ? float3(0, 0, 1) : float3(1, 0, 0))), b = cross(n, a);
    float2 c = float2(v == 1 || v == 2 || v == 4, v == 2 || v == 4 || v == 5) * 2 - 1;
    VM o;
    o.q = c;
    o.p = mul(vp, float4(mark[i * 2].xyz + n * .6 + (a * c.x + b * c.y) * 2.5, 1));
    return o;
}

struct VC {
    float4 p : SV_Position;
    float2 q : T;
    float f : F;
};

VC vsC(uint v : SV_VertexID) {
    // flash: a square facing the camera, drawn by us
    float2 c = float2(v == 1 || v == 2 || v == 4, v == 2 || v == 4 || v == 5) * 2 - 1;
    float s = sin(mark[1].x), k = cos(mark[1].x);
    VC o;
    o.q = float2(c.x * k - c.y * s, c.x * s + c.y * k);
    o.f = mark[1].y;
    float4 p = mul(vp, float4(mark[0].xyz, 1));
    p.xy += c * float2(mark[1].w, 1) * mark[0].w * p.w;
    o.p = p;
    return o;
}

float4 psC(VC i) : SV_Target {
    float r = length(i.q), a = atan2(i.q.y, i.q.x), p = pow(abs(cos(a * 2.5)), 6) * .7 + .3;
    float b = saturate(1 - r / p), n = saturate(1 - r * 3);
    return float4((float3(1, .55, .18) * b * b * 1.4 + float3(1, .9, .7) * n) * i.f, 1);
}

// Enemy highlight. The curve is a reference measurement.
// a hair in front, so it does not fight with the body
V vsR(float3 p : P, float3 n : N, float2 uv : T, uint4 o : O, float4 k : K) {
    V r = vs(p, n, uv, o, k);
    r.p.z *= 1.0004;
    return r;
}

float falloff(float u) {
    // 1 at the edge; falls between points 15 and 26 of a 32 entry table
    static const float t[14] = {1, .980, .875, .765, .659, .553, .447, .341, .235, .125, .020, 0, 0, 0};
    float x = clamp(saturate(u) * 32 - .5 - 15, 0, 12);
    int i = int(x);
    return lerp(t[i], t[i + 1], x - i);
}

float4 psR(V i) : SV_Target {
    float3 n = normalize(i.n), d = eye.xyz - i.w;
    float dist = length(d) / 100, distant = mark[1].y * smoothstep(5, 30, dist);
    float edge = min(1, abs(dot(n, d / (dist * 100))) * 1.25 / mark[1].x),
        a = falloff(.3 + .8 * edge - .15 * distant - .05 * max(n.z, 0)) * (1 + .6 * distant);
    a *= lerp(.25, 1, smoothstep(-.95, -.35, n.z)) * lerp(.5, 1, smoothstep(.14, .56, (i.w.z - mark[1].z) / 180));
    a = saturate(a) * mark[0].w;
    return float4(mark[0].rgb * a, a);
}

float4 psM(VM i) : SV_Target {
    float r = length(i.q);
    return float4(.02, .018, .016, saturate((1 - r) * 3) * .9);
}
)";
