#include "app/rhythm/space_scene.h"
#include "app/rhythm/space_shader.h"
#include "engine/render/shader.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <d3dcompiler.h>

namespace {
    constexpr UINT kSkySize = 512, kStillWidth = 1600, kStillHeight = 900;
    constexpr UINT kRocks = 70, kPieces = 48, kBars = 220;
}

struct SpaceScene::Constants {
    float vp[16];
    float eye[4], ahead[4], right[4], up[4], area[4];
    float balls[kMaxBalls][12];
    Spectrum::Levels music;
};

bool SpaceScene::init(Renderer& renderer, const WallScreen& wall, std::string& error) {
    wall_ = wall;
    ID3D11Device* dev = renderer.dev();
    P<ID3DBlob> e;
    const auto right = [&](HRESULT hr) {
        if (FAILED(hr)) error = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused a resource of the rhythm room";
        return SUCCEEDED(hr);
    };
    const struct {
        Program& target;
        const char *vs, *ps;
    } programs[] = {{paint_, "vsFull", "psPaint"}, {sky_, "vsFull", "psSky"}, {music_, "vsMusic", "psMusic"}, {floor_, "vsFloor", "psFloor"}, {walls_, "vsWalls", "psWalls"},
        {rocks_, "vsRocks", "psRocks"}, {balls_, "vsBalls", "psBalls"}, {pieces_, "vsPieces", "psPieces"}, {still_, "vsFull", "psStill"}};
    for (const auto& p : programs) {
        P<ID3DBlob> v, f;
        const auto compiles = [&](const char* name, const char* target, P<ID3DBlob>& out) {
            e.Reset();
            return right(compileShader(kSpaceShader, sizeof kSpaceShader - 1, name, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, &out, &e));
        };
        if (!compiles(p.vs, "vs_5_0", v) || !compiles(p.ps, "ps_5_0", f)
            || !right(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &p.target.vs))
            || !right(dev->CreatePixelShader(f->GetBufferPointer(), f->GetBufferSize(), nullptr, &p.target.ps)))
            return false;
    }
    e.Reset();
    const CD3D11_BUFFER_DESC bc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    const CD3D11_TEXTURE2D_DESC td(DXGI_FORMAT_R16G16B16A16_FLOAT, kSkySize, kSkySize, 6, 1, D3D11_BIND_RENDER_TARGET
        | D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0, 1, 0, D3D11_RESOURCE_MISC_TEXTURECUBE);
    const CD3D11_SHADER_RESOURCE_VIEW_DESC sd(D3D11_SRV_DIMENSION_TEXTURECUBE, td.Format);
    const CD3D11_SAMPLER_DESC sa(D3D11_DEFAULT);
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlend = bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    CD3D11_DEPTH_STENCIL_DESC dd(D3D11_DEFAULT);
    dd.DepthFunc = D3D11_COMPARISON_GREATER;
    auto onlyReads = dd, ignores = dd;
    onlyReads.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ignores.DepthEnable = FALSE;
    CD3D11_RASTERIZER_DESC rd(D3D11_DEFAULT);
    rd.CullMode = D3D11_CULL_NONE;
    if (!right(dev->CreateBuffer(&bc, nullptr, &cb_)) || !right(dev->CreateTexture2D(&td, nullptr, &cube_))
        || !right(dev->CreateShaderResourceView(cube_.Get(), &sd, &srvCube_)) || !right(dev->CreateSamplerState(&sa, &sa_))
        || !right(dev->CreateBlendState(&bd, &blend_)) || !right(dev->CreateDepthStencilState(&dd, &writes_))
        || !right(dev->CreateDepthStencilState(&onlyReads, &reads_)) || !right(dev->CreateDepthStencilState(&ignores, &ignores_))
        || !right(dev->CreateRasterizerState(&rd, &rs_)))
        return false;
    paintSky(renderer.ctx());
    return true;
}

