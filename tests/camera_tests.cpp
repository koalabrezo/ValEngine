// The block of the camera that the programs of the game read: the ways from the world to the screen have to agree.
#include "engine/render/paint.h"
#include <cmath>
#include <cstdio>
static int failures = 0;

static void verifies(const char* name, float v, float expected) {
    const bool ok = std::abs(v - expected) < .001f;  // what is not a number is never close
    std::printf("%s %-52s %.4f (expected %.4f)\n", ok ? "ok   " : "FAIL", name, v, expected);
    failures += !ok;
}

int main() {
    PaintFrame q;
    q.cam.eye = {787, -9212, 429};
    q.cam.yaw = 2.4f;
    q.cam.tilt = -.3f;
    q.aspect = 16.f / 9;
    float v[256][4]{};
    paintCamera(q, v);
    const float cy = std::cos(q.cam.yaw), sy = std::sin(q.cam.yaw), cp = std::cos(q.cam.tilt), sp = std::sin(q.cam.tilt);
    const Vec3 ahead{cy * cp, sy * cp, sp}, right{-sy, cy, 0};
    const auto to = [&](int first, const Vec3& p, int k) { return p.x * v[first][k] + p.y * v[first + 1][k] + p.z * v[first + 2][k] + v[first + 3][k]; };
    const Vec3 fromEye = ahead * 50 + right * 12 + Vec3{0, 0, 7}, inWorld = q.cam.eye + fromEye;
    // 0: from the camera; 20: from the world
    for (int k = 0; k < 4; k++) verifies("the same point by both ways", to(20, inWorld, k) / 50, to(0, fromEye, k) / 50);
    verifies("straight ahead, across the screen", to(20, q.cam.eye + ahead * 100, 0) / to(20, q.cam.eye + ahead * 100, 3), 0);
    verifies("straight ahead, up the screen", to(20, q.cam.eye + ahead * 100, 1) / to(20, q.cam.eye + ahead * 100, 3), 0);
    // A quarter turn leaves the center fixed and puts world up on screen right.
    q.cam = {};
    q.cam.roll = 1.570796327f;
    paintCamera(q, v);
    float projection[16];
    cameraMatrix(q.cam, q.aspect, projection);
    verifies("roll keeps forward centered", to(20, {100, 0, 0}, 0), 0);
    verifies("world up becomes screen right", to(20, {100, 0, 1}, 0), 1 / std::tan(q.cam.fovH * .00872664626f));
    verifies("world right points down", to(20, {100, 1, 0}, 1), -1 / (std::tan(q.cam.fovH * .00872664626f) * 9 / 16));
    for (int k = 0; k < 4; k++)
        for (int j = 0; j < 4; j++) verifies("scene and material agree on roll", projection[4 * k + j], v[20 + j][k]);
    std::printf("%d failures\n", failures);
    return failures != 0;
}
