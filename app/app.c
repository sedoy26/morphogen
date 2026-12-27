/* SPDX-License-Identifier: MPL-2.0 */
/* MORPHOGEN on fm1-base: the panel, the screen, the session in flash and the load governor around the engine
 * (core.c, compiled apart at -O2). Part of the unity build (device/unity.c, host/plat_host.c), after the platform:
 * gfx.c and announce.c are in scope.
 *
 * Threads: the engine belongs to the audio interrupt (app_render). The UI never calls it while audio runs: it posts
 * commands to a single-producer single-consumer ring that the render drains before each block, and reads a snapshot
 * the render publishes after each block. The visual worlds (morph_row) read only plain ints of the engine: a torn
 * read draws a pixel wrong for one frame, nothing more. */
#include "core.h"
#include <stddef.h>

/* the engine's control ids (core.c) */
enum {
    G_ACT, G_EVO, G_COLOR, G_SPACE, G_BPM, G_ROOT, G_EXT, G_RUN, G_MASK, G_SEED, G_FOCUS, G_VOL, G_FREEZE, G_SCENE,
    G_CHAN, G_CMD, G_STEP, G_FX, G_CLOCK, G_SCALE = 24, G_CHORD = 25, G_ARM = 26, G_CAPTURE = 27, G_QUEUED = 28,
    G_SWING = 29, G_FORM = 32, G_FORM_RAW = 33, G_COHERE = 35, G_COHERENCE = 50, G_STATS = 51, G_CAP = 60,
    G_ACTIVE = 61, G_CVCAP_SET = 61, G_TOGGLE = 62, G_SYNC = 63, G_KEYMOVE = 64, G_ARP = 65, G_CVCAP = 66, G_SHARE_SET = 66, G_SICK = 67, G_N = 138
};
enum {
    L_MACHINE, L_GEN, L_MODE, L_LEVEL, L_PAN, L_LENGTH, L_HITS, L_ROTATE, L_PROB, L_RANGE, L_ATTACK, L_RELEASE,
    L_INDEX, L_RATIO, L_FEEDBACK, L_DETUNE, L_DELAY, L_REVERB, L_LFO_RATE, L_LFO_DEPTH, L_LFO_SHAPE, L_LFO_TARGET,
    L_GATE, L_MUTATION, L_LOCK, L_CUTOFF, L_RESO, L_BLOOM, L_DRIVE, L_OCTAVE, L_WIDTH, L_N
};
enum { FX_SIZE, FX_DAMP, FX_MIX, FX_TIME, FX_FDBK, FX_MOD, FX_HAAS, FX_TARTINI, FX_DEUTSCH, FX_DOPPLER, FX_KSND,
       FX_DENSITY, FX_TENSION, FX_SPREAD, FX_ELR, FX_ELD, FX_KA = 16, FX_KD, FX_KS, FX_KR, FX_PRATE, FX_PLEN, FX_PDENS, FX_PLEVEL,
       FX_FSHAPE, FX_FSPAN, FX_FSTRAY, FX_FACCENT, FX_HOFTEN, FX_HLEN, FX_HRANGE, FX_HANSWER, FX_SPE, FX_SPH, FX_SKE,
       FX_SKH, FX_DENS, FX_MEM, FX_TENS, FX_DIR, FX_DSTATE, FX_DPACE, FX_DDEPTH, FX_SECOND, FX_SIL, FX_LANES, FX_VARY, FX_LSND,
       FX_L2 = 48, FX_WAVE = 64, FX_WLEVEL, FX_WMOTION, FX_WTONE, FX_N };   /* morph_get/set 70 + i (core.c) */
#define G_FXP 70
#define GEN_CONVERGE 9
#define SCENE_FIELDS (32 + 4 * L_N + 128 + FX_N)

/* ------------------------------------------------------------------ commands, UI -> render --- */
enum { C_SET, C_LAYER, C_LOCAL, C_FX, C_PANIC, C_SCENE, C_STORE, C_CAPTURE, C_UNDO, C_CONVERGE, C_PERF, C_MASTER };
typedef struct {
    uint8_t kind;
    int16_t a;
    int32_t b;
} mg_cmd_t;
#define MG_Q 64u
static mg_cmd_t mg_q[MG_Q];
static volatile uint32_t mg_wr, mg_rd, mg_dropped;

static void post(int kind, int a, int32_t b)
{
    uint32_t w = mg_wr;
    if (w - mg_rd >= MG_Q) { /* full: dropped, never waited for */
        mg_dropped++;
        return;
    }
    mg_q[w & (MG_Q - 1u)] = (mg_cmd_t){(uint8_t)kind, (int16_t)a, b};
    __asm__ volatile("" ::: "memory"); /* the slot is written before the index moves */
    mg_wr = w + 1u;
}

/* ------------------------------------------------------------------ snapshot, render -> UI --- */
static volatile int32_t snap_g[G_N], snap_l[4][L_N];
static volatile uint32_t snap_acks; /* commands applied so far (C_STORE waits on it) */

/* ------------------------------------------------------------------------------- governor --- */
/* The FM-1's DSP capacity for this engine was never measured, so nothing here assumes it. app_overload (the platform,
 * after a render past 90 % of its block) sheds: two voices at a time down to 4, then convergence voices down to 3,
 * then, if blocks still run over, the engine is bypassed (silence, "CPU LIMIT" on the screen) so that the main loop
 * always runs and feeds the watchdog: an engine too heavy for the chip is quiet, never a restart. Calm blocks (under
 * half load for 2 s) give a step back each time; a bypass is left only by the player (a scene, PLAY, panic). */
#define GOV_BYPASS_AFTER 16u                /* overloads at the floor before the engine is bypassed */
static volatile uint32_t gov_overloads;
static volatile int gov_bypass;
static uint32_t gov_calm, gov_floor_hits;
static int gov_cap = 16, gov_cvcap = 6;

extern volatile uint32_t morph_cost[2];
#ifndef PLAT_HOST
static uint32_t gov_grace; /* blocks left after a shed before the next overload counts: the shed voice fading out */
#endif
void app_overload(void)                    /* audio interrupt, right after the render */
{
    gov_overloads = gov_overloads + 1u;
    gov_calm = 0;
#ifndef PLAT_HOST
    if (gov_grace) return;
    gov_grace = 40u * 44100u / 1000u / APP_BLOCK + 1u; /* 40 ms */
    /* the ensemble renders on the second core beside the synth voices: shed whichever took longer */
    if (morph_cost[1] > morph_cost[0] && gov_cvcap > 3) {
        gov_cvcap--;
        morph_set(G_CVCAP_SET, gov_cvcap);
        return;
    }
#endif
    if (gov_cap > 4) {
        gov_cap = gov_cap - 2 < 4 ? 4 : gov_cap - 2;
        morph_set(G_CAP, gov_cap);
    } else if (gov_cvcap > 3) {
        gov_cvcap--;
        morph_set(G_CVCAP_SET, gov_cvcap);
    } else if (!gov_bypass && ++gov_floor_hits >= GOV_BYPASS_AFTER) {
        gov_bypass = 1;
        morph_sync();
        if (morph_get(G_RUN)) morph_set(G_TOGGLE, 1);   /* stopped: nothing plays on unheard */
        morph_panic();
    }
}

static void governor_calm(void)            /* audio interrupt: one step back after 2 s under half load */
{
#ifndef PLAT_HOST
    if (gov_grace) gov_grace--;
#endif
    if (gov_bypass || (gov_cap == 16 && gov_cvcap == 6)) return;
    if (plat_cpu_pct() >= 50u) {
        gov_calm = 0;
        return;
    }
    if (++gov_calm < 2u * 44100u / APP_BLOCK) return;
    gov_calm = 0;
    gov_floor_hits = 0;
    if (gov_cvcap < 6) morph_set(G_CVCAP_SET, ++gov_cvcap);
    else morph_set(G_CAP, ++gov_cap);
}

static void governor_resume(void)          /* audio interrupt: the player asked for sound again after a bypass */
{
    if (!gov_bypass) return;
    gov_bypass = 0;
    gov_floor_hits = 0;
}

#ifdef PLAT_HOST
static volatile uint32_t host_overloads;   /* the host's "overload N": N overloads at the next render */
#endif

/* ---------------------------------------------------------------------------------- audio --- */
static float mg_gain;                      /* glides to MASTER: no step at a block's edge */

static void apply(const mg_cmd_t *c)
{
    if (c->kind == C_SCENE || c->kind == C_PANIC || c->kind == C_CONVERGE || (c->kind == C_SET && c->a == G_TOGGLE))
        governor_resume();
    switch (c->kind) {
    case C_SET: morph_set(c->a, c->b); break;
    case C_LAYER: morph_layer_set(c->a / 32, c->a % 32, c->b); break;
    case C_LOCAL: morph_local(c->a, c->b); break;
    case C_FX: morph_fx(c->a, c->b); break;
    case C_PERF: morph_perf(c->a); break;
    case C_MASTER: morph_master(c->a, c->b); break;
    case C_PANIC: morph_panic(); break;
    case C_SCENE: morph_scene(c->a, 0); break;
    case C_STORE: morph_scene(c->a, 1); break;
    case C_CAPTURE: morph_capture(c->a, c->b); break;
    case C_UNDO: morph_undo(); break;
    case C_CONVERGE: morph_convergence_preset(); break;
    }
}

static void publish(void)
{
    for (int i = 0; i < G_N; i++) snap_g[i] = morph_get(i);
    for (int l = 0; l < 4; l++)
        for (int p = 0; p < L_N; p++) snap_l[l][p] = morph_layer_get(l, p);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t pkt;
    int port;
    morph_sync(); /* (the last block's ensemble back from the second core before any command touches the engine) */
    while (mg_rd != mg_wr) {
        __asm__ volatile("" ::: "memory");
        mg_cmd_t c = mg_q[mg_rd & (MG_Q - 1u)];
        mg_rd = mg_rd + 1u;
        apply(&c);
        snap_acks = snap_acks + 1u;
    }
    while (plat_midi_in(&pkt, &port)) morph_midi((int)((pkt >> 8) & 0xFFu), (int)((pkt >> 16) & 0x7Fu), (int)((pkt >> 24) & 0x7Fu));
    governor_calm();
#ifdef PLAT_HOST
    while (host_overloads) {
        host_overloads = host_overloads - 1u;
        app_overload();
    }
#endif
    float target = (float)master_q12 * (8388000.0f / 4096.0f);
    if (gov_bypass) {                       /* the engine is bypassed: silence, nothing computed */
        for (uint32_t i = 0; i < 2u * n; i++) lr[i] = 0;
        mg_gain = 0;
        publish();
        return;
    }
    for (uint32_t off = 0; off < n;) {
        uint32_t len = n - off > 256u ? 256u : n - off;
        morph_block((int)len);
        const float *a = morph_audio();
        for (uint32_t i = 0; i < len; i++) {
            mg_gain += (target - mg_gain) * 0.004f;
            lr[2u * (off + i)] = (int32_t)(a[2u * i] * mg_gain);
            lr[2u * (off + i) + 1u] = (int32_t)(a[2u * i + 1u] * mg_gain);
        }
        off += len;
    }
    publish();
}

void app_panic(void)                       /* silence now (before an update rewrites the flash) */
{
    uint32_t f = plat_lock();
    morph_sync();
    morph_panic();
    plat_unlock(f);
}

/* -------------------------------------------------------------------------------- session --- */
/* The session in flash: the eight scenes and the player's settings. Loaded whole or not at all: the length, magic,
 * version and checksum must match, and every value goes through the engine's own clamps (morph_scene_set). Not
 * loaded after a start that failed (fm1-base's boot guard), so saved data can never keep the FM-1 from starting. */
#define NWORLDS 38                          /* the visual worlds' numbers (graphics.inc); 13 and 23 gone: world_of */
#define SES_MAGIC 0x3146524Du               /* "MRF1" */
#define SES_VERSION 8u                      /* 8: as 7, the keys' and the lead's sounds in two of its spare values; 7: 68 effect values a scene, WAVES' the new ones; 6: 64 effect values a scene (5: 48, before the second LFO; 4: 36, before the director; 3: 16,
                                             * before the sound fabric) */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync;          /* scene, MIDI channel 0..15, command notes, 0 AUTO / 1 INTERNAL */
    uint8_t kbd, octave, rsv[2];
    uint8_t world[8];                       /* each scene's visual world */
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][FX_N];                    /* each scene's hall, delay, illusions and timbre controls */
    uint32_t sum;
} session_t;
typedef struct {                            /* version 2 (MORPHOGEN before the illusions): 8 effect values a scene */
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync, kbd, octave, rsv[2], world[8];
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][8];
    uint32_t sum;
} session_v2_t;
typedef struct {                            /* version 3 (MORPHOGEN before the sound fabric): 16 effect values */
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync, kbd, octave, rsv[2], world[8];
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][16];
    uint32_t sum;
} session_v3_t;
typedef struct {                            /* version 4 (MORPHOGEN before the director): 36 effect values */
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync, kbd, octave, rsv[2], world[8];
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][36];
    uint32_t sum;
} session_v4_t;
typedef struct {                            /* version 5 (MORPHOGEN before the second LFO): 48 effect values */
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync, kbd, octave, rsv[2], world[8];
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][48];
    uint32_t sum;
} session_v5_t;
typedef struct {                            /* version 6 (MORPHOGEN before WAVES): 64 effect values */
    uint32_t magic;
    uint16_t version, size;
    uint8_t slot, chan, cmd, sync, kbd, octave, rsv[2], world[8];
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][64];
    uint32_t sum;
} session_v6_t;
static union {
    session_t s;
    session_v6_t v6;
    session_v5_t v5;
    session_v4_t v4;
    session_v2_t v2;
    session_v3_t v3;
} ses_buf;
#define ses ses_buf.s
/* scenes 9 .. 16 and 17 .. 24, each eight in a store object of their own (one object holds at most PLAT_STORE_MAX
 * bytes): saved with the session, loaded with it; missing (a session from before them) or bad, those scenes start
 * from the factory. One buffer serves both, one after the other */
