#include "game/abilities/ability_view.h"
#include "game/weapons/clip_pose.h"
#include "game/weapons/weapon_internal.h"
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

namespace {
    constexpr int kInWorld = 4;  // see the extractor
    constexpr float kTrip = .05f, kStays = 5;  // seconds a thrown knife takes to get there and stays on the wall: ours
    // FXC_Wushu_4_SmokeNearsight and its parent
    constexpr BallPaint::Sight kInSmoke{250, 100, 400, 175, {.116971f, .212231f, .296138f}, {.171441f, .250158f, .300544f}};

    // The bones of a model without its mesh.
    void readBones(FileReader& l, Model& m) {
        const size_t bones = l.count(8);
        if (!bones || bones > kMaxBones) throw std::runtime_error("bad bones");
        for (size_t i = 0; i < bones; i++) {
            m.names.push_back(l.text());
            m.parents.push_back(l.one<int>());
            if (m.parents[i] >= int(i)) throw std::runtime_error("bones out of order");
            l.copy(&m.base.emplace_back(), sizeof(Bone));
        }
    }

    Matrix facing(const Vec3& at, const Vec3& way) {
        const float n = std::max(1e-3f, std::sqrt(dot(way, way)));
        const Vec3 x = way * (1 / n);
        Vec3 y = std::fabs(x.z) < .99f ? Vec3{-x.y, x.x, 0} : Vec3{0, 1, 0};
        y = y * (1 / std::sqrt(dot(y, y)));
        const Vec3 z = cross(x, y);
        return {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, at.x, at.y, at.z, 1};
    }
}

struct AbilityView::Clip {
    std::string name;
    float enters = 0, leaves = 0, rate = 1, hides = 0;  // hides: when what is held stops being seen; 0: never
    bool repeats = false, holds = false;  // holds: it also moves what is held
    BotClip arms, held;
};

struct AbilityView::Data {
    enum From { Self, Place, Thrown };
    struct Event {
        std::string clip;
        int from = Self;
        std::vector<int> stops, starts;
        std::vector<std::string> ends;
    };
    std::vector<MaterialCpu> mat;
    std::vector<P<ID3D11ShaderResourceView>> tex;
    std::vector<Paint> pin;
    Model arms, held, thing;  // the first two are only bones
    int many = 0;
    std::string hangs;  // the bone of the arms what is held is on; empty: each thing in front of the camera, on its own bone
    std::vector<std::pair<std::string, Model>> others;  // what hangs there instead, by the first word of its clips
    // center: which numbers are its x, its y and its z. The curves go along its life, from 0 to 1.
    struct Floor {
        struct Curve {
            std::vector<int> numbers;
            float scale = 0, start = 0;
            std::vector<float> values;
            float at(float t) const {
                const float p = std::clamp((t - start) * scale, 0.f, float(values.size() - 1));
                const size_t k = size_t(p), next = std::min(k + 1, values.size() - 1);
                return values[k] + (values[next] - values[k]) * (p - float(k));
            }
        };
        int mat = 0;
        float side = 1;
        std::array<std::vector<int>, 3> center;
        std::array<Curve, 4> curves;
    };
    std::map<std::string, Floor> floors;
    const Model& hung(const std::string& rest) const {
        for (const auto& [word, m] : others)
            if (word == rest) return m;
        return thing;
    }
    struct Piece {
        std::string of;  // as in Placed::looks
        int turns = 0;   // 0 stays still, 1 to the sides, 2 also up and down
        Bone at;
        Model model;
        std::vector<Matrix> pose;
    };
    std::vector<Piece> pieces;
    struct Sway { float springs[2][2], looks[2][2]; };  // strength and damping; change per second and degrees
    std::map<std::string, Sway> sways;
    std::vector<Clip> clips;
    std::map<std::string, Event> events;
    WeaponEffects fx;
    std::vector<SoundEvent> sounds;
    std::vector<std::vector<std::vector<float>>> curves;
    struct Shape { float bends, straight, turning; };  // cents, and volumes: see the extractor
    std::vector<std::vector<Shape>> shapes;
    std::vector<std::pair<std::vector<std::string>, Line>> lines;  // with the events that bring them
    std::set<std::string> ended;  // the events whose effects another one turns off
};

