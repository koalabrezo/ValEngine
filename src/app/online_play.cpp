// A match of a server in the hands of whoever plays: getting in, what its news do to the image and the sound, and the list of servers.
// What decides is the server; the rules of this side are in net/online_match.h.
#include "app/app.h"
#include "game/ui/language.h"
#include "net/stage.h"
#include <algorithm>
#include <cmath>

using wire::Event;

OnlineMatch* App::online() const { return onlineMatch; }

const char* App::whyOut(wire::No why) {
    switch (why) {
        case wire::No::Protocol: return tr("That server has another version. Update ValEngine, or ask its owner to update it.");
        case wire::No::Full: return tr("The server is full.");
        case wire::No::Password: return tr("Wrong password.");
        case wire::No::Files: return tr("Your copy of this map is not the same as the one of the server. Update ValEngine and read the maps again.");
        case wire::No::Map: return tr("The server plays a map that you have not added yet.");
        case wire::No::Kicked: return tr("You were taken out of the server.");
        case wire::No::Silent: return tr("The server does not answer.");
        case wire::No::Ping: return tr("Your ping is too high for this server.");
        default: return tr("The server closed.");
    }
}

// Back to the list, which says why.
void App::leaveServer(const std::string& why) {
    if (OnlineMatch* m = online()) m->link.leave();
    program.serverNotice = why;
    program.onServers = true;
    go(L"Menu");
}

void App::playOnline(const OnlineTarget& where) {
    if (!deathmatchView.isReady()) deathmatchView.init(renderer, dataFolder / L"Deathmatch.dm", deathmatchError);
    auto starts = deathmatchView.starts(textOf(level.name));
    if (starts.empty()) return leaveServer(tr("The deathmatch of this map could not be read from your VALORANT."));
    if (!onlineSocket.open(0)) return leaveServer(tr("Windows did not give a connection to the game."));
    drillFile.clear();
    editor.reset();
    bots.pilot = nullptr;
    target = where;
    parts.openForAll();
    const uint64_t files = makeStage(textOf(level.name), level.world(), level.map.fallZones, std::move(starts), statsFile)->files;
    auto m = std::make_unique<OnlineMatch>(level.world(), [this](ByteView b) { onlineSocket.send(target.at, b); });
    m->arm(statsOf);
    m->link.files = [this, files](const std::string& map) { return map == textOf(level.name) ? std::optional(files) : std::nullopt; };
    onlineMatch = m.get();
    drill = std::move(m);
    settings.botsEnabled = 1;
    changeMatch(nullptr);
    placeParts();
    drillTitle = where.name;
    lived = false;
    life = 0;
    diedAt = time - 60;
    onlineMatch->link.begin(where.player, where.password, now(), where.watch);
    chat.say(ChatLog::Channel::System, tr("Joining ") + where.name + "...", time);
    ui.menuOpen = ui.shopOpen = false;
}

