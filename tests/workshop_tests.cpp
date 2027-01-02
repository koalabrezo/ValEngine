// The rules of the workshop. With a server, also everything the game does with it:
//   workshop_tests <address> <folder it serves> <folder to work in>     with tests/fake_workshop.py
#include "game/drills/drill_code.h"
#include "update/package.h"
#include "workshop/json.h"
#include "workshop/library.h"
#include "workshop/publish.h"
#include "workshop/shared.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <thread>
using namespace workshop;
namespace fs = std::filesystem;
using State = Library::State;

static int failures = 0;
static void verifies(const char* name, bool ok, const std::string& more = "") {
    std::printf("%s %s%s%s\n", ok ? "ok   " : "FAIL", name, !ok && !more.empty() ? ": " : "", ok ? "" : more.c_str());
    failures += !ok;
}

static std::string read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
static void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

static std::string drillCode(const char* title = "Main") {
    DrillPlan p;
    p.map = "Ascent";
    p.title = title;
    p.start = {1, 2, 3};
    p.spots.push_back({});
    p.spots.back().pos = {100, 200, 300};
    return writeDrillCode(p);
}

static const std::string kHash(64, 'a'), kList = "https://github.com/ana/maps/releases/latest/download/workshop.json";

static std::string song(const std::string& id, const std::string& more = "", const std::string& file = "n.beatmap", const std::string& video = "n.mp4", const char* size = "5000") {
    return "{\"id\":\"" + id + "\",\"kind\":\"song\",\"title\":\"Night\"" + more + ",\"file\":{\"url\":\"" + file + "\",\"size\":40,\"sha256\":\"" + kHash + "\"},\"video\":{\"url\":\""
        + video + "\",\"size\":" + size + ",\"sha256\":\"" + kHash + "\"}}";
}
static std::string listOf(const std::string& items, const std::string& more = "") { return "{\"valengine\":1,\"name\":\"Maps\",\"items\":[" + items + "]" + more + "}"; }

static void texts() {
    const auto j = Json::read(" {\"a\": [1, -2.5e1, true, null], \"b\\n\": \"\\u00e9\\ud83d\\ude00\\\"\", \"c\": {}} ");
    verifies("json", j && (*j)["a"].list.size() == 4 && (*j)["a"].list[1].number == -25 && (*j)["b\n"].text == "\xC3\xA9\xF0\x9F\x98\x80\"" && (*j)["z"]["y"].text.empty());
    bool refused = true;
    for (const std::string& bad : std::vector<std::string>{"", "{", "[1,]", "{\"a\"}", "\"\\x\"", "\"\\u12\"", "1 2", "nul", "\"a", std::string(5000, '[')}) refused &= !Json::read(bad);
    verifies("what is not json", refused);
    const std::string hard = "a\"\\\n\x01\xC3\xA9";
    verifies("a text goes and comes back", Json::read(inQuotes(hard))->text == hard);
    verifies("clean text", clean("a\x1b[0m\nb\x7f \xE2\x80\xAE\xFF", 99) == "a[0mb" && clean("a\nb\n\n", 99, true) == "a\nb" && clean("\xC3\xA9\xC3\xA9", 3) == "\xC3\xA9");

    const std::string s = sharedSong("\xEF\xBB\xBFVALBEAT1\r\ntitle My song\r\nvideo C:\\Videos\\My song.mp4\r\nbpm 120\r\nevil x\r\ntap 2.0 0.30 0.35\r\nhold 6.5 0.5 0.5 1000\r\n");
    verifies("a song leaves without the path", s == "VALBEAT1\ntitle My song\nvideo My song.mp4\nbpm 120\ntap 2.0 0.30 0.35\nhold 6.5 0.5 0.5 1000\n", s);
    verifies("its orbs and its video", orbsOf(s) == 2 && videoOf(s) == "My song.mp4");
    verifies("and comes in without one", videoOf(sharedSong("VALBEAT1\nvideo \\\\evil\\share\\a.mp4\ntap 1 0 0\n")) == "a.mp4"
        && videoOf(sharedSong("VALBEAT1\nvideo \\\\evil\\a.mp4\ntap 1 0 0\n", "video.mp4")) == "video.mp4");
    verifies("what is not a song", sharedSong("MZ").empty() && sharedSong("VALBEAT1\ntitle x\n").empty() && sharedSong("").empty());
    verifies("names of files", fileName("a/b\\..:c*. ") == "Workshop ab..c" && fileName("CON") == "Workshop CON" && fileName("???") == "Workshop song");
}

