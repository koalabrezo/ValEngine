#include "engine/render/guide_line.h"
#include "engine/render/guide_line_shader.h"
#include "engine/render/shader.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <d3dcompiler.h>

bool GuideLine::init(ID3D11Device* dev, std::string& error) {
    P<ID3DBlob> v, p, e;
    const auto right = [&](HRESULT hr) {
        if (FAILED(hr) && error.empty()) error = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused a guide line resource";
        return SUCCEEDED(hr);
    };
    error.clear();
    if (!right(compileShader(kShader, sizeof kShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e))
        || !right(compileShader(kShader, sizeof kShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e)))
        return false;
    e.Reset();
    const D3D11_INPUT_ELEMENT_DESC el[] = {{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"S", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"T", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    static_assert(sizeof(Vert) == 32);
    const CD3D11_BUFFER_DESC bc(96, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER;
    zd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    auto& r = bd.RenderTarget[0];
    r.BlendEnable = TRUE;
    r.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    r.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    r.SrcBlendAlpha = D3D11_BLEND_ZERO;
    r.DestBlendAlpha = D3D11_BLEND_ONE;
    return ok_ = right(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_))
        && right(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_))
        && right(dev->CreateInputLayout(el, 3, v->GetBufferPointer(), v->GetBufferSize(), &il_)) && right(dev->CreateBuffer(&bc, nullptr, &cb_))
        && right(dev->CreateDepthStencilState(&zd, &ds_)) && right(dev->CreateBlendState(&bd, &bl_));
}

void GuideLine::follow(const std::vector<Vec3>* way, const World& world) {
    const size_t n = way ? way->size() : 0;
    if (n == way_.size() && (!n || !std::memcmp(way->data(), way_.data(), n * sizeof(Vec3)))) return;
    way_ = way ? *way : std::vector<Vec3>{};
    strip_.clear();
    fresh_ = true;
    if (n < 2) return;
    // on the floor, which goes up and down between two points of the way
    constexpr float kEach = 20, kOver = 2;
    std::vector<Vec3> all;
    for (size_t i = 0; i + 1 < n; i++) {
        const Vec3 d = way_[i + 1] - way_[i];
        const int pieces = std::max(1, int(std::sqrt(dot(d, d)) / kEach));
        for (int k = i ? 1 : 0; k <= pieces; k++) {
            Vec3 p = way_[i] + d * (float(k) / float(pieces));
            const RayHit floor = world.raycast(p + Vec3{0, 0, 100}, p - Vec3{0, 0, 200});
            if (floor.found) p.z += 100 - 300 * floor.t;
            p.z += kOver;
            all.push_back(p);
        }
    }
    length_ = 0;
    for (size_t i = 0; i < all.size(); i++) {
        const Vec3 d = all[std::min(i + 1, all.size() - 1)] - all[i ? i - 1 : 0];
        const float flat = std::max(1e-3f, std::hypot(d.x, d.y));
        if (i) length_ += std::hypot(all[i].x - all[i - 1].x, all[i].y - all[i - 1].y);
        const Vec3 side{-d.y / flat, d.x / flat, 0};
        for (const float x : {-1.f, 1.f}) strip_.push_back({all[i], side, x, length_});
    }
}

void GuideLine::draw(Renderer& v, const Camera& cam, float exposure) {
    if (!ok_ || strip_.empty()) return;
    ID3D11DeviceContext* x = v.ctx();
    D3D11_MAPPED_SUBRESOURCE m;
    if (fresh_) {
        if (strip_.size() > room_) {
            const CD3D11_BUFFER_DESC d(UINT(strip_.size() * sizeof(Vert)), D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            room_ = 0;
            vb_.Reset();
            if (FAILED(v.dev()->CreateBuffer(&d, nullptr, &vb_))) return;
            room_ = UINT(strip_.size());
        }
        if (FAILED(x->Map(vb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
        std::memcpy(m.pData, strip_.data(), strip_.size() * sizeof(Vert));
        x->Unmap(vb_.Get(), 0);
        fresh_ = false;
    }
    float c[24]{};
    cameraMatrix(cam, v.aspect(), c);
    // the second row is what goes up on the screen: its length says how many centimeters half of it covers at 1 cm
    const float up = std::sqrt(c[4] * c[4] + c[5] * c[5] + c[6] * c[6]);
    c[16] = cam.eye.x;
    c[17] = cam.eye.y;
    c[18] = cam.eye.z;
    c[20] = std::max(exposure, .05f);
    c[21] = length_;
    c[22] = 2 / (std::max(up, .01f) * std::max(v.height(), 1.f));
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    x->Unmap(cb_.Get(), 0);
    const UINT step = sizeof(Vert), zero = 0;
    x->IASetInputLayout(il_.Get());
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    x->IASetVertexBuffers(0, 1, vb_.GetAddressOf(), &step, &zero);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps_.Get(), nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->OMSetDepthStencilState(ds_.Get(), 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->Draw(UINT(strip_.size()), 0);
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->OMSetBlendState(nullptr, nullptr, ~0u);
}
