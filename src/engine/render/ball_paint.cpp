#include "engine/render/ball_paint.h"
#include "engine/render/shader.h"
#include <cmath>
#include <cstring>
#include <d3dcompiler.h>
#include <stdexcept>

static const char kBallShader[] = R"(
cbuffer C : register(b0) {
    float4 ahead, right, up;  // from the eye to the middle of the image and to its edges, 1 cm ahead
    float4 center;  // from the eye; w: radius
    float4 color, how;  // how: sharpness of the edge, how far the nearest thing drawn can be, what is always there
    // of the sight, instead: color.w from where it begins; center.w in how much it covers; how.x what the color takes to turn; how.z the end
};
struct V { float4 p : SV_Position; float2 at : A; };

V vs(uint i : SV_VertexID) {
    V o;
    o.at = float2(i == 1 ? 3 : -1, i == 2 ? 3 : -1);
    o.p = float4(o.at, 0, 1);
    return o;
}

Texture2D<float> tDepth : register(t0);

float4 ps(V i) : SV_Target {
    float z = tDepth.Load(int3(i.p.xy, 0));
    float3 at = (ahead.xyz + right.xyz * i.at.x + up.xyz * i.at.y) * (how.y / max(z, 1e-7));
    float inside = 1 - abs(distance(at, center.xyz) - 1) / max(1e-5, center.w);
    return float4(color.rgb, saturate(how.z + inside * how.x) * color.a);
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
    P<ID3DBlob> v, p, q, sphere, e;
    right(compileShader(kBallShader, sizeof kBallShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e));
    right(compileShader(kBallShader, sizeof kBallShader - 1, "sight", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &q, &e));
    right(compileShader(kBallShader,sizeof kBallShader-1,"sphere","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&sphere,&e));
    right(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_));
    right(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_));
    right(d->CreatePixelShader(q->GetBufferPointer(), q->GetBufferSize(), nullptr, &psSight_));
    right(d->CreatePixelShader(sphere->GetBufferPointer(),sphere->GetBufferSize(),nullptr,&psSphere_));
    const CD3D11_BUFFER_DESC b(96, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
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

void BallPaint::paint(Renderer& v, const Camera& cam, const float (&what)[12], ID3D11PixelShader* ps, ID3D11DepthStencilState* ds) {
    ID3D11DeviceContext* x = v.ctx();
    // the inverse of cameraMatrix
    const float cy = std::cos(cam.yaw), sy = std::sin(cam.yaw), cp = std::cos(cam.tilt), sp = std::sin(cam.tilt);
    const float ty = std::tan(cam.fovH * .00872664626f) * 9 / 16, tx = ty * v.aspect();
    const float c[12] = {cy * cp, sy * cp, sp, 0, -sy * tx, cy * tx, 0, 0, -cy * sp * ty, -sy * sp * ty, cp * ty, 0};
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    std::memcpy(static_cast<float*>(m.pData) + 12, what, sizeof what);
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
    x->RSSetState(rs_.Get());
    x->OMSetDepthStencilState(ds, 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->Draw(3, 0);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    x->OMSetDepthStencilState(nullptr, 0);
    x->RSSetState(nullptr);
}
