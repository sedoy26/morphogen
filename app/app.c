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
    G_ACTIVE = 61, G_CVCAP_SET = 61, G_TOGGLE = 62, G_SYNC = 63, G_KEYMOVE = 64, G_ARP = 65, G_CVCAP = 66, G_SICK = 67, G_N = 106
};
enum {
    L_MACHINE, L_GEN, L_MODE, L_LEVEL, L_PAN, L_LENGTH, L_HITS, L_ROTATE, L_PROB, L_RANGE, L_ATTACK, L_RELEASE,
    L_INDEX, L_RATIO, L_FEEDBACK, L_DETUNE, L_DELAY, L_REVERB, L_LFO_RATE, L_LFO_DEPTH, L_LFO_SHAPE, L_LFO_TARGET,
    L_GATE, L_MUTATION, L_LOCK, L_CUTOFF, L_RESO, L_BLOOM, L_DRIVE, L_OCTAVE, L_WIDTH, L_N
};
enum { FX_SIZE, FX_DAMP, FX_MIX, FX_TIME, FX_FDBK, FX_MOD, FX_HAAS, FX_TARTINI, FX_DEUTSCH, FX_DOPPLER, FX_CONT,
       FX_DENSITY, FX_TENSION, FX_SPREAD, FX_KA = 16, FX_KD, FX_KS, FX_KR, FX_PRATE, FX_PLEN, FX_PDENS, FX_PLEVEL,
       FX_FSHAPE, FX_FSPAN, FX_FSTRAY, FX_FACCENT, FX_HOFTEN, FX_HLEN, FX_HRANGE, FX_HANSWER, FX_SPE, FX_SPH, FX_SKE,
       FX_SKH, FX_N };   /* morph_get/set 70 + i (core.c) */
#define G_FXP 70
#define GEN_CONVERGE 9
#define SCENE_FIELDS (32 + 4 * L_N + 128 + FX_N)

/* ------------------------------------------------------------------ commands, UI -> render --- */
enum { C_SET, C_LAYER, C_LOCAL, C_FX, C_PANIC, C_SCENE, C_STORE, C_CAPTURE, C_UNDO, C_CONVERGE };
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
#define NWORLDS 31                          /* the visual worlds (graphics.inc) */
#define SES_MAGIC 0x3146524Du               /* "MRF1" */
#define SES_VERSION 4u                      /* 4: 36 effect values a scene (3: 16, before the sound fabric) */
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
static union {
    session_t s;
    session_v2_t v2;
    session_v3_t v3;
} ses_buf;
#define ses ses_buf.s
/* scenes 9 .. 16, in a store object of their own (one object holds at most PLAT_STORE_MAX bytes): saved with the
 * session, loaded with it; missing (a session from before them) or bad, those scenes start from the factory */
#define NSCENES 16
#define BANK_MAGIC 0x3246524Du              /* "MRF2" */
#define BANK_VERSION 2u                     /* (2: the VISUALS page's settings) */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    uint16_t global[8][32];
    uint8_t layer[8][4 * L_N];
    uint8_t pattern[8][128];
    uint8_t fx[8][FX_N];
    uint8_t vis[4];                         /* the VISUALS page: SPEED, REACT, COLOUR, (spare) */
    uint32_t sum;
} bank_t;
static bank_t bank;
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
    int kbd;                                /* 0 scale notes, 1 chords and roots, 2 chromatic */
    int octave;                             /* -2 .. +2 */
    uint8_t world[8];
    int dirty;                              /* changed since the last save: SAVE lit */
    int save_state;                         /* 0 none, 1 waiting for the engine's copy, 2 waiting for the stop */
    uint32_t save_ack;
    int save_rc;
    uint32_t saves;
    int screen;                             /* the screen effects on (HOME + the first row: bits 0 .. 5) */
    int vis[3];                             /* the VISUALS page: SPEED, REACT (50 the middle), COLOUR (0 none) */
} st = {0, 0, {9, 9, 9, 9, 9, 9, 9, 9}, 0, 0, 0, 0, 0, 0, {50, 50, 0}};
static const char *const SCREEN_FX[6] = {"MIRROR", "PIXELS", "POSTER", "DUOTONE", "STROBE", "HUE DRIFT"};
/* the visual world is one for the whole instrument (kept in every scene's slot of the session, alike): the scenes
 * change the sound, HOME + ALGORITHM the picture */
static int the_world(void) { return st.world[0] % NWORLDS; }
static void set_world(int w)
{
    for (int s = 0; s < 8; s++) st.world[s] = (uint8_t)w;
    st.dirty = 1;
}
static void vis_apply(void) { morph_vis_tune(st.vis[0], st.vis[1]); }