#define NSCENES 24
#define BANK_MAGIC 0x3246524Du              /* "MRF2" */
#define BANK_VERSION 6u                     /* (6: as 5, the two sounds; 5: 68 effect values a scene; 4: 64 effect values a scene; 3: 48; 2: 36, and the VISUALS page's settings) */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][FX_N];
    uint8_t vis[4];                         /* the VISUALS page: SPEED, REACT, COLOUR; [3] BANK_MARK */
    uint32_t sum;
} bank_t;
#define BANK_MARK 3u /* saved since GAMELAN has five voices (2: six; BEATING DRONES' five; 1: its six, 0: its eight: bank_load) */
typedef struct {                            /* version 2 */
    uint32_t magic;
    uint16_t version, size;
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][36];
    uint8_t vis[4];
    uint32_t sum;
} bank_v2_t;
typedef struct {                            /* version 3 */
    uint32_t magic;
    uint16_t version, size;
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][48];
    uint8_t vis[4];
    uint32_t sum;
} bank_v3_t;
typedef struct {                            /* version 4 */
    uint32_t magic;
    uint16_t version, size;
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][64];
    uint8_t vis[4];
    uint32_t sum;
} bank_v4_t;
static union {
    bank_t s;
    bank_v4_t v4;
    bank_v3_t v3;
    bank_v2_t v2;
} bank_buf;
#define bank bank_buf.s
_Static_assert(sizeof(session_t) <= PLAT_STORE_MAX && sizeof(bank_t) <= PLAT_STORE_MAX, "a store object too big");

static uint32_t sum_of(const void *s, uint32_t n)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static uint32_t ses_sum(const session_t *s)
{
    return sum_of(s, (uint32_t)offsetof(session_t, sum));
}

static struct {
    int kbd;                                /* 0 scale notes, 1 chords and roots, 2 a piano: every key a semitone */
    int octave;                             /* -2 .. +2 */
    uint8_t world[8];
    int dirty;                              /* changed since the last save: SAVE lit */
    int save_state;                         /* 0 none, 1 waiting for the engine's copy, 2 waiting for the stop */
    uint32_t save_ack;
    int save_rc;
    uint32_t saves;
    int screen;                             /* the screen effects on (HOME + the first row: bits 0 .. 5) */
    int vis[3];                             /* the VISUALS page: SPEED, REACT (50 the middle), COLOUR (0 none) */
    uint8_t master[5];                      /* the MASTER pages: LOWS, HIGHS, GLUE (50 the middle), AMOUNT (0 off), WIDTH */
} st = {2, 0, {9, 9, 9, 9, 9, 9, 9, 9}, 0, 0, 0, 0, 0, 0, {50, 50, 0}, {50, 50, 50, 100, 50}};
/* the six effects over the mix (perf.inc), on FX + the black keys printed OP1 .. OP6 */
static const char *const PERF_FX[6] = {"DIVE", "CRUSH", "GATE", "RING", "WASH", "RADIO"};
#define PERF_BITS 0x40F800 /* (their bits in a picture's effects: morph_post) */
static const char *const SCREEN_FX[6] = {"MIRROR", "PIXELS", "POSTER", "DUOTONE", "STROBE", "HUE DRIFT"};
/* the visual world is one for the whole instrument (kept in every scene's slot of the session, alike): the scenes
 * change the sound, SELECT the picture */
/* a world's number, a gone one's nearest left (13 was NEWTON: HALOS; 23 GYROID: CYCLIC CA): the numbers are in
 * the sessions, so the others keep theirs */
static int world_of(int w)
{
    w = (w % NWORLDS + NWORLDS) % NWORLDS;
    return w == 13 ? 19 : w == 23 ? 22 : w;
}
static int world_step(int w, int by) /* round the worlds, over the gone ones */
{
    for (const int d = by < 0 ? -1 : 1; by; by -= d) {
        w = (w + d + NWORLDS) % NWORLDS;
        if (world_of(w) != w) w = (w + d + NWORLDS) % NWORLDS;
    }
    return w;
}
static int the_world(void) { return world_of(st.world[0]); }
static void set_world(int w)
{
    for (int s = 0; s < 8; s++) st.world[s] = (uint8_t)w;
    st.dirty = 1;
}
static void vis_apply(void) { morph_vis_tune(st.vis[0], st.vis[1]); }

/* eight scenes' effect values spread from w a scene to FX_N, in place (the last first: each moves up); the values
 * the old version lacked: the factory scenes', from the engine */
static void fx_widen(uint8_t *fx, int w, int first)
{
    for (int s = 7; s >= 0; s--)
        for (int f = FX_N - 1; f >= 0; f--)
            fx[s * FX_N + f] = f < w ? fx[s * w + f] : (uint8_t)morph_scene_get(first + s, 32 + 4 * L_N + 128 + f);
}
static void lfo_new(uint8_t *fx) /* (from before the ensemble's LFO: its rate's start, its depth 0; both were spare) */
{
    for (int s = 0; s < 8; s++) fx[s * FX_N + FX_ELR] = 90, fx[s * FX_N + FX_ELD] = 0;
}
/* The factory scenes as they were before WAVES, a fingerprint each: a scene saved then and never changed is the new
 * factory's now; one the player changed stays theirs, sounding without a texture until its LEVEL is turned up */
static const uint32_t factory_v6[NSCENES] = {
    0x9d567c0cu, 0x1b5a258bu, 0x010d761fu, 0xcff051f4u, 0x7f5ed11au, 0xfe69ca71u,
    0x2f23c62cu, 0x18f7a48au, 0xbf44e4e2u, 0x8c84f16au, 0x3dc26184u, 0xa8691494u,
    0xfccf4ce2u, 0xe1df805cu, 0x82b468dbu, 0x19a59542u, 0xc6251814u, 0xd9ec8390u,
    0xff374ac8u, 0xa78e3c87u, 0x890e39e0u, 0x4615b970u, 0x3d5913c0u, 0xbc124991u,
};
/* ... and before each had a cast of its own (68 values) */
static const uint32_t factory_v7[NSCENES] = {
    0x2d8cccc6u, 0xdd8b7fafu, 0xaf0c5239u, 0x3a15742fu, 0x688b5c72u, 0x8b3a6ef0u,
    0xbfacb75eu, 0x54f4a0deu, 0x9d79babdu, 0x5e10e38eu, 0xddbc7922u, 0x3ed19f9eu,
    0xe7820723u, 0xa5dabce4u, 0xb7a1c63cu, 0xfe0f7d6au, 0xc223fc2fu, 0xe8ab74cbu,
    0x168e0cbdu, 0xdd39a791u, 0xe85afaddu, 0x1851951fu, 0x81b48931u, 0x9488b645u,
};
static int scene_untouched(int s, const uint16_t *g, const uint8_t *layer, const uint8_t *fx, int n) /* n: its effect values */
{
    static const uint8_t G[10] = {G_ACT, G_EVO, G_COLOR, G_SPACE, G_ROOT, G_MASK, G_SEED, G_SCALE, G_SWING, G_STEP};
    uint32_t h = 2166136261u;
    for (int i = 0; i < 10; i++) h = (h ^ g[G[i]]) * 16777619u;
    for (int i = 0; i < 4 * L_N; i++) h = (h ^ layer[i]) * 16777619u;
    for (int i = 0; i < n; i++) h = (h ^ fx[i]) * 16777619u;
    return h == (n == 64 ? factory_v6 : factory_v7)[s];
}
static void bank_load(int obj, int first) /* scenes 9 .. 16 (17 .. 24) as saved, if they are */
{
    int n = plat_store_load((uint32_t)obj, &bank_buf, sizeof bank_buf);
    const bank_v2_t *o = &bank_buf.v2;
    const bank_v3_t *o3 = &bank_buf.v3;
    const bank_v4_t *o4 = &bank_buf.v4;
    int old = 0; /* (5: from before the scenes' casts; 4: before WAVES; 1: older still) */
    if (n == (int)sizeof *o && o->magic == BANK_MAGIC && o->version == 2 && o->size == sizeof *o
        && o->sum == sum_of(o, (uint32_t)offsetof(bank_v2_t, sum))) {
        uint8_t vis[4];
        for (int i = 0; i < 4; i++) vis[i] = o->vis[i];
        fx_widen(&bank.fx[0][0], 36, first);
        for (int i = 0; i < 4; i++) bank.vis[i] = vis[i];
        lfo_new(&bank.fx[0][0]);
        old = 1;
    } else if (n == (int)sizeof *o3 && o3->magic == BANK_MAGIC && o3->version == 3 && o3->size == sizeof *o3
               && o3->sum == sum_of(o3, (uint32_t)offsetof(bank_v3_t, sum))) {
        uint8_t vis[4];
        for (int i = 0; i < 4; i++) vis[i] = o3->vis[i];
        fx_widen(&bank.fx[0][0], 48, first);
        for (int i = 0; i < 4; i++) bank.vis[i] = vis[i];
        lfo_new(&bank.fx[0][0]);
        old = 1;
    } else if (n == (int)sizeof *o4 && o4->magic == BANK_MAGIC && o4->version == 4 && o4->size == sizeof *o4
               && o4->sum == sum_of(o4, (uint32_t)offsetof(bank_v4_t, sum))) {
        uint8_t vis[4];
        for (int i = 0; i < 4; i++) vis[i] = o4->vis[i];
        fx_widen(&bank.fx[0][0], 64, first);
        for (int i = 0; i < 4; i++) bank.vis[i] = vis[i];
        old = 4;
    } else if (n == (int)sizeof bank && bank.magic == BANK_MAGIC && bank.version == 5 && bank.size == sizeof bank
               && bank.sum == sum_of(&bank, (uint32_t)offsetof(bank_t, sum)))
        old = 5;
    else if (n != (int)sizeof bank || bank.magic != BANK_MAGIC || bank.version != BANK_VERSION
               || bank.size != sizeof bank || bank.sum != sum_of(&bank, (uint32_t)offsetof(bank_t, sum)))
        return;
    if (obj == OBJ_BANK3) { /* GAMELAN (21) with its old six voices: five, as BEATING DRONES' below */
        uint8_t *d = &bank.layer[20 - 16][3 * L_N];
        if (bank.vis[3] < 3 && d[L_MACHINE] == 12 && d[L_HITS] == 6) d[L_HITS] = 5;
    }
    if (obj == OBJ_BANK2) {
        /* BEATING DRONES (14) saved with its old eight voices (or six), more than there is time for: five, as the
         * factory's now; once (what is saved since is the player's own) */
        uint8_t *d = &bank.layer[13 - 8][3 * L_N];
        if (bank.vis[3] < 2 && d[L_MACHINE] == 12 && d[L_HITS] == (bank.vis[3] ? 6 : 8)) d[L_HITS] = 5;
        for (int i = 0; i < 3; i++) st.vis[i] = clamp(bank.vis[i], 0, 100);
        vis_apply();
    }
    for (int s = 0; s < 8; s++) {
        int t = s + first;
        if (old >= 4 && scene_untouched(t, bank.global[s], bank.layer[s], bank.fx[s], old == 4 ? 64 : FX_N)) continue;
        if (old && old < 5) bank.fx[s][FX_WLEVEL] = 0;
        if (old) bank.fx[s][FX_KSND] = bank.fx[s][FX_LSND] = 0; /* (all in the ensemble's sound, as it was) */
        for (int f = 0; f < 32; f++) morph_scene_set(t, f, bank.global[s][f]);
        for (int f = 0; f < 4 * L_N; f++) morph_scene_set(t, 32 + f, bank.layer[s][f]);
        for (int f = 0; f < 128; f++) morph_scene_set(t, 32 + 4 * L_N + f, bank.pattern[s][f]);
        for (int f = 0; f < FX_N; f++) morph_scene_set(t, 32 + 4 * L_N + 128 + f, bank.fx[s][f]);
    }
}
static int session_load(void)
{
    int n = plat_store_load(OBJ_SESSION, &ses_buf, sizeof ses_buf);
    const session_v2_t *o = &ses_buf.v2;
    const session_v3_t *o3 = &ses_buf.v3;
    int v2 = n == (int)sizeof *o && o->magic == SES_MAGIC && o->version == 2 && o->size == sizeof *o
             && o->sum == sum_of(o, (uint32_t)offsetof(session_v2_t, sum));
    int v3 = n == (int)sizeof *o3 && o3->magic == SES_MAGIC && o3->version == 3 && o3->size == sizeof *o3
             && o3->sum == sum_of(o3, (uint32_t)offsetof(session_v3_t, sum));
    const session_v4_t *o4 = &ses_buf.v4;
    int v4 = n == (int)sizeof *o4 && o4->magic == SES_MAGIC && o4->version == 4 && o4->size == sizeof *o4
             && o4->sum == sum_of(o4, (uint32_t)offsetof(session_v4_t, sum));
    const session_v5_t *o5 = &ses_buf.v5;
    int v5 = n == (int)sizeof *o5 && o5->magic == SES_MAGIC && o5->version == 5 && o5->size == sizeof *o5
             && o5->sum == sum_of(o5, (uint32_t)offsetof(session_v5_t, sum));
    const session_v6_t *o6 = &ses_buf.v6;
    int v6 = n == (int)sizeof *o6 && o6->magic == SES_MAGIC && o6->version == 6 && o6->size == sizeof *o6
             && o6->sum == sum_of(o6, (uint32_t)offsetof(session_v6_t, sum));
    const int v7 = n == (int)sizeof ses && ses.magic == SES_MAGIC && ses.version == 7 && ses.size == sizeof ses && ses.sum == ses_sum(&ses);
    if (v6) fx_widen(&ses.fx[0][0], 64, 0);
    if (v4) fx_widen(&ses.fx[0][0], 36, 0);
    if (v5) fx_widen(&ses.fx[0][0], 48, 0);
    if (!v2 && !v3 && !v4 && !v5 && !v6 && !v7 && (n != (int)sizeof ses || ses.magic != SES_MAGIC || ses.version != SES_VERSION
                       || ses.size != sizeof ses || ses.sum != ses_sum(&ses)))
        return 0;
    if (v2 || v3) { /* the old effect values moved into the new layout (copied out first: the arrays overlap); the
                     * values the old version lacked: the factory scene's (the engine holds them, booted on them);
                     * a scene saved with the old factory mask (all four layers) gets the fabric's (the ensemble
                     * alone), one the player changed keeps its own */
        static uint8_t fx[8][16];
        int w = v2 ? 8 : 16;
        for (int s = 0; s < 8; s++)
            for (int f = 0; f < w; f++) fx[s][f] = v2 ? o->fx[s][f] : o3->fx[s][f];
        for (int s = 0; s < 8; s++) {
            for (int f = 0; f < FX_N; f++)
                ses.fx[s][f] = f < 6 || (v3 && f < 16) ? fx[s][f]
                               : f >= FX_KA ? (uint8_t)morph_scene_get(s, 32 + 4 * L_N + 128 + f)
                               : f >= FX_DENSITY && f <= FX_SPREAD ? 50 : 0;
            if (ses.global[s][G_MASK] == 15) ses.global[s][G_MASK] = 8;
        }
    }
    if (v2 || v3 || v4 || v5) lfo_new(&ses.fx[0][0]);
    for (int s = 0; s < 8; s++) {
        if ((v6 || v7) && scene_untouched(s, ses.global[s], ses.layer[s], ses.fx[s], v6 ? 64 : FX_N)) continue;
        if (v2 || v3 || v4 || v5 || v6) ses.fx[s][FX_WLEVEL] = 0;
        if (v2 || v3 || v4 || v5 || v6 || v7) ses.fx[s][FX_KSND] = ses.fx[s][FX_LSND] = 0;
        for (int f = 0; f < 32; f++) morph_scene_set(s, f, ses.global[s][f]);
        for (int f = 0; f < 4 * L_N; f++) morph_scene_set(s, 32 + f, ses.layer[s][f]);
        for (int f = 0; f < 128; f++) morph_scene_set(s, 32 + 4 * L_N + f, ses.pattern[s][f]);
        for (int f = 0; f < FX_N; f++) morph_scene_set(s, 32 + 4 * L_N + 128 + f, ses.fx[s][f]);
    }
    for (int s = 0; s < 8; s++) /* (one world: the one the session's scene showed) */
        st.world[s] = (uint8_t)world_of(ses.world[ses.slot & 7]);
    morph_set(G_CHAN, ses.chan & 15);
    morph_set(G_CMD, ses.cmd & 1);
    morph_set(G_SYNC, ses.sync & 1);
    st.kbd = ses.rsv[0] & 2 ? ses.kbd % 3u : ses.kbd % 3u ? (int)(ses.kbd % 3u) : 2; /* (NOTES was the first, not a choice, before PIANO was) */
    morph_set(G_ARP, ses.rsv[0] & 1); /* (rsv[0]: ARP; 0 in sessions from before it) */
    /* (rsv[1]'s low six bits: the screen effects, saved once. No more: one left on by chance came back for good) */
    st.screen = 0;
    st.octave = clamp((int8_t)ses.octave, -2, 2);
    if (ses.rsv[1] & 64)
        for (int i = 0; i < 4; i++) st.master[i] = (uint8_t)clamp(ses.world[(ses.slot + 1 + i) & 7], 0, 100), morph_master(i, st.master[i]);
    if (ses.rsv[1] & 128) st.master[4] = (uint8_t)clamp(ses.world[(ses.slot + 5) & 7], 0, 100), morph_master(4, st.master[4]);
    bank_load(OBJ_BANK2, 8);
    bank_load(OBJ_BANK3, 16);
    morph_scene(ses.slot % NSCENES, 0);
    return 1;
}

