// The rules of the workshop. With a server, also what the library does with a list:
//   workshop_tests <address> <folder it serves> <folder to work in>     with python -m http.server
#include "game/drills/drill_code.h"
#include "workshop/json.h"
#include "workshop/library.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <thread>
using namespace workshop;
namespace fs = std::filesystem;

static int failures = 0;
static void verifies(const char* name, bool ok, const std::string& more = "") {
    std::printf("%s %s%s%s\n", ok ? "ok   " : "FAIL", name, !ok && !more.empty() ? ": " : "", ok ? "" : more.c_str());
    failures += !ok;
}

static void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

static std::string drillCode(const char* title = "Main", size_t spots = 1) {
    DrillPlan p;
    p.map = "Ascent";
    p.title = title;
    p.start = {1, 2, 3};
    for (size_t k = 0; k < spots; k++) {
        p.spots.push_back({});
        p.spots.back().pos = {100.f + float(k * 37 % 900), 200.f + float(k * 91 % 700), 300};
    }
    return writeDrillCode(p);
}

static std::string drill(const std::string& id, const std::string& more = "", const std::string& code = drillCode()) {
    return "{\"id\":\"" + id + "\",\"kind\":\"drill\",\"title\":\"" + id + "\",\"code\":" + inQuotes(code) + more + "}";
}
static std::string listOf(const std::string& items) { return "{\"valengine\":1,\"name\":\"Drills\",\"items\":[" + items + "]}"; }
static const std::string kPages = std::string(kRepository) + "/issues/";

static void texts() {
    const auto j = Json::read(" {\"a\": [1, -2.5e1, true, null], \"b\\n\": \"\\u00e9\\ud83d\\ude00\\\"\", \"c\": {}} ");
    verifies("json", j && (*j)["a"].list.size() == 4 && (*j)["a"].list[1].number == -25 && (*j)["b\n"].text == "\xC3\xA9\xF0\x9F\x98\x80\"" && (*j)["z"]["y"].text.empty());
    bool refused = true;
    for (const std::string& bad : std::vector<std::string>{"", "{", "[1,]", "{\"a\"}", "\"\\x\"", "\"\\u12\"", "1 2", "nul", "\"a", std::string(5000, '[')}) refused &= !Json::read(bad);
    verifies("what is not json", refused);
    const std::string hard = "a\"\\\n\x01\xC3\xA9";
    verifies("a text goes and comes back", Json::read(inQuotes(hard))->text == hard);
    verifies("clean text", clean("a\x1b[0m\nb\x7f \xE2\x80\xAE\xFF", 99) == "a[0mb" && clean("a\nb\n\n", 99, true) == "a\nb" && clean("\xC3\xA9\xC3\xA9", 3) == "\xC3\xA9");
}

static void lists() {
    const auto l = readList(listOf(drill("d", ",\"map\":\"Bind\",\"side\":\"defense\",\"parts\":99,\"about\":\"x\\ny\",\"author\":\"Ana\"")
        + ",{\"id\":\"m\",\"kind\":\"map\",\"title\":\"M\"},{\"id\":\"s\",\"kind\":\"song\",\"title\":\"S\",\"file\":{\"url\":\"s.beatmap\"}}"));
    verifies("only the drills of a list", l && l->size() == 1);
    if (!l || l->empty()) return;
    const Item& d = l->front();
    verifies("a drill is what its code says", d.map == "Ascent" && !d.defense && d.parts == 1 && d.about == "x\ny" && d.author == "Ana");
    bool none = true;
    const std::string bad[]{drill("../d"), drill(""), drill("d", "", "VALDRILL1-zzz"), drill("d", "", ""), drill("d", "", drillCode("Empty", 0)), "3", "{}", "{\"id\":\"a\",\"title\":\"A\"}"};
    for (const std::string& b : bad)
        if (const auto r = readList(listOf(b)); !r || !r->empty()) none = false, std::printf("     %s\n", b.c_str());
    verifies("what is not as it should be is left out", none);
    verifies("the same id twice", readList(listOf(drill("d") + "," + drill("d")))->size() == 1);
    verifies("a list with nothing", readList(listOf("")) && readList(listOf(""))->empty());
    verifies("what is not a list", !readList("") && !readList("[]") && !readList("{\"items\":[]}") && !readList("<html>") && !readList(std::string(3 << 20, ' ')));
    const auto again = readList(listOf(itemJson(d)));
    verifies("written and read again", again && again->size() == 1 && again->front().code == d.code && again->front().about == d.about);
}

static void votes() {
    const std::string page = ",\"vote\":\"" + kPages;
    const auto l = readList(listOf(drill("one", page + "1\",\"votes\":1,\"against\":0,\"week\":9,\"updated\":5") + "," + drill("ten", page + "2\",\"votes\":9,\"against\":1,\"week\":0,\"updated\":9")
        + "," + drill("bad", page + "3\",\"votes\":9,\"against\":30,\"week\":-4") + "," + drill("none")));
    verifies("votes", l && l->size() == 4 && (*l)[0].votes == 1 && (*l)[0].week == 1 && (*l)[2].against == 30 && (*l)[2].week == 0 && (*l)[3].page.empty());
    if (!l || l->size() != 4) return;
    const auto sorted = [&](Order o) {
        std::vector<const Item*> all;
        for (const Item& i : *l) all.push_back(&i);
        sortBy(o, all);
        std::string s;
        for (const Item* i : all) s += i->id + " ";
        return s;
    };
    verifies("in order", sorted(Order::Trending) == "one ten bad none " && sorted(Order::Votes) == "ten bad one none " && sorted(Order::Newest) == "ten one bad none ");
    bool none = true;
    for (const std::string& bad : std::vector<std::string>{kPages, kPages + "1?x", kPages + "new", kPages + "1/../../x", "https://github.com/a/b/issues/1", "http" + kPages.substr(5) + "1", "file:///c:/a.exe"})
        none &= readList(listOf(drill("x", ",\"vote\":\"" + bad + "\",\"votes\":5")))->front().page.empty();
    verifies("only pages of the repository", none);
}

