#include "app/workshop/drill_photos.h"
#include "app/frame_clock.h"
#include "engine/assets/picture.h"
#include "engine/render/scene.h"
#include "engine/render/shader.h"
#include "game/drills/drill_code.h"
#include "game/maps/level.h"
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace fs = std::filesystem;

namespace {
    constexpr int kWide = 1120, kTall = 630;
    constexpr size_t kInMemory = 48, kOnDisk = 300, kAtOnce = 40;
    constexpr double kGathers = .3, kPatience = 180;  // seconds: for the others of the same page to be asked for; until it gives up
    constexpr float kRadian = .0174532925f;
    constexpr const char* kLook = "1";  // another one when the photos change, so that the old ones are not used

    std::string nameOf(const std::string& code) {
        unsigned long long h = 14695981039346656037ull;
        for (const char c : kLook + code) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
        char name[24];
        std::snprintf(name, sizeof name, "%016llx.jpg", h);
        return name;
    }

    void dropOldest(const fs::path& folder) {
        std::error_code e;
        std::vector<std::pair<fs::file_time_type, fs::path>> all;
        for (fs::directory_iterator i(folder, e), end; !e && i != end; i.increment(e)) all.emplace_back(i->last_write_time(e), i->path());
        if (all.size() <= kOnDisk) return;
        std::sort(all.begin(), all.end());
        for (size_t k = 0; k < all.size() - kOnDisk; k++) fs::remove(all[k].second, e);
    }

    // From the eyes of the player, near where they look: turned to what is open and to where the bots may be, and not to the wall of who waits behind one.
    Camera cameraOf(const DrillPlan& plan, const World& world) {
        constexpr float kEyes = 175, kHead = 150, kFar = 3000, kMostTurned = 90, kTurn = 10, kSide = 40;
        const Vec3 eye = plan.start + Vec3{0, 0, kEyes};
        std::vector<float> bots;  // where the ones in sight are
        for (const DrillSpot& s : plan.spots) {
            const Vec3 head = s.looksFrom() + Vec3{0, 0, kHead};
            if (!world.raycast(eye, head).found) bots.push_back(std::atan2(head.y - eye.y, head.x - eye.x));
        }
        Camera best{eye, plan.yaw, -.05f};
        float most = -1e9f;
        for (float turned = -kMostTurned; turned <= kMostTurned; turned += kTurn) {
            const float yaw = plan.yaw + turned * kRadian;
            float open = 0, rays = 0, seen = 0;
            for (float side = -kSide; side <= kSide; side += kTurn, rays++) {
                const float a = yaw + side * kRadian;
                open += world.raycast(eye, eye + Vec3{std::cos(a) * kFar, std::sin(a) * kFar, 0}).t;
            }
            for (const float bot : bots) seen += std::cos(bot - yaw) > std::cos(kSide * kRadian);
            const float good = open / rays + (bots.empty() ? 0 : .5f * seen / float(bots.size())) - .3f * std::abs(turned) / kMostTurned;
            if (good > most) most = good, best.yaw = yaw;
        }
        return best;
    }
}

DrillPhotos::DrillPhotos(ID3D11Device* device, fs::path exe, fs::path data, fs::path folder)
    : device_(device), exe_(std::move(exe)), data_(std::move(data)), folder_(std::move(folder)) {
    dropOldest(folder_);
}

DrillPhotos::~DrillPhotos() { stop(); }

fs::path DrillPhotos::fileOf(const std::string& code) const { return folder_ / nameOf(code); }

const HudImage* DrillPhotos::of(const std::string& code, const std::string& map) {
    Photo& p = photos_[code];
    p.seen = now();
    if (p.image.view) return &p.image;
    if (p.looked || opened_) return nullptr;
    p.looked = true;
    std::error_code e;
    if (const fs::path file = fileOf(code); fs::exists(file, e)) {
        opened_ = true;
        if (const auto t = readPicture(file, kWide)) {
            p.image.view = createTextures(device_.Get(), {*t})[0];
            p.image.w = float(t->w);
            p.image.h = float(t->h);
            return &p.image;
        }
        fs::remove(file, e);
    }
    if (!failed_.contains(code) && fs::exists(data_ / (map + ".map"), e)) {
        if (wanted_.empty()) wantedAt_ = now();
        wanted_[code] = map;
    }
    return nullptr;
}

