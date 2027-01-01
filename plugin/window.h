// The plugin's picture in a host's window. drip.c draws it; one window_*.c per system shows it.
#ifndef DRIP_WINDOW_H
#define DRIP_WINDOW_H

#include <stdint.h>

typedef struct Editor Editor;
typedef struct Pane Pane;

typedef struct Drawn {
    const uint32_t *pixels; // one 0xAABBGGRR per pixel, no gaps between rows
    int width, height;
    const int32_t *rects; // x, y, width and height of each part that changed
    int count;
} Drawn;

// Each system's file has these.
Pane *window_open(Editor *editor, void *parent, void *run_loop, int width, int height);
void window_close(Pane *w);
void window_resize(Pane *w, int width, int height);
void window_cursor(Pane *w, int cursor); // 0 arrow, 1 finger, 2 grabbing hand
double window_seconds(void);
void window_letters(Pane *w, int wanted); // whether the panel waits for letters, which then come here
void window_ask(Pane *w, int kind, const char *name); // asks for a file to open for kind 0, or where to save
void window_drag(Pane *w, const char *path); // lets go of the panel and drags a file instead
int window_copy(Pane *w, const char *text); // puts it on the clipboard, 1 if that worked
extern const char *const WINDOW_TYPE;

// drip.c has these. Places are fractions of the window's width and height.
void editor_pointer(Editor *e, int kind, double x, double y, double delta, int fine);
void editor_blur(Editor *e);
Drawn editor_tick(Editor *e);            // draws the next frame, about 60 times a second
Drawn editor_picture(const Editor *e);   // the last frame again, all of it
int editor_key(Editor *e, int code, int shift, int shortcut, int down); // 1 if it was of use
void editor_file(Editor *e, int kind, const char *path); // what `window_ask` found, or 0 and a dropped file
void editor_density(Editor *e, double pixels_per_unit);

enum { POINTER_MOVE, POINTER_DOWN, POINTER_UP, POINTER_DOUBLE, POINTER_WHEEL };

#endif
