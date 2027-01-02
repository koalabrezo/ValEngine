#include "platform/virtual_keys.h"

std::string printedOnKey(int key) {
    const UINT c = MapVirtualKeyW(UINT(key), MAPVK_VK_TO_CHAR) & 0x7FFF;
    if (c > 32) {
        const wchar_t w = wchar_t(c);
        char b[8]{};
        if (WideCharToMultiByte(CP_UTF8, 0, &w, 1, b, 7, nullptr, nullptr)) return b;
    }
    return {};
}
