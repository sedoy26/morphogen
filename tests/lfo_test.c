/* tests/lfo_test.c: the LFOs (two a layer) and the KEYS page's times:
 *   - with every DEPTH at 0 nothing they are set to changes a sample;
 *   - every target of the ensemble's and of a grid layer's moves the sound, by either LFO;
 *   - the shapes are what they are called, at the rate they name; one LFO moves the other's rate;
 *   - the pitch goes an octave each way at DEPTH 100; slow and fast, no click from the level or the side;
 *   - the keys' ATTACK, DECAY, RELEASE take the time the page says, 1 ms to a minute.
 * It includes core.c itself. */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-74s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
#define N (44100 * 4)
static float a[N][2], b[N][2];
static void play(float (*o)[2])
{
    for (int i = 0; i + 256 <= N; i += 256) {
        morph_block(256);
        const float *s = morph_audio();
        for (int k = 0; k < 256; k++) o[i + k][0] = s[2 * k], o[i + k][1] = s[2 * k + 1];
    }
}
static double differ(void) /* the difference over the sound, in dB */
{
    double d = 0, s = 0;
    for (int i = 0; i < N / 256 * 256; i++)
        for (int c = 0; c < 2; c++) d += (a[i][c] - b[i][c]) * (a[i][c] - b[i][c]), s += a[i][c] * a[i][c];
    return d == 0 ? -200 : 10 * log10(d / s);
}
static void ensemble(int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    morph_layer_set(3, CUTOFF, 70);
}
static void grid(int machine) /* layer 0 alone, its own steps */
{
    morph_init(44100);
    morph_scene(0, 0);
    morph_set(MASK, 1);
    morph_set(FOCUS, 0);
    morph_layer_set(0, MACHINE, machine);
    morph_layer_set(0, GEN, 0);
    morph_layer_set(0, HITS, 8);
    morph_layer_set(0, PROB, 100);
    morph_layer_set(0, LEVEL, 90);
    morph_layer_set(0, DELAY, 0);
    morph_layer_set(0, REVERB, 0);
    morph_layer_set(0, FEEDBACK, 30);
    morph_layer_set(0, LFO_DEPTH, 0);
}
static void set2(int l, int rate, int depth, int shape, int target)
{
    const int x[4] = {rate, depth, shape, target};
    for (int i = 0; i < 4; i++) morph_set(70 + FX_L2 + 4 * l + i, x[i]);
}
static void set1(int rate, int depth, int shape, int target) /* the ensemble's first */
{
    morph_set(70 + FX_ELR, rate);
    morph_set(70 + FX_ELD, depth);
    morph_layer_set(3, LFO_SHAPE, shape);
    morph_layer_set(3, LFO_TARGET, target);
}
static void go(void)
{
    if (!cfg[RUN]) morph_set(62, 0);
}
int main(void)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    static const char *const EN[14] = {"BRIGHT", "PITCH", "LEVEL", "PAN", "CUTOFF", "UNISON", "ECHO", "HALL", "DRIVE",
                                       "LFO RATE", "RESON", "WIDTH", "COHERE", "DRIFT"};
    static const char *const GR[12] = {"INDEX", "PITCH", "AMP", "PAN", "CUTOFF", "DETUNE", "ECHO", "HALL", "DRIVE",
                                       "LFO RATE", "RATIO", "FEEDBACK"};
    char t[128];
    ensemble(0), go(), play(a);
    ensemble(0), set1(170, 0, 2, 4), set2(3, 150, 0, 3, 1), go(), play(b);
    check("the ensemble, both DEPTHs 0: not a sample changed (dB)", differ() == -200, differ());
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 14; i++) {
            if (i == 9) continue; /* (below) */
            ensemble(0);
            if (k) set2(3, 150, 100, 0, i);
            else set1(150, 100, 0, i);
            go(), play(b);
            snprintf(t, sizeof t, "the ensemble, LFO %d on %s: the change over the sound (dB)", k + 1, EN[i]);
            check(t, differ() > -30, differ());
        }
    grid(2), go(), play(a);
    grid(2), set2(0, 150, 0, 3, 4), morph_layer_set(0, LFO_RATE, 77), morph_layer_set(0, LFO_TARGET, 1), go(), play(b);
    check("a grid layer, both DEPTHs 0: not a sample changed (dB)", differ() == -200, differ());
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 12; i++) {
            if (i == 9) continue;
            grid(2);
            if (k) set2(0, 150, 100, 0, i);
            else morph_layer_set(0, LFO_RATE, 130), morph_layer_set(0, LFO_DEPTH, 100), morph_layer_set(0, LFO_TARGET, i);
            go(), play(b);
            snprintf(t, sizeof t, "a grid layer, LFO %d on %s: the change over the sound (dB)", k + 1, GR[i]);
            check(t, differ() > -30, differ());
        }
    /* the shapes: turns, levels, steps, over ten seconds at 2 Hz */
    static const char *const SH[4] = {"SINE", "SQUARE", "TRI", "RANDOM"};
    for (int k = 0; k < 4; k++) {
        float last = 0, most = 0, step = 0, sum = 0;
        int up = 0;
        for (int i = 0; i < 20000; i++) {
            float x = lfo_wave(k, i * .001f);
            if (i) step = maxf(step, absf(x - last)), up += last <= 0 && x > 0;
            last = x, most = maxf(most, absf(x)), sum += x;
        }
        const int smooth = k == 0 || k == 2;
        snprintf(t, sizeof t, "%s: 20 turns, full height, %s (its largest step)", SH[k], smooth ? "never a jump" : "in steps");
        check(t, most > .95f && most < 1.001f && (k == 3 || (up >= 19 && up <= 21)) && (smooth ? step < .01f : step > .5f), step);
    }
    int steps = 0;
    for (int r = 0; r < 2; r++) { /* RANDOM follows RATE (it stepped eight times a second whatever RATE said) */
        grid(2);
        morph_layer_set(0, LFO_SHAPE, 3), morph_layer_set(0, LFO_DEPTH, 100), morph_layer_set(0, LFO_RATE, r ? 150 : 20);
        int n = 0;
        float held = 0;
        for (int i = 0; i < 44100 * 5 / 64; i++) {
            morph_block(64);
            if (absf(lfo_now[0] - held) > .02f) n++, held = lfo_now[0];
        }
        if (!r) steps = n;
        else check("RANDOM: more steps at RATE 150 than at 20 (times)", n > 3 * steps, (double)n / maxf(steps, 1));
    }
    /* one on the other's rate */
    ensemble(0), set1(130, 60, 0, 1), go(), play(a);
    ensemble(0), set1(130, 60, 0, 1), set2(3, 90, 100, 0, 9), go(), play(b);
    check("the ensemble: LFO 2 on LFO 1's RATE changes it (dB)", differ() > -20, differ());
    ensemble(0), set2(3, 130, 60, 0, 1), go(), play(a);
    ensemble(0), set2(3, 130, 60, 0, 1), set1(90, 100, 0, 9), go(), play(b);
    check("... and LFO 1 on LFO 2's (dB)", differ() > -20, differ());
    grid(2), set2(0, 90, 100, 0, 9), morph_layer_set(0, LFO_RATE, 100), morph_layer_set(0, LFO_DEPTH, 60), morph_layer_set(0, LFO_TARGET, 1);
    go(), play(b);
    grid(2), morph_layer_set(0, LFO_RATE, 100), morph_layer_set(0, LFO_DEPTH, 60), morph_layer_set(0, LFO_TARGET, 1);
    go(), play(a);
    check("a grid layer: LFO 2 on LFO 1's RATE changes it (dB)", differ() > -20, differ());
    /* PITCH at 100: an octave each way, on a held key */
    ensemble(0);
    set1(120, 100, 0, 1);
    morph_local(60, 100);
    float lo = 1e9f, hi = 0;
    for (int i = 0; i < 44100 * 6 / 32; i++) {
        morph_block(32);
        if (cv[EN_N].kenv > 0) lo = minf(lo, cv[EN_N].inc), hi = maxf(hi, cv[EN_N].inc);
    }
    check("PITCH at DEPTH 100: an octave up and down (octaves in all)", log2f(hi / lo) > 1.85f && log2f(hi / lo) < 2.15f, log2f(hi / lo));
    /* a square on the level and on the side, every extreme: no jump from a sample to the next, no bad state */
    for (int i = 2; i <= 3; i++) {
        float worst[2] = {0, 0};
        for (int k = 0; k < 2; k++) {
            ensemble(4);
            if (k) set1(140, 100, 1, i);
            go(), play(b);
            for (int s = 44100; s < N - 256; s++) worst[k] = maxf(worst[k], absf(b[s + 1][0] - 2 * b[s][0] + b[s - 1][0]));
        }
        snprintf(t, sizeof t, "a square on %s: no click (its sharpest corner over the sound's own)", EN[i]);
        check(t, worst[1] < 2 * worst[0], worst[1] / worst[0]);
    }
    int sick = 0;
    float top = 0;
    for (int tm = 0; tm < 16; tm++)
        for (int k = 0; k < 14; k += 1) {
            ensemble(0);
            morph_layer_set(3, MACHINE, tm);
            set1(200, 100, 3, k), set2(3, 200, 100, 1, (k * 5 + tm) % 14);
            morph_local(96, 127), morph_local(36, 127);
            go();
            for (int i = 0; i < 80; i++) {
                morph_block(256);
                const float *s = morph_audio();
                for (int q = 0; q < 512; q++) {
                    if (!(absf(s[q]) < 4)) sick++;
                    else top = maxf(top, absf(s[q]));
                }
            }
            sick += morph_get(67);
        }
    check("every timbre, every target, both at their fastest: sound (bad samples)", sick == 0 && top > .01f, sick);
    /* the KEYS page's times, as named and as heard */
    static const int R[7] = {0, 40, 70, 100, 130, 160, 200};
    for (int w = 0; w < 3; w++)
        for (int i = 0; i < 7; i++) {
            ensemble(0);
            morph_set(70 + FX_KA, w == 0 ? R[i] : 0);
            morph_set(70 + FX_KD, w == 1 ? R[i] : 0);
            morph_set(70 + FX_KS, w == 1 ? 0 : 100);
            morph_set(70 + FX_KR, w == 2 ? R[i] : 0);
            const float want = w == 0 ? morph_key_attack_s(R[i]) : w == 1 ? morph_key_decay_s(R[i]) : morph_key_release_s(R[i]);
            morph_local(60, 100);
            int k = -1, n = 0;
            for (int q = 0; q < KEY_N; q++)
                if (cv[EN_N + q].kgate) k = EN_N + q;
            if (k < 0) {
                check("a key taken", 0, 0);
                continue;
            }
            while (w != 0 && cv[k].kstage == 1) morph_block(4);
            float from = cv[k].kenv;
            if (w == 2) morph_block(256), from = cv[k].kenv, morph_local(60, 0);
            const int part = want > 4 ? 10 : 1; /* (a long one: its first tenth, times ten) */
            const float end = w == 0 ? 1.f / part * .9999f : from * powf(.01f, 1.f / part);
            while (n < 44100 * 9 && (w == 0 ? cv[k].kenv < end : cv[k].kenv > end)) morph_block(want < .05f ? 4 : 64), n += want < .05f ? 4 : 64;
            const double s = n / 44100. * part;
            snprintf(t, sizeof t, "KEYS: %s %d is %.3f s, heard as (s)", w == 0 ? "ATTACK" : w == 1 ? "DECAY" : "RELEASE", R[i], want);
            check(t, fabs(s - want) < .06 * want + .0025, s);
        }
    printf(fails ? "lfo: %d FAILED\n" : "lfo: all ok\n", fails);
    return fails != 0;
}
