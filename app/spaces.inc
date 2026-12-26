/* spaces.inc: the worlds made for the screen's own resolution at its own pace: no loop a pixel, everything a lookup.
 * Included by core.c; drawn straight to the screen (direct.inc), the whole 240 x 240 while the bars are away
 * (app.c). Rows here are the screen's, 0 .. 239; what a picture needs is set up once (sp_prep), its rows then in any
 * order. All state is in the shared pool, the tail included.
 *   19 LIVING JULIA  each picture folded out of the last at z^2 + c (one step a pixel: the last picture holds the
 *                    others); the notes drop rings, the set multiplies them; the tension and the chord move c
 *   31 RINGWORLD, 32 AURORA, 33 CANYON  a flight over a fractal land, a column at a time, front to back
 *   34 KLEINIAN      a limit set's spiral: in log-polar round its ends it repeats, so one tile is the endless dive
 *   35 BLACK HOLE    light bent round it: a ray stays in a plane, so where it meets the disc is a table of two
 *                    numbers, and the eye goes round freely
 *   36 LOG FOLD      z -> log(|z| folded) + c, over and over: two steps a pixel, the rest from a map that is folded
 *                    out of itself a step a picture
 *   37 CURRENTS      Turing patterns of four sizes in one body, the sizes streaming apart */
#include "spaces_data.h"
#define SP_FIRST 31
#define SP_LAST 37
static int sp_world(int w) /* (declared in graphics.inc) */
{
     return w == 19 || keep_world(w) || (w >= SP_FIRST && w <= SP_LAST);
}
#define SP_INL static inline __attribute__((always_inline))
/* ---- the colours: 64 hues x 128 lights, white over the brightest; the places between dithered */
typedef uint16_t SpLut[64 * 128];
static float sp_soft(float v) /* (0 .. 1 and over: the top rounded) */
{
    if (v < 0) return 0;
    return v < .75f ? v : 1 - .0625f / (v - .5f);
}
static int sp_now = -1; /* the picture's world */
static int sp_be; /* the rows go straight to the panel: its byte order (morph_direct_be) */
SP_INL uint16_t sp_way(uint32_t v) { return (uint16_t)(sp_be ? (v >> 8 | v << 8) : v); }
/* a table of 64 hues x 128 tones: a tone's light k and white w (256 = 1), and its hue's shift, 64ths. All the light a
 * dot has is in its tone, so a dot is a look and no more */
