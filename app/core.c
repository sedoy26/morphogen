#include "core.h"
/* the ensemble's render in RAM, out of the way of the instruction cache's misses (it runs on the second core, beside
 * the main loop's pictures: fm1-base docs/SECOND-CORE.md, .c1_text) */
#if defined(MORPH_DEVICE) && !defined(PLAT_HOST)
#define ENS_RAM __attribute__((section(".c1_text")))
#define ENS_DATA __attribute__((section(".data.ens"))) /* (a table in RAM, not flash: never written, kept there) */
#define ENS_INL __attribute__((always_inline)) inline /* (a helper both sides call: a copy in each caller) */
static inline __attribute__((always_inline)) void *ens_far(void *fn) /* (flash code reaches RAM code by a pointer) */
{
    void *volatile held = fn;
    return held;
}
#define ENS_FAR(fn) ((__typeof__(&(fn)))ens_far((void *)&(fn)))
#define PIC_RAM __attribute__((section(".app_ram"), noinline)) /* (the main loop's, in RAM: ENS_FAR to call it) */
#else
#define PIC_RAM
#define ENS_RAM
#define ENS_INL
#define ENS_DATA
#define ENS_FAR(fn) (&(fn))
#endif
uint32_t (*morph_clock)(void);  /* the block's clock (the device's: the governor weighs the parts by it) */
uint32_t (*morph_eclock)(void); /* the ensemble's inner clock: only while the load readout is open */
volatile uint32_t morph_cost[2]; /* the last block: the synth voices', the ensemble's time (ticks) */
static int ens_pending, ens_pframes, pipe_prev, fxprev[7], wvprev[8]; /* the pipeline: morph_render */
static int ens_held, ens_sick;     /* a synth voice held by a key as the ensemble's block began; it found a voice sick */
static float ens_tension, ens_activity; /* the music's tension and activity as the ensemble's block began (the render
                                         * takes them where the block renders without the pipeline) */
#include "tables.h"
/* the big buffers (the delay lines, the reverb, the scenes) in the FM-1's pool, not its 96 KB of RAM
 * (fm1.toml o2_cflags MORPH_DEVICE; the host simulator and the tests keep them in .bss) */
#if defined(MORPH_DEVICE) && !defined(PLAT_HOST)
#define MORPH_POOL __attribute__((section(".pool")))
#else
#define MORPH_POOL
#endif
/* Portable, bounded, allocation-free DSP and event engine. */
enum {
    ACT,
    EVO,
    COLOR,
    SPACE,
    BPM,
    ROOT,
    EXT,
    RUN,
    MASK,
    SEED,
    FOCUS,
    VOL,
    FREEZE,
    SCENE,
    CHAN,
    CMD,
    STEP,
    FX,
    CLOCK,
    NOTE_A,
    NOTE_B,
    NOTE_C,
    PHASE,
    NOTE_D,
    SCALE,
    CHORD,
    ARM,
    CAPTURE,
    QUEUED,
    SWING,
    PENDING,
    CHORD_PENDING
};
enum {
    MACHINE,
    GEN,
    MODE,
    LEVEL,
    PAN,
    LENGTH,
    HITS,
    ROTATE,
    PROB,
    RANGE,
    ATTACK,
    RELEASE,
    INDEX,
    RATIO,
    FEEDBACK,
    DETUNE,
    DELAY,
    REVERB,
    LFO_RATE,
    LFO_DEPTH,
    LFO_SHAPE,
    LFO_TARGET,
    GATE,
    MUTATION,
    LOCK,
    CUTOFF, /* the ensemble's tone (any layer may carry them; the ensemble uses them): filter, bloom, drive, */
    RESO,   /* octave, stereo width */
    BLOOM,
    DRIVE,
    OCTAVE,
    WIDTH,
    LPARAMS
};
/* the scene's effects: the hall (size, damping, mix, modulation) and the delay (time, feedback); morph_get/set 70.. */
/* a scene's effect values (morph_get/set 70 + i): the hall and the delay; the ensemble's illusions (ensemble.inc);
 * three controls the newer timbres share (DENSITY, TENSION, SPREAD); the ensemble's first LFO's rate and depth (its
 * shape and target are the layer's); then the sound fabric's (16 ..): the
 * keys' envelope, the pulse, its figure, the phrases, the pulse's and the keys' sends */
enum { HALL_SIZE, HALL_DAMP, HALL_MIX, DLY_TIME, DLY_FDBK, HALL_MOD, FX_HAAS, FX_TARTINI, FX_DEUTSCH, FX_DOPPLER,
       FX_OLD10, FX_T1, FX_T2, FX_T3, FX_ELR, FX_ELD, FX_KA = 16, FX_KD, FX_KS, FX_KR, FX_PRATE, FX_PLEN, FX_PDENS, FX_PLEVEL,
       FX_FSHAPE, FX_FSPAN, FX_FSTRAY, FX_FACCENT, FX_HOFTEN, FX_HLEN, FX_HRANGE, FX_HANSWER, FX_SPE, FX_SPH, FX_SKE,
       FX_SKH,
       /* the MACROS, the director, the lines (director.inc, ensemble.inc); the lead's sound; each layer's second LFO: its
        * rate, depth, shape, target */
       FX_DENS, FX_MEM, FX_TENS, FX_DIR, FX_DSTATE, FX_DPACE, FX_DDEPTH, FX_SECOND, FX_SIL, FX_LANES, FX_VARY, FX_L2 = 48,
       /* WAVES (waves.inc): the texture's kind, level, motion, tone */
       FX_WAVE = FX_L2 + 16, FX_WLEVEL, FX_WMOTION, FX_WTONE, FXP_N,
       /* the keys' own timbre, and the lead's (the pulse and the phrases): 0 the ensemble's, 1 .. 16 one of the sixteen */
       FX_KSND = FX_OLD10, FX_LSND = FX_VARY + 1 };
static int fxp[FXP_N];
static void layer_defaults(int *p)
{
    p[CUTOFF] = 100;
    p[RESO] = 15;
    p[BLOOM] = 40;
    p[DRIVE] = 0;
    p[OCTAVE] = 2;
    p[WIDTH] = 60;
}
static void fx_extras(void) /* the illusions off, the timbre controls centred: every factory scene, every old save */
{
    for (int i = FX_HAAS; i < FX_KA; i++) fxp[i] = i >= FX_T1 && i <= FX_T3 ? 50 : 0;
    fxp[FX_ELR] = 90;
    for (int l = 0; l < 4; l++) { /* (the second LFOs: 0.3 Hz, DEPTH 0, a sine, on the filter) */
        int *q = &fxp[FX_L2 + 4 * l];
        q[0] = 90, q[1] = q[2] = 0, q[3] = 4;
    }
    fxp[FX_WAVE] = fxp[FX_WLEVEL] = 0, fxp[FX_WMOTION] = 50, fxp[FX_WTONE] = 40;
}
static void fx_defaults(void)
{
    fxp[HALL_SIZE] = 60;
    fxp[HALL_DAMP] = 45;
    fxp[HALL_MIX] = 55;
    fxp[DLY_TIME] = 1;
    fxp[DLY_FDBK] = 40;
    fxp[HALL_MOD] = 50;
    fx_extras();
    for (int i = FX_DENS; i < FX_L2; i++) fxp[i] = i <= FX_TENS || i == FX_DPACE || i == FX_DDEPTH ? 50 : 0;
}
#define LFO_TARGETS 14 /* (what an LFO can move: app.c's names; a grid layer the first twelve) */
static int fx_hi(int i)
{
    if (i >= FX_WAVE) return i == FX_WAVE ? 8 : 100;
    if (i == FX_KSND || i == FX_LSND) return 16; /* (KSND was CONTINUITY's) */
    if (i >= FX_L2) return i % 4 == 0 ? 200 : i % 4 == 1 ? 100 : i % 4 == 2 ? 3 : LFO_TARGETS - 1;
    if (i == FX_KA || i == FX_KD || i == FX_KR || i == FX_ELR) return 200;
    if (i == FX_ELD) return 100;
    return i == DLY_TIME ? 4 : i == DLY_FDBK ? 95 : i == FX_FSHAPE ? 3 : i == FX_DIR ? 2 : i == FX_DSTATE ? 7 : i <= FX_VARY && (i <= FX_T3 || i >= FX_KA) ? 100 : 0;
}
/* what the visual worlds hear: loudness, note hits, bass hits, the ensemble meeting (decaying 0..1) */
ENS_INL static float minf(float a, float b)
{
    return a < b ? a : b;
}
ENS_INL static float maxf(float a, float b)
{
    return a > b ? a : b;
}
static float vis_level, vis_hit, vis_bass, vis_bloom, vis_prevcohere;
static float vis_clock, vis_pal; /* the visual worlds' clock (seconds, paced by the music) and palette drift */
static float vis_palgo; /* (how far the notes have still to turn it: it glides there, a tenth of a second or so) */
/* how the music moves, for the visuals: the ensemble's pitch drift (semitones a second, its sounding voices'
 * mean), the note rate (a second), the voices' mean signed stray from their chord tones, and MOTION, all of them
 * (0 still .. ~1.5 busy) */
static float vis_drift, vis_rate, vis_stray, vis_motion, vis_prevpitch[8];
static int vis_notes;
static uint32_t vis_ms, vis_samples; /* real time, from the samples rendered */
/* the instant links, sound to picture: the loudness envelope against its own recent average (PUMP: the accents),
 * a bass note's punch, the other notes' nudges (an angle from the pitch) and colour kicks, a chord change */
static float vis_kick, vis_nudge, vis_chordkick;
static float vis_speed = 1, vis_react = 1, vis_msacc; /* the VISUALS page: the clocks' pace, the flashes' strength */
static int vis_lastchord;
/* THE ZOOM IS THE MELODY: each note sets the zoom's speed from its step from the last note (up: in, down: out; the
 * bigger the leap, the faster); held a moment, then dying away: with nothing played, no zoom. The notes played (keys,
 * MIDI) lead; after 4 s without, the generated lines (not the bass, not the ensemble) */
static float vis_zoompos; /* decades zoomed so far, integrated at audio rate, wrapping at 100 */
static float vis_zoomv, vis_zoomto, vis_zoomhold = 99, vis_manualage = 99, vis_leadage[5];
/* the way the camera goes: the last note's place on the keys (-1 low .. 1 high), and whether the tune rose (1) or
 * fell (-1) to it */
static float vis_navp, vis_navup = 1, vis_navtrend; /* the tune's trend: -1 falling .. 1 rising, over notes */
/* the notes' bend of the fractal's branches: four regions, a note its pitch's (n mod 4), up or down with its step */
static float vis_bend[4];
/* the dives' steering (deep.inc): how busy the music is (0 .. 1), how tense (-1 settled .. 1 apart), the last key
 * played (its pitch class over the root, its age in seconds, a count of presses), the recent pitch classes' weights,
 * the ensemble's sounding weight */
static float vis_activity, vis_tension, vis_keyage = 99, vis_pcw[12], vis_ensw;
static int vis_keydeg, vis_keys;
static int vis_nnote, vis_lastn; /* the procedural worlds (worlds.inc): notes played, the last one's pitch */
static float vis_lastv;          /* (and its velocity, 0 .. 1) */
static int vis_lead[5] = {-1, -1, -1, -1, -1}; /* the last note of each line: the layers, and the keys played */
static void convergence_reset(void);
static void harmony_reset(void);
static int cv_override, cv_layer;
static int convergence_get(int id);
static int cfg[32], lp[4][LPARAMS], seq[4][32], backup[4][32], cursor[4], lastnote[4], chordnotes[4], fxmask,
    clockage, clockseen, ticks, step, phase, sr, ratcount, cap_end, cap_mask, cap_freeze, cap_bars, cap_solo,
    cap_wait, undo_valid, queued, root_pending, chord_pending;
static uint32_t rng[4];
static float countdown, duck, volume, outbuf[512];
/* Two low-rate stereo delay lines and two allpass diffusers, bounded memory.
 * Update at 1/4 sample rate, interpolate wet signal at audio rate. */
static int16_t delayL[8192] MORPH_POOL, delayR[8192] MORPH_POOL;
/* THE HALL: an eight-line feedback delay network at half the sample rate (Hadamard mixing, damped, two lines
 * slowly modulated), after two diffusing allpasses: a long, deep, moving tail. ~85 KB of the pool */
#define HALL_LEN 2400 /* (the longest line 2357) */
static float hall[8][HALL_LEN] MORPH_POOL, hallap[2][512] MORPH_POOL;
static float hallz[8], hallg[8], hallacc, hallL, hallR, hallPL, hallPR, hallmod, hallrt = -1;
static int hallpos, hallphase, halllen[8], hallaplen[2], hallapos;
static int dp, rp, fxphase, composition, manual_harmony, bass_before;
/* load control (the platform's governor): voices the allocator may use, convergence voices allowed */
static int voice_cap = 16, cv_cap = 8;
static int cv_share; /* 1 (the FM-1): the keys' voices and the ensemble's within cv_cap together (ensemble.inc cv_make_room) */
static int clock_span, clock_count, bpm_q4; /* the clock's tempo, measured a beat at a time */
/* sync: 0 AUTO (an incoming Start takes over, PLAY without a clock runs on the internal one), 1 INTERNAL only */
static int sync_internal;
/* statistics for tests and the screen: notes per layer, pitch classes per layer (bit mask) */
static int stat_notes[4], stat_pcs[4];
static int stat_sick; /* blocks whose state went bad and was reset (morph_get 67) */
static float fx_near = 1, fx_hallmix, lay_dry[4] = {1, 1, 1, 1}, ens_dry = 1; /* the dry sound's levels, gliding */
static float fxaccL, fxaccR, fxrev, wetL, wetR, prevWetL, prevWetR, dampL, dampR, dampRev, delayTapL, delayTapR, dcL,
    dcR, prevL, prevR;
ENS_INL static float clampf(float x, float a, float b)
{
    return x < a ? a : x > b ? b : x;
}
ENS_INL static float absf(float x)
{
    return x < 0 ? -x : x;
}
/* a send turned right up also takes the layer's own sound down: far away, not only louder */
ENS_INL static float send_dry(float echo, float hall) /* 0 .. 1 each */
{
    return (1 - .45f * echo * echo * echo) * (1 - .6f * hall * hall * hall * hall);
}
static int16_t pcm(float x)
{
    return (int16_t)(clampf(x, -.999f, .999f) * 32767.f);
}
static void waves_reset(void);
static void fxclear(void)
{
    waves_reset();
    for (int i = 0; i < 8192; i++) delayL[i] = delayR[i] = 0;
    for (int k = 0; k < 8; k++) {
        for (int i = 0; i < HALL_LEN; i++) hall[k][i] = 0;
        hallz[k] = 0;
    }
    for (int i = 0; i < 512; i++) hallap[0][i] = hallap[1][i] = 0;
    hallacc = hallL = hallR = hallPL = hallPR = 0;
    hallpos = hallphase = hallapos = 0;
    hallrt = -1;
    hallmod = 0;
    dp = rp = fxphase = 0;
    fxaccL = fxaccR = fxrev = wetL = wetR = prevWetL = prevWetR = dampL = dampR = dampRev = dcL = dcR = prevL =
        prevR = 0;
    delayTapL = delayTapR = 0;
}

