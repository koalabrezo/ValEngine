// What people ask the server for in the chat: the list of commands, and the votes. Everything is decided here, and counted by connection.
#include "game/modes/ranks.h"
#include "net/host.h"
#include <algorithm>
#include <cctype>

using namespace wire;

namespace {
    constexpr double kVotes = 30, kAgain = 60, kBetween = 5, kOut = 600, kTips = 300;  // seconds
    constexpr std::pair<const char*, const char*> kTitles[]{{"Ascent", "Ascent"}, {"Bonsai", "Split"}, {"Triad", "Haven"}, {"Duality", "Bind"}, {"Port", "Icebox"},
        {"Foxtrot", "Breeze"}, {"Canyon", "Fracture"}, {"Pitt", "Pearl"}, {"Jam", "Lotus"}, {"Juliett", "Sunset"}, {"Infinity", "Abyss"}, {"Rook", "Corrode"}, {"Plummet", "Summit"}};
    constexpr const char* kRanksPt[]{"Ferro", "Bronze", "Prata", "Ouro", "Platina", "Diamante", "Ascendente", "Imortal", "Radiante"};
    static_assert(std::size(kRanksPt) == kRanks.size());

    constexpr std::pair<const char*, const char*> kModes[]{{"deathmatch", "mata-mata"}, {"headshots", "mata-mata s\xc3\xb3 headshot"}, {"snipers", "mata-mata s\xc3\xb3 sniper"}, {"pistols", "mata-mata s\xc3\xb3 pistola"}, {"retake", "retake"}};

    std::string titleOf(const std::string& map) {
        for (const auto& [code, title] : kTitles)
            if (map == code) return title;
        return map;
    }
    std::string lower(std::string s) {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c = char(c + 32);
        return s;
    }
    bool isOne(const std::string& s, std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](const char* q) { return s == q; }); }

    // Which one somebody means: all of its name, or a beginning no other has. -1: none; -2: more than one.
    int meant(const std::string& said, const std::vector<std::string>& names) {
        const std::string s = lower(said);
        int found = -1;
        for (size_t i = 0; i < names.size(); i++) {
            const std::string n = lower(names[i]);
            if (n == s) return int(i);
            if (!s.empty() && n.starts_with(s)) found = found == -1 ? int(i) : -2;
        }
        return found;
    }
}

void Host::notice(Guest& g, const char* en, const char* pt) { tell(g, {.kind = Event::Notice, .text = settings_.portuguese ? pt : en}); }

void Host::noticeAll(const std::string& en, const std::string& pt) { tellAll({.kind = Event::Notice, .text = settings_.portuguese ? pt : en}); }

