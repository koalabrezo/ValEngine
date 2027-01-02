// XAudio2 for the Mac, as far as ValEngine uses it: voices that play pieces of 16 bits or packed ones, at their own pitch and volume, through two mixes, a
// limiter and a meter. Core Audio asks for the blocks on its own thread.
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>
#include "platform/mac/adpcm.h"
#include <AudioToolbox/AudioToolbox.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace {
    constexpr int kBlock = 480;  // 10 ms, as on Windows: what changes of volume takes one block to arrive
    constexpr double kRate = 48000;

    // An effect only says which one it is: the mix it is put in does the work.
    struct Effect : IUnknown {
        const bool limits;
        std::atomic<ULONG> users = 1;
        explicit Effect(bool l) : limits(l) {}
        virtual ~Effect() = default;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** to) override {
            *to = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return ++users; }
        ULONG STDMETHODCALLTYPE Release() override {
            const ULONG n = --users;
            if (!n) delete this;
            return n;
        }
    };
}

HRESULT CreateFX(const GUID&, IUnknown** to, const void*, UINT32) {
    *to = new Effect(true);
    return S_OK;
}
HRESULT XAudio2CreateVolumeMeter(IUnknown** to) {
    *to = new Effect(false);
    return S_OK;
}

struct IXAudio2::Machine {
    std::atomic<ULONG> users = 1;
    mutable std::mutex lock;
    AudioUnit unit = nullptr;
    std::vector<IXAudio2SourceVoice*> sources;
    std::vector<IXAudio2SubmixVoice*> mixes;  // in the order they are done
    float piece[kBlock * 2];

    static OSStatus asked(void* x, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* to) {
        static_cast<IXAudio2*>(x)->render(static_cast<float*>(to->mBuffers[0].mData), int(frames));
        return noErr;
    }
};

IXAudio2::IXAudio2() : m(new Machine) {}

HRESULT IXAudio2::open() {
    const AudioComponentDescription d{kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0};
    const AudioComponent c = AudioComponentFindNext(nullptr, &d);
    if (!c || AudioComponentInstanceNew(c, &m->unit)) return E_FAIL;
    AudioStreamBasicDescription f{};
    f.mSampleRate = kRate;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    f.mFramesPerPacket = 1;
    f.mChannelsPerFrame = 2;
    f.mBitsPerChannel = 32;
    f.mBytesPerFrame = f.mBytesPerPacket = 8;
    const AURenderCallbackStruct r{Machine::asked, this};
    if (AudioUnitSetProperty(m->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f)
        || AudioUnitSetProperty(m->unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &r, sizeof r)
        || AudioUnitInitialize(m->unit) || AudioOutputUnitStart(m->unit))
        return E_FAIL;
    return S_OK;
}

IXAudio2::~IXAudio2() {
    if (m->unit) {
        AudioOutputUnitStop(m->unit);
        AudioUnitUninitialize(m->unit);
        AudioComponentInstanceDispose(m->unit);
    }
    delete m;
}

ULONG IXAudio2::AddRef() { return ++m->users; }
ULONG IXAudio2::Release() {
    const ULONG n = --m->users;
    if (!n) delete this;
    return n;
}

HRESULT XAudio2Create(IXAudio2** x) {
    *x = new IXAudio2;
    return S_OK;
}

HRESULT IXAudio2::CreateMasteringVoice(IXAudio2MasteringVoice** v, UINT32, UINT32) {
    // as on Windows, this is where it is found out that there is nothing to play with
    *v = nullptr;
    if (FAILED(open())) return E_FAIL;
    *v = new IXAudio2MasteringVoice;
    (*v)->engine_ = this;
    return S_OK;
}

HRESULT IXAudio2::CreateSubmixVoice(IXAudio2SubmixVoice** v, UINT32, UINT32, UINT32, UINT32 stage, const XAUDIO2_VOICE_SENDS* to) {
    auto* s = *v = new IXAudio2SubmixVoice;
    s->engine_ = this;
    s->stage_ = stage;
    s->to_ = to && to->SendCount ? to->pSends[0].pOutputVoice : nullptr;
    s->mix_.resize(kBlock * 2);
    const std::lock_guard l(m->lock);
    m->mixes.insert(std::upper_bound(m->mixes.begin(), m->mixes.end(), s, [](auto* a, auto* b) { return a->stage_ < b->stage_; }), s);
    return S_OK;
}