typedef struct {
    float p, q, r, u, inc, env, vel, pan, filter, noise, filter2, filter3, fb, tail, accent;
    int note, layer, gate, manual, age;
} Voice;
static Voice v[16];
static uint16_t row[240];
typedef struct {
    uint16_t global[32];
    uint8_t layer[4][LPARAMS], pattern[4][16], fx[FXP_N]; /* (a pattern: two steps, 0 .. 6, a byte) */
    uint8_t valid;
} Scene;
#define NSCENES 24
static Scene scenes[NSCENES] MORPH_POOL;
static int pat_get(const Scene *p, int l, int i) { return p->pattern[l][i >> 1] >> (i & 1) * 4 & 15; }
static void pat_put(Scene *p, int l, int i, int d)
{
    uint8_t *b = &p->pattern[l][i >> 1];
    *b = (uint8_t)((*b & (i & 1 ? 0x0F : 0xF0)) | d << (i & 1) * 4);
}
ENS_INL static int bound(int x, int a, int b)
{
    return x < a ? a : x > b ? b : x;
}
static int ab(int x)
{
    return x < 0 ? -x : x;
}
ENS_INL static float sn(float p)
{
    p -= (int)p;
    if (p < 0) p += 1;
    float x = p * 256;
    int i = (int)x;
    return msin[i & 255] + (msin[(i + 1) & 255] - msin[i & 255]) * (x - i);
}
static uint32_t random_l(int l)
{
    uint32_t x = rng[l];
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng[l] = x ? x : 1;
}
static void save_undo(void)
{
    for (int l = 0; l < 4; l++)
        for (int i = 0; i < 32; i++) backup[l][i] = seq[l][i];
    undo_valid = 1;
}
void morph_undo(void)
{
    if (!undo_valid) return;
    for (int l = 0; l < 4; l++)
        for (int i = 0; i < 32; i++) {
            int a = seq[l][i];
            seq[l][i] = backup[l][i];
            backup[l][i] = a;
        }
}
static void reseed(void)
{
    for (int l = 0; l < 4; l++) {
        rng[l] = (uint32_t)(cfg[SEED] + 1) * 747796405u + (uint32_t)(l + 1) * 2891336453u;
        static const int motif[4][16] = {{0, 0, 4, 0, 0, 2, 0, 4, 0, 0, 4, 0, 5, 4, 2, 1},
                                         {0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0},
                                         {0, 2, 4, 2, 1, 2, 5, 4, 0, 2, 4, 2, 1, 4, 3, 1},
                                         {0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6}};
        for (int i = 0; i < 32; i++) {
            int d = motif[l][i & 15];
            if (l == 2 && i % 4 == 3 && i != 15) d = (d + random_l(l) % 3) % 7;
            if (l == 0 && i % 8 == 6) d = random_l(l) % 2 ? 0 : 4;
            seq[l][i] = d;
        }
        cursor[l] = 0;
    }
    harmony_reset();
}
#define NSCALES 10 /* dorian, major, minor, phrygian, mixolydian, pentatonic; lydian, harmonic minor, phrygian
                    * dominant, pelog (the nearest in twelve) */
static const int scales[NSCALES][7] = {{0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10},
                                 {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 7, 9, 12, 14},
                                 {0, 2, 4, 6, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 11}, {0, 1, 4, 5, 7, 8, 10}, {0, 1, 3, 6, 7, 8, 10}};
ENS_INL static int degree(int d)
{
    int count = cfg[SCALE] == 5 ? 5 : 7;
    int q = d / count, r = d % count;
    if (r < 0) {
        r += count;
        q--;
    }
    return scales[cfg[SCALE]][r] + 12 * q;
}
#include "director.inc"
#include "harmony.inc"
static void keys_arp(int on); /* (ensemble.inc: ARP, the held keys as the pulse's notes) */
static int mot_degree(int i, int bar, int strong); /* (ensemble.inc: the motif's i-th note, for a grid layer) */
static int motif_hit[4];
static int vis_sing; /* the note is a phrase's: it steers the zoom as a melody does */
static int cv_arp;
/* what the pictures hear of a note: its pitch class and onset, and (a key, or a melody's line) the zoom's steering */
ENS_INL static void vis_note(int n, int l, float hv, int manual)
{
    vis_notes++;
    vis_pcw[n % 12] += hv;
    vis_nnote++;
    vis_lastn = n;
    vis_lastv = hv;
    if (manual) {
        vis_keydeg = ((n - cfg[ROOT]) % 12 + 12) % 12;
        vis_keyage = 0;
        vis_keys++;
    }
    if (hv * vis_react > vis_hit) vis_hit = hv * vis_react;
    if (manual || (vis_manualage > 4.f && l != 0 && (lp[l][GEN] != 9 || vis_sing))) { /* (the ensemble's phrases: a melody too) */
        if (manual) vis_manualage = 0;
        int ln = manual ? 4 : l; /* a step within its own line, not between lines */
        if (vis_leadage[ln] >= .03f || vis_lead[ln] < 0) { /* a chord, or one key on two layers: its first note */
            if (vis_lead[ln] >= 0) {
                /* the note changes the zoom's speed, it does not set it: up, faster in; down, slower, then out */
                float d = (float)(n - vis_lead[ln]), a = d < 0 ? -d : d;
                float v = .035f * a * (1 + .08f * a); /* a 2nd +-.08 decades a second, a 5th +-.3, an octave +-.8 */
                vis_zoomto = clampf(vis_zoomto + (d < 0 ? -v : v), -1.5f, 1.5f);
                if (d != 0) vis_navup = d < 0 ? -1 : 1;
                if (d != 0) vis_navtrend += (clampf(d / 3, -1, 1) - vis_navtrend) * .5f;
            }
            vis_zoomhold = 0;
            vis_navp = clampf((n - 66) / 18.f, -1, 1); /* the keys' three octaves from 48: low left, high right */
            vis_bend[n & 3] = clampf(vis_bend[n & 3] + .45f * vis_navup, -1, 1);
            vis_lead[ln] = n;
            vis_leadage[ln] = 0;
        }
    }
    if (l == 0 || n < 45) {
        if (hv * vis_react > vis_kick) vis_kick = hv * vis_react;
    } else {
        vis_palgo += .03f * hv;                                 /* the colour bands step with each note */
        vis_nudge += (((n % 12) - 5.5f) / 5.5f) * .10f * hv; /* and the view flicks a little, by the pitch */
    }
    if ((l == 0 || n < 48) && hv > vis_bass) vis_bass = hv;
}
/* the grid layers' ATTACK, RELEASE, LFO RATE and GATE, 0 .. 250: 0 .. 100 the curves they always had (the factory
 * scenes and saved sessions sound as they did), 200 ATTACK 4 s, RELEASE 8 s, LFO 20 Hz, GATE 2 beats, 250 45 s,
 * 95 s, 56 Hz, 3.7 beats, each step from 100 the same ratio */
static float cv_exp2(float x);
static float further(float at100, float octaves, int x) /* at100, then up by octaves a hundred */
{
    return at100 * cv_exp2(octaves * (x - 100) * .01f);
}
void morph_vis_tune(int speed, int react) /* the VISUALS page: SPEED 0 .. 100 (a quarter .. 4x), REACT 0 .. 100 (0 .. 2x) */
{
    vis_speed = cv_exp2((bound(speed, 0, 100) - 50) * .04f);
    vis_react = bound(react, 0, 100) * .02f;
}
float morph_attack_s(int x)
{
    x = bound(x, 0, 250);
    return x <= 100 ? .001f + x * x * .000003f : further(.031f, 7.01159f, x);
}
float morph_release_s(int x)
{
    x = bound(x, 0, 250);
    return x <= 100 ? .006f + x * x * .000005f : further(.056f, 7.15843f, x);
}
float morph_lfo_hz(int x)
{
    x = bound(x, 0, 250);
    return x <= 100 ? .035f + x * .025f : further(2.535f, 2.97994f, x);
}
float morph_gate_beats(int x)
{
    x = bound(x, 0, 250);
    return x <= 100 ? (30 + x) / 220.f : further(130 / 220.f, 1.75899f, x);
}
/* the block's sequencer pass (morph_render) runs ahead of the voices: a note's voice starts, and a release lands, at
 * its own sample in the voices' pass, from this queue; the rest of a note (what it tells the harmony, the pictures)
 * at once */
/* the KEYS page's times (ATTACK linear to full; DECAY, RELEASE to -40 dB), 0 .. 200: 0 .. 100 the curves they had, on to
 * 33 s, 64 s, 65 s */
float morph_key_attack_s(int x)
{
    x = bound(x, 0, 200);
    return x <= 100 ? .001f * cv_exp2(.13f * x) : further(8.192f, 2, x);
}
float morph_key_decay_s(int x)
{
    x = bound(x, 0, 200);
    return x <= 100 ? .01f * cv_exp2(.0964f * x) : further(7.979f, 3, x);
}
float morph_key_release_s(int x)
{
    x = bound(x, 0, 200);
    return x <= 100 ? .001f * cv_exp2(.13f * x) : further(8.192f, 3, x);
}
/* the ensemble's GLIDE: half a tenth to 2 s as it was, 200: 12 s */
float morph_glide_s(int x)
{
    x = bound(x, 0, 200);
    return x <= 100 ? .05f + x * .02f : further(2.05f, 2.5f, x);
}
/* the ensemble's LFO and every layer's second: 0 .. 200, 200 s a turn to 50 a second */
float morph_lfo2_hz(int x) { return .005f * cv_exp2(.0664f * bound(x, 0, 200)); }
typedef struct {
    int16_t at;
    int8_t kind, l, manual; /* kind 0 a note, 1 a release */
    uint8_t n, vel;
    int dur;
} VEvent;
static VEvent vq[64];
static int vqn, seq_defer, seq_at;
/* the step as the ensemble hears it: the sequencer's, at its own sample (the block's step changes, queued) */
static int ens_step, ens_step0, stqn, stq_step[8];
static int16_t stq_at[8];
static float lfo_now[4], lfo_b[4], lfo_bp[4], lfo_off[4]; /* the layers' LFOs: the first, the second and its phase; the turns
                                                         * the second has moved the first's on (target LFO RATE) */
