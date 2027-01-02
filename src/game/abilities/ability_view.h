// What is seen and heard of the abilities of the player: the hands and what they hold, the effects and the sounds. It plays the events of
// an AbilityKit by their names; what each one does comes from the file of the agent (tools/extractor/Weapons/Weapon.Abilities.cs).
#pragma once
#include "engine/audio/sound.h"
#include "engine/render/ball_paint.h"
#include "game/abilities/ability_beam.h"
#include "game/abilities/ability_kit.h"
#include "game/abilities/arms_locomotion.h"
#include "game/spike/spike_view.h"
#include "game/weapons/look_spring.h"
#include <filesystem>
#include <map>
#include <memory>

class AbilityView {
public:
    static constexpr const char* kVersion = "TRJ7";
    using Ear = SpikeView::Ear;
    using Frame = SpikeView::Frame;
    bool init(Renderer& v, const std::filesystem::path& file, std::string& error);
    bool isReady() const { return data_ != nullptr; }
    void forget();  // another agent

    // Once per frame. sound: null without any. alpha: between the last two steps
    void update(AbilityKit& kit, Sound* sound, const Ear& ear, float alpha);
    void quiet(Sound* sound);  // stops what goes on, and forgets what was happening
    // way: where its effect in the world faces; none: as the world is
    void play(const std::string& event, Sound* sound, const Ear& ear, int id = 0, const Vec3& at = {}, float strength = 1,
        const Vec3& way = {});
    void flies(int which, const Vec3& to, bool sticks);  // what was held goes there, and stays when it hits a wall
    // The beam that is on (AbilityBeam): how far it reaches along the view, 0 with none; and where it meets something now, which
    // whoever knows the world gives every frame.
    float beamReach() const;
    void beamEnd(const Vec3& at);

    // What the agent says of its abilities, and how the game lets it be heard.
    struct Line {
        std::shared_ptr<SoundEvent> sound;
        int priority = 0;
        float delay = 0, patience = 0;  // seconds: before it, and waiting for the mouth to be free
    };
    std::vector<Line> said;  // whoever reads them empties the list

    // what flies in the world and its walls: first, before the glass of the map
    void drawSolid(Renderer& v, const Frame& f, const AbilityKit& kit);
    void draw(Renderer& v, const Frame& f, const AbilityKit& kit, const Vec3& feet);  // the rest of what is in the world
    // How the player moves: the share of the speed (pace), the speed itself (cm/s), walking slowly, crouched and on the ground.
    struct Steps {
        float pace = 0, speed = 0;
        bool slowly = false, crouched = false, onGround = true;
    };
    void drawHands(Renderer& v, const Frame& f, const Hands& hands, const AbilityKit& kit, const Steps& steps);
    // On the eyes of the player, over the hands: the effects on the camera and the meshes in front of it that the rules show
    // (AbilitySight).
    void drawOver(Renderer& v, const Frame& f, const AbilityKit& kit);
    void post(Renderer& v, const AbilityKit& kit) const;  // after Renderer::close: the post process materials the rules show
    std::string list() const;  // for the tests: what is playing
private:
    struct Clip;
    struct Data;
    const Clip* clip(const std::string& name) const;
    void start(const Clip* c);
    void effect(const std::string& name, int id, const Vec3& at, const Vec3& way, float size = 1);
    void shape(const AbilityKit& kit, Sound& sound);
    void turnOff(const std::string& name, int id);
    void frame(Renderer& v, const Frame& f, const Camera& lens, float fov);
    void drawFlights(ID3D11DeviceContext* x, bool translucent);
    void drawWalls(Renderer& v, const AbilityKit& kit);
    void drawScreens(Renderer& v, const Frame& f, const AbilityKit& kit);
    bool fog(Renderer& v, const Frame& f, const AbilityKit& kit);
    void beam(Renderer& v, const Frame& f, const AbilityKit& kit);
    void beamAir(bool air);
    std::shared_ptr<Data> data_;
    Painter pi_;
    Particles world_, mine_, held_;
    HandsPose handsPose_;
    std::unique_ptr<BallPaint> fog_;
    const Clip *now_ = nullptr, *next_ = nullptr;
    float t_ = 0;
    // What the hands do besides: how the player moves and how the camera turns.
    enum Going { Still, Jumping, Landing, Walking, Running, Ways };
    struct Sway {
        LookSpring springs[2];
        float weight[2][2][4]{};  // of each pose, on the arms and on what they hold
        float looked[2]{};
        float still = 0, steps = 0, inAir = 0, sinceGround = 99, air = 0, moves = 0, slow = 0;
        bool off = false;  // the ground
        int way = Still;
        float ways[Ways]{1}, waysFrom[Ways]{1}, sinceWay = 99;  // of what is held
    } sway_;
    bool drawn_ = false, newSway_ = true;
    float pace_ = 0;
    arms_locomotion::Layer layer_;  // of the kits with armsLocomotion
    float movementAlpha_ = 0;       // what we give it for the game's MovementAdditiveAlpha
    const char* holding(const AbilityKit& kit) const;  // the first word of the clips of what is in the hands
    void moves(const Frame& f, const AbilityKit& kit, const Steps& steps);
    void besides(const AbilityKit& kit, std::vector<Bone>& arms, std::vector<Bone>& things) const;
    std::vector<Bone> armsFrom_, arms_, heldFrom_, heldPose_;  // from: what they were when the clip began
    std::vector<Matrix> places_;  // of each thing that is held, in the world
    int shown_ = 0;  // the last one thrown
    Vec3 left_;      // from where, seen from the eye
    struct Flight { int which; Vec3 from, to; float t = 0; bool launched = false, sticks = false; };
    std::vector<Flight> flights_;
    struct Sounding { int sound, id; Vec3 at; };
    std::vector<Sounding> sounding_;  // what goes on in the world
    struct Standing { Model model; bool seen = false; };
    std::map<std::pair<int, int>, Standing> walls_;  // the mesh of each wall, by its id and part
    std::vector<Matrix> posed_;  // the bones of the arms in the last image, in front of the camera of the hands
    Matrix body_{};
    // The beam: whether it is on and in the air; where it ends; where it leaves from, its lock and its bone, seen where they show on
    // the screen in the last image; and how many hits it left.
    int beam_ = -1;
    bool beamAir_ = false, beamEnds_ = false, beamPlaced_ = false;
    Vec3 beamEnd_, beamStart_, beamLock_;
    Matrix beamRoot_{};
    BeamGate beamGate_;
    int beamHits_ = 0;
};
