#include "platform/virtual_keys.h"
#include <Carbon/Carbon.h>

namespace {
    // The place each of these keys has on the Mac. The window must use the same places.
    int placeOf(int key) {
        switch (key) {
            case VK_OEM_1: return kVK_ANSI_Semicolon;
            case VK_OEM_PLUS: return kVK_ANSI_Equal;
            case VK_OEM_COMMA: return kVK_ANSI_Comma;
            case VK_OEM_MINUS: return kVK_ANSI_Minus;
            case VK_OEM_PERIOD: return kVK_ANSI_Period;
            case VK_OEM_2: return kVK_ANSI_Slash;
            case VK_OEM_3: return kVK_ANSI_Grave;
            case VK_OEM_4: return kVK_ANSI_LeftBracket;
            case VK_OEM_5: return kVK_ANSI_Backslash;
            case VK_OEM_6: return kVK_ANSI_RightBracket;
            case VK_OEM_7: return kVK_ANSI_Quote;
        }
        return -1;
    }
}

// Only from the main thread, as everything that asks the system about the keyboard.
std::string printedOnKey(int key) {
    const int place = placeOf(key);
    if (place < 0) return {};
    const TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
    if (!source) return {};
    std::string r;
    if (const auto data = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData))) {
        UInt32 dead = 0;
        UniChar c[4]{};
        UniCharCount n = 0;
        const auto layout = reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(data));
        if (UCKeyTranslate(layout, UInt16(place), kUCKeyActionDisplay, 0, LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 4, &n, c) == noErr
            && n > 0 && c[0] > 32) {
            const CFStringRef s = CFStringCreateWithCharacters(nullptr, c, CFIndex(n));
            char b[16]{};
            if (s && CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8)) r = b;
            if (s) CFRelease(s);
        }
    }
    CFRelease(source);
    return r;
}