static int bank_save(int obj, int first)   /* eight of the engine's stored scenes, written (stopped) */
{
    uint32_t f = plat_lock();
    for (int s = 0; s < 8; s++) {
        int t = s + first;
        for (int f = 0; f < 32; f++) bank.global[s][f] = (uint16_t)morph_scene_get(t, f);
        for (int f = 0; f < 4 * L_N; f++) bank.layer[s][f] = (uint8_t)morph_scene_get(t, 32 + f);
        for (int f = 0; f < 128; f++) bank.pattern[s][f] = (uint8_t)morph_scene_get(t, 32 + 4 * L_N + f);
        for (int f = 0; f < FX_N; f++) bank.fx[s][f] = (uint8_t)morph_scene_get(t, 32 + 4 * L_N + 128 + f);
    }
    plat_unlock(f);
    for (int i = 0; i < 3; i++) bank.vis[i] = (uint8_t)st.vis[i];
    bank.vis[3] = BANK_MARK;
    bank.magic = BANK_MAGIC;
    bank.version = BANK_VERSION;
    bank.size = (uint16_t)sizeof bank;
    bank.sum = sum_of(&bank, (uint32_t)offsetof(bank_t, sum));
    return plat_store_save((uint32_t)obj, &bank, sizeof bank);
}
static void session_build(void)            /* the engine's scenes into ses (the render locked out meanwhile) */
{
    uint32_t f = plat_lock();
    for (int s = 0; s < 8; s++) {
        for (int f = 0; f < 32; f++) ses.global[s][f] = (uint16_t)morph_scene_get(s, f);
        for (int f = 0; f < 4 * L_N; f++) ses.layer[s][f] = (uint8_t)morph_scene_get(s, 32 + f);
        for (int f = 0; f < 128; f++) ses.pattern[s][f] = (uint8_t)morph_scene_get(s, 32 + 4 * L_N + f);
        for (int f = 0; f < FX_N; f++) ses.fx[s][f] = (uint8_t)morph_scene_get(s, 32 + 4 * L_N + 128 + f);
    }
    plat_unlock(f);
    ses.magic = SES_MAGIC;
    ses.version = SES_VERSION;
    ses.size = (uint16_t)sizeof ses;
    ses.slot = (uint8_t)snap_g[G_SCENE];
    ses.chan = (uint8_t)snap_g[G_CHAN];
    ses.cmd = (uint8_t)snap_g[G_CMD];
    ses.sync = (uint8_t)snap_g[G_SYNC];
    ses.kbd = (uint8_t)st.kbd;
    ses.rsv[0] = (uint8_t)((snap_g[G_ARP] & 1) | 2); /* (2: the layout was chosen with PIANO the first) */
    ses.rsv[1] = 64 | 128; /* (64: the MASTER page's values kept, below; 128: WIDTH's too) */
    ses.octave = (uint8_t)(int8_t)st.octave;
    for (int s = 0; s < 8; s++) ses.world[s] = st.world[s];
    /* (only the shown scene's world is read back, alike in all eight: five of the others hold the MASTER pages) */
    for (int i = 0; i < 5; i++) ses.world[(ses.slot + 1 + i) & 7] = st.master[i];
    ses.sum = ses_sum(&ses);
}

/* the last start failed (fm1-base's boot guard: a crash or hang in its first 30 s): the saved session is left alone
 * this time, so nothing saved can keep the FM-1 from starting. The host simulator's "badstart" makes the next start
 * one (app_host_cmd) */
#ifdef PLAT_HOST
static int host_bad_start;
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b; (void)c; (void)d;
    if (!strcmp(cmd, "overload")) {         /* overload N: the platform's overload call, N times */
        host_overloads = (uint32_t)atoi(a);
        return 1;
    }
    if (strcmp(cmd, "badstart")) return 0;
    host_bad_start = 1;
    return 1;
}
static int last_start_failed(void)
{
    int f = host_bad_start;
    host_bad_start = 0;
    return f;
}
#else
static int last_start_failed(void) { return bootguard.failed != 0; }
#endif

/* the second core's hooks in the engine (core.c) */
extern int (*morph_par_run)(void (*fn)(uint32_t), uint32_t arg);
extern int (*morph_par_busy)(void);
extern int morph_pipe;
extern uint32_t (*morph_clock)(void);
extern int (*morph_par_wait)(void);
/* power-on, before anything else runs: the picture an update grows (boot/dendrite.h) grows here in a second, over the
 * name. It is computed in the buffer the worlds use later, given back empty. After a start that failed it stands there at
 * once, whole: as little as possible between the power switch and safe mode */
#include "boot/dendrite.h"
#define GROW_MS 1100u
void app_splash(void)
{
    uint32_t bytes, whole = 1;
    uint16_t *pic = morph_scratch(&bytes), *far = pic + 240u * DEN_ROWS;
    _Static_assert(sizeof cv_px >= DEN_W * DEN_H, "the canvas holds den_make's costs");
    lcd_fill(0, 0, 240, 240, C_BLACK);
    cv_begin(240, 24, C_BLACK);
    cv_text((240 - text_w(&FONT_M, APP_NAME)) / 2, 0, &FONT_M, APP_NAME, C_WHITE);
    cv_blit(0, 182);
    cv_begin(240, 15, C_BLACK);
    cv_text((240 - text_w(&FONT_XS, "IT WRITES, YOU STEER")) / 2, 0, &FONT_XS, "IT WRITES, YOU STEER", C_GRAY);
    cv_blit(0, 212);
    lcd_sync();
    if (bytes < (240u * DEN_ROWS + DEN_W * DEN_H) * 2u) return;
    den_make(pic, far, (uint8_t *)cv_px, 0);
#ifndef PLAT_HOST
    whole = last_start_failed();
#endif
    for (uint32_t from = plat_ticks24(), level = 0; level < DEN_FULL;) {
        uint32_t ms = (plat_ticks24() - from) / 24000u;
        level = whole || ms >= GROW_MS ? DEN_FULL : ms * DEN_FULL / GROW_MS;
        for (uint32_t y = 0; y < DEN_ROWS; y += 20u) {
            uint32_t n = DEN_ROWS - y < 20u ? DEN_ROWS - y : 20u;
            cv_begin(240, n, C_BLACK);
            for (uint32_t k = 0; k < n; k++) den_line(pic, far, y + k, level, cv_px + k * 240u);
            cv_blit(0, y);
        }
    }
    lcd_sync();
    for (uint32_t i = 0; i < 240u * DEN_ROWS + DEN_W * DEN_H; i++) pic[i] = 0;
}

void app_init(void)
{
    morph_init(44100);
    morph_set(G_CHAN, 15);                 /* channel 16: an MPC's pads on other channels pass by */
    if (!last_start_failed()) session_load();
    publish();
#ifndef PLAT_HOST
    if (plat_cpu2_set(1) == 0) { /* the second core: the ensemble's block each render (core.c morph_render) */
        morph_par_run = plat_cpu2_run;
        morph_par_wait = plat_cpu2_wait;
        morph_par_busy = plat_cpu2_busy;
        morph_pipe = 1;
    }
    morph_clock = plat_ticks24;        /* (the governor weighs the block's parts by it) */
    morph_set(G_CVCAP_SET, gov_cvcap); /* 6 ensemble voices to start: 8 of the heavier timbres outrun a block */
    morph_set(G_SHARE_SET, 1);         /* ... the keys' among them */
#endif
}

/* -------------------------------------------------------------------------------- the UI --- */
static const char *const MACHINES[16] = {"ACID", "DUB", "FRACTAL", "DRIFT", "GLITCH", "RESON", "POLY", "TEXTURE",
                                         "KICK", "BELL", "CHIP", "FLUTE", "VOX", "SNARE", "ORGAN", "HAT"};
static const char *const TIMBRES[16] = {"CHOIR",   "GLASS", "ORGAN", "BOWED",    "VAPOR",   "SHIMMER",
                                        "REED",    "ABYSS", "GRAIN", "STRING",   "TUBE",    "TABLE",
                                        "PARTIALS", "XENAKIS", "FOLD", "FM6"};
static const char *const TUNINGS[4] = {"JUST", "QUARTER", "SIXTH", "HARMONIC"};
static const char *const GENS[11] = {"EUCLID", "TURING", "WALK", "ARP", "CHORD", "DRONE",
                                     "CELL", "MARKOV", "COUNTER", "CONVERGE", "MOTIF"};
static const char *const MODES[4] = {"FOLLOW", "GEN", "RESPOND", "OFF"};
static const char *const SCALES[10] = {"DORIAN", "MAJOR",  "MINOR",    "PHRYG",   "MIXO",
                                         "PENTA",  "LYDIAN", "HARM MIN", "PHRY DOM", "PELOG"};
static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static const char *const FORMS[10] = {"MANUAL", "DEEP",  "ASCENT", "CINEMA", "WALK",
                                        "COSMIC", "PEDAL", "DARK",   "SLOW",   "LAMENT"};
static const char *const WAVES[9] = {"OFF",       "OCEAN",  "SOLAR WIND", "PULSAR",  "WHISTLERS",
                                     "AURORA", "DEEP FIELD", "GLASS RAIN", "MAGNETAR"};
static const char *const DIRECTS[3] = {"OFF", "AUTO", "HOLD"};
static const char *const STATES[8] = {"STILL",   "EMERGE",   "ORBIT",    "GATHER",
                                      "RESOLVE", "FRACTURE", "DISSOLVE", "RETURN"};
static const char *const NOTES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const SHAPES[4] = {"SINE", "SQUARE", "TRI", "RANDOM"};
/* what an LFO moves (core.c, ensemble.inc): a grid layer's twelve; the ensemble's fourteen. (9: the other LFO's rate) */
static const char *const TARGETS[12] = {"INDEX", "PITCH", "AMP", "PAN", "CUTOFF", "DETUNE",
                                        "ECHO", "HALL", "DRIVE", "LFO RATE", "RATIO", "FEEDBACK"};
static const char *const ETARGETS[14] = {"BRIGHT", "PITCH", "LEVEL", "PAN", "CUTOFF", "UNISON", "ECHO", "HALL",
                                         "DRIVE", "LFO RATE", "RESON", "WIDTH", "COHERE", "DRIFT"};

static const char *const WORLDS[NWORLDS] = {"TUNNEL",     "TERRAIN",  "STRUCTURE", "ATTRACTOR", "MATTER",
                                            "NEBULA",     "PLASMA",   "RECURSION", "QUASICRYSTAL", "MANDELBROT",
                                            "IFS",        "HYPERBOLIC", "BURNING SHIP", 0, "PHOENIX",
                                            "LYAPUNOV",   "TRICORN",  "KALEIDO",   "CLIFFORD", "HALOS",
                                            "MULTIBROT",  "PHYSARUM", "CYCLIC CA", 0,
                                            "APOLLONIAN", "FLOW",    "MOIRE",     "FEEDBACK",
                                            "HARMONOGRAPH", "REACTION", "CHLADNI",
                                            "TITAN",  "AURORA",   "CANYON",    "KLEINIAN",
                                            "BLACK HOLE", "LOG FOLD", "CURRENTS"};
static const char *const KBDS[3] = {"NOTES", "CHORDS", "PIANO"};
static const char *const LAYER_NAME[4] = {"A", "B", "C", "D"};
static const int SCALE_STEPS[10][7] = {{0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10},
                                      {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 7, 9, 12, 14},
                                      {0, 2, 4, 6, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 11}, {0, 1, 4, 5, 7, 8, 10},
                                      {0, 1, 3, 6, 7, 8, 10}};

enum { F_NUM, F_NOTE, F_SCALE, F_CHORD, F_FORM, F_MACH, F_GEN, F_MODE, F_SHAPE, F_TARGET, F_SYNC, F_CHAN, F_ONOFF,
       F_COHERE, F_TIMBRE, F_INSTR, F_TUNE, F_OCT, F_DIV, F_FIGURE, F_PNOTES, F_HNOTES,
       F_ATT, F_REL, F_HZ, F_GATE, /* (a grid layer's 0 .. 250, said as what they mean) */
       F_KATT, F_KDEC, F_KREL, F_GLIDE, F_HZ2, /* (the KEYS page's times, GLIDE, the further LFOs' rate: 0 .. 200) */
       F_WORLD, F_DIRECT, F_STATE, F_WAVE };
