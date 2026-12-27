/* THE ENSEMBLE: up to eight drifting voices that come together on the chord and fall apart again.
 *
 * Each voice is three oscillators (a centre and two unison partners whose spread widens as the voices scatter)
 * through one of sixteen timbres. Its pitch is continuous (MIDI float): a HOME, the chord tone it was given by voice
 * leading, plus, while the ensemble scatters, a WANDER: a microtonal offset on the tuning's grid, or an excursion to a
 * neighbouring scale tone, chosen afresh every one to three beats and glided to at the voice's own speed. The
 * voices move at different speeds, so between the chords they pass through harmonies of their own: clusters, quarter
 * tones, the harmonic series' 7th and 11th, a neighbour chord, before they meet again on the next chord, in just
 * intonation, and swell together.
 *
 * The cycle (COHERENCE) runs over LENGTH bars: scattered, arriving, held (GATE), departing. Chords come from the
 * harmony (harmony.inc); a chord change while the voices scatter is a voice-led move that each voice makes at its own
 * speed. No heap, no samples, no libm: table sines, polyBLEP saws, Chamberlin state-variable filters.
 *
 * The ensemble layer's parameters (a layer whose GEN is 9 and MODE 1; the first such layer plays):
 *   MACHINE  timbre: 0 CHOIR 1 GLASS 2 ORGAN 3 BOWED 4 VAPOR 5 SHIMMER 6 REED 7 ABYSS 8 GRAIN 9 STRING 10 TUBE
 *            11 TABLE 12 PARTIALS 13 XENAKIS 14 FOLD 15 FM6 (the last eight also use the scene's DENSITY, TENSION,
 *            SPREAD: fxp FX_T1..T3)
 *   LENGTH   bars per cycle          HITS     voices (2..8, the governor may hold fewer)
 *   GATE     how long they hold      LFO_RATE how fast they wander       LFO_DEPTH how far (up to ~4.5 semitones)
 *   PROB     % of wanders that are excursions to other scale tones (the rest are microtonal)
 *   ROTATE   how far an excursion reaches (scale steps, 1..3)
 *   RANGE    tuning: 1 JUST (free) 2 QUARTER tones 3 SIXTH tones 4 HARMONIC series
 *   RATIO    voicing span (2 .. 5 octaves)   FEEDBACK unison width   DETUNE glide time   INDEX brightness
 *   MUTATION grain (noise bursts while scattered)   ATTACK / RELEASE the voices' breathing
 *   LEVEL PAN DELAY REVERB as any layer */
#define EN_N 8
typedef struct {
    float p, q, r, s;       /* oscillator phases: centre, two unison partners, modulator / sub */
    float inc, pitch, target, wander, wtarget, speed, sway;
    float env, amp, pan, panv;
    float lo1, bp1, lo2, bp2, lp;  /* filter states */
    float f1, f2, fmix, part[3];   /* control-rate: formant coefficients, organ partials */
    float burst;
    float tg, tr, th, t1, t2;      /* the tone filter (TPT state variable): coefficients, states */
    float il, ir;                  /* ... a voice's share of each side through them, to the next control tick */
    float turn, sway_pan;          /* illusions: whose turn it is to lead (DEUTSCH), DOPPLER's side */
    float side, ear, dist, dop, dg, dk, dz, orbit; /* illusions: DEUTSCH's rank and ear; DOPPLER's distance, pitch,
                                                    * level, air */
    struct {
        float ph, inc, wp, wi;     /* GRAIN: a grain's phase and pitch, its window's place and pace */
    } gr[5];
    float gnext, sy[2], pluck;     /* GRAIN: the next grain; STRING: the loop filters, a pluck's strength */
    float sd[2], sg[2], sb, se;    /* STRING, TUBE (control rate): delays, losses, the filter's pole, the excitation */
    float fold;                    /* STRING, TUBE: the octaves up a line plays a low voice (from its home) */
    float tpos;                    /* TABLE: where the scan is */
    float pc[16], ps[16], pi[16], pa[16], pn; /* PARTIALS: each sine's phasor, its turn a sample, its level; over all */
    int np;                        /* PARTIALS: how many sound (under the Nyquist) */
    float xa[14], xd[14], xe[14], xs[14], xl; /* XENAKIS: each breakpoint's level and length; where each segment
                                               * ends, its slope; the last phase */
    int xn, xk;                       /* XENAKIS: how many breakpoints, the one the phase is past */
    float o3, fb;                     /* FM6: the top operator's phase, its last output (its own feedback) */
    int sw, plucks;                /* STRING: where the strings are written, a pluck's samples left */
    int quiet;                     /* faded right out (shed, or not yet in): cleared when it is let in */
    int deg, wait;
    uint32_t rng;
    int kgate, knote, kstage;      /* a key voice (cv[EN_N ..]): held, its note, 1 attack 2 decay / sustain */
    int kpulse;                    /* ... struck by the pulse (ARP): its attack and decay the pulse's */
    float kainc, kdec;             /* ... those, a sample */
    float kenv, kvel;              /* ... its ADSR's level, its velocity (0 .. 1) */
    uint32_t korder;               /* ... when it was struck (the oldest taken first) */
    int ktim;                      /* ... its timbre + 1 (0: the ensemble's) */
    int kfab;                      /* ... struck by the fabric (LEAD SOUND): the pulse's sends, never held */
    float klast, kstep;            /* ... its last sample; what a change of timbre would jump, let go over 3 ms */
} CVoice;
/* the keys' voices: KEY_N beside the ensemble's, the same timbre code, their own envelope (the keys' ADSR) */
#define KEY_N 4
static CVoice cv[EN_N + KEY_N];
/* STRING's (and TUBE's) delay lines: two a voice, long enough for MIDI 26 (lower notes sound an octave up); the key
 * voices' shorter (MIDI 41: lower an octave up), RAM kept */
#define STR_N 1216
#define KSTR_N 512
static int16_t cv_line[EN_N][2][STR_N];
static int16_t cv_kline[KEY_N][2][KSTR_N];
ENS_INL static int16_t *cv_ln(int j, int k) { return j < EN_N ? cv_line[j][k] : cv_kline[j - EN_N][k]; }
ENS_INL static int cv_lnn(int j) { return j < EN_N ? STR_N : KSTR_N; }
static int cv_key_timbre = -1; /* the timbre the key voices last played (the tests' look inside) */
/* LEAD SOUND: the pulse and the phrases each on a key voice of their own, one note after another (unless a hand holds it) */
#define KV_LEAD 1
#define KV_PULSE 3
static int cv_arp;             /* ARP: held keys feed the pulse (they do not pull the voices together) */
static int arp_note[8], arp_n; /* ... the keys held under ARP, in the order pressed */
static int arp_six;            /* ... the transport stopped: its own sixteenths (the countdown, then the count) */
static float arp_count;
static uint32_t cv_korder;
static int cv_keys_on; /* a key voice may sound (set as one wakes; cleared at control rate when all are quiet) */
/* the last notes heard in the fabric (keys, the pulse's strikes), newest first: what the phrases answer */
static int heard[4], heard_n;
ENS_INL static void heard_push(int n)
{
    for (int i = 3; i > 0; i--) heard[i] = heard[i - 1];
    heard[0] = n;
    if (heard_n < 4) heard_n++;
}
static float cv_kbase, cv_ka, cv_kd = 1, cv_kr = 1, cv_ks; /* the keys' level and envelope steps (control rate) */
/* the pulse: a figure of the notes the ensemble holds, struck on its own voices (their articulation art[]) */
static struct {
    int idx, rank;                 /* the figure's step in its period, the note last struck (its rank, low to high) */
    int atk[EN_N];                 /* the voice's strike rising (3 ms) */
    float art[EN_N], pk[EN_N];     /* its articulation (0 .. 1), how hard it was struck */
    float ainc[EN_N], adec[EN_N];  /* ... the attack's step, the decay's factor a sample */
    float bend[EN_N], bendv[EN_N]; /* a stray: the scale step it bends to, gliding there and back */
    float bdec[EN_N];              /* ... its fall back, a control tick */
} pul;
static float pul_force = -9; /* (the tests: the tension forced, -1 .. 1; else the music's own, vis_tension as its block began: ens_tension) */
/* the phrases: now and then one voice sings a few notes out of the drift, answering the last heard, and sinks back */
static struct {
    int voice, last;        /* the voice singing (-1: none), the one last sung (gliding back) */
    int n, i, wait;         /* its notes, the one now, sixteenths to the next */
    float notes[7], cur;    /* the notes (as the voices' targets), the one sung now */
    uint8_t lens[7];        /* each note's length, sixteenths */
    float lift[EN_N];       /* how far each voice stands out (0 .. 1): its own, so one still sinking back when
                             * the next phrase starts keeps sinking */
    uint32_t rng;
} phr = {-1, -1, 0, 0, 0, {0}, 0, {0}, {0}, 1};
/* the scene's motif: the phrases' melody. Its steps (scale steps) and rhythm, made from the scene's SEED, developed
 * through the form, four bars a part: the statement, its sequence (a step higher), the question (climbing), the
 * answer (falling home); EVOLVE redraws a step of it now and then (every 16 bars, EVOLVE's chance) */
static struct {
    int8_t step[6], home[6]; /* (home: as first made, the scene's own theme: MEMORY and the director bring it back) */
    uint8_t len[7];
    int valid, seed, epoch;
    uint32_t rng;
} mot;
/* the second voice (LINES: SECOND, how often a phrase has one): another voice of the drift sings with it, by turns
 *   the bell: a tone of the chord under each of the melody's notes, struck with it (Paert's tintinnabuli);
 *   the canon: the same melody an octave under, starting two notes later */
static struct {
    int voice, n, i, wait, on; /* (voice -1: none; on: its first note has come) */
    float notes[7], cur, lift[EN_N];
    uint8_t lens[7];
} sec = {-1, 0, 0, 0, 0, {0}, 0, {0}, {0}};
static int phr_lead;       /* LEAD SOUND sings the phrase now: the voice it would have been stays in the drift */
static int phr_rest;       /* SILENCE: the phrase's note now is a rest */
static float phr_hush;     /* ... its voice drawn back (0 .. 1) */
static int sec_logn, vary_log[4]; /* (the tests: second voices sung, the phrases varied, by kind) */
static float phr_force = -9; /* (the tests: the activity forced, 0 .. 1; else vis_activity) */
/* the stars (with the phrases: none at OFTEN 0): at a chord change, now and then (the scene's share, scene_stars), a voice of the drift soars to a high
 * tone of the new chord (root, third, fifth, ninth: an octave or more over it), holds it three beats, sinks back */
static struct {
    int voice, wait, chord, root;
    float cur, lift[EN_N];
} star = {-1, 0, -1, -1, 0, {0}};
static int star_force = -1; /* (the tests: the share forced, 0 .. 100; else the scene's) */
#ifdef PUL_LOG
#define STAR_LOGN 128
static struct star_entry {
    float from, pitch;
    int root, chord;
} star_log[STAR_LOGN];
static int star_logn;
#define PHR_LOGN 128
static struct phr_entry {
    long t;
    int voice, n, h[3], hn, root, chord;
    float notes[7]; /* (as heard: with the OCTAVE) */
    uint8_t lens[7];
} phr_log[PHR_LOGN];
static int phr_logn;
static float phr_dev_dbg, phr_lift_dbg;
#endif
#ifdef PUL_LOG /* (the tests: every strike) */
#define PUL_LOGN 512
static struct pul_entry {
    long t;
    int j, rank, m, idx, stray, nv;
    float pitch, peak, vp[EN_N];
} pul_log[PUL_LOGN];
static int pul_logn;
static long pul_t;
#endif
static int cv_play = -1;     /* the timbre sounding (a change fades it out, the new one in: no click) */
static float cv_tab[8][257]; /* TABLE's eight single-cycle shapes (built once, band-limited: 16 harmonics) */
static int cv_tab_built;
static float cv_tfade = 1;
static int cv_layer = -1, cv_override, cv_step = -2, cv_key = -1, cv_assigned;
static uint32_t cv_tick;
/* the ensemble's two LFOs (ens_lfo) */
static struct {
    float ph[2], now[2];
    float m[LFO_TARGETS]; /* what moves each target, -1 .. 1 */
    float up[LFO_TARGETS]; /* ... the same from 0 up to the depth */
    float semis, deep;     /* the pitch, and the lowest it goes */
    float ga, gt, pa;      /* the level and the side, a sample at a time (gt: the level's end) */
    float gd, pd;
    int on;
} el;
static float cv_isr = 1.f / 44100;        /* 1 / sr */
static uint32_t cv_out;                   /* ... the ensemble's voices stepped aside for the keys (a bit each) */
static int cv_back;                       /* ... control ticks until the next may come back */
static uint32_t cv_prun;                  /* PARTIALS: the voices with samples worked out ahead ... */
static float cv_pout[EN_N + KEY_N][16];   /* ... those */
static float cv_fraction, cv_phase, cv_cohere, cv_gain;
static float cv_frequency(float n);
static void illusion_reset(void);
static void cv_timbre_reset(void);
static void cv_voice_clear(CVoice *w, int j);
static void cv_tables(void);

static void convergence_reset(void)
{
    for (int j = 0; j < EN_N; j++) {
        cv[j] = (CVoice){0};
        cv[j].rng = 0x9e3779b9u * (uint32_t)(j + 1) + 0x7f4a7c15u;
        cv[j].pan = (j % 2 ? 1.f : -1.f) * (.12f + .09f * (j / 2));
        /* each voice its own speed: some arrive early, some late, and the chords pass through others on the way */
        static const float sp[EN_N] = {1.f, .55f, 1.6f, .8f, 1.25f, .45f, 1.9f, .7f};
        cv[j].speed = sp[j];
        cv[j].part[0] = .5f;
        cv[j].part[1] = .3f;
        cv[j].part[2] = .2f;
    }
    cv_layer = -1;
    cv_out = 0;
    cv_back = 0;
    el = (__typeof__(el)){0};
    el.ga = el.gt = 1;
    cv_override = 0;
    cv_tick = cv_prun = 0;
    cv_step = -2;
    cv_key = -1;
    cv_assigned = 0;
    cv_fraction = cv_phase = cv_cohere = cv_gain = 0;
    cv_play = -1;
    cv_tfade = 1;
    for (int k = 0; k < KEY_N; k++) {
        cv[EN_N + k] = (CVoice){0};
        cv[EN_N + k].rng = 0x51ed270bu * (uint32_t)(k + 1) + 0x2545f491u;
        cv[EN_N + k].speed = 1;
    }
    cv_korder = 0;
    cv_keys_on = 0;
    cv_key_timbre = -1;
    heard_n = 0;
    pul = (__typeof__(pul)){0};
    arp_n = arp_six = 0;
    arp_count = 0;
    phr.voice = phr.last = -1;
    sec.voice = -1;
    phr_rest = phr_lead = 0;
    phr_hush = 0;
    sec_logn = 0;
    for (int k = 0; k < 4; k++) vary_log[k] = 0;
    for (int j = 0; j < EN_N; j++) sec.lift[j] = 0;
    mot = (__typeof__(mot)){0};
    star = (__typeof__(star)){-1, 0, -1, -1, 0, {0}};
    for (int j = 0; j < EN_N; j++) phr.lift[j] = 0;
    phr.rng = 1;
    cv_timbre_reset();
    illusion_reset();
}
ENS_RAM static float cv_smooth(float x)
{
    x = clampf(x, 0, 1);
    return x * x * (3 - 2 * x);
}
ENS_RAM static uint32_t cv_bits(CVoice *w)
{
    uint32_t x = w->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return w->rng = x ? x : 1;
}
ENS_RAM static float cv_random(CVoice *w) /* -1 .. 1 */
{
    return (float)(cv_bits(w) & 65535) / 32768.f - 1.f;
}
ENS_INL static float cv_frequency(float n)
{
    n = clampf(n, 0, 126.99f);
    int k = (int)n;
    float x = n - k; /* exp2(x/12), cubic approximation */
    return hz[k] * (1 + x * (.057762265f + x * (.00166824f + x * .00003212f)));
}
/* the pitch of an absolute scale degree (0: the key's root, two octaves under middle C's octave) */
ENS_RAM static float cv_degpitch(int d)
{
    return 36 + cfg[ROOT] + degree(d);
}
/* just intonation: cents off equal temperament for each interval above the chord's root, in semitones */
ENS_RAM static float cv_just(int d)
{
    static const float ji[12] = {0,      .1173f, .0391f, .1564f,  -.1369f, -.0196f,
                                 -.0978f, .0196f, .1369f, -.1564f, -.0391f, -.1173f};
    int iv = ((degree(d) - degree(cfg[CHORD])) % 12 + 12) % 12;
    return ji[iv];
}
/* voice leading: each voice takes the chord tone near where it is and near its own register, the chord's tones
 * shared out so that each sounds before any doubles */