HRESULT IXAudio2::CreateSourceVoice(IXAudio2SourceVoice** v, const WAVEFORMATEX* f, UINT32, float most, void*, const XAUDIO2_VOICE_SENDS* to) {
    *v = nullptr;
    if (f->nChannels < 1 || f->nChannels > 2 || !f->nSamplesPerSec) return E_INVALIDARG;
    const bool isPacked = f->wFormatTag == WAVE_FORMAT_ADPCM;
    // what the block of a packed sound carries: seven bytes of each channel to begin with, which already have two samples, and then two in each byte
    const int each = isPacked ? (f->nBlockAlign - 7 * f->nChannels) * 2 / f->nChannels + 2 : 0;
    if (isPacked ? f->wBitsPerSample != 4 || each < 2 || each > adpcm::kMostSamples : f->wFormatTag != WAVE_FORMAT_PCM || f->wBitsPerSample != 16)
        return E_INVALIDARG;
    auto* s = *v = new IXAudio2SourceVoice;
    s->engine_ = this;
    s->to_ = to && to->SendCount ? to->pSends[0].pOutputVoice : nullptr;
    s->channels_ = f->nChannels;
    s->rate_ = int(f->nSamplesPerSec);
    s->most_ = most;
    if (isPacked) s->packed_ = f->nBlockAlign, s->each_ = each;
    if (s->channels_ == 1) s->matrix_[1] = 1, s->matrix_[2] = s->matrix_[3] = 0;  // the one channel whole on both sides
    const std::lock_guard l(m->lock);
    m->sources.push_back(s);
    return S_OK;
}

IXAudio2Voice::~IXAudio2Voice() = default;

void IXAudio2Voice::DestroyVoice() {
    {
        const std::lock_guard l(engine_->m->lock);
        std::erase(engine_->m->sources, static_cast<IXAudio2Voice*>(this));
        std::erase(engine_->m->mixes, static_cast<IXAudio2Voice*>(this));
    }
    delete this;
}

HRESULT IXAudio2Voice::SetVolume(float v) {
    const std::lock_guard l(engine_->m->lock);
    volume_ = v;
    return S_OK;
}

void IXAudio2Voice::GetVolume(float* v) const { *v = volume_; }

HRESULT IXAudio2Voice::SetOutputMatrix(IXAudio2Voice* to, UINT32 from, UINT32 into, const float* x) {
    if (to != to_ || into != 2 || from < 1 || from > 2) return E_INVALIDARG;
    const std::lock_guard l(engine_->m->lock);
    // kept by what comes in: to the left and to the right of the first channel, and of the second
    if (from == 1) matrix_[0] = x[0], matrix_[1] = x[1];
    else matrix_[0] = x[0], matrix_[1] = x[2], matrix_[2] = x[1], matrix_[3] = x[3];
    return S_OK;
}

HRESULT IXAudio2Voice::SetEffectChain(const XAUDIO2_EFFECT_CHAIN* c) {
    auto* s = dynamic_cast<IXAudio2SubmixVoice*>(this);
    if (!s) return E_INVALIDARG;
    const std::lock_guard l(engine_->m->lock);
    for (UINT32 i = 0; i < c->EffectCount; i++)
        (static_cast<Effect*>(c->pEffectDescriptors[i].pEffect)->limits ? s->limits_ : s->measures_) = true;
    return S_OK;
}

HRESULT IXAudio2Voice::GetEffectParameters(UINT32, void* to, UINT32 size) const {
    auto* s = dynamic_cast<const IXAudio2SubmixVoice*>(this);
    if (!s || !s->measures_ || size != sizeof(XAUDIO2FX_VOLUMEMETER_LEVELS)) return E_INVALIDARG;
    const std::lock_guard l(engine_->m->lock);
    std::copy_n(s->peak_, 2, static_cast<XAUDIO2FX_VOLUMEMETER_LEVELS*>(to)->pPeakLevels);
    return S_OK;
}

HRESULT IXAudio2SourceVoice::SubmitSourceBuffer(const XAUDIO2_BUFFER* b) {
    const int64_t count = packed_ ? int64_t(b->AudioBytes) / packed_ * each_ : b->AudioBytes / 2 / channels_;
    if (!count || b->PlayBegin >= count) return E_INVALIDARG;
    const std::lock_guard l(engine_->m->lock);
    if (pieces_.empty()) at_ = b->PlayBegin;
    pieces_.push_back({b->pAudioData, count, b->PlayBegin, b->LoopCount == XAUDIO2_LOOP_INFINITE});
    return S_OK;
}

HRESULT IXAudio2SourceVoice::Start() {
    const std::lock_guard l(engine_->m->lock);
    on_ = true;
    return S_OK;
}

