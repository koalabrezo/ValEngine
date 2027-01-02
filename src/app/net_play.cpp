// Private room gameplay integration: chat commands, room UI, remote player syncing,
// floating nameplates, and PvP shot/hit syncing.
#include "app/app.h"
#include "net/chat_command.h"
#include "app/map_reads.h"
#include "net/room_code.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
    bool roomMap(const std::string& name) {
        for (const auto& map : gameMaps()) if (textOf(map.first) == name) return true;
        return false;
    }
    std::wstring toWide(const std::string& s) {
        return std::wstring(s.begin(), s.end());
    }
}

void App::hostPrivateRoom(uint16_t port) {
    const std::string targetMap = level.isMenu ? (program.map.empty() ? "Ascent" : textOf(program.map)) : textOf(level.name);
    std::string err;
    roomError.clear();
    if (!roomMap(targetMap) || !std::filesystem::is_regular_file(dataFolder / (toWide(targetMap) + L".map")) || drill || editor || rhythm) {
        roomError = "Pick a map in Play > Maps, then open Private Room.";
        chat.say(ChatLog::Channel::Error, roomError, time);
        return;
    }
    const auto access = test.on ? net::Access::Loopback : roomRouter ? net::Access::Router : net::Access::Local;
    if (!program.net.host(port, targetMap, program.net.localName(), agentInUse, err, access)) {
        roomError = err;
        chat.say(ChatLog::Channel::Error, "Could not host room: " + err, time);
        return;
    }
    if (roomWallVision) program.net.setWallVision(true);
    const std::string code = program.net.shareCode();
    if (!test.on && !roomRouter && !code.empty() && ImGui::GetCurrentContext()) ImGui::SetClipboardText(code.c_str());
    forgetRemotes();
    scoreboard = {};
    deaths = 0;
    lastRoomSpawn = -1;
    gameHud.clear();
    if (level.isMenu) go(toWide(targetMap));
    else ui.menuOpen = false;
}

void App::joinPrivateRoom(const std::string& target) {
    std::string err;
    roomError.clear();
    if (drill || editor || rhythm) {
        roomError = "Leave the solo mode before joining a room.";
        chat.say(ChatLog::Channel::Error, roomError, time);
        return;
    }
    if (!program.net.join(target, program.net.localName(), agentInUse, err)) {
        roomError = err;
        chat.say(ChatLog::Channel::Error, "Could not join room: " + err, time);
        return;
    }
    forgetRemotes();
    scoreboard = {};
    deaths = 0;
    lastRoomSpawn = -1;
    gameHud.clear();
    if (!level.isMenu) ui.menuOpen = false;
}

void App::leavePrivateRoom() {
    if (program.net.mode() == net::Mode::Offline) {
        chat.say(ChatLog::Channel::Room, "You are not in a private room.", time);
        return;
    }
    program.net.leave("left");
    forgetRemotes();
    scoreboard = {};
    deaths = 0;
    lastRoomSpawn = -1;
    gameHud.clear();
    chat.say(ChatLog::Channel::Room, "Left the private room.", time);
}

