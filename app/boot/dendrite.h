/* SPDX-License-Identifier: MPL-2.0 */
/* The picture at power-on and while an update is written: a small Mandelbrot island, and its lightning growing out of
 * it. den_make computes the picture and, for every spot, how far it is from the island along the branches; den_line
 * gives a row with the light come so far. At 0 there is the island and its rim, at DEN_FULL the whole picture.
 * No stored picture: the update loader (app/loader/ldr_screen.c) has to stay under 19.5 KB packed, or the firmware
 * already on an FM-1 refuses to stage it (felucca-bsp ota.c OTA_AREA_LEN).
 * Integers only, no library calls: the loader is built without floating point and runs from RAM, the flash off limits. */
#pragma once
#include <stdint.h>

#define DEN_ROWS 172u                               /* the picture: rows 0 .. 171; the words under it */
#define DEN_W 120u                                  /* the distances: a spot is 2 x 2 pixels */
#define DEN_H (DEN_ROWS / 2u)
#define DEN_SEED (38u * DEN_W + 62u)                /* a spot inside the island */
#define DEN_SOFT 8                                  /* the light's edge on a branch, */
#define DEN_TIP 60                                  /* the bright tip behind it, */
#define DEN_GLOW 260                                /* and how far behind the darkest glow is there */
#define DEN_RIM 26u                                 /* the glow round the island before anything grows */
#define DEN_FULL 1024u                              /* the light all the way out */
#define DEN_STEPS 96
#define DEN_Q 22                                    /* the plane in 1/2^22: |z| to 256 fits, a pixel is 874 of them */
#define DEN_CX (-667733)                            /* -0.1592 */
#define DEN_CY 4336060                              /* 1.0338 */
#define DEN_HALF 437                                /* half a pixel (the picture is 0.05 wide) */

/* black, violet, plum, ember, amber, cream, teal, deep blue: round and round */
static const uint8_t DEN_RGB[8][3] = {{4, 3, 14}, {44, 12, 66}, {120, 28, 84}, {214, 84, 44},
                                      {255, 190, 92}, {236, 236, 200}, {40, 120, 130}, {10, 40, 66}};
static const uint8_t DEN_BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static int32_t den_log2(uint32_t v)                 /* log2 of a whole number > 0, in 1/65536; to about 0.001 */
{
    int32_t e = 0, m, p;
    while (v >> 16 > 1u)
        v >>= 1, e++;
    while (!(v >> 16))
        v <<= 1, e--;
    m = (int32_t)(v >> 2);                          /* 1 .. 2 in 1/16384 */
    p = -17234 + (m * 2593 >> 14);                  /* the cubic, its terms in 1/16384 */
    p = 49937 + (m * p >> 14);
    p = -35285 + (m * p >> 14);
    return ((e + 16) << 16) + p * 4;
}

/* the colour at a point, 0 .. 255 each in 1/256, added to rgb; the steps it took: many on a branch, DEN_STEPS inside
 * the island */
static int32_t den_point(int32_t cx, int32_t cy, uint32_t rgb[3])
{
    int32_t x = 0, y = 0, n, t, f, k;
    int64_t r = 0;
    for (n = 0; n < DEN_STEPS; n++) {
        int64_t xx = (int64_t)x * x, yy = (int64_t)y * y;
        r = xx + yy;
        if (r > (int64_t)256 << (2 * DEN_Q))
            break;
        y = (int32_t)((int64_t)x * y >> (DEN_Q - 1)) + cy;
        x = (int32_t)((xx - yy) >> DEN_Q) + cx;
    }
    if (n == DEN_STEPS)
        return n;                                   /* the island: black */
    t = den_log2((uint32_t)(r >> (2 * DEN_Q - 12))) - (12 << 16);   /* log2 |z|^2: 8 .. 16 */
    t = ((n + 3) << 16) - (den_log2((uint32_t)t) - (17 << 16));     /* smooth between the steps */
    t = den_log2(t < 65536 ? 65536u : (uint32_t)t) - (16 << 16);
    t = t * 614 >> 8;                               /* the colours' pace: 2.4 a doubling */
    f = t >> 8 & 255;
    for (k = 0; k < 3; k++) {
        int32_t a = DEN_RGB[t >> 16 & 7][k], b = DEN_RGB[((t >> 16) + 1) & 7][k];
        rgb[k] += (uint32_t)(a * 256 + (b - a) * f);
    }
    return n;
}

static int32_t den_at(int32_t x2, int32_t y2, uint32_t rgb[3])     /* in half pixels */
{
    return den_point(DEN_CX + (x2 - 239) * DEN_HALF, DEN_CY + (y2 - (int32_t)DEN_ROWS + 1) * DEN_HALF, rgb);
}

/* The picture into pic (240 x DEN_ROWS, RGB565), the distances into far (DEN_W x DEN_H); cost, a byte a spot, is
 * needed only meanwhile. rest is called between the rows (a watchdog), or 0. */