bool AbilityView::init(Renderer& v, const std::filesystem::path& file, std::string& error) try {
    forget();
    auto o = std::make_shared<Data>();
    FileReader l = openLook(file, kVersion);
    ID3D11Device* d = v.dev();
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, o->mat);
    readPaints(l, pt, o->mat.size(), ts.size());
    readBones(l, o->arms);
    readBones(l, o->held);
    o->many = l.one<int>();
    if (l.one<int>()) o->thing = readModel(l, d, o->mat.size());
    o->hangs = l.text();
    if (!o->hangs.empty() && (o->arms.bone(o->hangs.c_str()) < 0 || o->thing.names.size() != o->held.names.size())) throw std::runtime_error("nowhere to hang what is held");
    for (size_t left = l.count(8); left > 0; left--) {
        std::string word = l.text();
        o->others.emplace_back(std::move(word), readModel(l, d, o->mat.size()));
        if (o->others.back().second.names.size() != o->held.names.size()) throw std::runtime_error("something else hangs from the hand");
    }
    for (size_t left = l.count(52); left > 0; left--) {
        Data::Piece& p = o->pieces.emplace_back();
        p.of = l.text();
        p.turns = l.one<int>();
        l.copy(&p.at, sizeof(Bone));
        if (!l.one<int>()) throw std::runtime_error("a piece without a model");
        p.model = readModel(l, d, o->mat.size());
        p.pose = placed(p.model, p.model.base);
    }
    for (size_t left = l.count(36); left > 0; left--) {
        const std::string name = l.text();
        l.copy(&o->sways[name], sizeof(Data::Sway));
    }
    for (size_t left = l.count(24); left > 0; left--) {
        Clip& c = o->clips.emplace_back();
        c.name = l.text();
        c.enters = l.one<float>();
        c.leaves = l.one<float>();
        c.rate = std::max(.01f, l.one<float>());
        c.repeats = l.one<int>() != 0;
        c.hides = l.one<float>();
        c.arms = readClip(l, o->arms.names.size(), 1);
        c.holds = l.one<int>() != 0;
        if (c.holds) c.held = readClip(l, o->held.names.size(), 1);
    }
    for (size_t left = l.count(16); left > 0; left--) {
        Data::Event& e = o->events[l.text()];
        e.clip = l.text();
        e.from = l.one<int>();
        for (auto* list : {&e.stops, &e.starts})
            for (size_t n = l.count(4); n > 0; n--) list->push_back(l.one<int>());
        for (size_t n = l.count(4); n > 0; n--) e.ends.push_back(l.text());
    }
    o->fx.read(l, d, o->mat.size(), false);
    for (size_t left = l.count(8); left > 0; left--) {
        o->sounds.push_back(readEvent(l));
        auto& curves = o->curves.emplace_back();
        auto& shapes = o->shapes.emplace_back();
        o->sounds.back().goes = l.one<float>();
        for (SoundVoice& s : o->sounds.back().voices) {
            s.quieter = l.one<float>();
            s.louder = l.one<float>();
            l.copy(curves.emplace_back(41).data(), 164);
            s.enters = l.one<float>();
            l.copy(&shapes.emplace_back(), sizeof(Data::Shape));
        }
    }
    for (size_t left = l.count(8); left > 0; left--) {
        auto& [events, line] = o->lines.emplace_back();
        for (size_t n = l.count(4); n > 0; n--) events.push_back(l.text());
        line.priority = l.one<int>();
        line.delay = l.one<float>();
        line.patience = l.one<float>();
        line.sound = std::make_shared<SoundEvent>(readEvent(l));
        for (SoundVoice& s : line.sound->voices) {
            s.quieter = l.one<float>();
            s.louder = l.one<float>();
        }
    }
    for (size_t left = l.count(16); left > 0; left--) {
        Data::Floor& q = o->floors[l.text()];
        q.mat = l.one<int>();
        q.side = std::max(1.f, l.one<float>());
        const auto numbers = [&] {
            std::vector<int> all(l.count(4));
            for (int& n : all) n = l.one<int>();
            return all;
        };
        for (auto& axis : q.center) axis = numbers();
        for (Data::Floor::Curve& c : q.curves) {
            c.numbers = numbers();
            c.scale = l.one<float>();
            c.start = l.one<float>();
            c.values.resize(l.count(4));
            for (float& value : c.values) value = l.one<float>();
            if (c.values.empty()) throw std::runtime_error("empty curve of a ground");
        }
        if (q.mat < 0 || size_t(q.mat) >= o->mat.size()) throw std::runtime_error("bad ground of an ability");
    }
    for (const auto& [name, e] : o->events) o->ended.insert(e.ends.begin(), e.ends.end());
    for (const auto& [name, e] : o->events)
        for (const auto* list : {&e.stops, &e.starts})
            for (int s : *list)
                if (s < 0 || size_t(s) >= o->sounds.size()) throw std::runtime_error("bad sound of an ability");
    for (size_t i = 0; i < o->mat.size() && i < pt.size(); i++)
        if (!o->mat[i].mode && pt[i].exists) o->mat[i].mode = 3;
    smoothGradients(ts, pt);
    o->tex = createTextures(d, ts);
    o->pin = Paints::create(d, pt, o->tex);
    pi_.init(d);
    for (Particles* p : {&world_, &mine_, &held_}) p->init(d);
    fog_ = std::make_unique<BallPaint>(d);
    data_ = std::move(o);
    world_.prepare(data_, data_->fx, data_->pin);
    return true;
} catch (const std::exception& e) {
    error = e.what();
    return false;
}

void AbilityView::forget() {
    for (Particles* p : {&world_, &mine_, &held_}) {
        p->clear();
        p->forget();
    }
    now_ = next_ = nullptr;
    flights_.clear();
    sounding_.clear();
    placed_.clear();
    thrown_.clear();
    grounds_.clear();
    nets_.clear();
    data_.reset();
}

const AbilityView::Clip* AbilityView::clip(const std::string& name) const {
    for (const Clip& c : data_->clips)
        if (c.name == name) return &c;
    return nullptr;
}