static void addresses() {
    bool ok = true;
    for (const char* typed : {"github.com/ana/maps", " https://github.com/ana/maps/ ", "https://www.github.com/ana/maps.git", "https://github.com/ana/maps/releases/tag/v1", kList.c_str()})
        ok &= addressOf(typed) == kList;
    verifies("a repository", ok);
    verifies("a file of a repository", addressOf("https://raw.githubusercontent.com/ana/maps/main/") == "https://raw.githubusercontent.com/ana/maps/main/workshop.json" && addressOf("https://raw.githubusercontent.com/ana/maps/main/list.json?v=2") == "https://raw.githubusercontent.com/ana/maps/main/list.json?v=2"
        && addressOf("https://github.com/ana/maps/raw/main/list.json") == "https://github.com/ana/maps/raw/main/list.json");
    ok = true;
    for (const char* bad : {"", "http://x.org/", "file:///c:/workshop.json", "https://a@x.org/", "https://x.org\\@y.org/", "\\\\evil\\share", "github.com/ana", "github.com/ana/..",
        "http://127.0.0.1:80/", "ftp://x.org/a.json", "https:///a.json"}) ok &= addressOf(bad).empty();
    verifies("what is not one", ok);
    ok = true;
    for (const char* bad : {"https://x.org/workshop.json", "ana.github.io", "https://192.168.0.1/", "https://127.0.0.1:8443/a.json", "https://router.local/a.json", "https://github.com.x.org/a/b/raw/c.json", "https://github.com:444/a/b/raw/c.json",
        "https://raw.githubusercontent.com.x.org/a/b/c.json", "https://raw.githubusercontent.com@x.org/a/b/c.json", "https://raw.githubusercontent.com/ana/maps/main/../../../x.json", "https://raw.githubusercontent.com/ana/maps/main/%2e%2e/x.json", "https://gist.github.com/a/b/raw/c.json"})
        if (!addressOf(bad).empty() || readLink("valengine://workshop?source=" + std::string(bad))) ok = false, std::printf("     %s\n", bad);
    verifies("only what GitHub keeps", ok && readList(listOf(song("s", "", "n.beatmap", "https://x.org/n.mp4")), kList)->items.empty());
    verifies("the same owner", sameOwner(kList, kList + "?v=1/2") && sameOwner("https://raw.githubusercontent.com/ana/maps/main/workshop.json", "https://raw.githubusercontent.com/ana/maps/main/workshop-2.json") && !sameOwner("https://raw.githubusercontent.com/ana/maps/main/a/workshop.json", "https://raw.githubusercontent.com/ana/maps/main/b/workshop.json")
        && !sameOwner(kList, "https://github.com/ana/other/releases/latest/download/workshop.json"));
    verifies("this computer, only for tests", addressOf("http://127.0.0.1:80/", true) == "http://127.0.0.1:80/workshop.json" && addressOf("http://x.org/", true).empty());
    const auto l = readLink("valengine://workshop/?source=github.com%2Fana%2Fmaps&item=a-1");
    verifies("the link of a website", l && l->address == kList && l->item == "a-1");
    ok = true;
    for (const char* bad : {"valengine://", "valengine://other?source=x.org", "valengine://workshop?item=a", "valengine://workshop?source=github.com/a/b&item=..%2Fa", "valengine://workshop?source=%zz", "valengine://workshop?source=github.com/a/b%2",
        "valengine://workshop?source=http%3A%2F%2F127.0.0.1%3A1%2F"}) ok &= !readLink(bad);
    verifies("the ones that are not good", ok);
}

