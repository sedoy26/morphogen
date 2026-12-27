/* tests/master_test.c: the mastering chain (master.inc), in every scene and on the keys: lows where there were none, no
 * scene's highs over its middle's, loudness near alike, never clipping, no click, the lows in the middle; AMOUNT 0: off.
 * cc -O1 -fsanitize=address,undefined tests/master_test.c -o t -lm && ./t */
#include <stdio.h>
#include <math.h>
#include <string.h>
char *getenv(const char *); /* (stdlib.h: its signal() is a name of graphics.inc) */
#include "../app/core.c"
#define SEC 14
#define TAIL 8
#define N (172 * SEC * 256)
static float a[2 * N], b[2 * N];
static int fails;
static void check(const char *w, int ok, double v) { printf("  %s %s (%.2f)\n", ok ? "ok" : "FAIL", w, v), fails += !ok; }
static int width = 50, hall_ = 50, echo_ = 50, warm = 0;
static void play(int s, int amount, float *o)
{
    memset(&ma, 0, sizeof ma);
    morph_init(44100);
    for (int i = 0; i < 4; i++) morph_master(i, i == 3 ? amount : 50);
    morph_master(4, width), morph_master(5, hall_), morph_master(6, echo_), morph_master(7, warm);
    morph_scene(s, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
    for (int i = 0; i < N; i += 256) morph_block(256), memcpy(o + 2 * i, morph_audio(), 512 * sizeof(float));
}
/* the last 8 s: rms dB of the band f0 .. f1 of (l + sign r) / 2, two-pole high- and low-pass each */
static double band(const float *x, double f0, double f1, int sign)
{
    double h = 1 - exp(-6.2831853 * f0 / 44100), l = 1 - exp(-6.2831853 * f1 / 44100), s[4] = {0}, e = 0;
    for (int i = N - 44100 * TAIL; i < N; i++) {
        double v = .5 * (x[2 * i] + sign * x[2 * i + 1]);
        s[0] += h * (v - s[0]), v -= s[0], s[1] += h * (v - s[1]), v -= s[1];
        s[2] += l * (v - s[2]), s[3] += l * (s[2] - s[3]), e += s[3] * s[3];
    }
    return 10 * log10(e / (44100 * TAIL) + 1e-12);
}
/* the last 8 s' loudness, K-weighted (ITU-R BS.1770: its two filters, at 44.1 kHz), LUFS (no gate) */
static double loudness(const float *x)
{
    static const double C[2][5] = {{1.5308412300503478, -2.6509799951547297, 1.1690790799215869, -1.6636551132560204, .7125954280732254},
                                   {1, -2, 1, -1.9891696736297957, .9891990357870394}};
    double z[2][2][2] = {{{0}}}, e = 0;
    for (int i = N - 44100 * TAIL; i < N; i++)
        for (int c = 0; c < 2; c++) {
            double v = x[2 * i + c];
            for (int f = 0; f < 2; f++) {
                double y = C[f][0] * v + z[c][f][0];
                z[c][f][0] = C[f][1] * v - C[f][3] * y + z[c][f][1], z[c][f][1] = C[f][2] * v - C[f][4] * y, v = y;
            }
            e += v * v;
        }
    return -.691 + 10 * log10(e / (44100 * TAIL) + 1e-12);
}
int main(void)
{
    double lowest = 99, was = 99, high = -99, lo = 99, hi = -99, lo0 = 99, hi0 = -99, peak = 0, side = -99, jump = 0;
    for (int s = 0; s < 24; s++) {
        play(s, 0, a), play(s, 100, b);
        double r0 = band(a, 40, 110, 1) - band(a, 160, 800, 1), r1 = band(b, 40, 110, 1) - band(b, 160, 800, 1);
        double h1 = band(b, 800, 9000, 1) - band(b, 160, 800, 1), l0 = loudness(a), l1 = loudness(b);
        lowest = fmin(lowest, r1), was = fmin(was, r0), high = fmax(high, h1);
        lo = fmin(lo, l1), hi = fmax(hi, l1), lo0 = fmin(lo0, l0), hi0 = fmax(hi0, l0);
        side = fmax(side, band(b, 20, 70, -1) - band(b, 20, 70, 1));
        double ja = 1e-3, jb = 0;
        for (int i = 2; i < 2 * N; i++) {
            peak = fmax(peak, fabs(b[i])), fails += !(fabsf(b[i]) <= .98f);
            ja = fmax(ja, fabs(a[i] - a[i - 2])), jb = fmax(jb, fabs(b[i] - b[i - 2]));
        }
        jump = fmax(jump, jb / ja);
        if (getenv("SHOW")) printf("%2d lows %6.1f -> %6.1f  highs %6.1f  loud %6.1f -> %6.1f\n", s + 1, r0, r1, h1, l0, l1);
    }
    check("lows in every scene (dB against the middle, the least)", lowest > -10, lowest);
    check("... where some had none (without it)", was < -14, was);
    check("no scene all highs (dB against the middle, the most)", high < 1, high);
    check("scenes nearer in loudness (the spread, dB)", hi - lo < 6 && hi - lo < .65 * (hi0 - lo0), hi - lo);
    check("... than without it", 1, hi0 - lo0);
    check("never clipping (the peak)", peak < .95, peak);
    check("the lows in the middle (sides under 70 Hz, dB)", side < -3, side);
    check("no click of its own (the greatest step over the greatest without it)", jump < 2.2, jump);
    /* the width: sides over 300 Hz against the middle, WIDTH 0 / 50 / 100; the middle (what mono plays) hardly touched */
    double w[3], least = 99, widest = -99, grew = 99, mono = 0;
    for (int s = 0; s < 24; s += 1) {
        double mid[3];
        for (int k = 0; k < 3; k++) {
            width = 50 * k, play(s, 100, b), width = 50;
            mid[k] = band(b, 300, 9000, 1), w[k] = band(b, 300, 9000, -1) - mid[k];
        }
        if (getenv("SHOW")) printf("%2d width %6.1f %6.1f %6.1f  middle %5.1f %5.1f\n", s + 1, w[0], w[1], w[2], mid[1] - mid[0], mid[2] - mid[0]);
        least = fmin(least, w[1]), widest = fmax(widest, w[2]), grew = w[0] < -9 ? fmin(grew, w[1] - w[0]) : grew, mono = fmax(mono, fabs(mid[1] - mid[0]));
    }
    check("WIDTH 50: no scene narrow (its sides against the middle, dB, the least)", least > -11, least);
    check("WIDTH 100: never more sides than middle (dB, the most)", widest < 3, widest);
    check("WIDTH 50: a narrow scene wider than without (dB, the least)", grew > 1, grew);
    check("in mono nothing goes missing (WIDTH 50 against 0, dB)", mono < 1.5, mono);
    /* REVERB, ECHO: more is more left ringing once stopped, less is less; WARMTH: overtones, never over the top */
    {
        double left[5], top = 0, e0 = 0, d0 = 0;
        static const int H[5] = {50, 0, 100, 50, 50}, E[5] = {50, 50, 50, 0, 100};
        for (int s = 1; s < 24; s += 11)
            for (int k = 0; k < 5; k++) {
                morph_init(44100), morph_scene(s, 0);
                for (int i = 0; i < 4; i++) morph_master(i, i == 3 ? 100 : 50);
                morph_master(4, 50), morph_master(5, H[k]), morph_master(6, E[k]), morph_master(7, 0);
                if (!morph_get(RUN)) morph_set(62, 0);
                double e = 0, f = 0;
                for (int i = 0; i < 172 * 6; i++) { morph_block(256); if (i > 172 * 4) for (int j = 0; j < 512; j++) e += morph_audio()[j] * morph_audio()[j]; }
                morph_set(62, 0);
                for (int i = 0; i < 172 * 3; i++) { morph_block(256); if (i > 172) for (int j = 0; j < 512; j++) f += morph_audio()[j] * morph_audio()[j]; }
                left[k] = 10 * log10(f / e + 1e-12);
                if (k == 4) {
                    if (getenv("SHOW")) printf("%2d left ringing: as it is %.1f, REVERB 0 %.1f 100 %.1f, ECHO 0 %.1f 100 %.1f dB\n", s + 1, left[0], left[1], left[2], left[3], left[4]);
                    check("REVERB 0 / 100: less, more left ringing (dB)", left[1] <= left[0] + .1 && left[2] > left[0] + 1, left[2] - left[1]);
                    check("ECHO 0 / 100: the same (dB)", left[3] <= left[0] + .5 && left[4] > left[0] + .5, left[4] - left[3]);
                }
            }
        for (int s = 0; s < 24; s += 5) {
            warm = 0, play(s, 100, a), warm = 100, hall_ = 100, echo_ = 100, play(s, 100, b);
            hall_ = echo_ = 50, warm = 100;
            for (int i = 0; i < 2 * N; i++) top = fmax(top, fabs(b[i]));
            play(s, 100, b), warm = 0;
            for (int i = 2 * (N - 44100 * TAIL); i < 2 * N; i++) d0 += (a[i] - b[i]) * (a[i] - b[i]), e0 += a[i] * a[i];
            if (getenv("SHOW")) printf("%2d WARMTH 100: loudness %.1f -> %.1f\n", s + 1, loudness(a), loudness(b));
        }
        check("everything at 100: never clipping (the peak)", top < .95, top);
        check("WARMTH 100: heard (what it changes, dB)", 10 * log10(d0 / e0) > -17, 10 * log10(d0 / e0));
    }
    /* WASH with REVERB and ECHO at 0: the music stays; WARMTH let in and out: no step of their own */
    {
        double least = 99, jump = 0;
        for (int s = 0; s < 24; s += 5) {
            double e[2] = {0};
            for (int k = 0; k < 2; k++) {
                morph_init(44100), morph_scene(s, 0);
                for (int i = 0; i < 8; i++) morph_master(i, i == 3 ? 100 : i > 4 ? 0 : 50);
                if (!morph_get(RUN)) morph_set(62, 0);
                for (int i = 0; i < 172 * 7; i++) {
                    if (i == 172 * 4 && k) morph_perf(1 << PF_WASH);
                    morph_block(256);
                    if (i > 172 * 5) for (int j = 0; j < 512; j++) e[k] += morph_audio()[j] * morph_audio()[j];
                }
                morph_perf(0);
            }
            least = fmin(least, 10 * log10(e[1] / e[0]));
        }
        check("WASH with REVERB 0, ECHO 0: still heard (against without it, dB, the least)", least > -14, least);
        /* WARMTH 0 to 1 and back, read where the last limiter is straight */
        for (int s = 0; s < 24; s += 5) {
            for (int k = 0; k < 2; k++) {
                float *o = k ? b : a;
                morph_init(44100), morph_scene(s, 0);
                for (int i = 0; i < 8; i++) morph_master(i, i == 3 ? 100 : i == 7 ? 0 : 50);
                if (!morph_get(RUN)) morph_set(62, 0);
                for (int i = 0; i < 172 * 6; i++) {
                    if (k && i == 172 * 4) morph_master(7, 1);
                    if (k && i == 172 * 5) morph_master(7, 0);
                    morph_block(256);
                    if (i >= 172 * 4) memcpy(o + (i - 172 * 4) * 512, morph_audio(), 512 * sizeof *o);
                }
            }
            double own = 0;
            for (int i = 4; i < 172 * 2 * 512; i++)
                if (fmax(fmax(fabs(a[i]), fabs(a[i - 2])), fmax(fabs(b[i]), fabs(b[i - 2]))) < .57)
                    own = fmax(own, fabs((b[i] - a[i]) - 2 * (b[i - 2] - a[i - 2]) + (b[i - 4] - a[i - 4])));
            if (getenv("SHOW")) printf("%2d WARMTH: its own sharpest bend %.4f\n", s + 1, own);
            jump = fmax(jump, own);
        }
        check("WARMTH let in and out: no step (its sharpest bend)", jump < .0015, jump);
    }
    /* off: not a sample changed by it, whatever its other knobs say */
    play(3, 0, a);
    memset(&ma, 0, sizeof ma), morph_init(44100), morph_master(0, 100), morph_master(1, 0), morph_master(2, 100), morph_master(3, 0), morph_scene(3, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
    int same = 1;
    for (int i = 0; i < N; i += 256) morph_block(256), same &= !memcmp(a + 2 * i, morph_audio(), 512 * sizeof(float));
    check("AMOUNT 0: not a sample changed", same, same);
    /* stopped, a tail fades as without it (3 s on, against the music before) */
    double tail[2];
    for (int k = 0; k < 2; k++) {
        double e = 0, f = 0;
        morph_init(44100), morph_master(3, k ? 100 : 0), morph_scene(8, 0);
        if (!morph_get(RUN)) morph_set(62, 0);
        for (int i = 0; i < 172 * 10; i++) { morph_block(256); if (i > 172 * 6) for (int j = 0; j < 512; j++) e += morph_audio()[j] * morph_audio()[j]; }
        morph_set(62, 0);
        for (int i = 0; i < 172 * 4; i++) { morph_block(256); if (i >= 172 * 3) for (int j = 0; j < 512; j++) f += morph_audio()[j] * morph_audio()[j]; }
        tail[k] = 10 * log10(4 * f / e + 1e-12);
    }
    check("stopped: the tail fades as without it (dB more)", tail[1] - tail[0] < 6, tail[1] - tail[0]);
    /* silence stays silence */
    morph_init(44100), morph_master(3, 100), morph_scene(8, 0);
    if (morph_get(RUN)) morph_set(62, 0);
    double q = 0;
    for (int i = 0; i < 172 * 12; i++) { morph_block(256); if (i > 172 * 11) for (int k = 0; k < 512; k++) q = fmax(q, fabsf(morph_audio()[k])); }
    check("stopped: silent", q < 2e-3, q);
    printf(fails ? "master: %d FAILED\n" : "master: all ok\n", fails);
    return fails != 0;
}
