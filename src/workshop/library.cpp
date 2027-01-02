#include "workshop/library.h"
#include "engine/core/safe_file.h"
#include "game/ui/language.h"
#include "update/download.h"
#include "update/package.h"
#include "workshop/json.h"
#include "workshop/shared.h"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <atomic>
#include <chrono>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace fs = std::filesystem;

namespace workshop {

namespace {
    constexpr uint64_t kGiga = 1ull << 30;
    constexpr auto kLongestWait = std::chrono::seconds(60);  // for a list or a picture, which are small

    std::string readAll(const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }

    std::string utf8(const fs::path& p) {
        const auto s = p.u8string();
        return {s.begin(), s.end()};
    }
    fs::path pathOf(const std::string& s) { return std::u8string(s.begin(), s.end()); }

    // A short name for an address, the same every time.
    std::string markOf(const std::string& text) {
        uint64_t h = 14695981039346656037ull;
        for (const unsigned char c : text) h = (h ^ c) * 1099511628211ull;
        std::string s;
        for (int k = 60; k >= 0; k -= 4) s += "0123456789abcdef"[h >> k & 15];
        return s;
    }

    bool get(const std::string& url, uint64_t most, const fs::path& to, bool local, const std::atomic<bool>& cancel, const std::function<void(uint64_t)>& progress = [](uint64_t) {}) {
        std::error_code e;
        fs::create_directories(to.parent_path(), e);
        if (update::download({"", local && url.starts_with("http://")}, url, most, to, cancel, progress)) return true;
        fs::remove(to, e);
        return false;
    }

    // The same, for what is small: who sends it a letter at a time does not hold the others.
    bool getSoon(const std::string& url, uint64_t most, const fs::path& to, bool local, const std::atomic<bool>& cancel) {
        const auto start = std::chrono::steady_clock::now();
        std::atomic<bool> halt = cancel.load();
        return get(url, most, to, local, halt, [&](uint64_t) { if (cancel || std::chrono::steady_clock::now() - start > kLongestWait) halt = true; });
    }

    // The ending says nothing of what is inside: an MP4 starts with the size of its first box, and its name.
    bool isVideo(const fs::path& file) {
        char head[12]{};
        std::ifstream in(file, std::ios::binary);
        return in.read(head, sizeof head) && std::string(head + 4, 4) == "ftyp";
    }

    uint64_t sizeOf(const Library::Entry& e) { return e.item.kind == Kind::Song && e.state == Library::State::Ready ? e.item.size() : 0; }
}

std::vector<size_t> toFree(const std::vector<Library::Entry>& entries, uint64_t need, uint64_t limit, const std::string& except, bool& fits) {
    fits = true;
    uint64_t used = need;
    std::vector<size_t> can;
    for (size_t k = 0; k < entries.size(); k++) {
        const Library::Entry& e = entries[k];
        if (!sizeOf(e) || e.item.key() == except) continue;
        used += sizeOf(e);
        if (!e.keep) can.push_back(k);
    }
    if (!limit || used <= limit) return {};
    std::stable_sort(can.begin(), can.end(), [&](size_t a, size_t b) { return entries[a].used < entries[b].used; });
    std::vector<size_t> r;
    for (const size_t k : can) {
        r.push_back(k);
        used -= entries[k].item.video.size;
        if (used <= limit) return r;
    }
    fits = false;
    return {};
}

struct Library::Shared {
    fs::path folder, file;
    bool local = false;
    mutable std::mutex mutex;
    std::atomic<unsigned> revision{1};

    std::vector<Source> sources;
    struct Read { std::string address, through; List list; };
    std::vector<Read> read;
    std::vector<Entry> entries;
    uint64_t limit = 5 * kGiga;
    bool updates = false;  // a new version is only downloaded when the player says so
    std::string page, playing;
    bool refreshes = false, again = false, works = false;
    std::string current;  // what is being downloaded
    std::shared_ptr<std::atomic<bool>> cancels = std::make_shared<std::atomic<bool>>(false);

