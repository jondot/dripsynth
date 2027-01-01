// The window on Linux: an X11 child of the host's window, woken by the host's own loop.
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "vst3_c_api.h"
#include "window.h"

const char *const WINDOW_TYPE = "X11EmbedWindowID";

// The newest fmodf would keep drip off systems older than 2023, so ask for the first one. The linker
// sends every call here.
#ifdef __GLIBC__
#ifdef __x86_64__
__asm__(".symver first_fmodf, fmodf@GLIBC_2.2.5");
#else
__asm__(".symver first_fmodf, fmodf@GLIBC_2.17");
#endif
float first_fmodf(float, float);
#else
float __real_fmodf(float, float);
#define first_fmodf __real_fmodf
#endif
float __wrap_fmodf(float a, float b);
float __wrap_fmodf(float a, float b) { return first_fmodf(a, b); }

extern char **environ;

// The words of XDND, which is how windows on Linux drag things to each other.
enum { AWARE, ENTER, POSITION, STATUS, LEAVE, DROP, FINISHED, SELECTION, TYPE_LIST, ACTION_COPY, URI_LIST, TARGETS, HERE, CLIPBOARD, UTF8, WORDS };
static const char *const NAMES[WORDS] = {
    "XdndAware", "XdndEnter", "XdndPosition", "XdndStatus", "XdndLeave", "XdndDrop", "XdndFinished", "XdndSelection",
    "XdndTypeList", "XdndActionCopy", "text/uri-list", "TARGETS", "DRIP_DROP",
    "CLIPBOARD", "UTF8_STRING",
};
enum { XDND = 5, PATHS = 4096, INPUTS = ExposureMask | PointerMotionMask | ButtonPressMask | ButtonReleaseMask | LeaveWindowMask };

struct Pane {
    // The host's loop calls these two when something arrives and every 16 ms.
    Steinberg_Linux_IEventHandlerVtbl *events;
    Steinberg_Linux_ITimerHandlerVtbl *timer;
    Steinberg_Linux_IRunLoop *loop;
    Editor *editor;
    Display *display;
    XID xid;
    GC gc;
    Cursor cursors[3];
    XImage *image;
    uint32_t *pixels; // the picture with red and blue swapped, as X wants it
    int room, cursor;
    int width, height;

    Bool typing;    // whether letters come here
    Window focus;   // who had them before
    int focus_back;

    // The program that shows the system's window for files, and what it has said so far.
    pid_t asker;
    int answer, kind;
    size_t said;
    char path[PATHS];

    // A file on its way out, or a drop on its way in.
    Atom words[WORDS];
    char *dragged; // its address, NULL when nothing is dragged
    Window over;   // the window below it that takes drops, or None
    int version;
    Bool asked, welcome, dropped; // whether an answer is due, whether it was yes, and whether the hand let go
    double dropped_at;
    Window from;
    int from_version;
    Bool ours;

    char *copied; // what the clipboard has of ours
};

double window_seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void paint(Pane *w, Drawn p) {
    if (!p.pixels) return;
    if (!w->image || w->image->width != p.width || w->image->height != p.height) {
        if (w->image) {
            w->image->data = NULL;
            XDestroyImage(w->image);
            w->image = NULL;
        }
        if (w->room < p.width * p.height) {
            uint32_t *more = realloc(w->pixels, (size_t)p.width * (size_t)p.height * 4);
            if (!more) return;
            w->pixels = more;
            w->room = p.width * p.height;
        }
        int screen = DefaultScreen(w->display);
        w->image = XCreateImage(w->display, DefaultVisual(w->display, screen), (unsigned)DefaultDepth(w->display, screen), ZPixmap, 0, (char *)w->pixels, (unsigned)p.width, (unsigned)p.height, 32, p.width * 4);
        if (!w->image) return;
    }
    for (int i = 0; i < p.count; i++) {
        const int32_t *r = p.rects + i * 4;
        int x1 = r[0] + r[2] > p.width ? p.width : r[0] + r[2];
        int y1 = r[1] + r[3] > p.height ? p.height : r[1] + r[3];
        if (x1 <= r[0] || y1 <= r[1]) continue;
        for (int y = r[1]; y < y1; y++) {
            const uint32_t *in = p.pixels + (size_t)y * (size_t)p.width;
            uint32_t *out = w->pixels + (size_t)y * (size_t)p.width;
            for (int x = r[0]; x < x1; x++) {
                uint32_t c = in[x];
                out[x] = (c & 0xFF00FF00) | (c & 0xFF) << 16 | (c >> 16 & 0xFF);
            }
        }
        XPutImage(w->display, w->xid, w->gc, w->image, r[0], r[1], r[0], r[1], (unsigned)(x1 - r[0]), (unsigned)(y1 - r[1]));
    }
    XFlush(w->display);
}

