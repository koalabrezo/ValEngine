#include "engine/render/ball_paint.h"
#include "engine/render/shader.h"
#include <cmath>
#include <algorithm>
#include <cstring>
#include <d3dcompiler.h>
#include <stdexcept>

static const char kBallShader[] = R"(
cbuffer C : register(b0) {
    float4 ahead, right, up;  // from the eye to the middle of the image and to its edges, 1 cm ahead
    float4 center;  // from the eye; w: radius
    float4 color, how;  // how: sharpness of the edge, how far the nearest thing drawn can be, what is always there
    // of the sight, instead: color.w from where it begins; center.w in how much it covers; how.x what the color takes to turn; how.z the end
    float4 cells[64];float4 patchInfo;
};
struct V { float4 p : SV_Position; float2 at : A; };

V vs(uint i : SV_VertexID) {
    V o;
    o.at = float2(i == 1 ? 3 : -1, i == 2 ? 3 : -1);
    o.p = float4(o.at, 0, 1);
    return o;
}

Texture2D<float> tDepth : register(t0);
Texture2D texA : register(t1);Texture2D texB : register(t2);Texture2D texC : register(t3);Texture2D texD : register(t4);Texture2D texE : register(t5);Texture2D texF : register(t6);SamplerState patchSampler : register(s0);

float4 ps(V i) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 at = (ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y) * (how.y / max(z, 1e-7));
    float inside = 1 - abs(distance(at, center.xyz) - 1) / max(1e-5, center.w);
    return float4(color.rgb, saturate(how.z + inside * how.x) * color.a);
}

