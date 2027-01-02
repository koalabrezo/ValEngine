#include "game/weapons/hands.h"
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

std::vector<Agent> loadAgents(const fs::path& folder) {
    std::vector<Agent> r;
    std::ifstream f((folder / L"list.txt").c_str());
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (const size_t t = l.find('\t'); t != l.npos) r.push_back({l.substr(0, t), l.substr(t + 1)});
    }
    return r;
}

fs::path handsFile(const fs::path& folder, const std::string& file) { return folder / (file + ".hands"); }

FileReader openLook(const fs::path& file, const char* version) {
    FileReader l;
    if (!readWhole(file, l.b)) throw std::runtime_error("could not open the agent file");
    char mark[4];
    l.copy(mark, 4);
    if (std::memcmp(mark, version, 4)) throw std::runtime_error("agent file from another version");
    return l;
}

void readLook(FileReader& l, ID3D11Device* d, Hands& r) {
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, r.mat);
    readPaints(l, pt, r.mat.size(), ts.size());
    r.model = readModel(l, d, r.mat.size());
    for (size_t i = 0; i < r.mat.size() && i < pt.size(); i++)
        if (!r.mat[i].mode && pt[i].exists) r.mat[i].mode = 3;  // drawn only by the game's program, as in the weapons
    smoothGradients(ts, pt);
    r.tex = createTextures(d, ts);
    r.pin = Paints::create(d, pt, r.tex);
}

std::shared_ptr<const Hands> readHands(ID3D11Device* d, const fs::path& file) {
    auto r = std::make_shared<Hands>();
    FileReader l = openLook(file, kHandsVersion);
    readLook(l, d, *r);
    OwnMoves& o = r->own;
    auto bone = [&] { return r->model.bone(l.text().c_str()); };
    auto pose = [&] {
        const auto f = l.one<std::array<float, 10>>();
        return Bone{{f[0], f[1], f[2], f[3]}, {f[4], f[5], f[6]}, {f[7], f[8], f[9]}};
    };
    for (size_t n = l.count(44); n--;) {
        const int b = bone();
        o.still.push_back({b, pose()});
    }
    for (size_t n = l.count(12); n--;) {
        const float duration = l.one<float>();
        const size_t frames = l.count(40), bones = l.count(4);
        for (size_t b = 0; b < bones; b++) {
            OwnMoves::Idle q{duration, bone(), {}};
            for (size_t f = 0; f < frames; f++) q.added.push_back(pose());
            if (duration > 0 && frames > 1) o.idle.push_back(std::move(q));
        }
    }
    for (size_t n = l.count(40); n--;) {
        OwnMoves::Loose q{bone(), l.one<int>() == 1, {}};
        l.copy(q.n.data(), (q.hangs ? 14 : 8) * sizeof(float));
        o.loose.push_back(q);
    }
    for (size_t n = l.count(12); n--;) {
        const int b = bone(), source = bone();
        o.driven.push_back({b, source, l.one<float>()});
    }
    r->fx.read(l, d, r->mat.size(), false);
    if (l.p < l.b.size())  // only who has such a gun
        for (size_t n = l.count(24); n--;) {
            LitBy b{l.text(), l.one<int>(), l.one<float>(), 0, 0, {}};
            b.frames = l.count(4);
            b.numbers = l.count(4);
            b.n.resize(b.frames * b.numbers);
            l.copy(b.n.data(), b.n.size() * sizeof(float));
            if (b.mat >= 0 && size_t(b.mat) < r->pin.size() && b.frames && b.step > 0 && r->pin[size_t(b.mat)].normal.size() == b.numbers)
                r->litBy.push_back(std::move(b));
        }
    return r;
}