typedef struct {
    const char *label;
    uint8_t layer;                          /* 0: a global (engine id), 1: the focused layer's parameter, 2: the
                                             * VISUALS page's own (id 0 WORLD, 1 SPEED, 2 REACT, 3 COLOUR), 3: the
                                             * focused layer's second LFO (id 0 RATE, 1 DEPTH, 2 SHAPE, 3 TARGET) */
    uint8_t id, step, fmt;
} control_t;
typedef struct {
    const char *name;
    control_t c[4];
} page_t;
enum { P_HOME, P_SEQ, P_GLO, P_SETUP, P_FX, P_EDIT, P_ENV, P_LFO, P_MIX, P_CONVERGE, P_SHAPE, P_ESOUND, P_EENV,
       P_ETONE, P_EMIX, P_HALL, P_ECHO, P_ILLUSION, P_ILLUSION2, P_KEYS, P_PULSE, P_FIGURE, P_PHRASES, P_SENDS,
       P_VISUALS, P_MACROS, P_DIRECTOR, P_LINES, P_LFO2, P_ELFO, P_WAVES, P_SOUNDS, P_MASTER, P_MASTER2, P_N };
static const page_t PAGES[P_N] = {
    {"HOME", {{"ACTIVITY", 0, G_ACT, 2, F_NUM}, {"EVOLVE", 0, G_EVO, 2, F_NUM},
              {"COLOR", 0, G_COLOR, 2, F_NUM}, {"SPACE", 0, G_SPACE, 2, F_NUM}}},
    {"SEQUENCE", {{"LENGTH", 1, L_LENGTH, 1, F_NUM}, {"HITS", 1, L_HITS, 1, F_NUM},
                  {"ROTATE", 1, L_ROTATE, 1, F_NUM}, {"PROB", 1, L_PROB, 2, F_NUM}}},
    {"HARMONY", {{"ROOT", 0, G_ROOT, 1, F_NOTE}, {"SCALE", 0, G_SCALE, 1, F_SCALE},
                 {"CHORD", 0, G_CHORD, 1, F_CHORD}, {"FORM", 0, G_FORM, 1, F_FORM}}},
    {"SETUP", {{"TEMPO", 0, G_BPM, 1, F_NUM}, {"SYNC", 0, G_SYNC, 1, F_SYNC},
               {"CHANNEL", 0, G_CHAN, 1, F_CHAN}, {"COMMANDS", 0, G_CMD, 1, F_ONOFF}}},
    {"EFFECTS", {{"DELAY", 1, L_DELAY, 2, F_NUM}, {"REVERB", 1, L_REVERB, 2, F_NUM},
                 {"SWING", 0, G_SWING, 2, F_NUM}, {"MUTATION", 1, L_MUTATION, 2, F_NUM}}},
    {"SOUND", {{"MACHINE", 1, L_MACHINE, 1, F_MACH}, {"INDEX", 1, L_INDEX, 2, F_NUM},
               {"RATIO", 1, L_RATIO, 1, F_NUM}, {"FEEDBACK", 1, L_FEEDBACK, 2, F_NUM}}},
    {"ENVELOPE", {{"ATTACK", 1, L_ATTACK, 2, F_ATT}, {"RELEASE", 1, L_RELEASE, 2, F_REL},
                  {"GATE", 1, L_GATE, 2, F_GATE}, {"DETUNE", 1, L_DETUNE, 2, F_NUM}}},
    {"LFO", {{"RATE", 1, L_LFO_RATE, 2, F_HZ}, {"DEPTH", 1, L_LFO_DEPTH, 2, F_NUM},
             {"SHAPE", 1, L_LFO_SHAPE, 1, F_SHAPE}, {"TARGET", 1, L_LFO_TARGET, 1, F_TARGET}}},
    {"MIXER", {{"LEVEL", 1, L_LEVEL, 2, F_NUM}, {"PAN", 1, L_PAN, 2, F_NUM},
               {"MODE", 1, L_MODE, 1, F_MODE}, {"RANGE", 1, L_RANGE, 1, F_NUM}}},
    {"ENSEMBLE", {{"COHERENCE", 0, G_COHERENCE, 2, F_COHERE}, {"DRIFT", 1, L_LFO_DEPTH, 2, F_NUM},
                  {"WANDER", 1, L_LFO_RATE, 2, F_NUM}, {"EXCURSION", 1, L_PROB, 2, F_NUM}}},
    {"CYCLE", {{"BARS", 1, L_LENGTH, 1, F_NUM}, {"VOICES", 1, L_HITS, 1, F_NUM},
               {"HOLD", 1, L_GATE, 2, F_NUM}, {"TUNING", 1, L_RANGE, 1, F_TUNE}}},
    {"TIMBRE", {{"TIMBRE", 1, L_MACHINE, 1, F_TIMBRE}, {"BRIGHT", 1, L_INDEX, 2, F_NUM},
                {"SPAN", 1, L_RATIO, 1, F_NUM}, {"UNISON", 1, L_FEEDBACK, 2, F_NUM}}},
    {"BREATH", {{"SWELL", 1, L_ATTACK, 2, F_NUM}, {"FADE", 1, L_RELEASE, 2, F_NUM},
                {"GLIDE", 1, L_DETUNE, 2, F_GLIDE}, {"GRAIN", 1, L_MUTATION, 2, F_NUM}}},
    {"TONE", {{"CUTOFF", 1, L_CUTOFF, 2, F_NUM}, {"RESONANCE", 1, L_RESO, 2, F_NUM},
              {"BLOOM", 1, L_BLOOM, 2, F_NUM}, {"DRIVE", 1, L_DRIVE, 2, F_NUM}}},
    {"VOICES", {{"LEVEL", 1, L_LEVEL, 2, F_NUM}, {"OCTAVE", 1, L_OCTAVE, 1, F_OCT},
                {"WIDTH", 1, L_WIDTH, 2, F_NUM}, {"PAN", 1, L_PAN, 2, F_NUM}}},
    {"HALL", {{"SIZE", 0, G_FXP + FX_SIZE, 2, F_NUM}, {"DAMP", 0, G_FXP + FX_DAMP, 2, F_NUM},
              {"MIX", 0, G_FXP + FX_MIX, 2, F_NUM}, {"MOTION", 0, G_FXP + FX_MOD, 2, F_NUM}}},
    {"ECHO", {{"TIME", 0, G_FXP + FX_TIME, 1, F_DIV}, {"FEEDBACK", 0, G_FXP + FX_FDBK, 2, F_NUM},
              {"ECHO SEND", 1, L_DELAY, 2, F_NUM}, {"HALL SEND", 1, L_REVERB, 2, F_NUM}}},
    {"ILLUSION", {{"HAAS", 0, G_FXP + FX_HAAS, 2, F_NUM}, {"TARTINI", 0, G_FXP + FX_TARTINI, 2, F_NUM},
                  {"DEUTSCH", 0, G_FXP + FX_DEUTSCH, 2, F_NUM}, {"DOPPLER", 0, G_FXP + FX_DOPPLER, 2, F_NUM}}},
    {"ILLUSION 2", {{"WAVES", 0, G_FXP + FX_WLEVEL, 2, F_NUM}, {"DENSITY", 0, G_FXP + FX_DENSITY, 2, F_NUM},
                    {"TENSION", 0, G_FXP + FX_TENSION, 2, F_NUM}, {"SPREAD", 0, G_FXP + FX_SPREAD, 2, F_NUM}}},
    /* the sound fabric: the keys' envelope, the pulse, its figure, the phrases, their sends */
    {"KEYS", {{"ATTACK", 0, G_FXP + FX_KA, 2, F_KATT}, {"DECAY", 0, G_FXP + FX_KD, 2, F_KDEC},
              {"SUSTAIN", 0, G_FXP + FX_KS, 2, F_NUM}, {"RELEASE", 0, G_FXP + FX_KR, 2, F_KREL}}},
    {"PULSE", {{"RATE", 0, G_FXP + FX_PRATE, 2, F_NUM}, {"LENGTH", 0, G_FXP + FX_PLEN, 2, F_PNOTES},
               {"DENSITY", 0, G_FXP + FX_PDENS, 2, F_NUM}, {"LEVEL", 0, G_FXP + FX_PLEVEL, 2, F_NUM}}},
    {"FIGURE", {{"SHAPE", 0, G_FXP + FX_FSHAPE, 1, F_FIGURE}, {"SPAN", 0, G_FXP + FX_FSPAN, 2, F_NUM},
                {"STRAY", 0, G_FXP + FX_FSTRAY, 2, F_NUM}, {"ACCENT", 0, G_FXP + FX_FACCENT, 2, F_NUM}}},
    {"PHRASES", {{"OFTEN", 0, G_FXP + FX_HOFTEN, 2, F_NUM}, {"LENGTH", 0, G_FXP + FX_HLEN, 2, F_HNOTES},
                 {"RANGE", 0, G_FXP + FX_HRANGE, 2, F_NUM}, {"ANSWER", 0, G_FXP + FX_HANSWER, 2, F_NUM}}},
    {"SENDS", {{"PULSE ECHO", 0, G_FXP + FX_SPE, 2, F_NUM}, {"PULSE HALL", 0, G_FXP + FX_SPH, 2, F_NUM},
               {"KEYS ECHO", 0, G_FXP + FX_SKE, 2, F_NUM}, {"KEYS HALL", 0, G_FXP + FX_SKH, 2, F_NUM}}},
    /* the picture (EDIT, EDIT again): which world, how fast it moves, how much the beats flash, its colours turned */
    {"VISUALS", {{"WORLD", 2, 0, 1, F_WORLD}, {"SPEED", 2, 1, 2, F_NUM}, {"REACT", 2, 2, 2, F_NUM},
                 {"COLOUR", 2, 3, 2, F_NUM}}},
    /* the whole music at once (HOME again), the director (HOME again), how the lines go (SEQ) */
    {"MACROS", {{"DENSITY", 0, G_FXP + FX_DENS, 2, F_NUM}, {"MEMORY", 0, G_FXP + FX_MEM, 2, F_NUM},
                {"TENSION", 0, G_FXP + FX_TENS, 2, F_NUM}, {"EVOLVE", 0, G_EVO, 2, F_NUM}}},
    {"DIRECTOR", {{"DIRECTOR", 0, G_FXP + FX_DIR, 1, F_DIRECT}, {"STATE", 0, G_FXP + FX_DSTATE, 1, F_STATE},
                  {"PACE", 0, G_FXP + FX_DPACE, 2, F_NUM}, {"DEPTH", 0, G_FXP + FX_DDEPTH, 2, F_NUM}}},
    {"LINES", {{"SECOND", 0, G_FXP + FX_SECOND, 2, F_NUM}, {"SILENCE", 0, G_FXP + FX_SIL, 2, F_NUM},
               {"LANES", 0, G_FXP + FX_LANES, 2, F_NUM}, {"VARY", 0, G_FXP + FX_VARY, 2, F_NUM}}},
    /* the focused layer's second LFO; the ensemble's first */
    {"LFO 2", {{"RATE", 3, 0, 2, F_HZ2}, {"DEPTH", 3, 1, 2, F_NUM}, {"SHAPE", 3, 2, 1, F_SHAPE},
               {"TARGET", 3, 3, 1, F_TARGET}}},
    {"LFO 1", {{"RATE", 0, G_FXP + FX_ELR, 2, F_HZ2}, {"DEPTH", 0, G_FXP + FX_ELD, 2, F_NUM},
               {"SHAPE", 1, L_LFO_SHAPE, 1, F_SHAPE}, {"TARGET", 1, L_LFO_TARGET, 1, F_TARGET}}},
    /* the texture beside the notes (waves.inc) */
    {"WAVES", {{"WAVES", 0, G_FXP + FX_WAVE, 1, F_WAVE}, {"LEVEL", 0, G_FXP + FX_WLEVEL, 2, F_NUM},
               {"MOTION", 0, G_FXP + FX_WMOTION, 2, F_NUM}, {"TONE", 0, G_FXP + FX_WTONE, 2, F_NUM}}},
    /* what plays the keys, and what plays the pulse and the phrases (ENV, a third time); how loud and how often those are */
    {"SOUNDS", {{"KEYS SOUND", 0, G_FXP + FX_KSND, 1, F_INSTR}, {"LEAD SOUND", 0, G_FXP + FX_LSND, 1, F_INSTR},
                {"PULSE LEVEL", 0, G_FXP + FX_PLEVEL, 2, F_NUM}, {"PHRASES", 0, G_FXP + FX_HOFTEN, 2, F_NUM}}},
    /* the mastering chain (master.inc), one for every scene (SEL + GLO again) */
    {"MASTER", {{"LOWS", 2, 4, 2, F_NUM}, {"HIGHS", 2, 5, 2, F_NUM}, {"GLUE", 2, 6, 2, F_NUM}, {"AMOUNT", 2, 7, 2, F_NUM}}},
    {"MASTER 2", {{"WIDTH", 2, 8, 2, F_NUM}}}, /* (the other three knobs: nothing) */
};

static struct {
    int page;
    uint32_t btn, keys;
    int perf, perf_held;                    /* the effects over the mix that are on; whose key is down since it went on */
    uint32_t perf_at[6];                    /* (since when) */
    int home_from;                          /* HOME pressed on this page of its own (P_HOME, MACROS, DIRECTOR: the
                                             * next at its release, if it was not held for something else); -1 */
    uint32_t fx_used;                       /* ... while FX was: no page of its own on release */
    uint32_t sel_used;                      /* something else happened while SEL was held: no MIXER page on release */
    int keynote[NKEYS];                     /* the note a held key started (-1: none) */
    int keychord[NKEYS];                    /* 1: a held key set a chord or a root */
    char msg[2][24];
    uint32_t msg_until;
    uint32_t touched;                       /* when a hand was last on it (the whole screen to the picture after) */
    int strip;                              /* the next strip of the visual world to draw */
    int drawn;                              /* a frame has run (the screen is the app's) */
    int row;                                /* the strip's next row (the browser's emulator draws rows) */
    uint32_t tick;                          /* the worlds' animation clock: one step a whole picture */
    uint32_t bar_hash;                      /* what the bars showed last: redrawn only on a change */
    uint32_t bar_at;
} ui;

#define VIS_Y0 20
#define VIS_STRIPS 15                       /* 15 strips of 12 rows: rows 20 .. 199 */
#define FOOT_Y 200

static int focus(void) { return snap_g[G_FOCUS] & 3; }
static int focus_gen(void) { return snap_l[focus()][L_GEN]; }

