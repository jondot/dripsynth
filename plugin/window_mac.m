// The window on a Mac: a view inside the host's, whose layer shows the picture.
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "window.h"

#if __has_include(<Cocoa/Cocoa.h>)
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#else
#include "mac/declarations.h" // for building on another system, which has no Mac headers
#endif

const char *const WINDOW_TYPE = "NSView";

// Every plugin in a host shares one list of class names, so this one is long, and
// build.sh makes it another in each format.
@interface DripSynthEditorView_1 : NSView <NSDraggingSource> {
@public
    Editor *editor;
    NSTimer *timer;
    NSTrackingArea *area;
    CGColorSpaceRef space;
    int cursor;
    NSEvent *pressed;    // the last press, which a drag has to start from
    BOOL typing, asking; // whether letters come here, and whether the system's window for files is up
    NSResponder *before; // who had the letters
}
- (void)tick:(NSTimer *)t;
@end

struct Pane {
    DripSynthEditorView_1 *view;
};

double window_seconds(void) { return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW) * 1e-9; }

static void let_go(void *info, const void *data, size_t size) {
    (void)info, (void)size;
    free((void *)data);
}

static void point(DripSynthEditorView_1 *v, int kind, NSEvent *e, double delta) {
    if (!v->editor) return;
    NSPoint at = [v convertPoint:[e locationInWindow] fromView:nil];
    NSRect box = [v bounds];
    int fine = ([e modifierFlags] & (NSEventModifierFlagShift | NSEventModifierFlagCommand)) != 0;
    editor_pointer(v->editor, kind, at.x / box.size.width, 1 - at.y / box.size.height, delta, fine);
}

@implementation DripSynthEditorView_1

- (void)show {
    Drawn p = editor_picture(editor);
    if (!p.pixels) return;
    // The screen keeps a picture after we hand it over, and we draw on, so it gets a copy.
    size_t size = (size_t)p.width * (size_t)p.height * 4;
    void *copy = malloc(size);
    if (!copy) return;
    memcpy(copy, p.pixels, size);
    CGDataProviderRef data = CGDataProviderCreateWithData(NULL, copy, size, let_go);
    CGImageRef image = CGImageCreate((size_t)p.width, (size_t)p.height, 8, 32, (size_t)p.width * 4, space, (CGBitmapInfo)kCGImageAlphaNoneSkipLast, data, NULL, false, kCGRenderingIntentDefault);
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [[self layer] setContents:(id)image];
    [CATransaction commit];
    CGImageRelease(image);
    CGDataProviderRelease(data);
}

- (void)tick:(NSTimer *)t {
    (void)t;
    if (editor && editor_tick(editor).count > 0) [self show];
}

- (void)measure {
    NSWindow *w = [self window];
    if (editor && w) editor_density(editor, [w backingScaleFactor]);
}
- (void)viewDidMoveToWindow { [self measure]; }
- (void)viewDidChangeBackingProperties { [self measure]; }

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (area) {
        [self removeTrackingArea:area];
        [area release];
    }
    area = [[NSTrackingArea alloc] initWithRect:NSZeroRect
                                        options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect
                                          owner:self
                                       userInfo:nil];
    [self addTrackingArea:area];
}

- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)mouseDown:(NSEvent *)e {
    [pressed release];
    pressed = [e retain];
    if (typing) [[self window] makeFirstResponder:self]; // the letters may have gone elsewhere
    point(self, POINTER_DOWN, e, 0);
}
- (void)mouseUp:(NSEvent *)e { point(self, POINTER_UP, e, 0); }
- (void)mouseMoved:(NSEvent *)e { point(self, POINTER_MOVE, e, 0); }
- (void)mouseDragged:(NSEvent *)e { point(self, POINTER_MOVE, e, 0); }
- (void)mouseEntered:(NSEvent *)e { point(self, POINTER_MOVE, e, 0); }
- (void)mouseExited:(NSEvent *)e {
    (void)e;
    [[NSCursor arrowCursor] set];
    cursor = 0;
    if (editor && [NSEvent pressedMouseButtons] == 0) editor_pointer(editor, POINTER_MOVE, -1, -1, 0, 0);
}
- (void)scrollWheel:(NSEvent *)e {
    // A wheel counts lines, a trackpad counts points.
    double by = [e scrollingDeltaY] * ([e hasPreciseScrollingDeltas] ? 2 : 30);
    if (by != 0) point(self, POINTER_WHEEL, e, -by);
}

// Letters come here only while the panel waits for them. The rest of the time they are the host's.
- (BOOL)acceptsFirstResponder { return typing; }
- (void)keyDown:(NSEvent *)e {
    NSString *s = [e characters];
    NSUInteger held = [e modifierFlags];
    int c = [s length] == 1 ? [s characterAtIndex:0] : 0;
    if (c == 127) c = 8; // what the Mac calls the key that rubs out
    if (c == 3) c = 13;  // enter on the number pad
    BOOL other = (held & (NSEventModifierFlagControl | NSEventModifierFlagOption)) != 0;
    if (editor && c && !other && editor_key(editor, c, (held & NSEventModifierFlagShift) != 0, (held & NSEventModifierFlagCommand) != 0, 1)) return;
    [super keyDown:e];
}