static __attribute__((noinline)) void cv_assign(int voices, int span, int low) /* (in flash: once a chord) */
{
    static const int tones[6] = {0, 2, 4, 6, 8, 10}; /* triad, 7th, 9th, 11th */
    int ntones = 4 + (cfg[COLOR] > 40) + (cfg[COLOR] > 75);
    int count = cfg[SCALE] == 5 ? 5 : 7;
    int used[12] = {0}, taken[128] = {0};
    for (int j = 0; j < voices; j++) {
        CVoice *w = &cv[j];
        float centre = low + span * (j + .5f) / voices;
        int best = 0, found = 0; /* (a degree under the key's root is negative: found says whether one was) */
        float bestscore = 1e9f;
        for (int t = 0; t < ntones; t++)
            for (int o = -1; o < 8; o++) {
                int d = cfg[CHORD] + tones[t] + count * o;
                float n = ENS_FAR(cv_degpitch)(d);
                if (n < low - 1 || n > low + span + 1 || n < 24 || n > 108) continue;
                int pc = ((int)n % 12 + 12) % 12;
                float move = cv_assigned ? absf(n - w->target) : 0;
                float score = .35f * absf(n - centre) + 4.f * used[pc] + (taken[(int)n] ? 9.f : 0) + move +
                              (move > 5 ? 3.f * (move - 5) : 0); /* a voice steps, it does not leap */
                if (score < bestscore) {
                    bestscore = score;
                    best = d;
                    found = 1;
                }
            }
        if (!found) best = cfg[CHORD] + count * (2 + j / 3);
        float n = ENS_FAR(cv_degpitch)(best);
        used[((int)n % 12 + 12) % 12]++;
        taken[bound((int)n, 0, 127)] = 1;
        w->deg = best;
        w->target = n;
        if (!cv_assigned) w->pitch = n + ((j % 2) ? 1.3f : -1.1f); /* the first chord: the voices come in from apart */
    }
    cv_assigned = 1;
}
/* a voice's next wander: an excursion to another scale tone, or a microtonal offset on the tuning's grid */
ENS_RAM static void cv_wander(CVoice *w, const int *p, float depth)
{
    float r = cv_random(w) * .5f + .5f;
    if (r * 100 < p[PROB]) {
        int reach = 1 + bound(p[ROTATE], 0, 31) % 3;
        int st = 1 + (int)(cv_bits(w) % (uint32_t)reach);
        if (cv_bits(w) & 1) st = -st;
        w->wtarget = cv_degpitch(w->deg + st) - cv_degpitch(w->deg);
        if (p[RANGE] != 1) w->wtarget += .5f * depth * cv_random(w) / 4.5f; /* and off the grid of 12 */
    } else {
        float a = depth * cv_random(w);
        switch (p[RANGE]) {
        case 2: a = (float)(int)(a * 2 + (a < 0 ? -.5f : .5f)) * .5f; break;    /* quarter tones */
        case 3: a = (float)(int)(a * 3 + (a < 0 ? -.5f : .5f)) / 3.f; break;    /* sixth tones */
        case 4: {                                                               /* the harmonic series' colours */
            static const float h[6] = {-.3118f, .0391f, -.4868f, .4053f, -.1369f, .1564f};
            a = (float)(int)(a * .5f) * 2 + h[cv_bits(w) % 6u];
            break;
        }
        }
        w->wtarget = a;
    }
}
/* ---------------------------------------------------------------------------------------------- ILLUSIONS --- *
 * Four tricks of the ear on the ensemble (each a scene value 0..100, 0 = off, and at 0 exactly bypassed):
 *   HAAS        alternate voices reach one ear first, the other up to 30 ms later, the lag swaying: one wide sound,
 *               leaning
 *   TARTINI     the combination tones of neighbouring voices (f2 - f1, 2 f1 - f2), synthesised, so the low phantom
 *               notes sliding and beating under the drift are really there
 *   DEUTSCH     on every beat the voices change ears, neighbours (by pitch) on opposite sides: lines heard across
 *               the ears that neither ear plays (the scale illusion); every other beat the other line leads
 *   DOPPLER     each voice flies around the listener as it wanders: its pitch bends with its speed toward or away
 *               (under a semitone), quieter and duller far away
 * The voices are summed on two sides (il.dL/dR the leading ears, il.xL/xR the lagging ones) and the bus does the
 * rest. Costs: two delay lines (16 KB), 14 sines. */
#define HAAS_N 2048
static struct {
    float sway;                        /* HAAS: the lag's own slow turn */
    float haas, tart, deut, dop;       /* the controls, smoothed, 0..1 */
    float dL, dR, xL, xR;              /* this sample's voices: leading ears, lagging ears */
    float line[2][HAAS_N], hd;         /* the lagging ears' delays, the delay (samples, smoothed) */
    int hw;
    float tf[7][2], tl[7][2], tp[7][2], tft[7][2], tlt[7][2]; /* TARTINI: frequency, level, phase, targets */
    float tb[32];    /* TARTINI: its tones summed, to the next control tick */
    int ti;
    float vg; /* the voices' gain (convergence_render's gainv): TARTINI's tones at their level */
} il;
static void illusion_reset(void)
{
    uint8_t *b = (uint8_t *)&il; /* (in place: the delay lines are 16 KB, not for the stack) */
    for (uint32_t i = 0; i < sizeof il; i++) b[i] = 0;
    cv_isr = 1.f / sr;
}
ENS_RAM static int illusion_active(void)
{
    return il.haas + il.tart + il.deut + il.dop + il.hd > 0 || fxp[FX_HAAS] || fxp[FX_TARTINI] ||
           fxp[FX_DEUTSCH] || fxp[FX_DOPPLER];
}
ENS_RAM static float il_ease(float x, float target) /* a control's glide (control rate, ~25 ms), landing on exactly 0 */
{
    x += (target - x) * .03f;
    return target == 0 && x < .0005f ? 0 : x;
}
/* TARTINI's tones, 32 samples ahead: each a phasor turned by two multiplies a sample, its level a line, its pitch held
 * (they glide over tens of ms); its octave with it, heard on a small speaker too */
ENS_RAM static void tartini_run(void)
{
    const float inv = 1.f / sr;
    for (int i = 0; i < 32; i++) il.tb[i] = 0;
    il.ti = 0;
    for (int k = 0; k < 7; k++)
        for (int q = 0; q < 2; q++) {
            float a = il.tl[k][q];
            il.tl[k][q] += (il.tlt[k][q] - a) * .0469f;
            if (il.tl[k][q] < 1e-6f && a < 1e-6f) continue;
            il.tf[k][q] += (il.tft[k][q] - il.tf[k][q]) * .0621f;
            const float w = il.tf[k][q] * inv, ph = il.tp[k][q], turn = 2 * sn(.5f * w), da = (il.tl[k][q] - a) * (1.f / 32);
            float s = sn(ph), c = sn(ph - .5f * w + 1.25f);
            il.tp[k][q] = wrap(ph + 32 * w);
            for (int i = 0; i < 32; i++) {
                c -= turn * s;
                s += turn * c;
                a += da;
                il.tb[i] += a * (s + .4f - .8f * s * s);
            }
        }
}
/* control rate: the controls glide, TARTINI's tones follow the voices */
ENS_RAM static void illusion_tick(int voices, float scatter)
{
    il.haas = il_ease(il.haas, fxp[FX_HAAS] * .01f);
    il.tart = il_ease(il.tart, fxp[FX_TARTINI] * .01f);
    il.deut = il_ease(il.deut, fxp[FX_DEUTSCH] * .01f);
    il.dop = il_ease(il.dop, fxp[FX_DOPPLER] * .01f);
    /* (the lag sways 3 ms at a third of a turn a second: on one speaker too, a chorus) */
    il.sway = wrap(il.sway + .33f * 32.f / sr);
    float want = minf(il.haas * (.030f + .003f * sn(il.sway)) * sr, HAAS_N - 4);
    il.hd += (want - il.hd) * .05f;
    if (want == 0 && il.hd < .01f) il.hd = 0;
    /* the voices sounding, by pitch (their frequencies, their levels) */
    int ord[EN_N], n = 0;
    for (int j = 0; j < EN_N; j++)
        if (cv[j].env > .001f) {
            int k = n++;
            while (k > 0 && cv[ord[k - 1]].inc > cv[j].inc) {
                ord[k] = ord[k - 1];
                k--;
            }
            ord[k] = j;
        }
    for (int k = 0; k < n; k++) cv[ord[k]].side = (float)k; /* (rank, for DEUTSCH) */
    for (int k = 0; k < 7; k++)
        for (int t = 0; t < 2; t++) {
            float f = 0, a = 0;
            if (il.tart > 0 && k + 1 < n) {
                const CVoice *u = &cv[ord[k]], *w = &cv[ord[k + 1]];
                float f1 = u->inc * sr, f2 = w->inc * sr;
                f = t == 0 ? f2 - f1 : 2 * f1 - f2;
                a = (t == 0 ? .24f : .15f) * il.vg * minf(u->env * u->amp, w->env * w->amp);
                if (f < 20 || f > 2000) a = 0;
            }
            if (a > 0) il.tft[k][t] = f;
            il.tlt[k][t] = a * il.tart;
        }
    if (il.tart > 0) tartini_run();
    (void)voices;
}
/* a voice's own illusions, at control rate: its ear (DEUTSCH), its flight (DOPPLER) */
ENS_RAM static void illusion_voice(CVoice *w, int j, float scatter, float depth)
{
    if (il.deut > 0) {
        int rank = (int)w->side, beat = ens_step / 4;
        w->ear += ((((rank + beat) & 1) ? .95f : -.95f) - w->ear) * .15f; /* the swap over ~6 ms */
        w->turn += ((((rank + (beat >> 1)) & 1) ? 1.f : -1.f) - w->turn) * .04f; /* every other beat the other line leads */
    }
    if (il.dop > 0) {
        w->sway_pan = .8f * il.dop * sn(w->orbit + .25f);
        w->orbit = wrap(w->orbit + (.10f + .25f * scatter) * (.6f + .2f * j) * 32.f / sr);
        float range = 14.f * il.dop, wv = clampf(w->wander / maxf(depth, .25f), -1, 1);
        float dist = 1.f + range * (.5f + .3f * sn(w->orbit) + .2f * wv);
        float v = (dist - w->dist) * sr / 32.f; /* m/s, toward the listener < 0 */
        if (w->dist == 0) v = 0;
        w->dist = dist;
        w->dop += (clampf(1.f - v / 343.f, .95f, 1.05f) - w->dop) * .2f;
        w->dg = 1 - il.dop + il.dop * minf(4.2f / (1 + dist), 1.6f); /* (passing close, louder than it was) */
        w->dk = clampf(1 - il.dop + il.dop * 3.f / dist, .08f, 1);
        w->inc *= w->dop;
    } else {
        w->dop = 1;
        w->dist = 0;
    }
}
/* ... and its sides: where it stands, moved by its flight, its ear and its turn to lead */
ENS_RAM static void illusion_sides(CVoice *w, float pan)
{
    float g = 1;
    if (il.dop > 0) pan = clampf(pan + w->sway_pan, -.95f, .95f), g = w->dg;
    pan += (w->ear - pan) * il.deut;
    g *= 1 + il.deut * (.45f * w->turn - .1f); /* DEUTSCH: the lines lead in turn (heard on one speaker too) */
    w->il = g * (1 - pan);
    w->ir = g * (1 + pan);
}
/* this sample's voices through the bus: the lagging ears delayed, the combination tones */
ENS_RAM static void illusion_bus(float *L, float *R)
{
    il.line[0][il.hw] = il.xL;
    il.line[1][il.hw] = il.xR;
    float l = il.dL, r = il.dR;
    if (il.hd > 0) {
        const int di = (int)il.hd, a = (il.hw - di) & (HAAS_N - 1), b = (a - 1) & (HAAS_N - 1);
        const float fr = il.hd - di;
        l += il.line[0][a] + (il.line[0][b] - il.line[0][a]) * fr;
        r += il.line[1][a] + (il.line[1][b] - il.line[1][a]) * fr;
    } else
        l += il.xL, r += il.xR;
    il.hw = (il.hw + 1) & (HAAS_N - 1);
    il.dL = il.dR = il.xL = il.xR = 0;
    if (il.tart > 0) {
        const float t = il.tb[il.ti++ & 31];
        l += t;
        r += t;
    }
    *L = l;
    *R = r;
}

/* a new timbre's state, cleared (its old contents would be another timbre's) */
static void cv_voice_clear(CVoice *w, int j);
/* (these three in flash: once a change of timbre, a voice let in; the render, in RAM, calls them by ENS_FAR) */
static __attribute__((noinline)) void cv_timbre_reset(void)
{
    for (int j = 0; j < EN_N + KEY_N; j++)
        if (j < EN_N || !cv[j].ktim) cv_voice_clear(&cv[j], j); /* (a key voice with a timbre of its own plays on) */
    cv_tables();
}
static __attribute__((noinline)) void cv_voice_clear(CVoice *w, int j)
{
    {
        for (int k = 0; k < 5; k++) w->gr[k].wp = 1;
        w->gnext = 0;
        w->sy[0] = w->sy[1] = w->pluck = 0;
        w->plucks = w->sw = 0;
        w->lo1 = w->bp1 = w->lo2 = w->bp2 = w->lp = 0;
        for (int k = 0; k < 2; k++)
            for (int i = 0, n = cv_lnn(j); i < n; i++) cv_ln(j, k)[i] = 0;
        w->tpos = 0;
        for (int k = 0; k < 16; k++) { /* the partials' phases spread (not all at once: no spike) */
            float ph = k * .618034f + j * .1f;
            w->pc[k] = sn(ph + .25f);
            w->ps[k] = sn(ph);
            w->pi[k] = w->pa[k] = 0;
        }
        w->np = 0;
        w->xn = 8;
        w->xk = 0;
        w->xl = 0;
        for (int k = 0; k < 14; k++) {
            w->xa[k] = sn(k / 14.f);
            w->xd[k] = 1;
        }
        w->o3 = w->fb = 0;
        w->xl = 1; /* (a fresh GENDY cycle first) */
        w->fold = 1;
        w->dist = 0;
        w->dop = 1;
    }
}
static __attribute__((noinline)) void cv_tables(void)
{
    if (!cv_tab_built) { /* TABLE: harmonic recipes, each shape scaled to a peak of 1 */
        static const float H[8][16] = {
            {1},                                                                           /* sine */
            {1, .41f, .24f, .16f, .12f, .09f, .08f, .06f, .05f, .05f, .04f, .04f, .03f, .03f, .03f, .03f}, /* soft saw */
            {1, 0, .33f, 0, .2f, 0, .14f, 0, .11f, 0, .09f, 0, .08f, 0, .07f, 0},            /* hollow */
            {.5f, .6f, .9f, 1, .7f, .3f, .15f, .1f, .06f, .04f, .03f, .02f},                 /* a vowel */
            {1, .8f, .1f, .6f, .1f, .4f, .05f, .3f, .05f, .2f, 0, .15f, 0, .1f, 0, .08f},     /* reedy */
            {1, 0, .5f, 0, .4f, 0, 0, .3f, 0, 0, .2f, 0, 0, .12f},                           /* bell */
            {1, .62f, .46f, .38f, .32f, .28f, .25f, .23f, .21f, .19f, .18f, .17f, .16f, .15f, .14f, .13f}, /* buzz */
            {.3f, .2f, .5f, .2f, .8f, .3f, 1, .4f, .7f, .3f, .5f, .2f, .3f, .1f, .2f, .1f},   /* glass */
        };
        for (int t = 0; t < 8; t++) {
            float peak = 0;
            for (int i = 0; i < 256; i++) {
                float x = 0;
                for (int h = 0; h < 16; h++)
                    if (H[t][h] != 0) x += H[t][h] * sn((h + 1) * i / 256.f);
                cv_tab[t][i] = x;
                peak = maxf(peak, absf(x));
            }
            for (int i = 0; i < 256; i++) cv_tab[t][i] /= peak;
            cv_tab[t][256] = cv_tab[t][0];
        }
        cv_tab_built = 1;
    }
}
ENS_RAM static float cv_table(int t, float ph) /* a shape read between its samples */
{
    float x = ph * 256;
    int i = (int)x;
    return cv_tab[t][i] + (cv_tab[t][i + 1] - cv_tab[t][i]) * (x - i);
}
/* XENAKIS (GENDY): a new cycle: each breakpoint's level and length take a random step, bounded by mirrors; the
 * lengths shared out so that the cycle keeps the voice's pitch; walk: the step (SPREAD, more apart) */
