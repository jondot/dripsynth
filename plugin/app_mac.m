// drip's own window, sound and keyboards on a Mac: AppKit, the default output unit and CoreMIDI.
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "app.h"

#if __has_include(<Cocoa/Cocoa.h>)
#import <AudioToolbox/AudioToolbox.h>
#import <Cocoa/Cocoa.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreMIDI/CoreMIDI.h>
#else
#include "mac/audio.h"
#include "mac/declarations.h"
#include "mac/program.h"
#endif

// ---- sound

static AudioUnit unit;    // follows whatever loudspeakers are picked, by itself
static atomic_bool moved; // to some with another rate

static OSStatus fill(void *who, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *data) {
    (void)who, (void)flags, (void)time, (void)bus;
    app_sound(data->mBuffers[0].mData, 2, (int)frames);
    return noErr;
}

static void on_format(void *who, AudioUnit u, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element) {
    (void)who, (void)u, (void)id, (void)element;
    if (scope == kAudioUnitScope_Output) atomic_store(&moved, true);
}

static void silence(void) {
    if (!unit) return;
    AudioOutputUnitStop(unit);
    AudioComponentInstanceDispose(unit);
    unit = NULL;
}

static bool start_sound(void) {
    AudioComponentDescription what = {.componentType = kAudioUnitType_Output, .componentSubType = kAudioUnitSubType_DefaultOutput, .componentManufacturer = kAudioUnitManufacturer_Apple};
    AudioComponent found = AudioComponentFindNext(NULL, &what);
    if (!found || AudioComponentInstanceNew(found, &unit) != noErr) return false;

    // Without a device there is no rate here, or none that makes sense.
    AudioStreamBasicDescription format = {0};
    UInt32 size = sizeof format;
    if (AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &format, &size) != noErr || format.mSampleRate < 8000) return false;
    double rate = format.mSampleRate;
    format = (AudioStreamBasicDescription){.mSampleRate = rate, .mFormatID = kAudioFormatLinearPCM, .mFormatFlags = kAudioFormatFlagsNativeFloatPacked,
        .mBytesPerPacket = 8, .mFramesPerPacket = 1, .mBytesPerFrame = 8, .mChannelsPerFrame = 2, .mBitsPerChannel = 32};
    if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof format) != noErr) return false;
    AURenderCallbackStruct from = {fill, NULL};
    if (AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &from, sizeof from) != noErr) return false;

    // About 5 ms, for the fingers. A device that can't may keep its own.
    UInt32 frames = rate > 100000 ? 1024 : rate > 50000 ? 512 : 256;
    AudioUnitSetProperty(unit, kAudioDevicePropertyBufferFrameSize, kAudioUnitScope_Global, 0, &frames, sizeof frames);
    app_rate(rate);
    if (AudioUnitInitialize(unit) != noErr) return false;
    AudioUnitAddPropertyListener(unit, kAudioUnitProperty_StreamFormat, on_format, NULL);
    return AudioOutputUnitStart(unit) == noErr;
}

bool system_sound(void) {
    silence();
    atomic_store(&moved, false);
    if (start_sound()) return true;
    silence();
    return false;
}

// ---- keyboards

static MIDIClientRef client;
static MIDIPortRef port;
static MIDIEndpointRef plugged[APP_INPUTS], heard[APP_INPUTS];

static void hear(const MIDIPacketList *list, void *who, void *input) {
    (void)who;
    const MIDIPacket *p = &list->packet[0];
    for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIPacketNext(p)) app_midi((int)(intptr_t)input, p->data, p->length);
}

int system_inputs(char names[APP_INPUTS][INNER_NAME]) {
    if (!client && MIDIClientCreate((CFStringRef)@"drip", NULL, NULL, &client) != noErr) return 0;
    if (!port && MIDIInputPortCreate(client, (CFStringRef)@"drip", hear, NULL, &port) != noErr) return 0;
    int count = 0;
    for (unsigned long i = 0, all = MIDIGetNumberOfSources(); i < all && count < APP_INPUTS; i++) {
        MIDIEndpointRef one = MIDIGetSource(i);
        CFStringRef name = NULL;
        if (!one) continue;
        MIDIObjectGetStringProperty(one, kMIDIPropertyDisplayName, &name);
        char text[256] = "";
        if (name) CFStringGetCString(name, text, sizeof text, kCFStringEncodingUTF8), CFRelease(name);
        snprintf(names[count], INNER_NAME, "%.63s", *text ? text : "keyboard");
        plugged[count++] = one;
    }
    return count;
}

