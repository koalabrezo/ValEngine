#include "platform/mac/movie.h"
#import <AVFoundation/AVFoundation.h>
#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <algorithm>
#include <cmath>
#include <vector>

struct MacMovie::Data {
    AVPlayer* player;
    AVPlayerItem* item;
    AVPlayerItemVideoOutput* out;
    id watcher;
    double rate = 1, wanted = 0;
    bool paused = true;
    std::shared_ptr<int> seeks = std::make_shared<int>(0);  // how many have not arrived
    std::shared_ptr<bool> ended = std::make_shared<bool>(false);
};

MacMovie::MacMovie(const std::string& file) : d_(std::make_unique<Data>()) {
    AVURLAsset* asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(file.c_str())] options:@{AVURLAssetPreferPreciseDurationAndTimingKey: @YES}];
    d_->item = [AVPlayerItem playerItemWithAsset:asset automaticallyLoadedAssetKeys:@[@"tracks", @"duration"]];
    d_->item.audioTimePitchAlgorithm = AVAudioTimePitchAlgorithmSpectral;  // slower or faster, in the same tone
    d_->out = [[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)}];
    [d_->item addOutput:d_->out];
    d_->player = [AVPlayer playerWithPlayerItem:d_->item];
    d_->player.actionAtItemEnd = AVPlayerActionAtItemEndPause;
    d_->player.automaticallyWaitsToMinimizeStalling = NO;
    d_->watcher = [NSNotificationCenter.defaultCenter addObserverForName:AVPlayerItemDidPlayToEndTimeNotification object:d_->item
        queue:NSOperationQueue.mainQueue usingBlock:[ended = d_->ended](NSNotification*) { *ended = true; }];
}

MacMovie::~MacMovie() {
    [NSNotificationCenter.defaultCenter removeObserver:d_->watcher];
    [d_->player pause];
    [d_->player replaceCurrentItemWithPlayerItem:nil];
}

bool MacMovie::loaded() const { return d_->item.status == AVPlayerItemStatusReadyToPlay; }

static bool has(AVPlayerItem* item, AVMediaType kind) {
    for (AVPlayerItemTrack* t in item.tracks)
        if ([t.assetTrack.mediaType isEqualToString:kind]) return true;
    return false;
}
bool MacMovie::hasVideo() const { return has(d_->item, AVMediaTypeVideo); }
bool MacMovie::hasAudio() const { return has(d_->item, AVMediaTypeAudio); }

std::string MacMovie::error() const {
    if (d_->item.status != AVPlayerItemStatusFailed) return {};
    NSString* why = d_->item.error.localizedDescription;
    return why.length ? why.UTF8String : "unknown";
}

void MacMovie::play() {
    if (hasEnded()) seek(0);  // as on Windows, it starts again
    d_->paused = false;
    d_->player.rate = float(d_->rate);
}

void MacMovie::pause() {
    d_->paused = true;
    [d_->player pause];
}

void MacMovie::seek(double seconds) {
    d_->wanted = std::max(0., seconds);
    if (const double all = duration(); all > 0) d_->wanted = std::min(d_->wanted, all);
    *d_->ended = false;
    ++*d_->seeks;
    const CMTime exact = CMTimeMakeWithSeconds(d_->wanted, 90000);
    [d_->player seekToTime:exact toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero
        completionHandler:[seeks = d_->seeks](BOOL) { dispatch_async(dispatch_get_main_queue(), ^{ --*seeks; }); }];
    if (!d_->paused) d_->player.rate = float(d_->rate);
}

void MacMovie::setRate(double rate) {
    d_->rate = rate;
    if (!d_->paused && !hasEnded()) d_->player.rate = float(rate);
}

void MacMovie::setVolume(float volume) { d_->player.volume = volume; }
bool MacMovie::isPaused() const { return d_->paused; }
bool MacMovie::isSeeking() const { return *d_->seeks > 0; }
bool MacMovie::hasEnded() const { return *d_->ended; }

