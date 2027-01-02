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
Texture2D texA : register(t1);Texture2D texB : register(t2);Texture2D texC : register(t3);SamplerState patchSampler : register(s0);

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
    float outer=saturate((2+pixel-dist)/max(pixel,1.0));
    float core=saturate((1.25+pixel-dist)/max(pixel,.7));
    if(outer<=0)discard;
    float wave=.1+.9*pow(.5+.5*sin((along/spanLen*5-how.z*.5)*6.2831853),5);
    float3 rgb=lerp(float3(.2,.2,1),float3(1,2,2),core);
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
float4 sight(V i, out float covers : SV_Depth) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 way = ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y;  // 1 cm ahead
    float slant = length(way), away = min(how.z, slant * how.y / max(z, 1e-7)) - color.w;
    covers = max(z, how.y * slant / how.z);
    return float4(lerp(color.rgb, center.rgb, saturate(away / slant / how.x)), saturate(away / center.w));
}
)";

BallPaint::BallPaint(ID3D11Device* d) {
    const auto right = [](HRESULT hr) { if (FAILED(hr)) throw std::runtime_error("Direct3D refused the paint of a ball"); };
    P<ID3DBlob> v, p, q, sphere,patch,wire,ring, e;
    right(compileShader(kBallShader, sizeof kBallShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "sight", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &q, &e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"sphere","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&sphere,&e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"patch","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&patch,&e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"wire","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&wire,&e));
    right(d->CreatePixelShader(wire->GetBufferPointer(),wire->GetBufferSize(),nullptr,&psWire_));
    right(compileShader(kBallShader,sizeof kBallShader-1,"ring","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&ring,&e));right(d->CreatePixelShader(ring->GetBufferPointer(),ring->GetBufferSize(),nullptr,&psRing_));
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
void BallPaint::tripWire(Renderer& v,const Camera& cam,Vec3 from,Vec3 to,float time,bool preview){
    const auto a=from-cam.eye,b=to-cam.eye;
    paint(v,cam,{a.x,a.y,a.z,2,b.x,b.y,b.z,preview?.55f:1.f,0,kNearby,time,0},psWire_.Get(),ds_.Get());
}
void BallPaint::patch(Renderer& v,const Camera& cam,const std::vector<PatchCell>& cells,ID3D11ShaderResourceView* a,ID3D11ShaderResourceView* b,ID3D11ShaderResourceView* c,float time,int mode){
    if(cells.empty()||!a||!b||!c)return;float data[65*4]{};
    const size_t count=std::min<size_t>(64,cells.size());for(size_t i=0;i<count;i++){const auto p=cells[i].pos-cam.eye;data[4*i]=p.x;data[4*i+1]=p.y;data[4*i+2]=p.z;data[4*i+3]=cells[i].alpha;}data[64*4]=float(count);
    ID3D11ShaderResourceView* textures[]{a,b,c};
    paint(v,cam,{cam.eye.x,cam.eye.y,cam.eye.z,100,0,0,0,1,0,kNearby,time,float(mode)},psPatch_.Get(),ds_.Get(),data,65*4,textures);
}
void BallPaint::paint(Renderer& v, const Camera& cam, const float (&what)[12], ID3D11PixelShader* ps, ID3D11DepthStencilState* ds,const float* extra,size_t extraCount,ID3D11ShaderResourceView* const* textures) {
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
    if(textures){x->PSSetShaderResources(1,3,textures);x->PSSetSamplers(0,1,patchSampler_.GetAddressOf());}
    x->RSSetState(rs_.Get());
    x->OMSetDepthStencilState(ds, 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->Draw(3, 0);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
    if(textures){ID3D11ShaderResourceView* none[3]{};x->PSSetShaderResources(1,3,none);}
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    x->OMSetDepthStencilState(nullptr, 0);
    x->RSSetState(nullptr);
}