float4 patch(V i) : SV_Target {
    float z=tDepth.Load(int3(i.p.xy,0));
    if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 n=normalize(cross(ddx(p),ddy(p)));if(abs(n.z)<.40)discard;
    float cover=0;
    for(int k=0;k<(int)patchInfo.x;k++){
        float3 q=p-cells[k].xyz;
        float edge=max(abs(q.x),abs(q.y));
        if(abs(q.z)<18&&edge<123)cover=max(cover,saturate((123-edge)/23)*cells[k].w);
    }
    if(cover<.01)discard;
    float2 uv=(p.xy+center.xy)/200;
    if(how.w>1.5){
        float wave=texA.Sample(patchSampler,uv*float2(3,2)+float2(.08,-.16)*how.z).r;
        float swirl=texB.Sample(patchSampler,uv*float2(3,2)-float2(.03,.05)*how.z).r;
        float mask=texC.Sample(patchSampler,uv*.7).r;
        float3 acid=lerp(float3(0,.25,.087109),float3(0,.325,.090375),wave)+float3(.466266,.8,.116616)*pow(saturate(swirl),5)*.6;
        return float4(acid,cover*(.8+.15*mask));
    }
    if(how.w>.5){
        float4 base=texA.Sample(patchSampler,uv*.65);
        float cracks=texB.Sample(patchSampler,uv*.65).r;
        float3 pack=texC.Sample(patchSampler,uv*.65).rgb;
        // GroundMaterial_Inst: actual cyan/ice diffuse, crack color, and packed floor data from the local material.
        float3 ice=lerp(float3(.044037,.784406,1.2),float3(.080875,1.5,.831639),base.r);
        ice=ice*(.16+.84*dot(base.rgb,float3(.2126,.7152,.0722)))+float3(.175,7,3.029843)*pow(saturate(cracks),4)*.13;
        return float4(ice,cover*(.8+.15*pack.r));
    }
    float2 flow=texB.Sample(patchSampler,uv*float2(5,6)+float2(-.2,.4)*how.z).rg-.5;
    float f=texA.Sample(patchSampler,uv*float2(3,.25)+flow*.2+float2(0,-.15)*how.z).r;
    float secondary=texA.Sample(patchSampler,uv*float2(2,.4)+float2(0,-.2)*how.z+flow*.1).r;
    float mask=texC.Sample(patchSampler,uv*.6).r;
    float3 warm=float3(1,.098039,.007843),bright=float3(6,.6,.070002),dark=float3(0,.013139,.109375);
    float energy=pow(saturate(f*2),2);
    float3 fire=lerp(dark,warm,saturate(energy+.25*secondary))+bright*pow(saturate(f*.9+.1*mask),4)*.5;
    return float4(fire,cover*(.83+.15*mask));
}
float4 sphere(V i) : SV_Target {
    float z=tDepth.Load(int3(i.p.xy,0));
    float3 ray=normalize(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y);
    float t=dot(center.xyz,ray);
    float disc=t*t-dot(center.xyz,center.xyz)+center.w*center.w;
    if(disc<=0)discard;
    float front=t-sqrt(disc);
    if(front<=0)discard;
    float limit=length(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*how.y/max(z,1e-7);
    if(front>limit)discard;
    float rim=saturate(sqrt(disc)/center.w);
    return float4(color.rgb*(.65+.35*rim),1);
}
// Gumshoe TripWire_Beam_DParam: layers 4 and 2.5 cm, original blue and cyan
// particle colors; TripWire_Beam_Inst CA .1, falloff 5, frequency 5, speed .5.
float4 wire(V i):SV_Target{
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y;
    float3 ray=normalize(way),a=center.xyz,b=color.xyz,d=b-a;
    float spanLen=length(d);if(spanLen<1)discard;d/=spanLen;
    float rd=dot(ray,d),den=1-rd*rd;
    if(den<.00001)discard;
    float along=clamp((rd*dot(ray,a)-dot(d,a))/den,0,spanLen);
    float3 closest=a+along*d;float t=dot(closest,ray);if(t<=0)discard;
    float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    if(t>scene+.5)discard;
    float dist=length(closest-t*ray);float pixel=max(.7,t*length(ddx(ray))*.48);
    float outer=saturate((abs(center.w)+pixel-dist)/max(pixel,1.0));
    float core=saturate((abs(center.w)*.625+pixel-dist)/max(pixel,.7));
    if(outer<=0)discard;
    float wave=.1+.9*pow(.5+.5*sin((along/spanLen*5-how.z*.5)*6.2831853),5);
    float3 rgb=center.w<0?lerp(float3(.8,.014822,0),float3(2,.14,.02),core):color.w<.99?lerp(float3(0,.150527,.815),float3(.2,1,2),core):lerp(float3(.2,.2,1),float3(1,2,2),core);
    return float4(rgb,outer*color.w*max(.20,core*(.3+.7*wave)));
}
// Actual device range is projected onto the visible map surface, not a billboard.
float4 ring(V i):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 q=p-center.xyz,n=normalize(cross(ddx(p),ddy(p)));if(abs(n.z)<.45||abs(q.z)>350)discard;
    float d=abs(length(q.xy)-center.w),pixel=max(2,fwidth(d));
    float a=1-smoothstep(3,3+pixel*1.5,d);if(a<.01)discard;
    return float4(color.rgb,a*color.a);
}
float4 breachTarget(V i):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 q=p-center.xyz,n=normalize(cross(ddx(p),ddy(p)));if(abs(n.z)<.45||abs(q.z)>350)discard;
    // Native Breach GroundDecal is a thin projected ParticleCube crossbar, not a visible 3D box.
    const float2 d=normalize(color.xy),side=float2(-d.y,d.x);
    float x=abs(dot(q.xy,d)),y=abs(dot(q.xy,side));float aa=max(1,fwidth(x));
    float a=(1-smoothstep(4,4+aa*1.5,x))*(1-smoothstep(center.w,center.w+fwidth(y),y));if(a<.01)discard;
    return float4(.577581,.577581,.122139,a);
}
// Native Miks X warning is MD_DeferredDecal on a 4000-unit ParticleCube. Reproject onto
// actual scene depth, rather than attempting to render this invisible cube as a mesh.
// Sprinter Q uses native MD_DeferredDecal ground fractures, projected into map depth.
// Texture masks/shape come from the installed original, not a generic radius circle.
float4 neonRelay(V i):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 q=p-center.xyz;float3 n=normalize(cross(ddx(p),ddy(p)));
    if(abs(q.z)>70||abs(n.z)<.45||max(abs(q.x),abs(q.y))>center.w)discard;
    float2 uv=q.xy/(2*center.w)+.5;
    float d=length(q.xy),age=color.x,burst=max(0,age-1),r=saturate(d/center.w);
    float cracks=texA.Sample(patchSampler,uv).r,alphaMap=texB.Sample(patchSampler,uv).r;
    float closing=texC.Sample(patchSampler,uv).r,stepMask=texD.Sample(patchSampler,uv).g;
    float emissive=texF.Sample(patchSampler,uv).r;
    // Native PS disassembly: vertical LUT sampled by exp2(-.005753*distance),
    // opacity sqrt(alphaMap) * smoothstep of the authored StepAppear.G.
    // Particle's cooked wind-up reveal curve opens over ~.2 seconds, blast decays by 1 second.
    float reveal=smoothstep(0,.20,age),threshold=1-reveal;
    float stepVisible=smoothstep(threshold-.10,threshold+.02,stepMask);
    float radiusFade=1-smoothstep(.97,1,r);
    float alpha=sqrt(saturate(alphaMap))*stepVisible*radiusFade;
    float life=(age<1)?1:saturate((1-burst)*1.6967072);
    float3 lut=texE.Sample(patchSampler,float2(.5,saturate(exp2(-.005753*d)))).rgb;
    // Exact native dark fracture color and original authored emissive texture.
    // Particle decal shader's unavailable DBuffer lighting is represented by this depth-projected blend.
    float3 crackDark=float3(.026042,.024604,.020287),crackEdge=float3(.015625,.01507134,.012475854);
    float impulse=age<1?.65+.35*saturate(age):lerp(1,.3,saturate(burst));
    float3 rgb=lerp(crackDark,crackEdge,closing)+lut*max(cracks,emissive)*impulse;
    return float4(rgb,saturate(alpha*life));
}
float4 miksCone(V i):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 q=p-center.xyz;float3 n=normalize(cross(ddx(p),ddy(p)));
    if(abs(n.z)<.45||abs(q.z)>3000)discard;
    float d=length(q.xy);if(d<1||d>center.w)discard;
    float2 a=normalize(color.xy), s=float2(-a.y,a.x);
    float forward=dot(q.xy,a),side=dot(q.xy,s);
    if(forward<=0||forward<d*.8660254)discard; // authored 60-degree cone, radius4000
    float rn=d/center.w,edge=abs(side)-forward*.577350269;
    float aa=max(2,fwidth(edge));
    float border=1-smoothstep(0,aa+4,-edge);
    float arc=1-smoothstep(0,max(3,fwidth(d)+4),center.w-d);
    float mode=color.z,age=color.w,clock=how.z;
    if(mode<.5){
        // Targeter uses white particle color and native Thin-Middle ramp, tile7, panSpeed-1.
        if(rn<.075)discard;float pulse=texA.SampleLevel(patchSampler,float2(frac(rn*7-clock),.5),0).r;
        float alpha=max(arc,border)*lerp(.45,.8,pulse);
        if(alpha<.01)discard;return float4(1,1,1,alpha);
    }
    float3 orange=float3(1,.281316,.0398),background=float3(.078125,.0073240045,.058775987);
    float noise=texC.SampleLevel(patchSampler,frac(float2(side/800,forward/800+clock*.35)),0).r;
    float lines=texB.SampleLevel(patchSampler,float2(frac(rn*7-clock),.5),0).r;
    float3 spectrum=texD.SampleLevel(patchSampler,float2(saturate(noise),.125),0).rgb;
    float life=mode<1.5?1-saturate(age/1.6):1-saturate(age/2);
    // Native Warning Cone_Opacity=.4 and 1.6-second alpha fade; native blast decal life2.
    float fill=.4*life;
    float wave=mode<1.5?1-smoothstep(.025,.065,abs(rn-saturate(age/1.6))):
        (1-smoothstep(.035,.11,abs(rn-saturate(age/.2))))*(1-saturate(age/.25));
    float alpha=max(fill*(.65+.35*noise),max(border,arc)*life*.7+wave*.55);
    float3 c=lerp(background,orange,saturate(lines*.7+border+arc+wave));
    c=lerp(c,spectrum,wave*.4);
    return float4(c,alpha);
}
// Cable_ColorPalette_LuT is 128x4; choose the authored cyan/blue ally ramp.
float3 cablePalette(float intensity) {
    float best=-1e9,row=.125;
    [unroll]for(int k=0;k<4;k++){float y=(k+.5)*.25;
        float3 c=texD.SampleLevel(patchSampler,float2(.78,y),0).rgb;
        float score=c.b+c.g-1.8*c.r;if(score>best){best=score;row=y;}}
    return texD.SampleLevel(patchSampler,float2(clamp(intensity,.04,.985),row),0).rgb;
}
// Two-sided plane matches solid collision side. Depth-tested against terrain and bots.
float4 cablePanel(V i):SV_Target {
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y, ray=normalize(way);
    float3 axis=normalize(float3(color.xy,0)),n=float3(-axis.y,axis.x,0);
    float den=dot(ray,n); if(abs(den)<.0001)discard;
    float t=dot(center.xyz,n)/den; if(t<=0)discard;
    float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    if(t>scene+.5)discard;
    float3 q=t*ray-center.xyz;
    float u=.5+dot(q,axis)/(2*color.w),v=1-q.z/center.w;
    if(u<0||u>1||v<0||v>1)discard;
    // Native PS_Cable_E_AllInOne "Wall" uses Cable_E_Wall_wireBLUR_M_Inst,
    // BLEND_TranslucentGreyTransmittance. Its three maps: wall BLUR (thin broken wires),
    // Wire_Dissolve (500 uu scale), ValReflections_blurredMIPMAP, plus the team LUT.
    // Real material is a translucent blue veil with mostly perimeter wires; do NOT create
    // a dense repeating lattice. Preserve the narrow, tapered texture filaments.
    float span=2*color.w,along=u*span,z=(1-v)*center.w;
    float2 uv=float2(den>0?u:1-u,v);
    float phase=how.z*.11;
    float2 scroll=frac(uv+float2(phase*.21,phase*.06));
    float wires=texA.Sample(patchSampler,scroll).r;
    float fogWire=smoothstep(.05,.48,wires);
// Native wire texture: preserve thin high-value cores and use the actual dissolve
    // texture as a cutoff, not a modulation that leaves uninterrupted diagonal rods.
    float wire=smoothstep(.48,.93,wires);
    float dissolve=texB.Sample(patchSampler,frac(float2(along+200,z)/500+float2(phase,phase*.28))).r;
    float cutoff=smoothstep(.40,.72,dissolve);
    float filament=wire*cutoff;
    float3 reflection=texC.Sample(patchSampler,frac(float2(u*.5,v*.7)+float2(phase*.04,0))).rgb;
    // 7uu crossed-mesh edge profiles are tapered via native Wire_Dissolve, not drawn at
    // full apparent width. Bottom connects the nodes continuously; top/end dissipate.
    // WireFrame source meshes are 7uu across; most of that is a low-intensity halo.
    // Keep a narrow 1.4uu bright center and antialias at least one projected pixel.
    float aa=clamp(max(fwidth(along),fwidth(z))*.65,.5,2.2);
    float floorEdge=1-smoothstep(1.4,1.4+aa,z);
    float highEdge=1-smoothstep(.85,.85+aa,center.w-z);
    float verticalEdge=1-smoothstep(.95,.95+aa,min(along,span-along));
    float openTop=.52+.48*smoothstep(.10,.65,dissolve);
    float frameWire=max(floorEdge,max(highEdge*openTop*.82,verticalEdge*openTop*.88));
    float boundaryHalo=max(1-smoothstep(1.6,5.2+aa,z),
       max(1-smoothstep(1.2,3.8+aa,center.w-z),1-smoothstep(1.2,4.0+aa,min(along,span-along))))*.45;
    float face=abs(den);
    // V28 was too dark/subtle; recognizable transparent blue sheet with thin bright boundaries.
    // The base is still low-opacity and the native sparse texture filaments are NOT replaced.
    float sheet=.145+.065*(1-face)+.022*fogWire;
    float alpha=saturate(sheet+filament*.19+frameWire*.67+boundaryHalo*.20);
    float3 tint=cablePalette(.73+filament*.20);
    float3 veil=tint*(.95+.20*dot(reflection,float3(.333333,.333333,.333333)));
    // The native WireFrame is an emissive unlit material, unlike the body transmittance.
    // Concentrate the brighter gradient on the narrow wire only, not the whole sheet/lattice.
    float3 frameColor=cablePalette(.985)*(1.9+.22*sin(how.z*2+along*.018));
    float3 wireColor=cablePalette(.96)*1.20;
    float3 body=lerp(veil,wireColor,filament*.32+boundaryHalo*.16);
    return float4(lerp(body,frameColor,saturate(frameWire)),alpha);
}
// PS_Cable_E_Core and PS_Cable_E_AllInOne: separate procedural blue and green
// CoreGlow emitters. Approximate their GreyTransmittance radial falloff over the
// authored node mesh, with depth rejection against nearby map geometry.
float4 cableOrbGlow(V i):SV_Target {
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y,ray=normalize(way);
    float t=dot(center.xyz,ray);if(t<=0)discard;
    float dist=length(center.xyz-t*ray),r=center.w;
    if(dist>=r)discard;
    float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    float front=t-sqrt(max(0,r*r-dist*dist));
    if(front>scene+.5)discard;
    // Native diameters: core blue 145/85, green 97.8/50; end blue 85, green 50.
    // Smooth radial lobes approximate the original procedural shader, not a striped sphere.
    float d=dist/r,large=pow(saturate(1-d*d),3.4);
    float blueInner=pow(saturate(1-pow(d/(color.w>0.5?85.0/145.0:1),2)),2.4);
    float greenInner=pow(saturate(1-pow(d/(color.w>0.5?97.812675/145.0:50.0/85.0),2)),2.5);
    // No artificial white central hotspot: the actual ribbon texture supplies the luminous center.
    float pulse=.94+.06*sin(how.z*2.2);
    float3 blue=float3(0,.121569,.745098);
    float3 green=float3(.333333,5,.725491);
    float3 emission=(blue*(.55*large+.70*blueInner)+float3(.08,.32,.90)*(green.g*.12*greenInner))*pulse;
    float opacity=saturate(.08*large+.10*blueInner+.12*greenInner);
    return float4(emission,opacity);
}
// Ray/segment tube; actual Tether material textures rather than generic tripwire.
float4 cableRope(V i):SV_Target {
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y,ray=normalize(way);
    float3 a=center.xyz,b=color.xyz,d=b-a;float span=length(d);
    if(span<1)discard;d/=span;
    float rd=dot(ray,d),den=1-rd*rd;
    // A native cast anchor is the old player-eye position. Drawing a ray tube
    // whose endpoint encloses the current camera otherwise selects that
    // endpoint for every screen pixel (opaque blue fullscreen plate).
    // Constrain the nearest-point search to visible segment points in front
    // of the eye, then softly fade the immediate foreground; remote rope,
    // world depth, authored UV and material are unchanged.
    float nearCut=max(40.0,center.w*3.0),lo=0,hi=span;
    float projectedA=dot(a,ray);
    if(rd>.0001)lo=max(lo,(nearCut-projectedA)/rd);
    else if(rd<-.0001)hi=min(hi,(nearCut-projectedA)/rd);
    else if(projectedA<nearCut)discard;
    if(lo>hi)discard;
    float along=clamp(den>.0001?(rd*projectedA-dot(d,a))/den:(lo+hi)*.5,lo,hi);
    float3 closest=a+d*along;float t=dot(closest,ray);if(t<nearCut-.01)discard;
    float foreground=smoothstep(nearCut,max(nearCut+1,center.w*7.0),t);
    if(foreground<.005)discard;
    float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    if(t>scene+center.w*.5)discard;
    float dist=length(closest-t*ray),pixel=max(.6,t*length(ddx(ray))*.45);
    float rf=dist/max(center.w,.1);float outer=1-smoothstep(.91,.91+pixel/center.w,rf);
    if(outer<.01)discard;
    float2 st=float2(along/750-how.z*.07,saturate(rf));
    float noise=texC.Sample(patchSampler,st).r,pattern=texB.Sample(patchSampler,st*float2(2.5,1)).r;
    float clouds=texA.Sample(patchSampler,float2(st.x+noise*.35,st.y)).r;
    float filament=1-smoothstep(.18,.4,rf),edge=pow(saturate(rf),2);
    float energy=saturate(.35+.35*filament+.25*pattern+.15*clouds);
    return float4(cablePalette(energy)*(.9+1.5*filament+.6*edge),outer*color.w*foreground*(.23+.62*filament+.1*pattern));
}
// Cosmic Divide: texture references from SpaceWall1/5 and SpaceWall2; emissive
// colors from SpaceWall_Inst1/3/4, not a generic purple rectangle.
// Native PP_Wraith_Q_NearSight_MI SM5 postprocess translated to local scene/depth.
// Native enemy custom-stencil bits do not match local renderer; no synthetic mask.
float4 omenShade(V i):SV_Target{
    float2 uv=float2(i.at.x*.5+.5,.5-i.at.y*.5);
    float3 scene=texA.Sample(patchSampler,uv).rgb;
    float z=tDepth.Load(int3(i.p.xy,0));
    float3 dir=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y;
    float dist=length(dir)*how.y/max(z,1e-7);
    float nearMask=saturate((1-dist/max(color.w,1e-5))*2);
    // Original material instance overrides contrast=1.75, hardness=-.05, multiplier=5.
    float3 shadow=float3(.07,.085,.1)*5*saturate((1-length(scene)/1.75)/1.05);
    shadow=lerp(shadow,scene,saturate(how.x)); // NormalScene
    float3 result=lerp(float3(.1,.1,.1),shadow,nearMask);
    return float4(max(0,lerp(result,scene,saturate(how.z))),1); // FadeFog
}
float4 yoruRadialBlur(V i):SV_Target{
    const float2 uv=float2(i.at.x*.5+.5,.5-i.at.y*.5);
    // Native m_post_radialBlur is a post-process material; its exact graph not resolved.
    // Use original motion-driven scalar with a small edge radial kernel, retaining center and full LOS.
    float2 ray=uv-.5;float spread=.025*saturate(color.w)*saturate(dot(ray,ray)*2);
    float3 rgb=0;
    [unroll]for(int k=-3;k<=3;++k)rgb+=texA.Sample(patchSampler,clamp(uv+ray*spread*(k/3.0),.001,.999)).rgb;
    return float4(rgb/7,1);
}
float4 riftDivide(V i):SV_Target {
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y,ray=normalize(way);
    float3 axis=normalize(float3(color.xy,0)),n=float3(-axis.y,axis.x,0);
    float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    float time=how.z;
    float3 q;
    if(how.w>.5){
        float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
        q=ray*scene-center.xyz;
        float dist=abs(dot(q,n));if(dist>45||abs(dot(q,axis))>25000||abs(q.z)>20000)discard;
        float p=saturate(1-dist/45);
        float orbit=texA.Sample(patchSampler,float2(dot(q,axis)/750-time*.15,dist/90)).r;
        return float4(lerp(float3(.173851,.002991,.723958),float3(2,.347201,0),p*.7+orbit*.3),saturate(p*.7));
    }
    float den=dot(ray,n);if(abs(den)<.0001)discard;
    float t=dot(center.xyz,n)/den;if(t<=0||t>scene+.75)discard;
    q=ray*t-center.xyz;float horizontal=dot(q,axis);
    if(abs(horizontal)>25000||q.z< -10000||q.z>40000)discard;
    float2 uv=float2(horizontal/1800,q.z/1600);
    float flow=texD.Sample(patchSampler,uv*float2(.65,.8)+float2(-.026,.075)*time).r;
    float packed=texA.Sample(patchSampler,uv*float2(2.379974,.9)+float2(.15*time,.25*flow)).r;
    float orbit=texB.Sample(patchSampler,uv*float2(1.7,.65)+float2(-time*.15,.1*packed)).r;
    float stars=texC.Sample(patchSampler,uv*.9+float2(.025*time,0)).r;
    float3 dark=float3(.049786,0,.114583),core=float3(.173851,.002991,.723958);
    float3 col=lerp(dark,core,saturate(.25+.62*flow+.2*packed));
    col+=float3(.166667,.018229,.12094)*pow(saturate(orbit),3.572638)*1.5;
    col+=float3(.380208,.057031,.005703)*pow(saturate(orbit*.7+packed*.3),5)*.9;
    col+=float3(.2,.025,.4)*pow(saturate(stars),6.493778)*1.5;
    return float4(col,saturate(color.w));
}
float4 riftSky(V i):SV_Target{
    if(tDepth.Load(int3(i.p.xy,0))>1e-7)discard;
    float3 r=normalize(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y);
    float2 uv=float2(atan2(r.y,r.x)/6.2831853+.5,asin(clamp(r.z,-1,1))/3.14159265+.5);
    float stars=texC.Sample(patchSampler,uv*float2(4,2)).r;
    float cloud=texD.Sample(patchSampler,uv*float2(3,2)+float2(how.z*.012,0)).r;
    float3 aurora=float3(.434154,.025187,.991102);
    return float4(float3(.049786,0,.114583)+aurora*pow(saturate(cloud),4)*.2+pow(saturate(stars),4)*.9,1);
}
float4 riftNova(V i):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));if(z<=1e-7)discard;
    float3 p=(ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y)*(how.y/max(z,1e-7));
    float3 q=p-center.xyz,n=normalize(cross(ddx(p),ddy(p)));
    if(abs(n.z)<.4||abs(q.z)>80)discard;
    float r=length(q.xy)/475;if(r>1.07)discard;
    float age=how.z,charge=saturate(age);
    float2 uv=q.xy/950+.5;
    float tex=texA.Sample(patchSampler,uv).r;
    float energy=texB.Sample(patchSampler,uv*2+float2(.08,-.15)*age).r;
    float ring=texC.Sample(patchSampler,uv).r;
    float pulse=1-smoothstep(.018,.05,abs(r-(.25+.73*charge)));
    float edge=1-smoothstep(.01,.04,abs(r-1));
    float fade=age<1?1:saturate((1.6-age)/.6);
    float mask=saturate((tex*.13+ring*edge*.9+pulse*.75+energy*.12)*fade);
    if(mask<.01)discard;
    float3 tint=lerp(float3(.173851,.002991,.723958),float3(2,.347201,0),saturate(pulse*.7+edge*.45));
    return float4(tint,mask);
}
// Native Nearsight_Occluder + Nearsight_Dome_Fade SM5 material math.
// Analytic inward unit spheres, their actual authored Sphere2K UV0 and local scene depth.
float4 gekkoSight(V i,out float covers:SV_Depth):SV_Target{
    float z=tDepth.Load(int3(i.p.xy,0));
    float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y;
    float slant=length(way),radial=slant*how.y/max(z,1e-7);
    float on=saturate(color.w),scale=lerp(10,1,on);
    float fadeR=1500*scale,occR=3250*scale;
    bool blocked=on>=.28&&radial>=occR;
    float visible=blocked?occR:radial;
    covers=blocked?max(z,how.y*slant/occR):z;
    float2 screen=float2(i.at.x*.5+.5,.5-i.at.y*.5);
    float3 scene=texA.Sample(patchSampler,screen).rgb;
    // Masked original occluder uses BaseColor, independent of alpha.
    float3 behind=blocked?float3(.510417,0,.261865):scene;
    float delta=max(0,visible-fadeR);
    // Native Color Depth interpolates 3.5x to authored 800 during near-sight enable.
    float f=saturate(delta/(slant*lerp(2800,800,on)));
    float3 tint=lerp(float3(1,.184076,.338267),float3(1,.144584,.825551),f);
    // Exact UV0 orientation from Sphere2K_FlipNormal_SM, attached to camera.
    float3 local=normalize(float3(1,length(right.xyz)*i.at.x,length(up.xyz)*i.at.y));
    float2 uv=float2(frac(.96875-atan2(local.y,local.x)/6.283185307),acos(clamp(local.z,-1,1))/3.141592654);
    float fres=max(0,1-2*length(uv-.5));
    float fresnel=f*(1-exp(-fres*fres));
    tint=lerp(tint,float3(.260417,.038288,.206067),fresnel);
    // Cooked shader exposes FadeDist=210; Blueprint writes nonexistent "Fog Depth".
    float alpha=saturate(delta/210)*on;
    return float4(lerp(behind,tint,alpha),1);
}
float4 sight(V i, out float covers : SV_Depth) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 way = ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y;  // 1 cm ahead
    float slant = length(way), away = min(how.z, slant * how.y / max(z, 1e-7)) - color.w;
    covers = max(z, how.y * slant / how.z);
    return float4(lerp(color.rgb, center.rgb, saturate(away / slant / how.x)), saturate(away / center.w));
}
// Sarge Orbital Strike: analytic, depth-tested vertical translucent ray volume.
// Native Sarge_X_Laser_Dissolve, FlowMap_1_TEX, bomb_rap_mask and Sarge_X_GradientMask,
// material scroll rates -2/-1, and 900 cm collision radius. No opaque mesh proxy or reversed normals.
float4 sargeOrbital(V i):SV_Target {
    const float3 way=ahead.xyz+right.xyz*i.at.x+up.xyz*i.at.y, ray=normalize(way);
    const float3 po=-center.xyz;
    const float r=center.w, h=how.x;
    const float a=dot(ray.xy,ray.xy), b=dot(po.xy,ray.xy), c=dot(po.xy,po.xy)-r*r;
    float nearT=0,farT=1e7;
    if(a>1e-7){
        const float disc=b*b-a*c;if(disc<=0)discard;
        const float root=sqrt(disc);
        nearT=max(nearT,(-b-root)/a);farT=min(farT,(-b+root)/a);
    }else if(c>0)discard;
    if(abs(ray.z)>1e-5){
        const float z0=(-h-po.z)/ray.z,z1=(h-po.z)/ray.z;
        nearT=max(nearT,min(z0,z1));farT=min(farT,max(z0,z1));
    }else if(po.z< -h||po.z>h)discard;
    // Use actual scene depth: no strike geometry in front of a nearer wall or behind the viewer.
    const float scene=length(way)*how.y/max(tDepth.Load(int3(i.p.xy,0)),1e-7);
    farT=min(farT,scene);
    const float thickness=farT-nearT;if(thickness<=1.0)discard;
    const float3 hit=po+ray*(nearT+min(thickness*.33,90));
    const float u=atan2(hit.y,hit.x)/6.2831853+.5;
    const float v=(hit.z+h)/(2*h);
    const float time=how.z;
    const float2 flow=texB.Sample(patchSampler,float2(u*3,v-time*.35)).rg-.5;
    const float streak=texA.Sample(patchSampler,float2(u*6+flow.x*.18,v-time*2+flow.y*.15)).r;
    const float wide=texA.Sample(patchSampler,float2(u*2+flow.y*.1,v*.3-time+flow.x*.15)).r;
    const float alphaMask=texC.Sample(patchSampler,float2(u,v-time*2)).r;
    const float gradient=texD.Sample(patchSampler,float2(.5,saturate(v))).r;
    const float light=saturate(.15+.55*wide+.35*streak);
    const float3 rgb=lerp(float3(.82,.14,.016),float3(1,.70,.15),light)+float3(.15,.07,.01)*pow(saturate(streak),5);
    const float coverage=1-exp(-thickness/max(40.0,r*.22));
    const float opacity=saturate(coverage*(.72+.13*alphaMask+.05*gradient))*color.a;
    return float4(rgb,opacity);
}
)";