SpaceScene::Constants SpaceScene::constantsFor(const Camera& view, float aspect, float exposure, double time) const {
    Constants c{};
    cameraMatrix(view, aspect, c.vp);
    const float cy = std::cos(view.yaw), sy = std::sin(view.yaw), cp = std::cos(view.tilt), sp = std::sin(view.tilt);
    const float ty = std::tan(view.fovH * .00872664626f) * 9 / 16, tx = ty * aspect;  // as in cameraMatrix
    const auto set = [](float (&to)[4], const Vec3& v, float w) {
        to[0] = v.x;
        to[1] = v.y;
        to[2] = v.z;
        to[3] = w;
    };
    set(c.eye, view.eye, float(std::fmod(time, 3600.)));
    set(c.ahead, {cy * cp, sy * cp, sp}, exposure);
    set(c.right, Vec3{-sy, cy, 0} * tx, 0);
    set(c.up, Vec3{-cy * sp, -sy * sp, cp} * ty, wall_.center.x);
    c.area[0] = wall_.ground.min.x;
    c.area[1] = wall_.ground.min.y;
    c.area[2] = wall_.ground.max.x;
    c.area[3] = wall_.ground.max.y;
    return c;
}

void SpaceScene::bind(ID3D11DeviceContext* x, const Constants& c) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        std::memcpy(m.pData, &c, sizeof c);
        x->Unmap(cb_.Get(), 0);
    }
    x->IASetInputLayout(nullptr);
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->RSSetState(rs_.Get());
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetSamplers(0, 1, sa_.GetAddressOf());
}

void SpaceScene::run(ID3D11DeviceContext* x, const Program& p, ID3D11DepthStencilState* depth, bool blends, UINT vertices, UINT instances) {
    x->VSSetShader(p.vs.Get(), nullptr, 0);
    x->PSSetShader(p.ps.Get(), nullptr, 0);
    x->OMSetDepthStencilState(depth, 0);
    x->OMSetBlendState(blends ? blend_.Get() : nullptr, nullptr, ~0u);
    x->DrawInstanced(vertices, instances, 0, 0);
}

void SpaceScene::paintSky(ID3D11DeviceContext* x) {
    P<ID3D11Device> dev;
    x->GetDevice(&dev);
    const D3D11_VIEWPORT vp{0.f, 0.f, float(kSkySize), float(kSkySize), 0.f, 1.f};
    for (UINT face = 0; face < 6; face++) {
        P<ID3D11RenderTargetView> target;
        const CD3D11_RENDER_TARGET_VIEW_DESC d(D3D11_RTV_DIMENSION_TEXTURE2DARRAY, DXGI_FORMAT_R16G16B16A16_FLOAT, 0, face, 1);
        if (FAILED(dev->CreateRenderTargetView(cube_.Get(), &d, &target))) return;
        Constants c{};
        c.right[3] = float(face);
        bind(x, c);
        x->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
        x->RSSetViewports(1, &vp);
        run(x, paint_, ignores_.Get(), false, 3);
    }
    x->OMSetRenderTargets(0, nullptr, nullptr);
}

void SpaceScene::place(ID3D11DeviceContext* x) {
    x->PSSetShaderResources(0, 1, srvCube_.GetAddressOf());
    run(x, sky_, ignores_.Get(), false, 3);
    run(x, music_, ignores_.Get(), true, 12, kBars);
    run(x, rocks_, writes_.Get(), false, 36, kRocks);
    run(x, floor_, writes_.Get(), false, 6);
    run(x, walls_, reads_.Get(), true, 18);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
}

void SpaceScene::drawPlace(Renderer& renderer, const Camera& view, float exposure, double time, const Spectrum::Levels& music) {
    Constants c = constantsFor(view, renderer.aspect(), exposure, time);
    c.music = music;
    bind(renderer.ctx(), c);
    place(renderer.ctx());
}