static float lay_g[4], lay_l[4], chop = 1, lastL, lastR, offL, offR; /* (morph_render's: smoothed) */
static int declick; /* the synth voices' sound is about to jump: the step is taken out, let go over a few ms */
static int voice_start(int n, int l, int vel, int dur, int manual);
static void note(int n, int l, int vel, int dur, int manual)
{
    if (l < 0 || l > 3) return;
    n = bound(n, 0, 127);
    if (seq_defer && vqn < 64)
        vq[vqn++] = (VEvent){(int16_t)seq_at, 0, (int8_t)l, (int8_t)manual, (uint8_t)n, (uint8_t)bound(vel, 0, 127), dur};
    else
        voice_start(n, l, vel, dur, manual);
    if (l == 0) bass_before = lastnote[0];
    vis_note(n, l, vel / 127.f, manual);
    lastnote[l] = n;
    stat_notes[l]++;
    stat_pcs[l] |= 1 << (n % 12);
}
static int voice_start(int n, int l, int vel, int dur, int manual) /* the voice the note takes: k */
{
    int k = 0;
    float best = 100;
    for (int i = 0; i < voice_cap; i++) {
        float score = v[i].env + (v[i].manual && v[i].gate ? 3 : 0) + (v[i].gate ? 1 : 0) +
                      (v[i].gate && lp[v[i].layer][MACHINE] == 3 ? 2 : 0);
        if (score < best) {
            best = score;
            k = i;
        }
    }
    if (v[k].env > .002f) declick = 1; /* (a voice still sounding, taken) */
    v[k] = (Voice){
        .inc = hz[n] / sr,
        .vel = (vel / 127.f) * (.55f + .45f * vel / 127.f),
        .pan = clampf((lp[l][PAN] - 50) * .015f + (lp[l][MACHINE] == 0 ? 0 : ((n % 7) - 3) * .10f), -.85f, .85f),
        .accent = vel / 127.f,
        .note = n,
        .layer = l,
        .gate = dur,
        .manual = manual};
    return k;
}
static void release(void)
{
    if (seq_defer && vqn < 64) {
        vq[vqn++] = (VEvent){(int16_t)seq_at, 1, 0, 0, 0, 0, 0};
        return;
    }
    for (int i = 0; i < 16; i++)
        if (!v[i].manual) v[i].gate = 0;
}
static void scene_store(int s)
{
    Scene *p = &scenes[s];
    for (int i = 0; i < 32; i++) p->global[i] = (uint16_t)cfg[i];
    for (int l = 0; l < 4; l++) {
        for (int j = 0; j < LPARAMS; j++) p->layer[l][j] = lp[l][j];
        for (int j = 0; j < 32; j++) pat_put(p, l, j, bound(seq[l][j], 0, 6));
    }
    for (int i = 0; i < FXP_N; i++) p->fx[i] = (uint8_t)fxp[i];
    p->global[STEP] = composition;
    p->global[FX] = manual_harmony;
    p->valid = 1;
}
static void scene_load(int s)
{
    Scene *p = &scenes[s];
    if (!p->valid) return;
    int ids[] = {ACT, EVO, COLOR, SPACE, ROOT, MASK, SEED, FOCUS, FREEZE, SCALE, CHORD, SWING, NOTE_A};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(*ids); i++) cfg[ids[i]] = p->global[ids[i]];
    for (int l = 0; l < 4; l++) {
        for (int j = 0; j < LPARAMS; j++) lp[l][j] = p->layer[l][j];
        for (int j = 0; j < 32; j++) seq[l][j] = pat_get(p, l, j);
        rng[l] = (uint32_t)(cfg[SEED] + 1) * (l + 12345u);
        cursor[l] = 0;
    }
    for (int i = 0; i < FXP_N; i++) fxp[i] = bound(p->fx[i], 0, fx_hi(i));
    cfg[SCENE] = s;
    composition = bound(p->global[STEP], 0, COMP_N - 1);
    manual_harmony = !!p->global[FX];
    harmony_reset();
    director_reset();
    release();
    declick = 1; /* (the voices still sounding take the new scene's settings: no step) */
}
void morph_scene(int s, int save)
{
    s = bound(s, 0, NSCENES - 1);
    if (save)
        scene_store(s);
    else if (cfg[RUN])
        queued = s;
    else
        scene_load(s);
}
#include "presets.inc"
static void ma_reset(void); /* (master.inc) */
void morph_init(int rate)
{
    sr = bound(rate, 8000, 96000);
    ma_reset();
    for (int i = 0; i < 32; i++) cfg[i] = 0;
    cfg[ACT] = 54;
    cfg[EVO] = 18;
    cfg[COLOR] = 48;
    cfg[SPACE] = 48;
    cfg[BPM] = 124;
    cfg[ROOT] = 2;
    cfg[MASK] = 15;
    cfg[SEED] = 28;
    cfg[VOL] = 72;
    cfg[ARM] = 1;
    step = -1;
    clockage = clockseen = ticks = phase = ratcount = fxmask = 0;
    clock_span = clock_count = bpm_q4 = 0;
    queued = root_pending = chord_pending = -1;
    cap_end = cap_wait = undo_valid = 0;
    countdown = 0;
    duck = 1;
    volume = 0;
    composition = 1;
    manual_harmony = 0;
    bass_before = 0;
    fxclear();
    fx_defaults();
    vis_level = vis_hit = vis_bass = vis_bloom = vis_prevcohere = vis_clock = vis_pal = vis_palgo = 0;
    vis_drift = vis_rate = vis_stray = vis_motion = 0;
    vis_kick = vis_nudge = vis_chordkick = 0;
    vis_lastchord = -1;
    vis_zoomv = vis_zoomto = vis_zoompos = vis_navp = 0;
    vis_zoomhold = 99;
    vis_navup = 1;
    vis_navtrend = 0;
    for (int k = 0; k < 4; k++) vis_bend[k] = 0;
    vis_activity = vis_tension = vis_ensw = 0;
    vis_keyage = 99;
    vis_keydeg = vis_keys = 0;
    vis_nnote = vis_lastn = 0;
    vis_lastv = 0;
    for (int k = 0; k < 12; k++) vis_pcw[k] = 0;
    vis_manualage = 99;
    for (int i = 0; i < 5; i++) {
        vis_lead[i] = -1;
        vis_leadage[i] = 99;
    }
    vis_notes = 0;
    for (int j = 0; j < 8; j++) vis_prevpitch[j] = 0;
    for (int l = 0; l < 4; l++) lfo_now[l] = lfo_b[l] = lfo_bp[l] = lfo_off[l] = lay_g[l] = lay_l[l] = 0, lay_dry[l] = 1;
    ens_dry = fx_near = 1, fx_hallmix = 0;
    chop = 1;
    lastL = lastR = offL = offR = 0;
    declick = 0;
    for (int i = 0; i < MD_N; i++) dir_v[i] = md_v[i] = 0;
    director_reset();
    convergence_reset();
    for (int l = 0; l < 4; l++) motif_hit[l] = 0;
    for (int i = 0; i < 16; i++) v[i] = (Voice){0};
    for (int l = 0; l < 4; l++) {
        int d[LPARAMS] = {l,
                          l == 0   ? 0
                          : l == 1 ? 4
                          : l == 2 ? 7
                                   : 5,
                          1,
                          l == 0   ? 73
                          : l == 1 ? 60
                          : l == 2 ? 54
                                   : 39,
                          50 + (l == 1   ? -8
                                : l == 2 ? 14
                                         : 0),
                          l == 3 ? 32 : 16,
                          l == 0   ? 5
                          : l == 1 ? 2
                          : l == 2 ? 5
                                   : 1,
                          0,
                          100,
                          2,
                          l == 3   ? 92
                          : l == 1 ? 20
                                   : 8,
                          l == 3   ? 92
                          : l == 1 ? 62
                                   : 42,
                          l == 0   ? 45
                          : l == 1 ? 42
                          : l == 2 ? 52
                                   : 32,
                          l == 2 ? 3 : 2,
                          l == 0 ? 36 : 20,
                          l == 3   ? 38
                          : l == 1 ? 20
                                   : 6,
                          l == 0   ? 4
                          : l == 1 ? 42
                          : l == 2 ? 29
                                   : 19,
                          l == 0   ? 3
                          : l == 1 ? 28
                          : l == 2 ? 30
                                   : 45,
                          l == 3 ? 4 : 9,
                          l == 3 ? 34 : 18,
                          0,
                          0,
                          l == 3   ? 85
                          : l == 1 ? 66
                          : l == 0 ? 45
                                   : 33,
                          12,
                          0};
        for (int j = 0; j < LPARAMS; j++) lp[l][j] = d[j];
        layer_defaults(lp[l]);
        lastnote[l] = 0;
        chordnotes[l] = 0;
    }
    reseed();
    presets_build();
}
void morph_layer_set(int l, int p, int val)
{
    if (l < 0 || l > 3 || p < 0 || p >= LPARAMS) return;
    int hi = 100, lo = 0;
    switch (p) {
    case MACHINE: hi = 15; break; /* the ensemble's 16 timbres; a synth layer's 16 machines */
    case GEN: hi = 10; break; /* (10: MOTIF) */
    case MODE: hi = 3; break;
    case LENGTH:
        lo = 1;
        hi = 32;
        break;
    case HITS: hi = 32; break;
    case ROTATE: hi = 31; break;
    case RANGE:
        lo = 1;
        hi = 4;
        break;
    case RATIO:
        lo = 1;
        hi = 8;
        break;
    case LFO_SHAPE: hi = 3; break;
    case LFO_TARGET: hi = LFO_TARGETS - 1; break;
    case LOCK: hi = 1; break;
    case OCTAVE: hi = 4; break;
    case DETUNE: hi = 200; break; /* (the ensemble's GLIDE; a grid layer's stays 0 .. 100) */
    case ATTACK:
    case RELEASE:
    case LFO_RATE:
    case GATE: hi = 250; break; /* (the ensemble reads them as 0 .. 100: ens_p) */
    }
    lp[l][p] = bound(val, lo, hi);
    if (p == MODE || p == MACHINE)
        for (int i = 0; i < 16; i++)
            if (v[i].layer == l) v[i].gate = 0;
}
int morph_layer_get(int l, int p)
{
    return l >= 0 && l < 4 && p >= 0 && p < LPARAMS ? lp[l][p] : 0;
}
static int clock_live(void) { return clockseen && clockage < sr / 2; }
/* PLAY: stop; or follow a running clock (AUTO sync); or run on the internal clock. A Start from outside always
 * takes the transport again (AUTO), whatever PLAY did last */
static void transport_toggle(void)
{
    if (cfg[RUN]) {
        cfg[RUN] = 0;
        release();
        morph_capture(0, 0);
    } else if (clock_live() && !sync_internal) {
        cfg[EXT] = 1;
        cfg[ARM] = 1;
        cfg[RUN] = 1; /* joins the running clock at its next tick */
    } else {
        cfg[EXT] = 0;
        cfg[ARM] = 1;
        cfg[RUN] = 1;
        countdown = 0;
        step = -1;
    }
}
void morph_set(int id, int val)
{
    if (id == 50) {
        cfg[NOTE_A] = bound(val, -1, 100) + 1;
        return;
    }
    if (id == 34) {
        cv_override = bound(val, 0, 2);
        return;
    }
    if (id == 32) {
        if (!cap_end) {
            composition = bound(val, 0, COMP_N - 1);
            manual_harmony = 0;
            walk_valid = 0;
        }
        return;
    }
    switch (id) {
    case 51: /* statistics reset */
        for (int l = 0; l < 4; l++) stat_notes[l] = stat_pcs[l] = 0;
        chord_changes = 0;
        return;
    case 60: /* voice cap: the allocator uses voices 0..cap-1; the rest fade out in the render */
        voice_cap = bound(val, 4, 16);
        for (int i = voice_cap; i < 16; i++) v[i].gate = 0;
        return;
    case 61: cv_cap = bound(val, 2, 8); return;
    case 62: transport_toggle(); return;
    case 63: sync_internal = !!val; return;
    case 66: cv_share = !!val; return; /* the keys' voices within the ensemble's cap (ensemble.inc cv_make_room) */
    case 65: keys_arp(val); return; /* ARP: held keys become the pulse's notes */
    }
    if (id >= 70 && id < 70 + FXP_N) {
        fxp[id - 70] = bound(val, 0, fx_hi(id - 70));
        return;
    }
    if (id < 0 || id >= 32) return;
    int hi = 100, lo = 0;
    switch (id) {
    case BPM:
        lo = 40;
        hi = 240;
        break;
    case ROOT: hi = 11; break;
    case MASK: hi = 15; break;
    case SEED: hi = 65535; break;
    case FOCUS: hi = 3; break;
    case CHAN: hi = 15; break;
    case SCENE: hi = NSCENES - 1; break;
    case EXT:
    case RUN:
    case FREEZE:
    case CMD:
    case ARM: hi = 1; break;
    case SCALE: hi = NSCALES - 1; break;
    case CHORD: hi = 6; break;
    case ACT:
    case EVO:
    case COLOR:
    case SPACE:
    case VOL:
    case SWING: break;
    default: return;
    }
    int x = bound(val, lo, hi);
    if (cap_end && (id == MASK || id == FREEZE || id == SEED)) return;
    if (id == ROOT && cfg[RUN]) {
        root_pending = x;
        return;
    }
    if (id == CHORD) {
        manual_harmony = 1;
        if (cfg[RUN]) {
            chord_pending = x;
            return;
        }
    }
    cfg[id] = x;
    if (id == ROOT) key_moved = 0;
    if (id == SEED) {
        save_undo();
        reseed();
    }
    if (id == EXT) {
        clockage = clockseen = ticks = 0;
        cfg[RUN] = 0;
        release();
    }
    if (id == RUN) {
        if (cfg[EXT]) {
            cfg[ARM] = x;
            if (x && !clockseen) cfg[RUN] = 0;
        }
        if (!x) {
            release();
            morph_capture(0, 0);
        } else if (!cfg[EXT]) {
            countdown = 0;
            step = -1;
        }
    }
    if (id == ARM && !x) {
        cfg[RUN] = 0;
        release();
        morph_capture(0, 0);
    }
}
int morph_get(int id)
{
    if (id == 50) return cfg[NOTE_A] - 1;
    if (id >= 34 && id <= 49) return convergence_get(id);
    switch (id) {
    case 32: return manual_harmony ? 0 : composition;
    case 33: return composition;
    case STEP: return step;
    case FX: return fxmask;
    case CLOCK: return clockseen && clockage < sr / 2;
    case NOTE_A:
    case NOTE_B:
    case NOTE_C: return lastnote[id - NOTE_A];
    case NOTE_D: return lastnote[3];
    case PHASE: return phase;
    case CAPTURE: return cap_wait ? 1 : cap_end ? 2 : 0;
    case QUEUED: return queued;
    case PENDING: return root_pending;
    case CHORD_PENDING: return chord_pending;
    case 51:
    case 52:
    case 53:
    case 54: return stat_notes[id - 51];
    case 55:
    case 56:
    case 57:
    case 58: return stat_pcs[id - 55];
    case 59: return chord_changes;
    case 60: return voice_cap;
    case 61: {
        int n = 0;
        for (int i = 0; i < 16; i++) n += v[i].gate != 0 || v[i].env >= .0002f;
        return n;
    }
    case 62: return clock_live();
    case 63: return sync_internal;
    case 64: return key_moved;
    case 65: return cv_arp;
    case 66: return cv_cap;
    case 67: return stat_sick;
    case 68: return (int)(vis_zoomv * 1000);
    case 69: return (int)(vis_motion * 1000);
    default:
        if (id >= 70 && id < 70 + FXP_N) return fxp[id - 70];
        return id >= 0 && id < 32 ? cfg[id] : 0;
    }
}
static int hit(int s, int n, int k)
{
    return k > 0 && ((s % n + n) % n * k) % n < k;
}
void morph_capture(int bars, int solo)
{
    if (bars <= 0) {
        if (cap_end) {
            cfg[MASK] = cap_mask;
            cfg[FREEZE] = cap_freeze;
        }
        cap_end = cap_wait = 0;
        return;
    }
    cap_bars = bound(bars, 1, 16);
    cap_solo = !!solo;
    cap_wait = 1;
}
static void mutate(int l)
{
    if (lp[l][LOCK]) return;
    save_undo();
    int i = random_l(l) % lp[l][LENGTH];
    seq[l][i] = random_l(l) % 7;
}
/* Build notes from scale degrees, not a transposed copy of the scale.
 * Chord tones anchor phrase boundaries; intervening degrees are passing tones. */
static int voiced(int n, int center, int lo, int hi)
{
    while (n < center - 6) n += 12;
    while (n > center + 6) n -= 12;
    while (n < lo) n += 12;
    while (n > hi) n -= 12;
    return n;
}
static int arranged_gate(int l, int k, int hits, int len, int pos)
{
    int g = hit(k, len, hits);
    if (lp[l][GEN] == 5) return k == 0;
    if (lp[l][GEN] == 6) return seq[l][k] & 1;
    if (!composition || len != 16) return g;
    int bar = (pos / 16) % 8;
    if (l == 0 && lp[l][GEN] == 0) {
        static const int rhythm[16] = {0, 3, 6, 10, 14, 8, 12, 7, 11, 15, 2, 5, 9, 13, 1, 4};
        for (int i = 0; i < hits; i++)
            if (k == rhythm[i]) return !(bar == 7 && k == 14 && hits < 7);
        return 0;
    }
    if (l == 1 && lp[l][GEN] == 4) {
        static const int rhythm[16] = {2, 10, 6, 14, 0, 8, 4, 12, 1, 5, 9, 13, 3, 7, 11, 15};
        for (int i = 0; i < hits; i++)
            if (k == rhythm[i]) return 1;
        return 0;
    }
    if (l == 2 && (lp[l][GEN] == 1 || lp[l][GEN] == 7 || lp[l][GEN] == 8)) {
        static const int rhythm[16] = {4, 7, 11, 13, 15, 2, 9, 1, 5, 6, 8, 10, 12, 14, 0, 3};
        for (int i = 0; i < hits; i++)
            if (k == rhythm[i]) return !(bar == 0 && k == 15);
        return 0;
    }
    return g;
}
/* Phrase-biased first-order Markov process. Stepwise motion is favored; the
 * stored motif and chord tones dominate on strong beats. Entropy is bounded. */
static int markov_degree(int l, int motif, int k, uint32_t rv)
{
    int weights[7], sum = 0;
    int prev = cursor[l];
    for (int d = 0; d < 7; d++) {
        int dist = ab(d - prev);
        if (dist > 3) dist = 7 - dist;
        int w = dist == 0 ? 4 : dist == 1 ? 10 : dist == 2 ? 5 : 1;
        if (d == motif) w += 30 + (100 - md_evo) / 4;
        if (k % 4 == 0 && d % 2 == 0) w += 12;
        weights[d] = w;
        sum += w;
    }
    int pick = rv % sum;
    for (int d = 0; d < 7; d++) {
        pick -= weights[d];
        if (pick < 0) return d;
    }
    return motif;
}
/* Contrary-motion counterpoint: prefer consonance against sounding bass,
 * avoid parallel fifths/octaves, prefer small steps, maintain stored motif. */