// Once per frame, before anything else: what came, and what it changes here.
void App::pollOnline() {
    OnlineMatch* m = online();
    if (!m) return;
    std::array<uint8_t, 2048> b;
    Address from;
    const bool wasIn = m->isIn();
    for (int k = 0; k < 512; k++) {
        const size_t n = onlineSocket.receive(from, b);
        if (!n) break;
        if (from == target.at) m->link.got({b.data(), n}, now());
    }
    m->update(now());
    if (m->link.state() == Link::Out) return leaveServer(whyOut(m->link.why()));
    if (!m->isIn()) return;
    if (!wasIn) chat.say(ChatLog::Channel::System, tr("You are in. /help shows the commands of the server, and /team writes only to your side."), time);
    if (m->link.map() != textOf(level.name)) {
        // the next map of the same server
        const OnlineTarget again = target;
        const auto known = std::find_if(gameMaps().begin(), gameMaps().end(), [&](const auto& q) { return textOf(q.first) == m->link.map(); });
        std::error_code e;
        if (known == gameMaps().end() || !std::filesystem::exists(dataFolder / (known->first + L".map"), e)) return leaveServer(whyOut(wire::No::Map));
        m->link.leave();
        go(known->first);
        program.next->online = again;
        return;
    }
    onlineNews();
    const wire::Snapshot& s = m->state();
    const bool born = m->correct(player, bots);
    if (born) {
        previousPlayer = shown = player;
        yaw = s.yaw;
        pitch = 0;
        bots.rise();
        botRenderer.letGo();
        matchMoment.toldShop = false;
        if (weapon.ready()) weapon.reset();
        bulletsOff = 0;
    }
    if (!s.alive && life > 0 && alive && teams() && (s.wait > 0 || !lived)) life = 0, diedAt = time;  // another round: it comes back at once
    else if (!s.alive && life > 0 && alive) {
        // nobody said who: it was the map
        life = 0;
        die(Body, {std::cos(yaw), std::sin(yaw), 0});
        const bool blast = s.retake && s.retake->state == Spike::Exploded;
        if (blast) spikeView.killsPlayer(hasSound ? &sound : nullptr);
        chat.say(ChatLog::Channel::Match, blast ? tr("Killed by the explosion") : tr("Killed by the fall"), time);
    }
    if (s.alive) lived = true;
    if (teams() && life <= 0 && bots.fallen && time - diedAt > 2.2) bots.rise();
    if (s.alive) life = float(s.health);
    if (s.alive && s.gun < kBotGuns && !request.reading && hand != 2) {
        // the one the server says is in the hands; what was just bought takes the time of the way there and back
        if (wantedWeapon == gunName(BotGun(s.gun))) gunOff = 0;
        else if ((gunOff += dt) > (born ? .5f : 1.f)) use(gunName(BotGun(s.gun)), skinInUse[gunName(BotGun(s.gun))]), gunOff = 0;
    }
    if (s.alive && weapon.ready() && weapon.name() == gunName(BotGun(s.gun))) {
        // the ones still on their way to the server are not in its number
        weapon.reserve = s.reserve;
        if (weapon.bullets == s.bullets || fireAsked) bulletsOff = 0;
        else if ((bulletsOff += dt) > .4f) weapon.bullets = s.bullets, bulletsOff = 0;
    }
    for (const wire::Shot& q : std::exchange(m->link.shots, {})) {
        if (q.who == m->me() || q.who >= bots.list.size() || q.gun >= kBotGuns) continue;
        Bot& who = bots.list[q.who];
        if (int(q.who) == watching && inEyes()) {
            // the weapon on the screen shoots it
            shotsSeen = std::min(shotsSeen + 1, 3);
            who.nShot++;
            continue;
        }
        who.tFlash = 0;
        who.nShot++;
        BotShot t;
        t.from = q.from, t.dir = q.dir, t.dist = q.dist;
        t.who = q.who, t.agent = who.agent, t.gun = BotGun(q.gun);
        t.foe = Bot::kNobody;
        bots.shots.push_back(t);
    }
}