static int sp_all; /* a world just entered: all of the table; else every other hue by turns */
static void sp_table(uint16_t *lut, const Ink *hue, const uint16_t *k, const uint16_t *w, const uint8_t *shift)
{
    static int odd;
    uint8_t f5[256], f6[256]; /* (the light rounded off at the top, in the panel's 5 and 6 bits; 64 = 1) */
    for (int i = 0; i < 256; i++) {
        const float v = sp_soft(i * (1 / 64.f));
        f5[i] = (uint8_t)(v * 31 + .5f), f6[i] = (uint8_t)(v * 63 + .5f);
    }
    int c[64][3];
    for (int h = 0; h < 64; h++) c[h][0] = (int)(hue[h].r * 256), c[h][1] = (int)(hue[h].g * 256), c[h][2] = (int)(hue[h].b * 256);
    odd ^= 1;
    for (int h = sp_all ? 0 : odd; h < 64; h += sp_all ? 1 : 2)
        for (int t = 0; t < 128; t++) {
            const int *q = c[(h + shift[t]) & 63], a = k[t], b = w[t] * 256 + 512;
            int x = (q[0] * a + b) >> 10, y = (q[1] * a + b) >> 10, z = (q[2] * a + b) >> 10;
            x = x < 0 ? 0 : x > 255 ? 255 : x, y = y < 0 ? 0 : y > 255 ? 255 : y, z = z < 0 ? 0 : z > 255 ? 255 : z;
            lut[h << 7 | t] = sp_way((uint32_t)(f5[x] << 11 | f6[y] << 5 | f5[z]));
        }
}
/* the light, 0 .. 1.25; white: how much of it over the top half */
static void sp_lut(uint16_t *lut, const Ink *hue, float white, float gain)
{
    uint16_t k[128], w[128];
    uint8_t no[128];
    for (int v = 0; v < 128; v++) {
        const float g = v * (1.25f / 127), h = maxf(0, g - .6f);
        k[v] = (uint16_t)(256 * g * gain), w[v] = (uint16_t)minf(1020, 256 * white * h * h * 2.4f * gain), no[v] = 0;
    }
    sp_table(lut, hue, k, w, no);
}
static const uint8_t sp_by[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
/* h: 0 .. 255, round; v: the light, 256 = 1 (to 319); d: the pixel's dither, 0 .. 15 */
SP_INL uint16_t sp_ink(const uint16_t *lut, int h, int v, int d)
{
    h = (h + (d >> 2)) >> 2 & 63, v = ((v + (d >> 1)) * 103) >> 8;
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    return lut[h << 7 | v];
}
/* a colour of ten bits a channel, dithered to the screen's */
SP_INL uint32_t sp_deep(float r, float g, float b) /* (0 .. 1) */
{
    r = sp_soft(r), g = sp_soft(g), b = sp_soft(b);
    return (uint32_t)(int)(r * 990) << 20 | (uint32_t)(int)(g * 1006) << 10 | (uint32_t)(int)(b * 990);
}
SP_INL uint16_t sp_shallow(uint32_t c, int d)
{
    c += (uint32_t)(d * 2) << 20 | (uint32_t)d << 10 | (uint32_t)(d * 2);
    return sp_way((c >> 25 & 31) << 11 | (c >> 14 & 63) << 5 | (c >> 5 & 31));
}
SP_INL uint32_t sp_mix(uint32_t a, uint32_t b, uint32_t w) /* w of b, /32: channels of ten bits, two and one at a time */
{
    const uint32_t a0 = a & 0x3FF003FFu, b0 = b & 0x3FF003FFu; /* (r and b: 20 bits apart, w's 5 fit) */
    const uint32_t rb = (((a0 >> 5) * (32 - w) + (b0 >> 5) * w)) & 0x3FF003FFu;
    const uint32_t g = ((a >> 10 & 1023) * (32 - w) + (b >> 10 & 1023) * w) >> 5;
    return rb | g << 10;
}
static Ink sp_pal(const float *q, float t)
{
    return ink(q[0] + q[3] * vc(6.2831853f * (t + q[6])), q[1] + q[4] * vc(6.2831853f * (t + q[7])), q[2] + q[5] * vc(6.2831853f * (t + q[8])));
}
static float sp_smooth(float a, float b, float x)
{
    x = sat((x - a) / (b - a));
    return x * x * (3 - 2 * x);
}
SP_INL float sp_exp(float x) { return x < -16 ? 0 : cam_exp2(x * 1.442695f); } /* e^x, x <= 0 */
static const float SP_PAL[3][9] = {{.46f, .40f, .54f, .48f, .40f, .44f, .02f, .18f, .42f},
                                   {.38f, .48f, .56f, .40f, .44f, .42f, .60f, .42f, .26f},
                                   {.56f, .38f, .46f, .44f, .36f, .44f, .98f, .24f, .50f}};
/* the music's push on the pace: 1 at rest, 2.6 at the busiest */
static float sp_go(void) { return .55f + 1.6f * sat(vis_activity) + .5f * sat(vis_motion); }
static float sp_chord(int fresh, float dt) /* the chord as a turn of the colours, eased the short way round */
{
    static float k;
    float d = music_chord() - k;
    d -= flr(d + .5f);
    k = fresh ? music_chord() : k + d * minf(1, dt / 3);
    k -= flr(k);
    return k;
}
static float sp_beat(void) { return minf(1, maxf(vis_kick, .7f * vis_hit)); }

/* ------------------------------------------------------------------------------------------- LIVING JULIA --- */
#define JS 1.42f /* (half the view, z) */
typedef struct {
    uint8_t edge[4];        /* (the last dot's right hand neighbour: read, never seen) */
    uint8_t g[2][121][240]; /* the light: the upper half (z and -z the same), and its next row for the blends */
    uint8_t h[2][60][61];   /* the hue, a value a square of 4 x 4 */
    SpLut lut;
    float a, r[4], x[4], y[4], k[4]; /* c's way round; the rings: size, place, light */
    float t, cr, ci, vr, vi;
    int cur, turn, nn;
} SpJulia;
_Static_assert(sizeof(SpJulia) <= sizeof pool, "LIVING JULIA");
#define spj (*(SpJulia *)(void *)&pool)
static void sp_ring(uint8_t (*g)[240], float X, float Y, float R, float W, float k) /* a ring of light, on z and -z */
{
    for (int m = 0; m < 2; m++, X = 239 - X, Y = 239 - Y) {
        const int y0 = bound((int)(Y - R - 3 * W), 0, 120), y1 = bound((int)(Y + R + 3 * W) + 1, 0, 120);
        const float out2 = (R + 3 * W) * (R + 3 * W), in = maxf(0, R - 3 * W), in2 = in * in, iw = 1 / (W * W);
        for (int y = y0; y < y1; y++) {
            const float dy = y - Y, a = rootf(out2 - dy * dy), b = rootf(in2 - dy * dy);
            const int x0 = bound((int)(X - a), 0, 240), x1 = bound((int)(X + a) + 1, 0, 240);
            const int s0 = (int)(X - b) + 1, s1 = (int)(X + b);
            for (int x = x0; x < x1; x++) {
                if (x == s0 && s1 > x) x = s1; /* (over the hole) */
                if (x >= x1) break;
                const float dx = x - X, d = rootf(dx * dx + dy * dy) - R, q = d * d * iw;
                if (q > 9) continue;
                const float e = 1 - q * (1 / 9.f);
                const int v = (int)(k * e * e * e * 255);
                if (v > g[y][x]) g[y][x] = (uint8_t)v;
            }
        }
    }
}
static void julia_prep(int world, float e, float c)
{
    const int fresh = wl_enter(world);
    float dt = wl_dt();
    if (fresh) {
        for (uint32_t i = 0; i < sizeof(SpJulia); i++) ((uint8_t *)&spj)[i] = 0;
        spj.a = .9f + 1.1f * (cfg[SCENE] % 5);
        spj.nn = vis_nnote;
        for (int i = 0; i < 4; i++) spj.x[i] = 119.5f + 50 * vc(i * 1.57f), spj.y[i] = 119.5f + 50 * vs(i * 1.57f), spj.r[i] = 26;
        spj.k[0] = 1;
    }
    const float go = sp_go(), t = spj.t += dt * go;
    /* c along the Mandelbrot set's rim, in and out of it: whole, lace, dust */
    spj.a += dt * go * .075f;
    if (spj.a > 6.2831853f) spj.a -= 6.2831853f;
    const float a = spj.a + .5f * music_chord(), r = 1.055f + .03f * vs(t * .31f) + .035f * vis_tension;
    const float wr = r * (.5f * vc(a) - .25f * vc(2 * a)), wi = r * (.5f * vs(a) - .25f * vs(2 * a));
    const float k = fresh ? 1 : minf(1, dt * 1.5f);
    spj.cr += (wr - spj.cr) * k, spj.ci += (wi - spj.ci) * k;
    const int was = spj.cur, now = spj.cur ^= 1;
    uint8_t(*src)[240] = spj.g[was], (*dst)[240] = spj.g[now];
    const int turns = fresh ? 8 : 1;
    for (int turn = 0; turn < turns; turn++) {
        if (turn) src = spj.g[now ^ (turn & 1) ^ 1], dst = spj.g[now ^ (turn & 1)];
        const int K = (int)(JS / 480 * 65536 + .5f), cu = (int)((spj.cr * 120 / JS + 119.5f) * 65536), cv0 = (int)((spj.ci * 120 / JS + 119.5f) * 65536);
        const int fade = (int)(256 * (1 - minf(.2f, .075f + dt * .8f)));
        for (int y = 0; y < 120; y++) {
            const int yi = 2 * y - 239;
            uint8_t *d = dst[y];
            int u = (239 * 239 - yi * yi) * K + cu, du = (-4 * 239 + 4) * K, v = -239 * yi * 2 * K + cv0;
            const int dv = 4 * yi * K;
            for (int x = 0; x < 240; x++, u += du, du += 8 * K, v += dv) {
                uint32_t p = (uint32_t)u, q = (uint32_t)v;
                if (p >= 239u << 16 || q >= 239u << 16) {
                    d[x] = 0;
                    continue;
                }
                if (q >= 120u << 16) p = (239u << 16) - p, q = (239u << 16) - q;
                const uint8_t *s = &src[q >> 16][p >> 16];
                const int fx = p >> 8 & 255, fy = q >> 8 & 255;
                const int m = s[0] * 256 + (s[1] - s[0]) * fx, n = s[240] * 256 + (s[241] - s[240]) * fx;
                d[x] = (uint8_t)(((m >> 4) * 16 + ((n - m) >> 4) * (fy >> 4)) * fade >> 16);
            }
        }
        /* the notes: a ring each, where its pitch says; the oldest gives way */
        int nx[4], ny[4];
        const int n = turn ? 0 : wl_notes(nx, ny);
        for (int i = 0; i < n; i++) {
            const int j = spj.nn++ & 3;
            const float w = nx[i] * (6.2831853f / WG_W) + .3f * i, q = 44 + ny[i] * .35f;
            spj.x[j] = 119.5f + q * vc(w), spj.y[j] = 119.5f + q * vs(w), spj.r[j] = 13 + 20 * (1 - nx[i] * (1.f / WG_W)), spj.k[j] = 1;
        }
        float most = 0;
        for (int i = 0; i < 4; i++) {
            if (!turn) {
                const float w = dt * go * (i & 1 ? -.42f : .33f), co = vc(w), si = vs(w), X = spj.x[i] - 119.5f, Y = spj.y[i] - 119.5f;
                spj.x[i] = 119.5f + X * co - Y * si, spj.y[i] = 119.5f + X * si + Y * co;
                spj.k[i] *= 1 - minf(1, dt * .75f);
            }
            most = maxf(most, spj.k[i]);
        }
        if (most < .8f) { /* (in a lull two stay, dimmer) */
            const int j = spj.nn & 3, o = (j + 2) & 3;
            spj.k[j] = maxf(spj.k[j], .9f), spj.k[o] = maxf(spj.k[o], .7f);
        }
        for (int i = 0; i < 4; i++)
            if (spj.k[i] > .06f) sp_ring(dst, spj.x[i], spj.y[i], spj.r[i] * (1 + .10f * vis_kick), 1.9f, spj.k[i]);
        for (int x = 0; x < 240; x++) dst[120][x] = dst[119][239 - x];
    }
    if (dst != spj.g[now]) spj.cur ^= 1;
    { /* the hue: a fifth its own, the rest the last picture's at z^2 + c */
        const float K = JS / 30, cu = spj.cr * 30 / JS + 29.5f, cv = spj.ci * 30 / JS + 29.5f;
        const int o = spj.turn, far = (int)(127 + 127 * vs(t * .8f));
        spj.turn ^= 1;
        uint8_t(*hs)[61] = spj.h[o], (*hd)[61] = spj.h[o ^ 1];
        const float ds = vs(2.6f * JS / 30), dc = vc(2.6f * JS / 30);
        for (int y = 0; y < 60; y++) {
            const float Y = y - 29.5f, ph = 1.7f * (Y * JS / 30) * (Y * JS / 30) - t * .9f;
            float s1 = vs(ph - 2.6f * JS * 29.5f / 30), c1 = vc(ph - 2.6f * JS * 29.5f / 30);
            for (int x = 0; x < 60; x++) {
                const float X = x - 29.5f, u = (X * X - Y * Y) * K + cu, v = 2 * X * Y * K + cv;
                int q = far * 256;
                if (u > 0 && v > 0 && u < 58.9f && v < 58.9f) {
                    const int i = (int)u, j = (int)v, fx = (int)((u - i) * 256), fy = (int)((v - j) * 256);
                    const uint8_t *s = &hs[j][i];
                    const int m = s[0] * 256 + (s[1] - s[0]) * fx, n2 = s[61] * 256 + (s[62] - s[61]) * fx;
                    q = m + ((n2 - m) >> 8) * fy;
                    const float ed = maxf(vf(u - 29.5f), vf(v - 29.5f));
                    if (ed > 23) q += (int)((far * 256 - q) * minf(1, (ed - 23) * (1 / 6.5f)));
                }
                hd[y][x] = (uint8_t)((q * 205 + (int)((128 + 126 * s1) * 256) * 51 + (sp_by[(y & 3) * 4 + (x & 3)] << 12)) >> 16);
                const float w = s1 * dc + c1 * ds;
                c1 = c1 * dc - s1 * ds, s1 = w;
            }
            hd[y][60] = hd[y][59];
        }
    }
    Ink hue[64];
    for (int i = 0; i < 64; i++) hue[i] = sp_pal(SP_PAL[cfg[SCENE] % 3], i * (1 / 64.f) + vis_pal + t * .012f + .3f * c);
    uint16_t lk[128], lw[128];
    uint8_t shift[128];
    for (int i = 0; i < 128; i++) {
        const float g = i * (1 / 127.f), l = .16f + .05f * e + 1.05f * g * g, h = maxf(0, l - .6f);
        lk[i] = (uint16_t)(256 * l * px_gain), lw[i] = (uint16_t)(256 * .6f * h * h * 2.4f * px_gain), shift[i] = (uint8_t)(i * 45 >> 8);
    }
    sp_table(spj.lut, hue, lk, lw, shift);
}
/* a row of it: a dot's tone is its light, and more where it falls off to the right and down */
SP_INL void julia_dots(const uint8_t *s, int dir, int down, const int *h, const uint8_t *by, uint16_t *out)
{
    const uint16_t *lut = spj.lut;
    const int d0 = by[0] >> 1, d1 = by[1] >> 1, d2 = by[2] >> 1, d3 = by[3] >> 1, e0 = by[0] << 2, e1 = by[1] << 2, e2 = by[2] << 2, e3 = by[3] << 2;
    int v = s[0];
    for (int i = 0; i < 60; i++) {
        int q = h[i];
        const int dq = (h[i + 1] - q) >> 2;
#define JD(D, E)                                                                                                            \
    {                                                                                                                       \
        const int nx = s[dir], t0 = 2 * v + ((-nx - s[down]) >> 1) + D, t = t0 < 0 ? 0 : t0 > 255 ? 255 : t0;               \
        *out++ = lut[((q + E) & 0xFC0) << 1 | t >> 1];                                                                      \
        v = nx, s += dir, q += dq;                                                                                          \
    }
        JD(d0, e0) JD(d1, e1) JD(d2, e2) JD(d3, e3)
#undef JD
    }
}
static void julia_row(int y, uint16_t *out)
{
    const uint8_t(*g)[240] = (const uint8_t(*)[240])spj.g[spj.cur];
    const uint8_t(*hh)[61] = (const uint8_t(*)[61])spj.h[spj.turn];
    const int up = y < 120, q = y - 2, j = q < 0 ? 0 : q >> 2, j1 = q < 0 ? 0 : j < 59 ? j + 1 : 59, fw = q < 0 ? 0 : 2 * (q & 3) + 1;
    int h[62]; /* (the hue at every 4th dot, 64 hues of 64 steps: 448 of 4096 a whole one) */
    int p = hh[j][0] * (8 - fw) + hh[j1][0] * fw;
    for (int i = 0; i < 61; i++) {
        const int n = hh[j][i] * (8 - fw) + hh[j1][i] * fw;
        h[i] = ((p + n) * 7) >> 4, p = n;
    }
    const uint8_t *by = &sp_by[(y & 3) * 4];
    if (up) julia_dots(&g[y][0], 1, 240, h, by, out);
    else julia_dots(&g[239 - y][239], -1, y == 239 ? 0 : -240, h, by, out);
}

/* ----------------------------------------------------------------------------------------------- KLEINIAN --- */
#define KN 31 /* the view's points in log-polar, every 8th pixel */
typedef struct {
    uint16_t t[44400]; /* the tile, and its halves (256 x 128, 128 x 64 .. 16 x 8; each a row and a column over): how deep in a ball | its light from one side << 8 */
    SpLut lut;
    uint32_t look[256]; /* by the depth: the light << 16 | the hue's shift */
    float zoom, turn, t0, ax, ay, bx, by, cr, sr, hue;
    int row; /* the points' row there is */
    uint32_t u[2][KN], v[2][KN];
    int16_t h[2][KN], lv[2][KN]; /* the hue, 1/16; the tile's size to look in, 1/16 */
    uint8_t bad[2][KN];
} SpKlein;
_Static_assert(sizeof(SpKlein) <= sizeof pool, "KLEINIAN");
#define spk (*(SpKlein *)(void *)&pool)
static const uint16_t spk_at[5] = {0, 33153, 41538, 43683, 44244};
/* a point of the screen: its place in the tile (turns, 2^32), its hue, the tile's size for it; 1: too near an end to
 * go straight to the next point 8 dots on, 2: to any */
static int klein_at(float x, float y, uint32_t *u, uint32_t *v, int *h, int *lv)
{
    const float X = (x - 119.5f) * (1 / 120.f), Y = (y - 119.5f) * (1 / 120.f), xx = X * spk.cr - Y * spk.sr, yy = X * spk.sr + Y * spk.cr;
    const float px = xx - spk.ax, py = yy - spk.ay, qx = xx - spk.bx, qy = yy - spk.by;
    const float p2 = px * px + py * py + 1e-7f, q2 = qx * qx + qy * qy + 1e-7f;
    const float lr = .34657359f * (fract_log2(p2) - fract_log2(q2)), ar = anglef(py, px) - anglef(qy, qx);
    const float L = lr + spk.zoom, A = ar + spk.turn;
    const float D = 1 / (SPK_AX * SPK_BY - SPK_AY * SPK_BX);
    float a = (L * SPK_BY - A * SPK_BX) * D, b = (A * SPK_AX - L * SPK_AY) * D;
    a -= flr(a), b -= flr(b);
    *v = (uint32_t)(int)(a * 65535) << 16, *u = (uint32_t)(int)(b * 65535) << 16;
    *h = (int)((.10f * lr + spk.hue) * 4096);
    const float sx = spk.ax - spk.bx, sy = spk.ay - spk.by;
    /* the tile's texels a pixel: |A - B| / (|p| |q|) / 120 x 306 a unit */
    *lv = (int)(16 * (.5f * fract_log2(maxf(1e-9f, (sx * sx + sy * sy) * 6.5f / (p2 * q2))) + .1f));
    return p2 < .014f || q2 < .014f ? 2 : p2 < .05f || q2 < .05f;
}
static void klein_prep(int world, float e, float c)
{
    const int fresh = wl_enter(world);
    const float dt = wl_dt();
    if (fresh) {
        for (int l = 0; l < 5; l++) {
            const int w = 256 >> l, h = 128 >> l, S = w + 1;
            const uint16_t *s = spk.t + spk_at[l ? l - 1 : 0];
            uint16_t *d = spk.t + spk_at[l];
            for (int j = 0; j <= h; j++)
                for (int i = 0; i <= w; i++) {
                    const int I = i & (w - 1), J = j & (h - 1);
                    const uint16_t *p = s + 2 * (J * (2 * w + 1) + I);
                    d[j * S + i] = l ? (uint16_t)((p[0] + p[1] + p[2 * w + 1] + p[2 * w + 2] + 2) >> 2) : sp_spiral[J * 256 + I];
                }
        }
        for (int l = 0; l < 5; l++) { /* (its light, by how the depth falls off across a cell) */
            const int w = 256 >> l, h = 128 >> l, S = w + 1;
            uint16_t *t = spk.t + spk_at[l];
            for (int j = 0; j < h; j++)
                for (int i = 0; i < w; i++) {
                    uint16_t *q = t + j * S + i;
                    const int a = q[0] & 255;
                    int k = ((q[S + 1] & 255) - a) * 3 + ((q[S] & 255) - a) * 2;
                    k = l > 1 ? k >> 1 : k, k = k < -110 ? -110 : k > 140 ? 140 : k;
                    q[0] = (uint16_t)(a | ((256 + k) >> 1) << 8);
                }
        }
        spk.zoom = spk.turn = spk.t0 = 0;
    }
    const float go = sp_go(), t = spk.t0 += dt * go;
    spk.zoom += dt * (.20f * go + .5f * sp_beat()) * (vis_tension < -.4f ? -1 : 1);
    (void)e;
    spk.turn += dt * (.05f * go + .35f * vis_chordkick);
    { /* (whole tiles taken off, so it goes on for ever as exactly as it began) */
        const float D = 1 / (SPK_AX * SPK_BY - SPK_AY * SPK_BX);
        const float a = flr((spk.zoom * SPK_BY - spk.turn * SPK_BX) * D), b = flr((spk.turn * SPK_AX - spk.zoom * SPK_AY) * D);
        spk.zoom -= a * SPK_AX + b * SPK_BX, spk.turn -= a * SPK_AY + b * SPK_BY;
    }
    const float kch = sp_chord(fresh, dt);
    const float sep = 1.05f + .35f * vs(t * .17f) - .25f * vis_tension, w = .045f * t;
    spk.cr = vc(w), spk.sr = vs(w);
    spk.ax = -.5f * sep, spk.ay = .10f * vs(t * .31f), spk.bx = .5f * sep, spk.by = -.10f * vs(t * .27f);
    spk.hue = .5f + .12f * vs(t * .23f);
    spk.row = -99;
    Ink hue[64];
    for (int i = 0; i < 64; i++) hue[i] = sp_pal(SP_PAL[(cfg[SCENE] + 1) % 3], i * (1 / 64.f) + vis_pal + .3f * c + kch);
    const float beat = sp_beat();
    for (int v = 0; v < 256; v++) {
        const float q = (v - 128) * (1 / 127.f), h = minf(1, vf(q)), lace = sp_exp(-h * 15), in = sp_smooth(-.04f, .04f, q);
        const float g = (1.10f - .62f * h) * in + (.34f * (1 - h) + .07f) * (1 - in) + lace * (.10f + .35f * beat);
        const int hu = (v > 128 ? 77 : 0) + (v > 128 ? v - 128 : 128 - v) * 77 / 128; /* (256 a turn; h: 4096) */
        spk.look[v] = (uint32_t)(int)(206 * g) << 16 | (uint32_t)(hu << 4);
    }
    sp_lut(spk.lut, hue, .9f, px_gain);
}
/* n dots (4s, or one), their place going straight: d each a dot; l the tile's size */
SP_INL void klein_size(uint32_t u, uint32_t v, uint32_t du, uint32_t dv, int h, int dh, const uint8_t *by, int n, uint16_t *o, const int l)
{
    const int S = (256 >> l) + 1;
    const uint16_t *const t = spk.t + spk_at[l], *const lut = spk.lut;
    const uint32_t *const look = spk.look;
    u -= 1u << (23 + l), v -= 1u << (24 + l); /* (the texels' middles) */
#define KD(x)                                                                                                               \
    {                                                                                                                       \
        const uint16_t *const p = t + (v >> (25 + l)) * (uint32_t)S + (u >> (24 + l));                                      \
        const int a = p[0], fx = u >> (16 + l) & 255, fy = v >> (17 + l) & 255, z0 = a & 255, z1 = p[S] & 255, d = by[x];   \
        const int m = z0 * 256 + ((p[1] & 255) - z0) * fx, k = z1 * 256 + ((p[S + 1] & 255) - z1) * fx;                     \
        const uint32_t w = look[(uint32_t)(m * 256 + (k - m) * fy) >> 16];                                                  \
        int g = ((int)(w >> 16) * (a >> 8) + (d << 7)) >> 8;                                                                \
        g = g > 127 ? 127 : g;                                                                                              \
        o[x] = lut[(((uint32_t)h + w + (uint32_t)(d << 2)) << 1 & 0x1F80) | (uint32_t)g];                                   \
        u += du, v += dv, h += dh;                                                                                          \
    }
    if (n == 1) {
        KD(0)
        return;
    }
    for (; n > 0; n -= 4, o += 4) {
        KD(0) KD(1) KD(2) KD(3)
    }
#undef KD
}
static void klein_dots(uint32_t u, uint32_t v, uint32_t du, uint32_t dv, int h, int dh, int lv, const uint8_t *by, int n, uint16_t *o)
{
    const int l = lv >> 4;
    if (l <= 0) klein_size(u, v, du, dv, h, dh, by, n, o, 0);
    else if (l == 1) klein_size(u, v, du, dv, h, dh, by, n, o, 1);
    else if (l == 2) klein_size(u, v, du, dv, h, dh, by, n, o, 2);
    else if (l == 3) klein_size(u, v, du, dv, h, dh, by, n, o, 3);
    else klein_size(u, v, du, dv, h, dh, by, n, o, 4);
}
static void klein_row(int y, uint16_t *out)
{
    const int j = y >> 3, f = y & 7;
    if (spk.row != j) {
        for (int k = spk.row == j - 1; k < 2; k++) {
            const int s = (j + k) & 1;
            for (int i = 0; i < KN; i++) {
                uint32_t u, v;
                int h, lv;
                spk.bad[s][i] = (uint8_t)klein_at(i * 8, (j + k) * 8, &u, &v, &h, &lv);
                spk.u[s][i] = u, spk.v[s][i] = v, spk.h[s][i] = (int16_t)h, spk.lv[s][i] = (int16_t)bound(lv, -64, 128);
            }
        }
        spk.row = j;
    }
    const int s = j & 1, z = s ^ 1;
    const uint8_t *by = &sp_by[(y & 3) * 4];
    for (int i = 0; i < KN - 1; i++) {
        uint16_t *o = out + 8 * i;
        if (spk.bad[s][i] | spk.bad[s][i + 1] | spk.bad[z][i] | spk.bad[z][i + 1]) {
            uint32_t u[3], v[3]; /* (near an end: every 4th exactly; at it, every one) */
            int h[3], lv[3], at = 0;
            for (int x = 0; x < 3; x++) at |= klein_at(8 * i + 4 * x, y, &u[x], &v[x], &h[x], &lv[x]);
            if (at & 2) {
                for (int x = 0; x < 8; x++) {
                    klein_at(8 * i + x, y, &u[0], &v[0], &h[0], &lv[0]);
                    klein_dots(u[0], v[0], 0, 0, h[0], 0, lv[0] + by[x & 3], &by[x & 3], 1, o + x);
                }
                continue;
            }
            for (int x = 0; x < 2; x++)
                klein_dots(u[x], v[x], (uint32_t)((int32_t)(u[x + 1] - u[x]) >> 2), (uint32_t)((int32_t)(v[x + 1] - v[x]) >> 2), h[x], (h[x + 1] - h[x]) >> 2, lv[x] + by[(i + x) & 3],
                           by, 4, o + 4 * x);
            continue;
        }
        /* (the differences the short way round: the tile's turns wrap by themselves) */
#define KL(a, d) (a[s][i + d] + (uint32_t)((int32_t)(a[z][i + d] - a[s][i + d]) >> 3) * (uint32_t)f)
        const uint32_t u0 = KL(spk.u, 0), v0 = KL(spk.v, 0), u1 = KL(spk.u, 1), v1 = KL(spk.v, 1);
        const int32_t du = (int32_t)(u1 - u0) >> 3, dv = (int32_t)(v1 - v0) >> 3;
#undef KL
#define KH(a, d) ((a[s][i + d] * (8 - f) + a[z][i + d] * f) >> 3)
        const int l0 = KH(spk.lv, 0), h0 = KH(spk.h, 0), h1 = KH(spk.h, 1);
#undef KH
        klein_dots(u0, v0, (uint32_t)du, (uint32_t)dv, h0, (h1 - h0) >> 3, l0 + by[i & 3], by, 8, o);
    }
}

/* --------------------------------------------------------------------------------------------- BLACK HOLE --- */
#define BH_D 26.f    /* the eye's distance, the hole's radius 1 */
#define BH_RI 2.6f   /* the disc's edges */
#define BH_RO 11.f
#define BH_NR 160    /* the rays' table: 160 distances from the middle x 128 angles round the hole */
#define BH_NA 128
#define BH_STARS 110
typedef struct {
    uint16_t px[120][120]; /* a quarter of the screen: the ray's row in the table, 1/256 */
    uint8_t an[120][120];  /* its angle round the middle, a quarter turn 0 .. 255 */
    uint8_t r[BH_NR][BH_NA]; /* where it meets the disc's plane at that angle: 0 swallowed, 1 .. 254 the disc, 255 past it */
    uint8_t gas[128][128];  /* the disc as it is now, by the distance and the way round: how bright */
    uint8_t is[BH_NR][32];  /* by the ray's row, and two cells of its angle: the disc is there, the near crossing 1, the far 2 */
    uint16_t ramp[16][256], sky[16][BH_NR]; /* the screen's colours, by the dither */
    uint32_t dim[32], dark[BH_NR]; /* (their depths, where the one shows through the other) */
    uint8_t cover[256];
    float beta[BH_NR];     /* where the ray came from: the angle off straight behind */
    uint32_t way[1025];    /* by the ray's angle: its way round the disc << 16 | its side's light << 8 | the table's place in the disc's plane */
    float sx[BH_STARS], sy[BH_STARS];
    int16_t head[240], next[420];
    uint8_t dx[420], dv[420];
    float t, el, roll, orbit, fo;
    int nd;
} SpHole;
_Static_assert(sizeof(SpHole) <= sizeof pool, "BLACK HOLE");
#define sph (*(SpHole *)(void *)&pool)
static float hole_ray(int i) /* a table's row: its distance from the middle, pixels; closest together round the shadow's edge */
{
    const float u = i * (1.f / (BH_NR - 1));
    if (u < .30f) return 30 * u / .30f * (2 - u / .30f);
    const float v = (u - .30f) / .70f;
    return 30 + 12 * v + 132 * v * v * v;
}
static void hole_dot(int x, int y, int v)
{
    if (x < 0 || x > 239 || y < 0 || y > 239 || sph.nd >= 420 || v < 3) return;
    const int n = sph.nd++;
    sph.dx[n] = (uint8_t)x, sph.dv[n] = (uint8_t)(v > 31 ? 31 : v), sph.next[n] = sph.head[y], sph.head[y] = (int16_t)n;
}
static void hole_enter(void)
{
    for (uint32_t i = 0; i < sizeof(SpHole); i++) ((uint8_t *)&sph)[i] = 0;
    sph.fo = 3.05f;
    for (int i = 0; i < BH_NR; i++) { /* the rays, each in its plane: u = 1/r, u'' = 1.5 u^2 - u */
        const float th = maxf(1e-4f, hole_ray(i) * (1 / (120 * 3.05f)));
        float u = 1 / BH_D, w = u / th * (1 - .5f * th * th), last = 0; /* (du/dangle, inward) */
        const float h = 6.2831853f / BH_NA / 8;
        int gone = 0;
        for (int k = 0; k < BH_NA; k++) {
            float r = u > 1e-4f ? 1 / u : 1e4f;
            int q = gone == 1 ? 0 : gone == 2 || r >= BH_RO ? 255 : r <= BH_RI ? 1 : 1 + (int)((r - BH_RI) * (253 / (BH_RO - BH_RI)));
            sph.r[i][k] = (uint8_t)q;
            for (int m = 0; m < 8 && !gone; m++) { /* (a leapfrog) */
                w += .5f * h * (1.5f * u * u - u), u += h * w, w += .5f * h * (1.5f * u * u - u);
                last += h;
                if (u >= 1) gone = 1;
                else if (u <= .002f) gone = 2;
            }
        }
        /* (still going round: on to where it leaves) */
        for (int m = 0; m < 400 && !gone; m++) {
            w += .5f * h * (1.5f * u * u - u), u += h * w, w += .5f * h * (1.5f * u * u - u), last += h;
            if (u >= 1) gone = 1;
            else if (u <= .002f) gone = 2;
        }
        sph.beta[i] = gone == 2 ? last - 3.14159265f : 99;
    }
    for (int y = 0; y < 120; y++)
        for (int x = 0; x < 120; x++) {
            const float X = x + .5f, Y = y + .5f, d = rootf(X * X + Y * Y);
            int lo = 0, hi = BH_NR - 1;
            while (hi - lo > 1) {
                const int m = (lo + hi) >> 1;
                if (hole_ray(m) <= d) lo = m;
                else hi = m;
            }
            const float a = hole_ray(lo), b = hole_ray(hi);
            sph.px[y][x] = (uint16_t)minf((BH_NR - 1) * 256 - 1, (lo + (d - a) / (b - a)) * 256);
            sph.an[y][x] = (uint8_t)(anglef(Y, X) * (256 / 1.5707964f));
        }
    for (int i = 0; i < BH_NR - 1; i++) /* (a cell is the disc's if any of its corners is) */
        for (int k = 0; k < 128; k++)
            for (int m = 0; m < 4; m++) {
                const int q = sph.r[i + (m >> 1)][(k + (m & 1)) & 127];
                if (q > 0 && q < 255) sph.is[i][(k & 63) >> 1] |= (uint8_t)(1 << (k >> 6));
            }
    for (int i = 0; i < 256; i++) sph.cover[i] = (uint8_t)minf(255, i * 3 + minf(1, i * .125f) * 60);
    for (int i = 0; i < BH_STARS; i++) sph.sx[i] = .96f * wl_randf() - .48f, sph.sy[i] = .80f * wl_randf() - .40f;
    sph.el = .14f, sph.roll = .22f;
}
static void hole_prep(int world, float e, float c)
{
    if (wl_enter(world)) hole_enter();
    const float dt = wl_dt(), go = sp_go(), t = sph.t += dt * go, beat = sp_beat();
    /* the eye: up and down over the disc's plane with the tension, rolling slowly */
    const float wel = .24f + .17f * vs(t * .13f) + .16f * vis_tension, wro = .24f * vs(t * .09f + .8f);
    sph.el += (clampf(wel, .05f, .62f) - sph.el) * minf(1, dt * .8f), sph.roll += (wro - sph.roll) * minf(1, dt);
    const float ce = vc(sph.el), se = vs(sph.el);
    for (int i = 0; i <= 1024; i++) {
        const float a = i * (6.2831853f / 1024) + sph.roll, ca = vc(a), sa = vs(a);
        float p = anglef(-se, sa * ce); /* where the ray's plane cuts the disc's: 0 .. half a turn */
        if (p < 0) p += 3.14159265f;
        const float cp = vc(p), sp = vs(p), X = -ce * cp + sp * sa * se, Y = sp * ca;
        float z = anglef(Y, X) * (65536 / 6.2831853f);
        const uint32_t cut = (uint32_t)(int)minf(255, p * (256 / 3.14159265f));
        const float n = Y / rootf(X * X + Y * Y + 1e-6f), d = 1 + .50f * n; /* (the side coming at us brighter) */
        sph.way[i] = (uint32_t)((int)z & 0xFFFF) << 16 | (uint32_t)(int)minf(255, d * d * d * 74) << 8 | cut;
    }
    /* each distance goes at its own pace; two copies, one fading in as the other winds up too far */
    const float T = 7, c0 = fract(t / T), c1 = fract(t / T + .5f);
    const int wt = (int)(256 * (1 - vf(2 * c0 - 1)));
    for (int i = 0; i < 128; i++) {
        const float r = BH_RI + (BH_RO - BH_RI) * i * (1 / 127.f), om = 9.5f / (r * rootf(r)) * (65536 / 6.2831853f) * T, u = i * (1 / 127.f);
        const float ed = sp_smooth(0, .06f, u) * sp_smooth(1, .5f, u), hot = (1 - u) * rootf(1 - u);
        const float wv = u - (1 - vis_chordkick) * 1.2f; /* (a chord: a wave of light outward) */
        const float ri = .80f + .20f * vs(r * 5.2f);
        const int rad = (int)minf(255, 150 * ed * ri * (.32f + 1.5f * hot) * (1 + .45f * beat * hot + 1.2f * vis_chordkick * maxf(0, 1 - vf(wv) * 7)));
        const uint32_t p0 = (uint32_t)(int)(om * c0), p1 = (uint32_t)(int)(om * c1 + 21000);
        const uint8_t *tx = sp_gas[i];
        uint8_t *o = sph.gas[i];
        uint32_t a = (0 - p0) >> 9 & 127, b = (0 - p1) >> 9 & 127;
        const int fa = (0 - p0) >> 1 & 255, fb = (0 - p1) >> 1 & 255; /* (as far between two of its grains, all the way round) */
        int a0 = tx[a], b0 = tx[b];
        for (int k = 0; k < 128; k++) {
            a = (a + 1) & 127, b = (b + 1) & 127;
            const int a1 = tx[a], b1 = tx[b];
            const int g = ((a0 * 256 + (a1 - a0) * fa) * wt + (b0 * 256 + (b1 - b0) * fb) * (256 - wt)) >> 16;
            o[k] = (uint8_t)(((24 + g) * rad >> 8) * 235 >> 8);
            a0 = a1, b0 = b1;
        }
    }
    static const float R[3][6] = {{1.25f, .52f, .16f, 1, .86f, .62f}, {.26f, .56f, 1.25f, .72f, .95f, 1.1f}, {1.15f, .26f, .60f, 1, .76f, .95f}};
    const float *q = R[cfg[SCENE] % 3];
    for (int i = 0; i < 256; i++) {
        const float v = i * (1 / 128.f) * px_gain, m = sat(v * .52f);
        const uint32_t k = sp_deep(v * mixf(q[0], q[3] * 1.1f, m), v * mixf(q[1], q[4] * 1.1f, m), v * mixf(q[2], q[5] * 1.1f, m));
        if (i < 32) sph.dim[i] = k;
        for (int d = 0; d < 16; d++) sph.ramp[d][i] = sp_shallow(k, d);
    }
    for (int i = 0; i < BH_NR; i++) {
        const float b = sph.beta[i];
        const float g = b > 9 ? 0 : (.045f + .06f * sp_smooth(.30f, 0, vf(b))) * (1 + .5f * e) * px_gain;
        const uint32_t k = sph.dark[i] = sp_deep(g * (.35f + .5f * q[0] * c), g * .30f, g * 1.0f);
        for (int d = 0; d < 16; d++) sph.sky[d][i] = sp_shallow(k, d);
    }
    /* the stars, each seen twice: past the hole on its own side, and round it on the other */
    for (int y = 0; y < 240; y++) sph.head[y] = -1;
    sph.nd = 0;
    sph.orbit += dt * go * .020f;
    const float cr = vc(sph.roll), sr = vs(sph.roll);
    for (int i = 0; i < BH_STARS; i++) {
        float X = sph.sx[i] + sph.orbit;
        X = X - .96f * flr(X / .96f + .5f);
        const float Y = sph.sy[i], x = X * cr + Y * sr, y = Y * cr - X * sr, d = rootf(x * x + y * y) + 1e-5f;
        const float tw = .75f + .25f * vs(t * 3 + i * 1.7f), mag = (.45f + .55f * ((i * 37 & 31) / 31.f)) * tw;
        for (int k = 0; k < 2; k++) {
            const float want = k ? -d : d;
            int lo = 0, hi = BH_NR - 1; /* (a ray's angle off straight behind: falls from the shadow's edge outward) */
            while (hi - lo > 1) {
                const int m = (lo + hi) >> 1;
                if (sph.beta[m] > 9 || -sph.beta[m] < want) lo = m;
                else hi = m;
            }
            const float a = -sph.beta[lo], b = -sph.beta[hi];
            if (sph.beta[lo] > 9) continue;
            const float ro = hole_ray(lo) + (hole_ray(hi) - hole_ray(lo)) * sat((want - a) / (b - a + 1e-9f)), s = (k ? -ro : ro) / d;
            if (ro > 172) continue;
            const float px = x * s, py = y * s, st = minf(9, .5f * ro / (d * 120 * 3.05f + 2)); /* (drawn out round it) */
            const int n = (int)st;
            for (int m = -n; m <= n; m++) {
                const float w = m / ro, X1 = px - py * w, Y1 = py + px * w;
                hole_dot((int)(X1 + 119.5f + .5f), (int)(Y1 + 119.5f + .5f), (int)(44 * mag * (k ? .6f : 1) / (1 + .15f * n) * (1 - vf(m) / (n + 1))));
            }
        }
    }
}
/* a dot with the disc in it */
static uint32_t hole_gas(int p, uint32_t way, int is, int d)
{
    const int f = p & 255, i = p >> 8, cut = way & 255, g = (cut & 3) * 64, dop = way >> 8 & 255;
    const uint8_t *r0 = &sph.r[i][cut >> 2], *r1 = r0 + BH_NA;
    int v = 0, cover = 0;
    if (is & 1) {
        const int t0 = r0[0] * 256 + (r0[1] - r0[0]) * g, t1 = r1[0] * 256 + (r1[1] - r1[0]) * g, r = (t0 * 256 + (t1 - t0) * f) >> 16;
        if (r > 1 && r < 254) {
            const uint8_t *q = sph.gas[r >> 1];
            const uint32_t u = way >> 25;
            const int I = (q[u] * 256 + (q[(u + 1) & 127] - q[u]) * (int)(way >> 17 & 255)) >> 8;
            v = I * dop >> 6, cover = sph.cover[I];
        }
    }
    if (is & 2 && cover < 250) {
        const int b0 = r0[64], b1 = r0[cut >= 252 ? -63 : 65], c0 = r1[64], c1 = r1[cut >= 252 ? -63 : 65];
        const int t0 = b0 * 256 + (b1 - b0) * g, t1 = c0 * 256 + (c1 - c0) * g, r = (t0 * 256 + (t1 - t0) * f) >> 16;
        if (r > 1 && r < 254) {
            const uint8_t *q = sph.gas[r >> 1];
            const uint32_t u = (way >> 25) ^ 64;
            const int I = (q[u] * 256 + (q[(u + 1) & 127] - q[u]) * (int)(way >> 17 & 255)) >> 8, far = 148 - dop; /* (the far side: the other way) */
            v += (I * (far < 14 ? 14 : far) >> 6) * (256 - cover) >> 8;
            if (sph.cover[I] > cover) cover = sph.cover[I];
        }
    }
    if (cover < 250 && v < 32) return v ? sp_shallow(sp_mix(sph.dark[i], sph.dim[v], (uint32_t)v), d) : sph.sky[d][i];
    return sph.ramp[d][v > 255 ? 255 : v];
}
/* half a row, from the middle outward: dir the screen's, turn the angle's (a0 + turn * the quarter's) */
SP_INL void hole_half(const uint16_t *px, const uint8_t *an, const uint32_t *way, const int turn, const uint8_t *by, const int dir, uint16_t *out)
{
    const int d0 = by[dir > 0 ? 0 : 3], d1 = by[dir > 0 ? 1 : 2], d2 = by[dir > 0 ? 2 : 1], d3 = by[dir > 0 ? 3 : 0];
    for (int n = 30; n--; px += 4, an += 4, out += 4 * dir) {
#define HD(k, d)                                                                                                            \
    {                                                                                                                       \
        const int p = px[k], is = sph.is[p >> 8][(way[turn * an[k]] & 255) >> 3];                                           \
        out[k * dir] = is ? (uint16_t)hole_gas(p, way[turn * an[k]], is, d) : sph.sky[d][p >> 8];                           \
    }
        HD(0, d0) HD(1, d1) HD(2, d2) HD(3, d3)
#undef HD
    }
}
static void hole_row(int y, uint16_t *out)
{
    const int up = y < 120, Y = up ? 119 - y : y - 120;
    const uint8_t *by = &sp_by[(y & 3) * 4];
    const uint16_t *px = sph.px[Y];
    const uint8_t *an = sph.an[Y];
    if (up) hole_half(px, an, sph.way + 512, -1, by, -1, out + 119), hole_half(px, an, sph.way, 1, by, 1, out + 120); /* (the screen's turn, 1024) */
    else hole_half(px, an, sph.way + 512, 1, by, -1, out + 119), hole_half(px, an, sph.way + 1024, -1, by, 1, out + 120);
    for (int n = sph.head[y]; n >= 0; n = sph.next[n]) {
        const int x = sph.dx[n];
        const uint16_t o = sp_way(out[x]);
        if ((o >> 5 & 63) + (o >> 11) + (o & 31) < 26) out[x] = sp_way(blk_mix(o, 0xffff, sph.dv[n]));
    }
}

/* ---------------------------------------------------------------------------------- RINGWORLD, AURORA, CANYON --- */
#define LD_NZ 124
typedef struct {
    uint8_t pic[240][240];  /* the land: its tone << 4 | the haze (0 .. 13), 14 the water, 15 the sky */
    uint8_t h[128 * 128], hi[128 * 128]; /* the heights; a cell's highest corner, and no lower than the water */
    uint32_t pal[256], sky[256], skyg[256];
    uint16_t ground[16][256]; /* the land's tones on the screen, by the dither */
    float k[LD_NZ];           /* the steps out: the scale there */
    int16_t dz[LD_NZ], up[LD_NZ], grit[LD_NZ]; /* how long, 1/512; a height a pixel there, 1/16; the most its own grain adds */
    uint8_t hz[LD_NZ], near[LD_NZ];
    float hy[240];
    int16_t hor[240];
    uint8_t top[241], beside[240], part[240]; /* a row: the first column whose land ends on the sky there (and the next one, 255 none); its share of that dot, /32 */
    uint8_t glow[240], cb[2][240];
    int16_t cy[2][240];
    uint8_t prof[256];
    uint32_t skin[32];           /* the planet: its bands, */
    uint8_t ball[256], edge[256], ring[256]; /* how it faces us by the distance from its middle, squared; its edge; its rings */
    int8_t wave[256];
    int16_t sx[70], sy[70];
    float t, px, pz, hd, camh, cs, sn;
    int col, look;
    uint32_t u0, v0;
} SpLand;
_Static_assert(sizeof(SpLand) <= sizeof pool, "RINGWORLD");
#define spl (*(SpLand *)(void *)&pool)
typedef struct {
    Ink tone[4], zen, hor, glow, water;
    float sea, amp, gx, px, py, r;
} LandLook;
static const LandLook LAND[3] = {
    {{{.07f, .04f, .17f}, {.34f, .13f, .33f}, {.84f, .40f, .42f}, {1.1f, .84f, .74f}}, {.03f, .02f, .13f}, {.92f, .36f, .38f}, {1, .62f, .34f}, {.10f, .07f, .24f}, .29f, 96, -.42f, .34f, .50f, .27f},
    {{{.01f, .04f, .10f}, {.05f, .18f, .36f}, {.32f, .60f, .78f}, {.96f, 1.04f, 1.06f}}, {.01f, .03f, .08f}, {.10f, .34f, .44f}, {.25f, .80f, .72f}, {.02f, .10f, .16f}, .26f, 104, .55f, -.48f, .70f, .13f},
    {{{.17f, .05f, .09f}, {.54f, .17f, .07f}, {1.0f, .45f, .17f}, {1.1f, .84f, .52f}}, {.10f, .05f, .16f}, {.98f, .58f, .30f}, {1, .86f, .55f}, {0, 0, 0}, -1, 112, -.42f, .30f, .62f, .20f}};
SP_INL int land_at(const uint8_t *m, uint32_t u, uint32_t v) /* a map between its points, 0 .. 65280 */
{
    const uint32_t i = u >> 25, j = v >> 25 << 7, i1 = (i + 1) & 127, j1 = (j + 128) & 16383;
    const int fx = u >> 17 & 255, fy = v >> 17 & 255;
    const int a = m[j | i] * 256 + (m[j | i1] - m[j | i]) * fx, b = m[j1 | i] * 256 + (m[j1 | i1] - m[j1 | i]) * fx;
    return a + ((b - a) * fy >> 8);
}
#define LD_U 8388608.f /* (a unit of the land, in turns of the map: 512 units round) */
static uint32_t land_turn(float x) /* (x in units, any size, to the map's turns) */
{
    x *= 1 / 512.f;
    x -= flr(x);
    return (uint32_t)(int)(x * 1073741824.f) << 2;
}
static void land_prep(int world, float e, float c)
{
    const int look = world - 31, fresh = wl_enter(world);
    const LandLook *L = &LAND[look];
    const float dt = wl_dt(), go = sp_go();
    (void)c;
    if (fresh) {
        const uint8_t *H = look == 2 ? sp_canyon_h : sp_alps_h;
        const int sea = L->sea > 0 ? (int)(L->sea * 255) + 1 : 0;
        for (int i = 0; i < 128 * 128; i++) {
            const int i1 = (i & ~127) | ((i + 1) & 127), j = (i + 128) & 16383, j1 = (i1 + 128) & 16383;
            int m = H[i] > H[i1] ? H[i] : H[i1];
            m = H[j] > m ? H[j] : m, m = H[j1] > m ? H[j1] : m;
            spl.h[i] = H[i], spl.hi[i] = (uint8_t)(m > sea ? m : sea);
        }
        float z = 3;
        for (int i = 0; i < LD_NZ; i++) {
            const int d = (int)(minf(3.2f, .55f + z * .02f) * 512 + .5f);
            spl.k[i] = 118 / z, spl.up[i] = (int16_t)(int)(16 * 65280 / 118.f * z / L->amp), spl.hz[i] = (uint8_t)(13 * 16 * (1 - sp_exp(-z * z * .0000075f)));
            spl.near[i] = (uint8_t)(z < 50 ? 255 * (1 - z / 50) : 0), spl.grit[i] = (int16_t)((39280 * spl.near[i] >> 11) + 1);
            z += d * (1 / 512.f), spl.dz[i] = (int16_t)d;
        }
        const float R = L->r * 120, R1 = (R + 1) * (R + 1);
        for (int i = 0; i < 256; i++) {
            const float r2 = i * R1 * (1 / 255.f), q = rootf((1.82f + i * (3.28f / 255)) * R * R) / R;
            spl.ball[i] = (uint8_t)(int)(145 * rootf(maxf(0, 1 - r2 / (R * R)))), spl.edge[i] = (uint8_t)(int)(32 * sat(R - rootf(r2) + .5f));
            const float a = sp_smooth(1.35f, 1.42f, q) * sp_smooth(2.25f, 2.16f, q) * (.62f + .38f * vs(q * 38));
            spl.ring[i] = (uint8_t)(int)(31 * a * (q > 1.76f && q < 1.84f ? .2f : .85f)), spl.wave[i] = (int8_t)(int)(127 * vs(i * (6.2831853f / 256)));
        }
        for (int i = 0; i < 70; i++) spl.sx[i] = (int16_t)(wl_rand() % 240), spl.sy[i] = (int16_t)(16 + wl_rand() % 150);
        spl.t = 40.f * (cfg[SCENE] % 7), spl.look = look;
        spl.px = 90 * look, spl.pz = 60 * (cfg[SCENE] % 9), spl.hd = .3f;
        spl.camh = 0;
    }
    const float t = spl.t += dt * go;
    /* the flight: turning as the music leans, faster as it moves; over what is ahead */
    const float turn = .16f * vs(t * .13f) + .10f * vs(t * .049f + 1);
    spl.hd += dt * go * turn * .5f;
    spl.sn = vs(spl.hd), spl.cs = vc(spl.hd);
    spl.px += dt * 15 * go * spl.sn, spl.pz += dt * 15 * go * spl.cs;
    spl.px -= 512 * flr(spl.px / 512), spl.pz -= 512 * flr(spl.pz / 512);
    spl.u0 = land_turn(spl.px), spl.v0 = land_turn(spl.pz);
    float g = 0;
    for (int i = 0; i < 9; i++) {
        const float a = land_at(spl.h, land_turn(spl.px + spl.sn * i * 7), land_turn(spl.pz + spl.cs * i * 7)) * (L->amp / 65280);
        g = maxf(g, maxf(a, L->sea * L->amp));
    }
    const float want = g + 13 + 9 * sat(.5f + .5f * vis_tension);
    spl.camh = fresh ? want : spl.camh + (want - spl.camh) * minf(1, dt * 1.1f);
    if (spl.camh < g + 4) spl.camh = g + 4;
    const float hor = 106 + 5 * vs(t * .21f), roll = clampf(-turn * .5f, -.11f, .11f), beat = sp_beat();
    for (int x = 0; x < 240; x++) {
        const float dx = (x - 119.5f) * (1 / 120.f), gx = dx - L->gx;
        spl.hy[x] = hor + dx * 120 * roll, spl.hor[x] = (int16_t)(int)spl.hy[x], spl.glow[x] = (uint8_t)(248 * sp_exp(-gx * gx * 1.6f));
    }
    for (int i = 0; i < 256; i++) { /* the sky by the height over the horizon, a pixel each; and with its glow */
        const float u = i * (1 / 120.f), w = 1 - sp_exp(-u * 2.6f), q = (.55f + .22f * beat) * sp_exp(-(u - .10f) * (u - .10f) * 7);
        const Ink a = light(mix(L->hor, L->zen, w), px_gain);
        spl.sky[i] = sp_deep(a.r, a.g, a.b);
        spl.skyg[i] = sp_deep(a.r + L->glow.r * q, a.g + L->glow.g * q, a.b + L->glow.b * q);
        spl.prof[i] = (uint8_t)(255 * sp_exp(-i * .036f));
    }
    const Ink hz = mix(L->hor, L->glow, .12f);
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) {
            const float v = i * (3 / 15.f), h = minf(1, j * (1 / 13.f));
            const int k = v >= 2 ? 2 : (int)v;
            const Ink a = light(mix(mix(L->tone[k], L->tone[k + 1], v - k), hz, h), px_gain * (1 + .10f * e * beat));
            const uint32_t q = spl.pal[i << 4 | j] = sp_deep(a.r, a.g, a.b);
            for (int d = 0; d < 16; d++) spl.ground[d][i << 4 | j] = sp_shallow(q, d);
        }
    static const Ink A[3] = {{.86f, .42f, .40f}, {.62f, .72f, .80f}, {.60f, .34f, .44f}}, B[3] = {{1, .78f, .58f}, {.85f, .92f, .98f}, {.92f, .62f, .52f}};
    for (int i = 0; i < 32; i++) {
        const Ink a = light(mix(A[look], B[look], i * (1 / 31.f)), px_gain);
        spl.skin[i] = sp_deep(a.r, a.g, a.b);
    }
    if (look == 1) /* the curtains, two, brighter as the notes sound */
        for (int m = 0; m < 2; m++)
            for (int x = 0; x < 240; x++) {
                const float X = (x - 119.5f) * (1 / 92.f) + m * 1.7f;
                const float f = .52f + .22f * m + .13f * vs(X * 2.1f + t * .35f + m) + .06f * vs(X * 5.3f - t * .6f);
                const float b = (.55f + .45f * vs(X * 23 + t * 1.3f * (m + 1) + 3 * vs(X * 4))) * (.42f + .30f * beat + .30f * vis_bloom);
                spl.cy[m][x] = (int16_t)(f * 120), spl.cb[m][x] = (uint8_t)(255 * sat(b));
            }
    for (int y = 0; y <= 240; y++) spl.top[y] = 255;
    spl.col = 0;
}
/* the next columns of the land; 1: more to do */
static int land_work(void)
{
    if (spl.col >= 240) return 0;
    const LandLook *L = &LAND[spl.look];
    const float amp = L->amp * (1 / 65280.f), sea = L->sea * 65280, camh = spl.camh;
    const int isea = (int)sea, cam = (int)(camh / amp);
    const uint8_t *const H = spl.h, *const hi = spl.hi, *const tones = spl.look == 2 ? sp_canyon_l : sp_alps_l;
    for (int x = spl.col; x < spl.col + 16; x++) {
        const float dx = (x - 119.5f) * (.95f / 120), rx = spl.sn + spl.cs * dx, rz = spl.cs - spl.sn * dx, hy = spl.hy[x];
        const int ru = (int)(rx * (LD_U / 512)), rv = (int)(rz * (LD_U / 512));
        uint32_t u = spl.u0 + (uint32_t)(ru * 1536), v = spl.v0 + (uint32_t)(rv * 1536);
        const uint8_t *by = &sp_by[x & 3];
        uint8_t *p = &spl.pic[0][x];
        float yb = 240;
        int yi = 240, last = 0, seen = -9, D = (int)((240 - hy) * 64); /* (the land's edge so far, from the horizon down, 1/64) */
        for (int i = 0; i < LD_NZ; u += (uint32_t)(ru * spl.dz[i]), v += (uint32_t)(rv * spl.dz[i]), i++) {
            const int over = cam - ((D - 20) * spl.up[i] >> 10); /* (as high as it must be to be seen: a third of a dot more) */
            if ((hi[v >> 25 << 7 | u >> 25] << 8) + spl.grit[i] <= over) {
                if (D < 0 && over > 70000) break;
                continue;
            }
            int h = land_at(H, u, v), d = 0;
            const int nr = spl.near[i];
            if (nr) d = (land_at(H, u * 5 + 0x31000000u, v * 5) - 26000) * nr >> 8, h += d >> 3; /* (its own grain close by) */
            const int wet = h < isea;
            if ((wet ? isea : h) <= over) continue;
            const float ys = hy + (camh - (wet ? sea : (float)h) * amp) * spl.k[i];
            if (ys < yb) {
                int to = ys < 0 ? 0 : (int)(ys + .5f);
                if (to < yi) {
                    int tone = wet ? 0 : land_at(tones, u, v) >> 8;
                    if (!wet) tone += (tone + 40) * (d >> 7) >> 8, tone = tone < 0 ? 0 : tone > 255 ? 255 : tone;
                    const int hz = spl.hz[i];
                    if (seen < i - 2) last = tone; /* (what comes up from behind something has none of its colour) */
                    int q = tone * 256; /* (from this step's colour at the top to the last one's below) */
                    const int dq = yi - to > 1 ? (last - tone) * 256 / (yi - to) : 0;
                    if (wet)
                        for (int y = to; y < yi; y++) p[y * 240] = 14;
                    else
                        for (int y = to; y < yi; y++, q += dq) {
                            const int b = by[(y & 3) * 4];
                            p[y * 240] = (uint8_t)(((q >> 8) * 15 + b * 16) >> 8 << 4 | (hz + b) >> 4);
                        }
                    last = tone, seen = i, yi = to;
                    if (yi <= 0) break;
                }
                yb = ys, D = (int)((ys - hy) * 64);
            }
        }
        for (int y = 0; y < yi; y++) p[y * 240] = 15;
        const int e = yb < 0 ? 0 : (int)(yb + .5f);
        spl.beside[x] = spl.top[e], spl.top[e] = (uint8_t)x, spl.part[x] = (uint8_t)(int)(31 * sat(yb - e + .5f));
    }
    spl.col += 16;
    return 1;
}
/* the sky at column x, up pixels over the horizon */
SP_INL uint32_t land_sky(int look, int x, int up, int d)
{
    up = up < 0 ? 0 : up > 255 ? 255 : up;
    uint32_t c = sp_mix(spl.sky[up], spl.skyg[up], (uint32_t)(spl.glow[x] + (d >> 1)) >> 3);
    if (look == 1)
        for (int m = 0; m < 2; m++) {
            const int q = up - spl.cy[m][x], w = q >= 0 ? spl.prof[q > 255 ? 255 : q] : -q < 32 ? spl.prof[-q * 6] : 0;
            const uint32_t k = ((uint32_t)(w * spl.cb[m][x]) * 3 + (uint32_t)(m ? 15 - d : d) * 512) >> 13; /* (0 .. 24) */
            if (k) c = sp_mix(c, m ? 300u << 20 | 330u << 10 | 1010u : 110u << 20 | 1000u << 10 | 640u, k);
        }
    return c;
}
/* the planet, over the sky's c: X, Y from its middle, pixels, Y up */
static uint32_t land_planet(int look, float X, float Y, uint32_t c)
{
    const float R = LAND[look].r * 120, r2 = X * X + Y * Y;
    int front = 0;
    uint32_t rw = 0;
    const uint32_t ring = 990u << 20 | 860u << 10 | 700u;
    if (look == 0) { /* (its rings: an ellipse, tilted) */
        const float rx = X * .913f + Y * .408f, ry = (Y * .913f - X * .408f) * 3.8f, q = (rx * rx + ry * ry) * (1 / (R * R)) - 1.82f;
        if (q > 0 && q < 3.27f) rw = spl.ring[(int)(q * (255 / 3.28f))], front = ry <= 0;
        if (rw && !front) c = sp_mix(c, ring, rw);
    }
    if (r2 < (R + 1) * (R + 1)) {
        const int i = (int)(r2 * (255 / ((R + 1) * (R + 1)))), l = (int)((X * (look == 1 ? .6f : -.62f) + Y * .30f) * (346 / R)) + spl.ball[i];
        const float k = 40.743665f / R; /* (256 / 2 pi) */
        const int w = spl.wave[(int)((X * 2.2f - Y * 4) * k) & 255], b = spl.wave[((int)((spl.t * .12f - Y * (13 / R)) * 40.743665f) + (w * 65 >> 7)) & 255];
        c = sp_mix(c, sp_mix(c, spl.skin[(b + 128) >> 3], (uint32_t)(l < 0 ? 0 : l > 255 ? 31 : l >> 3)), spl.edge[i]);
    }
    if (rw && front) c = sp_mix(c, ring, rw);
    return c;
}
/* four dots clear of the planet and its rings? X, Y: their middle */
SP_INL int land_clear(int look, float X, float Y, float R)
{
    if (X * X + Y * Y < (R + 3) * (R + 3)) return 0;
    if (look) return 1;
    const float rx = X * .913f + Y * .408f, ry = (Y * .913f - X * .408f) * 3.8f;
    return rx * rx + ry * ry > 5.9f * R * R;
}
static void land_row(int y, uint16_t *out)
{
    const int look = spl.look;
    const LandLook *L = &LAND[look];
    const uint8_t *p = spl.pic[y], *by = &sp_by[(y & 3) * 4];
    const uint16_t *ground[4];
    for (int i = 0; i < 4; i++) ground[i] = spl.ground[by[i]];
    const float px = 119.5f + L->px * 120, py = L->py * 120, R = L->r * 120 * (look ? 1.05f : 2.3f), Rh = look ? R : R * .56f;
    const int x0 = bound((int)(px - R), 0, 239), x1 = bound((int)(px + R), 0, 239), pw = vf(spl.hy[(int)px] - y - py) < Rh + 12; /* (near its rows; Rh: half its height) */
    int wet0 = 240, wet1 = -1, skies = 0;
    int at = -9; /* (the last sky worked out: at column at) */
    uint32_t sky = 0;
    for (int x = 0; x < 240; x += 4) {
        const uint32_t w = p[x] | (uint32_t)p[x + 1] << 8 | (uint32_t)p[x + 2] << 16 | (uint32_t)p[x + 3] << 24, k = w & 0x0F0F0F0Fu;
        uint16_t *o = out + x;
        if (!((k + 0x02020202u) & 0x10101010u)) { /* (four of land) */
            o[0] = ground[0][w & 255], o[1] = ground[1][w >> 8 & 255], o[2] = ground[2][w >> 16 & 255], o[3] = ground[3][w >> 24];
            continue;
        }
        if (k == 0x0F0F0F0Fu && !(pw && x + 3 >= x0 && x <= x1 && !land_clear(look, x + 1.5f - px, spl.hy[x] - y - py, L->r * 120))) { /* (four of sky, straight between two) */
            const int n = x < 236 ? x + 4 : 239;
            const uint32_t a = at == x ? sky : land_sky(look, x, spl.hor[x] - y, 8), b = land_sky(look, n, spl.hor[n] - y, 8);
            uint32_t rb = (a >> 20) << 21 | (a & 1023) << 5, g = (a >> 5 & 0x7FE0);
            const uint32_t drb = (((b >> 20) - (a >> 20)) << 19) + (((b & 1023) - (a & 1023)) << 3), dg = ((b >> 10 & 1023) - (a >> 10 & 1023)) << 3;
#define LS(i)                                                                                                               \
    {                                                                                                                       \
        const uint32_t d = by[i], c = rb + d * 0x400040u;                                                                   \
        o[i] = sp_way((c >> 26 & 31) << 11 | ((g + d * 32) >> 9 & 63) << 5 | (c >> 10 & 31)), rb += drb, g += dg;           \
    }
            LS(0) LS(1) LS(2) LS(3)
#undef LS
            sky = b, at = n, skies = 1;
            continue;
        }
        for (int i = x; i < x + 4; i++) {
            const int q = p[i], m = q & 15;
            if (m < 14) out[i] = ground[i & 3][q];
            else if (m == 14) {
                if (i < wet0) wet0 = i;
                wet1 = i;
            } else {
                uint32_t c = land_sky(look, i, spl.hor[i] - y, by[i & 3]);
                if (pw && i >= x0 && i <= x1) c = land_planet(look, i - px, spl.hy[i] - y - py, c);
                out[i] = sp_shallow(c, by[i & 3]), skies = 1;
            }
        }
    }
    for (int x = spl.top[y]; x < 255; x = spl.beside[x]) /* (the land's edge on the sky: its share of the dot) */
        if ((p[x] & 15) < 14) out[x] = sp_shallow(sp_mix(spl.pal[p[x]], land_sky(look, x, spl.hor[x] - y, by[x & 3]), spl.part[x]), by[x & 3]);
    if (skies && look < 2)
        for (int i = 0; i < 70; i++) {
            const int x = spl.sx[i];
            if (spl.hor[x] - spl.sy[i] != y || p[x] != 15) continue;
            uint32_t c = land_sky(look, x, spl.hor[x] - y, by[x & 3]);
            if (pw && x >= x0 && x <= x1) c = land_planet(look, x - px, spl.hy[x] - y - py, c);
            if ((c >> 10 & 1023) < 420) out[x] = sp_shallow(sp_mix(c, sp_deep(1, 1, 1), (uint32_t)(int)(6 + 24 * ((i * 29 & 31) / 31.f) * (.7f + .3f * vs(spl.t * 3 + i)))), by[x & 3]);
        }
    if (wet1 >= 0) { /* what stands over the water, upside down in it, rippled */
        const float d0 = maxf(1, y - spl.hy[120]), rz = (spl.camh - L->sea * L->amp) * 118 / d0;
        const float rp = (.5f * vs(rz * 1.1f + spl.t * 2.1f) + .5f * vs(rz * .47f - spl.t * 1.3f)) * (.6f + d0 * .02f);
        const uint32_t hw = (uint32_t)(int)(26 * (1 - sp_exp(-rz * rz * .0000075f)));
        const float a = (.40f + .50f * sp_exp(-d0 / 60)) * (32 - hw) * (1 / 32.f); /* (the picture's share; the rest the water's and the haze's) */
        const uint32_t w = (uint32_t)(int)(32 * a), own = sp_mix(sp_deep(L->water.r, L->water.g, L->water.b), spl.pal[13], (uint32_t)(int)(hw / (1 - a + .001f) > 32 ? 32 : hw / (1 - a + .001f)));
        float s = vs(rz * .8f + spl.t * 1.7f), co = vc(rz * .8f + spl.t * 1.7f);
        const float ds = vs(.11f), dc = vc(.11f), am = minf(3.5f, .4f + d0 * .03f);
        const int rq = (int)(rp * 256);
        for (int x = wet0; x <= wet1; x++) {
            const float n = s * dc + co * ds;
            co = co * dc - s * ds, s = n;
            if (p[x] != 14) continue;
            const int X = bound(x + (int)(s * am + 8.5f) - 8, 0, 239), h = spl.hor[X];
            int up = ((y - h) * 215 + rq) >> 8;
            up = up < 0 ? 0 : up;
            const int yy = h - up, q = yy < 0 ? 15 : spl.pic[yy][X];
            uint32_t c;
            if ((q & 15) < 14) c = spl.pal[q];
            else {
                c = land_sky(look, X, up, by[x & 3]);
                if (X >= x0 && X <= x1 && vf(up - py) < Rh + 2) c = land_planet(look, X - px, up - py, c);
            }
            out[x] = sp_shallow(sp_mix(own, c, w), by[x & 3]);
        }
    }
}

