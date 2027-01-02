// The abilities of another person in a room: it decides nothing, only keeps what they did, as its news arrive.
#pragma once
#include "game/abilities/ability_kit.h"

class EchoKit : public AbilityKit {
public:
    static bool travels(const std::string& event);  // the others see or hear it
    // late: seconds since it happened, so that a smoke vanishes for everybody at once
    void hear(const AbilityEvent& e, float late);
    void flies(int id, const Vec3& pos, const Vec3& vel, float late);
    void pass(float dt);  // once per frame

    const char* file() const override { return ""; }
    void refill() override {}
    void drop() override {}
    void push(Command&, const Player&, const World&, float) const override {}
    void step(const AbilityInput&, const Player&, const World&, float) override {}
    void killed(bool) override {}
    bool takesHands() const override { return false; }
    bool blocksWeapons() const override { return false; }
};
