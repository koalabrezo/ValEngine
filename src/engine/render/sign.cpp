#include "engine/render/sign.h"
#include "engine/render/sign_shader.h"
#include "engine/render/outlines.h"
#include "engine/render/shader.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <d3dcompiler.h>

#ifndef __APPLE__
// The shape of the letters, from a font every Windows has, already in straight lines.
Outlines outlinesOf(const std::wstring& text) {
    Outlines r;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT font = CreateFontW(-1000, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS,
        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    const HGDIOBJ before = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    BeginPath(dc);
    TextOutW(dc, 0, 0, text.c_str(), int(text.size()));
    EndPath(dc);
    FlattenPath(dc);
    if (const int n = GetPath(dc, nullptr, nullptr, 0); n > 0) {
        std::vector<POINT> p(static_cast<size_t>(n));
        std::vector<BYTE> kind(p.size());
        GetPath(dc, p.data(), kind.data(), n);
        for (size_t i = 0; i < p.size(); i++) {
            if ((kind[i] & ~PT_CLOSEFIGURE) == PT_MOVETO) r.shapes.emplace_back();
            if (!r.shapes.empty()) r.shapes.back().push_back({float(p[i].x), float(p[i].y)});
        }
    }
    SIZE one{};
    GetTextExtentPoint32W(dc, text.c_str(), 1, &one);
    r.first = float(one.cx);
    SelectObject(dc, before);
    DeleteObject(font);
    DeleteDC(dc);
    std::erase_if(r.shapes, [](const Outline& c) { return c.size() < 3; });
    return r;
}
#endif

bool Sign::init(ID3D11Device* dev, const std::wstring& text, const Vec3& center, float width, float relief, std::string& error) {
    const Outlines letters = outlinesOf(text);
    const std::vector<Outline>& cs = letters.shapes;
    if (cs.empty()) {
        error = "the letters of the wall sign were not read";
        return false;
    }
    float X0 = cs[0][0].x, X1 = X0, Y0 = cs[0][0].y, Y1 = Y0;
    for (const Outline& c : cs)
        for (const Pt& p : c) {
            X0 = std::min(X0, p.x - 12);
            X1 = std::max(X1, p.x + 12);
            Y0 = std::min(Y0, p.y - 12);
            Y1 = std::max(Y1, p.y + 12);
        }
    constexpr int W = 2048, S = 4;
    const int H = std::max(4, int(float(W) * (Y1 - Y0) / (X1 - X0)));
    const float px = float(W) / (X1 - X0), py = float(H) / (Y1 - Y0), esc = width / (X1 - X0);
    std::vector<float> sum(size_t(W) * size_t(H));
    struct Crosses {
        float x;
        int d;
    };
    std::vector<Crosses> l;
    for (int k = 0; k < H * S; k++) {
        // fills by rows, "nonzero" rule, with S rows per pixel
        const float y = Y0 + (float(k) + .5f) / S / py;
        l.clear();
        for (const Outline& c : cs)
            for (size_t i = 0; i < c.size(); i++) {
                const Pt a = c[i], b = c[(i + 1) % c.size()];
                if ((a.y <= y) != (b.y <= y))
                    l.push_back({(a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x) - X0) * px, a.y < b.y ? 1 : -1});
            }
        std::sort(l.begin(), l.end(), [](const Crosses& a, const Crosses& b) { return a.x < b.x; });
        int d = 0;
        for (size_t i = 0; i + 1 < l.size(); i++) {
            d += l[i].d;
            if (!d) continue;
            const float a = std::clamp(l[i].x, 0.f, float(W)), b = std::clamp(l[i + 1].x, 0.f, float(W));
            for (int x = int(a); x < W && float(x) < b; x++)
                sum[size_t(k / S) * W + size_t(x)] += std::max(0.f, std::min(b, float(x + 1)) - std::max(a, float(x))) / S;
        }
    }
    std::vector<unsigned char> img(sum.size());
    for (size_t i = 0; i < img.size(); i++)
        img[i] = static_cast<unsigned char>(std::clamp(sum[i], 0.f, 1.f) * 255 + .5f);
    // Relief sides: a strip per outline segment. The front is a rectangle with the shape in the texture.
    struct Vert { float p[3], t[3]; };
    std::vector<Vert> vt;
    const float my = (X0 + X1) / 2, mz = (Y0 + Y1) / 2, fx = center.x - relief;
    auto wy = [&](float x) { return center.y + (x - my) * esc; };
    auto wz = [&](float y) { return center.z - (y - mz) * esc; };
    for (const Outline& c : cs)
        for (size_t i = 0; i < c.size(); i++) {
            const Pt a = c[i], b = c[(i + 1) % c.size()];
            const float n = std::hypot(b.x - a.x, b.y - a.y);
            if (n < 1e-5f) continue;
            const float light = .22f + .16f * std::fabs(b.x - a.x) / n;
            const Vert q[4] = {{{fx, wy(a.x), wz(a.y)}, {-1, 0, light}}, {{fx, wy(b.x), wz(b.y)}, {-1, 0, light}},
                {{center.x, wy(b.x), wz(b.y)}, {-1, 0, light * .5f}}, {{center.x, wy(a.x), wz(a.y)}, {-1, 0, light * .5f}}};
            for (int k : {0, 1, 2, 0, 2, 3}) vt.push_back(q[k]);
        }
    {
        const Vert q[4] = {{{fx - .2f, wy(X0), wz(Y0)}, {0, 0, 1}}, {{fx - .2f, wy(X1), wz(Y0)}, {1, 0, 1}},
            {{fx - .2f, wy(X1), wz(Y1)}, {1, 1, 1}}, {{fx - .2f, wy(X0), wz(Y1)}, {0, 1, 1}}};
        for (int k : {0, 1, 2, 0, 2, 3}) vt.push_back(q[k]);
    }
    vertices_ = UINT(vt.size());
    boundary_ = wy(letters.first);

    P<ID3DBlob> v, p, e;
    auto right = [&](HRESULT hr) {
        if (FAILED(hr) && error.empty())
            error = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused a wall sign resource";
        return SUCCEEDED(hr);
    };
    error.clear();
    if (!right(compileShader(kShader, sizeof kShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e)) || !right(compileShader(kShader, sizeof kShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e)))
        return false;
    e.Reset();
    const D3D11_INPUT_ELEMENT_DESC el[] = {{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"T", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    if (!right(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_))
        || !right(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_))
        || !right(dev->CreateInputLayout(el, 2, v->GetBufferPointer(), v->GetBufferSize(), &il_)))
        return false;
    const CD3D11_BUFFER_DESC bv(UINT(vt.size() * sizeof(Vert)), D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE),
        bc(80, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    const D3D11_SUBRESOURCE_DATA dv{vt.data(), 0, 0};
    if (!right(dev->CreateBuffer(&bv, &dv, &vb_)) || !right(dev->CreateBuffer(&bc, nullptr, &cb_))) return false;
    // Smaller texture sizes, to avoid jagged edges from afar.
    std::vector<std::vector<unsigned char>> levels{std::move(img)};
    std::vector<D3D11_SUBRESOURCE_DATA> dt{{levels[0].data(), W, 0}};
    levels.reserve(12);
    for (int w = W, h = H; w > 1 || h > 1;) {
        const int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        std::vector<unsigned char> o(size_t(nw) * nh);
        const auto& from = levels.back();
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++) {
                int t = 2;
                for (int k = 0; k < 4; k++)
                    t += from[size_t(std::min(h - 1, y * 2 + k / 2)) * w + size_t(std::min(w - 1, x * 2 + k % 2))];
                o[size_t(y) * nw + x] = static_cast<unsigned char>(t / 4);
            }
        levels.push_back(std::move(o));
        dt.push_back({levels.back().data(), UINT(nw), 0});
        w = nw;
        h = nh;
    }
    const CD3D11_TEXTURE2D_DESC td(DXGI_FORMAT_R8_UNORM, W, H, 1, UINT(dt.size()), D3D11_BIND_SHADER_RESOURCE,
        D3D11_USAGE_IMMUTABLE);
    P<ID3D11Texture2D> t;
    if (!right(dev->CreateTexture2D(&td, dt.data(), &t)) || !right(dev->CreateShaderResourceView(t.Get(), nullptr, &tex_)))
        return false;
    CD3D11_SAMPLER_DESC sd(D3D11_DEFAULT);
    sd.Filter = D3D11_FILTER_ANISOTROPIC;
    sd.MaxAnisotropy = 8;
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER;
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    auto& r = bd.RenderTarget[0];
    r.BlendEnable = TRUE;
    r.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    r.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    return ok_ = right(dev->CreateSamplerState(&sd, &sa_)) && right(dev->CreateDepthStencilState(&zd, &ds_))
        && right(dev->CreateBlendState(&bd, &bl_));
}

void Sign::draw(Renderer& v, const Camera& cam, float exposure, float time) {
    if (!ok_) return;
    ID3D11DeviceContext* x = v.ctx();
    float c[20]{};
    cameraMatrix(cam, v.aspect(), c);
    c[16] = boundary_;
    c[17] = std::max(exposure, .05f);
    c[18] = std::sin(time * .9f) * 9;  // it floats
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    x->Unmap(cb_.Get(), 0);
    const UINT step = 24, zero = 0;
    x->IASetInputLayout(il_.Get());
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->IASetVertexBuffers(0, 1, vb_.GetAddressOf(), &step, &zero);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps_.Get(), nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetShaderResources(0, 1, tex_.GetAddressOf());
    x->PSSetSamplers(0, 1, sa_.GetAddressOf());
    x->OMSetDepthStencilState(ds_.Get(), 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->Draw(vertices_, 0);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
    x->OMSetBlendState(nullptr, nullptr, ~0u);
}
