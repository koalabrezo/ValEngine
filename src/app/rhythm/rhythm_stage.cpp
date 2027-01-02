#include "app/rhythm/rhythm_stage.h"
#include "app/rhythm/osu_import.h"
#include "game/ui/language.h"
#include "app/file_picker.h"
#include "app/hud_style.h"
#include "app/window.h"
#include "game/ui/countdown.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <shellapi.h>
#include <imgui_impl_dx11.h>

namespace {
    constexpr double kWait = Countdown::kSeconds;  // countdown before the song and after a pause
    constexpr double kLandedLast = .25;
    constexpr double kFadeIn = .3, kFadeOut = .25;  // of the orbs
    constexpr float kW = float(Screen::kWidth), kH = float(Screen::kHeight);
    constexpr wchar_t kExtension[] = L".beatmap";
    // Music videos are usually recorded as loud as possible: at full volume they would cover the weapon and distort with it.
    constexpr float kMusicGain = .5f;

    float musicGain(float slider) { return kMusicGain * slider * slider; }

    std::string lowerAscii(std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // Persistent recently-played history stored in beatmaps/_recent.txt (oldest -> newest)
    struct RecentHistory {
        std::filesystem::path file;
        std::vector<std::string> order;
        std::unordered_map<std::string, size_t> rank;
        bool loaded = false;

        void load(const std::filesystem::path& beatmapsRoot) {
            if (loaded && file == beatmapsRoot / L"_recent.txt") return;
            file = beatmapsRoot / L"_recent.txt";
            order.clear();
            rank.clear();
            loaded = true;
            std::ifstream in(file);
            std::string line;
            while (std::getline(in, line)) {
                while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
                if (line.empty()) continue;
                const std::string key = lowerAscii(line);
                if (rank.contains(key)) continue;
                order.push_back(key);
                rank[key] = order.size();
            }
        }

        void mark(const std::filesystem::path& beatmapsRoot, const std::filesystem::path& songFile) {
            load(beatmapsRoot);
            const std::string key = lowerAscii(textOf(songFile.lexically_relative(beatmapsRoot)));
            if (key.empty()) return;
            std::erase(order, key);
            order.push_back(key);
            if (order.size() > 300) order.erase(order.begin(), order.begin() + (order.size() - 300));
            rank.clear();
            for (size_t i = 0; i < order.size(); i++) rank[order[i]] = i + 1;
            std::ofstream out(file, std::ios::trunc);
            for (const std::string& k : order) out << k << '\n';
        }

        size_t rankOf(const std::filesystem::path& beatmapsRoot, const std::filesystem::path& songFile) const {
            const auto it = rank.find(lowerAscii(textOf(songFile.lexically_relative(beatmapsRoot))));
            return it != rank.end() ? it->second : 0;
        }
    };
    RecentHistory gRecent;

    // Reads osu! Source / Tags / Artist / Creator from any sibling .osu file so searching anime tags works.
    std::unordered_map<std::wstring, std::string> gFolderTagsCache;
    const std::string& folderSearchTags(const std::filesystem::path& folder) {
        const std::wstring key = folder.wstring();
        if (const auto it = gFolderTagsCache.find(key); it != gFolderTagsCache.end()) return it->second;
        std::string tags;
        std::error_code e;
        for (std::filesystem::directory_iterator d(folder, std::filesystem::directory_options::skip_permission_denied, e), end;
            !e && d != end; d.increment(e)) {
            if (!d->is_regular_file(e)) continue;
            if (lowerAscii(textOf(d->path().extension())) != ".osu") continue;
            std::ifstream in(d->path());
            std::string line, section;
            while (std::getline(in, line)) {
                while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
                if (line.empty()) continue;
                if (line.front() == '[' && line.back() == ']') {
                    section = line.substr(1, line.size() - 2);
                    if (section == "Difficulty" || section == "Events" || section == "HitObjects") break;
                    continue;
                }
                if (section != "Metadata") continue;
                const auto colon = line.find(':');
                if (colon == std::string::npos) continue;
                const std::string k = line.substr(0, colon);
                const std::string v = line.substr(colon + 1);
                if (k == "Source" || k == "Tags" || k == "Creator" || k == "Artist" || k == "Title" || k == "TitleUnicode" || k == "ArtistUnicode") {
                    tags.push_back(' ');
                    tags += v;
                }
            }
            break;
        }
        return gFolderTagsCache.emplace(key, lowerAscii(std::move(tags))).first->second;
    }

    bool matchesAllWords(const std::string& haystackLower, const std::string& query) {
        std::istringstream ss(lowerAscii(query));
        std::string word;
        while (ss >> word) {
            if (haystackLower.find(word) == std::string::npos) return false;
        }
        return true;
    }

    void detectSongStars(const Beatmap& played, float& stars, bool& exact) {
        stars = -1.f;
        exact = false;
        const std::string& t = played.title;
        for (size_t i = 0; i < t.size(); i++) {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) continue;
            if (i > 0 && std::isalnum(static_cast<unsigned char>(t[i - 1]))) continue;
            char* endp = nullptr;
            const float v = std::strtof(t.c_str() + i, &endp);
            if (!endp || endp == t.c_str() + i || v < 0.1f || v > 15.f) continue;
            size_t j = size_t(endp - t.c_str());
            while (j < t.size() && t[j] == ' ') j++;
            bool isStar = (j < t.size() && t[j] == '*');
            if (!isStar && j + 4 <= t.size()) {
                std::string word = t.substr(j, 4);
                for (char& c : word) c = char(std::tolower(static_cast<unsigned char>(c)));
                if (word == "star") isStar = true;
            }
            if (isStar) {
                stars = v;
                exact = true;
                return;
            }
        }
        if (played.orbs.size() >= 2) {
            const double span = std::max(5.0, played.orbs.back().time - played.orbs.front().time);
            const double nps = double(played.orbs.size()) / span;
            stars = std::clamp(float(1.15 + std::pow(nps, 0.82) * 1.12), 1.0f, 9.5f);
        }
    }
}

bool RhythmStage::init(Renderer& renderer, const WallScreen& wall, const std::filesystem::path& folder, HWND window,
    std::string& error) {
    wall_ = wall;
    folder_ = folder;
    window_ = window;
    dev_ = renderer.dev();
    canvas_ = std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData());
    skin_.init(dev_, folder.parent_path() / L"osu-skins");
    browser_.init(folder_);
    gRecent.load(folder_);
    listSongs();
    return screen_.init(renderer.dev(), {wall.center, wall.width}, {wall.videoCenter, wall.videoWidth}, error) && space_.init(renderer, wall, error)
        && video_.init(renderer.dev(), error);
}