static void bank_load(void) /* scenes 9 .. 16 as saved, if they are */
{
    int n = plat_store_load(OBJ_BANK2, &bank, sizeof bank);
    if (n != (int)sizeof bank || bank.magic != BANK_MAGIC || bank.version != BANK_VERSION || bank.size != sizeof bank
        || bank.sum != sum_of(&bank, (uint32_t)offsetof(bank_t, sum)))
        return;
    for (int i = 0; i < 3; i++) st.vis[i] = clamp(bank.vis[i], 0, 100);
    vis_apply();
    for (int s = 0; s < 8; s++) {
        int t = s + 8;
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
    if (!v2 && !v3 && (n != (int)sizeof ses || ses.magic != SES_MAGIC || ses.version != SES_VERSION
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
    for (int s = 0; s < 8; s++) {
        for (int f = 0; f < 32; f++) morph_scene_set(s, f, ses.global[s][f]);
        for (int f = 0; f < 4 * L_N; f++) morph_scene_set(s, 32 + f, ses.layer[s][f]);
        for (int f = 0; f < 128; f++) morph_scene_set(s, 32 + 4 * L_N + f, ses.pattern[s][f]);
        for (int f = 0; f < FX_N; f++) morph_scene_set(s, 32 + 4 * L_N + 128 + f, ses.fx[s][f]);
    }
    for (int s = 0; s < 8; s++) /* (one world: the one the session's scene showed) */
        st.world[s] = (uint8_t)(ses.world[ses.slot & 7] % NWORLDS);
    morph_set(G_CHAN, ses.chan & 15);
    morph_set(G_CMD, ses.cmd & 1);
    morph_set(G_SYNC, ses.sync & 1);
    st.kbd = ses.kbd % 3u;
    morph_set(G_ARP, ses.rsv[0] & 1); /* (rsv[0]: ARP; 0 in sessions from before it) */
    st.screen = ses.rsv[1] & 63;      /* (rsv[1]: the screen effects; none in sessions from before them) */
    st.octave = clamp((int8_t)ses.octave, -2, 2);
    bank_load();
    morph_scene(ses.slot % NSCENES, 0);
    return 1;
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
    for (int s = 0; s < 8; s++) {
        int t = s + 8;
        for (int f = 0; f < 32; f++) bank.global[s][f] = (uint16_t)morph_scene_get(t, f);
        for (int f = 0; f < 4 * L_N; f++) bank.layer[s][f] = (uint8_t)morph_scene_get(t, 32 + f);
        for (int f = 0; f < 128; f++) bank.pattern[s][f] = (uint8_t)morph_scene_get(t, 32 + 4 * L_N + f);
        for (int f = 0; f < FX_N; f++) bank.fx[s][f] = (uint8_t)morph_scene_get(t, 32 + 4 * L_N + 128 + f);
    }
    for (int i = 0; i < 3; i++) bank.vis[i] = (uint8_t)st.vis[i];
    bank.vis[3] = 0;
    plat_unlock(f);
    bank.magic = BANK_MAGIC;
    bank.version = BANK_VERSION;
    bank.size = (uint16_t)sizeof bank;
    bank.sum = sum_of(&bank, (uint32_t)offsetof(bank_t, sum));
    ses.magic = SES_MAGIC;
    ses.version = SES_VERSION;
    ses.size = (uint16_t)sizeof ses;
    ses.slot = (uint8_t)snap_g[G_SCENE];
    ses.chan = (uint8_t)snap_g[G_CHAN];
    ses.cmd = (uint8_t)snap_g[G_CMD];
    ses.sync = (uint8_t)snap_g[G_SYNC];
    ses.kbd = (uint8_t)st.kbd;
    ses.rsv[0] = (uint8_t)(snap_g[G_ARP] & 1);
    ses.rsv[1] = (uint8_t)(st.screen & 63);
    ses.octave = (uint8_t)(int8_t)st.octave;
    for (int s = 0; s < 8; s++) ses.world[s] = st.world[s];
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
#endif
}

/* -------------------------------------------------------------------------------- the UI --- */
static const char *const MACHINES[8] = {"ACID", "DUB", "FRACTAL", "DRIFT", "GLITCH", "RESON", "POLY", "TEXTURE"};
static const char *const TIMBRES[16] = {"CHOIR",   "GLASS", "ORGAN", "BOWED",    "VAPOR",   "SHIMMER",
                                        "REED",    "ABYSS", "GRAIN", "STRING",   "TUBE",    "TABLE",
                                        "PARTIALS", "XENAKIS", "FOLD", "FM6"};
static const char *const TUNINGS[4] = {"JUST", "QUARTER", "SIXTH", "HARMONIC"};
static const char *const GENS[11] = {"EUCLID", "TURING", "WALK", "ARP", "CHORD", "DRONE",
                                     "CELL", "MARKOV", "COUNTER", "CONVERGE", "MOTIF"};
static const char *const MODES[4] = {"FOLLOW", "GEN", "RESPOND", "OFF"};
static const char *const SCALES[6] = {"DORIAN", "MAJOR", "MINOR", "PHRYG", "MIXO", "PENTA"};
static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static const char *const FORMS[8] = {"MANUAL", "DEEP", "ASCENT", "CINEMA", "WALK", "COSMIC", "PEDAL", "DARK"};
static const char *const NOTES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const SHAPES[4] = {"SINE", "SQUARE", "TRI", "RANDOM"};
static const char *const TARGETS[4] = {"INDEX", "PITCH", "AMP", "PAN"};

static const char *const WORLDS[NWORLDS] = {"TUNNEL",     "TERRAIN",  "STRUCTURE", "ATTRACTOR", "MATTER",
                                            "NEBULA",     "PLASMA",   "RECURSION", "QUASICRYSTAL", "MANDELBROT",
                                            "IFS",        "HYPERBOLIC", "BURNING SHIP", "NEWTON", "PHOENIX",
                                            "LYAPUNOV",   "TRICORN",  "KALEIDO",   "CLIFFORD", "CHORD JULIA",
                                            "MULTIBROT",  "PHYSARUM", "CYCLIC CA", "GYROID",
                                            "APOLLONIAN", "FLOW",    "MOIRE",     "FEEDBACK",
                                            "HARMONOGRAPH", "REACTION", "CHLADNI"};
static const char *const KBDS[3] = {"NOTES", "CHORDS", "CHROMA"};
static const char *const LAYER_NAME[4] = {"A", "B", "C", "D"};
static const int SCALE_STEPS[6][7] = {{0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10},
                                      {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 7, 9, 12, 14}};

enum { F_NUM, F_NOTE, F_SCALE, F_CHORD, F_FORM, F_MACH, F_GEN, F_MODE, F_SHAPE, F_TARGET, F_SYNC, F_CHAN, F_ONOFF,
       F_COHERE, F_TIMBRE, F_TUNE, F_OCT, F_DIV, F_FIGURE, F_PNOTES, F_HNOTES,
       F_ATT, F_REL, F_HZ, F_GATE, /* (a grid layer's 0 .. 200, said as what they mean) */
       F_WORLD };
typedef struct {
    const char *label;
    uint8_t layer;                          /* 0: a global (engine id), 1: the focused layer's parameter, 2: the
                                             * VISUALS page's own (id 0 WORLD, 1 SPEED, 2 REACT, 3 COLOUR) */
    uint8_t id, step, fmt;
} control_t;
typedef struct {
    const char *name;
    control_t c[4];
} page_t;
enum { P_HOME, P_SEQ, P_GLO, P_SETUP, P_FX, P_EDIT, P_ENV, P_LFO, P_MIX, P_CONVERGE, P_SHAPE, P_ESOUND, P_EENV,
       P_ETONE, P_EMIX, P_HALL, P_ECHO, P_ILLUSION, P_ILLUSION2, P_KEYS, P_PULSE, P_FIGURE, P_PHRASES, P_SENDS,
       P_VISUALS, P_N };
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
                {"GLIDE", 1, L_DETUNE, 2, F_NUM}, {"GRAIN", 1, L_MUTATION, 2, F_NUM}}},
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
    {"ILLUSION 2", {{"CONTINUITY", 0, G_FXP + FX_CONT, 2, F_NUM}, {"DENSITY", 0, G_FXP + FX_DENSITY, 2, F_NUM},
                    {"TENSION", 0, G_FXP + FX_TENSION, 2, F_NUM}, {"SPREAD", 0, G_FXP + FX_SPREAD, 2, F_NUM}}},
    /* the sound fabric: the keys' envelope, the pulse, its figure, the phrases, their sends */
    {"KEYS", {{"ATTACK", 0, G_FXP + FX_KA, 2, F_NUM}, {"DECAY", 0, G_FXP + FX_KD, 2, F_NUM},
              {"SUSTAIN", 0, G_FXP + FX_KS, 2, F_NUM}, {"RELEASE", 0, G_FXP + FX_KR, 2, F_NUM}}},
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
};