    // The rest asks for the mutex to be held.
    Entry* find(const std::string& key) {
        const auto i = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.item.key() == key; });
        return i == entries.end() ? nullptr : &*i;
    }
    fs::path home(const Entry& e) const { return folder / pathOf(e.folder); }

    void save() {
        revision++;
        std::string s = "{\"version\": 1, \"limit\": " + std::to_string(limit) + ", \"updates\": " + (updates ? "true" : "false") + ", \"page\": " + inQuotes(page) + ",\n\"sources\": [";
        for (size_t k = 0; k < sources.size(); k++) s += std::string(k ? "," : "") + "\n  {\"address\": " + inQuotes(sources[k].address) + ", \"name\": " + inQuotes(sources[k].name) + "}";
        s += "],\n\"entries\": [";
        for (size_t k = 0; k < entries.size(); k++) {
            const Entry& e = entries[k];
            s += std::string(k ? "," : "") + "\n  {\"source\": " + inQuotes(e.item.source) + ", \"freed\": " + (e.state == State::Freed ? "true" : "false") + ", \"keep\": "
                + (e.keep ? "true" : "false") + ", \"new\": " + (e.hasNew ? "true" : "false") + ", \"used\": " + std::to_string(e.used) + ", \"folder\": " + inQuotes(e.folder)
                + ", \"has\": " + inQuotes(e.has) + ", \"hasVideo\": " + inQuotes(e.hasVideo) + ", \"drill\": " + inQuotes(e.drill) + ", \"own\": " + (e.own ? "true" : "false") + ",\n   \"item\": " + itemJson(e.item) + "}";
        }
        s += "]}\n";
        std::error_code error;
        fs::create_directories(file.parent_path(), error);
        fs::path fresh = file;
        fresh += L".tmp";
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << s;
        out.close();
        if (out) settleFile(fresh, file);
    }

    void load() {
        const std::string text = readAll(file);
        const auto all = Json::read(text);
        if (!all || (*all)["version"].number != 1) {
            // written by something else, or by a newer version: it is not lost
            std::error_code error;
            if (!text.empty()) fs::rename(file, file.wstring() + L".old", error);
            return;
        }
        const Json& j = *all;
        limit = uint64_t(std::clamp(j["limit"].number, 0., 1e15));
        updates = j["updates"].number != 0;
        page = j["page"].text;
        for (const Json& x : j["sources"].list)
            if (const std::string a = addressOf(x["address"].text, local); !a.empty()) sources.push_back({a, clean(x["name"].text, kLongestTitle), "", false, false, 0, 0});
        for (const Json& x : j["entries"].list) {
            // the same rules as when it came
            const std::string source = x["source"].text;
            const Json& i = x["item"];
            std::string one = "{\"valengine\": 1, \"items\": [";
            Item item;
            item.id = i["id"].text;
            item.kind = i["kind"].text == "drill" ? Kind::Drill : Kind::Song;
            item.title = i["title"].text;
            item.author = i["author"].text;
            item.about = i["about"].text;
            item.cover = i["cover"].text;
            item.map = i["map"].text;
            item.code = i["code"].text;
            for (const Json& p : i["pictures"].list) item.pictures.push_back(p.text);
            const auto fileOf = [](const Json& f) { return File{f["url"].text, f["sha256"].text, uint64_t(std::clamp(f["size"].number, 0., 1e12))}; };
            item.file = fileOf(i["file"]);
            item.video = fileOf(i["video"]);
            const auto list = readList(one + itemJson(item) + "]}", source, local);
            if (!list || list->items.empty() || list->items[0].kind == Kind::Other) continue;
            Entry e;
            e.item = list->items[0];
            e.keep = x["keep"].number != 0;
            e.hasNew = x["new"].number != 0;
            e.used = (long long)(x["used"].number);
            e.folder = x["folder"].text;
            e.has = x["has"].text;
            e.hasVideo = x["hasVideo"].text;
            e.drill = x["drill"].text;
            if (e.drill.find_first_of("/\\:") != std::string::npos) e.drill.clear();
            e.own = x["own"].number != 0;
            if (e.item.kind == Kind::Song) {
                if (e.folder.empty() || e.folder.find_first_of("/\\:") != std::string::npos || e.folder.find("..") != std::string::npos) continue;
                std::error_code error;
                const bool there = fs::exists(home(e) / L"song.beatmap", error), video = fs::exists(home(e) / L"video.mp4", error);
                e.state = there && video && e.has == e.item.content() ? State::Ready : there && x["freed"].number != 0 ? State::Freed : State::Failed;
                if (e.state == State::Failed) e.error = trLater("It was not downloaded to the end.");
            } else e.state = State::Ready;
            entries.push_back(std::move(e));
        }
    }

    uint64_t used() const {
        uint64_t n = 0;
        for (const Entry& e : entries) n += sizeOf(e);
        return n;
    }

    // True when the video is gone. The one that plays is open, and Windows does not let it go either.
    bool freeVideo(Entry& e) {
        std::error_code error;
        if (e.folder == playing && !playing.empty()) return false;
        fs::remove(home(e) / L"video.mp4", error);
        if (error) return false;
        e.state = State::Freed;
        e.hasVideo.clear();
        return true;
    }

    bool makeRoom(uint64_t need, const std::string& except) {
        std::vector<Entry> now = entries;
        for (Entry& e : now)
            if (e.folder == playing && !playing.empty()) e.keep = true;
        bool fits = true;
        for (const size_t k : toFree(now, need, limit, except, fits))
            if (!freeVideo(entries[k])) fits = false;
        return fits;
    }
};