void App::runChatCommand(const std::string& input) {
    const net::ChatCommand cmd = net::parseChatCommand(input);
    switch (cmd.kind) {
        case net::ChatCmdKind::None:
            if (cmd.arg.empty()) return;
            if (program.net.active()) program.net.sendChat(cmd.arg);
            else chat.say(ChatLog::Channel::Room, program.net.localName() + ": " + cmd.arg, time);
            return;
        case net::ChatCmdKind::Host:
            if (!cmd.portValid) {
                chat.say(ChatLog::Channel::Error, "Invalid port. Usage: /host [1-65535]", time);
                return;
            }
            hostPrivateRoom(cmd.port);
            return;
        case net::ChatCmdKind::Join:
            if (cmd.arg.empty()) {
                chat.say(ChatLog::Channel::Error, "Usage: /join <VAL-XXXX-XXXX-XXXX | ip[:port]>", time);
                return;
            }
            joinPrivateRoom(cmd.arg);
            return;
        case net::ChatCmdKind::Leave:
            leavePrivateRoom();
            return;
        case net::ChatCmdKind::Code: {
            const std::string code = program.net.shareCode();
            if (code.empty()) {
                chat.say(ChatLog::Channel::Room, "Not in a room. Type /host to create one.", time);
                return;
            }
            if (ImGui::GetCurrentContext()) ImGui::SetClipboardText(code.c_str());
            chat.say(ChatLog::Channel::Room, "Room code (copied): " + code
                + (program.net.mode() == net::Mode::Hosting ? " | LAN: " + program.net.lanCode() : ""), time);
            return;
        }
        case net::ChatCmdKind::Name:
            if (cmd.arg.empty()) {
                chat.say(ChatLog::Channel::Room, "Current name: " + program.net.localName() + " (use /name <nick>)", time);
                return;
            }
            program.net.setName(cmd.arg);
            std::snprintf(roomNameBuf, sizeof roomNameBuf, "%s", program.net.localName().c_str());
            chat.say(ChatLog::Channel::Room, "Name set to " + program.net.localName(), time);
            return;
        case net::ChatCmdKind::Players: {
            if (!program.net.active()) {
                chat.say(ChatLog::Channel::Room, "Not in a private room.", time);
                return;
            }
            const auto mine = program.net.localScore();
            std::string list = "Players (" + std::to_string(program.net.playerCount()) + "): " + program.net.localName()
                + " (you, " + std::to_string(mine.kills) + "/" + std::to_string(mine.deaths)
                + (mine.pingMs > 0 ? ", " + std::to_string(mine.pingMs) + "ms" : "") + ")";
            for (const auto& rp : program.net.remotePlayers()) {
                const int ping = rp.id == 1 ? 0 : rp.pingMs;
                list += ", " + rp.name + " (" + std::to_string(rp.kills) + "/" + std::to_string(rp.deaths)
                    + (rp.id == 1 ? ", host" : ping > 0 ? ", " + std::to_string(ping) + "ms" : "") + ")";
            }
            chat.say(ChatLog::Channel::Room, list, time);
            return;
        }
        case net::ChatCmdKind::Reset:
            if (program.net.mode() != net::Mode::Hosting) {
                chat.say(ChatLog::Channel::Error, "Only the host can reset scores.", time);
                return;
            }
            program.net.resetScores();
            return;
        case net::ChatCmdKind::WallVision: {
            if (program.net.mode() != net::Mode::Hosting) {
                chat.say(ChatLog::Channel::Error, "Only the host can change wall vision.", time);
                return;
            }
            bool next = !program.net.wallVision();
            if (cmd.arg == "on" || cmd.arg == "1" || cmd.arg == "true") next = true;
            else if (cmd.arg == "off" || cmd.arg == "0" || cmd.arg == "false") next = false;
            else if (!cmd.arg.empty()) {
                chat.say(ChatLog::Channel::Error, "Usage: /walls [on|off]", time);
                return;
            }
            roomWallVision = next;
            program.net.setWallVision(next);
            return;
        }
        case net::ChatCmdKind::Help:
            chat.say(ChatLog::Channel::Room, "Commands: /host [port] | /join <code> | /leave | /code | /name <nick> | /players | /reset | /walls [on|off]", time);
            return;
        case net::ChatCmdKind::Unknown:
            chat.say(ChatLog::Channel::Error, "Unknown command '/" + cmd.arg + "'. Type /help for room commands.", time);
            return;
    }
}