void RhythmStage::listSongs() {
    listedAt_ = ImGui::GetTime();
    std::error_code e;
    // Auto-import any .osz files dropped directly into beatmaps/
    std::vector<std::filesystem::path> pendingOsz;
    for (std::filesystem::directory_iterator d(folder_, std::filesystem::directory_options::skip_permission_denied, e), end; !e && d != end; d.increment(e)) {
        if (!d->is_regular_file(e)) continue;
        std::string ext = textOf(d->path().extension());
        for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".osz" && !textOf(d->path().filename()).starts_with("_dl_")) pendingOsz.push_back(d->path());
    }
    for (const auto& osz : pendingOsz) {
        if (const OszImportResult r = importOszBeatmap(osz, folder_); r.ok) {
            notice_ = r.message;
            recycle(osz);
        }
    }
    std::vector<Song> fresh;
    e.clear();
    for (std::filesystem::recursive_directory_iterator f(folder_, std::filesystem::directory_options::skip_permission_denied, e), end;
        !e && f != end; f.increment(e)) {
        if (f->path().extension() != kExtension) continue;
        std::error_code gone;
        const auto changed = f->last_write_time(gone);
        if (gone) continue;
        const auto old = std::find_if(songs_.begin(), songs_.end(), [&](const Song& s) { return s.file == f->path() && s.changed == changed; });
        if (old != songs_.end() && old->hasVideo) {
            fresh.push_back(*old);
            continue;
        }
        Song s;
        s.file = f->path();
        s.changed = changed;
        s.title = textOf(s.file.stem());
        if (Beatmap m; loadBeatmap(s.file, m, s.error)) {
            const Beatmap played = m.played();
            s.title = m.title;
            s.orbs = played.orbs.size();
            detectSongStars(played, s.stars, s.starsExact);
            s.video = m.video;
            s.hasVideo = std::filesystem::exists(m.video, gone);
        }
        fresh.push_back(std::move(s));
    }
    std::sort(fresh.begin(), fresh.end(), [](const Song& a, const Song& b) { return std::tie(a.title, a.file) < std::tie(b.title, b.file); });
    songs_ = std::move(fresh);
}

bool RhythmStage::open(const std::filesystem::path& file) {
    Beatmap m;
    if (!loadBeatmap(file, m, notice_)) return false;
    notice_.clear();
    const bool audioOnly = !showsVideo_ || isAudioOnlyPath(m.video);
    // the same video stays open: opening it again would take a moment
    if (m.video != map_.video || !video_.isReady() || video_.isOnlySound() != audioOnly) video_.open(m.video, audioOnly);
    bgImage_ = !m.background.empty() ? loadImageTexture(dev_, m.background) : LoadedTexture{};
    baseMap_ = m;
    map_ = std::move(m);
    file_ = file;
    gRecent.mark(folder_, file);
    return true;
}

void RhythmStage::begin(double from) {
    if (phase_ == Phase::Empty) return;
    map_ = baseMap_.played();
    if (!holdOrbs_) {
        for (Orb& o : map_.orbs) o.type = OrbType::Tap;
    }
    if (diffMod_ == 0) {  // EZ
        map_.size = std::min(0.115f, map_.size * 1.25f);
        map_.approach = std::min(1500.f, map_.approach * 1.25f);
        map_.perfect = std::min(140.f, map_.perfect * 1.3f);
        map_.late = std::min(350.f, map_.late * 1.3f);
    } else if (diffMod_ == 2) {  // HR
        map_.size = std::max(0.042f, map_.size * 0.78f);
        map_.approach = std::max(350.f, map_.approach * 0.75f);
        map_.perfect = std::max(25.f, map_.perfect * 0.75f);
        map_.late = std::max(90.f, map_.late * 0.75f);
    }
    hear(map_.video);
    if (!map_.plays(from)) from = map_.start;
    from_ = from;
    phase_ = Phase::Loading;
    landed_.clear();
    video_.pause();
    video_.setRate(speedRate_);
    video_.seek(from);
    clock_.restart(from);
    time_ = from - kWait * speedRate_;
    wait_ = kWait;
    game_.start(map_, from);
    lastAutoOrb_ = -1;
    lastAutoShotAt_ = -9;
    started_ = true;
    told_ = 0;
}

RhythmStage::News RhythmStage::takeNews() {
    const int perfects = game_.count(Judgement::Perfect);
    return {std::exchange(started_, false), perfects - std::exchange(told_, perfects)};
}

// Measures the sound for the equalizer without making the song wait.
void RhythmStage::hear(const std::filesystem::path& video) {
    if (video == heard_) return;
    heard_ = video;
    spectrum_ = {};
    if (hearing_.valid()) dropped_.push_back(std::move(hearing_));
    hearing_ = std::async(std::launch::async, [video] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);  // the game comes first
        return measureSpectrum(readSoundTrack(video));
    });
}

