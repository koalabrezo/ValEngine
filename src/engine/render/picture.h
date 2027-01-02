// Where the image goes inside the window: over all of it, or with its own shape between black bars.
#pragma once
#include <algorithm>
#include <cmath>

struct Picture {
    float x = 0, y = 0, w = 1, h = 1;  // in pixels of the window
};

inline Picture fitPicture(float windowW, float windowH, float screenW, float screenH, bool keepsShape) {
    windowW = std::max(windowW, 1.f);
    windowH = std::max(windowH, 1.f);
    if (!keepsShape || screenW < 1 || screenH < 1) return {0, 0, windowW, windowH};
    const float scale = std::min(windowW / screenW, windowH / screenH);
    // whole pixels: one that is half bar would blur the edge
    const float w = std::clamp(std::round(screenW * scale), 1.f, windowW), h = std::clamp(std::round(screenH * scale), 1.f, windowH);
    return {std::floor((windowW - w) / 2), std::floor((windowH - h) / 2), w, h};
}