static int counter_degree(int l, int motif, int k)
{
    int best = 10000, out = motif, prev = lastnote[l], bass = lastnote[0];
    if (!bass || !(cfg[MASK] & 1) || l == 0) return motif;
    int dir = bass - bass_before;
    for (int d = 0; d < 7; d++) {
        int n = voiced(60 + cfg[ROOT] + degree(cfg[CHORD] + d), prev ? prev : 69, 60, 84),
            interval = (n - bass + 120) % 12, old = (prev - bass_before + 120) % 12;
        int cost = ab(d - motif) * 2 + (prev ? ab(n - prev) : 0);
        if (interval == 1 || interval == 2 || interval == 6 || interval == 10 || interval == 11)
            cost += k % 4 == 0 ? 25 : 8;
        if (dir && prev && ((dir > 0 && n > prev) || (dir < 0 && n < prev))) {
            cost += 6;
            if ((interval == 0 || interval == 7) && interval == old) cost += 24;
        }
        if (cost < best) {
            best = cost;
            out = d;
        }
    }
    return out;
}
static void advance(void)
{
    step = (step + 1) & 0xfffff;
    int s = step;
    director_step(s);
    if (s % 16 == 0) {
        if (cap_end && s >= cap_end) {
            cfg[MASK] = cap_mask;
            cfg[FREEZE] = cap_freeze;
            cap_end = 0;
            release();
        }
        if (queued >= 0 && !cap_end) {
            scene_load(queued);
            queued = -1;
        }
        if (root_pending >= 0 && !cap_end) {
            cfg[ROOT] = root_pending;
            root_pending = -1;
            key_moved = 0;
        }
        if (chord_pending >= 0 && !cap_end) {
            cfg[CHORD] = chord_pending;
            chord_pending = -1;
        }
        harmony_bar(s);
        if (cap_wait && !cap_end) {
            cap_mask = cfg[MASK];
            cap_freeze = cfg[FREEZE];
            cfg[FREEZE] = 1;
            if (cap_solo) cfg[MASK] = 1 << cfg[FOCUS];
            cap_end = s + cap_bars * 16;
            cap_wait = 0;
        }
    }
    if (fxmask & (1 << 1)) {
        if (s % 2) return;
        s /= 2;
    }
    if (fxmask & (1 << 10)) return;
    int root = cfg[ROOT] + degree(cfg[CHORD]);
    int beat = sr * 60 / cfg[BPM];
    for (int l = 0; l < 4; l++) {
        int *p = lp[l];
        if (!(cfg[MASK] & (1 << l)) || p[MODE] == 0 || p[MODE] == 3 || p[GEN] == 9) continue;
        int len = p[LENGTH];
        int pos = cap_end ? s - (cap_end - cap_bars * 16) : s;
        int k = (pos + p[ROTATE]) % len;
        if (fxmask & (1 << 3)) k = len - 1 - k;
        int hits = bound(p[HITS] + (cfg[ACT] - 50) / 14, 0, len);
        if (hits && md_v[MD_DENS] != 0) /* (DENSITY: toward every step, or toward one) */
            hits = md_v[MD_DENS] > 0 ? hits + (int)((len - hits) * .7f * md_v[MD_DENS] + .5f)
                                     : bound((int)(hits * (1 + .75f * md_v[MD_DENS]) + .5f), 1, len);
        int gate = arranged_gate(l, k, hits, len, pos);
        if (p[GEN] == 6 && md_v[MD_DENS] != 0) { /* (cells take no HITS: some more of them, or fewer) */
            const float more = (float)(dir_hash((uint32_t)(k * 8 + l) + 501u) & 1023) * (1 / 1024.f);
            gate = md_v[MD_DENS] > 0 ? gate || more < .6f * md_v[MD_DENS] : gate && more >= -.7f * md_v[MD_DENS];
        }
        if (tacet >> l & 1) gate = 0;
        if (p[MODE] == 2) continue; /* frozen/capture patterns use index-derived probability, not evolving RNG */
        uint32_t rv = (cfg[FREEZE] || p[LOCK] || (fxmask & (1 << 4)))
                          ? (uint32_t)(k * 7919 + l * 131 + cfg[SEED] * 17)
                          : random_l(l);
        if (k == 0) motif_hit[l] = 0; /* (MOTIF: the motif from its start each time round the pattern) */
        if (!cfg[FREEZE] && !p[LOCK] && !(fxmask & (1 << 4)) && s % 32 == 0 && p[GEN] != 10 &&
            rv % 100 < (uint32_t)((md_evo + p[MUTATION] * (100 - bound(fxp[FX_MEM], 50, 100)) / 50) / 2)) {
            if (p[GEN] == 1) {
                save_undo();
                int j = bound(len - 1 - (int)(random_l(l) % ((len + 3) / 4)), 0, len - 1);
                seq[l][j] = (rv & 1) ? (seq[l][j] + 1 + (int)(random_l(l) % 2)) % 7 : seq[l][j / 2];
            } else if (p[GEN] == 6) {
                save_undo();
                int a[32];
                for (int j = 0; j < len; j++)
                    a[j] = ((seq[l][(j + len - 1) % len] & 1) ^ ((seq[l][j] | seq[l][(j + 1) % len]) & 1))
                               ? ((seq[l][j] + 1) % 7) | 1
                               : seq[l][j] & ~1;
                for (int j = 0; j < len; j++) seq[l][j] = bound(a[j], 0, 6);
            } else
                mutate(l);
        }
        if (!gate || rv % 100 >= (uint32_t)toward(p[PROB], maxf(md_v[MD_DENS], 0))) continue;
        int d = seq[l][k], g = p[GEN];
        if (g == 2)
            d = (cfg[FREEZE] || p[LOCK] || (fxmask & (1 << 4))) ? seq[l][k] : (cursor[l] + (int)(rv % 3) - 1 + 7) % 7;
        else if (g == 3)
            d = (k % 3) * 2;
        else if (g == 4)
            d = 0;
        else if (g == 5)
            d = 0;
        else if (g == 6)
            d = (seq[l][k] + seq[l][(k + 1) % len]) % 7;
        else if (g == 7 && !cfg[FREEZE] && !p[LOCK] && !(fxmask & (1 << 4))) {
            if (rv % 100 < (uint32_t)(25 + md_evo / 2)) d = markov_degree(l, d, k, rv >> 8);
        } else if (g == 8 && !cfg[FREEZE] && !p[LOCK] && !(fxmask & (1 << 4)))
            d = counter_degree(l, d, k);
        else if (g == 10) /* MOTIF: the ensemble's own motif, a note a hit, developed through the form */
            d = mot_degree(motif_hit[l]++, pos / 16, k % 4 == 0);
        /* LANES: the pitches, the accents and the lengths each go round in a time of their own (7 to 13 steps, prime
         * to each other and to the bar): the same few notes, minutes before they fall together the same way again */
        static const uint8_t lane_p[4] = {11, 7, 13, 9}, lane_v[4] = {5, 9, 7, 11}, lane_g[4] = {7, 5, 9, 13};
        const int lanes = fxp[FX_LANES];
        if (lanes && g != 4 && g != 5) {
            int at = pos % lane_p[l];
            if (at * 37 % 100 < lanes) d = seq[l][at];
        }
        cursor[l] = d;
        if (fxmask & (1 << 6)) d = 6 - d;
        const int machine = p[MACHINE] & 15, low = machine == 0 || machine == 8, up = 12 * (bound(p[OCTAVE], 0, 4) - 2); /* (OCTAVE: the part's register) */
        int dur = (int)(beat * morph_gate_beats(p[GATE])), bar = (pos / 16) % 8;
        int vel = 68 + (int)(rv % 17) + (k % 4 == 0 ? 11 : 0);
        if (lanes) {
            int a = pos % lane_v[l] * 3 % lane_v[l], b = pos % lane_g[l] * 2 % lane_g[l];
            vel = bound(vel + (a * 40 / lane_v[l] - 18) * lanes / 100, 30, 115);
            dur = dur * (100 + (b * 160 / lane_g[l] - 60) * lanes / 100) / 100;
        }
        if (composition) { /* phrase arc: statement, answer, extension, return. */
            if (l == 2) {
                if (bar == 0 && k % 3 == 0) continue;
                if (bar == 2 && k == 11) d = 2;
                if (bar == 3 && k >= 12) d = (d + 2) % 7;
                if (bar >= 4 && bar <= 5) {
                    vel += 7;
                    if (k == 7) d = 6;
                }
                if (bar == 7 && k >= 12) d = (k == 15 ? 0 : 4);
            }
            if (l == 1 && bar == 7 && k >= 10 && hits <= 2) continue;
            if (l == 0 && bar == 7 && k >= 12) dur = beat / 3;
        }
        if (machine == 1 || machine == 6 ||
            g == 4) { /* open, range-limited voicings: 3rd, 7th, 9th, fifth; bass carries root. */
            int degrees[4] = {2, 6, 8, 4};
            int centers[4] = {55, 62, 69, 74};
            for (int j = 0; j < 4; j++) {
                int n = 48 + cfg[ROOT] + degree(cfg[CHORD] + degrees[j]);
                n = voiced(n, chordnotes[j] ? chordnotes[j] : centers[j], 48 + j * 4, 68 + j * 4);
                chordnotes[j] = n;
                note(n + up, l, vel - 8 - j * 4, machine == 6 ? dur * 4 : dur * 2, 0);
            }
        } else if (machine == 3 && g == 5) { /* held chord bed: three slow-moving, complementary notes. */
            int degs[3] = {0, 4, 6};
            for (int j = 0; j < 3; j++) {
                int n = 48 + cfg[ROOT] + degree(cfg[CHORD] + degs[j]);
                n = voiced(n, 55 + j * 6, 48 + j * 4, 68 + j * 4);
                note(n + up, l, 58 - j * 4, beat * 7, 0);
            }
        } else {
            int n;
            if (low) {
                if (k % 4 == 0 || k == 0)
                    d = 0;
                else if (d != 0 && d != 4 && d != 2)
                    d = 4;
                n = voiced(36 + cfg[ROOT] + degree(cfg[CHORD] + d), 43, 33, 55);
                if (machine == 8) n = voiced(n, 34, 28, 40);
            } else {
                if (k % 4 == 0) d = (d / 2) * 2;
                n = 60 + cfg[ROOT] + degree(cfg[CHORD] + d);
                n = voiced(n, 68 + (p[RANGE] - 1) * 3, 57, 79 + (p[RANGE] - 1) * 4);
                if (machine == 2 && bar >= 4 && k == 11 && p[RANGE] > 1) n = bound(n + 12, 0, 90);
            }
            note(bound(n + up, 21, 108), l, vel,
                 machine == 3   ? beat * 3
                 : low ? dur + (k % 4 == 0 ? beat / 8 : 0)
                                : dur + (k % 4 == 3 ? beat / 5 : 0),
                 0);
        }
    }
}
void morph_convergence_preset(void)
{
    morph_capture(0, 0);
    release();
    cfg[FOCUS] = 3;
    cfg[MASK] = 8;
    cfg[FREEZE] = 0;
    cfg[NOTE_A] = 0;
    cv_override = 0;
    manual_harmony = 0; /* the walk drives the ensemble's chords too */
    composition = COMP_WALK;
    walk_valid = 0;
    chord_pending = -1;
    cfg[ACT] = 65;
    cfg[COLOR] = 45;
    cfg[SPACE] = 65;
    int d[LPARAMS] = {0, 9, 1, 86, 50, 8, 8, 1, 35, 1, 50, 60, 45, 5, 45, 45, 15, 75, 25, 65, 0, 0, 35, 15, 0};
    for (int i = 0; i < LPARAMS; i++) lp[3][i] = d[i];
}
void morph_perf(int mask); /* (perf.inc) */
static int keys_fabric(void); /* (ensemble.inc: the keys in the sound fabric) */
static int keys_layer(void);     /* (... and the grid layer they play instead, or -1) */
static void heard_push(int n);
static uint8_t key_as[128], midi_as[4][128]; /* the note each key went down as (a MIDI note: on each layer): let go as that one */
static int key_reg(int n, int l) { return bound(n + 12 * (lp[l][OCTAVE] - 2), 0, 127); }
static void keys_on(int n, int vel);
static void keys_off(int n);
static void keys_all_off(void);
void morph_local(int n, int vel)
{
    if (!vel) /* a key let go: wherever it went down (the ensemble may have come or gone since), it goes up */
        keys_off(n);
    if (keys_fabric()) { /* the keys' own voices; a grid layer selected: that layer's machine */
        const int l = keys_layer();
        if (vel && l >= 0)
            key_as[n & 127] = (uint8_t)key_reg(n, l), note(key_as[n & 127], l, vel, -1, 2), heard_push(n); /* (the ensemble gathers onto it all the same) */
        else if (vel)
            keys_on(n, vel);
        for (int i = 0; i < 16; i++) /* (a key held from before the ensemble came in: let go) */
            if (!vel && v[i].manual == 2 && v[i].note == key_as[n & 127]) v[i].gate = 0;
        return;
    }
    if (vel)
        key_as[n & 127] = (uint8_t)bound(n, 0, 127), note(n, cfg[FOCUS], vel, -1, 2);
    else
        for (int i = 0; i < 16; i++)
            if (v[i].manual == 2 && v[i].note == key_as[n & 127]) v[i].gate = 0;
}
void morph_panic(void)
{
    pipe_prev = 0; /* (the block behind it not heard: the next starts the pipeline again) */
    convergence_reset();
    for (int i = 0; i < 16; i++) v[i] = (Voice){0};
    fxclear();
    cfg[RUN] = 0;
    cfg[ARM] = 0;
    fxmask = 0;
    morph_perf(0);
    ma_reset(); /* (its low note too) */
    morph_capture(0, 0);
    queued = root_pending = chord_pending = -1;
}
void morph_fx(int k, int down)
{
    if (k < 0 || k > 10) return;
    if (down) {
        if (!(fxmask & (1 << k)) && k == 5 && !cap_end) mutate(cfg[FOCUS]);
        fxmask |= 1 << k;
    } else
        fxmask &= ~(1 << k);
}
void morph_midi(int st, int a, int b)
{
    if (st == 0xf8) {
        /* the tempo over a whole beat (24 clocks): the clocks come in at block edges, a beat's span averages that
         * out (1 % at 120 BPM); smoothed in sixteenths of a BPM, so it settles on the true value */
        if (!clockseen || clockage >= sr / 5) {
            clock_span = 0;
            clock_count = 0;
        } else {
            clock_span += clockage;
            if (++clock_count == 24) {
                int bpm16 = sr * 60 * 16 / clock_span; /* (fits 32 bits: 96 kHz * 960) */
                if (bpm16 >= 40 * 16 && bpm16 <= 240 * 16) {
                    bpm_q4 = bpm_q4 ? bpm_q4 + (bpm16 - bpm_q4) / 2 : bpm16;
                    cfg[BPM] = (bpm_q4 + 8) / 16;
                }
                clock_span = 0;
                clock_count = 0;
            }
        }
        clockseen = 1;
        clockage = 0;
        if (cfg[EXT] && cfg[RUN] && ticks++ % 6 == 0) advance();
        return;
    }
    if (st == 0xfa || st == 0xfb) { /* AUTO sync: a Start or Continue from outside takes the transport over */
        if (!cfg[EXT] && !sync_internal) {
            cfg[EXT] = 1;
            if (cfg[RUN]) release();
            cfg[RUN] = 0;
        }
    }
    if (st == 0xfa) {
        if (cfg[EXT]) {
            morph_capture(0, 0);
            step = -1;
            ticks = 0;
            cfg[RUN] = cfg[ARM];
            release();
        }
        return;
    }
    if (st == 0xfb) {
        if (cfg[EXT]) cfg[RUN] = cfg[ARM];
        return;
    }
    if (st == 0xfc) {
        if (cfg[EXT]) {
            cfg[RUN] = 0;
            release();
            morph_capture(0, 0);
        }
        return;
    }
    if ((st & 15) != cfg[CHAN]) return;
    int kind = st & 240;
    if (kind == 0x90 && b) {
        if (cfg[CMD]) {
            if (a >= 36 && a <= 47)
                morph_set(ROOT, a - 36);
            else if (a >= 48 && a <= 50)
                morph_set(MASK, cfg[MASK] ^ (1 << (a - 48)));
            else if (a == 51) {
                if (!cap_end) mutate(cfg[FOCUS]);
            } else if (a == 52)
                morph_set(FREEZE, 1 - cfg[FREEZE]);
            else if (a == 53)
                duck = .18f;
            else if (a == 54) {
                morph_capture(0, 0);
                step = -1;
                ticks = 0;
            } else if (a == 55)
                morph_set(MASK, 15);
            else if (a == 56)
                morph_set(MASK, 0);
            else if (a == 57)
                morph_set(MASK, cfg[MASK] ^ 8);
            else if (a >= 58 && a <= 64)
                morph_set(CHORD, a - 58);
            else if (a >= 65 && a <= 72)
                morph_scene(a - 65, 0);
            else if (a >= 73 && a <= 83)
                morph_fx(a - 73, 1);
            else if (a == 84 || a == 85)
                morph_set(34, a - 83);
            else if (a >= 86 && a <= 93) /* (scenes 9 .. 16) */
                morph_scene(a - 78, 0);
            else if (a >= 94 && a <= 101) /* (17 .. 24) */
                morph_scene(a - 78, 0);
            else if (a >= 102 && a <= 109) /* (the director's states) */
                morph_set(70 + FX_DSTATE, a - 102);
        } else {
            for (int l = 0; l < 4; l++)
                if ((cfg[MASK] & (1 << l)) && lp[l][MODE] == 0) midi_as[l][a & 127] = (uint8_t)a, note(a, l, b, -1, 1);
            if (keys_fabric()) { /* (in the fabric, a note on the scene's channel is a key) */
                const int l = keys_layer();
                if (l < 0)
                    keys_on(a, b);
                else {
                    if (lp[l][MODE] != 0 || !(cfg[MASK] & (1 << l))) midi_as[l][a & 127] = (uint8_t)key_reg(a, l), note(midi_as[l][a & 127], l, b, -1, 1); /* (else it has it already) */
                    heard_push(a);
                }
            } else if (lp[cfg[FOCUS]][MODE] != 0)
                midi_as[cfg[FOCUS] & 3][a & 127] = (uint8_t)a, note(a, cfg[FOCUS], b, -1, 1);
            for (int l = 0; l < 4; l++)
                if (lp[l][MODE] == 2 && (cfg[MASK] & (1 << l)))
                    note(a + degree(seq[l][(cursor[l]++) & 31]), l, b, sr / 5, 0);
        }
    } else if (kind == 0x80 || (kind == 0x90 && !b)) {
        if (cfg[CMD] && a >= 73 && a <= 83) morph_fx(a - 73, 0);
        if (cfg[CMD] && (a == 84 || a == 85) && cv_override == a - 83) morph_set(34, 0);
        for (int i = 0; i < 16; i++)
            if (v[i].manual == 1 && v[i].note == midi_as[v[i].layer & 3][a & 127]) v[i].gate = 0;
        keys_off(a);
    } else if (kind == 0xb0) {
        if (a >= 20 && a <= 23) morph_set(a - 20, b * 100 / 127);
        if (a == 24) morph_set(50, b * 100 / 127);
        if (a == 25) morph_layer_set(3, LFO_DEPTH, b * 100 / 127);
        if (a == 26) morph_layer_set(3, MUTATION, b * 100 / 127);
        if (a == 27) morph_layer_set(3, DETUNE, b * 100 / 127);
        if (a >= 28 && a <= 31) morph_layer_set(cv_layer >= 0 ? cv_layer : 3, CUTOFF + a - 28, b * 100 / 127);
        if (a >= 85 && a <= 90) morph_set(70 + a - 85, b * fx_hi(a - 85) / 127);
        if (a >= 102 && a <= 112) morph_set(70 + FX_DENS + a - 102, b * fx_hi(FX_DENS + a - 102) / 127);
        if (a == 123) {
            for (int i = 0; i < 16; i++) v[i].gate = 0;
            keys_all_off();
        }
    } else if (kind == 0xc0)
        morph_scene(a % NSCENES, 0);
}
ENS_INL static float soft(float x)
{
    return x / (1 + .40f * absf(x));
}
/* the last limiter. With the mastering chain (on: 1), which holds the peaks: a straight line up to .6, so that nothing is
 * added to the music, then round, never over .98. Without it (0) the music comes hotter: soft() all the way */