void DrillPhotos::step() {
    opened_ = false;
    const double t = now();
    if (photos_.size() > kInMemory) std::erase_if(photos_, [&](const auto& p) { return p.second.image.view && t - p.second.seen > 5; });
    if (t - lookedAt_ > .2 && !wanted_.empty()) {
        lookedAt_ = t;
        std::error_code e;
        std::erase_if(wanted_, [&](const auto& w) {
            if (!fs::exists(fileOf(w.first), e)) return false;
            photos_[w.first].looked = false;  // it is there now
            return true;
        });
    }
    if (process_) {
        if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT && t - startedAt_ < kPatience) return;
        stop();
        std::error_code e;
        for (const std::string& code : asked_)
            if (!fs::exists(fileOf(code), e)) wanted_.erase(code), failed_.insert(code);
        dropOldest(folder_);
        return;
    }
    // what the list went past is not taken: it is asked for again if it comes back
    std::erase_if(wanted_, [&](const auto& w) {
        Photo& p = photos_[w.first];
        if (t - p.seen < 1) return false;
        p.looked = false;
        return true;
    });
    if (!wanted_.empty() && t - wantedAt_ > kGathers) start();
}

// All of one map, the one that was asked for first.
void DrillPhotos::start() {
    const std::string map = wanted_.begin()->second;
    std::error_code e;
    fs::create_directories(folder_, e);
    const fs::path list = folder_ / L"list.txt";
    asked_.clear();
    {
        std::ofstream out(list, std::ios::trunc);
        const auto add = [&](const std::string& code, const std::string& of) {
            if (of != map || asked_.size() == kAtOnce || failed_.contains(code) || fs::exists(fileOf(code), e)) return;
            if (asked_.insert(code).second) out << code << '\n';
        };
        for (const auto& [code, of] : wanted_) add(code, of);
        for (const auto& [code, of] : others_) add(code, of);
    }
    std::wstring command = L"\"" + exe_.wstring() + L"\" --photos \"" + (data_ / (map + ".map")).wstring() + L"\" \"" + list.wstring() + L"\" \"" + folder_.wstring() + L"\"";
    // it ends with the game, whichever way the game ends
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof limits)
        || !CreateProcessW(exe_.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) {
        stop();
        wanted_.clear();
        return;
    }
    process_ = pi.hProcess;
    startedAt_ = now();
    if (AssignProcessToJobObject(job_, process_)) ResumeThread(pi.hThread);
    else TerminateProcess(process_, 1);
    CloseHandle(pi.hThread);
}

void DrillPhotos::stop() {
    if (job_) CloseHandle(job_);
    if (process_) CloseHandle(process_);
    job_ = process_ = nullptr;
}

std::optional<int> takePhotos(HINSTANCE instance) {
    int count = 0;
    wchar_t** const words = CommandLineToArgvW(GetCommandLineW(), &count);
    const std::vector<std::wstring> asked(words, words + count);
    LocalFree(words);
    if (asked.size() != 5 || asked[1] != L"--photos") return {};
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    const fs::path map = asked[2], folder = asked[4];
    keepShaders(map.parent_path() / L"shaders");
    // never shown: it only gives the size of the image
    const HWND window = CreateWindowExW(0, L"STATIC", L"ValEngine", WS_POPUP, 0, 0, kWide, kTall, nullptr, nullptr, instance, nullptr);
    Renderer renderer;
    if (!window || !renderer.init(window)) return 1;
    const auto level = std::make_unique<Level>();
    const auto scene = std::make_unique<Scene>();
    buildLevel(*level, map.wstring());
    std::string error;
    if (level->file.empty() || !loadLevelFile(*level, error) || !scene->init(renderer, level->map, error, &level->air)) return 1;
    const Vec3 sky = level->skyColor.value_or(Vec3{.45f, .6f, .78f});
    renderer.sky[0] = sky.x, renderer.sky[1] = sky.y, renderer.sky[2] = sky.z;
    std::ifstream list{fs::path(asked[3])};
    for (std::string code, why; std::getline(list, code);) {
        DrillPlan plan;
        if (!readDrillCode(code, plan, why)) continue;
        const Light light;
        scene->draw(renderer, cameraOf(plan, level->world()), light);
        scene->drawTranslucent(renderer);
        renderer.close(light.exposure);
        int w = 0, h = 0;
        const std::vector<unsigned char> pixels = renderer.pixels(w, h);
        const fs::path file = folder / nameOf(code), fresh = fs::path(file) += L".part";
        std::error_code e;
        if (!pixels.empty() && savePicture(fresh, w, h, pixels)) fs::rename(fresh, file, e);
    }
    return 0;
}
