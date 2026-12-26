/* tests/worlds_test.c: the procedural worlds (21 .., and STRUCTURE), through morph_row as the screen draws them. It includes core.c
 * itself. For each world:
 *   - moving: while the music plays, no 2 s without the picture changing;
 *   - it hears the music: playing changes it more than silence;
 *   - never blank: every picture has light and shade;
 *   - the same notes twice, the same pictures;
 *   - cost (`worlds_test cost`, built -O2): a picture costs no more than the costliest world before them (the dives
 *     apart). */
#include "../app/core.c"
#include <stdio.h>
#include <string.h>
#include <time.h>
static int fails;
static uint16_t fb[2][180][240];
static int tick;
static void check(const char *what, int ok, float v)
{
    printf("%-64s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void blocks(void)
{
    for (int k = 0; k < 17; k++) morph_block(256); /* ~0.1 s */
}
static void draw(int world, int slot)
{
    tick++;
    for (int y = 20; y < 200; y++) {
        const uint16_t *r = morph_row(y, world, tick, 60, 50, -1, 0);
        memcpy(fb[slot][y - 20], r, sizeof fb[0][0]);
    }
}
static float change(void)
{
    float s = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) {
            int a = fb[0][y][x] >> 5 & 63, b = fb[1][y][x] >> 5 & 63;
            s += a > b ? a - b : b - a;
        }
    return s / (180.f * 240);
}
static float spread(int slot) /* the brightness's standard deviation (0 .. 63) */
{
    double s = 0, q = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) {
            uint16_t v = fb[slot][y][x];
            float g = .3f * 2 * (v >> 11) + .59f * (v >> 5 & 63) + .11f * 2 * (v & 31);
            s += g;
            q += g * g;
        }
    double m = s / (180 * 240);
    return (float)__builtin_sqrt(q / (180 * 240) - m * m);
}
static uint32_t sum(int slot)
{
    uint32_t h = 2166136261u;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) h = (h ^ fb[slot][y][x]) * 16777619u;
    return h;
}
static void fresh(int scene, int playing)
{
    morph_init(44100);
    morph_scene(scene, 0);
    for (int i = FX_DENS; i <= FX_VARY; i++) fxp[i] = i <= FX_TENS ? 50 : 0; /* (the director off: the music the
                                                                               * limits were measured on; over twelve scenes it moves them less than the scenes differ) */
    morph_set(MASK, 15); /* (the grid parts on: a steady source of notes, whatever the scenes' default) */
    if (morph_get(19)) morph_set(62, 0);
    if (playing) morph_set(62, 0); /* (the transport on) */
    cachew = -1; /* (the world entered anew) */
    vis_samples = 0;
    tick = 1000;
}
/* a player noodling, as tests/deep_test.c's */
static void noodle(uint32_t *seed, int fr, int *k, int *next, int *off)
{
    if (fr == *next) {
        *seed = *seed * 1103515245u + 12345u;
        int r = (*seed >> 16) % 100, d = r < 40 ? 2 : r < 70 ? -2 : r < 80 ? 5 : r < 90 ? -5 : r < 95 ? 12 : -12;
        *k += d;
        if (*k < 48) *k += 12;
        if (*k > 84) *k -= 12;
        morph_local(*k, 100);
        *off = fr + 3;
        *next = fr + 4 + (int)((*seed >> 8) % 12);
    }
    if (fr == *off) morph_local(*k, 0);
}
/* a run: n frames of 0.1 s, the changes between pictures; the blankest picture's spread; the last picture's hash */
static void run(int world, int scene, int playing, int n, float *c, float *flat, uint32_t *hash)
{
    fresh(scene, playing);
    int k = 64, next = 3, off = -1;
    uint32_t seed = 11 + world;
    *flat = 99;
    for (int fr = 0; fr < n; fr++) {
        if (playing) noodle(&seed, fr, &k, &next, &off);
        blocks();
        draw(world, fr & 1);
        c[fr] = fr ? change() : 0;
        float sp = spread(fr & 1);
        if (fr > 2 && sp < *flat) *flat = sp;
    }
    *hash = sum((n - 1) & 1);
}
static const char *const NAME[WORLD_N] = {[2] = "STRUCTURE", [10] = "IFS", [3] = "ATTRACTOR", [5] = "NEBULA", [8] = "QUASICRYSTAL", [11] = "HYPERBOLIC",
                                     [21] = "PHYSARUM", [22] = "CYCLIC CA", [24] = "APOLLONIAN",
                                     [25] = "FLOW", [26] = "MOIRE", [27] = "FEEDBACK",
                                     [28] = "HARMONOGRAPH", [29] = "REACTION", [30] = "CHLADNI",
                                     [19] = "LIVING JULIA", [31] = "RINGWORLD", [32] = "AURORA", [33] = "CANYON", [34] = "KLEINIAN",
                                     [35] = "BLACK HOLE", [36] = "LOG FOLD", [37] = "CURRENTS"};
