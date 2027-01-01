// The few parts of the Mac's own headers that window_mac.m uses, for building drip where
// Xcode isn't. On a Mac the real headers are used and this file is not.
#include <objc/objc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef double CGFloat;
typedef struct CGPoint { CGFloat x, y; } CGPoint;
typedef struct CGSize { CGFloat width, height; } CGSize;
typedef struct CGRect { CGPoint origin; CGSize size; } CGRect;
typedef CGPoint NSPoint;
typedef CGSize NSSize;
typedef CGRect NSRect;
typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef double NSTimeInterval;

static inline NSRect NSMakeRect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return (NSRect){{x, y}, {w, h}}; }
static inline NSSize NSMakeSize(CGFloat w, CGFloat h) { return (NSSize){w, h}; }
#define NSZeroRect NSMakeRect(0, 0, 0, 0)

typedef struct CGColorSpace *CGColorSpaceRef;
typedef struct CGDataProvider *CGDataProviderRef;
typedef struct CGImage *CGImageRef;
typedef uint32_t CGBitmapInfo;
typedef const struct __CFString *CFStringRef;
enum { kCGImageAlphaNoneSkipLast = 5, kCGRenderingIntentDefault = 0 };
extern const CFStringRef kCGColorSpaceSRGB;
CGColorSpaceRef CGColorSpaceCreateWithName(CFStringRef name);
void CGColorSpaceRelease(CGColorSpaceRef space);
CGDataProviderRef CGDataProviderCreateWithData(void *info, const void *data, size_t size, void (*release)(void *, const void *, size_t));
void CGDataProviderRelease(CGDataProviderRef provider);
CGImageRef CGImageCreate(size_t width, size_t height, size_t bits, size_t bits_per_pixel, size_t row, CGColorSpaceRef space, CGBitmapInfo info, CGDataProviderRef data, const CGFloat *decode, bool smooth, int32_t intent);
void CGImageRelease(CGImageRef image);

enum {
    NSEventModifierFlagShift = 1 << 17,
    NSEventModifierFlagControl = 1 << 18,
    NSEventModifierFlagOption = 1 << 19,
    NSEventModifierFlagCommand = 1 << 20,
    NSDragOperationNone = 0,
    NSDragOperationCopy = 1,
    NSModalResponseOK = 1,
    NSTrackingMouseEnteredAndExited = 0x01,
    NSTrackingMouseMoved = 0x02,
    NSTrackingActiveAlways = 0x80,
    NSTrackingInVisibleRect = 0x200,
};

typedef NSUInteger NSDragOperation;
typedef NSInteger NSDraggingContext;
typedef NSInteger NSModalResponse;

@class NSString, NSDictionary, NSWindow, NSView, NSPasteboard, NSImage, NSDraggingSession;
extern NSString *const NSRunLoopCommonModes;
extern NSString *const NSPasteboardTypeFileURL;
extern NSString *const NSPasteboardTypeString;

__attribute__((objc_root_class))
@interface NSObject {
    Class isa;
}
+ (id)alloc;
- (id)init;
- (id)retain;
- (id)autorelease;
- (oneway void)release;
- (void)dealloc;
@end

@interface NSString : NSObject
+ (NSString *)stringWithUTF8String:(const char *)s;
- (const char *)UTF8String;
- (NSString *)lowercaseString;
- (NSUInteger)length;
- (unsigned short)characterAtIndex:(NSUInteger)i;
@end

@interface NSArray : NSObject
+ (NSArray *)arrayWithObject:(id)object;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)i;
@end

@interface NSURL : NSObject
+ (Class)class;
+ (NSURL *)fileURLWithPath:(NSString *)path;
- (BOOL)isFileURL;
- (BOOL)hasDirectoryPath;
- (NSString *)pathExtension;
- (const char *)fileSystemRepresentation;
@end

