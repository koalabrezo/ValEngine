#include "platform/mac/window.h"
#include "platform/virtual_keys.h"
#include <Carbon/Carbon.h>
#include <array>
#include <cmath>
#include <deque>
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

namespace {
    std::deque<MacEvent> happened;
    std::array<bool, 256> down{};
}

@interface ValView : NSView
@end

@implementation ValView
- (BOOL)wantsUpdateLayer { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)keyDown:(NSEvent*)event { (void)event; }  // without this each key makes the alert sound
@end

@interface ValWindow : NSWindow
@end

@implementation ValWindow
- (BOOL)canBecomeKeyWindow { return YES; }  // also without borders
- (BOOL)canBecomeMainWindow { return YES; }
- (void)performClose:(id)sender {
    (void)sender;
    [self.delegate windowShouldClose:self];  // the one of AppKit refuses a window without borders
}
@end

@interface ValDelegate : NSObject <NSWindowDelegate>
@property BOOL closed;
@end

@implementation ValDelegate
- (void)windowDidBecomeKey:(NSNotification*)n { (void)n; happened.push_back({MacEvent::Focus}); }
- (void)windowDidResignKey:(NSNotification*)n {
    (void)n;
    down = {};  // what is let go meanwhile is never told
    happened.push_back({MacEvent::Blur});
}
- (void)windowDidResize:(NSNotification*)n {
    NSView* v = static_cast<NSWindow*>(n.object).contentView;
    const NSSize s = [v convertSizeToBacking:v.bounds.size];
    happened.push_back({MacEvent::Resize, 0, false, int(s.width), int(s.height)});
}
- (void)windowDidChangeBackingProperties:(NSNotification*)n {
    NSWindow* w = n.object;
    w.contentView.layer.contentsScale = w.backingScaleFactor;
    [self windowDidResize:n];
}
- (BOOL)windowShouldClose:(NSWindow*)window {
    (void)window;
    self.closed = YES;
    happened.push_back({MacEvent::Close});
    return NO;  // the program closes it, after Direct3D let go of it
}
@end

namespace {
    struct MacWindow {
        NSWindow* window;
        ValView* view;
        ValDelegate* delegate;
        bool full = false;
    };
    MacWindow& of(HWND w) { return *static_cast<MacWindow*>(w); }

    // What DXMT asks of the program to find where to draw: the same functions as the Mac driver of Wine has (winemetal_unix.c).
    struct WinData {
        HWND hwnd;
        void *window, *view, *clientView;
    };
    WinData* getWinData(HWND w) { return new WinData{w, of(w).window, of(w).view, of(w).view}; }
    void releaseWinData(WinData* d) { delete d; }
    void* windowOf(HWND w, int) { return of(w).window; }
    void* createDevice() { return MTLCreateSystemDefaultDevice(); }
    void releaseDevice(void* d) { [static_cast<id<MTLDevice>>(d) release]; }

    void* createMetalView(void* view, void* device) {
        ValView* v = static_cast<ValView*>(view);
        CAMetalLayer* layer = [CAMetalLayer layer];
        layer.device = static_cast<id<MTLDevice>>(device);
        layer.contentsScale = v.window.backingScaleFactor;
        layer.opaque = YES;
        v.layer = layer;
        v.wantsLayer = YES;
        return [v retain];
    }
    void* layerOf(void* view) { return static_cast<ValView*>(view).layer; }
    void releaseMetalView(void* view) { [static_cast<ValView*>(view) release]; }
    void onMainThread(dispatch_block_t b) {
        if (NSThread.isMainThread) b();
        else dispatch_sync(dispatch_get_main_queue(), b);
    }
}

extern "C" __attribute__((visibility("default"), used)) struct {
    void (*initDisplays)(int);
    WinData* (*getWinData)(HWND);
    void (*releaseWinData)(WinData*);
    void* (*windowOf)(HWND, int);
    void* (*createDevice)();
    void (*releaseDevice)(void*);
    void* (*createView)(void*, void*);
    void* (*layerOf)(void*);
    void (*releaseView)(void*);
    void (*onMainThread)(dispatch_block_t);
} macdrv_functions = {[](int) {}, getWinData, releaseWinData, windowOf, createDevice, releaseDevice, createMetalView, layerOf, releaseMetalView,
    onMainThread};