// Other programs' windows can go away at any moment. X ends a program that talks to one of those,
// here the whole host, unless it was told not to.
static int let_it_be(Display *d, XErrorEvent *e) { (void)d, (void)e; return 0; }
typedef int (*Complaint)(Display *, XErrorEvent *);
static Complaint careful(Pane *w) { XSync(w->display, False); return XSetErrorHandler(let_it_be); }
static void careless(Pane *w, Complaint before) { XSync(w->display, False); XSetErrorHandler(before); }

// ---- letters

void window_letters(Pane *w, int wanted) {
    if (!wanted == !w->typing) return;
    w->typing = wanted;
    Complaint before = careful(w);
    // Listen for keys only now: a window below the pointer that listens takes them from the host.
    XSelectInput(w->display, w->xid, INPUTS | (wanted ? KeyPressMask : 0));
    Window now;
    int back;
    XGetInputFocus(w->display, &now, &back);
    if (wanted) {
        if (now != w->xid) w->focus = now, w->focus_back = back;
        XSetInputFocus(w->display, w->xid, RevertToParent, CurrentTime);
    } else if (now == w->xid) {
        XSetInputFocus(w->display, w->focus, w->focus_back, CurrentTime);
    }
    careless(w, before);
}

static void press(Pane *w, XKeyEvent *e) {
    char text[8];
    KeySym sym = 0;
    int shortcut = (e->state & ControlMask) != 0;
    int c = XLookupString(e, text, sizeof text, &sym, NULL) == 1 ? (unsigned char)text[0] : 0;
    if (shortcut) c = sym < 128 ? (int)sym : 0;
    if (sym == XK_Return || sym == XK_KP_Enter) c = 13;
    if (e->state & (Mod1Mask | Mod4Mask) || c <= 0) return;
    editor_key(w->editor, c, (e->state & ShiftMask) != 0, shortcut, 1);
}

// ---- asking for a file

static Bool start(Pane *w, const char *const *args) {
    int ends[2];
    if (pipe2(ends, O_CLOEXEC) != 0) return False;
    posix_spawn_file_actions_t files;
    posix_spawnattr_t how;
    sigset_t none, usual;
    sigemptyset(&none);
    sigfillset(&usual);
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, ends[1], 1);
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    posix_spawnattr_setsigmask(&how, &none);
    posix_spawnattr_setsigdefault(&how, &usual);
    Bool runs = posix_spawnp(&w->asker, args[0], &files, &how, (char *const *)args, environ) == 0;
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&how);
    close(ends[1]);
    if (!runs) {
        close(ends[0]);
        w->asker = 0;
        return False;
    }
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
    w->answer = ends[0];
    w->said = 0;
    return True;
}

// Another program shows the window, so the host goes on meanwhile. No shell ever sees the name.
void window_ask(Pane *w, int kind, const char *name) {
    if (w->asker) return;
    char place[PATHS], option[PATHS + 16];
    const char *home = getenv("HOME");
    snprintf(place, sizeof place, "%s/%s", home ? home : "", name);
    snprintf(option, sizeof option, "--filename=%s", place);
    const char *zenity_open[] = {"zenity", "--file-selection", "--title=open", "--file-filter=sounds and songs | *.syx *.SYX *.drip *.dripsong", "--file-filter=all files | *", NULL};
    const char *zenity_save[] = {"zenity", "--file-selection", "--save", "--confirm-overwrite", "--title=save", option, NULL};
    const char *kdialog_open[] = {"kdialog", "--title", "open", "--getopenfilename", home ? home : "/", "*.syx *.SYX *.drip *.dripsong", NULL};
    const char *kdialog_save[] = {"kdialog", "--title", "save", "--getsavefilename", place, NULL};
    const char *desk = getenv("XDG_CURRENT_DESKTOP");
    Bool kde = desk && strstr(desk, "KDE");
    w->kind = kind;
    for (int i = 0; i < 2 && !w->asker; i++) start(w, (i == 0) == kde ? (kind ? kdialog_save : kdialog_open) : (kind ? zenity_save : zenity_open));
}