void SpaceScene::drawBalls(Renderer& renderer, const Camera& view, float exposure, double time, const std::vector<Ball>& balls) {
    if (balls.empty()) return;
    Constants c = constantsFor(view, renderer.aspect(), exposure, time);
    const size_t n = std::min(balls.size(), kMaxBalls);
    for (size_t i = 0; i < n; i++) {
        const Ball& b = balls[i];
        const float all[12] = {b.center.x, b.center.y, b.center.z, b.radius, b.isHold ? 1.f : 0.f, b.opacity, b.ring, b.left,
            b.isHeld ? 1.f : 0.f, b.isCovered ? 1.f : 0.f, b.brokenFor, b.isMissed ? 1.f : 0.f};
        std::memcpy(c.balls[i], all, sizeof all);
    }
    ID3D11DeviceContext* x = renderer.ctx();
    bind(x, c);
    // over the floor even where it would hide them: every orb can always be seen and shot
    run(x, balls_, ignores_.Get(), true, 6, UINT(n));
    run(x, pieces_, ignores_.Get(), true, kPieces * 3, UINT(n));
}

ID3D11ShaderResourceView* SpaceScene::still(ID3D11DeviceContext* x) {
    if (srvStill_) return srvStill_.Get();
    P<ID3D11Device> dev;
    x->GetDevice(&dev);
    P<ID3D11Texture2D> work, depth, image;
    P<ID3D11RenderTargetView> toWork, toImage;
    P<ID3D11DepthStencilView> toDepth;
    P<ID3D11ShaderResourceView> reads, result;
    const UINT both = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    const CD3D11_TEXTURE2D_DESC dw(DXGI_FORMAT_R16G16B16A16_FLOAT, kStillWidth, kStillHeight, 1, 1, both),
        dz(DXGI_FORMAT_D32_FLOAT, kStillWidth, kStillHeight, 1, 1, D3D11_BIND_DEPTH_STENCIL),
        di(DXGI_FORMAT_R8G8B8A8_UNORM, kStillWidth, kStillHeight, 1, 1, both);
    if (FAILED(dev->CreateTexture2D(&dw, nullptr, &work)) || FAILED(dev->CreateTexture2D(&dz, nullptr, &depth))
        || FAILED(dev->CreateTexture2D(&di, nullptr, &image)) || FAILED(dev->CreateRenderTargetView(work.Get(), nullptr, &toWork))
        || FAILED(dev->CreateRenderTargetView(image.Get(), nullptr, &toImage))
        || FAILED(dev->CreateDepthStencilView(depth.Get(), nullptr, &toDepth))
        || FAILED(dev->CreateShaderResourceView(work.Get(), nullptr, &reads))
        || FAILED(dev->CreateShaderResourceView(image.Get(), nullptr, &result)))
        return nullptr;
    const D3D11_VIEWPORT vp{0.f, 0.f, float(kStillWidth), float(kStillHeight), 0.f, 1.f};
    const Camera straight{{0, wall_.center.y, wall_.center.z}, 0, 0, 2 * std::atan(wall_.width / 2 / wall_.center.x) * 57.2957795f};
    x->ClearDepthStencilView(toDepth.Get(), D3D11_CLEAR_DEPTH, 0, 0);
    x->OMSetRenderTargets(1, toWork.GetAddressOf(), toDepth.Get());
    x->RSSetViewports(1, &vp);
    bind(x, constantsFor(straight, float(kStillWidth) / kStillHeight, 1, 0));
    place(x);
    x->OMSetRenderTargets(1, toImage.GetAddressOf(), nullptr);
    x->PSSetShaderResources(1, 1, reads.GetAddressOf());
    run(x, still_, ignores_.Get(), false, 3);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(1, 1, &nothing);
    x->OMSetRenderTargets(0, nullptr, nullptr);
    srvStill_ = result;
    return srvStill_.Get();
}
