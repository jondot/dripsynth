#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "files.h"
#include "window.h" // for `window_seconds`

enum {
    MAIL = 1024,  // MIDI on its way to the sound
    STEP = 64,    // samples at once, so that a note is never far from where it belongs
    MOST = 1024,
};

typedef struct Letter { double at; unsigned char length, bytes[3]; } Letter; // no length: let go of every key

static struct {
    Inner in;
    bool check;

    // The sound. Whoever holds `busy` may touch the engine; the sound's thread never waits for it.
    atomic_flag busy;
    double rate;
    atomic_int rounds;           // counts the calls of `app_sound`
    int seen;
    double seen_at, filled;      // when it last counted, and up to when we made the sound ourselves
    _Atomic float loudest;
    atomic_int notes;            // how many came from keyboards

    Letter mail[MAIL];
    atomic_uint mail_in, mail_out;
    atomic_flag posting;         // more than one keyboard may write

    // What is plugged in. Bytes may come in pieces, so each keyboard has an unfinished message.
    char names[APP_INPUTS][INNER_NAME], wanted[INNER_NAME];
    int count, picked;
    bool deaf;                   // another program has one of them
    struct { unsigned char status, data[2]; int have; } ears[APP_INPUTS];

    atomic_bool changed;
    double looked, kept, stepped;
    int stage, verdict;
} A = {.busy = ATOMIC_FLAG_INIT, .posting = ATOMIC_FLAG_INIT, .rate = 48000, .verdict = -1};

// ---- what drip tells its host

static void on_nothing(void *who, uint32_t id) { (void)who, (void)id; }
static void on_move(void *who, uint32_t id, double value) { (void)who, (void)id, (void)value; atomic_store(&A.changed, true); }
static void on_changed(void *who) { (void)who; atomic_store(&A.changed, true); }
static void on_resize(void *who, int width, int height) { (void)who; system_resize(width, height); }
static void on_heard(void *who, int at, uint32_t id, double value) { (void)who, (void)at, (void)id, (void)value; atomic_store(&A.changed, true); }
static const Outer OUTER = {on_nothing, on_move, on_nothing, on_changed, on_resize, on_heard};

// ---- how it was last time

static void keep(void) {
    char path[PATH_ROOM];
    atomic_store(&A.changed, false);
    A.kept = window_seconds();
    if (A.check) return;
    size_t length;
    unsigned char *bytes = inner_save(&A.in, &length);
    if (bytes && file_own(path, NULL, "app.drip")) file_replace(path, bytes, length);
    free(bytes);
}

static void remember_input(void) {
    char path[PATH_ROOM];
    // A file has to have something in it.
    if (!A.check && file_own(path, NULL, "keyboard.txt")) file_replace(path, *A.wanted ? A.wanted : "\n", *A.wanted ? strlen(A.wanted) : 1);
}

static void recall(void) {
    char path[PATH_ROOM];
    size_t length;
    if (A.check) return;
    unsigned char *bytes = file_own(path, NULL, "app.drip") ? file_read(path, &length) : NULL;
    if (bytes) inner_load(&A.in, bytes, length);
    free(bytes);
    bytes = file_own(path, NULL, "keyboard.txt") ? file_read(path, &length) : NULL;
    if (bytes && length < INNER_NAME && *bytes != '\n') memcpy(A.wanted, bytes, length);
    free(bytes);
}

// ---- keyboards

static void post(const unsigned char *bytes, int length) {
    while (atomic_flag_test_and_set_explicit(&A.posting, memory_order_acquire)) {}
    unsigned in = atomic_load_explicit(&A.mail_in, memory_order_relaxed);
    if (in - atomic_load_explicit(&A.mail_out, memory_order_acquire) < MAIL) {
        Letter *l = &A.mail[in % MAIL];
        l->at = window_seconds();
        l->length = (unsigned char)length;
        if (length) memcpy(l->bytes, bytes, (size_t)length);
        atomic_store_explicit(&A.mail_in, in + 1, memory_order_release);
    }
    atomic_flag_clear_explicit(&A.posting, memory_order_release);
}

static int data_bytes(int status) {
    if (status < 0xF0) return (status & 0xE0) == 0xC0 ? 1 : 2;
    return status == 0xF2 ? 2 : status == 0xF1 || status == 0xF3 ? 1 : 0;
}

void app_midi(int input, const unsigned char *bytes, int length) {
    if (input < 0 || input >= APP_INPUTS) return;
    for (int i = 0; i < length; i++) {
        unsigned char b = bytes[i];
        if (b >= 0xF8) { post(&b, 1); continue; } // a clock may tick in the middle of anything
        if (b & 0x80) {
            A.ears[input].status = b, A.ears[input].have = 0;
            continue;
        }
        int status = A.ears[input].status, needs = data_bytes(status);
        if (!needs) continue; // a maker's own message, which means nothing here
        A.ears[input].data[A.ears[input].have++] = b;
        if (A.ears[input].have < needs) continue;
        unsigned char whole[3] = {(unsigned char)status, A.ears[input].data[0], A.ears[input].data[1]};
        A.ears[input].have = 0;
        if (status >= 0xF0) A.ears[input].status = 0; // the others go on without saying so again
        post(whole, 1 + needs);
    }
}