static void world_checks(int w)
{
    char what[96];
    static float c[200], q[200];
    float flat, flat2;
    uint32_t h, h2;
    run(w, w % 8, 1, 60, c, &flat, &h);
    float still = 99, play = 0;
    for (int f = 10; f + 20 <= 60; f++) {
        float m = 0;
        for (int i = f; i < f + 20; i++) m += c[i];
        still = minf(still, m / 20);
    }
    for (int f = 10; f < 60; f++) play += c[f] / 50;
    snprintf(what, sizeof what, "%s: moving while playing (the stillest 2 s, mean change)", NAME[w]);
    check(what, still >= .5f, still);
    int moved = 0;
    for (int f = 10; f < 60; f++) moved += c[f] > 0;
    snprintf(what, sizeof what, "%s: every picture moves, playing (share of pictures changed)", NAME[w]);
    check(what, moved >= .8f * 50, moved / 50.f);
    snprintf(what, sizeof what, "%s: never blank (the flattest picture's spread)", NAME[w]);
    check(what, flat > 3, flat);
    run(w, w % 8, 0, 60, q, &flat2, &h2);
    float quiet = 0;
    for (int f = 10; f < 60; f++) quiet += q[f] / 50;
    int qmoved = 0;
    for (int f = 10; f < 60; f++) qmoved += q[f] > 0;
    snprintf(what, sizeof what, "%s: in silence too, every picture moves (share changed)", NAME[w]);
    check(what, qmoved >= .8f * 50, qmoved / 50.f);
    snprintf(what, sizeof what, "%s: playing moves it more than silence (ratio)", NAME[w]);
    check(what, play >= 1.3f * quiet, play / maxf(quiet, 1e-3f));
    snprintf(what, sizeof what, "%s: ... and in silence, never blank", NAME[w]);
    check(what, flat2 > 3, flat2);
    run(w, w % 8, 1, 60, c, &flat, &h2);
    snprintf(what, sizeof what, "%s: the same notes twice, the same pictures", NAME[w]);
    check(what, h == h2, (float)(h == h2));
    snprintf(what, sizeof what, "%s: a world of its own (below WORLD_N, %d)", NAME[w], WORLD_N);
    check(what, w < WORLD_N, (float)w);
}
/* STRUCTURE never stands: over three minutes in each of two scenes a rebuild every few seconds, into at least three
 * different figures, none within 3.5 s of the last; and in silence too */