void App::onlineNews() {
    OnlineMatch* m = online();
    const auto agentAt = [&](int place) { return place >= 0 && size_t(place) < bots.list.size() ? bots.list[size_t(place)].agent : -1; };
    const auto placeName = [&](int place) {
        if (wire::isWatcher(place)) return m->link.names()[size_t(place)] + tr(" (watching)");
        return fighterOf(m->fighterOf(place)).name;
    };
    // what a server says costs a file and a place on the screen: no more than anybody could read
    heardLines = std::min(20.f, heardLines + float(dt) * 5);
    const auto say = [&](ChatLog::Channel channel, const std::string& text) {
        if (text.empty() || heardLines < 1) return;
        heardLines--;
        chat.say(channel, text, time);
    };
    for (const Event& e : std::exchange(m->happened, {})) {
        const bool head = e.flags & 1, wall = e.flags & 2, kills = e.flags & 4;
        const BotGun gun = e.gun < kBotGuns ? BotGun(e.gun) : BotGun::Vandal;
        switch (e.kind) {
            case Event::Struck: {
                Hit h;
                h.found = true, h.killed = kills;
                h.damage = e.amount, h.region = head ? Head : Body;
                h.who = -1, h.agent = agentAt(e.who);
                const Vec3 d = e.at - camera.eye;
                h.dist = std::sqrt(dot(d, d));
                hitEffect(h, e.at, d * (1 / std::max(1.f, h.dist)), 1);
                sound.play(botRenderer.sounds[head ? 1 : 0]);
                scoreboard.kill(h);
                break;
            }
            case Event::Hurt: {
                lastHurt = {e, now()};
                if (!alive) break;
                player.tag(wall ? Tag::ThroughWall : Tag::Bullet);
                measures.damageTaken += e.amount;
                if (!botRenderer.isSilenced(gun)) gameHud.danger(int(e.who), e.at, time);
                gameHud.hurt(e.at, time);
                if (narrates()) narrator.say(sound, kills ? narration.died() : narration.hurt(e.amount));
                break;
            }
            case Event::Killed: {
                const int by = m->fighterOf(e.who), who = m->fighterOf(e.other);
                if (spectates()) watchedKilled(e.who, e.other);
                if (by == 0 && who > 0) {
                    Hit h;
                    h.found = h.killed = true;
                    h.region = head ? Head : Body;
                    h.agent = agentAt(e.other), h.who = int(e.other);
                    if (e.other < bots.list.size()) {
                        const Vec3 d = bots.list[e.other].j.pos - player.pos;
                        h.dist = std::sqrt(dot(d, d));
                    }
                    Weapon::match.victim = botRenderer.agents.portrait(h.agent);
                    celebrateKill(weapon, head);
                    gameHud.killed({fighterOf(0), fighterOf(who), gunName(gun), head, wall, Weapon::match.inRound}, time);
                    narrateKill(h, false);
                    break;
                }
                gameHud.killed({fighterOf(by), fighterOf(who), by == who ? "Fall" : gunName(gun), head, wall}, time);
                if (who != 0) {
                    if (const AgentBody* a = narrates() ? botRenderer.agents.at(agentAt(e.other)) : nullptr; a && e.other < bots.list.size()) {
                        const Vec3 at = bots.list[e.other].j.pos, away = at - camera.eye;
                        narrator.deathOf(sound, a->file, std::sqrt(dot(away, away)), directionOf(at, camera.eye));
                    }
                    break;
                }
                if (life <= 0) break;
                life = 0;
                Vec3 dir{std::cos(yaw), std::sin(yaw), 0};
                const bool knows = lastHurt && lastHurt->first.who == e.who && now() - lastHurt->second < 1;
                if (knows) {
                    const Vec3 d = camera.eye - lastHurt->first.at;
                    dir = d * (1 / std::max(1.f, std::sqrt(dot(d, d))));
                }
                die(head ? Head : Body, dir);
                if (by == who) chat.say(ChatLog::Channel::Match, tr("Killed by the fall"), time);
                else chat.say(ChatLog::Channel::Match, tr("Killed by ") + placeName(e.who) + tr(" with the ") + tr(gunName(gun)), time);
                break;
            }
            case Event::Who:
                if (e.who != m->me() && !e.text.empty()) say(ChatLog::Channel::Server, e.text + tr(" joined"));
                break;
            case Event::Gone: say(ChatLog::Channel::Server, e.text.empty() ? tr("Someone left") : e.text + tr(" left")); break;
            case Event::Chat: if (!e.text.empty()) say(e.flags & 1 ? ChatLog::Channel::Team : ChatLog::Channel::All, placeName(e.who) + ": " + e.text); break;
            case Event::Notice: say(ChatLog::Channel::Server, e.text); break;
            default: break;
        }
    }
}

