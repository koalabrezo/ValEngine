// osu! visual renderer, WIC .png/.jpg image loader, and native .osk skin support (WhiteCat / mrekk / any osu! skin).
#pragma once
#include "app/rhythm/rhythm_view.h"
#include "engine/audio/sound.h"
#include "game/rhythm/beatmap.h"
#include "game/rhythm/rhythm_game.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

struct LoadedTexture {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    int width = 0, height = 0;
    float aspect() const { return height > 0 ? float(width) / float(height) : 16.f / 9.f; }
    bool valid() const { return view != nullptr && width > 0 && height > 0; }
};

// Loads any .png, .jpg, .jpeg, or .bmp into a D3D11 RGBA shader resource view using Windows Imaging Component (WIC).
// Rejects 1x1/fully-transparent placeholder PNGs; when trimTransparent is true, crops empty transparent margins.
LoadedTexture loadImageTexture(ID3D11Device* device, const std::filesystem::path& file, bool trimTransparent = false);

class OsuSkin {
public:
    void init(ID3D11Device* device, const std::filesystem::path& skinsRoot);
    void refreshList();
    // Imports an .osk archive into skinsRoot/<skin_name>/ and selects it.
    bool importOsk(const std::filesystem::path& oskPath, std::string& message);

    const std::vector<std::string>& names() const { return names_; }  // index 0 is always "osu! Default"
    int current() const { return current_; }
    void select(int index);
    const std::filesystem::path& root() const { return root_; }

    // Plays the skin's custom hitsound if available. Returns true if played, false to fall back to ValEngine hit sounds.
    bool playHitSound(Sound& sound, Judgement judgement, float volume);

    // Draws follow points, combo-colored osu! circles (or .osk sprites), combo numbers, approach rings, hold arcs, and judgements.
    void drawPlayfield(ImDrawList* dl, const VideoArea& area, const Beatmap& map, const RhythmGame& game, double time, float dim) const;

private:
    void clearTextures();
    void loadSkinFolder(const std::filesystem::path& dir);

    ID3D11Device* dev_ = nullptr;
    std::filesystem::path root_;
    std::vector<std::string> names_;
    std::vector<std::filesystem::path> folders_;
    int current_ = 0;

    std::vector<std::array<unsigned char, 3>> combos_;  // RGB combo colors from skin.ini or vibrant defaults
    LoadedTexture hitCircle_, hitOverlay_, approachCircle_, followPoint_;
    LoadedTexture hit300_, hit100_, hitMiss_;
    std::array<LoadedTexture, 10> digits_;

    bool hasHitNormal_ = false, hasHitClap_ = false, hasComboBreak_ = false;
    SoundEvent hitNormal_, hitClap_, comboBreak_;
};