HWND openMacWindow(const std::string& title, int width, int height, bool full, bool seen) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:seen ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory];
        NSScreen* screen = NSScreen.screens.firstObject;
        if (!screen) return nullptr;
        NSMenu* bar = [[[NSMenu alloc] init] autorelease];
        NSMenuItem* first = [[[NSMenuItem alloc] init] autorelease];
        NSMenu* own = [[[NSMenu alloc] init] autorelease];
        NSString* name = [NSString stringWithUTF8String:title.c_str()];
        [own addItemWithTitle:[@"Quit " stringByAppendingString:name] action:@selector(performClose:) keyEquivalent:@"q"];
        first.submenu = own;
        [bar addItem:first];
        NSApp.mainMenu = bar;
        [NSApp finishLaunching];
        // a game waits for nobody: without this the Mac groups the timers and slows down who it thinks is resting
        [[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated | NSActivityLatencyCritical reason:@"Playing"] retain];

        NSRect place = NSMakeRect(0, 0, width, height);
        if (full) {
            // below the camera of the screen, which would cover the top of the image
            place = screen.frame;
            place.size.height -= screen.safeAreaInsets.top;
        }
        NSWindow* window = [[ValWindow alloc] initWithContentRect:place
            styleMask:full ? NSWindowStyleMaskBorderless
                : NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        window.title = name;
        window.acceptsMouseMovedEvents = YES;
        NSEvent.mouseCoalescingEnabled = NO;  // joined together, the movements would only keep the counts of the last one
        window.backgroundColor = NSColor.blackColor;
        ValView* view = [[ValView alloc] initWithFrame:NSMakeRect(0, 0, place.size.width, place.size.height)];
        window.contentView = view;
        ValDelegate* delegate = [[ValDelegate alloc] init];
        window.delegate = delegate;
        [window makeFirstResponder:view];
        if (!full) [window center];
        MacWindow* m = new MacWindow{window, view, delegate, full};
        if (seen) showMacWindow(m, true);
        return m;
    }
}

void showMacWindow(HWND w, bool takesFocus) {
    @autoreleasepool {
        if (of(w).full) NSApp.presentationOptions = NSApplicationPresentationHideDock | NSApplicationPresentationHideMenuBar;
        if (!takesFocus) {
            [of(w).window orderFront:nil];
            return;
        }
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [of(w).window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];
    }
}

