/* tests/sound_test.c: the ensemble's sound, beside tests/engine_test.c. It includes core.c itself, to set the
 * ensemble's timbre and read its state.
 *   - the eight scenes sound exactly as before the new timbres and illusions (golden hashes of 10 s each);
 *   - what each timbre costs on this host (8 voices), the new ones against the costliest of the first eight. */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
/* the new timbres built so far (the rest still play ABYSS) */
#define NEW_TIMBRE(t) ((t) >= 8 && (t) <= 15)
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int ens_layer(void) /* the playing ensemble layer: GEN 9, MODE 1 */
{
    for (int l = 0; l < 4; l++)
        if (lp[l][GEN] == 9 && lp[l][MODE] == 1) return l;
    return -1;
}
static int pulse_off; /* (the pulse's LEVEL 0, no phrases: the scenes as they were before them) */
static void neutral(void) /* the director off, the MACROS in the middle, no second voice, silence, lanes, variations */
{
    for (int i = FX_DENS; i <= FX_VARY; i++) morph_set(70 + i, i <= FX_TENS || i == FX_DPACE || i == FX_DDEPTH ? 50 : 0);
    morph_set(70 + FX_WLEVEL, 0); /* (and no texture) */
}
static void start(int scene)
{
    morph_init(44100), morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    morph_scene(scene, 0);
    fxp[FX_KSND] = fxp[FX_LSND] = 0; /* (all in the ensemble's sound, as saved scenes from before the two are; their own: sounds_test.c) */
    neutral(); /* (they then change not a sample: the hashes are from before them) */
    if (scene == 7) morph_layer_set(3, OCTAVE, 1); /* (CONVERGENCE sounds an octave up since) */
    if (pulse_off) morph_set(70 + FX_PLEVEL, 0), morph_set(70 + FX_HOFTEN, 0); /* (and the phrases) */
    if (!morph_get(RUN)) morph_set(62, 0);
}
/* the output's bits over a stretch, with four notes played */
static uint32_t render_hash(int scene, int seconds)
{
    start(scene);
    uint32_t h = 2166136261u;
    int blocks = seconds * 44100 / 256;
    for (int b = 0; b < blocks; b++) {
        if (b == 40) morph_local(62, 100);
        if (b == 120) morph_local(62, 0);
        if (b == 300) morph_local(69, 90);
        if (b == 420) morph_local(69, 0);
        morph_block(256);
        const float *a = morph_audio();
        for (int i = 0; i < 512; i++) {
            union {
                float f;
                uint32_t u;
            } c = {a[i]};
            h = (h ^ c.u) * 16777619u;
        }
    }
    return h;
}
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
/* the ensemble's cost, ns a sample, 8 voices, in timbre t (scene 1, the median of 5 runs of 2 s, less the same
 * with the ensemble silent); t < 0: silent */
static void all_on(void);
static double engine_cost(int t, int illusions)
{
    double r[5];
    for (int k = 0; k < 5; k++) {
        start(0);
        int l = ens_layer();
        lp[l][MACHINE] = t < 0 ? 0 : t;
        lp[l][HITS] = 8;
        if (t < 0) cfg[MASK] &= ~(1 << l);
        if (illusions) all_on();
        for (int b = 0; b < 60; b++) morph_block(256);
        double a = now_ns();
        for (int b = 0; b < 2 * 44100 / 256; b++) morph_block(256);
        r[k] = (now_ns() - a) / (2. * 44100 / 256 * 256);
    }
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
            if (r[j] < r[i]) {
                double x = r[i];
                r[i] = r[j];
                r[j] = x;
            }
    return r[2];
}
static double timbre_cost(int t) { return engine_cost(t, 0) - engine_cost(-1, 0); }
/* taken at d95c028, before the new timbres and illusions */
/* (re-recorded when the ensemble's noise grain was turned down, .5 to .3: with .5 every one was as before) */
/* (re-recorded for the sound fabric: the factory scenes play the ensemble alone, the grid parts muted; then the
 * keys on their own voices, the rest bit for bit the same without them) */