ENS_INL static float last_soft(float x, float on)
{
    const float a = absf(x), o = maxf(a - .6f, 0), s = clampf(soft(x), -.98f, .98f);
    const float y = minf(a, .6f) + o / (1 + o * (1 / .38f));
    return s + ((x < 0 ? -y : y) - s) * on;
}
ENS_INL static float wrap(float x)
{
    return x - (int)x;
}
/* PolyBLEP suppresses discontinuity aliasing on the saw oscillator. */
ENS_INL static float blep(float p, float dt)
{
    dt = clampf(dt, .000001f, .48f);
    if (p < dt) {
        float t = p / dt;
        return t + t - t * t - 1;
    }
    if (p > 1 - dt) {
        float t = (p - 1) / dt;
        return t * t + t + t + 1;
    }
    return 0;
}
ENS_INL static float saw(float p, float dt)
{
    return 2 * p - 1 - blep(p, dt);
}
#include "ensemble.inc"
#include "waves.inc"
static int convergence_get(int id)
{
    if (id == 34) return cv_override;
    if (id == 35) return (int)(cv_cohere * 1000);
    if (id == 36) return (int)(cv_phase * 1000);
    if (id == 37) return cv_gain > .001f ? cv_layer : -1;
    if (id >= 38 && id <= 43) return (int)(cv[id - 38].pitch * 100);
    if (id >= 44 && id <= 49) return (int)(cv[id - 44].target * 100);
    return 0;
}
static float tap(const int16_t *d, int pos, float length)
{
    int n = (int)length;
    float f = length - n;
    int k = (pos - n) & 8191;
    return (d[k] * (1 - f) + d[(k - 1) & 8191] * f) / 32768.f;
}
static float hall_exp2(float x) /* 2^x for x in [-1, 0] */
{
    return 1 + x * (.6931472f + x * (.2402265f + x * .0555041f));
}
static void hall_tick(float in, float space, int freeze)
{
    static const int base[8] = {887, 1109, 1301, 1493, 1699, 1913, 2129, 2357}; /* at 22.05 kHz */
    float size = fxp[HALL_SIZE] * .01f;
    float rt = freeze ? 1000.f : .8f + 14.f * size * size * (.6f + .4f * space);
    if (rt != hallrt) {
        hallrt = rt;
        float fs = sr * .5f;
        for (int k = 0; k < 8; k++) {
            halllen[k] = bound((int)(base[k] * fs / 22050.f), 64, HALL_LEN - 16);
            hallg[k] = hall_exp2(clampf(-9.966f * halllen[k] / (fs * rt), -1, 0));
        }
        hallaplen[0] = bound((int)(142 * fs / 22050.f), 16, 500);
        hallaplen[1] = bound((int)(379 * fs / 22050.f), 16, 500);
    }
    /* two allpasses smear the attacks before the network */
    for (int a = 0; a < 2; a++) {
        float *b = hallap[a];
        int rd = (hallapos - hallaplen[a]) & 511;
        float d = b[rd], g = a ? .6f : .7f;
        float v = in + d * g;
        b[hallapos] = v;
        in = d - v * g;
    }
    hallapos = (hallapos + 1) & 511;
    hallmod += .00011f * 44100.f / sr;
    if (hallmod > 1) hallmod -= 1;
    float y[8];
    for (int k = 0; k < 8; k++) {
        float len = (float)halllen[k];
        float mod = fxp[HALL_MOD] * (.06f + .0018f * fxp[HALL_MOD]);
        if (k == 0) len += mod * sn(hallmod);
        if (k == 5) len += .8f * mod * sn(hallmod * 1.37f + .3f);
        if (k == 3) len += .6f * mod * sn(hallmod * .71f + .6f);
        int n = (int)len;
        float f = len - n;
        int i0 = hallpos - n;
        if (i0 < 0) i0 += HALL_LEN;
        int i1 = i0 - 1 < 0 ? HALL_LEN - 1 : i0 - 1;
        float x = hall[k][i0] + (hall[k][i1] - hall[k][i0]) * f;
        hallz[k] += (.12f + .0075f * (100 - fxp[HALL_DAMP])) * (x - hallz[k]);
        y[k] = hallz[k];
    }
    /* Hadamard 8 (fast Walsh-Hadamard), energy preserving */
    for (int h = 1; h < 8; h <<= 1)
        for (int i = 0; i < 8; i += h << 1)
            for (int j = i; j < i + h; j++) {
                float a = y[j], b = y[j + h];
                y[j] = a + b;
                y[j + h] = a - b;
            }
    static const float sg[8] = {1, -1, 1, 1, -1, 1, -1, -1};
    for (int k = 0; k < 8; k++) hall[k][hallpos] = y[k] * .35355339f * hallg[k] + in * sg[k] * .5f;
    hallpos = hallpos + 1 == HALL_LEN ? 0 : hallpos + 1;
    hallPL = hallL;
    hallPR = hallR;
    hallL = .5f * (hallz[0] - hallz[2] + hallz[4] + hallz[6]);
    hallR = .5f * (hallz[1] + hallz[3] - hallz[5] + hallz[7]);
}
/* the load readout (the SETUP page, for the device's first runs): with a clock set, each block's time in its three
 * parts, summed in ticks: the synth voices, the ensemble (with the keys' voices and the illusions), the effects */
volatile uint32_t morph_prof[8]; /* [6] the longest sequencer pass, [7] the longest ensemble block */
volatile uint32_t morph_prof_[1]; /* voices, ensemble, effects, blocks; the longest block, its rest (the steps) */
/* the second core (app.c sets these when it runs): the ensemble's block handed to it, done here when it cannot */
int (*morph_par_run)(void (*fn)(uint32_t), uint32_t arg);
int (*morph_par_wait)(void);
int (*morph_par_busy)(void);
int morph_pipe; /* 1: the ensemble a block behind, on the second core (the device: app_init) */
/* a block in four passes: the sequencer (its notes queued at their samples), the synth voices, the ensemble (on the
 * second core meanwhile, when there is one: it shares nothing the voices write), then the effects over both. The
 * ensemble hears what the sequencer did in the block from the block's start (at most 5.8 ms early) */
static float vbuf[2][5][256], ebuf[2][5][256]; /* the voices' and the ensemble's L, R, delay sends, reverb send: this
                                                 * block's, and (the pipeline) the last */
static int vcur, ecur;
static float (*eb)[256] = ebuf[0]; /* the ensemble's block writes here */

/* the pipeline (a second core, whole blocks): the ensemble's block N renders on the second core from the moment the
 * sequencer's pass of N is done, beside the synth voices, the effects and then the main loop; the render of N+1 takes
 * it back first (morph_sync), then mixes the synth voices' N and the ensemble's N into its output: the sound a block
 * later, the first core free while the ensemble renders. What the ensemble reads of the rest is taken as its block
 * begins (ens_held, ens_tension, ens_activity), what it writes is its own (ebuf, ens_sick) */
/* (ens_pending, ens_pframes, pipe_prev: at the top) */
/* the chip's arithmetic, measured (the load readout's bench, once): ticks of 1024 iterations each */
uint32_t morph_bench_r[9];
static volatile float bench_y = .9999f;
ENS_RAM void morph_bench(void)
{
    uint32_t (*const clk)(void) = morph_clock;
    if (!clk) return;
    float x = 1.0001f, a = 1.f, b = 2.f, c = 3.f, d = 4.f, y;
    int n = 1024;
    uint32_t t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = y; } morph_bench_r[0] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = x + y; } morph_bench_r[1] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = x * y; } morph_bench_r[2] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = y / x; } morph_bench_r[3] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = (float)(int)x + y; } morph_bench_r[4] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; a = a * y; b = b * y; c = c * y; d = d * y; } morph_bench_r[5] = clk() - t;
    static float st[64];
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; st[i & 63] = st[(i + 7) & 63] * y + x; } morph_bench_r[6] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = x < y ? x + y : x - y; } morph_bench_r[7] = clk() - t;
    t = clk(); for (int i = 0; i < n; i++) { y = bench_y; x = msin[i & 255] * y + x; } morph_bench_r[8] = clk() - t;
    bench_y = a + b + c + d + x + st[3];
    bench_y = .9999f;
}
volatile uint32_t morph_ewst[5]; /* the longest ensemble block: before, voices, after, voice-samples; its timbre */
ENS_RAM static void ens_block(uint32_t frames)
{
    uint32_t (*const clk)(void) = morph_clock;
    uint32_t t0 = clk ? clk() : 0, e0[4];
    for (int k = 0; k < 4; k++) e0[k] = morph_eprof[k];
    int q = 0;
    ens_step = ens_step0;
    for (int i = 0; i < (int)frames; i++) {
        for (; q < stqn && stq_at[q] <= i; q++) ens_step = stq_step[q];
        float L = 0, R = 0, sl = 0, sr_ = 0, rev = 0;
        convergence_render(&L, &R, &sl, &sr_, &rev);
        eb[0][i] = L, eb[1][i] = R, eb[2][i] = sl, eb[3][i] = sr_, eb[4][i] = rev;
    }
    ens_step = step;
    /* (its voices' states sane, decaying ones flushed: see morph_render's own check) */
    for (int k = 0; k < EN_N; k++) {
        CVoice *w = &cv[k];
        float m = absf(w->lo1) + absf(w->bp1) + absf(w->lo2) + absf(w->bp2) + absf(w->lp) + absf(w->t1) + absf(w->t2) +
                  absf(w->pitch) + absf(w->wander);
        if (!(m < 1e4f)) {
            uint32_t keep = w->rng;
            *w = (CVoice){0};
            w->rng = keep | 1;
            cv_key = -1;
            ens_sick = 1;
        } else if (absf(w->t1) + absf(w->t2) < 1e-20f)
            w->t1 = w->t2 = 0;
    }
    if (clk) {
        uint32_t d = clk() - t0;
        morph_prof[1] += d;
        morph_cost[1] = d;
        if (d > morph_prof[7]) {
            morph_prof[7] = d;
            for (int k = 0; k < 4; k++) morph_ewst[k] = morph_eprof[k] - e0[k];
            morph_ewst[4] = (uint32_t)cv_play;
        }
    }
}
/* the ensemble's pending block back (from the second core, or rendered here if it dropped it): before anything
 * touches the engine (the render's commands, a panic) */
void morph_sync(void)
{
    if (!ens_pending) return;
    if (morph_par_busy)
        while (morph_par_busy()) {
        }
    if (morph_par_wait() != 0) ENS_FAR(ens_block)((uint32_t)ens_pframes);
    ens_pending = 0;
}
/* ------------------------------------------------------------------------------------------ a layer's voice ---
 * A run of up to 16 samples of one voice (morph_render splits the block at the notes, so nothing starts inside one):
 * what moves slowly (the strike's decay, the filter, the level, the pan) is worked out at the run's two ends, a line
 * between; only the envelope, the phases and the oscillators run a sample at a time. */