HRESULT IXAudio2SourceVoice::SetFrequencyRatio(float r) {
    const std::lock_guard l(engine_->m->lock);
    ratio_ = std::clamp(r, 1 / 1024.f, most_);
    return S_OK;
}

void IXAudio2SourceVoice::GetState(XAUDIO2_VOICE_STATE* s, UINT32) const {
    const std::lock_guard l(engine_->m->lock);
    *s = {nullptr, UINT32(pieces_.size()), 0};
}

float IXAudio2SourceVoice::sample(const Piece& p, int64_t n, int c) {
    if (!packed_) return float(reinterpret_cast<const short*>(p.data)[n * channels_ + c]) / 32768;
    const int64_t k = n / each_;
    Open& o = open_[k & 1];  // the curve looks at both sides of the edge between two
    if (const BYTE* block = p.data + k * packed_; o.block != block) adpcm::unpack(o.block = block, channels_, each_, o.samples);
    return float(o.samples[n % each_ * channels_ + c]) / 32768;
}

bool IXAudio2SourceVoice::give(float* to, int frames) {
    std::fill_n(to, frames * 2, 0.f);
    if (!on_ || pieces_.empty()) return false;
    const double step = double(rate_) * ratio_ / kRate;
    for (int i = 0; i < frames; i++, at_ += step) {
        while (at_ >= double(pieces_.front().count)) {
            Piece& p = pieces_.front();
            at_ -= double(p.count);
            if (p.circles) continue;
            pieces_.pop_front();
            if (pieces_.empty()) return true;
            at_ += double(pieces_.front().begin);
        }
        const Piece& p = pieces_.front();
        const int64_t k = int64_t(at_);
        const float t = float(at_ - double(k));
        const auto near = [&](int64_t n, int c) {
            if (p.circles) n = (n + p.count) % p.count;
            else n = std::clamp<int64_t>(n, 0, p.count - 1);
            return sample(p, n, c);
        };
        for (int c = 0; c < channels_; c++) {
            if (t == 0) {
                to[i * 2 + c] = near(k, c);
                continue;
            }
            // a curve through the four samples around the moment
            const float a = near(k - 1, c), b = near(k, c), d = near(k + 1, c), e = near(k + 2, c);
            to[i * 2 + c] = b + t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a))) / 2;
        }
    }
    return true;
}

void IXAudio2::render(float* to, int frames) {
    std::fill_n(to, frames * 2, 0.f);
    const std::lock_guard l(m->lock);
    for (int done = 0; done < frames; done += kBlock, to += kBlock * 2) {
        const int n = std::min(kBlock, frames - done);
        for (auto* s : m->mixes) std::fill(s->mix_.begin(), s->mix_.end(), 0.f);
        // what the voice gives, into the one it goes to
        const auto pour = [&](IXAudio2Voice& v, const float* from) {
            auto* mix = dynamic_cast<IXAudio2SubmixVoice*>(v.to_);
            float* out = mix ? mix->mix_.data() : to;
            float g[4], d[4];
            for (int k = 0; k < 4; k++) {
                g[k] = v.volume_ * v.matrix_[k];
                if (!v.begun_) v.was_[k] = g[k];
                d[k] = (g[k] - v.was_[k]) / float(n);
            }
            v.begun_ = true;
            for (int i = 0; i < n; i++)
                for (int k = 0; k < 4; k++) out[i * 2 + (k & 1)] += from[i * 2 + (k >> 1)] * (v.was_[k] + d[k] * float(i + 1));
            std::copy_n(g, 4, v.was_);
        };
        for (auto* s : m->sources)
            if (s->give(m->piece, n)) pour(*s, m->piece);
        for (auto* s : m->mixes) {
            float* x = s->mix_.data();
            // The one of Microsoft is not public: this one only keeps the peaks under the maximum, at once, and lets go in about 60 ms.
            if (s->limits_)
                for (int i = 0; i < n; i++) {
                    const float loud = std::max(std::fabs(x[i * 2]), std::fabs(x[i * 2 + 1]));
                    s->hold_ = std::min(1 - (1 - s->hold_) * .99965f, loud > 1 ? 1 / loud : 1);
                    x[i * 2] *= s->hold_;
                    x[i * 2 + 1] *= s->hold_;
                }
            if (s->measures_) {
                s->peak_[0] = s->peak_[1] = 0;
                for (int i = 0; i < n * 2; i++) s->peak_[i & 1] = std::max(s->peak_[i & 1], std::fabs(x[i]));
            }
            pour(*s, x);
        }
    }
}