// The bars rise at once and fall slowly.
void RhythmStage::followMusic(float dt) {
    const auto isDone = [](const std::future<Spectrum>& f) { return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    std::erase_if(dropped_, isDone);
    if (hearing_.valid() && isDone(hearing_)) spectrum_ = hearing_.get();
    const Spectrum::Levels now = video_.isPlaying() ? spectrum_.at(clock_.time) : Spectrum::Levels{};
    for (size_t b = 0; b < now.size(); b++)
        music_[b] = now[b] > music_[b] ? music_[b] + (now[b] - music_[b]) * std::min(1.f, dt * 35) : std::max(now[b], music_[b] - dt * 1.9f);
}

void RhythmStage::update(float dt, bool playing, float volume, const Settings& settings) {
    if (!forTest_.song.empty()) {
        const auto t = std::exchange(forTest_, {});
        if (open(t.song)) {
            phase_ = Phase::Loading;
            begin(t.from);
            if (t.edit) {
                edit(t.song, t.isNew);
                if (t.from > 0) editor_->goTo(t.from);
            }
        }
    }
    video_.setVolume(musicGain(volume));
    showsVideo_ = settings.musicVideo > 0;
    osuStyle_ = settings.musicOsuStyle > 0;
    bgDim_ = std::clamp(settings.musicDim / 100.f, 0.f, 0.95f);
    const int sp = std::clamp(int(settings.musicOsuSpeed), 0, 2);
    speedRate_ = sp == 0 ? 0.75 : sp == 2 ? 1.5 : 1.0;
    diffMod_ = std::clamp(int(settings.musicOsuDiff), 0, 2);
    autoMod_ = std::clamp(int(settings.musicOsuAuto), 0, 2);
    holdOrbs_ = settings.musicHoldOrbs > 0;
    if (!syncSkinSetting_ && int(settings.musicOsuSkin) != skin_.current() && int(settings.musicOsuSkin) < int(skin_.names().size()))
        skin_.select(int(settings.musicOsuSkin));
    const bool audioOnly = isAudioOnlyPath(map_.video);
    video_.update(audioOnly ? false : (editor_ ? settings.editorVideo > 0 : showsVideo_));
    if (const auto chosen = picker_.poll(); !chosen.empty()) {
        if (editor_) editor_->changeVideo(chosen);
        else if (picker_.kind() == FilePicker::Kind::Osz) {
            const OszImportResult r = importOszBeatmap(chosen, folder_);
            notice_ = r.message;
            if (r.ok) listSongs();
        } else if (picker_.kind() == FilePicker::Kind::Osk) {
            std::string msg;
            if (skin_.importOsk(chosen, msg)) syncSkinSetting_ = true;
            notice_ = msg;
        } else {
            createSong(chosen);
        }
    }
    if (editor_) return editor_->update(dt);
    followMusic(dt);
    counting_ = false;
    offset_ = settings.musicOffset / 1000;
    const bool wantOnlySound = !showsVideo_ || audioOnly;
    if (phase_ != Phase::Empty && video_.isOnlySound() != wantOnlySound) {
        // the choice of seeing the video changed, or the editor closed
        const double at = phase_ == Phase::Playing ? video_.time() : from_;
        video_.open(map_.video, wantOnlySound);
        video_.seek(at);
        clock_.restart(at);
        if (phase_ == Phase::Playing) wait_ = kWait;
    }
    if (!video_.error().empty()) notice_ = video_.error();
    if (!playing || phase_ == Phase::Empty || phase_ == Phase::Ended) {
        if (video_.isPlaying()) {
            video_.pause();
            clock_.restart(video_.time());
            wait_ = kWait;
        } else if (wait_ > 0) wait_ = kWait;  // stopped in the middle of the countdown
        return;
    }
    if (phase_ == Phase::Loading) {
        if (!video_.isReady() || video_.isSeeking()) return;
        phase_ = Phase::Countdown;
    }
    if (phase_ == Phase::Closing) {
        time_ += dt;
        closing_ -= dt;
        if (closing_ <= 0) {
            time_ += 60;
            phase_ = Phase::Ended;
        }
    } else if (wait_ > 0) {
        wait_ -= dt;
        counting_ = true;
        // before the song the time already runs, so its first orbs also have their preparation
        if (phase_ == Phase::Countdown) time_ = from_ - std::max(wait_, 0.) * speedRate_ - offset_;
        if (wait_ <= 0) {
            phase_ = Phase::Playing;
            video_.setRate(speedRate_);
            video_.play();
        }
    } else {
        clock_.update(dt, video_.time(), speedRate_);
        time_ = std::max(time_, clock_.time - offset_);
        if (video_.hasEnded()) {
            time_ += 60;  // closes what was still open
            phase_ = Phase::Ended;
        } else if (map_.end > 0 && clock_.time >= map_.end) {
            // cut before the end of the video: the last orb still has its time
            video_.pause();
            closing_ = map_.late / 1000 + offset_;
            phase_ = Phase::Closing;
        }
    }
    game_.update(time_);
}

Vec3 RhythmStage::placeOf(const Orb& o) const {
    return {wall_.center.x, wall_.center.y + (o.x - .5f) * wall_.width, wall_.center.z - (o.y - .5f) * wall_.width / kVideoAspect};
}

Judgement RhythmStage::shoot(std::vector<Bullet>& bullets, double interval) {
    const float height = wall_.width / kVideoAspect, radius = map_.size * height;
    const bool counts = phase_ == Phase::Countdown || phase_ == Phase::Closing || (phase_ == Phase::Playing && wait_ <= 0);
    bool done = false;
    Judgement result = Judgement::None;
    for (Bullet& b : bullets) {
        if (b.dir.x <= 1e-4f) continue;
        // one shot starts one orb, however many pellets it has
        if (counts && !done) {
            const Orb* apOrb = autoMod_ == 1 ? nextOrb() : nullptr;
            result = game_.shoot(time_, [&](const Orb& o) {
                if (apOrb) return &o == apOrb;
                const Vec3 to = placeOf(o) - b.from;
                const float along = dot(to, b.dir) / dot(b.dir, b.dir);
                const Vec3 miss = to - b.dir * along;
                return along > 0 && dot(miss, miss) <= radius * radius;
            }, interval, &done);
        }
        const Vec3 p = b.from + b.dir * ((wall_.center.x - b.from.x) / b.dir.x);
        const float x = (p.y - wall_.center.y) / wall_.width + .5f, y = .5f - (p.z - wall_.center.z) / height;
        if (x < 0 || x > 1 || y < 0 || y > 1) continue;
        b.didHit = true;
        landed_.push_back({x, y, time_});
    }
    return result;
}

void RhythmStage::updateHold(const Vec3& eye, const Vec3& dir, double dt, bool holding) {
    if (!holding || dir.x <= 1e-4f) return;
    const bool counts = phase_ == Phase::Countdown || phase_ == Phase::Closing || (phase_ == Phase::Playing && wait_ <= 0);
    if (!counts) return;
    const float height = wall_.width / kVideoAspect;
    const float holdRadius = map_.size * height * 1.28f;  // forgiving tracking radius while holding
    const Orb* apOrb = autoMod_ == 1 ? nextOrb() : nullptr;
    game_.keepHolding(time_, [&](const Orb& o) {
        if (apOrb) return &o == apOrb;
        const Vec3 to = placeOf(o) - eye;
        const float along = dot(to, dir) / dot(dir, dir);
        const Vec3 miss = to - dir * along;
        return along > 0 && dot(miss, miss) <= holdRadius * holdRadius;
    }, dt);
}

// Each song gets a folder of its own, where other beatmaps of the same video can live too.
void RhythmStage::createSong(const std::filesystem::path& video) {
    std::filesystem::path home = folder_ / video.stem();
    std::error_code e;
    for (int n = 2; std::filesystem::exists(home, e); n++) home = folder_ / (video.stem().wstring() + L" " + std::to_wstring(n));
    Beatmap m;
    m.title = textOf(home.filename());
    m.video = video;
    const auto file = home / (home.filename().wstring() + kExtension);
    if (!saveBeatmap(file, m)) {
        notice_ = tr("The beatmap could not be saved in ") + textOf(folder_);
        return;
    }
    listSongs();
    edit(file, true);
}

void RhythmStage::copySong(const std::filesystem::path& file) {
    Beatmap m;
    if (!loadBeatmap(file, m, notice_)) return;
    std::error_code e;
    std::filesystem::path fresh;
    int n = 2;
    do fresh = file.parent_path() / (file.stem().wstring() + L" " + std::to_wstring(n++) + kExtension);
    while (std::filesystem::exists(fresh, e));
    m.title += " " + std::to_string(n - 1);
    if (!saveBeatmap(fresh, m)) notice_ = tr("The copy could not be saved");
    listSongs();
}

bool RhythmStage::ownsVideo(const Song& song) const {
    if (!song.hasVideo) return false;
    const auto inside = song.video.lexically_normal().lexically_relative(folder_.lexically_normal());
    return !inside.empty() && *inside.begin() != L".." && std::none_of(songs_.begin(), songs_.end(), [&](const Song& s) {
        std::error_code e;
        return s.file != song.file && (s.video == song.video || std::filesystem::equivalent(s.video, song.video, e));
    });
}

void RhythmStage::deleteSong() {
    notice_.clear();
    const bool withVideo = deletesVideo_ && ownsVideo(toDelete_);
    if (toDelete_.file == file_ || (withVideo && toDelete_.video == map_.video)) {
        // it is the one on the screen
        video_.close();
        phase_ = Phase::Empty;
        map_ = {};
        file_.clear();
    }
    if (!recycle(toDelete_.file)) notice_ = tr("The beatmap could not be deleted");
    else {
        if (withVideo && !recycle(toDelete_.video)) notice_ = tr("The video could not be deleted");
        std::error_code e;  // the folder of the song only goes away when nothing is left in it
        const auto home = toDelete_.file.parent_path();
        if (home != folder_) std::filesystem::remove(home, e);
    }
    listSongs();
}

void RhythmStage::edit(const std::filesystem::path& file, bool isNew) {
    if (!open(file)) return;
    if (video_.isOnlySound() && !isAudioOnlyPath(map_.video)) video_.open(map_.video);  // the editor needs video only for video files
    video_.pause();
    phase_ = Phase::Loading;
    editor_ = std::make_unique<RhythmEditor>(file_, map_, isNew, video_, picker_, window_);
}

void RhythmStage::closeEditor() {
    if (!editor_) return;
    editor_->finish();
    baseMap_ = map_ = editor_->map();
    editor_.reset();
    listSongs();
    begin(0);
}

bool RhythmStage::drawEditor(Renderer& renderer, MenuKit& kit, Settings& settings) {
    const RhythmEditor::Exit exit = editor_->draw(kit, settings, settings.editorVideo > 0 ? nullptr : space_.still(renderer.ctx()));
    if (exit == RhythmEditor::Exit::None) return false;
    const double from = editor_->time();
    closeEditor();
    if (exit == RhythmEditor::Exit::Menu) return false;
    if (exit == RhythmEditor::Exit::PlayFromHere) begin(from);
    return true;
}

void RhythmStage::drawBrowser(MenuKit& kit) {
    if (browser_.draw(kit)) listSongs();
}

void RhythmStage::drawOsuSettings(MenuKit& kit, Settings& settings, const std::function<void()>& drawKeyRow) {
    if (syncSkinSetting_) {
        settings.musicOsuSkin = float(skin_.current());
        syncSkinSetting_ = false;
    }
    if (kit.side(tr("IMPORT OSU! SKIN (.OSK)"), MenuKit::Look::Main)) picker_.open(window_, FilePicker::Kind::Osk);
    if (kit.side(tr("OPEN SKINS FOLDER"))) {
        std::error_code e;
        std::filesystem::create_directories(skin_.root(), e);
        if (!ui.unattended) ShellExecuteW(nullptr, L"open", skin_.root().c_str(), nullptr, nullptr, SW_SHOW);
    }
    if (kit.side(tr("RESET OSU! KEYS (Z / X)"))) {
        settings.musicOsuKey1 = float('Z');
        settings.musicOsuKey2 = float('X');
        settings.musicMouseShoot = 1;
    }
    kit.sideText(tr("Click a key box and press any key (e.g. Z / X or V / B). Esc cancels, right-click clears."));
    if (!notice_.empty()) kit.sideText(notice_);

    kit.beginList("osu_settings", MenuKit::kUnderSubtabs);
    kit.section(tr("OSU! CONTROLS"));
    if (drawKeyRow) drawKeyRow();
    kit.onOff(tr("Mouse Click to Shoot"), settings.musicMouseShoot, tr("Off: shoot only with your keyboard K1/K2 keys (like osu! F10)."));
    int rc = std::clamp(int(settings.musicRightClick), 0, 2);
    if (kit.dropdown(tr("Right Click"), rc, {tr("Off (No ADS / Classic Burst)"), tr("Shoot (K2 Alternate)"), tr("Normal (ADS / Alt-Fire)")},
        tr("Off by default so right-click never opens scope or shoots Classic right-click burst while playing osu!."))) {
        settings.musicRightClick = float(rc);
    }
    bool recoilOn = settings.musicNoRecoil <= 0;
    if (kit.onOff(tr("Weapon Recoil"), recoilOn, tr("Off by default: laser-accurate shots for fast osu! maps. On: normal VALORANT recoil.")))
        settings.musicNoRecoil = recoilOn ? 0.f : 1.f;

    kit.section(tr("OSU! MODS (DIFFICULTY & SPEED)"));
    int sp = std::clamp(int(settings.musicOsuSpeed), 0, 2);
    if (kit.dropdown(tr("Speed Mod (HT / DT)"), sp, {tr("HT - Half Time (0.75x Slower)"), tr("Normal (1.0x)"), tr("DT - Double Time (1.5x Faster)")},
        tr("Changes song & orb speed like osu! HT / DT mods. Restart song to apply."))) {
        settings.musicOsuSpeed = float(sp);
    }
    int dm = std::clamp(int(settings.musicOsuDiff), 0, 2);
    if (kit.dropdown(tr("Difficulty Mod (EZ / HR)"), dm, {tr("EZ - Easy (Bigger Orbs, Slower AR)"), tr("Normal"), tr("HR - Hard Rock (Smaller Orbs, Faster AR)")},
        tr("Scales orb size, approach speed and hit windows without modifying the beatmap file."))) {
        settings.musicOsuDiff = float(dm);
    }
    kit.onOff(tr("Hold Orbs"), settings.musicHoldOrbs, tr("On: hold fire/Z/X on golden hold orbs (works with every gun). Off: all orbs become clean 1-taps."));
    int am = std::clamp(int(settings.musicOsuAuto), 0, 2);
    if (kit.dropdown(tr("Auto / Assist Mod (AP / AT)"), am, {tr("Off (Normal Play)"), tr("Autopilot (AP - Auto Aim, You Click)"),
            tr("Auto / Showcase (AT - Perfect Aim + Timing)")},
        tr("Autopilot moves the crosshair smoothly onto each orb while you tap/click. Auto / Showcase plays the map perfectly for showcases."))) {
        settings.musicOsuAuto = float(am);
    }

    kit.section(tr("VISUALS & SKIN"));
    kit.onOff(tr("osu! Style Orbs"), settings.musicOsuStyle, tr("Combo-colored osu! circles, numbers, follow points and .osk skin sprites."));
    int skinIdx = std::clamp(int(settings.musicOsuSkin), 0, std::max(0, int(skin_.names().size()) - 1));
    if (kit.dropdown(tr("osu! Skin"), skinIdx, skin_.names(), tr("Import WhiteCat, mrekk or any .osk skin with IMPORT OSU! SKIN (.OSK)."))) {
        settings.musicOsuSkin = float(skinIdx);
        skin_.select(skinIdx);
    }
    kit.onOff(tr("Show Video / Background"), settings.musicVideo, tr("Shows the song's MP4 video or anime JPG background behind the orbs."));
    kit.slider(tr("Background Dim"), settings.musicDim, 0, 95, 0, tr("Lowers the video/background brightness from edge to edge, just like osu!."), nullptr, "%");
    kit.onOff(tr("Kill Banner on Each Perfect"), settings.musicBanner);

    kit.section(tr("AUDIO & TIMING"));
    kit.onOff(tr("Gunshot Sound"), settings.musicGunSound, tr("Off by default: mutes the loud VALORANT gunshot so only the music and osu! skin hitsounds play."));
    auto pct = [&](const char* label, float& v) {
        int p = int(std::lround(v * 100.f));
        if (kit.slider(label, p, 0, 100, nullptr, nullptr, "%")) v = p / 100.f;
    };
    pct(tr("Music Volume"), settings.musicVolume);
    pct(tr("Hit Sound Volume"), settings.hitVolume);
    kit.slider(tr("Timing Offset"), settings.musicOffset, -300, 300, 0, tr("Raise it if your perfect shots count as late."), nullptr, " ms");
    kit.endList();
}

bool RhythmStage::drawSongs(MenuKit& kit, Settings& settings) {
    if (syncSkinSetting_) {
        settings.musicOsuSkin = float(skin_.current());
        syncSkinSetting_ = false;
    }
    // files put in the folder by hand show up by themselves
    if (ImGui::GetTime() - listedAt_ > 2 && !ImGui::IsAnyItemActive()) listSongs();
    if (kit.side(tr("IMPORT OSU! MAP (.OSZ)"), MenuKit::Look::Main)) picker_.open(window_, FilePicker::Kind::Osz);
    if (kit.side(tr("NEW SONG FROM A VIDEO"))) picker_.open(window_, FilePicker::Kind::Video);
    if (kit.side(tr("OPEN THE FOLDER"))) {
        std::error_code e;
        std::filesystem::create_directories(folder_, e);
        if (!ui.unattended) ShellExecuteW(nullptr, L"open", folder_.c_str(), nullptr, nullptr, SW_SHOW);
    }
    if (filter_[0] != 0 && kit.side(tr("CLEAR SEARCH"))) filter_[0] = 0;
    if (!notice_.empty()) kit.sideText(notice_);
    std::filesystem::path toPlay, toEdit, toCopy;
    gRecent.load(folder_);

    // Build sorted + filtered index list (like osu! song select: Recently Played, Newly Installed, Difficulty, Title + Star filter)
    const int sortMode = std::clamp(int(settings.musicSongSort), 0, 4);
    const int starMode = std::clamp(int(settings.musicSongStars), 0, 3);
    std::vector<size_t> order;
    order.reserve(songs_.size());
    for (size_t i = 0; i < songs_.size(); i++) {
        const Song& s = songs_[i];
        if (starMode == 1 && (s.stars < 0.f || s.stars > 3.5f)) continue;
        if (starMode == 2 && (s.stars < 3.5f || s.stars > 5.5f)) continue;
        if (starMode == 3 && s.stars < 5.5f) continue;
        if (filter_[0] != 0) {
            const std::string where = textOf(s.file.lexically_relative(folder_));
            char starBuf[16]{};
            if (s.stars >= 0.f) std::snprintf(starBuf, sizeof starBuf, " %.1f*", s.stars);
            const std::string& tags = s.file.parent_path() != folder_ ? folderSearchTags(s.file.parent_path()) : std::string{};
            const std::string hay = lowerAscii(s.title + " " + where + starBuf) + tags;
            if (!matchesAllWords(hay, filter_)) continue;
        }
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](size_t ia, size_t ib) {
        const Song& a = songs_[ia];
        const Song& b = songs_[ib];
        if (sortMode == 0) {
            // Recently Played first (persisted in _recent.txt), then newly installed
            const size_t ra = gRecent.rankOf(folder_, a.file);
            const size_t rb = gRecent.rankOf(folder_, b.file);
            if (ra != rb) return ra > rb;
            if (a.changed != b.changed) return a.changed > b.changed;
        } else if (sortMode == 1) {
            if (a.changed != b.changed) return a.changed > b.changed;  // Newly Installed
        } else if (sortMode == 2) {
            const float sa = a.stars >= 0.f ? a.stars : 99.f;
            const float sb = b.stars >= 0.f ? b.stars : 99.f;
            if (std::abs(sa - sb) > 0.01f) return sa < sb;  // Easy -> Hard
        } else if (sortMode == 3) {
            const float sa = a.stars >= 0.f ? a.stars : -1.f;
            const float sb = b.stars >= 0.f ? b.stars : -1.f;
            if (std::abs(sa - sb) > 0.01f) return sa > sb;  // Hard -> Easy
        }
        return std::tie(a.title, a.file) < std::tie(b.title, b.file);
    });

    kit.sideText(std::to_string(order.size()) + " / " + std::to_string(songs_.size()) + tr(" installed maps shown."));

    kit.beginList("songs", MenuKit::kUnderSubtabs);
    kit.section(tr("SONGS"));
    kit.text(tr("Search My Maps"), filter_, sizeof filter_, "sao, chika, unravel, lisa, 4*...",
        tr("Instant search across your installed maps by title, artist, anime/source tags (e.g. sao) or stars."));
    int sSort = sortMode;
    if (kit.dropdown(tr("Sort By"), sSort, {tr("Recently Played"), tr("Newly Installed"), tr("Difficulty (Easy -> Hard)"),
            tr("Difficulty (Hard -> Easy)"), tr("Title (A - Z)")})) {
        settings.musicSongSort = float(sSort);
    }
    int sStars = starMode;
    if (kit.dropdown(tr("Filter Difficulty"), sStars, {tr("All Maps"), tr("Easy / Normal (1 - 3.5*)"),
            tr("Hard / Insane (3.5 - 5.5*)"), tr("Expert (5.5*+)")})) {
        settings.musicSongStars = float(sStars);
    }
    if (songs_.empty()) kit.note(tr("No songs yet. Download maps in GET OSU! MAPS, import an .osz, or add .beatmap files."));
    else if (order.empty()) kit.note(tr("No installed maps match your search or difficulty filter."));
    for (size_t idx : order) {
        const Song& s = songs_[idx];
        const std::string where = textOf(s.file.lexically_relative(folder_));
        ImGui::PushID(where.c_str());
        std::string detail;
        if (!s.error.empty()) detail = tr("cannot be read");
        else if (!s.hasVideo) detail = tr("video not found");
        else {
            if (s.stars >= 0.f) {
                char sb[24];
                std::snprintf(sb, sizeof sb, "%s%.1f*  |  ", s.starsExact ? "" : "~", s.stars);
                detail = sb;
            }
            detail += std::to_string(s.orbs) + tr(" orbs");
        }
        const unsigned off = !s.error.empty() ? 7 : !s.hasVideo ? 1 : 0;
        switch (kit.actions(s.title, detail, {tr("PLAY"), tr("EDIT"), tr("COPY"), tr("DELETE")}, off)) {
            case 0: toPlay = s.file; break;
            case 1: toEdit = s.file; break;
            case 2: toCopy = s.file; break;
            case 3:
                toDelete_ = s;
                deletesVideo_ = false;
                kit.ask("delete song");
        }
        ImGui::PopID();
    }
    kit.section(tr("QUICK OSU! OPTIONS"));
    int am = std::clamp(int(settings.musicOsuAuto), 0, 2);
    if (kit.dropdown(tr("Auto / Assist Mod"), am, {tr("Off (Normal)"), tr("Autopilot (AP - Auto Aim)"),
            tr("Auto / Showcase (AT - Perfect)")})) {
        settings.musicOsuAuto = float(am);
    }
    int sp = std::clamp(int(settings.musicOsuSpeed), 0, 2);
    if (kit.dropdown(tr("Speed Mod"), sp, {tr("HT (0.75x)"), tr("Normal (1.0x)"), tr("DT (1.5x)")})) settings.musicOsuSpeed = float(sp);
    int dm = std::clamp(int(settings.musicOsuDiff), 0, 2);
    if (kit.dropdown(tr("Difficulty Mod"), dm, {tr("EZ (Easy)"), tr("Normal"), tr("HR (Hard Rock)")})) settings.musicOsuDiff = float(dm);
    kit.onOff(tr("Show Video / Background"), settings.musicVideo, tr("Shows the song's MP4 video or anime JPG background behind the orbs."));
    kit.slider(tr("Background Dim"), settings.musicDim, 0, 95, 0, tr("Lowers the video/background brightness from edge to edge, just like osu!."), nullptr, "%");
    int skinIdx = std::clamp(int(settings.musicOsuSkin), 0, std::max(0, int(skin_.names().size()) - 1));
    if (kit.dropdown(tr("osu! Skin"), skinIdx, skin_.names(), tr("More options (Z/X keys, Recoil, Audio) in the OSU! SETTINGS tab above."))) {
        settings.musicOsuSkin = float(skinIdx);
        skin_.select(skinIdx);
    }
    kit.endList();
    const bool owns = !toDelete_.file.empty() && ownsVideo(toDelete_);
    if (kit.confirm("delete song", tr("DELETE SONG"), tr("Delete \"") + toDelete_.title + tr("\"? It goes to the Recycle Bin.") + (owns ? "" : tr(" The video file is kept.")), tr("DELETE"),
        owns ? tr("Delete its video in the beatmaps folder too") : nullptr, &deletesVideo_)) deleteSong();
    if (!toCopy.empty()) copySong(toCopy);
    if (!toEdit.empty()) edit(toEdit);
    if (toPlay.empty() || !open(toPlay)) return false;
    phase_ = Phase::Loading;
    begin(0);
    return true;
}