Library::Library(fs::path folder, fs::path file, bool local) : s_(std::make_shared<Shared>()) {
    s_->folder = std::move(folder);
    s_->file = std::move(file);
    s_->local = local;
    s_->load();
}

Library::~Library() { *s_->cancels = true; }

unsigned Library::revision() const { return s_->revision; }

Library::View Library::view() const {
    const std::lock_guard lock(s_->mutex);
    View v{s_->sources, {}, s_->entries, s_->used(), s_->limit, s_->updates, s_->refreshes, s_->page};
    std::map<std::string, size_t> seen;  // where each one is; the same thing may come from its author and from a website that gathers many
    for (const auto& r : s_->read)
        for (const Item& i : r.list.items)
            if (i.kind == Kind::Other) v.items.push_back(i);
            else if (const auto [at, isNew] = seen.emplace(i.content(), v.items.size()); isNew) v.items.push_back(i);
            else if (Item& o = v.items[at->second]; !i.vote.empty() && o.vote.empty() && o.kind == i.kind)
                // its author's own list does not know the votes that a website has of it
                o.vote = i.vote, o.votes = i.votes, o.against = i.against, o.week = i.week, o.updated = i.updated;
    return v;
}

std::string Library::add(const std::string& typed) {
    const std::string a = addressOf(typed, s_->local);
    if (a.empty()) return trLater("This is not a link to a workshop. It is like github.com/name/repository, or the address of a website.");
    {
        const std::lock_guard lock(s_->mutex);
        if (std::any_of(s_->sources.begin(), s_->sources.end(), [&](const Source& x) { return x.address == a; })) return trLater("You already have it.");
        if (s_->sources.size() == kMostSources) return "Only " + std::to_string(kMostSources) + " links fit.";
        s_->sources.push_back({a, "", "", false, false, 0, 0});
        s_->save();
    }
    refresh();
    return "";
}

void Library::leave(const std::string& address) {
    const std::lock_guard lock(s_->mutex);
    std::erase_if(s_->sources, [&](const Source& x) { return x.address == address; });
    std::erase_if(s_->read, [&](const Shared::Read& r) { return r.address == address || r.through == address; });
    s_->save();
}

