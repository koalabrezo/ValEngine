#include "game/abilities/ability_view.h"
#include "game/abilities/concussion.h"
#include "game/abilities/wall_mesh.h"
#include "game/weapons/clip_pose.h"
#include "game/weapons/impacts.h"
#include "game/weapons/weapon_internal.h"
#include <cstring>
#include <cmath>
#include <map>
#include <numeric>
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
    void readBones(FileReader& l, Model& m, bool mayBeNone = false) {
        const size_t bones = l.count(8);
        if ((!bones && !mayBeNone) || bones > kMaxBones) throw std::runtime_error("bad bones");
        for (size_t i = 0; i < bones; i++) {
            m.names.push_back(l.text());
            m.parents.push_back(l.one<int>());
            if (m.parents[i] >= int(i)) throw std::runtime_error("bones out of order");
            l.copy(&m.base.emplace_back(), sizeof(Bone));
        }
    }

    // What is in the hands is seen through another lens: the point of the world that shows in the same place of the screen.
    Vec3 onScreen(const Camera& cam, const Vec3& at) {
        const Matrix e = eyeOf(cam);
        const Vec3 p = at - cam.eye;
        const float k = std::tan(cam.fovH * .00872664626f) / std::tan(kWeaponFov * .00872664626f);
        const Vec3 ex{e[0], e[1], e[2]}, ey{e[4], e[5], e[6]}, ez{e[8], e[9], e[10]};
        return cam.eye + ex * dot(p, ex) + ey * (dot(p, ey) * k) + ez * (dot(p, ez) * k);
    }

    Matrix facing(const Vec3& at, const Vec3& way) {
        const float n = std::max(1e-3f, std::sqrt(dot(way, way)));
        const Vec3 x = way * (1 / n);
        Vec3 y = std::fabs(x.z) < .99f ? Vec3{-x.y, x.x, 0} : Vec3{0, 1, 0};
        y = y * (1 / std::sqrt(dot(y, y)));
        const Vec3 z = cross(x, y);
        return {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, at.x, at.y, at.z, 1};
    }

    // The numbers of a material as the rules give them now, in its own buffer.
    void upload(Renderer& v, Paint& p, const std::vector<float>& now) {
        ID3D11DeviceContext* x = v.ctx();
        if (!p.living) {
            const CD3D11_BUFFER_DESC d(UINT(now.size() * 4), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            if (FAILED(v.dev()->CreateBuffer(&d, nullptr, &p.living))) return;
        }
        D3D11_MAPPED_SUBRESOURCE r;
        if (FAILED(x->Map(p.living.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &r))) return;
        std::memcpy(r.pData, now.data(), now.size() * 4);
        x->Unmap(p.living.Get(), 0);
        p.alive = true;
    }

    // What each mesh in front of the camera shows now, by its name and the roles of its material (see the extractor); false: it is
    // not seen. FXC_Global_ConcussedWavy_Prototype: the border while concussed, the flat overlay only while its alpha is above 0.
    // FXC_Sprinter_4_Tunnel_Blind: the veil of a wall, while its alpha is.
    bool screenNumbers(const std::string& screen, const AbilitySight& s, std::map<std::string, float>& out) {
        out.clear();
        if (screen == "concuss.border") {
            if (s.concuss < 0) return false;
            out["amount"] = concussion::border(s.concuss);
            return true;
        }
        if (screen == "concuss.blind") {
            if (s.concuss < 0 || concussion::blind(s.concuss) <= 0) return false;
            out["alpha"] = concussion::blind(s.concuss);
            return true;
        }
        if (screen == "veil") {
            if (s.veil <= 0) return false;
            out["alpha"] = s.veil;
            for (const auto& [role, c] : {std::pair{"main", s.veilMain}, {"fringe", s.veilFringe}}) {
                out[std::string(role) + ".x"] = c.x;
                out[std::string(role) + ".y"] = c.y;
                out[std::string(role) + ".z"] = c.z;
            }
            return true;
        }
        return false;
    }
}

