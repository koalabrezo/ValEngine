// Skinned model read from the game and its drawing: used by the weapon in hand and by the bots.
#pragma once
#include "engine/render/skeleton.h"
#include "engine/core/file_reader.h"
#include "engine/render/paint.h"
#include "engine/audio/sound.h"
#include "engine/render/renderer.h"
#include <array>

template <class T> using P = Microsoft::WRL::ComPtr<T>;

struct Model {
    std::vector<std::string> names;
    std::vector<int> parents;
    std::vector<Bone> base;
    std::vector<Matrix> inverse;
    std::vector<SectionCpu> sections;
    P<ID3D11Buffer> vb, vb2, ib;
    P<ID3D11ShaderResourceView> search[3];
    Vec3 smallest, largest;
    std::vector<std::pair<Vec3, Vec3>> boxes;  // of the vertices each bone moves most, in the place of the model; empty when reversed
    int bone(const char* n) const;
};

struct ModelFrame { float vp[16], eye[4], sun[4], light[4], mark[128][4]; };

Model readModel(FileReader& l, ID3D11Device* d, size_t materials);
// A boneless model made while playing, drawn with the programs of the game for static meshes. uv: the four sets they read.
struct MeshVertex {
    Vec3 pos, normal, tangent;
    float uv[4][2]{};
};
Model bonelessModel(ID3D11Device* d, const std::vector<MeshVertex>& v, const std::vector<uint32_t>& indices,
    const std::vector<SectionCpu>& sections);
SoundEvent readEvent(FileReader& l);
std::vector<SoundEvent> readEvents(FileReader& l);
std::vector<P<ID3D11ShaderResourceView>> createTextures(ID3D11Device* d, const std::vector<TextureCpu>& ts);
P<ID3DBlob> compileModel(const char* function, const char* target);

struct Painter {
    void init(ID3D11Device* d);
    void climb(ID3D11DeviceContext* x, ID3D11Buffer* b, const void* p, size_t n) const;
    void bind(ID3D11DeviceContext* x) const;  // common constants and states
    void models(ID3D11DeviceContext* x) const;  // prepares to call draw
    // paints: the game's; without them, ours. priority: only the transparent parts that have it
    void draw(ID3D11DeviceContext* x, const Model& m, const BoneMatrices& bones, const std::vector<MaterialCpu>& mat,
        const std::vector<P<ID3D11ShaderResourceView>>& tex, const std::vector<Paint>& pin, const Matrix& root, bool translucent,
        const std::vector<int>* swap = nullptr, const int* priority = nullptr);
    // The priorities of the transparent parts of the model; true when one of them bends what is behind it.
    static void priorities(const Model& m, const std::vector<MaterialCpu>& mat, const std::vector<Paint>& pin,
        const std::vector<int>* swap, std::map<int, bool>& out);
    // Enemy highlight: glow on the edge of the body itself, added over what was already drawn. Uses mark[0] (color, strength) and
    // mark[1] (width, long range boost, feet height).
    void highlight(ID3D11DeviceContext* x, const Model& m, const BoneMatrices& bones,
        const std::vector<MaterialCpu>& mat) const;
    Paints originals;
    P<ID3D11VertexShader> vsR;
    P<ID3D11PixelShader> psR;
    P<ID3D11BlendState> blR;
    P<ID3D11DepthStencilState> dsR;
    P<ID3D11VertexShader> vs;
    P<ID3D11PixelShader> ps;
    P<ID3D11InputLayout> il;
    P<ID3D11Buffer> cb, co, cm;
    P<ID3D11SamplerState> sa;
    P<ID3D11DepthStencilState> ds;
    P<ID3D11RasterizerState> rs;
};
