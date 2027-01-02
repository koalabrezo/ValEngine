#include "game/ui/chat_commands.h"
#include <algorithm>
#include <cctype>

namespace {
    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        const size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    std::string lower(std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::string cleanText(std::string s, size_t limit) {
        for (char& c : s)
            if (static_cast<unsigned char>(c) < 32) c = ' ';
        s = trim(s);
        if (s.size() > limit) s.resize(limit);
        return s;
    }
}

std::string ChatCommands::normalizeName(std::string s) {
    s = trim(s);
    if (!s.empty() && s[0] == '/') s.erase(0, 1);
    s = lower(s);
    if (s.empty() || s.size() > kMaxName) return "";
    for (const char c : s)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') return "";
    return s;
}

ParsedCommand ChatCommands::parse(const std::string& input) {
    ParsedCommand out;
    const std::string t = trim(input);
    if (t.empty() || t[0] != '/') return out;
    out.isCommand = true;
    const size_t sp = t.find_first_of(" \t", 1);
    const std::string head = sp == std::string::npos ? t.substr(1) : t.substr(1, sp - 1);
    out.args = sp == std::string::npos ? "" : trim(t.substr(sp + 1));

    const size_t colon = head.find(':');
    if (colon != std::string::npos) {
        out.modPrefix = normalizeName(head.substr(0, colon));
        out.name = normalizeName(head.substr(colon + 1));
        out.valid = !out.modPrefix.empty() && !out.name.empty();
    } else {
        out.name = normalizeName(head);
        out.valid = !out.name.empty();
    }
    return out;
}

void ChatCommands::popUtf8Char(std::string& s) {
    while (!s.empty()) {
        const unsigned char c = static_cast<unsigned char>(s.back());
        s.pop_back();
        if ((c & 0xC0) != 0x80) break;  // stopped at leading byte
    }
}

bool ChatCommands::registerCommand(const std::string& rawName, const std::string& ownerId, const std::string& ownerName, const std::string& about) {
    const std::string name = normalizeName(rawName);
    if (name.empty()) return false;
    const std::string cleanAbout = cleanText(about, kMaxAbout);
    const std::string cleanOwner = cleanText(ownerName, 60);
    size_t owned = 0;
    for (ChatCommand& c : commands_) {
        if (c.ownerId == ownerId) {
            if (c.name == name) {
                c.ownerName = cleanOwner;
                c.about = cleanAbout;
                return true;
            }
            owned++;
        }
    }
    if (owned >= kMaxPerOwner) return false;
    commands_.push_back({name, ownerId, cleanOwner, cleanAbout});
    return true;
}

bool ChatCommands::unregisterCommand(const std::string& rawName, const std::string& ownerId) {
    const std::string name = normalizeName(rawName);
    if (name.empty()) return false;
    const auto before = commands_.size();
    std::erase_if(commands_, [&](const ChatCommand& c) { return c.ownerId == ownerId && c.name == name; });
    return commands_.size() != before;
}

void ChatCommands::forgetOwner(const std::string& ownerId) {
    std::erase_if(commands_, [&](const ChatCommand& c) { return c.ownerId == ownerId; });
}

std::vector<ChatCommand> ChatCommands::list(const std::string& filter) const {
    const std::string q = lower(trim(filter));
    const std::string qName = (!q.empty() && q[0] == '/') ? q.substr(1) : q;
    std::vector<ChatCommand> out;
    for (const ChatCommand& c : commands_) {
        if (qName.empty() || c.name == qName || lower(c.ownerId) == qName || lower(c.ownerName).find(qName) != std::string::npos
            || c.name.starts_with(qName)) {
            out.push_back(c);
        }
    }
    std::sort(out.begin(), out.end(), [](const ChatCommand& a, const ChatCommand& b) {
        const bool aBuilt = a.ownerId.empty(), bBuilt = b.ownerId.empty();
        if (aBuilt != bBuilt) return aBuilt;
        if (a.ownerName != b.ownerName) return lower(a.ownerName) < lower(b.ownerName);
        return a.name < b.name;
    });
    return out;
}

std::vector<ChatCommand> ChatCommands::matching(const ParsedCommand& parsed) const {
    std::vector<ChatCommand> out;
    if (!parsed.valid) return out;
    for (const ChatCommand& c : commands_) {
        if (c.name != parsed.name) continue;
        if (!parsed.modPrefix.empty() && lower(c.ownerId) != parsed.modPrefix) continue;
        out.push_back(c);
    }
    // Built-ins first, then mods alphabetically by ownerId for deterministic execution order.
    std::sort(out.begin(), out.end(), [](const ChatCommand& a, const ChatCommand& b) {
        const bool aBuilt = a.ownerId.empty(), bBuilt = b.ownerId.empty();
        if (aBuilt != bBuilt) return aBuilt;
        return a.ownerId < b.ownerId;
    });
    return out;
}

std::vector<ChatSuggestion> ChatCommands::suggest(const std::string& draft) const {
    const std::string t = trim(draft);
    if (t.empty() || t[0] != '/' || t.find_first_of(" \t") != std::string::npos) return {};
    const std::string body = lower(t.substr(1));
    const size_t colon = body.find(':');

    const auto all = list();
    std::vector<ChatSuggestion> prefix, contains;
    for (const ChatCommand& c : all) {
        std::string token;
        if (colon != std::string::npos) {
            if (c.ownerId.empty()) continue;
            token = lower(c.ownerId) + ":" + c.name;
        } else {
            int count = 0;
            for (const ChatCommand& o : all)
                if (o.name == c.name) count++;
            token = (count > 1 && !c.ownerId.empty()) ? lower(c.ownerId) + ":" + c.name : c.name;
        }
        const std::string owner = c.ownerId.empty() ? "" : c.ownerName;
        if (token.starts_with(body) || (colon == std::string::npos && c.name.starts_with(body))) {
            prefix.push_back({token, owner, c.about});
        } else if (!body.empty()
            && (token.find(body) != std::string::npos || lower(c.about).find(body) != std::string::npos
                || lower(c.ownerName).find(body) != std::string::npos)) {
            contains.push_back({token, owner, c.about});
        }
    }
    prefix.insert(prefix.end(), contains.begin(), contains.end());
    return prefix;
}

std::vector<std::string> ChatCommands::candidates(const std::string& draft) const {
    const std::string t = trim(draft);
    if (t.empty() || t[0] != '/' || t.find_first_of(" \t") != std::string::npos) return {};
    const std::string body = lower(t.substr(1));
    const size_t colon = body.find(':');
    std::vector<std::string> hits;
    for (const ChatCommand& c : list()) {
        std::string token;
        if (colon != std::string::npos) {
            if (c.ownerId.empty()) continue;
            token = lower(c.ownerId) + ":" + c.name;
        } else {
            token = c.name;
        }
        if (token.starts_with(body) && std::find(hits.begin(), hits.end(), token) == hits.end()) hits.push_back(token);
    }
    return hits;
}

std::string ChatCommands::complete(const std::string& draft) const {
    const auto hits = candidates(draft);
    if (hits.empty()) return draft;
    if (hits.size() == 1) return "/" + hits[0] + " ";
    std::string common = hits[0];
    for (size_t i = 1; i < hits.size(); i++) {
        size_t k = 0;
        while (k < common.size() && k < hits[i].size() && common[k] == hits[i][k]) k++;
        common.resize(k);
    }
    return "/" + common;
}

void ChatCommands::pushHistory(const std::string& raw) {
    const std::string t = trim(raw);
    if (t.empty()) return;
    if (history_.empty() || history_.back() != t) {
        history_.push_back(t);
        if (history_.size() > kMaxHistory) history_.pop_front();
    }
    resetHistoryCursor();
}

std::string ChatCommands::historyPrev(const std::string& current) {
    if (history_.empty()) return current;
    if (historyPos_ == history_.size()) liveDraft_ = current;
    if (historyPos_ > 0) historyPos_--;
    return history_[historyPos_];
}

std::string ChatCommands::historyNext() {
    if (historyPos_ >= history_.size()) return liveDraft_;
    historyPos_++;
    return historyPos_ == history_.size() ? liveDraft_ : history_[historyPos_];
}

void ChatCommands::resetHistoryCursor() {
    historyPos_ = history_.size();
    liveDraft_.clear();
}
