/* tests/perf_test.c: the six effects over the mix (perf.inc: SEL + the first row and HOME). In every scene, and on the
 * keys alone, each is plainly heard, never clips, comes and goes without a click, and leaves nothing behind it; off,
 * not a sample is changed; each moves the picture. It includes core.c itself. */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
extern char *getenv(const char *);
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-78s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static const char *const NAME[PF_N] = {"DIVE", "CRUSH", "GATE", "RING", "WASH", "RADIO"};
#define BLOCKS 520 /* 3 s */
static float a[BLOCKS * 512], b[BLOCKS * 512];
static void play(int scene, int run, int mask, float *o, int from, int to)
{
    morph_perf(0);
    morph_init(44100);
    memset(&pfx, 0, sizeof pfx);
    morph_scene(scene, 0);
    if (morph_get(RUN) != run) morph_set(62, 0);
    for (int i = 0; i < 344; i++) morph_block(256); /* (2 s in) */
    if (!run) morph_local(60, 100), morph_local(67, 100);
    for (int i = 0; i < BLOCKS; i++) {
        if (i == from) morph_perf(mask);
        if (i == to) morph_perf(0);
        morph_block(256);
        memcpy(o + i * 512, morph_audio(), 512 * sizeof *o);
    }
}
/* how unlike, dB: nine bands (60 Hz .. 10 kHz) in every 12 ms, those at most 40 dB under the louder sound's own whole;
 * the mean of their differences */