/* the page the 4 knobs act on: a convergence layer has its own two */
static int page_now(void)
{
    if (focus_gen() == GEN_CONVERGE) {      /* the ensemble's own pages */
        if (ui.page == P_HOME) return P_CONVERGE;
        if (ui.page == P_SEQ) return P_SHAPE;
        if (ui.page == P_EDIT) return P_ESOUND;
        if (ui.page == P_ENV) return P_EENV;
        if (ui.page == P_LFO) return P_ETONE;
        if (ui.page == P_MIX) return P_EMIX;
    } else if (ui.page == P_ELFO)
        return P_LFO; /* (a grid layer's first LFO) */
    else if (ui.page == P_PULSE || ui.page == P_FIGURE || ui.page == P_PHRASES)
        return P_SEQ; /* (the pulse's pages are the ensemble's: a grid layer shows its SEQUENCE) */
    return ui.page;
}

static void text_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

static int lfo2_id(const control_t *c) { return G_FXP + FX_L2 + 4 * focus() + c->id; }
static int control_value(const control_t *c)
{
    if (c->layer == 3) return snap_g[lfo2_id(c)];
    if (c->layer == 2) return c->id == 0 ? the_world() : c->id > 3 ? st.master[c->id - 4] : st.vis[c->id - 1];
    return c->layer ? snap_l[focus()][c->id] : snap_g[c->id];
}

static void fixed_text(int n, int decimals, char *b) /* n / 10^decimals, as "1.4" or "0.06" */
{
    int d = decimals == 2 ? 100 : 10;
    char f[8];
    int_text(n / d, b);
    text_cat(b, ".");
    int r = n % d;
    if (decimals == 2 && r < 10) text_cat(b, "0");
    int_text(r, f);
    text_cat(b, f);
}
/* a knob's speed: one detent turned slowly moves a value by 1; detents in quick succession the same way move it
 * further, x2 from the 4th, x4 from the 10th, x8 from the 24th (a sweep across 0 .. 200 in a quick turn or two) */
static struct {
    uint32_t at;
    int run, dir;
} knob_run[4];
static int knob_speed(int k, int32_t e)
{
    uint32_t now = plat_ms();
    int dir = e > 0 ? 1 : -1, n = e > 0 ? (int)e : (int)-e;
    if (now - knob_run[k].at > 150 || dir != knob_run[k].dir) knob_run[k].run = 0;
    knob_run[k].run += n;
    knob_run[k].at = now;
    knob_run[k].dir = dir;
    int r = knob_run[k].run;
    return r < 4 ? 1 : r < 10 ? 2 : r < 24 ? 4 : 8;
}
static void value_text(const control_t *c, int v, char *b)
{
    const char *s = 0;
    switch (c->fmt) {
    case F_NOTE: s = NOTES[(unsigned)v % 12u]; break;
    case F_SCALE: s = SCALES[(unsigned)v % 10u]; break;
    case F_CHORD: s = ROMAN[(unsigned)v % 7u]; break;
    case F_FORM: s = FORMS[(unsigned)v % 10u]; break;
    case F_MACH: s = MACHINES[(unsigned)v % 16u]; break;
    case F_GEN: s = GENS[(unsigned)v % 11u]; break;
    case F_MODE: s = MODES[(unsigned)v % 4u]; break;
    case F_SHAPE: s = SHAPES[(unsigned)v % 4u]; break;
    case F_TARGET: /* (LFO RATE: the other one's) */
        s = focus_gen() == GEN_CONVERGE ? ETARGETS[(unsigned)v % 14u] : TARGETS[(unsigned)clamp(v, 0, 11)];
        break;
    case F_SYNC: s = v ? "INTERNAL" : "AUTO"; break;
    case F_ONOFF: s = v ? "ON" : "OFF"; break;
    case F_COHERE: if (v < 0) s = "AUTO"; break;
    case F_TIMBRE: s = TIMBRES[(unsigned)v % 16u]; break;
    case F_INSTR: s = v ? TIMBRES[(unsigned)(v - 1) % 16u] : "AS VOICES"; break;
    case F_WAVE: s = WAVES[(unsigned)clamp(v, 0, 8)]; break;
    case F_TUNE: s = TUNINGS[(unsigned)(v - 1) % 4u]; break;
    case F_OCT: {
        static const char *const O[5] = {"-2", "-1", "0", "+1", "+2"};
        s = O[(unsigned)clamp(v, 0, 4)];
        break;
    }
    case F_DIV: {
        static const char *const D[5] = {"1/8", "3/16", "1/4", "3/8", "1/2"};
        s = D[(unsigned)clamp(v, 0, 4)];
        break;
    }
    case F_FIGURE: {
        static const char *const F[4] = {"UP", "DOWN", "UPDOWN", "WALK"};
        s = F[(unsigned)clamp(v, 0, 3)];
        break;
    }
    case F_PNOTES:
    case F_HNOTES: /* how many notes the value makes (pulse 3..8, phrases 3..7) */
        int_text(3 + (clamp(v, 0, 100) * (c->fmt == F_PNOTES ? 5 : 4) + 50) / 100, b);
        text_cat(b, " NOTES");
        return;
    case F_CHAN: int_text(v + 1, b); return;
    case F_DIRECT: s = DIRECTS[(unsigned)clamp(v, 0, 2)]; break;
    case F_STATE: s = STATES[(unsigned)v % 8u]; break;
    case F_WORLD: s = WORLDS[world_of(v)]; break;
    case F_ATT:
    case F_REL:
    case F_KATT:
    case F_KDEC:
    case F_KREL:
    case F_GLIDE: { /* "12 MS", "1.4 S", "33 S" */
        float t = c->fmt == F_ATT    ? morph_attack_s(v)
                  : c->fmt == F_REL  ? morph_release_s(v)
                  : c->fmt == F_KATT ? morph_key_attack_s(v)
                  : c->fmt == F_KDEC ? morph_key_decay_s(v)
                  : c->fmt == F_KREL ? morph_key_release_s(v)
                                     : morph_glide_s(v);
        if (t < .9995f) {
            int_text((int)(t * 1000 + .5f), b);
            text_cat(b, " MS");
        } else {
            if (t < 9.95f) fixed_text((int)(t * 10 + .5f), 1, b);
            else int_text((int)(t + .5f), b);
            text_cat(b, " S");
        }
        return;
    }
    case F_HZ:
    case F_HZ2: { /* "0.06 HZ", "2.5 HZ", "20 HZ"; slower than one in ten seconds, a turn's time: "33 S" */
        float f = c->fmt == F_HZ ? morph_lfo_hz(v) : morph_lfo2_hz(v);
        if (c->fmt == F_HZ2 && f < .1f) {
            int_text((int)(1 / f + .5f), b);
            text_cat(b, " S");
            return;
        }
        if (f < 1) fixed_text((int)(f * 100 + .5f), 2, b);
        else if (f < 10) fixed_text((int)(f * 10 + .5f), 1, b);
        else int_text((int)(f + .5f), b);
        text_cat(b, " HZ");
        return;
    }
    case F_GATE: /* of a step (a sixteenth): "55%", "800%" */
        int_text((int)(morph_gate_beats(v) * 400 + .5f), b);
        text_cat(b, "%");
        return;
    }
    if (s) {
        b[0] = 0;
        text_cat(b, s);
    } else {
        int_text(v, b);
    }
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (ann_on()) {
        char t[52] = "";
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

static void turn(const control_t *c, int32_t e, int knob) /* knob: K1 .. K4 (0 .. 3), or -1 */
{
    if (!c->label) return;
    /* (step 2 marks the 0 .. 100 kind: now by 1, faster with speed; step 1 the counted kind, a detent a value) */
    int v = control_value(c) + (c->step == 2 && knob >= 0 ? (int)e * knob_speed(knob, e) : (int)e * c->step);
    int further = c->fmt == F_ATT || c->fmt == F_REL || c->fmt == F_HZ || c->fmt == F_GATE;
    int times = c->fmt == F_KATT || c->fmt == F_KDEC || c->fmt == F_KREL || c->fmt == F_GLIDE || c->fmt == F_HZ2;
    if (further) v = clamp(v, 0, 250);
    else if (times) v = clamp(v, 0, 200);
    else if (c->fmt == F_SHAPE) v = clamp(v, 0, 3);
    else if (c->fmt == F_TARGET) v = clamp(v, 0, focus_gen() == GEN_CONVERGE ? 13 : 11);
    else if (c->layer == 1 && c->id == L_DETUNE) v = clamp(v, 0, 100); /* (a grid layer's; GLIDE goes on) */
    else if (c->layer == 1 && (c->id == L_ATTACK || c->id == L_RELEASE || c->id == L_LFO_RATE || c->id == L_GATE))
        v = clamp(v, 0, 100); /* (the same values on the ensemble's pages: its own 0 .. 100) */
    char t[16];
    if (c->fmt == F_NOTE) v = ((v % 12) + 12) % 12;
    if (c->fmt == F_MACH) v = clamp(v, 0, 15);
    if (c->fmt == F_TIMBRE) v = clamp(v, 0, 15); /* (the name said must be the one that plays: no wrapping round) */
    if (c->fmt == F_INSTR) v = clamp(v, 0, 16);
    if (c->fmt == F_FIGURE) v = clamp(v, 0, 3);
    if (c->fmt == F_WAVE) v = clamp(v, 0, 8);
    if (c->fmt == F_DIRECT) v = clamp(v, 0, 2);
    if (c->fmt == F_STATE) v = ((v % 8) + 8) % 8; /* (round) */
    if (c->fmt == F_SCALE || c->fmt == F_FORM) v = clamp(v, 0, 9);
    if (c->fmt == F_PNOTES || c->fmt == F_HNOTES) v = clamp(v, 0, 100);
    if (c->fmt == F_COHERE && v < -1) v = -1;
    if (c->layer == 2) { /* the VISUALS page: the app's own */
        char t[16];
        if (c->id == 0) {
            v = world_step(the_world(), v - the_world()); /* (round the worlds, as SELECT) */
            set_world(v);
        } else if (c->id > 3) {
            v = clamp(v, 0, 100);
            st.master[c->id - 4] = (uint8_t)v;
            post(C_MASTER, c->id - 4, v);
            st.dirty = 1;
        } else {
            v = clamp(v, 0, 100);
            st.vis[c->id - 1] = v;
            vis_apply();
            st.dirty = 1;
        }
        value_text(c, v, t);
        app_say(c->label, t);
        return;
    }
    if (c->layer == 3) {
        if (c->id == 1) v = clamp(v, 0, 100);
        post(C_SET, lfo2_id(c), v);
    } else if (c->layer) post(C_LAYER, focus() * 32 + c->id, v);
    else post(C_SET, c->id, v);
    st.dirty = 1;
    /* what the engine will take, for the message (its clamps are the truth; the bar shows them next frame) */
    if (c->fmt == F_NUM || c->fmt == F_CHAN || c->fmt == F_COHERE) v = clamp(v, c->fmt == F_COHERE ? -1 : 0, 999);
    if (c->fmt == F_TUNE) v = clamp(v, 1, 4);
    if (!c->layer && c->id == G_FXP + FX_FDBK) v = clamp(v, 0, 95);
    if (!c->layer && c->id >= G_FXP + FX_HAAS && c->id < G_FXP + FX_N && !times) v = clamp(v, 0, 100);
    if (c->fmt == F_OCT || c->fmt == F_DIV) v = clamp(v, 0, 4);
    value_text(c, v, t);
    app_say(c->label, t);
}

static void scene_select(int32_t e)
{
    int s = ((snap_g[G_SCENE] + e) % NSCENES + NSCENES) % NSCENES;
    char t[24];
    post(C_SCENE, s, 0);
    int_text(s + 1, t);
    text_cat(t, " ");
    text_cat(t, morph_preset_name(s));
    app_say(snap_g[G_RUN] ? "NEXT BAR" : "SCENE", t);
}

static void save_request(void)
{
    post(C_STORE, snap_g[G_SCENE], 0);
    st.save_ack = mg_wr;                    /* done when the render has applied up to here */
    st.save_state = 1;
}

static void save_run(void)                 /* main loop: the copy, then the flash write once stopped */
{
    if (st.save_state == 1 && (int32_t)(snap_acks - st.save_ack) >= 0) {
        session_build();
        st.save_state = 2;
        if (snap_g[G_RUN]) app_say("SAVE", "AT STOP");
    }
    if (st.save_state == 2 && !snap_g[G_RUN]) { /* a flash write stalls the sound: never while it plays */
        /* (the later scenes first: a cut between them leaves the old session, which still names its own scene) */
        st.save_rc = bank_save(OBJ_BANK3, 16);
        if (st.save_rc == 0) st.save_rc = bank_save(OBJ_BANK2, 8);
        if (st.save_rc == 0) st.save_rc = plat_store_save(OBJ_SESSION, &ses, sizeof ses);
        st.save_state = 0;
        st.saves++;
        if (st.save_rc == 0) st.dirty = 0;
        app_say("SAVE", st.save_rc == 0 ? "DONE" : "FAILED");
    }
}

static int white_index(uint32_t k)
{
    static const uint8_t W[16] = PLAT_WHITE_KEYS;
    for (int i = 0; i < 16; i++)
        if (W[i] == k) return i;
    return -1;
}
static int black_index(uint32_t k)
{
    static const uint8_t B[11] = PLAT_BLACK_KEYS;
    for (int i = 0; i < 11; i++)
        if (B[i] == k) return i;
    return -1;
}

/* FX + OP1 .. OP6 (the first six black keys): an effect over the mix. A tap: on, and again: off; held longer: while
 * it is held */
#define PERF_HOLD 400u
static void perf_set(int mask)
{
    ui.perf = mask;
    ui.bar_at = 0, ui.bar_hash = 0; /* (its label at once) */
    post(C_PERF, mask, 0);
}
static void key_down(uint32_t k, uint32_t btn)
{
    int w = white_index(k), b = black_index(k);
    ui.keynote[k] = -1;
    ui.keychord[k] = 0;
    if (btn >> B_SEL & 1u) {                /* SEL + the first four white keys: layers A..D on or off */
        ui.sel_used = 1;
        if (w >= 0 && w < 4) {
            post(C_SET, G_MASK, snap_g[G_MASK] ^ (1 << w));
            st.dirty = 1;
            app_say(LAYER_NAME[w], (snap_g[G_MASK] >> w & 1) ? "OFF" : "ON");
        }
        return;
    }
    if ((btn >> B_FX & 1u) && b >= 0 && b < 6) { /* FX + OP1 .. OP6: an effect over the mix (the other keys play on) */
        const int on = !(ui.perf >> b & 1);
        ui.fx_used = 1;
        perf_set(ui.perf ^ 1 << b);
        if (on) ui.perf_held |= 1 << b, ui.perf_at[b] = plat_ms();
        app_say(PERF_FX[b], on ? "ON" : "OFF");
        ui.keynote[k] = -3;
        return;
    }
    if (st.kbd == 2) {                      /* chromatic: every key a note, F3 up */
        ui.keynote[k] = clamp(53 + (int)k + 12 * st.octave, 0, 127);
    } else if (b >= 0) {                    /* the black keys: the momentary transformations */
        post(C_FX, b, 1);
        ui.keynote[k] = -2;
        return;
    } else if (st.kbd == 1) {               /* chords: I..VII, then the roots C..G# */
        ui.keychord[k] = 1;
        if (w < 7) {
            post(C_SET, G_CHORD, w);
            app_say("CHORD", ROMAN[w]);
        } else {
            post(C_SET, G_ROOT, w - 7);
            app_say("ROOT", NOTES[w - 7]);
        }
        st.dirty = 1;
        return;
    } else {                                /* scale notes from the root, three octaves of the scale */
        int sc = snap_g[G_SCALE] % 10, per = sc == 5 ? 5 : 7;
        ui.keynote[k] = clamp(48 + snap_g[G_ROOT] + SCALE_STEPS[sc][w % per] + 12 * (w / per + st.octave), 0, 127);
    }
    post(C_LOCAL, ui.keynote[k], 100);
}

static void key_up(uint32_t k)
{
    if (ui.keynote[k] >= 0) post(C_LOCAL, ui.keynote[k], 0);
    else if (ui.keynote[k] == -2) post(C_FX, black_index(k), 0);
    else if (ui.keynote[k] == -3) {
        const int i = black_index(k);
        if ((ui.perf_held >> i & 1) && plat_ms() - ui.perf_at[i] > PERF_HOLD) perf_set(ui.perf & ~(1 << i));
        ui.perf_held &= ~(1 << i);
    }
    ui.keynote[k] = -1;
}

static void fx_page(void) /* FX, HALL, ECHO, WAVES, ILLUSION, ILLUSION 2, SENDS */
{
    ui.page = ui.page == P_FX         ? P_HALL
              : ui.page == P_HALL     ? P_ECHO
              : ui.page == P_ECHO     ? P_WAVES
              : ui.page == P_WAVES    ? P_ILLUSION
              : ui.page == P_ILLUSION ? P_ILLUSION2
              : ui.page == P_ILLUSION2 ? P_SENDS
                                      : P_FX;
}

static void button_down(uint32_t b, uint32_t btn)
{
    int sel = btn >> B_SEL & 1u;
    if (b != B_SEL && sel) ui.sel_used = 1;
    if (b != B_FX) ui.fx_used = 1;
    if (b != B_HOME) ui.home_from = -1;
    if ((btn >> B_HOME & 1u) && b <= B_GLO) { /* HOME + the first row (FX .. GLO): a screen effect on or off */
        static const uint8_t BIT[6] = {[B_FX] = 0, [B_SEL] = 1, [B_ENV] = 2, [B_LFO] = 3, [B_EDIT] = 4, [B_GLO] = 5};
        int i = BIT[b];
        st.screen ^= 1 << i;
        ui.bar_at = 0, ui.bar_hash = 0;
        ui.sel_used |= b == B_SEL, ui.fx_used |= b == B_FX; /* (no page at its release) */
        app_say(SCREEN_FX[i], st.screen >> i & 1 ? "ON" : "OFF");
        return;
    }
    switch (b) {
    case B_SEL: ui.sel_used = 0; break;
    case B_HOME: /* HOME; again (a tap): MACROS, DIRECTOR, HOME */
        ui.home_from = ui.page == P_HOME || ui.page == P_MACROS || ui.page == P_DIRECTOR ? ui.page : -1;
        if (ui.home_from < 0) ui.page = P_HOME;
        break;
    case B_SEQ:
        if (sel) {
            post(C_CONVERGE, 0, 0);
            ui.page = P_HOME;
            st.dirty = 1;
            app_say("CONVERGENCE", "LOADED");
        } else if (focus_gen() == GEN_CONVERGE) { /* PULSE, FIGURE, PHRASES, LINES, CYCLE */
            ui.page = ui.page == P_PULSE     ? P_FIGURE
                      : ui.page == P_FIGURE  ? P_PHRASES
                      : ui.page == P_PHRASES ? P_LINES
                      : ui.page == P_LINES   ? P_SEQ
                                             : P_PULSE;
        } else { /* SEQUENCE, LINES */
            ui.page = page_now() == P_SEQ ? P_LINES : P_SEQ; /* (as shown: a pulse's page is SEQUENCE here) */
        }
        break;
    case B_GLO: ui.page = !sel ? P_GLO : ui.page == P_SETUP ? P_MASTER : ui.page == P_MASTER ? P_MASTER2 : P_SETUP; break; /* HARMONY; SETUP, MASTER, MASTER 2 */
    case B_FX: ui.fx_used = 0; break; /* (its pages at its release: fx_page) */
    case B_EDIT: ui.page = ui.page == P_EDIT ? P_VISUALS : P_EDIT; break; /* SOUND (or TIMBRE), VISUALS */
    case B_ENV: ui.page = ui.page == P_ENV ? P_KEYS : ui.page == P_KEYS ? P_SOUNDS : P_ENV; break; /* BREATH (or ENVELOPE), KEYS, SOUNDS */
    case B_LFO: /* LFO, LFO 2; on the ensemble TONE, LFO 1, LFO 2 */
        ui.page = ui.page == P_LFO    ? (focus_gen() == GEN_CONVERGE ? P_ELFO : P_LFO2)
                  : ui.page == P_ELFO ? P_LFO2
                                      : P_LFO;
        break;
    case B_PLAY:
        if (sel) {
            post(C_PANIC, 0, 0);
            ui.perf = ui.perf_held = 0;
            st.screen = 0;
            app_say("PANIC", "ALL OFF");
        } else {
            post(C_SET, G_TOGGLE, 1);
        }
        break;
    case B_SAVE:
        if (sel) {
            post(C_UNDO, 0, 0);
            app_say("UNDO", "PATTERN");
        } else {
            save_request();
        }
        break;
    case B_REC:
        post(C_CAPTURE, 4, sel);
        app_say("CAPTURE", sel ? "4 BARS SOLO" : "4 BARS");
        break;
    case B_ARP:
        if (sel) { /* SEL + ARP: the keyboard's layout */
            st.kbd = (st.kbd + 1) % 3;
            for (uint32_t k = 0; k < NKEYS; k++) key_up(k);
            app_say("KEYS", KBDS[st.kbd]);
        } else { /* ARP: the held keys become the pulse's notes */
            int on = !snap_g[G_ARP];
            post(C_SET, G_ARP, on);
            snap_g[G_ARP] = on; /* (lit at once, not a snapshot later) */
            st.dirty = 1;
            app_say("ARP", on ? "ON" : "OFF");
        }
        break;
    case B_OCTDN:
    case B_OCTUP: {
        char t[4] = {0};
        st.octave = clamp(st.octave + (b == B_OCTUP ? 1 : -1), -2, 2);
        t[0] = st.octave < 0 ? '-' : '+';
        t[1] = (char)('0' + (st.octave < 0 ? -st.octave : st.octave));
        app_say("OCTAVE", t);
        break;
    }
    }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), k;
    int32_t e;
    int turned = 0;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) button_down(k, btn);
    }
    if (!(btn >> B_SEL & 1u) && (ui.btn >> B_SEL & 1u) && !ui.sel_used) ui.page = P_MIX;   /* SEL alone */
    if (!(btn >> B_FX & 1u) && (ui.btn >> B_FX & 1u) && !ui.fx_used) fx_page();   /* FX alone */
    if (!(btn >> B_HOME & 1u) && (ui.btn >> B_HOME & 1u) && ui.home_from >= 0) {            /* HOME alone, again */
        ui.page = ui.home_from == P_HOME ? P_MACROS : ui.home_from == P_MACROS ? P_DIRECTOR : P_HOME;
        ui.home_from = -1;
    }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) key_down(k, btn);
        else if (!(keys & bit) && (ui.keys & bit)) key_up(k);
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        turned = 1;
        if (btn >> B_SEL & 1u) {            /* SEL + SELECT: the layer the pages act on (SEL alone: its MIX) */
            int f = ((focus() + e) % 4 + 4) % 4;
            ui.sel_used = 1;
            post(C_SET, G_FOCUS, f);
            app_say("LAYER", LAYER_NAME[f]);
        } else {                            /* the visual world */
            int w = world_step(the_world(), e);
            set_world(w);
            app_say("WORLD", WORLDS[w]);
        }
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        turned = 1;
        control_t c = {"GENERATOR", 1, L_GEN, 1, F_GEN};
        turn(&c, e, -1);
    }
    if ((e = plat_enc(EN_PRESET)) != 0) turned = 1, scene_select(e);
    for (k = 0; k < 4; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) turned = 1, turn(&PAGES[page_now()].c[k], e, (int)k);
    if (btn || keys || btn != ui.btn || keys != ui.keys || turned) ui.touched = plat_ms();
    ui.btn = btn;
    ui.keys = keys;
}