static void den_make(uint16_t *pic, uint16_t *far, uint8_t *cost, void (*rest)(void))
{
    uint32_t x, y, i, turn, most = 1;
    for (i = 0; i < DEN_W * DEN_H; i++)
        cost[i] = 0;
    for (y = 0; y < DEN_ROWS; y++) {
        for (x = 0; x < 240u; x++) {
            uint32_t rgb[3] = {0, 0, 0}, sh = 24, d, s;
            uint8_t *at = &cost[(y >> 1) * DEN_W + (x >> 1)];
            int32_t n = den_at((int32_t)x * 2, (int32_t)y * 2, rgb);
            if (n > 11) {                           /* near a branch: four points, not one */
                for (s = 1; s < 4u; s++) {
                    int32_t m = den_at((int32_t)(x * 2 + (s & 1u)), (int32_t)(y * 2 + (s >> 1)), rgb);
                    n = m > n ? m : n;
                }
                sh = 26;
            }
            if (n > *at)
                *at = (uint8_t)n;
            d = (uint32_t)DEN_BAYER[y & 3u][x & 3u] << (sh - 4u);
            /* (at most 255 * 256 * 4 * 256 * 63 and the dither: under 2^32) */
            pic[y * 240u + x] = (uint16_t)((rgb[0] * 256u * 31u + d) >> sh << 11 | (rgb[1] * 256u * 63u + d) >> sh << 5 |
                                           (rgb[2] * 256u * 31u + d) >> sh);
        }
        if (rest)
            rest();
    }
    for (i = 0; i < DEN_W * DEN_H; i++) {           /* what a step onto a spot costs: little along a branch */
        uint32_t n = cost[i];
        cost[i] = n == DEN_STEPS ? 0 : n > 26u ? 2 : n > 21u ? 3 : n > 17u ? 12 : 20;
        far[i] = 0xFFFF;
    }
    far[DEN_SEED] = 0;
    for (turn = 0; turn < 40u; turn++) {            /* there and back over the spots until nothing gets nearer */
        uint32_t moved = 0;
        for (i = 0; i < DEN_W * DEN_H; i++) {
            uint32_t at = turn & 1u ? DEN_W * DEN_H - 1u - i : i, best = far[at], k, c = cost[at];
            int32_t ax = (int32_t)(at % DEN_W), ay = (int32_t)(at / DEN_W), dir = turn & 1u ? 1 : -1;
            static const int8_t NEXT[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
            for (k = 0; k < 4u; k++) {              /* the four neighbours this way round came to first */
                int32_t nx = ax + NEXT[k][0] * dir, ny = ay + NEXT[k][1] * dir;
                uint32_t v;
                if (nx < 0 || ny < 0 || nx >= (int32_t)DEN_W || ny >= (int32_t)DEN_H)
                    continue;
                v = far[(uint32_t)ny * DEN_W + (uint32_t)nx] + c * (k < 2u ? 5u : 7u);
                if (v < best)
                    best = v;
            }
            if (best != far[at])
                far[at] = (uint16_t)best, moved = 1;
        }
        if (rest)
            rest();
        if (!moved && turn)
            break;
    }
    for (i = 0; i < DEN_W * DEN_H; i++)             /* the last branch's tip is the end of the way */
        if (cost[i] == 2 && far[i] > most)
            most = far[i];
    for (i = 0; i < DEN_W * DEN_H; i++) {
        uint32_t d = (uint32_t)far[i] * 1024u / most;
        far[i] = (uint16_t)(d < 1024u ? d : 1024u);
    }
}

/* row y with the light at level (0 .. DEN_FULL), MSB first as the panel takes them. A branch lights up at once, its tip
 * brightest; the glow between the branches, the darker it is the slower, comes up behind them */
static void den_line(const uint16_t *pic, const uint16_t *far, uint32_t y, uint32_t level, uint16_t *out)
{
    const int32_t to = (int32_t)(DEN_RIM + level * (1024u + DEN_GLOW - DEN_RIM) / DEN_FULL);
    const uint32_t y0 = y ? (y - 1u) >> 1 : 0u, y1 = y0 + 1u < DEN_H ? y0 + 1u : y0, fy = y & 1u ? 1u : 3u;
    const uint16_t *a = far + y0 * DEN_W, *b = far + y1 * DEN_W;
    uint32_t x;
    for (x = 0; x < 240u; x++) {
        uint32_t x0 = x ? (x - 1u) >> 1 : 0u, x1 = x0 + 1u < DEN_W ? x0 + 1u : x0, fx = x & 1u ? 1u : 3u;
        int32_t k = to - (int32_t)(((a[x0] * (4u - fx) + a[x1] * fx) * (4u - fy) + (b[x0] * (4u - fx) + b[x1] * fx) * fy) >> 4);
        uint32_t c = pic[y * 240u + x], r = c >> 11, g = c >> 5 & 63u, bl = c & 31u, s = 32u;
        int32_t slow = g >= 24u ? DEN_SOFT : DEN_SOFT + (int32_t)(24u - g) * (DEN_GLOW - DEN_SOFT) / 24;
        if (k <= 0)
            s = 0;
        else if (k < slow)
            s = (uint32_t)(k * 32 / slow);
        else if (g >= 24u && k < DEN_TIP)
            s = 48u - (uint32_t)k * 16u / DEN_TIP;
        if (s != 32u) {
            r = r * s >> 5, g = g * s >> 5, bl = bl * s >> 5;
            c = (r > 31u ? 31u : r) << 11 | (g > 63u ? 63u : g) << 5 | (bl > 31u ? 31u : bl);
        }
        out[x] = (uint16_t)(c >> 8 | c << 8);
    }
}