void RhythmStage::buildCanvas() {
    ImDrawList* dl = canvas_.get();
    dl->_ResetForNewFrame();
    dl->_SetPixelDensity(1);
    dl->PushTexture(ImGui::GetIO().Fonts->TexRef);
    dl->PushClipRect({0, 0}, {kW, kH});
    if (editor_) return;  // the editor covers the whole window
    const VideoArea area{{0, 0}, {kW, kH}};
    if (phase_ == Phase::Empty || phase_ == Phase::Ended) return;
    if (osuStyle_) {
        skin_.drawPlayfield(dl, area, map_, game_, time_, 0.f);
    } else {
        for (size_t i = 0; i < map_.orbs.size() && i < game_.states().size(); i++)
            drawPoints(dl, area, map_.orbs[i], game_.states()[i], time_);
    }
    std::erase_if(landed_, [&](const Landed& l) { return time_ - l.at > kLandedLast || time_ < l.at; });
    for (const Landed& l : landed_) {
        const int alpha = int(230 * (1 - (time_ - l.at) / kLandedLast));
        dl->AddCircleFilled(area.at(l.x, l.y), kH * .0045f, IM_COL32(255, 255, 255, alpha));
    }
}

void RhythmStage::renderCanvas(Renderer& renderer) {
    ImDrawData data;
    data.Valid = true;
    data.DisplaySize = {kW, kH};
    data.FramebufferScale = {1, 1};
    data.Textures = &ImGui::GetPlatformIO().Textures;
    canvas_->_PopUnusedDrawCmd();
    data.AddDrawList(canvas_.get());
    screen_.openCanvas(renderer.ctx());
    ImGui_ImplDX11_RenderDrawData(&data);
    screen_.closeCanvas(renderer.ctx());
}

