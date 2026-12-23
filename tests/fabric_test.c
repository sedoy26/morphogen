/* tests/fabric_test.c: the sound fabric (ensemble.inc): the keys, the pulse, ARP, the phrases. It includes core.c
 * itself, to set the controls and read the voices.
 *   keys: played in the ensemble's timbre and tuning with their own ADSR; no clicks; MIDI on the scene's channel
 *   alike; four voices, the oldest taken; their sends; they pull the ensemble together.
 *   (`fabric_test cost`, built -O2: what a key voice costs beside an ensemble voice) */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-72s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
#define MAXS (44100 * 12)
static float bufL[MAXS], bufR[MAXS];
static int ens_layer(void)
{
    for (int l = 0; l < 4; l++)
        if (lp[l][GEN] == 9 && lp[l][MODE] == 1) return l;
    return -1;
}
/* a factory scene, the transport stopped (the ensemble silent: the keys alone), timbre t, the keys' envelope */
static int setup(int scene, int t, int a, int d, int s, int r)
{
    morph_init(44100);
    morph_scene(scene, 0);
    if (morph_get(RUN)) morph_set(62, 0);
    int l = ens_layer();
    if (t >= 0) lp[l][MACHINE] = t;
    morph_set(70 + FX_KA, a);
    morph_set(70 + FX_KD, d);
    morph_set(70 + FX_KS, s);
    morph_set(70 + FX_KR, r);
    morph_set(70 + FX_SKE, 0); /* (no sends: the keys' own sound, no hall's tail; the sends' test sets them) */
    morph_set(70 + FX_SKH, 0);
    return l;
}
static void render(int from, int n)
{
    for (int i = from; i < from + n && i < MAXS; i += 256) { /* (the last block short: every sample written) */
        int m = from + n - i < 256 ? from + n - i : 256;
        if (i + m > MAXS) m = MAXS - i;
        morph_block(m);
        const float *o = morph_audio();
        for (int k = 0; k < m; k++) {
            bufL[i + k] = o[2 * k];
            bufR[i + k] = o[2 * k + 1];
        }
    }
}
static double rms(int from, int n)
{
    double e = 0;
    for (int i = from; i < from + n; i++) e += (double)bufL[i] * bufL[i] + (double)bufR[i] * bufR[i];
    return sqrt(e / (2 * (n > 0 ? n : 1)));
}
static float step_max(int from, int n)
{
    float m = 0;
    for (int i = from + 1; i < from + n; i++) {
        float a = fabsf(bufL[i] - bufL[i - 1]), b = fabsf(bufR[i] - bufR[i - 1]);
        if (a > m) m = a;
        if (b > m) m = b;
    }
    return m;
}
static uint32_t hash(int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) {
        union {
            float f;
            uint32_t u;
        } c = {bufL[i]}, d = {bufR[i]};
        h = (h ^ c.u) * 16777619u;
        h = (h ^ d.u) * 16777619u;
    }
    return h;
}
#define BLK 256
/* ------------------------------------------------------------------------------------------------- keys --- */
static void keys_test(void)
{
    char what[112];
    /* they sound with the transport stopped, through the key voices, in the ensemble's timbre */
    setup(0, 0, 0, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 / 2);
    check("keys: a key sounds with the transport stopped (RMS)", rms(11025, 11025) > .005, rms(11025, 11025));
    int kv = 0;
    for (int k = 0; k < KEY_N; k++) kv += cv[EN_N + k].kgate;
    check("keys: ... on a key voice", kv == 1, kv);
    int same = 1;
    for (int t = 0; t < 16; t++) {
        setup(0, t, 0, 50, 50, 50);
        morph_local(60, 100);
        render(0, 44100 / 4);
        same &= cv_key_timbre == t;
    }
    check("keys: in the ensemble's timbre, every timbre (the same code)", same, cv_key_timbre);

    /* the envelope: A 0 D 50 S 50 R 50 */
    setup(0, 0, 0, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 * 2);
    double peak = 0;
    int at = 0;
    for (int b = 0; b < 44100 * 2 / BLK; b++) {
        double x = rms(b * BLK, BLK);
        if (x > peak) peak = x, at = b;
    }
    check("keys: A 0: the peak within 15 ms (ms)", at * BLK < 44100 * .015 + BLK, at * BLK / 44.1);
    double sus = rms(44100 * 3 / 2, 44100 / 4);
    {   /* against the same key at S 100 (the level the timbre's tone has at the top, past its own onset) */
        double keep[2];
        memcpy(keep, (double[2]){peak, sus}, sizeof keep);
        setup(0, 0, 0, 50, 100, 50);
        morph_local(60, 100);
        render(0, 44100 * 2);
        double full = rms(44100 * 3 / 2, 44100 / 4);
        check("keys: D 50 S 50: settles at half the full level (+-10 %)", fabs(keep[1] / full - .5) < .05, keep[1] / full);
        setup(0, 0, 0, 50, 50, 50);
        morph_local(60, 100);
        render(0, 44100 * 2);
        peak = full;
    }
    morph_local(60, 0);
    render(44100 * 2, 44100);
    double rt = 0.001 * cv_exp2(13 * .5f) * 1.5; /* R 50: 1 ms x 8000^.5 to -40 dB, with room */
    int below = 0;
    for (int b = 0; b < 44100 / BLK; b++)
        if (rms(44100 * 2 + b * BLK, BLK) < .01 * peak) {
            below = b;
            break;
        }
    check("keys: R 50: under 1 % of the peak within the release x 1.5 (s)", below > 0 && below * BLK < rt * 44100,
          below * BLK / 44100.);
    setup(0, 0, 100, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 * 3);
    check("keys: A 100: still rising late (0.5 s / 2.9 s)", rms(22050 - 2048, 2048) < .3 * rms(44100 * 3 - 4096, 2048),
          rms(22050 - 2048, 2048) / rms(44100 * 3 - 4096, 2048));
    setup(0, 0, 0, 30, 0, 50);
    morph_local(60, 100);
    render(0, 44100 * 3);
    check("keys: S 0: silent while still held", rms(44100 * 2, 44100) < .01 * peak, rms(44100 * 2, 44100) / peak);

    /* no clicks, every timbre: the largest step at the press and the release against the steady tone's */
    float worst = 0;
    for (int t = 0; t < 16; t++) {
        setup(0, t, 0, 50, 70, 0);
        render(0, 4096);
        morph_local(60, 110);
        render(4096, 44100);
        float press = step_max(4096 - 256, 2048), steady = step_max(30000, 8192);
        morph_local(60, 0);
        render(4096 + 44100, 8192);
        float rel = step_max(4096 + 44100 - 256, 4096), m = (press > rel ? press : rel) / (steady + 1e-9f);
        if (m > worst) worst = m;
    }
    check("keys: no click at A 0 / R 0, every timbre (step / steady step, worst)", worst <= 1.5f, worst);

    /* pitch: the scene's tuning, against the chord's root */
    int l = setup(0, 0, 0, 50, 50, 50);
    lp[l][RANGE] = 1; /* JUST */
    int third = 48 + cfg[ROOT] + degree(cfg[CHORD]) + 4;
    morph_local(third, 100);
    render(0, 44100 * 2);
    float lo = 1e9f, hi = -1e9f;
    int kj = -1;
    for (int k = 0; k < KEY_N; k++)
        if (cv[EN_N + k].kgate) kj = EN_N + k;
    for (int b = 0; b < 40; b++) {
        render(0, BLK * 8);
        float c = 1200.f * log2f(cv[kj].inc * 44100.f / 440.f) / 100.f + 69 - third; /* semitones off */
        if (c < lo) lo = c;
        if (c > hi) hi = c;
    }
    check("keys: JUST: the chord's third 13.7 cents flat (+-3 cents)", fabsf((lo + hi) * 50 + 13.69f) < 3, (lo + hi) * 50);
    check("keys: ... drifting at most 10 cents", (hi - lo) * 100 <= 10, (hi - lo) * 100);
    l = setup(0, 0, 0, 50, 50, 50);
    lp[l][RANGE] = 2; /* QUARTER */
    morph_local(third, 100);
    render(0, 44100);
    for (int k = 0; k < KEY_N; k++)
        if (cv[EN_N + k].kgate) kj = EN_N + k;
    float c = 1200.f * log2f(cv[kj].inc * 44100.f / 440.f) / 100.f + 69 - third;
    check("keys: QUARTER: equal temperament (cents off, within 1 + drift)", fabsf(c * 100) < 11, c * 100);

    /* MIDI on the scene's channel: the same as the panel's key; another channel: nothing */
    setup(0, 2, 0, 50, 50, 50);
    morph_local(64, 100);
    render(0, 44100);
    morph_local(64, 0);
    render(44100, 44100);
    uint32_t h1 = hash(88200);
    setup(0, 2, 0, 50, 50, 50);
    morph_midi(0x90 | cfg[CHAN], 64, 100);
    render(0, 44100);
    morph_midi(0x80 | cfg[CHAN], 64, 0);
    render(44100, 44100);
    check("keys: a MIDI note on the scene's channel sounds as the panel's key", h1 == hash(88200), 0);
    setup(0, 2, 0, 50, 50, 50);
    morph_midi(0x90 | ((cfg[CHAN] + 1) & 15), 64, 100);
    render(0, 44100 / 2);
    check("keys: ... on another channel, nothing", rms(0, 22050) < 1e-6, rms(0, 22050));

    /* four voices: a fifth key takes the oldest; all let go: silent after the release */
    setup(0, 0, 0, 50, 50, 20);
    for (int k = 0; k < 5; k++) {
        morph_local(60 + 2 * k, 100);
        render(0, 4096);
    }
    int held = 0, oldest = 0;
    for (int k = 0; k < KEY_N; k++) {
        held += cv[EN_N + k].kgate;
        oldest |= cv[EN_N + k].kgate && cv[EN_N + k].knote == 60;
    }
    check("keys: five keys, four voices held, the first one taken", held == 4 && !oldest, held);
    for (int k = 0; k < 5; k++) morph_local(60 + 2 * k, 0);
    render(0, 44100);
    check("keys: ... all let go: silent after the release", rms(44100 - 4096, 4096) < 1e-5, rms(44100 - 4096, 4096));

    /* the sends: none, no tail after the release; full, a tail (the hall) */
    double tail[2];
    for (int s = 0; s < 2; s++) {
        setup(0, 0, 0, 50, 70, 0);
        morph_set(70 + FX_SKE, s * 100);
        morph_set(70 + FX_SKH, s * 100);
        morph_local(60, 100);
        render(0, 44100);
        morph_local(60, 0);
        render(44100, 44100);
        tail[s] = rms(44100 + 13230, 22050);
    }
    check("keys: KEYS ECHO / HALL 0: no tail after the release", tail[0] < 1e-5, tail[0]);
    check("keys: ... 100: a tail", tail[1] > 1e-3, tail[1]);

    /* held keys pull the ensemble together (the transport running) */
    setup(0, 0, 0, 50, 50, 50);
    morph_set(62, 0);
    morph_set(34, 2); /* (the voices forced apart: only the key pulls) */
    render(0, 44100 * 2);
    morph_set(34, 0);
    float before = cv_cohere;
    morph_local(60, 100);
    render(0, 44100 * 2);
    snprintf(what, sizeof what, "keys: a held key pulls the voices together (coherence, from %.2f)", before);
    check(what, cv_cohere >= .9f, cv_cohere);

    /* what the phrases will answer: the last four notes heard, newest first */
    setup(0, 0, 0, 50, 50, 50);
    for (int k = 0; k < 5; k++) {
        morph_local(60 + k, 100);
        morph_local(60 + k, 0);
    }
    check("keys: the last four heard, newest first", heard_n == 4 && heard[0] == 64 && heard[3] == 61, heard[0]);

    /* without an ensemble playing, the old path (the focused layer's voice) */
    setup(0, 0, 0, 50, 50, 50);
    cfg[MASK] = 1;
    morph_local(60, 100);
    int oldpath = 0;
    for (int i = 0; i < 16; i++) oldpath |= v[i].manual == 2 && v[i].gate;
    kv = 0;
    for (int k = 0; k < KEY_N; k++) kv += cv[EN_N + k].kgate;
    check("keys: no ensemble playing: the old path, no key voice", oldpath && !kv, kv);
}
/* ns a sample of the whole engine: 8 ensemble voices in timbre t, and k keys held */
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
static double cost(int t, int keys, int silent)
{
    double r[5];
    for (int k = 0; k < 5; k++) {
        int l = setup(0, t, 0, 50, 70, 50);
        lp[l][HITS] = 8;
        morph_set(62, 0);
        if (silent) cfg[MASK] = 0;
        morph_set(34, 1); /* (the voices held together, as held keys hold them: the ensemble at its costliest) */
        for (int i = 0; i < keys; i++) morph_local(55 + 4 * i, 100);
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
static void cost_test(void) /* the device's worst load: the costliest timbre with four keys, against the costliest
                              * ensemble alone (the spec: <= 1.4x) */
{
    double worst_all = 0, worst_ens = 0;
    int wt = 0;
    for (int t = 0; t < 16; t++) {
        double base = cost(t, 0, 1), ens = cost(t, 0, 0) - base, keys = cost(t, 4, 0) - base - ens;
        printf("  (timbre %2d: an ensemble voice %.1f ns, a key voice %.1f ns)\n", t, ens / 8, keys / 4);
        if (ens > worst_ens) worst_ens = ens;
        if (ens + keys > worst_all) worst_all = ens + keys, wt = t;
    }
    char what[96];
    snprintf(what, sizeof what, "cost: the costliest with 4 keys (%d) against the costliest alone", wt);
    check(what, worst_all <= 1.4 * worst_ens, worst_all / worst_ens);
}
int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "cost"))
        cost_test();
    else
        keys_test();
    printf(fails ? "fabric: %d FAILED\n" : "fabric: all ok\n", fails);
    return fails != 0;
}
