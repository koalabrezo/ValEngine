#include "workshop/publish.h"
#include "engine/core/safe_file.h"
#include "game/ui/language.h"
#include "update/package.h"
#include "workshop/shared.h"
#include "workshop/json.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace workshop {

namespace {
    const std::string kHere = "https://github.com/here/here/releases/latest/download/";  // in place of wherever it ends up

    std::string nameOf(const std::string& url) { return url.starts_with(kHere) ? url.substr(kHere.size()) : ""; }

    bool write(const fs::path& file, const std::string& bytes) {
        fs::path fresh = file;
        fresh += L".tmp";
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << bytes;
        out.close();
        return out && settleFile(fresh, file);
    }

    std::string readAll(const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }

    bool save(const fs::path& folder, const List& list) {
        std::string s = "{\n\"valengine\": 1,\n\"name\": " + inQuotes(list.name) + ",\n\"items\": [";
        for (size_t k = 0; k < list.items.size(); k++) {
            Item i = list.items[k];
            i.cover = nameOf(i.cover);
            for (std::string& p : i.pictures) p = nameOf(p);
            i.file.url = nameOf(i.file.url);
            i.video.url = nameOf(i.video.url);
            s += (k ? ",\n  " : "\n  ") + itemJson(i);
        }
        return write(folder / L"workshop.json", s + "\n]\n}\n");
    }

    void removeFiles(const fs::path& folder, const Item& i, const std::vector<std::string>& except = {}) {
        std::vector<std::string> names{nameOf(i.cover), nameOf(i.file.url), nameOf(i.video.url)};
        for (const std::string& p : i.pictures) names.push_back(nameOf(p));
        std::error_code e;
        for (const std::string& n : names)
            if (isId(n) && n.starts_with(i.id) && std::find(except.begin(), except.end(), n) == except.end()) fs::remove(folder / n, e);
    }

    // For an address and a file, which GitHub does not rename: small letters, numbers and lines.
    std::string idOf(const std::string& title) {
        std::string s;
        for (const unsigned char c : title)
            if (c < 128 && std::isalnum(c)) s += char(std::tolower(c));
            else if (!s.empty() && s.back() != '-') s += '-';
        while (!s.empty() && s.back() == '-') s.pop_back();
        return s.empty() ? "item" : s.substr(0, 60);
    }
}

List published(const fs::path& folder) {
    auto list = readList(readAll(folder / L"workshop.json"), kHere + "workshop.json");
    return list ? std::move(*list) : List{};
}

Published publish(const fs::path& folder, const Draft& d) {
    const auto fails = [](const char* why) { return Published{"", why}; };
    std::error_code e;
    fs::create_directories(folder, e);
    List list = published(folder);
    if (list.items.empty() && fs::file_size(folder / L"workshop.json", e) > 0 && !e && !fs::exists(folder / L"workshop.json.old", e))
        fs::copy_file(folder / L"workshop.json", folder / L"workshop.json.old", e);  // it could not be read, or was empty: it is not lost
    Item i;
    i.kind = d.kind;
    i.title = clean(d.title, kLongestTitle);
    i.author = clean(d.author, kLongestAuthor);
    i.about = clean(d.about, kLongestAbout, true);
    i.source = kHere + "workshop.json";
    const auto had = [&](const std::string& id) { return std::find_if(list.items.begin(), list.items.end(), [&](const Item& o) { return o.id == id; }); };
    const auto old = d.id.empty() ? list.items.end() : had(d.id);
    if (!d.id.empty() && (old == list.items.end() || old->kind != d.kind)) return fails(trLater("It is not in the folder any more."));
    std::vector<std::string> names;
    if (d.keeps && old != list.items.end()) {
        i = *old;
        names.push_back(nameOf(i.cover));
        for (const std::string& p : i.pictures) names.push_back(nameOf(p));
    }
    if (i.title.empty()) return fails(trLater("It needs a name."));
    if (old != list.items.end()) i.id = d.id;
    else {
        const std::string first = idOf(i.title);
        i.id = first;
        for (int n = 2; had(i.id) != list.items.end(); n++) i.id = first + '-' + std::to_string(n);
    }

    const auto put = [&](const std::string& name, const std::string& bytes) {
        names.push_back(name);
        return write(folder / name, bytes);
    };
    for (size_t k = 0; !d.keeps && k < d.pictures.size() && k < kMostPictures; k++) {
        const std::string name = i.id + '-' + std::to_string(k + 1) + ".jpg";
        if (!put(name, d.pictures[k].whole)) return fails(trLater("The pictures could not be saved."));
        i.pictures.push_back(kHere + name);
    }
    if (!d.keeps && !d.pictures.empty()) {
        if (!put(i.id + ".cover.jpg", d.pictures[0].reduced)) return fails(trLater("The pictures could not be saved."));
        i.cover = kHere + i.id + ".cover.jpg";
    }
    if (d.kind == Kind::Drill) {
        i.code = d.code;
        i.map = d.map;
        i.defense = d.defense;
        i.parts = d.parts;
    } else {
        const fs::path video = folder / (i.id + ".mp4"), song = folder / (i.id + ".beatmap");
        const uint64_t size = fs::file_size(d.video, e);
        if (e) return fails(trLater("The video of this song is not there."));
        if (size > kLargestVideo) return fails(trLater("Its video is larger than 500 MB. Make it smaller, for example 720p, and try again."));
        char head[12]{};
        if (!std::ifstream(d.video, std::ios::binary).read(head, sizeof head) || std::string(head + 4, 4) != "ftyp") return fails(trLater("Only videos in MP4 can be published."));
        const std::string sha = update::sha256Of(d.video);
        // the same video is not copied again when only the orbs changed
        if (old == list.items.end() || old->video.sha256 != sha || fs::file_size(video, e) != size) {
            fs::path fresh = video;
            fresh += L".tmp";
            if (!fs::copy_file(d.video, fresh, fs::copy_options::overwrite_existing, e) || !settleFile(fresh, video)) return fails(trLater("The video could not be copied."));
            if (update::sha256Of(video) != sha) return fails(trLater("The video changed while it was copied. Try again."));
        }
        if (!put(i.id + ".beatmap", d.song)) return fails(trLater("The song could not be saved."));
        names.push_back(i.id + ".mp4");
        i.video = {kHere + i.id + ".mp4", sha, size};
        i.file = {kHere + i.id + ".beatmap", update::sha256Of(song), d.song.size()};
    }
    if (old != list.items.end()) {
        removeFiles(folder, *old, names);
        *old = i;
    } else list.items.push_back(i);
    if (list.name.empty()) list.name = i.author.empty() ? "My workshop" : clean("Workshop of " + i.author, kLongestTitle);
    if (!save(folder, list)) return fails(trLater("workshop.json could not be saved."));
    return {i.id, ""};
}