static void lists() {
    const std::string drill = "{\"id\":\"d\",\"kind\":\"drill\",\"title\":\"D\",\"map\":\"Bind\",\"side\":\"defense\",\"parts\":99,\"code\":" + inQuotes(drillCode()) + "}";
    const auto l = readList(listOf(drill + "," + song("s", ",\"about\":\"x\\ny\",\"author\":\"Ana\",\"cover\":\"c.jpg\",\"pictures\":[\"1.jpg\",\"https://github.com/b/c/raw/main/2.jpg\",\"https://x.org/2.jpg\",\"../3.jpg\",\"/4.jpg\",\"file:///5.jpg\"]")
        + ",{\"id\":\"m\",\"kind\":\"map\",\"title\":\"M\"}", ",\"sources\":[\"github.com/b/c\",\"github.com/b/c\",\"nothing\"]"), kList);
    verifies("a list", l && l->name == "Maps" && l->items.size() == 3 && l->sources.size() == 1);
    if (!l || l->items.size() != 3) return;
    const Item &d = l->items[0], &s = l->items[1];
    verifies("a drill is what its code says", d.kind == Kind::Drill && d.map == "Ascent" && !d.defense && d.parts == 1);
    verifies("a song", s.kind == Kind::Song && s.about == "x\ny" && s.file.url == "https://github.com/ana/maps/releases/latest/download/n.beatmap" && s.size() == 5040 && s.pictures.size() == 2);
    verifies("something of a newer version", l->items[2].kind == Kind::Other);
    bool none = true;
    const std::string bad[]{song("../s"), song(""), song("s", "", "../n.beatmap"), song("s", "", "n.beatmap", "C:\\n.mp4"), song("s", "", "n.beatmap", "http://x.org/n.mp4"),
        song("s", "", "n.beatmap", "n.mp4", "0"), song("s", "", "n.beatmap", "n.mp4", "600000000"), song("s", "", "n.beatmap", "n.mp4", "-5"), "3", "{}", "{\"id\":\"a\",\"title\":\"A\"}"};
    for (const std::string& b : bad)
        if (const auto r = readList(listOf(b), kList); !r || !r->items.empty()) none = false, std::printf("     %s\n", b.c_str());
    verifies("what is not as it should be is left out", none);
    verifies("the same id twice", readList(listOf(song("s") + "," + song("s")), kList)->items.size() == 1);
    verifies("what is not a list", !readList("", kList) && !readList("[]", kList) && !readList("{\"items\":[]}", kList) && !readList("<html>", kList) && !readList(std::string(3 << 20, ' '), kList));
    const auto again = readList(listOf(itemJson(d) + "," + itemJson(s)), kList);
    verifies("written and read again", again && again->items.size() == 2 && again->items[0].code == d.code && again->items[1].file == s.file && again->items[1].about == s.about);
}

static void onlyDrills() {
    const auto l = readList(listOf(song("s") + ",{\"id\":\"d\",\"kind\":\"drill\",\"title\":\"D\",\"cover\":\"c.jpg\",\"pictures\":[\"1.jpg\"],\"code\":" + inQuotes(drillCode()) + "}"), kList);
    verifies("only drills, without pictures", l && l->items.size() == 1 && l->items[0].id == "d" && l->items[0].cover.empty() && l->items[0].pictures.empty());
}

static void votes() {
    const auto with = [](const std::string& id, const std::string& more) { return song(id, "," + more); };
    const std::string page = "\"vote\":\"https://github.com/a/b.github.io/issues/";
    const auto l = readList(listOf(with("one", page + "1\",\"votes\":1,\"against\":0,\"week\":9,\"updated\":5") + "," + with("ten", page + "2\",\"votes\":9,\"against\":1,\"week\":0,\"updated\":9")
        + "," + with("bad", page + "3\",\"votes\":9,\"against\":30,\"week\":-4") + "," + song("none")), kList);
    verifies("votes", l && l->items.size() == 4 && l->items[0].votes == 1 && l->items[0].week == 1 && l->items[2].against == 30 && l->items[2].week == 0 && l->items[3].vote.empty());
    if (!l || l->items.size() != 4) return;
    const auto sorted = [&](Order o) {
        std::vector<const Item*> all;
        for (const Item& i : l->items) all.push_back(&i);
        sortBy(o, all);
        std::string s;
        for (const Item* i : all) s += i->id + " ";
        return s;
    };
    verifies("in order", sorted(Order::Trending) == "one ten bad none " && sorted(Order::Votes) == "ten bad one none " && sorted(Order::Newest) == "ten one bad none ");
    bool none = true;
    for (const char* bad : {"http://github.com/a/b/issues/1", "https://github.com/a/b/issues/", "https://github.com/a/b/issues/1?x", "https://github.com/a/b/pull/1", "https://github.com.x.org/a/b/issues/1",
        "https://github.com/a/issues/1", "file:///c:/a.exe", "https://github.com/a/b/c/issues/1"})
        none &= readList(listOf(with("x", "\"vote\":\"" + std::string(bad) + "\",\"votes\":5")), kList)->items[0].vote.empty();
    verifies("only pages of GitHub", none);
}

