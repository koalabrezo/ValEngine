#include "workshop/library.h"
#include "engine/core/safe_file.h"
#include "game/drills/drill_code.h"
#include "game/ui/language.h"
#include "update/download.h"
#include "workshop/json.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace workshop {

namespace {
    constexpr int kVersion = 2;
    constexpr auto kLongestWait = std::chrono::seconds(60);

    std::string readAll(const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }
}

struct Library::Shared {
    fs::path folder, file;
    std::string address;
    bool isLocal = false;
    mutable std::mutex mutex;
    std::atomic<unsigned> revision{1};
    std::atomic<bool> cancels = false;

    std::vector<Item> items;
    std::vector<Entry> entries;
    bool updates = false, reading = false, asked = false;
    std::string error, readAt;

    // The rest asks for the mutex to be held.
    Entry* find(const std::string& id) {
        const auto i = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.item.id == id; });
        return i == entries.end() ? nullptr : &*i;
    }

    void save() {
        revision++;
        std::string s = "{\"version\": " + std::to_string(kVersion) + ", \"updates\": " + (updates ? "true" : "false") + ",\n\"entries\": [";
        for (size_t k = 0; k < entries.size(); k++) {
            const Entry& e = entries[k];
            s += std::string(k ? "," : "") + "\n  {\"new\": " + (e.hasNew ? "true" : "false") + ", \"own\": " + (e.own ? "true" : "false") + ", \"drill\": " + inQuotes(e.drill)
                + ", \"has\": " + inQuotes(e.has) + ",\n   \"item\": " + itemJson(e.item) + "}";
        }
        std::error_code ignored;
        fs::create_directories(file.parent_path(), ignored);
        fs::path fresh = file;
        fresh += L".tmp";
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << s << "]}\n";
        out.close();
        if (out) settleFile(fresh, file);
    }

    void load() {
        const std::string text = readAll(file);
        const auto all = Json::read(text);
        if (!all || (*all)["version"].number != kVersion) {
            // written by something else, or by another version: it is not lost
            std::error_code ignored;
            if (!text.empty()) fs::rename(file, file.wstring() + L".old", ignored);
            return;
        }
        updates = (*all)["updates"].number != 0;
        for (const Json& x : (*all)["entries"].list) {
            const Json& i = x["item"];
            Item item;
            item.id = i["id"].text;
            item.title = i["title"].text;
            item.author = i["author"].text;
            item.about = i["about"].text;
            item.code = i["code"].text;
            item.page = i["vote"].text;
            // the same rules as when it came
            const auto list = readList("{\"valengine\": 1, \"items\": [" + itemJson(item) + "]}");
            if (!list || list->empty() || find(item.id)) continue;
            Entry e{list->front(), x["new"].number != 0, x["has"].text, x["drill"].text, x["own"].number != 0};
            if (e.drill.find_first_of("/\\:") != std::string::npos) e.drill.clear();
            entries.push_back(std::move(e));
        }
    }

    const Item* listed(const std::string& id) const {
        const auto i = std::find_if(items.begin(), items.end(), [&](const Item& o) { return o.id == id; });
        return i == items.end() ? nullptr : &*i;
    }

    // What the list says now of what was chosen. One that is not in it any more stays as it was.
    void compare() {
        for (Entry& e : entries) {
            const Item* i = listed(e.item.id);
            if (!i) continue;
            e.hasNew = i->code != e.item.code && !updates;
            if (!e.hasNew) e.item = *i;
        }
    }
};

Library::Library(fs::path folder, fs::path file, std::string address, bool isLocal) : s_(std::make_shared<Shared>()) {
    s_->folder = std::move(folder);
    s_->file = std::move(file);
    s_->address = std::move(address);
    s_->isLocal = isLocal;
    s_->load();
}

Library::~Library() { s_->cancels = true; }

unsigned Library::revision() const { return s_->revision; }

Library::View Library::view() const {
    const std::lock_guard lock(s_->mutex);
    return {s_->items, s_->entries, s_->updates, s_->reading, s_->asked, s_->error, s_->readAt};
}

void Library::refresh() {
    {
        const std::lock_guard lock(s_->mutex);
        if (s_->reading) return;
        s_->reading = true;
        s_->revision++;
    }
    std::thread([s = s_] {
        const fs::path to = s->folder / L"workshop.part";
        std::error_code ignored;
        fs::create_directories(s->folder, ignored);
        // who sends it a letter at a time does not hold it forever
        const auto start = std::chrono::steady_clock::now();
        std::atomic<bool> halt = false;
        const bool came = update::download({"", s->isLocal}, s->address, kLargestList, to, halt,
            [&](uint64_t) { if (s->cancels || std::chrono::steady_clock::now() - start > kLongestWait) halt = true; });
        auto items = came ? readList(readAll(to)) : std::nullopt;
        fs::remove(to, ignored);
        if (s->cancels) return;
        const std::lock_guard lock(s->mutex);
        s->reading = false;
        s->asked = true;
        s->error = items ? "" : came ? trLater("The list could not be read. It may be of a newer version of the game.") : trLater("The list did not answer. See if there is internet, and try again.");
        if (items) {
            s->items = std::move(*items);
            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);
            char text[16];
            std::strftime(text, sizeof text, "%H:%M:%S", &local);
            s->readAt = text;
            s->compare();
        }
        s->save();
    }).detach();
}

void Library::subscribe(const Item& item) {
    const std::lock_guard lock(s_->mutex);
    if (s_->find(item.id)) return;
    s_->entries.emplace_back().item = item;
    s_->save();
}

void Library::unsubscribe(const std::string& id) {
    const std::lock_guard lock(s_->mutex);
    if (std::erase_if(s_->entries, [&](const Entry& e) { return e.item.id == id; })) s_->save();
}

void Library::update(const std::string& id) {
    const std::lock_guard lock(s_->mutex);
    Entry* e = s_->find(id);
    const Item* i = s_->listed(id);
    if (!e || !i) return;
    e->item = *i;
    e->hasNew = false;
    s_->save();
}

void Library::updates(bool on) {
    const std::lock_guard lock(s_->mutex);
    s_->updates = on;
    s_->compare();
    s_->save();
}

void Library::keptDrill(const std::string& id, const std::string& file, bool own) {
    const std::lock_guard lock(s_->mutex);
    if (Entry* e = s_->find(id)) e->drill = file, e->own = own, e->has = e->item.code, s_->save();
}

bool isAsKept(const Library::Entry& entry, const DrillPlan& plan) {
    DrillPlan kept;
    std::string why;
    return readDrillCode(entry.has, kept, why) && writeDrillCode(kept) == writeDrillCode(plan);
}

}