std::vector<SpaceScene::Ball> RhythmStage::balls() const {
    std::vector<SpaceScene::Ball> all;
    if (phase_ == Phase::Empty || phase_ == Phase::Ended) return all;
    const double approach = map_.approach / 1000;
    for (size_t i = 0; i < map_.orbs.size() && i < game_.states().size() && all.size() < SpaceScene::kMaxBalls; i++) {
        const Orb& o = map_.orbs[i];
        const OrbState& s = game_.states()[i];
        const double appears = o.time - approach;
        if (time_ < appears) break;
        if (s.skipped) continue;
        SpaceScene::Ball b;
        b.center = placeOf(o);
        b.radius = map_.size * wall_.width / kVideoAspect;
        b.isHold = o.type == OrbType::Hold;
        b.opacity = float(std::clamp((time_ - appears) / std::min(kFadeIn, approach * .5), 0., 1.));
        if (s.result == Judgement::Miss) {
            // nobody broke it: fades away
            b.isMissed = true;
            b.opacity = float(1 - (time_ - s.doneAt) / kFadeOut);
            b.left = 0;
            if (b.opacity <= 0) continue;
        } else if (s.result != Judgement::None) {
            b.brokenFor = float(std::max(0., time_ - s.doneAt));
            if (b.brokenFor > SpaceScene::kBreakLasts) continue;
        } else if (s.holding()) {
            b.isHeld = true;
            b.isCovered = time_ <= s.coveredUntil;
            b.left = float(std::clamp(1 - (time_ - s.hitAt) / (o.hold / 1000), 0., 1.));
        } else if (time_ < o.time) b.ring = float((o.time - time_) / approach);
        all.push_back(b);
    }
    std::reverse(all.begin(), all.end());  // the next one to shoot stays on top
    return all;
}