/* (4 and 8 since their COSMIC form) */
/* (all of them since WAVES: the scenes made unlike each other, the echo and the hall heard; no texture in these) */
/* (since the block in passes, the ensemble on the second core: it hears the steps at their samples, the rest of what
 * the sequencer did in the block from its start) */
static const uint32_t GOLDEN_NOPULSE[8] = {0x627a80a1u, 0xeada005eu, 0x43a6959eu, 0x07772353u, 0x234af546u, 0xf812a472u, 0x431f4c78u, 0x5399424fu};
/* (re-recorded since the keys' decay and release last as long as they say, two keys being played: with the old steps
 * put back, bit for bit the hashes before) */
/* (and with the pulse, each scene's own) */
/* (since the motif phrases and the stars) */
static const uint32_t GOLDEN[8] = {0xe91b5731u, 0x54b21786u, 0x60392e40u, 0xd5f7d734u, 0xd60ab0ceu, 0x521b294fu, 0xb62c161cu, 0x57e953f5u};
static double COST_MAX;

/* the new scene values: illusions 70+6..10, the new timbres' controls 70+11..13, the ensemble's LFO 70+14, 15; timbres 0..15 */
static void controls_test(void)
{
    start(1);
    int ok = 1;
    for (int i = 6; i < 14; i++) {
        if (i == 10) continue; /* (KEYS SOUND: below) */
        morph_set(70 + i, 50);
        ok &= morph_get(70 + i) == 50;
        morph_set(70 + i, 300);
        ok &= morph_get(70 + i) == 100;
    }
    check("illusion and timbre controls take 0..100", ok, 0);
    morph_set(70 + 14, 300);
    morph_set(70 + 15, 300);
    check("the ensemble's LFO: RATE 0..200, DEPTH 0..100", morph_get(84) == 200 && morph_get(85) == 100, morph_get(84));
    morph_set(70 + 47, 50);
    check("LEAD SOUND takes 0 .. 16", morph_get(117) == 16, morph_get(117));
    morph_set(70 + 10, 50);
    check("KEYS SOUND takes 0 .. 16", morph_get(80) == 16, morph_get(80));
    int l = ens_layer();
    morph_layer_set(l, MACHINE, 15);
    check("an ensemble layer takes timbres up to 15", lp[l][MACHINE] == 15, lp[l][MACHINE]);
    morph_layer_set(l, MACHINE, 99);
    check("and no more", lp[l][MACHINE] == 15, lp[l][MACHINE]);
    morph_set(70 + 6, 80);
    morph_set(70 + 11, 10);
    morph_scene(2, 0);
    morph_block(256);
    check("a factory scene loads with the illusions off", morph_get(76) == 0 && morph_get(79) == 0, morph_get(76));
    check("and the timbre controls at 50", morph_get(81) == 50 && morph_get(83) == 50, morph_get(81));
    int f = 32 + 4 * LPARAMS + 128;
    morph_scene_set(3, f + 9, 66);
    check("a scene's DOPPLER is stored with it", morph_scene_get(3, f + 9) == 66, morph_scene_get(3, f + 9));
    check("scene fields cover 68 effect values (the fabric's 20, the director's 11, the second LFOs' 16, WAVES' 4)",
          morph_scene_get(3, f + 15) == 0 && FXP_N == 68, FXP_N);
}