static uint32_t lit_last, mid_last; /* (the scenarios: what lights() lit last; the keys it lit softly) */
static void lights(void)
{
    static const uint8_t PAGE_BTN[P_N] = {B_HOME, B_SEQ, B_GLO,  B_GLO,  B_FX,  B_EDIT, B_ENV, B_LFO, B_SEL,
                                          B_HOME, B_SEQ, B_EDIT, B_ENV, B_LFO, B_SEL, B_FX,  B_FX,
                                          B_FX,   B_FX,  B_ENV,  B_SEQ, B_SEQ, B_SEQ, B_FX,  B_EDIT,
                                          B_HOME, B_HOME, B_SEQ, B_LFO, B_LFO, B_FX, B_ENV, B_GLO, B_GLO};
    _Static_assert(P_MASTER2 == 33 && P_N == 34, "a page's button");
    static const uint8_t W[16] = PLAT_WHITE_KEYS, B[11] = PLAT_BLACK_KEYS;
    uint32_t lit = ui.btn | 1u << PAGE_BTN[ui.page], keys = ui.keys;
    if (snap_g[G_RUN]) lit |= 1u << B_PLAY;
    if (st.dirty || st.save_state) lit |= 1u << B_SAVE;
    if (snap_g[G_CAPTURE]) lit |= 1u << B_REC;
    if (snap_g[G_ARP]) lit |= 1u << B_ARP;
    lit_last = lit;
    if (st.kbd == 1) keys |= 1u << W[snap_g[G_CHORD] % 7];
    for (int i = 0; i < 11; i++)
        if (st.kbd != 2 && (snap_g[G_FX] >> i & 1)) keys |= 1u << B[i];
    plat_glow(1);
    plat_leds(lit, keys);
    /* softly, as long as it is on: an effect's own black key (OP1 .. OP6), a screen effect's own button (FX .. GLO) */
    uint32_t soft = 0;
    for (int i = 0; i < 6; i++)
        if (ui.perf >> i & 1) soft |= 1u << B[i];
    mid_last = soft;
    plat_lights_mid((uint32_t)st.screen & 63u & ~lit, soft & ~keys);
}

static void draw_world(uint32_t budget_ms);
static int draw_rows(int n);
/* THE WHOLE SCREEN: the worlds that draw 240 rows (morph_whole) take the bars' place too while no hand is on it, there
 * is nothing to say and no screen effect is on (those know the picture's 180 rows). A touch, and the bars are back */
#define WHOLE_AFTER 6000u
static int whole; /* (it has the bars' place now) */
static int whole_may(void)
{
    uint32_t now = plat_ms();
    return morph_whole(the_world()) && now - ui.touched > WHOLE_AFTER && now >= ui.msg_until && !gov_bypass && !st.screen && !ui.perf && !st.vis[2] &&
           !(snap_g[G_FX] & (1 << 10 | 1 << 6)) && !ann_on() && page_now() != P_VISUALS;
}
void app_input_only(void)
{
    input();
#ifdef PLAT_HOST
    if (ui.drawn) draw_world(0); /* (one strip a millisecond: see draw_world) */
#else
    /* the time between frames to the picture too: a row at a time for ~2 ms, then back to the loop (the keys and
     * buttons read at least that often) */
    if (ui.drawn) {
        uint32_t t0 = plat_ms();
        while (plat_ms() - t0 < 2u)
            if (draw_rows(1)) break;
    }
#endif
}

/* the header: the scene, sync and tempo, transport; or a message for a moment */
static void draw_header(uint32_t now)
{
    char t[24];
    cv_begin(240, 20, C_BLACK);
    if (gov_bypass) {
        cv_text(6, 2, &FONT_XS, "CPU LIMIT", C_HI);
        cv_text(80, 2, &FONT_XS, "PLAY, SCENE OR PANIC", C_GRAY);
    } else if (ui.perf || st.screen) { /* an effect over the mix, or on the screen: the bar lit, their names in it as long as they are on */
        char all[96] = ""; /* (all twelve: 83) */
        for (int i = 0; i < 6; i++)
            if (ui.perf >> i & 1) text_cat(all, all[0] ? " + " : ""), text_cat(all, PERF_FX[i]);
        for (int i = 0; i < 6; i++)
            if (st.screen >> i & 1) text_cat(all, all[0] ? " + " : ""), text_cat(all, SCREEN_FX[i]);
        cv_rect(0, 0, 240, 19, C_HI);
        if (now < ui.msg_until) { /* (a word on something else, or which went on or off: a moment) */
            int32_t x = cv_text(6, 2, &FONT_XS, ui.msg[0], C_BLACK);
            cv_text(x + 8, 2, &FONT_XS, ui.msg[1], C_BLACK);
        } else if (text_w(&FONT_XS, all) + 34 <= 236) {
            int32_t x = cv_text(6, 2, &FONT_XS, "FX", C_BLACK);
            cv_text(x + 8, 2, &FONT_XS, all, C_BLACK);
        } else
            cv_text(4, 5, &FONT_T, all, C_BLACK);
    } else if (now < ui.msg_until) {
        int32_t x = cv_text(6, 2, &FONT_XS, ui.msg[0], C_WHITE);
        cv_text(x + 8, 2, &FONT_XS, ui.msg[1], C_HI);
    } else {
        int s = snap_g[G_SCENE] % NSCENES;
        int_text(s + 1, t);
        int32_t x = cv_text(6, 2, &FONT_XS, t, C_HI);
        cv_text(x + 5, 2, &FONT_XS, morph_preset_name(s), C_WHITE);
        const char *sync = snap_g[G_EXT] ? (snap_g[G_CLOCK] ? "EXT" : "WAIT") : "INT";
        cv_text(150, 2, &FONT_XS, sync, snap_g[G_EXT] ? C_HI : C_GRAY);
        int_text(snap_g[G_BPM], t);
        cv_text(180, 2, &FONT_XS, t, C_WHITE);
        cv_text(210, 2, &FONT_XS, snap_g[G_RUN] ? "RUN" : "STOP", snap_g[G_RUN] ? C_HI : C_DIM);
    }
    cv_rect(0, 19, 240, 1, C_LINE);
    cv_blit(0, 0);
}

