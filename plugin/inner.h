// drip.c is written the way VST3 wants it. This drives it for the other formats, so that clap.c and
// au.c only have to translate.
#ifndef DRIP_INNER_H
#define DRIP_INNER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "vst3_c_api.h"

enum {
    INNER_ROOM = 256,                           // things that happen between two calls of drip's `process`
    INNER_OUTS = 12,                            // the main output and one for each kind of drum
    INNER_WIDTH = 1200, INNER_HEIGHT = 760,     // the panel's shape
    INNER_NAME = 64,
};

// What the other format does when drip has news. Only `heard` is called while sound is made.
typedef struct Outer {
    void (*begin)(void *who, uint32_t id); // a hand takes a knob of the panel
    void (*move)(void *who, uint32_t id, double value);
    void (*end)(void *who, uint32_t id);
    void (*changed)(void *who); // something that a host can't automate
    void (*resize)(void *who, int width, int height);
    void (*heard)(void *who, int at, uint32_t id, double value); // MIDI moved a knob
} Outer;

typedef struct Param {
    uint32_t id;
    char name[INNER_NAME], group[INNER_NAME];
    int steps;   // how many steps from the lowest to the highest, 0 for a smooth one
    double rest; // where it is at first, from 0 to 1 like every value here
    bool hidden, automates;
} Param;

typedef struct Inner {
    Steinberg_Vst_IComponent *component;
    Steinberg_Vst_IAudioProcessor *processor;
    Steinberg_Vst_IEditController *controller;
    Steinberg_IPlugView *view;
    const Outer *outer;
    void *who;
    void *run_loop; // a Steinberg_Linux_IRunLoop for the window, on Linux
    double rate;
    int *params, param_count; // which of drip's parameters a host may see, without those that carry MIDI

    // What drip holds of the host is a pointer to one of these.
    Steinberg_Vst_IComponentHandlerVtbl *handler;
    Steinberg_Vst_IComponentHandler2Vtbl *handler2;
    Steinberg_IPlugFrameVtbl *frame;
    Steinberg_Vst_IParameterChangesVtbl *changes, *told;
    Steinberg_Vst_IParamValueQueueVtbl *telling;
    Steinberg_Vst_IEventListVtbl *events;
    uint32_t telling_id;

    // The block that is being made: up to `done` it is.
    float *outs[INNER_OUTS * 2], *side[2];
    int done, frames;
    struct Steinberg_Vst_ProcessContext time;
    struct Move { Steinberg_Vst_IParamValueQueueVtbl *queue; uint32_t id; int at; double value; } moves[INNER_ROOM];
    struct Steinberg_Vst_Event notes[INNER_ROOM];
    int move_count, note_count;
} Inner;

bool inner_open(Inner *in, const Outer *outer, void *who);
void inner_close(Inner *in);

bool inner_param(Inner *in, int index, Param *out);
bool inner_known(Inner *in, uint32_t id);
int inner_steps(Inner *in, uint32_t id);
double inner_get(Inner *in, uint32_t id);
void inner_set(Inner *in, uint32_t id, double value); // while no sound is made
bool inner_text(Inner *in, uint32_t id, double value, char *out, size_t room);
bool inner_value(Inner *in, uint32_t id, const char *text, double *out);
void inner_out_name(Inner *in, int out, char name[INNER_NAME]);

unsigned char *inner_save(Inner *in, size_t *length); // free it
bool inner_load(Inner *in, const void *bytes, size_t length);

bool inner_start(Inner *in, double rate, int most); // before the first block
void inner_stop(Inner *in);
void inner_hush(Inner *in); // ends every sound, echoes too
void inner_use_out(Inner *in, int out, bool on); // a drum with its own output leaves the main one
void inner_use_side(Inner *in, bool on);

// One block: first where its sound goes and how the song stands, then what happens in it, in the
// order of time, and then `inner_finish`. Channels that aren't there are NULL.
void inner_block(Inner *in, float *const outs[INNER_OUTS * 2], float *const side[2], int frames);
void inner_time(Inner *in, double tempo, bool knows_beat, double beat, bool playing); // 0 for no tempo
void inner_turn(Inner *in, int at, uint32_t id, double value);
void inner_note(Inner *in, int at, int channel, int key, double velocity); // 0 lets go of it
void inner_pressure(Inner *in, int at, int channel, int key, double value);
void inner_midi(Inner *in, int at, int status, int first, int second);
void inner_until(Inner *in, int at); // makes the sound up to there, before another `inner_time`
bool inner_finish(Inner *in);

bool inner_view_open(Inner *in);
void inner_view_close(Inner *in);
bool inner_view_attach(Inner *in, void *parent);
void inner_view_size(Inner *in, int *width, int *height);
void inner_view_fit(Inner *in, int *width, int *height); // the nearest size with the panel's shape
void inner_view_resize(Inner *in, int width, int height);
void inner_view_scale(Inner *in, double scale);

// drip.c has these.
void drip_is_inner(Steinberg_Vst_IComponent *component); // its panel has to show by itself what a host moves
enum { DRIP_PICK = 0x7fffff00 }; // turn this to a sound of the factory, and all its knobs come with it
void drip_hush(Steinberg_Vst_IComponent *component);
bool drip_carries_midi(uint32_t id);
void drip_put(Steinberg_Vst_IComponent *component, uint32_t id, double value); // at any time, from any thread
void drip_pick(Steinberg_Vst_IComponent *component, double value); // another sound with all its knobs, while no sound is made
void drip_unload(void);

// And these for app.c, where drip is a program of its own.
void drip_alone(Steinberg_Vst_IComponent *component, void (*picked)(void *who, int input), void *who); // 0 is all of them
void drip_inputs(Steinberg_Vst_IComponent *component, const char (*names)[INNER_NAME], int count, int picked); // the keyboards
void drip_bytes(Steinberg_Vst_IComponent *component, const unsigned char *bytes, size_t length, double time); // MIDI, between two blocks
void drip_quiet(Steinberg_Vst_IComponent *component); // lets go of every key a keyboard holds, between two blocks
// `place` is a key by where it is, as the sign it has on an American keyboard, or 1 to 4 for the
// arrows. `letter` is what it writes, or 8, 13 and 27. 0 is one that drip doesn't know.
bool drip_press(Steinberg_Vst_IComponent *component, int place, int letter, bool down, bool again);
void drip_undo(Steinberg_Vst_IComponent *component, bool redo);
uint32_t drip_corner(Steinberg_Vst_IComponent *component); // the colour around the case, 0xAABBGGRR

#endif