static struct {
    int page;
    uint32_t btn, keys;
    uint32_t sel_used;                      /* something else happened while SEL was held: no MIXER page on release */
    int keynote[NKEYS];                     /* the note a held key started (-1: none) */
    int keychord[NKEYS];                    /* 1: a held key set a chord or a root */
    char msg[2][24];
    uint32_t msg_until;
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
    } else if (ui.page == P_PULSE || ui.page == P_FIGURE || ui.page == P_PHRASES)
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

static int control_value(const control_t *c)
{
    if (c->layer == 2) return c->id == 0 ? the_world() : st.vis[c->id - 1];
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
    case F_SCALE: s = SCALES[(unsigned)v % 6u]; break;
    case F_CHORD: s = ROMAN[(unsigned)v % 7u]; break;
    case F_FORM: s = FORMS[(unsigned)v % 8u]; break;
    case F_MACH: s = MACHINES[(unsigned)v % 8u]; break;
    case F_GEN: s = GENS[(unsigned)v % 11u]; break;
    case F_MODE: s = MODES[(unsigned)v % 4u]; break;
    case F_SHAPE: s = SHAPES[(unsigned)v % 4u]; break;
    case F_TARGET: s = TARGETS[(unsigned)v % 4u]; break;
    case F_SYNC: s = v ? "INTERNAL" : "AUTO"; break;
    case F_ONOFF: s = v ? "ON" : "OFF"; break;
    case F_COHERE: if (v < 0) s = "AUTO"; break;
    case F_TIMBRE: s = TIMBRES[(unsigned)v % 16u]; break;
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
    case F_WORLD: s = WORLDS[(unsigned)v % NWORLDS]; break;
    case F_ATT:
    case F_REL: { /* "12 MS", "1.4 S" */
        float t = c->fmt == F_ATT ? morph_attack_s(v) : morph_release_s(v);
        if (t < .9995f) {
            int_text((int)(t * 1000 + .5f), b);
            text_cat(b, " MS");
        } else {
            fixed_text((int)(t * 10 + .5f), 1, b);
            text_cat(b, " S");
        }
        return;
    }
    case F_HZ: { /* "0.06 HZ", "2.5 HZ", "20 HZ" */
        float f = morph_lfo_hz(v);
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
    /* (step 2 marks the 0 .. 100 kind: now by 1, faster with speed; step 1 the counted kind, a detent a value) */
    int v = control_value(c) + (c->step == 2 && knob >= 0 ? (int)e * knob_speed(knob, e) : (int)e * c->step);
    int further = c->fmt == F_ATT || c->fmt == F_REL || c->fmt == F_HZ || c->fmt == F_GATE;
    if (further) v = clamp(v, 0, 200);
    else if (c->layer == 1 && (c->id == L_ATTACK || c->id == L_RELEASE || c->id == L_LFO_RATE || c->id == L_GATE))
        v = clamp(v, 0, 100); /* (the same values on the ensemble's pages: its own 0 .. 100) */
    char t[16];
    if (c->fmt == F_NOTE) v = ((v % 12) + 12) % 12;
    if (c->fmt == F_MACH) v = clamp(v, 0, 7);  /* a synth's eight machines (the engine takes 15 for the ensemble) */
    if (c->fmt == F_TIMBRE) v = clamp(v, 0, 15); /* (the name said must be the one that plays: no wrapping round) */
    if (c->fmt == F_FIGURE) v = clamp(v, 0, 3);
    if (c->fmt == F_PNOTES || c->fmt == F_HNOTES) v = clamp(v, 0, 100);
    if (c->fmt == F_COHERE && v < -1) v = -1;
    if (c->layer == 2) { /* the VISUALS page: the app's own */
        char t[16];
        if (c->id == 0) {
            v = (v % NWORLDS + NWORLDS) % NWORLDS; /* (round the worlds, as HOME + ALGORITHM) */
            set_world(v);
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
    if (c->layer) post(C_LAYER, focus() * 32 + c->id, v);
    else post(C_SET, c->id, v);
    st.dirty = 1;
    /* what the engine will take, for the message (its clamps are the truth; the bar shows them next frame) */
    if (c->fmt == F_NUM || c->fmt == F_CHAN || c->fmt == F_COHERE) v = clamp(v, c->fmt == F_COHERE ? -1 : 0, 999);
    if (c->fmt == F_TUNE) v = clamp(v, 1, 4);
    if (!c->layer && c->id == G_FXP + FX_FDBK) v = clamp(v, 0, 95);
    if (!c->layer && c->id >= G_FXP + FX_HAAS && c->id < G_FXP + FX_N) v = clamp(v, 0, 100);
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
        /* (the second eight first: a cut between the two leaves the old session, which still names its own scene) */
        st.save_rc = plat_store_save(OBJ_BANK2, &bank, sizeof bank);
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
        int sc = snap_g[G_SCALE] % 6, per = sc == 5 ? 5 : 7;
        ui.keynote[k] = clamp(48 + snap_g[G_ROOT] + SCALE_STEPS[sc][w % per] + 12 * (w / per + st.octave), 0, 127);
    }
    post(C_LOCAL, ui.keynote[k], 100);
}

static void key_up(uint32_t k)
{
    if (ui.keynote[k] >= 0) post(C_LOCAL, ui.keynote[k], 0);
    else if (ui.keynote[k] == -2) post(C_FX, black_index(k), 0);
    ui.keynote[k] = -1;
}

static void button_down(uint32_t b, uint32_t btn)
{
    int sel = btn >> B_SEL & 1u;
    if (b != B_SEL && sel) ui.sel_used = 1;
    if ((btn >> B_HOME & 1u) && b <= B_GLO) { /* HOME + the first row (printed OP1 .. OP6): a screen effect on or off */
        static const uint8_t BIT[6] = {[B_FX] = 0, [B_SEL] = 1, [B_ENV] = 2, [B_LFO] = 3, [B_EDIT] = 4, [B_GLO] = 5};
        int i = BIT[b];
        st.screen ^= 1 << i;
        st.dirty = 1;
        if (b == B_SEL) ui.sel_used = 1; /* (not the MIX page at its release) */
        app_say(SCREEN_FX[i], st.screen >> i & 1 ? "ON" : "OFF");
        return;
    }
    switch (b) {
    case B_SEL: ui.sel_used = 0; break;
    case B_HOME: ui.page = P_HOME; break;
    case B_SEQ:
        if (sel) {
            post(C_CONVERGE, 0, 0);
            ui.page = P_HOME;
            st.dirty = 1;
            app_say("CONVERGENCE", "LOADED");
        } else if (focus_gen() == GEN_CONVERGE) { /* PULSE, FIGURE, PHRASES, CYCLE */
            ui.page = ui.page == P_PULSE     ? P_FIGURE
                      : ui.page == P_FIGURE  ? P_PHRASES
                      : ui.page == P_PHRASES ? P_SEQ
                                             : P_PULSE;
        } else {
            ui.page = P_SEQ;
        }
        break;
    case B_GLO: ui.page = sel ? P_SETUP : P_GLO; break;
    case B_FX: /* FX, HALL, ECHO, ILLUSION, ILLUSION 2, SENDS */
        ui.page = ui.page == P_FX         ? P_HALL
                  : ui.page == P_HALL     ? P_ECHO
                  : ui.page == P_ECHO     ? P_ILLUSION
                  : ui.page == P_ILLUSION ? P_ILLUSION2
                  : ui.page == P_ILLUSION2 ? P_SENDS
                                          : P_FX;
        break;
    case B_EDIT: ui.page = ui.page == P_EDIT ? P_VISUALS : P_EDIT; break; /* SOUND (or TIMBRE), VISUALS */
    case B_ENV: ui.page = ui.page == P_ENV ? P_KEYS : P_ENV; break; /* BREATH (or ENVELOPE), KEYS */
    case B_LFO: ui.page = P_LFO; break;
    case B_PLAY:
        if (sel) {
            post(C_PANIC, 0, 0);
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
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) button_down(k, btn);
    }
    if (!(btn >> B_SEL & 1u) && (ui.btn >> B_SEL & 1u) && !ui.sel_used) ui.page = P_MIX;   /* SEL alone */
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) key_down(k, btn);
        else if (!(keys & bit) && (ui.keys & bit)) key_up(k);
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        int f = ((focus() + e) % 4 + 4) % 4;
        post(C_SET, G_FOCUS, f);
        app_say("LAYER", LAYER_NAME[f]);
        if (btn >> B_SEL & 1u) ui.sel_used = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (btn >> B_HOME & 1u) {           /* HOME + ALGORITHM: the visual world */
            int w = ((the_world() + e) % NWORLDS + NWORLDS) % NWORLDS;
            set_world(w);
            app_say("WORLD", WORLDS[w]);
        } else {
            control_t c = {"GENERATOR", 1, L_GEN, 1, F_GEN};
            turn(&c, e, -1);
        }
    }
    if ((e = plat_enc(EN_PRESET)) != 0) scene_select(e);
    for (k = 0; k < 4; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) turn(&PAGES[page_now()].c[k], e, (int)k);
    ui.btn = btn;
    ui.keys = keys;
}