bool Host::command(Guest& g, const std::string& said, double now) {
    // "..." and "!?" are only talk
    if (said.size() < 2 || (said[0] != '.' && said[0] != '!' && said[0] != '/') || !std::isalpha(static_cast<unsigned char>(said[1]))) return false;
    const size_t space = said.find(' ');
    const std::string word = lower(said.substr(1, space == std::string::npos ? space : space - 1));
    const std::string rest = space == std::string::npos ? "" : cleanText(said.substr(space + 1), 40);
    const auto list = [&](const char* en, const char* pt, const std::vector<std::string>& all) {
        std::string line = settings_.portuguese ? pt : en;
        for (size_t i = 0; i < all.size(); i++) {
            if (line.size() + all[i].size() > 100) tell(g, {.kind = Event::Notice, .text = std::exchange(line, "")});
            line += (line.empty() || line.back() == ' ' ? "" : ", ") + all[i];
        }
        tell(g, {.kind = Event::Notice, .text = line});
    };
    if (isOne(word, {"help", "ajuda", "comandos", "commands"})) {
        notice(g, ".players: who is here, with their numbers", ".jogadores: quem está aqui, com o número de cada um");
        notice(g, ".kick <number or name>: votes somebody out", ".kick <número ou nome>: votação para expulsar");
        notice(g, ".maps: the maps of this server", ".mapas: os mapas deste servidor");
        notice(g, ".map <name>: votes for another map", ".mapa <nome>: votação para trocar de mapa");
        if (settings_.modes.size() > 1) notice(g, ".mode <name>: votes for another mode. .modes shows them", ".modo <nome>: vota\xc3\xa7\xc3\xa3o para trocar de modo. .modos mostra a lista");
        notice(g, ".skip: votes for the next map   .restart: votes to start again", ".pular: votação para ir ao próximo mapa   .reiniciar: votação para recomeçar");
        notice(g, ".bots <off or a rank>: votes for how the bots play", ".bots <off ou um rank>: votação para mudar os bots");
        notice(g, ".yes or .no: your vote", ".sim ou .nao: o seu voto");
        return true;
    }
    if (isOne(word, {"players", "jogadores"})) {
        std::vector<std::string> all;
        for (const auto& o : guests_) all.push_back(std::to_string(o->place + 1) + " " + o->name + (!o->watches ? "" : settings_.portuguese ? " (assiste)" : " (watches)"));
        list("Here: ", "Aqui: ", all);
        return true;
    }
    std::vector<std::string> titles;
    for (const auto& m : maps) titles.push_back(titleOf(m));
    if (isOne(word, {"maps", "mapas"})) {
        list("Maps: ", "Mapas: ", titles);
        return true;
    }
    if (isOne(word, {"modes", "modos"})) {
        list("Modes: ", "Modos: ", settings_.modes);
        return true;
    }
    const bool yes = isOne(word, {"yes", "y", "sim", "s"});
    if (yes || isOne(word, {"no", "n", "nao", "n\xc3\xa3o"})) {
        if (!vote_) notice(g, "There is no vote now. .help shows the commands", "Não há votação agora. .help mostra os comandos");
        else if (!votes(g)) notice(g, "Only who plays votes", "Só quem joga vota");
        else if (vote_->target == g.id) notice(g, "This vote is about you: you do not vote in it", "Esta votação é sobre você: você não vota nela");
        else if (!vote_->said.emplace(g.id, yes).second) notice(g, "You have already voted", "Você já votou");
        else vote_->news = true;
        return true;
    }
    Vote v;
    v.by = g.id;
    if (isOne(word, {"kick", "expulsar", "votekick"})) {
        const bool number = !rest.empty() && rest.size() < 4 && std::all_of(rest.begin(), rest.end(), [](char c) { return c >= '0' && c <= '9'; });
        std::vector<std::string> names;
        int who = -1;
        for (size_t i = 0; i < guests_.size(); i++) {
            names.push_back(guests_[i]->name);
            if (number && guests_[i]->place + 1 == std::stoi(rest)) who = int(i);
        }
        if (who < 0) who = meant(rest, names);
        if (who < 0) {
            notice(g, "Who? .players shows the number of each one: .kick 2", "Quem? .jogadores mostra o número de cada um: .kick 2");
            return true;
        }
        if (guests_[size_t(who)].get() == &g) {
            notice(g, "To leave, press Esc", "Para sair, aperte Esc");
            return true;
        }
        if (people() < 3) {
            notice(g, "It takes at least 3 people to vote somebody out", "São precisas pelo menos 3 pessoas para expulsar alguém");
            return true;
        }
        v.kind = Vote::Kick;
        v.target = guests_[size_t(who)]->id;
        v.en = "take " + guests_[size_t(who)]->name + " out", v.pt = "expulsar " + guests_[size_t(who)]->name;
    } else if (isOne(word, {"map", "mapa"})) {
        int which = meant(rest, titles);
        if (which == -1) which = meant(rest, maps);
        if (which < 0) {
            notice(g, "Which map? .maps shows them: .map split", "Qual mapa? .mapas mostra a lista: .mapa split");
            return true;
        }
        v.kind = Vote::Map;
        v.map = maps[size_t(which)];
        v.en = "change the map to " + titles[size_t(which)], v.pt = "trocar o mapa para " + titles[size_t(which)];
    } else if (isOne(word, {"mode", "modo"})) {
        std::string said = lower(rest);
        if (isOne(said, {"hs", "headshot", "so hs"})) said = "headshots";
        if (isOne(said, {"pistol", "pistola", "pistolas"})) said = "pistols";
        if (isOne(said, {"sniper"})) said = "snipers";
        if (isOne(said, {"dm", "mata-mata"})) said = "deathmatch";
        const int which = meant(said, settings_.modes);
        if (which < 0) {
            list("Which mode? .mode snipers. There are: ", "Qual modo? .modo snipers. H\xc3\xa1: ", settings_.modes);
            return true;
        }
        v.mode = settings_.modes[size_t(which)];
        if (v.mode == modeOf(settings_.room)) {
            notice(g, "That is the mode of now", "J\xc3\xa1 \xc3\xa9 o modo de agora");
            return true;
        }
        if (v.mode == "retake" && !mayRetake()) {
            notice(g, "No retake here: this map has none, or there are more than 10 people", "N\xc3\xa3o d\xc3\xa1 para jogar retake agora: este mapa n\xc3\xa3o tem, ou h\xc3\xa1 mais de 10 pessoas");
            return true;
        }
        v.kind = Vote::Mode;
        v.en = "play " + v.mode, v.pt = "jogar " + v.mode;
        for (const auto& [mode, pt] : kModes)
            if (v.mode == mode) v.pt = std::string("jogar ") + pt;
    } else if (isOne(word, {"skip", "next", "pular", "proximo"})) {
        v.kind = Vote::Skip;
        v.en = "go to the next map", v.pt = "ir para o próximo mapa";
    } else if (isOne(word, {"restart", "reiniciar"})) {
        v.kind = Vote::Restart;
        v.en = "start the match again", v.pt = "recomeçar a partida";
    } else if (word == "bots") {
        v.kind = Vote::BotsAre;
        if (isOne(lower(rest), {"off", "0", "nao", "sem"})) {
            v.rank = -1;
            v.en = "play with no bots", v.pt = "jogar sem bots";
        } else {
            std::vector<std::string> en, pt;
            for (size_t i = 0; i < kRanks.size(); i++) en.push_back(kRanks[i].name), pt.push_back(kRanksPt[i]);
            v.rank = meant(rest, en);
            if (v.rank < 0) v.rank = meant(rest, pt);
            if (v.rank < 0) {
                list("How? .bots off, or a rank: ", "Como? .bots off, ou um rank: ", settings_.portuguese ? pt : en);
                return true;
            }
            v.en = "play against " + en[size_t(v.rank)] + " bots", v.pt = "jogar contra bots de nível " + pt[size_t(v.rank)];
        }
    } else {
        notice(g, "There is no such command. .help shows them", "Esse comando não existe. .help mostra os que existem");
        return true;
    }
    if (!votes(g)) notice(g, "Only who plays calls a vote", "Só quem joga abre votação");
    else if (vote_) notice(g, "There is a vote already: .yes or .no", "Já há uma votação: .sim ou .nao");
    else if (going_ || room_->over()) notice(g, "The map is changing: try again in a moment", "O mapa está mudando: tente de novo daqui a pouco");
    else if (now < mayVote_ || now < g.mayCall) {
        const std::string s = std::to_string(int(std::max(mayVote_, g.mayCall) - now) + 1);
        notice(g, ("Wait " + s + " s to call another vote").c_str(), ("Espere " + s + " s para abrir outra votação").c_str());
    } else {
        v.until = now + kVotes;
        v.said[g.id] = true;
        vote_ = std::move(v);
        vote_->opened = true;
    }
    return true;
}