void AbilityView::start(const Clip* c) {
    armsFrom_ = arms_;
    heldFrom_ = heldPose_;
    now_ = c;
    next_ = c ? clip(c->name + ".hold") : nullptr;
    t_ = 0;
}

void AbilityView::quiet(Sound* sound) {
    if (!data_) return;
    if (sound)
        for (const auto& [name, e] : data_->events)
            for (int s : e.stops) sound->stop(data_->sounds[size_t(s)]);
    for (Particles* p : {&world_, &mine_, &held_}) p->clear();
    now_ = next_ = nullptr;
    flights_.clear();
    sounding_.clear();
    placed_.clear();
    thrown_.clear();
    grounds_.clear();
}

void AbilityView::turnOff(const std::string& name, int id) {
    mine_.turnOff(name);
    held_.turnOff(name);
    world_.turnOff(name + '@' + std::to_string(id % kInWorld));
}

void AbilityView::effect(const std::string& name, int id, const Vec3& at) {
    const std::string there = name + '@' + std::to_string(id % kInWorld);
    bool inHands = false, onEyes = false, onGround = false;
    for (const FxPlace& p : data_->fx.places)
        if (p.action == name) (p.point == "Held" ? inHands : p.point == "Ground" ? onGround : onEyes) = true;
    if (inHands) held_.bind(data_, data_->fx, data_->pin, name, false, {});
    if (onEyes) mine_.bind(data_, data_->fx, data_->pin, name, false, {});
    if (onGround) world_.bind(data_, data_->fx, data_->pin, name, false, {});
    world_.release(data_, data_->fx, data_->pin, there, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, at.x, at.y, at.z, 1}, id, true);
    if (!data_->ended.contains(name)) return;
    for (Particles* p : {&held_, &mine_}) p->keep(name);
    world_.keep(there);
}

void AbilityView::play(const std::string& event, Sound* sound, const Ear& ear, int id, const Vec3& at, float strength) {
    if (!data_) return;
    if (event == "reset") return quiet(sound);
    if (event == "down") return start(nullptr);
    effect(event, id, at);
    for (const auto& [events, line] : data_->lines)
        if (std::find(events.begin(), events.end(), event) != events.end()) said.push_back(line);
    const auto found = data_->events.find(event);
    if (found == data_->events.end()) return;
    const Data::Event& e = found->second;
    if (!e.clip.empty()) start(clip(e.clip));
    for (const std::string& n : e.ends) turnOff(n, id);
    if (!sound) return;
    for (int s : e.stops) {
        // the same sound of another one, somewhere else, goes on
        const int which = data_->events.at(event).from == Data::Self ? 0 : id;
        std::erase_if(sounding_, [&](const Sounding& q) { return q.sound == s && q.id == which; });
        sound->stop(data_->sounds[size_t(s)], which);
    }
    const Vec3 d = at - ear.at;
    for (int s : e.starts)
        if (e.from == Data::Self) sound->play(data_->sounds[size_t(s)], 0, true, strength);
        else {
            sound->playFollowed(data_->sounds[size_t(s)], data_->curves[size_t(s)], std::sqrt(dot(d, d)), ear.toward(at), 0, id);
            sounding_.push_back({s, id, at});
        }
}

void AbilityView::flies(int which, const Vec3& to, bool sticks) {
    if (!data_) return;
    if (flights_.size() > 40) flights_.erase(flights_.begin());
    flights_.push_back({which, {}, to, 0, false, sticks});
}

void AbilityView::update(AbilityKit& kit, Sound* sound, const Ear& ear, float alpha) {
    const auto events = std::exchange(kit.events, {});
    if (!data_) return;
    placed_ = kit.placed;
    thrown_ = kit.thrown;
    grounds_ = kit.grounds;
    std::erase_if(nets_, [&](const Net& n) { return std::none_of(grounds_.begin(), grounds_.end(), [&](const Ground& g) { return g.id == n.id; }); });
    alpha_ = alpha;
    if (!std::exchange(drawn_, false)) newSway_ = true;
    for (const AbilityEvent& e : events) play(e.name, sound, ear, e.id, e.at, e.strength);
    world_.carry([&](int id, Matrix& m) {
        for (const Thrown& t : kit.thrown)
            if (t.id == id) {
                const Vec3 p = t.before + (t.pos - t.before) * alpha;
                m = facing(p, t.vel);
                return true;
            }
        return false;
    });
    if (sound) {
        for (Sounding& s : sounding_) {
            for (const Thrown& t : kit.thrown)
                if (t.id == s.id) s.at = t.pos;
            const Vec3 d = s.at - ear.at;
            sound->follow(data_->sounds[size_t(s.sound)], data_->curves[size_t(s.sound)], std::sqrt(dot(d, d)), ear.toward(s.at), s.id);
        }
        shape(kit, *sound);
    }
    if (sounding_.size() > 24) sounding_.erase(sounding_.begin());
}

