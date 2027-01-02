// What the Mac does in the place of Windows with files: the compressed pieces, the reader that is started apart, and the videos.
#include "engine/audio/sound_track.h"
#include "engine/core/chunks.h"
#include "game/weapons/skins.h"
#include "platform/mac/movie.h"
#include "platform/mac/unpack.h"
#include <CoreFoundation/CoreFoundation.h>
#include <compression.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mach-o/dyld.h>
#include <unistd.h>

namespace fs = std::filesystem;
static int bad = 0;
static void check(bool ok, const char* what, double got = 0) {
    std::printf("%s %s (%g)\n", ok ? "ok" : "FAIL", what, got);
    bad += !ok;
}
template <class F> static bool until(F done, double most = 5) {
    for (double t = 0; t < most; t += .01) {
        if (done()) return true;
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, false);
    }
    return done();
}

int main(int argc, char** argv) {
    const fs::path folder = fs::temp_directory_path() / ("valengine-tests-" + std::to_string(getpid()));
    fs::create_directories(folder / "skins");

    // the alphabet, compressed: the example of [MS-XCA]
    std::vector<unsigned char> packed(256);
    for (int c = 'a'; c <= 'z'; c++) packed[size_t(c / 2)] |= (c >= 'w' ? 4 : 5) << (c % 2 * 4);
    packed[128] = 4;
    for (int b : {0xd8, 0x52, 0x3e, 0xd7, 0x94, 0x11, 0x5b, 0xe9, 0x19, 0x5f, 0xf9, 0xd6, 0x7c, 0xdf, 0x8d, 0x04, 0, 0, 0, 0}) packed.push_back(static_cast<unsigned char>(b));
    char letters[27]{};
    const bool opened = unpackXpress(packed.data(), packed.size(), reinterpret_cast<unsigned char*>(letters), 26);
    check(opened && !std::strcmp(letters, "abcdefghijklmnopqrstuvwxyz"), letters);

    // and its other example, with something that repeats: abc, a hundred times
    std::vector<unsigned char> again(256);
    again['a' / 2] = 0x30, again['b' / 2] = 0x23, again[128] = 0x02, again[143] = 0x20;
    for (int b : {0xa8, 0xdc, 0, 0, 0xff, 0x26, 0x01}) again.push_back(static_cast<unsigned char>(b));
    std::string abc(300, '?'), hundred;
    for (int i = 0; i < 100; i++) hundred += "abc";
    check(unpackXpress(again.data(), again.size(), reinterpret_cast<unsigned char*>(abc.data()), 300) && abc == hundred, "abc, a hundred times");
    again.resize(200);
    check(!unpackXpress(again.data(), again.size(), reinterpret_cast<unsigned char*>(abc.data()), 300), "a cut file is refused");

    // a skin in pieces: one compressed by the Mac and one as it is
    std::vector<unsigned char> whole(4 + 70000 + 5000);
    std::memcpy(whole.data(), "TRAt", 4);
    for (size_t i = 4; i < whole.size(); i++) whole[i] = static_cast<unsigned char>(i < 70004 ? i / 50 : i * i * 31 >> 3);
    std::ofstream list(folder / "skins" / "a.weapon", std::ios::binary);
    const int n = 2, sizes[] = {70000, 5000};
    const long long total = (long long)whole.size();
    list.write("TRAtJUNT", 8).write(reinterpret_cast<const char*>(&n), 4).write(reinterpret_cast<const char*>(&total), 8);
    for (int k = 0, from = 4; k < 2; from += sizes[k++]) {
        const std::string id(16, char(0xA0 + k)), name = k ? std::string("a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1") : std::string("a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0a0");
        list.write(id.data(), 16).write(reinterpret_cast<const char*>(&sizes[k]), 4);
        fs::create_directories(folder / "chunks" / name.substr(0, 2));
        std::vector<unsigned char> small(size_t(sizes[k]) + 1000);
        const size_t size = k ? 0 : compression_encode_buffer(small.data(), small.size(), &whole[size_t(from)], size_t(sizes[k]), nullptr, COMPRESSION_LZFSE);
        const auto* data = k ? &whole[size_t(from)] : small.data();
        std::ofstream(folder / "chunks" / name.substr(0, 2) / name, std::ios::binary).write(reinterpret_cast<const char*>(data), std::streamsize(k ? size_t(sizes[k]) : size));
    }
    list.close();
    Bytes b;
    std::string why;
    try {
        if (readWhole((folder / "skins" / "a.weapon").wstring(), b)) joinChunks(b, (folder / "skins" / "a.weapon").wstring());
    } catch (const std::exception& e) { why = e.what(); }
    check(b.size() == whole.size() && !std::memcmp(b.data(), whole.data(), whole.size()), ("a skin in pieces is put together " + why).c_str(), double(b.size()));

    // the reader, played by a small script next to this program
    char self[4096];
    uint32_t size = sizeof self;
    _NSGetExecutablePath(self, &size);
    const fs::path reader = fs::path(self).parent_path() / "extractor" / "extractor";
    if (fs::exists(reader)) std::printf("skipped: there is a real reader in %s\n", reader.c_str());
    else {
        fs::create_directories(reader.parent_path());
        std::ofstream(reader) << "#!/bin/sh\necho \"[   0.1s] Packages open: $2\"\n[ \"$1\" = slow ] && exec sleep 20\n[ \"$1\" = bad ] && exit 3\nexit 0\n";
        fs::permissions(reader, fs::perms::owner_all);
        GameReader g(folder);
        check(g.available(), "the reader is found");
        check(g.check() == -1 && g.init({"good", "two words \"and quotes\""}), "and started");
        int r = 0;
        until([&] { return (r = g.check()) != 0; });
        check(r == 1 && g.log().size() == 1 && g.log()[0].ends_with("two words \"and quotes\""), "what it says arrives whole", r);
        g.init({"bad", ""});
        until([&] { return (r = g.check()) != 0; });
        check(r == 2, "a failure is told apart", r);
        g.init({"slow", ""});
        check(!g.init({"good", ""}) && g.check() == 0, "only one at a time");
        g.stop();
        check(g.check() == -1, "and it can be stopped");
        fs::remove_all(reader.parent_path());
    }

    if (argc > 1) {
        // two seconds: red and then blue, with a tone of half the height that is only on the left in the second one
        MacMovie m(argv[1]);
        check(until([&] { return m.loaded(); }), m.error().c_str());
        check(m.hasVideo() && m.hasAudio() && std::fabs(m.duration() - 2) < .1, "a video opens", m.duration());
        unsigned char p[4]{};
        int w = 0, h = 0;
        const auto look = [&] { return m.image([&](const void* x, int a, int c, int line) { w = a, h = c; std::memcpy(p, static_cast<const char*>(x) + line * (c / 2) + a / 2 * 4, 4); }); };
        check(until(look) && w == 320 && h == 180 && p[2] > 200 && p[0] < 60, "its first image is there while paused", p[2]);
        m.setVolume(0);
        m.seek(1.5);
        check(m.isSeeking() && m.time() == 1.5, "a seek says at once where it goes", m.time());
        check(until([&] { look(); return !m.isSeeking() && p[0] > 200; }) && std::fabs(m.time() - 1.5) < .02, "and gets there", m.time());
        m.seek(.2);
        until([&] { return !m.isSeeking(); });
        m.setRate(2);
        m.play();
        until([&] { return m.time() > .3; });
        const double a = m.time(), t0 = CFAbsoluteTimeGetCurrent();
        until([] { return false; }, .4);
        const double speed = (m.time() - a) / (CFAbsoluteTimeGetCurrent() - t0);
        check(std::fabs(speed - 2) < .15, "twice as fast", speed);
        check(until([&] { return m.hasEnded(); }), "it ends", m.time());
        m.play();
        check(!m.hasEnded() && until([&] { return m.time() > .05 && m.time() < 1; }), "and starts again", m.time());
        m.pause();
        double left = 0, right = 0, last = 0;
        readMacSound(argv[1], [&](double at, const float* s, size_t count, size_t channels, unsigned rate) {
            for (size_t i = 0; i < count; i++) {
                const double t = at + double(i) / rate;
                last = std::max(last, t);
                if (t < 1.2 || t > 1.8) continue;
                left = std::max(left, double(std::fabs(s[i * channels])));
                right = std::max(right, double(std::fabs(s[i * channels + channels - 1])));
            }
        });
        check(std::fabs(last - 2) < .1 && left > .4 && left < .6 && right < .05, "its sound is read", left);
    }
    fs::remove_all(folder);
    return bad != 0;
}