static void room() {
    std::vector<Library::Entry> all(4);
    for (size_t k = 0; k < all.size(); k++) {
        all[k].item.kind = Kind::Song;
        all[k].item.id = std::to_string(k);
        all[k].item.video.size = 100;
        all[k].state = State::Ready;
        all[k].used = (long long)(10 - k);  // the last one is the oldest
    }
    all[3].keep = true;
    bool fits = false;
    verifies("everything fits", toFree(all, 100, 500, "", fits).empty() && fits);
    verifies("without a limit too", toFree(all, 1 << 30, 0, "", fits).empty() && fits);
    verifies("the oldest goes first, but not the kept one", toFree(all, 100, 400, "", fits) == std::vector<size_t>{2} && fits);
    verifies("as many as needed", toFree(all, 250, 450, "", fits) == std::vector<size_t>({2, 1}) && fits);
    verifies("too large: nothing goes", toFree(all, 350, 400, "", fits).empty() && !fits);
    verifies("the one it replaces does not count", toFree(all, 100, 400, all[0].item.key(), fits).empty() && fits);
    all[2].state = State::Freed;
    verifies("the freed ones take nothing", toFree(all, 100, 400, "", fits).empty() && fits);
}

// An MP4 only by its first bytes, which is what is looked at.
static std::string videoOf(size_t size, char with) { return std::string("\0\0\0\x18" "ftypmp42", 12) + std::string(size - 12, with); }

static void paint(const fs::path& file, int w, int h) {
    std::string b(size_t(54 + w * h * 3), 0);
    const auto put = [&](size_t at, unsigned v) { for (size_t k = 0; k < 4; k++) b[at + k] = char(v >> 8 * k); };
    b[0] = 'B', b[1] = 'M';
    put(2, unsigned(b.size())), put(10, 54), put(14, 40), put(18, unsigned(w)), put(22, unsigned(h)), put(26, 1 | 24 << 16);
    for (size_t k = 54; k < b.size(); k++) b[k] = char(k / 97);
    write(file, b);
}

static const std::string kSong = "VALBEAT1\ntitle Night\nvideo C:\\secret\\n.mp4\ntap 1 0.5 0.5\n";

