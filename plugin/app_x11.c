// drip's own window, sound and keyboards on Linux: X11 and ALSA. Both the sound servers of today
// play what ALSA gets.
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "app.h"
#include "icon/icon.h"
#include "version.h"
#include "window.h"

// ---- ALSA, which is only looked for when drip starts: without it drip is silent, but still there.
// Its headers would be one more thing to install, for a few numbers.

enum {
    PCM_PLAYBACK = 0, PCM_INTERLEAVED = 3, PCM_FLOAT = 14,
    SEQ_INPUT = 2, SEQ_DUPLEX = 3, SEQ_NONBLOCK = 1,
    PORT_READ = 1, PORT_WRITE = 2, PORT_SUBS_READ = 32, PORT_SUBS_WRITE = 64, PORT_NO_EXPORT = 128,
    PORT_KIND = 1 << 1 | 1 << 20, // MIDI, and a program
    RATE = 48000, FRAMES = 128,
};

typedef struct Address { unsigned char client, port; } Address;
typedef struct Event { unsigned char type, flags, tag, queue; unsigned time[2]; Address from, to; } Event; // how each one begins

#define ALSA(X) \
    X(int, snd_lib_error_set_handler, (void (*)(const char *, int, const char *, int, const char *, ...))) \
    X(int, snd_pcm_open, (void **, const char *, int, int)) \
    X(int, snd_pcm_set_params, (void *, int, int, unsigned, unsigned, int, unsigned)) \
    X(long, snd_pcm_writei, (void *, const void *, unsigned long)) \
    X(int, snd_pcm_recover, (void *, int, int)) \
    X(int, snd_pcm_close, (void *)) \
    X(int, snd_seq_open, (void **, const char *, int, int)) \
    X(int, snd_seq_close, (void *)) \
    X(int, snd_seq_client_id, (void *)) \
    X(int, snd_seq_set_client_name, (void *, const char *)) \
    X(int, snd_seq_create_simple_port, (void *, const char *, unsigned, unsigned)) \
    X(int, snd_seq_event_input, (void *, Event **)) \
    X(int, snd_seq_client_info_malloc, (void **)) \
    X(void, snd_seq_client_info_set_client, (void *, int)) \
    X(int, snd_seq_client_info_get_client, (const void *)) \
    X(const char *, snd_seq_client_info_get_name, (void *)) \
    X(int, snd_seq_query_next_client, (void *, void *)) \
    X(int, snd_seq_port_info_malloc, (void **)) \
    X(void, snd_seq_port_info_set_client, (void *, int)) \
    X(void, snd_seq_port_info_set_port, (void *, int)) \
    X(int, snd_seq_port_info_get_port, (const void *)) \
    X(unsigned, snd_seq_port_info_get_capability, (const void *)) \
    X(int, snd_seq_query_next_port, (void *, void *)) \
    X(int, snd_seq_port_subscribe_malloc, (void **)) \
    X(void, snd_seq_port_subscribe_set_sender, (void *, const Address *)) \
    X(void, snd_seq_port_subscribe_set_dest, (void *, const Address *)) \
    X(int, snd_seq_subscribe_port, (void *, void *)) \
    X(int, snd_seq_unsubscribe_port, (void *, void *)) \
    X(int, snd_midi_event_new, (size_t, void **)) \
    X(void, snd_midi_event_no_status, (void *, int)) \
    X(long, snd_midi_event_decode, (void *, unsigned char *, long, const Event *))

#define POINTER(result, name, arguments) result (*name) arguments;
static struct { ALSA(POINTER) } S;

static bool find_alsa(void) {
    void *library = dlopen("libasound.so.2", RTLD_NOW);
    if (!library) return false;
#define FIND(result, name, arguments) if (!(*(void **)&S.name = dlsym(library, #name))) return false;
    ALSA(FIND)
    return true;
}

static void say_nothing(const char *file, int line, const char *function, int error, const char *text, ...) {
    (void)file, (void)line, (void)function, (void)error, (void)text;
}

static bool have_alsa;

// ---- sound

static void doze(double seconds) {
    struct timespec t = {(time_t)seconds, (long)((seconds - (double)(time_t)seconds) * 1e9)};
    nanosleep(&t, NULL);
}