// In the place of the steps of a match of this computer. The steps of the player are said to the server, which plays them too.
void App::stepOnline(Command c, const MovementSettings& mov) {
    OnlineMatch* m = online();
    bots.rules = Deathmatch::place().bots;
    bots.rules.living = Room::kMostPlaces;
    bots.rules.playerOut = true;
    bots.rules.respawn = 0;
    const bool shows = botRenderer.isReady() && botRenderer.agents.ready(bots.rules.living);
    reloadAsked |= clicked[ActReload];
    const bool fires = (test.on ? testFires() : valid[ActFire] && !ui.shopOpen) && triggerReleased;
    fireAsked |= fires;
    for (; stepTime >= kStep; stepTime -= kStep) {
        previousPlayer = player;
        c.jump = std::exchange(jumpRequested, false);
        holdDefuse(c);
        RoomInput i;
        i.use = defuse.since >= 0 && defuse.leaves < 0;
        i.forward = c.forward, i.side = c.side, i.yaw = yaw, i.pitch = pitch;
        i.jump = c.jump, i.crouch = c.crouch, i.walk = c.walk;
        i.fire = std::exchange(fireAsked, fires);
        i.reload = std::exchange(reloadAsked, false);
        i.aim = weapon.aiming() > .5f;
        i.knife = hand == 2;
        for (int g = 0; g < kBotGuns; g++)
            if (wantedWeapon == gunName(BotGun(g)) && g != m->state().gun) i.buys = g;
        m->move(player, i, bots);
        if (alive) playSteps(c, mov);
        m->follow(bots);
        Player away;
        away.pos = {0, 0, -1e5f};
        if (shows) bots.step(level.world(), away, settings.mov), bots.dressAll();
        bots.stepFallen(level.world(), player, kStep);
    }
    m->link.flush(now());
}

// The one of this side who is seen while dead; the next one with the key that fires. Null: nobody is left.
const Bot* App::watched() const {
    const size_t i = size_t(watching);
    return watches() && i < bots.list.size() && bots.list[i].alive && (spectates() || online()->mate(i)) ? &bots.list[i] : nullptr;
}

// The camera goes behind one of this side, or over the spike when nobody is left.
void App::watchOthers() {
    if (!watches()) return;
    if (spectates()) return spectate();
    if (!watched() || clicked[ActFire])
        for (size_t k = 0; k < bots.list.size(); k++) {
            watching = (watching + 1) % int(bots.list.size());
            if (watched()) break;
        }
    Vec3 target;
    if (const Bot* b = watched()) target = b->ant.pos + (b->j.pos - b->ant.pos) * drawAlpha + Vec3{0, 0, b->j.eye + 20};
    else if (const Spike* s = spikeHere()) target = s->pos() + Vec3{0, 0, 180};
    else return;
    lookAround(target, 230);
}

void App::lookAround(const Vec3& target, float kArm) {
    constexpr float kProbe = 12;
    camera.fovH = 103;
    camera.yaw = yaw;
    camera.tilt = std::clamp(pitch, -1.3f, 1.3f);
    const Vec3 back{-std::cos(camera.yaw) * std::cos(camera.tilt), -std::sin(camera.yaw) * std::cos(camera.tilt), -std::sin(camera.tilt)};
    const RayHit wall = level.world().raycast(target, target + back * (kArm + kProbe));
    camera.eye = target + back * (wall.found ? std::max(0.f, (kArm + kProbe) * wall.t - kProbe) : kArm);
}

// Over the heads of this side, through the walls: who they are. And what is going on, for who is dead.
void App::hudTeams() {
    const OnlineMatch& m = *online();
    HudArt& art = gameHud.art;
    const bool all = spectates();
    const HudColor ours{.37f, .9f, .75f, 1}, theirs{1, .4f, .45f, 1}, white{1, 1, 1, .95f}, dark{0, 0, 0, .55f};
    for (size_t i = 0; i < bots.list.size(); i++) {
        const Bot& b = bots.list[i];
        float x = 0, y = 0;
        if (!b.alive || (!all && !m.mate(i)) || (&b == watched() && !(all && target.view == OnlineTarget::Free)) || !mods.bridge.onScreen(b.ant.pos + (b.j.pos - b.ant.pos) * drawAlpha + Vec3{0, 0, b.j.height + 24}, x, y)) continue;
        const std::string name = fighterOf(int(i) + 1).name;
        const float wide = art.measure(HudArt::Medium, 10, name).x;
        art.text(HudArt::Medium, 10, {x - wide / 2, y - 16}, name, m.mate(i) ? ours : theirs, dark);
        const float u = art.unit();
        art.list()->AddTriangleFilled({(x - 5) * u, (y - 1) * u}, {(x + 5) * u, (y - 1) * u}, {x * u, (y + 6) * u}, m.mate(i) ? IM_COL32(95, 230, 190, 235) : IM_COL32(255, 100, 110, 235));
    }
    if (all) return;
    const auto line = [&](const std::string& s, float at, float points, const HudColor& c) { art.text(HudArt::Medium, points, {art.width() / 2 - art.measure(HudArt::Medium, points, s).x / 2, at}, s, c, dark); };
    if (m.wait() > 0 && !m.ended()) line(m.attacks() ? tr("The spike is planted: keep them away from it.") : tr("Retake the site and defuse the spike."), 200, 15, white);
    else if (watches()) {
        line(watched() ? fighterOf(watching + 1).name : tr("Nobody of your side is left"), 880, 15, white);
        line(tr("You come back in the next round"), 904, 11, {1, 1, 1, .7f});
    }
}