ENS_RAM static void cv_gendy(CVoice *w, float walk, int n)
{
    w->xn = n;
    float total = 0;
    for (int k = 0; k < n; k++) {
        float a = w->xa[k] + walk * cv_random(w), d = w->xd[k] + .6f * walk * cv_random(w);
        a = a > 1 ? 2 - a : a < -1 ? -2 - a : a;
        d = d > 1.7f ? 3.4f - d : d < .3f ? .6f - d : d;
        w->xa[k] = a;
        w->xd[k] = d;
        total += d;
    }
    float acc = 0;
    for (int k = 0; k < n; k++) { /* where each segment ends (0..1), its slope over the phase */
        float len = w->xd[k] / total;
        w->xs[k] = (w->xa[(k + 1) % n] - w->xa[k]) / len;
        acc += len;
        w->xe[k] = acc;
    }
    w->xe[n - 1] = 1;
    w->xk = 0;
}
ENS_RAM static float cv_psin(float ph) /* sin(2 pi ph) as a parabola (ph >= 0; about 3 % harmonics): cheap and branchless */
{
    float u = ph - (float)(int)ph - .5f;
    return 16 * u * (absf(u) - .5f);
}
ENS_RAM static int ens_p(const int *p, int i) { return p[i] > 100 ? 100 : p[i]; } /* (the grid's further 100 .. 200 not ours) */
ENS_RAM static float ens_breathe(int l) { return .5f + (ens_p(lp[l], ATTACK) + ens_p(lp[l], RELEASE)) * .01f; }
ENS_INL static float cv_exp2(float x) /* 2^x, x within -30 .. 30 (no libm): the octave exact, the rest a cubic */
{
    int k = (int)x - (x < 0);
    float f = x - k, y = 1 + f * (.6960656f + f * (.2244033f + f * .0790209f));
    union {
        float f;
        uint32_t u;
    } u = {y};
    u.u += (uint32_t)k << 23;
    return u.f;
}
/* the decay's factor a sample for a fall to -40 dB in n samples. (Not cv_exp2: just under 0 its cubic ends a hair low, and
 * every decay came out under .4 s, whatever it was set to) */
ENS_INL static float cv_decay(float n)
{
    const float y = 4.60517f / maxf(n, 1);
    return y > .25f ? cv_exp2(-1.442695f * y) : 1 - y * (1 - y * (.5f - y * .1666667f));
}
/* ------------------------------------------------------------------------------------------------ the LFOs --- *
 * Each layer has two. The ensemble's act on its voices and the keys' (el, at control rate); a grid layer's in
 * core.c's voice_run. Targets: 0 INDEX (the ensemble's BRIGHT), 1 PITCH, 2 AMP, 3 PAN, 4 CUTOFF, 5 DETUNE (UNISON),
 * 6 ECHO, 7 HALL (the sends), 8 DRIVE, 9 the other LFO's rate, then a grid layer's 10 RATIO, 11 FEEDBACK, the
 * ensemble's 10 RESONANCE, 11 WIDTH, 12 COHERENCE, 13 DRIFT */
ENS_INL static float lfo_turn(float x) { return x >= 37 ? x - 37 : x < 0 ? x + 37 : x; } /* (RANDOM's row: 37 turns) */
ENS_INL static float lfo_wave(int shape, float x) /* x in turns */
{
    if (shape == 0) return sn(x);
    const float f = wrap(x);
    if (shape == 1) return f < .5f ? 1 : -1;
    if (shape == 2) return f < .25f ? 4 * f : f < .75f ? 2 - 4 * f : 4 * f - 4;
    return sn((float)((int)x % 37) * .618f); /* a level a turn */
}
/* PITCH: a shimmer at small depths, a whole octave each way at 100 (v: the LFO now, its depth in it) */
ENS_INL static float lfo_semis(float v, int depth)
{
    const float d = depth * .01f;
    return v * (.2f + 11.8f * d * d * d);
}
ENS_RAM static void ens_lfo(const int *p) /* control rate */
{
    const int *const b = &fxp[FX_L2 + 4 * cv_layer];
    const int depth[2] = {fxp[FX_ELD], b[1]}, shape[2] = {p[LFO_SHAPE], b[2]}, to[2] = {p[LFO_TARGET], b[3]};
    if (!depth[0] && !depth[1] && !el.on) return;
    const float dt = 32.f / sr, k = clampf(dt / .0025f, 0, 1);
    const float was[2] = {el.now[0], el.now[1]};
    for (int i = 0; i < LFO_TARGETS; i++) el.m[i] = el.up[i] = 0;
    el.semis = el.deep = 0;
    float g = 1;
    el.on = 0;
    for (int i = 0; i < 2; i++) {
        float hz = .005f * cv_exp2(.0664f * (i ? b[0] : fxp[FX_ELR]));
        if (to[1 - i] == 9) hz *= cv_exp2(3 * was[1 - i]);
        el.ph[i] = lfo_turn(el.ph[i] + hz * dt);
        const float d = depth[i] * .01f;
        el.now[i] += (lfo_wave(shape[i], el.ph[i]) * d - el.now[i]) * k;
        if (!depth[i] && absf(el.now[i]) < 1e-4f) el.now[i] = 0;
        if (depth[i] || el.now[i] != 0) el.on = 1;
        const float v = el.now[i];
        el.m[to[i]] += v;
        el.up[to[i]] += maxf(0, .5f * (d + v));
        if (to[i] == 1) el.semis += lfo_semis(v, depth[i]), el.deep += lfo_semis(d, depth[i]);
        if (to[i] == 2) g *= 1 - .95f * clampf(.5f * (d - v), 0, 1); /* (up to its level, down to near silence) */
    }
    el.ga = el.gt; /* (a line to the next tick: no steps in the level or the side) */
    el.gt = g;
    el.gd = (g - el.ga) * (1.f / 32);
    el.pd = (.9f * el.m[3] - el.pa) * (1.f / 32);
    if (!el.on) el.ga = el.gt = 1, el.pa = el.gd = el.pd = 0;
}
ENS_RAM static float cv_noise1(CVoice *w)
{
    return (float)(cv_bits(w) & 65535) / 32768.f - 1;
}
/* STRING, at control rate: string k's delay for a pitch of inc (lower than the line holds: an octave up), its loss
 * a period to ring t60 seconds, the loop filter's pole b (BRIGHT) */
ENS_RAM static void cv_string_tune(CVoice *w, int k, float inc, float b, float t60)
{
    float n = minf(1 / maxf(inc, 1e-5f) / w->fold, cv_lnn((int)(w - cv)) - 4);
    w->sd[k] = n - b;
    w->sg[k] = clampf(1 - 6.9f * n / (sr * t60), .5f, .99995f);
    w->sb = b;
}
/* one Karplus-Strong string: the delay line read between samples, the loop filter, the loss, e exciting it */
ENS_RAM static float cv_string(CVoice *w, int k, float e)
{
    float d = w->sd[k], b = w->sb;
    int di = (int)d;
    float fr = d - di;
    int16_t *ln = cv_ln((int)(w - cv), k);
    int nl = cv_lnn((int)(w - cv)), a = w->sw - di, c;
    if (a < 0) a += nl;
    c = a - 1 < 0 ? a - 1 + nl : a - 1;
    float y = (ln[a] + (ln[c] - ln[a]) * fr) * (1.f / 8192);
    float o = w->sg[k] * ((1 - b) * y + b * w->sy[k]) + e;
    w->sy[k] = y;
    ln[w->sw] = (int16_t)(clampf(o, -3.99f, 3.99f) * 8192);
    return o;
}
/* GRAIN: the voice's own waveform in short windowed grains, in phase while the voices are together (a tone), apart
 * a cloud of them, each a little off the pitch (SPREAD) and an octave up now and then. DENSITY: how many. */
ENS_RAM static float cv_grain(CVoice *w, float inc, float i1, float scatter, float bright, int slots)
{
    float dens = fxp[FX_T1] * .01f, spread = fxp[FX_T3] * .01f;
    if (--w->gnext <= 0) {
        float len = (.030f + .050f * cv_cohere) * (1.2f - .6f * dens);
        float over = minf(1.4f + 2.2f * dens + 1.2f * cv_cohere, slots - .4f); /* (a key: three grains at most) */
        w->gnext = sr * len / over * (1 + .8f * scatter * cv_random(w));
        for (int k = 0; k < slots; k++)
            if (w->gr[k].wp >= 1) {
                float r = (.002f + .03f * spread) * scatter * cv_random(w);
                float up = (cv_random(w) * .5f + .5f) < .15f * spread * scatter ? 2.f : 1.f;
                w->gr[k].inc = (k & 1 ? i1 : inc) * (1 + r) * up;
                w->gr[k].ph = wrap(w->p + scatter * cv_random(w));
                w->gr[k].wp = 0;
                w->gr[k].wi = 1 / (len * sr);
                break;
            }
    }
    float z = 0, b = minf(bright, 1);
    for (int k = 0; k < 5; k++) {
        if (w->gr[k].wp >= 1) continue;
        float u = w->gr[k].wp, win = 4 * u * (1 - u);
        w->gr[k].wp = u + w->gr[k].wi;
        w->gr[k].ph = wrap(w->gr[k].ph + w->gr[k].inc);
        float x = sn(w->gr[k].ph);
        z += win * win * (x + .45f * b * (2 * x * x - 1) - .3f * b * x * (4 * x * x - 3));
    }
    return z * .55f;
}

/* ---------------------------------------------------------------------------------------------- the keys --- */
/* whether the keys play in the fabric: an ensemble layer unmuted (else they keep the focused layer's old voice) */
static int keys_fabric(void)
{
    for (int l = 0; l < 4; l++)
        if ((cfg[MASK] & (1 << l)) && lp[l][GEN] == 9 && lp[l][MODE] == 1) return 1;
    return 0;
}
/* the layer the keys play: the one selected (A, B, C: its machine, its envelope); -1: the keys' own voices (the ensemble
 * selected, or ARP: they feed the pulse) */
static int keys_layer(void)
{
    const int l = bound(cfg[FOCUS], 0, 3);
    return cv_arp || (lp[l][GEN] == 9 && lp[l][MODE] == 1) ? -1 : l;
}
/* a key's pitch: the note, in just intonation against the chord's root when the scene's tuning is JUST or HARMONIC
 * (the ensemble's voices sit there as they meet), equal otherwise */
ENS_INL static float key_pitch(int n)
{
    int l = cv_layer >= 0 ? cv_layer : 3, r = lp[l][RANGE];
    static const float ji[12] = {0,      .1173f, .0391f, .1564f,  -.1369f, -.0196f,
                                 -.0978f, .0196f, .1369f, -.1564f, -.0391f, -.1173f};
    int iv = ((n - cfg[ROOT] - degree(cfg[CHORD])) % 12 + 12) % 12;
    return (float)n + (r == 1 || r == 4 ? ji[iv] : 0);
}
/* a key voice is to sound in timbre t (+ 1; 0 the ensemble's): its state clean if it was silent or played another */
ENS_INL static void kv_timbre(CVoice *w, int j, int t)
{
    if (w->kenv >= .00001f && t == w->ktim) return;
    if (w->kenv >= .00001f) w->kstep = w->klast; /* (what is left of the last one is in it) */
    w->kenv = w->kenv >= .00001f ? .00001f : w->kenv;
    ENS_FAR(cv_voice_clear)(w, j);
    if (t != w->ktim) w->t1 = w->t2 = 0;
    w->ktim = t;
}
static void keys_on(int n, int vel)
{
    if (cv_arp) { /* ARP: the key joins the pulse's figure (the oldest let go past eight) */
        for (int i = 0; i < arp_n; i++)
            if (arp_note[i] == n) return;
        if (arp_n == 8) {
            for (int i = 1; i < 8; i++) arp_note[i - 1] = arp_note[i];
            arp_n--;
        }
        arp_note[arp_n++] = n;
        heard_push(n);
        return;
    }
    int k = -1;
    for (int i = 0; i < KEY_N; i++) /* a free voice, the quietest; else the oldest held */
        if (!cv[EN_N + i].kgate && (k < 0 || cv[EN_N + i].kenv < cv[EN_N + k].kenv)) k = i;
    if (k < 0)
        for (int i = 0; i < KEY_N; i++)
            if (k < 0 || cv[EN_N + i].korder < cv[EN_N + k].korder) k = i;
    int j = EN_N + k;
    CVoice *w = &cv[j];
    kv_timbre(w, j, fxp[FX_KSND]);
    w->knote = n;
    w->kgate = 1;
    w->kfab = 0;
    w->kstage = 1;
    w->kpulse = 0;
    cv_keys_on = 1;
    w->kvel = bound(vel, 1, 127) / 127.f;
    w->korder = ++cv_korder;
    heard_push(n);
    w->target = w->pitch = key_pitch(n);
    w->inc = cv_frequency(w->pitch) / sr;
    w->pan = clampf((n - 66) / 40.f, -.6f, .6f);
    w->amp = 1;
    w->pluck = .5f + .5f * w->kvel; /* (STRING: a key plucks) */
    w->plucks = (int)minf(1 / maxf(w->inc, 1e-5f), KSTR_N);
    vis_note(n, cv_layer >= 0 ? cv_layer : 3, w->kvel, 1); /* (the pictures hear it as a key) */
}
static void keys_off(int n)
{
    for (int i = 0; i < arp_n; i++)
        if (arp_note[i] == n) {
            for (int k = i + 1; k < arp_n; k++) arp_note[k - 1] = arp_note[k];
            arp_n--;
            break;
        }
    for (int i = 0; i < KEY_N; i++)
        if (cv[EN_N + i].kgate && cv[EN_N + i].knote == n) cv[EN_N + i].kgate = 0;
}
static void keys_all_off(void)
{
    for (int i = 0; i < KEY_N; i++) cv[EN_N + i].kgate = 0;
    arp_n = 0;
}
/* ARP on: the held keys let go of their voices (released by their ADSR) and join the figure; off: the figure's keys
 * held again on their voices */