void App::pollNet() {
    if (program.net.mode() == net::Mode::Offline) return;

    if (!level.isMenu && program.net.mode() == net::Mode::Hosting) {
        const std::string cur = textOf(level.name);
        if (!cur.empty() && cur != program.net.currentMap()) program.net.setMap(cur);
    }

    net::PlayerStatePkt local{};
    // shown and not player: that one is from the last step, up to 8 ms ago, which the others would see as a tremble
    const Player& body = alive ? shown : player;
    local.px = body.pos.x; local.py = body.pos.y; local.pz = body.pos.z;
    local.vx = body.vel.x; local.vy = body.vel.y; local.vz = body.vel.z;
    local.yaw = yaw;
    local.pitch = pitch;
    local.height = body.height;
    local.flags = (body.onGround ? net::kFlagGround : 0)
        | (body.height < settings.mov.height - 5.f ? net::kFlagCrouched : 0)
        | (alive ? net::kFlagAlive : 0)
        | (weapon.ready() && weapon.aiming() > 0.5f ? net::kFlagZoomed : 0)
        | (hand == 2 ? net::kFlagKnife : 0);
    local.life = uint8_t(std::clamp(int(std::lround(life)), 0, 255));
    local.gun = uint8_t(gunInHand());
    if (abilityInHand() && alive) local.knives = uint8_t(std::clamp(abilities->ammo, 0, 5));
    program.net.setAgent(agentInUse);

    program.net.poll(now(), local);
    if (program.net.mode() == net::Mode::Offline) {
        forgetRemotes();
    }

    for (const auto& ev : program.net.takeEvents()) {
        switch (ev.kind) {
            case net::RoomEvent::Kind::Notice:
                chat.say(ChatLog::Channel::Room, ev.text, time);
                break;
            case net::RoomEvent::Kind::Error:
                roomError = ev.text;
                chat.say(ChatLog::Channel::Error, ev.text, time);
                break;
            case net::RoomEvent::Kind::Chat:
                chat.say(ChatLog::Channel::Room, ev.sender + ": " + ev.text, time);
                break;
            case net::RoomEvent::Kind::MapChange:
                if (!roomMap(ev.text) || !std::filesystem::is_regular_file(dataFolder / (toWide(ev.text) + L".map"))) {
                    roomError = "Map unavailable. Load the host map in Play > Maps first.";
                    program.net.leave("map unavailable");
                    chat.say(ChatLog::Channel::Error, roomError, time);
                    return;
                }
                if (level.isMenu || textOf(level.name) != ev.text) {
                    go(toWide(ev.text));
                    return;
                }
                respawn();
                if (test.on && !test.roomTest.empty()) program.net.sendChat("ready");
                break;
            case net::RoomEvent::Kind::Ability:
            case net::RoomEvent::Kind::Flying:
                hearAbility(ev);
                break;
            case net::RoomEvent::Kind::Kill:
                handleNetKill(ev.kill);
                break;
            case net::RoomEvent::Kind::MatchState: {
                const auto sc = program.net.localScore();
                scoreboard.kills = sc.kills;
                deaths = sc.deaths;
                break;
            }
            case net::RoomEvent::Kind::Shot: {
                const net::ShotEventPkt& s = ev.shot;
                const Vec3 from{s.fx, s.fy, s.fz};
                const Vec3 dir{s.dx, s.dy, s.dz};
                // Trigger muzzle flash on the shooter's remote Bot
                for (size_t i = 0; s.gun < kBotGuns && i < netRemoteIds.size() && i < bots.list.size(); i++) {
                    if (netRemoteIds[i] == s.shooterId) {
                        bots.list[i].tFlash = 0;
                        bots.list[i].nShot++;
                        break;
                    }
                }
                // Play distant gunshot sound
                if (hasSound && botRenderer.isReady() && s.gun < kBotGuns) {
                    const Vec3 ear = camera.eye;
                    const float dist = std::max(1.f, std::sqrt(dot(from - ear, from - ear)));
                    sound.playDistant(botRenderer.shot[size_t(s.gun)], botRenderer.curves[int(s.gun)], dist, directionOf(from, ear),
                        surfaceSounds.shotMuffle(detourTo(from, ear)));
                }
                // Apply damage if we were hit
                if (s.targetId == program.net.localId() && life > 0 && s.damage > 0 && s.damage <= 10000) {
                    life -= s.damage;
                    measures.damageTaken += s.damage;
                    gameHud.hurt(from, time);
                    if (life <= 0) {
                        die(s.region, dir);
                        const uint8_t flags = uint8_t((s.region == Head ? net::kKillHead : 0) | (s.wall ? net::kKillWall : 0));
                        program.net.sendKill({s.shooterId, program.net.localId(), s.gun, flags, 0});
                    }
                }
                break;
            }
        }
    }

    if (!program.net.active() || level.isMenu || !botRenderer.isReady()) return;

    followRemotes();
}

