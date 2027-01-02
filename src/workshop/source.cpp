#include "workshop/source.h"
#include "game/drills/drill_code.h"
#include "workshop/json.h"
#include "workshop/shared.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace workshop {

namespace {
    bool isPlain(unsigned char c) { return c < 128 && std::isalnum(c); }
    bool onlyHas(const std::string& s, const char* others) {
        return std::all_of(s.begin(), s.end(), [&](char c) { return isPlain(static_cast<unsigned char>(c)) || std::string(others).find(c) != std::string::npos; });
    }

    // A name of the internet: not a number, which may be the router or another device of the house, nor the names that networks give to their own.
    // A name that leads to one of them gets nothing either: it would need a certificate for that name.
    bool isPublic(std::string host) {
        host = host.substr(0, host.find(':'));
        std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        const size_t dot = host.find_last_of('.');
        if (dot == std::string::npos || dot + 1 == host.size() || !std::isalpha(static_cast<unsigned char>(host[dot + 1]))) return false;
        const std::string last = host.substr(dot + 1);
        for (const char* own : {"localhost", "local", "localdomain", "lan", "home", "internal", "intranet", "corp", "private", "arpa"})
            if (last == own) return false;
        return true;
    }

    // https://host[:port]/path, with nothing that could be read in two ways: no user, no control characters, no backslash.
    bool isAddress(const std::string& url, bool local) {
        size_t at = 0;
        if (url.starts_with("https://")) at = 8;
        else if (local && url.starts_with("http://127.0.0.1:")) at = 7;
        else return false;
        if (url.size() > 1000) return false;
        const size_t end = url.find('/', at);
        if (end == std::string::npos || end == at) return false;
        const std::string host = url.substr(at, end - at);
        return (at == 7 || isPublic(host)) && onlyHas(host, ".-:") && onlyHas(url.substr(end), "/._~%-+=&?,;:@!$'()*");
    }

    // Beside the list, or anywhere else when it is whole.
    std::string near(const std::string& list, const std::string& url, bool local) {
        if (isAddress(url, local)) return url;
        if (url.empty() || url.size() > 300 || !onlyHas(url, "/._~%-+") || url[0] == '/' || url.find("..") != std::string::npos) return "";
        return list.substr(0, list.find_last_of('/', list.find('?')) + 1) + url;
    }

    File fileOf(const Json& j, const std::string& list, uint64_t most, bool local) {
        File f{near(list, j["url"].text, local), j["sha256"].text, 0};
        const double size = j["size"].number;
        if (f.url.empty() || !isHash(f.sha256) || !(size >= 1 && size <= double(most))) return {};
        f.size = uint64_t(size);
        return f;
    }
}

bool sameOwner(const std::string& a, const std::string& b) {
    const auto folder = [](const std::string& s) { return s.substr(0, s.find_last_of('/', s.find('?')) + 1); };
    return folder(a) == folder(b);
}

