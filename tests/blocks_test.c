/* tests/blocks_test.c: how a picture is kept whole at the screen's resolution (app/blocks.inc, morph_need). It
 * includes core.c itself.
 *   - a square of one colour or two comes back as it was, to the pixel; swap turns the bytes round;
 *   - every world's picture comes back close to itself (BURNING SHIP's far field, all noise, the least: 23 dB) and as sharp (its steps from pixel to pixel as strong);
 *   - the quick ways of drawing a world (app/quick.inc) give its formula's picture;
 *   - a row drawn at some pixels only (morph_need): those as in the whole row, the others left alone. */
#include "../app/core.c"
#include <stdio.h>
#include <string.h>
#include <math.h>
static int fails;
static void check(const char *what, int w, int ok, double v)
{
    printf("%-52s %2d %10.4g  %s\n", what, w, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static uint16_t a[180][240], b[180][240], keep[MORPH_BAND];
static double lum(uint16_t v) { return .3 * (v >> 11) / 31 + .59 * (v >> 5 & 63) / 63 + .11 * (v & 31) / 31; }
static double steps(uint16_t (*q)[240])
{
    double s = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 1; x < 240; x++) s += fabs(lum(q[y][x]) - lum(q[y][x - 1]));
    return s;
}
int main(void)
{
    uint32_t r = 1;
    for (int x = 0; x < 240; x++)
        for (int y = 0; y < 4; y++) { /* one colour; two; anything */
            r = r * 1103515245u + 12345u;
            a[y][x] = x < 80 ? (uint16_t)(x / 4 * 353) : x < 160 && r >> 20 & 1 ? 0xf81f : x < 160 ? 0x07e0 : (uint16_t)(r >> 12);
        }
    for (int q = 0; q < 2; q++) {
        const uint16_t *end = blk_pack(a[0], keep, q, 720);
        check("exact with room, whatever the colours", q, morph_unpack4(keep, b[0], 0) == end && !memcmp(a, b, 4 * 480), (double)(end - keep));
    }
    const uint16_t *full = blk_pack(a[0], keep, 0, 0);
    check("no room: 4 half words a square at most", 0, full - keep <= 248 && morph_unpack4(keep, b[0], 0) == full, (double)(full - keep));
    blk_pack(a[0], keep, 0, 720);
    morph_unpack4(keep, b[0], 1);
    int bad = 0;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 240; x++) bad += b[y][x] != (uint16_t)(a[y][x] << 8 | a[y][x] >> 8);
    check("swapped", 0, !bad, bad);
    for (int w = 0; w < WORLD_N; w++) {
        if (w == 13 || w == 23) continue; /* (gone) */
        morph_init(44100);
        morph_scene(w % 8, 0);
        morph_set(MASK, 15);
        morph_set(62, 1);
        for (int f = 0; f < 20; f++) {
            for (int k = 0; k < 12; k++) morph_block(256);
            for (int y = 0; y < 180; y++) memcpy(a[y], morph_row(y + 20, w, 1000 + f, 60, 50, -1, 0), 480);
        }
        static uint8_t need[240];
        int wrong = 0;
        for (int y = 0; y < 180; y++) {
            for (int x = 0; x < 240; x++) need[x] = (uint8_t)((x * 7 + y * 3) % 5 < 2);
            for (int x = 0; x < 240; x++) row[x] = 0x5a5a;
            morph_need = need;
            const uint16_t *p = morph_row(y + 20, w, 1019, 60, 50, -1, 0);
            morph_need = 0;
            for (int x = 0; x < 240; x++) {
                if (need[x]) wrong += p[x] != a[y][x];
                else if (w != 2 && w != 7) wrong += p[x] != 0x5a5a; /* (STRUCTURE, RECURSION: rows drawn whole) */
            }
        }
        check("some pixels only: as in the whole row", w, !wrong, wrong);
        /* the quick ways (quick.inc) against the formulas they stand for, the same picture of the same state */
        static uint16_t fast[180][240];
        int quickly = 1;
        for (int y = 0; y < 180; y++) {
            quickly &= quick_row(w, y + 20, 1, 0);
            memcpy(fast[y], row, 480);
        }
        if (quickly) {
            double e = 0, chroma = 0;
            int far = 0;
            morph_plain = 1;
            const float now = px_gain;
            for (int y = 0; y < 180; y++) {
                const uint16_t *p = morph_row(y + 20, w, 1019, 60, 50, -1, 0);
                for (int x = 0; x < 240; x++) {
                    double d = lum(p[x]) - lum(fast[y][x]);
                    int c = (p[x] >> 11) - (p[x] & 31) - (fast[y][x] >> 11) + (fast[y][x] & 31);
                    e += d * d, chroma += c * c / 961., far += fabs(d) > .1;
                }
            }
            morph_plain = 0;
            check("the light held through the picture", w, now == px_gain, px_gain);
            double db = e > 0 ? 10 * log10(43200. / e) : 99, cb = chroma > 0 ? 10 * log10(43200. / chroma) : 99;
            check("quick: the formula's picture, dB", w, db >= 34, db);
            check("its colours, dB", w, cb >= 32, cb);
            check("pixels a tenth off or more", w, far < 432, far);
        } else
            check("a world with a quick way has one", w, !quick_size(w), quick_size(w));
        /* the picture as the screen gets it, every pixel computed: exact where the world leaves the room (87 KB) */
        if (w == 14 || w == 19) { /* (settle.inc's short ways against every step taken, ten pictures along the way) */
            double sum = 0, off = 0;
            for (int f = 0; f < 400; f++) {
                for (int k = 0; k < 9; k++) morph_block(256);
                morph_begin(w, 2000 + f, 60, 50);
                for (int y = 0; y < 184; y += 8) /* (the camera steers by these) */
                    for (int x = 0; x <= 240; x += 8) morph_px(x, 20 + y, w, 1);
                if (f % 40 != 39) continue;
                double e = 0;
                for (int y = 0; y < 180; y++)
                    for (int x = 0; x < 240; x++) {
                        const uint16_t p = morph_px(x, 20 + y, w, 0);
                        morph_plain = 1;
                        const double d = lum(morph_px(x, 20 + y, w, 0)) - lum(p);
                        morph_plain = 0;
                        e += d * d, off += fabs(d) > .1;
                    }
                sum += (e > 0 ? 10 * log10(43200. / e) : 99) / 10;
            }
            check("settled: as every step taken, mean dB", w, sum >= 22, sum);
            check("its pixels a tenth off, %", w, off / 4320 < 7, off / 4320);
        }
        if (morph_fractal(w)) continue; /* (kept whole, as it is: morph_fine) */
        if (morph_direct(w)) { /* (straight to the screen: morph_row's picture, to a rounding) */
            /* (ten views, their mean and the worst: a set's edge is all speckle, where a rounding turns whole pixels, and
             * one view alone says how much of that edge it happened to hold) */
            double sum = 0, worst = 99, colours = 0, colour = 99;
            for (int f = 0; f < 200; f++) {
                for (int k = 0; k < 12; k++) morph_block(256);
                morph_direct_begin(w, 2000 + f, 60, 50);
                for (int y = 0; y < 180; y++) morph_direct_row(y, w, b[y]);
                if (f % 20 != 19) continue;
                double e = 0, chroma = 0;
                for (int y = 0; y < 180; y++) {
                    const uint16_t *p = morph_row(y + 20, w, 2000 + f, 60, 50, -1, 0);
                    for (int x = 0; x < 240; x++) {
                        double d = lum(p[x]) - lum(b[y][x]);
                        int c = (p[x] >> 11) - (p[x] & 31) - (b[y][x] >> 11) + (b[y][x] & 31);
                        e += d * d, chroma += c * c / 961.;
                    }
                }
                double db = e > 0 ? 10 * log10(43200. / e) : 99, cb = chroma > 0 ? 10 * log10(43200. / chroma) : 99;
                sum += db / 10, colours += cb / 10;
                if (db < worst) worst = db;
                if (cb < colour) colour = cb;
            }
            check("direct: as morph_row's, mean dB", w, sum >= 36, sum);
            check("the worst view, dB", w, worst >= 32, worst);
            check("its colours, mean dB", w, colours >= 32, colours);
            check("its colours, the worst view, dB", w, colour >= 30, colour);
            continue;
        }
        uint32_t cap;
        pic_base(w, &cap);
        double e = 0, chroma = 0, sa = 0, sb = 0;
        int over = 0, n = 0;
        for (int f = 0; f < 60; f++) {
            for (int k = 0; k < 12; k++) morph_block(256);
            const int tick = 2000 + f;
            for (int k = 0; k < 90; k++) {
                morph_pair(k, 0, w, tick, 60, 50);
                over |= pic_pos > cap;
            }
            if (f < 40 || f % 4) continue;
            const uint16_t *in = morph_pic(w);
            for (int y = 0; y < 180; y += 4) in = morph_unpack4(in, b[y], 0);
            for (int y = 0; y < 180; y++) memcpy(a[y], morph_row(y + 20, w, tick, 60, 50, -1, 0), 480);
            sa += steps(a), sb += steps(b), n++;
            for (int y = 0; y < 180; y++)
                for (int x = 0; x < 240; x++) {
                    double d = lum(a[y][x]) - lum(b[y][x]);
                    int c = (a[y][x] >> 11) - (a[y][x] & 31) - (b[y][x] >> 11) + (b[y][x] & 31);
                    e += d * d, chroma += c * c / 961.;
                }
        }
        double db = e > 0 ? 10 * log10(43200. * n / e) : 99, cb = chroma > 0 ? 10 * log10(43200. * n / chroma) : 99;
        check("inside its buffer", w, !over, cap);
        check(cap >= 43560 ? "exact, dB" : "close to itself, dB", w, cap >= 43560 ? e == 0 && chroma == 0 : db >= 32, db);
        check("its colours, dB", w, cb >= 28, cb);
        check("as sharp", w, sb / sa > .95 && sb / sa < 1.05, sb / sa);
        printf("  (error allowed %d)\n", pic_q[w]);
    }
    puts(fails ? "blocks: FAILED" : "blocks: all ok");
    return fails != 0;
}