// The other players stand in bots.list, so they are drawn, heard and hit as the bots are.
void App::followRemotes() {
    const double at = now();
    const auto remotes = program.net.remotePlayers(at);
    auto& wanted = botRenderer.agents.wanted;
    wanted.clear();
    for (const auto& rp : remotes)
        if (!rp.agent.empty() && std::find(wanted.begin(), wanted.end(), rp.agent) == wanted.end())
            wanted.push_back(rp.agent);

    std::vector<Bot> nextBots;
    std::vector<uint8_t> nextIds;
    nextBots.reserve(remotes.size());
    nextIds.reserve(remotes.size());
    for (const auto& rp : remotes) {
        if (!rp.hasState) continue;
        Bot b;
        for (size_t i = 0; i < netRemoteIds.size() && i < bots.list.size(); i++)
            if (netRemoteIds[i] == rp.id) b = bots.list[i];
        const net::PlayerStatePkt& s = rp.state;
        Bots::Mirrored m;
        m.pos = {s.px, s.py, s.pz};
        m.vel = {s.vx, s.vy, s.vz};
        m.height = s.height > 10.f ? s.height : settings.mov.height;
        m.yaw = s.yaw;
        m.pitch = s.pitch;
        m.onGround = (s.flags & net::kFlagGround) != 0;
        m.alive = (s.flags & net::kFlagAlive) != 0;
        b.life = float(s.life);
        if (const auto g = netGuesses.find(rp.id); g != netGuesses.end()) {
            if (at > g->second.until || !m.alive) netGuesses.erase(g);
            else {
                b.life = std::min(b.life, g->second.life);
                if (b.life <= 0) m.alive = false;
            }
        }
        b.crouched = (s.flags & net::kFlagCrouched) != 0;
        b.zoomed = (s.flags & net::kFlagZoomed) != 0;
        b.meleeOnly = (s.flags & net::kFlagKnife) != 0 || s.knives > 0;
        b.gun = BotGun(std::min<int>(s.gun, kBotGuns - 1));
        b.tFlash = std::min(9.f, b.tFlash + dt);
        // its own agent; until that one is loaded, or without it in this computer, any other
        int place = botRenderer.agents.placeOf(rp.agent);
        if (place < 0 && b.agent >= 0 && botRenderer.agents.at(b.agent)) place = b.agent;
        for (size_t a = 0; place < 0 && a < bots.agents.size(); a++)
            if (const size_t i = (rp.id + a) % bots.agents.size(); bots.agents[i] >= 0) place = int(i);
        if (place >= 0 && size_t(place) < bots.agents.size() && bots.agents[size_t(place)] >= 0) {
            b.agent = place;
            b.body = bots.agents[size_t(place)];
        }
        bots.mirror(b, m, level.world(), settings.mov, dt);
        if (Echo* e = echoOf(rp.id)) {
            const Vec3 look{std::cos(m.yaw) * std::cos(m.pitch), std::sin(m.yaw) * std::cos(m.pitch), std::sin(m.pitch)};
            e->view.stand({m.pos, m.pos + Vec3{0, 0, m.height * .68f}, look, m.alive ? int(s.knives) : 0});
        }
        nextBots.push_back(b);
        nextIds.push_back(rp.id);
    }
    bots.list = std::move(nextBots);
    netRemoteIds = std::move(nextIds);
    updateEchoes();
}