static void structure_rebuilds(void)
{
    char what[96];
    int changes = 0, seen = 0, soonest = 1 << 30, quiet = 0;
    for (int sc = 0; sc < 3; sc++) {
        fresh(sc == 1 ? 3 : 13, sc < 2);
        int last = -1, lastfr = -1000;
        for (int fr = 0; fr < 1800; fr++) {
            blocks();
            draw(2, fr & 1);
            if (stc.fig != last) {
                if (last >= 0) {
                    if (sc == 2) quiet++;
                    else changes++;
                    if (fr - lastfr < soonest) soonest = fr - lastfr;
                    lastfr = fr;
                }
                last = stc.fig;
                seen |= 1 << stc.fig;
            }
        }
    }
    int kinds = 0;
    for (int f = 0; f < ST_FIGS; f++) kinds += seen >> f & 1;
    check("STRUCTURE: rebuilds in 2 x 3 minutes, playing (at least 40)", changes >= 40, (float)changes);
    check("STRUCTURE: rebuilds in 3 minutes of silence (at least 12)", quiet >= 12, (float)quiet);
    check("STRUCTURE: different figures built", kinds >= 3, (float)kinds);
    snprintf(what, sizeof what, "STRUCTURE: each held a while (the shortest, s)");
    check(what, changes == 0 || soonest >= 35, soonest / 10.f);
}
static double picture_ms(int w)
{
    fresh(w % 8, 1);
    for (int fr = 0; fr < 5; fr++) blocks(), draw(w, fr & 1);
    double t = 0;
    for (int fr = 0; fr < 30; fr++) {
        blocks();
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        draw(w, fr & 1);
        clock_gettime(CLOCK_MONOTONIC, &b);
        t += (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    }
    return t / 30;
}
#ifndef WORLDS_LAST
#define WORLDS_LAST 37
#endif
/* PHYSARUM in its own scene (CELL GARDEN, as it plays by default) a minute on: still a network, not every agent
 * herded into one lane (the light's share in its brightest 30-row band) */
static void physarum_spread(void)
{
    morph_init(44100);
    morph_scene(2, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
    cachew = -1;
    tick = 1000;
    float worst = 0;
    for (int t = 1; t <= 600; t++) {
        blocks();
        draw(21, 0);
        if (t < 300 || t % 50) continue;
        double row[180] = {0}, all = 0;
        for (int y = 0; y < 180; y++)
            for (int x = 0; x < 240; x++) row[y] += fb[0][y][x] >> 5 & 63;
        for (int y = 0; y < 180; y++) all += row[y];
        for (int y = 0; y + 30 <= 180; y++) {
            double band = 0;
            for (int k = 0; k < 30; k++) band += row[y + k];
            if (band / (all + 1) > worst) worst = (float)(band / (all + 1));
        }
    }
    check("PHYSARUM: after 30 .. 60 s still a network (light in its brightest sixth)", worst < .45f, worst);
}
int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "cost")) {
        double most = 0;
        int mw = 0;
        for (int w = 0; w <= 20; w++) {
            if (w == 13 || w == 19 || w == 9 || w == 20 || w == 12 || w == 3 || w == 5 || w == 8 || w == 10 || w == 11)
                continue; /* (the deep zooms; the new worlds) */
            double m = picture_ms(w);
            if (m > most) most = m, mw = w;
        }
        printf("the costliest world before: %d, %.2f ms a picture\n", mw, most);
        static const int NEWW[5] = {3, 5, 8, 10, 11};
        for (int i = 0; i < 5; i++) {
            double m = picture_ms(NEWW[i]);
            char what[96];
            snprintf(what, sizeof what, "%s: ms a picture (at most %.2f)", NAME[NEWW[i]], most * 1.05);
            check(what, m <= most * 1.05, (float)m);
        }
        for (int w = 21; w <= WORLDS_LAST; w++) {
            if (w == 23) continue; /* (gone) */
            double m = picture_ms(w);
            char what[96];
            snprintf(what, sizeof what, "%s: ms a picture (at most %.2f)", NAME[w], most * 1.05);
            check(what, m <= most * 1.05, (float)m);
        }
    } else
    {
        static const int NEWW[5] = {3, 5, 8, 10, 11};
        for (int i = 0; i < 5; i++) world_checks(NEWW[i]);
        world_checks(2); /* (STRUCTURE: the impossible figures, rebuilding) */
        structure_rebuilds();
        for (int w = 21; w <= WORLDS_LAST; w++)
            if (w != 23) world_checks(w); /* (23: gone) */
        world_checks(19);
        physarum_spread();
    }
    printf(fails ? "worlds: %d FAILED\n" : "worlds: all ok\n", fails);
    return fails != 0;
}
