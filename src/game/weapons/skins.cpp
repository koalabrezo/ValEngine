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

GameReader::GameReader(fs::path cache, const wchar_t* log, bool keepAlive)
    : cache_(std::move(cache)), log_(cache_ / log), keepAlive_(keepAlive) {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::error_code e;
    for (fs::path d = fs::path(p).parent_path(); exe_.empty(); d = d.parent_path()) {
        for (const wchar_t* r : {L"extractor/extractor.exe", L"tools/extractor/bin/Release/net10.0/extractor.exe"})
            if (exe_.empty() && fs::exists(d / r, e)) exe_ = d / r;
        if (d == d.parent_path()) break;
    }
}

GameReader::~GameReader() { closeWorker(!active_); }

bool GameReader::startWorker() {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE inRead = nullptr, inWrite = nullptr, outRead = nullptr, outWrite = nullptr;
    if (!CreatePipe(&inRead, &inWrite, &sa, 0)) return false;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0)) {
        CloseHandle(inRead);
        CloseHandle(inWrite);
        return false;
    }
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    std::wstring cmd = L"\"" + exe_.wstring() + L"\" skin-server " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = inRead;
    si.hStdOutput = si.hStdError = outWrite;
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(exe_.c_str(), cmd.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi);
    CloseHandle(inRead);
    CloseHandle(outWrite);
    if (!ok) {
        CloseHandle(inWrite);
        CloseHandle(outRead);
        return false;
    }
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    inWrite_ = inWrite;
    outRead_ = outRead;
    pending_.clear();
    return true;
}

void GameReader::closeWorker(bool graceful) {
    if (logHandle_) {
        CloseHandle(logHandle_);
        logHandle_ = nullptr;
    }
    if (inWrite_) {
        if (graceful && process_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) {
            DWORD written = 0;
            WriteFile(inWrite_, "QUIT\n", 5, &written, nullptr);
            CloseHandle(inWrite_);
            inWrite_ = nullptr;
            WaitForSingleObject(process_, 500);
        }
        if (inWrite_) {
            CloseHandle(inWrite_);
            inWrite_ = nullptr;
        }
    }
    if (outRead_) {
        CloseHandle(outRead_);
        outRead_ = nullptr;
    }
    if (process_) {
        if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) {
            TerminateProcess(process_, 1);
            WaitForSingleObject(process_, 2000);  // until then it holds its files
        }
        CloseHandle(process_);
        process_ = nullptr;
    }
    pending_.clear();
    active_ = false;
}

// only the extractor this app started
void GameReader::stop() { closeWorker(!active_); }

