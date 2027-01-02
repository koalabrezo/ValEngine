// src/engine/video/video_player.cpp for the Mac: the same player, with the decoding of AVFoundation (movie.mm) in the place of Media Foundation.
#include "engine/video/video_player.h"
#include "platform/mac/movie.h"
#include <algorithm>
#include <cmath>
#include <d3d11.h>
#include <wrl/client.h>

namespace {
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
}

struct VideoPlayer::Data {
    P<ID3D11Device> device;
    std::unique_ptr<MacMovie> movie;
    P<ID3D11Texture2D> texture;
    P<ID3D11ShaderResourceView> view;
    int width = 0, height = 0;
    bool hasImage = false, onlySound = false, hasSound = false;
    std::filesystem::path file;
    double wanted = 0;  // last moment asked
    std::string error;

    bool createTexture(int w, int h) {
        view.Reset();
        texture.Reset();
        width = w;
        height = h;
        const CD3D11_TEXTURE2D_DESC t(DXGI_FORMAT_B8G8R8A8_UNORM, UINT(w), UINT(h), 1, 1, D3D11_BIND_SHADER_RESOURCE);
        return SUCCEEDED(device->CreateTexture2D(&t, nullptr, &texture)) && SUCCEEDED(device->CreateShaderResourceView(texture.Get(), nullptr, &view));
    }
};

VideoPlayer::VideoPlayer() : d_(std::make_unique<Data>()) {}
VideoPlayer::~VideoPlayer() { close(); }

bool VideoPlayer::init(ID3D11Device* device, std::string&) {
    d_->device = device;
    return true;
}

void VideoPlayer::open(const std::filesystem::path& file, bool onlySound) {
    close();
    d_->file = file;
    d_->onlySound = onlySound;
    std::error_code e;
    if (!std::filesystem::exists(file, e)) {
        d_->error = "Video file not found";
        return;
    }
    d_->movie = std::make_unique<MacMovie>(file.string());
}

void VideoPlayer::close() {
    d_->movie.reset();
    d_->view.Reset();
    d_->texture.Reset();
    d_->hasImage = d_->hasSound = d_->onlySound = false;
    d_->wanted = 0;
    d_->width = d_->height = 0;
    d_->error.clear();
}

void VideoPlayer::update(bool wantsImage) {
    if (!d_->movie) return;
    const std::string failed = d_->movie->error();
    const bool loaded = d_->movie->loaded();
    if (d_->onlySound) {
        // a silent video still counts the time by its image
        if (!failed.empty() || (loaded && !d_->movie->hasAudio())) {
            const double at = d_->wanted;
            open(std::filesystem::path(d_->file));
            seek(at);
        } else if (loaded) d_->hasSound = true;
        return;
    }
    if (!failed.empty()) d_->error = "The Mac cannot play this video (" + failed + ")";
    if (!d_->error.empty() || !loaded) return;
    if (!d_->movie->hasVideo()) {
        d_->error = "This file has no image";
        return;
    }
    if (d_->hasImage && !wantsImage) return;
    d_->movie->image([&](const void* pixels, int w, int h, int line) {
        if ((!d_->texture || w != d_->width || h != d_->height) && !d_->createTexture(w, h)) {
            d_->error = "The video image could not be created";
            return;
        }
        P<ID3D11DeviceContext> x;
        d_->device->GetImmediateContext(&x);
        x->UpdateSubresource(d_->texture.Get(), 0, nullptr, pixels, UINT(line), 0);
        d_->hasImage = true;
    });
}

void VideoPlayer::play() { if (d_->movie) d_->movie->play(); }
void VideoPlayer::pause() { if (d_->movie && !d_->movie->isPaused()) d_->movie->pause(); }
void VideoPlayer::seek(double seconds) {
    d_->wanted = std::max(0., seconds);
    if (d_->movie) d_->movie->seek(d_->wanted);
}
void VideoPlayer::setRate(double rate) { if (d_->movie) d_->movie->setRate(rate); }
void VideoPlayer::setVolume(float volume) { if (d_->movie) d_->movie->setVolume(std::clamp(volume, 0.f, 1.f)); }
bool VideoPlayer::isReady() const { return d_->hasImage || d_->hasSound; }
bool VideoPlayer::isOnlySound() const { return d_->onlySound; }
bool VideoPlayer::isPlaying() const { return d_->movie && !d_->movie->isPaused() && !d_->movie->hasEnded(); }
bool VideoPlayer::isSeeking() const { return d_->movie && d_->movie->isSeeking(); }
bool VideoPlayer::hasEnded() const { return d_->movie && d_->movie->hasEnded(); }
double VideoPlayer::time() const { return d_->movie ? d_->movie->time() : 0; }
double VideoPlayer::duration() const { return d_->movie ? d_->movie->duration() : 0; }
float VideoPlayer::aspect() const { return d_->height ? float(d_->width) / float(d_->height) : 16.f / 9; }
ID3D11ShaderResourceView* VideoPlayer::image() const { return d_->hasImage ? d_->view.Get() : nullptr; }
const std::string& VideoPlayer::error() const { return d_->error; }

std::vector<float> readAudioPeaks(const std::filesystem::path& file, int slicesPerSecond) {
    std::vector<float> peaks;
    readMacSound(file.string(), [&](double start, const float* s, size_t count, size_t channels, unsigned rate) {
        for (size_t i = 0; i < count * channels; i++) {
            const size_t k = size_t((start + double(i / channels) / rate) * slicesPerSecond);
            if (k >= peaks.size()) peaks.resize(k + 1);
            peaks[k] = std::max(peaks[k], std::min(1.f, std::fabs(s[i])));
        }
    });
    return peaks;
}

SoundTrack readSoundTrack(const std::filesystem::path& file) {
    SoundTrack t;
    readMacSound(file.string(), [&](double start, const float* s, size_t count, size_t channels, unsigned rate) {
        const size_t together = std::max(1u, (rate + 12000) / 24000);
        t.rate = int(rate / together);
        const size_t first = size_t(std::llround(start * rate));
        if (const size_t end = (first + count) / together + 1; end > t.middle.size()) {
            t.middle.resize(end);
            t.side.resize(end);
        }
        for (size_t i = 0; i < count; i++) {
            const float left = s[i * channels], right = channels > 1 ? s[i * channels + 1] : left;
            t.middle[(first + i) / together] += (left + right) / float(2 * together);
            t.side[(first + i) / together] += (left - right) / float(2 * together);
        }
    });
    return t;
}
