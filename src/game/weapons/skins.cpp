#include "game/weapons/skins.h"
#include "game/ui/language.h"
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <cstring>
#include <fstream>
#include <utility>
#include <windows.h>

namespace fs = std::filesystem;

GameReader::GameReader(fs::path cache, const wchar_t* log) : cache_(std::move(cache)), log_(cache_ / log) {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::error_code e;
    for (fs::path d = fs::path(p).parent_path(); exe_.empty(); d = d.parent_path()) {
        for (const wchar_t* r : {L"extractor/extractor.exe", L"tools/extractor/bin/Release/net10.0/extractor.exe"})
            if (exe_.empty() && fs::exists(d / r, e)) exe_ = d / r;
        if (d == d.parent_path()) break;
    }
}

GameReader::~GameReader() { stop(); }

// Only the extractor this app started. A waiting session normally exits on EOF.
void GameReader::stop() {
    if (send_) CloseHandle(std::exchange(send_, nullptr));
    if (replies_) CloseHandle(std::exchange(replies_, nullptr));
    if (process_) {
        if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) {
            TerminateProcess(process_, 1);
            WaitForSingleObject(process_, 2000);  // until then it holds its files
        }
        CloseHandle(std::exchange(process_, nullptr));
    }
    pending_.clear();
    begun_ = low_ = false;
}

void GameReader::background(bool low) {
    if (!process_ || low_ == low) return;
    if (SetPriorityClass(process_, low ? IDLE_PRIORITY_CLASS : BELOW_NORMAL_PRIORITY_CLASS)) low_ = low;
}

// Keep the package, shader and audio directories while browsing. Release them
// after leaving the Collection and do not loop on a missing or old extractor.
void GameReader::prepareSkins(bool inCollection, double time) {
    if (running() || exe_.empty()) return;
    if (send_ && WaitForSingleObject(process_, 0) != WAIT_TIMEOUT) stop();
    if (!inCollection) {
        attempted_ = false;
        if (send_ && time - lastVisit_ >= 30) stop();
        return;
    }
    lastVisit_ = time;
    if (send_ || std::exchange(attempted_, true)) return;
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    if (GlobalMemoryStatusEx(&m) && m.ullAvailPhys < (1536ull << 20)) return;
    const auto folder = cache_.u8string();
    start({"skin-session", std::string(folder.begin(), folder.end())}, true);
}

bool GameReader::init(const std::vector<std::string>& args) {
    if (running() || exe_.empty()) return false;
    if (send_) {
        if (args.size() == 4 && args[0] == "skin") {
            const std::string line = args[2] + '\t' + args[3] + '\n';
            DWORD sent = 0;
            // One outstanding request, smaller than the empty input pipe.
            if (line.size() <= 4096 && line.find_first_of("\r\n") == line.size() - 1
                && WriteFile(send_, line.data(), DWORD(line.size()), &sent, nullptr) && sent == line.size()) {
                pending_ = args;
                begun_ = false;
                lines_.clear();
                result_ = 0;
                SetPriorityClass(process_, NORMAL_PRIORITY_CLASS);
                return true;
            }
        }
        stop();
    }
    return start(args, false);
}

bool GameReader::start(const std::vector<std::string>& args, bool session) {
    std::wstring cmd = L"\"" + exe_.wstring() + L"\"";
    for (const auto& a : args) {
        if (a.find('"') != std::string::npos) return false;
        cmd += L" \"" + fs::path(std::u8string(a.begin(), a.end())).wstring() + L"\"";
    }
    SECURITY_ATTRIBUTES s{sizeof s, nullptr, TRUE};
    const auto log = session ? cache_ / L"skin-session.log" : log_;
    HANDLE f = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &s, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = f;
    HANDLE input = nullptr, output = nullptr;
    // Never pass the parent's pipe ends to other readers.
    const bool pipes = !session || (CreatePipe(&input, &send_, &s, 8192)
        && SetHandleInformation(send_, HANDLE_FLAG_INHERIT, 0)
        && CreatePipe(&replies_, &output, &s, 4096)
        && SetHandleInformation(replies_, HANDLE_FLAG_INHERIT, 0));
    if (session) {
        si.hStdInput = input;
        si.hStdOutput = output;
    }
    PROCESS_INFORMATION pi{};
    const DWORD priority = !args.empty() && args.front() == "skin" ? NORMAL_PRIORITY_CLASS : BELOW_NORMAL_PRIORITY_CLASS;
    const bool ok = pipes && CreateProcessW(exe_.c_str(), cmd.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | priority, nullptr, nullptr, &si, &pi);
    if (input) CloseHandle(input);
    if (output) CloseHandle(output);
    CloseHandle(f);
    if (!ok) {
        stop();
        return false;
    }
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    low_ = false;
    if (!session) {
        lines_.clear();
        result_ = 0;
    }
    return true;
}

