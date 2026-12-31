// What app_mac.m uses besides audio.h and declarations.h, for building drip where Xcode isn't. On a
// Mac the real headers are used and this file is not.
#include <stdlib.h>

enum { kAudioUnitType_Output = 'auou', kAudioUnitSubType_DefaultOutput = 'def ', kAudioUnitManufacturer_Apple = 'appl' };
enum { kAudioUnitProperty_SetRenderCallback = 23, kAudioDevicePropertyBufferFrameSize = 'fsiz' };
typedef struct { AURenderCallback inputProc; void *inputProcRefCon; } AURenderCallbackStruct;
typedef struct OpaqueAudioComponent *AudioComponent;
AudioComponent AudioComponentFindNext(AudioComponent after, const AudioComponentDescription *what);
OSStatus AudioComponentInstanceNew(AudioComponent component, AudioComponentInstance *out);
OSStatus AudioComponentInstanceDispose(AudioComponentInstance instance);
OSStatus AudioUnitInitialize(AudioUnit unit);
OSStatus AudioUnitSetProperty(AudioUnit unit, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element, const void *data, UInt32 size);
OSStatus AudioUnitAddPropertyListener(AudioUnit unit, AudioUnitPropertyID id, AudioUnitPropertyListenerProc heard, void *who);
OSStatus AudioOutputUnitStart(AudioUnit unit);
OSStatus AudioOutputUnitStop(AudioUnit unit);

typedef UInt32 MIDIObjectRef, MIDIClientRef, MIDIPortRef, MIDIEndpointRef;
#pragma pack(push, 4)
typedef struct { UInt64 timeStamp; uint16_t length; UInt8 data[256]; } MIDIPacket;
typedef struct { UInt32 numPackets; MIDIPacket packet[1]; } MIDIPacketList;
#pragma pack(pop)
static inline MIDIPacket *MIDIPacketNext(const MIDIPacket *p) {
    uintptr_t end = (uintptr_t)&p->data[p->length];
#ifdef __aarch64__
    end = (end + 3) & ~(uintptr_t)3;
#endif
    return (MIDIPacket *)end;
}
typedef void (*MIDIReadProc)(const MIDIPacketList *list, void *who, void *input);
extern const CFStringRef kMIDIPropertyDisplayName;
OSStatus MIDIClientCreate(CFStringRef name, void (*notify)(const void *message, void *who), void *who, MIDIClientRef *out);
OSStatus MIDIInputPortCreate(MIDIClientRef client, CFStringRef name, MIDIReadProc read, void *who, MIDIPortRef *out);
OSStatus MIDIPortConnectSource(MIDIPortRef port, MIDIEndpointRef source, void *input);
OSStatus MIDIPortDisconnectSource(MIDIPortRef port, MIDIEndpointRef source);
unsigned long MIDIGetNumberOfSources(void);
MIDIEndpointRef MIDIGetSource(unsigned long i);
OSStatus MIDIObjectGetStringProperty(MIDIObjectRef object, CFStringRef id, CFStringRef *out);

enum {
    NSWindowStyleMaskTitled = 1, NSWindowStyleMaskClosable = 2, NSWindowStyleMaskMiniaturizable = 4,
    NSWindowStyleMaskResizable = 8, NSWindowStyleMaskFullScreen = 1 << 14,
    NSWindowTitleHidden = 1, NSBackingStoreBuffered = 2, NSWindowCollectionBehaviorFullScreenPrimary = 1 << 7,
    NSApplicationActivationPolicyRegular = 0, NSEventTypeKeyDown = 10, NSEventTypeKeyUp = 11, NSEventTypeFlagsChanged = 12,
};
#define NSActivityUserInitiatedAllowingIdleSystemSleep 0x00EFFFFFULL
#define NSActivityLatencyCritical 0xFF00000000ULL

@class NSNotification, NSMenu;
@protocol NSApplicationDelegate
@end
@protocol NSWindowDelegate
@end

@interface NSMenuItem : NSObject
- (id)initWithTitle:(NSString *)title action:(SEL)action keyEquivalent:(NSString *)key;
- (void)setKeyEquivalentModifierMask:(NSUInteger)mask;
- (void)setSubmenu:(NSMenu *)menu;
+ (NSMenuItem *)separatorItem;
@end

@interface NSMenu : NSObject
- (id)initWithTitle:(NSString *)title;
- (void)addItem:(NSMenuItem *)item;
@end

@interface NSApplication : NSResponder
+ (NSApplication *)sharedApplication;
- (void)setDelegate:(id<NSApplicationDelegate>)delegate;
- (BOOL)setActivationPolicy:(NSInteger)policy;
- (void)activateIgnoringOtherApps:(BOOL)yes;
- (void)setMainMenu:(NSMenu *)menu;
- (void)setWindowsMenu:(NSMenu *)menu;
- (void)run;
@end

@interface NSProcessInfo : NSObject
+ (NSProcessInfo *)processInfo;
- (id)beginActivityWithOptions:(uint64_t)options reason:(NSString *)reason;
@end

@interface NSColor : NSObject
+ (NSColor *)colorWithSRGBRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a;
@end

@interface NSScreen : NSObject
- (NSRect)visibleFrame;
@end

@interface NSEvent (Program)
- (NSUInteger)type;
- (unsigned short)keyCode;
- (BOOL)isARepeat;
@end

@interface NSWindow (Program)
+ (void)setAllowsAutomaticWindowTabbing:(BOOL)yes;
+ (NSRect)contentRectForFrameRect:(NSRect)frame styleMask:(NSUInteger)style;
- (id)initWithContentRect:(NSRect)rect styleMask:(NSUInteger)style backing:(NSUInteger)backing defer:(BOOL)later;
- (NSUInteger)styleMask;
- (NSScreen *)screen;
- (BOOL)isZoomed;
- (void)sendEvent:(NSEvent *)e;
- (void)setDelegate:(id<NSWindowDelegate>)delegate;
- (void)setTitle:(NSString *)title;
- (void)setTitleVisibility:(NSInteger)how;
- (void)setTitlebarAppearsTransparent:(BOOL)yes;
- (void)setReleasedWhenClosed:(BOOL)yes;
- (void)setRestorable:(BOOL)yes;
- (void)setBackgroundColor:(NSColor *)color;
- (void)setCollectionBehavior:(NSUInteger)behavior;
- (void)setContentAspectRatio:(NSSize)shape;
- (void)setContentMinSize:(NSSize)size;
- (void)setContentSize:(NSSize)size;
- (void)setResizeIncrements:(NSSize)size;
- (void)center;
- (void)makeKeyAndOrderFront:(id)sender;
@end

@interface NSView (Program)
- (void)setFrame:(NSRect)frame;
@end