/* ----------------------------------------------------------------------------------------------- LOG FOLD --- */
#define LF_W 228 /* the map: x -4.4 .. 2, y 0 .. pi (the fold: y and -y the same) */
#define LF_H 114
#define LF_X0 -4.4f
#define LF_SX (LF_W / 6.4f)
#define LF_SY ((LF_H - 1.01f) / 3.1415927f)
typedef struct {
    uint16_t m[LF_H + 1][LF_W + 2]; /* from there on: the closest pass to 0 | to the fold << 8 */
    uint8_t mc[LF_H + 1][LF_W + 2]; /* and how far out it lives */
    SpLut lut;
    uint8_t la[256], lb[256], lit[256];
    float t, z, x, y, co, si, ca, cb;
    int hue, ia, ib; /* (ca, cb: 4096 a unit, as all the places are) */
    int gx[2][KN], gy[2][KN];
    uint8_t bad[2][KN];
    uint32_t ink[2][121]; /* two rows of every other dot, worked out: hue << 16 | light */
    uint16_t next[240];   /* the row under the last one */
    int row, pair, half;
} SpFold;
_Static_assert(sizeof(SpFold) <= sizeof pool, "LOG FOLD");
#define spf (*(SpFold *)(void *)&pool)
#define LF_ONE 4096
static void fold_near0(int X, int Y, int *x, int *y) /* the step near its centre: exactly */
{
    const float a = X * (1.f / LF_ONE), b = Y * (1.f / LF_ONE);
    *x = (int)(.34657359f * LF_ONE * fract_log2(a * a + b * b + 1e-7f)), *y = (int)(LF_ONE * anglef(b, a));
}
/* a step: folded, moved, its log (y >= 0 in and out: the next fold takes it so) */
SP_INL void fold_step(int *x, int *y)
{
    int X = *x + spf.ia, Y = *y + spf.ib;
    Y = Y < 0 ? -Y : Y;
    if (X * X + Y * Y < 2684354) { /* (.4 from it) */
        fold_near0(X, Y, x, y);
        return;
    }
    X += SPL_X0, X = X < 0 ? 0 : X > (SPL_W - 1) * 256 - 1 ? (SPL_W - 1) * 256 - 1 : X, Y = Y > (SPL_H - 1) * 256 - 1 ? (SPL_H - 1) * 256 - 1 : Y;
    const int16_t *p = sp_log[Y >> 8][X >> 8], *q = p + 2 * SPL_W;
    const int fx = X & 255, fy = Y & 255;
    const int a = p[0] * 256 + (p[2] - p[0]) * fx, b = q[0] * 256 + (q[2] - q[0]) * fx, c = p[1] * 256 + (p[3] - p[1]) * fx, d = q[1] * 256 + (q[3] - q[1]) * fx;
    *x = (a + ((b - a) >> 8) * fy) >> 8, *y = (c + ((d - c) >> 8) * fy) >> 8;
}
SP_INL void fold_look(int x, int y, int *a, int *b, int *c)
{
    int u = (x + 18022) * 9120 >> 12, v = y * 9207 >> 12; /* (cells of the map, 1/256) */
    u = u < 0 ? 0 : u > LF_W * 256 - 3 ? LF_W * 256 - 3 : u, v = v > LF_H * 256 - 259 ? LF_H * 256 - 259 : v;
    const int fx = u & 255, fy = v & 255, at = (v >> 8) * (LF_W + 2) + (u >> 8);
    const uint16_t *p = &spf.m[0][0] + at, *q = p + LF_W + 2;
    /* (both at once, 16 bits apart) */
#define FL(v) (((v) | (uint32_t)(v) << 8) & 0xFF00FFu)
    const uint32_t s = (FL(p[0]) * (uint32_t)(256 - fx) + FL(p[1]) * (uint32_t)fx + 0x800080u) >> 8 & 0xFF00FFu;
    const uint32_t t = (FL(q[0]) * (uint32_t)(256 - fx) + FL(q[1]) * (uint32_t)fx + 0x800080u) >> 8 & 0xFF00FFu;
#undef FL
    const uint32_t r = s * (uint32_t)(256 - fy) + t * (uint32_t)fy + 0x800080u;
    *a = (int)(r >> 8 & 255), *b = (int)(r >> 24);
    const uint8_t *o = &spf.mc[0][0] + at, *w = o + LF_W + 2;
    const int m = o[0] * 256 + (o[1] - o[0]) * fx, n = w[0] * 256 + (w[1] - w[0]) * fx;
    *c = (m * 256 + (n - m) * fy) >> 13; /* (in eighths) */
}
#define FOLD_A(q) ((int)(rootf((float)(q)) * (182.f / LF_ONE)))          /* how far from 0, by its square: 182 a unit */
#define FOLD_C(q) (((q) > 100663296 ? 24576 : (q) >> 12) * 13440 >> 12)  /* its square, to 6: 42 x 320 a unit */
static void fold_map(int from, int step) /* the map, folded a step out of itself */
{
    for (int j = from; j <= LF_H; j += step)
        for (int i = 0; i <= LF_W; i++) {
            int x = (i * 1883757 >> 14) - 18022, y = j * 1822 >> 4, a, b, c; /* (4096 / LF_SX, / LF_SY) */
            fold_step(&x, &y);
            fold_look(x, y, &a, &b, &c);
            const int q = x * x + y * y, A = q < 32883343 ? FOLD_A(q) : 255, l = y * 250 >> 10, B = l < 255 ? l : 255;
            a = a + 2 > 255 ? 255 : a + 2, b = b + 3 > 255 ? 255 : b + 3; /* (a pass long after counts for less) */
            spf.m[j][i] = (uint16_t)((A < a ? A : a) | (B < b ? B : b) << 8), spf.mc[j][i] = (uint8_t)((FOLD_C(q) + c * 216 + 1024) >> 11);
        }
}
static void fold_prep(int world, float e, float c)
{
    const int fresh = wl_enter(world);
    const float dt = wl_dt(), go = sp_go();
    if (fresh) {
        spf.t = 9.f * (cfg[SCENE] % 6), spf.half = 0;
        for (int j = 0; j <= LF_H; j++)
            for (int i = 0; i < LF_W + 2; i++) spf.m[j][i] = 0xFFFF, spf.mc[j][i] = 80;
    }
    const float t = spf.t += dt * go;
    static const float K[3][2] = {{.12f, -1.08f}, {.36f, -.62f}, {-.05f, -.86f}};
    const int k = cfg[SCENE] % 3;
    spf.ca = K[k][0] + .07f * vs(t * .16f) + .03f * vis_tension, spf.cb = K[k][1] + .05f * vc(t * .13f);
    spf.ia = (int)(spf.ca * LF_ONE), spf.ib = (int)(spf.cb * LF_ONE);
    const float w = .05f * t;
    spf.co = vc(w), spf.si = vs(w), spf.z = 1.7f * (.74f + .24f * vc(t * .19f)) * (1 - .05f * vis_kick);
    spf.x = .35f * vs(t * .11f), spf.y = .18f + .25f * vs(t * .14f);
    if (fresh)
        for (int i = 0; i < 12; i++) fold_map(0, 1);
    else fold_map(spf.half, 3);
    spf.half = (spf.half + 1) % 3;
    const float beat = sp_beat();
    for (int i = 0; i < 256; i++) {
        const float r = i * (1 / 182.f), q = r * r, w = sp_smooth(.95f, .01f, q);
        spf.la[i] = (uint8_t)(215 * w * rootf(w)), spf.lb[i] = (uint8_t)(185 + 70 * sp_exp(-i * .028f));
        spf.lit[i] = (uint8_t)((60 + 60 * beat) * sp_exp(-q * 26));
    }
    spf.hue = (int)(256 * fract(t * .02f + sp_chord(fresh, dt)));
    spf.row = spf.pair = -99;
    Ink hue[64];
    for (int i = 0; i < 64; i++) hue[i] = sp_pal(SP_PAL[cfg[SCENE] % 3], i * (1 / 64.f) + vis_pal + .3f * c);
    sp_lut(spf.lut, hue, 1.0f, px_gain * (1 + .1f * e));
}
static int fold_at(float x, float y, int *u, int *v) /* a pixel's place after its first step; 1: too sharp to blend */
{
    const float X = (x - 119.5f) * (1 / 120.f) * spf.z, Y = (y - 119.5f) * (1 / 120.f) * spf.z;
    const float U = X * spf.co - Y * spf.si + spf.x, V = X * spf.si + Y * spf.co + spf.y;
    const float cell = spf.z * (8.6f / 120), a = U + spf.ca, b = vf(V) + spf.cb, r2 = a * a + b * b;
    *u = (int)(.34657359f * LF_ONE * fract_log2(r2 + 1e-9f)), *v = (int)(LF_ONE * anglef(b, a));
    return vf(V) < cell || r2 < 26 * cell * cell || (a < 0 && vf(b) < cell);
}
static uint32_t fold_ink(int x, int y) /* two steps more: the lights to the pixel; the map from there. The hue << 16 | the light */
{
    int a, b, c;
    y = y < 0 ? -y : y;
    int q = x * x + y * y;
    fold_step(&x, &y);
    int w = x * x + y * y;
    if (w < q) q = w;
    fold_step(&x, &y);
    w = x * x + y * y;
    const int l = y * 250 >> 10;
    fold_look(x, y, &a, &b, &c);
    if (w < q) q = w;
    if (q < a * a * 506) a = FOLD_A(q);
    if (l < b) b = l;
    c = c * 216 + FOLD_C(w);
    return (uint32_t)((c * 5 >> 12) + (a * 198 >> 8)) << 16 | (uint32_t)(13 + (spf.la[a] * spf.lb[b] >> 8) + spf.lit[a]);
}
SP_INL uint32_t fold_tone(int l) { return (uint32_t)(l > 127 ? 127 : l); }
static void fold_mesh(int j) /* the points of rows j, j + 1 */
{
    if (spf.row == j) return;
    for (int k = spf.row == j - 1; k < 2; k++) {
        const int s = (j + k) & 1;
        for (int i = 0; i < KN; i++) spf.bad[s][i] = (uint8_t)fold_at(i * 8, (j + k) * 8, &spf.gx[s][i], &spf.gy[s][i]);
    }
    spf.row = j;
}
#define FG(g, i) ((g)[s][i] * 8 + ((g)[z][i] - (g)[s][i]) * f)
static uint32_t fold_spot(int x, int y) /* one dot */
{
    const int i = x >> 3, f = y & 7, e = x & 7, s = y >> 3 & 1, z = s ^ 1;
    int u, v;
    if (spf.bad[s][i] | spf.bad[s][i + 1] | spf.bad[z][i] | spf.bad[z][i + 1]) fold_at(x, y, &u, &v);
    else {
        const int a = FG(spf.gx, i), b = FG(spf.gy, i);
        u = (a * 8 + (FG(spf.gx, i + 1) - a) * e) >> 6, v = (b * 8 + (FG(spf.gy, i + 1) - b) * e) >> 6;
    }
    return fold_ink(u, v);
}
static void fold_line(int y, uint32_t *o) /* every other dot of a row */
{
    const int f = y & 7, s = y >> 3 & 1, z = s ^ 1;
    fold_mesh(y >> 3);
    for (int i = 0; i < KN - 1; i++, o += 4) {
        if (spf.bad[s][i] | spf.bad[s][i + 1] | spf.bad[z][i] | spf.bad[z][i + 1]) {
            for (int x = 0; x < 4; x++) o[x] = fold_spot(8 * i + 2 * x, y);
            continue;
        }
        int u = FG(spf.gx, i), v = FG(spf.gy, i);
        const int du = (FG(spf.gx, i + 1) - u) >> 2, dv = (FG(spf.gy, i + 1) - v) >> 2;
        for (int x = 0; x < 4; x++, u += du, v += dv) o[x] = fold_ink(u >> 3, v >> 3);
    }
    int u, v;
    fold_at(240, y, &u, &v), o[0] = fold_ink(u, v);
}
#undef FG
/* two looks alike: the hue within 16 of 256, the light within 32 */
#define FOLD_LIKE(a, b) (!(((a) - (b) + 0x100020u) & 0xFFE0FFC0u))
/* two rows: a quarter of the dots worked out (every other one of the even row), the rest their middle where they agree */
static void fold_pair(int y, uint16_t *o, uint16_t *n)
{
    const int e = y >> 1, s = e & 1, z = s ^ 1;
    for (int k = spf.pair == e - 1; k < 2; k++) fold_line(2 * (e + k), spf.ink[(e + k) & 1]);
    fold_mesh(y >> 3);
    const uint8_t *by = &sp_by[(y & 3) * 4], *cy = &sp_by[((y + 1) & 3) * 4];
    const uint32_t *p = spf.ink[s], *q = spf.ink[z], hue = (uint32_t)spf.hue << 16;
    const uint16_t *lut = spf.lut;
#define FI(w, d) lut[(((w) + hue + ((uint32_t)(d) << 14 & 0x30000u)) >> 11 & 0x1F80u) | fold_tone(((int)((w) & 0xFFFF) + ((d) >> 1)) * 103 >> 8)]
    uint32_t a = p[0], b = q[0];
    for (int i = 0; i < 120; i++) {
        const int x = 2 * i, g = x & 2;
        const uint32_t c = p[i + 1], d = q[i + 1];
        const int ab = FOLD_LIKE(a, b), ac = FOLD_LIKE(a, c);
        const uint32_t ri = ac ? ((a + c) >> 1 & 0xFFFF7FFFu) : fold_spot(x + 1, y), dn = ab ? ((a + b) >> 1 & 0xFFFF7FFFu) : fold_spot(x, y + 1);
        const uint32_t mi = ab && ac && FOLD_LIKE(a, d) ? ((a + b + c + d) >> 2 & 0xFFFF3FFFu) : fold_spot(x + 1, y + 1);
        o[x] = FI(a, by[g]), o[x + 1] = FI(ri, by[g + 1]), n[x] = FI(dn, cy[g]), n[x + 1] = FI(mi, cy[g + 1]);
        a = c, b = d;
    }
#undef FI
    spf.pair = e;
}
static void fold_row(int y, uint16_t *out)
{
    uint16_t other[240];
    const int have = spf.pair == y >> 1;
    if (y & 1 && !have) fold_pair(y - 1, other, spf.next);
    if (!(y & 1)) {
        if (have) spf.pair = -99; /* (asked for again) */
        fold_pair(y, out, spf.next);
    } else
        for (int x = 0; x < 240; x++) out[x] = spf.next[x];
}

