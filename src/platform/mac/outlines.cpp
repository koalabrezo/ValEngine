// The letters of the sign on the wall. Windows uses Segoe UI Bold, which a Mac does not have: this is the bold font of macOS.
#include "engine/render/outlines.h"
#include <CoreText/CoreText.h>
#include <algorithm>

namespace {
    struct Pen {
        Outlines& to;
        float left, base;
        Pt at(CGPoint p) const { return {left + float(p.x), base - float(p.y)}; }
    };

    void add(void* with, const CGPathElement* e) {
        const Pen& pen = *static_cast<Pen*>(with);
        auto& shapes = pen.to.shapes;
        if (e->type == kCGPathElementMoveToPoint) shapes.push_back({pen.at(e->points[0])});
        if (shapes.empty() || e->type == kCGPathElementMoveToPoint || e->type == kCGPathElementCloseSubpath) return;
        Outline& o = shapes.back();
        const int n = e->type == kCGPathElementAddCurveToPoint ? 3 : e->type == kCGPathElementAddQuadCurveToPoint ? 2 : 1;
        Pt p[4]{o.back()};
        for (int i = 0; i < n; i++) p[i + 1] = pen.at(e->points[i]);
        const int steps = n == 1 ? 1 : 16;
        for (int k = 1; k <= steps; k++) {
            Pt q[4];
            std::copy(p, p + 4, q);
            const float t = float(k) / float(steps);
            for (int left = n; left > 0; left--)
                for (int i = 0; i < left; i++) q[i] = {q[i].x + (q[i + 1].x - q[i].x) * t, q[i].y + (q[i + 1].y - q[i].y) * t};
            o.push_back(q[0]);
        }
    }
}

Outlines outlinesOf(const std::wstring& text) {
    Outlines r;
    const CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, 1000, nullptr);
    const CFStringRef s = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(text.data()), CFIndex(text.size() * sizeof(wchar_t)),
        kCFStringEncodingUTF32LE, false);
    const void *keys[] = {kCTFontAttributeName}, *values[] = {font};
    const CFDictionaryRef how = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    const CFAttributedStringRef as = CFAttributedStringCreate(nullptr, s, how);
    const CTLineRef line = CTLineCreateWithAttributedString(as);
    const CFArrayRef runs = CTLineGetGlyphRuns(line);
    for (CFIndex i = 0; i < CFArrayGetCount(runs); i++) {
        const CTRunRef run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, i));
        const CTFontRef f = static_cast<CTFontRef>(CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName));
        for (CFIndex k = 0; k < CTRunGetGlyphCount(run); k++) {
            CGGlyph g;
            CGPoint at;
            CTRunGetGlyphs(run, CFRangeMake(k, 1), &g);
            CTRunGetPositions(run, CFRangeMake(k, 1), &at);
            if (const CGPathRef path = CTFontCreatePathForGlyph(f, g, nullptr)) {
                Pen pen{r, float(at.x), float(CTFontGetAscent(font))};
                CGPathApply(path, &pen, add);
                CGPathRelease(path);
            }
        }
    }
    r.first = float(CTLineGetOffsetForStringIndex(line, 1, nullptr));
    for (const CFTypeRef o : {CFTypeRef(line), CFTypeRef(as), CFTypeRef(how), CFTypeRef(s), CFTypeRef(font)}) CFRelease(o);
    std::erase_if(r.shapes, [](const Outline& c) { return c.size() < 3; });
    return r;
}