void Library::refresh() {
    {
        const std::lock_guard lock(s_->mutex);
        s_->revision++;
        if (s_->refreshes) {
            s_->again = true;
            return;
        }
        s_->refreshes = true;
        for (Source& x : s_->sources) x.reading = true;
    }
    std::thread([s = s_] {
        const auto readOne = [&](const std::string& address, int number, std::string& error) -> std::optional<List> {
            const fs::path to = s->folder / L"cache" / (L"list" + std::to_wstring(number) + L".part");
            std::error_code e;
            if (!getSoon(address, kLargestList, to, s->local, *s->cancels)) {
                error = trLater("It did not answer, or has no workshop.json.");
                return {};
            }
            auto list = readList(readAll(to), address, s->local);
            fs::remove(to, e);
            if (!list) error = trLater("What is there is not a workshop.json.");
            return list;
        };
        while (true) {
            std::vector<std::string> wanted;
            {
                const std::lock_guard lock(s->mutex);
                s->again = false;
                for (const Source& x : s->sources) wanted.push_back(x.address);
            }
            std::set<std::string> done(wanted.begin(), wanted.end());
            size_t extra = 0;
            for (const std::string& address : wanted) {
                std::vector<Shared::Read> fresh;
                std::string error;
                auto list = readOne(address, 0, error);
                size_t recommended = 0, room = kMostItems;  // room: for what the recommended ones have, all together
                if (list) {
                    // one level only: a list cannot send the game around the internet
                    for (const std::string& other : list->sources) {
                        if (extra == kMostSources || !done.insert(other).second) continue;
                        extra++;
                        std::string ignored;
                        auto l = readOne(other, 1, ignored);
                        if (!l) continue;
                        if (l->items.size() > room) l->items.resize(room);
                        room -= l->items.size();
                        fresh.push_back({other, address, std::move(*l)});
                        recommended++;
                    }
                }
                const std::lock_guard lock(s->mutex);
                const auto x = std::find_if(s->sources.begin(), s->sources.end(), [&](const Source& o) { return o.address == address; });
                if (x == s->sources.end()) continue;  // left in the meantime
                x->reading = false;
                x->asked = true;
                x->error = error;
                if (list) {
                    x->name = list->name;
                    x->items = list->items.size();
                    x->recommended = recommended;
                    fresh.insert(fresh.begin(), {address, "", std::move(*list)});
                    std::erase_if(s->read, [&](const Shared::Read& r) { return r.address == address || r.through == address; });
                    for (auto& r : fresh) s->read.push_back(std::move(r));
                }
                for (const auto& r : s->read)
                    for (const Item& i : r.list.items) {
                        const auto e = std::find_if(s->entries.begin(), s->entries.end(), [&](const Entry& o) {
                            return o.item.id == i.id && o.item.kind == i.kind && sameOwner(o.item.source, i.source);
                        });
                        if (e == s->entries.end()) continue;
                        const bool isNew = e->item.content() != i.content();
                        if (isNew && !s->updates) {
                            e->hasNew = true;
                            continue;
                        }
                        if (e->item.key() == s->current && (isNew || i.key() != s->current)) continue;  // the next time
                        e->item = i;
                        e->hasNew = false;
                        if (isNew && i.kind == Kind::Song && e->state != State::Freed) e->state = State::Waiting, e->error.clear();
                    }
                s->save();
            }
            const std::lock_guard lock(s->mutex);
            if (s->again && !*s->cancels) {
                for (Source& x : s->sources) x.reading = true;
                continue;
            }
            s->refreshes = false;
            s->revision++;
            break;
        }
        work(s);
    }).detach();
}

