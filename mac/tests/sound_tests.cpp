// The sound of the Mac (src/platform/mac/xaudio2.cpp), block by block and without playing anything; and then ValEngine's own Sound over it, at volume 0.
#include "engine/audio/sound.h"
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

static int bad = 0;
static void check(bool ok, const char* what, double got = 0) {
    std::printf("%s %s (%g)\n", ok ? "ok" : "FAIL", what, got);
    bad += !ok;
}

int main() {
    IXAudio2* x;
    XAudio2Create(&x);
    std::vector<short> tone(4800), steady(48000, 16384);
    for (size_t i = 0; i < tone.size(); i++) tone[i] = short(std::lround(10000 * std::sin(6.283185307 * 1000 * double(i) / 48000)));
    const WAVEFORMATEX mono{WAVE_FORMAT_PCM, 1, 48000, 96000, 2, 16, 0};
    std::vector<float> out(9600 * 2);
    const auto play = [&](const std::vector<short>& s, UINT32 begin, UINT32 loops, float ratio, float volume, const float* m, UINT32 silence = 0) {
        static const std::vector<short> quiet(48000);
        IXAudio2SourceVoice* v;
        x->CreateSourceVoice(&v, &mono, 0, 2, nullptr, nullptr);
        if (silence) {
            XAUDIO2_BUFFER z{};
            z.AudioBytes = silence * 2;
            z.pAudioData = reinterpret_cast<const BYTE*>(quiet.data());
            v->SubmitSourceBuffer(&z);
        }
        XAUDIO2_BUFFER b{};
        b.AudioBytes = UINT32(s.size() * 2);
        b.pAudioData = reinterpret_cast<const BYTE*>(s.data());
        b.PlayBegin = begin;
        b.LoopCount = loops;
        v->SubmitSourceBuffer(&b);
        v->SetVolume(volume);
        v->SetFrequencyRatio(ratio);
        if (m) v->SetOutputMatrix(nullptr, 1, 2, m);
        v->Start();
        return v;
    };
    // packed by hand: the block begins with two samples and the rest stays on the same line (512, -256), and the second block is louder
    for (const int channels : {1, 2}) {
        std::vector<BYTE> packed;
        for (const int base : {1000, 8000}) {
            for (int c = 0; c < channels; c++) packed.push_back(1);
            for (const int v : {16, base + 10, base})
                for (int c = 0; c < channels; c++) packed.push_back(BYTE(v + c * 100)), packed.push_back(BYTE((v + c * 100) >> 8));
            packed.resize(packed.size() + size_t(63 * channels));
        }
        const WAVEFORMATEX tight{WAVE_FORMAT_ADPCM, WORD(channels), 48000, 0, WORD(70 * channels), 4, 32};
        IXAudio2SourceVoice* q = nullptr;
        check(SUCCEEDED(x->CreateSourceVoice(&q, &tight, 0, 2, nullptr, nullptr)), "a packed sound has a voice", channels);
        XAUDIO2_BUFFER b{};
        b.AudioBytes = UINT32(packed.size());
        b.pAudioData = packed.data();
        q->SubmitSourceBuffer(&b);
        q->Start();
        x->render(out.data(), 480);
        double off = 0;
        for (int i = 0; i < 256; i++)
            for (int c = 0; c < 2; c++)
                off = std::max(off, std::fabs(out[size_t(i * 2 + c)] * 32768. - ((i < 128 ? 1000 : 8000) + i % 128 * 10 + (channels > 1 ? c * 100 : 0))));
        check(off < .01 && out[256 * 2] == 0, "a packed sound is unpacked block by block, and ends", off);
        q->DestroyVoice();
    }
    const auto at = [&](int i, int c = 0) { return double(out[size_t(i * 2 + c)]); };
    XAUDIO2_VOICE_STATE st;

    auto* v = play(tone, 0, 0, 1, 1, nullptr);
    x->render(out.data(), 9600);
    double worst = 0;
    for (int i = 0; i < 4800; i++) worst = std::max({worst, std::fabs(at(i) - tone[size_t(i)] / 32768.), std::fabs(at(i, 1) - tone[size_t(i)] / 32768.)});
    check(worst < 1e-6, "a sound comes out as it is, on both sides", worst);
    v->GetState(&st);
    check(at(4800) == 0 && at(9599) == 0 && !st.BuffersQueued, "it ends and says so", st.BuffersQueued);
    v->DestroyVoice();

    v = play(tone, 0, 0, 1, 1, nullptr, 1234);
    x->render(out.data(), 9600);
    check(at(1234) == 0 && at(1235) > 0 && at(1233) == 0 && std::fabs(at(1234 + 12) - 10000 / 32768.) < 1e-5, "the delay is exact to the sample", at(1246));
    v->DestroyVoice();

    v = play(tone, 12, 0, 1, 1, nullptr);
    x->render(out.data(), 480);
    check(std::fabs(at(0) - 10000 / 32768.) < 1e-5, "what is already gone is skipped", at(0));
    v->DestroyVoice();

    v = play(tone, 0, XAUDIO2_LOOP_INFINITE, 1, 1, nullptr);
    x->render(out.data(), 9600);
    worst = 0;
    for (int i = 0; i < 9600; i++) worst = std::max(worst, std::fabs(at(i) - tone[size_t(i % 4800)] / 32768.));
    check(worst < 1e-6, "a loop has no gap", worst);
    v->DestroyVoice();

    v = play(tone, 0, 0, 1.5f, 1, nullptr);
    x->render(out.data(), 9600);
    worst = 0;
    for (int i = 2; i < 3100; i++) worst = std::max(worst, std::fabs(at(i) - 10000 / 32768. * std::sin(6.283185307 * 1500 * i / 48000)));
    check(worst < .002 && at(3300) == 0, "pitch", worst);
    v->DestroyVoice();

    const float left[2] = {1.2f, .3f};
    v = play(steady, 0, 0, 1, .5f, left);
    x->render(out.data(), 480);
    check(std::fabs(at(100) - .3) < 1e-5 && std::fabs(at(100, 1) - .075) < 1e-5, "volume and side", at(100));
    v->SetVolume(0);
    x->render(out.data(), 960);
    worst = 0;
    for (int i = 1; i < 960; i++) worst = std::max(worst, std::fabs(at(i) - at(i - 1)));
    check(worst < .001 && std::fabs(at(500)) < 1e-6, "a change of volume does not click", worst);
    v->DestroyVoice();

    IXAudio2SubmixVoice *level, *blend;
    x->CreateSubmixVoice(&level, 2, 48000, 0, 1);
    XAUDIO2_SEND_DESCRIPTOR d{0, level};
    const XAUDIO2_VOICE_SENDS sends{1, &d};
    x->CreateSubmixVoice(&blend, 2, 48000, 0, 0, &sends);
    IUnknown *lim, *med;
    CreateFX(__uuidof(FXMasteringLimiter), &lim, nullptr, 0);
    XAudio2CreateVolumeMeter(&med);
    XAUDIO2_EFFECT_DESCRIPTOR e[2] = {{lim, TRUE, 2}, {med, TRUE, 2}};
    const XAUDIO2_EFFECT_CHAIN c{2, e};
    blend->SetEffectChain(&c);
    lim->Release();
    med->Release();
    level->SetVolume(.25f);
    XAUDIO2_SEND_DESCRIPTOR toBlend{0, blend};
    const XAUDIO2_VOICE_SENDS in{1, &toBlend};
    IXAudio2SourceVoice* many[6];
    for (auto*& q : many) {
        x->CreateSourceVoice(&q, &mono, 0, 2, nullptr, &in);
        XAUDIO2_BUFFER b{};
        b.AudioBytes = UINT32(steady.size() * 2);
        b.pAudioData = reinterpret_cast<const BYTE*>(steady.data());
        q->SubmitSourceBuffer(&b);
        q->Start();
    }
    x->render(out.data(), 960);
    float p[2], r[2];
    XAUDIO2FX_VOLUMEMETER_LEVELS l{p, r, 2};
    blend->GetEffectParameters(1, &l, sizeof l);
    check(std::fabs(at(900) - .25) < .001 && std::fabs(p[0] - 1) < .001, "six loud sounds stay under the maximum, and the volume comes after", at(900));
    for (auto* q : many) q->DestroyVoice();
    blend->DestroyVoice();
    level->DestroyVoice();
    x->Release();

    Sound s;
    std::string error;
    if (!s.init(error)) {
        std::printf("skipped: %s\n", error.c_str());
        return bad != 0;
    }
    SoundEvent shot;
    shot.voices.resize(1);
    shot.voices[0].variations.push_back({1, 48000, tone});
    const auto wait = [&](int ms) {
        for (int i = 0; i < ms / 5; i++) {
            s.update(0);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    s.play(shot);
    wait(60);
    check(s.sounding() == 1 && std::fabs(s.peak() - 10000 / 32768.) < .01, "ValEngine's Sound plays through the Mac", s.peak());
    wait(200);
    check(s.sounding() == 0, "and lets go of what ended", s.sounding());
    SoundEvent loop = shot;
    loop.voices[0].recovery = .1f;
    loop.voices[0].times = 0;
    s.play(loop, 0, true);
    wait(300);
    check(s.sounding() == 1 && s.peak() > .25f, "a loop goes on", s.peak());
    s.stopLoops(loop);
    wait(300);
    check(s.sounding() == 0, "until it is stopped", s.sounding());
    return bad != 0;
}