/* the bars: the page, the focused layer and the harmony; the four knobs */
static void draw_footer(void)
{
    const page_t *pg = &PAGES[page_now()];
    char t[24];
    int f = focus();
    cv_begin(240, 40, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    int32_t x = cv_text(4, 2, &FONT_XS, pg->name, C_HI);
    t[0] = 0;
    if (page_now() == P_SETUP) {            /* the audio load and what the governor kept: for the first runs */
        char n[12];
        text_cat(t, "CPU ");
        int_text((int32_t)plat_cpu_pct(), n);
        text_cat(t, n);
        text_cat(t, "% V");
        int_text(snap_g[G_CAP], n);
        text_cat(t, n);
        text_cat(t, " X");
        int_text((int32_t)plat_xruns(), n);
        text_cat(t, n);
        x = cv_text(x + 8, 2, &FONT_XS, t, C_WHITE);
    } else if (page_now() == P_VISUALS) {   /* the world's whole name: its column is too narrow for the long ones */
        value_text(&pg->c[0], control_value(&pg->c[0]), t);
        x = cv_text(x + 8, 2, &FONT_XS, t, C_WHITE);
    } else {
        text_cat(t, LAYER_NAME[f]);
        text_cat(t, " ");
        text_cat(t, snap_l[f][L_GEN] == GEN_CONVERGE ? TIMBRES[snap_l[f][L_MACHINE] % 16]
                                                     : MACHINES[snap_l[f][L_MACHINE] % 16]);
        text_cat(t, "/");
        text_cat(t, GENS[snap_l[f][L_GEN] % 11]);
        x = cv_text(x + 8, 2, &FONT_XS, t, (snap_g[G_MASK] >> f & 1) ? C_WHITE : C_DIM);
    }
    t[0] = 0;
    text_cat(t, NOTES[snap_g[G_ROOT] % 12]);
    text_cat(t, " ");
    text_cat(t, ROMAN[snap_g[G_CHORD] % 7]);
    cv_text(236 - text_w(&FONT_XS, t), 2, &FONT_XS, t, C_AMB);
    for (int i = 0; i < 4; i++) {
        const control_t *c = &pg->c[i];
        if (!c->label) continue; /* (MASTER 2 has one) */
        value_text(c, control_value(c), t);
        if (i < 3)                          /* never into the next value */
            while (text_w(&FONT_XS, t) > 57) {
                int n = 0;
                while (t[n]) n++;
                t[n - 1] = 0;
            }
        cv_text(4 + i * 59, 13, &FONT_T, c->label, C_GRAY);
        cv_text(4 + i * 59, 24, &FONT_XS, t, C_WHITE);
    }
    cv_blit(0, FOOT_Y);
}

static uint32_t bars_hash(uint32_t now)
{
    uint32_t h = 2166136261u;
    int32_t v[] = {ui.page, page_now(), snap_g[G_SCENE], snap_g[G_EXT], snap_g[G_CLOCK], snap_g[G_BPM],
                   snap_g[G_RUN], snap_g[G_ROOT], snap_g[G_CHORD], snap_g[G_MASK], focus(), (int32_t)(now < ui.msg_until),
                   (int32_t)ui.msg_until, gov_bypass, (int32_t)(snap_g[G_CAP] * 8 + gov_cvcap), ui.perf};
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) h = (h ^ (uint32_t)v[i]) * 16777619u;
    const page_t *pg = &PAGES[page_now()];
    for (int i = 0; i < 4; i++) h = (h ^ (uint32_t)control_value(&pg->c[i])) * 16777619u;
    for (int l = 0; l < 4; l++) h = (h ^ (uint32_t)(snap_l[l][L_MACHINE] * 16 + snap_l[l][L_GEN])) * 16777619u;
    return h;
}

/* draw_rows(n): the picture's next n computed rows at most; at its last, the picture shown; 1 then */
/* The picture: the world computed at the screen's own resolution into the memory the world leaves free (blocks.inc),
 * two rows at a time between everything else; once whole, through the screen effects, and sent in 15 strips of 12
 * rows, a strip a millisecond after the last (as the panel's bus takes it; the strips in turn in the canvas's two
 * halves) while the next picture's rows are computed: the screen changes a whole picture at once, never a line moving
 * down it.
 * Every other pixel of every other row is computed (the lattice), and the three between where the four around them
 * differ by fs_t[world] or more; where they agree, their blend. The edges are the world's own, to the pixel; only
 * smooth colour is ever blended. fs_t adapts, each world its own, to a picture every LR_PERIOD (20 a second): 0,
 * every pixel computed, when there is time, FS_MOST at most: past that a picture comes later, not softer. FS_MOST is
 * each world's own, where its edges still keep nine tenths of their strength or it no longer gains time. A world
 * whose time goes into each picture whatever its pixels (a deep zoom's refinement) does less of that first */
#define LR_PERIOD (50000u * PLAT_TICKS_PER_US)
#define LR_STRIPS 15
#define LR_GAP (1100u * PLAT_TICKS_PER_US) /* (a strip's 5.8 KB through the panel's bus) */
#define FS_ROWS 90                          /* (the lattice's rows, 120 pixels each) */
static const uint8_t FS_MOST[NWORLDS] = {28, 12, 8, 8, 8, 14, 11, 8, 32, 8, 18, 14, 8, 8, 8, 8,
                                         8, 8, 10, 8, 8, 24, 16, 32, 14, 8, 10, 24, 8, 24, 8, 8, 8, 8, 8, 8, 8, 8}; /* (green's 64 steps) */
static int lr_k;
static uint8_t fs_t[NWORLDS];
static int16_t lr_budget[NWORLDS]; /* each world's refinement, /256 (0: not yet, 256) */
static uint32_t lr_done, lr_pix;      /* when the last picture's rows were done; this one's rows after its first, ticks */
static uint32_t pic_cmp, pic_blt; /* the pictures' computing and sending, ticks, summed (the VISUALS readout) */
static uint32_t rf_evals, rf_pics; /* (and their pixels computed, pictures) */
/* the picture being shown: its effects, the next strip to go (LR_STRIPS: none), when the last went, and how much of
 * its buffer it still reads (from pr_free on) */
static int pr_strip = LR_STRIPS, pr_fx, pr_stp;
static const uint16_t *pr_base, *pr_in; /* (its bands' start, and the next to go) */
static uint32_t pr_free = ~0u, pr_at;
static uint32_t spread565(uint16_t p) { return ((uint32_t)p | (uint32_t)p << 16) & 0x07E0F81Fu; }
static uint32_t blend565(uint32_t a, uint32_t b, uint32_t w) { return ((a * (32u - w) + b * w) >> 5) & 0x07E0F81Fu; }
static void swap_row(uint16_t *d) /* a row's 240 pixels, each its bytes the other way round, two at once */
{
    typedef uint32_t __attribute__((may_alias)) Pair;
    Pair *const p = (Pair *)d;
    for (int x = 0; x < 120; x++) p[x] = (p[x] & 0x00FF00FFu) << 8 | (p[x] >> 8 & 0x00FF00FFu);
}
static void lr_strip(void) /* the shown picture's next strip, to the screen */
{
    uint32_t tb = plat_ticks24();
    const int fx = pr_fx, post = (fx >> 16 & 63) || (fx >> 24 & 127) || (fx & PERF_BITS) || (fx & (1 << 10 | 1 << 6)); /* (an effect) */
    const int s0 = pr_strip * 12;
    /* the canvas's half this strip goes from, once whatever went last is out (the bars and the footer go from the
     * canvas too: written while it went, the footer's last line came out broken) */
    uint16_t *half = &cv_px[(pr_strip & 1) * 12 * 240];
    lcd_sync();
    for (int b = 0; b < 3; b++) pr_in = morph_unpack4(pr_in, &half[b * 4 * 240], !post);
    if (post)
        for (int r = 0; r < 12; r++) {
            uint16_t *d = &half[r * 240];
            morph_post(VIS_Y0 + s0 + r, pr_stp, fx, d);
            swap_row(d);
        }
    lcd_blit(0, (uint32_t)(VIS_Y0 + s0), 240, 12, half); /* (left running: the next blit, or cv_begin, waits for it) */
    pr_strip++;
    pr_free = pr_strip < LR_STRIPS ? (uint32_t)(pr_in - pr_base) : ~0u;
    pr_at = plat_ticks24();
    pic_blt += pr_at - tb;
}
static void pr_show(void) /* a picture whole: the last one's strips all out, then its first */
{
    while (pr_strip < LR_STRIPS) lr_strip();
    pr_base = pr_in = morph_pic(the_world()), pr_strip = 0;
    pr_fx = (snap_g[G_FX] & 0x7FF) | (ui.perf & 31) << 11 | (ui.perf >> 5) << 22 | st.screen << 16 | st.vis[2] << 24, pr_stp = snap_g[G_STEP] & 0xFFFF;
    lr_strip();
}
static void lr_adapt(int world, uint32_t per) /* after a picture: its period; the next one's work */
{
    if (per >= 24u * LR_PERIOD) return; /* (after a pause: a page away, a world set up) */
    uint32_t pf = lr_pix / (per / 256u + 1u); /* (the pixels' share of the period, /256) */
    /* a picture's own work (a deep zoom's refinement) to the period first: less when late, more when there is time
     * (its pictures refine as far, over more of them; the other worlds have none and keep 256) */
    if (pf < 171) {
        int b = lr_budget[world] ? lr_budget[world] : 256;
        if (per > LR_PERIOD) b -= per > LR_PERIOD * 3 / 2 ? b / 4 : 16; /* (far too late: there in a few pictures) */
        else if (per < LR_PERIOD * 85u / 100u) b += 8;
        lr_budget[world] = (int16_t)(b < 48 ? 48 : b > 512 ? 512 : b);
    }
    int T = fs_t[world];
    if (per > LR_PERIOD && pf > 64) T += 1 + T / 4;
    else if (per < LR_PERIOD * 85u / 100u) T -= 1;
    fs_t[world] = (uint8_t)(T < 0 ? 0 : T > FS_MOST[world] ? FS_MOST[world] : T);
}
/* THE WORLDS DRAWN STRAIGHT TO THE SCREEN (morph_direct): 3 strips a call at most, one coloured while the last goes
 * out; a picture every DR_LEAST ms at most, its own work (morph_budget) as much as fits DR_PERIOD */
#define DR_LEAST 33
#ifdef PLAT_HOST
#define DR_STRIPS 1 /* (the simulators: a strip a call, and no more work in one than a block of sound has time for) */
#define DR_MOST 256
#else
#define DR_STRIPS 3
#define DR_MOST 768
#endif
#define DR_PERIOD (41600u * PLAT_TICKS_PER_US)
#define DR_ALL 21 /* (the whole screen's strips: two for the header's place, the last three and a half the footer's) */
static int dr_rows(int world)
{
    static uint32_t began, ms;
    static int from, to; /* (this picture's strips) */
    static int panel;    /* (its rows come in the panel's byte order) */
    if (lr_k == 0) {
        while (pr_strip < LR_STRIPS) lr_strip(); /* (another way's picture) */
        if (plat_ms() - ms < DR_LEAST) return 1;
        uint32_t now = plat_ticks24(), per = now - began;
        ms = plat_ms(), began = now;
        int b = lr_budget[world] ? lr_budget[world] : 256;
        if (per < 12u * DR_PERIOD) b += per > DR_PERIOD ? -16 : per < DR_PERIOD * 85u / 100u ? 8 : 0;
        lr_budget[world] = (int16_t)(b < 48 ? 48 : b > DR_MOST ? DR_MOST : b);
        morph_budget = lr_budget[world];
        pr_fx = (snap_g[G_FX] & 0x7FF) | (ui.perf & 31) << 11 | (ui.perf >> 5) << 22 | st.screen << 16 | st.vis[2] << 24, pr_stp = snap_g[G_STEP] & 0xFFFF;
        whole = whole_may();
        from = whole ? -2 : 0, to = whole ? DR_ALL - 2 : LR_STRIPS;
        panel = morph_direct_be(world, !((pr_fx >> 16 & 63) || (pr_fx >> 24 & 127) || (pr_fx & PERF_BITS) || (pr_fx & (1 << 10 | 1 << 6))));
        morph_direct_begin(world, (int)ui.tick, snap_g[G_ACT], snap_g[G_COLOR]);
        pic_cmp += plat_ticks24() - now;
        lr_k = 1;
        return 0;
    }
    uint32_t tb = plat_ticks24();
    if (lr_k == 1 && morph_direct_work(world)) {
        pic_cmp += plat_ticks24() - tb;
        return 0;
    }
    if (whole && !whole_may()) whole = 0, ui.bar_at = 0, ui.bar_hash = 0; /* (a touch: the rest of it between the bars) */
    const int fx = pr_fx, post = (fx >> 16 & 63) || (fx >> 24 & 127) || (fx & PERF_BITS) || (fx & (1 << 10 | 1 << 6));
    lcd_sync(); /* (the bars go from the canvas too) */
    for (int n = 0; n < DR_STRIPS && lr_k <= to - from; n++, lr_k++) {
        const int s = lr_k - 1 + from;
        if ((s < 0 || s >= LR_STRIPS) && !whole) continue;
        uint16_t *half = &cv_px[(s & 1) * 12 * 240];
        const int r0 = s == -2 ? 4 : 0, r1 = s == DR_ALL - 3 ? 4 : 12; /* (its rows on the screen) */
        for (int r = r0; r < r1; r++) {
            uint16_t *d = &half[r * 240];
            morph_direct_row(s * 12 + r, world, d);
            if (post) morph_post(VIS_Y0 + s * 12 + r, pr_stp, fx, d);
            if (!panel)
                swap_row(d);
        }
        lcd_blit(0, (uint32_t)(VIS_Y0 + s * 12 + r0), 240, (uint32_t)(r1 - r0), &half[r0 * 240]);
    }
    pic_blt += plat_ticks24() - tb;
    if (lr_k <= to - from) return 0;
    lr_k = 0;
    rf_pics++, rf_evals += 43200;
    ui.tick++;
    return 1;
}
/* draw_rows(n): the picture's next n computed rows at most, the shown picture's next strip when its time came; at
 * the last row, the picture shown (its first strip); 1 then */
