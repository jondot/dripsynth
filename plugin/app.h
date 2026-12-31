// drip as a program of its own. app.c is what a host would be; one app_*.c per system has the
// window, the sound and the keyboards.
#ifndef DRIP_APP_H
#define DRIP_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "inner.h"

enum { APP_INPUTS = 8 };

// app.c has these. All but the two for the sound belong to the thread of the window.
bool app_open(void *run_loop, bool check); // `check` is for `--check`, which only finds out whether all works
void app_close(void);
bool app_attach(void *parent);
void app_first_size(double scale, int room_width, int room_height, int *width, int *height); // before `app_attach`
void app_fit(int *width, int *height);    // the largest panel in this much room
void app_resize(int width, int height);
uint32_t app_corner(void);                // the colour for the room around the panel, 0xAABBGGRR
void app_tick(void);                      // about 60 times a second
int app_place(unsigned scan);              // the place of a key, by the number that keyboards of PCs give it
void app_key(int place, int letter, bool down, bool again); // see `drip_press`
void app_undo(bool redo);
void app_blur(void);
int app_checked(void);                    // for `--check`: -1 while it goes on, then what to exit with

void app_rate(double rate);               // before the first `app_sound` at that rate
void app_sound(float *out, int channels, int frames); // on the sound's own thread
void app_midi(int input, const unsigned char *bytes, int length); // on any thread; `input` counts from 0

// Each system's file has these.
bool system_sound(void);                  // starts the sound, again if it has stopped
int system_inputs(char names[APP_INPUTS][INNER_NAME]); // the keyboards that are plugged in
bool system_listen(int count, int picked); // to one of them or, for 0, to all; false if one of them is busy
void system_resize(int width, int height); // the panel wants this size

#endif