/* ------------------------------------------------------------------------------------------- the illusions --- */
enum { MAXS = 44100 * 21 };
static float bufL[MAXS], bufR[MAXS];
static int blk_beat[MAXS / 256];
/* the ensemble alone (the other layers muted, no hall, no echo, no grain), held together or kept apart */
static int alone(int voices, int timbre, int hold)
{
    start(0);
    int l = ens_layer();
    cfg[MASK] = 1 << l;
    lp[l][HITS] = voices;
    lp[l][MACHINE] = timbre;
    lp[l][DELAY] = lp[l][REVERB] = lp[l][MUTATION] = 0;
    lp[l][PAN] = 50;
    fxp[HALL_MIX] = 0;
    cv_override = hold ? 1 : 2;
    return l;
}
static void render(int n)
{
    for (int i = 0; i + 256 <= n; i += 256) {
        morph_block(256);
        const float *a = morph_audio();
        for (int k = 0; k < 256; k++) {
            bufL[i + k] = a[2 * k];
            bufR[i + k] = a[2 * k + 1];
        }
        blk_beat[i / 256] = step / 4;
    }
}
static double goertzel(const float *x, int n, double f) /* amplitude of f in x[0..n) (Hann window: no leakage) */
{
    double w = 2 * 3.14159265358979 * f / 44100, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (int i = 0; i < n; i++) {
        double s0 = x[i] * (1 - cos(2 * 3.14159265358979 * i / n)) + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return 2 * sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / n;
}
static float jump(int n);
static double db(double a) { return 20 * log10(a + 1e-12); }
static double rms_of(const float *x, int n)
{
    double e = 0;
    for (int i = 0; i < n; i++) e += (double)x[i] * x[i];
    return sqrt(e / (n > 0 ? n : 1));
}

static void haas_test(void) /* an impulse through the stage: the lagging side comes HAAS x 0.3 ms later */
{
    alone(2, 0, 1);
    fxp[FX_HAAS] = 50;
    illusion_reset();
    for (int t = 0; t < 3000; t++) illusion_tick(2, 0);
    int lagA = -1, lagB = -1;
    float mA = 0, mB = 0;
    for (int n = 0; n < 2000; n++) {
        il.dL = il.xR = n == 0;            /* a voice leading on the left */
        il.xL = il.dR = n == 0 ? .5f : 0; /* and one leading on the right, at half */
        float L = 0, R = 0;
        illusion_bus(&L, &R);
        if (n > 0 && R > mA) mA = R, lagA = n;
        if (n > 0 && L > mB) mB = L, lagB = n;
    }
    double want = 50 * .3e-3 * 44100;
    check("HAAS 50: the left-led voice reaches the right ear 15 ms later (swaying 1.5)", fabs(lagA - want) <= 1.6 * 44.1, lagA / 44.1);
    check("and the right-led one the left ear", fabs(lagB - want) <= 1.6 * 44.1, lagB / 44.1);
    fxp[FX_HAAS] = 0;
    for (int t = 0; t < 3000; t++) illusion_tick(2, 0);
    check("HAAS 0: the stage is off", !illusion_active(), il.haas);
}
static void pair(double *f1, double *f2)
{
    *f1 = cv[0].inc * 44100;
    *f2 = cv[1].inc * 44100;
    if (*f1 > *f2) {
        double t = *f1;
        *f1 = *f2;
        *f2 = t;
    }
}
static void tartini_test(void)
{
    double f1, f2, a0, a1;
    alone(2, 2, 1);
    lp[ens_layer()][RATIO] = 1;
    render(44100 * 3);
    pair(&f1, &f2);
    a0 = goertzel(bufL + 44100 * 2, 44100, f2 - f1);
    alone(2, 2, 1);
    lp[ens_layer()][RATIO] = 1;
    fxp[FX_TARTINI] = 100;
    render(44100 * 3);
    a1 = goertzel(bufL + 44100 * 2, 44100, f2 - f1);
    double v1 = goertzel(bufL + 44100 * 2, 44100, f1);
    printf("  (tartini: voices %.1f and %.1f Hz, the difference %.1f Hz: %.1f dB at 0, %.1f dB at 100)\n", f1, f2,
           f2 - f1, db(a0), db(a1));
    check("TARTINI 100: the difference tone sounds (dBFS)", db(a1) > -40, db(a1));
    check("TARTINI 0: it does not (at least 30 dB less)", db(a1) - db(a0) > 30, db(a1) - db(a0));
    check("TARTINI 100: under the voices, 2..12 dB (heard, not over them)",
          db(v1) - db(a1) >= 2 && db(v1) - db(a1) <= 12, db(v1) - db(a1));
}
static void deutsch_test(void) /* each beat the two voices change ears */
{
    double f1, f2;
    alone(2, 2, 1);
    lp[ens_layer()][RATIO] = 1;
    fxp[FX_DEUTSCH] = 100;
    int n = 44100 * 6;
    render(n);
    pair(&f1, &f2);
    int flips = 0, beats = 0, prev = 0;
    for (int b = 44100 * 2 / 256; b < n / 256 - 1;) {
        int e = b;
        while (e < n / 256 - 1 && blk_beat[e] == blk_beat[b]) e++;
        if (e >= n / 256 - 1) break;
        int s0 = b * 256 + 1300, len = (e - b) * 256 - 1300; /* past the swap */
        if (len > 2048) {
            int side = goertzel(bufL + s0, len, f1) > goertzel(bufL + s0, len, f2) ? 1 : -1;
            if (prev && side != prev) flips++;
            if (prev) beats++;
            prev = side;
        }
        b = e;
    }
    check("DEUTSCH 100: the voices change ears every beat (share of beats)", beats >= 4 && flips >= beats * 8 / 10,
          beats ? (double)flips / beats : 0);
    float swapped = jump(n);
    alone(2, 2, 1);
    lp[ens_layer()][RATIO] = 1;
    render(n);
    check("and change them without a click (largest step / held still; the line leading is 1.35 up)", swapped <= 2.03f * jump(n), swapped / jump(n));
}
static void doppler_test(void)
{
    alone(4, 2, 0);
    fxp[FX_DOPPLER] = 100;
    int closer = 0, closer_up = 0, away = 0, away_down = 0, wide = 1;
    float most = 0, last[EN_N];
    for (int j = 0; j < EN_N; j++) last[j] = 0;
    for (int b = 0; b < 44100 * 8 / 256; b++) {
        morph_block(256);
        for (int j = 0; j < 4; j++) {
            float v = (cv[j].dist - last[j]) * 44100 / 256.f; /* m/s */
            last[j] = cv[j].dist;
            if (b < 200) continue;
            float bend = 12 * log2f(cv[j].dop);
            if (fabsf(bend) > most) most = fabsf(bend);
            wide &= fabsf(bend) < 1;
            if (v < -.5f) closer++, closer_up += bend > 0;
            if (v > .5f) away++, away_down += bend < 0;
        }
    }
    check("DOPPLER: a voice coming closer sounds higher (share)", closer > 50 && closer_up > closer * 9 / 10,
          closer ? (double)closer_up / closer : 0);
    check("and one going away lower (share)", away > 50 && away_down > away * 9 / 10, away ? (double)away_down / away : 0);
    check("bends under a semitone, and heard (largest, semitones)", wide && most > .1f, most);
}
static void all_on(void)
{
    for (int i = FX_HAAS; i <= FX_DOPPLER; i++) fxp[i] = 100;
}
/* the largest step between two samples (either side) over n */
static float jump(int n)
{
    float m = 0;
    for (int i = 1; i < n; i++) {
        float a = fabsf(bufL[i] - bufL[i - 1]), b = fabsf(bufR[i] - bufR[i - 1]);
        if (a > m) m = a;
        if (b > m) m = b;
    }
    return m;
}
/* WAVES (waves.inc): every texture alone, no layer sounding */
static void waves_test(void)
{
    static const char *const name[9] = {"OFF", "OCEAN", "SOLAR WIND", "PULSAR", "WHISTLERS", "AURORA", "DEEP FIELD", "GLASS RAIN", "MAGNETAR"};
    char what[96];
    for (int k = 0; k <= 8; k++) {
        start(1);
        cfg[MASK] = 0;
        fxp[FX_WAVE] = k, fxp[FX_WLEVEL] = 100, fxp[FX_WTONE] = 100, fxp[FX_WMOTION] = 70;
        render(44100 * 8); /* (the ensemble's tail gone) */
        const int n = 44100 * 15;
        render(n);
        double all = 0, top = 0;
        float a = 0, b = 0, peak = 0;
        for (int i = 0; i < n; i++) {
            const float x = bufL[i];
            a += .55f * (x - a), b += .55f * (a - b);
            all += x * x, top += (x - b) * (x - b);
            peak = fmaxf(peak, fabsf(x));
        }
        const double loud = db(sqrt(all / n) + 1e-9);
        snprintf(what, sizeof what, "WAVES %s: %s (dB)", name[k], k ? "sounds, under the clipping" : "nothing");
        check(what, k ? loud > -30 && loud < -10 && peak < .985f && !stat_sick : loud < -60, loud);
        if (k) {
            snprintf(what, sizeof what, "WAVES %s, TONE 100: no hiss (the top end against the whole, dB)", name[k]);
            check(what, db(sqrt(top / n)) - loud < -5, db(sqrt(top / n)) - loud);
        }
    }
    /* a new kind, a level to 0: faded, no step */
    start(1);
    cfg[MASK] = 0;
    fxp[FX_WAVE] = 8, fxp[FX_WLEVEL] = 100;
    float steady = 0, most = 0; /* (each kind left alone, through its own slow swells) */
    render(44100 * 6);
    for (int k = 0; k < 2; k++) {
        fxp[FX_WAVE] = k ? 6 : 8;
        render(44100 * 2);
        render(44100 * 20);
        steady = fmaxf(steady, jump(44100 * 20));
    }
    for (int k = 0; k < 6; k++) {
        if (k & 1) fxp[FX_WLEVEL] = 0;
        else fxp[FX_WAVE] = k == 2 ? 6 : 8, fxp[FX_WLEVEL] = 100;
        render(44100 * 2);
        most = fmaxf(most, jump(44100 * 2));
    }
    check("WAVES switched while sounding: no click (largest step / steady)", most <= 2.f * steady, most / steady);
    render(44100 * 4);
    check("WAVES at LEVEL 0: at rest", wv.g == 0, wv.g);
}
/* DELAY and REVERB heard (they changed nearly nothing): what the ensemble cut off leaves behind, the knob at its top
 * over the knob at 0 */
static double left_after(int id, int v)
{
    start(1);
    morph_set(70 + FX_PLEVEL, 0), morph_set(70 + FX_HOFTEN, 0);
    const int l = ens_layer();
    lp[l][DELAY] = lp[l][REVERB] = 0;
    lp[l][id] = v;
    render(44100 * 4);
    lp[l][LEVEL] = 0; /* (at once) */
    render(44100 / 10);
    render(44100);
    return db(rms_of(bufL, 44100) + 1e-6);
}
static void sends_test(void)
{
    double d = left_after(DELAY, 100) - left_after(DELAY, 0), r = left_after(REVERB, 100) - left_after(REVERB, 0);
    check("DELAY 100 over 0: what is left after the ensemble stops (dB)", d > 6, d);
    check("REVERB 100 over 0: the same (dB)", r > 6, r);
}
static void illusion_click_test(void) /* switched on and off while the voices play, per illusion */
{
    static const char *const name[4] = {"HAAS", "TARTINI", "DEUTSCH", "DOPPLER"};
    float steady = 0;
    for (int i = -1; i < 4; i++) { /* -1: the same, nothing switched */
        alone(4, 2, 0);
        render(44100);
        float most = 0;
        for (int k = 0; k < 6; k++) {
            if (i >= 0) fxp[FX_HAAS + i] = k & 1 ? 0 : 100;
            render(44100 / 2 + 1024 * (k & 1));
            float j = jump(44100 / 2);
            if (j > most) most = j;
        }
        if (i < 0) {
            steady = most;
            continue;
        }
        char what[96];
        snprintf(what, sizeof what, "%s on and off while playing: no click (largest step / steady)", name[i]);
        check(what, most <= 1.5f * steady, most / steady);
    }
}
static void illusions_all_test(void)
{
    for (int cap = 2; cap <= 8; cap += 6) {
        start(3);
        cfg[ACT] = 100;
        lp[ens_layer()][LEVEL] = 100;
        lp[ens_layer()][HITS] = 8;
        all_on();
        morph_set(61, cap);
        int bad = 0, held = 0;
        float peak = 0;
        for (int b = 0; b < 44100 * 10 / 256; b++) {
            morph_block(256);
            const float *a = morph_audio();
            for (int i = 0; i < 512; i++) {
                if (!isfinite(a[i])) bad++;
                if (fabsf(a[i]) > peak) peak = fabsf(a[i]);
                held += fabsf(a[i]) >= .979f;
            }
        }
        char what[96];
        snprintf(what, sizeof what, "every illusion at 100, %d voices allowed: finite, at the limit (share)", cap);
        check(what, !bad && peak <= .98f && held < 44100 * 10 * 2 / 1000, held / (44100. * 20));
    }
}

/* --------------------------------------------------------------------------------------- the new timbres --- */
static const char *const TNAME[16] = {"CHOIR", "GLASS", "ORGAN",    "BOWED",   "VAPOR", "SHIMMER", "REED", "ABYSS",
                                      "GRAIN", "STRING", "TUBE",    "TABLE",   "PARTIALS", "XENAKIS", "FOLD", "FM6"};
static double ref_lo = 1e9, ref_hi = 0;
static double level_of(int t, int voices, int octave, int hold, int index) /* RMS of seconds 2..6 */
{
    int l = alone(voices, t, hold);
    if (octave >= 0) lp[l][OCTAVE] = octave;
    if (index >= 0) lp[l][INDEX] = index;
    render(44100 * 6);
    return rms_of(bufL + 88200, 44100 * 4) + rms_of(bufR + 88200, 44100 * 4);
}
static double brightness(void) /* RMS of the first difference over the RMS: higher = brighter */
{
    double d = 0, e = 0;
    for (int i = 88201; i < 44100 * 6; i++) {
        double x = bufL[i] - bufL[i - 1];
        d += x * x;
        e += (double)bufL[i] * bufL[i];
    }
    return sqrt(d / (e + 1e-20));
}
static float switch_jump(int from, int to) /* the largest step while switching from -> to -> from, three times */
{
    int l = alone(4, from, 0);
    render(44100);
    float most = 0;
    for (int k = 0; k < 6; k++) {
        lp[l][MACHINE] = k & 1 ? from : to;
        render(44100 / 2);
        float j = jump(44100 / 2);
        if (j > most) most = j;
    }
    return most;
}
static uint32_t buf_hash(int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) {
        union {
            float f;
            uint32_t u;
        } a = {bufL[i]}, b = {bufR[i]};
        h = ((h ^ a.u) * 16777619u ^ b.u) * 16777619u;
    }
    return h;
}
static void timbre_checks(int t)
{
    char what[112];
    if (ref_hi == 0)
        for (int k = 0; k < 8; k++) {
            double r = level_of(k, 4, -1, 0, -1);
            if (r < ref_lo) ref_lo = r;
            if (r > ref_hi) ref_hi = r;
        }
    double r = level_of(t, 4, -1, 0, -1);
    int finite = 1;
    for (int i = 0; i < 44100 * 6; i++) finite &= isfinite(bufL[i]) && isfinite(bufR[i]);
    snprintf(what, sizeof what, "%s: finite, its level among the others' (%.3f .. %.3f)", TNAME[t], ref_lo, ref_hi);
    check(what, finite && r >= ref_lo * .5 && r <= ref_hi * 2, r);
    double lows = 1e9;
    for (int v = 2; v <= 8; v += 6)
        for (int o = 0; o <= 4; o += 4) {
            double x = level_of(t, v, o, 0, -1);
            if (x < lows) lows = x;
        }
    snprintf(what, sizeof what, "%s: sounds with 2 and 8 voices, at OCTAVE 0 and 4 (the least)", TNAME[t]);
    check(what, lows > ref_lo * .25, lows);
    float a = switch_jump(0, 0), b = switch_jump(t, t), c = switch_jump(0, t);
    snprintf(what, sizeof what, "%s: switched to and from while playing, no click (step / steady)", TNAME[t]);
    check(what, c <= 1.5f * (a > b ? a : b), c / (a > b ? a : b));
    alone(4, t, 0);
    render(44100 * 3);
    uint32_t h1 = buf_hash(44100 * 3);
    alone(4, t, 0);
    render(44100 * 3);
    snprintf(what, sizeof what, "%s: the same twice", TNAME[t]);
    check(what, h1 == buf_hash(44100 * 3), 0);
    level_of(t, 4, -1, 1, -1);
    double together = brightness();
    level_of(t, 4, -1, 0, -1);
    double apart = brightness();
    snprintf(what, sizeof what, "%s: changes as the voices scatter (brightness apart / together)", TNAME[t]);
    check(what, fabs(apart / together - 1) > .10, apart / together);
    level_of(t, 4, -1, 0, 0);
    double dull = brightness();
    level_of(t, 4, -1, 0, 100);
    double bright = brightness();
    snprintf(what, sizeof what, "%s: BRIGHT brightens it (100 / 0)", TNAME[t]);
    check(what, bright / dull > 1.10, bright / dull);
}
static int cost_only;
static void timbre_cost_check(int t)
{
    char what[96];
    double c = timbre_cost(t);
    snprintf(what, sizeof what, "%s: costs at most half more than the costliest of the first eight (%.0f ns)", TNAME[t], COST_MAX);
    check(what, c <= COST_MAX * 1.5, c); /* (all are cheaper since they render in runs, the first eight the most; on the FM-1 PARTIALS
                                          * with four keys held is 3.2 of a block's 5.8 ms) */
}

