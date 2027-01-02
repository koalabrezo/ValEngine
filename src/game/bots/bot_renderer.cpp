#include "game/bots/bot_renderer.h"
#include "game/weapons/clip_pose.h"
#include <cstring>

// Where a bone of the model is, in the place of the model.
static bool placeOf(const Model& m, int bone, Matrix& at) {
    if (bone < 0) return false;
    at = matrix(m.base[size_t(bone)]);
    for (int o = m.parents[size_t(bone)]; o >= 0; o = m.parents[size_t(o)]) at = at * matrix(m.base[size_t(o)]);
    return true;
}

BotClip readClip(FileReader& l, size_t bones, int bodies) {
    BotClip a;
    a.additive = l.one<int>();
    a.dur = l.one<float>();
    const int frames = l.one<int>();
    a.bones.resize(l.count(4));
    for (int& o : a.bones) o = l.one<int>();
    if (frames <= 0 || a.bones.size() > bones || !std::is_sorted(a.bones.begin(), a.bones.end())
        || (!a.bones.empty() && (a.bones[0] < 0 || size_t(a.bones.back()) >= bones)))
        throw std::runtime_error("bad animation");
    for (int body = 0; body < bodies; body++)
        for (int f = 0; f < frames; f++) {
            a.frames[body].emplace_back(a.bones.size());
            l.copy(a.frames[body].back().data(), a.bones.size() * sizeof(Bone));
        }
    return a;
}

bool BotRenderer::init(Renderer& v, const std::wstring& file, BotSkeleton& skeleton, std::string& error) try {
    FileReader l = openLook(file, kVersion);
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, mat_);
    readPaints(l, pt, mat_.size(), ts.size());
    body_ = readModel(l, v.dev(), mat_.size());
    if (l.one<int>() != kBotGuns) throw std::runtime_error("bad number of weapons");
    for (int k = 0; k < kBotGuns; k++) {
        Gun& g = guns_[size_t(k)];
        const std::string name = l.text();
        if (name != gunName(BotGun(k))) throw std::runtime_error("weapons out of order");
        g.model = readModel(l, v.dev(), mat_.size());
        const auto piece = [&](const std::string& bone, float scale) {
            const int at = g.model.bone(bone.c_str());
            if (l.one<int>() == 0) return;
            Model m = readModel(l, v.dev(), mat_.size());
            if (at >= 0) g.pieces.push_back({std::move(m), at, scale});
        };
        piece("Magazine_Main", 1);
        for (int left = l.one<int>(); left > 0; left--) {
            const std::string bone = l.text();
            piece(bone, l.one<float>());
        }
        for (BotClip* c : {&g.reload, &g.shot})
            if (l.one<int>()) *c = readClip(l, g.model.names.size(), 1);
        const float from = l.one<float>(), until = l.one<float>();
        if (until > from) skeleton.reloadLoops[name] = {from, until};
        g.silenced = l.one<int>() != 0;
    }
    const size_t n = l.count(8);
    if (!n || n > kMaxBones) throw std::runtime_error("bad skeleton");
    for (size_t i = 0; i < n; i++) {
        skeleton.names.push_back(l.text());
        skeleton.parents.push_back(l.one<int>());
        if (skeleton.parents[i] >= int(i)) throw std::runtime_error("bones out of order");
    }
    for (auto& b : skeleton.base) {
        b.resize(n);
        l.copy(b.data(), n * sizeof(Bone));
    }
    skeleton.boxes.resize(l.count(36));
    for (auto& c : skeleton.boxes) {
        l.copy(&c, 36);
        if (c.bone < 0 || size_t(c.bone) >= n || c.region < 0 || c.region > 2) throw std::runtime_error("bad hitbox");
    }
    static_assert(sizeof(Hitbox) == 36 && sizeof(Bone) == 40);
    for (size_t k = l.count(16); k--;) skeleton.clips.push_back(readClip(l, n, 2));
    for (size_t k = l.count(8); k--;) {
        const std::string name = l.text();
        const int which = l.one<int>();
        if (which < 0 || size_t(which) >= skeleton.clips.size()) throw std::runtime_error("bad animation");
        skeleton.clipNames[name] = size_t(which);
    }
    for (const char* name : {"Idle_LB", "VandalIdlePose_UB", "RunN_LB", "Death_Body_Front"})
        if (!skeleton.clip(name)) throw std::runtime_error(std::string("missing animation ") + name);
    sounds = readEvents(l);
    if (sounds.size() != 3) throw std::runtime_error("missing hit sounds");
    for (size_t g = 0; g < kBotGuns; g++) {
        const std::vector<SoundEvent> one = readEvents(l);
        if (one.size() != 1) throw std::runtime_error("missing shot sound");
        shot.push_back(one[0]);
        curves[g].assign(shot[g].voices.size(), std::vector<float>(41));
        for (auto& c : curves[g]) l.copy(c.data(), 164);
    }
    const auto hand = std::find(skeleton.names.begin(), skeleton.names.end(), "R_WeaponPoint");
    hand_ = hand == skeleton.names.end() ? -1 : int(hand - skeleton.names.begin());
    for (Gun& g : guns_) {
        g.root = g.model.bone("Root");
        if (hand_ < 0 || g.root < 0) throw std::runtime_error("missing bot bones");
        Matrix m{};
        g.barrel = placeOf(g.model, g.model.bone("Muzzle"), m) ? Vec3{m[12], m[13], m[14]} : Vec3{60, 0, 9};
        if (g.silenced)
            for (const Gun::Piece& p : g.pieces)
                if (placeOf(g.model, p.bone, m) && g.model.names[size_t(p.bone)] == "Barrel")
                    g.barrel = transformPoint({p.model.largest.x * p.scale, 0, 0}, m);
    }
    tex_ = createTextures(v.dev(), ts);
    pin_ = Paints::create(v.dev(), pt, tex_);
    pi_.init(v.dev());
    auto c = [](HRESULT hr) { if (FAILED(hr)) throw std::runtime_error("Direct3D refused a bot resource"); };
    const auto bv = compileModel("vsC", "vs_5_0"), bp = compileModel("psC", "ps_5_0");
    c(v.dev()->CreateVertexShader(bv->GetBufferPointer(), bv->GetBufferSize(), nullptr, &vsC_));
    c(v.dev()->CreatePixelShader(bp->GetBufferPointer(), bp->GetBufferSize(), nullptr, &psC_));
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = bd.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    c(v.dev()->CreateBlendState(&bd, &bl_));
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
    zd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    c(v.dev()->CreateDepthStencilState(&zd, &ds_));
    bones_ = skeleton.names;
    ok_ = true;
    return true;
}

