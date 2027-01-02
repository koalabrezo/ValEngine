// Skeletal animation clips (.viana, .json, .txt) with up to 66 body and finger bones for mods.
#pragma once
#include "engine/render/skeleton.h"
#include <array>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

struct AnimClip {
    enum class Mode { ValDelta, BinaryDelta, BinaryAbs };
    Mode mode = Mode::ValDelta;
    float fps = 30.f;
    int frames = 0;
    int introFrame = 0;
    bool loops = true;
    std::vector<Vec3> rootPos;                // ValEngine cm (+X fwd, +Y right, +Z up)
    std::vector<std::array<Quat, 66>> quats;  // normalized unit quaternions

    // Cached per-body (0/1) ground & horizontal center calibration computed on first use.
    mutable bool calibrated[2]{false, false};
    mutable float floorShift[2]{0.f, 0.f};
    mutable Vec3 centerOffset[2]{};
};

// Maps a ValEngine bone name (body or finger) to its slot index (0..65), or -1 if unknown.
int animBoneSlot(std::string_view name);

// Reads and validates a .viana, .json, or .txt animation file from a mod folder. Returns null on error.
std::shared_ptr<AnimClip> readAnim(const std::filesystem::path& file);