void App::forgetRemotes() {
    for (auto& [id, e] : echoes) e->view.quiet(hasSound ? &sound : nullptr);
    echoes.clear();
    netGuesses.clear();
    netRemoteIds.clear();
    botRenderer.agents.wanted.clear();
    bots.list.clear();
}

void App::shareAbilities() {
    if (!program.net.active() || !abilities) return;
    for (const AbilityEvent& e : abilities->events)
        if (EchoKit::travels(e.name)) program.net.sendAbility({0, e.name, uint32_t(e.id), e.at.x, e.at.y, e.at.z, e.strength});
    const double at = now();
    if (abilities->thrown.empty() || at - flyingSent < 1. / 64) return;
    flyingSent = at;
    for (const Thrown& s : abilities->thrown) program.net.sendFlying({0, uint32_t(s.id), s.pos.x, s.pos.y, s.pos.z, s.vel.x, s.vel.y, s.vel.z});
}

App::Echo* App::echoOf(uint8_t playerId) {
    if (const auto found = echoes.find(playerId); found != echoes.end()) return found->second.get();
    for (const auto& r : program.net.remotePlayers()) {
        if (r.id != playerId) continue;
        if (!kitOf(r.agent)) return nullptr;
        auto e = std::make_unique<Echo>();
        e->agent = r.agent;
        return echoes.emplace(r.id, std::move(e)).first->second.get();
    }
    return nullptr;
}

void App::hearAbility(const net::RoomEvent& ev) {
    const bool isFlying = ev.kind == net::RoomEvent::Kind::Flying;
    Echo* found = echoOf(isFlying ? ev.flying.playerId : ev.ability.playerId);
    if (!found) return;
    Echo& e = *found;
    const float late = float(program.net.pingMs()) * .0005f;
    if (isFlying) {
        const net::FlyingPkt& f = ev.flying;
        return e.kit.flies(int(f.thing), {f.x, f.y, f.z}, {f.vx, f.vy, f.vz}, late);
    }
    const net::AbilityPkt& a = ev.ability;
    if (a.name == "knife") {
        if (e.pendingThrows.size() < 40) e.pendingThrows.push_back({{a.x, a.y, a.z}, a.thing != 0});
    } else e.kit.hear({a.name, int(a.thing & 0xFFFF), {a.x, a.y, a.z}, a.strength}, late);
}

void App::handleNetKill(const net::KillEventPkt& k) {
    const auto sc = program.net.localScore();
    scoreboard.kills = sc.kills;
    deaths = sc.deaths;

    const auto remotes = program.net.remotePlayers();
    const auto lookup = [&](uint8_t id) -> GameHud::Fighter {
        if (id == program.net.localId()) return {program.net.localName(), agentInUse, true};
        for (const auto& rp : remotes)
            if (rp.id == id) return {rp.name, rp.agent, false};
        return {"Player", "Wushu", false};
    };
    const GameHud::Fighter victim = lookup(k.victimId);
    const GameHud::Fighter killer = k.killerId ? lookup(k.killerId) : victim;
    const bool head = (k.flags & net::kKillHead) != 0;
    const bool wall = (k.flags & net::kKillWall) != 0;
    const std::string weaponIcon = k.gun == net::kAbilityHit ? "Jett:X"
        : k.gun == net::kKnifeHit ? kKnife
        : k.gun == net::kFallHit ? "Fall"
        : gunName(BotGun(std::min<int>(k.gun, kBotGuns - 1)));
    const std::string weaponLabel = k.gun == net::kAbilityHit ? "Blade Storm"
        : k.gun == net::kKnifeHit ? "Knife"
        : k.gun == net::kFallHit ? "Fall"
        : gunName(BotGun(std::min<int>(k.gun, kBotGuns - 1)));

    gameHud.killed({killer, victim, weaponIcon, head, wall, int(k.killerStreak)}, time);

    if (k.victimId != program.net.localId()) netGuesses[k.victimId] = {0.f, now() + .35};

    if (k.killerId == program.net.localId() && k.victimId != program.net.localId()) {
        const int place = botRenderer.agents.placeOf(victim.face);
        Weapon::match.victim = place >= 0 ? botRenderer.agents.portrait(place) : botRenderer.agents.anyPortrait();
        scoreboard.headshotKills += head ? 1 : 0;
        abilityKill = k.gun == net::kAbilityHit;
        celebrateKill(k.gun == net::kKnifeHit ? knife : weapon, head);
        abilityKill = false;
        if (k.gun == net::kAbilityHit && abilities) abilities->killed(true);
        if (alive) life = mode->lifeAfterKill(life, settings);
    }

    if (k.victimId == program.net.localId()) {
        chat.say(ChatLog::Channel::Match, k.killerId != 0
            ? "Eliminated by " + killer.name + " (" + weaponLabel + ")"
            : "Killed by the fall", time);
    }
}