// The sounds that change while they play: what is in the air with its turns, and the glide with those of the player.
void AbilityView::shape(const AbilityKit& kit, Sound& sound) {
    std::vector<float> gains, cents;
    const auto fill = [&](size_t s, float bend) {
        gains.clear();
        cents.clear();
        for (const Data::Shape& q : data_->shapes[s]) {
            gains.push_back(q.straight + (q.turning - q.straight) * kit.turning);
            cents.push_back(q.bends * bend);
        }
    };
    for (const Sounding& s : sounding_)
        for (const Thrown& t : kit.thrown)
            if (t.id == s.id) {
                fill(size_t(s.sound), std::clamp(t.yawing, -1.f, 1.f) + std::clamp(t.pitching, -1.f, 1.f));
                sound.shape(data_->sounds[size_t(s.sound)], gains, cents, s.id);
            }
    for (size_t s = 0; s < data_->sounds.size(); s++) {
        const bool changes = std::any_of(data_->shapes[s].begin(), data_->shapes[s].end(), [](const Data::Shape& q) { return q.straight != q.turning; });
        if (!changes) continue;
        fill(s, 0);
        sound.shape(data_->sounds[s], gains, cents);
    }
}

void AbilityView::frame(Renderer& v, const Frame& f, const Camera& lens, float fov) {
    ID3D11DeviceContext* x = v.ctx();
    ModelFrame q{};
    cameraMatrix(lens, v.aspect(), q.vp);
    std::memcpy(q.eye, &f.cam.eye, 12);
    std::memcpy(q.sun, &f.sun, 12);
    q.light[0] = f.light.sun * f.sunVisible;
    q.light[1] = f.light.ambient;
    q.light[2] = f.light.exposure;
    pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
    pi_.bind(x);
    pi_.models(x);
    PaintFrame p;
    p.cam = f.cam;
    p.fov = fov;
    p.aspect = v.aspect();
    p.width = v.width();
    p.height = v.height();
    p.air(f.air);
    p.sun = f.sun;
    p.sunColor = Vec3{1, .9f, .75f} * (f.light.sun * (.2f + .8f * f.sunVisible));
    p.reflection = f.reflection;
    pi_.originals.frame(x, p);
}

void AbilityView::drawFlights(ID3D11DeviceContext* x, bool translucent) {
    for (const Flight& n : flights_) {
        if (!n.launched || data_->thing.sections.empty()) continue;
        const Vec3 way = n.to - n.from;
        BoneMatrices one{};
        one[0] = facing(n.from + way * std::min(1.f, n.t / kTrip), way);
        pi_.draw(x, data_->thing, one, data_->mat, data_->tex, data_->pin, one[0], translucent);
    }
}

bool AbilityView::hasPieces() const {
    return !placed_.empty() || std::any_of(thrown_.begin(), thrown_.end(), [](const Thrown& t) { return !t.looks.empty(); });
}

// What the kit left in the world, and what it threw.
void AbilityView::drawPieces(ID3D11DeviceContext* x, bool translucent) {
    const auto draw = [&](const std::string& looks, const Vec3& at, const Vec3& way, float size, float pitch) {
        const Matrix grown{size, 0, 0, 0, 0, size, 0, 0, 0, 0, size, 0, 0, 0, 0, 1}, still = grown * facing(at, {1, 0, 0}), turned = grown * facing(at, way);
        for (const Data::Piece& p : data_->pieces) {
            if (p.of != looks) continue;
            const Matrix own = p.turns > 1 ? facing({}, {std::cos(pitch), 0, std::sin(pitch)}) : facing({}, {1, 0, 0});
            const Matrix root = own * matrix(p.at) * (p.turns ? turned : still);
            BoneMatrices bones{};
            for (size_t i = 0; i < p.pose.size(); i++) bones[i] = p.model.inverse[i] * p.pose[i] * root;
            pi_.draw(x, p.model, bones, data_->mat, data_->tex, data_->pin, root, translucent);
        }
    };
    for (const Placed& p : placed_) {
        const float yaw = p.yawBefore + std::remainder(p.yaw - p.yawBefore, 6.2831853f) * alpha_;
        draw(p.looks, p.pos, {std::cos(yaw), std::sin(yaw), 0}, p.size, p.pitchBefore + (p.pitch - p.pitchBefore) * alpha_);
    }
    for (const Thrown& t : thrown_)
        if (!t.looks.empty()) draw(t.looks, t.before + (t.pos - t.before) * alpha_, t.vel, 1, 0);
}

