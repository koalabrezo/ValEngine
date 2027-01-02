// Paints whatever is already drawn inside a ball, by its place in the world: how the explosion of the spike darkens what it reaches.
// The game does it with materials that read the image, X_Bomb_Decal and X_Bomb_domeglow; this has the same formula.
#pragma once
#include "engine/render/renderer.h"
#include <vector>

class BallPaint {
public:
    explicit BallPaint(ID3D11Device* device);  // throws when Direct3D refuses it
    struct Ball {
        Vec3 center;
        float radius = 0;
        float edge = 1;  // how sharp it is
        float color[4]{};
        float always = 0;  // of the color, whatever the place; with a negative edge it paints what is outside instead
    };
    void draw(Renderer& v, const Camera& cam, const Ball& ball);
    void opaqueSphere(Renderer& v,const Camera& cam,Vec3 center,float radius,const Vec3& color);
    void tripWire(Renderer&,const Camera&,Vec3,Vec3,float,bool,bool invalid=false,bool source=false,float radius=0);
    void cablePanel(Renderer&,const Camera&,Vec3,Vec3,float,float,float,ID3D11ShaderResourceView* const*);
    void cableOrbGlow(Renderer&,const Camera&,Vec3,bool,float);
    void cableRope(Renderer&,const Camera&,Vec3,Vec3,float,bool,ID3D11ShaderResourceView* const*);
    void yoruRadialBlur(Renderer&,const Camera&,float);
    void gekkoSight(Renderer&,const Camera&,float progress);
    void omenShade(Renderer&,const Camera&,float radius,float fadeFog,float normalScene);
    void riftDivide(Renderer&,const Camera&,Vec3,Vec3,float,float,bool,ID3D11ShaderResourceView* const*);
    void riftSky(Renderer&,const Camera&,float,ID3D11ShaderResourceView* const*);
    void riftNova(Renderer&,const Camera&,Vec3,float,ID3D11ShaderResourceView* const*);
    void sargeOrbital(Renderer&,const Camera&,Vec3,float,float,float,ID3D11ShaderResourceView* const*);
    void groundRing(Renderer&,const Camera&,Vec3,float,const Vec3&,float);
    void breachTargetBar(Renderer&,const Camera&,Vec3,Vec3,float);
    void neonRelayDecal(Renderer&,const Camera&,Vec3,float,float,ID3D11ShaderResourceView* const*);
    void miksCone(Renderer&,const Camera&,Vec3,Vec3,int,float,float,ID3D11ShaderResourceView* const*);
    struct PatchCell{Vec3 pos;float alpha;};
    void patch(Renderer&,const Camera&,const std::vector<PatchCell>&,ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,float,int);

    // What hides everything far from the eye: Nearsight_Dome_Fade and, where it ends, Nearsight_Occluder. What is drawn later does not
    // show beyond the end either.
    struct Sight {
        float from = 0, fades = 1, ends = 0;  // from where it begins, in how much it covers all, and where nothing else is drawn
        float turns = 1;  // from the first color to the second
        float color[3]{}, deep[3]{};
    };
    void draw(Renderer& v, const Camera& cam, const Sight& sight);
private:
    void paint(Renderer& v, const Camera& cam, const float (&what)[12], ID3D11PixelShader* ps, ID3D11DepthStencilState* ds,const float* extra=nullptr,size_t extraCount=0,ID3D11ShaderResourceView* const* textures=nullptr,size_t textureCount=3);
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_, psSight_, psSphere_,psPatch_,psWire_,psRing_,psBreachTarget_,psMiksCone_,psNeonRelayDecal_,psCablePanel_,psCableOrbGlow_,psCableRope_,psYoruRadialBlur_,psGekkoSight_,psOmenShade_,psRiftDivide_,psRiftSky_,psRiftNova_,psSargeOrbital_;
    P<ID3D11SamplerState> patchSampler_;
    P<ID3D11Buffer> cb_;
    P<ID3D11DepthStencilState> ds_, dsSight_;
    P<ID3D11RasterizerState> rs_;
    P<ID3D11BlendState> bl_;
};