bool GameReader::init(const std::vector<std::string>& args) {
    if (running() || exe_.empty()) return false;
    auto canReuseWorker = [&] {
        if (!keepAlive_ || args.size() != 4 || args[0] != "skin") return false;
        for (const auto& a : args)
            if (a.find_first_of("\"\t\r\n") != std::string::npos) return false;
        return true;
    };
    if (canReuseWorker()) {
        const std::string req = "skin\t" + args[1] + "\t" + args[2] + "\t" + args[3] + "\n";
        for (int attempt = 0; attempt < 2; attempt++) {
            const bool existed = process_ != nullptr && inWrite_ != nullptr && outRead_ != nullptr;
            if (existed && WaitForSingleObject(process_, 0) != WAIT_TIMEOUT) closeWorker(false);
            else if (existed) {
                int ignored = 0;
                drainPipe(ignored);
                pending_.clear();
            }
            if (!process_ && !startWorker()) return false;
            DWORD written = 0;
            if (WriteFile(inWrite_, req.data(), DWORD(req.size()), &written, nullptr) && written == req.size()) {
                if (logHandle_) CloseHandle(logHandle_);
                HANDLE lf = CreateFileW(log_.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                logHandle_ = lf == INVALID_HANDLE_VALUE ? nullptr : lf;
                lines_.clear();
                result_ = 0;
                active_ = true;
                return true;
            }
            closeWorker(false);
        }
        return false;
    }
    if (process_) closeWorker(true);
    std::wstring cmd = L"\"" + exe_.wstring() + L"\"";
    for (const auto& a : args) {
        if (a.find('"') != std::string::npos) return false;
        cmd += L" \"" + fs::path(std::u8string(a.begin(), a.end())).wstring() + L"\"";
    }
    SECURITY_ATTRIBUTES s{sizeof s, nullptr, TRUE};
    HANDLE f = CreateFileW(log_.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &s, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = f;
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(exe_.c_str(), cmd.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi);
    CloseHandle(f);
    if (!ok) return false;
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    lines_.clear();
    result_ = 0;
    return true;
}

// The log file keeps the extractor's full messages. The screen shows the step and, from the detail, only game names and paths;
// the notices stay in the file.
static const std::pair<const char*, const char*> kSteps[] = { {"Opening the game packages", "Opening the game packages"},
    {"Check the .env file", "Check the key and the mappings in the .env file"},
    {"Moving water", "Moving water"}, {"Charm animation this skin does not have", "Charm animation this skin does not have"},
    {"Animation read", "Animation read"}, {"Weapon ready", "Weapon ready"}, {"Weapon bullets", "Weapon bullets"},
    {"Init bank read", "Init bank read"}, {"Bot ready", "Bot ready"}, {"Glows read", "Glows read"},
    {"Hitboxes read", "Hitboxes read"}, {"Action layer", "Action layer"}, {"Skin layers", "Skin layers"},
    {"Permanent effect loop", "Permanent effect loop"}, {"Kill flash", "Kill flash"},
    {"Collision and spawns", "Collision and spawns"}, {"Distance curve", "Distance curve"}, {"Sight effect", "Sight effect"},
    {"Effect hidden while aiming", "Effect hidden while aiming"}, {"Effect spawned by script", "Effect spawned by script"},
    {"Effects read", "Effects read"}, {"Grip", "Grip"}, {"Weapon attachment", "Weapon attachment"},
    {"Heats up while firing", "Heats up while firing"}, {"Skin states", "Skin states"},
    {"FAILED to read the lighting", "FAILED to read the lighting"},
    {"FAILED to read the sublevel", "FAILED to read the sublevel"}, {"Left out", "Left out"}, {"Impacts ready", "Impacts ready"},
    {"Reading the map lighting", "Reading the map lighting"}, {"Reading the fog", "Reading the fog"},
    {"Reading the color grading", "Reading the color grading"}, {"Reading the scenery", "Reading the scenery"},
    {"Reading materials and textures", "Reading materials and textures"}, {"Reading the reflections", "Reading the reflections"},
    {"Reading the sun", "Reading the sun"}, {"Skin list ready", "Skin list ready"}, {"Map ready", "Map ready"},
    {"Audio markers", "Audio markers"}, {"Action material", "Action material"}, {"Weapon material", "Weapon material"},
    {"Random material on equip and kill", "Random material on equip and kill"},
    {"Material changed by script", "Material changed by script"}, {"Music meter", "Music meter"},
    {"Animated sight", "Animated sight"}, {"Model read", "Model read"}, {"Change with kills", "Change with kills"},
    {"Music read", "Music read"}, {"Running number", "Running number"}, {"Weapon numbers read", "Weapon numbers read"},
    {"Bone matched to the model", "Bone matched to the model"}, {"Packages open", "Packages open"},
    {"Extra part attached to", "Extra part attached to"}, {"Part read", "Part read"}, {"Spinning part", "Spinning part"},
    {"Part shown only with ", "Part shown only with "}, {"Part shown only during an action", "Part shown only during an action"},
    {"Loose part", "Loose part"}, {"Skin character", "Skin character"}, {"Reticle read", "Reticle read"},
    {"Animation pace", "Animation pace"}, {"Kill sound", "Kill sound"}, {"Effect sound", "Effect sound"},
    {"Sound read", "Sound read"}, {"Looping sound", "Looping sound"}, {"Contact shadows", "Contact shadows"},
    {"State sounds", "State sounds"}, {"Sublevel of another mode, not read", "Sublevel of another mode, not read"},
    {"Surfaces", "Surfaces"}, {"Light textures", "Light textures"},
    {"Material change during an action", "Material change during an action"},
    {"Variant stored on the player", "Variant stored on the player"}, {"Skin voice", "Skin voice"}};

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
    return moment + at + (name ? ": " + d : "");
}

void GameReader::readLog() {
    std::ifstream f(log_.c_str());
    lines_.clear();
    for (std::string l; std::getline(f, l);)
        if (!l.empty()) lines_.push_back(l);
}

void GameReader::drainPipe(int& doneCode) {
    if (!outRead_) return;
    char buf[4096];
    for (;;) {
        DWORD avail = 0;
        if (!PeekNamedPipe(outRead_, nullptr, 0, nullptr, &avail, nullptr) || avail == 0) break;
        DWORD got = 0;
        if (!ReadFile(outRead_, buf, std::min<DWORD>(avail, sizeof buf), &got, nullptr) || got == 0) break;
        pending_.append(buf, got);
    }
    for (size_t nl; (nl = pending_.find('\n')) != std::string::npos;) {
        std::string line = pending_.substr(0, nl);
        pending_.erase(0, nl + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "READY") continue;
        if (line.starts_with("DONE\t")) {
            doneCode = line == "DONE\t0" ? 1 : 2;
            return;
        }
        if (!line.empty()) {
            lines_.push_back(line);
            if (logHandle_) {
                line.push_back('\n');
                DWORD written = 0;
                WriteFile(logHandle_, line.data(), DWORD(line.size()), &written, nullptr);
            }
        }
    }
}

int GameReader::check() {
    if (inWrite_) {
        if (!active_) return -1;
        int doneCode = 0;
        drainPipe(doneCode);
        if (doneCode) {
            if (logHandle_) {
                CloseHandle(logHandle_);
                logHandle_ = nullptr;
            }
            active_ = false;
            return result_ = doneCode;
        }
        if (WaitForSingleObject(process_, 0) != WAIT_TIMEOUT) {
            drainPipe(doneCode);
            closeWorker(false);
            return result_ = doneCode ? doneCode : 2;
        }
        return 0;
    }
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
    fs::path textFile(const fs::path& source) { return source.parent_path() / L"zh-CN" / source.filename(); }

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
        skin.chinese = std::move(name);
        skin.variant = std::move(variant);
        skin.terms += '\n' + compact(skin.chinese) + '\n' + compact(skin.variant);
        addTerms(skin, pinyin);
        addTerms(skin, tint);
    }
    return skins;
}

std::string_view Skin::family() const {
    return std::string_view(name).substr(0, name.find(" (Variant"));
}

std::string_view Skin::title() const {
    return inChinese() && !chinese.empty() ? std::string_view(chinese) : family();
}

std::string_view Skin::variantName() const {
    if (inChinese() && !chinese.empty() && !variant.empty()) return variant;
    const auto pos = name.find(" (Variant");
    if (pos == name.npos || !name.ends_with(')')) return {};
    return std::string_view(name).substr(pos + 2, name.size() - pos - 3);
}

std::string Skin::displayName() const {
    if (!inChinese() || chinese.empty()) return name;
    const auto v = variantName();
    return v.empty() ? chinese : chinese + "（" + std::string(v) + "）";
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
    const std::string_view terms = skin ? std::string_view(skin->terms) : "standard\n标准\n默认\n原皮\nbiaozhun\nbz";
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