void Hands::light(ID3D11DeviceContext* x, const std::string& gun, float t) const {
    for (const LitBy& b : litBy) {
        Paint& p = pin[size_t(b.mat)];
        p.alive = false;
        if (b.gun != gun) continue;
        if (!p.living) {
            Microsoft::WRL::ComPtr<ID3D11Device> d;
            x->GetDevice(&d);
            const CD3D11_BUFFER_DESC bd(UINT(b.numbers * sizeof(float)), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            if (FAILED(d->CreateBuffer(&bd, nullptr, &p.living))) continue;
        }
        const float q = std::clamp(t / b.step, 0.f, float(b.frames - 1));
        const size_t i = size_t(q), k = std::min(i + 1, b.frames - 1);
        D3D11_MAPPED_SUBRESOURCE r;
        if (FAILED(x->Map(p.living.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &r))) continue;
        for (size_t c = 0; c < b.numbers; c++) {
            const float v = b.n[i * b.numbers + c];
            static_cast<float*>(r.pData)[c] = v + (b.n[k * b.numbers + c] - v) * (q - float(i));
        }
        x->Unmap(p.living.Get(), 0);
        p.alive = true;
    }
}

namespace {

constexpr float kDegrees = 180 / 3.14159265f, kGravity = 980;

float size(const Vec3& v) { return std::sqrt(dot(v, v)); }

Vec3 spin(const Vec3& v, const Matrix& m) {
    return {v.x * m[0] + v.y * m[4] + v.z * m[8], v.x * m[1] + v.y * m[5] + v.z * m[9], v.x * m[2] + v.y * m[6] + v.z * m[10]};
}

Vec3 spin(const Vec3& v, const Quat& q) { return spin(v, matrix(Bone{q, {}, {1, 1, 1}})); }

Vec3 scaleOf(const Matrix& m) {
    return {size({m[0], m[1], m[2]}), size({m[4], m[5], m[6]}), size({m[8], m[9], m[10]})};
}

// Rotation as a vector: its axis times its angle.
Vec3 vectorOf(Quat q) {
    if (q.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
    const Vec3 v{q.x, q.y, q.z};
    const float s = size(v);
    return s < 1e-6f ? v * 2 : v * (2 * std::atan2(s, q.w) / s);
}

Quat ofVector(const Vec3& v) {
    const float a = size(v), f = a < 1e-6f ? .5f : std::sin(a / 2) / a;
    return normal({v.x * f, v.y * f, v.z * f, std::cos(a / 2)});
}

void turnTo(Matrix& bone, const Quat& q) { bone = matrix(Bone{q, {bone[12], bone[13], bone[14]}, scaleOf(bone)}); }

}  // namespace

// Straps and flaps, with the math of KawaiiPhysics (see Weapon::release): these bones end in nothing, so the tip is a made up point.
void HandsPose::trail(const OwnMoves::Loose& l, Swing& s, Matrix& bone, const Matrix& walks, float dt) const {
    const auto& [loses, recovery, worldPos, worldSpin, limit, weight, length, plane, u0, u1, u2, u3, u4, u5] = l.n;
    const Quat rest = spinOf(bone);
    const Vec3 at{bone[12], bone[13], bone[14]}, reach = spin({length, 0, 0}, rest);
    if (s.isNew) s.tip = s.before = at + reach;
    const float n = dt * 60;
    if (dt > 0) {
        const Vec3 was = s.tip, going = (s.tip - s.before) * std::pow(1 - loses, n);
        s.before = was;
        Vec3 went{walks[12], walks[13], walks[14]};
        if (size(went) > 300) went = {};
        s.tip = was + going + went * (1 - worldPos);
        if ((walks[0] + walks[5] + walks[10] - 1) / 2 > std::cos(10 / kDegrees * std::max(1.f, n))) s.tip = s.tip + (spin(was, walks) - was) * (1 - worldSpin);
        s.tip = s.tip + (at + reach - s.tip) * (1 - std::pow(1 - recovery, n));
        if (plane > 0) {
            const Vec3 across = spin({plane == 1 ? 1.f : 0.f, plane == 2 ? 1.f : 0.f, plane == 3 ? 1.f : 0.f}, rest);
            s.tip = s.tip - across * dot(s.tip - at, across);
        }
    }
    const Vec3 d = s.tip - at;
    if (size(d) < 1e-4f || size(reach) < 1e-4f) return;
    const Vec3 a = reach * (1 / size(reach)), b = d * (1 / size(d)), c = cross(a, b);
    Vec3 turn = vectorOf(normal({c.x, c.y, c.z, 1 + dot(a, b)}));
    if (const float angle = size(turn) * kDegrees; limit > 0 && angle > limit) turn = turn * (limit / angle);
    s.tip = at + spin(reach, ofVector(turn));
    turnTo(bone, ofVector(turn * std::clamp(weight, 0.f, 1.f)) * rest);
}

// Keys and charms: a weight held by the bone, which gravity pulls and the arm drags, within the angles the game gives. Assumption:
// the program's solver is in code; here it is the usual pendulum, without the springs of some pieces, too weak to matter beside gravity.
void HandsPose::hang(const OwnMoves::Loose& l, Swing& s, Matrix& bone, const Matrix& world, float dt) const {
    const auto& [wx, wy, wz, ix, iy, iz, x0, y0, z0, x1, y1, z1, gravity, loses] = l.n;
    const Quat rest = spinOf(bone);
    const Vec3 at{bone[12], bone[13], bone[14]}, weight{wx, wy, wz};
    if (s.isNew) s.turn = rest, s.speed = {}, s.at = at, s.going = {};
    if (dt > 0) {
        // the arm's own movement, not the player's: the game simulates these in the space of the arms
        const Vec3 going = (at - s.at) * (1 / dt);
        Vec3 pull = (s.going - going) * (1 / dt);
        if (const float f = size(pull); f > 5000) pull = pull * (5000 / f);
        s.at = at;
        s.going = going;
        pull = pull + Vec3{world[2], world[6], world[10]} * (-kGravity * gravity);
        const int steps = std::max(1, int(std::ceil(dt * 120)));
        const float h = dt / float(steps);
        for (int i = 0; i < steps; i++) {
            // everything in the piece's own axes, where the box is aligned
            const Vec3 g = spin(pull, inverse(s.turn)), t = cross(weight, g);
            const Vec3 push{t.x / (ix + wy * wy + wz * wz), t.y / (iy + wx * wx + wz * wz), t.z / (iz + wx * wx + wy * wy)};
            s.speed = (s.speed + spin(push, s.turn) * h) * std::pow(1 - loses, h);
            s.turn = normal(ofVector(s.speed * h) * s.turn);
            const Vec3 away = vectorOf(inverse(rest) * s.turn) * kDegrees;
            const Vec3 kept{std::clamp(away.x, x0, x1), std::clamp(away.y, y0, y1), std::clamp(away.z, z0, z1)};
            if (size(kept - away) < 1e-3f) continue;
            s.turn = rest * ofVector(kept * (1 / kDegrees));
            Vec3 v = spin(s.speed, inverse(rest));  // it stops against the limit
            if ((kept.x - away.x) * v.x < 0) v.x = 0;
            if ((kept.y - away.y) * v.y < 0) v.y = 0;
            if ((kept.z - away.z) * v.z < 0) v.z = 0;
            s.speed = spin(v, rest);
        }
    }
    turnTo(bone, s.turn);
}

const std::vector<Matrix>& HandsPose::of(const Hands& hands, const Model& arms, const std::vector<Matrix>& posed, const Matrix& world,
    float dt) {
    const Model& m = hands.model;
    if (hands_ != &hands || arms_ != &arms) {
        hands_ = &hands;
        arms_ = &arms;
        from_.clear();
        for (const std::string& n : m.names) from_.push_back(arms.bone(n.c_str()));
        bones_.resize(from_.size());
        swings_.assign(hands.own.loose.size(), {});
        previous_ = world;
    }
    if (isMirrored(previous_) != isMirrored(world)) previous_ = world;  // it went to the other hand
    const Matrix walks = previous_ * rigidInverse(world);
    if (dt > 0) previous_ = world;
    dt = std::min(dt, .1f);
    time_ += dt;
    local_ = m.base;
    for (const auto& s : hands.own.still)
        if (s.bone >= 0) local_[size_t(s.bone)] = s.at;
    for (const auto& q : hands.own.idle) {
        if (q.bone < 0) continue;
        const float at = std::fmod(time_, q.duration) / q.duration * float(q.added.size() - 1);
        const size_t f = std::min(size_t(at), q.added.size() - 2);
        const Bone a = mix(q.added[f], q.added[f + 1], at - float(f));
        Bone& b = local_[size_t(q.bone)];
        b = {normal(a.r * b.r), b.t + a.t, {b.s.x * (1 + a.s.x), b.s.y * (1 + a.s.y), b.s.z * (1 + a.s.z)}};
    }
    for (const auto& q : hands.own.driven) {
        const int from = q.source < 0 ? -1 : from_[size_t(q.source)];
        const int above = from < 0 ? -1 : arms.parents[size_t(from)];
        if (q.bone < 0 || above < 0) continue;
        const Quat now = inverse(spinOf(posed[size_t(above)])) * spinOf(posed[size_t(from)]);
        const Matrix left = matrix(Bone{now * inverse(arms.base[size_t(from)].r), {}, {1, 1, 1}});
        Bone& b = local_[size_t(q.bone)];
        b.r = normal(ofVector({0, 0, std::atan2(left[1], left[0]) * q.times}) * b.r);
    }
    for (size_t i = 0; i < bones_.size(); i++)
    {
        bones_[i] = from_[i] >= 0 ? posed[size_t(from_[i])] : m.parents[i] < 0 ? matrix(local_[i])
            : matrix(local_[i]) * bones_[size_t(m.parents[i])];
        for (size_t k = 0; k < swings_.size(); k++)
            if (const auto& l = hands.own.loose[k]; l.bone == int(i)) {
                l.hangs ? hang(l, swings_[k], bones_[i], world, dt) : trail(l, swings_[k], bones_[i], walks, dt);
                swings_[k].isNew = false;
            }
    }
    return bones_;
}