static void keys_arp(int on)
{
    on = !!on;
    if (on == cv_arp) return;
    if (on) {
        int n = 0, notes[KEY_N];
        for (int i = 0; i < KEY_N; i++)
            if (cv[EN_N + i].kgate) {
                notes[n++] = cv[EN_N + i].knote;
                cv[EN_N + i].kgate = 0;
            }
        cv_arp = 1;
        arp_n = 0;
        for (int i = 0; i < n; i++) keys_on(notes[i], 100);
        arp_six = 0;
        arp_count = 0;
    } else {
        int n = arp_n, notes[8];
        for (int i = 0; i < n; i++) notes[i] = arp_note[i];
        cv_arp = 0;
        arp_n = 0;
        for (int i = 0; i < n; i++) keys_on(notes[i], 100);
    }
}
ENS_RAM static int keys_held(void)
{
    for (int i = 0; i < KEY_N; i++)
        if (cv[EN_N + i].kgate) return 1;
    return 0;
}
ENS_RAM static int keys_live(void)
{
    for (int i = 0; i < KEY_N; i++)
        if (cv[EN_N + i].kgate || cv[EN_N + i].kenv > 0) return 1;
    return 0;
}
/* the keys come first: each key voice sounding past what a block has time for (cv_cap voices in all, one fewer of
 * PARTIALS' sines) has one of the ensemble's step aside, never the melody's, its second line's or a star's, and two at
 * least stay. The others keep their notes. They come back one by one, .4 s apart, as the keys fall silent */
ENS_RAM static void cv_make_room(int voices, int timbre)
{
    int keys = 0, out = 0;
    for (int k = 0; k < KEY_N; k++) keys += (cv[EN_N + k].kgate || cv[EN_N + k].kenv > 0 || cv[EN_N + k].kstage == 1) && !cv[EN_N + k].kfab;
    if (fxp[FX_LSND]) { /* (the pulse's and the phrases' places kept while they play: the others not in and out with every note) */
        if (cfg[RUN]) keys += (fxp[FX_PLEVEL] > 0) + (fxp[FX_HOFTEN] > 0);
        else
            for (int k = 0; k < KEY_N; k++) keys += cv[EN_N + k].kfab && cv[EN_N + k].kenv > 0;
        if (keys > KEY_N) keys = KEY_N;
    }
    if (!cv_share || (!keys && !cv_out)) {
        cv_out = 0;
        return;
    }
    const int want = keys ? bound(voices + keys - cv_cap + (timbre == 12), 0, voices - 2) : 0;
    uint32_t lead = 0;
    if (phr.voice >= 0 && !phr_lead) lead |= 1u << phr.voice;
    if (sec.voice >= 0) lead |= 1u << sec.voice;
    if (star.voice >= 0) lead |= 1u << star.voice;
    cv_out &= ~lead & ((1u << voices) - 1);
    for (int j = 0; j < voices; j++) out += cv_out >> j & 1;
    if (out <= want) cv_back = (int)(sr * (.4f / 32));
    for (int j = voices - 1; j >= 0 && out < want; j--) /* (from the top: the bass stays longest) */
        if (!((cv_out | lead) >> j & 1)) cv_out |= 1u << j, out++;
    if (out > want && --cv_back <= 0) {
        cv_out &= cv_out - 1; /* (the lowest first) */
        cv_back = (int)(sr * (.4f / 32));
    }
}
/* ---------------------------------------------------------------------------------------------- the pulse --- */
/* the figure's notes: the sounding ensemble voices' pitches, low to high, and which voice holds each */
ENS_RAM static int pulse_notes(float *pitches, int *who, int voices)
{
    int n = 0;
    if (cv_arp && arp_n) { /* ARP: the held keys, tuned, low to high (who: none, a key voice is found) */
        for (int i = 0; i < arp_n; i++) {
            float x = key_pitch(arp_note[i]);
            int k = n++;
            while (k > 0 && pitches[k - 1] > x) {
                pitches[k] = pitches[k - 1];
                k--;
            }
            pitches[k] = x;
        }
        for (int i = 0; i < n; i++) who[i] = -1;
        return n;
    }
    for (int j = 0; j < voices && j < EN_N; j++) {
        if (cv[j].env < .5f) continue;
        int k = n++;
        while (k > 0 && pitches[k - 1] > cv[j].pitch) {
            pitches[k] = pitches[k - 1];
            who[k] = who[k - 1];
            k--;
        }
        pitches[k] = cv[j].pitch;
        who[k] = j;
    }
    return n;
}
/* a note of the fabric on key voice k, in LEAD SOUND: up fast (a blown, bowed or sung one softer), gone in tau seconds */
static void kv_strike(int k, float pitch, float vel, float tau)
{
    const int j = EN_N + k, t = fxp[FX_LSND];
    const int held = (0x2CDD >> (t - 1)) & 1; /* (CHOIR ORGAN BOWED VAPOR REED ABYSS TUBE TABLE XENAKIS: they sustain) */
    CVoice *w = &cv[j];
    kv_timbre(w, j, t);
    w->kgate = 0;
    w->kfab = w->kpulse = w->kstage = 1;
    cv_keys_on = 1;
    w->kvel = vel;
    w->kainc = 1.f / ((held ? .018f : .003f) * sr);
    w->kdec = cv_exp2(-1.4427f / (sr * tau * (held ? 1.5f : 1)));
    w->korder = ++cv_korder;
    w->target = w->pitch = pitch;
    w->knote = (int)(pitch + 100.5f) - 100;
    w->inc = cv_frequency(pitch) / sr;
    w->pan = k == KV_LEAD ? .12f : -.3f;
    w->amp = 1;
    w->pluck = .4f + .6f * vel;
    w->plucks = (int)minf(1 / maxf(w->inc, 1e-5f), KSTR_N);
}
/* a sixteenth: does the pulse strike, and which voice? Tension (settled .. apart) quickens the division (half notes
 * .. sixteenths, with RATE), strikes harder, lets STRAY bend a note a scale step off the chord */
ENS_RAM static void pulse_step(int voices, const int *p, int step)
{
    float ten = pul_force >= -1 ? pul_force : clampf(ens_tension, -1, 1), tp = .5f + .5f * ten;
    float r = fxp[FX_PRATE] * .01f * .6f + tp * .4f;
    int d = 1 << bound((int)(3.5f - 3 * r), 0, 3); /* (r 0 .. 1: no floor needed) */
    if (step % d) return;
    uint32_t h = (uint32_t)cfg[SEED] * 2654435761u ^ (uint32_t)step * 2246822519u;
    h ^= h >> 15;
    h *= 2654435761u;
    h ^= h >> 13;
    if (tacet & 16) return; /* (SILENCE: the pulse rests these two bars) */
    if ((int)(h & 1023) >= toward(fxp[FX_PDENS], md_v[MD_DENS]) * 1024 / 100) return; /* DENSITY: the chance a division step strikes */
    float pit[EN_N];
    int who[EN_N], n = pulse_notes(pit, who, voices);
    if (n == 0) return;
    int m = n <= 2 ? n : 2 + (int)(fxp[FX_FSPAN] * .01f * (n - 2) + .5f), lo = (n - m) / 2; /* SPAN: from the middle */
    int len = 3 + (fxp[FX_PLEN] * 5 + 50) / 100, k = pul.idx % len, rank, shape = bound(fxp[FX_FSHAPE], 0, 3);
    if (shape == 3) { /* WALK: a step up or down, turned back at the ends */
        int at = pul.rank < m ? pul.rank : m - 1;
        rank = at + ((h >> 10) & 1 ? 1 : -1);
        if (rank >= m) rank = m - 2;
        if (rank < 0) rank = m > 1 ? 1 : 0;
    } else if (shape == 2) { /* UP-DOWN: up through the figure in half the period, then back */
        int up = (len + 1) / 2, t = k < up ? k : len - 1 - k;
        rank = up > 1 ? (2 * t * (m - 1) + up - 1) / (2 * (up - 1)) : 0;
    } else {
        rank = k * m / len; /* UP */
        if (shape == 1) rank = m - 1 - rank;
    }
    pul.rank = rank;
    pul.idx = (k + 1) % len;
    float six = 15.f / cfg[BPM], tau = (.25f + .35f * (1 - tp)) * d * six; /* settled: long notes */
    float lev = fxp[FX_PLEVEL] * .01f, boost = lev * (.7f + 1.1f * tp) * (.5f + fxp[FX_FACCENT] * .01f);
    if (who[lo + rank] < 0) { /* ARP: a held key struck on a key voice (the quietest), the pulse's note */
        int kv = 0;
        for (int i = 1; i < KEY_N; i++)
            if (cv[EN_N + i].kenv < cv[EN_N + kv].kenv) kv = i;
        int j = EN_N + kv;
        CVoice *w = &cv[j];
        float pitch = pit[lo + rank];
        kv_timbre(w, j, fxp[FX_KSND]);
        w->kgate = 0;
        w->kfab = 0;
        w->kpulse = 1;
        w->kstage = 1;
        cv_keys_on = 1;
        w->kvel = clampf(.35f + .5f * boost, .2f, 1);
        w->kainc = 1.f / (.003f * sr);
        w->kdec = cv_exp2(-1.4427f / (sr * tau));
        w->korder = ++cv_korder;
        w->target = w->pitch = pitch;
        w->knote = (int)(pitch + 100.5f) - 100;
        w->inc = cv_frequency(pitch) / sr;
        w->pan = clampf((pitch - 66) / 40.f, -.6f, .6f);
        w->amp = 1;
        w->pluck = w->kvel;
        w->plucks = (int)minf(1 / maxf(w->inc, 1e-5f), KSTR_N);
        heard_push(w->knote);
        vis_note(bound(w->knote, 0, 127), cv_layer, .15f + .25f * tp, 0);
#ifdef PUL_LOG
        if (pul_logn < PUL_LOGN) {
            struct pul_entry *e = &pul_log[pul_logn];
            e->t = pul_t;
            e->j = j;
            e->rank = rank;
            e->m = m;
            e->idx = k;
            e->stray = 0;
            e->pitch = pitch;
            e->peak = boost;
            e->nv = n;
            for (int i = 0; i < n; i++) e->vp[i] = pit[i];
        }
        pul_logn++;
#endif
        return;
    }
    int j = who[lo + rank];
    CVoice *w = &cv[j];
    if (fxp[FX_LSND] && !cv[EN_N + KV_PULSE].kgate) { /* LEAD SOUND: the figure on an instrument of its own */
        const float at = w->pitch + 12.f * (bound(p[OCTAVE], 0, 4) - 2);
        const int midi = (int)(at + 100.5f) - 100;
        ENS_FAR(kv_strike)(KV_PULSE, at, clampf(.25f + .55f * boost, .1f, 1) * minf(1, 3 * lev), tau);
        heard_push(midi);
        vis_note(bound(midi, 0, 127), cv_layer, .15f + .25f * tp, 0);
        return;
    }
    pul.atk[j] = 1;
    pul.ainc[j] = 1.f / (.003f * sr);
    pul.adec[j] = cv_exp2(-1.4427f / (sr * tau));
    pul.pk[j] = boost;
    int stray = 0;
    if ((float)((h >> 11) & 1023) < 512.f * fxp[FX_FSTRAY] * .01f * tp) { /* a scale step, the nearer side */
        int up = degree(w->deg + 1) - degree(w->deg), dn = degree(w->deg) - degree(w->deg - 1);
        int s = (h >> 21) & 1 ? (up <= 2 ? up : dn <= 2 ? -dn : 0) : (dn <= 2 ? -dn : up <= 2 ? up : 0);
        if (s) {
            pul.bend[j] = (float)s;
            pul.bdec[j] = cv_exp2(-1.4427f * 32 / (sr * tau * 1.5f));
            stray = 1;
        }
    }
    float pitch = w->pitch + (stray ? pul.bend[j] : 0);
    int midi = (int)(pitch + 12.f * (bound(p[OCTAVE], 0, 4) - 2) + 100.5f) - 100;
    heard_push(midi);
    vis_note(bound(midi, 0, 127), cv_layer, .15f + .25f * tp, 0); /* (soft: a touch in the drift, not a hit) */
#ifdef PUL_LOG
    if (pul_logn < PUL_LOGN) {
        struct pul_entry *e = &pul_log[pul_logn];
        e->t = pul_t;
        e->j = j;
        e->rank = rank;
        e->m = m;
        e->idx = k;
        e->stray = stray;
        e->pitch = pitch;
        e->peak = boost;
        e->nv = n;
        for (int i = 0; i < n; i++) e->vp[i] = pit[i];
    }
    pul_logn++;
#endif
}
/* --------------------------------------------------------------------------------------------- phrases --- *
 * (in flash: a sixteenth's work, not a sample's; convergence_render, in RAM, calls them by ENS_FAR) */
static uint32_t phr_next(void)
{
    phr.rng ^= phr.rng << 13;
    phr.rng ^= phr.rng >> 17;
    phr.rng ^= phr.rng << 5;
    return phr.rng;
}
static float phr_pitch(int d) { return (float)(36 + cfg[ROOT] + degree(d)); }
ENS_INL static uint32_t mot_next(void)
{
    mot.rng ^= mot.rng << 13;
    mot.rng ^= mot.rng >> 17;
    mot.rng ^= mot.rng << 5;
    return mot.rng;
}
ENS_INL static int mot_draw(int dir) /* a step: mostly on in its direction, by a step or two, now and then a leap */
{
    uint32_t r = mot_next() % 100u;
    if (r < 28) dir = -dir;
    int size = r % 10u < 6 ? 1 : r % 10u < 9 ? 2 : 3;
    return dir * size;
}
static int mot_rise(int n);
ENS_INL static void mot_make(void)
{
    static const uint8_t RHYTHM[4][7] = {{4, 2, 2, 4, 2, 2, 8}, {2, 2, 4, 2, 2, 4, 8},
                                         {6, 2, 4, 4, 2, 2, 8}, {4, 4, 2, 2, 4, 2, 6}};
    mot.rng = (uint32_t)(cfg[SEED] + 7) * 0x9E3779B1u | 1;
    int dir = mot_next() & 1 ? 1 : -1;
    for (int i = 0; i < 6; i++) {
        mot.step[i] = (int8_t)mot_draw(dir);
        dir = mot.step[i] > 0 ? 1 : -1;
    }
    for (int n = 3; n <= 7; n++) /* (never level: every phrase length rises or falls) */
        if (mot_rise(n) == 0) mot.step[n - 2] = (int8_t)(mot.step[n - 2] + (mot.step[n - 2] >= 0 ? 1 : -1));
    for (int i = 0; i < 6; i++) mot.home[i] = mot.step[i];
    const uint8_t *r = RHYTHM[mot_next() % 4u];
    for (int i = 0; i < 7; i++) mot.len[i] = r[i];
    mot.valid = 1;
    mot.seed = cfg[SEED];
    mot.epoch = step / 256;
}
ENS_INL static int mot_rise(int n) /* the motif's net steps over a phrase of n notes */
{
    int r = 0;
    for (int i = 0; i < n - 1 && i < 6; i++) r += mot.step[i];
    return r;
}
static void mot_home(void)
{
    for (int i = 0; i < 6 && mot.valid; i++) mot.step[i] = mot.home[i];
}
static void mot_evolve(void) /* every 16 bars, EVOLVE's chance: a step redrawn; every 64, MEMORY's: the theme */
{
    int e = step / 256;
    if (e == mot.epoch) return;
    mot.epoch = e;
    if (e % 4 == 0 && (int)(mot_next() % 100u) < fxp[FX_MEM]) {
        for (int i = 0; i < 6; i++) mot.step[i] = mot.home[i];
        return;
    }
    if ((int)(mot_next() % 100u) >= md_evo) return;
    int i = (int)(mot_next() % 6u);
    mot.step[i] = (int8_t)mot_draw(i ? (mot.step[i - 1] > 0 ? 1 : -1) : 1);
    for (int n = 3; n <= 7; n++)
        if (mot_rise(n) == 0) mot.step[n - 2] = (int8_t)(mot.step[n - 2] + (mot.step[n - 2] >= 0 ? 1 : -1));
}
/* the nearest degree to d on a tone of the chord (root, third, fifth: the scale's steps 0, 2, 4 from it), arrived at
 * from prev the way the melody was going (dir), never on prev itself */