std::vector<Picture> picturesOf(const fs::path& folder, const Item& i) {
    std::vector<Picture> all;
    for (const std::string& p : i.pictures) {
        const fs::path file = folder / nameOf(p);
        // as they are: made again, they would lose a little each time
        auto picture = readyToShare(file);
        if (!picture) continue;
        picture->whole = readAll(file);
        if (all.empty())
            if (const std::string cover = readAll(folder / nameOf(i.cover)); !cover.empty()) picture->reduced = cover;
        all.push_back(std::move(*picture));
    }
    return all;
}

bool isSame(const fs::path& folder, const Item& i, const Draft& d) {
    if (d.kind == Kind::Drill) return i.code == d.code;
    std::error_code e;
    return fs::file_size(d.video, e) == i.video.size && readAll(folder / nameOf(i.file.url)) == d.song;
}

Files filesOf(const fs::path& folder) {
    Files all;
    const List list = published(folder);
    for (const Item& i : list.items) {
        std::vector<std::string> pictures = i.pictures;
        pictures.push_back(i.cover);
        for (const std::string& p : pictures)
            if (const std::string name = nameOf(p); !name.empty()) all[name] = update::sha256Of(folder / name);
        // the list already says the ones of the songs, and a video takes long to read
        for (const File& f : {i.file, i.video})
            if (const std::string name = nameOf(f.url); !name.empty()) all[name] = f.sha256;
    }
    if (!all.empty() || !list.items.empty()) all["workshop.json"] = update::sha256Of(folder / L"workshop.json");
    return all;
}

std::vector<std::string> differences(const Files& now, const Files& online) {
    std::vector<std::string> names;
    for (const auto& [name, sha] : now)
        if (const auto i = online.find(name); i == online.end() || i->second != sha) names.push_back(name);
    return names;
}

Memory remembered(const fs::path& file) {
    Memory m;
    const auto j = Json::read(readAll(file));
    if (!j) return m;
    for (const Json& x : (*j)["made"].list) m.made.push_back({x["id"].text, x["thing"].text, x["title"].text});
    for (const Json& x : (*j)["online"].list) m.online[x["name"].text] = x["sha256"].text;
    return m;
}

bool remember(const fs::path& file, const Memory& m) {
    std::string s = "{\"made\": [";
    for (size_t k = 0; k < m.made.size(); k++)
        s += (k ? ",\n  " : "\n  ") + ("{\"id\": " + inQuotes(m.made[k].id)) + ", \"thing\": " + inQuotes(m.made[k].thing) + ", \"title\": " + inQuotes(m.made[k].title) + "}";
    s += "],\n\"online\": [";
    bool first = true;
    for (const auto& [name, sha] : m.online) {
        s += (first ? "\n  " : ",\n  ") + ("{\"name\": " + inQuotes(name)) + ", \"sha256\": " + inQuotes(sha) + "}";
        first = false;
    }
    std::error_code e;
    fs::create_directories(file.parent_path(), e);
    return write(file, s + "]}\n");
}

std::string unpublish(const fs::path& folder, const std::string& id) {
    List list = published(folder);
    const auto i = std::find_if(list.items.begin(), list.items.end(), [&](const Item& o) { return o.id == id; });
    if (i == list.items.end()) return "";
    const Item gone = *i;
    list.items.erase(i);
    if (!save(folder, list)) return trLater("workshop.json could not be saved.");
    removeFiles(folder, gone);
    return "";
}

}
