#include "app/refresher.h"
#include "app/i18n/i18n.h"
#include "engine/core/data_versions.h"
#include "game/rhythm/beatmap.h"
#include <algorithm>

bool Refresher::waitsFor(const std::string& name) const { return std::find(waiting_.begin(), waiting_.end(), name) != waiting_.end(); }

void Refresher::want(const std::vector<std::string>& first) {
    std::vector<std::string> front;
    for (const std::string& n : first)
        if (!tried_.contains(n) && std::find(front.begin(), front.end(), n) == front.end() && DataVersions::current().isOld(data_, n)) front.push_back(n);
    if (front.empty()) return;
    if (reader_.check() >= 0) follow(false);
    reader_.stop();  // and goes on from these
    now_.clear();
    std::erase_if(waiting_, [&](const std::string& n) { return std::find(front.begin(), front.end(), n) != front.end(); });
    waiting_.insert(waiting_.begin(), front.begin(), front.end());
}

void Refresher::finish(const std::string& name) {
    std::erase(waiting_, name);
    now_.clear();
}

// The last line may still be being written.
void Refresher::follow(bool ended) {
    const auto& log = reader_.log();
    for (; read_ + !ended < log.size(); read_++) {
        const std::string& l = log[read_];
        const size_t a = l.find('\t'), b = a == l.npos ? a : l.find('\t', a + 1);
        if (a == l.npos) continue;
        const std::string name = l.substr(a + 1, b == l.npos ? b : b - a - 1);
        if (l.starts_with("REFRESHING\t")) now_ = name;
        else if (l.starts_with("REFRESHED\t")) {
            finish(name);
            fresh.insert(name);
        } else if (l.starts_with("KEPT\t")) {
            finish(name);
            tried_.insert(name);
            failed_++;
            failure_ = b == l.npos ? "" : l.substr(b + 1);
        }
    }
}

void Refresher::step(const std::vector<std::string>& first, bool busy) {
    if (!listed_) {
        listed_ = true;
        waiting_ = DataVersions::current().old(data_);
        want(first);
    }
    const int state = reader_.check();
    if (state >= 0) follow(state > 0);
    if (state > 0 && !waiting_.empty()) {
        // it ended without getting to these: no key, no mappings, no game. They stay as they are
        failure_ = reader_.failure();
        failed_ += int(waiting_.size());
        tried_.insert(waiting_.begin(), waiting_.end());
        waiting_.clear();
    }
    if (busy) {
        reader_.stop();  // what it was reading was not in its place yet, and starts again later
        now_.clear();
    } else if (state != 0 && !waiting_.empty()) {
        std::erase_if(waiting_, [&](const std::string& n) { return !DataVersions::current().isOld(data_, n); });  // someone else already did
        if (waiting_.empty()) return;
        std::vector<std::string> args{"refresh", textOf(data_)};
        args.insert(args.end(), waiting_.begin(), waiting_.end());
        read_ = 0;
        if (reader_.init(args)) return;
        failure_ = reader_.available() ? i18n::text("the reader did not start") : i18n::text("the reader was not found");
        failed_ += int(waiting_.size());
        tried_.insert(waiting_.begin(), waiting_.end());
        waiting_.clear();
    }
}

std::string Refresher::news() const {
    if (waiting_.empty()) return {};
    if (now_.empty()) return i18n::format("chat.refresh.starting");
    const std::filesystem::path name(now_);
    const std::string folder = name.parent_path().string(), stem = name.stem().string();
    const char* what = folder == "hands" ? "chat.refresh.what.hands" : folder == "agents" ? "chat.refresh.what.agents" : folder == "voices" ? "chat.refresh.what.voices"
        : folder == "icons" ? "chat.refresh.what.pictures" : folder == "surfaces" ? "chat.refresh.what.steps" : folder == "banners" ? "chat.refresh.what.banners"
        : folder == "skins" ? "chat.refresh.what.skins" : nullptr;
    return i18n::format("chat.refresh.count", {{"what", what ? i18n::tr(what) : stem}, {"left", std::to_string(waiting_.size())}});
}
