// As much of XAudio2 as src/engine/audio/sound.cpp uses, over Core Audio: src/platform/mac/xaudio2.cpp does it.
#pragma once
#include <windows.h>
#include <unknwn.h>
#include <cstdint>
#include <deque>
#include <vector>

#pragma pack(push, 1)
struct WAVEFORMATEX {
    WORD wFormatTag, nChannels;
    DWORD nSamplesPerSec, nAvgBytesPerSec;
    WORD nBlockAlign, wBitsPerSample, cbSize;
};
#pragma pack(pop)
constexpr WORD WAVE_FORMAT_PCM = 1, WAVE_FORMAT_ADPCM = 2;
constexpr UINT32 XAUDIO2_END_OF_STREAM = 0x40, XAUDIO2_LOOP_INFINITE = 255, XAUDIO2_VOICE_NOSAMPLESPLAYED = 0x100;
constexpr DWORD COINIT_MULTITHREADED = 0;
inline HRESULT CoInitializeEx(void*, DWORD) { return S_OK; }
inline void CoUninitialize() {}

class IXAudio2;
class IXAudio2Voice;
struct XAUDIO2_SEND_DESCRIPTOR { UINT32 Flags; IXAudio2Voice* pOutputVoice; };
struct XAUDIO2_VOICE_SENDS { UINT32 SendCount; XAUDIO2_SEND_DESCRIPTOR* pSends; };
struct XAUDIO2_EFFECT_DESCRIPTOR { IUnknown* pEffect; BOOL InitialState; UINT32 OutputChannels; };
struct XAUDIO2_EFFECT_CHAIN { UINT32 EffectCount; XAUDIO2_EFFECT_DESCRIPTOR* pEffectDescriptors; };
struct XAUDIO2_BUFFER {  // in bytes the size, in samples of each channel the rest
    UINT32 Flags, AudioBytes;
    const BYTE* pAudioData;
    UINT32 PlayBegin, PlayLength, LoopBegin, LoopLength, LoopCount;
    void* pContext;
};
struct XAUDIO2_VOICE_STATE { void* pCurrentBufferContext; UINT32 BuffersQueued; UINT64 SamplesPlayed; };

// Everything is heard through the lock of the engine, so a voice that was destroyed is no longer being read.
class IXAudio2Voice {
public:
    void DestroyVoice();
    HRESULT SetVolume(float v);
    void GetVolume(float* v) const;
    HRESULT SetOutputMatrix(IXAudio2Voice* to, UINT32 from, UINT32 into, const float* m);
    HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN* c);
    HRESULT GetEffectParameters(UINT32 which, void* to, UINT32 size) const;
protected:
    friend class IXAudio2;
    virtual ~IXAudio2Voice();
    IXAudio2* engine_ = nullptr;
    IXAudio2Voice* to_ = nullptr;  // null: what the Mac plays
    float volume_ = 1, matrix_[4] = {1, 0, 0, 1};
    float was_[4]{};  // the gain of each way at the end of the last block: it goes to the new one without a click
    bool begun_ = false;
};

class IXAudio2SourceVoice : public IXAudio2Voice {
public:
    HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER* b);
    HRESULT Start();
    HRESULT SetFrequencyRatio(float r);
    void GetState(XAUDIO2_VOICE_STATE* s, UINT32 flags = 0) const;
private:
    friend class IXAudio2;
    struct Piece { const BYTE* data; int64_t count, begin; bool circles; };
    float sample(const Piece& p, int64_t n, int c);
    bool give(float* to, int frames);  // stereo; false: silent
    std::deque<Piece> pieces_;
    double at_ = 0;
    int channels_ = 1, rate_ = 48000;
    int packed_ = 0, each_ = 0;  // ADPCM: the bytes of a block and the samples in it; 0, plain samples of 16 bits
    struct Open { const BYTE* block = nullptr; short samples[256]; } open_[2];  // the last blocks that were unpacked
    float ratio_ = 1, most_ = 2;
    bool on_ = false;
};

class IXAudio2SubmixVoice : public IXAudio2Voice {
private:
    friend class IXAudio2;
    friend class IXAudio2Voice;
    UINT32 stage_ = 0;
    std::vector<float> mix_;
    bool limits_ = false, measures_ = false;
    float hold_ = 1, peak_[2]{};
};

class IXAudio2MasteringVoice : public IXAudio2Voice {};

class IXAudio2 {
public:
    IXAudio2();
    HRESULT open();
    ULONG AddRef();
    ULONG Release();
    HRESULT CreateMasteringVoice(IXAudio2MasteringVoice** v, UINT32 channels, UINT32 rate);
    HRESULT CreateSubmixVoice(IXAudio2SubmixVoice** v, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const XAUDIO2_VOICE_SENDS* to = nullptr);
    HRESULT CreateSourceVoice(IXAudio2SourceVoice** v, const WAVEFORMATEX* f, UINT32 flags, float mostRatio, void*, const XAUDIO2_VOICE_SENDS* to);
    struct Machine;
    void render(float* to, int frames);
    Machine* const m;
private:
    ~IXAudio2();
};
HRESULT XAudio2Create(IXAudio2** x);