static int is_chord_tone(int e)
{
    int cnt = cfg[SCALE] == 5 ? 5 : 7, m = ((e - cfg[CHORD]) % cnt + cnt) % cnt;
    return m == 0 || m == 2 || m == 4;
}
static int chord_tone(int d, int prev, int dir)
{
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 2; k++) {
            int e = d + (k ? -dir : dir) * r;
            if (is_chord_tone(e) && e != prev && (e - prev) * dir > 0) return e;
        }
    for (int r = 0; r < 4; r++) /* (none that way: the nearest) */
        for (int k = 0; k < 2; k++)
            if (is_chord_tone(d + (k ? -r : r))) return d + (k ? -r : r);
    return d;
}
/* a sixteenth: the star's hold; at a bar whose chord is new, perhaps a star */
static void star_step(int voices, const int *p) /* (p, unused: its signature unlike ens_block's, for the stack check) */
{
    (void)p;
    if (star.voice >= 0) {
        if (--star.wait <= 0) star.voice = -1; /* (it sinks back: the drift's own glide takes it home) */
        return;
    }
    if (step % 16) return;
    int changed = cfg[CHORD] != star.chord || cfg[ROOT] != star.root;
    star.chord = cfg[CHORD], star.root = cfg[ROOT];
    int share = star_force >= 0 ? star_force : scene_stars[cfg[SCENE] % NSCENES];
    if (!changed || (int)(mot_next() % 100u) >= share) return;
    int j = -1; /* the highest voice sounding with an octave's room over it (to 88), not the phrase's */
    for (int k = 0; k < voices && k < EN_N; k++)
        if (cv[k].env >= .5f && k != phr.voice && k != sec.voice && cv[k].pitch <= 76 && (j < 0 || cv[k].pitch > cv[j].pitch)) j = k;
    if (j < 0) return;
    float from = cv[j].pitch, to = -1;
    for (int d = 0; d < 80 && to < 0; d++) { /* the lowest chord tone or ninth an octave over it */
        int m = ((d - cfg[CHORD]) % 7 + 7) % 7;
        float x = phr_pitch(d);
        if (x >= from + 11.5f && (is_chord_tone(d) || (cfg[SCALE] != 5 && m == 1))) to = x;
    }
    if (to < 0 || to > 90) return;
    star.voice = j;
    star.cur = to;
    star.wait = 12;
    vis_note(bound((int)(to + 12.f * (bound(lp[cv_layer][OCTAVE], 0, 4) - 2) + .5f), 0, 127), cv_layer, .6f, 0);
#ifdef PUL_LOG
    if (star_logn < STAR_LOGN) star_log[star_logn] = (struct star_entry){from, to, cfg[ROOT], cfg[CHORD]};
    star_logn++;
#endif
}
/* MOTIF (a grid layer's GEN 10): the motif's i-th note as a degree from the chord's root, the form's part by the bar
 * (statement, a step higher, the climbing form, the falling form), within -3 .. 9; strong: on a chord tone */
static int mot_degree(int i, int bar, int strong)
{
    if (!mot.valid || mot.seed != cfg[SEED]) mot_make();
    int role = (bar / 4) % 4, n = 7, d = role == 1 ? 1 : 0;
    int flip = (role == 2 && mot_rise(n) < 0) || (role == 3 && mot_rise(n) > 0);
    for (int j = 0; j < i % 7; j++) d += flip ? -mot.step[j] : mot.step[j];
    while (d > 9) d -= 7;
    while (d < -3) d += 7;
    if (strong) {
        int cnt = cfg[SCALE] == 5 ? 5 : 7;
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 2; k++) {
                int e = d + (k ? -r : r), m = (e % cnt + cnt) % cnt;
                if (m == 0 || m == 2 || m == 4) return e;
            }
    }
    return d;
}
/* VARY: now and then a phrase tells the motif another way: backward, twice as slow, twice as quick, or its first
 * three notes and the same a step higher. ds: the notes' degrees */
static void phrase_vary(int *ds)
{
    const uint32_t r = dir_hash((uint32_t)step * 5u + 3u);
    if ((int)(r % 100u) >= fxp[FX_VARY]) return;
    int kind = (int)(r >> 9 & 3), n = phr.n;
    if (kind == 0) {
        for (int a = 0, b = n - 1; a < b; a++, b--) {
            int t = ds[a];
            ds[a] = ds[b], ds[b] = t;
        }
    } else if (kind == 1) {
        for (int q = 0; q < n; q++) phr.lens[q] = (uint8_t)(phr.lens[q] * 2);
    } else if (kind == 2) {
        for (int q = 0; q < n - 1; q++) phr.lens[q] = (uint8_t)(phr.lens[q] > 1 ? phr.lens[q] / 2 : 1);
    } else {
        n = 6;
        for (int q = 0; q < 3; q++) {
            ds[q + 3] = ds[q] + 1;
            phr.lens[q + 3] = phr.lens[q];
        }
        phr.lens[5] = 8;
        phr.n = n;
    }
    if (kind == 0 || kind == 3) { /* (it still ends on a tone of the chord, the nearest) */
        const int cnt = cfg[SCALE] == 5 ? 5 : 7;
        for (int k = 0; k < 7; k++) {
            int e = ds[n - 1] + (k & 1 ? -(k + 1) / 2 : k / 2), m = ((e - cfg[CHORD]) % cnt + cnt) % cnt;
            if (m == 0 || m == 2 || m == 4) {
                ds[n - 1] = e;
                break;
            }
        }
        for (int q = 0; q < n; q++) phr.notes[q] = (float)(36 + cfg[ROOT] + degree(ds[q]));
    }
    vary_log[kind]++;
}
/* the second voice for the phrase just begun, perhaps */
static void second_begin(const int *ds, int voices)
{
    if (sec.voice >= 0 || (int)(dir_hash((uint32_t)step * 3u + 1u) % 100u) >= fxp[FX_SECOND]) return;
    const int cnt = cfg[SCALE] == 5 ? 5 : 7, canon = (step / 128) % 2;
    sec.n = phr.n;
    for (int q = 0; q < phr.n; q++) {
        sec.lens[q] = phr.lens[q];
        sec.notes[q] = phr.notes[q] - 12;
        for (int e = ds[q] - 1; !canon && e > ds[q] - cnt - 1; e--) {
            int m = ((e - cfg[CHORD]) % cnt + cnt) % cnt;
            float x = (float)(36 + cfg[ROOT] + degree(e));
            if ((m == 0 || m == 2 || m == 4) && x <= phr.notes[q] - 2.5f) {
                sec.notes[q] = x;
                break;
            }
        }
    }
    int j = -1; /* the voice nearest its first note */
    for (int k = 0; k < voices && k < EN_N; k++) {
        if (cv[k].env < .5f || k == phr.voice || k == star.voice) continue;
        if (j < 0 || absf(cv[k].pitch - sec.notes[0]) < absf(cv[j].pitch - sec.notes[0])) j = k;
    }
    if (j < 0) return;
    sec.voice = j;
    sec.i = -1;
    sec.on = 0;
    sec.wait = canon ? 1 + phr.lens[0] + phr.lens[1] : 1;
    sec_logn++;
}
ENS_RAM static void second_step(void) /* a sixteenth */
{
    if (sec.voice < 0 || --sec.wait > 0) return;
    if (++sec.i >= sec.n) {
        sec.voice = -1;
        return;
    }
    sec.on = 1;
    sec.cur = sec.notes[sec.i];
    sec.wait = sec.lens[sec.i];
}
/* a sixteenth: the phrase's next note; at a bar, perhaps a new phrase (OFTEN, more when the music is busy) */
static void phrase_note(float oct) /* the phrase's note now, on the lead's instrument if it has one */
{
    phr_lead = fxp[FX_LSND] && !cv[EN_N + KV_LEAD].kgate;
    if (phr_lead) kv_strike(KV_LEAD, phr.cur + oct, .85f, (.35f + .55f * phr.lens[phr.i]) * 15.f / cfg[BPM]);
    vis_sing = 1, vis_note(bound((int)(phr.cur + oct + .5f), 0, 127), cv_layer, .3f, 0), vis_sing = 0;
}
static void phrase_step(int voices, const int *p)
{
    float oct = 12.f * (bound(p[OCTAVE], 0, 4) - 2);
    if (phr.voice >= 0) {
        if (--phr.wait > 0) return;
        if (++phr.i >= phr.n) { /* the end: it glides back into the drift */
            phr.last = phr_lead ? -1 : phr.voice;
            phr.voice = -1;
            return;
        }
        phr.cur = phr.notes[phr.i];
        phr.wait = phr.lens[phr.i];
        /* SILENCE: a note inside the phrase left out (its time kept) */
        phr_rest = phr.i < phr.n - 1 && !phr_rest && fxp[FX_SIL] && (int)(phr_next() % 160u) < fxp[FX_SIL];
        if (phr_rest) return;
        phrase_note(oct);
        return;
    }
    if (step % 16 || fxp[FX_HOFTEN] == 0) return;
    float act = phr_force >= 0 ? phr_force : clampf(ens_activity, 0, 1);
    uint32_t h = (uint32_t)cfg[SEED] * 0x5bd1e995u ^ (uint32_t)step * 0x27d4eb2fu;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    if ((float)(h & 1023) >= 1024.f * .6f * toward(fxp[FX_HOFTEN], md_v[MD_PHR]) * .01f * (.3f + .7f * act)) return;
    phr.rng = h | 1;
    /* it starts near the last note heard (the pulse's, the keys'), sung by the voice nearest it */
    float base = -1;
    int j = -1;
    if (heard_n) base = heard[0] - oct;
    for (int k = 0; k < voices && k < EN_N; k++) {
        if (cv[k].env < .5f || k == star.voice || k == sec.voice) continue; /* (a voice soaring as a star is not to be had) */
        if (base < 0) base = cv[k].pitch;
        if (j < 0 || absf(cv[k].pitch - base) < absf(cv[j].pitch - base)) j = k;
    }
    if (j < 0) return;
    int d = 0;
    for (int k = -14; k < 64; k++)
        if (absf(phr_pitch(k) - base) < absf(phr_pitch(d) - base)) d = k;
    if (!mot.valid || mot.seed != cfg[SEED]) mot_make();
    mot_evolve();
    int role = (step / 64) % 4; /* the form's four-bar parts: statement, sequence, question, answer */
    if (role == 1) d += 1;
    int n = 3 + (fxp[FX_HLEN] * 4 + 50) / 100;
    float span = 4.f + (fxp[FX_HRANGE] * 8 + 50) / 100, lo = phr_pitch(d), hi = lo;
    int c[2] = {0, 0}; /* the answer: the last three heard's steps, turned over */
    if (heard_n >= 3) {
        int a = heard[1] - heard[2], b = heard[0] - heard[1];
        c[0] = a > 0 ? -1 : a < 0 ? 1 : 0;
        c[1] = b > 0 ? -1 : b < 0 ? 1 : 0;
    }
    int ds[7] = {d};
    phr.notes[0] = phr_pitch(d);
    for (int q = 1; q < n; q++) {
        int m = mot.step[q - 1], st = m < 0 ? -m : m;
        /* the question: the motif or its inversion, whichever climbs; the answer the one that falls */
        int flip = (role == 2 && mot_rise(n) < 0) || (role == 3 && mot_rise(n) > 0);
        int dir = (m > 0) != flip ? 1 : -1;
        if (q <= 2 && c[q - 1] && (float)(phr_next() & 1023) < 1024.f * fxp[FX_HANSWER] * .01f) dir = c[q - 1];
        int e = d + dir * st;
        for (int t = 0; t < 3; t++) { /* within RANGE's span: turned back, a smaller step, or held */
            float x = phr_pitch(e);
            if (maxf(hi, x) - minf(lo, x) <= span) break;
            e = t == 0 ? d - dir * st : t == 1 ? d - dir : d;
        }
        if (q == n - 1) { /* the last note on a tone of the chord, if that stays within the span */
            int f = chord_tone(e, d, e > d ? 1 : e < d ? -1 : dir);
            float x = phr_pitch(f);
            if (maxf(hi, x) - minf(lo, x) <= span || f == e) e = f;
            else {
                for (int g = e - 3; g <= e + 3; g++) {
                    float y = phr_pitch(g);
                    if (is_chord_tone(g) && maxf(hi, y) - minf(lo, y) <= span) {
                        e = g;
                        break;
                    }
                }
            }
        }
        d = ds[q] = e;
        phr.notes[q] = phr_pitch(d);
        lo = minf(lo, phr.notes[q]);
        hi = maxf(hi, phr.notes[q]);
    }
    /* the rhythm: the motif's, the last note held; settled music (low tension) a little slower */
    float ten = pul_force >= -1 ? pul_force : clampf(ens_tension, -1, 1);
    for (int q = 0; q < n; q++) {
        int L = q == n - 1 ? mot.len[6] : mot.len[q];
        phr.lens[q] = (uint8_t)(ten < -.3f && L < 8 ? L + 2 : L);
    }
    phr.voice = j;
    phr.n = n;
    phr.i = 0;
    phr_rest = 0;
    if (fxp[FX_VARY]) phrase_vary(ds);
    n = phr.n;
    if (fxp[FX_SECOND]) second_begin(ds, voices);
    phr.cur = phr.notes[0];
    phr.wait = phr.lens[0];
    phrase_note(oct);
#ifdef PUL_LOG
    if (phr_logn < PHR_LOGN) {
        struct phr_entry *e = &phr_log[phr_logn];
        e->t = pul_t;
        e->voice = j;
        e->n = n;
        e->hn = heard_n;
        for (int k = 0; k < 3; k++) e->h[k] = heard[k];
        for (int k = 0; k < n; k++) e->notes[k] = phr.notes[k] + oct, e->lens[k] = phr.lens[k];
        e->root = cfg[ROOT];
        e->chord = cfg[CHORD];
    }
    phr_logn++;
#endif
}
volatile uint32_t morph_eprof[5];
volatile uint32_t morph_emax[4]; /* the longest: a step's work, a control tick, a voice reassignment, a timbre reset */
#define EMAX(k, t) do { if (eclk) { uint32_t d_ = eclk() - (t); if (d_ > morph_emax[k]) morph_emax[k] = d_; } } while (0) /* the load readout's look inside: before the voices, the voices, after; voice-samples */
/* A run of up to ENS_RUN samples, from this one to the next control tick, the block's end or n: what moves slowly is worked
 * out once, each voice plays the run through with its state at hand (memory is the slowest thing the FM-1 has), and the voices
 * are summed before what they share (the sends, the dry level). The outputs come cleared; returns how many it made. */