namespace {
    // Letters go by what is printed on them, as on Windows (the Z of a Swiss keyboard is the one that says Z); the others by their place.
    int keyAt(unsigned short place) {
        switch (place) {
            case kVK_ANSI_A: return 'A'; case kVK_ANSI_B: return 'B'; case kVK_ANSI_C: return 'C'; case kVK_ANSI_D: return 'D';
            case kVK_ANSI_E: return 'E'; case kVK_ANSI_F: return 'F'; case kVK_ANSI_G: return 'G'; case kVK_ANSI_H: return 'H';
            case kVK_ANSI_I: return 'I'; case kVK_ANSI_J: return 'J'; case kVK_ANSI_K: return 'K'; case kVK_ANSI_L: return 'L';
            case kVK_ANSI_M: return 'M'; case kVK_ANSI_N: return 'N'; case kVK_ANSI_O: return 'O'; case kVK_ANSI_P: return 'P';
            case kVK_ANSI_Q: return 'Q'; case kVK_ANSI_R: return 'R'; case kVK_ANSI_S: return 'S'; case kVK_ANSI_T: return 'T';
            case kVK_ANSI_U: return 'U'; case kVK_ANSI_V: return 'V'; case kVK_ANSI_W: return 'W'; case kVK_ANSI_X: return 'X';
            case kVK_ANSI_Y: return 'Y'; case kVK_ANSI_Z: return 'Z';
            case kVK_ANSI_0: return '0'; case kVK_ANSI_1: return '1'; case kVK_ANSI_2: return '2'; case kVK_ANSI_3: return '3';
            case kVK_ANSI_4: return '4'; case kVK_ANSI_5: return '5'; case kVK_ANSI_6: return '6'; case kVK_ANSI_7: return '7';
            case kVK_ANSI_8: return '8'; case kVK_ANSI_9: return '9';
            case kVK_ANSI_Semicolon: return VK_OEM_1; case kVK_ANSI_Equal: return VK_OEM_PLUS; case kVK_ANSI_Comma: return VK_OEM_COMMA;
            case kVK_ANSI_Minus: return VK_OEM_MINUS; case kVK_ANSI_Period: return VK_OEM_PERIOD; case kVK_ANSI_Slash: return VK_OEM_2;
            case kVK_ANSI_Grave: return VK_OEM_3; case kVK_ANSI_LeftBracket: return VK_OEM_4; case kVK_ANSI_Backslash: return VK_OEM_5;
            case kVK_ANSI_RightBracket: return VK_OEM_6; case kVK_ANSI_Quote: return VK_OEM_7; case kVK_ISO_Section: return VK_OEM_102;
            case kVK_Return: case kVK_ANSI_KeypadEnter: return VK_RETURN;
            case kVK_Tab: return VK_TAB; case kVK_Space: return VK_SPACE; case kVK_Delete: return VK_BACK; case kVK_Escape: return VK_ESCAPE;
            case kVK_ForwardDelete: return VK_DELETE; case kVK_Help: return VK_INSERT; case kVK_Home: return VK_HOME; case kVK_End: return VK_END;
            case kVK_PageUp: return VK_PRIOR; case kVK_PageDown: return VK_NEXT; case kVK_LeftArrow: return VK_LEFT;
            case kVK_RightArrow: return VK_RIGHT; case kVK_UpArrow: return VK_UP; case kVK_DownArrow: return VK_DOWN;
            case kVK_ANSI_Keypad0: return VK_NUMPAD0; case kVK_ANSI_Keypad1: return VK_NUMPAD1; case kVK_ANSI_Keypad2: return VK_NUMPAD2;
            case kVK_ANSI_Keypad3: return VK_NUMPAD3; case kVK_ANSI_Keypad4: return VK_NUMPAD4; case kVK_ANSI_Keypad5: return VK_NUMPAD5;
            case kVK_ANSI_Keypad6: return VK_NUMPAD6; case kVK_ANSI_Keypad7: return VK_NUMPAD7; case kVK_ANSI_Keypad8: return VK_NUMPAD8;
            case kVK_ANSI_Keypad9: return VK_NUMPAD9; case kVK_ANSI_KeypadDecimal: return VK_DECIMAL; case kVK_ANSI_KeypadMultiply: return VK_MULTIPLY;
            case kVK_ANSI_KeypadPlus: return VK_ADD; case kVK_ANSI_KeypadMinus: return VK_SUBTRACT; case kVK_ANSI_KeypadDivide: return VK_DIVIDE;
            case kVK_ANSI_KeypadClear: return VK_NUMLOCK;
            case kVK_F1: return VK_F1; case kVK_F2: return VK_F2; case kVK_F3: return VK_F3; case kVK_F4: return VK_F4; case kVK_F5: return VK_F5;
            case kVK_F6: return VK_F6; case kVK_F7: return VK_F7; case kVK_F8: return VK_F8; case kVK_F9: return VK_F9; case kVK_F10: return VK_F10;
            case kVK_F11: return VK_F11; case kVK_F12: return VK_F12;
        }
        return 0;
    }

    int keyOf(NSEvent* e) {
        static std::array<int, 128> pressed{};  // a key is let go as what it was when it was pressed
        const size_t place = e.keyCode & 127;
        if (e.type == NSEventTypeKeyUp && pressed[place]) return std::exchange(pressed[place], 0);
        NSString* written = [e charactersByApplyingModifiers:0];
        const unichar c = written.length ? [written characterAtIndex:0] : 0;
        const bool isPad = (e.modifierFlags & NSEventModifierFlagNumericPad) != 0;
        return pressed[place] = !isPad && c >= 'a' && c <= 'z' ? c - 'a' + 'A' : keyAt(e.keyCode);
    }

