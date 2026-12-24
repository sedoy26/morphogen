#pragma once
#include <stdint.h>
void morph_init(int rate);
void morph_set(int id, int value);
int morph_get(int id);
void morph_layer_set(int l, int p, int value);
int morph_layer_get(int l, int p);
void morph_scene(int slot, int save);
void morph_capture(int bars, int solo);
void morph_undo(void);
void morph_midi(int status, int a, int b);
void morph_local(int n, int vel);
void morph_fx(int key, int down);
void morph_panic(void);
void morph_render(float *out, int frames);
void morph_sync(void); /* the second core's pending ensemble block back: before anything touches the engine */
float *morph_audio(void);
void morph_block(int frames);
uint16_t *morph_row(int y, int world, int tick, int energy, int color, int step, int effect);
extern int morph_step;   /* 2: every other pixel, compact, no screen effects (then morph_post on the whole row) */
extern int morph_budget; /* a picture's refinement (the deep zooms'), /256 */
void morph_post(int y, int st, int effect, uint16_t *row);
void morph_begin(int world, int tick, int energy, int color); /* a picture's setting up (morph_row's first call does it) */
int morph_fractal(int world);                        /* a camera fractal: morph_px gives its pixels one at a time */
uint16_t morph_px(int x, int y, int world, int measure); /* (after morph_begin: a pixel of that picture, packed, lit) */
uint16_t *morph_fine(void);                          /* the shared pool's 240 x 180 pixels (only a camera fractal's) */
int morph_pattern_get(int l, int i);
void morph_pattern_set(int l, int i, int d);
int morph_scene_get(int s, int field);
void morph_scene_set(int s, int field, int value);

void morph_convergence_preset(void);
const char *morph_preset_name(int s);
/* what a grid layer's ATTACK, RELEASE (s), LFO RATE (Hz), GATE (beats) value means, 0 .. 200 */
float morph_attack_s(int x);
float morph_release_s(int x);
float morph_lfo_hz(int x);
float morph_gate_beats(int x);
void morph_vis_tune(int speed, int react); /* the pictures' pace and their flashes' strength, 0 .. 100 (50 as before) */