/* ------------------------------------------------------------------------------- the final review's findings --- */
static void review_test(void)
{
    /* low strings (OCTAVE 0): an octave fold decided from the voice's home, not flipping as it wanders */
    for (int t = 9; t <= 10; t++) {
        int l = alone(8, t, 0);
        lp[l][OCTAVE] = 0;
        fxp[FX_DOPPLER] = 100;
        float last[EN_N] = {0};
        int flips = 0;
        for (int b = 0; b < 44100 * 20 / 256; b++) {
            morph_block(256);
            for (int j = 0; j < 8; j++) {
                float d = cv[j].sd[0];
                if (last[j] > 0 && (d < last[j] * .7f || d > last[j] * 1.4f)) flips++;
                last[j] = d;
            }
        }
        char what[96];
        snprintf(what, sizeof what, "%s at OCTAVE 0: octave folds in 20 s (8 voices; chord changes at most)", TNAME[t]);
        check(what, flips <= 2, flips);
    }
    /* a switch: the new timbre's first samples on its own control values (TUBE's tilt is no string's loss) */
    {
        int l = alone(4, 10, 0);
        render(44100);
        lp[l][MACHINE] = 9;
        int ok = 1;
        for (int n = 0; n < 2000; n++) {
            morph_block(1);
            if (cv_play == 9)
                for (int j = 0; j < 4; j++) ok &= cv[j].sg[0] < 1 && cv[j].sg[1] < 1;
        }
        check("TUBE to STRING: the strings' losses under 1 from the first sample", ok, cv[0].sg[0]);
    }
    /* voices the governor sheds and lets back: no Doppler swoop, no old string ringing */
    {
        int l = alone(8, 9, 0);
        fxp[FX_DOPPLER] = 100;
        float steady = 0; /* the bends of voices in flight: the most a voice let in may bend */
        for (int b = 0; b < 44100 * 3 / 256; b++) {
            morph_block(256);
            for (int j = 0; j < 8 && b > 100; j++) steady = fmaxf(steady, fabsf(12 * log2f(cv[j].dop)));
        }
        lp[l][HITS] = 2;
        render(44100 * 2);
        for (int j = 2; j < 8; j++)
            for (int i = 0; i < STR_N; i++) cv_line[j][0][i] = 30000;
        lp[l][HITS] = 8;
        float most = 0;
        int stale = 0;
        for (int b = 0; b < 8; b++) {
            morph_block(256);
            for (int j = 2; j < 8; j++) most = fmaxf(most, fabsf(12 * log2f(cv[j].dop)));
            if (b == 0) /* (one block in: most of a line not yet written over) */
                for (int j = 2; j < 8; j++)
                    for (int i = 0; i < STR_N; i++) stale += cv_line[j][0][i] == 30000;
        }
        check("voices let back in: no Doppler swoop (bend / the most in flight, first 46 ms)", most <= steady * 1.05f,
              most / steady);
        check("and their strings start clean", stale == 0, stale);
    }
}

