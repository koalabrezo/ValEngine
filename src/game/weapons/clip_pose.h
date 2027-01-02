// Clips on the bones of a model, and where the eye is.
#pragma once
#include "game/bots/bot_renderer.h"
#include <algorithm>
#include <cmath>

// What is added turns each bone in the space of the model (additive 1), as nearly all the files do, or in its own (2).
inline void play(const Model& m, const BotClip& c, float t, bool repeats, float weight, std::vector<Bone>& pose) {
    if (c.frames[0].empty() || weight <= 0) return;
    const auto& q = c.frames[0];
    const float d = std::max(c.dur, 1e-3f), at = (repeats ? std::fmod(t, d) : std::clamp(t, 0.f, d)) / d * float(q.size() - 1);
    const size_t i = std::min(size_t(at), q.size() - 1), f = std::min(i + 1, q.size() - 1);
    const auto now = [&](size_t o) { return mix(q[i][o], q[f][o], at - float(i)); };
    if (c.additive != 1) {
        for (size_t o = 0; o < c.bones.size(); o++) {
            const Bone n = now(o);
            Bone& r = pose[size_t(c.bones[o])];
            if (c.additive) {
                r.r = normal(mix(Quat{}, n.r, weight) * r.r);
                r.t = r.t + n.t * weight;
            } else r = weight >= 1 ? n : mix(r, n, weight);
        }
        return;
    }
    std::vector<Quat> before(pose.size()), after(pose.size());
    size_t o = 0;
    for (size_t k = 0; k < pose.size(); k++) {
        const int p = m.parents[k];
        before[k] = after[k] = p < 0 ? pose[k].r : before[size_t(p)] * pose[k].r;
        if (o < c.bones.size() && size_t(c.bones[o]) == k) {
            const Bone n = now(o++);
            after[k] = normal(mix(Quat{}, n.r, weight) * before[k]);
            pose[k].t = pose[k].t + n.t * weight;
        }
        pose[k].r = p < 0 ? after[k] : normal(inverse(after[size_t(p)]) * after[k]);
    }
}

inline std::vector<Matrix> placed(const Model& m, const std::vector<Bone>& pose) {
    std::vector<Matrix> g(pose.size());
    for (size_t i = 0; i < g.size(); i++) g[i] = m.parents[i] < 0 ? matrix(pose[i]) : matrix(pose[i]) * g[size_t(m.parents[i])];
    return g;
}

inline Matrix eyeOf(const Camera& c) {
    const auto [f, r, u] = c.axes();
    return {f.x, f.y, f.z, 0, r.x, r.y, r.z, 0, u.x, u.y, u.z, 0, c.eye.x, c.eye.y, c.eye.z, 1};
}