static void stop_asking(Pane *w) {
    close(w->answer);
    // A host may collect the programs that end by itself. Then the number is no longer ours.
    int how;
    if (waitpid(w->asker, &how, WNOHANG) == 0) {
        kill(w->asker, SIGKILL);
        waitpid(w->asker, &how, 0);
    }
    w->asker = 0;
}

// What it said is the path, and a new line.
static void listen(Pane *w) {
    if (!w->asker) return;
    ssize_t n;
    while ((n = read(w->answer, w->path + w->said, sizeof w->path - 1 - w->said)) > 0) w->said += (size_t)n;
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
    stop_asking(w);
    w->path[w->said] = 0;
    if (w->said && w->path[w->said - 1] == '\n') w->path[w->said - 1] = 0;
    if (w->path[0] == '/') editor_file(w->editor, w->kind, w->path);
}

// ---- dragging a file out

static void tell(Pane *w, Window to, int word, long b, long c, long d, long e) {
    XEvent m = {.xclient = {.type = ClientMessage, .display = w->display, .window = to, .message_type = w->words[word], .format = 32, .data.l = {(long)w->xid, b, c, d, e}}};
    XSendEvent(w->display, to, False, NoEventMask, &m);
}

// The version of XDND that a window speaks, or 0.
static int speaks(Pane *w, Window at) {
    Atom type;
    int format;
    unsigned long n = 0, rest;
    unsigned char *data = NULL;
    int version = 0;
    if (XGetWindowProperty(w->display, at, w->words[AWARE], 0, 1, False, XA_ATOM, &type, &format, &n, &rest, &data) == Success && n && format == 32) version = (int)*(long *)data;
    if (data) XFree(data);
    return version > XDND ? XDND : version;
}

static void end_drag(Pane *w) {
    free(w->dragged);
    w->dragged = NULL;
    w->over = None;
}

static void drop_now(Pane *w, Time when) {
    if (w->over && w->welcome) {
        tell(w, w->over, DROP, 0, (long)when, 0, 0);
        w->over = None; // it asks for the address when it wants it
    } else {
        if (w->over) tell(w, w->over, LEAVE, 0, 0, 0, 0);
        end_drag(w);
    }
}

static void drag_on(Pane *w, int x, int y, Time when) {
    Complaint before = careful(w);
    Window root = DefaultRootWindow(w->display), at = root, below = None, found = None;
    int version = 0, ax, ay;
    // The outermost window that takes drops passes them on to its own parts.
    while (!version && XTranslateCoordinates(w->display, root, at, x, y, &ax, &ay, &below) && below) {
        at = below;
        if (at == w->xid) break;
        version = speaks(w, at);
        if (version) found = at;
    }
    if (found != w->over) {
        if (w->over) tell(w, w->over, LEAVE, 0, 0, 0, 0);
        w->over = found;
        w->version = version;
        w->asked = w->welcome = False;
        if (found) tell(w, found, ENTER, (long)version << 24, (long)w->words[URI_LIST], 0, 0);
    }
    if (found && !w->asked) {
        tell(w, found, POSITION, 0, (long)x << 16 | y, (long)when, (long)w->words[ACTION_COPY]);
        w->asked = True;
    }
    careless(w, before);
}

void window_drag(Pane *w, const char *path) {
    if (w->dragged) return;
    size_t n = strlen(path);
    char *out = malloc(n * 3 + 10);
    if (!out) return;
    w->dragged = out;
    out += sprintf(out, "file://");
    for (; *path; path++) {
        unsigned char c = (unsigned char)*path;
        Bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/-_.~", c);
        out += sprintf(out, plain ? "%c" : "%%%02X", c);
    }
    strcpy(out, "\r\n");
    w->over = None;
    w->dropped = False;
    XSetSelectionOwner(w->display, w->words[SELECTION], w->xid, CurrentTime);
    editor_blur(w->editor); // the hand holds the file now
}

// Others ask for it when somebody pastes, for as long as this window is open.
int window_copy(Pane *w, const char *text) {
    char *copy = strdup(text);
    if (!copy) return 0;
    free(w->copied);
    w->copied = copy;
    XSetSelectionOwner(w->display, w->words[CLIPBOARD], w->xid, CurrentTime);
    return XGetSelectionOwner(w->display, w->words[CLIPBOARD]) == w->xid;
}

