#include "engine/render/texture_filter.h"
#include <utility>

HRESULT GameSamplers::filter(ID3D11Device* d, int level) {
    if (level == level_) return S_OK;
    decltype(all_) fresh;
    for (size_t k = 0; k < fresh.size(); k++) {
        CD3D11_SAMPLER_DESC a(D3D11_DEFAULT);
        if (k & 4) a.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        else if (level > 1) {
            a.Filter = D3D11_FILTER_ANISOTROPIC;
            a.MaxAnisotropy = UINT(level);
        }
        a.AddressU = k & 1 ? D3D11_TEXTURE_ADDRESS_CLAMP : k & 8 ? D3D11_TEXTURE_ADDRESS_MIRROR : D3D11_TEXTURE_ADDRESS_WRAP;
        a.AddressV = k & 2 ? D3D11_TEXTURE_ADDRESS_CLAMP : k & 16 ? D3D11_TEXTURE_ADDRESS_MIRROR : D3D11_TEXTURE_ADDRESS_WRAP;
        a.AddressW = a.AddressU;
        if (const HRESULT hr = d->CreateSamplerState(&a, &fresh[k]); FAILED(hr)) return hr;
    }
    all_ = std::move(fresh);
    level_ = level;
    return S_OK;
}