static void folder(const fs::path& work) {
    const fs::path out = work / "out";
    fs::remove_all(out);
    paint(work / "p.bmp", 1920, 1080);
    write(work / "n.mp4", videoOf(5000, 'a'));
    const auto picture = readyToShare(work / "p.bmp");
    verifies("the picture", picture && openPicture(picture->whole)->w == 1600 && openPicture(picture->reduced)->w == 480);
    verifies("what is not a picture", !openPicture("MZ") && !readyToShare(work / "n.mp4") && !openPicture(""));
    if (!picture) return;
    Draft d;
    d.title = "A \"main\" \xC3\xA9!";
    d.author = "Ana";
    d.about = "One\nTwo";
    d.code = drillCode();
    d.map = "Ascent";
    d.pictures = {*picture, *picture};
    Draft s = d;
    s.kind = Kind::Song;
    s.title = "Night";
    s.song = sharedSong(kSong, "video.mp4");
    s.video = work / "n.mp4";
    std::string e = publish(out, d).error;
    e += publish(out, s).error;
    List l = published(out);
    verifies("a folder to publish", e.empty() && l.items.size() == 2 && l.items[0].id == "a-main" && l.items[0].title == d.title && l.items[1].id == "night", e);
    verifies("with everything it names", fs::exists(out / "a-main-2.jpg") && fs::exists(out / "a-main.cover.jpg") && fs::exists(out / "night.mp4") && read(out / "workshop.json").find("github.com/here") == std::string::npos);
    verifies("and nothing of this computer", read(out / "workshop.json").find("secret") == std::string::npos && read(out / "night.beatmap").find("secret") == std::string::npos);
    const Files all = filesOf(out);
    verifies("everything has to go online", all.size() == 9 && differences(all, {}).size() == 9 && differences(all, all).empty());
    const auto had = picturesOf(out, l.items[0]);
    verifies("its pictures come back as they are", had.size() == 2 && had[0].whole == picture->whole && had[0].reduced == picture->reduced);
    verifies("nothing new", isSame(out, l.items[0], d) && isSame(out, l.items[1], s));
    d.id = "a-main";
    d.code = drillCode("New");
    d.keeps = true;
    d.title = d.about = "";
    d.pictures.clear();
    verifies("something new", !isSame(out, l.items[0], d));
    e = publish(out, d).error;
    l = published(out);
    verifies("a new version keeps the rest", e.empty() && l.items.size() == 2 && l.items[0].code == d.code && l.items[0].title == "A \"main\" \xC3\xA9!" && l.items[0].about == "One\nTwo"
        && l.items[0].pictures.size() == 2 && fs::exists(out / "a-main-2.jpg"), e);
    verifies("only the list goes again", differences(filesOf(out), all) == std::vector<std::string>{"workshop.json"});
    s.id = "night";
    s.keeps = true;
    s.song = sharedSong(kSong + "tap 2 0.5 0.5\n", "video.mp4");
    const auto before = fs::last_write_time(out / "night.mp4");
    verifies("the video does not go again", publish(out, s).error.empty() && fs::last_write_time(out / "night.mp4") == before
        && differences(filesOf(out), all) == std::vector<std::string>({"night.beatmap", "workshop.json"}));
    s.id.clear();
    s.keeps = d.keeps = false;
    d.title = "Another name";
    d.about = "One\nTwo";
    d.pictures = {*picture};
    d.code = drillCode("Other");
    e = publish(out, d).error;
    l = published(out);
    verifies("it may change its name", e.empty() && l.items[0].title == "Another name" && l.items.size() == 2 && l.items[0].id == "a-main" && l.items[0].code == d.code && !fs::exists(out / "a-main-2.jpg"), e);
    verifies("what is not there any more", differences(all, filesOf(out)).front() == "a-main-2.jpg");
    d.id.clear();
    d.title = "A Main";
    verifies("two with the same name are two", publish(out, d).id == "a-main-2" && publish(out, d).id == "a-main-3" && unpublish(out, "a-main-3").empty());
    d.id = "gone";
    verifies("a new version of nothing", !publish(out, d).error.empty());
    Memory m;
    m.made = {{"a-main", "drills/\xC3\xA9 \"1\".drill", "A - Main"}};
    m.online = all;
    const Memory same = remember(work / "local" / "published.json", m) ? remembered(work / "local" / "published.json") : Memory{};
    verifies("remembered", same.made.size() == 1 && same.made[0].thing == m.made[0].thing && same.made[0].title == "A - Main" && same.online == all && remembered(work / "no.json").made.empty());
    write(work / "no.mp4", "RIFF, which is not an MP4");
    s.video = work / "no.mp4";
    verifies("only MP4", !publish(out, s).error.empty() && published(out).items.size() == 3);
    verifies("taken out", unpublish(out, "night").empty() && published(out).items.size() == 2 && !fs::exists(out / "night.mp4") && !fs::exists(out / "night.beatmap"));
}