// The points of a ground as the programs of the game for meshes take them. It never changes: made once for each.
const AbilityView::Net* AbilityView::netOf(const Ground& g, float side) {
    for (const Net& n : nets_)
        if (n.id == g.id) return &n;
    struct Point { float at[3], tangent[3], normal[3], sign, uv[4][2]; unsigned char color[4]; };
    static_assert(sizeof(Point) == 76);
    constexpr int kSide = GroundPiece::kSide;
    std::vector<Point> points;
    std::vector<unsigned> order;
    Net n{.id = g.id};
    for (const GroundPiece& p : g.pieces) {
        const unsigned first = unsigned(points.size());
        const UINT from = UINT(order.size());
        for (const Vec3& at : p.points) {
            // the image goes once over the whole field: in the game the patch does it in code of its own, and this is how we read it
            const float u = (at.x - g.center.x) / (2 * side) + .5f, v = (at.y - g.center.y) / (2 * side) + .5f;
            points.push_back({{at.x, at.y, at.z}, {1, 0, 0}, {0, 0, 1}, 1, {{u, v}, {u, v}, {u, v}, {u, v}}, {255, 255, 255, 255}});
        }
        for (int y = 0; y + 1 < kSide; y++)
            for (int x = 0; x + 1 < kSide; x++) {
                const int a = y * kSide + x, corners[4] = {a, a + 1, a + kSide, a + kSide + 1};
                if (!std::all_of(std::begin(corners), std::end(corners), [&](int c) { return p.there[size_t(c)]; })) continue;
                for (const int c : {0, 1, 2, 2, 1, 3}) order.push_back(first + unsigned(corners[c]));
            }
        n.parts.emplace_back(from, UINT(order.size()) - from);
    }
    P<ID3D11Device> d;
    if (order.empty() || !net_) return nullptr;
    net_->GetDevice(&d);
    const auto make = [&](const void* what, size_t bytes, UINT as, P<ID3D11Buffer>& to) {
        const CD3D11_BUFFER_DESC b(UINT(bytes), as, D3D11_USAGE_IMMUTABLE);
        const D3D11_SUBRESOURCE_DATA s{what, 0, 0};
        return SUCCEEDED(d->CreateBuffer(&b, &s, &to));
    };
    if (!make(points.data(), points.size() * sizeof(Point), D3D11_BIND_VERTEX_BUFFER, n.points)
        || !make(order.data(), order.size() * 4, D3D11_BIND_INDEX_BUFFER, n.order)) return nullptr;
    return &nets_.emplace_back(std::move(n));
}

