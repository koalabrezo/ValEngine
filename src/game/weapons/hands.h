// First person arms of an agent: only the look. The weapon file's arms give the bones, the animations and the place of the weapon;
// these copy them by name, as the agents of the game copy the hidden body they all share.
#pragma once
#include "engine/render/model.h"
#include "game/weapons/effects.h"
#include <filesystem>
#include <memory>

// What moves by itself on the arms, whatever the weapon is doing. A bone is -1 when this model does not have it.
struct OwnMoves {
    struct Still { int bone; Bone at; };                               // held in another place than the model's
    struct Idle { float duration; int bone; std::vector<Bone> added; };  // repeated for good, added to the pose
    struct Loose {
        int bone;
        bool hangs;  // false: trails the movement, as the loose parts of the weapons
        std::array<float, 14> n;
    };
    struct Driven { int bone, source; float times; };  // turns around Z as much as the source left its place
    std::vector<Still> still;
    std::vector<Idle> idle;
    std::vector<Loose> loose;
    std::vector<Driven> driven;
};

// What drawing a gun of an ability does to a material of the arms: its numbers, frame after frame. The last frame stays while the
// gun is held.
struct LitBy {
    std::string gun;
    int mat;
    float step;
    size_t frames, numbers;
    std::vector<float> n;
};

// Model of an agent with its materials: the arms here, the whole body in game/bots/agent_pool.h.
struct Hands {
    OwnMoves own;
    std::vector<LitBy> litBy;
    WeaponEffects fx;
    Model model;
    std::vector<MaterialCpu> mat;
    std::vector<P<ID3D11ShaderResourceView>> tex;
    mutable std::vector<Paint> pin;  // light() changes the numbers of the moment

    // gun: the one held; t: since it began to be drawn, or after the end once it is ready
    void light(ID3D11DeviceContext* x, const std::string& gun, float t) const;
};

struct Agent { std::string name, file; };

inline constexpr const char* kHandsVersion = "TRH4";
std::vector<Agent> loadAgents(const std::filesystem::path& folder);
std::filesystem::path handsFile(const std::filesystem::path& folder, const std::string& file);
FileReader openLook(const std::filesystem::path& file, const char* version);  // throws, as the two below
void readLook(FileReader& l, ID3D11Device* d, Hands& r);
std::shared_ptr<const Hands> readHands(ID3D11Device* d, const std::filesystem::path& file);  // throws when it cannot be read

// Places the bones of the hands from the ones of the arms, both in arms space. A bone only the agent has goes with the one above it,
// plus what moves by itself.
class HandsPose {
public:
    // world: from arms space to the map; dt: since the last call, 0 keeps everything as it was
    const std::vector<Matrix>& of(const Hands& hands, const Model& arms, const std::vector<Matrix>& posed, const Matrix& world, float dt);
    const std::vector<Matrix>& now() const { return bones_; }
    bool holds(const Hands* hands) const { return hands_ == hands; }  // now() is of these hands
private:
    struct Swing {
        Quat turn;       // hanging: where it points, in arms space
        Vec3 speed;      // and how fast it turns, in radians per second
        Vec3 at, going;  // the bone that holds it, and its speed
        Vec3 tip, before;
        bool isNew = true;
    };
    void trail(const OwnMoves::Loose& l, Swing& s, Matrix& bone, const Matrix& walks, float dt) const;
    void hang(const OwnMoves::Loose& l, Swing& s, Matrix& bone, const Matrix& world, float dt) const;
    std::vector<Swing> swings_;
    std::vector<Bone> local_;
    Matrix previous_{};
    float time_ = 0;
    const void *hands_ = nullptr, *arms_ = nullptr;
    std::vector<int> from_;
    std::vector<Matrix> bones_;
};