bool system_listen(int count, int picked) {
    bool all = true;
    for (int i = 0; i < APP_INPUTS; i++) {
        if (heard[i]) MIDIPortDisconnectSource(port, heard[i]);
        heard[i] = 0;
    }
    for (int i = 0; i < count; i++) {
        if (picked && picked != i + 1) continue;
        if (MIDIPortConnectSource(port, plugged[i], (void *)(intptr_t)i) == noErr) heard[i] = plugged[i];
        else all = false;
    }
    return all;
}

// ---- the window

static NSWindow *window;
static NSView *frame; // holds the panel, in the middle where the window has another shape
static uint32_t corner;
static bool closed;

static void lay_out(void) {
    NSRect room = [[window contentView] bounds];
    int w = (int)room.size.width, h = (int)room.size.height;
    if (closed || w < 1 || h < 1) return;
    app_fit(&w, &h);
    [frame setFrame:NSMakeRect((int)(room.size.width - w) / 2, (int)(room.size.height - h) / 2, w, h)];
    app_resize(w, h);
}

void system_resize(int width, int height) {
    if (window && !([window styleMask] & NSWindowStyleMaskFullScreen)) [window setContentSize:NSMakeSize(width, height)];
}

static void press(NSEvent *e, bool down) {
    // Where each key is, by the number a Mac gives it. The first of the second row is only on European keyboards.
    static const char PLACES[] = "asdfhgzxcv" "`bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.\0 `";
    static const char ARROWS[] = {1, 2, 4, 3};
    unsigned code = [e keyCode];
    NSString *s = [e characters];
    int place = code < sizeof PLACES - 1 ? PLACES[code] : code >= 123 && code <= 126 ? ARROWS[code - 123] : 0;
    int letter = [s length] == 1 ? [s characterAtIndex:0] : 0;
    if (letter == 127 || letter == 0xF728) letter = 8; // both keys that rub out
    if (letter == 3) letter = 13;                      // enter on the number pad
    if (letter > 126) letter = 0;
    if (down && ([e modifierFlags] & (NSEventModifierFlagControl | NSEventModifierFlagOption))) return;
    app_key(place, letter, down, down && [e isARepeat]);
}

@interface DripWindow : NSWindow
@end

@implementation DripWindow
- (void)sendEvent:(NSEvent *)e {
    NSUInteger kind = [e type];
    bool command = [e modifierFlags] & NSEventModifierFlagCommand;
    // A Mac doesn't tell when a key is let go while command is held.
    if (kind == NSEventTypeFlagsChanged && command && !closed) app_blur();
    if ((kind == NSEventTypeKeyDown && !command) || kind == NSEventTypeKeyUp) {
        if (!closed) press(e, kind == NSEventTypeKeyDown);
        return;
    }
    [super sendEvent:e];
}
@end

@interface DripProgram : NSObject <NSApplicationDelegate, NSWindowDelegate> {
@public
    bool check;
}
@end

static void finish(void) {
    if (closed) return;
    closed = true;
    silence();
    system_listen(0, 0);
    app_close();
}

@implementation DripProgram

- (void)tick:(NSTimer *)t {
    (void)t;
    if (closed) return;
    app_tick();
    if (atomic_load(&moved)) system_sound();
    uint32_t c = app_corner() & 0xFFFFFF; // the title and the room around the panel have the colour that is around the case
    if (c != corner) {
        corner = c;
        [window setBackgroundColor:[NSColor colorWithSRGBRed:(c & 255) / 255.0 green:(c >> 8 & 255) / 255.0 blue:(c >> 16) / 255.0 alpha:1]];
    }
    if (app_checked() >= 0) {
        int verdict = app_checked();
        finish();
        exit(verdict);
    }
}

- (BOOL)open {
    if (!app_open(NULL, check)) return NO;
    [NSWindow setAllowsAutomaticWindowTabbing:NO];
    NSUInteger style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    window = [[DripWindow alloc] initWithContentRect:NSMakeRect(0, 0, 800, 600) styleMask:style backing:NSBackingStoreBuffered defer:NO];
    [window setReleasedWhenClosed:NO];
    [window setRestorable:NO];
    [window setTitle:@"drip"];
    [window setTitleVisibility:NSWindowTitleHidden]; // the case has the name on it
    [window setTitlebarAppearsTransparent:YES];
    [window setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];

    NSRect screen = [window screen] ? [[window screen] visibleFrame] : NSMakeRect(0, 0, 1280, 800);
    NSSize room = [NSWindow contentRectForFrameRect:screen styleMask:style].size;
    int w, h;
    app_first_size(1, (int)(room.width * 0.9), (int)(room.height * 0.9), &w, &h);
    [window setContentSize:NSMakeSize(w, h)];
    [window setContentMinSize:NSMakeSize(600, 380)];
    [window setContentAspectRatio:NSMakeSize(INNER_WIDTH, INNER_HEIGHT)];
    [window center];
    frame = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
    [[window contentView] addSubview:frame];
    if (!app_attach(frame)) return NO;
    lay_out();
    [window setDelegate:self];
    [window makeKeyAndOrderFront:nil];
    [[NSRunLoop mainRunLoop] addTimer:[NSTimer timerWithTimeInterval:1.0 / 60 target:self selector:@selector(tick:) userInfo:nil repeats:YES] forMode:NSRunLoopCommonModes];
    return YES;
}