    // The game looks at the keys once per frame. A tap on the trackpad goes down and up inside one: the release waits for the next.
    std::array<bool, 256> isFresh{};  // went down in this frame
    std::deque<int> lateKeys;
    bool isNewFrame = true;

    bool isButton(int k) { return k == VK_LBUTTON || k == VK_RBUTTON || (k >= VK_MBUTTON && k <= VK_XBUTTON2); }

    bool waits(int k) {
        if (!isFresh[size_t(k)]) return false;
        lateKeys.push_back(k);
        return true;
    }

    void key(int k, bool isDown, bool repeats = false) {
        if (k <= 0 || k > 255) return;
        if (!isDown && waits(k)) return;
        if (isDown && !repeats) isFresh[size_t(k)] = true;
        down[size_t(k)] = isDown;
        happened.push_back({isDown ? MacEvent::KeyDown : MacEvent::KeyUp, k, repeats});
    }

    // Shift, Control, Option and Command: which of them are down comes in the bits of each side.
    void modifiers(NSEvent* e) {
        constexpr struct { NSUInteger bit; int key, both; } kSides[] = {{NX_DEVICELSHIFTKEYMASK, VK_LSHIFT, VK_SHIFT}, {NX_DEVICERSHIFTKEYMASK, VK_RSHIFT, VK_SHIFT},
            {NX_DEVICELCTLKEYMASK, VK_LCONTROL, VK_CONTROL}, {NX_DEVICERCTLKEYMASK, VK_RCONTROL, VK_CONTROL}, {NX_DEVICELALTKEYMASK, VK_LMENU, VK_MENU},
            {NX_DEVICERALTKEYMASK, VK_RMENU, VK_MENU}, {NX_DEVICELCMDKEYMASK, VK_LWIN, 0}, {NX_DEVICERCMDKEYMASK, VK_RWIN, 0}};
        for (const auto& s : kSides) {
            const bool isDown = (e.modifierFlags & s.bit) != 0;
            if (isDown == down[size_t(s.key)]) continue;
            down[size_t(s.key)] = isDown;
            if (!s.both) {
                happened.push_back({isDown ? MacEvent::KeyDown : MacEvent::KeyUp, s.key});
                continue;
            }
            const int first = s.both == VK_SHIFT ? VK_LSHIFT : s.both == VK_CONTROL ? VK_LCONTROL : VK_LMENU;
            down[size_t(s.both)] = down[size_t(first)] || down[size_t(first) + 1];
            happened.push_back({isDown ? MacEvent::KeyDown : MacEvent::KeyUp, s.both});
        }
    }

    bool isHeld = false;  // the mouse

    NSPoint inPixels(ValView* v, NSPoint p) {
        const NSPoint q = [v convertPointToBacking:[v convertPoint:p fromView:nil]];
        return NSMakePoint(q.x, [v convertSizeToBacking:v.bounds.size].height - q.y);
    }

    // What the hand did, before the Mac makes fast movements longer: the sensitivity of the game has to be always the same.
    void moved(MacWindow& w, NSEvent* e) {
        static double restX = 0, restY = 0;
        double x = 0, y = 0;
        if (const CGEventRef c = e.CGEvent) {
            x = CGEventGetDoubleValueField(c, kCGEventUnacceleratedPointerMovementX);
            y = CGEventGetDoubleValueField(c, kCGEventUnacceleratedPointerMovementY);
        }
        if (x == 0 && y == 0) {  // who moves it is not a mouse
            x = e.deltaX;
            y = e.deltaY;
        }
        restX += x;
        restY += y;
        const int wholeX = int(restX), wholeY = int(restY);
        restX -= wholeX;
        restY -= wholeY;
        if (wholeX || wholeY) happened.push_back({MacEvent::MouseBy, 0, false, wholeX, wholeY});
        if (isHeld) return;
        const NSPoint p = inPixels(w.view, e.locationInWindow);
        happened.push_back({MacEvent::MouseAt, 0, false, int(p.x), int(p.y)});
    }