catch (const std::exception& e) {
    error = e.what();
    return false;
}

// The agent copies the shared body bone by bone, by name. A bone only it has, such as a strap, stays still on the one above it, and so
// does everything on the head.
BoneMatrices BotRenderer::copyPose(const Model& m, std::vector<int>& from, const std::vector<Matrix>& core) const {
    if (from.size() != m.names.size()) {
        from.clear();
        for (const std::string& n : m.names) {
            const auto i = std::find(bones_.begin(), bones_.end(), n);
            from.push_back(i == bones_.end() ? -1 : int(i - bones_.begin()));
        }
        // each one has its own face: the features of the shared head, in their places, would leave the mouth open
        std::vector<char> onHead(m.names.size());
        for (size_t i = 0; i < m.names.size(); i++)
            if (const int p = m.parents[i]; p >= 0 && (onHead[size_t(p)] || m.names[size_t(p)] == "Head")) onHead[i] = 1, from[i] = -1;
    }
    std::vector<Matrix> g(from.size());
    BoneMatrices r{};
    for (size_t i = 0; i < g.size(); i++) {
        g[i] = from[i] >= 0 ? core[size_t(from[i])] : m.parents[i] < 0 ? matrix(m.base[i]) * core[0]
            : matrix(m.base[i]) * g[size_t(m.parents[i])];
        r[i] = m.inverse[i] * g[i];
    }
    return r;
}

