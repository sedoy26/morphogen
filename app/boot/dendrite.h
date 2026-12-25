/* SPDX-License-Identifier: MPL-2.0 */
/* The picture at power-on and while an update is written: a small Mandelbrot island in its lightning, computed a row at
 * a time from nothing but the numbers below. No stored picture: the update loader (app/loader/ldr_screen.c) has to stay
 * under 19.5 KB packed, or the firmware already on an FM-1 refuses to stage it (felucca-bsp ota.c OTA_AREA_LEN).
 * The same rows on both screens: the picture an update lights up is the one the FM-1 then starts with.
 * Integers only, no library calls: the loader is built without floating point and runs from RAM, the flash off limits. */
#pragma once
#include <stdint.h>

#define DEN_ROWS 172u                               /* the picture: rows 0 .. 171; the words under it */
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

/* the colour at a point, 0 .. 255 each in 1/256, added to rgb */
static void den_point(int32_t cx, int32_t cy, uint32_t rgb[3])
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
        return;                                     /* the island: black */
    t = den_log2((uint32_t)(r >> (2 * DEN_Q - 12))) - (12 << 16);   /* log2 |z|^2: 8 .. 16 */
    t = ((n + 3) << 16) - (den_log2((uint32_t)t) - (17 << 16));     /* smooth between the steps */
    t = den_log2(t < 65536 ? 65536u : (uint32_t)t) - (16 << 16);
    t = t * 614 >> 8;                               /* the colours' pace: 2.4 a doubling */
    f = t >> 8 & 255;
    for (k = 0; k < 3; k++) {
        int32_t a = DEN_RGB[t >> 16 & 7][k], b = DEN_RGB[((t >> 16) + 1) & 7][k];
        rgb[k] += (uint32_t)(a * 256 + (b - a) * f);
    }
}

/* row y as 240 RGB565 pixels, MSB first as the panel takes them; lit: 256 full, less is darker. One point a pixel, or
 * four when it is fine */
static void den_row(uint32_t y, uint32_t lit, int fine, uint16_t *out)
{
    const uint32_t ns = fine ? 4u : 1u, sh = fine ? 26u : 24u;
    uint32_t x, s;
    for (x = 0; x < 240u; x++) {
        uint32_t rgb[3] = {0, 0, 0}, d = (uint32_t)DEN_BAYER[y & 3u][x & 3u] << (sh - 4u), c;
        for (s = 0; s < ns; s++)
            den_point(DEN_CX + ((int32_t)x * 2 - 239 + (int32_t)(s & 1u)) * DEN_HALF,
                      DEN_CY + ((int32_t)y * 2 - (int32_t)DEN_ROWS + 1 + (int32_t)(s >> 1)) * DEN_HALF, rgb);
        /* (at most 255 * 256 * 4 * 256 * 63 and the dither: under 2^32) */
        c = (rgb[0] * lit * 31u + d) >> sh << 11 | (rgb[1] * lit * 63u + d) >> sh << 5 | (rgb[2] * lit * 31u + d) >> sh;
        out[x] = (uint16_t)(c >> 8 | c << 8);
    }
}