    void button(MacWindow& w, NSEvent* e, bool isDown) {
        constexpr int kKeys[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
        if (e.buttonNumber < 0 || e.buttonNumber > 4) return;
        // the ones of the title and of the edges belong to the Mac; letting go counts anywhere
        if (isDown && !isHeld && (e.window != w.window || !NSPointInRect([w.view convertPoint:e.locationInWindow fromView:nil], w.view.bounds))) return;
        const int k = kKeys[e.buttonNumber];
        if (!isDown && (!down[size_t(k)] || waits(k))) return;
        if (isDown) isFresh[size_t(k)] = true;
        down[size_t(k)] = isDown;
        happened.push_back({isDown ? MacEvent::ButtonDown : MacEvent::ButtonUp, k});
    }

    void wheel(NSEvent* e) {
        static double rest = 0;
        // with Shift down the Mac turns the wheel sideways
        double y = e.scrollingDeltaY;
        if (y == 0 && e.modifierFlags & NSEventModifierFlagShift) y = e.scrollingDeltaX;
        int turns = 0;
        if (!e.hasPreciseScrollingDeltas) {
            // one notch, however fast; the one of the hand, and not the one the Mac turns around ("natural" scrolling)
            if (e.isDirectionInvertedFromDevice) y = -y;
            turns = y > 0 ? 1 : y < 0 ? -1 : 0;
        } else if (e.momentumPhase == NSEventPhaseNone) {
            constexpr double kNotch = 30;  // points of a trackpad; ours
            if (e.phase == NSEventPhaseBegan) rest = 0;
            rest += y;
            turns = int(rest / kNotch);
            rest -= turns * kNotch;
        }
        if (turns) happened.push_back({MacEvent::Wheel, 0, false, 0, turns});
    }

    void take(MacWindow& w, NSEvent* e) {
        const bool mine = e.window == w.window || !e.window;
        switch (e.type) {
            case NSEventTypeKeyDown:
                if (!mine || !w.window.isKeyWindow) break;
                key(keyOf(e), true, e.isARepeat);
                if (!(e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)))
                    for (NSUInteger i = 0; i < e.characters.length; i++)
                        if (const unichar c = [e.characters characterAtIndex:i]; c >= 32 && c != 127 && (c < 0xF700 || c > 0xF8FF))
                            happened.push_back({MacEvent::Text, 0, bool(e.isARepeat), 0, 0, c});
                break;
            case NSEventTypeKeyUp: key(keyOf(e), false); break;
            case NSEventTypeFlagsChanged: if (w.window.isKeyWindow) modifiers(e); break;
            case NSEventTypeMouseMoved: case NSEventTypeLeftMouseDragged: case NSEventTypeRightMouseDragged: case NSEventTypeOtherMouseDragged:
                if (mine && w.window.isKeyWindow) moved(w, e);
                break;
            case NSEventTypeLeftMouseDown: case NSEventTypeRightMouseDown: case NSEventTypeOtherMouseDown:
                if (w.window.isKeyWindow) button(w, e, true);
                break;
            case NSEventTypeLeftMouseUp: case NSEventTypeRightMouseUp: case NSEventTypeOtherMouseUp: button(w, e, false); break;
            case NSEventTypeScrollWheel: if (w.window.isKeyWindow) wheel(e); break;
            default: break;
        }
    }

    void listen(MacWindow& w) {
        @autoreleasepool {
            if (std::exchange(isNewFrame, false)) {
                isFresh = {};
                for (const int k : std::exchange(lateKeys, {})) {
                    if (!down[size_t(k)]) continue;  // the window lost the focus meanwhile
                    down[size_t(k)] = false;
                    happened.push_back({isButton(k) ? MacEvent::ButtonUp : MacEvent::KeyUp, k});
                }
            }
            while (NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]) {
                take(w, e);
                [NSApp sendEvent:e];
            }
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);  // what other threads left for this one
        }
    }
}

bool nextMacEvent(HWND w, MacEvent& e) {
    if (happened.empty()) listen(of(w));
    if (happened.empty()) {
        isNewFrame = true;
        return false;
    }
    e = happened.front();
    happened.pop_front();
    return true;
}