int main(int argc, char **argv)
{
    char what[96];
    cost_only = argc > 1 && !strcmp(argv[1], "cost");
    pulse_off = 1; /* (the ensemble's own sound measured: the pulse, tests/fabric_test.c's, off until the last check) */
    if (cost_only) { /* (an optimised build, no sanitizers: what costs what) */
        for (int t = 0; t < 8; t++) {
            double c = timbre_cost(t);
            if (c > COST_MAX) COST_MAX = c;
            printf("  (timbre %d %s: %.1f ns a sample)\n", t, TNAME[t], c);
        }
        for (int t = 8; t < 16; t++)
            if (NEW_TIMBRE(t)) timbre_cost_check(t);
        double mean = 0;
        for (int t = 0; t < 8; t++) mean += timbre_cost(t) / 8;
        double stage = engine_cost(0, 1) - engine_cost(0, 0);
        snprintf(what, sizeof what, "the illusions at 100 cost (ns a sample; at most .6 of a timbre, %.0f)", mean * .6);
        check(what, stage <= mean * .6, stage);
        printf(fails ? "cost: %d FAILED\n" : "cost: all ok\n", fails);
        return fails != 0;
    }
    for (int t = 8; t < 16; t++)
        if (NEW_TIMBRE(t)) timbre_checks(t);
    review_test();
    controls_test();
    haas_test();
    tartini_test();
    deutsch_test();
    doppler_test();
    waves_test();
    sends_test();
    illusion_click_test();
    illusions_all_test();
    for (int s = 0; s < 8; s++) { /* the factory scenes: the ensemble alone, the grid parts muted (the fabric) */
        start(s);
        snprintf(what, sizeof what, "scene %d: only the ensemble's layer on (mask 8)", s + 1);
        check(what, cfg[MASK] == 8, cfg[MASK]);
    }
    for (int s = 0; s < 8; s++) {
        uint32_t h = render_hash(s, 10);
        snprintf(what, sizeof what, "scene %d: no pulse, no phrases: the sound before them (hash %08x)", s + 1,
                 (unsigned)h);
        check(what, h == GOLDEN_NOPULSE[s], s + 1);
    }
    pulse_off = 0;
    for (int s = 0; s < 8; s++) {
        uint32_t h = render_hash(s, 10);
        snprintf(what, sizeof what, "scene %d: the same sound as before (hash %08x)", s + 1, (unsigned)h);
        check(what, h == GOLDEN[s], s + 1);
    }
    printf(fails ? "sound: %d FAILED\n" : "sound: all ok\n", fails);
    return fails != 0;
}