static void *play(void *nobody) {
    (void)nobody;
    struct sched_param first = {.sched_priority = 20};
    pthread_setschedparam(pthread_self(), SCHED_RR, &first); // many systems don't let us, and it works without
    unsigned wait = 20000; // how much sound is on its way, in millionths of a second
    for (;; doze(1)) {
        void *pcm;
        if (S.snd_pcm_open(&pcm, "default", PCM_PLAYBACK, 0) < 0) continue;
        if (S.snd_pcm_set_params(pcm, PCM_FLOAT, PCM_INTERLEAVED, 2, RATE, 1, wait) >= 0) {
            app_rate(RATE);
            double late = 0; // rises with each gap, and sinks with time
            for (;;) {
                float out[FRAMES * 2];
                app_sound(out, 2, FRAMES);
                const float *from = out;
                long left = FRAMES, n = 0;
                while (left > 0 && (n = S.snd_pcm_writei(pcm, from, (unsigned long)left)) >= 0) left -= n, from += n * 2;
                late = late > 0.002 ? late - 0.002 : 0;
                if (n >= 0) continue;
                if (S.snd_pcm_recover(pcm, (int)n, 1) < 0) break;
                if ((late += 1) > 3 && wait < 100000) { wait *= 2; break; } // this computer needs longer
            }
        }
        S.snd_pcm_close(pcm);
    }
    return NULL;
}

bool system_sound(void) {
    static bool started;
    pthread_t thread;
    if (!have_alsa || started) return started;
    return started = pthread_create(&thread, NULL, play, NULL) == 0; // it tries again by itself
}

// ---- keyboards

// One client hears them, on a thread of its own. The other asks what is there.
static struct {
    void *hears, *asks, *client, *port, *link, *decoder;
    Address me;
    Address found[APP_INPUTS], on[APP_INPUTS]; // what is there, and what we listen to
    int count;
    atomic_uint at[APP_INPUTS]; // the same as `on`, for the thread
} M;

static void *hear(void *nobody) {
    (void)nobody;
    for (Event *e;;) {
        int r = S.snd_seq_event_input(M.hears, &e);
        if (r < 0 && r != -ENOSPC) doze(0.05); // that one says that some were lost
        if (r < 0 || !e) continue;
        unsigned char bytes[256];
        long n = S.snd_midi_event_decode(M.decoder, bytes, sizeof bytes, e);
        unsigned from = (unsigned)e->from.client << 8 | e->from.port;
        for (int i = 0; n > 0 && i < APP_INPUTS; i++) if (from && atomic_load(&M.at[i]) == from) app_midi(i, bytes, (int)n);
    }
    return NULL;
}

static bool open_keyboards(void) {
    static bool tried, open;
    if (tried || !have_alsa) return open;
    tried = true;
    if (S.snd_seq_open(&M.hears, "default", SEQ_DUPLEX, 0) < 0) return false;
    if (S.snd_seq_open(&M.asks, "default", SEQ_DUPLEX, 0) < 0) return false;
    S.snd_seq_set_client_name(M.hears, "drip");
    S.snd_seq_set_client_name(M.asks, "drip looks around");
    int port = S.snd_seq_create_simple_port(M.hears, "play me", PORT_WRITE | PORT_SUBS_WRITE, PORT_KIND);
    M.me = (Address){(unsigned char)S.snd_seq_client_id(M.hears), (unsigned char)port};
    if (port < 0 || S.snd_midi_event_new(256, &M.decoder) < 0) return false;
    if (S.snd_seq_client_info_malloc(&M.client) < 0 || S.snd_seq_port_info_malloc(&M.port) < 0 || S.snd_seq_port_subscribe_malloc(&M.link) < 0) return false;
    S.snd_midi_event_no_status(M.decoder, 1);
    pthread_t thread;
    return open = pthread_create(&thread, NULL, hear, NULL) == 0;
}

int system_inputs(char names[APP_INPUTS][INNER_NAME]) {
    M.count = 0;
    if (!open_keyboards()) return 0;
    S.snd_seq_client_info_set_client(M.client, -1);
    while (M.count < APP_INPUTS && S.snd_seq_query_next_client(M.asks, M.client) >= 0) {
        int client = S.snd_seq_client_info_get_client(M.client);
        const char *name = S.snd_seq_client_info_get_name(M.client);
        // The system itself, and a loop that is always there.
        if (client == 0 || client == M.me.client || !name || !strncmp(name, "Midi Through", 12)) continue;
        S.snd_seq_port_info_set_client(M.port, client);
        S.snd_seq_port_info_set_port(M.port, -1);
        while (M.count < APP_INPUTS && S.snd_seq_query_next_port(M.asks, M.port) >= 0) {
            unsigned can = S.snd_seq_port_info_get_capability(M.port);
            if ((can & (PORT_READ | PORT_SUBS_READ)) != (PORT_READ | PORT_SUBS_READ) || can & PORT_NO_EXPORT) continue;
            M.found[M.count] = (Address){(unsigned char)client, (unsigned char)S.snd_seq_port_info_get_port(M.port)};
            snprintf(names[M.count++], INNER_NAME, "%s", name);
        }
    }
    return M.count;
}

