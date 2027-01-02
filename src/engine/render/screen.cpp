#include "engine/render/screen.h"
#include "engine/render/screen_shader.h"
#include "engine/render/shader.h"
#include <algorithm>
#include <cstring>
#include <d3dcompiler.h>

bool Screen::init(ID3D11Device* dev, const Place& canvas, const Place& image, std::string& error) {
    canvasPlace_ = canvas;
    imagePlace_ = image;
    P<ID3DBlob> v, p, e;
    const auto right = [&](HRESULT hr) {
        if (FAILED(hr)) error = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused a resource of the screen";
        return SUCCEEDED(hr);
    };
    if (!right(compileShader(kShader, sizeof kShader - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &v, &e)) || !right(compileShader(kShader, sizeof kShader - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &p, &e)))
        return false;
    e.Reset();
    const CD3D11_BUFFER_DESC bc(128, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    const CD3D11_TEXTURE2D_DESC td(DXGI_FORMAT_R8G8B8A8_UNORM, kWidth, kHeight, 1, 0, D3D11_BIND_RENDER_TARGET
        | D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0, 1, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS);
    const CD3D11_RENDER_TARGET_VIEW_DESC rd(D3D11_RTV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R8G8B8A8_UNORM);
    CD3D11_SAMPLER_DESC sd(D3D11_DEFAULT);
    sd.Filter = D3D11_FILTER_ANISOTROPIC;
    sd.MaxAnisotropy = 8;
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER;
    zd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    auto over = zd;
    over.DepthEnable = FALSE;  // the canvas is never hidden
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].DestBlend = bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    return ok_ = right(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs_))
        && right(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps_))
        && right(dev->CreateBuffer(&bc, nullptr, &cb_)) && right(dev->CreateTexture2D(&td, nullptr, &canvas_))
        && right(dev->CreateRenderTargetView(canvas_.Get(), &rd, &target_))
        && right(dev->CreateShaderResourceView(canvas_.Get(), nullptr, &reads_)) && right(dev->CreateSamplerState(&sd, &sa_))
        && right(dev->CreateDepthStencilState(&over, &ds_)) && right(dev->CreateDepthStencilState(&zd, &dsImage_))
        && right(dev->CreateBlendState(&bd, &blend_));
}

void Screen::openCanvas(ID3D11DeviceContext* ctx) {
    if (!ok_) return;
    const float nothing[4]{};
    ctx->ClearRenderTargetView(target_.Get(), nothing);
    ctx->OMSetRenderTargets(1, target_.GetAddressOf(), nullptr);
}

void Screen::closeCanvas(ID3D11DeviceContext* ctx) {
    if (!ok_) return;
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ctx->GenerateMips(reads_.Get());
}

void Screen::draw(Renderer& v, const Camera& cam, float exposure, ID3D11ShaderResourceView* image, float cutX, float cutY, bool opaque, float dim) {
    if (!ok_ || !image) return;
    ID3D11DeviceContext* x = v.ctx();
    const auto& [center, width] = opaque ? imagePlace_ : canvasPlace_;
    const float height = width * float(kHeight) / float(kWidth);
    float c[32]{};
    cameraMatrix(cam, v.aspect(), c);
    // seen from the front, +y is to the right
    c[16] = center.x;
    c[17] = center.y - width / 2;
    c[18] = center.z + height / 2;
    c[21] = width;
    c[26] = -height;
    c[28] = std::max(exposure, .05f);
    c[29] = opaque ? std::clamp(1.f - dim, .02f, 1.f) : 0.f;
    c[30] = cutX;
    c[31] = cutY;
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, c, sizeof c);
    x->Unmap(cb_.Get(), 0);
    x->IASetInputLayout(nullptr);
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps_.Get(), nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetShaderResources(0, 1, &image);
    x->PSSetSamplers(0, 1, sa_.GetAddressOf());
    x->OMSetDepthStencilState((opaque ? dsImage_ : ds_).Get(), 0);
    x->OMSetBlendState(blend_.Get(), nullptr, ~0u);
    x->Draw(4, 0);
    ID3D11ShaderResourceView* nothing = nullptr;
    x->PSSetShaderResources(0, 1, &nothing);
}