/* ----------------------------------------------------------------------------------------------- CURRENTS --- */
/* a Turing body whose sizes move apart: the folds slide along the big shapes, the detail streams along the folds. A
 * cell a pixel: the picture is the same half a turn round, so its upper half is all there is to keep (row -1 is row 0
 * turned, row 120 row 119 turned; the sides go round) */
#define CU_N 240
#define CU_H 120
#define CU_P 4 /* (the cells beside a moving row) */
typedef struct {
    int16_t g[CU_H][CU_N]; /* 4096 = 1 */
    int16_t p1[60][120], p2[30][60], p3[15][30], p4[15][30]; /* smoothed: about 3, 6, 15, 30 pixels */
    int16_t vx[30][60], vy[30][60], up[30][60]; /* where the detail comes from, 1/256 pixel; what the folds' own way adds */
    int16_t old[8][CU_N + 2 * CU_P];            /* the rows as they were, round the one being moved */
    SpLut lut;
    uint8_t tone[257]; /* the light by the height */
    float t, mean, gain, sum, sq;
    int work, half, beat, young; /* (its first pictures: it grows from a mist) */
} SpFlow;
_Static_assert(sizeof(SpFlow) <= sizeof pool, "CURRENTS");
#define spc (*(SpFlow *)(void *)&pool)
/* row j of a grid n wide, n / 2 high; sign -1: of a way, not a height */
static void cu_get(const int16_t *a, int n, int j, int sign, int *o)
{
    const int h = n >> 1, turned = j < 0 || j >= h;
    if (!turned) {
        for (int x = 0; x < n; x++) o[x] = a[j * n + x];
        return;
    }
    j = j < 0 ? -1 - j : n - 1 - j;
    for (int x = 0; x < n; x++) o[x] = a[j * n + n - 1 - x] * sign;
}
static void cu_blur(int16_t *a, int n, int times) /* 1 2 1 both ways */
{
    const int h = n >> 1;
    int l[CU_N], last[CU_N];
    while (times--) {
        for (int y = 0; y < h; y++) {
            int16_t *r = a + y * n;
            int p = r[n - 1], q = r[0];
            const int f = q;
            for (int x = 0; x < n; x++) {
                const int w = x + 1 < n ? r[x + 1] : f;
                r[x] = (int16_t)((p + 2 * q + w + 2) >> 2), p = q, q = w;
            }
        }
        cu_get(a, n, -1, 1, l), cu_get(a, n, h, 1, last);
        for (int y = 0; y < h; y++) {
            int16_t *r = a + y * n;
            for (int x = 0; x < n; x++) {
                const int q = r[x], w = y + 1 < h ? r[x + n] : last[x];
                r[x] = (int16_t)((l[x] + 2 * q + w + 2) >> 2), l[x] = q;
            }
        }
    }
}
static void cu_half(const int16_t *a, int n, int16_t *b)
{
    for (int y = 0; y < n / 4; y++)
        for (int x = 0; x < n / 2; x++) {
            const int16_t *p = a + 2 * y * n + 2 * x;
            b[y * (n / 2) + x] = (int16_t)((p[0] + p[1] + p[n] + p[n + 1] + 2) >> 2);
        }
}
/* a grid at every pixel of row y, straight between its cells; up: its cell 1 << up pixels */
static void cu_up(const int16_t *a, int y, int up, int sign, int *out)
{
    const int n = CU_N >> up, m = 1 << up, h = m >> 1, q = y - h, j = q >> up, fy = 2 * (q & (m - 1)) + 1, M = 2 * m, s2 = 2 * up + 2;
    int r[120], s[120];
    cu_get(a, n, j, sign, r), cu_get(a, n, j + 1, sign, s);
    for (int i = 0; i < n; i++) r[i] = r[i] * (M - fy) + s[i] * fy;
    int p = r[n - 1], x = 0;
    for (int i = 0; i <= n; i++) {
        const int c = r[i < n ? i : 0], d = 2 * (c - p), k0 = i ? 0 : h, k1 = i < n ? m : h;
        int v = p * M + (c - p) * (2 * k0 + 1);
        for (int k = k0; k < k1; k++, v += d) out[x++] = v >> s2;
        p = c;
    }
}
static void cu_pyramid(int k) /* (in two parts) */
{
    if (k == 0) {
        cu_half(&spc.g[0][0], 240, &spc.p1[0][0]);
        cu_half(&spc.p1[0][0], 120, &spc.p2[0][0]);
        cu_blur(&spc.p1[0][0], 120, 2);
        return;
    }
    cu_half(&spc.p2[0][0], 60, &spc.p3[0][0]);
    cu_blur(&spc.p2[0][0], 60, 3);
    cu_blur(&spc.p3[0][0], 30, 5);
    for (int i = 0; i < 450; i++) (&spc.p4[0][0])[i] = (&spc.p3[0][0])[i];
    cu_blur(&spc.p4[0][0], 30, 20);
}
/* row y of a grid, straight between its rows */
static void cu_between(const int16_t *a, int y, int up, int sign, int *o)
{
    const int n = CU_N >> up, m = 1 << up, q = y - (m >> 1), j = q >> up, fy = 2 * (q & (m - 1)) + 1, h = n >> 1;
    if (j >= 0 && j < h - 1) {
        const int16_t *r = a + j * n, *s = r + n;
        for (int x = 0; x < n; x++) o[x] = r[x] + ((s[x] - r[x]) * fy >> (up + 1));
        return;
    }
    int r[120], s[120];
    cu_get(a, n, j, sign, r), cu_get(a, n, j + 1, sign, s);
    for (int x = 0; x < n; x++) o[x] = r[x] + ((s[x] - r[x]) * fy >> (up + 1));
}
/* a row of cells 1 << up wide, at every other place from odd on, straight between their middles */
static void cu_wide(const int *a, int up, int odd, int *o)
{
    const int n = CU_N >> up, m = 1 << up;
    int p = a[n - 1] * m, x = odd;
    for (int i = 0; i <= n; i++) {
        const int c = a[i < n ? i : 0], d = c - (p >> up), e = i * m + (m >> 1) < CU_N ? i * m + (m >> 1) : CU_N;
        int v = p + d * (x - (i * m - (m >> 1))) + (d >> 1);
        for (; x < e; x += 2, v += 2 * d) *o++ = v >> up;
        p = c * m;
    }
}
SP_INL int cu_abs(int v) { return v < 0 ? -v : v; }
/* every other cell of row y grown a step: at each place the size that varies least there decides, up or down */
static void cu_grow(int y, int odd, int fast)
{
    int t[120], a1[121], a2[121], a3[121], a4[121];
    cu_between(&spc.p1[0][0], y, 1, 1, t), cu_wide(t, 1, odd, a1), cu_between(&spc.p2[0][0], y, 2, 1, t), cu_wide(t, 2, odd, a2);
    cu_between(&spc.p3[0][0], y, 3, 1, t), cu_wide(t, 3, odd, a3), cu_between(&spc.p4[0][0], y, 3, 1, t), cu_wide(t, 3, odd, a4);
    const int16_t *up = y ? spc.g[y - 1] : &spc.g[0][CU_N - 1], *down = y < CU_H - 1 ? spc.g[y + 1] : &spc.g[y][CU_N - 1]; /* (past the half: the same row, turned) */
    const int us = y ? 1 : -1, ds = y < CU_H - 1 ? 1 : -1;
    int16_t *r = spc.g[y];
    int p = r[odd ? 0 : CU_N - 1];
    const int first = r[0];
    for (int i = 0; i < 120; i++) {
        const int x = 2 * i + odd, q = r[x], w = x + 1 < CU_N ? r[x + 1] : first, a0 = (4 * q + p + w + up[x * us] + down[x * ds]) >> 3;
        const int A1 = a1[i], A2 = a2[i], A3 = a3[i], d0 = a0 - A1, d1 = A1 - A2, d2 = A2 - A3, d3 = A3 - a4[i];
        int v = d0, m = cu_abs(d0), k = 70; /* (softly where it is undecided) */
        if (cu_abs(d1) < m) m = cu_abs(d1), v = d1, k = 98;
        if (cu_abs(d2) < m) m = cu_abs(d2), v = d2, k = 150;
        if (cu_abs(d3) < m) v = d3, k = 215;
        v *= 2, v = v > k ? k : v < -k ? -k : v;
        r[x] = (int16_t)(((7 * q + a0) >> 3) + v * fast);
        p = w;
    }
}
static void cu_level(void)
{
    const float n = 1.f / (CU_H * CU_N), m = spc.sum * n, sd = rootf(maxf(1, spc.sq * n - m * m));
    spc.mean = m, spc.gain = clampf(1500 / sd, .8f, 1.25f), spc.sum = spc.sq = 0;
}
/* where it streams: along the shapes' edges, the folds one way, the detail the other */
static void cu_stream(float t, float go)
{
    int a[60], u[60], d[60];
    const float turn = .30f * vs(t * .21f);
    for (int y = 0; y < 30; y++) {
        int l0[CU_N], l1[CU_N], l2[CU_N];
        cu_up(&spc.p3[0][0], y * 4 + 2, 3, 1, l0), cu_up(&spc.p3[0][0], y * 4 - 2, 3, 1, l1), cu_up(&spc.p3[0][0], y * 4 + 6, 3, 1, l2);
        cu_get(&spc.p2[0][0], 60, y, 1, a), cu_get(&spc.p2[0][0], 60, y - 1, 1, u), cu_get(&spc.p2[0][0], 60, y + 1, 1, d);
        for (int x = 0; x < 60; x++) {
            const int X = x * 4 + 2, i1 = x == 59 ? 0 : x + 1, i0 = x ? x - 1 : 59;
            const float gx = (float)(l0[(X + 4) % 240] - l0[(X + 236) % 240]), gy = (float)(l2[X] - l1[X]);
            const float k = 135 * go / (rootf(gx * gx + gy * gy) + 110);
            const float hx = (float)(a[i1] - a[i0]), hy = (float)(d[x] - u[x]), n = -(125 + 45 * vs(t * .7f)) * go / (rootf(hx * hx + hy * hy) + 150);
            const float dx = X - 119.5f, dy = y * 4 + 2 - 119.5f; /* (and all of it turns, less at the sides) */
            const float ed = (1 - dx * dx * (1 / 14400.f)) * (1 - dy * dy * (1 / 14400.f)) * turn * go;
            const float lx = -gy * k + dy * ed, ly = gx * k - dx * ed;
            const float sx = lx * .5f - hy * n + dy * ed * .5f, sy = ly * .5f + hx * n - dx * ed * .5f;
            spc.vx[y][x] = (int16_t)clampf(sx, -500, 500), spc.vy[y][x] = (int16_t)clampf(sy, -500, 500);
            /* the smooth part from the folds' place instead of the detail's */
            spc.up[y][x] = (int16_t)clampf((hx * (sx - lx) + hy * (sy - ly)) * (1 / 2048.f), -900, 900);
        }
    }
}
static void cu_keep(int j) /* row j as it is, before its place is written */
{
    int16_t *o = &spc.old[j & 7][CU_P];
    if (j < 0)
        for (int x = 0; x < CU_N; x++) o[x] = spc.g[-1 - j][CU_N - 1 - x];
    else if (j < CU_H)
        for (int x = 0; x < CU_N; x++) o[x] = spc.g[j][x];
    else
        for (int x = 0; x < CU_N; x++) o[x] = spc.old[(CU_N - 1 - j) & 7][CU_P + CU_N - 1 - x];
    for (int k = 0; k < CU_P; k++) o[-1 - k] = o[CU_N - 1 - k], o[CU_N + k] = o[k];
}
static void cu_move(int y) /* row y moved on: cubic across and down, so it stays sharp */
{
    if (y == 0)
        for (int j = -4; j < 3; j++) cu_keep(j);
    cu_keep(y + 3);
    int vx[60], vy[60], up[60];
    cu_between(&spc.vx[0][0], y, 2, -1, vx), cu_between(&spc.vy[0][0], y, 2, -1, vy), cu_between(&spc.up[0][0], y, 2, 1, up);
    const int mean = (int)spc.mean, gain = (int)(spc.gain * 1024);
    int16_t *g = spc.g[y];
    int sum = 0;
    float q2 = 0;
    for (int k = 0; k < 60; k++) { /* (four cells go the same way: down the columns they need, then across) */
        const int X = -vx[k], Y = -vy[k], i = 4 * k + (X >> 8) + CU_P - 1, j = y + (Y >> 8), a = X & 255, b = Y & 255, add = up[k] - mean;
        const int a2 = a * a >> 8, a3 = a2 * a >> 8, b2 = b * b >> 8, b3 = b2 * b >> 8; /* (Catmull-Rom, 512ths) */
        const int w0 = -a + 2 * a2 - a3, w1 = 512 - 5 * a2 + 3 * a3, w2 = a + 4 * a2 - 3 * a3, w3 = a3 - a2;
        const int u0 = -b + 2 * b2 - b3, u1 = 512 - 5 * b2 + 3 * b3, u2 = b + 4 * b2 - 3 * b3, u3 = b3 - b2;
        const int16_t *p = &spc.old[(j - 1) & 7][i], *q = &spc.old[j & 7][i], *r = &spc.old[(j + 1) & 7][i], *s = &spc.old[(j + 2) & 7][i];
#define CC(n) ((p[n] * u0 + q[n] * u1 + r[n] * u2 + s[n] * u3) >> 9)
        int c0 = CC(0), c1 = CC(1), c2 = CC(2);
        int sq = 0;
        for (int n = 0; n < 4; n++) {
            const int c3 = CC(3 + n);
            int v = ((((c0 * w0 + c1 * w1 + c2 * w2 + c3 * w3) >> 9) + add) * gain) >> 10;
            v = v > 6000 ? 6000 : v < -6000 ? -6000 : v;
            g[4 * k + n] = (int16_t)v, sum += v, sq += v * v >> 4;
            c0 = c1, c1 = c2, c2 = c3;
        }
#undef CC
        q2 += (float)sq * 16;
    }
    spc.sum += sum, spc.sq += q2;
}
static void currents_prep(int world, float e, float c)
{
    const int fresh = wl_enter(world);
    const float dt = wl_dt(), go = sp_go();
    if (fresh) {
        spc.mean = spc.sum = spc.sq = 0, spc.gain = 1, spc.half = spc.beat = 0, spc.t = 7.f * (cfg[SCENE] % 9);
        for (int i = 0; i < CU_N * CU_H; i++) (&spc.g[0][0])[i] = (int16_t)((int)(wl_rand() & 8191) - 4096);
        cu_blur(&spc.g[0][0], CU_N, 2);
        for (int i = 0; i < CU_N * CU_H; i++) (&spc.g[0][0])[i] *= 2;
        spc.young = 60;
        cu_pyramid(0), cu_pyramid(1);
    }
    const float t = spc.t += dt * go;
    cu_stream(t, minf(2.2f, go * dt * 24));
    if (spc.young) spc.young--;
    spc.work = 0;
    static const float P[3][5][3] = {{{.02f, .03f, .12f}, {.06f, .16f, .62f}, {.05f, .62f, .86f}, {.98f, .50f, .22f}, {1, .84f, .50f}},
                                     {{.05f, .01f, .12f}, {.34f, .08f, .60f}, {.88f, .20f, .56f}, {.22f, .72f, .90f}, {.62f, 1, .86f}},
                                     {{.08f, .01f, .04f}, {.52f, .04f, .10f}, {.95f, .34f, .08f}, {1, .74f, .24f}, {.50f, .88f, .86f}}};
    Ink hue[64];
    const float(*p)[3] = P[(cfg[SCENE] + (int)(c * 2.99f)) % 3];
    for (int i = 0; i < 64; i++) {
        const float u = i * (4 / 63.01f);
        const int k = (int)u;
        const float f = sp_smooth(0, 1, u - k);
        hue[i] = ink(mixf(p[k][0], p[k + 1][0], f), mixf(p[k][1], p[k + 1][1], f), mixf(p[k][2], p[k + 1][2], f));
    }
    sp_lut(spc.lut, hue, .5f, px_gain * (1 + .12f * e * sp_beat()));
    if (fresh)
        for (int i = 0; i <= 256; i++) spc.tone[i] = (uint8_t)((i * i * 7 / 128 + 1000) * 103 >> 12); /* (127 = 1.25) */
}
static int currents_work(void) /* the body moved; every other picture its sizes, and half its cells grown */
{
    const int k = spc.work;
    if (k == 12 && !spc.young && (spc.beat ^= 1)) {
        spc.work = 22, cu_level();
        return 1;
    }
    if (k >= 22) return 0;
    if (k < 12)
        for (int y = k * 10; y < k * 10 + 10; y++) cu_move(y);
    else if (k < 14) cu_pyramid(k - 12);
    else
        for (int y = (k - 14) * 15; y < (k - 13) * 15; y++) cu_grow(y, (y + spc.half) & 1, spc.young ? 5 : 4);
    if (++spc.work == 22) cu_level(), spc.half ^= 1;
    return 1;
}
static void currents_row(int y, uint16_t *out)
{
    /* (the lower half: the upper one turned, read backwards) */
    const int low = y >= CU_H, dir = low ? -1 : 1, up = y == 0 ? 0 : -1, down = y == 239 ? 0 : 1;
    const int yy = low ? 239 - y : y, u = y + up, d = y + down;
    const int16_t *a = &spc.g[yy][low ? 239 : 0];
    const int16_t *b = u >= CU_H ? &spc.g[239 - u][239] : &spc.g[u][0], *c = d >= CU_H ? &spc.g[239 - d][239] : &spc.g[d][0];
    const int bd = u >= CU_H ? -1 : 1, cd = d >= CU_H ? -1 : 1;
    int big[31], top[30], bot[30], ao[31], hue[31], lit[31]; /* the big shapes, every eighth dot (its middle: 4 further) */
    cu_between(&spc.p3[0][0], y, 3, 1, big), cu_between(&spc.p3[0][0], y - 3, 3, 1, top), cu_between(&spc.p3[0][0], y + 3, 3, 1, bot);
    for (int i = 0; i < 30; i++) {
        const int L = big[i], ll = ((big[i < 29 ? i + 1 : 0] - big[i ? i - 1 : 29]) * 15 >> 3) + (bot[i] - top[i]) * 8;
        ao[i] = bound(3000 + (L * 3 >> 1), 1500, 4096), hue[i] = 112 * 256 + L * 2, lit[i] = 262144 - ll * 8; /* (light on top, dark between) */
    }
    ao[30] = ao[0], hue[30] = hue[0], lit[30] = lit[0];
    const uint8_t *by = &sp_by[(y & 3) * 4], *tone = spc.tone;
    const uint16_t *lut = spc.lut;
    int p = a[0], q = a[0];
    for (int i = -1; i < 30; i++) {
        const int i0 = i < 0 ? 29 : i, i1 = i + 1;
        int A = ao[i0] * 8, H = hue[i0] * 8, S = lit[i0];
        const int dA = ao[i1] - ao[i0], dH = hue[i1] - hue[i0], dS = (lit[i1] - lit[i0]) >> 3;
        int x = i * 8 + 4, e = x + 8;
        if (x < 0) A += 4 * dA, H += 4 * dH, S += 4 * dS, x = 0;
        if (e > 240) e = 240;
        for (; x < e; x++, A += dA, H += dH, S += dS) {
            const int w = a[(x < 239 ? x + 1 : x) * dir], h = (p + 2 * q + w) >> 2, D = by[x & 3];
            int s = (S - (w - p) * 16 - (c[x * cd] - b[x * bd]) * 27) >> 10; /* (256 and the light, from over there) */
            s = s < 128 ? 128 : s > 406 ? 406 : s;
            int l = (h + 4096) >> 5; /* (0 .. 256) */
            l = l < 0 ? 0 : l > 256 ? 256 : l;
            int hu = ((H >> 3) + h * 10) >> 8;
            hu = hu < 0 ? 0 : hu > 251 ? 251 : hu;
            int v = (((tone[l] * (A >> 3)) >> 12) * s + (D << 7)) >> 8;
            v = v > 127 ? 127 : v;
            out[x] = lut[((hu + (D >> 2)) >> 2) << 7 | v];
            p = q, q = w;
        }
    }
}