// Files dropped here.
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info {
    return [info draggingSource] != self && [[info draggingPasteboard] canReadObjectForClasses:[NSArray arrayWithObject:[NSURL class]] options:nil] ? NSDragOperationCopy : NSDragOperationNone;
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)info {
    NSArray *all = [[info draggingPasteboard] readObjectsForClasses:[NSArray arrayWithObject:[NSURL class]] options:nil];
    BOOL took = NO;
    for (NSUInteger i = 0; i < [all count] && i < 64; i++) {
        NSURL *url = [all objectAtIndex:i];
        if (!editor || ![url isFileURL]) continue;
        editor_file(editor, 0, [url fileSystemRepresentation]);
        took = YES;
    }
    return took;
}

// Files dragged out.
- (NSDragOperation)draggingSession:(NSDraggingSession *)s sourceOperationMaskForDraggingContext:(NSDraggingContext)c { (void)s, (void)c; return NSDragOperationCopy; }

// Which files may be picked: folders, to look inside, and those with sounds.
- (BOOL)panel:(id)sender shouldEnableURL:(NSURL *)url {
    (void)sender;
    const char *end = [[[url pathExtension] lowercaseString] UTF8String];
    return [url hasDirectoryPath] || (end && (strcmp(end, "syx") == 0 || strcmp(end, "drip") == 0 || strcmp(end, "dripsong") == 0));
}

- (void)dealloc {
    [pressed release];
    [area release];
    CGColorSpaceRelease(space);
    [super dealloc];
}

@end

void window_letters(Pane *w, int wanted) {
    DripSynthEditorView_1 *v = w->view;
    NSWindow *window = [v window];
    if (!wanted == !v->typing || !window) return;
    v->typing = wanted != 0;
    if (wanted) {
        v->before = [window firstResponder];
        [window makeFirstResponder:v];
    } else if ([window firstResponder] == v) {
        // The one before may be gone by now, so ask the window whether it still has it.
        BOOL there = v->before == window || [[window contentView] superview] == v->before;
        for (NSView *up = [v superview]; up && !there; up = [up superview]) there = up == v->before;
        [window makeFirstResponder:there ? v->before : nil];
    }
}

// The window for files opens beside the host, which goes on. It keeps the view until it is done.
void window_ask(Pane *w, int kind, const char *name) {
    DripSynthEditorView_1 *v = w->view;
    if (v->asking) return;
    v->asking = YES;
    if (kind) {
        NSSavePanel *panel = [NSSavePanel savePanel];
        [panel setNameFieldStringValue:[NSString stringWithUTF8String:name]];
        [panel beginWithCompletionHandler:^(NSModalResponse answer) {
            v->asking = NO;
            if (answer == NSModalResponseOK && v->editor) editor_file(v->editor, kind, [[panel URL] fileSystemRepresentation]);
        }];
        return;
    }
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    [panel setDelegate:(id)v];
    [panel beginWithCompletionHandler:^(NSModalResponse answer) {
        [panel setDelegate:nil];
        v->asking = NO;
        if (answer == NSModalResponseOK && v->editor) editor_file(v->editor, 0, [[panel URL] fileSystemRepresentation]);
    }];
}

int window_copy(Pane *w, const char *text) {
    (void)w;
    NSPasteboard *board = [NSPasteboard generalPasteboard];
    [board clearContents];
    return [board setString:[NSString stringWithUTF8String:text] forType:NSPasteboardTypeString];
}

void window_drag(Pane *w, const char *path) {
    DripSynthEditorView_1 *v = w->view;
    if (!v->pressed || !([NSEvent pressedMouseButtons] & 1)) return;
    NSString *where = [NSString stringWithUTF8String:path];
    NSDraggingItem *item = [[NSDraggingItem alloc] initWithPasteboardWriter:[NSURL fileURLWithPath:where]];
    NSPoint at = [v convertPoint:[v->pressed locationInWindow] fromView:nil];
    [item setDraggingFrame:NSMakeRect(at.x - 16, at.y - 16, 32, 32) contents:[[NSWorkspace sharedWorkspace] iconForFile:where]];
    [v beginDraggingSessionWithItems:[NSArray arrayWithObject:item] event:v->pressed source:v];
    [item release];
    editor_blur(v->editor); // the hand holds the file now
}

Pane *window_open(Editor *editor, void *parent, void *run_loop, int width, int height) {
    (void)run_loop;
    Pane *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    DripSynthEditorView_1 *v = [[DripSynthEditorView_1 alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
    v->editor = editor;
    v->space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    [v setLayer:[CALayer layer]];
    [v setWantsLayer:YES];
    w->view = v;
    [v registerForDraggedTypes:[NSArray arrayWithObject:NSPasteboardTypeFileURL]];
    [(NSView *)parent addSubview:v];
    v->timer = [[NSTimer timerWithTimeInterval:1.0 / 60 target:v selector:@selector(tick:) userInfo:nil repeats:YES] retain];
    // The common modes keep it going while a menu is open or a knob is held.
    [[NSRunLoop mainRunLoop] addTimer:v->timer forMode:NSRunLoopCommonModes];
    return w;
}

void window_close(Pane *w) {
    DripSynthEditorView_1 *v = w->view;
    window_letters(w, 0);
    [v->timer invalidate];
    [v->timer release];
    v->editor = NULL;
    [v removeFromSuperview];
    [v release];
    free(w);
}

void window_resize(Pane *w, int width, int height) { [w->view setFrameSize:NSMakeSize(width, height)]; }

void window_cursor(Pane *w, int cursor) {
    if (cursor == w->view->cursor) return;
    w->view->cursor = cursor;
    [cursor == 1 ? [NSCursor pointingHandCursor] : cursor == 2 ? [NSCursor closedHandCursor] : [NSCursor arrowCursor] set];
}