static uint32_t lit_last; /* (the scenarios: what lights() lit last) */
static void lights(void)
{
    static const uint8_t PAGE_BTN[P_N] = {B_HOME, B_SEQ, B_GLO,  B_GLO,  B_FX,  B_EDIT, B_ENV, B_LFO, B_SEL,
                                          B_HOME, B_SEQ, B_EDIT, B_ENV, B_LFO, B_SEL, B_FX,  B_FX,
                                          B_FX,   B_FX,  B_ENV,  B_SEQ, B_SEQ, B_SEQ, B_FX,  B_EDIT};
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
}

static void draw_world(uint32_t budget_ms);
static int draw_rows(int n);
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
    } else {
        text_cat(t, LAYER_NAME[f]);
        text_cat(t, " ");
        text_cat(t, snap_l[f][L_GEN] == GEN_CONVERGE ? TIMBRES[snap_l[f][L_MACHINE] % 16]
                                                     : MACHINES[snap_l[f][L_MACHINE] % 8]);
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
        value_text(c, control_value(c), t);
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
                   (int32_t)ui.msg_until, gov_bypass, (int32_t)(snap_g[G_CAP] * 8 + gov_cvcap)};
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) h = (h ^ (uint32_t)v[i]) * 16777619u;
    const page_t *pg = &PAGES[page_now()];
    for (int i = 0; i < 4; i++) h = (h ^ (uint32_t)control_value(&pg->c[i])) * 16777619u;
    for (int l = 0; l < 4; l++) h = (h ^ (uint32_t)(snap_l[l][L_MACHINE] * 16 + snap_l[l][L_GEN])) * 16777619u;
    return h;
}