int GameReader::checkSession() {
    if (pending_.empty()) return -1;
    DWORD available = 0;
    while (PeekNamedPipe(replies_, nullptr, 0, nullptr, &available, nullptr)) {
        if (!available) {
            if (WaitForSingleObject(process_, 0) != WAIT_TIMEOUT) break;
            if (begun_) readLog();
            return 0;
        }
        char message = 0;
        DWORD got = 0;
        if (!ReadFile(replies_, &message, 1, &got, nullptr) || !got) break;
        if (message == 'R') continue;  // worker ready
        if (message == 'B') { begun_ = true; continue; }
        if (begun_ && (message == '1' || message == '2')) {
            readLog();
            pending_.clear();
            SetPriorityClass(process_, BELOW_NORMAL_PRIORITY_CLASS);
            if (message == '2') stop();
            return result_ = message - '0';
        }
        break;
    }
    // A lost session, or an older reader that does not know this command.
    // Retry once with the original command and its normal success checks.
    const auto args = std::move(pending_);
    stop();
    if (start(args, false)) return 0;
    return result_ = 2;
}

// The log file keeps the extractor's full messages. The screen shows the step and, from the detail, only game names and paths;
// the notices stay in the file.
static const std::pair<const char*, const char*> kSteps[] = { {"Opening the game packages", trLater("Opening the game packages")},
    {"Check the .env file", trLater("Check the key and the mappings in the .env file")},
    {"Moving water", trLater("Moving water")}, {"Charm animation this skin does not have", trLater("Charm animation this skin does not have")},
    {"Animation read", trLater("Animation read")}, {"Weapon ready", trLater("Weapon ready")}, {"Weapon bullets", trLater("Weapon bullets")},
    {"Init bank read", trLater("Init bank read")}, {"Bot ready", trLater("Bot ready")}, {"Glows read", trLater("Glows read")},
    {"Hitboxes read", trLater("Hitboxes read")}, {"Action layer", trLater("Action layer")}, {"Skin layers", trLater("Skin layers")},
    {"Permanent effect loop", trLater("Permanent effect loop")}, {"Kill flash", trLater("Kill flash")},
    {"Collision and spawns", trLater("Collision and spawns")}, {"Distance curve", trLater("Distance curve")}, {"Sight effect", trLater("Sight effect")},
    {"Effect hidden while aiming", trLater("Effect hidden while aiming")}, {"Effect spawned by script", trLater("Effect spawned by script")},
    {"Effects read", trLater("Effects read")}, {"Grip", trLater("Grip")}, {"Weapon attachment", trLater("Weapon attachment")},
    {"Heats up while firing", trLater("Heats up while firing")}, {"Skin states", trLater("Skin states")},
    {"FAILED to read the lighting", trLater("FAILED to read the lighting")},
    {"FAILED to read the sublevel", trLater("FAILED to read the sublevel")}, {"Left out", trLater("Left out")}, {"Impacts ready", trLater("Impacts ready")},
    {"Reading the map lighting", trLater("Reading the map lighting")}, {"Reading the fog", trLater("Reading the fog")},
    {"Reading the color grading", trLater("Reading the color grading")}, {"Reading the scenery", trLater("Reading the scenery")},
    {"Reading materials and textures", trLater("Reading materials and textures")}, {"Reading the reflections", trLater("Reading the reflections")},
    {"Reading the sun", trLater("Reading the sun")}, {"Skin list ready", trLater("Skin list ready")}, {"Map ready", trLater("Map ready")},
    {"Audio markers", trLater("Audio markers")}, {"Action material", trLater("Action material")}, {"Weapon material", trLater("Weapon material")},
    {"Random material on equip and kill", trLater("Random material on equip and kill")},
    {"Material changed by script", trLater("Material changed by script")}, {"Music meter", trLater("Music meter")},
    {"Animated sight", trLater("Animated sight")}, {"Model read", trLater("Model read")}, {"Change with kills", trLater("Change with kills")},
    {"Music read", trLater("Music read")}, {"Running number", trLater("Running number")}, {"Weapon numbers read", trLater("Weapon numbers read")},
    {"Bone matched to the model", trLater("Bone matched to the model")}, {"Packages open", trLater("Packages open")},
    {"Extra part attached to", trLater("Extra part attached to")}, {"Part read", trLater("Part read")}, {"Spinning part", trLater("Spinning part")},
    {"Part shown only with ", trLater("Part shown only with ")}, {"Part shown only during an action", trLater("Part shown only during an action")},
    {"Loose part", trLater("Loose part")}, {"Skin character", trLater("Skin character")}, {"Reticle read", trLater("Reticle read")},
    {"Animation pace", trLater("Animation pace")}, {"Kill sound", trLater("Kill sound")}, {"Effect sound", trLater("Effect sound")},
    {"Sound read", trLater("Sound read")}, {"Looping sound", trLater("Looping sound")}, {"Contact shadows", trLater("Contact shadows")},
    {"State sounds", trLater("State sounds")}, {"Sublevel of another mode, not read", trLater("Sublevel of another mode, not read")},
    {"Surfaces", trLater("Surfaces")}, {"Light textures", trLater("Light textures")},
    {"Material change during an action", trLater("Material change during an action")},
    {"Variant stored on the player", trLater("Variant stored on the player")}, {"Skin voice", trLater("Skin voice")}};