static void hand_over(Pane *w, XSelectionRequestEvent *q) {
    XEvent m = {.xselection = {.type = SelectionNotify, .display = w->display, .requestor = q->requestor, .selection = q->selection, .target = q->target, .property = None, .time = q->time}};
    Atom to = q->property ? q->property : q->target;
    Complaint before = careful(w);
    if (q->selection == w->words[CLIPBOARD]) {
        if (q->target == w->words[TARGETS] && w->copied) {
            XChangeProperty(w->display, q->requestor, to, XA_ATOM, 32, PropModeReplace, (unsigned char *)(Atom[]){w->words[TARGETS], w->words[UTF8], XA_STRING}, 3);
            m.xselection.property = to;
        } else if ((q->target == w->words[UTF8] || q->target == XA_STRING) && w->copied) {
            XChangeProperty(w->display, q->requestor, to, q->target, 8, PropModeReplace, (unsigned char *)w->copied, (int)strlen(w->copied));
            m.xselection.property = to;
        }
    } else if (q->target == w->words[TARGETS]) {
        XChangeProperty(w->display, q->requestor, to, XA_ATOM, 32, PropModeReplace, (unsigned char *)(Atom[]){w->words[TARGETS], w->words[URI_LIST]}, 2);
        m.xselection.property = to;
    } else if (q->target == w->words[URI_LIST] && w->dragged) {
        XChangeProperty(w->display, q->requestor, to, q->target, 8, PropModeReplace, (unsigned char *)w->dragged, (int)strlen(w->dragged));
        m.xselection.property = to;
    }
    XSendEvent(w->display, q->requestor, False, NoEventMask, &m);
    careless(w, before);
}

// ---- a file dropped here

static void *property(Pane *w, Window at, Atom name, long room, unsigned long *n) {
    Atom type;
    int format;
    unsigned long rest;
    unsigned char *data = NULL;
    *n = 0;
    if (XGetWindowProperty(w->display, at, name, 0, room, False, AnyPropertyType, &type, &format, n, &rest, &data) != Success) return NULL;
    return data;
}

static void entered(Pane *w, const long *l) {
    w->from = (Window)l[0];
    w->from_version = (int)(l[1] >> 24 & 255);
    w->ours = False;
    for (int i = 2; i < 5; i++) if ((Atom)l[i] == w->words[URI_LIST]) w->ours = True;
    if (!(l[1] & 1)) return;
    unsigned long n;
    Atom *types = property(w, w->from, w->words[TYPE_LIST], 256, &n);
    for (unsigned long i = 0; types && i < n; i++) if (types[i] == w->words[URI_LIST]) w->ours = True;
    if (types) XFree(types);
}

static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

// Takes the files of a list of addresses, one in each line.
static void received(Pane *w, const char *s) {
    for (int files = 0; *s && files < 64;) {
        char path[PATHS];
        size_t n = 0;
        Bool ours = strncmp(s, "file://", 7) == 0;
        if (ours) for (s += 7; *s && *s != '/' && *s != '\n'; s++) {} // the computer's name
        for (; *s && *s != '\r' && *s != '\n'; s++) {
            int c = (unsigned char)*s;
            if (c == '%' && digit(s[1]) >= 0 && digit(s[2]) >= 0) c = digit(s[1]) * 16 + digit(s[2]), s += 2;
            if (n < sizeof path - 1) path[n++] = (char)c;
        }
        while (*s == '\r' || *s == '\n') s++;
        path[n] = 0;
        if (ours && path[0] == '/') editor_file(w->editor, 0, path), files++;
    }
}

static void arrived(Pane *w, XSelectionEvent *e) {
    unsigned long n;
    char *list = e->property ? property(w, w->xid, w->words[HERE], 1 << 16, &n) : NULL;
    if (list) received(w, list); // X adds a zero at the end
    if (list) XFree(list);
    XDeleteProperty(w->display, w->xid, w->words[HERE]);
    if (w->from) tell(w, w->from, FINISHED, list != NULL, (long)(list ? w->words[ACTION_COPY] : None), 0, 0);
    w->from = None;
}