void RhythmStage::draw(Renderer& renderer, const Camera& view, float exposure) {
    if (editor_) return;  // the editor covers the whole window
    const bool hasCanvas = !canvas_->VtxBuffer.empty();
    if (hasCanvas) renderCanvas(renderer);
    if (!renderer.targets()) return;
    const double now = ImGui::GetTime();
    space_.drawPlace(renderer, view, exposure, now, music_);
    if (showsVideo_ && phase_ != Phase::Empty) {
        if (video_.image()) {
            const ImVec2 cut = videoCut(video_);
            screen_.drawImage(renderer, view, exposure, video_.image(), cut.x, cut.y, bgDim_);
        } else if (bgImage_.valid()) {
            const float wide = bgImage_.aspect() / kVideoAspect;
            const float cx = wide > 1 ? (1 - 1 / wide) / 2 : 0;
            const float cy = wide < 1 ? (1 - wide) / 2 : 0;
            screen_.drawImage(renderer, view, exposure, bgImage_.view.Get(), cx, cy, bgDim_);
        }
    }
    if (!osuStyle_) space_.drawBalls(renderer, view, exposure, now, balls());
    if (hasCanvas) screen_.drawCanvas(renderer, view, exposure);
}

// Points with the accuracy beside them.
void RhythmStage::drawScore(ImVec2 center, float size) const {
    char accuracy[24];
    std::snprintf(accuracy, sizeof accuracy, "%.1f%%", game_.accuracy() * 100);
    hud::drawPair(center, size, std::to_string(game_.score), accuracy);
}