struct AbilityView::Clip {
    std::string name;
    float enters = 0, leaves = 0, rate = 1;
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
    // Walls made while playing (AbilityWall): their shape and, for the material of the inside and for the one of the border, where in
    // its numbers goes each thing the rules change (see the extractor): index, times and plus.
    struct Dial {
        std::string role;
        std::vector<std::array<float, 3>> at;
    };
    struct WallLook {
        WallShape shape;
        int inner = -1, rim = -1;
        std::vector<Dial> dials[2];
    };
    std::map<std::string, WallLook> walls;
    // Beams stretched every frame (AbilityBeam): see the extractor. Bones: of the arms, -1 when they do not have it.
    struct Beam {
        std::string action, air, root, start, hit;
        Vec3 lock;
        float share = 0, reach = 0, every = 0;
        int rootBone = -1, startBone = -1;
        struct Drive {
            std::string role;
            int size = 0;
            std::vector<GlobalPlace> at;
        };
        std::vector<Drive> drives;
    };
    std::vector<Beam> beams;
    std::map<std::string, Impacts::Curve> impacts;  // what shots leave on walls: their size by distance
    // Meshes in front of the camera (AbilityScreen): how far ahead, their model, the material the rules move and its dials.
    struct Screen {
        std::string name;
        float ahead = 0;
        Model model;
        int mat = -1;
        std::vector<Dial> dials;
    };
    std::vector<Screen> screens;
    // Post process materials (AbilityPost): the texture they read and their numbers, in the order the extractor names them.
    struct Post {
        std::string name;
        int texture = -1;
        std::vector<float> numbers;
    };
    std::vector<Post> posts;
};

bool AbilityView::init(Renderer& v, const std::filesystem::path& file, std::string& error) try {
    forget();
    auto o = std::make_shared<Data>();
    FileReader l = openLook(file, kVersion);
    ID3D11Device* d = v.dev();
    const auto readDials = [&](std::vector<Data::Dial>& dials, const char* of) {
        for (size_t n = l.count(8); n > 0; n--) {
            Data::Dial& q = dials.emplace_back();
            q.role = l.text();
            for (size_t k = l.count(12); k > 0; k--) {
                std::array<float, 3> a;
                l.copy(a.data(), 12);
                if (!(a[0] >= 0 && a[0] < 65536) || !std::isfinite(a[1]) || !std::isfinite(a[2]))
                    throw std::runtime_error(std::string("bad number of ") + of);
                q.at.push_back(a);
            }
        }
    };
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, o->mat);
    readPaints(l, pt, o->mat.size(), ts.size());
    readBones(l, o->arms);
    readBones(l, o->held, true);  // Neon holds nothing besides the arms
    o->many = l.one<int>();
    if (l.one<int>()) o->thing = readModel(l, d, o->mat.size());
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
    for (size_t left = l.count(24); left > 0; left--) {
        Data::WallLook& w = o->walls[l.text()];
        w.shape.high = l.one<float>();
        w.shape.topBand = l.one<float>();
        w.shape.endBand = l.one<float>();
        w.shape.pieces = l.one<int>();
        if (!(w.shape.high > 0 && w.shape.high < 100000) || !(w.shape.topBand >= 0) || !(w.shape.endBand >= 0) || w.shape.pieces < 1
            || w.shape.pieces > 16)
            throw std::runtime_error("bad wall of an ability");
        for (int k = 0; k < 2; k++) {
            const int m = l.one<int>();
            if (m < 0 || size_t(m) >= o->mat.size()) throw std::runtime_error("bad material of a wall");
            (k ? w.rim : w.inner) = m;
            readDials(w.dials[k], "a wall");
        }
    }
    for (size_t left = l.count(48); left > 0; left--) {
        Data::Beam& b = o->beams.emplace_back();
        for (std::string* t : {&b.action, &b.air, &b.root, &b.start, &b.hit}) *t = l.text();
        b.lock.x = l.one<float>();
        b.lock.y = l.one<float>();
        b.lock.z = l.one<float>();
        b.share = l.one<float>();
        b.reach = l.one<float>();
        b.every = l.one<float>();
        if (!std::isfinite(b.lock.x) || !std::isfinite(b.lock.y) || !std::isfinite(b.lock.z) || !(b.share >= 0 && b.share <= 1)
            || !(b.reach > 0 && b.reach < 1e6f) || !(b.every >= 0 && b.every < 10))
            throw std::runtime_error("bad beam of an ability");
        b.rootBone = o->arms.bone(b.root.c_str());
        b.startBone = o->arms.bone(b.start.c_str());
        for (size_t n = l.count(12); n > 0; n--) {
            Data::Beam::Drive& drive = b.drives.emplace_back();
            drive.role = l.text();
            drive.size = l.one<int>();
            if (drive.size < 0 || drive.size > 3) throw std::runtime_error("bad number of a beam");
            for (size_t q = l.count(12); q > 0; q--) {
                GlobalPlace g;
                g.mat = l.one<int>();
                g.block = l.one<int>();
                g.at = l.one<int>();
                if (g.mat < 0 || size_t(g.mat) >= o->mat.size() || g.block < 0 || g.block >= 4 || g.at < 0 || g.at >= 65536)
                    throw std::runtime_error("bad place of a beam");
                drive.at.push_back(g);
            }
        }
    }
    for (size_t left = l.count(8); left > 0; left--) {
        Impacts::Curve& c = o->impacts[l.text()];
        for (size_t n = l.count(8); n > 0; n--) {
            const float x = l.one<float>(), y = l.one<float>();
            if (!std::isfinite(x) || !std::isfinite(y)) throw std::runtime_error("bad curve of an impact");
            c.emplace_back(x, y);
        }
    }
    for (size_t left = l.count(16); left > 0; left--) {
        Data::Screen& s = o->screens.emplace_back();
        s.name = l.text();
        s.ahead = l.one<float>();
        if (!(s.ahead > 0 && s.ahead < 1000)) throw std::runtime_error("bad screen of an ability");
        if (l.one<int>()) s.model = readModel(l, d, o->mat.size());
        s.mat = l.one<int>();
        if (s.mat < 0 || size_t(s.mat) >= o->mat.size()) s.mat = -1;  // its material was not read: see the log of the extractor
        readDials(s.dials, "a screen");
    }
    for (size_t left = l.count(12); left > 0; left--) {
        Data::Post& p = o->posts.emplace_back();
        p.name = l.text();
        p.texture = l.one<int>();
        if (p.texture >= int(ts.size())) throw std::runtime_error("bad texture of a post process");
        for (size_t n = l.count(4); n > 0; n--) {
            const float x = l.one<float>();
            if (!std::isfinite(x)) throw std::runtime_error("bad number of a post process");
            p.numbers.push_back(x);
        }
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
    walls_.clear();
    beam_ = -1;
    beamPlaced_ = beamEnds_ = false;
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
    walls_.clear();
    beam_ = -1;
    beamEnds_ = false;
}