static void message(Pane *w, XClientMessageEvent *e) {
    const long *l = e->data.l;
    int word = 0;
    while (word < WORDS && w->words[word] != e->message_type) word++;
    if (e->format != 32) return;
    Complaint before = careful(w);
    if (word == ENTER) entered(w, l);
    if (word == LEAVE && (Window)l[0] == w->from) w->from = None;
    if (word == POSITION && (Window)l[0] == w->from) tell(w, w->from, STATUS, w->ours, 0, 0, w->ours ? (long)w->words[ACTION_COPY] : None);
    if (word == DROP && (Window)l[0] == w->from) {
        if (w->ours) XConvertSelection(w->display, w->words[SELECTION], w->words[URI_LIST], w->words[HERE], w->xid, w->from_version > 0 ? (Time)l[2] : CurrentTime);
        else tell(w, w->from, FINISHED, 0, None, 0, 0);
    }
    // And the answers to what we drag.
    if (word == STATUS && w->dragged && (Window)l[0] == w->over) {
        w->asked = False;
        w->welcome = l[1] & 1;
        if (w->dropped) drop_now(w, CurrentTime);
    }
    if (word == FINISHED && w->dragged && w->dropped) end_drag(w);
    careless(w, before);
}

static void drain(Pane *w) {
    // Not everyone answers.
    if (w->dragged && w->dropped && window_seconds() - w->dropped_at > 3) end_drag(w);
    while (XPending(w->display)) {
        XEvent e;
        XNextEvent(w->display, &e);
        double x = (double)e.xbutton.x / w->width, y = (double)e.xbutton.y / w->height;
        int fine = (e.xbutton.state & (ShiftMask | ControlMask)) != 0;
        switch (e.type) {
            case Expose:
                if (e.xexpose.count == 0) paint(w, editor_picture(w->editor));
                break;
            case MotionNotify:
                // Only the newest place matters.
                if (XEventsQueued(w->display, QueuedAlready)) {
                    XEvent next;
                    XPeekEvent(w->display, &next);
                    if (next.type == MotionNotify) break;
                }
                if (w->dragged && !w->dropped) drag_on(w, e.xmotion.x_root, e.xmotion.y_root, e.xmotion.time);
                else editor_pointer(w->editor, POINTER_MOVE, x, y, 0, fine);
                break;
            case ButtonPress:
                if (w->typing) w->typing = False, window_letters(w, 1); // they may have gone elsewhere
                if (e.xbutton.button == Button1) editor_pointer(w->editor, POINTER_DOWN, x, y, 0, fine);
                if (e.xbutton.button == Button4) editor_pointer(w->editor, POINTER_WHEEL, x, y, -100, fine);
                if (e.xbutton.button == Button5) editor_pointer(w->editor, POINTER_WHEEL, x, y, 100, fine);
                break;
            case ButtonRelease:
                if (w->dragged && !w->dropped && e.xbutton.button == Button1) {
                    Complaint before = careful(w);
                    w->dropped = True;
                    w->dropped_at = window_seconds();
                    if (!w->asked) drop_now(w, e.xbutton.time);
                    careless(w, before);
                } else if (e.xbutton.button == Button1) editor_pointer(w->editor, POINTER_UP, x, y, 0, fine);
                break;
            case LeaveNotify:
                if (!(e.xcrossing.state & Button1Mask)) editor_pointer(w->editor, POINTER_MOVE, -1, -1, 0, 0);
                break;
            case KeyPress: press(w, &e.xkey); break;
            case ClientMessage: message(w, &e.xclient); break;
            case SelectionRequest: hand_over(w, &e.xselectionrequest); break;
            case SelectionClear:
                if (e.xselectionclear.selection == w->words[CLIPBOARD]) free(w->copied), w->copied = NULL;
                break;
            case SelectionNotify: {
                Complaint before = careful(w);
                arrived(w, &e.xselection);
                careless(w, before);
                break;
            }
        }
    }
}

// The host never keeps these handlers longer than the window, so there is nothing to count.
static Steinberg_uint32 SMTG_STDMETHODCALLTYPE one(void *p) { (void)p; return 1; }

static Steinberg_tresult SMTG_STDMETHODCALLTYPE events_query(void *p, const Steinberg_TUID iid, void **out) {
    int mine = memcmp(iid, Steinberg_FUnknown_iid, 16) == 0 || memcmp(iid, Steinberg_Linux_IEventHandler_iid, 16) == 0;
    *out = mine ? p : NULL;
    return mine ? Steinberg_kResultOk : Steinberg_kNoInterface;
}
static void SMTG_STDMETHODCALLTYPE events_ready(void *p, Steinberg_Linux_FileDescriptor fd) {
    (void)fd;
    drain((Pane *)((char *)p - offsetof(Pane, events)));
}
static Steinberg_Linux_IEventHandlerVtbl EVENTS = {events_query, one, one, events_ready};

