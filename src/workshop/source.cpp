#include "workshop/source.h"
#include "game/drills/drill_code.h"
#include "workshop/json.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace workshop {

namespace {
    // How many bytes the letter at this place has; 0: it is not UTF-8.
    size_t letterAt(const std::string& s, size_t at) {
        const unsigned char c = static_cast<unsigned char>(s[at]);
        const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (!n || at + n > s.size()) return 0;
        for (size_t k = 1; k < n; k++)
            if ((static_cast<unsigned char>(s[at + k]) & 0xC0) != 0x80) return 0;
        const unsigned char next = n > 1 ? static_cast<unsigned char>(s[at + 1]) : 0;
        if ((c == 0xE0 && next < 0xA0) || (c == 0xED && next > 0x9F) || (c == 0xF0 && next < 0x90) || (c == 0xF4 && next > 0x8F)) return 0;
        return n;
    }

    bool isPlain(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

    bool isId(const std::string& s) { return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), isPlain); }

    // It is opened in the browser, so only an issue of the repository of the list.
    bool isPage(const std::string& url) {
        static const std::string kIssues = std::string(kRepository) + "/issues/";
        return url.starts_with(kIssues) && url.size() > kIssues.size() && url.size() < kIssues.size() + 12
            && url.find_first_not_of("0123456789", kIssues.size()) == std::string::npos;
    }

    // For the value of an address.
    std::string escaped(const std::string& text) {
        std::string s;
        for (const char c : text) {
            if (isPlain(c) || c == '-' || c == '.' || c == '_') s += c;
            else s += '%', s += "0123456789ABCDEF"[static_cast<unsigned char>(c) >> 4], s += "0123456789ABCDEF"[c & 15];
        }
        return s;
    }
}

std::string clean(const std::string& text, size_t most, bool lines) {
    std::string out;
    for (size_t at = 0; at < text.size();) {
        const size_t n = letterAt(text, at);
        if (!n) {
            at++;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(text[at]);
        const bool control = (c < 32 && !(lines && c == '\n')) || c == 127 || (n == 2 && c == 0xC2 && static_cast<unsigned char>(text[at + 1]) < 0xA0);
        // the marks that turn the direction of a text around
        const std::string letter = text.substr(at, n);
        const bool turns = n == 3 && ((letter >= "\xE2\x80\xAA" && letter <= "\xE2\x80\xAE") || (letter >= "\xE2\x81\xA6" && letter <= "\xE2\x81\xA9"));
        at += n;
        if (control || turns) continue;
        if (out.size() + n > most) break;
        out += letter;
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
    return out;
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

std::optional<std::vector<Item>> readList(const std::string& json) {
    if (json.size() > kLargestList) return {};
    const auto all = Json::read(json);
    if (!all || (*all)["valengine"].number < 1 || (*all)["items"].kind != Json::Kind::List) return {};
    std::vector<Item> items;
    std::set<std::string> ids;
    for (const Json& j : (*all)["items"].list) {
        if (items.size() == kMostItems) break;
        Item i;
        i.id = j["id"].text;
        i.title = clean(j["title"].text, kLongestTitle);
        i.author = clean(j["author"].text, kLongestAuthor);
        i.about = clean(j["about"].text, kLongestAbout, true);
        i.code = j["code"].text;
        DrillPlan plan;
        std::string why;
        // another kind is of a newer version of the game
        if (j["kind"].text != "drill" || !isId(i.id) || i.title.empty() || !readDrillCode(i.code, plan, why) || plan.spots.empty() || !ids.insert(i.id).second) continue;
        i.map = plan.map;
        i.defense = plan.defense;
        i.parts = int(plan.spots.size());
        if (isPage(j["vote"].text)) {
            const auto count = [&](const char* name) { return int(std::clamp(j[name].number, 0., 1e6)); };
            i.page = j["vote"].text;
            i.votes = count("votes");
            i.against = count("against");
            i.week = std::min(count("week"), i.votes);
        }
        i.updated = (long long)(std::clamp(j["updated"].number, 0., 1e12));
        items.push_back(std::move(i));
    }
    return items;
}

std::string itemJson(const Item& i) {
    return "{\"id\": " + inQuotes(i.id) + ", \"kind\": \"drill\", \"title\": " + inQuotes(i.title) + ", \"author\": " + inQuotes(i.author) + ", \"about\": " + inQuotes(i.about)
        + ", \"code\": " + inQuotes(i.code) + ", \"vote\": " + inQuotes(i.page) + ", \"votes\": " + std::to_string(i.votes) + ", \"against\": " + std::to_string(i.against)
        + ", \"week\": " + std::to_string(i.week) + ", \"updated\": " + std::to_string(i.updated) + "}";
}

Share shareLink(const std::string& title, const std::string& code) {
    const std::string form = std::string(kRepository) + "/issues/new?template=drill.yml&title=" + escaped(clean(title, kLongestTitle));
    const std::string whole = form + "&code=" + escaped(code);
    return whole.size() <= kLongestLink ? Share{whole, true} : Share{form, false};
}

}