/* draw_rows(n): the picture's next n computed rows at most; at its last, the picture shown; 1 then */
/* The picture: the world computed into a small buffer, a row at a time between everything else (lr_w x lr_h: every
 * lr_sx-th pixel of every lr_sy-th row); once whole, scaled up to 240 x 180 (each pixel between the computed ones
 * their blend), through the screen effects, and sent in 15 strips of 12 rows, a strip a millisecond after the last
 * (as the panel's bus takes it; the strips in turn in the canvas's two halves) while the next picture's rows are
 * computed: the screen changes a whole picture at once, never a line moving down it.
 * The detail adapts, each world its own (LR_LEVELS, finest first), to a picture every LR_PERIOD (24 a second): from
 * the period and how much of it the pixels took, the finest level whose period fits. A world whose time goes into
 * each picture whatever its pixels (a deep zoom's refinement) keeps its detail: fewer pixels would not make it
 * faster. A level held for LR_HOLD pictures at least (detail does not flicker) */
#define LR_PERIOD (41600u * PLAT_TICKS_PER_US)
#define LR_HOLD 12
#define LR_STRIPS 15
#define LR_GAP (1100u * PLAT_TICKS_PER_US) /* (a strip's 5.8 KB through the panel's bus) */
static const uint8_t LR_LEVELS[][2] = {{2, 2}, {2, 3}, {3, 3}, {3, 4}, {4, 4}, {4, 5}, {5, 5}, {5, 6}, {6, 6}};
#define LR_NLEV ((int)(sizeof LR_LEVELS / sizeof LR_LEVELS[0]))
static uint16_t lr_buf[120 * 90];
static int lr_sx = 2, lr_sy = 2, lr_w = 120, lr_h = 90, lr_k;
static uint8_t lr_level[NWORLDS], lr_held[NWORLDS];
static int16_t lr_budget[NWORLDS]; /* each world's refinement, /256 (0: not yet, 256) */
static uint32_t lr_done, lr_pix;      /* when the last picture's rows were done; this one's rows after its first, ticks */
static uint32_t lr_per[NWORLDS], lr_pf[NWORLDS]; /* each world's period (smoothed) and its pixels' share of it (/256) */
static uint32_t pic_cmp, pic_blt; /* the pictures' computing and sending, ticks, summed (the VISUALS readout) */
/* the picture being shown: its scale, effects, the next strip to go (LR_STRIPS: none), when the last went, and how
 * much of lr_buf it still reads (its rows from pr_free on) */
