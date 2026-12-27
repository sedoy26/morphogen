/* tests/spaces_test.c: the worlds of app/spaces.inc (HALOS, RINGWORLD, AURORA, CANYON, KLEINIAN, BLACK HOLE,
 * LOG FOLD, CURRENTS), drawn as the screen draws them: morph_direct_begin, morph_direct_work, 240 rows. It includes
 * core.c itself. For each world, entered with the pool full of another world's leavings, music playing, 30 pictures a
 * second:
 *   - no picture jumps: the change from each to the next stays near its neighbours';
 *   - it is sharp: many a pixel differs from the one beside it, and few are just their neighbours' mean;
 *   - the bars' places are drawn too, as alive as the rest;
 *   - morph_row gives the same rows;
 *   - the work before the first row comes in slices, a bounded number;
 *   - in the panel's byte order it is the same picture;
 *   - every scene enters it, and the extremes of the energy and the colour draw. */
#include "../app/core.c"
#include <math.h>
int atoi(const char *);
int abs(int);
#include <stdio.h>
#include <string.h>
static int fails;
static uint16_t fb[2][240][240];
static const char *name;
static void check(const char *what, int ok, double v)
{
    printf("%-12s %-60s %8.3f  %s\n", name, what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int lum(uint16_t v) { return 2 * (v >> 11) * 3 + (v >> 5 & 63) * 6 + 2 * (v & 31); } /* (0 .. 630) */
static int draw(int w, int tick, int e, int c, uint16_t (*o)[240])
{
    int slices = 0;
    morph_direct_begin(w, tick, e, c);
    while (slices < 100 && morph_direct_work(w)) slices++;
    for (int y = 0; y < 240; y++) morph_direct_row(y - 20, w, o[y]);
    return slices;
}
static void dirty(uint32_t seed) /* another world's leavings, whatever they are */
{
    for (uint32_t i = 0; i < sizeof pool; i++) seed = seed * 1664525u + 1013904223u, ((uint8_t *)&pool)[i] = (uint8_t)(seed >> 24);
    cachew = -1;
}
static void one(int w)
{
    static double ch[300];
    morph_init(44100);
    morph_scene(w % 24, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
    dirty(77u + (uint32_t)w);
    uint32_t seed = 5;
    int k = 64, slices = 0;
    double acc = 0, sharp = 0, mean = 0, bars = 0, rest = 0;
    int looked = 0;
    for (int f = 0; f < 300; f++) {
        for (acc += 44100 / 30.; acc >= 256; acc -= 256) morph_block(256);
        if (f % 14 == 5) {
            morph_local(k, 0);
            seed = seed * 1103515245u + 12345u, k = 48 + (int)(seed >> 16) % 36;
            morph_local(k, 100);
        }
        uint16_t(*a)[240] = fb[f & 1], (*b)[240] = fb[~f & 1];
        const int n = draw(w, 1000 + f, 60, 50, a);
        if (n > slices) slices = n;
        double s = 0, sb = 0;
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 240; x++) {
                const int d = abs(lum(a[y][x]) - lum(b[y][x]));
                s += d;
                if (y < 20 || y >= 200) sb += d;
            }
        ch[f] = f ? s / 57600 : 0;
        if (f > 60) bars += sb / 14400, rest += (s - sb) / 43200;
        if (f % 60 == 59) {
            looked++;
            int edge = 0, soft = 0;
            for (int y = 0; y < 240; y++)
                for (int x = 1; x < 239; x++) {
                    const int l = lum(a[y][x - 1]), m = lum(a[y][x]), r = lum(a[y][x + 1]);
                    if (abs(l - r) < 60) continue;
                    edge++, soft += abs(2 * m - l - r) <= 24;
                }
            sharp += edge / 57600., mean += edge ? (double)soft / edge : 0;
        }
    }
    /* a jump: a change far over those round it (a beat's flash is a few pictures long) */
    double jump = 0, most = 0;
    for (int f = 32; f < 298; f++) {
        double near = 0;
        for (int i = f - 6; i <= f + 1; i++)
            if (i != f && ch[i] > near) near = ch[i];
        const double q = ch[f] / (near + 12);
        if (q > jump) jump = q;
        if (ch[f] > most) most = ch[f];
    }
    check("no picture jumps (a change over its neighbours')", jump < 2.2, jump);
    check("the largest change between two pictures, of 630", most < 130, most);
    /* (the lands: smooth hills under a smooth sky, their edges the ridges') */
    check("fine detail (the share of clear edges)", sharp / looked > (w >= 31 && w <= 33 ? .012 : .03), sharp / looked);
    check("sharp to the pixel (edges that are only a blend)", mean / looked < (w == 36 ? .64 : .55), mean / looked); /* (LOG FOLD: .51 .. .63 by the scene) */
    check("the bars' places move as the rest does", bars > .1 * rest && bars > 0, bars / rest);
    check("the work before the rows, slices", slices <= 24, slices);
    /* morph_row's rows are the same */
    int off = 0;
    for (int y = 0; y < 240; y++) off += memcmp(morph_row(y, w, 1299, 60, 50, -1, 0), fb[1][y], 480) != 0;
    check("morph_row's rows are these", off == 0, off);
    /* in the panel's byte order: the same dots, their bytes swapped (the table is all made again) */
    int odd = 0;
    morph_direct_be(w, 1), draw(w, 1300, 60, 50, fb[0]); /* (a picture on: a little has moved) */
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 240; x++) {
            const uint16_t v = fb[0][y][x];
            odd += abs(lum((uint16_t)(v >> 8 | v << 8)) - lum(fb[1][y][x])) > 200;
        }
    check("in the panel's byte order the same picture", odd < 2900, odd);
    morph_direct_be(w, 0);
    /* every scene, the extremes of energy and colour, entered from a dirty pool */
    double flat = 1e9;
    for (int sc = 0; sc < 24; sc++) {
        morph_scene(sc, 0);
        dirty(1000u * (uint32_t)w + (uint32_t)sc);
        for (int f = 0; f < 6; f++) {
            for (int i = 0; i < 6; i++) morph_block(256);
            draw(w, 5000 + sc * 10 + f, sc & 1 ? 100 : 0, sc & 2 ? 100 : 0, fb[0]);
        }
        double s = 0, q = 0;
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 240; x++) s += lum(fb[0][y][x]), q += (double)lum(fb[0][y][x]) * lum(fb[0][y][x]);
        const double sd = sqrt(q / 57600 - s / 57600 * s / 57600);
        if (sd < flat) flat = sd;
    }
    check("every scene enters it, never blank (light's spread)", flat > 15, flat);
}
int main(int argc, char **argv)
{
    static const int W[8] = {19, 31, 32, 33, 34, 35, 36, 37};
    static const char *const N[8] = {"HALOS", "RINGWORLD", "AURORA", "CANYON", "KLEINIAN", "BLACK HOLE", "LOG FOLD", "CURRENTS"};
    for (int i = 0; i < 8; i++)
        if (argc < 2 || W[i] == atoi(argv[1])) name = N[i], one(W[i]);
    printf(fails ? "spaces: %d FAILED\n" : "spaces: all ok\n", fails);
    return fails != 0;
}
