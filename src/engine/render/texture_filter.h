// How the textures of the game are read: by whatever draws a material of the game.
#pragma once
#include <array>
#include <d3d11.h>
#include <wrl/client.h>

// Anisotropic even on Low: the menu of VALORANT has this apart from the quality of the textures. Without it, a surface seen at an angle
// reads a small mip, where the neighboring pieces of the texture run into each other: dark grooves turn wide and pale. Checked against a
// picture of the game: each level comes closer to it, up to 16, which is the standard here.
// One set for everything that is drawn, so that the level can change with the game open. Only the thread of the window touches it: what
// is loaded in the others asks for a sampler when it is drawn.
class GameSamplers {
public:
    // The bits of PaintCpu::Texture::attaches: 1 and 2 clamp in x and y, 4 no blending, 8 and 16 mirror. 0: the texture repeats.
    static ID3D11SamplerState* of(int attaches) { return all_[size_t(attaches)].Get(); }
    static HRESULT filter(ID3D11Device* d, int level);  // level: 1 to 16; 1 is only trilinear. When it fails, what there was stays
private:
    static inline std::array<Microsoft::WRL::ComPtr<ID3D11SamplerState>, 32> all_;
    static inline int level_ = 0;
};