// The end of the song.
void RhythmStage::drawResults(float dpi) const {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float middle = screen.x / 2, top = std::max(screen.y * .5f - 240 * dpi, screen.y * .133f + 50 * dpi);
    drawScore({middle, top}, 84 * dpi);
    const auto count = [&](Judgement j) { return std::to_string(game_.count(j)); };
    hud::drawStats({middle, top + 100 * dpi}, {{std::to_string(game_.bestCombo), tr("Best combo"), hud::kRed},
        {count(Judgement::Perfect), tr("Perfect"), hud::kGold}, {count(Judgement::Ok), tr("Ok"), hud::kBlue},
        {count(Judgement::Miss), tr("Miss"), hud::kLilac}}, 44 * dpi, 130 * dpi, 17 * dpi);
    hud::draw(hud::Font::Text, {middle, top + 196 * dpi}, 17 * dpi, hud::kPale, tr("Reload key: play again     Esc: songs"));
}

RhythmStage::Standing RhythmStage::standing() const {
    const double end = map_.end > 0 ? map_.end : video_.duration();
    const bool counting = phase_ != Phase::Closing && phase_ != Phase::Loading && wait_ > 0;
    const double left = phase_ == Phase::Empty || phase_ == Phase::Ended ? 0 : counting ? wait_ : std::max(end - std::max(time_, map_.start), 0.);
    return {map_.title, left, game_.accuracy(),
        game_.score, game_.combo, game_.bestCombo, game_.count(Judgement::Perfect), game_.count(Judgement::Ok), game_.count(Judgement::Miss)};
}

// What only this mode says, below the top of the screen; the combo, while there is one, at the bottom.
void RhythmStage::drawHud(float dpi) {
    using hud::Font;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float middle = screen.x / 2;
    const ImVec2 under{middle, screen.y * .17f};
    if (ui.menuOpen) return;
    if (phase_ == Phase::Empty) return hud::draw(Font::Text, under, 22 * dpi, hud::kPale, tr("Press Esc and choose a song"));
    if (phase_ == Phase::Loading)
        hud::draw(Font::Text, under, 19 * dpi, hud::kPale, notice_.empty() ? tr("Loading...") : notice_.c_str());
    if (phase_ == Phase::Ended) return drawResults(dpi);
    if (autoMod_ > 0) {
        const char* badge = autoMod_ == 1 ? tr("MOD: AUTOPILOT (AP)") : tr("MOD: AUTO / SHOWCASE (AT)");
        const ImU32 bcol = autoMod_ == 1 ? hud::kBlue : hud::kGold;
        hud::draw(Font::Text, {middle, screen.y * .145f}, 16 * dpi, bcol, badge);
    }
    if (game_.combo != std::exchange(shownCombo_, game_.combo)) comboAt_ = ImGui::GetTime();
    if (game_.combo <= 0) return;
    const float jump = 1 + .28f * float(std::exp(-(ImGui::GetTime() - comboAt_) * 14));
    hud::draw(Font::Number, {middle, screen.y - 118 * dpi}, 84 * dpi * jump, hud::kRed, std::to_string(game_.combo).c_str());
}

void RhythmStage::openForTest(const std::filesystem::path& song, double from, bool edit, bool isNew) {
    forTest_ = {song, from, edit, isNew};
}

int RhythmStage::nextOrbIndex() const {
    for (size_t i = 0; i < map_.orbs.size() && i < game_.states().size(); i++)
        if (!game_.states()[i].skipped && game_.states()[i].result == Judgement::None) return int(i);
    return -1;
}

const Orb* RhythmStage::nextOrb() const {
    const int idx = nextOrbIndex();
    return idx >= 0 ? &map_.orbs[size_t(idx)] : nullptr;
}