// The page of the main menu with the servers.
void App::homeServers() {
    HudArt& art = kit.art;
    ServerList& list = program.servers;
    if (!program.serversRead) {
        program.serversRead = true;
        list.read(settingsFile.parent_path() / L"servers.txt");
        std::snprintf(playerName, sizeof playerName, "%s", list.player.c_str());
    }
    list.update();
    constexpr float kX = 76, kTopY = 172, kRow = 62, kTall = 44;
    const float wide = kit.width() - 2 * kX;
    // who plays, and another server
    art.text(HudArt::Medium, 10, {kX, kTopY}, tr("YOUR NAME"), MenuKit::cream(.65f));
    if (kit.typing(playerName, sizeof playerName, tr("Name"), {kX, kTopY + 22}, {300, kTall}, 12)) list.player = wire::cleanText(playerName, 20), list.keep();
    art.text(HudArt::Medium, 10, {kX + 330, kTopY}, tr("ADD A SERVER"), MenuKit::cream(.65f));
    kit.typing(serverAddress, sizeof serverAddress, tr("Address, or address:port"), {kX + 330, kTopY + 22}, {420, kTall}, 12);
    if (kit.button(tr("ADD"), {kX + 764, kTopY + 22}, {140, kTall}, MenuKit::Look::Main, serverAddress[0] != 0) && list.add(serverAddress)) serverAddress[0] = 0, list.keep();
    art.text(HudArt::Medium, 10, {kX + 940, kTopY}, tr("PASSWORD, IF IT HAS ONE"), MenuKit::cream(.65f));
    kit.typing(serverPassword, sizeof serverPassword, tr("Password"), {kX + 940, kTopY + 22}, {300, kTall}, 12);

    float y = kTopY + 92;
    if (!program.serverNotice.empty()) y += kit.paragraph(HudArt::Regular, 12, {kX, y}, wide, program.serverNotice, MenuKit::red()) + 14;
    const float xMap = kX + wide * .42f, xMode = kX + wide * .58f, xPeople = kX + wide * .72f, xPing = kX + wide * .81f;
    for (const auto& [x, name] : std::initializer_list<std::pair<float, const char*>>{{kX + 20, tr("SERVER")}, {xMap, tr("MAP")}, {xMode, tr("MODE")}, {xPeople, tr("PLAYERS")}, {xPing, tr("PING")}})
        art.text(HudArt::Medium, 10, {x, y}, name, MenuKit::cream(.55f));
    y += 26;
    kit.beginArea("servers", {kX, y}, {wide, 940 - y});
    // the nearest first; the ones that do not answer, at the end
    std::vector<size_t> order(list.servers.size());
    for (size_t k = 0; k < order.size(); k++) order[k] = k;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const auto key = [&](const ServerList::Server& s) { return s.info ? s.ping / 10 : 100000; };
        return key(list.servers[a]) < key(list.servers[b]);
    });
    std::optional<size_t> joins, removes, watchesIt;
    float down = 0;
    for (const size_t k : order) {
        const ServerList::Server& s = list.servers[k];
        const float top = kit.areaTop() + down;
        down += kRow + 6;
        if (!kit.shows(top, kRow)) continue;
        const bool on = s.info && s.info->protocol == wire::kProtocol, full = on && s.info->people >= s.info->places;
        ImGui::PushID(int(k));
        ImGui::BeginDisabled(!on || full);
        if (kit.zone("join", {kX, top}, {wide - 258, kRow}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) joins = k;
        ImGui::EndDisabled();
        const float w = on ? kit.warm() : 0, alpha = on ? 1.f : .45f;
        art.rect({kX, top}, {wide - 258, kRow}, MenuKit::cream(.07f + .05f * w));
        if (w > .01f) art.rect({kX, top}, {wide - 258, kRow}, MenuKit::green(.16f * w + .16f * kit.held()));
        art.rect({kX, top}, {3, kRow}, on ? MenuKit::green() : MenuKit::cream(.2f));
        art.text(HudArt::Medium, 14, {kX + 20, top + 10}, kit.shortened(HudArt::Medium, 14, s.info ? s.info->name : s.address, wide * .4f - 30), MenuKit::cream(alpha));
        const std::string under = !s.info ? s.lost ? tr("Does not answer") : tr("Asking...") : !on ? tr("Another version") : full ? tr("Full") : s.info->password ? tr("Needs a password") : s.address;
        art.text(HudArt::Regular, 10, {kX + 20, top + 36}, kit.shortened(HudArt::Regular, 10, under, wide * .4f - 30), MenuKit::cream(.6f * alpha));
        if (s.info) {
            const std::wstring map = windowText(s.info->map);
            art.text(HudArt::Medium, 12, {xMap, top + 22}, tr(mapTitle(map)), MenuKit::cream(.9f));
            art.text(HudArt::Regular, 12, {xMode, top + 22}, s.info->mode == "deathmatch" ? tr("DEATHMATCH") : s.info->mode == "retake" ? tr("RETAKE") : s.info->mode == "headshots" ? tr("HEADSHOTS ONLY") : s.info->mode == "snipers" ? tr("SNIPERS ONLY") : s.info->mode == "pistols" ? tr("PISTOLS ONLY") : s.info->mode, MenuKit::cream(.8f));
            art.text(HudArt::Medium, 12, {xPeople, top + 22}, std::to_string(s.info->people) + "/" + std::to_string(s.info->places) + (s.info->bots ? tr(" + bots") : ""), MenuKit::cream(.9f));
            art.text(HudArt::Medium, 12, {xPing, top + 22}, std::to_string(s.ping) + " ms", s.ping < 60 ? MenuKit::green() : s.ping < 120 ? MenuKit::cream() : MenuKit::red());
        }
        if (on && s.info->seats > 0 && kit.button(tr("WATCH"), {kX + wide - 246, top + 10}, {118, kRow - 20}, MenuKit::Look::Main, s.info->watchers < s.info->seats)) watchesIt = k;
        if (s.own && kit.button(tr("REMOVE"), {kX + wide - 118, top + 10}, {118, kRow - 20})) removes = k;
        ImGui::PopID();
    }
    if (order.empty()) kit.paragraph(HudArt::Regular, 12, {kX, kit.areaTop() + 8}, 760, tr("No servers yet. Write the address of one above, and it shows here with its ping before you join."), MenuKit::cream(.7f));
    kit.endArea(down);
    if (removes) list.remove(*removes), list.keep();
    else if (joins || watchesIt) {
        const ServerList::Server& s = list.servers[joins ? *joins : *watchesIt];
        // the name of a file, and nothing else: it came from outside
        const auto known = std::find_if(gameMaps().begin(), gameMaps().end(), [&](const auto& m) { return textOf(m.first) == s.info->map; });
        std::error_code e;
        if (list.player.empty()) program.serverNotice = tr("Write your name first.");
        else if (known == gameMaps().end() || !std::filesystem::exists(dataFolder / (known->first + L".map"), e) || updates(known->first))
            program.serverNotice = tr("You do not have this map yet. Add it in MAPS: ") + std::string(known == gameMaps().end() ? s.info->map : tr(known->second));
        else {
            program.serverNotice.clear();
            OnlineTarget t{*s.at, s.info->name, list.player, s.info->password ? serverPassword : "", !joins};  // one that asks for none is told none
            go(known->first);
            program.next->online = t;
        }
    }
}