void App::updateEchoes() {
    const auto remotes = program.net.remotePlayers();
    std::erase_if(echoes, [&](auto& p) {
        const bool stays = std::any_of(remotes.begin(), remotes.end(), [&](const auto& r) { return r.id == p.first && r.agent == p.second->agent; });
        if (!stays) p.second->view.quiet(hasSound ? &sound : nullptr);
        return !stays;
    });
    for (const auto& r : remotes) {
        const auto agentKit = kitOf(r.agent);
        if (!agentKit) continue;
        Echo* found = echoOf(r.id);
        if (!found) continue;
        Echo& e = *found;
        if (!e.view.isReady()) {
            const AbilityView* source = agentInUse == r.agent && abilityView.isReady() ? &abilityView : echoSource.isReady() ? &echoSource : nullptr;
            if (!source && echoError.empty() && !readingAbilities) {
                // read from the game when this computer never had them
                const auto file = dataFolder / agentKit->file();
                if (!isCurrent(file, AbilityView::kVersion)) {
                    readingAbilities = abilitiesReader.init({"abilities", r.agent, textOf(file)});
                    readingEcho = readingAbilities;
                } else if (echoSource.init(renderer, file, echoError)) source = &echoSource;
            }
            if (source) e.view.echo(renderer, *source, r.id);
        }
        e.kit.pass(dt);
        if (e.view.isReady()) {
            for (const Echo::Throw& t : std::exchange(e.pendingThrows, {})) e.view.throws(t.to, t.sticks);
            e.view.update(e.kit, hasSound ? &sound : nullptr, {camera.eye, [this](const Vec3& from) { return directionOf(from, camera.eye); }, dt}, 0);
        } else if (readingAbilities || !echoError.empty()) {
            e.pendingThrows.clear();
            e.kit.events.clear();
        }
    }
}

void App::netPlayerShot(const std::vector<Bullet>& bullets, const std::vector<Hit>& hits, std::optional<uint8_t> with) {
    const uint8_t gun = with.value_or(uint8_t(gunInHand()));
    if (!program.net.active()) return;
    if (hits.empty() && !bullets.empty()) {
        net::ShotEventPkt s{};
        s.gun = gun;
        s.fx = bullets[0].from.x; s.fy = bullets[0].from.y; s.fz = bullets[0].from.z;
        s.dx = bullets[0].dir.x;  s.dy = bullets[0].dir.y;  s.dz = bullets[0].dir.z;
        program.net.sendShot(s);
        return;
    }
    for (size_t i = 0; i < hits.size(); i++) {
        const Hit& h = hits[i];
        net::ShotEventPkt s{};
        s.gun = gun;
        if (h.who >= 0 && size_t(h.who) < netRemoteIds.size()) s.targetId = netRemoteIds[size_t(h.who)];
        if (s.targetId) {
            // twice the way there and back, for the news that were already on their way
            netGuesses[s.targetId] = {bots.list[size_t(h.who)].life, now() + .25 + program.net.pingMs() * .002};
        }
        s.region = uint8_t(h.region);
        s.damage = h.damage;
        if (i < bullets.size()) {
            s.fx = bullets[i].from.x; s.fy = bullets[i].from.y; s.fz = bullets[i].from.z;
            s.dx = bullets[i].dir.x;  s.dy = bullets[i].dir.y;  s.dz = bullets[i].dir.z;
            s.wall = bullets[i].path.left(h.dist) < 1.f ? 1 : 0;
        }
        program.net.sendShot(s);
    }
}