// The weapon follows the hand by its root; the reload and the shot move its parts, and the pieces go with the bones they are on.
void BotRenderer::drawGun(ID3D11DeviceContext* x, const Gun& gun, const Bot& b, const Matrix& hand) {
    std::vector<Bone> pose = gun.model.base;
    if (b.tFlash >= 0 && b.tFlash < gun.shot.dur) play(gun.model, gun.shot, b.tFlash, false, 1, pose);
    if (b.alive && b.motion.reload >= 0 && b.motion.reload < gun.reload.dur) play(gun.model, gun.reload, b.motion.reload, false, 1, pose);
    pose[size_t(gun.root)] = gun.model.base[size_t(gun.root)];
    std::vector<Matrix> g(pose.size());
    BoneMatrices os{};
    for (size_t i = 0; i < g.size(); i++) {
        g[i] = gun.model.parents[i] < 0 ? matrix(pose[i]) * hand : matrix(pose[i]) * g[size_t(gun.model.parents[i])];
        os[i] = gun.model.inverse[i] * g[i];
    }
    for (bool t : {false, true}) pi_.draw(x, gun.model, os, mat_, tex_, pin_, hand, t);
    for (const Gun::Piece& p : gun.pieces) {
        const Matrix on = Matrix{p.scale, 0, 0, 0, 0, p.scale, 0, 0, 0, 0, p.scale, 0, 0, 0, 0, 1} * g[size_t(p.bone)];
        os.fill(on);
        for (bool t : {false, true}) pi_.draw(x, p.model, os, mat_, tex_, pin_, on, t);
    }
}

bool BotRenderer::loadCache(Renderer& v, const std::filesystem::path& file) try {
    FileReader data = openLook(file, "NFB1");
    pivot_ = data.one<Vec3>();
    std::vector<TextureCpu> textures;
    readMaterials(data, textures, cacheMaterials_);
    auto mesh = readModel(data, v.dev(), cacheMaterials_.size());
    if (mesh.names.size()!=2 || data.p!=data.b.size()) return false;
    cacheTextures_ = createTextures(v.dev(),textures);
    cache_ = std::move(mesh);
    return true;
} catch (const std::exception&) {
    return false;
}

bool BotRenderer::drawCache(Renderer& v, const Camera& view, Vec3 p, float hinge) {
    if (!cache_.vb) return false;
    ModelFrame q{};
    cameraMatrix(view,v.aspect(),q.vp);
    std::memcpy(q.eye,&view.eye,12);
    q.sun[0]=-.35f;
    q.sun[1]=-.65f;
    q.sun[2]=.67f;
    q.sun[3]=1;
    q.light[0]=1.7f;
    q.light[1]=2.f;
    q.light[2]=1;
    auto* x=v.ctx();
    pi_.bind(x);
    pi_.models(x);
    pi_.climb(x,pi_.cb.Get(),&q,sizeof q);
    BoneMatrices pose{};
    const float s=std::sin(hinge), c=std::cos(hinge);
    pose[0]={1,0,0,0,0,1,0,0,0,0,1,0,p.x,p.y,p.z,1};
    pose[1]={1,0,0,0,0,c,s,0,0,-s,c,0,p.x,p.y+pivot_.y*(1-c)+pivot_.z*s,p.z+pivot_.z*(1-c)-pivot_.y*s,1};
    pi_.draw(x,cache_,pose,cacheMaterials_,cacheTextures_,{},pose[0],false);
    return true;
}