// What is painted on the floor: each piece only shows around its own middle, which the program of the material knows as the place of the
// object.
void AbilityView::drawGrounds(ID3D11DeviceContext* x) {
    P<ID3D11Device> d;
    x->GetDevice(&d);
    if (!net_ && !grounds_.empty()) {
        // as Mesh in particles_draw.cpp: nothing turned nor moved, and the color as it is
        const float still[32]{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1};
        const CD3D11_BUFFER_DESC b(sizeof still, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        const D3D11_SUBRESOURCE_DATA s{still, 0, 0};
        if (FAILED(d->CreateBuffer(&b, &s, &net_))) return;
    }
    for (const Ground& g : grounds_) {
        const auto f = data_->floors.find(g.looks);
        if (f == data_->floors.end()) continue;
        Paint& p = data_->pin[size_t(f->second.mat)];
        const Net* n = p.exists ? netOf(g, f->second.side) : nullptr;
        if (!n) continue;
        std::vector<float> numbers = p.normal;
        const auto put = [&](const std::vector<int>& places, float what) {
            for (const int k : places)
                if (k >= 0 && size_t(k) < numbers.size()) numbers[size_t(k)] = what;
        };
        put(f->second.center[0], g.center.x);
        put(f->second.center[1], g.center.y);
        put(f->second.center[2], g.center.z);
        for (const Data::Floor::Curve& c : f->second.curves) put(c.numbers, c.at(g.age / g.lasts));
        if (!p.living) {
            const CD3D11_BUFFER_DESC b(UINT(numbers.size() * 4), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            if (FAILED(d->CreateBuffer(&b, nullptr, &p.living))) continue;
        }
        D3D11_MAPPED_SUBRESOURCE r;
        if (FAILED(x->Map(p.living.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &r))) continue;
        std::memcpy(r.pData, numbers.data(), numbers.size() * 4);
        x->Unmap(p.living.Get(), 0);
        p.alive = true;
        for (size_t k = 0; k < g.pieces.size() && k < n->parts.size(); k++) {
            if (g.age < g.pieces[k].from || !n->parts[k].second) continue;
            pi_.originals.released(x, nullptr, g.pieces[k].middle, true);
            pi_.originals.mesh(x, 1, 1);
            pi_.originals.bind(x, p, true);
            ID3D11Buffer* b[2] = {n->points.Get(), net_.Get()};
            const UINT st[2] = {76, 128}, of[2] = {0, 0};
            x->IASetVertexBuffers(0, 2, b, st, of);
            x->IASetIndexBuffer(n->order.Get(), DXGI_FORMAT_R32_UINT, 0);
            x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            x->DrawIndexedInstanced(n->parts[k].second, 1, n->parts[k].first, 0, 0);
        }
    }
    pi_.originals.released(x);
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    x->RSSetState(nullptr);
}

void AbilityView::drawSolid(Renderer& v, const Frame& f) {
    if (!data_) return;
    for (Flight& n : flights_) n.t += n.launched ? f.dt : 0;
    std::erase_if(flights_, [](const Flight& n) { return n.t > (n.sticks ? kStays : kTrip); });
    if (flights_.empty() && !hasPieces()) return;
    frame(v, f, f.cam, 0);
    pi_.originals.mark = 0;
    drawFlights(v.ctx(), false);
    drawPieces(v.ctx(), false);
}

void AbilityView::draw(Renderer& v, const Frame& f, const AbilityKit& kit, const Vec3& feet) {
    if (!data_) return;
    world_.step(f.dt, 0, [&](const std::string&, Matrix& at) {
        at = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, feet.x, feet.y, feet.z, 1};
        return true;
    }, eyeOf(f.cam));
    if (!world_.count() && flights_.empty() && !hasPieces() && grounds_.empty()) {
        fog(v, f, kit);
        return;
    }
    ID3D11DeviceContext* x = v.ctx();
    const auto ready = [&] {
        frame(v, f, f.cam, 0);
        pi_.originals.mark = 0;
        pi_.originals.scene(v.copyScene());
        ID3D11ShaderResourceView *z = nullptr, *mark = nullptr;
        v.copyDepth(z, mark);
        pi_.originals.depth(z, mark);
    };
    ready();
    if (!grounds_.empty()) {
        drawGrounds(x);
        ready();
    }
    drawFlights(x, true);
    drawPieces(x, true);
    world_.warm(x, pi_.originals);
    // the opaque wall of the smoke fades with everything else that is far; what is translucent in it does not
    bool faded = false;
    world_.draw(v, pi_.originals, f.cam, {}, [&] {
        faded = true;
        if (fog(v, f, kit)) ready();
    });
    if (!faded) fog(v, f, kit);
    pi_.originals.depth(nullptr, nullptr);
    pi_.originals.scene(nullptr);
}

// Inside a smoke only what is near is seen. What is in the hands is drawn after it.
bool AbilityView::fog(Renderer& v, const Frame& f, const AbilityKit& kit) {
    for (const SmokeCloud& c : kit.clouds) {
        const Vec3 d = c.center - f.cam.eye;
        if (dot(d, d) >= c.radius() * c.radius()) continue;
        fog_->draw(v, f.cam, kInSmoke);
        return true;
    }
    return false;
}

std::string AbilityView::holding(const AbilityKit& kit) const {
    if (!kit.rest.empty()) return kit.rest;
    return now_ && now_->name.starts_with("smoke") ? "smoke" : "";
}

// As in the program of the arms (FP_Core_AnimGraph), the same one of the weapons: see Weapon::applySway and Weapon::update.
void AbilityView::moves(const Frame& f, const AbilityKit& kit, float pace, bool walks, bool onGround) {
    Sway& s = sway_;
    const float now[2] = {f.cam.yaw / kRad, f.cam.tilt / kRad};
    if (std::exchange(newSway_, false)) {
        s = {};
        s.looked[0] = now[0];
        s.looked[1] = now[1];
        s.off = !onGround;
    }
    float turned[2];
    for (int e = 0; e < 2; e++) turned[e] = std::remainder(now[e] - std::exchange(s.looked[e], now[e]), 360.f);
    if (f.leftHanded) turned[0] = -turned[0];  // see Weapon::applySway
    if (const auto q = data_->sways.find(holding(kit)); q != data_->sways.end())
        for (size_t i = 0; i < 2; i++) {
            s.springs[i].step(turned, q->second.springs[i][0], q->second.springs[i][1], f.dt);
            // AB_Wushu_S0_AnimGraph: what is held follows half of it
            for (size_t k = 0; k < 2; k++) s.springs[i].show(s.weight[i][k], q->second.looks[i][0], q->second.looks[i][1], f.dt, k ? .5f : 1);
        }
    if (s.off != !onGround) {
        s.off = !onGround;
        if (s.off) s.inAir = 0;
        else s.sinceGround = s.inAir > .15f ? 0.f : 99.f;
    }
    const auto to = [&](float& x, bool on, float in) { x = std::clamp(x + (on ? f.dt : -f.dt) / in, 0.f, 1.f); };
    const bool going = onGround && pace > .02f;
    if (going && s.moves <= 0 && s.ways[Walking] + s.ways[Running] <= 0) s.steps = 0;
    s.inAir += f.dt;
    s.sinceGround += f.dt;
    s.still += f.dt;
    s.steps += f.dt;
    to(s.air, s.off, .1f);
    to(s.moves, going, .3f);
    to(s.slow, walks, .3f);
    // what is held has whole poses, one for each way of moving, .3 s from one to another
    const Clip* land = clip((kit.rest.empty() ? "held" : kit.rest) + ".jumpland");
    const int way = s.off ? Jumping : land && s.sinceGround < land->held.dur ? Landing : !going ? Still : walks ? Walking : Running;
    if (way != s.way) {
        s.way = way;
        std::copy(std::begin(s.ways), std::end(s.ways), s.waysFrom);
        s.sinceWay = 0;
    }
    s.sinceWay += f.dt;
    const float x = std::min(1.f, s.sinceWay / .3f), in = x * x * (3 - 2 * x);
    for (int i = 0; i < Ways; i++) s.ways[i] = s.waysFrom[i] + ((i == way ? 1.f : 0.f) - s.waysFrom[i]) * in;
}

// Over what the hands do, and not under it: throwing a knife, they go on running, falling and trailing the camera.
void AbilityView::besides(const AbilityKit& kit, std::vector<Bone>& arms, std::vector<Bone>& things) const {
    const Data& d = *data_;
    const Sway& s = sway_;
    const std::string held = holding(kit);
    if (held.empty()) return;
    const auto add = [&](const std::string& name, float t, bool repeats, float weight) {
        if (const Clip* c = clip(held + '.' + name)) ::play(d.arms, c->arms, t, repeats, weight, arms);
    };
    const float steps = s.moves * s.moves * (3 - 2 * s.moves) * std::clamp(pace_, 0.f, 1.f);
    add("idle", s.still, true, 1 - steps);
    add("run", s.steps, true, steps * (1 - s.slow));
    add("walk", s.steps, true, steps * s.slow);
    add("jump", s.inAir, false, s.air);
    if (const Clip* c = clip(held + ".jumpland"); c && !s.off && s.sinceGround < c->arms.dur)
        add("jumpland", s.sinceGround, false, std::min(std::clamp((c->arms.dur - s.sinceGround) / .15f, 0.f, 1.f), 1 - s.air));
    for (size_t i = 0; i < 2; i++)
        for (size_t e = 0; e < 4; e++)
            if (const Clip* c = clip(held + (i ? ".aim2." : ".aim.") + "EWNS"[e])) {
                ::play(d.arms, c->arms, 0, false, s.weight[i][0][e], arms);
                if (c->holds) ::play(d.held, c->held, 0, false, s.weight[i][1][e], things);
            }
}

void AbilityView::drawHands(Renderer& v, const Frame& f, const Hands& hands, const AbilityKit& kit, float pace, bool walks, bool onGround) {
    if (!data_) return;
    const Data& d = *data_;
    drawn_ = true;
    pace_ = pace;
    moves(f, kit, pace, walks, onGround);
    t_ += f.dt * (now_ ? now_->rate : 1);
    if (now_ && !now_->repeats && t_ >= now_->arms.dur) {
        if (next_) start(next_);
        else if (!kit.rest.empty()) start(nullptr);
    }

    // what was thrown leaves from where it was in the last image: after a kill the hands are already taking out others
    const auto fromEye = [&](const Matrix& m) {
        // it is seen through another lens: the point of the world that shows in the same place
        const Matrix e = eyeOf(f.cam);
        const Vec3 p = Vec3{m[12], m[13], m[14]} - f.cam.eye;
        const float k = std::tan(f.cam.fovH * .00872664626f) / std::tan(kWeaponFov * .00872664626f);
        const Vec3 ex{e[0], e[1], e[2]}, ey{e[4], e[5], e[6]}, ez{e[8], e[9], e[10]};
        return f.cam.eye + ex * dot(p, ex) + ey * (dot(p, ey) * k) + ez * (dot(p, ez) * k);
    };
    for (Flight& n : flights_) {
        if (std::exchange(n.launched, true) || places_.empty()) continue;
        shown_ = std::clamp(n.which - 1, 0, int(places_.size()) - 1);
        n.from = fromEye(places_[size_t(shown_)]);
        const Matrix& p0 = places_[size_t(shown_)];
        const Matrix e = eyeOf(f.cam);
        const Vec3 d0 = Vec3{p0[12], p0[13], p0[14]} - f.cam.eye;
        left_ = {dot(d0, {e[0], e[1], e[2]}), dot(d0, {e[4], e[5], e[6]}), dot(d0, {e[8], e[9], e[10]})};
        for (const FxPlace& p : d.fx.places)
            if (p.action == names::kTracer) {
                world_.trace(data_, d.fx, d.pin, p, n.from, n.to, 0);
                break;
            }
    }
    // under it all, what the hands do while they only hold
    std::vector<Bone> arms = d.arms.base, things = d.held.base;
    if (const Clip* c = kit.rest.empty() ? nullptr : clip(kit.rest)) {
        ::play(d.arms, c->arms, sway_.still, true, 1, arms);
        float sum = 0;
        for (const auto& [name, way, t, repeats] : {std::tuple{"", Still, sway_.still, true}, {".walk", Walking, sway_.steps, true},
                 {".run", Running, sway_.steps, true}, {".jump", Jumping, sway_.inAir, false}, {".jumpland", Landing, sway_.sinceGround, false}}) {
            const Clip* q = clip(kit.rest + name);
            const float w = sway_.ways[way];
            if (!q || !q->holds || w <= 0) continue;
            std::vector<Bone> own = d.held.base;
            ::play(d.held, q->held, t, repeats, 1, own);
            sum += w;
            for (size_t i = 0; i < things.size(); i++) things[i] = mix(things[i], own[i], w / sum);
        }
    }
    if (now_) {
        const Clip& c = *now_;
        const float ends = c.repeats || kit.rest.empty() || c.leaves <= 0 ? 1 : std::clamp((c.arms.dur - t_) / (c.leaves * c.rate), 0.f, 1.f);
        const auto put = [&](const BotClip& b, const Model& m, std::vector<Bone>& pose) {
            std::vector<Bone> own = m.base;
            ::play(m, b, t_, c.repeats, 1, own);
            for (size_t i = 0; i < pose.size(); i++) pose[i] = mix(pose[i], own[i], ends);
        };
        put(c.arms, d.arms, arms);
        if (c.holds) put(c.held, d.held, things);
        const float in = c.enters > 0 ? std::clamp(t_ / (c.enters * c.rate), 0.f, 1.f) : 1;
        if (in < 1 && armsFrom_.size() == arms.size())
            for (size_t i = 0; i < arms.size(); i++) arms[i] = mix(armsFrom_[i], arms[i], in);
        if (in < 1 && heldFrom_.size() == things.size())
            for (size_t i = 0; i < things.size(); i++) things[i] = mix(heldFrom_[i], things[i], in);
    }
    arms_ = arms;
    heldPose_ = things;
    besides(kit, arms, things);

    ID3D11DeviceContext* x = v.ctx();
    v.clearDepth();
    Camera lens = f.cam;
    lens.fovH = kWeaponFov;
    frame(v, f, lens, lens.fovH);
    const Matrix inHand = f.leftHanded ? mirrored(eyeOf(f.cam)) : eyeOf(f.cam);
    const Matrix body = Matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, -kArmsEye, 1} * inHand;
    const std::vector<Matrix> posed = placed(d.arms, arms);
    BoneMatrices ofHands{};
    const auto& g = handsPose_.of(hands, d.arms, posed, body, f.dt);
    for (size_t i = 0; i < g.size(); i++) ofHands[i] = hands.model.inverse[i] * g[i] * body;

    // each thing on its own bone, in front of the camera of the arms
    places_.clear();
    const int camera = d.arms.bone("Camera");
    const Matrix socket = (camera >= 0 ? posed[size_t(camera)] : Matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, kArmsEye, 1}) * body;
    const std::vector<Matrix> bones = placed(d.held, things);
    BoneMatrices hung{};
    const Model& hanging = d.hung(kit.rest);
    if (!d.hangs.empty()) {
        places_.push_back(inSocket() * posed[size_t(d.arms.bone(d.hangs.c_str()))] * body);
        for (size_t i = 0; i < bones.size(); i++) hung[i] = hanging.inverse[i] * bones[i] * places_[0];
    } else for (int k = 1; k <= d.many; k++) {
        const int bone = d.held.bone(("Knife" + std::to_string(k)).c_str());
        places_.push_back((bone >= 0 ? bones[size_t(bone)] : bones[0]) * socket);
    }
    held_.step(f.dt, 0, [&](const std::string&, Matrix& at) {
        at = inHand;
        const Vec3 from = transformPoint(left_, eyeOf(f.cam));
        at[12] = from.x;
        at[13] = from.y;
        at[14] = from.z;
        return true;
    }, eyeOf(f.cam));
    const int first = kit.ammo < 0 ? d.many : d.many - kit.ammo;  // the ones already thrown
    const bool hangs = !d.hangs.empty() && !kit.rest.empty() && !(now_ && now_->hides > 0 && t_ >= now_->hides);
    for (const bool translucent : {false, true}) {
        if (translucent) {
            pi_.originals.scene(v.copyScene());
            ID3D11ShaderResourceView *z = nullptr, *mark = nullptr;
            v.copyDepth(z, mark);
            pi_.originals.depth(z, mark);
        }
        pi_.originals.mark = Paints::kHands;
        pi_.draw(x, hands.model, ofHands, hands.mat, hands.tex, hands.pin, body, translucent);
        pi_.originals.mark = Paints::kWeapon;
        if (hangs) pi_.draw(x, hanging, hung, d.mat, d.tex, d.pin, places_[0], translucent);
        for (int k = first; k < d.many && !d.thing.sections.empty(); k++) {
            BoneMatrices one{};
            one[0] = places_[size_t(k)];
            pi_.draw(x, d.thing, one, d.mat, d.tex, d.pin, one[0], translucent);
        }
    }
    held_.draw(v, pi_.originals, f.cam);
    pi_.originals.depth(nullptr, nullptr);
    pi_.originals.scene(nullptr);
}