static int pr_strip = LR_STRIPS, pr_sx, pr_sy, pr_w, pr_h, pr_fx, pr_stp, pr_ka, pr_kb;
static const uint16_t *pr_buf = lr_buf; /* (lr_buf, or a camera fractal's whole picture: morph_fine) */
static uint32_t pr_free = ~0u, pr_at;
static uint32_t spread565(uint16_t p) { return ((uint32_t)p | (uint32_t)p << 16) & 0x07E0F81Fu; }
static uint32_t blend565(uint32_t a, uint32_t b, uint32_t w) { return ((a * (32u - w) + b * w) >> 5) & 0x07E0F81Fu; }
static uint8_t lr_xi[240], lr_xw[240]; /* each screen column's computed pixel and its next one's weight (/32) */
static int lr_xs;                       /* (the scale they are for) */
static void lr_expand(int k, uint32_t *e) /* the shown picture's row k, scaled up across (spread: 565 apart) */
{
    const uint16_t *r = &pr_buf[k * pr_w];
    for (int x = 0; x < 240; x++) {
        uint32_t a = spread565(r[lr_xi[x]]), w = lr_xw[x];
        e[x] = w ? blend565(a, spread565(r[lr_xi[x] + 1]), w) : a;
    }
}
static void lr_strip(void) /* the shown picture's next strip, to the screen */
{
    static uint32_t ea[240], eb[240];
    uint32_t tb = plat_ticks24();
    uint16_t line[240];
    if (pr_strip == 0) pr_ka = pr_kb = -1;
    if (lr_xs != pr_sx) {
        for (int x = 0; x < 240; x++) {
            int i = x / pr_sx;
            lr_xi[x] = (uint8_t)i;
            lr_xw[x] = (uint8_t)(i + 1 < pr_w ? (x - i * pr_sx) * 32 / pr_sx : 0);
        }
        lr_xs = pr_sx;
    }
    const int fx = pr_fx, post = (fx >> 16 & 63) || (fx >> 24 & 127) || (fx & (1 << 10 | 1 << 6)); /* (an effect) */
    const int s0 = pr_strip * 12;
    /* the canvas's half this strip goes from, once whatever went last is out (the bars and the footer go from the
     * canvas too: written while it went, the footer's last line came out broken) */
    uint16_t *half = &cv_px[(pr_strip & 1) * 12 * 240];
    lcd_sync();
    for (int r = 0; r < 12; r++) {
        int Y = s0 + r, k0 = Y / pr_sy, wy = (Y - k0 * pr_sy) * 32 / pr_sy, k1 = k0 + 1 < pr_h ? k0 + 1 : k0;
        if (pr_ka != k0) {
            if (pr_kb == k0) { /* (the next row down: the lower one becomes the upper) */
                for (int x = 0; x < 240; x++) ea[x] = eb[x];
            } else
                lr_expand(k0, ea);
            pr_ka = k0;
        }
        if (wy && pr_kb != k1) lr_expand(k1, eb), pr_kb = k1;
        uint16_t *d = &half[r * 240];
        if (post) {
            for (int x = 0; x < 240; x++) {
                uint32_t q = wy ? blend565(ea[x], eb[x], (uint32_t)wy) : ea[x];
                line[x] = (uint16_t)(q | q >> 16);
            }
            morph_post(VIS_Y0 + Y, pr_stp, fx, line);
            for (int x = 0; x < 240; x++) d[x] = swap16(line[x]);
        } else if (wy) {
            for (int x = 0; x < 240; x++) {
                uint32_t q = blend565(ea[x], eb[x], (uint32_t)wy);
                d[x] = swap16(q | q >> 16);
            }
        } else
            for (int x = 0; x < 240; x++) d[x] = swap16(ea[x] | ea[x] >> 16);
    }
    lcd_blit(0, (uint32_t)(VIS_Y0 + s0), 240, 12, half); /* (left running: the next blit, or cv_begin, waits for it) */
    pr_strip++;
    /* (the next strip's first row reads computed row k0 = Y / sy, and k0 + 1: the rows above are free) */
    pr_free = pr_strip < LR_STRIPS ? (uint32_t)(pr_strip * 12 / pr_sy) * (uint32_t)pr_w : ~0u;
    pr_at = plat_ticks24();
    pic_blt += pr_at - tb;
}
static void lr_adapt(int world, uint32_t per) /* after a picture: its period; the next one's level */
{
    if (per >= 24u * LR_PERIOD) return; /* (after a pause: a page away, a world set up) */
    uint32_t pix = (uint32_t)lr_w * (uint32_t)lr_h;
    /* the pixels' time: the rows after the first (the first holds the picture's setting up) for all of them */
    uint32_t pt = lr_h > 1 ? lr_pix / (uint32_t)(lr_h - 1) * (uint32_t)lr_h : 0;
    uint32_t pf = per ? pt / (per / 256u + 1u) : 0;
    if (pf > 256) pf = 256;
    lr_per[world] = lr_per[world] ? (lr_per[world] * 3u + per) / 4u : per;
    lr_pf[world] = lr_pf[world] ? (lr_pf[world] * 3u + pf) / 4u : pf;
    /* a picture's own work (a deep zoom's refinement) to the period first: less when late, more when there is time
     * (its pictures refine as far, over more of them; the other worlds have none and keep 256) */
    if ((256u - lr_pf[world]) * 3u > 256u) { /* (its non-pixel part over a third: that is where the time goes) */
        int b = lr_budget[world] ? lr_budget[world] : 256;
        if (per > LR_PERIOD) b -= 16;
        else if (per < LR_PERIOD * 85u / 100u) b += 8;
        lr_budget[world] = (int16_t)(b < 48 ? 48 : b > 512 ? 512 : b);
    }
    if (lr_held[world] < LR_HOLD) { lr_held[world]++; return; }
    int lv = lr_level[world], best = lv;
    uint32_t P8 = lr_per[world] / 256u, F = lr_pf[world]; /* (the period /256: what follows fits 32 bits) */
    /* the period at level l: the part that is not pixels, and the pixels' part as many times more as l has */
    for (int l = 0; l < LR_NLEV; l++) {
        uint32_t n = (uint32_t)(240 / LR_LEVELS[l][0]) * (uint32_t)(180 / LR_LEVELS[l][1]);
        uint32_t at = P8 * (256u - F + F * n / pix);
        /* (finer than now: only well inside the period; as now or coarser: inside it) */
        if (at <= (l < lv ? LR_PERIOD * 92u / 100u : LR_PERIOD)) { best = l; break; }
        best = l;
    }
    /* a world whose non-pixel part alone takes the period: the finest level (fewer pixels buy nothing) */
    if (P8 * (256u - F) > LR_PERIOD * 7u / 10u) best = 0;
    if (best != lv) lr_level[world] = (uint8_t)best, lr_held[world] = 0;
}
/* THE CAMERA'S FRACTALS (morph_fractal), at the screen's own resolution: computed on a grid of 8, each square of
 * the grid split in four (its middle, its sides' middles computed) where its corners' colours differ by RF_T[world]
 * or more, down to the pixel; a square whose corners agree, their blend. The edges come out exact, the smooth
 * colours between them at a fraction of the cost. RF_T adapts to the period: higher (fewer squares split) when a
 * picture is late. The picture in the shared pool (morph_fine): these worlds use none of it */
#define RF_S 8
#define RF_NX (240 / RF_S + 1) /* (31 grid columns, x 0 .. 240) */
#define RF_NY 23               /* (rows of squares: y 0 .. 184, the last cut at 180) */
static uint8_t rf_t[NWORLDS];  /* each world's threshold (0: not yet, 6), in green's 64 steps */
static int rf_r, rf_c = -2, rf_world = -1, rf_T, rf_n;
static uint32_t rf_evals, rf_pics; /* (the VISUALS readout: pixels computed, pictures) */
static uint16_t rf_top[RF_NX], rf_bot[RF_NX], *rf_buf;
static int rf_range(uint16_t a, uint16_t b, uint16_t c, uint16_t d) /* the corners' widest channel spread (/64) */
{
    int r0 = a >> 11, r1 = r0, g0 = a >> 5 & 63, g1 = g0, b0 = a & 31, b1 = b0;
    const uint16_t q[3] = {b, c, d};
    for (int i = 0; i < 3; i++) {
        int r = q[i] >> 11, g = q[i] >> 5 & 63, bl = q[i] & 31;
        r0 = r < r0 ? r : r0, r1 = r > r1 ? r : r1;
        g0 = g < g0 ? g : g0, g1 = g > g1 ? g : g1;
        b0 = bl < b0 ? bl : b0, b1 = bl > b1 ? bl : b1;
    }
    int m = 2 * (r1 - r0), gg = g1 - g0, bb = 2 * (b1 - b0);
    return m > gg ? (m > bb ? m : bb) : (gg > bb ? gg : bb);
}
static uint16_t rf_px(int x, int y) { rf_n++; return morph_px(x, VIS_Y0 + y, rf_world, 0); }
static void rf_put(int x, int y, uint16_t v)
{
    if (x < 240 && y < 180) rf_buf[y * 240 + x] = v;
}
/* a square of the grid (its corners computed): split where they differ, down to the pixel; a stack of the squares
 * still to do, not recursion (a split leaves three waiting a level: 3 x 3 + 1 at most from a square of 8) */