bool isHash(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool isId(const std::string& s) { return !s.empty() && s.size() <= 150 && onlyHas(s, "._-"); }

std::string addressOf(const std::string& typed, bool local) {
    std::string s = typed;
    std::erase_if(s, [](char c) { return static_cast<unsigned char>(c) <= ' '; });
    if (s.find("://") == std::string::npos) s = "https://" + s;
    s = s.substr(0, s.find('#'));
    if (s.starts_with("https://www.github.com/")) s.erase(8, 4);
    if (s.starts_with("https://github.com/")) {
        const std::string rest = s.substr(19);
        const size_t bar = rest.find('/');
        if (bar == std::string::npos) return "";
        const std::string owner = rest.substr(0, bar);
        std::string name = rest.substr(bar + 1, rest.find('/', bar + 1) - bar - 1);
        if (rest.find("/releases/download/") == std::string::npos && rest.find("/releases/latest/download/") == std::string::npos && rest.find("/raw/") == std::string::npos) {
            if (name.ends_with(".git")) name.resize(name.size() - 4);
            if (owner.empty() || name.empty() || name == "." || name == ".." || !onlyHas(owner, "-") || !onlyHas(name, "._-")) return "";
            return "https://github.com/" + owner + '/' + name + "/releases/latest/download/workshop.json";
        }
    }
    // a website: its list is at the top of it
    if (const size_t at = s.find('/', s.find("://") + 3); at == std::string::npos) s += "/workshop.json";
    else if (s.back() == '/') s += "workshop.json";
    else if (!s.substr(0, s.find('?')).ends_with(".json")) s += "/workshop.json";
    return isAddress(s, local) ? s : "";
}

// It is opened in the browser, so only an issue of GitHub.
static bool isVotePage(const std::string& url) {
    static constexpr char kGitHub[] = "https://github.com/";
    if (!url.starts_with(kGitHub) || url.size() > 300) return false;
    const size_t name = url.find('/', sizeof kGitHub - 1), issues = name == std::string::npos ? name : url.find('/', name + 1);
    if (issues == std::string::npos || url.compare(issues, 8, "/issues/") != 0 || !isId(url.substr(name + 1, issues - name - 1))
        || !isId(url.substr(sizeof kGitHub - 1, name - sizeof kGitHub + 1))) return false;
    const std::string number = url.substr(issues + 8);
    return !number.empty() && number.find_first_not_of("0123456789") == std::string::npos;
}

void sortBy(Order order, std::vector<const Item*>& items) {
    // the lowest it surely is, as Wilson says
    const auto worth = [](const Item* i) {
        const double n = i->votes + i->against, z = 1.96 * 1.96, p = n ? i->votes / n : 0;
        return n ? (p + z / (2 * n) - 1.96 * std::sqrt((p * (1 - p) + z / (4 * n)) / n)) / (1 + z / n) : 0;
    };
    std::stable_sort(items.begin(), items.end(), [&](const Item* a, const Item* b) {
        if (order == Order::Name) return _stricmp(a->title.c_str(), b->title.c_str()) < 0;
        if (order == Order::Trending && a->week != b->week) return a->week > b->week;
        if (order == Order::Votes && a->votes != b->votes) return a->votes > b->votes;
        if (order != Order::Newest)
            if (const double x = worth(a), y = worth(b); x != y) return x > y;
        return a->updated > b->updated;
    });
}

std::optional<List> readList(const std::string& json, const std::string& address, bool local) {
    if (json.size() > kLargestList) return {};
    const auto all = Json::read(json);
    if (!all || (*all)["valengine"].number < 1 || (*all)["items"].kind != Json::Kind::List) return {};
    List r;
    r.name = clean((*all)["name"].text, kLongestTitle);
    for (const Json& j : (*all)["items"].list) {
        if (r.items.size() == kMostItems) break;
        Item i;
        i.source = address;
        i.id = j["id"].text;
        i.title = clean(j["title"].text, kLongestTitle);
        i.author = clean(j["author"].text, kLongestAuthor);
        i.about = clean(j["about"].text, kLongestAbout, true);
        if (!isId(i.id) || i.title.empty() || std::any_of(r.items.begin(), r.items.end(), [&](const Item& o) { return o.id == i.id; })) continue;
        i.cover = near(address, j["cover"].text, local);
        for (const Json& p : j["pictures"].list)
            if (const std::string url = near(address, p.text, local); !url.empty() && i.pictures.size() < kMostPictures) i.pictures.push_back(url);
        if (isVotePage(j["vote"].text)) {
            const auto count = [&](const char* name) { return int(std::clamp(j[name].number, 0., 1e6)); };
            i.vote = j["vote"].text;
            i.votes = count("votes");
            i.against = count("against");
            i.week = std::min(count("week"), i.votes);
        }
        i.updated = (long long)(std::clamp(j["updated"].number, 0., 1e12));
        const std::string& kind = j["kind"].text;
        if (kind == "drill") {
            // what the code says, and not what the list says of it
            DrillPlan plan;
            std::string why;
            i.code = j["code"].text;
            if (readDrillCode(i.code, plan, why) && !plan.spots.empty()) {
                i.kind = Kind::Drill;
                i.map = plan.map;
                i.defense = plan.defense;
                i.parts = int(plan.spots.size());
            }
        } else if (kind == "song") {
            i.file = fileOf(j["file"], address, kLongestSong, local);
            i.video = fileOf(j["video"], address, kLargestVideo, local);
            if (i.file.url.empty() || i.video.url.empty()) continue;
            i.kind = Kind::Song;
        } else if (kind.empty()) continue;
        r.items.push_back(std::move(i));
    }
    for (const Json& s : (*all)["sources"].list)
        if (const std::string a = addressOf(s.text, local); !a.empty() && a != address && r.sources.size() < kMostSources
            && std::find(r.sources.begin(), r.sources.end(), a) == r.sources.end()) r.sources.push_back(a);
    return r;
}

std::string itemJson(const Item& i) {
    std::string s = "{\"id\": " + inQuotes(i.id) + ", \"kind\": " + (i.kind == Kind::Drill ? "\"drill\"" : "\"song\"") + ", \"title\": " + inQuotes(i.title)
        + ", \"author\": " + inQuotes(i.author) + ", \"about\": " + inQuotes(i.about) + ", \"cover\": " + inQuotes(i.cover) + ", \"pictures\": [";
    for (size_t k = 0; k < i.pictures.size(); k++) s += (k ? ", " : "") + inQuotes(i.pictures[k]);
    s += "]";
    if (i.kind == Kind::Drill)
        return s + ", \"map\": " + inQuotes(i.map) + ", \"side\": " + (i.defense ? "\"defense\"" : "\"attack\"") + ", \"parts\": " + std::to_string(i.parts)
            + ", \"code\": " + inQuotes(i.code) + "}";
    const auto file = [](const File& f) { return "{\"url\": " + inQuotes(f.url) + ", \"size\": " + std::to_string(f.size) + ", \"sha256\": " + inQuotes(f.sha256) + "}"; };
    return s + ", \"file\": " + file(i.file) + ", \"video\": " + file(i.video) + "}";
}

std::optional<Link> readLink(const std::string& text, bool local) {
    static const std::string kStart = "valengine://workshop";
    if (text.size() > 3000 || !text.starts_with(kStart)) return {};
    std::string rest = text.substr(kStart.size());
    if (rest.starts_with("/")) rest.erase(0, 1);  // browsers add it
    if (!rest.starts_with("?")) return {};
    Link link;
    for (size_t at = 1; at < rest.size();) {
        const size_t end = std::min(rest.find('&', at), rest.size()), same = rest.find('=', at);
        if (same < end) {
            std::string value;
            for (size_t k = same + 1; k < end; k++) {
                if (rest[k] != '%') value += rest[k];
                else if (k + 2 < end && std::isxdigit(static_cast<unsigned char>(rest[k + 1])) && std::isxdigit(static_cast<unsigned char>(rest[k + 2])))
                    value += char(std::stoi(rest.substr(k + 1, 2), nullptr, 16)), k += 2;
                else return {};
            }
            const std::string name = rest.substr(at, same - at);
            if (name == "source") link.address = addressOf(value, local);
            else if (name == "item") link.item = value;
        }
        at = end + 1;
    }
    if (link.address.empty() || (!link.item.empty() && !isId(link.item))) return {};
    return link;
}

}