void AbilityView::drawOver(Renderer& v, const Frame& f) {
    if (!data_) return;
    mine_.step(f.dt, 0, [&](const std::string&, Matrix& at) {
        at = eyeOf(f.cam);
        return true;
    }, eyeOf(f.cam));
    if (!mine_.count()) return;
    v.clearDepth();
    // through the same lens as the hands: their edges are out of the screen
    Camera lens = f.cam;
    lens.fovH = kWeaponFov;
    frame(v, f, lens, lens.fovH);
    pi_.originals.mark = 0;
    pi_.originals.scene(v.copyScene());
    ID3D11ShaderResourceView *z = nullptr, *mark = nullptr;
    v.copyDepth(z, mark);
    pi_.originals.depth(z, mark);
    mine_.draw(v, pi_.originals, f.cam);
    pi_.originals.depth(nullptr, nullptr);
    pi_.originals.scene(nullptr);
}

std::string AbilityView::list() const {
    std::ostringstream o;
    o << "clip " << (now_ ? now_->name : "-") << ' ' << t_ << "; world " << world_.list() << "; eyes " << mine_.list() << "; hands " << held_.list() << "; left";
    for (const Ground& g : grounds_) o << " ground@" << g.id << " of " << g.pieces.size();
    for (const Placed& p : placed_) o << ' ' << p.looks << '@' << p.id << ' ' << p.pos.x << ' ' << p.pos.y << ' ' << p.pos.z << " x" << p.size;
    return o.str();
}