// The cache displays a complete weapon in the world, including the magazine and attachments.
void BotRenderer::prize(Renderer& v, const Camera& view, BotGun id, Vec3 point, float angle, float scale) {
    if (!ok_) return;
    auto* ctx = v.ctx();
    const Gun& gun = guns_[size_t(id)];
    ModelFrame q{};
    cameraMatrix(view,v.aspect(),q.vp);
    std::memcpy(q.eye,&view.eye,12);
    q.sun[1] = -.7f;
    q.sun[2] = .7f;
    q.sun[3] = 1;
    q.light[0] = 1.9f;
    q.light[1] = 2.4f;
    q.light[2] = 1;
    pi_.bind(ctx);
    pi_.models(ctx);
    pi_.climb(ctx,pi_.cb.Get(),&q,sizeof q);
    const float x = scale*std::cos(angle), y = scale*std::sin(angle);
    const Vec3 mid = (gun.model.largest+gun.model.smallest)*.5f;
    const Matrix m{x,y,0,0,-y,x,0,0,0,0,scale,0,point.x-x*mid.x+y*mid.y,point.y-y*mid.x-x*mid.y,point.z-scale*mid.z,1};
    PaintFrame frame;
    frame.cam = view;
    frame.aspect = v.aspect();
    frame.width = v.width();
    frame.height = v.height();
    frame.sun = {0,-.7f,.7f};
    frame.air({1.2f,1.3f,1.6f});
    pi_.originals.frame(ctx, frame);
    drawGun(ctx,gun,{},m);
}