static void shares() {
    const std::string start = std::string(kRepository) + "/issues/new?template=drill.yml&title=";
    const Share s = shareLink("A - \"Main\" & caf\xC3\xA9", "VALDRILL1-a+/=");
    verifies("the page that shares one", s.whole && s.link == start + "A%20-%20%22Main%22%20%26%20caf%C3%A9&code=VALDRILL1-a%2B%2F%3D", s.link);
    const Share large = shareLink("Main", std::string(kLongestLink, 'a'));
    verifies("a code that does not fit", !large.whole && large.link == start + "Main");
    for (const size_t spots : {1, 10, 40}) {
        const std::string code = drillCode("Main", spots);
        std::printf("      %zu places: a code of %zu, a link of %zu\n", spots, code.size(), shareLink("Main", code).link.size());
    }
}

static bool waitFor(const std::function<bool()>& done) {
    for (int k = 0; k < 15 * 50; k++) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

static void everything(const std::string& site, const fs::path& served, const fs::path& work) {
    const fs::path state = work / "local" / "workshop.json", list = served / "workshop.json";
    fs::remove_all(work / "local");
    const std::string was = drillCode(), next = drillCode("New"), last = drillCode("Newer");
    write(list, listOf(drill("a", "", was) + "," + drill("b")));
    Library l(work / "local", state, site + "/workshop.json", true);
    const auto entry = [&] { const auto v = l.view(); return v.entries.empty() ? Library::Entry{} : v.entries.front(); };
    const auto refreshed = [&] { l.refresh(); return waitFor([&] { return !l.view().reading; }); };
    verifies("nothing is asked before it is told to", !l.view().asked && !fs::exists(work / "local"));
    verifies("the list", refreshed() && l.view().items.size() == 2 && l.view().error.empty() && !fs::exists(work / "local" / "workshop.part"));
    if (l.view().items.size() != 2) return;
    l.subscribe(l.view().items[0]);
    l.subscribe(l.view().items[0]);
    verifies("subscribed, and still to be kept", l.view().entries.size() == 1 && entry().has != entry().item.code);
    l.keptDrill("a", "a.drill", false);
    verifies("kept", entry().has == was && entry().drill == "a.drill");
    write(list, listOf(drill("a", "", next)));
    verifies("a new version is asked for", refreshed() && entry().hasNew && entry().item.code == was);
    l.update("a");
    verifies("and then it comes", !entry().hasNew && entry().item.code == next && entry().has == was);
    l.keptDrill("a", "a.drill", true);
    l.updates(true);
    write(list, listOf(drill("a", "", last)));
    verifies("or comes by itself", refreshed() && !entry().hasNew && entry().item.code == last && entry().has == next);
    {
        const Library later(work / "local", state);  // as if the game had closed
        const auto v = later.view();
        verifies("everything is there later", v.updates && v.items.empty() && v.entries.size() == 1 && v.entries[0].item.code == last && v.entries[0].has == next && v.entries[0].drill == "a.drill" && v.entries[0].own);
    }
    write(list, listOf(""));
    verifies("one that left the list stays", refreshed() && l.view().items.empty() && entry().item.code == last);
    write(list, "<html>");
    verifies("what is not a list says so", refreshed() && !l.view().error.empty());
    fs::remove(list);
    verifies("a list that does not answer too", refreshed() && !l.view().error.empty() && l.view().entries.size() == 1);
    l.unsubscribe("a");
    verifies("unsubscribed", l.view().entries.empty());
    write(state, "{\"version\": 1, \"sources\": []}");
    const Library fresh(work / "local", state);
    verifies("a file of another version is put aside", fresh.view().entries.empty() && fs::exists(state.wstring() + L".old"));
}

// Whether a drill is still the version that came.
static void kept() {
    Library::Entry e;
    e.has = drillCode("Main", 3);
    DrillPlan plan;
    std::string why;
    readDrillCode(e.has, plan, why);
    verifies("a drill as it came is as it was kept", isAsKept(e, plan));
    const fs::path file = fs::temp_directory_path() / "valengine_kept.drill";
    DrillPlan saved;
    verifies("and still is after it is saved and read", savePlan(plan, file) && loadPlan(saved, file) && isAsKept(e, saved));
    std::error_code ignored;
    fs::remove(file, ignored);
    DrillPlan moved = plan, named = plan;
    moved.spots[1].pos.x += 10;
    named.title = "Mine";
    verifies("with a bot in another place it is not", !isAsKept(e, moved));
    verifies("with another name it is not", !isAsKept(e, named));
    e.has.clear();
    verifies("nor is one that was never kept", !isAsKept(e, plan));
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    texts();
    lists();
    votes();
    shares();
    kept();
    if (argc > 3) everything(argv[1], argv[2], argv[3]);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