// A name that begins with "!" is taken away at once, with what it had already left in the air.
void AbilityView::turnOff(const std::string& name, int id) {
    if (name.starts_with('!')) {
        const std::string n = name.substr(1);
        for (Particles* p : {&mine_, &held_}) p->destroy(n);
        world_.destroy(n + '@' + std::to_string(id % kInWorld));
        return;
    }
    mine_.turnOff(name);
    held_.turnOff(name);
    world_.turnOff(name + '@' + std::to_string(id % kInWorld));
}

// Where each effect of an event goes by its point: "Held" and the bones of the arms (but their "Camera") in the hands; "Ground" and
// "Beam" in the world, following the feet and the beam; the rest on the eyes. size: of the effect in the world.
void AbilityView::effect(const std::string& name, int id, const Vec3& at, const Vec3& way, float size) {
    const std::string there = name + '@' + std::to_string(id % kInWorld);
    bool inHands = false, onEyes = false, onGround = false;
    for (const FxPlace& p : data_->fx.places)
        if (p.action == name)
            (p.point == "Held" ? inHands : p.point == "Ground" || p.point == "Beam" ? onGround : p.point == "Camera" ? onEyes
                : data_->arms.bone(p.point.c_str()) >= 0 ? inHands : onEyes) = true;
    if (inHands) held_.bind(data_, data_->fx, data_->pin, name, false, {});
    if (onEyes) mine_.bind(data_, data_->fx, data_->pin, name, false, {});
    if (onGround) world_.bind(data_, data_->fx, data_->pin, name, false, {});
    Matrix place = dot(way, way) > 1e-6f ? facing(at, way) : Matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, at.x, at.y, at.z, 1};
    for (size_t i = 0; i < 12; i++) place[i] *= size;
    world_.release(data_, data_->fx, data_->pin, there, place, id, true);
    if (!data_->ended.contains(name)) return;
    for (Particles* p : {&held_, &mine_}) p->keep(name);
    world_.keep(there);
}