// One download at a time, until there is nothing waiting.
void Library::work(const std::shared_ptr<Shared>& s) {
    {
        const std::lock_guard lock(s->mutex);
        if (s->works || *s->cancels) return;
        s->works = true;
    }
    std::thread([s] {
        while (true) {
            Entry job;
            std::shared_ptr<std::atomic<bool>> stop;
            {
                const std::lock_guard lock(s->mutex);
                const auto next = std::find_if(s->entries.begin(), s->entries.end(), [](const Entry& e) { return e.state == State::Waiting; });
                if (next == s->entries.end() || *s->cancels) {
                    s->works = false;
                    s->current.clear();
                    return;
                }
                s->current = next->item.key();
                stop = s->cancels;
                const uint64_t need = next->item.size();
                if (!s->makeRoom(need, s->current)) {
                    next->state = State::Failed;
                    next->error = trLater("It does not fit in the space of the workshop. Raise the limit, or free some space, in SUBSCRIBED.");
                    s->save();
                    continue;
                }
                next->state = State::Downloading;
                next->done = 0;
                job = *next;
                s->revision++;
            }
            const Item& i = job.item;
            const fs::path home = s->home(job), song = home / L"song.beatmap", video = home / L"video.mp4", part = home / L"video.part", text = home / L"song.part";
            std::error_code e;
            std::string error;
            // asked to stop: this one was taken out, or the game closes
            const auto isWanted = [&] {
                const std::lock_guard lock(s->mutex);
                const Entry* now = s->find(i.key());
                return now && now->state == State::Downloading;
            };
            uint64_t shown = 0;
            std::atomic<bool> halt = false;
            const auto progress = [&](uint64_t n) {
                if (*stop) halt = true;
                if (n - shown < (1 << 18) && n != i.video.size) return;
                shown = n;
                const std::lock_guard lock(s->mutex);
                Entry* now = s->find(i.key());
                if (!now || now->state != State::Downloading) halt = true;
                else now->done = n, s->revision++;
            };
            if (!get(i.file.url, i.file.size, text, s->local, halt, progress)) error = trLater("The download stopped. Try again.");
            else if (update::sha256Of(text) != i.file.sha256) error = trLater("What came is not what its author published.");
            std::string beatmap;
            if (error.empty() && (beatmap = sharedSong(readAll(text), "video.mp4")).empty()) error = trLater("This song cannot be read.");
            fs::remove(text, e);
            const bool hasVideo = job.hasVideo == i.video.sha256 && fs::exists(video, e);
            if (error.empty() && !hasVideo) {
                if (!get(i.video.url, i.video.size, part, s->local, halt, progress)) error = trLater("The download stopped. Try again.");
                else if (fs::file_size(part, e) != i.video.size || update::sha256Of(part) != i.video.sha256) error = trLater("What came is not what its author published.");
                else if (!isVideo(part)) error = trLater("Its video is not an MP4.");
            }
            if (error.empty() && isWanted()) {
                const fs::path fresh = home / L"song.tmp";
                std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
                out << beatmap;
                out.close();
                if (!hasVideo && !settleFile(part, video)) error = trLater("The old version is being used. Try again when it is not.");
                else if (!out || !settleFile(fresh, song)) error = trLater("It could not be saved.");
            }
            fs::remove(part, e);
            const std::lock_guard lock(s->mutex);
            s->current.clear();
            Entry* now = s->find(i.key());
            if (!now || now->state != State::Downloading) {
                if (!now) fs::remove_all(home, e);
                s->revision++;
                continue;
            }
            now->error = error;
            now->state = error.empty() ? State::Ready : State::Failed;
            if (error.empty()) {
                now->has = i.content();
                now->hasVideo = i.video.sha256;
                now->used = std::max(now->used, (long long)std::time(nullptr));
            }
            s->save();
        }
    }).detach();
}

void Library::subscribe(const Item& item) {
    if (item.kind == Kind::Other) return;
    {
        const std::lock_guard lock(s_->mutex);
        if (s_->find(item.key())) return;
        Entry e;
        e.item = item;
        e.used = std::time(nullptr);
        if (item.kind == Kind::Song) e.folder = fileName(item.title) + ' ' + markOf(item.key());
        else e.state = State::Ready;
        s_->entries.push_back(std::move(e));
        s_->save();
    }
    work(s_);
}

void Library::unsubscribe(const std::string& key) {
    const std::lock_guard lock(s_->mutex);
    const Entry* e = s_->find(key);
    if (!e) return;
    std::error_code error;
    // the one being downloaded is cleaned by who downloads it
    if (e->item.kind == Kind::Song && !e->folder.empty() && key != s_->current) fs::remove_all(s_->home(*e), error);
    std::erase_if(s_->entries, [&](const Entry& o) { return o.item.key() == key; });
    s_->save();
}