- (void)applicationDidFinishLaunching:(NSNotification *)n {
    (void)n;
    if (![self open]) {
        fprintf(stderr, "drip could not open its window.\n");
        exit(1);
    }
    system_sound();
    [[NSApplication sharedApplication] activateIgnoringOtherApps:YES];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { (void)a; return YES; }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)a { (void)a; return YES; }
- (void)applicationWillTerminate:(NSNotification *)n { (void)n; finish(); }

- (void)windowDidResize:(NSNotification *)n { (void)n; lay_out(); }
- (void)windowDidResignKey:(NSNotification *)n {
    (void)n;
    if (!closed) app_blur();
}
// A full screen has a shape of its own.
- (void)windowWillEnterFullScreen:(NSNotification *)n { (void)n; [window setResizeIncrements:NSMakeSize(1, 1)]; }
- (void)windowDidExitFullScreen:(NSNotification *)n { (void)n; [window setContentAspectRatio:NSMakeSize(INNER_WIDTH, INNER_HEIGHT)]; }

- (void)undo:(id)sender { (void)sender; app_undo(false); }
- (void)redo:(id)sender { (void)sender; app_undo(true); }

@end

// ---- the menu

static NSMenu *menu(NSMenu *bar, NSString *title) {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:@""];
    NSMenu *one = [[NSMenu alloc] initWithTitle:title];
    [item setSubmenu:one];
    [bar addItem:item];
    return one;
}

static void entry(NSMenu *to, NSString *title, const char *action, NSString *key, NSUInteger more) {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:title action:sel_registerName(action) keyEquivalent:key];
    [item setKeyEquivalentModifierMask:NSEventModifierFlagCommand | more];
    [to addItem:item];
}

static NSMenu *whole_menu(NSMenu **windows) {
    NSMenu *bar = [[NSMenu alloc] initWithTitle:@""], *m = menu(bar, @"drip");
    entry(m, @"About drip", "orderFrontStandardAboutPanel:", @"", 0);
    [m addItem:[NSMenuItem separatorItem]];
    entry(m, @"Hide drip", "hide:", @"h", 0);
    entry(m, @"Hide Others", "hideOtherApplications:", @"h", NSEventModifierFlagOption);
    entry(m, @"Show All", "unhideAllApplications:", @"", 0);
    [m addItem:[NSMenuItem separatorItem]];
    entry(m, @"Quit drip", "terminate:", @"q", 0);

    m = menu(bar, @"Edit");
    entry(m, @"Undo", "undo:", @"z", 0);
    entry(m, @"Redo", "redo:", @"z", NSEventModifierFlagShift);
    [m addItem:[NSMenuItem separatorItem]]; // these are for the names of files
    entry(m, @"Cut", "cut:", @"x", 0);
    entry(m, @"Copy", "copy:", @"c", 0);
    entry(m, @"Paste", "paste:", @"v", 0);
    entry(m, @"Select All", "selectAll:", @"a", 0);

    m = *windows = menu(bar, @"Window");
    entry(m, @"Minimize", "performMiniaturize:", @"m", 0);
    entry(m, @"Zoom", "performZoom:", @"", 0);
    entry(m, @"Enter Full Screen", "toggleFullScreen:", @"f", NSEventModifierFlagControl);
    entry(m, @"Close", "performClose:", @"w", 0);
    return bar;
}

int main(int count, char **words) {
    bool check = false;
    for (int i = 1; i < count; i++) check |= !strcmp(words[i], "--check");
    NSApplication *app = [NSApplication sharedApplication];
    DripProgram *drip = [[DripProgram alloc] init];
    drip->check = check;
    NSMenu *windows;
    [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    [app setMainMenu:whole_menu(&windows)];
    [app setWindowsMenu:windows];
    [app setDelegate:drip];
    // A Mac slows down programs it thinks nobody looks at, but somebody may be playing this one.
    [[[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical reason:@"playing"] retain];
    [app run];
    return 0;
}