std::string screenLogLine(const std::string& l) {
    const size_t f = l.find("] ");
    if (l.empty() || l[0] != '[' || f == l.npos) return {};
    const std::string moment = l.substr(0, f + 2), r = l.substr(f + 2);
    std::string best, at;
    for (const auto& [a, b] : kSteps)
        if (r.starts_with(a) && std::strlen(a) > best.size()) {
            best = a;
            at = b;
        }
    if (best.empty()) return {};
    std::string d = r.substr(best.size());
    if (d.starts_with(": ")) d = d.substr(2);
    d = d.substr(0, d.find_first_of(" ,:;"));
    const bool name = d.size() > 4 && (d.find('_') != d.npos || d.find('/') != d.npos);
    return moment + tr(at) + (name ? ": " + d : "");
}

void GameReader::readLog() {
    std::ifstream f(log_.c_str());
    lines_.clear();
    for (std::string l; std::getline(f, l);)
        if (!l.empty()) lines_.push_back(l);
}

int GameReader::check() {
    if (send_) return checkSession();
    if (!process_) return -1;
    readLog();
    if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) return 0;
    DWORD c = 1;
    GetExitCodeProcess(process_, &c);
    CloseHandle(process_);
    process_ = nullptr;
    readLog();
    return result_ = c == 0 ? 1 : 2;
}

// The first line of an exception says what went wrong, and the others where. Without one, the last thing it said.
std::string GameReader::failure() const {
    std::string r;
    if (!lines_.empty()) {
        const std::string& l = lines_.back();
        r = l.substr(l.starts_with("[") && l.find("] ") != l.npos ? l.find("] ") + 2 : 0);
    }
    for (const std::string& l : lines_)
        if (l.starts_with("Unhandled exception.") && l.find(": ") != l.npos) r = l.substr(l.find(": ") + 2);
    return r;
}

bool progress(const std::vector<std::string>& log, Progress& a) {
    for (size_t i = log.size(); i--;) {
        Progress n;
        int reads = 0;
        if (sscanf_s(log[i].c_str(), "PROGRESS %d %d %d %d %n", &n.doneCount, &n.total, &n.failures, &n.seconds, &reads) >= 4) {
            if (reads > 0 && size_t(reads) < log[i].size()) n.name = log[i].substr(size_t(reads));
            a = n;
            return true;
        }
    }
    return false;
}

namespace {
    // 英文收藏頁保留既有中文搜尋，其餘中文語系各自使用獨立快取。
    Language skinLanguage() { return inChinese() ? currentLanguage() : Language::Chinese; }
    fs::path textFile(const fs::path& source) { return source.parent_path() / localeInfo(skinLanguage()).code / source.filename(); }

    // Keep multibyte UTF-8 intact. Pinyin and the source names only need ASCII case folding.
    std::string compact(std::string_view text) {
        std::string out;
        for (unsigned char c : text) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += char(c);
        }
        return out;
    }

    void addTerms(Skin& skin, std::string_view words) {
        while (!words.empty()) {
            const auto space = words.find(' ');
            skin.terms += '\n' + compact(words.substr(0, space));
            if (space == words.npos) break;
            words.remove_prefix(space + 1);
        }
    }
}

bool needsSkinText(const fs::path& file) {
    std::error_code e;
    const auto source = fs::last_write_time(file, e);
    if (e) return false;
    const auto labels = fs::last_write_time(textFile(file), e);
    return e || labels != source;
}