static void rf_fill(int x0, int y0, uint16_t c00, uint16_t c10, uint16_t c01, uint16_t c11)
{
    struct { int16_t x, y, S; uint16_t a, b, c, d; } q[16];
    int n = 0;
    q[n].x = (int16_t)x0, q[n].y = (int16_t)y0, q[n].S = RF_S, q[n].a = c00, q[n].b = c10, q[n].c = c01, q[n].d = c11;
    n++;
    while (n > 0) {
        n--;
        const int X = q[n].x, Y = q[n].y, S = q[n].S;
        const uint16_t A = q[n].a, B = q[n].b, C = q[n].c, D = q[n].d;
        if (S == 1) {
            rf_put(X, Y, A);
            continue;
        }
        if (rf_range(A, B, C, D) < rf_T) { /* the corners agree: their blend */
            uint32_t a = spread565(A), b = spread565(B), c = spread565(C), d = spread565(D);
            for (int j = 0; j < S && Y + j < 180; j++) {
                uint32_t wy = (uint32_t)(j * 32 / S);
                uint32_t l = blend565(a, c, wy), r = blend565(b, d, wy);
                for (int i = 0; i < S && X + i < 240; i++) {
                    uint32_t v = blend565(l, r, (uint32_t)(i * 32 / S));
                    rf_buf[(Y + j) * 240 + X + i] = (uint16_t)(v | v >> 16);
                }
            }
            continue;
        }
        const int h = S / 2;
        const uint16_t t = rf_px(X + h, Y), l = rf_px(X, Y + h), m = rf_px(X + h, Y + h), r = rf_px(X + S, Y + h),
                       b = rf_px(X + h, Y + S);
        const int16_t hx = (int16_t)(X + h), hy = (int16_t)(Y + h), hs = (int16_t)h;
        if (Y + h < 180) {
            q[n].x = (int16_t)X, q[n].y = hy, q[n].S = hs, q[n].a = l, q[n].b = m, q[n].c = C, q[n].d = b, n++;
            q[n].x = hx, q[n].y = hy, q[n].S = hs, q[n].a = m, q[n].b = r, q[n].c = b, q[n].d = D, n++;
        }
        q[n].x = hx, q[n].y = (int16_t)Y, q[n].S = hs, q[n].a = t, q[n].b = B, q[n].c = m, q[n].d = r, n++;
        q[n].x = (int16_t)X, q[n].y = (int16_t)Y, q[n].S = hs, q[n].a = A, q[n].b = t, q[n].c = l, q[n].d = m, n++;
    }
}
static void rf_row(uint16_t *dst, int y) /* a grid row, left to right (measured: the camera's view of the detail) */
{
    for (int i = 0; i < RF_NX; i++) {
        rf_n++;
        dst[i] = morph_px(i * RF_S, VIS_Y0 + y, rf_world, 1);
    }
}
/* the next squares of the picture, n units of 24 pixels' computing at most; 1 at the picture's end */
static int rf_rows(int n, int world)
{
    if (rf_c == -2) { /* a new picture */
        rf_world = world;
        rf_buf = morph_fine();
        rf_T = rf_t[world] ? rf_t[world] : 6;
        morph_begin(world, (int)ui.tick, snap_g[G_ACT], snap_g[G_COLOR]);
        rf_row(rf_top, 0);
        rf_r = 0, rf_c = -1;
    }
    rf_n = 0;
    const int most = n * 24;
    while (rf_n < most) {
        if (rf_c == -1) {
            rf_row(rf_bot, (rf_r + 1) * RF_S);
            rf_c = 0;
            continue;
        }
        if (rf_c == 0) { /* the shown picture: out of these rows first (it may be this pool's too) */
            int yb = (rf_r + 1) * RF_S;
            uint32_t need = (uint32_t)(yb < 180 ? yb : 180) * 240u;
            while (need > pr_free) lr_strip();
        }
        rf_fill(rf_c * RF_S, rf_r * RF_S, rf_top[rf_c], rf_top[rf_c + 1], rf_bot[rf_c], rf_bot[rf_c + 1]);
        if (rf_c + 1 == RF_NX - 1 && rf_r + 1 == RF_NY) rf_pics++;
        if (++rf_c == RF_NX - 1) {
            for (int i = 0; i < RF_NX; i++) rf_top[i] = rf_bot[i];
            rf_c = -1;
            if (++rf_r == RF_NY) {
                rf_c = -2;
                return 1;
            }
        }
    }
    return 0;
}
static void rf_count(void) { rf_evals += (uint32_t)rf_n; }
static void rf_adapt(int world, uint32_t per) /* after a picture: the next one's threshold, from its period */
{
    if (per >= 24u * LR_PERIOD) return;
    int T = rf_T;
    if (per > LR_PERIOD) T += 1 + T / 4;
    else if (per < LR_PERIOD * 85u / 100u) T -= 1;
    rf_t[world] = (uint8_t)(T < 2 ? 2 : T > 60 ? 60 : T);
}
/* draw_rows(n): the picture's next n computed rows at most, the shown picture's next strip when its time came; at
 * the last row, the picture shown (its first strip); 1 then */