// Once in each step, and never while a packet is being read: what is decided may take somebody out.
void Host::votes(double now) {
    if (now >= tipAt_) {
        if (tipAt_ > 0 && !isEmpty()) {
            if (tip_++ % 2 == 0) noticeAll("Type .help in the chat to see the commands", "Digite .help no chat para ver os comandos");
            else noticeAll("To change the map: .map split   Who is here: .players", "Para trocar o mapa: .mapa split   Quem está aqui: .jogadores");
        }
        tipAt_ = now + kTips;
    }
    if (!vote_) return;
    const auto guest = [&](uint32_t id) { return std::find_if(guests_.begin(), guests_.end(), [&](const auto& g) { return g->id == id; }); };
    const bool kick = vote_->kind == Vote::Kick;
    const auto target = guest(vote_->target);
    if (kick && target == guests_.end()) {
        vote_.reset();
        mayVote_ = now + kBetween;
        return noticeAll("The vote is over: they left", "A votação acabou: a pessoa saiu");
    }
    int yes = 0, no = 0;
    for (const auto& g : guests_)
        if (const auto i = vote_->said.find(g->id); votes(*g) && i != vote_->said.end()) (i->second ? yes : no)++;
    const int voters = int(std::count_if(guests_.begin(), guests_.end(), [&](const auto& g) { return votes(*g); }));
    const int can = voters - (kick && votes(**target));
    const int needs = kick ? std::max(2, (can * 3 + 4) / 5) : can / 2 + 1;  // 60%, or more than half
    const std::string count = std::to_string(yes) + "/" + std::to_string(needs);
    const bool passed = yes >= needs && can > 0;
    if (std::exchange(vote_->opened, false) && !passed) {
        const auto by = guest(vote_->by);
        const std::string who = by == guests_.end() ? "?" : (*by)->name;
        noticeAll(who + " wants to " + vote_->en + ".  .yes or .no  (" + count + ", 30 s)", who + " quer " + vote_->pt + ".  .sim ou .nao  (" + count + ", 30 s)");
        vote_->news = false;
    } else if (std::exchange(vote_->news, false) && !passed) noticeAll("Votes: " + count + " yes, " + std::to_string(no) + " no", "Votos: " + count + " sim, " + std::to_string(no) + " não");
    if (!passed) {
        if (now < vote_->until && can - no >= needs) return;
        if (const auto by = guest(vote_->by); by != guests_.end()) (*by)->mayCall = now + kAgain;
        vote_.reset();
        mayVote_ = now + kBetween;
        return noticeAll("The vote did not pass", "A votação não passou");
    }
    const Vote v = std::move(*vote_);
    vote_.reset();
    mayVote_ = now + kBetween;
    noticeAll("Decided: " + v.en, "Decidido: " + v.pt);
    if (log) log("vote: " + v.en);
    switch (v.kind) {
        case Vote::Kick: {
            const Guest& g = **target;
            // friends in the same house have the same address: then it is this name that stays out
            const bool shared = std::count_if(guests_.begin(), guests_.end(), [&](const auto& o) { return home(o->at) == home(g.at); }) > 1;
            if (out_.size() >= 256) out_.erase(out_.begin());
            out_.push_back({home(g.at), shared ? g.asked : "", now + kOut});
            drop(size_t(target - guests_.begin()), No::Kicked, "voted out");
            break;
        }
        case Vote::Map:
            if (pick) pick(v.map), going_ = true;
            break;
        case Vote::Mode:
            if (v.mode == "retake" && !mayRetake()) return noticeAll("No retake now", "N\xc3\xa3o d\xc3\xa1 para jogar retake agora");  // somebody came meanwhile
            setMode(settings_.room, v.mode);
            begin(stage_);
            break;
        case Vote::Skip: going_ = true; break;
        case Vote::BotsAre:
            settings_.room.bots = v.rank >= 0;
            if (v.rank >= 0) settings_.room.rank = v.rank;
            [[fallthrough]];
        case Vote::Restart: begin(stage_); break;
    }
}

// The places of a retake are ten, and nobody is taken out to make room for it.
bool Host::mayRetake() const {
    return RetakeRounds(stage().retakes).any() && std::all_of(guests_.begin(), guests_.end(), [](const auto& g) { return g->watches || g->place < 2 * RetakeRounds::kTeam; });
}

bool Host::isOut(const Address& a, const std::string& name, double now) {
    std::erase_if(out_, [&](const Out& o) { return now >= o.until; });
    return std::any_of(out_.begin(), out_.end(), [&](const Out& o) { return o.ip == home(a) && (o.name.empty() || lower(o.name) == lower(name)); });
}