// Listens to what is there. The keyboard picked last is picked again when it comes back; until then
// any will do.
static void listen(void) {
    A.picked = 0;
    for (int i = 0; i < A.count; i++) if (*A.wanted && !strcmp(A.names[i], A.wanted) && !A.picked) A.picked = i + 1;
    memset(A.ears, 0, sizeof A.ears);
    A.deaf = !system_listen(A.count, A.picked);
    post(NULL, 0); // whatever a pulled cable was holding would sound for ever
    drip_inputs(A.in.component, (const char (*)[INNER_NAME])A.names, A.count, A.picked);
}

static void on_picked(void *who, int input) {
    (void)who;
    strcpy(A.wanted, input > 0 && input <= A.count ? A.names[input - 1] : "");
    remember_input();
    listen();
}

static void look_around(void) {
    char plain[APP_INPUTS][INNER_NAME], names[APP_INPUTS][INNER_NAME];
    memset(plain, 0, sizeof plain), memset(names, 0, sizeof names);
    int count = system_inputs(plain);
    // Two of the same kind need a number to tell them apart.
    for (int i = 0; i < count; i++) {
        int same = 1;
        for (int k = 0; k < i; k++) if (!strcmp(plain[k], plain[i])) same++;
        if (same > 1) snprintf(names[i], INNER_NAME, "%.*s %d", INNER_NAME - 4, plain[i], same & 15);
        else memcpy(names[i], plain[i], INNER_NAME);
    }
    if (count == A.count && !memcmp(names, A.names, sizeof names) && !A.deaf) return;
    memcpy(A.names, names, sizeof names);
    A.count = count;
    listen();
}

// ---- sound

// Makes `frames` of sound, which begin at `now`. What a keyboard sent has waited a little by then, so
// it goes where it would have been, all of it equally late.
static void make(float *out, int channels, int frames, double now) {
    float left[STEP], right[STEP], loudest = atomic_load_explicit(&A.loudest, memory_order_relaxed);
    float *outs[INNER_OUTS * 2] = {left, right};
    double from = now - frames / A.rate;
    unsigned at = atomic_load_explicit(&A.mail_out, memory_order_relaxed), in = atomic_load_explicit(&A.mail_in, memory_order_acquire);
    for (int n, done = 0; done < frames; done += n) {
        n = frames - done < STEP ? frames - done : STEP;
        double until = from + (done + n) / A.rate;
        for (; at != in && (A.mail[at % MAIL].at < until || done + n == frames); at++) {
            const Letter *l = &A.mail[at % MAIL];
            if (l->length) drip_bytes(A.in.component, l->bytes, l->length, l->at);
            else drip_quiet(A.in.component);
            int kind = l->length ? l->bytes[0] & 0xF0 : 0;
            if (kind == 0x90) atomic_fetch_add_explicit(&A.notes, 1, memory_order_relaxed);
            if (kind == 0xB0 || kind == 0xC0) atomic_store(&A.changed, true); // a knob or another sound
        }
        drip_bytes(A.in.component, NULL, 0, until);
        inner_block(&A.in, outs, NULL, n);
        bool made = inner_finish(&A.in);
        for (int i = 0; i < n; i++) {
            float a = made ? left[i] : 0, b = made ? right[i] : 0;
            if (fabsf(a) > loudest) loudest = fabsf(a);
            if (!out) continue;
            float *to = out + (done + i) * channels;
            if (channels == 1) { to[0] = 0.5f * (a + b); continue; }
            to[0] = a, to[1] = b;
            for (int c = 2; c < channels; c++) to[c] = 0;
        }
    }
    atomic_store_explicit(&A.mail_out, at, memory_order_release);
    atomic_store_explicit(&A.loudest, loudest, memory_order_relaxed);
}

void app_sound(float *out, int channels, int frames) {
    atomic_fetch_add(&A.rounds, 1);
    if (channels < 1 || frames < 1) return;
    if (atomic_flag_test_and_set_explicit(&A.busy, memory_order_acquire)) {
        memset(out, 0, (size_t)frames * (size_t)channels * sizeof *out);
        return;
    }
    make(out, channels, frames, window_seconds());
    atomic_flag_clear_explicit(&A.busy, memory_order_release);
}

static void take_over(void) { while (atomic_flag_test_and_set_explicit(&A.busy, memory_order_acquire)) {} }
static void hand_back(void) { atomic_flag_clear_explicit(&A.busy, memory_order_release); }

void app_rate(double rate) {
    if (!(rate >= 8000 && rate <= 768000)) return;
    take_over();
    if (rate != A.rate) {
        inner_stop(&A.in);
        A.rate = rate;
        inner_start(&A.in, rate, MOST);
    }
    hand_back();
}

