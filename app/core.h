#pragma once
#include <stdint.h>
uint16_t *morph_scratch(uint32_t *bytes);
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
extern const uint8_t *morph_need; /* 240 flags: only these pixels of the row (0: all), no screen effects */
extern int morph_budget; /* a picture's refinement (the deep zooms'), /256 */
void morph_post(int y, int st, int effect, uint16_t *row);
void morph_begin(int world, int tick, int energy, int color); /* a picture's setting up (morph_row's first call does it) */
int morph_fractal(int world);                        /* a camera fractal: morph_px gives its pixels one at a time */
uint16_t morph_px(int x, int y, int world, int measure); /* (after morph_begin: a pixel of that picture, packed, lit) */
/* the picture at the screen's resolution, two rows at a time (k 0 .. 89) into its buffer (blocks.inc); T: how far
 * pixels may differ and those between them be blended (0: never), in green's 64 steps. The pixels computed */
int morph_pair(int k, int T, int world, int tick, int energy, int color);
#define MORPH_BAND 968               /* the most four rows take, half words */
const uint16_t *morph_pic(int world); /* that buffer: 45 bands of four rows, one after the other */
uint32_t morph_pic_at(void);          /* where in it the next band goes */
const uint16_t *morph_unpack4(const uint16_t *in, uint16_t *px, int swap); /* a band's rows; swap: big-endian, as the
                                                                             * panel takes them. The next band */
/* the worlds drawn straight to the screen (direct.inc): a picture's setting up, then its rows, 0 .. 179 */
int morph_direct(int world);
int morph_whole(int world);       /* (it draws the bars' place too: rows -20 .. 219) */
int morph_direct_work(int world); /* (a slice of what a picture needs before its rows; 0: done) */
int morph_direct_be(int world, int want); /* before it: the rows in the panel's byte order? 1: they will be */
void morph_direct_begin(int world, int tick, int energy, int color);
void morph_direct_row(int yy, int world, uint16_t *out);
uint16_t *morph_fine(void);                          /* the shared pool's 240 x 180 pixels (only a camera fractal's) */
int morph_pattern_get(int l, int i);
void morph_pattern_set(int l, int i, int d);
int morph_scene_get(int s, int field);
void morph_scene_set(int s, int field, int value);

void morph_convergence_preset(void);
const char *morph_preset_name(int s);
/* what a grid layer's ATTACK, RELEASE (s), LFO RATE (Hz), GATE (beats) value means, 0 .. 250; the KEYS page's,
 * GLIDE's and the further LFOs', 0 .. 200 */
float morph_attack_s(int x);
float morph_release_s(int x);
float morph_lfo_hz(int x);
float morph_lfo2_hz(int x);
float morph_key_attack_s(int x);
float morph_key_decay_s(int x);
float morph_key_release_s(int x);
float morph_glide_s(int x);
float morph_gate_beats(int x);
void morph_vis_tune(int speed, int react); /* the pictures' pace and their flashes' strength, 0 .. 100 (50 as before) */