#define VRUN 16
#define V_END .0002f /* a released voice ends here (-74 dB under its note, before its layer's level) */
typedef struct {
    float lfo0, lfo1, g0, g1, slow, attack, release; /* the layer over the run: its LFO, its level (mute, chop) */
    float m0, m1;                                    /* ... the level for the keys' voices (never muted) */
    float b0, b1;                                    /* ... its second LFO */
    float d0, d1;                                    /* ... its dry level (send_dry) */
    int off;                                         /* ... muted: its envelopes run on, nothing is synthesised */
} LRun;
ENS_INL static float sn1(float p) /* sn for a phase already in 0 .. 1 */
{
    float x = p * 256;
    int i = (int)x;
    return msin[i & 255] + (msin[(i + 1) & 255] - msin[i & 255]) * (x - i);
}
ENS_INL static float step1(float p) { return p >= 1 ? p - 1 : p; }
ENS_INL static float saw1(float p, float dt, float idt) /* saw, its division done once a run */
{
    float s = 2 * p - 1;
    if (p < dt) {
        float t = p * idt;
        s -= t + t - t * t - 1;
    } else if (p > 1 - dt) {
        float t = (p - 1) * idt;
        s -= t * t + t + t + 1;
    }
    return s;
}
static const float MACHINE_G[8] = {.46f, .27f, .26f, .20f, .34f, .42f, .21f, .42f}; /* (KICK .. HAT: as loud as the others) */
static void voice_run(int k, const LRun *c, int shed, int ph, int n, float (*vb)[256], int at)
{
    Voice *const w = &v[k];
    const int *const p = lp[w->layer];
    const int m = p[MACHINE] & 15, age0 = w->age + 1;
    const float inv_sr = 1.f / sr;
    float e[VRUN], z[VRUN];
    {   /* the envelope: held for the gate's samples, then let go (shed by the load governor: a 3 ms fade) */
        if (shed) w->gate = 0;
        const int on = w->gate < 0 ? n : w->gate > n ? n : w->gate > 0 ? w->gate - 1 : 0;
        const float down = (1 - c->release) * (shed ? .992f : 1);
        float env = w->env;
        int s = 0;
        for (; s < on; s++) e[s] = env += (w->vel - env) * c->attack;
        for (; s < n; s++) e[s] = env *= down;
        w->env = env;
        if (w->gate > 0) w->gate = w->gate > n ? w->gate - n : 0;
        w->age += n;
    }
    if (c->off && !w->manual) return;
    const int *const l2 = &fxp[FX_L2 + 4 * w->layer], ta = p[LFO_TARGET], tb = l2[3];
#define LFO_ON(t) ((ta == (t) ? lfo : 0) + (tb == (t) ? lfo2 : 0)) /* what the two LFOs move target t by, -1 .. 1 (each) */
    const float lfo2 = .5f * (c->b0 + c->b1), slow = c->slow, lfo = .5f * (c->lfo0 + c->lfo1), fall = (m == 5 || m == 9 ? 5.f : m == 1 ? 7.f : m == 13 ? 26.f : m == 15 ? 45.f : 12.f) * inv_sr;
    const float tr0 = 1 / (1 + age0 * fall), tr1 = 1 / (1 + (age0 + n) * fall), in = n == VRUN ? 1.f / VRUN : 1.f / n;
    const float dtr = (tr1 - tr0) * in;
    float idx = .12f + (cfg[COLOR] + p[INDEX]) * .006f + .2f * md_v[MD_BRI];
    idx += LFO_ON(0) * .3f;
    float inc = w->inc * (1 + slow * .0009f);
    if (fxmask & (1 << 8)) inc *= 1 + .012f * lfo;
    if (ta == 1 || tb == 1) inc *= cv_exp2(minf(lfo_semis(ta == 1 ? lfo : 0, p[LFO_DEPTH]) + lfo_semis(tb == 1 ? lfo2 : 0, l2[1]), 24) / 12);
    float ratio = p[RATIO] * (m == 4 ? 1.414f : 1.f);
    if (ta == 10 || tb == 10) ratio *= cv_exp2(LFO_ON(10));
    const float back_p = clampf(p[FEEDBACK] + 80 * LFO_ON(11), 0, 100), det = clampf(p[DETUNE] + 100 * LFO_ON(5), 0, 200);
    const float most = m == 4 ? .09f : .18f; /* (GLITCH plays it doubled: under 8 kHz, bright, not a spit) */
    if (inc * ratio > most) ratio = most / inc;
    idx = clampf(idx, .04f, 1.3f);
    const float iq = inc * ratio, ir = inc * (1 + det * .00033f), iu = inc * .5f * (1 - det * .00013f);
    const float dt = clampf(inc, .000001f, .48f), idt = m == 0 || m == 3 || m == 6 || m == 10 || m == 12 ? 1 / dt : 0;
    float P = w->p, Q = w->q, R = w->r, U = w->u, F = w->filter, tr = tr0;
    switch (m) {
    case 0: { /* warm bass: alias-reduced saw, sub, envelope-driven resonant two-pole filter. */
        const float base = .018f + cfg[COLOR] * .0017f + p[INDEX] * .00065f, open = .10f * w->accent;
        const float rate_k = 44100.f * inv_sr, res = back_p * .013f;
        float cut = clampf((base + tr0 * open + c->lfo0 * .025f) * rate_k, .012f, .40f);
        const float dcut = (clampf((base + tr1 * open + c->lfo1 * .025f) * rate_k, .012f, .40f) - cut) * in;
        float F2 = w->filter2;
        for (int s = 0; s < n; s++) {
            P = step1(P + inc), U = step1(U + iu);
            float osc = .65f * saw1(P, dt, idt) + .35f * sn1(U);
            F += cut * (osc - F - res * (F - F2));
            F2 += cut * (F - F2);
            cut += dcut;
            z[s] = soft(F2 * 2.7f) + .17f * sn1(P);
        }
        w->filter2 = F2;
        break;
    }
    case 1: { /* two parallel FM stacks: soft chord body and transient bell. */
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir);
            float mod = idx * (.11f + .27f * tr);
            float x = .62f * sn(P + mod * sn1(Q)) + .28f * sn(R + mod * .45f * sn(Q * 2 + .02f * slow)) + .10f * sn1(P);
            F += clampf(.065f + idx * .11f + tr * .17f, .03f, .42f) * (x - F);
            z[s] = F * 1.25f;
        }
        break;
    }
    case 2: { /* evolving three-operator FM pluck, dynamic index & controllable feedback. */
        const float back = back_p * .0009f, i8 = idx * .08f;
        float fb = w->fb;
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir);
            float mod = sn(Q + sn(R * 2) * i8 + fb * back);
            fb = sn(P + mod * idx * (.11f + .32f * tr)) + .19f * sn1(R);
            F += .22f * (fb - F);
            z[s] = .7f * F + .3f * fb;
        }
        w->fb = fb;
        break;
    }
    case 3: { /* detuned ensemble + sub and slow spectral movement. */
        const float mod = idx * (.12f + .09f * slow), cut = clampf(.035f + idx * .085f + slow * .017f, .015f, .22f);
        for (int s = 0; s < n; s++) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir), U = step1(U + iu);
            float x = .35f * sn1(P) + .27f * sn(R + slow * .035f) + .18f * sn1(U) + .20f * sn(P + sn1(Q) * mod) +
                      .16f * saw1(R, dt, idt);
            F += cut * (x - F);
            z[s] = F * 1.2f;
        }
        break;
    }
    case 4: {
        float up = age0 * inv_sr * 400; /* (its first 2.5 ms rising: a tick, not a click) */
        for (int s = 0; s < n; s++, tr += dtr, up += 400 * inv_sr) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir);
            z[s] = (.64f * sn(P + sn1(Q) * idx * .48f) * sn(Q * 2) + .36f * sn(P + sn(R * 3) * tr * .25f)) * minf(1, up);
        }
        break;
    }
    case 5:
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir);
            z[s] = .66f * sn1(P) + .23f * sn1(Q) * tr + .11f * sn(R * 3) * tr * tr;
        }
        break;
    case 6:
        for (int s = 0; s < n; s++) {
            P = step1(P + inc), Q = step1(Q + iq), R = step1(R + ir);
            F += .09f * (.48f * sn1(P) + .28f * sn(R + sn1(Q) * .12f) + .24f * saw1(P, dt, idt) - F);
            z[s] = F * 1.3f;
        }
        break;
    case 8: { /* KICK: a sine falling onto its note, driven; FEEDBACK how far it falls, INDEX the drive */
        const float far = 1.5f + back_p * .05f, d0 = 1 / (1 + age0 * 55 * inv_sr), d1 = 1 / (1 + (age0 + n) * 55 * inv_sr);
        float drop = inc * (1 + far * d0 * d0);
        const float dd = (inc * (1 + far * d1 * d1) - drop) * in, push = 1.1f + 1.6f * idx;
        for (int s = 0; s < n; s++, tr += dtr, drop += dd) {
            P = step1(P + minf(drop, .4f));
            z[s] = soft(sn1(P) * push) * tr * tr;
        }
        break;
    }
    case 9: { /* BELL: struck metal, partials in no simple ratio (RATIO: which metal), the high ones gone first */
        static const float M[4][3] = {{2.756f, 5.404f, 8.933f}, {2.f, 3.01f, 4.23f}, {1.52f, 3.46f, 6.31f}, {2.09f, 2.56f, 4.86f}};
        const float *q = M[(p[RATIO] - 1) & 3];
        const float a1 = inc * q[0] < .45f ? .55f * idx + .28f : 0, a2 = inc * q[1] < .45f ? .55f * idx + .12f : 0, a3 = inc * q[2] < .45f ? .5f * idx : 0;
        const float i1 = minf(inc * q[0], .49f), i2 = minf(inc * q[1], .49f), i3 = minf(inc * q[2], .49f);
        for (int s = 0; s < n; s++, tr += dtr) {
            const float t2 = tr * tr;
            P = step1(P + inc), Q = step1(Q + i1), R = step1(R + i2), U = step1(U + i3);
            z[s] = .46f * sn1(P) + a1 * sn1(Q) * tr + a2 * sn1(R) * t2 + a3 * sn1(U) * t2 * t2;
        }
        break;
    }
    case 10: { /* CHIP: a pulse wave, thin to square (FEEDBACK), its width breathing, a filter that opens with INDEX */
        const float wide = clampf(.5f - back_p * .0042f + .06f * slow, .06f, .94f), cut = clampf(.03f + .40f * idx * idx + .10f * idx * tr0, .02f, .9f);
        for (int s = 0; s < n; s++) {
            P = step1(P + inc);
            const float x = .5f * (saw1(P, dt, idt) - saw1(step1(P + wide), dt, idt));
            F += cut * (x - F);
            z[s] = F;
        }
        break;
    }
    case 11: { /* FLUTE: a soft tone in a breath of noise rung at its pitch (FEEDBACK: more breath), a vibrato that comes late */
        const float late = minf(1, age0 * inv_sr * 1.6f), vib = 1 + .0045f * late * sn(age0 * inv_sr * 5.1f);
        const float i1 = inc * vib, f = clampf(6.2831853f * i1, .002f, .9f), air = .22f + back_p * .012f, over = .10f + .50f * idx;
        float B = w->filter2;
        for (int s = 0; s < n; s++) {
            P = step1(P + i1);
            uint32_t h = (uint32_t)(ph + s) * 1664525u + (uint32_t)k * 1013904223u;
            h ^= h >> 13;
            const float x = (float)(h & 65535) / 32768.f - 1;
            F += f * B;
            B += f * (x - F - .09f * B);
            const float a = sn1(P);
            z[s] = (.55f * a + over * (2 * a * a - 1) * .5f + .3f * over * a * (4 * a * a - 3) + air * B) * (1 - .5f * tr0);
        }
        w->filter2 = B;
        break;
    }
    case 12: { /* VOX: a buzz through a mouth: two formants, RATIO the vowel it leans to, moving from one to the next */
        static const float A1[6] = {730, 570, 300, 440, 530, 270}, A2[6] = {1090, 840, 870, 1020, 1840, 2290};
        const float at = clampf((p[RATIO] - 1) * .7f + 1.3f * slow + 1.6f * (tr0 - .5f) * idx, 0, 4.999f);
        const int a = (int)at;
        const float b = at - a, w1 = 6.2831853f * inv_sr;
        const float f1 = clampf((A1[a] + (A1[a + 1] - A1[a]) * b) * w1, .005f, .9f), f2 = clampf((A2[a] + (A2[a + 1] - A2[a]) * b) * w1, .005f, .9f);
        float l1 = F, b1 = w->filter2, l2 = w->noise, b2 = w->fb;
        for (int s = 0; s < n; s++) {
            P = step1(P + inc), R = step1(R + ir);
            const float x = .5f * (saw1(P, dt, idt) + saw1(R, dt, idt));
            l1 += f1 * b1, b1 += f1 * (x - l1 - .14f * b1);
            l2 += f2 * b2, b2 += f2 * (x - l2 - .12f * b2);
            z[s] = .30f * b1 + (.12f + .16f * idx) * b2 + .10f * l1;
        }
        F = l1, w->filter2 = b1, w->noise = l2, w->fb = b2;
        break;
    }
    case 13: { /* SNARE: a short skin tone under a burst of soft noise (FEEDBACK: more of it), INDEX its brightness */
        const float air = .25f + back_p * .009f, cut = clampf(.10f + .30f * idx, .05f, .6f);
        float N = w->noise;
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + minf(inc * .5f * (1 + .6f * tr), .4f));
            uint32_t h = (uint32_t)(ph + s) * 1664525u + (uint32_t)k * 1013904223u;
            h ^= h >> 13;
            N += cut * ((float)(h & 65535) / 32768.f - 1 - N);
            F += .03f * (N - F);
            z[s] = (.8f * sn1(P) * tr + air * (N - F) * 1.6f) * tr;
        }
        w->noise = N;
        break;
    }
    case 14: { /* ORGAN: drawbars (INDEX pulls the upper ones), a turning speaker, a knock at the start (FEEDBACK) */
        const float spin = 1 + .0025f * sn(age0 * inv_sr * 5.7f), io = inc * spin, up = .55f * idx, knock = back_p * .006f;
        const float hi = 6 * inc < .45f ? 1 : 0;
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + io), U = step1(U + io * .5f);
            z[s] = .42f * sn1(U) + .55f * sn1(P) + .38f * sn(3 * P) + up * sn(2 * P) + hi * (.6f * up * sn(4 * P) + .35f * up * sn(6 * P)) + knock * tr * tr * sn(3 * P);
        }
        break;
    }
    case 15: { /* HAT: three tones out of tune with everything, ringed together, and soft noise; the low end taken off */
        const float base = clampf(.045f + inc * 1.7f, .05f, .16f), i1 = base, i2 = base * 1.47f, i3 = base * 1.83f, cut = clampf(.25f + .45f * idx, .1f, .8f);
        float N = w->noise;
        for (int s = 0; s < n; s++, tr += dtr) {
            P = step1(P + i1), Q = step1(Q + i2), R = step1(R + i3);
            uint32_t h = (uint32_t)(ph + s) * 1664525u + (uint32_t)k * 1013904223u;
            h ^= h >> 13;
            const float x = .55f * sn1(P) * sn1(Q) + .35f * sn1(R) + .35f * ((float)(h & 65535) / 32768.f - 1);
            N += cut * (x - N);
            F += .12f * (N - F);
            z[s] = (N - F) * tr;
        }
        w->noise = N;
        break;
    }
    default: {
        const float soften = .015f + idx * .065f;
        float N = w->noise;
        for (int s = 0; s < n; s++) {
            P = step1(P + inc);
            uint32_t h = (uint32_t)(ph + s) * 1664525u + (uint32_t)k * 1013904223u;
            h ^= h >> 13;
            N += ((float)(h & 65535) / 32768.f - 1 - N) * soften;
            F += .006f * (N - F);
            z[s] = (N - F) * 1.8f + sn1(P) * .12f;
        }
        w->noise = N;
        break;
    }
    }
    w->p = P, w->q = Q, w->r = R, w->u = U, w->filter = F;
    if (ta == 4 || tb == 4) { /* the LFOs' filter: open at the top of their swing, down by six octaves at the bottom */
        const float down = (ta == 4 ? p[LFO_DEPTH] * .01f - lfo : 0) + (tb == 4 ? l2[1] * .01f - lfo2 : 0);
        const float a = clampf(6.2831853f * 14000 * inv_sr * cv_exp2(-3 * down), .004f, 1);
        float x = w->filter3;
        for (int s = 0; s < n; s++) z[s] = x += a * (z[s] - x);
        w->filter3 = x;
    }
    if (ta == 8 || tb == 8) {
        const float d = .5f * ((ta == 8 ? p[LFO_DEPTH] * .01f + lfo : 0) + (tb == 8 ? l2[1] * .01f + lfo2 : 0));
        const float in_g = 1 + 6 * d, out_g = 1 / (1 + 1.6f * d);
        for (int s = 0; s < n; s++) z[s] = soft(z[s] * in_g) * out_g;
    }
    /* the level and the sides at the run's ends */
    float g0 = w->manual ? c->m0 : c->g0, g1 = w->manual ? c->m1 : c->g1;
    const float own = m == 0 ? .33f : m == 1 || m == 6 ? .13f : m == 3 ? .115f : m < 8 ? .20f : MACHINE_G[m - 8];
    g0 *= own, g1 *= own;
    if (!w->manual && (m == 1 || m == 2 || m == 4 || m == 5)) g0 *= .38f + .62f * tr0, g1 *= .38f + .62f * tr1;
    if (ta == 2) g0 *= 1 - .4f * c->lfo0, g1 *= 1 - .4f * c->lfo1;
    if (tb == 2) g0 *= 1 - .4f * c->b0, g1 *= 1 - .4f * c->b1;
    const float side = w->pan + (m == 3 ? slow * .13f : 0), sway = ta == 3 ? .3f : 0, sway2 = tb == 3 ? .6f : 0;
    const float pan0 = clampf(side + sway * c->lfo0 + sway2 * c->b0, -.9f, .9f), pan1 = clampf(side + sway * c->lfo1 + sway2 * c->b1, -.9f, .9f);
    float l = g0 * (1 - pan0), r = g0 * (1 + pan0);
    const float dl = (g1 * (1 - pan1) - l) * in, dr = (g1 * (1 + pan1) - r) * in;
    const float dly = clampf(p[DELAY] * .01f + LFO_ON(6), 0, 1), hall = clampf(p[REVERB] * .005f + .5f * LFO_ON(7), 0, .5f); /* (the hall: both sides' half) */
    float own_part = c->d0;
    const float d_own = (c->d1 - c->d0) * in;
    float *const vL = vb[0] + at, *const vR = vb[1] + at, *const sL = vb[2] + at, *const sR = vb[3] + at, *const rv = vb[4] + at;
    for (int s = 0; s < n; s++) {
        l += dl, r += dr;
        float x = z[s] * e[s], xl = x * l, xr = x * r;
        own_part += d_own;
        vL[s] += xl * own_part;
        vR[s] += xr * own_part;
        sL[s] += xl * dly;
        sR[s] += xr * dly;
        rv[s] += (xl + xr) * hall;
    }
}
#include "perf.inc"
#include "master.inc"
void morph_render(float *out, int frames)
{
    uint32_t (*const clk)(void) = morph_clock;
    uint32_t t0 = clk ? clk() : 0, tb = t0, pv = 0, pf = 0;
    if (frames > 256) frames = 256;
    morph_sync();
    macro_now();
    const int pipe = morph_pipe && morph_par_run && frames == 256;
    int esick = 0;
    if (pipe) esick = ens_sick, ens_sick = 0;
    if (!pipe) pipe_prev = 0;
    float (*const vb)[256] = vbuf[vcur];
    LRun lr[4] = {0};
    const float inv_sr = 1.f / sr;
    const int rat_period = sr * 15 / cfg[BPM] / ((fxmask & 1) ? 4 : 2);
    for (int l = 0; l < 4; l++) {
        int *p = lp[l];
        lr[l].attack = 1.f / (1 + sr * morph_attack_s(p[ATTACK]));
        lr[l].release = 1.f / (1 + sr * morph_release_s(p[RELEASE]));
    }
    /* 1. the sequencer, sample by sample: its voices' starts and releases queued */
    const int ph0 = phase;
    seq_defer = 1;
    vqn = stqn = 0;
    ens_step0 = step;
    for (int i = 0; i < frames; i++) {
        seq_at = i;
        if (clockage < sr) clockage++; /* (in every mode: PLAY asks whether a clock is running) */
        if (cfg[EXT] && clockage == sr / 2 && clockseen) {
            cfg[RUN] = 0;
            release();
            morph_capture(0, 0);
        }
        if (cfg[RUN] && !cfg[EXT]) {
            if (countdown <= 0) {
                advance();
                if (stqn < 8) stq_at[stqn] = (int16_t)i, stq_step[stqn++] = step;
                countdown += sr * 15.f / cfg[BPM] * (1 + (step % 2 ? -.003f : .003f) * cfg[SWING]);
            }
            countdown -= 1;
        }
        phase = (phase + 1) & 0x3fffffff;
        if (cfg[RUN] && (fxmask & 5) && ++ratcount >= rat_period) {
            ratcount = 0;
            int l = cfg[FOCUS];
            if (lp[l][GEN] != 9 && lastnote[l] > 0 && (cfg[MASK] & (1 << l)) && !(fxmask & (1 << 10)))
                note(lastnote[l], l, 65, sr / 20, 0);
        }
    }
    seq_defer = 0;
    if (clk) {
        uint32_t d = clk() - tb;
        if (d > morph_prof[6]) morph_prof[6] = d;
    }
    /* 2. the ensemble to the second core: what it reads of the rest, as its block begins */
    {
        int held = 0;
        for (int k = 0; k < 16; k++) held |= v[k].manual && v[k].gate;
        for (int k = 0; k < vqn; k++) held |= vq[k].kind == 0 && vq[k].manual;
        ens_held = held;
    }
    ens_tension = clampf(vis_tension + .8f * md_v[MD_TENS], -1, 1), ens_activity = vis_activity;
    eb = ebuf[pipe ? ecur : 0];
    int par = morph_par_run && morph_par_run(ens_block, (uint32_t)frames);
    if (pipe) {
        ens_pending = par;
        if (!par) ENS_FAR(ens_block)((uint32_t)frames);
        ens_pframes = frames;
    }
    /* 3. the synth voices: only those sounding, and those the queue starts */
    float lfo_d[4] = {0}, lfo_bd[4] = {0};
    const float lay_k = 1.f / (1 + sr * .004f), lfo_k = clampf(16.f / (sr * .0025f), 0, 1), off_k = 1 - 1.f / (sr * .003f);
    if (clk) t0 = clk();
    int act[16], na = 0, q = 0;
    for (int k = 0; k < 16; k++) {
        if (v[k].gate == 0 && v[k].env < V_END) v[k].env = 0; /* (no denormal tail) */
        else act[na++] = k;
    }
    for (int i = 0, n; i < frames; i += n) { /* (a run: to the next 16 samples, or the next note) */
        const int ph = (ph0 + i + 1) & 0x3fffffff;
        for (; q < vqn && vq[q].at <= i; q++) {
            if (vq[q].kind == 1) {
                for (int k = 0; k < 16; k++)
                    if (!v[k].manual) v[k].gate = 0;
                continue;
            }
            int k = voice_start(vq[q].n, vq[q].l, vq[q].vel, vq[q].dur, vq[q].manual), in = 0;
            for (int a = 0; a < na; a++) in |= act[a] == k;
            if (!in) act[na++] = k;
        }
        n = VRUN - i % VRUN;
        if (n > frames - i) n = frames - i;
        if (q < vqn && vq[q].at - i < n) n = vq[q].at - i;
        if (i % 16 == 0)
            for (int l = 0; l < 4; l++) {
                int *p = lp[l];
                lr[l].slow = sn((float)(ph % (sr * 64)) * inv_sr * .078125f + l * .217f);
                const int *const l2 = &fxp[FX_L2 + 4 * l];
                const float hz = morph_lfo_hz(p[LFO_RATE]);
                if (l2[1] && l2[3] == 9) /* (the second on the first's rate: up to three octaves either way) */
                    lfo_off[l] = lfo_turn(lfo_off[l] + hz * (cv_exp2(3 * lfo_b[l]) - 1) * 16 * inv_sr);
                float x = lfo_wave(p[LFO_SHAPE], (float)(ph % (sr * 64)) / sr * hz + lfo_off[l]);
                float hz2 = morph_lfo2_hz(l2[0]);
                if (p[LFO_TARGET] == 9) hz2 *= cv_exp2(3 * lfo_now[l]);
                lfo_bp[l] = lfo_turn(lfo_bp[l] + hz2 * 16 * inv_sr);
                lfo_bd[l] = (l2[1] || lfo_b[l] != 0) ? (lfo_wave(l2[2], lfo_bp[l]) * l2[1] * .01f - lfo_b[l]) * lfo_k * .0625f : 0;
                if (!l2[1] && absf(lfo_b[l]) < 1e-5f) lfo_b[l] = lfo_bd[l] = 0;
                /* (square and random step: over about 3 ms, a line between: no click) */
                lfo_d[l] = (x * p[LFO_DEPTH] * .01f - lfo_now[l]) * lfo_k * .0625f;
            }
        /* a layer on or off, its LEVEL: over 4 ms; the chop twice as fast */
        const float ease = n * lay_k * (1 - .5f * (n - 1) * lay_k), ch0 = chop;
        if (fxmask & (1 << 7) || chop < .999f)
            chop += (((fxmask & (1 << 7)) && (ph / (sr / 16)) % 2 ? .18f : 1.f) - chop) * minf(1, 2 * ease);
        for (int l = 0; l < 4; l++) {
            const int open = (cfg[MASK] >> l & 1) && !(fxmask & (1 << 10));
            lr[l].lfo0 = lfo_now[l], lr[l].lfo1 = lfo_now[l] += lfo_d[l] * n;
            lr[l].b0 = lfo_b[l], lr[l].b1 = lfo_b[l] += lfo_bd[l] * n;
            lr[l].m0 = lay_l[l] * ch0, lr[l].g0 = lr[l].m0 * lay_g[l];
            lay_g[l] += (open - lay_g[l]) * ease;
            lay_l[l] += (lp[l][LEVEL] * .01f - lay_l[l]) * ease;
            lr[l].m1 = lay_l[l] * chop, lr[l].g1 = lr[l].m1 * lay_g[l];
            lr[l].d0 = lay_dry[l];
            lr[l].d1 = lay_dry[l] += (send_dry(lp[l][DELAY] * .01f, lp[l][REVERB] * .01f) - lay_dry[l]) * ease;
            lr[l].off = !open && lay_g[l] < .001f;
        }
        for (int c = 0; c < 5; c++)
            for (int s = i; s < i + n; s++) vb[c][s] = 0;
        for (int a = 0; a < na; a++) {
            int k = act[a];
            if (v[k].gate == 0 && v[k].env < V_END) v[k].env = 0; /* (no denormal tail) */
            else voice_run(k, &lr[v[k].layer], k >= voice_cap, ph, n, vb, i);
        }
        if (declick) { /* the step from the last sample to this one, taken out and let go */
            offL = lastL - vb[0][i], offR = lastR - vb[1][i];
            declick = 0;
        }
        for (int s = i; s < i + n && (offL != 0 || offR != 0); s++) {
            vb[0][s] += offL, vb[1][s] += offR;
            offL *= off_k, offR *= off_k;
            if (absf(offL) + absf(offR) < 1e-6f) offL = offR = 0;
        }
        lastL = vb[0][i + n - 1], lastR = vb[1][i + n - 1];
    }
    for (; q < vqn; q++) /* (none left: each lands within the block) */
        if (vq[q].kind == 0) voice_start(vq[q].n, vq[q].l, vq[q].vel, vq[q].dur, vq[q].manual);
    if (clk) pv = clk() - t0;
    /* the ensemble back from the second core (or here, if it did not take it) */
    if (!pipe && (!par || morph_par_wait() != 0)) ENS_FAR(ens_block)((uint32_t)frames);
    if (!pipe) esick = ens_sick, ens_sick = 0;
    /* 4. the effects over both: this block's, or (the pipeline) the last block's synth voices and ensemble */
    /* what the effects play by: this block's, or (the pipeline) the last block's settings, as they were then */
    int fxnow[7] = {cfg[SPACE], fxp[DLY_FDBK], fxmask, cfg[BPM], fxp[DLY_TIME], cfg[VOL], fxp[HALL_MIX]};
    const int *const fxs = pipe && pipe_prev ? fxprev : fxnow;
    int wvnow[8];
    waves_read(wvnow);
    wv_in = pipe && pipe_prev ? wvprev : wvnow;
    const float(*const fv)[256] = pipe ? (const float(*)[256])vbuf[vcur ^ 1] : (const float(*)[256])vb;
    const float(*const fe)[256] = pipe ? (const float(*)[256])ebuf[ecur ^ 1] : (const float(*)[256])ebuf[0];
    /* (the pipeline's first block: nothing behind it yet, silence, the effects' own time not moved on) */
    const int fxn = pipe && !pipe_prev ? 0 : frames;
    for (int i = fxn; i < frames; i++) out[2 * i] = out[2 * i + 1] = 0;
    if (clk) t0 = clk();
    float loud = 0;
    const int waves = wv_in[1] > 0 || wv.g > 0;
    perf_begin(fxn);
    const int master = fxn > 0 && ma_begin();
    for (int i = 0; i < fxn; i++) {
        float L = fv[0][i] + fe[0][i], R = fv[1][i] + fe[1][i], sendL = fv[2][i] + fe[2][i], sendR = fv[3][i] + fe[3][i],
              rev = fv[4][i] + fe[4][i];
        /* Clock-synced stereo delay with independent 3/16 and 1/4 taps, cross feedback,
         * low-pass damping and two Schroeder-style allpass stages. */
        if (waves) {
            if ((i & 31) == 0) waves_run(fxn - i < 32 ? fxn - i : 32);
            rev += wvb[2][i & 31];
        }
        float space = fxs[0] * .01f, feedback = fxs[1] * .0088f;
        if (fxs[2] & (1 << 9)) {
            space = .95f;
            feedback = .76f;
        }
        const float wash = pfx.g[PF_WASH];
        if (wash > 0) sendL += .4f * wash * L, sendR += .4f * wash * R, rev += .4f * wash * (L + R), space += (1 - space) * wash, feedback += (.8f - feedback) * wash;
        fxaccL += sendL;
        fxaccR += sendR;
        fxrev += rev;
        if (++fxphase == 4) {
            fxphase = 0;
            float quarter = sr * 15.f / fxs[3];
            static const float div[5] = {.5f, .75f, 1.f, 1.5f, 2.f};
            float dt = div[bound(fxs[4], 0, 4)];
            float targetL = clampf(quarter * .75f * dt, 40, 8190), targetR = clampf(quarter * dt, 40, 8190);
            if (delayTapL < 1) {
                delayTapL = targetL;
                delayTapR = targetR;
            }
            delayTapL += (targetL - delayTapL) * .002f;
            delayTapR += (targetR - delayTapR) * .002f;
            float dl = tap(delayL, dp, delayTapL), dr = tap(delayR, dp, delayTapR);
            dampL += .55f * (dl - dampL); /* (repeats bright enough to be heard as repeats) */
            dampR += .50f * (dr - dampR);
            delayL[dp] = pcm(fxaccL * .25f + dampR * feedback);
            delayR[dp] = pcm(fxaccR * .25f + dampL * feedback);
            dp = (dp + 1) & 8191;
            prevWetL = wetL;
            prevWetR = wetR;
            wetL = dampL * (.4f + .9f * space);
            wetR = dampR * (.4f + .9f * space);
            fxaccL = fxaccR = fxrev = 0;
        }
        hallacc += rev + (dampL + dampR) * .10f;
        if (++hallphase == 2) {
            hallphase = 0;
            hall_tick(hallacc * .5f, space, (fxs[2] & (1 << 9)) != 0);
            hallacc = 0;
        }
        float blend = fxphase * .25f;
        duck += (1 - duck) * .0004f;
        volume += (fxs[5] * .01f - volume) * .003f;
        float hb = hallphase * .5f, hallmix = fxs[6] * (.003f + .00016f * fxs[6]) * (.45f + .55f * space);
        if (wash > 0) hallmix += (maxf(hallmix, 1.f) - hallmix) * wash;
        const float hm = fxs[6] * .01f, near = fx_near += (1 - .55f * hm * hm * hm - fx_near) * .002f; /* (over 10 ms: a scene, a knob: no step) */
        fx_hallmix += (hallmix - fx_hallmix) * .002f;
        if (waves) {
            L += wvb[0][i & 31], R += wvb[1][i & 31];
        }
        if (wash > 0) L *= 1 - wash, R *= 1 - wash; /* (the hall takes its place: below) */
        L = (L * duck * near + (prevWetL + (wetL - prevWetL) * blend) + (hallPL + (hallL - hallPL) * hb) * fx_hallmix) *
            volume;
        R = (R * duck * near + (prevWetR + (wetR - prevWetR) * blend) + (hallPR + (hallR - hallPR) * hb) * fx_hallmix) *
            volume;
        if (pfx.live) perf_tick(&L, &R);
        if (master) ma_tick(&L, &R, volume);
        /* the DC blocker, and the last limiter */
        float hl = L - prevL + .995f * dcL, hr = R - prevR + .995f * dcR;
        prevL = L;
        prevR = R;
        dcL = hl;
        dcR = hr;
        out[2 * i] = last_soft(hl * 2.15f, ma.on);
        out[2 * i + 1] = last_soft(hr * 2.15f, ma.on);
        loud += absf(out[2 * i]) + absf(out[2 * i + 1]);
    }
    if (clk) {
        pf = clk() - t0;
        morph_prof[0] += pv, morph_prof[2] += pf, morph_prof[3]++;
        morph_cost[0] = pv;
        uint32_t all = clk() - tb;
        if (all > morph_prof[4]) morph_prof[4] = all, morph_prof[5] = all - pv - pf;
    }
    /* what the visual worlds hear */
    float lev = clampf(loud / (frames + 1) * 4.f, 0, 1);
    {   /* onsets only: nothing on the screen follows a note's release (a held note's loudness against its average
         * lit the picture while held and dropped it at the release: it read as a jump back) */
        float dt = frames / (float)sr;
        vis_kick *= 1 - clampf(dt / .25f, 0, 1);
        vis_chordkick *= 1 - clampf(dt / .6f, 0, 1);
        if (cfg[CHORD] != vis_lastchord) {
            if (vis_lastchord >= 0) {
                vis_chordkick = vis_react;
                vis_palgo += .12f;
            }
            vis_lastchord = cfg[CHORD];
        }
        vis_nudge *= 1 - clampf(dt / 1.2f, 0, 1); /* each flick eases back */
        vis_manualage = minf(vis_manualage + dt, 99);
        for (int i = 0; i < 5; i++) vis_leadage[i] = minf(vis_leadage[i] + dt, 99);
        vis_zoomhold += dt;
        for (int k = 0; k < 4; k++) vis_bend[k] *= 1 - clampf(dt / 5.f, 0, 1);
        /* the speed holds while notes come (keys held or let go: the same); ~3 s without one, it eases to a stop */
        if (vis_zoomhold > 3.f) vis_zoomto *= 1 - clampf(dt / 2.5f, 0, 1);
        vis_zoomto *= 1 - clampf(dt / 8.f, 0, 1); /* and leaks a little: the speed follows the recent melody */
        vis_zoomv += (vis_zoomto - vis_zoomv) * clampf(dt / .25f, 0, 1);
        vis_zoompos += vis_zoomv * dt;
        if (vis_zoompos >= 100) vis_zoompos -= 100;
        if (vis_zoompos < 0) vis_zoompos += 100;
        vis_nudge = clampf(vis_nudge, -1.5f, 1.5f);
    }
    vis_level += (lev - vis_level) * (lev > vis_level ? .35f : .08f);
    vis_hit *= 1 - clampf(frames / (sr * .22f), 0, 1);
    vis_bass *= 1 - clampf(frames / (sr * .30f), 0, 1);
    vis_bloom *= 1 - clampf(frames / (sr * 1.6f), 0, 1);
    if (cv_cohere > .85f && vis_prevcohere <= .85f) vis_bloom = vis_react;
    vis_prevcohere = cv_cohere;
    {   /* how the music moves; the visuals' clock runs with it */
        float dt = frames / (float)sr;
        float moved = 0, stray = 0, w = 0;
        for (int j = 0; j < EN_N && j < 8; j++) {
            float a = cv[j].env * cv_gain;
            moved += a * absf(cv[j].pitch - vis_prevpitch[j]);
            stray += a * clampf(cv[j].pitch - cv[j].target, -6, 6);
            w += a;
            vis_prevpitch[j] = cv[j].pitch;
        }
        float drift = w > .05f ? clampf(moved / w / dt, 0, 24) : 0; /* semitones a second */
        float rate = vis_notes / dt;
        vis_notes = 0;
        /* fast to rise, slow to settle: a burst of drift moves things at once, calm comes back gently */
        vis_drift += (drift - vis_drift) * clampf(dt / (drift > vis_drift ? .35f : 1.8f), 0, 1);
        vis_rate += (rate - vis_rate) * clampf(dt / 1.2f, 0, 1);
        vis_stray += ((w > .05f ? stray / w : 0) - vis_stray) * clampf(dt / .15f, 0, 1);
        /* the voices' drift above all (its usual range, ~0.3 .. 1.5 semitones a second, spread by a power 1.5), then
         * the notes' density and hits; loudness not at all (it is much the same all the time) */
        float d = clampf(vis_drift / 1.1f, 0, 2.2f);
        float m = .8f * d * (.35f + .65f * d - .12f * d * d) + .12f * clampf(vis_rate / 10, 0, 1) + .1f * vis_hit + .1f * vis_bloom;
        vis_motion += (m - vis_motion) * clampf(dt / (m > vis_motion ? .25f : 1.5f), 0, 1);
        vis_clock += dt * vis_speed * (.25f + 1.3f * vis_motion);
        /* the dives' steering. Busy: the notes' rate and the music's motion, over ~1.5 s. Tense: the ensemble's voices
         * apart from their chord (its coherence low) and the recent notes' dissonance (seconds, tritones over thirds,
         * fourths, fifths); without the ensemble, the dissonance alone */
        vis_ensw = w;
        vis_keyage = minf(vis_keyage + dt, 99);
        float pw = 0, pd = 0;
        for (int a = 0; a < 12; a++) {
            vis_pcw[a] *= 1 - clampf(dt / 2.f, 0, 1);
            for (int b = a + 1; b < 12; b++) {
                static const float D[7] = {0, 1, .6f, .1f, 0, 0, .8f}; /* by interval class */
                int ic = b - a > 6 ? 12 - (b - a) : b - a;
                float ww = vis_pcw[a] * vis_pcw[b];
                pw += ww;
                pd += ww * D[ic];
            }
        }
        float harm = pw > 1e-4f ? clampf((pd / pw - .2f) * 3, -1, 1) : 0;
        float ens = clampf((.5f - cv_cohere) * 2.4f, -1, 1);
        float ten = w > .05f ? .7f * ens + .3f * harm : harm;
        vis_tension += (ten - vis_tension) * clampf(dt / .5f, 0, 1);
        float act = clampf(.65f * clampf(vis_rate / 16, 0, 1) + .35f * clampf(vis_motion, 0, 1), 0, 1);
        vis_activity += (act - vis_activity) * clampf(dt / 1.5f, 0, 1);
        /* (a millisecond at a time, the rest kept: exact over any span, and no picture's step longer than the next's: in
         * steps of 20 ms, 20 pictures a second moved by 40 and 60 in turn) */
        vis_samples += (uint32_t)frames * 1000u;
        {
            const uint32_t whole = vis_samples / (uint32_t)sr;
            vis_samples -= whole * (uint32_t)sr;
            vis_msacc += (float)whole * vis_speed; /* (the pictures' real time, at the VISUALS page's SPEED) */
            int n = (int)vis_msacc;
            vis_ms += (uint32_t)n;
            vis_msacc -= (float)n;
        }
        if (vis_clock > 7200) vis_clock -= 7200;
        {
            const float go = vis_palgo * minf(1, dt * 9);
            vis_palgo -= go;
            vis_pal += go + dt * (.006f + .06f * vis_bloom + .025f * vis_hit);
        }
        vis_pal -= (float)(int)vis_pal;
    }
    /* decaying states never reach the denormal range (slow on some FPUs): flushed once a block. A state that is not
     * a finite, sane number (NaN fails every comparison) would hold the sound silent or loud for good: it is reset,
     * the effect lines with it, and the block's output is replaced by silence */
    float *tiny[] = {&dcL,    &dcR,      &prevL,    &prevR,    &dampL,    &dampR,    &dampRev,  &wetL,
                     &wetR,   &prevWetL, &prevWetR, &volume,   &duck,     &hallL,    &hallR,    &hallz[0],
                     &hallz[1], &hallz[2], &hallz[3], &hallz[4], &hallz[5], &hallz[6], &hallz[7]};
    int sick = 0;
    for (unsigned j = 0; j < sizeof tiny / sizeof *tiny; j++) {
        if (!(absf(*tiny[j]) < 1e4f)) {
            *tiny[j] = 0;
            sick = 1;
        } else if (absf(*tiny[j]) < 1e-20f) {
            *tiny[j] = 0;
        }
    }
    for (int k = 0; k < 16; k++) {
        Voice *w = &v[k];
        if (!(absf(w->filter) + absf(w->filter2) + absf(w->filter3) + absf(w->fb) + absf(w->env) < 1e4f)) {
            w->env = w->gate = 0;
            sick = 1;
        }
        if (w->env == 0) w->filter = w->filter2 = w->filter3 = w->noise = w->fb = 0;
    }
    if (esick) sick = 1; /* (the ensemble's block heard here) */
    if (sick) {
        pfx.lp[0][0] = 1e9f; /* (the effects over the mix start clean: perf_begin) */
        ma_reset();
        fxclear();
        stat_sick++;
        for (int i = 0; i < frames * 2; i++) out[i] = 0;
    }
    if (pipe) { /* (the ensemble's block renders on: the render of the next takes it back, morph_sync) */
        fxprev[0] = cfg[SPACE], fxprev[1] = fxp[DLY_FDBK], fxprev[2] = fxmask, fxprev[3] = cfg[BPM];
        waves_read(wvprev);
        fxprev[4] = fxp[DLY_TIME], fxprev[5] = cfg[VOL], fxprev[6] = fxp[HALL_MIX];
        vcur ^= 1, ecur ^= 1;
        pipe_prev = 1;
    }
}
float *morph_audio(void)
{
    return outbuf;
}
void morph_block(int frames)
{
    if (frames > 0 && frames <= 256) morph_render(outbuf, frames);
}
#include "graphics.inc"
#include "blocks.inc"
#include "spaces.inc"
#include "direct.inc"
int morph_scene_get(int s, int field)
{
    if (s < 0 || s >= NSCENES || field < 0 || field >= 32 + 4 * LPARAMS + 128 + FXP_N) return 0;
    Scene *p = &scenes[s];
    if (field < 32) return p->global[field];
    field -= 32;
    if (field < 4 * LPARAMS) return p->layer[field / LPARAMS][field % LPARAMS];
    field -= 4 * LPARAMS;
    if (field < 128) return pat_get(p, field / 32, field % 32);
    return p->fx[field - 128];
}
void morph_scene_set(int s, int field, int value)
{
    if (s < 0 || s >= NSCENES || field < 0 || field >= 32 + 4 * LPARAMS + 128 + FXP_N) return;
    Scene *p = &scenes[s];
    if (field >= 32 + 4 * LPARAMS + 128) {
        int i = field - (32 + 4 * LPARAMS + 128);
        p->fx[i] = (uint8_t)bound(value, 0, fx_hi(i));
        return;
    }
    if (field < 32) {
        int hi = 100, lo = 0;
        switch (field) {
        case NOTE_A: hi = 101; break;
        case BPM:
            lo = 40;
            hi = 240;
            break;
        case STEP: hi = COMP_N - 1; break;
        case FX: hi = 1; break;
        case ROOT: hi = 11; break;
        case MASK: hi = 15; break;
        case SEED: hi = 65535; break;
        case FOCUS: hi = 3; break;
        case FREEZE: hi = 1; break;
        case SCALE: hi = NSCALES - 1; break;
        case CHORD: hi = 6; break;
        default: break;
        }
        p->global[field] = (uint16_t)bound(value, lo, hi);
    } else if (field < 32 + 4 * LPARAMS) {
        field -= 32;
        int i = field % LPARAMS, lo = 0, hi = 100;
        switch (i) {
        case MACHINE: hi = 15; break;
        case GEN: hi = 10; break; /* (10: MOTIF) */
        case MODE: hi = 3; break;
        case LENGTH:
            lo = 1;
            hi = 32;
            break;
        case HITS: hi = 32; break;
        case ROTATE: hi = 31; break;
        case RANGE:
            lo = 1;
            hi = 4;
            break;
        case RATIO:
            lo = 1;
            hi = 8;
            break;
        case LFO_SHAPE: hi = 3; break;
        case LFO_TARGET: hi = LFO_TARGETS - 1; break;
        case DETUNE: hi = 200; break;
        case LOCK: hi = 1; break;
        case OCTAVE: hi = 4; break;
        case ATTACK:
        case RELEASE:
        case LFO_RATE:
        case GATE: hi = 250; break;
        }
        p->layer[field / LPARAMS][i] = bound(value, lo, hi);
    } else {
        field -= 4 * LPARAMS + 32;
        pat_put(p, field / 32, field % 32, bound(value, 0, 6));
    }
    p->valid = 1;
}
/* the worlds' buffer, for the power-on picture before morph_init (app.c app_splash, which leaves it zeroed) */
uint16_t *morph_scratch(uint32_t *bytes)
{
    *bytes = sizeof pool;
    return (uint16_t *)&pool;
}
