// A training mode: many short fights on one map, each with its own start, view and bots. It is written by tools/openaim/convert.mjs out of
// the modes of Open aim, and read from a .drill file whose first line is "fights 1". One thing per line, as in DrillPlan:
//   title, map, side attack|defense, order sequence|shuffle, first, spacing, swing <least> <most>, freeze, learn, reach <cm>
//   fight <gap> <x y z> <yaw> <group>   followed by: name, trail <x y z>..., and its bots
//   bot <held> <from> <until> <chance> <after> <delay least> <most> <times> <again least> <most> <with> <weapon factor>
//   way <x y z> <wait> [<x y z> <wait>]...   one of the ways of the last bot; a single point is a place it holds
// Lengths in cm, times in seconds, angles in radians.
#pragma once
#include "engine/physics/collision.h"
#include <filesystem>
#include <string>
#include <vector>

struct FightStep {
    Vec3 at;
    float wait = 0;  // seconds it stands there before it goes on
};

struct FightBot {
    bool held = false;  // there from the moment the fight starts
    float from = 0, until = 0;  // seconds into the fight when it comes, drawn between the two
    float chance = 1;
    int after = -1;  // comes only once that bot of the same fight is dead
    float delayLeast = 0, delayMost = 0;  // and so many seconds later
    int times = 1;  // it comes again after dying
    float againLeast = 0, againMost = 0;
    int with = -1;  // stands next to that one: never in the same place
    float hurry = 0;  // times the speed with the knife out; 0: the one of its weapon
    std::vector<std::vector<FightStep>> ways;  // a different one each time
};

struct Fight {
    std::string name;
    float gap = 0;  // seconds from the last kill of the fight before to this one
    Vec3 start;
    float yaw = 0;
    int group = 0;  // those with the same one come together, in order
    std::vector<Vec3> trail;
    std::vector<FightBot> bots;
};

// Of what can be chosen to train: the groups with the same name are one.
struct FightChoice {
    std::string name;
    int groups = 0, waves = 0, bots = 0;  // waves, bots: of the group that has most
    bool varies = false;  // not all the bots come every time
};

struct FightPlan {
    static constexpr int kMostAtOnce = 10;
    std::string title, map;
    bool defense = false, shuffle = false, freeze = false, learn = false;
    float first = 0, spacing = 0;  // seconds: before the first bot of a fight, and the least between two of them
    float swingLeast = 0, swingMost = 0;
    float reach = 0;  // cm; over 0 the bots do not shoot: one that gets this close kills
    std::vector<Fight> fights;
    size_t firstOf(size_t fight) const;  // the first one of its group, which gives it its name
    const std::string& choiceOf(size_t fight) const { return fights[firstOf(fight)].name; }
    std::vector<FightChoice> choices() const;  // in the order of the file
    bool settle();  // false: nothing to play
};

bool isFightPlan(const std::filesystem::path& file);
bool loadFights(FightPlan& plan, const std::filesystem::path& file);
