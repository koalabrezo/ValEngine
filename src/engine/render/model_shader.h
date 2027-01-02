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
    float3 local : L;
};

V vs(float3 p : P, float3 n : N, float2 uv : T, uint4 o : O, float4 k : K) {
    row_major float4x4 m = bone[o.x] * k.x + bone[o.y] * k.y + bone[o.z] * k.z + bone[o.w] * k.w;
    V r;
    // Original Sprinter beam WPO expands both sides by Size*(.5+.5*along),
    // rather than fixed full width=Size. Keep exact traced centerline.
    if(light.w==120)p.y*=.5+.5*saturate(1-uv.y);
    r.w = mul(float4(p, 1), m).xyz;
    r.n = mul(n, (float3x3)m);
    r.uv = uv;r.local=p;
    r.p = mul(vp, float4(r.w, 1));
    return r;
}

float4 ps(V i) : SV_Target {
    float4 t = uses.x > 0 ? tColor.Sample(s0, i.uv) : 1;
    if(light.w==16){
        // Native Node_Master has two different strip fields: GS_Chaos RGB is bold
        // diagonal ribbons; GS_Subst RGB is horizontal fine detail. V31 incorrectly
        // made Subst dominant and flattened the actual energy swirl.
        // Preserve the actual PointTwist node model, UV scale, and native blue palette.
        float isCore=mark[0].x;
        float2 uv=i.uv*lerp(float2(.5,.35),float2(1,1),isCore);
        // Native BigStrip_Panner=-1, SmallStrip_Panner=2. Use signed animation
        // through the local material time approximation; no invented analytic pattern.
        float phase=eye.w*.12;
        float2 bigUv=frac(uv-float2(phase,0));
        float2 detailUv=frac(uv+float2(2*phase,0));
        float influence=lerp(1,1.2,isCore);
        float2 normal=tNor.Sample(s0,detailUv).xy*2-1;
        float4 chaos=tMra.Sample(s0,frac(bigUv+normal*.025*influence));
        float4 fine=tColor.Sample(s0,detailUv);
        float viewFacing=saturate(abs(dot(normalize(i.n),normalize(eye.xyz-i.w))));
        float fresnel=pow(1-viewFacing,lerp(2.0,2.8,isCore));
        // Real Alpha carries fine cable lines; use them as bright traces instead
        // of relying on opaque material highlights.
        float strand=smoothstep(.06,.38,max(chaos.a,fine.a*.45));
        float swirl=smoothstep(.10,.90,chaos.r);
        float detail=lerp(.74,1.0,fine.r);
        float roundMask=pow(viewFacing,lerp(.75,.85,isCore));
        float opacity=max(.35+swirl*.40,max(strand,fresnel));clip(opacity-.3333);
        // Blue shell surrounds a pale, directional internal energy ribbon.
        // Use the actual Cable_ColorPalette row; avoid white specular hotspot
        // and the green-channel RGB contamination that produced a teal bauble.
        float3 darkBlue=tAem.Sample(s0,float2(.34,.125)).rgb*.83;
        float3 brightBlue=tAem.Sample(s0,float2(.86,.125)).rgb*1.12;
        float flowing=swirl*detail*(.55+.45*roundMask);
        float3 emission=lerp(darkBlue,brightBlue,flowing);
        emission=lerp(emission,darkBlue,fresnel*.42);
        emission+=float3(.08,.24,.43)*flowing*roundMask+float3(.035,.15,.29)*strand;
        return float4(emission,1);
    }    // Paprika bracelet: the extracted DF is a channel mask, not display RGB.
    // Original inactive Albedo Low and active BaseColor/Active Color, with native MRAE alpha and Fresnel.
    if(uses.w>=2){float3 n=normalize(i.n);float rim=pow(1-saturate(abs(dot(n,normalize(eye.xyz-i.w)))),2.75);
        float4 m=uses.z>0?tMra.Sample(s0,i.uv):float4(0,.5,.5,0);
        if(uses.y>0){float2 d=tNor.Sample(s0,i.uv).xy*2-1;rim=saturate(rim+.12*length(d));}
        float body=saturate(max(t.r,max(t.g,t.b))),symbol=saturate(m.a);
        float3 color=tint.rgb*(.45+body*1.15);
        if(uses.w>=3)color+=float3(1,.1,.7)*(rim*.43+symbol*.3)+float3(3,0,2)*pow(body,5)*.055;
        else color+=float3(.01,.065,.027)*rim+float3(.035,.08,.065)*symbol*.22;
        return float4(color,1);
    }
    if(light.w==17){
        // Chamber_RiflePattern_Dissolve is an orthographic side-profile image, NOT the rifle UV atlas.
        // Project it from model space with one aspect-correct scale; base color/NM/MRS keep native UVs.
        float along=saturate((i.local.x-mark[0].x)*mark[0].y);
        float2 profile=float2(1-along,.5-(i.local.z-mark[0].z)*mark[0].y);
        float3 wipe=tAem.Sample(s0,saturate(profile)).rgb;
        float pattern=saturate(along+(.5-dot(wipe,float3(.333333,.333333,.333333)))*.14);
        float threshold=lerp(-.12f,1.075f,eye.w);
        float dist=threshold-pattern;clip(dist);
        float edge=1-smoothstep(.004,.018,dist);
        float3 n=normalize(i.n),v=normalize(eye.xyz-i.w);
        if(uses.y>0){float2 q=tNor.Sample(s0,i.uv).xy*2-1;float3 a=cross(ddy(i.w),n),b=cross(n,ddx(i.w));float2 d1=ddx(i.uv),d2=ddy(i.uv);float3 T=a*d1.x+b*d2.x,B=a*d1.y+b*d2.y;float k=max(dot(T,T),dot(B,B));if(k>1e-14)n=normalize((T*q.x+B*q.y)/sqrt(k)+n*sqrt(saturate(1-dot(q,q))));}
        float3 m=uses.z>0?tMra.Sample(s0,i.uv).rgb:float3(.3,.45,.5);
        float sunlit=.58+.42*saturate(dot(n,normalize(sun.xyz)));
        float spec=pow(saturate(dot(n,normalize(v+normalize(sun.xyz)))),lerp(12.f,80.f,1-m.g));
        float3 body=t.rgb*sunlit+spec*lerp(.045,t.rgb,m.r)*.9;
        // Actual edge color (40,11.157317,0), confined to native narrow formation wipe.
        float3 gold=float3(40,11.157317,0)*edge*(.24+.25*saturate(dot(wipe,float3(.36,.36,.36))));
        return float4(body+gold,1);
    }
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
    if(light.w==115){
        // Original DE_Trap[Base]_HoloPlacement normal, Fresnel powers 2/2, gains 10/1,
        // emissive multiply 2, opacity .5. FXC valid color is runtime vector (0,.150527,.815).
        float3 n=normalize(i.n);
        if(uses.y>0){float2 q=tNor.Sample(s0,i.uv).xy*2-1;float3 a=cross(ddy(i.w),n),b=cross(n,ddx(i.w));float2 d1=ddx(i.uv),d2=ddy(i.uv);float3 T=a*d1.x+b*d2.x,B=a*d1.y+b*d2.y;float k=max(dot(T,T),dot(B,B));if(k>1e-14)n=normalize((T*q.x+B*q.y)/sqrt(k)+n*sqrt(saturate(1-dot(q,q))));}
        float rim=pow(1-saturate(abs(dot(n,normalize(eye.xyz-i.w)))),2);
        float fill=pow(saturate(abs(dot(n,normalize(eye.xyz-i.w)))),2);
        float3 color=tint.rgb*2*(.18+.42*fill+min(3.f,10*rim));
        float alpha=saturate(.21+.29*rim+.055*fill);
        return float4(color*alpha,alpha); // true premultiplied translucent hologram, not solid white/dither.
    }
    if(light.w==116){
        // Native C material uses the 2048x2048 Dolorean 1-column/8-row atlas and 1x256 LUT.
        // Q mesh UVs are not an authored C wall coordinate field. Reconstruct continuous UV
        // from the segment's real XY basis and interpolated terrain bottom, not arbitrary x+y.
        float along=dot(i.w.xy,mark[1].xy);
        float bottom=mark[0].z+(along-mark[1].z)*mark[1].w;
        float v=saturate((i.w.z-bottom)/max(1,mark[0].y));
        float bands=v*3;
        float row=min(2,floor(bands));
        float offset=frac(row*.381966+dot(mark[1].xy,float2(.37,.53)));
        // Independent native C Dolorean sprite frame (8 vertical frames). The old
        // implicit derivatives crossed frac() and unrelated frame indices, causing
        // mip-level averaging of adjacent frames at every rectangular cell edge.
        float unwrappedU=along/450-eye.w*.85+offset;
        float u=frac(unwrappedU),localV=frac(bands);
        float phase=frac(eye.w*.8+row*.283+floor(unwrappedU)*.131);
        float frame=min(7,floor(phase*8));
        float2 du=float2(ddx(along)/450,ddx(bands)/8),dv=float2(ddy(along)/450,ddy(bands)/8);
        // Atlas is 2048^2, each frame 2048x256. Keep filter footprint inside
        // that frame, use only real continuous UV gradients, and emulate isolated
        // translucent sprite bounds (native Dolorean alpha is atlas red).
        float rho=max(length(du),length(dv))*2048;
        float lod=clamp(log2(max(1,rho)),0,3);
        float inset=exp2(lod)/256;
        float cellY=(frame+clamp(localV,inset,1-inset))/8;
        float streak=tColor.SampleLevel(s0,float2(clamp(u,inset/8,1-inset/8),cellY),lod).r;
        float spriteEdge=smoothstep(0,max(.025,inset),min(localV,1-localV))*smoothstep(0,max(.015,inset/8),min(u,1-u));
        streak*=spriteEdge;
        // The procedural opaque wall has its own ORIGINAL material, Sprinter_4_wallnew_Inst_Ally_Opaque.
        // Separate it from the translucent Dolorean bolt overlay. Parent binds Thunderstorm_TextureFlat
        // and Wraith_4Xtile_Grayscale, rather than a constant blue LUT texel. Native instance pan/tiling:
        // Smoke U=.02/V=.6, U2=.03/V2=.45, pan X=-1/Y=.4; Flames U=.1/V=1.6, speed=.4,
        // Distort U=.2/V=1, amount=.012. Scale world U to metre-sized procedural wall coordinates.
        float wallU=along*.01;
        float2 pan=float2(-1,.4)*eye.w;
        float smoke0=tAem.Sample(s0,float2(wallU*.02,v*.6)+pan).r;
        float smoke1=tAem.Sample(s0,float2(wallU*.03,v*.45)-pan).r;
        float distortion=tAem.Sample(s0,float2(wallU*.2,v)+pan).r*.012;
        float flames=tNor.Sample(s0,float2(wallU*.1+eye.w*.4,v*1.6+distortion)).r;
        // Native exact material colors (SmokeDarkColor, SmokeLightColor, TopEdgeGlow/Edges, ally TopLightColor).
        float3 dark=float3(.0011393186,.014040304,.21875);
        float3 lightColor=float3(0,.545725,.838799);
        float3 topGlow=float3(.069728,.098405,.514918),topEdges=float3(.003677,.009134,.093059);
        float3 topLight=float3(0,.111932,1);
        float flow=saturate(.5*(smoke0+smoke1));
        float3 base=lerp(dark,lightColor,saturate(flow*flames));
        base+=lerp(topEdges,topGlow,flames)*flow+topLight*flames*saturate(v*v)*.18;
        // Dolorean original PS: alpha=streak; vertical LUT coordinate
        // saturate(1-.5*longitudinal+.3*(streak-.85)), native emissive gain=3+saturate(coord).
        float lutV=saturate(1-.5*u+.3*(streak-.85));
        float3 bolt=tMra.Sample(s0,float2(.5,lutV)).rgb*(3+lutV);
        return float4(lerp(base,bolt,saturate(streak)),1);
    }
    if(light.w==117){
        // Real Sprinter beam quad and native Q/X textures, stretched to the actual traced endpoint.
        float along=1-i.uv.y,width=i.uv.x; // native mesh V follows X (length), U follows Y (width).
        float center=abs(width-.5)*2,repeat=max(1,mark[0].x/180);
        float3 shape=tColor.Sample(s0,float2(frac(along*repeat-eye.w*9),width)).rgb;
        float glow=tNor.Sample(s0,float2(frac(along*repeat-eye.w*5),width)).r;
        float flicker=saturate(max(shape.r,max(shape.g,shape.b))+.18);
        clip((.95-center)*flicker-.18);
        float core=pow(saturate(1-center),4),hot=pow(core,3);
        float3 lut=tMra.Sample(s0,float2(.5,saturate(glow))).rgb; // Native LUTSprinter is 1 x 256.
        return float4(float3(.02,.22,1.3)*(.7+glow)+lut*core+float3(2.8,5,6)*hot,1);
    }
    if(light.w==120){
        // ENABLED WhiteCore and YellowCore use native 1x8 RGB atlas and separate R/G masks.
        // CorePulses uses native 2x8 default atlas. Do not substitute continuous BeamSteps spike.
        float along=1-i.uv.y,width=i.uv.x,dist=along*mark[0].x;
        float layer=mark[0].y,age=mark[1].x,seed=mark[1].y;
        float mask,glow;float3 particleColor,depleted;
        if(layer<1.5){
            // Inst/Inst1 UseWorldTime, Rows8, Columns1, Tiling2, TimeScale2.
            // Original PS derives U from distance (1-dist*.0001)*8*Tiling2.
            float frame=min(7,floor(frac(eye.w*2)*8));
            float uFull=max(0,1-dist*.0001)*16;
            float u=frac(uFull);
            float shift=layer>.5?.5/10:0; // original yellow core displacement .5
            float w=width+shift*sin(along*3.14159265)*sin(eye.w*25);
            // Native 512x1024 atlas (one row is 128 pixels); avoid false mip spikes at wrapped U.
            float2 gx=float2(ddx(uFull),ddx(w)/8),gy=float2(ddy(uFull),ddy(w)/8);
            float rho=max(length(gx*float2(512,1024)),length(gy*float2(512,1024)));
            float mip=clamp(log2(max(1,rho)),0,3),inset=exp2(mip)/128;
            float2 atlas=float2(u,(frame+clamp(w,inset,1-inset))/8);
            float3 bolt=tColor.SampleLevel(s0,atlas,mip).rgb,lightMask=tNor.SampleLevel(s0,atlas,mip).rgb;
            mask=layer<.5?bolt.r:bolt.g;glow=layer<.5?lightMask.r:lightMask.g;
            particleColor=layer<.5?float3(.854993,1,.016807):float3(0,.552012,1);
            depleted=layer<.5?float3(1,.416101,.048028):float3(0,.295439,.786458);
        }else{
            // Enabled CorePulses native burst3; dynamic displacement 1..2 and width2..10.
            float progress=saturate(age/.3),frame=min(15,floor(progress*16));
            float u=frac((1-dist*.0001)*8);
            float shift=(1+seed)/max(2,mark[0].z);
            float w=width+shift*sin(along*3.14159265)*sin(seed*6.2831853+eye.w*20);
            float2 atlas=(float2(fmod(frame,2),floor(frame/2))+float2(clamp(u,.006,.994),clamp(w,.006,.994)))/float2(2,8);
            float bolt=tMra.Sample(s0,atlas).r;
            mask=tAem.Sample(s0,atlas).r;glow=max(0,bolt-.33);
            mask*=1-progress;particleColor=float3(3,3,3);depleted=float3(0,.295439,.786458);
        }
        // Original pixel-shader color expression: particle color toward 1.5 by selected glow^2.
        float3 energy=lerp(particleColor,float3(1.5,1.5,1.5),saturate(glow*glow));
        // Actual compiled native PS travelling intensity wave, no invented bloom multiplier.
        float travel=frac(along-frac(eye.w*.6)*4);
        float pulse=max(0,(abs(travel-.5)-.35)*2+.5);
        energy*=.375+1.625*pulse;
        energy=lerp(depleted,energy,saturate(mark[0].w));
        // Original EndBeamColor and distance falloff. Native particle alpha also fades at
        // DepthOffset10 near its source, while exact muzzle flash remains attached to finger socket.
        float endFade=exp2(-.028766*max(0,mark[0].x-dist));
        energy=lerp(energy,float3(0,81.15003,100),endFade);
        float nearFade=1-exp2(-.014383*max(0,dist-10));
        float alpha=saturate(mask*nearFade);
        if(alpha<.005)discard;
        return float4(energy*alpha,alpha); // true premultiplied native mask, not opaque straight ray
    }
    // Add inside model_shader.h fragment shader before generic paths.
    // Native material mi_ultimate_X_materialOverlay_1P_01 exact Base/Inner/Fresnel color and parameters.
    // Native original paint is preferred; fallback composes its local texture and color parameters only.
    if(light.w==119){
        float3 n=normalize(i.n),v=normalize(eye.xyz-i.w);float rim=pow(saturate(1-abs(dot(n,v))),.35);
        float skin=tMra.Sample(s0,i.uv).r;
        float3 base=float3(.001092,.002694,.5),inner=float3(0,.3,1),fresnel=float3(1,2,10);
        float3 cloak=base*lerp(.55,1.0,t.rgb)+inner*(.5*skin)+fresnel*(rim*.18);
        return float4(lerp(t.rgb,cloak,saturate(eye.w)),1);
    }

    if(light.w==118){
        float3 masks=tNor.Sample(s0,i.uv).rgb,colors=tMra.Sample(s0,i.uv).rgb;
        float rim=pow(1-saturate(abs(dot(normalize(i.n),normalize(eye.xyz-i.w)))),2);
        // Original Ultimate mask/color textures compose onto the unchanged albedo, not a solid diffuse recolor.
        float mask=saturate(max(masks.r,max(masks.g,masks.b)));
        float strength=max(0,mark[0].x),fresnel=saturate(mark[0].y);
        return float4(t.rgb+colors*mask*strength+colors*rim*fresnel*saturate(strength),1);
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
    if(light.w==14){
        // Astra's original RiftFunLand material has its own palette, distinct from Omen.
        float3 n=normalize(i.n);float shade=.4+.6*abs(n.z);
        float mask=uses.x>0?max(t.r,max(t.g,t.b)):1;
        float3 dark=float3(.049786,0,.114583),design=float3(.103666,.093159,.3);
        float3 grad=lerp(dark,design,shade)*(.60+.40*mask);
        float rim=pow(saturate(1-abs(dot(n,normalize(eye.xyz-i.w)))),2);
        return float4(grad+float3(.2,.025,.4)*rim*.22,1);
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
