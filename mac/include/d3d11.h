// The helpers of Direct3D 11 that the headers of DXMT do not have.
#pragma once
#include_next <d3d11.h>
#include <windows.h>

struct CD3D11_VIEWPORT : D3D11_VIEWPORT {
    CD3D11_VIEWPORT() = default;
    CD3D11_VIEWPORT(FLOAT x, FLOAT y, FLOAT w, FLOAT h, FLOAT nearest = 0, FLOAT farthest = 1) : D3D11_VIEWPORT{x, y, w, h, nearest, farthest} {}
};

struct CD3D11_DEPTH_STENCIL_VIEW_DESC : D3D11_DEPTH_STENCIL_VIEW_DESC {
    CD3D11_DEPTH_STENCIL_VIEW_DESC() = default;
    explicit CD3D11_DEPTH_STENCIL_VIEW_DESC(D3D11_DSV_DIMENSION kind, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN, UINT mip = 0, UINT slice = 0,
        UINT slices = UINT(-1), UINT flags = 0) : D3D11_DEPTH_STENCIL_VIEW_DESC{} {
        Format = format;
        ViewDimension = kind;
        Flags = flags;
        switch (kind) {
        case D3D11_DSV_DIMENSION_TEXTURE1D: Texture1D = {mip}; break;
        case D3D11_DSV_DIMENSION_TEXTURE1DARRAY: Texture1DArray = {mip, slice, slices}; break;
        case D3D11_DSV_DIMENSION_TEXTURE2D: Texture2D = {mip}; break;
        case D3D11_DSV_DIMENSION_TEXTURE2DARRAY: Texture2DArray = {mip, slice, slices}; break;
        case D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY: Texture2DMSArray = {slice, slices}; break;
        default: break;
        }
    }
};

inline CD3D11_SHADER_RESOURCE_VIEW_DESC::CD3D11_SHADER_RESOURCE_VIEW_DESC(ID3D11Buffer*, DXGI_FORMAT format, UINT first, UINT count, UINT flags)
    : D3D11_SHADER_RESOURCE_VIEW_DESC{} {
    Format = format;
    ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
    BufferEx = {first, count, flags};
}