/* ------------------------------------------------------------------------------------------------------------ */
#include "keep.inc"
/* before a picture begins: are its rows wanted in the panel's byte order? 1: they will be */
int morph_direct_be(int world, int want)
{
    return sp_be = want && sp_world(world);
}
static void sp_prep(int world, float e, float c)
{
    static int be;
    sp_all = world != wl.world || be != sp_be, be = sp_be, sp_now = world; /* (wl_enter's own word for it) */
    if (keep_world(world)) keep_prep(world, e, c);
    else if (world == 19) julia_prep(world, e, c);
    else if (world == 34) klein_prep(world, e, c);
    else if (world == 35) hole_prep(world, e, c);
    else if (world == 36) fold_prep(world, e, c);
    else if (world == 37) currents_prep(world, e, c);
    else land_prep(world, e, c);
}
/* a slice of what the picture needs before its first row (a millisecond or two); 0: all done */
int morph_direct_work(int world)
{
    if (keep_world(world)) return keep_work();
    if (world >= 31 && world <= 33) return land_work();
    return world == 37 ? currents_work() : 0;
}
static void sp_row(int y, uint16_t *out) /* the screen's row y, 0 .. 239 */
{
    while (morph_direct_work(sp_now)) {
    }
    y = bound(y, 0, 239);
    if (keep_world(sp_now)) keep_row(y, out);
    else if (sp_now == 19) julia_row(y, out);
    else if (sp_now == 34) klein_row(y, out);
    else if (sp_now == 35) hole_row(y, out);
    else if (sp_now == 36) fold_row(y, out);
    else if (sp_now == 37) currents_row(y, out);
    else land_row(y, out);
}