static bool link_with(Address from, bool on) {
    S.snd_seq_port_subscribe_set_sender(M.link, &from);
    S.snd_seq_port_subscribe_set_dest(M.link, &M.me);
    int r = on ? S.snd_seq_subscribe_port(M.asks, M.link) : S.snd_seq_unsubscribe_port(M.asks, M.link);
    return r >= 0 || r == -EBUSY; // that one means that it already is
}

bool system_listen(int count, int picked) {
    bool all = true;
    for (int i = 0; i < APP_INPUTS; i++) {
        if (atomic_exchange(&M.at[i], 0)) link_with(M.on[i], false);
    }
    for (int i = 0; i < count && i < M.count; i++) {
        if (picked && picked != i + 1) continue;
        M.on[i] = M.found[i];
        atomic_store(&M.at[i], (unsigned)M.on[i].client << 8 | M.on[i].port);
        if (!link_with(M.on[i], true)) all = false;
    }
    return all;
}

// ---- the loop that the panel's window wants from its host

enum { LOOPS = 4 };
static struct { Steinberg_Linux_IEventHandler *handler; int fd; } FDS[LOOPS];
static struct { Steinberg_Linux_ITimerHandler *handler; double every, next; } TIMERS[LOOPS];

static Steinberg_uint32 SMTG_STDMETHODCALLTYPE one(void *p) { (void)p; return 1; }
static Steinberg_tresult SMTG_STDMETHODCALLTYPE loop_query(void *p, const Steinberg_TUID iid, void **out) {
    bool mine = !memcmp(iid, Steinberg_FUnknown_iid, 16) || !memcmp(iid, Steinberg_Linux_IRunLoop_iid, 16);
    *out = mine ? p : NULL;
    return mine ? Steinberg_kResultOk : Steinberg_kNoInterface;
}
static Steinberg_tresult SMTG_STDMETHODCALLTYPE loop_add_fd(void *p, Steinberg_Linux_IEventHandler *handler, Steinberg_Linux_FileDescriptor fd) {
    (void)p;
    for (int i = 0; i < LOOPS; i++) {
        if (FDS[i].handler) continue;
        FDS[i].handler = handler, FDS[i].fd = fd;
        return Steinberg_kResultOk;
    }
    return Steinberg_kResultFalse;
}
static Steinberg_tresult SMTG_STDMETHODCALLTYPE loop_drop_fd(void *p, Steinberg_Linux_IEventHandler *handler) {
    (void)p;
    for (int i = 0; i < LOOPS; i++) if (FDS[i].handler == handler) FDS[i].handler = NULL;
    return Steinberg_kResultOk;
}
static Steinberg_tresult SMTG_STDMETHODCALLTYPE loop_add_timer(void *p, Steinberg_Linux_ITimerHandler *handler, Steinberg_Linux_TimerInterval every) {
    (void)p;
    for (int i = 0; i < LOOPS; i++) {
        if (TIMERS[i].handler) continue;
        TIMERS[i].handler = handler, TIMERS[i].every = (double)every / 1000, TIMERS[i].next = 0;
        return Steinberg_kResultOk;
    }
    return Steinberg_kResultFalse;
}
static Steinberg_tresult SMTG_STDMETHODCALLTYPE loop_drop_timer(void *p, Steinberg_Linux_ITimerHandler *handler) {
    (void)p;
    for (int i = 0; i < LOOPS; i++) if (TIMERS[i].handler == handler) TIMERS[i].handler = NULL;
    return Steinberg_kResultOk;
}
static Steinberg_Linux_IRunLoopVtbl LOOP = {loop_query, one, one, loop_add_fd, loop_drop_fd, loop_add_timer, loop_drop_timer};
static Steinberg_Linux_IRunLoop loop = {&LOOP};

// ---- the window

static struct {
    Display *display;
    Window xid, frame; // `frame` holds the panel, in the middle where the window has another shape
    int width, height;
    uint32_t corner;
    bool down[256];
} W;

static volatile sig_atomic_t told_to_go;
static void go(int signal) { (void)signal; told_to_go = 1; }

