// Plays sounds with XAudio2: each event adds several voices, and each voice rolls a variation without repeating the last.
#pragma once
#include "engine/audio/direction.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct Variation {
    int channels = 1, rate = 48000;
    std::vector<short> pcm;
};

// A long sound, at a quarter of its size (MS ADPCM, Adpcm.cs).
struct PackedWave {
    static constexpr int kSamples = 128, kBytes = 70;  // of each block, and of each channel of it
    int channels = 1, rate = 32000;
    std::vector<unsigned char> data;
};

struct SoundVoice {
    float gain = 1, lag = 0, centMin = 0, centMax = 0;
    float quieter = 0, louder = 0;  // dB: how much the volume of each play varies
    float recovery = 0, crosses = 0;
    int times = 1;  /* the sound restarts by itself: how often, how much one lap crosses with the next and how many times (0: endless) */
    std::vector<Variation> variations;
    float enters = 0;  // seconds it takes to come in
    bool hrtf = false;  // the game sends it through its HRTF when it is on
    int last = -1;
};

struct SoundEvent {
    std::string name;
    std::vector<SoundVoice> voices;
    bool speech = false;  // somebody speaks: it has a volume of its own
    float goes = 0;  // seconds it takes to go when it is stopped; 0: an instant
    int most = 0;  // how many voices at once, and the oldest leaves; 0: any
};

// What the air and the walls take from a sound: two low passes and a high shelf. Hz and dB; from kClear up nothing is taken.
struct Muffle {
    static constexpr float kClear = 18000;
    float dull = kClear, low = kClear, high = kClear, gain = 0;
    bool clear() const { return dull >= kClear && low >= kClear && (high >= kClear || gain > -.1f); }
};
std::vector<short> muffled(const Variation& s, const Muffle& m);

class Sound {
public:
    Sound();
    ~Sound();
    bool init(std::string& error);
    // repeats: the sound's own repetition applies; the caller must stop it later
    void play(SoundEvent& e, float lag = 0, bool repeats = false, float gain = 1);
    // Changes what is already playing: how much of each voice of the event is heard, and its pitch.
    void shape(const SoundEvent& e, const std::vector<float>& gains, const std::vector<float>& cents, int which = 0);
    void playApart(SoundEvent& e, float volume);  // with a volume of its own: update() does not change it
    void stopLoops(const SoundEvent& e);  // only stops what loops; a sound that plays once finishes by itself
    // Sound at a point of the map: gain of each voice by distance, and the direction it comes from.
    void playDistant(SoundEvent& e, const std::vector<std::vector<float>>& curves, float dist, const Direction& toward, const Muffle& muffle = {});
    // One long enough for who hears it to walk meanwhile: call follow on every frame. from: seconds of it that are already gone.
    // which: of several of the same sound, each one in its place.
    void playFollowed(SoundEvent& e, const std::vector<std::vector<float>>& curves, float dist, const Direction& toward, float from = 0, int which = 0);
    void follow(const SoundEvent& e, const std::vector<std::vector<float>>& curves, float dist, const Direction& toward, int which = 0);
    void stop(const SoundEvent& e);  // the sound tied to an action that ended
    void stop(const SoundEvent& e, int which);
    void endLaps(const SoundEvent& e);  // what play repeats by itself; what is heard goes on
    // What sounds in a place, held by who started it: 0 when it could not start. from: 0 to 1, where in it. The wave must outlive it.
    int startWave(const PackedWave& w, bool around, float from, float ratio, float gain, float side);
    void placeWave(int id, float gain, float side);
    bool isWaveOver(int id) const;
    void endWave(int id);
    // The HRTF, for the voices of a sound with a place that have it in the game. If it cannot be made, they keep the normal panning.
    bool canHrtf() const;
    void hrtf(bool on);  // as often as one likes, as mono
    bool hasHrtf() const;  // it is on and working
    void listen(const Vec3& ear, float yaw, float pitch);  // once per frame: the head turns while they sound
    void volumes(float effects, float speech);  // from 0 to 1, of all but playApart: of who speaks, and of everything else
    void mono(bool on);  // half of each channel in both
    // Only for the tests: keeps what comes out, at full volume, and every play rolls the same. aloud: false, and nothing is heard.
    void record(float seconds, bool aloud);
    float recorded() const;  // seconds
    bool saveRecording(const std::filesystem::path& file);
    void update(float volume);  // of everything but playApart; call once per frame
    void muteAll();  // stops everything; call before releasing the sounds of a weapon or bot
    int sounding() const;
    float peak() const;  // highest level of the last mixed block, after the limiter
private:
    void voice(SoundVoice& v, float gain, const Direction& toward, const SoundEvent* owner = nullptr, float lag = 0, bool repeats = false,
        bool apart = false, const Muffle& muffle = {});
    struct Data;
    std::unique_ptr<Data> d_;
};