bool App::smokeBetween(const Vec3& from, const Vec3& to) const {
    const Vec3 way = to - from;
    const float long2 = std::max(1.f, dot(way, way));
    for (const auto& [id, e] : echoes)
        for (const SmokeCloud& c : e->kit.clouds) {
            const Vec3 d = c.center - (from + way * std::clamp(dot(c.center - from, way) / long2, 0.f, 1.f));
            if (dot(d, d) < c.radius() * c.radius()) return true;
        }
    return false;
}

void App::drawNetNames() {
    if (!program.net.active() || level.isMenu || bots.list.empty()) return;
    const auto remotes = program.net.remotePlayers();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    for (size_t i = 0; i < bots.list.size() && i < netRemoteIds.size(); i++) {
        const Bot& b = bots.list[i];
        if (!b.alive) continue;
        std::string name;
        for (const auto& rp : remotes)
            if (rp.id == netRemoteIds[i]) { name = rp.name; break; }
        if (name.empty()) continue;

        const Vec3 p = b.j.pos + Vec3{0, 0, bots.head(b) + 28.f};
        // Hidden behind walls and smokes by default; host can enable wall vision for the room.
        const Vec3 face = b.j.pos + Vec3{0, 0, bots.head(b)};
        const bool visible = level.world().sees(camera.eye, face) && !smokeBetween(camera.eye, face);
        if (!visible && !program.net.wallVision()) continue;
        const float cw = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
        if (cw < 10.f) continue;
        const float sx = (1.f + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / cw) * screen.x * 0.5f;
        const float sy = (1.f - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / cw) * screen.y * 0.5f;
        if (sx < 0 || sx > screen.x || sy < 0 || sy > screen.y) continue;

        std::string label = name;
        if (!visible) {
            const Vec3 d = face - camera.eye;
            const int meters = std::max(1, int(std::lround(std::sqrt(dot(d, d)) / 100.f)));
            label += " (" + std::to_string(meters) + "m)";
        }
        const ImVec2 ts = ImGui::CalcTextSize(label.c_str());
        dl->AddRectFilled({sx - ts.x * 0.5f - 6, sy - ts.y - 4}, {sx + ts.x * 0.5f + 6, sy + 2},
            visible ? IM_COL32(12, 16, 20, 170) : IM_COL32(12, 16, 20, 140), 3.f);
        dl->AddText({sx - ts.x * 0.5f, sy - ts.y - 1},
            visible ? IM_COL32(48, 220, 164, 255) : IM_COL32(235, 195, 110, 215), label.c_str());
    }
}

