// Files on the disk. Paths are UTF-8 on every system.
#ifndef DRIP_FILES_H
#define DRIP_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

enum { PATH_ROOM = 4096 };

unsigned char *file_read(const char *path, size_t *length); // NULL if it is missing, empty or huge; free it
bool file_write(const char *path, const void *bytes, size_t length);
bool file_replace(const char *path, const void *bytes, size_t length); // nobody ever sees half of it
// For a file that takes long to write: `aside` is where it grows, and it gets its own name at the end.
FILE *file_begin(const char *path, char aside[PATH_ROOM + 32]);
bool file_end(FILE *f, const char *aside, const char *path, bool good);
bool file_move(const char *path, const char *to); // unless there is something already
bool file_exists(const char *path);
unsigned long long file_changed(const char *path); // a number that differs after each change, 0 if it is missing
// The path of a file in the folder drip has for this person, which it makes if needed. `folder` is
// one inside that, or NULL.
bool file_own(char out[PATH_ROOM], const char *folder, const char *name);

// A thread that writes what takes long.
typedef struct Worker Worker;
Worker *worker_begin(void (*work)(void *), void *with); // NULL if the system has none to give
void worker_wait(Worker *w); // until it is done, and lets go of it

#endif