double MacMovie::time() const {
    if (isSeeking()) return d_->wanted;
    const double t = CMTimeGetSeconds(d_->player.currentTime);
    return std::isfinite(t) ? std::max(0., t) : 0;
}

double MacMovie::duration() const {
    const double t = CMTimeGetSeconds(d_->item.duration);
    return std::isfinite(t) ? t : 0;
}

bool MacMovie::image(const std::function<void(const void*, int, int, int)>& take) {
    const CMTime at = d_->paused ? d_->player.currentTime : [d_->out itemTimeForHostTime:CACurrentMediaTime()];
    if (![d_->out hasNewPixelBufferForItemTime:at]) return false;
    CVPixelBufferRef b = [d_->out copyPixelBufferForItemTime:at itemTimeForDisplay:nullptr];
    if (!b) return false;
    CVPixelBufferLockBaseAddress(b, kCVPixelBufferLock_ReadOnly);
    take(CVPixelBufferGetBaseAddress(b), int(CVPixelBufferGetWidth(b)), int(CVPixelBufferGetHeight(b)), int(CVPixelBufferGetBytesPerRow(b)));
    CVPixelBufferUnlockBaseAddress(b, kCVPixelBufferLock_ReadOnly);
    CVPixelBufferRelease(b);
    return true;
}

void readMacSound(const std::string& file, const std::function<void(double, const float*, size_t, size_t, unsigned)>& take) {
    @autoreleasepool {
        AVURLAsset* asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(file.c_str())] options:@{AVURLAssetPreferPreciseDurationAndTimingKey: @YES}];
        __block NSArray<AVAssetTrack*>* tracks = nil;
        dispatch_semaphore_t ready = dispatch_semaphore_create(0);
        [asset loadTracksWithMediaType:AVMediaTypeAudio completionHandler:^(NSArray<AVAssetTrack*>* l, NSError*) {
            tracks = l;
            dispatch_semaphore_signal(ready);
        }];
        dispatch_semaphore_wait(ready, DISPATCH_TIME_FOREVER);
        if (!tracks.count) return;
        AVAssetReader* reader = [AVAssetReader assetReaderWithAsset:asset error:nil];
        AVAssetReaderTrackOutput* out = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:tracks[0] outputSettings:@{AVFormatIDKey: @(kAudioFormatLinearPCM),
            AVLinearPCMBitDepthKey: @32, AVLinearPCMIsFloatKey: @YES, AVLinearPCMIsNonInterleaved: @NO, AVLinearPCMIsBigEndianKey: @NO}];
        if (!reader || ![reader canAddOutput:out]) return;
        [reader addOutput:out];
        if (![reader startReading]) return;
        std::vector<float> samples;
        while (CMSampleBufferRef s = [out copyNextSampleBuffer]) {
            const AudioStreamBasicDescription* f = CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(s));
            CMBlockBufferRef b = CMSampleBufferGetDataBuffer(s);
            if (f && b && f->mChannelsPerFrame && f->mSampleRate > 0) {
                const size_t size = CMBlockBufferGetDataLength(b);
                samples.resize(size / 4);
                if (!CMBlockBufferCopyDataBytes(b, 0, samples.size() * 4, samples.data())) {
                    const double at = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(s));
                    take(std::isfinite(at) ? std::max(0., at) : 0, samples.data(), samples.size() / f->mChannelsPerFrame, f->mChannelsPerFrame, unsigned(f->mSampleRate));
                }
            }
            CFRelease(s);
        }
    }
}

void chooseMacVideo(std::function<void(std::string)> done) {
    NSOpenPanel* p = [NSOpenPanel openPanel];
    p.message = @"Choose the video of the song";
    p.allowedContentTypes = @[UTTypeMovie, UTTypeVideo, UTTypeAudiovisualContent];
    [p beginWithCompletionHandler:^(NSModalResponse r) {
        done(r == NSModalResponseOK && p.URL ? std::string(p.URL.fileSystemRepresentation) : std::string());
    }];
}
