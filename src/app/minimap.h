// The minimap, as in VALORANT: the floor of the map, the player and what they see, the enemies in sight and where each one was seen last.
#pragma once
#include "app/game_hud/hud_art.h"
#include "engine/physics/collision.h"
#include "game/bots/bots.h"
#include "game/maps/floor_picture.h"
#include "game/settings/settings.h"
#include <future>
#include <optional>
#include <vector>

class Minimap {
public:
    static constexpr float kStays = 5;  // seconds the last place of an enemy stays after losing it, the last one fading
    void open(ID3D11Device* device, const std::string& map, std::shared_future<std::shared_ptr<const Ways>> ways);
    void close();
    void forget() { marks_.clear(); }  // another round
    struct Frame {
        Vec3 feet, eye;
        float yaw = 0, fov = 103;  // radians; degrees, from side to side
        bool alive = true, loud = false;  // loud: its steps are heard
        float dt = 0;
        std::optional<Vec3> spike;  // planted
    };
    void watch(const World& world, const std::vector<Bot>& enemies, const Frame& f);  // who is seen now
    void draw(HudArt& art, const World& world, const Settings& s, const Frame& f);
private:
    struct Mark {
        enum { Hidden, InSight, Last, Dead } state = Hidden;
        Vec3 at;
        float yaw = 0, since = 0;
    };
    bool ready();
    ID3D11Device* device_ = nullptr;
    std::string map_;
    std::future<FloorPicture> baking_;
    FloorPicture floor_;  // without its pixels
    HudImage image_;
    std::vector<Mark> marks_;  // by place in the list of the bots
};