// With no loudspeakers, or while they change, drip goes on playing for itself: its panel shows what
// the engine does, and would freeze without it.
static void play_on(double now) {
    int rounds = atomic_load(&A.rounds);
    if (rounds != A.seen) {
        A.seen = rounds;
        A.seen_at = A.filled = now;
        return;
    }
    if (now - A.seen_at < 0.5) return;
    if (now - A.filled > 0.1) A.filled = now - 0.1;
    if (atomic_flag_test_and_set_explicit(&A.busy, memory_order_acquire)) return;
    int frames = (int)((now - A.filled) * A.rate);
    if (frames > 0) make(NULL, 0, frames, now);
    A.filled += frames / A.rate;
    hand_back();
}

// ---- the window

bool app_open(void *run_loop, bool check) {
    A.check = check;
    if (!inner_open(&A.in, &OUTER, NULL)) return false;
    drip_alone(A.in.component, on_picked, NULL);
    A.in.run_loop = run_loop;
    recall();
    A.stepped = A.looked = A.kept = A.seen_at = A.filled = window_seconds();
    if (!inner_start(&A.in, A.rate, MOST) || !inner_view_open(&A.in)) return false;
    drip_inputs(A.in.component, (const char (*)[INNER_NAME])A.names, 0, 0);
    return true;
}

void app_close(void) {
    inner_view_close(&A.in);
    if (atomic_load(&A.changed)) keep();
    take_over(); // for good: the sound is silent from here on
    inner_stop(&A.in);
    inner_close(&A.in);
    drip_unload();
}

bool app_attach(void *parent) { return inner_view_attach(&A.in, parent); }

void app_fit(int *width, int *height) {
    int w = *width, h = *height;
    inner_view_fit(&A.in, width, height);
    // That keeps to a smallest size, and a full screen may be wider than the largest.
    if (*width > w) *width = w > 16 ? w : 16, *height = *width * INNER_HEIGHT / INNER_WIDTH;
    if (*height > h) *height = h > 16 ? h : 16, *width = *height * INNER_WIDTH / INNER_HEIGHT;
}

void app_first_size(double scale, int room_width, int room_height, int *width, int *height) {
    inner_view_scale(&A.in, scale);
    inner_view_size(&A.in, width, height);
    if (*width > room_width) *width = room_width;
    if (*height > room_height) *height = room_height;
    app_fit(width, height);
    inner_view_resize(&A.in, *width, *height);
}

void app_resize(int width, int height) {
    int w, h;
    inner_view_size(&A.in, &w, &h);
    if (w == width && h == height) return;
    inner_view_resize(&A.in, width, height);
    atomic_store(&A.changed, true);
}

uint32_t app_corner(void) { return drip_corner(A.in.component); }
int app_place(unsigned scan) {
    static const char ROWS[] = "\0\0" "1234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./\0\0\0 ";
    return scan < sizeof ROWS - 1 ? ROWS[scan] : 0;
}

void app_key(int place, int letter, bool down, bool again) { drip_press(A.in.component, place, letter, down, again); }
void app_undo(bool redo) { drip_undo(A.in.component, redo); }
void app_blur(void) { if (A.in.view) A.in.view->lpVtbl->onFocus(A.in.view, 0); }

// Plays a key, and sees whether it sounds and whether all that drip keeps comes back.
// Each step counts from when the one before it happened: on a slow computer the first
// picture can take seconds, and then the key would go down and up in the same instant.
static void check(double now) {
    static const double WAITS[] = {0.7, 0.8, 0.5};
    if (A.stage > 2 || now - A.stepped < WAITS[A.stage]) return;
    A.stepped = now;
    if (A.stage < 2) {
        app_key('a', 'a', A.stage == 0, false);
        A.stage++;
        return;
    }
    A.stage = 3;
    size_t one = 0, two = 0;
    take_over();
    unsigned char *first = inner_save(&A.in, &one);
    bool same = first && inner_load(&A.in, first, one);
    unsigned char *second = inner_save(&A.in, &two);
    hand_back();
    same = same && second && one == two && !memcmp(first, second, one);
    free(first), free(second);
    bool sounds = atomic_load(&A.loudest) > 0.01f, shows = (app_corner() & 0xFFFFFF) != 0x202020;
    printf("sound %s, %s\npicture %s\nmemory %s\nkeyboards %d, notes from them %d\n", sounds ? "ok" : "FAILED", atomic_load(&A.rounds) ? "played" : "but no loudspeaker here",
           shows ? "ok" : "FAILED", same ? "ok" : "FAILED", A.count, atomic_load(&A.notes));
    fflush(stdout);
    A.verdict = sounds && shows && same ? 0 : 1;
}

int app_checked(void) { return A.check ? A.verdict : -1; }

void app_tick(void) {
    double now = window_seconds();
    play_on(now);
    if (now - A.looked > 1) {
        A.looked = now;
        look_around();
        if (now - A.seen_at > 1) system_sound();
    }
    // Not at every move of a knob, but soon enough that a crash costs little.
    if (now - A.kept > 3 && atomic_load(&A.changed)) keep();
    if (A.check) check(now);
}
