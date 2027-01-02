// What is hidden behind the walls. The big triangles of the map are painted, by the processor, on a small depth image, and what is
// behind all of it does not need to be drawn. It is made for the camera of the frame itself: nothing appears late.
#pragma once
#include "engine/physics/collision.h"
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

// A box turned any way: the center and half of each side.
struct TurnedBox { Vec3 center, half[3]; };

class Occlusion {
public:
    // The solid triangles of one piece, three corners each, turned as the ones of the map: who sees the back
    // of one sees through it. Call it once for each piece, in order, even with nothing.
    void addPiece(const std::vector<Vec3>& corners);
    // boxes: of each piece. shown: 1 for the pieces inside the view, and it leaves 0 for the hidden ones. width: of the real image
    void hide(const float vp[16], const Vec3& eye, float width, const std::vector<TurnedBox>& boxes, std::vector<char>& shown);
    // Whether a box is out of the image, or behind the walls of the last hide()
    bool hides(const TurnedBox& box) const { return isHidden(box, width_); }
    size_t triangles() const { return triangles_; }
private:
    static constexpr int kWide = 256, kHigh = 144, kParts = 4;

    struct Corner { float x, y, w; };
    // Four triangles, to look at all of them at once. What is missing in the last one of a piece has an area below 0.
    struct Four { float corner[3][3][4], area[4]; };
    // Some triangles in a row in the model, which nearly always are close together. They go until where the next one starts.
    struct Bunch {
        Vec3 center;
        float largest;  // area of one triangle
        Vec3 half;
        uint32_t from;  // in fours
    };

    void paint(const Four& four, const Vec3& eye, float* image) const;
    static void fill(const float* x, const float* y, const float* z, int corners, float* image);
    bool isInView(const Bunch& bunch) const;
    bool isHidden(const TurnedBox& box, float width) const;
    Corner project(const Vec3& p, float one) const;

    std::vector<uint32_t> start_{0};  // of each piece, in bunches
    std::vector<float> largest_;  // of each piece: area of one triangle
    std::vector<Bunch> bunches_;
    std::vector<Four> fours_;
    size_t triangles_ = 0;
    std::vector<std::pair<uint32_t, uint32_t>> near_;  // some bunches in a row, of pieces that may be painted
    // nearest wall of each point: 1 near, 0 far. Each thread paints its own, and in the end the first one has all of them.
    std::array<std::vector<float>, kParts> depth_;
    float vp_[16]{}, width_ = 1;
};
