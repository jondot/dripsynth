#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "files.h"

enum { BIGGEST = 16 << 20 }; // far more than any file of sounds has

enum { WORKER_STACK = 4 << 20 }; // some systems give a thread very little

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct { wchar_t text[PATH_ROOM]; } Wide;

static Wide wide(const char *path) {
    Wide w;
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w.text, PATH_ROOM)) w.text[0] = 0;
    return w;
}

static FILE *open_file(const char *path, bool write) { return _wfopen(wide(path).text, write ? L"wb" : L"rb"); }
static bool look(const char *path, struct _stat64 *s) { return _wstat64(wide(path).text, s) == 0; }
static void make_folder(const char *path) { CreateDirectoryW(wide(path).text, NULL); }
static bool move(const char *from, const char *to) {
    Wide a = wide(from), b = wide(to);
    return MoveFileExW(a.text, b.text, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static void file_remove(const char *path) { DeleteFileW(wide(path).text); }
static unsigned long process(void) { return GetCurrentProcessId(); }

static bool home(char out[PATH_ROOM]) {
    const wchar_t *data = _wgetenv(L"APPDATA");
    return data && *data && WideCharToMultiByte(CP_UTF8, 0, data, -1, out, PATH_ROOM, NULL, NULL) > 0;
}
#define stat _stat64
#else
#include <pthread.h>
#include <unistd.h>

static FILE *open_file(const char *path, bool write) { return fopen(path, write ? "wb" : "rb"); }
static bool look(const char *path, struct stat *s) { return stat(path, s) == 0; }
static void make_folder(const char *path) { mkdir(path, 0755); }
static bool move(const char *from, const char *to) { return rename(from, to) == 0; }
static void file_remove(const char *path) { unlink(path); }
static unsigned long process(void) { return (unsigned long)getpid(); }

static bool home(char out[PATH_ROOM]) {
    const char *me = getenv("HOME");
#ifdef __APPLE__
    const char *inside = "/Library/Application Support";
#else
    const char *data = getenv("XDG_DATA_HOME"), *inside = "/.local/share";
    if (data && *data == '/') me = data, inside = "";
#endif
    if (!me || *me != '/' || snprintf(out, PATH_ROOM, "%s%s", me, inside) >= PATH_ROOM) return false;
    // someone's first program ever may find none of these folders
    for (char *p = out + 1; *p; p++) {
        if (*p != '/') continue;
        *p = 0;
        make_folder(out);
        *p = '/';
    }
    make_folder(out);
    return true;
}
#endif

unsigned char *file_read(const char *path, size_t *length) {
    struct stat s;
    // a device or a pipe could keep us waiting for ever
    if (!look(path, &s) || (s.st_mode & S_IFMT) != S_IFREG || s.st_size <= 0 || s.st_size > BIGGEST) return NULL;
    FILE *f = open_file(path, false);
    if (!f) return NULL;
    unsigned char *bytes = malloc((size_t)s.st_size);
    *length = bytes ? fread(bytes, 1, (size_t)s.st_size, f) : 0;
    fclose(f);
    if (*length > 0) return bytes;
    free(bytes);
    return NULL;
}

bool file_write(const char *path, const void *bytes, size_t length) {
    FILE *f = open_file(path, true);
    if (!f) return false;
    bool all = fwrite(bytes, 1, length, f) == length && fflush(f) == 0;
#ifndef _WIN32
    all = all && fsync(fileno(f)) == 0;
#endif
    return fclose(f) == 0 && all;
}

bool file_replace(const char *path, const void *bytes, size_t length) {
    char fresh[PATH_ROOM + 32];
    snprintf(fresh, sizeof fresh, "%s.%lu", path, process());
    if (file_write(fresh, bytes, length) && move(fresh, path)) return true;
    file_remove(fresh);
    return false;
}

FILE *file_begin(const char *path, char aside[PATH_ROOM + 32]) {
    snprintf(aside, PATH_ROOM + 32, "%s.%lu", path, process());
    return file_exists(aside) ? NULL : open_file(aside, true);
}

bool file_end(FILE *f, const char *aside, const char *path, bool good) {
    good = fflush(f) == 0 && !ferror(f) && good;
    good = fclose(f) == 0 && good;
    if (good && move(aside, path)) return true;
    file_remove(aside);
    return false;
}

bool file_exists(const char *path) { struct stat s; return look(path, &s); }
bool file_move(const char *path, const char *to) { return !file_exists(to) && move(path, to); }

unsigned long long file_changed(const char *path) {
    struct stat s;
    if (!look(path, &s)) return 0;
    unsigned long long when = (unsigned long long)s.st_mtime * 1000003 + (unsigned long long)s.st_size;
    // Two drips may write within one second.
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExW(wide(path).text, GetFileExInfoStandard, &a)) when = when * 1000003 + a.ftLastWriteTime.dwLowDateTime;
#elif defined(__APPLE__)
    when = when * 1000003 + (unsigned long long)s.st_mtimespec.tv_nsec + s.st_ino;
#else
    when = when * 1000003 + (unsigned long long)s.st_mtim.tv_nsec + s.st_ino;
#endif
    return when ? when : 1;
}

bool file_own(char out[PATH_ROOM], const char *folder, const char *name) {
    char at[PATH_ROOM];
    if (!home(at)) return false;
    const char *inside[] = {"drip", folder};
    for (int i = 0; i < 2 && inside[i]; i++) {
        size_t n = strlen(at);
        if (snprintf(at + n, sizeof at - n, "/%s", inside[i]) >= (int)(sizeof at - n)) return false;
        make_folder(at);
    }
    return snprintf(out, PATH_ROOM, "%s/%s", at, name) < PATH_ROOM;
}

struct Worker {
    void (*work)(void *);
    void *with;
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
#endif
};

#ifdef _WIN32
static DWORD WINAPI worker(void *p) { Worker *w = p; w->work(w->with); return 0; }
static bool worker_start(Worker *w) {
    w->thread = CreateThread(NULL, WORKER_STACK, worker, w, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    return w->thread != NULL;
}
void worker_wait(Worker *w) { WaitForSingleObject(w->thread, INFINITE); CloseHandle(w->thread); free(w); }
#else
static void *worker(void *p) { Worker *w = p; w->work(w->with); return NULL; }
static bool worker_start(Worker *w) {
    pthread_attr_t how;
    if (pthread_attr_init(&how) != 0) return false;
    pthread_attr_setstacksize(&how, WORKER_STACK);
    bool runs = pthread_create(&w->thread, &how, worker, w) == 0;
    pthread_attr_destroy(&how);
    return runs;
}
void worker_wait(Worker *w) { pthread_join(w->thread, NULL); free(w); }
#endif

Worker *worker_begin(void (*work)(void *), void *with) {
    Worker *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->work = work, w->with = with;
    if (worker_start(w)) return w;
    free(w);
    return NULL;
}