static int draw_rows(int n)
{
    int world = the_world();
    static int lr_world = -1;
    if (world != lr_world) { /* another world: the last one's picture out first (its pool is the new one's), anew */
        while (pr_strip < LR_STRIPS) lr_strip();
        lr_world = world, lr_k = 0, rf_c = -2;
    }
#ifdef PLAT_HOST
    if (pr_strip < LR_STRIPS) lr_strip(); /* (the simulators' clock stands still: a strip a call) */
#else
    if (pr_strip < LR_STRIPS && plat_ticks24() - pr_at >= LR_GAP) lr_strip();
#endif
    if (morph_fractal(world)) {
        uint32_t tc = plat_ticks24();
#ifdef PLAT_HOST
        int done = rf_rows(n * 8, world); /* (the simulators: their computer's pixels are cheap) */
#else
        int done = rf_rows(n, world);
#endif
        rf_count();
        pic_cmp += plat_ticks24() - tc;
        if (!done) return 0;
        while (pr_strip < LR_STRIPS) lr_strip();
        pr_buf = rf_buf, pr_sx = pr_sy = 1, pr_w = 240, pr_h = 180, pr_strip = 0;
        pr_fx = snap_g[G_FX] | st.screen << 16 | st.vis[2] << 24, pr_stp = snap_g[G_STEP] & 0xFFFF;
        lr_strip();
        uint32_t now = plat_ticks24();
        rf_adapt(world, now - lr_done);
        lr_done = now;
        ui.tick++;
        return 1;
    }
    if (lr_k == 0) { /* a new picture: its detail */
        lr_sx = LR_LEVELS[lr_level[world]][0], lr_sy = LR_LEVELS[lr_level[world]][1];
        lr_w = 240 / lr_sx, lr_h = 180 / lr_sy;
        lr_pix = 0;
    }
    uint32_t tc = plat_ticks24();
    for (; n > 0 && lr_k < lr_h; n--, lr_k++) {
        while ((uint32_t)(lr_k + 1) * (uint32_t)lr_w > pr_free) { /* (the shown picture still reads these: out first) */
            pic_cmp += plat_ticks24() - tc;
            lr_strip();
            tc = plat_ticks24();
        }
        uint32_t tr = plat_ticks24();
        morph_step = lr_sx;
        morph_budget = lr_budget[world] ? lr_budget[world] : 256;
        const uint16_t *p = morph_row(VIS_Y0 + lr_sy * lr_k, world, (int)ui.tick, snap_g[G_ACT], snap_g[G_COLOR],
                                      snap_g[G_STEP] & 0xFFFF, snap_g[G_FX] | st.screen << 16 | st.vis[2] << 24);
        morph_step = 1;
        if (lr_k) lr_pix += plat_ticks24() - tr;
        for (int x = 0; x < lr_w; x++) lr_buf[lr_k * lr_w + x] = p[x];
    }
    pic_cmp += plat_ticks24() - tc;
    if (lr_k < lr_h) return 0;
    lr_k = 0;
    while (pr_strip < LR_STRIPS) lr_strip(); /* (the last picture all out: it always is, at its period) */
    pr_buf = lr_buf, pr_sx = lr_sx, pr_sy = lr_sy, pr_w = lr_w, pr_h = lr_h, pr_strip = 0;
    pr_fx = snap_g[G_FX] | st.screen << 16 | st.vis[2] << 24, pr_stp = snap_g[G_STEP] & 0xFFFF;
    lr_strip();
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
                                            11, 11, 12, 24, 48, 11, 11, 48, 48, 48, 12, 24, 24, 48,
                                            24, 24, 24};
static int host_rows(int world)
{
    static int acc;
    acc += HOST_ROWS4[world];
    int n = acc >> 3; /* (computed rows: each two of the screen's, the finest level's) */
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
            char w[40] = "W", m[12];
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
            int_text(morph_fractal(the_world()) ? 100 + rf_t[the_world()] : lr_level[the_world()], m);
            text_cat(w, m);
            if (morph_fractal(the_world()) && rf_pics) {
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
    if (h != ui.bar_hash || now - ui.bar_at > 500u) {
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
    else if (!strcmp(what, "arplit")) *got = (int)(lit_last >> B_ARP & 1u);
    else if (!strcmp(what, "world")) *got = the_world();
    else if (!strcmp(what, "screen")) *got = st.screen;
    else if (!strcmp(what, "vspeed")) *got = st.vis[0];
    else if (!strcmp(what, "vreact")) *got = st.vis[1];
    else if (!strcmp(what, "vcolour")) *got = st.vis[2];
    else if (!strcmp(what, "machine")) *got = snap_l[focus()][L_MACHINE];
    else if (!strcmp(what, "gen")) *got = snap_l[focus()][L_GEN];
    else if (!strcmp(what, "level")) *got = snap_l[focus()][L_LEVEL];
    else if (!strcmp(what, "cutoff")) *got = snap_l[focus()][L_CUTOFF];
    else if (!strcmp(what, "attack")) *got = snap_l[focus()][L_ATTACK];
    else if (!strcmp(what, "release")) *got = snap_l[focus()][L_RELEASE];
    else if (!strcmp(what, "lforate")) *got = snap_l[focus()][L_LFO_RATE];
    else if (!strcmp(what, "gate")) *got = snap_l[focus()][L_GATE];
    else if (!strcmp(what, "hallsize")) *got = snap_g[G_FXP + FX_SIZE];
    else if (!strcmp(what, "echotime")) *got = snap_g[G_FXP + FX_TIME];
    else if (!strcmp(what, "dropped")) *got = (int)mg_dropped;
    else if (!strcmp(what, "overloads")) *got = (int)gov_overloads;
    else if (!strcmp(what, "bypass")) *got = gov_bypass;
    else if (!strcmp(what, "sick")) *got = snap_g[G_SICK];
    else if (!strcmp(what, "cvcap")) *got = gov_cvcap;
    else if (!strcmp(what, "fx")) *got = snap_g[G_FX];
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