void BotRenderer::draw(Renderer& v, const Bots& bots, float k, const Camera& cam, const Light& light, const World& world,
    const Vec3& sun, bool hasSun, const AirLight& air, ID3D11ShaderResourceView* reflection, float dt) {
    if (!ok_) return;
    ID3D11DeviceContext* x = v.ctx();
    ModelFrame q{};
    cameraMatrix(cam, v.aspect(), q.vp);
    std::memcpy(q.eye, &cam.eye, 12);
    std::memcpy(q.sun, &sun, 12);
    q.light[0] = light.sun;
    q.light[1] = light.ambient;
    q.light[2] = light.exposure;
    pi_.bind(x);
    pi_.models(x);
    const float cg = std::cos(cam.yaw), sg = std::sin(cam.yaw);
    const float cp = std::cos(cam.tilt), sp = std::sin(cam.tilt);
    const Matrix eye{cg * cp, sg * cp, sp, 0, -sg, cg, 0, 0, -cg * sp, -sg * sp, cp, 0, cam.eye.x, cam.eye.y, cam.eye.z, 1};
    struct Flash {
        Vec3 p;
        float t, spin;
    };
    std::vector<Flash> flashes;
    // the first one is the body of the player
    static const std::vector<Paint> infectedShader;
    const size_t all = bots.list.size() + 1;
    if (sun_.size() < all) sun_.resize(all);
    for (size_t which = 0; which < all; which++) {
        if (!which && !bots.fallen) continue;
        const Bot& b = which ? bots.list[which - 1] : *bots.fallen;
        if (!b.exists) continue;
        const Vec3 d = b.j.pos - cam.eye;
        if (d.x * cg + d.y * sg < -250)
            continue;  // behind the camera
        const Vec3 chest = b.j.pos + Vec3{0, 0, 130};
        // looking for the sun through a whole map is slow: again only after some steps
        SunSeen& seen = sun_[which];
        if (const Vec3 moved = chest - seen.from; !seen.known || dot(moved, moved) > 25 * 25)
            seen = {chest, hasSun && world.raycast(chest, chest + sun * 30000).found ? 0.f : 1.f, true};
        q.sun[3] = seen.sun;
        q.light[3] = b.motion.infected ? 1.f + b.motion.lunge : 0.f;
        pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
        PaintFrame qp;
        qp.cam = cam;
        qp.aspect = v.aspect();
        qp.width = v.width();
        qp.height = v.height();
        qp.air(air.at(b.j.pos + Vec3{0, 0, AirLight::kAboveFeet}));
        qp.sun = sun;
        qp.sunColor = Vec3{1, .9f, .75f} * (light.sun * (.2f + .8f * q.sun[3]));
        qp.reflection = reflection;
        pi_.originals.frame(x, qp);
        const Matrix pe{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, b.j.pos.x, b.j.pos.y, b.j.pos.z, 1};
        const auto g = bots.bones(b, k);
        const AgentBody* agent = agents.at(b.agent);
        const Model& body = agent ? agent->model : body_;
        const auto& bodyMaterials = agent ? agent->mat : mat_;
        const auto bodyBones = copyPose(body, agent ? agent->from : from_, g);
        for (bool t : {false, true})
            pi_.draw(x, body, bodyBones, bodyMaterials, agent ? agent->tex : tex_, b.motion.infected ? infectedShader : agent ? agent->pin : pin_, pe, t);
        const Gun& gun = guns_[size_t(b.gun)];
        const Matrix hand = gun.model.inverse[size_t(gun.root)] * g[size_t(hand_)];
        if (const auto& held = b.plants ? planter : defuser; (b.plants || b.defuses) && held.model) {
            // it hangs from the hand by its root too, and never moves
            const Matrix place = held.model->inverse[size_t(std::max(0, held.model->bone("Root")))] * g[size_t(hand_)];
            BoneMatrices os{};
            os.fill(place);
            for (bool t : {false, true}) pi_.draw(x, *held.model, os, *held.mat, *held.tex, *held.pin, place, t);
        } else if (!b.motion.infected) drawGun(x, gun, b, hand);
        if (!b.motion.infected && agent && !agent->fx.places.empty()) {
            if (worn_.size() < all) worn_.resize(all);
            auto& worn = worn_[which];
            if (!worn || worn->agent.get() != agent) {
                worn = std::make_unique<Worn>();
                worn->agent = agents.share(b.agent);
                worn->fx.init(v.dev());
                worn->fx.bind(worn->agent, agent->fx, agent->pin, names::kAlways, false, {});
            }
            // the face goes out with the character
            if (!b.alive) worn->fx.clear();
            else if (!worn->fx.has(names::kAlways)) worn->fx.bind(worn->agent, agent->fx, agent->pin, names::kAlways, false, {});
            worn->fx.step(dt, 0, [&](const std::string& point, Matrix& m) {
                const auto i = std::find(bones_.begin(), bones_.end(), point);
                if (i == bones_.end()) return false;
                m = g[size_t(i - bones_.begin())];
                return true;
            }, eye);
            worn->fx.draw(v, pi_.originals, cam);
            pi_.bind(x);
            pi_.models(x);
        }
        if (b.alive && highlight.on && highlight.strength > 0) {
            // game colors, in linear light and 2.5 times stronger
            static const Vec3 colors[] = {{2.5f, .0631f, 0}, {.9907f, .0053f, 1.9374f}, {2.5f, 2.5f, 0}};
            const Vec3 color = b.motion.infected ? Vec3{3.f,.012f,.28f} : b.ally ? Vec3{.02f, 2.1f, 1.65f} : colors[std::clamp(highlight.color, 0, 2)];
            const float pes = b.ant.pos.z + (b.j.pos.z - b.ant.pos.z) * k,
                r[8] = {color.x, color.y, color.z, highlight.strength, highlight.width, highlight.distant ? 1.f : 0.f, pes, 0};
            std::memcpy(q.mark, r, sizeof r);
            pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
            pi_.highlight(x, body, bodyBones, bodyMaterials);
            // not the weapon: in the game only the material of the characters has it
        }
        if (b.alive && b.tFlash < .045f)
            flashes.push_back({transformPoint(gun.barrel, hand), b.tFlash, float(b.nShot) * 2.4f});
    }
    if (flashes.empty()) return;
    x->OMSetDepthStencilState(ds_.Get(), 0);
    x->OMSetBlendState(bl_.Get(), nullptr, ~0u);
    x->IASetInputLayout(nullptr);
    x->VSSetShader(vsC_.Get(), nullptr, 0);
    x->PSSetShader(psC_.Get(), nullptr, 0);
    for (const auto& c : flashes) {
        // 28 uu radius in the world
        const Vec3 d = c.p - cam.eye;
        const float dist = std::max(30.f, std::sqrt(dot(d, d))),
            data[8] = {c.p.x, c.p.y, c.p.z, 28 / dist * v.aspect() / std::tan(cam.fovH * .00872664626f), c.spin, 1 - c.t / .045f,
            0, 1 / v.aspect()};
        std::memcpy(q.mark, data, sizeof data);
        pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
        x->Draw(6, 0);
    }
    x->OMSetBlendState(nullptr, nullptr, ~0u);
}