void AbilityView::play(const std::string& event, Sound* sound, const Ear& ear, int id, const Vec3& at, float strength, const Vec3& way) {
    if (!data_) return;
    if (event == "reset") return quiet(sound);
    if (event == "down") return start(nullptr);
    // what a shot leaves on a wall grows with its distance, as in the game's ScaleDistance
    const auto impact = data_->impacts.find(event);
    effect(event, id, at, way, impact == data_->impacts.end() ? 1 : Impacts::at(impact->second, std::sqrt(dot(at - ear.at, at - ear.at))));
    for (const auto& [events, line] : data_->lines)
        if (std::find(events.begin(), events.end(), event) != events.end()) said.push_back(line);
    const auto found = data_->events.find(event);
    if (found == data_->events.end()) return;
    const Data::Event& e = found->second;
    if (!e.clip.empty()) start(clip(e.clip));
    for (const std::string& n : e.ends) turnOff(n, id);
    for (size_t k = 0; k < data_->beams.size(); k++) {
        const Data::Beam& b = data_->beams[k];
        if (std::find(e.ends.begin(), e.ends.end(), b.action) != e.ends.end() && beam_ == int(k)) beam_ = -1;
        if (event != b.action) continue;
        // its effects were bound on the ground: in the air the first frame swaps them; its hit comes at once
        beam_ = int(k);
        beamAir_ = beamEnds_ = false;
        beamGate_ = {};
    }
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

float AbilityView::beamReach() const { return data_ && beam_ >= 0 ? data_->beams[size_t(beam_)].reach : 0; }

void AbilityView::beamEnd(const Vec3& at) {
    beamEnd_ = at;
    beamEnds_ = true;
}

// SetHiddenInGame of the FXC while the movement mode is falling: the effects of the ground go at once and those of the air begin,
// and the other way when the feet are back on it.
void AbilityView::beamAir(bool air) {
    const Data::Beam& b = data_->beams[size_t(beam_)];
    beamAir_ = air;
    for (Particles* p : {&held_, &mine_, &world_}) p->destroy(air ? b.action : b.air);
    effect(air ? b.air : b.action, 0, {}, {});
}

// The beam that is on: its hit where it ends, at most once every so often, and the numbers of its collection in its materials.
void AbilityView::beam(Renderer& v, const Frame& f, const AbilityKit& kit) {
    if (beam_ < 0) return;
    const Data::Beam& b = data_->beams[size_t(beam_)];
    if (!beamEnds_) {
        // nobody traced it yet: the end of its reach
        const Matrix e = eyeOf(f.cam);
        beamEnd_ = f.cam.eye + Vec3{e[0], e[1], e[2]} * b.reach;
    }
    if (sway_.off != beamAir_) beamAir(sway_.off);
    if (!b.hit.empty() && beamGate_.pass(f.dt, b.every)) effect(b.hit, beamHits_++, beamEnd_, {});
    std::map<std::pair<int, int>, std::vector<float>> blocks;
    for (const Data::Beam::Drive& d : b.drives) {
        std::array<float, 3> value{};
        if (d.role == "start" && beamPlaced_) value = {beamStart_.x, beamStart_.y, beamStart_.z};
        else if (d.role == "end") value = {beamEnd_.x, beamEnd_.y, beamEnd_.z};
        // NormalizeToRange of the magazine from 0 to its size
        else if (d.role == "ammo" && kit.magazine > 0) value[0] = std::clamp(float(kit.ammo) / float(kit.magazine), 0.f, 1.f);
        else continue;
        for (const GlobalPlace& g : d.at) {
            const Paint& p = data_->pin[size_t(g.mat)];
            if (!p.exists || p.normalG[g.block].empty()) continue;
            writeGlobal(blocks.try_emplace({g.mat, g.block}, p.normalG[g.block]).first->second, g.at, d.size, value);
        }
    }
    ID3D11DeviceContext* x = v.ctx();
    for (const auto& [where, now] : blocks) {
        Paint& p = data_->pin[size_t(where.first)];
        auto& living = p.livingG[where.second];
        if (!living) {
            const CD3D11_BUFFER_DESC d(UINT(now.size() * 4), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            if (FAILED(v.dev()->CreateBuffer(&d, nullptr, &living))) continue;
        }
        D3D11_MAPPED_SUBRESOURCE r;
        if (FAILED(x->Map(living.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &r))) continue;
        std::memcpy(r.pData, now.data(), now.size() * 4);
        x->Unmap(living.Get(), 0);
        p.aliveG[where.second] = true;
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
    if (!std::exchange(drawn_, false)) newSway_ = true;
    for (const AbilityEvent& e : events) play(e.name, sound, ear, e.id, e.at, e.strength, e.way);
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

void AbilityView::drawSolid(Renderer& v, const Frame& f, const AbilityKit& kit) {
    if (!data_) return;
    for (Flight& n : flights_) n.t += n.launched ? f.dt : 0;
    std::erase_if(flights_, [](const Flight& n) { return n.t > (n.sticks ? kStays : kTrip); });
    if (kit.walls.empty()) walls_.clear();
    if (flights_.empty() && kit.walls.empty()) return;
    frame(v, f, f.cam, 0);
    pi_.originals.mark = 0;
    drawFlights(v.ctx(), false);
    drawWalls(v, kit);
}

// Each wall with its mesh, made once, and the numbers of its materials as the rules give them now. Both materials are opaque or
// masked: they are drawn with what is solid.
void AbilityView::drawWalls(Renderer& v, const AbilityKit& kit) {
    for (auto& [key, w] : walls_) w.seen = false;
    ID3D11DeviceContext* x = v.ctx();
    BoneMatrices one{};
    one[0] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // the mesh is already in the world
    for (const AbilityWall& a : kit.walls) {
        const auto found = data_->walls.find(a.look);
        if (found == data_->walls.end()) continue;
        const Data::WallLook& look = found->second;
        const auto [at, fresh] = walls_.try_emplace({a.id, a.part});
        Standing& s = at->second;
        s.seen = true;
        if (fresh) {
            const WallMesh m = buildWall(a.feet, look.shape);
            std::vector<MeshVertex> vs;
            for (const WallVertex& w : m.v) {
                MeshVertex& q = vs.emplace_back();
                q.pos = w.pos;
                q.normal = w.normal;
                q.tangent = w.tangent;
                std::copy(&w.uv[0][0], &w.uv[0][0] + 8, &q.uv[0][0]);
            }
            std::vector<uint32_t> all = m.inner;
            all.insert(all.end(), m.rim.begin(), m.rim.end());
            try {
                s.model = bonelessModel(v.dev(), vs, all, {{look.inner, 0, int(m.inner.size())}, {look.rim, int(m.inner.size()), int(m.rim.size())}});
            } catch (const std::exception&) {
                s.model = {};
            }
        }
        if (s.model.sections.empty()) continue;
        // the clock of the materials is the one of the camera block (paintTime): SpawnTime goes back as far as the wall is old
        const auto value = [&](const std::string& role, float& out) {
            if (role == "open") out = paintTime() - a.since;
            else if (role == "way.x") out = a.way.x;
            else if (role == "way.y") out = a.way.y;
            else if (role == "way.z") out = a.way.z;
            else if (role == "tell" && a.tells) out = a.tell;
            else if (role == "dissolve" && a.ending) out = a.dissolve;
            else return false;
            return true;
        };
        for (int k = 0; k < 2; k++) {
            const int m = k ? look.rim : look.inner;
            if (size_t(m) >= data_->pin.size() || !data_->pin[size_t(m)].exists) continue;
            Paint& p = data_->pin[size_t(m)];
            std::vector<float> now = p.normal;
            for (const Data::Dial& d : look.dials[k])
                if (float x0 = 0; value(d.role, x0))
                    for (const auto& [index, times, plus] : d.at)
                        if (size_t(index) < now.size()) now[size_t(index)] = plus + times * x0;
            upload(v, p, now);
        }
        std::vector<int> ending;
        if (a.ending) {
            ending.resize(data_->mat.size());
            std::iota(ending.begin(), ending.end(), 0);
            ending[size_t(look.inner)] = look.rim;
        }
        pi_.draw(x, s.model, one, data_->mat, data_->tex, data_->pin, one[0], false, a.ending ? &ending : nullptr);
    }
    std::erase_if(walls_, [](const auto& w) { return !w.second.seen; });
}

void AbilityView::draw(Renderer& v, const Frame& f, const AbilityKit& kit, const Vec3& feet) {
    if (!data_) return;
    beam(v, f, kit);
    world_.step(f.dt, 0, [&](const std::string& point, Matrix& at) {
        if (point == "Beam" && beam_ >= 0 && beamPlaced_) {
            // on the turn of its bone, at a share of the way from its lock to where it ends
            const Vec3 middle = beamMiddle(beamLock_, beamEnd_, data_->beams[size_t(beam_)].share);
            at = beamRoot_;
            at[12] = middle.x;
            at[13] = middle.y;
            at[14] = middle.z;
            return true;
        }
        at = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, feet.x, feet.y, feet.z, 1};
        return true;
    }, eyeOf(f.cam));
    if (!world_.count() && flights_.empty()) {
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
    drawFlights(x, true);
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

const char* AbilityView::holding(const AbilityKit& kit) const {
    if (*kit.pose()) return kit.pose();
    if (kit.ammo >= 0) return "held";
    return now_ && now_->name.starts_with("smoke") ? "smoke" : "";
}

// As in the program of the arms (FP_Core_AnimGraph), the same one of the weapons: see Weapon::applySway and Weapon::update.
void AbilityView::moves(const Frame& f, const AbilityKit& kit, const Steps& steps) {
    Sway& s = sway_;
    const float pace = steps.pace;
    const bool walks = steps.slowly || steps.crouched, onGround = steps.onGround;
    const float now[2] = {f.cam.yaw / kRad, f.cam.tilt / kRad};
    if (std::exchange(newSway_, false)) {
        s = {};
        s.looked[0] = now[0];
        s.looked[1] = now[1];
        s.off = !onGround;
        layer_ = {};
        movementAlpha_ = 0;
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
    // our choice: the stride clips of a pose (run, walk) advance with the pace of the movement, so the arms keep the speed of the feet
    s.steps += f.dt * std::max(0.f, pace);
    to(s.air, s.off, .1f);
    to(s.moves, going, .3f);
    to(s.slow, walks, .3f);
    // what is held has whole poses, one for each way of moving, .3 s from one to another
    const Clip* land = clip("held.jumpland");
    const float landFor = land ? (land->holds ? land->held.dur : land->arms.dur) : 0.f;
    const int way = s.off ? Jumping : land && s.sinceGround < landFor ? Landing : !going ? Still : walks ? Walking : Running;
    if (way != s.way) {
        s.way = way;
        std::copy(std::begin(s.ways), std::end(s.ways), s.waysFrom);
        s.sinceWay = 0;
    }
    s.sinceWay += f.dt;
    const float x = std::min(1.f, s.sinceWay / .3f), in = x * x * (3 - 2 * x);
    for (int i = 0; i < Ways; i++) s.ways[i] = s.waysFrom[i] + ((i == way ? 1.f : 0.f) - s.waysFrom[i]) * in;

    if (!kit.armsLocomotion()) return;
    // What the game's native code gives the program, as we read it from how the player moves (our choices): in the air it is
    // jumping, going (the same share of the speed as above) walks slowly, crouched or runs.
    using arms_locomotion::Move;
    const Move m = !onGround ? Move::Jump
        : !going             ? (steps.crouched ? Move::CrouchIdle : Move::Idle)
        : steps.crouched     ? Move::CrouchWalk
        : steps.slowly       ? Move::Walk
                             : Move::Run;
    movementAlpha_ = arms_locomotion::chosenMovementAlpha(movementAlpha_, m, f.dt);
    const Clip* landing = clip(std::string(holding(kit)) + ".jumpland");
    layer_.step({.dt = f.dt, .move = m, .jumping = !onGround, .crouched = steps.crouched, .speed = steps.speed,
        .movementAlpha = movementAlpha_, .landLength = landing ? landing->arms.dur : 0.f});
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
    if (kit.armsLocomotion()) {
        // as FP_Core_AnimGraph stacks them: the idle additive and the movement one across SmoothedMovementAdditiveAlpha, then the
        // jump; all of it over the pose at the alpha of ApplyMeshSpaceAdditive_1 (no gun kick back here, and the curves of the clips
        // are not extracted: see docs/NEW_AGENT.md)
        using L = arms_locomotion::Layer;
        const L& y = layer_;
        const float over = arms_locomotion::additiveAlpha(0, 0);
        add("idle", y.idle.time[L::Idle], true, over * y.idleWeight(L::Idle));
        add("idle", y.idle.time[L::CrouchIdle], true, over * y.idleWeight(L::CrouchIdle));
        add("walk", y.movement.time[L::Walk], true, over * y.movementWeight(L::Walk));
        add("run", y.movement.time[L::Run], true, over * y.movementWeight(L::Run));
        add("walk", y.movement.time[L::CrouchWalk], true, over * y.movementWeight(L::CrouchWalk));
        add("jump", y.jump.time[L::Jump], false, over * y.jumpWeight(L::Jump));
        add("jumpland", y.jump.time[L::Land], false, over * y.jumpWeight(L::Land));
    } else {
        const float steps = s.moves * s.moves * (3 - 2 * s.moves) * std::clamp(pace_, 0.f, 1.f);
        add("idle", s.still, true, 1 - steps);
        add("run", s.steps, true, steps * (1 - s.slow));
        add("walk", s.steps, true, steps * s.slow);
        add("jump", s.inAir, false, s.air);
        if (const Clip* c = clip(held + ".jumpland"); c && !s.off && s.sinceGround < c->arms.dur)
            add("jumpland", s.sinceGround, false, std::min(std::clamp((c->arms.dur - s.sinceGround) / .15f, 0.f, 1.f), 1 - s.air));
    }
    // the springs of the camera, as they pull LookAnimSlot1P and Look2AnimSlot1P (no curve turns them off in these clips, and the
    // hands of an ability are never zoomed)
    const float look[2] = {arms_locomotion::lookAlpha(0), arms_locomotion::look2Alpha(0, false)};
    for (size_t i = 0; i < 2; i++)
        for (size_t e = 0; e < 4; e++)
            if (const Clip* c = clip(held + (i ? ".aim2." : ".aim.") + "EWNS"[e])) {
                ::play(d.arms, c->arms, 0, false, s.weight[i][0][e] * look[i], arms);
                if (c->holds) ::play(d.held, c->held, 0, false, s.weight[i][1][e] * look[i], things);
            }
}

void AbilityView::drawHands(Renderer& v, const Frame& f, const Hands& hands, const AbilityKit& kit, const Steps& steps) {
    if (!data_) return;
    const Data& d = *data_;
    drawn_ = true;
    pace_ = steps.pace;
    moves(f, kit, steps);
    t_ += f.dt * (now_ ? now_->rate : 1);
    if (now_ && !now_->repeats && t_ >= now_->arms.dur) {
        if (next_) start(next_);
        else if (kit.ammo >= 0 || *kit.pose()) start(nullptr);
    }

    // what was thrown leaves from where it was in the last image: after a kill the hands are already taking out others
    const auto fromEye = [&](const Matrix& m) { return onScreen(f.cam, {m[12], m[13], m[14]}); };
    for (Flight& n : flights_) {
        if (std::exchange(n.launched, true)) continue;
        if (places_.empty() && beamPlaced_) {
            // A gun without a model (Neon's Overdrive) has no muzzle: its tracers leave from the bone its beam is on, where the game
            // attaches what the arms hold.
            n.from = Vec3{beamRoot_[12], beamRoot_[13], beamRoot_[14]};
        } else if (places_.empty()) {
            // an agent that holds nothing besides the arms shoots from the right hand, below the eyes
            n.from = transformPoint(left_, eyeOf(f.cam));
        } else {
            shown_ = std::clamp(n.which - 1, 0, int(places_.size()) - 1);
            n.from = fromEye(places_[size_t(shown_)]);
            const Matrix& p0 = places_[size_t(shown_)];
            const Matrix e = eyeOf(f.cam);
            const Vec3 d0 = Vec3{p0[12], p0[13], p0[14]} - f.cam.eye;
            left_ = {dot(d0, {e[0], e[1], e[2]}), dot(d0, {e[4], e[5], e[6]}), dot(d0, {e[8], e[9], e[10]})};
        }
        for (const FxPlace& p : d.fx.places)
            if (p.action == names::kTracer) {
                world_.trace(data_, d.fx, d.pin, p, n.from, n.to, 0);
                break;
            }
    }
    // under it all, what the hands do while they only hold
    std::vector<Bone> arms = d.arms.base, things = d.held.base;
    const std::string base = *kit.pose() ? kit.pose() : kit.ammo >= 0 ? "held" : "";
    if (const Clip* c = base.empty() ? nullptr : clip(base)) {
        ::play(d.arms, c->arms, sway_.still, true, 1, arms);
        float sum = 0;
        for (const auto& [name, way, t, repeats] : {std::tuple{"", Still, sway_.still, true}, {".walk", Walking, sway_.steps, true},
                 {".run", Running, sway_.steps, true}, {".jump", Jumping, sway_.inAir, false}, {".jumpland", Landing, sway_.sinceGround, false}}) {
            const Clip* q = clip(base + name);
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
        const float ends = c.repeats || kit.ammo < 0 || c.leaves <= 0 ? 1 : std::clamp((c.arms.dur - t_) / (c.leaves * c.rate), 0.f, 1.f);
        const auto put = [&](const BotClip& b, const Model& m, std::vector<Bone>& pose) {
            // an additive one (Neon's slide, FP_Sprinter_S0_E_CrouchIn) goes over the pose under it, as the game plays it
            std::vector<Bone> own = b.additive ? pose : m.base;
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
    for (int k = 1; k <= d.many; k++) {
        const int bone = d.held.bone(("Knife" + std::to_string(k)).c_str());
        places_.push_back((bone >= 0 ? bones[size_t(bone)] : bones[0]) * socket);
    }
    // our choice: what the hands hold nothing but the arms (Neon): what they throw leaves from the right hand, below the eyes
    if (places_.empty()) left_ = {12.f, -14.f, 40.f};
    posed_ = posed;
    body_ = body;
    // the beam, from the bones of this image: where they show on the screen, for the next one
    beamPlaced_ = false;
    for (const Data::Beam& b : d.beams)
        if (b.rootBone >= 0 && b.startBone >= 0) {
            const Matrix root = posed[size_t(b.rootBone)] * body;
            const Matrix start = posed[size_t(b.startBone)] * body;
            beamRoot_ = root;
            const Vec3 r = onScreen(f.cam, {root[12], root[13], root[14]});
            beamRoot_[12] = r.x;
            beamRoot_[13] = r.y;
            beamRoot_[14] = r.z;
            beamStart_ = onScreen(f.cam, {start[12], start[13], start[14]});
            beamLock_ = onScreen(f.cam, transformPoint(b.lock, root));
            beamPlaced_ = true;
            break;
        }
    held_.step(f.dt, 0, [&](const std::string& point, Matrix& at) {
        if (const int bone = point == "Held" || point == "Camera" ? -1 : d.arms.bone(point.c_str()); bone >= 0) {
            at = posed[size_t(bone)] * body;
            return true;
        }
        at = inHand;
        const Vec3 from = transformPoint(left_, eyeOf(f.cam));
        at[12] = from.x;
        at[13] = from.y;
        at[14] = from.z;
        return true;
    }, eyeOf(f.cam));
    const int first = kit.ammo < 0 ? d.many : d.many - kit.ammo;  // the ones already thrown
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

void AbilityView::drawOver(Renderer& v, const Frame& f, const AbilityKit& kit) {
    if (!data_) return;
    mine_.step(f.dt, 0, [&](const std::string&, Matrix& at) {
        at = eyeOf(f.cam);
        return true;
    }, eyeOf(f.cam));
    std::map<std::string, float> numbers;
    const bool screens = std::any_of(data_->screens.begin(), data_->screens.end(), [&](const Data::Screen& s) {
        return screenNumbers(s.name, kit.sight, numbers);
    });
    if (!mine_.count() && !screens) return;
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
    if (screens) drawScreens(v, f, kit);
    pi_.originals.depth(nullptr, nullptr);
    pi_.originals.scene(nullptr);
}

// The meshes in front of the camera, the farthest first, over everything else and its effects on the eyes (our choice: the game
// sorts them with the rest of what is translucent, and the hands are rarely nearer than 17). They are in the camera's space of
// UE, +Y to the right: the engine's turned over, whose faces the painter turns too. Drawn through the lens of the hands, like the
// effects on the eyes: FullScreen_Overlay (24 by 13.5) at 16.99 ahead fills 70 degrees, the width of that lens.
void AbilityView::drawScreens(Renderer& v, const Frame& f, const AbilityKit& kit) {
    const Matrix eye = eyeOf(f.cam);
    std::vector<const Data::Screen*> order;
    for (const Data::Screen& s : data_->screens) order.push_back(&s);
    std::stable_sort(order.begin(), order.end(), [](const Data::Screen* a, const Data::Screen* b) { return a->ahead > b->ahead; });
    std::map<std::string, float> numbers;
    for (const Data::Screen* s : order) {
        if (s->model.sections.empty() || s->mat < 0 || !screenNumbers(s->name, kit.sight, numbers)) continue;
        Paint& p = data_->pin[size_t(s->mat)];
        if (!p.exists) continue;
        // every axis of a color was tried with the others at 0: a number two of them move takes the sum of what each adds
        std::vector<float> now = p.normal;
        std::vector<bool> set(now.size());
        for (const Data::Dial& d : s->dials)
            if (const auto found = numbers.find(d.role); found != numbers.end())
                for (const auto& [index, times, plus] : d.at)
                    if (const size_t i = size_t(index); i < now.size()) {
                        if (!set[i]) now[i] = plus;
                        set[i] = true;
                        now[i] += times * found->second;
                    }
        upload(v, p, now);
        BoneMatrices one{};
        one[0] = Matrix{1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, s->ahead, 0, 0, 1} * eye;
        pi_.draw(v.ctx(), s->model, one, data_->mat, data_->tex, data_->pin, one[0], true);
    }
}

// Concuss_Post while concussed: its Concuss_Fullscreen is Curve_Global_ConcussedWavy_FullScreen at the level (UpdateMaterialParameters).
void AbilityView::post(Renderer& v, const AbilityKit& kit) const {
    if (!data_ || kit.sight.concuss < 0) return;
    for (const Data::Post& p : data_->posts) {
        if (p.name != "concuss" || p.numbers.size() < 2) continue;
        const float amount = concussion::fullscreen(kit.sight.concuss);
        if (amount <= 0) continue;
        v.post({p.texture >= 0 ? data_->tex[size_t(p.texture)].Get() : nullptr, amount, p.numbers[0], p.numbers[1]});
    }
}

std::string AbilityView::list() const {
    std::ostringstream o;
    o << "clip " << (now_ ? now_->name : "-") << ' ' << t_ << "; world " << world_.list() << "; eyes " << mine_.list() << "; hands " << held_.list();
    return o.str();
}