void Library::download(const std::string& key) {
    bool reads = false;
    {
        const std::lock_guard lock(s_->mutex);
        Entry* e = s_->find(key);
        if (!e || e->state == State::Downloading || e->state == State::Waiting) return;
        if (e->hasNew)
            for (const auto& r : s_->read)
                for (const Item& i : r.list.items)
                    if (i.key() == key && i.kind == e->item.kind) e->item = i, e->hasNew = false;
        reads = e->hasNew;
        if (e->item.kind == Kind::Song) e->state = State::Waiting;
        e->error.clear();
        s_->save();
    }
    if (reads) refresh();
    work(s_);
}

void Library::cancel(const std::string& key) {
    const std::lock_guard lock(s_->mutex);
    Entry* e = s_->find(key);
    if (!e || (e->state != State::Downloading && e->state != State::Waiting)) return;
    std::error_code error;
    const bool whole = e->has == e->item.content() && fs::exists(s_->home(*e) / L"video.mp4", error);
    e->state = whole ? State::Ready : State::Failed;
    e->error = whole ? "" : "Cancelled.";
    s_->save();
}

void Library::keep(const std::string& key, bool on) {
    const std::lock_guard lock(s_->mutex);
    if (Entry* e = s_->find(key)) e->keep = on, s_->save();
}

void Library::keptDrill(const std::string& key, const std::string& file, bool own) {
    const std::lock_guard lock(s_->mutex);
    if (Entry* e = s_->find(key)) e->drill = file, e->own = own, e->has = e->item.code, s_->save();
}

void Library::limit(uint64_t bytes) {
    const std::lock_guard lock(s_->mutex);
    s_->limit = bytes;
    s_->makeRoom(0, "");
    s_->save();
}

void Library::updates(bool on) {
    const std::lock_guard lock(s_->mutex);
    s_->updates = on;
    s_->save();
}

void Library::page(const std::string& repository) {
    const std::lock_guard lock(s_->mutex);
    s_->page = clean(repository, 200);
    s_->save();
}

void Library::freeSpace() {
    const std::lock_guard lock(s_->mutex);
    for (Entry& e : s_->entries)
        if (sizeOf(e) && !e.keep) s_->freeVideo(e);
    s_->save();
}

fs::path Library::songOf(const Entry& e) const { return s_->home(e) / L"song.beatmap"; }

void Library::playing(const fs::path& song) {
    const std::lock_guard lock(s_->mutex);
    const std::string folder = song.parent_path().parent_path() == s_->folder ? utf8(song.parent_path().filename()) : "";
    if (folder == s_->playing) return;
    s_->playing = folder;
    for (Entry& e : s_->entries)
        if (!folder.empty() && e.folder == folder) e.used = std::time(nullptr), s_->save();
}

// The ones already seen stay on the disk, a hundred megabytes of them at most, so what is followed has its pictures without the internet too.
std::string Library::picture(const std::string& url) const {
    static std::atomic<unsigned> number = 0;
    const fs::path cache = s_->folder / L"cache", file = cache / pathOf(markOf(url) + ".jpg");
    std::error_code e;
    if (const std::string had = readAll(file); !had.empty()) {
        // a picture may change without changing its name: after a day it is asked for again
        if (fs::file_time_type::clock::now() - fs::last_write_time(file, e) < std::chrono::hours(24)) return had;
    }
    const fs::path part = cache / (L"picture" + std::to_wstring(number++) + L".part");
    if (!getSoon(url, kLargestPicture, part, s_->local, *s_->cancels)) return readAll(file);
    settleFile(part, file);
    std::vector<std::pair<fs::file_time_type, fs::path>> all;
    uint64_t size = 0;
    for (const auto& f : fs::directory_iterator(cache, e))
        if (f.path().extension() == L".jpg") all.emplace_back(f.last_write_time(e), f.path()), size += f.file_size(e);
    std::sort(all.begin(), all.end());
    for (const auto& [when, old] : all) {
        if (size < 100 << 20) break;
        size -= std::min(size, uint64_t(fs::file_size(old, e)));
        fs::remove(old, e);
    }
    return readAll(file);
}

}