static bool waitFor(const std::function<bool()>& done, int seconds = 15) {
    for (int k = 0; k < seconds * 50; k++) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

static void everything(const std::string& site, const fs::path& served, const fs::path& work) {
    const fs::path songs = work / "workshop", state = work / "local" / "workshop.json";
    fs::remove_all(songs);
    fs::remove_all(state.parent_path());
    fs::remove_all(served / "t");
    const auto put = [&](const std::string& name, const std::string& text) {
        write(served / "t" / name, text);
        return "{\"url\":\"" + name + "\",\"size\":" + std::to_string(text.size()) + ",\"sha256\":\"" + update::sha256Of(served / "t" / name) + "\"}";
    };
    const auto one = [&](const std::string& id, const std::string& video, size_t size, char with) {
        return "{\"id\":\"" + id + "\",\"kind\":\"song\",\"title\":\"" + id + "\",\"file\":" + put(id + ".beatmap", kSong + "# " + id + "\n") + ",\"video\":" + put(video, videoOf(size, with)) + "}";
    };
    const std::string wrong = "{\"id\":\"wrong\",\"kind\":\"song\",\"title\":\"wrong\",\"file\":" + put("w.beatmap", kSong) + ",\"video\":{\"url\":\"a.mp4\",\"size\":5000,\"sha256\":\"" + kHash + "\"}}";
    std::string fake = put("exe.mp4", "MZ this is a program and not a video");
    fake = "{\"id\":\"exe\",\"kind\":\"song\",\"title\":\"exe\",\"file\":" + put("e.beatmap", kSong) + ",\"video\":" + fake + "}";
    const auto lists = [&](char with, const std::string& code) {
        put("workshop.json", listOf(one("a", "a.mp4", 5000, with) + "," + one("b", "b.mp4", 6000, 'b') + "," + one("slow", "slow.mp4", 3 << 20, 's') + "," + one("cut", "cut.mp4", 90000, 'c')
            + "," + wrong + "," + fake + ",{\"id\":\"d\",\"kind\":\"drill\",\"title\":\"D\",\"code\":" + inQuotes(code) + "}", ",\"sources\":[\"" + site + "/t/more/workshop.json\"]"));
    };
    lists('a', drillCode());
    put("more/workshop.json", listOf("{\"id\":\"d2\",\"kind\":\"drill\",\"title\":\"D2\",\"code\":" + inQuotes(drillCode("Two")) + "},{\"id\":\"same\",\"kind\":\"drill\",\"title\":\"D\",\"code\":"
        + inQuotes(drillCode()) + "}", ",\"sources\":[\"" + site + "/t/third/workshop.json\"]"));
    put("third/workshop.json", listOf(song("far")));

    const std::string address = site + "/redirect/t/workshop.json", key = address + '#';
    Library l(songs, state, true);
    const auto entry = [&](const std::string& id) {
        for (auto& e : l.view().entries)
            if (e.item.id == id) return e;
        return Library::Entry{};
    };
    const auto is = [&](const std::string& id, State s) { return waitFor([&] { return !entry(id).item.id.empty() && entry(id).state == s; }); };
    const auto item = [&](const std::string& id) {
        for (auto& i : l.view().items)
            if (i.id == id) return i;
        return Item{};
    };
    const auto refreshed = [&] { l.refresh(); return waitFor([&] { return !l.view().reading; }); };
    verifies("nothing is asked before it is told to", l.view().sources.empty() && !fs::exists(songs));
    // as GitHub: the list is somewhere else, and its files are beside the first address
    fs::create_directories(served / "redirect");
    const bool added = l.add(address).empty() && waitFor([&] { return !l.view().reading; });
    verifies("a list", added && l.view().items.size() == 8, std::to_string(l.view().items.size()));
    verifies("one level of other lists, and nothing twice", !item("d2").id.empty() && item("same").id.empty() && item("far").id.empty());
    verifies("the same list again", !l.add(address).empty() && !l.add("x").empty());
    verifies("nothing else came by itself", !fs::exists(songs / "cache" / "list0.part") && std::distance(fs::directory_iterator(songs), {}) == 1);

    l.subscribe(item("a"));
    verifies("a song", is("a", State::Ready) && read(l.songOf(entry("a"))) == sharedSong(kSong, "video.mp4") && read(l.songOf(entry("a")).parent_path() / "video.mp4") == videoOf(5000, 'a'));
    l.subscribe(item("wrong"));
    l.subscribe(item("exe"));
    l.subscribe(item("cut"));
    verifies("another content is refused", is("wrong", State::Failed) && entry("wrong").error.find("author") != std::string::npos);
    verifies("a program with the name of a video", is("exe", State::Failed) && !fs::exists(l.songOf(entry("exe")).parent_path() / "video.mp4"));
    verifies("the connection is cut", is("cut", State::Failed) && !fs::exists(l.songOf(entry("cut")).parent_path() / "video.part"));
    for (const char* id : {"wrong", "exe", "cut"}) l.unsubscribe(key + id);
    l.subscribe(item("slow"));
    verifies("it says how much it has", waitFor([&] { return entry("slow").done > 300000; }));
    l.cancel(key + "slow");
    verifies("cancelled", is("slow", State::Failed) && waitFor([&] { return !fs::exists(l.songOf(entry("slow")).parent_path() / "video.part"); }));
    l.download(key + "slow");
    verifies("taken out while it comes", waitFor([&] { return entry("slow").done > 300000; }));
    const fs::path slow = l.songOf(entry("slow")).parent_path();
    l.unsubscribe(key + "slow");
    verifies("leaves nothing", waitFor([&] { return !fs::exists(slow); }));

    l.subscribe(item("d"));
    l.keptDrill(key + "d", "somewhere.drill", true);
    verifies("it asks before updating, unless told otherwise", !l.view().updates);
    l.updates(true);
    lists('z', drillCode("New"));
    verifies("new versions come by themselves", refreshed() && waitFor([&] { return read(l.songOf(entry("a")).parent_path() / "video.mp4") == videoOf(5000, 'z'); }) && is("a", State::Ready)
        && entry("d").item.code == drillCode("New") && entry("d").has == drillCode());
    l.updates(false);
    lists('y', drillCode("Newer"));
    verifies("or are asked for", refreshed() && entry("a").hasNew && entry("a").state == State::Ready && read(l.songOf(entry("a")).parent_path() / "video.mp4") == videoOf(5000, 'z'));
    l.download(key + "a");
    verifies("and then they come", waitFor([&] { return read(l.songOf(entry("a")).parent_path() / "video.mp4") == videoOf(5000, 'y'); }) && is("a", State::Ready) && !entry("a").hasNew);

    l.playing(l.songOf(entry("a")));
    l.freeSpace();
    verifies("the one that plays stays", entry("a").state == State::Ready);
    l.playing({});
    l.limit(8000);
    l.subscribe(item("b"));
    verifies("another one makes room", is("b", State::Ready) && entry("a").state == State::Freed && !fs::exists(l.songOf(entry("a")).parent_path() / "video.mp4") && fs::exists(l.songOf(entry("a"))));
    l.keep(key + "b", true);
    l.download(key + "a");
    verifies("the kept one does not go", is("a", State::Failed) && entry("a").error.find("fit") != std::string::npos && entry("b").state == State::Ready);
    l.limit(0);
    l.download(key + "a");
    verifies("it comes back", is("a", State::Ready) && l.view().used > 11000);
    l.limit(8000);
    verifies("a lower limit makes room at once", entry("a").state == State::Freed && entry("b").state == State::Ready);
    {
        const Library later(songs, state, true);  // as if the game had closed
        const auto v = later.view();
        verifies("everything is there later", v.sources.size() == 1 && v.entries.size() == 3 && v.limit == 8000 && !v.updates && v.items.empty());
        bool same = v.entries.size() == 3;
        for (const auto& e : v.entries) same &= e.state == entry(e.item.id).state && e.keep == entry(e.item.id).keep && e.drill == entry(e.item.id).drill && e.own == entry(e.item.id).own && e.item.content() == entry(e.item.id).item.content();
        verifies("as it was", same);
    }
    paint(work / "p.bmp", 640, 360);
    write(served / "t" / "p.jpg", readyToShare(work / "p.bmp")->whole);
    verifies("a picture", openPicture(l.picture(site + "/t/p.jpg")).has_value() && fs::remove(served / "t" / "p.jpg") && openPicture(l.picture(site + "/t/p.jpg")).has_value() && l.picture(site + "/t/no.jpg").empty());
    fs::remove(served / "t" / "workshop.json");
    verifies("the list is not there any more", refreshed() && !l.view().sources[0].error.empty() && entry("b").state == State::Ready);
    l.leave(address);
    verifies("a list left", l.view().sources.empty() && l.view().items.empty() && l.view().entries.size() == 3);
    const fs::path b = l.songOf(entry("b")).parent_path();
    l.unsubscribe(key + "b");
    verifies("unsubscribed", !fs::exists(b) && l.view().entries.size() == 2);
    write(state, "{broken");
    const Library fresh(songs, state, true);
    verifies("a broken file is put aside", fresh.view().entries.empty() && fs::exists(state.wstring() + L".old"));
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    texts();
    addresses();
    onlyDrills();
    withSongs = true;
    lists();
    votes();
    room();
    const fs::path work = argc > 3 ? fs::path(argv[3]) : fs::temp_directory_path() / "valengine_workshop_tests";
    fs::create_directories(work);
    folder(work);
    if (argc > 3) everything(argv[1], argv[2], work);
    else fs::remove_all(work);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