@interface NSPasteboard : NSObject
+ (NSPasteboard *)generalPasteboard;
- (NSInteger)clearContents;
- (BOOL)setString:(NSString *)text forType:(NSString *)type;
- (BOOL)canReadObjectForClasses:(NSArray *)classes options:(NSDictionary *)options;
- (NSArray *)readObjectsForClasses:(NSArray *)classes options:(NSDictionary *)options;
@end

@protocol NSDraggingInfo
- (NSPasteboard *)draggingPasteboard;
- (id)draggingSource;
@end

@protocol NSDraggingSource
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context;
@end

@interface NSDraggingItem : NSObject
- (id)initWithPasteboardWriter:(id)writer;
- (void)setDraggingFrame:(NSRect)frame contents:(id)contents;
@end

@interface NSWorkspace : NSObject
+ (NSWorkspace *)sharedWorkspace;
- (NSImage *)iconForFile:(NSString *)path;
@end

@interface NSSavePanel : NSObject
+ (NSSavePanel *)savePanel;
- (void)setNameFieldStringValue:(NSString *)name;
- (void)setDelegate:(id)delegate;
- (void)beginWithCompletionHandler:(void (^)(NSModalResponse answer))handler;
- (NSURL *)URL;
@end

@interface NSOpenPanel : NSSavePanel
+ (NSOpenPanel *)openPanel;
@end

@interface NSTimer : NSObject
+ (NSTimer *)timerWithTimeInterval:(NSTimeInterval)t target:(id)target selector:(SEL)selector userInfo:(id)info repeats:(BOOL)repeats;
- (void)invalidate;
@end

@interface NSRunLoop : NSObject
+ (NSRunLoop *)mainRunLoop;
- (void)addTimer:(NSTimer *)timer forMode:(NSString *)mode;
@end

@interface CALayer : NSObject
+ (id)layer;
- (void)setContents:(id)contents;
@end

@interface CATransaction : NSObject
+ (void)begin;
+ (void)commit;
+ (void)setDisableActions:(BOOL)disable;
@end

@interface NSCursor : NSObject
+ (NSCursor *)arrowCursor;
+ (NSCursor *)pointingHandCursor;
+ (NSCursor *)closedHandCursor;
- (void)set;
@end

@interface NSEvent : NSObject
+ (NSUInteger)pressedMouseButtons;
- (NSPoint)locationInWindow;
- (NSUInteger)modifierFlags;
- (NSString *)characters;
- (CGFloat)scrollingDeltaY;
- (BOOL)hasPreciseScrollingDeltas;
@end

@interface NSTrackingArea : NSObject
- (id)initWithRect:(NSRect)rect options:(NSUInteger)options owner:(id)owner userInfo:(NSDictionary *)info;
@end

@interface NSResponder : NSObject
- (void)keyDown:(NSEvent *)e;
@end

@interface NSView : NSResponder
- (id)initWithFrame:(NSRect)frame;
- (NSRect)bounds;
- (NSWindow *)window;
- (void)setFrameSize:(NSSize)size;
- (void)addSubview:(NSView *)view;
- (void)removeFromSuperview;
- (NSView *)superview;
- (void)registerForDraggedTypes:(NSArray *)types;
- (NSDraggingSession *)beginDraggingSessionWithItems:(NSArray *)items event:(NSEvent *)event source:(id<NSDraggingSource>)source;
- (NSPoint)convertPoint:(NSPoint)point fromView:(NSView *)view;
- (void)setLayer:(CALayer *)layer;
- (CALayer *)layer;
- (void)setWantsLayer:(BOOL)wants;
- (void)updateTrackingAreas;
- (void)addTrackingArea:(NSTrackingArea *)area;
- (void)removeTrackingArea:(NSTrackingArea *)area;
@end

@interface NSWindow : NSResponder
- (CGFloat)backingScaleFactor;
- (NSView *)contentView;
- (NSResponder *)firstResponder;
- (BOOL)makeFirstResponder:(NSResponder *)responder;
@end
