// Two flat 16:9 screens in the world, facing -x. The canvas is a normal 2D image drawn every frame, see-through where nothing was
// drawn. The image, such as a video, goes farther away: what is in front hides it and its edges fade into what is behind.
#pragma once
#include "engine/render/renderer.h"

class Screen {
public:
    static constexpr UINT kWidth = 2560, kHeight = 1440;
    struct Place {
        Vec3 center;
        float width = 0;
    };
    bool init(ID3D11Device* dev, const Place& canvas, const Place& image, std::string& error);
    void openCanvas(ID3D11DeviceContext* ctx);  // clears and binds the canvas
    void closeCanvas(ID3D11DeviceContext* ctx);
    // cut: part of the image left out at each side, from 0 to 1; dim: 0 (full brightness) to 0.95 (osu! Background Dim)
    void drawImage(Renderer& v, const Camera& cam, float exposure, ID3D11ShaderResourceView* image, float cutX, float cutY, float dim = 0) {
        draw(v, cam, exposure, image, cutX, cutY, true, dim);
    }
    void drawCanvas(Renderer& v, const Camera& cam, float exposure) { draw(v, cam, exposure, reads_.Get(), 0, 0, false, 0); }
private:
    void draw(Renderer& v, const Camera& cam, float exposure, ID3D11ShaderResourceView* image, float cutX, float cutY, bool opaque, float dim);
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11Buffer> cb_;
    P<ID3D11Texture2D> canvas_;
    P<ID3D11RenderTargetView> target_;
    P<ID3D11ShaderResourceView> reads_;
    P<ID3D11SamplerState> sa_;
    P<ID3D11DepthStencilState> ds_, dsImage_;
    P<ID3D11BlendState> blend_;
    Place canvasPlace_, imagePlace_;
    bool ok_ = false;
};