bool pumpMacWindow(HWND w) {
    listen(of(w));
    happened.clear();
    return !of(w).delegate.closed;
}

bool isMacKeyDown(int k) { return k > 0 && k < 256 && down[size_t(k)]; }

void hideMacMouse(bool hidden) {
    static bool isHidden = false;
    if (std::exchange(isHidden, hidden) == hidden) return;
    hidden ? [NSCursor hide] : [NSCursor unhide];
}

void holdMacMouse(HWND w, bool held) {
    @autoreleasepool {
        // never the one of another program
        held = held && of(w).window.isKeyWindow && NSApp.isActive;
        if (std::exchange(isHeld, held) == held) return;
        if (held) {
            const NSRect r = [of(w).window convertRectToScreen:[of(w).view convertRect:of(w).view.bounds toView:nil]];
            CGWarpMouseCursorPosition(CGPointMake(NSMidX(r), NSMaxY(NSScreen.screens.firstObject.frame) - NSMidY(r)));
        }
        CGAssociateMouseAndMouseCursorPosition(!held);
        hideMacMouse(held);
    }
}

void shapeMacMouse(int shape) {
    @autoreleasepool { [(shape == 1 ? NSCursor.IBeamCursor : shape == 2 ? NSCursor.pointingHandCursor : NSCursor.arrowCursor) set]; }
}

// The screen with its y down, in pixels of the main one; only the difference with the place of the window matters to who asks.
void macMousePlace(int& x, int& y) {
    const NSPoint p = NSEvent.mouseLocation;
    x = int(std::lround(p.x));
    y = int(std::lround(NSMaxY(NSScreen.screens.firstObject.frame) - p.y));
}

void macPlaceInWindow(HWND w, int& x, int& y) {
    const NSPoint p = NSMakePoint(x, NSMaxY(NSScreen.screens.firstObject.frame) - y);
    const NSPoint q = inPixels(of(w).view, [of(w).window convertPointFromScreen:p]);
    x = int(q.x);
    y = int(q.y);
}

void closeMacWindow(HWND w) {
    @autoreleasepool {
        holdMacMouse(w, false);
        MacWindow& m = of(w);
        m.window.delegate = nil;
        [m.window close];
        [m.delegate release];
        [m.view release];
        [m.window release];
        delete &m;
        happened.clear();
    }
}

void macWindowSize(HWND w, int& width, int& height) {
    const NSSize s = [of(w).view convertSizeToBacking:of(w).view.bounds.size];
    width = int(s.width);
    height = int(s.height);
}

void macScreenSize(int& width, int& height) {
    NSScreen* s = NSScreen.screens.firstObject;
    width = int(s.frame.size.width);
    height = int(s.frame.size.height);
}

float macWindowScale(HWND w) { return float(of(w).window.backingScaleFactor); }
bool macWindowHasFocus(HWND w) { return of(w).window.isKeyWindow && NSApp.isActive; }

void showMacMessage(const std::string& text, const std::string& title, bool isError) {
    @autoreleasepool {
        CGAssociateMouseAndMouseCursorPosition(true);
        isHeld = false;
        hideMacMouse(false);
        NSAlert* a = [[[NSAlert alloc] init] autorelease];
        NSString* t = [NSString stringWithUTF8String:text.c_str()];
        a.messageText = [NSString stringWithUTF8String:title.c_str()];
        a.informativeText = t ? t : @"";
        a.alertStyle = isError ? NSAlertStyleCritical : NSAlertStyleWarning;
        [a runModal];
        down = {};
    }
}

bool openWithMac(const std::string& path) {
    @autoreleasepool {
        NSString* p = [NSString stringWithUTF8String:path.c_str()];
        return p && [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:p]];
    }
}

bool trashWithMac(const std::string& path) {
    @autoreleasepool {
        NSString* p = [NSString stringWithUTF8String:path.c_str()];
        return p && [NSFileManager.defaultManager trashItemAtURL:[NSURL fileURLWithPath:p] resultingItemURL:nil error:nil];
    }
}