static void lay_out(void) {
    int w = W.width, h = W.height;
    app_fit(&w, &h);
    XMoveResizeWindow(W.display, W.frame, (W.width - w) / 2, (W.height - h) / 2, (unsigned)w, (unsigned)h);
    app_resize(w, h);
}

void system_resize(int width, int height) {
    if (W.xid) XResizeWindow(W.display, W.xid, (unsigned)width, (unsigned)height);
}

static int place_of(unsigned code) {
    switch (code) {
        case 113: return 1;
        case 114: return 2;
        case 111: return 3;
        case 116: return 4;
    }
    return code >= 8 ? app_place(code - 8) : 0; // X adds 8 to the number the kernel gives
}

static void press(XKeyEvent *e, bool down) {
    bool again = down && W.down[e->keycode & 255];
    W.down[e->keycode & 255] = down;
    char text[8];
    KeySym sym = 0;
    int letter = XLookupString(e, text, sizeof text, &sym, NULL) == 1 ? (unsigned char)text[0] : 0, place = place_of(e->keycode);
    if (sym == XK_BackSpace || sym == XK_Delete) letter = 8;
    if (sym == XK_Return || sym == XK_KP_Enter) letter = 13;
    if (sym == XK_Escape) letter = 27;
    if (down && e->state & ControlMask) {
        int c = sym < 128 ? (int)(sym | 32) : place;
        if (c == 'z' || c == 'y') app_undo(c == 'y' || e->state & ShiftMask);
        if (c == 'q') told_to_go = 1;
        return;
    }
    if (down && e->state & (Mod1Mask | Mod4Mask)) return;
    app_key(place, letter < 127 ? letter : 0, down, again);
}

// How many pixels a dot of the design gets. Desktops say it by the size of letters.
static double scale_of(void) {
    const char *dpi = XGetDefault(W.display, "Xft", "dpi");
    double scale = dpi ? atof(dpi) / 96 : 1;
    return scale >= 0.5 && scale <= 4 ? scale : 1;
}

static void put_words(const char *name, const char *text) {
    XChangeProperty(W.display, W.xid, XInternAtom(W.display, name, False), XInternAtom(W.display, "UTF8_STRING", False), 8, PropModeReplace, (const unsigned char *)text, (int)strlen(text));
}

static bool open_window(void) {
    int screen = DefaultScreen(W.display), w, h;
    int wide = DisplayWidth(W.display, screen), high = DisplayHeight(W.display, screen);
    app_first_size(scale_of(), wide * 9 / 10, high * 8 / 10, &w, &h);
    W.width = w, W.height = h;
    W.xid = XCreateSimpleWindow(W.display, DefaultRootWindow(W.display), (wide - w) / 2, (high - h) / 2, (unsigned)w, (unsigned)h, 0, 0, 0);
    W.frame = XCreateSimpleWindow(W.display, W.xid, 0, 0, (unsigned)w, (unsigned)h, 0, 0, 0);
    XSetWindowBackgroundPixmap(W.display, W.frame, None);
    XSelectInput(W.display, W.xid, KeyPressMask | KeyReleaseMask | FocusChangeMask | StructureNotifyMask);

    XSizeHints *shape = XAllocSizeHints();
    shape->flags = PMinSize | PAspect | PSize;
    shape->width = w, shape->height = h;
    shape->min_width = 600, shape->min_height = 380;
    shape->min_aspect.x = shape->max_aspect.x = INNER_WIDTH;
    shape->min_aspect.y = shape->max_aspect.y = INNER_HEIGHT;
    XSetWMNormalHints(W.display, W.xid, shape);
    XFree(shape);
    XWMHints *hints = XAllocWMHints();
    hints->flags = InputHint | StateHint;
    hints->input = True, hints->initial_state = NormalState;
    XSetWMHints(W.display, W.xid, hints);
    XFree(hints);
    XClassHint class = {(char *)"drip", (char *)"drip"};
    XSetClassHint(W.display, W.xid, &class);
    XStoreName(W.display, W.xid, "drip");
    put_words("_NET_WM_NAME", "drip");
    static unsigned long icon[2 + ICON_SIZE * ICON_SIZE]; // X wants a long for each pixel
    icon[0] = icon[1] = ICON_SIZE;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++) icon[2 + i] = ICON[i];
    XChangeProperty(W.display, W.xid, XInternAtom(W.display, "_NET_WM_ICON", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)icon, 2 + ICON_SIZE * ICON_SIZE);
    long pid = getpid();
    XChangeProperty(W.display, W.xid, XInternAtom(W.display, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1);
    XkbSetDetectableAutoRepeat(W.display, True, NULL); // or a held key would be let go of all the time
    XMapWindow(W.display, W.frame);
    XSync(W.display, False); // the panel comes over a connection of its own
    if (!app_attach((void *)(uintptr_t)W.frame)) return false;
    XMapWindow(W.display, W.xid);
    XFlush(W.display);
    return true;
}