bool RhythmStage::smoothAutoTarget(Vec3& point) const {
    const size_t n = std::min(map_.orbs.size(), game_.states().size());
    if (n == 0) return false;

    // Pure timeline-driven cursor path (independent of when the player clicks/misses!),
    // so Autopilot (AP) is 100% as silky-smooth as Showcase (AT) with zero stutter or snapping.
    int idx = -1;
    for (size_t i = 0; i < n; i++) {
        if (game_.states()[i].skipped) continue;
        if (map_.orbs[i].end() >= time_) {
            idx = int(i);
            break;
        }
    }
    if (idx < 0) {
        for (int i = int(n) - 1; i >= 0; i--) {
            if (!game_.states()[size_t(i)].skipped) {
                point = placeOf(map_.orbs[size_t(i)]);
                return true;
            }
        }
        return false;
    }

    const Orb& o = map_.orbs[size_t(idx)];
    const Vec3 p2 = placeOf(o);
    // During an active Hold orb's time window, stay smoothly centered on it until it ends.
    if (time_ >= o.time) {
        point = p2;
        return true;
    }

    auto findNeighbor = [&](int start, int step) -> int {
        for (int j = start; j >= 0 && j < int(n); j += step)
            if (!game_.states()[size_t(j)].skipped) return j;
        return -1;
    };

    const int prevIdx = findNeighbor(idx - 1, -1);
    const int prev2Idx = prevIdx >= 0 ? findNeighbor(prevIdx - 1, -1) : -1;
    const int nextIdx = findNeighbor(idx + 1, 1);

    Vec3 p1 = wall_.center;
    double t1 = o.time - 0.40;
    if (prevIdx >= 0) {
        const Orb& prev = map_.orbs[size_t(prevIdx)];
        p1 = placeOf(prev);
        t1 = prev.end();
    }

    const double t2 = o.time;
    const double gap = t2 - t1;
    if (gap <= 0.006) {
        point = p2;
        return true;
    }

    // Long break between phrases: rest briefly, then glide in with a subtle human-like wrist arc (smootherstep).
    if (gap > 0.38) {
        const double moveDur = 0.36;
        const double moveStart = (t2 - 0.012) - moveDur;
        const float u = float(std::clamp((time_ - moveStart) / moveDur, 0.0, 1.0));
        const float ease = u * u * u * (u * (u * 6.f - 15.f) + 10.f);
        const Vec3 delta = p2 - p1;
        const float arc = std::sin(ease * 3.14159265f) * 0.055f;
        const Vec3 perp{0.f, -delta.z * arc, delta.y * arc};
        point = p1 + delta * ease + perp;
        return true;
    }

    // Active jumps & streams: C1-continuous cubic Hermite / Catmull-Rom spline through consecutive orbs.
    const float u = float(std::clamp((time_ - t1) / gap, 0.0, 1.0));
    const float easeMix = float(std::clamp((gap - 0.16) / 0.22, 0.0, 1.0));
    const float uSmooth = u * u * (3.f - 2.f * u);
    const float st = u + (uSmooth - u) * easeMix;

    Vec3 m1 = (p2 - p1) * 0.25f;
    if (prev2Idx >= 0 && prevIdx >= 0) {
        const Orb& p0Orb = map_.orbs[size_t(prev2Idx)];
        const double prevGap = t1 - p0Orb.end();
        if (prevGap > 0.01 && prevGap < 0.36) {
            const float scale = 0.45f * float(std::min(1.0, gap / prevGap));
            m1 = (p2 - placeOf(p0Orb)) * scale;
        }
    }

    Vec3 m2 = (p2 - p1) * 0.20f;
    if (nextIdx >= 0) {
        const Orb& p3Orb = map_.orbs[size_t(nextIdx)];
        const double nextGap = p3Orb.time - o.end();
        if (nextGap > 0.01 && nextGap < 0.36) {
            const float scale = 0.45f * float(std::min(1.0, gap / nextGap));
            m2 = (placeOf(p3Orb) - p1) * scale;
        }
    }

    const float maxTan = std::max(1.f, std::sqrt(dot(p2 - p1, p2 - p1)) * 1.15f);
    auto clampVec = [&](Vec3 v) {
        const float nLen = std::sqrt(dot(v, v));
        return nLen > maxTan ? v * (maxTan / nLen) : v;
    };
    m1 = clampVec(m1);
    m2 = clampVec(m2);

    const float s2 = st * st, s3 = s2 * st;
    point = p1 * (2.f * s3 - 3.f * s2 + 1.f)
          + m1 * (s3 - 2.f * s2 + st)
          + p2 * (-2.f * s3 + 3.f * s2)
          + m2 * (s3 - s2);
    return true;
}

RhythmStage::AutoAction RhythmStage::autoPlayStep(int mode) {
    AutoAction act;
    if (mode <= 0) return act;
    const bool active = phase_ == Phase::Countdown || phase_ == Phase::Closing || (phase_ == Phase::Playing && wait_ <= 0);
    if (!active) return act;
    if (!smoothAutoTarget(act.target)) return act;
    act.aim = true;
    if (mode != 2) return act;  // Autopilot (AP): aim only, user clicks

    const bool canShoot = phase_ == Phase::Playing || phase_ == Phase::Closing || (phase_ == Phase::Countdown && wait_ <= 0.05);
    const int idx = nextOrbIndex();
    if (!canShoot || idx < 0) return act;
    const Orb& o = map_.orbs[size_t(idx)];
    const OrbState& s = game_.states()[size_t(idx)];
    if (s.holding()) {
        act.hold = true;
        act.target = placeOf(o);
    } else if (time_ >= o.time - 0.002) {
        if (lastAutoOrb_ != idx || (time_ - lastAutoShotAt_) > 0.12) {
            act.tap = true;
            act.target = placeOf(o);  // guarantee dead-center 1-bullet hit even if frame crossed o.time by a few ms
            lastAutoOrb_ = idx;
            lastAutoShotAt_ = time_;
        }
        if (o.type == OrbType::Hold) act.hold = true;
    }
    return act;
}

bool RhythmStage::nextTarget(Vec3& p) const {
    const Orb* o = nextOrb();
    if (!o) return false;
    p = placeOf(*o);
    return true;
}

bool RhythmStage::wantsShot() const {
    const Orb* o = nextOrb();
    return o && (phase_ == Phase::Playing || phase_ == Phase::Closing) && time_ >= o->time;
}

std::string RhythmStage::summary() const {
    char b[256];
    std::snprintf(b, sizeof b, "phase %d time %.3f video %.3f score %d combo %d perfect %d ok %d miss %d notice %s", int(phase_), time_,
        video_.time(), game_.score, game_.combo, game_.count(Judgement::Perfect), game_.count(Judgement::Ok),
        game_.count(Judgement::Miss), notice_.c_str());
    return b;
}