static double unlike(const float *x, const float *y, int n0, int n1)
{
    double d = 0;
    int n = 0;
    static double ex[9][256], ey[9][256];
    const float *in[2] = {x, y};
    const int W = (n1 - n0) / 512 < 256 ? (n1 - n0) / 512 : 256;
    for (int k = 0; k < 9; k++) {
        const double f = 60 * pow(2, k * .92), w = 2 * M_PI * f / 44100, al = sin(w) / 3, a0 = 1 + al;
        const double b0 = al / a0, a1 = -2 * cos(w) / a0, a2 = (1 - al) / a0;
        for (int c = 0; c < 2; c++) {
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            for (int v = 0; v < W; v++) {
                double e = 0;
                for (int i = n0 + v * 512; i < n0 + v * 512 + 512; i++) {
                    const double X = in[c][2 * i] + in[c][2 * i + 1], Y = b0 * (X - x2) - a1 * y1 - a2 * y2;
                    x2 = x1, x1 = X, y2 = y1, y1 = Y, e += Y * Y;
                }
                (c ? ey : ex)[k][v] = e / 512;
            }
        }
    }
    for (int v = 2; v < W; v++) {
        double t = 0, u = 0;
        for (int k = 0; k < 9; k++) t += ex[k][v], u += ey[k][v];
        const double lo = fmax(t, u) * 1e-4 + 1e-12;
        for (int k = 0; k < 9; k++)
            if (ex[k][v] > lo || ey[k][v] > lo) d += fabs(10 * log10(fmax(ex[k][v], lo) / fmax(ey[k][v], lo))), n++;
    }
    return n ? d / n : 0;
}
static double rms(const float *x, int n0, int n1)
{
    double s = 0;
    for (int i = 2 * n0; i < 2 * n1; i++) s += (double)x[i] * x[i];
    return sqrt(s / (2 * (n1 - n0)));
}
static float step_at(const float *x, int n0, int n1)
{
    float m = 0;
    for (int i = n0; i < n1; i++) m = fmaxf(m, fabsf(x[2 * i] - x[2 * i - 2]));
    return m;
}
static uint16_t pa[180][240], pb[180][240];
int main(void)
{
    char what[96];
    double least[PF_N], quiet[PF_N], loud[PF_N], peak = 0, jump = 0, after = 0, two[PF_N][PF_N];
    int at[PF_N] = {0};
    for (int k = 0; k < PF_N; k++) least[k] = quiet[k] = 99, loud[k] = 0;
    for (int s = 0; s < 25; s++) { /* (24: scene 1 stopped, two keys held) */
        const int run = s < 24;
        play(s % 24, run, 0, a, -1, -1);
        const double r = rms(a, 44100, 88200);
        for (int k = 0; k < PF_N; k++) {
            play(s % 24, run, 1 << k, b, 100, 380);
            const double u = unlike(a, b, 30000, 95000), q = rms(b, 44100, 88200) / r;
            if (getenv("SHOW")) printf("%s%4.1f%s", k ? " " : "", u, k == 5 ? "\n" : "");
            if (u < least[k]) least[k] = u, at[k] = s + 1;
            quiet[k] = fmin(quiet[k], q), loud[k] = fmax(loud[k], q);
            for (int i = 0; i < BLOCKS * 512; i++) peak = fmax(peak, fabsf(b[i]));
            /* going in and out: no step far over the sound's own about it */
            for (int e = 0; e < 2; e++) {
                const int n = (e ? 380 : 100) * 256;
const float own = fmaxf(step_at(b, 100 * 256 + 1500, 380 * 256 - 1), step_at(a, n - 24000, n + 24000));
                jump = fmax(jump, step_at(b, n - 1, n + 1200) / (own + .002));
            }
            if (k != PF_WASH) after = fmax(after, unlike(a, b, 110000, 133000));
        }
    }
    for (int k = 0; k < PF_N; k++) {
        snprintf(what, sizeof what, "%s: heard in every scene and on the keys (dB in the bands; least in %d)", NAME[k], at[k]);
        check(what, least[k] > 3, least[k]);
        snprintf(what, sizeof what, "%s: neither lost nor leaping (its loudness, %.2f .. %.2f of the scene's)", NAME[k], quiet[k], loud[k]);
        check(what, quiet[k] > .3 && loud[k] < 2.1, loud[k]);
    }
    check("never clipping (the peak)", peak < .98, peak);
    check("in and out without a click (the step over the sound's own)", jump < 1.6, jump);
    check("nothing left behind after it (WASH's tail aside)", after < .1, after);
    static float o[PF_N][BLOCKS * 512];
    for (int k = 0; k < PF_N; k++) play(9, 1, 1 << k, o[k], 0, -1);
    double near = 9;
    for (int k = 0; k < PF_N; k++)
        for (int j = 0; j < k; j++) two[k][j] = unlike(o[k], o[j], 30000, 120000), near = fmin(near, two[k][j]);
    check("no two alike (ACID LINE; the nearest, dB)", near > 3, near);
    play(8, 1, 63, b, 0, -1);
    double p = 0;
    for (int i = 0; i < BLOCKS * 512; i++) p = fmax(p, fabsf(b[i])), fails += !(fabsf(b[i]) <= 1);
    check("all six at once: bounded, heard", p <= .98 && rms(b, 44100, 88200) > .003, p);
    morph_panic();
    check("PANIC: all off", !pf_on, pf_on);
    /* the pictures: every world's, each effect over it */
    for (int k = 0; k < PF_N; k++) {
        double small = 1e9;
        int w0 = 0;
        for (int w = 0; w < WORLD_N; w++) {
            if (w == 13 || w == 23) continue; /* (gone) */
            for (int y = 0; y < 180; y++) memcpy(pa[y], morph_row(y + 20, w, 500, 60, 50, -1, 0), 480), memcpy(pb[y], pa[y], 480);
            double d = 0, var = 0;
            for (int y = 0; y < 180; y++) {
                morph_post(y + 20, -1, k < 5 ? 1 << (11 + k) : 1 << 22, pb[y]);
                for (int x = 0; x < 240; x++) d += pa[y][x] != pb[y][x], var += x && pa[y][x] != pa[y][x - 1];
            }
            d /= 43200, var /= 43200;
            if (var > .2 && d < small) small = d, w0 = w;
        }
        snprintf(what, sizeof what, "%s: seen over every world (the dots changed; least in %d)", NAME[k], w0);
        check(what, small > .12, small);
    }
    printf(fails ? "perf: %d FAILED\n" : "perf: all ok\n", fails);
    return fails != 0;
}