BallPaint::BallPaint(ID3D11Device* d) {
    const auto right = [](HRESULT hr) { if (FAILED(hr)) throw std::runtime_error("Direct3D refused the paint of a ball"); };
    P<ID3DBlob> v, p, q, sphere,patch,wire,ring,breachTarget,miksCone,neonRelay,cablePanel,cableOrbGlow,cableRope,yoruRadialBlur,gekkoSight,omenShade,riftDivide,riftSky,riftNova,orbital,e;
    right(compileShader(kBallShader, sizeof kBallShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "sight", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &q, &e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"sphere","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&sphere,&e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"patch","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&patch,&e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"wire","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&wire,&e));
    right(d->CreatePixelShader(wire->GetBufferPointer(),wire->GetBufferSize(),nullptr,&psWire_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"ring","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&ring,&e));right(d->CreatePixelShader(ring->GetBufferPointer(),ring->GetBufferSize(),nullptr,&psRing_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"breachTarget","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&breachTarget,&e));right(d->CreatePixelShader(breachTarget->GetBufferPointer(),breachTarget->GetBufferSize(),nullptr,&psBreachTarget_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"neonRelay","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&neonRelay,&e));right(d->CreatePixelShader(neonRelay->GetBufferPointer(),neonRelay->GetBufferSize(),nullptr,&psNeonRelayDecal_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"miksCone","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&miksCone,&e));right(d->CreatePixelShader(miksCone->GetBufferPointer(),miksCone->GetBufferSize(),nullptr,&psMiksCone_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"cablePanel","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&cablePanel,&e));
    right(d->CreatePixelShader(cablePanel->GetBufferPointer(),cablePanel->GetBufferSize(),nullptr,&psCablePanel_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"cableOrbGlow","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&cableOrbGlow,&e));right(d->CreatePixelShader(cableOrbGlow->GetBufferPointer(),cableOrbGlow->GetBufferSize(),nullptr,&psCableOrbGlow_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"cableRope","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&cableRope,&e));
    right(d->CreatePixelShader(cableRope->GetBufferPointer(),cableRope->GetBufferSize(),nullptr,&psCableRope_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"sargeOrbital","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&orbital,&e));
    right(d->CreatePixelShader(orbital->GetBufferPointer(),orbital->GetBufferSize(),nullptr,&psSargeOrbital_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"omenShade","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&omenShade,&e));right(d->CreatePixelShader(omenShade->GetBufferPointer(),omenShade->GetBufferSize(),nullptr,&psOmenShade_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"gekkoSight","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&gekkoSight,&e));right(d->CreatePixelShader(gekkoSight->GetBufferPointer(),gekkoSight->GetBufferSize(),nullptr,&psGekkoSight_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"yoruRadialBlur","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&yoruRadialBlur,&e));right(d->CreatePixelShader(yoruRadialBlur->GetBufferPointer(),yoruRadialBlur->GetBufferSize(),nullptr,&psYoruRadialBlur_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"riftDivide","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&riftDivide,&e));right(d->CreatePixelShader(riftDivide->GetBufferPointer(),riftDivide->GetBufferSize(),nullptr,&psRiftDivide_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"riftSky","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&riftSky,&e));right(d->CreatePixelShader(riftSky->GetBufferPointer(),riftSky->GetBufferSize(),nullptr,&psRiftSky_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"riftNova","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&riftNova,&e));right(d->CreatePixelShader(riftNova->GetBufferPointer(),riftNova->GetBufferSize(),nullptr,&psRiftNova_));
    right(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_));
    right(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_));
    right(d->CreatePixelShader(q->GetBufferPointer(), q->GetBufferSize(), nullptr, &psSight_));
    right(d->CreatePixelShader(sphere->GetBufferPointer(),sphere->GetBufferSize(),nullptr,&psSphere_));
    right(d->CreatePixelShader(patch->GetBufferPointer(),patch->GetBufferSize(),nullptr,&psPatch_));
    D3D11_SAMPLER_DESC sampler{};sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;sampler.MaxLOD=D3D11_FLOAT32_MAX;sampler.MaxAnisotropy=1;sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;right(d->CreateSamplerState(&sampler,&patchSampler_));
    const CD3D11_BUFFER_DESC b(96+65*16, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    right(d->CreateBuffer(&b, nullptr, &cb_));
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthEnable = FALSE;
    right(d->CreateDepthStencilState(&zd, &ds_));
    zd.DepthEnable = TRUE;
    zd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    right(d->CreateDepthStencilState(&zd, &dsSight_));
    CD3D11_RASTERIZER_DESC rd(D3D11_DEFAULT);
    rd.CullMode = D3D11_CULL_NONE;
    right(d->CreateRasterizerState(&rd, &rs_));
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    auto& r = bd.RenderTarget[0];
    r.BlendEnable = TRUE;
    r.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    r.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    r.SrcBlendAlpha = D3D11_BLEND_ZERO;
    r.DestBlendAlpha = D3D11_BLEND_ONE;
    right(d->CreateBlendState(&bd, &bl_));
}

static constexpr float kNearby = 5;

void BallPaint::draw(Renderer& v, const Camera& cam, const Ball& ball) {
    const Vec3 to = ball.center - cam.eye;
    paint(v, cam, {to.x, to.y, to.z, ball.radius, ball.color[0], ball.color[1], ball.color[2], ball.color[3], ball.edge, kNearby, ball.always, 0},
        ps_.Get(), ds_.Get());
}

void BallPaint::opaqueSphere(Renderer& v,const Camera& cam,Vec3 center,float radius,const Vec3& color){
    if(radius<=1)return;
    const Vec3 to=center-cam.eye;
    paint(v,cam,{to.x,to.y,to.z,radius,color.x,color.y,color.z,1,0,kNearby,0,0},psSphere_.Get(),ds_.Get());
}
void BallPaint::draw(Renderer& v, const Camera& cam, const Sight& s) {
    paint(v, cam, {s.deep[0], s.deep[1], s.deep[2], s.fades, s.color[0], s.color[1], s.color[2], s.from, s.turns, kNearby, s.ends, 0},
        psSight_.Get(), dsSight_.Get());
}

void BallPaint::groundRing(Renderer& v,const Camera& cam,Vec3 center,float radius,const Vec3& color,float alpha){
    const auto at=center-cam.eye;paint(v,cam,{at.x,at.y,at.z,radius,color.x,color.y,color.z,alpha,0,kNearby,0,0},psRing_.Get(),ds_.Get());
}
void BallPaint::breachTargetBar(Renderer& v,const Camera& cam,Vec3 at,Vec3 dir,float halfWidth){const auto p=at-cam.eye;paint(v,cam,{p.x,p.y,p.z,halfWidth,dir.x,dir.y,0,1,0,kNearby,0,0},psBreachTarget_.Get(),ds_.Get());}
void BallPaint::neonRelayDecal(Renderer& v,const Camera& cam,Vec3 at,float age,float time,ID3D11ShaderResourceView* const* maps){if(!maps)return;for(int k=0;k<6;k++)if(!maps[k])return;const auto p=at-cam.eye;paint(v,cam,{p.x,p.y,p.z,age<1?440.f:490.f,age,0,0,1,0,kNearby,time,0},psNeonRelayDecal_.Get(),ds_.Get(),nullptr,0,maps,6);}
void BallPaint::miksCone(Renderer& v,const Camera& cam,Vec3 at,Vec3 dir,int phase,float age,float time,ID3D11ShaderResourceView* const* maps){if(!maps||!maps[0]||!maps[1]||!maps[2]||!maps[3])return;const auto p=at-cam.eye;paint(v,cam,{p.x,p.y,p.z,4000,dir.x,dir.y,float(phase),age,0,kNearby,time,0},psMiksCone_.Get(),ds_.Get(),nullptr,0,maps,4);}
void BallPaint::tripWire(Renderer& v,const Camera& cam,Vec3 from,Vec3 to,float time,bool preview,bool invalid,bool source,float radius){
    const auto a=from-cam.eye,b=to-cam.eye;
    paint(v,cam,{a.x,a.y,a.z,(invalid?-1.f:1.f)*(radius>0?radius:source?.65f:2.f),b.x,b.y,b.z,preview?.55f:1.f,0,kNearby,time,0},psWire_.Get(),ds_.Get());
}
void BallPaint::cablePanel(Renderer& v,const Camera& cam,Vec3 at,Vec3 direction,float halfLength,float height,float time,ID3D11ShaderResourceView* const* textures){
    if(halfLength<1||height<1||!textures||!textures[0]||!textures[1]||!textures[2]||!textures[3])return;
    const auto p=at-cam.eye;
    paint(v,cam,{p.x,p.y,p.z,height,direction.x,direction.y,direction.z,halfLength,0,kNearby,time,0},psCablePanel_.Get(),ds_.Get(),nullptr,0,textures,4);
}
void BallPaint::cableOrbGlow(Renderer& v,const Camera& cam,Vec3 at,bool core,float time){
    const auto p=at-cam.eye;paint(v,cam,{p.x,p.y,p.z,core?72.5f:42.5f,0,0,0,core?1.f:0.f,0,kNearby,time,0},psCableOrbGlow_.Get(),ds_.Get());
}
void BallPaint::cableRope(Renderer& v,const Camera& cam,Vec3 from,Vec3 to,float time,bool flying,ID3D11ShaderResourceView* const* textures){
    if(!textures||!textures[0]||!textures[1]||!textures[2]||!textures[3])return;
    const auto a=from-cam.eye,b=to-cam.eye;
    paint(v,cam,{a.x,a.y,a.z,flying?8.f:14.f,b.x,b.y,b.z,flying?.85f:1.f,0,kNearby,time,0},psCableRope_.Get(),ds_.Get(),nullptr,0,textures,4);
}
void BallPaint::omenShade(Renderer& v,const Camera& cam,float radius,float fadeFog,float normalScene){
    auto* scene=v.copyScene();if(!scene)return;ID3D11ShaderResourceView* tx[]{scene};
    paint(v,cam,{0,0,0,0,0,0,0,radius,normalScene,kNearby,fadeFog,0},psOmenShade_.Get(),ds_.Get(),nullptr,0,tx,1);
}
void BallPaint::gekkoSight(Renderer& v,const Camera& cam,float on){
    auto* scene=v.copyScene();if(!scene)return;ID3D11ShaderResourceView* tx[]{scene};
    paint(v,cam,{0,0,0,0,0,0,0,on,0,kNearby,0,0},psGekkoSight_.Get(),dsSight_.Get(),nullptr,0,tx,1);
}
void BallPaint::yoruRadialBlur(Renderer& v,const Camera& cam,float strength){
    auto* scene=v.copyScene();if(!scene||strength<=0)return;ID3D11ShaderResourceView* tx[]{scene};
    paint(v,cam,{0,0,0,0,0,0,0,strength,0,kNearby,0,0},psYoruRadialBlur_.Get(),ds_.Get(),nullptr,0,tx,1);
}
void BallPaint::riftDivide(Renderer& v,const Camera& cam,Vec3 at,Vec3 dir,float alpha,float age,bool preview,ID3D11ShaderResourceView* const* tx){
    if(alpha<=0||!tx||!tx[0]||!tx[1]||!tx[2]||!tx[3])return;
    auto p=at-cam.eye;
    paint(v,cam,{p.x,p.y,p.z,0,dir.x,dir.y,dir.z,alpha,0,kNearby,age,preview?1.f:0.f},psRiftDivide_.Get(),ds_.Get(),nullptr,0,tx,4);
}
void BallPaint::riftSky(Renderer& v,const Camera& cam,float time,ID3D11ShaderResourceView* const* tx){
    if(!tx||!tx[2]||!tx[3])return;
    paint(v,cam,{0,0,0,0,0,0,0,0,0,kNearby,time,0},psRiftSky_.Get(),ds_.Get(),nullptr,0,tx,4);
}
void BallPaint::riftNova(Renderer& v,const Camera& cam,Vec3 at,float age,ID3D11ShaderResourceView* const* tx){
    if(!tx||!tx[0]||!tx[1]||!tx[2])return;auto p=at-cam.eye;
    paint(v,cam,{p.x,p.y,p.z,475,0,0,0,0,0,kNearby,age,0},psRiftNova_.Get(),ds_.Get(),nullptr,0,tx,3);
}
void BallPaint::sargeOrbital(Renderer& v,const Camera& cam,Vec3 at,float radius,float age,float alpha,ID3D11ShaderResourceView* const* textures){
    if(radius<=1||alpha<=0||!textures||!textures[0]||!textures[1]||!textures[2]||!textures[3])return;
    const auto p=at-cam.eye;
    paint(v,cam,{p.x,p.y,p.z,radius,1.f,.32f,.045f,alpha,4000.f,kNearby,age,0},psSargeOrbital_.Get(),ds_.Get(),nullptr,0,textures,4);
}
void BallPaint::patch(Renderer& v,const Camera& cam,const std::vector<PatchCell>& cells,ID3D11ShaderResourceView* a,ID3D11ShaderResourceView* b,ID3D11ShaderResourceView* c,float time,int mode){
    if(cells.empty()||!a||!b||!c)return;float data[65*4]{};
    const size_t count=std::min<size_t>(64,cells.size());for(size_t i=0;i<count;i++){const auto p=cells[i].pos-cam.eye;data[4*i]=p.x;data[4*i+1]=p.y;data[4*i+2]=p.z;data[4*i+3]=cells[i].alpha;}data[64*4]=float(count);
    ID3D11ShaderResourceView* textures[]{a,b,c};
    paint(v,cam,{cam.eye.x,cam.eye.y,cam.eye.z,100,0,0,0,1,0,kNearby,time,float(mode)},psPatch_.Get(),ds_.Get(),data,65*4,textures);
}
void BallPaint::paint(Renderer& v, const Camera& cam, const float (&what)[12], ID3D11PixelShader* ps, ID3D11DepthStencilState* ds,const float* extra,size_t extraCount,ID3D11ShaderResourceView* const* textures,size_t textureCount) {
    ID3D11DeviceContext* x = v.ctx();
    // the inverse of cameraMatrix
    const float cy = std::cos(cam.yaw), sy = std::sin(cam.yaw), cp = std::cos(cam.tilt), sp = std::sin(cam.tilt);
    const float ty = std::tan(cam.fovH * .00872664626f) * 9 / 16, tx = ty * v.aspect();
    const float c[12] = {cy * cp, sy * cp, sp, 0, -sy * tx, cy * tx, 0, 0, -cy * sp * ty, -sy * sp * ty, cp * ty, 0};
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    std::memcpy(static_cast<float*>(m.pData) + 12, what, sizeof what);
    if(extra&&extraCount)std::memcpy(static_cast<float*>(m.pData)+24,extra,extraCount*4);
    x->Unmap(cb_.Get(), 0);
    ID3D11ShaderResourceView *z = nullptr, *mark = nullptr;
    v.copyDepth(z, mark);
    x->IASetInputLayout(nullptr);
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps, nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetShaderResources(0, 1, &z);
    if(textures){x->PSSetShaderResources(1,static_cast<UINT>(textureCount),textures);x->PSSetSamplers(0,1,patchSampler_.GetAddressOf());}
    x->RSSetState(rs_.Get());
    x->OMSetDepthStencilState(ds, 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->Draw(3, 0);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
    if(textures){ID3D11ShaderResourceView* none[6]{};x->PSSetShaderResources(1,static_cast<UINT>(textureCount),none);}
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    x->OMSetDepthStencilState(nullptr, 0);
    x->RSSetState(nullptr);
}