#define ENS_RUN 16
static struct { /* (not on the stack: an interrupt's is small, and the render is never in two places at once) */
    float gv[ENS_RUN], own[ENS_RUN];                /* the ensemble's gain, its dry level */
    float sL[ENS_RUN], sR[ENS_RUN], sZ[ENS_RUN];    /* its voices summed, before what they share */
    float ib[4][ENS_RUN];                           /* the illusions' bus: leading ears, lagging ones */
    float z[ENS_RUN], env[ENS_RUN], pa[ENS_RUN], br[ENS_RUN]; /* a voice: its sound, envelope, strike, brightness */
} erun;
ENS_RAM static int convergence_render(int n, float *L, float *R, float *sl, float *srout, float *rev)
{
    int m = n < ENS_RUN ? n : ENS_RUN;
    uint32_t (*const eclk)(void) = morph_eclock;
    uint32_t et0 = eclk ? eclk() : 0;
#ifdef PUL_LOG
    pul_t++;
#endif
    int active = -1;
    for (int l = 0; l < 4; l++)
        if ((cfg[MASK] & (1 << l)) && lp[l][GEN] == 9 && lp[l][MODE] == 1) {
            active = l;
            break;
        }
    if (active >= 0 && active != cv_layer) {
        if (cv_gain < .0005f) {
            cv_layer = active;
            cv_assigned = 0;
            cv_key = -1;
        } else
            active = -1;
    }
    int on = active >= 0 && active == cv_layer && cfg[RUN] && !(fxmask & (1 << 10));
    if (!on && phr.voice >= 0) { /* (stopped or muted: the phrase breaks off, its voice back to the drift) */
        phr.last = phr.voice;
        phr.voice = -1;
    }
    if (!on) star.voice = sec.voice = -1;
    const float gto = on ? 1.f : 0.f, gdiv = 1 + sr * (on ? .25f : .6f);
    const int silent = cv_gain == 0;
    cv_gain += (gto - cv_gain) / gdiv;
    if (cv_gain < .00001f && !on) {
        cv_gain = 0;
        if (!keys_live() && !(cv_arp && arp_n)) { /* (the keys sound with the ensemble silent: stopped) */
#ifdef PUL_LOG
            pul_t += (silent ? n : m) - 1;
#endif
            return silent ? n : m;
        }
    }
    if (cv_layer < 0) return m;
    int j0 = cv_gain > 0 ? 0 : EN_N; /* the ensemble's voices, or (silent) the keys' alone */
    int *p = lp[cv_layer];
    int voices = bound(p[HITS], 2, cv_cap);
    int timbre = bound(p[MACHINE], 0, 15);
    if (cv_play < 0) cv_play = timbre;
    const float tstep = 1.f / (.006f * sr);
    float tfd = 0; /* the change of timbre's fade, a line through the run (runs of one sample cost more than the block has) */
    if (timbre != cv_play) { /* the old timbre out over 6 ms, its successor's state cleared, then in */
        cv_tfade -= tstep, tfd = -tstep;
        if (cv_tfade <= 0) {
            cv_tfade = 0, tfd = tstep;
            cv_play = timbre;
            uint32_t er = eclk ? eclk() : 0;
            ENS_FAR(cv_timbre_reset)();
            EMAX(3, er);
            cv_tick = cv_prun = 0; /* this sample a control tick: the new timbre on its own values from its first sample */
        }
    } else if (cv_tfade < 1)
        cv_tfade = minf(1, cv_tfade + tstep), tfd = tstep;
    if (tfd != 0) m = bound((int)((tfd < 0 ? cv_tfade : 1 - cv_tfade) / tstep), 1, m); /* (to its end, not past) */
    timbre = cv_play;
    const int ens_timbre = timbre;
    const int step = ens_step; /* (the sequencer's step at this sample: core.c ens_block) */
    uint32_t es = eclk ? eclk() : 0;
    if (step != cv_step) {
        cv_step = step;
        cv_fraction = 0;
        /* (the governor short of time, under 4 ensemble voices: the pulse on them and the phrases give way first;
         * the keys, ARP's strikes among them, last) */
        int room = cv_cap >= 4;
        if ((cv_arp && arp_n && cfg[RUN]) || (room && on && j0 == 0 && fxp[FX_PLEVEL] > 0 && step >= 0))
            if (step >= 0) pulse_step(voices, p, step);
        if (room && on && j0 == 0 && step >= 0 && (fxp[FX_HOFTEN] > 0 || phr.voice >= 0)) ENS_FAR(phrase_step)(voices, p);
        if (sec.voice >= 0) second_step();
        if (!room) sec.voice = -1;
        if (room && on && j0 == 0 && step >= 0 && (fxp[FX_HOFTEN] > 0 || star.voice >= 0)) ENS_FAR(star_step)(voices, p);
        if (!room && phr.voice >= 0) phr.last = phr.voice, phr.voice = -1;
        EMAX(0, es);
    } else if (cfg[RUN])
        cv_fraction = clampf(cv_fraction + cfg[BPM] / (15.f * sr), 0, .999f);
    if (cv_arp && arp_n && !cfg[RUN]) { /* ARP, the transport stopped: the held keys pulse on its own sixteenths */
        if (arp_count <= 0) {
            pulse_step(voices, p, arp_six);
            arp_six = (arp_six + 1) & 0xfffff;
            arp_count += sr * 15.f / cfg[BPM];
        }
        const int left = (int)arp_count; /* (whole samples to the next strike) */
        m = bound(left, 1, m); /* (counted down below, once the run's length is settled) */
    } else if (!cfg[RUN]) {
        arp_six = 0;
        arp_count = 0;
    }
    float scatter = 1 - cv_cohere;
    float bright = clampf((p[INDEX] + cfg[COLOR]) * .005f + .3f * cv_cohere + .22f * md_v[MD_BRI], 0, 1.2f);
    uint32_t ec = eclk ? eclk() : 0;
    if ((cv_tick++ & 31) == 0) { /* control rate: every 32 samples */
        if (cv_keys_on) {
            int any = 0;
            for (int k = 0; k < KEY_N; k++) any |= cv[EN_N + k].kgate || cv[EN_N + k].kenv > 0 || cv[EN_N + k].kstage == 1;
            cv_keys_on = any;
        }
        cv_make_room(voices, timbre);
        ens_lfo(p);
        if (el.on) bright = clampf(bright + .6f * el.m[0], 0, 1.2f);
        cv_kbase = p[LEVEL] * .01f * (.30f + .10f * cfg[ACT] * .01f) / (1.2f + .35f * 4) * 1.6f;
        { /* (morph_key_attack_s and the others, here on the second core) */
            const int a = fxp[FX_KA], d = fxp[FX_KD], r = fxp[FX_KR];
            cv_ka = 1.f / (sr * .001f * cv_exp2(a <= 100 ? .13f * a : 13 + .02f * (a - 100)));
            cv_kd = cv_decay(sr * .01f * cv_exp2(d <= 100 ? .0964f * d : 9.64f + .03f * (d - 100)));
            cv_kr = cv_decay(sr * .001f * cv_exp2(r <= 100 ? .13f * r : 13 + .03f * (r - 100)));
        }
        cv_ks = fxp[FX_KS] * .01f;
        int span = 18 + 6 * bound(p[RATIO], 1, 8), low = 38 - (timbre == 7 ? 12 : 0);
        int key = ((((cfg[ROOT] * 8 + cfg[CHORD]) * 16 + cfg[SCALE]) * 16 + voices) * 4 + (cfg[COLOR] > 40) +
                   (cfg[COLOR] > 75)) * 128 + span;
        if (key != cv_key) {
            cv_key = key;
            uint32_t ea = eclk ? eclk() : 0;
            ENS_FAR(cv_assign)(voices, span, low);
            EMAX(2, ea);
        }
        int bars = cap_end ? cap_bars : bound(p[LENGTH], 1, 32);
        int start = cap_end ? cap_end - cap_bars * 16 : 0;
        int pos = step - start;
        if (pos < 0) pos = 0;
        cv_phase = ((pos % (bars * 16)) + cv_fraction) / (bars * 16);
        float hold = .08f + .0032f * ens_p(p, GATE);
        float arrival = .5f - hold * .5f, depart = .5f + hold * .5f;
        float coherent =
            cv_smooth((cv_phase - (arrival - .24f)) / .24f) * (1 - cv_smooth((cv_phase - depart) / .30f));
        { /* the director's pull together or apart; TENSION keeps them from quite meeting (the hands, below, override) */
            const float c = md_v[MD_COH], t = md_v[MD_TENS];
            coherent += c > 0 ? (1 - coherent) * c : coherent * c;
            if (t > 0) coherent *= 1 - .35f * t;
        }
        if (!cap_end) {
            if (cfg[NOTE_A]) coherent = (cfg[NOTE_A] - 1) * .01f;
            if (cv_override == 2)
                coherent = 0;
            else if (cv_override == 1 || cfg[FREEZE] || (fxmask & (1 << 4)))
                coherent = 1;
        }
        if (el.on) coherent = clampf(coherent + el.m[12], 0, 1);
        /* a held key pulls the voices together onto the chord it plays */
        if (!cap_end) {
            if (ens_held) coherent = maxf(coherent, .95f); /* (core.c: taken as the block began) */
            if (!cv_arp && keys_held()) coherent = maxf(coherent, .95f);
        }
        cv_cohere += (coherent - cv_cohere) * clampf(32.f / (sr * .10f), 0, 1);
        scatter = 1 - cv_cohere;
        /* the cycle's clock for the slow motions: wraps every 65536 sixteenths (2.2 h at 124 BPM; a float still
         * holds its fraction there), not every 32 bars, where every voice's breathing and sway jumped */
        float t = (float)(step % 65536) + cv_fraction;
        float rate = .5f + ens_p(p, LFO_RATE) * .03f;
        float depth = (.25f + p[LFO_DEPTH] * .043f) * (1 + (md_v[MD_TENS] > 0 ? .7f : .5f) * md_v[MD_TENS]);
        int beat = (int)(sr * 60.f / (cfg[BPM] * 32.f));
        float glide = clampf(32.f / (sr * (p[DETUNE] <= 100 ? .05f + p[DETUNE] * .02f : 2.05f * cv_exp2(.025f * (p[DETUNE] - 100)))), 0, 1);
        const float wide = el.on ? 1 + el.m[13] : 1, uni = el.on ? clampf(p[FEEDBACK] + 80 * el.m[5], 0, 100) : p[FEEDBACK];
        const float reso = el.on ? clampf(p[RESO] + 80 * el.m[10], 0, 100) : p[RESO];
        float breathe = ens_breathe(cv_layer);
        int ill = illusion_active();
        if (ill) illusion_tick(voices, scatter);
        for (int j = j0; j < EN_N + KEY_N; j++) {
            CVoice *w = &cv[j];
            int key = j >= EN_N;
            const int timbre = key && w->ktim ? w->ktim - 1 : ens_timbre;
            if (key ? !w->kgate && w->kenv <= 0 : j >= voices && w->env < .00001f) continue;
            if (!key && w->quiet && j < voices) { /* let in again: its timbre's state and its flight start clean */
                float pt = w->pitch;
                ENS_FAR(cv_voice_clear)(w, j);
                w->pitch = pt;
                w->quiet = 0;
            }
            if (!key && --w->wait <= 0) {
                cv_wander(w, p, depth);
                if (timbre == 9) { /* STRING: a wander is a pluck, harder while the voices scatter */
                    w->pluck = (.25f + .75f * scatter) * (.6f + .4f * (cv_random(w) * .5f + .5f));
                    w->plucks = (int)minf(1 / maxf(w->inc, 1e-5f), STR_N); /* one period of noise */
                }
                w->wait = (int)(beat * (.6f + 2.4f * (cv_random(w) * .5f + .5f)) / rate) + 1;
            }
            w->sway = sn(t * .02f * rate * (.67f + j * .13f) + j * .371f) * depth * .25f;
            float oct = 0;
            if (key) { /* a key: its note, tuned, with a breath of the ensemble's drift (a few cents) */
                w->pitch = w->target + .04f * scatter * w->sway;
            } else {
                w->wander += (w->wtarget - w->wander) * glide * w->speed * .6f;
                float home = w->target + (p[RANGE] == 1 || p[RANGE] == 4 ? cv_just(w->deg) * cv_cohere : 0);
                float desired = home + scatter * wide * (w->wander + w->sway);
                if (j == phr.voice && !phr_lead) /* singing a phrase: its notes, each glided into quickly */
                    w->pitch += (phr.cur - w->pitch) * .3f;
                else if (j == sec.voice && sec.on) /* the second voice */
                    w->pitch += (sec.cur - w->pitch) * .2f;
                else if (j == star.voice) /* a star: soaring up to it, slowly */
                    w->pitch += (star.cur - w->pitch) * .02f;
                else {
                    w->pitch += (desired - w->pitch) * clampf(glide * w->speed * (1 + 3 * cv_cohere), 0, 1);
                    if (j == phr.last) { /* after one: gliding back into the drift */
                        w->pitch += (desired - w->pitch) * .004f;
#ifdef PUL_LOG
                        phr_dev_dbg = absf(desired - w->pitch);
#endif
                    }
                }
                oct = 12.f * (bound(p[OCTAVE], 0, 4) - 2);
            }
            if (!key && (pul.bend[j] != 0 || pul.bendv[j] != 0)) { /* a stray: there and gliding back */
                pul.bendv[j] += (pul.bend[j] - pul.bendv[j]) * .4f;
                pul.bend[j] *= pul.bdec[j];
                if (absf(pul.bend[j]) < .002f && absf(pul.bendv[j]) < .002f) pul.bend[j] = pul.bendv[j] = 0;
                oct += pul.bendv[j];
            }
            w->inc = minf(cv_frequency(w->pitch + oct + el.semis + (timbre == 4 ? 12 : 0)) / sr, .45f);
            if (ill && !key) illusion_voice(w, j, scatter, depth);
            if (timbre == 9 || timbre == 10) { /* the octave a low voice's line plays, from its home and its widest
                                                   * wander (with DOPPLER's bend), so it holds while the voice moves */
                float lowest = 1 / (cv_frequency(w->target + oct - el.deep - (key ? .1f : 6.5f)) / sr) * (timbre == 10 ? .5f : 1);
                float f = 1;
                while (lowest / f > cv_lnn(j) - 4) f *= 2;
                w->fold = f;
            }
            if (timbre == 9) {
                float b = clampf(.5f - .45f * bright, .04f, .5f);
                float t60 = (.6f + 7.f * fxp[FX_T2] * .01f) * (1 + cv_cohere);
                float width = uni * .00055f * (.35f + .65f * scatter);
                cv_string_tune(w, 0, w->inc, b, t60);
                cv_string_tune(w, 1, w->inc * (1 + width), b, t60);
                w->se = clampf(.1f + .85f * bright, .1f, .95f); /* the excitation's colour */
            }
            if (timbre == 10) { /* TUBE: a bore of half the period (a reed tube's odd partials), its open end's loss */
                float width = uni * .00055f * (.35f + .65f * scatter);
                for (int k = 0; k < 2; k++) {
                    float n = minf(.5f / maxf(w->inc * (k ? 1 + width : 1), 1e-5f) / w->fold, cv_lnn(j) - 4);
                    w->sd[k] = n - .5f;
                }
                w->sb = clampf(.55f - .45f * bright, .08f, .55f);
                w->sg[0] = clampf(minf(bright, 1.2f) * .055f / maxf(w->inc, 1e-4f), 0, 30); /* the bell's tilt */
                /* the breath: TENSION, swelling as they meet, ragged apart */
                float want = .62f + .30f * fxp[FX_T2] * .01f + .06f * cv_cohere;
                w->se += (want - w->se) * .02f;
            }
            if (timbre == 11) { /* TABLE: the scan, pure and hollow apart, a vowel and buzz together; BRIGHT lifts it */
                float want = clampf(1.0f + 2.8f * bright + 3.0f * cv_cohere +
                                        1.4f * fxp[FX_T3] * .01f * sn(t * .004f + j * .31f),
                                    0, 6.999f);
                w->tpos += (want - w->tpos) * .05f;
            }
            if (timbre == 12) { /* PARTIALS: stretched apart (SPREAD), each its own slow swell, brighter with BRIGHT */
                static const float lg[16] = {0,     1,     1.585f, 2,     2.322f, 2.585f, 2.807f, 3,
                                             3.17f, 3.322f, 3.459f, 3.585f, 3.7f, 3.807f, 3.907f, 4};
                float roll = clampf(1.9f - 1.3f * bright, .45f, 1.9f);
                float st = .0009f * fxp[FX_T3] * .01f * (.25f + .75f * scatter), sum = 0;
                int np = 0;
                const int all = !w->np, odd = (cv_tick >> 5) & 1; /* (every other one a tick, in turn: 1.5 ms) */
                for (int k = 0; k < 16; k++) {
                    if (!all && (k & 1) != odd && k < w->np) {
                        np = k + 1;
                        sum += w->pa[k];
                        continue;
                    }
                    float h = k + 1;
                    float f = w->inc * h * (1 + st * h * h) * (1 + .004f * scatter * sn(t * .006f * (1 + .1f * k) + j + k * .37f));
                    if (f > .45f) break;
                    np = k + 1;
                    float swell = .55f + .45f * sn(t * .008f * (.7f + .11f * k) + j * .7f + k * .53f);
                    float a = cv_exp2(-roll * lg[k]) * (1 - (.3f + .6f * scatter) * swell);
                    const float a2 = f * f * 9.8696044f; /* (2 sin(pi f), exact to a hundredth of a cent) */
                    const float turn = f * 6.2831853f * (1 - a2 * (1.f / 6) * (1 - a2 * .05f * (1 - a2 * (1.f / 42) * (1 - a2 * (1.f / 72)))));
                    w->pi[k] = turn;
                    w->pa[k] = a;
                    sum += a;
                    /* the phasor kept on its circle; far off it (an LFO's leap in pitch), brought in without overshooting */
                    const float size = w->pc[k] * w->pc[k] + w->ps[k] * w->ps[k] - turn * w->pc[k] * w->ps[k];
                    const float g = size < 1.5f ? 1.5f - .5f * size : 2 / (1 + size);
                    w->pc[k] *= g;
                    w->ps[k] *= g;
                }
                w->np = np;
                w->pn = 1 / (.4f + .6f * sum);
            }
            /* the tone filter: CUTOFF, opened by BLOOM as the voices meet, tracking the pitch half way */
            float fnote = 30 + p[CUTOFF] * 1.02f + p[BLOOM] * .42f * (cv_cohere - .4f) + .5f * (w->pitch + oct - 60) + 14 * md_v[MD_BRI];
            if (el.on) fnote += 55 * el.m[4];
            float fc = minf(cv_frequency(clampf(fnote, 20, 140)), sr * .45f) / sr;
            w->tg = sn(fc * .5f) / maxf(sn(fc * .5f + .25f), .05f);   /* tan(pi fc / sr) */
            w->tr = 2.f - 1.9f * reso * .01f;                      /* 2R: 2 flat .. .1 ringing */
            w->th = 1.f / (1 + w->tr * w->tg + w->tg * w->tg);
            /* breathing: apart, each voice swells on its own; together, they swell as one */
            float own = .5f + .5f * sn(t * .011f * breathe * (.8f + .31f * j) + j * .618f);
            if (key) {
                w->amp = 1;
                w->panv = w->pan;
            } else {
                w->amp = (.55f + .45f * cv_cohere) * (1 - .55f * scatter * own);
                if ((j == phr.voice && !phr_lead) || phr.lift[j] > 0) { /* the phrase's voice stands out, then sinks back */
                    int up = j == phr.voice && !phr_lead;
                    phr.lift[j] += (up - phr.lift[j]) * (up ? .03f : .006f);
                    if (!up && phr.lift[j] < .0005f) {
                        phr.lift[j] = 0;
                        if (j == phr.last) phr.last = -1;
                    }
                    w->amp *= 1 + .4f * phr.lift[j];
                    if (up) {
                        phr_hush += (phr_rest - phr_hush) * .03f;
                        w->amp *= 1 - .8f * phr_hush;
                    }
#ifdef PUL_LOG
                    if (up || j == phr.last) phr_lift_dbg = phr.lift[j];
#endif
                }
                if (j == sec.voice || sec.lift[j] > 0) { /* the second voice, a little under the first */
                    int up = j == sec.voice && sec.on;
                    sec.lift[j] += (up - sec.lift[j]) * (up ? .03f : .006f);
                    if (!up && sec.lift[j] < .0005f) sec.lift[j] = 0;
                    w->amp *= 1 + .25f * sec.lift[j];
                }
                if (j == star.voice || star.lift[j] > 0) { /* a star shines out, then fades back */
                    int up = j == star.voice;
                    star.lift[j] += (up - star.lift[j]) * (up ? .01f : .004f);
                    if (!up && star.lift[j] < .0005f) star.lift[j] = 0;
                    w->amp *= 1 + .6f * star.lift[j];
                }
                w->panv = clampf(w->pan * (1 + .5f * scatter) + .18f * scatter * sn(t * .007f + j * .29f), -.9f, .9f);
                /* (always: an illusion turned on between two ticks finds them) */
                illusion_sides(w, clampf(w->panv * clampf(p[WIDTH] * .0167f + 1.5f * el.m[11], 0, 2) + (p[PAN] - 50) * .009f, -.95f, .95f));
            }
            /* timbre controls: formants for the choir (ah when together, a vowel of its own apart), partials */
            static const float F1[5] = {730, 570, 300, 530, 270}, F2[5] = {1090, 840, 870, 1840, 2290};
            float vw = clampf(scatter * (2.f + 2.f * sn(t * .009f * (.7f + .23f * j) + j * .5f)), 0, 3.999f);
            int vi = (int)vw;
            float vf = vw - vi, k = 6.2831853f / sr;
            w->f1 = clampf((F1[vi] + (F1[vi + 1] - F1[vi]) * vf) * (1 + .15f * bright) * k, .005f, .9f);
            w->f2 = clampf((F2[vi] + (F2[vi + 1] - F2[vi]) * vf) * (1 + .15f * bright) * k, .005f, .9f);
            w->fmix = clampf(cv_frequency(w->pitch) * (2.5f + 9.f * bright) * k, .01f, .95f);
            for (int h = 0; h < 3; h++)
                w->part[h] = (.45f - .1f * h) * (1 + .6f * scatter * sn(t * .013f * (1 + h + j * .2f) + h + j));
            float chance = (.0006f + p[MUTATION] * .0001f) * scatter * scatter * 44100.f / sr;
            if (!key && cv_random(w) * .5f + .5f < chance) w->burst = .4f + .6f * absf(cv_random(w));
        }
        EMAX(1, ec);
        bright = clampf((p[INDEX] + cfg[COLOR]) * .005f + .3f * cv_cohere + .22f * md_v[MD_BRI], 0, 1.2f);
    }
    const int at = (cv_tick - 1) & 15; /* (a control tick lasts two runs) */
    m = m < 16 - at ? m : 16 - at;
    cv_tick += (uint32_t)(m - 1);
    if (cv_arp && arp_n && !cfg[RUN]) arp_count -= (float)m;
#ifdef PUL_LOG
    pul_t += m - 1;
#endif
    const float tf0 = cv_tfade;
    cv_tfade += (float)(m - 1) * tfd;
    if (cfg[RUN])
        for (int i = 1; i < m; i++) cv_fraction = clampf(cv_fraction + cfg[BPM] / (15.f * sr), 0, .999f);
    float grit = p[MUTATION] * .01f;
    const float uni = el.on ? clampf(p[FEEDBACK] + 80 * el.m[5], 0, 100) : p[FEEDBACK];
    const float reso = el.on ? clampf(p[RESO] + 80 * el.m[10], 0, 100) : p[RESO];
    const float echo = el.on ? clampf(p[DELAY] + 100 * el.m[6], 0, 100) : p[DELAY]; /* (0 .. 100) */
    const float room = el.on ? clampf(p[REVERB] + 100 * el.m[7], 0, 100) : p[REVERB];
    float width = uni * .00055f * (.35f + .65f * scatter);
    static const float tg[16] = {1.15f, .85f, .62f, .95f, 1.05f, .75f, .62f, .5f,
                                 .75f, 3.4f, .85f, .95f, .85f, .75f, .8f, 1.55f}; /* GRAIN, STRING, TUBE, TABLE, PARTIALS,
                                                                          * XENAKIS, FOLD, FM6 */
    float drive = p[DRIVE] * .01f, spread = p[WIDTH] * .0167f;
    int filter = p[CUTOFF] < 100 || p[BLOOM] > 0 || p[RESO] > 0 || el.on;
    if (el.on) {
        drive = minf(drive + el.up[8], 1.2f);
        spread = clampf(spread + 1.5f * el.m[11], 0, 2);
    }
    /* what glides from sample to sample: the ensemble's gain, its dry level, an LFO's level and side */
    float *const gv = erun.gv, *const own = erun.own;
    const float ga0 = el.ga, gad = el.on ? el.gd : 0, pa0 = el.pa, pad = el.on ? el.pd : 0;
    {
        const float lev = p[LEVEL] * .01f * (.30f + .10f * cfg[ACT] * .01f) / (1.2f + .35f * voices) * tg[timbre];
        const float dry = send_dry(echo * .01f, room * .01f);
        for (int i = 0; i < m; i++) {
            if (i) cv_gain += (gto - cv_gain) / gdiv;
            own[i] = ens_dry += (dry - ens_dry) * .003f;
            el.ga += gad, el.pa += pad;
            gv[i] = lev * (tf0 + (float)i * tfd) * cv_gain * el.ga;
        }
        il.vg = gv[m - 1];
    }
    int ill = illusion_active();
    /* the keys: as loud as a voice of the ensemble at its fullest, whether the ensemble sounds or not; their
     * envelope's steps (attack linear, decay and release exponential: to -40 dB in their times) */
    const float kall = cv_kbase * tg[timbre]; /* (a key in the ensemble's timbre; one in its own: below) */
    float ka = cv_ka, kd = cv_kd, kr = cv_kr, ks = cv_ks;
    /* the pulse: the struck voice stands out, the rest of the fabric recedes (LEVEL); 0: not a sample changed */
    int pon = fxp[FX_PLEVEL] > 0 && j0 == 0 && !fxp[FX_LSND]; /* (on an instrument of its own: nothing recedes) */
    float pduck = .5f * fxp[FX_PLEVEL] * .01f, pse = maxf(fxp[FX_SPE], echo) * .01f, psh = maxf(fxp[FX_SPH], room) * .01f; /* (the layer's DELAY and REVERB: the least of each) */
    float pmk = 1 / (1 - .95f * pduck); /* (made up: the fabric as loud as without the pulse, the strikes above it) */
    float pg0 = (1 - pduck) * pmk; /* (the unstruck gain; the strikes' sends, summed) */
    float *const sL = erun.sL, *const sR = erun.sR, *const sZ = erun.sZ;
    float(*const ib)[ENS_RUN] = erun.ib;
    for (int i = 0; i < m; i++) sL[i] = sR[i] = sZ[i] = 0;
    if (ill)
        for (int i = 0; i < m; i++) ib[0][i] = ib[1][i] = ib[2][i] = ib[3][i] = 0;
    uint32_t et1 = eclk ? eclk() : 0;
    if (eclk) morph_eprof[0] += et1 - et0;
    for (int j = j0, jend = cv_keys_on ? EN_N + KEY_N : EN_N; j < jend; j++) {
        CVoice *w = &cv[j];
        const int key = j >= EN_N;
        const int timbre = key && w->ktim ? w->ktim - 1 : ens_timbre;
        if (key && !w->kgate && w->kenv == 0 && w->kstage != 1) continue; /* (an idle key voice: nothing to do) */
        float *const z = erun.z, *const env = erun.env, *const pa = erun.pa, *const br = erun.br;
        const float bright0 = !key && phr.lift[j] > 0 ? bright + .2f * phr.lift[j] : bright;
        const int struck = pon && !key && (pul.atk[j] || pul.art[j] > 0);
        for (int i = 0; i < m; i++) br[i] = bright0;
        if (struck) {
            float art = pul.art[j];
            for (int i = 0; i < m; i++) {
                if (pul.atk[j]) {
                    art += pul.ainc[j];
                    if (art >= 1) art = 1, pul.atk[j] = 0;
                } else {
                    art *= pul.adec[j];
                    if (art < .0001f) art = 0; /* (spent: no more work for it) */
                }
                pa[i] = pul.pk[j] * art;
                br[i] += .4f * pa[i]; /* a strike brighter */
            }
            pul.art[j] = art;
        }
        int c = 0; /* how many samples of the run it sounds */
        if (key) {
            float e = w->kenv;
            for (; c < m; c++) {
                if (w->kpulse) { /* struck by the pulse: up in 3 ms, then the pulse's decay */
                    if (w->kstage == 1) {
                        e += w->kainc;
                        if (e >= 1) e = 1, w->kstage = 2;
                    } else
                        e *= w->kdec;
                } else if (!w->kgate) {
                    e *= kr;
                    w->kstage = 0;
                } else if (w->kstage == 1) {
                    e += ka;
                    if (e >= 1) e = 1, w->kstage = 2;
                } else
                    e = ks + (e - ks) * kd;
                if (e < (cv_share ? .0004f : .00001f) && !w->kgate && w->kstage != 1) { /* (the FM-1: -68 dB, its time given back) */
                    e = 0;
                    break;
                }
                env[c] = e;
            }
            w->kenv = e;
            if (!c) continue;
            w->env = env[c - 1];
            cv_key_timbre = timbre;
        } else {
            const int aside = cv_out >> j & 1;
            const float target = j < voices && !aside ? 1.f : 0.f, least = aside ? .0004f : .00001f;
            /* (a voice the governor shed goes in 10 ms: its time is what was short; one making room for a key, 8) */
            const float ek = 1 / (1 + sr * (aside ? .008f : j >= cv_cap ? .01f : .12f));
            float e = w->env;
            for (; c < m; c++) {
                e += (target - e) * ek;
                if (e < least) {
                    e = 0;
                    w->quiet = j >= voices; /* (shed: the next time it is let in, it starts clean) */
                    break;
                }
                env[c] = e;
            }
            w->env = e;
            if (!c) continue;
        }
        if (eclk) morph_eprof[3] += (uint32_t)c;
        const float inc = w->inc, i1 = inc * (1 + width), i2 = inc * (1 - width * .93f);
        float P = w->p, Q = w->q, U = w->r;
#define EACH for (int i = 0; i < c; i++)
#define TURN P = wrap(P + inc), Q = wrap(Q + i1), U = wrap(U + i2)
        switch (timbre) {
        case 0: { /* CHOIR: three saws, two formants */
            const float f1 = w->f1, f2 = w->f2;
            float lo1 = w->lo1, bp1 = w->bp1, lo2 = w->lo2, bp2 = w->bp2, lp = w->lp;
            EACH {
                TURN;
                const float x = (saw(P, inc) + saw(Q, i1) + saw(U, i2)) * .33f;
                lo1 += f1 * bp1;
                bp1 += f1 * (x - lo1 - .16f * bp1);
                lo2 += f2 * bp2;
                bp2 += f2 * (x - lo2 - .20f * bp2);
                lp += .08f * (x - lp);
                z[i] = .32f * bp1 + .22f * bp2 + .45f * lp;
            }
            w->lo1 = lo1, w->bp1 = bp1, w->lo2 = lo2, w->bp2 = bp2, w->lp = lp;
            break;
        }
        case 1: { /* GLASS: FM pairs at 7:2, a sub partner; the index opens as they scatter */
            const float open = .45f * (.4f + .6f * scatter), i3 = inc * 3.5f;
            float s = w->s, lp = w->lp;
            EACH {
                TURN;
                s = wrap(s + i3);
                const float x = sn(s), idx = .10f + br[i] * open;
                lp += .35f * (sn(P + idx * x) + .7f * sn(Q + idx * .6f * x) + .5f * sn(U) - lp);
                z[i] = lp * .6f;
            }
            w->s = s, w->lp = lp;
            break;
        }
        case 2: { /* ORGAN: drifting partials on the centre, pure unison partners */
            const float p0 = w->part[0], p1 = w->part[1], p2 = w->part[2];
            EACH {
                TURN;
                z[i] = .45f * (sn(P) + p0 * sn(2 * P) + p1 * sn(3 * P) + p2 * sn(5 * P) + .55f * (sn(Q) + sn(U)));
            }
            break;
        }
        case 3: { /* BOWED: saws and bow noise through a resonant low-pass that follows the pitch */
            const float f = w->fmix;
            float lo1 = w->lo1, bp1 = w->bp1;
            EACH {
                TURN;
                const float x = (saw(P, inc) + saw(Q, i1) + saw(U, i2)) * .33f + .10f * cv_noise1(w);
                lo1 += f * bp1;
                bp1 += f * (x - lo1 - .5f * bp1);
                z[i] = lo1 * .8f;
            }
            w->lo1 = lo1, w->bp1 = bp1;
            break;
        }
        case 4: { /* VAPOR: noise rung at the pitch (an octave up), a breath of sine under it */
            const float f = clampf(inc * 6.2831853f, .002f, .9f);
            float lo1 = w->lo1, bp1 = w->bp1;
            EACH {
                TURN;
                const float x = cv_noise1(w);
                lo1 += f * bp1;
                bp1 += f * (x - lo1 - .025f * bp1);
                z[i] = .16f * bp1 + .30f * sn(U);
            }
            w->lo1 = lo1, w->bp1 = bp1;
            break;
        }
        case 5: { /* SHIMMER: octaves and the twelfth, glittering apart */
            const float a3 = .3f * (.5f + .5f * scatter), a4 = .22f * w->part[0] * 2;
            EACH {
                TURN;
                z[i] = .55f * (sn(P) + .5f * sn(2 * Q) + a3 * sn(3 * U) + a4 * sn(4 * P));
            }
            break;
        }
        case 6: { /* REED: two pulse waves, the width breathing */
            const float pw = .5f + .35f * w->part[1], f = w->fmix * .5f;
            float lp = w->lp;
            EACH {
                TURN;
                lp += f * (saw(P, inc) - saw(wrap(P + pw), inc) + saw(Q, i1) - saw(wrap(Q + pw), i1) - lp);
                z[i] = lp * .45f;
            }
            w->lp = lp;
            break;
        }
        case 7: { /* ABYSS: an octave under, the fifth above, saturated */
            float s = w->s;
            EACH {
                TURN;
                s = wrap(s + i2 * .5f);
                const float u = sn(s);
                z[i] = soft(1.4f * (sn(P) + .9f * u + .3f * sn(3 * Q) + .2f * sn(2 * P + .3f * u)));
            }
            w->s = s;
            break;
        }
        case 8: /* GRAIN */
            EACH {
                TURN;
                w->p = P;
                z[i] = cv_grain(w, inc, i1, scatter, br[i], key ? 3 : 5);
            }
            break;
        case 9: { /* STRING: two strings (the centre and a unison partner), plucked at each wander, bowed under */
            const float bow = .30f * (.3f + .7f * cv_cohere); /* the bow, stronger as they meet */
            EACH {
                TURN;
                float e = bow * cv_noise1(w);
                if (w->plucks > 0) {
                    w->plucks--;
                    e += w->pluck * cv_noise1(w);
                }
                w->lp += w->se * (e - w->lp); /* the excitation, as bright as the string */
                z[i] = .5f * (cv_string(w, 0, w->lp) + .7f * cv_string(w, 1, w->lp * .8f));
                w->sw = w->sw + 1 < cv_lnn(j) ? w->sw + 1 : 0;
            }
            break;
        }
        case 10: { /* TUBE: two bores (the centre, a unison partner), each blown through a reed */
            const float sb = w->sb, bell = w->sg[0], bk = 1 / (1 + .25f * bell * inc * 6.2831853f);
            const int nl = cv_lnn(j);
            int sw = w->sw;
            float lp = w->lp;
            EACH {
                TURN;
                float z2[2];
                const float breath = w->se * (1 + (.04f + .16f * scatter) * (.5f + .5f * minf(br[i], 1)) * cv_noise1(w));
                for (int k = 0; k < 2; k++) {
                    const float d = w->sd[k];
                    const int di = (int)d;
                    const float fr = d - di;
                    int16_t *ln = cv_ln(j, k);
                    int a = sw - di;
                    if (a < 0) a += nl;
                    const int b = a - 1 < 0 ? a - 1 + nl : a - 1;
                    const float y = (ln[a] + (ln[b] - ln[a]) * fr) * (1.f / 8192);
                    const float refl = -.95f * ((1 - sb) * y + sb * w->sy[k]);
                    w->sy[k] = y;
                    const float pd = refl - breath, reed = clampf(.7f - .3f * pd, -1, 1);
                    ln[sw] = (int16_t)(clampf(breath + pd * reed, -3.99f, 3.99f) * 8192);
                    z2[k] = y;
                }
                sw = sw + 1 < nl ? sw + 1 : 0;
                const float x = .6f * (z2[0] + .6f * z2[1]);
                z[i] = (x + bell * (x - lp)) * bk; /* BRIGHT: what the bell radiates, the pressure's change (scaled to the pitch) */
                lp = x;
            }
            w->sw = sw, w->lp = lp;
            break;
        }
        case 11: { /* TABLE: the centre scanning between two shapes, the partners on the nearer one */
            const int a = (int)w->tpos;
            const float f = w->tpos - a;
            const int b = a + (f > .5f);
            EACH {
                TURN;
                const float x = cv_table(a, P);
                z[i] = .55f * (x + (cv_table(a + 1, P) - x) * f + .5f * (cv_table(b, Q) + cv_table(b, U)));
            }
            break;
        }
        case 12: { /* PARTIALS: up to 16 sines, each a phasor turned a step a sample (phasors of its own: no TURN) */
            if (at == 0 || !(cv_prun >> j & 1)) { /* ... to the end of these 16, sine by sine */
                float *const o = cv_pout[j];
                const float pn = w->pn;
                for (int i = at; i < 16; i++) o[i] = 0;
                for (int k = 0; k < w->np; k += 3) { /* three at once, each at its level while it runs; past the last: silent */
                    const int k2 = k + 1 < w->np, k3 = k + 2 < w->np;
                    const float t1 = w->pi[k], a1 = w->pa[k] * pn, t2 = k2 ? w->pi[k + 1] : 0, a2 = k2 ? w->pa[k + 1] * pn : 0;
                    const float t3 = k3 ? w->pi[k + 2] : 0, a3 = k3 ? w->pa[k + 2] * pn : 0;
                    float c1 = w->pc[k] * a1, s1 = w->ps[k] * a1, c2 = k2 ? w->pc[k + 1] * a2 : 0, s2 = k2 ? w->ps[k + 1] * a2 : 0;
                    float c3 = k3 ? w->pc[k + 2] * a3 : 0, s3 = k3 ? w->ps[k + 2] * a3 : 0;
                    for (int i = at; i < 16; i++) {
                        o[i] += s1 + s2 + s3;
                        c1 -= t1 * s1, c2 -= t2 * s2, c3 -= t3 * s3;
                        s1 += t1 * c1, s2 += t2 * c2, s3 += t3 * c3;
                    }
                    const float b1 = 1 / a1;
                    w->pc[k] = c1 * b1, w->ps[k] = s1 * b1;
                    if (k2) {
                        const float b2 = 1 / a2;
                        w->pc[k + 1] = c2 * b2, w->ps[k + 1] = s2 * b2;
                    }
                    if (k3) {
                        const float b3 = 1 / a3;
                        w->pc[k + 2] = c3 * b3, w->ps[k + 2] = s3 * b3;
                    }
                }
                cv_prun |= 1u << j;
            }
            if (at + c == 16) cv_prun &= ~(1u << j); /* (all played) */
            EACH z[i] = cv_pout[j][at + i];
            break;
        }
        case 13: /* XENAKIS: the cycle drawn through breakpoints that wander a step each cycle */
            EACH {
                TURN;
                if (P < w->xl) { /* a new cycle */
                    float walk = (.01f + .30f * fxp[FX_T3] * .01f) * (.05f + .95f * scatter);
                    cv_gendy(w, walk, 6 + (int)(6.99f * minf(br[i], 1)));
                }
                w->xl = P;
                while (w->xk < w->xn - 1 && P >= w->xe[w->xk]) w->xk++;
                const int k = w->xk;
                const float start = k ? w->xe[k - 1] : 0;
                w->lp += clampf(.08f + .6f * br[i] + .3f * scatter, .05f, .95f) * (w->xa[k] + w->xs[k] * (P - start) - w->lp); /* (rawer apart) */
                z[i] = .8f * w->lp;
            }
            break;
        case 14: { /* FOLD: a sine and a saw folded over and over (DENSITY, BRIGHT, wilder apart), then smoothed */
            const float t1 = 2.5f * fxp[FX_T1] * .01f, open = .5f + .5f * scatter;
            float lp = w->lp;
            EACH {
                TURN;
                const float x = .7f * sn(P) + .3f * saw(Q, i1);
                const float g = 1.2f + (3.f * minf(br[i], 1.2f) + t1) * open;
                float u = x * g * .25f + .25f; /* a triangle fold: period 4 in x */
                u -= (float)(int)u - (u < 0);
                lp += clampf(.25f + .7f * br[i], .1f, .95f) * (1 - 4 * absf(u - .5f) - lp);
                z[i] = .7f * lp;
            }
            w->lp = lp;
            break;
        }
        default: { /* FM6: three operators, the top one fed back on itself; its ratios the scene's (SEED) */
            static const float RAT[4][2] = {{2, 3}, {3.5f, 7}, {1.414f, 2.828f}, {.5f, 4}};
            const float *r = RAT[(unsigned)cfg[SEED] & 3u];
            const float ia = inc * r[0], ib_ = inc * r[1], open = .45f + .55f * scatter;
            const float fbk = .02f + .16f * fxp[FX_T2] * .01f; /* (cycles: past ~.2 the feedback turns to noise) */
            float s = w->s, o3 = w->o3, fb = w->fb;
            EACH {
                TURN;
                const float i2x = (.1f + 3.f * minf(br[i], 1.2f)) * open, i3x = .3f + 1.6f * minf(br[i], 1);
                s = wrap(s + ia);
                o3 = wrap(o3 + ib_);
                /* the modulators a parabola each (a short chain: the feedback runs sample to sample), the carrier exact */
                fb = cv_psin(o3 + fbk * fb + 1);
                z[i] = .8f * sn(P + i2x * cv_psin(s + i3x * fb + 2) + 4);
            }
            w->s = s, w->o3 = o3, w->fb = fb;
            break;
        }
        }
        w->p = P, w->q = Q, w->r = U;
        if (w->burst > .0001f) { /* a burst of grain */
            const float fall = 1.f - 1.f / (sr * (.03f + .10f * grit)), much = scatter * (.15f + .85f * grit);
            float u = w->burst;
            EACH {
                if (u <= .0001f) break; /* (spent: no more numbers drawn, the voice's next notes come of the same ones) */
                const float t = u * much * cv_noise1(w);
                u *= fall;
                z[i] = z[i] * (1 - .5f * u * scatter) + t * .3f;
            }
            w->burst = u > .0001f ? u : 0;
        }
        if (drive > .001f) {
            const float up = 1 + 6.f * drive, down = 1 / (1 + 1.6f * drive);
            EACH z[i] = soft(z[i] * up) * down;
        }
        if (filter) {
            const float tg_ = w->tg, th = w->th, damp = w->tr + tg_, ring = .35f * reso * .01f;
            float t1 = w->t1, t2 = w->t2;
            EACH {
                const float hp = (z[i] - damp * t1 - t2) * th, bh = tg_ * hp, bp = bh + t1, bl = tg_ * bp, lo = bl + t2;
                t1 = bh + bp;
                t2 = bl + lo;
                z[i] = lo + ring * bp;
            }
            w->t1 = t1, w->t2 = t2;
        }
        const float pan0 = w->panv * spread + (p[PAN] - 50) * .009f;
        if (key) { /* the keys: straight out (not through the illusions), their own sends */
            const float g = w->kvel * (w->ktim ? cv_kbase * tg[timbre] * (timbre == 9 ? .4f : 1.f) : kall), kt0 = w->ktim ? 1 : tf0, ktd = w->ktim ? 0 : tfd; /* (STRING held as a key rings far over a wander's pluck) */
            const float ke = .01f * clampf(maxf(fxp[w->kfab ? FX_SPE : FX_SKE], echo) + 100 * el.m[6], 0, 100);
            const float kh = .01f * clampf(maxf(fxp[w->kfab ? FX_SPH : FX_SKH], room) + 100 * el.m[7], 0, 100);
            EACH {
                float x = z[i] * env[i] * g * (kt0 + (float)i * ktd) * (ga0 + (float)(i + 1) * gad);
                w->klast = x;
                if (w->kstep != 0) { /* (its place taken by another timbre: no jump) */
                    w->klast = x += w->kstep;
                    w->kstep *= .992f;
                    if (absf(w->kstep) < 1e-6f) w->kstep = 0;
                }
                const float pan = clampf(pan0 + (pa0 + (float)(i + 1) * pad), -.95f, .95f), l = x * (1 - pan), r = x * (1 + pan);
                L[i] += l, R[i] += r;
                sl[i] += l * ke, srout[i] += r * ke;
                rev[i] += x * kh;
            }
            continue;
        }
        const float amp = w->amp;
        EACH z[i] *= env[i] * amp * gv[i];
        if (pon) {
            if (struck) { /* the strike's own part also to the echo and the hall (SENDS) */
                const float lside = (1 - w->panv) * pse, rside = (1 + w->panv) * pse;
                EACH {
                    const float za = z[i] * pa[i];
                    sl[i] += za * lside, srout[i] += za * rside, rev[i] += za * psh;
                    z[i] *= pg0 + pa[i] * pmk;
                }
            } else
                EACH z[i] *= pg0;
        }
        if (ill) { /* through the illusions: DOPPLER's distance, DEUTSCH's ear, HAAS's sides, then the bus */
            const float gl = w->il, gr = w->ir, dk = w->dk;
            float *const a = ib[j & 1 ? 2 : 0], *const b = ib[j & 1 ? 1 : 3]; /* (the odd voices lead on the right) */
            float dz = w->dz;
            EACH {
                const float x = il.dop > 0 ? dz += (z[i] - dz) * dk : z[i], side = x * (pa0 + (float)(i + 1) * pad); /* (an LFO on PAN on top) */
                a[i] += x * gl - side;
                b[i] += x * gr + side;
            }
            w->dz = dz;
        } else
            EACH {
                const float x = z[i], pan = clampf(pan0 + (pa0 + (float)(i + 1) * pad), -.95f, .95f);
                sL[i] += x * (1 - pan), sR[i] += x * (1 + pan);
                sZ[i] += x;
            }
#undef EACH
#undef TURN
    }
    uint32_t et2 = eclk ? eclk() : 0;
    if (eclk) morph_eprof[1] += et2 - et1;
    if (ill)
        for (int i = 0; i < m; i++) {
            il.dL = ib[0][i], il.dR = ib[1][i], il.xL = ib[2][i], il.xR = ib[3][i];
            illusion_bus(&sL[i], &sR[i]);
            sZ[i] = .5f * (sL[i] + sR[i]);
        }
    const float toe = echo * .01f, toh = room * .01f;
    for (int i = 0; i < m; i++) {
        L[i] += sL[i] * own[i], R[i] += sR[i] * own[i];
        sl[i] += sL[i] * toe, srout[i] += sR[i] * toe;
        rev[i] += sZ[i] * toh;
    }
    if (eclk) morph_eprof[2] += eclk() - et2;
    return m;
}
