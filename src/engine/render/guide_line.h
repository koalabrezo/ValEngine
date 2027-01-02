#pragma once
#include "engine/render/renderer.h"

// A line painted on the floor, along a way. It exists in the world: walls, bots, hands and weapons are seen over it.
class GuideLine {
public:
    bool init(ID3D11Device* dev, std::string& error);
    void follow(const std::vector<Vec3>* way, const World& world);  // null: none. Reads the floor only when the way is another one
    void draw(Renderer& v, const Camera& cam, float exposure);  // after the world and the bots, before what the player holds
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    struct Vert {
        Vec3 at, side;
        float across, along;  // across: -1 or 1; along: cm from the start
    };
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11InputLayout> il_;
    P<ID3D11Buffer> vb_, cb_;
    P<ID3D11BlendState> bl_;
    P<ID3D11DepthStencilState> ds_;
    std::vector<Vec3> way_;
    std::vector<Vert> strip_;
    float length_ = 0;
    UINT room_ = 0;  // vertices that fit in vb_
    bool fresh_ = false, ok_ = false;
};
