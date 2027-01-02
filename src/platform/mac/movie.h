// A video file, played by the Mac (AVFoundation). Apart from Direct3D, whose headers cannot be together with the ones of the Mac.
#pragma once
#include <functional>
#include <memory>
#include <string>

class MacMovie {
public:
    explicit MacMovie(const std::string& file);
    ~MacMovie();
    bool loaded() const;
    bool hasVideo() const;
    bool hasAudio() const;
    std::string error() const;  // empty: none
    void play();
    void pause();
    void seek(double seconds);
    void setRate(double rate);
    void setVolume(float volume);
    bool isPaused() const;
    bool isSeeking() const;
    bool hasEnded() const;
    double time() const;
    double duration() const;
    // The newest image, in BGRA; false: it is still the one given before.
    bool image(const std::function<void(const void* pixels, int width, int height, int line)>& take);
private:
    struct Data;
    std::unique_ptr<Data> d_;
};

// All the sound, piece by piece, as it is in the file. take: second where the piece starts, samples, how many of each channel, channels, rate
void readMacSound(const std::string& file, const std::function<void(double, const float*, size_t, size_t, unsigned)>& take);
// Asks for a video; done is called on the main thread, with nothing when it was closed without choosing.
void chooseMacVideo(std::function<void(std::string)> done);