static void look_after_window(void) {
    // The room around the panel has the colour that is around the case.
    uint32_t c = app_corner() & 0xFFFFFF;
    if (c != W.corner) {
        W.corner = c;
        XSetWindowBackground(W.display, W.xid, (c & 0xFF) << 16 | (c & 0xFF00) | c >> 16);
        XClearWindow(W.display, W.xid);
    }
    static Atom gone;
    if (!gone) {
        gone = XInternAtom(W.display, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(W.display, W.xid, &gone, 1);
    }
    while (XPending(W.display)) {
        XEvent e;
        XNextEvent(W.display, &e);
        switch (e.type) {
            case KeyPress: press(&e.xkey, true); break;
            case KeyRelease: press(&e.xkey, false); break;
            case MappingNotify: XRefreshKeyboardMapping(&e.xmapping); break;
            case FocusOut:
                if (e.xfocus.mode == NotifyGrab || e.xfocus.detail == NotifyInferior) break;
                memset(W.down, 0, sizeof W.down);
                app_blur();
                break;
            case ConfigureNotify:
                if (e.xconfigure.window != W.xid || (e.xconfigure.width == W.width && e.xconfigure.height == W.height)) break;
                W.width = e.xconfigure.width, W.height = e.xconfigure.height;
                lay_out();
                break;
            case ClientMessage:
                if ((Atom)e.xclient.data.l[0] == gone) told_to_go = 1;
                break;
        }
    }
    XFlush(W.display);
}

int main(int count, char **words) {
    bool check = count > 1 && !strcmp(words[1], "--check");
    if (count > 1 && !check) {
        puts("drip " DRIP_VERSION ", a synthesizer. Start it without anything behind its name.\n  --check    only find out whether everything works");
        return strcmp(words[1], "--help") && strcmp(words[1], "--version");
    }
    W.display = XOpenDisplay(NULL);
    if (!W.display) {
        fputs("drip needs a screen: there is no X11 display here.\n", stderr);
        return 1;
    }
    signal(SIGINT, go), signal(SIGTERM, go), signal(SIGHUP, go), signal(SIGPIPE, SIG_IGN);
    have_alsa = find_alsa();
    if (have_alsa) S.snd_lib_error_set_handler(say_nothing); // it would write about every device it can't find
    else fputs("drip is silent: libasound.so.2 is missing.\n", stderr);
    if (!app_open(&loop, check) || !open_window()) {
        fputs("drip could not open its window.\n", stderr);
        return 1;
    }
    system_sound();
    while (!told_to_go && app_checked() < 0) {
        double now = window_seconds(), next = now + 1;
        for (int i = 0; i < LOOPS; i++) {
            if (!TIMERS[i].handler) continue;
            if (now >= TIMERS[i].next) {
                TIMERS[i].next = now + TIMERS[i].every;
                TIMERS[i].handler->lpVtbl->onTimer(TIMERS[i].handler);
                app_tick();
            }
            if (TIMERS[i].handler && TIMERS[i].next < next) next = TIMERS[i].next;
        }
        look_after_window();
        struct pollfd wait[LOOPS + 1] = {{.fd = ConnectionNumber(W.display), .events = POLLIN}};
        Steinberg_Linux_IEventHandler *whose[LOOPS + 1];
        nfds_t n = 1;
        for (int i = 0; i < LOOPS; i++) if (FDS[i].handler) wait[n] = (struct pollfd){.fd = FDS[i].fd, .events = POLLIN}, whose[n++] = FDS[i].handler;
        double left = next - window_seconds();
        poll(wait, n, left > 0 ? (int)(left * 1000) + 1 : 0);
        for (nfds_t i = 1; i < n; i++) if (wait[i].revents & POLLIN) whose[i]->lpVtbl->onFDIsSet(whose[i], wait[i].fd);
    }
    int result = check ? app_checked() : 0;
    app_close();
    XDestroyWindow(W.display, W.xid);
    XCloseDisplay(W.display);
    return result < 0 ? 1 : result;
}