void App::privateRoomRows() {
    if (roomNameBuf[0] == '\0') std::snprintf(roomNameBuf, sizeof roomNameBuf, "%s", program.net.localName().c_str());

    kit.beginList("private_room", MenuKit::kUnderSubtabs);
    kit.section("PRIVATE ROOM");
    if (kit.text("Your Name", roomNameBuf, sizeof roomNameBuf, "Player")) {
        if (roomNameBuf[0] != '\0') program.net.setName(roomNameBuf);
    }

    const net::Mode m = program.net.mode();
    if (m == net::Mode::Offline) {
        if (!roomError.empty()) kit.note(roomError);
        kit.note("Private PvP only. Pick a map first. Share codes privately: they contain your IP and port.");
        const std::wstring map = level.isMenu ? (program.map.empty() ? L"Ascent" : program.map) : level.name;
        for (const auto& entry : gameMaps()) if (entry.first == map) kit.note("Map: " + entry.second);
        kit.onOff("Internet via UPnP", roomRouter, "Requests a 1-hour port mapping on your router and looks up your public IP. Leave off for LAN or VPN.");
        kit.onOff("See Players Through Walls", roomWallVision, "Off by default. When on, everyone sees player nameplates through walls.");
        if (const int act = kit.actions("Host on this PC", roomRouter ? "UDP 27777. Wait for the Internet code." : "LAN / VPN only. UDP 27777.", {"CREATE ROOM"}); act == 0) {
            hostPrivateRoom(net::kDefaultPort);
        }
        kit.section("JOIN A FRIEND");
        kit.text("Room Code or IP", roomCodeBuf, sizeof roomCodeBuf, "VAL-XXXX-XXXX-XXXX or ip:port");
        if (const int act = kit.actions("Connect", "Paste a friend's VAL-... code or IP address.", {"JOIN ROOM", "PASTE & JOIN"}); act >= 0) {
            if (act == 1) {
                if (const char* clip = ImGui::GetClipboardText(); clip && clip[0])
                    std::snprintf(roomCodeBuf, sizeof roomCodeBuf, "%s", clip);
            }
            if (roomCodeBuf[0] != '\0') {
                joinPrivateRoom(roomCodeBuf);
            }
        }
    } else {
        const std::string status = m == net::Mode::Hosting
            ? "Hosting on " + program.net.currentMap() + " (" + std::to_string(program.net.playerCount()) + " players)"
            : m == net::Mode::Connecting ? "Connecting to room..."
            : "Connected on " + program.net.currentMap() + " (" + std::to_string(program.net.playerCount()) + " players)";
        kit.note(status);
        const std::string code = program.net.shareCode();
        if (!code.empty()) {
            const std::string detail = m == net::Mode::Hosting
                ? ("LAN: " + program.net.lanCode() + (program.net.networkNote().empty() ? "" : " — " + program.net.networkNote()))
                : "Share this code with other friends";
            if (const int act = kit.actions("Room Code: " + code, detail, {"COPY CODE", "LEAVE ROOM"}); act == 0) {
                ImGui::SetClipboardText(code.c_str());
                chat.say(ChatLog::Channel::Room, "Copied room code: " + code, time);
            } else if (act == 1) {
                leavePrivateRoom();
            }
        } else if (kit.actions("Session", "", {"LEAVE ROOM"}) == 0) {
            leavePrivateRoom();
        }

        if (program.net.active()) {
            kit.section("PLAYERS");
            const auto mine = program.net.localScore();
            kit.note(program.net.localName() + " (You) — " + std::to_string(mine.kills) + "K / " + std::to_string(mine.deaths) + "D"
                + (m == net::Mode::Hosting ? " — Host" : mine.pingMs > 0 ? " — " + std::to_string(mine.pingMs) + " ms" : ""));
            for (const auto& rp : program.net.remotePlayers()) {
                const int ping = rp.id == 1 ? 0 : rp.pingMs;
                kit.note(rp.name + " — " + std::to_string(rp.kills) + "K / " + std::to_string(rp.deaths) + "D"
                    + (rp.id == 1 ? " — Host" : ping > 0 ? " — " + std::to_string(ping) + " ms" : ""));
            }
            if (m == net::Mode::Hosting) {
                bool wv = program.net.wallVision();
                if (kit.onOff("See Players Through Walls", wv, "Synced to all players in the room. Also available via /walls [on|off].")) {
                    roomWallVision = wv;
                    program.net.setWallVision(wv);
                }
                if (kit.actions("Match", "Reset everyone's kills, deaths and timer.", {"RESET SCORES"}) == 0) {
                    program.net.resetScores();
                }
            } else {
                kit.note(std::string("See Players Through Walls: ") + (program.net.wallVision() ? "On (set by host)" : "Off (set by host)"));
            }
        }
    }
    kit.endList();
}