std::vector<Skin> loadSkins(const fs::path& file) {
    std::vector<Skin> skins;
    std::ifstream f(file);
    for (std::string line; std::getline(f, line);) {
        const size_t a = line.find('\t'), b = a == line.npos ? a : line.find('\t', a + 1);
        if (b == line.npos) continue;
        auto& skin = skins.emplace_back();
        skin.name = line.substr(0, a);
        skin.color = line.substr(a + 1, b - a - 1);
        skin.level = line.substr(b + 1);
        skin.terms = compact(skin.name);
    }
    if (skins.empty() || needsSkinText(file)) return skins;

    // The two files can have different orders. Join on the original chroma path, never on a translated name.
    std::unordered_map<std::string_view, Skin*> byColor;
    for (auto& skin : skins) byColor.emplace(skin.color, &skin);
    std::ifstream localized(textFile(file));
    for (std::string line; std::getline(localized, line);) {
        std::istringstream row(line);
        std::string color, name, variant, pinyin, tint, english;
        if (!std::getline(row, color, '\t') || !std::getline(row, name, '\t') || name.empty()
            || !std::getline(row, variant, '\t') || !std::getline(row, pinyin, '\t') || !std::getline(row, tint, '\t')) continue;
        std::getline(row, english);
        const auto found = byColor.find(color);
        if (found == byColor.end()) continue;
        Skin& skin = *found->second;
        if (!english.empty()) {  // The base colour had no display name.
            skin.name = english;
            skin.terms += '\n' + compact(english);
        }
        skin.local = std::move(name);
        skin.language = skinLanguage();
        skin.variant = std::move(variant);
        skin.terms += '\n' + compact(skin.local) + '\n' + compact(skin.variant);
        addTerms(skin, pinyin);
        addTerms(skin, tint);
    }
    return skins;
}

std::string_view Skin::family() const {
    return std::string_view(name).substr(0, name.find(" (Variant"));
}

std::string_view Skin::title() const {
    return !inEnglish() && currentLanguage() == language && !local.empty() ? std::string_view(local) : family();
}

std::string_view Skin::variantName() const {
    if (!inEnglish() && currentLanguage() == language && !local.empty() && !variant.empty()) return variant;
    const auto pos = name.find(" (Variant");
    if (pos == name.npos || !name.ends_with(')')) return {};
    return std::string_view(name).substr(pos + 2, name.size() - pos - 3);
}

std::string Skin::displayName() const {
    if (inEnglish() || currentLanguage() != language || local.empty()) return name;
    const auto v = variantName();
    return v.empty() ? local : local + "（" + std::string(v) + "）";
}

SkinQuery::SkinQuery(std::string_view input) {
    // Space-separated words must match the same look. Keep comma alternatives and minus exclusions.
    while (!input.empty()) {
        const size_t comma = input.find(',');
        auto words = input.substr(0, comma);
        std::vector<Term> terms;
        while (!words.empty()) {
            const size_t space = words.find_first_of(" \t");
            const auto word = words.substr(0, space);
            auto term = compact(word);
            if (!term.empty()) terms.push_back({std::move(term), word.starts_with('-')});
            if (space == words.npos) break;
            words.remove_prefix(space + 1);
        }
        if (!terms.empty()) alternatives_.push_back(std::move(terms));
        if (comma == input.npos) break;
        input.remove_prefix(comma + 1);
    }
}

bool SkinQuery::matches(const Skin* skin) const {
    if (alternatives_.empty()) return true;
    const std::string_view terms = skin ? std::string_view(skin->terms) : "standard\n\u6807\u51c6\n\u9ed8\u8ba4\n原皮\nbiaozhun\nbz\n標準\n預設\n原版";
    return std::any_of(alternatives_.begin(), alternatives_.end(), [&](const auto& group) {
        return std::all_of(group.begin(), group.end(), [&](const Term& term) {
            return (terms.find(term.text) != terms.npos) != term.exclude;
        });
    });
}


std::pair<int, int> deleteSkins(const fs::path& cache) {
    std::vector<fs::path> files;
    std::error_code e;
    for (const auto& f : fs::directory_iterator(cache / L"skins", e))
        if (f.path().extension() == L".weapon") files.push_back(f.path());
    int failed = 0;
    for (const auto& f : files) {
        failed += !fs::remove(f, e);
        fs::remove(f.native() + L".version", e);
    }
    return {int(files.size()) - failed, failed};
}

fs::path skinFile(const fs::path& cache, const Skin& s) {
    return cache / L"skins" / (s.color.substr(s.color.rfind('/') + 1) + ".weapon");
}