static int draw_rows(int n)
{
    int world = the_world();
    static int lr_world = -1;
    if (world != lr_world) { /* another world: the last one's picture out first (its pool is the new one's), anew */
        while (pr_strip < LR_STRIPS) lr_strip();
        lr_world = world, lr_k = 0;
    }
#ifdef PLAT_HOST
    if (pr_strip < LR_STRIPS) lr_strip(); /* (the simulators' clock stands still: a strip a call) */
#else
    if (pr_strip < LR_STRIPS && plat_ticks24() - pr_at >= LR_GAP) lr_strip();
#endif
    if (morph_direct(world)) return dr_rows(world);
    if (lr_k == 0) lr_pix = 0; /* a new picture */
    uint32_t tc = plat_ticks24(), sent = pic_blt;
    for (; n > 0 && lr_k < FS_ROWS; n--, lr_k++) {
        uint32_t tr = plat_ticks24();
        if (lr_k & 1)
            while ((lr_k > 1 ? morph_pic_at() : 0) + MORPH_BAND > pr_free) lr_strip(); /* (the shown picture still reads there) */
        morph_budget = lr_budget[world] ? lr_budget[world] : 256;
        rf_evals += (uint32_t)morph_pair(lr_k, fs_t[world], world, (int)ui.tick, snap_g[G_ACT], snap_g[G_COLOR]);
        if (lr_k) lr_pix += plat_ticks24() - tr; /* (the first holds the picture's setting up) */
    }
    pic_cmp += plat_ticks24() - tc - (pic_blt - sent);
    if (lr_k < FS_ROWS) return 0;
    lr_k = 0;
    rf_pics++;
    pr_show();
    uint32_t now = plat_ticks24();
    lr_adapt(world, now - lr_done);
    lr_done = now;
    ui.tick++;
    return 1;
}
/* as many strips as the frame's budget lasts, to the picture's end. The simulator and the browser's emulator run
 * the device's clock in the sound's own thread, and that clock stands still while the app runs (the browser's sound
 * thread has no fine clock either): there the picture is drawn a few rows every millisecond (app_frame and
 * app_input_only), each world's rows about 0.2 ms of a computer's time, so no block of sound waits on a picture */
#ifdef PLAT_HOST
/* in quarter rows a millisecond (11: 2.75, the Julia sets and the like: 65 ms a picture, at least 15 a second) */
static const uint8_t HOST_ROWS4[NWORLDS] = {24, 28, 48, 24, 28, 24, 28, 48, 24, 12, 24, 12, 12, 11,
                                            11, 14, 12, 24, 24, 11, 11, 48, 48, 48, 12, 24, 24, 48,
                                            24, 24, 24, 24, 24, 24, 24, 24, 24, 24};
static int host_rows(int world)
{
    static int acc;
    acc += HOST_ROWS4[world];
    int n = acc >> 3; /* (pairs of the screen's rows) */
    acc &= 7;
    return n;
}
#endif
static void draw_world(uint32_t budget_ms)
{
#ifdef PLAT_HOST
    (void)budget_ms;
    draw_rows(host_rows(the_world()));
#else
    uint32_t t0 = plat_ms();
    while (!draw_rows(12) && plat_ms() - t0 < budget_ms) {
    }
#endif
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (uint32_t k = 0; k < NKEYS; k++) ui.keynote[k] = -1;
    ui.bar_hash = 0;
}

/* the SETUP page's load readout, to a screen reader every 2 s: the audio load, the voices the governor kept, and each
 * block's time in its parts (core.c morph_prof), microseconds; the engine is timed only while the page is open */
extern uint32_t (*morph_clock)(void);
extern uint32_t (*morph_eclock)(void);
extern volatile uint32_t morph_prof[8];
extern volatile uint32_t morph_eprof[5];
extern volatile uint32_t morph_emax[4];
extern volatile uint32_t morph_ewst[5];
extern uint32_t morph_bench_r[9];
void morph_bench(void);
static void load_readout(uint32_t now)
{
#ifndef PLAT_HOST
    static uint32_t last, base[4], ebase[4];
    if (page_now() == P_VISUALS) { /* the VISUALS page: the world on screen and its pictures a second (x10), 4 s */
        static uint32_t vlast, vtick;
        static int vworld = -1;
        if (the_world() != vworld) vworld = the_world(), vlast = now, vtick = ui.tick;
        if (now - vlast >= 4000u) {
            char w[64] = "W", m[12];
            int_text(vworld + 1, m);
            text_cat(w, m);
            text_cat(w, " PIC10 ");
            int_text((int32_t)((ui.tick - vtick) * 10000u / (now - vlast)), m);
            text_cat(w, m);
            uint32_t np = ui.tick - vtick ? ui.tick - vtick : 1;
            text_cat(w, " CMP ");
            int_text((int32_t)(pic_cmp / np / PLAT_TICKS_PER_US / 1000u), m);
            text_cat(w, m);
            text_cat(w, " BLT ");
            int_text((int32_t)(pic_blt / np / PLAT_TICKS_PER_US / 1000u), m);
            text_cat(w, m);
            text_cat(w, " LV ");
            int_text(fs_t[the_world()], m);
            text_cat(w, m);
            if (rf_pics) {
                text_cat(w, " EV ");
                int_text((int32_t)(rf_evals / rf_pics), m);
                text_cat(w, m);
            }
            rf_evals = rf_pics = 0;
            pic_cmp = pic_blt = 0;
            if (ann_on()) ann_say(w, 0, ANN_NOW);
            vlast = now, vtick = ui.tick;
        }
    }
    if (page_now() != P_SETUP) {
        morph_eclock = 0;
        return;
    }
    if (!morph_eclock) {
        for (int i = 0; i < 4; i++) base[i] = morph_prof[i], ebase[i] = morph_eprof[i];
        last = now;
        morph_eclock = plat_ticks24;
        return;
    }
    if (now - last < 2000u) return;
    {
        static int benched;
        if (!(benched++ % 3)) { /* (every third readout: beside the second core's load or not) */
            void (*bf)(void) = PLAT_FAR(morph_bench);
            bf();
            char b[160] = "BENCH", m[12];
            static const char *const BW[9] = {" LOOP ", " ADD ", " MUL ", " DIV ", " CVT ", " MUL4 ", " LDST ", " BR ", " TAB "};
            for (int i = 0; i < 9; i++) {
                text_cat(b, BW[i]);
                int_text((int32_t)(morph_bench_r[i] * 100u / 1024u), m); /* ticks x100 an iteration (24 ticks a us) */
                text_cat(b, m);
            }
            if (ann_on()) ann_say(b, 0, ANN_NOW);
            last = now;
            return;
        }
    }
    uint32_t d[4];
    uint32_t ed[4];
    for (int i = 0; i < 4; i++) d[i] = morph_prof[i] - base[i], base[i] = morph_prof[i];
    for (int i = 0; i < 4; i++) ed[i] = morph_eprof[i] - ebase[i], ebase[i] = morph_eprof[i];
    last = now;
    if (!d[3]) return;
    static const char *const W[3] = {" SYN ", " ENS ", " FX "};
    char t[380] = "LOAD CPU ", n[12];
    int_text((int32_t)plat_cpu_pct(), n);
    text_cat(t, n);
    text_cat(t, " V");
    int_text(snap_g[G_CAP], n);
    text_cat(t, n);
    for (int i = 0; i < 3; i++) {
        text_cat(t, W[i]);
        int_text((int32_t)(d[i] / d[3] / PLAT_TICKS_PER_US), n);
        text_cat(t, n);
    }
    text_cat(t, " MAX ");
    int_text((int32_t)(morph_prof[4] / PLAT_TICKS_PER_US), n);
    text_cat(t, n);
    text_cat(t, " STEP ");
    int_text((int32_t)(morph_prof[5] / PLAT_TICKS_PER_US), n);
    text_cat(t, n);
    text_cat(t, " SEQMAX ");
    int_text((int32_t)(morph_prof[6] / PLAT_TICKS_PER_US), n);
    text_cat(t, n);
    text_cat(t, " ENSMAX ");
    int_text((int32_t)(morph_prof[7] / PLAT_TICKS_PER_US), n);
    text_cat(t, n);
    {
        static const char *const MW[4] = {" MSTEP ", " MCTL ", " MASN ", " MRST "};
        for (int i = 0; i < 4; i++) {
            text_cat(t, MW[i]);
            int_text((int32_t)(morph_emax[i] / PLAT_TICKS_PER_US), n);
            text_cat(t, n);
            morph_emax[i] = 0;
        }
    }
    {
        static const char *const WW[5] = {" WPRE ", " WV ", " WPOST ", " WNV ", " WTIM "};
        for (int i = 0; i < 5; i++) {
            text_cat(t, WW[i]);
            int_text((int32_t)(i < 3 ? morph_ewst[i] / PLAT_TICKS_PER_US : morph_ewst[i]), n);
            text_cat(t, n);
        }
    }
    morph_prof[4] = morph_prof[5] = morph_prof[6] = morph_prof[7] = 0;
    if (d[3]) {
        static const char *const EW[3] = {" EPRE ", " EV ", " EPOST "};
        for (int i = 0; i < 3; i++) {
            text_cat(t, EW[i]);
            int_text((int32_t)(ed[i] / d[3] / PLAT_TICKS_PER_US), n);
            text_cat(t, n);
        }
        text_cat(t, " NV10 ");
        int_text((int32_t)(ed[3] * 10u / (d[3] * APP_BLOCK)), n);
        text_cat(t, n);
    }
    text_cat(t, plat_cpu2_on() ? " C2 ON" : " C2 OFF ");
    if (!plat_cpu2_on()) {
        int_text((int32_t)plat_cpu2_gave_up(), n);
        text_cat(t, n);
    }
    {
        static uint32_t tick0;
        text_cat(t, " PIC10 "); /* pictures in 10 s */
        int_text((int32_t)((ui.tick - tick0) * 5u), n);
        text_cat(t, n);
        tick0 = ui.tick;
    }
    text_cat(t, " US OV ");
    int_text((int32_t)gov_overloads, n);
    text_cat(t, n);
    if (ann_on()) ann_say(t, 0, ANN_NOW);
#else
    (void)now;
#endif
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    save_run();
    lights();
    if (ann_on() && ann_where()) {          /* a screen reader asks where it is: the scene and the page */
        char t[64] = "";
        text_cat(t, morph_preset_name(snap_g[G_SCENE] % NSCENES));
        text_cat(t, ". ");
        text_cat(t, PAGES[page_now()].name);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
    load_readout(now);
    uint32_t h = bars_hash(now);
    if (gov_bypass) ui.perf = ui.perf_held = 0; /* (its PANIC ended them) */
    if (whole && !whole_may()) whole = 0, ui.bar_hash = 0, ui.bar_at = 0;
    if (!whole && (h != ui.bar_hash || now - ui.bar_at > 500u)) {
        ui.bar_hash = h;
        ui.bar_at = now;
        draw_header(now);
        draw_footer();
    }
#ifndef PLAT_HOST
#endif
    draw_world(6u);
    ui.drawn = 1;
}

/* --------------------------------------------------------------------- the host's checks --- */
#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    static const struct {
        const char *name;
        int id;
    } G[] = {{"run", G_RUN}, {"ext", G_EXT}, {"bpm", G_BPM}, {"swing", G_SWING}, {"root", G_ROOT}, {"chord", G_CHORD},
             {"scene", G_SCENE}, {"focus", G_FOCUS}, {"mask", G_MASK}, {"chan", G_CHAN}, {"sync", G_SYNC},
             {"form", G_FORM}, {"step", G_STEP}, {"cap", G_CAP}, {"act", G_ACT}, {"clock", G_CLOCK},
             {"capture", G_CAPTURE}, {"scale", G_SCALE}};
    for (unsigned i = 0; i < sizeof G / sizeof *G; i++)
        if (!strcmp(what, G[i].name)) {
            *got = snap_g[G[i].id];
            return 1;
        }
    if (!strcmp(what, "page")) *got = page_now();
    else if (!strcmp(what, "dirty")) *got = st.dirty;
    else if (!strcmp(what, "saves")) *got = (int)st.saves;
    else if (!strcmp(what, "save_rc")) *got = st.save_rc;
    else if (!strcmp(what, "save_state")) *got = st.save_state;
    else if (!strcmp(what, "kbd")) *got = st.kbd;
    else if (!strcmp(what, "arp")) *got = snap_g[G_ARP];
    else if (!strcmp(what, "softkeys")) *got = (int)mid_last;
    else if (!strcmp(what, "arplit")) *got = (int)(lit_last >> B_ARP & 1u);
    else if (!strcmp(what, "world")) *got = the_world();
    else if (!strcmp(what, "whole")) *got = whole;
    else if (!strcmp(what, "screen")) *got = st.screen;
    else if (!strcmp(what, "vspeed")) *got = st.vis[0];
    else if (!strcmp(what, "vreact")) *got = st.vis[1];
    else if (!strcmp(what, "vcolour")) *got = st.vis[2];
    else if (!strncmp(what, "master", 6) && what[6] >= '0' && what[6] <= '4') *got = morph_master_get(what[6] - '0');
    else if (!strcmp(what, "machine")) *got = snap_l[focus()][L_MACHINE];
    else if (!strcmp(what, "gen")) *got = snap_l[focus()][L_GEN];
    else if (!strcmp(what, "hits")) *got = snap_l[focus()][L_HITS];
    else if (!strcmp(what, "level")) *got = snap_l[focus()][L_LEVEL];
    else if (!strcmp(what, "cutoff")) *got = snap_l[focus()][L_CUTOFF];
    else if (!strcmp(what, "attack")) *got = snap_l[focus()][L_ATTACK];
    else if (!strcmp(what, "release")) *got = snap_l[focus()][L_RELEASE];
    else if (!strcmp(what, "lforate")) *got = snap_l[focus()][L_LFO_RATE];
    else if (!strcmp(what, "lfotarget")) *got = snap_l[focus()][L_LFO_TARGET];
    else if (!strcmp(what, "gate")) *got = snap_l[focus()][L_GATE];
    else if (!strcmp(what, "hallsize")) *got = snap_g[G_FXP + FX_SIZE];
    else if (!strcmp(what, "echotime")) *got = snap_g[G_FXP + FX_TIME];
    else if (!strcmp(what, "dropped")) *got = (int)mg_dropped;
    else if (!strcmp(what, "overloads")) *got = (int)gov_overloads;
    else if (!strcmp(what, "bypass")) *got = gov_bypass;
    else if (!strcmp(what, "sick")) *got = snap_g[G_SICK];
    else if (!strcmp(what, "cvcap")) *got = gov_cvcap;
    else if (!strcmp(what, "fx")) *got = snap_g[G_FX];
    else if (!strcmp(what, "perf")) *got = ui.perf;
    else if (!strcmp(what, "octave")) *got = st.octave;
    else if (what[0] == 'f' && what[1] == 'x' && what[2] >= '0' && what[2] <= '9') { /* fxN: effect value N */
        int i = atoi(what + 2);
        if (i < 0 || i >= FX_N) return 0;
        *got = snap_g[G_FXP + i];
    }
    else return 0;
    return 1;
}
#endif