static Steinberg_tresult SMTG_STDMETHODCALLTYPE timer_query(void *p, const Steinberg_TUID iid, void **out) {
    int mine = memcmp(iid, Steinberg_FUnknown_iid, 16) == 0 || memcmp(iid, Steinberg_Linux_ITimerHandler_iid, 16) == 0;
    *out = mine ? p : NULL;
    return mine ? Steinberg_kResultOk : Steinberg_kNoInterface;
}
static void SMTG_STDMETHODCALLTYPE timer_tick(void *p) {
    Pane *w = (Pane *)((char *)p - offsetof(Pane, timer));
    drain(w);
    listen(w);
    paint(w, editor_tick(w->editor));
}
static Steinberg_Linux_ITimerHandlerVtbl TIMER = {timer_query, one, one, timer_tick};

Pane *window_open(Editor *editor, void *parent, void *run_loop, int width, int height) {
    if (!run_loop) return NULL; // without the host's loop nothing would ever move
    Steinberg_Linux_IRunLoop *loop = run_loop;
    Pane *w = calloc(1, sizeof *w);
    Display *display = w ? XOpenDisplay(NULL) : NULL;
    if (!display || DefaultDepth(display, DefaultScreen(display)) < 24) {
        if (display) XCloseDisplay(display);
        loop->lpVtbl->release(loop);
        free(w);
        return NULL;
    }
    w->events = &EVENTS;
    w->timer = &TIMER;
    w->loop = loop;
    w->editor = editor;
    w->display = display;
    w->width = width;
    w->height = height;
    w->xid = XCreateSimpleWindow(display, (XID)(uintptr_t)parent, 0, 0, (unsigned)width, (unsigned)height, 0, 0, 0);
    XSetWindowBackgroundPixmap(display, w->xid, None); // no flash of black between sizes
    XSelectInput(display, w->xid, INPUTS);
    XInternAtoms(display, (char **)NAMES, WORDS, False, w->words);
    Atom aware = XDND;
    XChangeProperty(display, w->xid, w->words[AWARE], XA_ATOM, 32, PropModeReplace, (unsigned char *)&aware, 1);
    long embed[2] = {0, 1};
    Atom info = XInternAtom(display, "_XEMBED_INFO", False);
    XChangeProperty(display, w->xid, info, info, 32, PropModeReplace, (unsigned char *)embed, 2);
    w->gc = XCreateGC(display, w->xid, 0, NULL);
    w->cursors[0] = XCreateFontCursor(display, XC_left_ptr);
    w->cursors[1] = XCreateFontCursor(display, XC_hand2);
    w->cursors[2] = XCreateFontCursor(display, XC_fleur);
    XMapWindow(display, w->xid);
    XFlush(display);
    loop->lpVtbl->registerEventHandler(loop, (Steinberg_Linux_IEventHandler *)&w->events, ConnectionNumber(display));
    loop->lpVtbl->registerTimer(loop, (Steinberg_Linux_ITimerHandler *)&w->timer, 16);
    return w;
}

void window_close(Pane *w) {
    window_letters(w, 0);
    if (w->asker) stop_asking(w);
    if (w->dragged && w->over) {
        Complaint before = careful(w);
        tell(w, w->over, LEAVE, 0, 0, 0, 0);
        careless(w, before);
    }
    end_drag(w);
    w->loop->lpVtbl->unregisterEventHandler(w->loop, (Steinberg_Linux_IEventHandler *)&w->events);
    w->loop->lpVtbl->unregisterTimer(w->loop, (Steinberg_Linux_ITimerHandler *)&w->timer);
    w->loop->lpVtbl->release(w->loop);
    if (w->image) {
        w->image->data = NULL;
        XDestroyImage(w->image);
    }
    for (int i = 0; i < 3; i++) XFreeCursor(w->display, w->cursors[i]);
    XFreeGC(w->display, w->gc);
    XDestroyWindow(w->display, w->xid);
    XCloseDisplay(w->display);
    free(w->pixels);
    free(w->copied);
    free(w);
}

void window_resize(Pane *w, int width, int height) {
    w->width = width;
    w->height = height;
    XResizeWindow(w->display, w->xid, (unsigned)width, (unsigned)height);
    XFlush(w->display);
}

void window_cursor(Pane *w, int cursor) {
    if (cursor == w->cursor || cursor < 0 || cursor > 2) return;
    w->cursor = cursor;
    XDefineCursor(w->display, w->xid, w->cursors[cursor]);
}
