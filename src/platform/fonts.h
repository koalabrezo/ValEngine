// The fonts of the system that the interface uses. On the Mac, the one of its own windows takes the place of Segoe UI, and Impact is the same.
#pragma once

namespace fonts {
#ifdef __APPLE__
    inline constexpr const char* kText = "/System/Library/Fonts/SFNS.ttf";
    inline constexpr const char* kHeavy = "/System/Library/Fonts/Supplemental/Impact.ttf";
    // for the names of songs: what the first does not have comes from the next
    inline constexpr const char* kSymbols[] = {kText, "/System/Library/Fonts/Apple Symbols.ttf", "/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc"};
    // for the interface in Chinese, the first that is there
    inline constexpr const char* kChinese[] = {"/System/Library/Fonts/Hiragino Sans GB.ttc", "/System/Library/Fonts/STHeiti Medium.ttc"};
#else
    inline constexpr const char* kText = "C:\\Windows\\Fonts\\segoeui.ttf";
    inline constexpr const char* kHeavy = "C:\\Windows\\Fonts\\impact.ttf";
    inline constexpr const char* kSymbols[] = {kText, "C:\\Windows\\Fonts\\seguisym.ttf", "C:\\Windows\\Fonts\\YuGothM.ttc"};
#endif
}
