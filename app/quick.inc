/* quick.inc: worlds drawn a row at a time without a colour's whole arithmetic at every pixel. The pictures are the
 * formulas' own (graphics.inc, worlds.inc: tests/blocks_test.c compares them); what changes only from picture to
 * picture, column to column or with one number (a height, a radius) is worked out once and looked up. The tables:
 * qk, and quick at the end of the shared pool, which the picture's buffer (blocks.inc) then leaves alone. */
static uint16_t qk[512];
typedef union {
    struct {
        float col[240];
        struct { float uo, w, iw; uint8_t q, fl, fs, fg, red; } ring[832]; /* by the radius, a quarter pixel each */
    } tunnel;
    struct {
        float ridge[240], a[TD][3], b[TD][3], edge[TD][3];
        uint8_t top[TD][240]; /* the highest row the slices up to this one reach */
    } terrain;
    struct { float c1[240]; uint16_t c[2][512]; } matter;
    struct { float c1[240]; uint16_t c[2048]; } plasma;
    struct { float w[18][120]; } quasi; /* (its setting up's) */
    struct { int16_t s[1024]; } moire;
    struct { Ink col[256]; } apollonian;
} Quick;
static Quick *quick_at = (Quick *)(void *)pool.tail; /* (quick_place: at the pool's very end) */
#define quick (*quick_at)
static int morph_plain; /* 1: the formulas, pixel by pixel (the tests) */
static uint32_t quick_size(int world) /* bytes at the pool's end this world's tables take */
{
    switch (world) {
    case 0: return sizeof quick.tunnel;
    case 1: return sizeof quick.terrain;
    case 4: return sizeof quick.matter;
    case 6: return sizeof quick.plasma;
    case 8: return sizeof quick.quasi;
    case 24: return sizeof quick.apollonian;
    case 26: return sizeof quick.moire;
    default: return 0;
    }
}
static void quick_place(int world) { quick_at = (Quick *)(void *)((char *)pool.tail + sizeof pool.tail - quick_size(world)); }
static float (*quick_tab(int world))[120]
{
    quick_place(world);
    return (float (*)[120])(void *)quick_at;
}
static struct { float t, e, c, gain, ct, st, r; Ink tile[7]; } qp;
#define QROW for (int x = 0, o = 0; x < 240; x += dx, o++) if (!need || need[x])
static uint16_t qpack(Ink a) { return pack(light(a, qp.gain)); }
static uint32_t qturn(float turns) { return (uint32_t)(fract(turns) * 16777216.f) << 8; } /* a turn: 2^32 */
/* a 120 x 90 grid at a pixel, as wl_grid: 0 .. 4080 */
typedef struct { const uint8_t *a, *b; int w; } QGrid;
static QGrid qgrid(const uint8_t g[WG_H][WG_W], int j)
{
    int k = (j - 1) >> 1;
    return (QGrid){g[k < 0 ? 0 : k], g[k + 1 > WG_H - 1 ? WG_H - 1 : k + 1], j & 1 ? 1 : 3};
}
static inline __attribute__((always_inline)) int qat(const QGrid *g, int x)
{
    int i = (x - 1) >> 1, k = i + 1 > WG_W - 1 ? WG_W - 1 : i + 1, w = x & 1 ? 1 : 3;
    if (i < 0) i = 0;
    return (g->a[i] * (4 - w) + g->a[k] * w) * (4 - g->w) + (g->b[i] * (4 - w) + g->b[k] * w) * g->w;
}
static void quick_prep(int world, float t, float e, float c)
{
    const int pal = cfg[SCENE] & 1;
    qp.t = t, qp.e = e, qp.c = c, qp.gain = px_gain;
    switch (world) {
    case 0:
        for (int x = 0; x < 240; x++) quick.tunnel.col[x] = (7 + 12 * c) * vc((x + .5f) * .018f - t * .27f);
        for (int i = 0; i < 832; i++) {
            float r = maxf(3, i * .25f + .125f), ir = 1 / r, z = (132 + 26 * e) * ir;
            float v = z * 2.15f - t * .48f, fw = 310.f * ir * ir, w = maxf(.001f, (1.95f + .45f * z) * ir);
            float band = fract(v / 3 + .21f), fog = sat((r - 5) / 48);
            float seam = (1 - linecov(fract(v) - .5f, .46f, maxf(.015f, fw * .5f))) * .13f;
            quick.tunnel.ring[i].uo = .30f * z + .22f * vs(z * .65f + t * .42f) + t * .13f;
            quick.tunnel.ring[i].w = w, quick.tunnel.ring[i].iw = 1 / w;
            quick.tunnel.ring[i].q = (uint8_t)(255 * stripe(v, fw) + .5f);
            quick.tunnel.ring[i].fl = (uint8_t)(255 * fog * (.43f + .57f * fog) + .5f);
            quick.tunnel.ring[i].fs = (uint8_t)(1020 * fog * seam + .5f);
            quick.tunnel.ring[i].fg = (uint8_t)(255 * fog + .5f);
            quick.tunnel.ring[i].red = (uint8_t)(255 * sat((.38f - band) * 24) * sat(band * 24) + .5f);
        }
        break;
    case 1: {
        const Ink far = ink(22, 52, 61), dark = ink(3, 19, 21), bright = ink(57, 182, 133);
        for (int x = 0; x < 240; x++)
            quick.terrain.ridge[x] = 102 - 27 * vf(vs(x * .019f + t * .05f) + .53f * vc(x * .052f - .4f)) - 5 * vs(x * .11f);
        for (int j = 0; j < TD; j++) {
            float near = 1 - j / (float)TD;
            Ink a = mix(far, dark, near), b = light(ink(bright.r - dark.r, bright.g - dark.g, bright.b - dark.b), near * .7f);
            Ink g = mix(ink(45, 99, 102), ink(100, 224, 153), near);
            quick.terrain.a[j][0] = a.r, quick.terrain.a[j][1] = a.g, quick.terrain.a[j][2] = a.b;
            quick.terrain.b[j][0] = b.r, quick.terrain.b[j][1] = b.g, quick.terrain.b[j][2] = b.b;
            quick.terrain.edge[j][0] = g.r, quick.terrain.edge[j][1] = g.g, quick.terrain.edge[j][2] = g.b;
            const uint8_t *h = heights[j], *up = j ? quick.terrain.top[j - 1] : 0;
            uint8_t *d = quick.terrain.top[j];
            for (int x = 0; x < 240; x++) { /* (the first row whose middle is at the slice's height or under it) */
                int q = x & 1 ? (h[x >> 1] + h[(x >> 1) + 1]) >> 1 : h[x >> 1];
                d[x] = up && up[x] < q ? up[x] : (uint8_t)q;
            }
        }
        break;
    }
    case 4: {
        const Ink base = ink(7, 11, 12), mid = ink(89, 112, 111), white = ink(228, 225, 199);
        for (int x = 0; x < 240; x++) quick.matter.c1[x] = .77f * vc((x - 120) * (.045f + .014f * c) * 1.42f - t * .22f);
        for (int i = 0; i < 512; i++) { /* (by the field's distance from 0, to .853) */
            float d = (i + .5f) * (1.f / 600), core = sat((.13f - d) * 9) * .95f;
            Ink col = mix(base, mid, sat((.85f - d) * 1.3f) * .5f);
            quick.matter.c[0][i] = qpack(mix(col, white, core));
            quick.matter.c[1][i] = qpack(mix(mix(col, white, .78f), white, core));
        }
        break;
    }
    case 6:
        for (int x = 0; x < 240; x++) quick.plasma.c1[x] = .8f * vc(1.9f * (x + .5f - 120) * .021f - t * .25f);
        for (int i = 0; i < 2048; i++) {
            float f = (i + .5f) * (6.4f / 2048) - 3.2f, q = .5f + f * (.12f + .06f * e), k = fract(q * (10 + 5 * c));
            Ink a = palette(q);
            a = mix(a, light(a, 1.4f), linecov(k - .5f, .035f, .055f) * .8f);
            quick.plasma.c[i] = qpack(light(a, 1 - linecov(k - .62f, .025f, .045f) * .36f));
        }
        break;
    case 8:
        for (int i = 0; i < 512; i++) {
            float v = minf(1, (i * 8 + 4) * (1.f / 4080)), w = sat(.5f + 1.6f * (v - .5f));
            float band = vf(fract(v * 3) - .5f) * 2;
            qk[i] = qpack(mix(ink(3, 3, 8), light(fract_palette(.2f + .6f * v + .2f * c, pal), .3f + 1.7f * w * w),
                              sat(1.2f * w - .3f * band)));
        }
        break;
    case 21:
        for (int i = 0; i < 512; i++) {
            float v = rootf(minf(1, (i ? i * 8 + 4 : 0) * (1.f / 4080)));
            qk[i] = qpack(mix(ink(4, 6, 12), light(fract_palette(.15f + .55f * v + .2f * c, pal), .55f + .9f * v), sat(v * 1.4f)));
        }
        break;
    case 24:
        for (int i = 0; i < 256; i++) {
            float r = (i + .5f) * (1.5f / 256);
            quick.apollonian.col[i] = light(fract_palette(.2f + .5f * sat(r) + .2f * c, pal), .25f + .8f * sat(r * 1.2f));
        }
        break;
    case 26:
        for (int i = 0; i < 1024; i++) quick.moire.s[i] = (int16_t)(sn(i * (1.f / 1024)) * 16383);
        for (int i = 0; i < 512; i++) {
            float m = (i + .5f) * (1.f / 256) - 1;
            qk[i] = qpack(light(fract_palette(.35f + .2f * m + .2f * c, pal), .25f + .9f * (m * .5f + .5f)));
        }
        break;
    case 5:
        for (int i = 0; i < 256; i++) { /* (ten bits a channel) */
            Ink a = fract_palette(.15f + .5f * (i + .5f) * (1.f / 256) + .25f * music_chord() + .2f * c, pal);
            const float lum = (.3f * a.r + .59f * a.g + .11f * a.b) * (1.f / 255); /* (the palette's dark end still glows) */
            if (lum < .34f) {
                const float k = minf(2.6f, .34f / maxf(.02f, lum)), top = maxf(a.r, maxf(a.g, a.b));
                a = light(a, top * k > 255 ? 255 / top : k);
            }
            uint32_t v = (uint32_t)(a.r * 4) << 20 | (uint32_t)(a.g * 4) << 10 | (uint32_t)(a.b * 4);
            qk[2 * i] = (uint16_t)v, qk[2 * i + 1] = (uint16_t)(v >> 16);
        }
        break;
    case 11:
        qp.ct = vc(hyp.turn), qp.st = vs(hyp.turn), qp.r = rootf(hyp.r2);
        for (int i = 0; i < 7; i++) qp.tile[i] = fract_palette(.15f + .09f * i + .2f * c, pal);
        break;
    case 30:
        for (int i = 0; i < 512; i++) { /* the plate between its lines, by the field, -3 .. 3 */
            float f = (i + .5f) * (6.f / 512) - 3;
            Ink plate = mix(ink(8, 7, 14), ink(30, 22, 40), sat(.5f + .5f * f));
            Ink col = mix(ink(255, 238, 205), fract_palette(.55f + .25f * vf(f) + .2f * c, pal), .35f);
            qk[i] = qpack(mix(plate, light(col, .5f), sat(1 - vf(f) * 5) * .22f));
        }
        break;
    }
}
static Ink quick_sky(int x, int y, Ink sky, float sx2) /* TERRAIN's, over sky, the row's own */
{
    if (y < 120) {
        if (randf(x, y) > .996f) sky = mix(sky, ink(210, 205, 177), .7f);
        if (sx2 < 66 * 66) {
            float rr = rootf(sx2), glow = sat(1 - rr / 66), a = sat(46.4f - rr);
            sky = mix(sky, ink(78, 28, 44), glow * glow * .55f);
            if (y > 64 && ((y - 64) % 7) < (y - 64) / 19) a *= .05f;
            if (a > 0) sky = mix(sky, mix(ink(255, 215, 100), ink(239, 58, 39), sat((y - 28) / 87.f)), a);
        }
    }
    if (y > quick.terrain.ridge[x]) sky = mix(sky, ink(14, 32, 41), sat(y - quick.terrain.ridge[x] + .5f));
    return sky;
}
/* NEBULA's gas at u, v (256ths of a texel, any), between its four texels: 0 .. 65280 */
static inline __attribute__((always_inline)) int neb_gas(int u, int v)
{
    const int x = u >> 8 & 127, y = v >> 8 & 63, X = (x + 1) & 127, a = u & 255, b = v & 255;
    const uint8_t *p = neb.gas[y], *q = neb.gas[(y + 1) & 63];
    const int t = p[x] * 256 + (p[X] - p[x]) * a, m = q[x] * 256 + (q[X] - q[x]) * a;
    return t + ((m - t) * b >> 8);
}
/* row y (20 .. 199), every dx-th pixel, or those in need: 1; 0: a world with no quick way */
static int quick_row(int world, int y, int dx, const uint8_t *need)
{
    const float t = qp.t, e = qp.e, c = qp.c, gain = qp.gain;
    const int j = y - 20;
    if ((morph_plain && world != 5) || j < 0 || j >= 180) return 0;
    switch (world) {
    case 0: {
        const float fy = y + .5f, ox = 120 + (10 + 16 * c) * vs(fy * .016f + t * .33f), k = 1.f / 255;
        QROW {
            float X = x + .5f - ox, Y = fy - 120 - quick.tunnel.col[x];
            float r = rootf(X * X + Y * Y + 12), a = anglef(Y, X);
            int i = (int)(r * 4);
            if (i > 831) i = 831;
            const float u = a * 1.90986f + quick.tunnel.ring[i].uo, w = quick.tunnel.ring[i].w * .5f;
            const float p = sat((integral(u + w) - integral(u - w)) * quick.tunnel.ring[i].iw), q = quick.tunnel.ring[i].q * k;
            const float ch = q + p * (1 - 2 * q), red = quick.tunnel.ring[i].red * k * ch, f0 = 1 - quick.tunnel.ring[i].fg * k;
            const float l = quick.tunnel.ring[i].fl * k * (.74f + .26f * vc(a - 1.1f)) + quick.tunnel.ring[i].fs * (1.f / 1020);
            row[o] = pack(ink(gain * (5 * f0 + l * (13 + 228 * ch + 5 * red)), gain * (7 * f0 + l * (17 + 216 * ch - 178 * red)),
                              gain * (9 * f0 + l * (19 + 187 * ch - 180 * red))));
        }
        return 1;
    }
    case 1: {
        const Ink sky0 = mix(ink(4, 9, 20), ink(30, 18, 38), sat(y / 130.f));
        const float sy2 = (y - 65.f) * (y - 65.f);
        const int tt = (int)(t * 3);
        QROW {
            const float sx = x - 156.f;
            int lo = 0, hi = TD; /* the first slice that reaches this row: the tops only fall */
            while (lo < hi) {
                int m = (lo + hi) >> 1;
                if (y >= quick.terrain.top[m][x]) hi = m;
                else lo = m + 1;
            }
            if (lo == TD) {
                row[o] = pack(light(quick_sky(x, y, sky0, sx * sx + sy2), gain));
                continue;
            }
            const int s = lo, i = x >> 1, h0 = heights[s][i], h1 = heights[s][i + 1];
            const float h = x & 1 ? (h0 + h1) * .5f : h0, near = 1 - s * (1.f / TD);
            const float l = sat(.49f - (h1 - h0) * .085f + (s + 1 < TD ? heights[s + 1][i] - h0 : 0) * .045f);
            const float edge = sat(1.35f - (y + .5f - h));
            const float *a = quick.terrain.a[s], *b = quick.terrain.b[s], *g = quick.terrain.edge[s];
            Ink v = ink(a[0] + b[0] * l, a[1] + b[1] * l, a[2] + b[2] * l);
            if (bayer(x, y) < l * .48f)
                v = mix(v, ink(57, 182, 133), (.07f + .21f * randf(x / 2 + tt, y / 2 + s * 13)) * near);
            float w = edge * (.5f + .45f * near) + (edge > 0 && x % (s < 10 ? 6 : 4) == 0 ? .09f * edge : 0);
            if (w > 0) v = mix(v, ink(g[0], g[1], g[2]), w);
            const float cover = y + 1 - h;
            if (cover < 1) v = mix(quick_sky(x, y, sky0, sx * sx + sy2), v, cover);
            row[o] = pack(light(v, gain));
        }
        return 1;
    }
    case 4: {
        const float s = .045f + .014f * c, Y = (y - 120) * s, u0 = .83f * vs(Y * 1.35f + t * .27f);
        const uint16_t red[2] = {qpack(mix(ink(7, 11, 12), ink(239, 73, 40), .84f)), 0};
        QROW {
            float X = (x - 120) * s, u = X + u0 + .34f * vc(X * 2.2f - Y), v = Y + quick.matter.c1[x] + .25f * vs(Y * 2.1f + X);
            float f = vs(2.6f * u) + vc(2.4f * v) + .62f * vs(1.9f * (u + v)) + .24f * vc(4.8f * (u - v)), d = vf(f);
            const float grain = bayer(x, y);
            if (f > 1.75f && grain < .12f + e * .18f) row[o] = red[0];
            else {
                int i = (int)(d * 600);
                row[o] = quick.matter.c[grain < sat((.50f - d) * 2.5f) * .82f][i > 511 ? 511 : i];
            }
        }
        return 1;
    }
    case 5: {
        const int J = j / 6, wy = (j - J * 6) * 43; /* (/256; 6 x 43: a 258th, no matter) */
        int star[24], n = 0;
        for (int k = 0; k < 24; k++)
            if (j - neb.sy[k] > -4 && j - neb.sy[k] < 4) star[n++] = k;
        int u1 = 0, v1 = 0, h1 = 0, q1 = 0;
        for (int i = -1, x = 0, o = 0; i < 40; i++) {
            const int u0 = u1, v0 = v1, h0 = h1, q0 = q1, k = i + 1;
            /* (differences in 16 bits: right round the tile's edge too) */
            u1 = neb.u[J][k] + ((int16_t)(neb.u[J + 1][k] - neb.u[J][k]) * wy >> 8);
            v1 = neb.v[J][k] + ((int16_t)(neb.v[J + 1][k] - neb.v[J][k]) * wy >> 8);
            h1 = neb.h[J][k] * 256 + (neb.h[J + 1][k] - neb.h[J][k]) * wy;
            q1 = neb.q[J][k] * 256 + (neb.q[J + 1][k] - neb.q[J][k]) * wy;
            if (i < 0) continue;
            const int du = (int16_t)(u1 - u0), dv = (int16_t)(v1 - v0), dh = h1 - h0, dq = q1 - q0;
            for (int s = 0; s < 6; s++, x++) {
                if (dx == 2 && x & 1) continue;
                const int at = o++, wx = s * 43;
                if (need && !need[x]) continue;
                const int u = u0 + (du * wx >> 8), v = v0 + (dv * wx >> 8), h = h0 + (dh * wx >> 8), q = q0 + (dq * wx >> 8);
                /* the gas, and four times finer: 0 .. 65280 each */
                const int g = neb_gas(u, v), f = neb_gas(u * 4 + v + 7000, v * 4 - u + 3000);
                const float b = g * (.86f / 65280) + f * (.20f / 65280), d = sat(b * b * 1.55f - .08f + q * (.16f / 65280));
                /* a front of it, where the finer gas crosses its middle, lit from behind */
                const int a = f > 32640 ? f - 32640 : 32640 - f;
                const float edge = a < 5000 ? (5000 - a) * (1.f / 5000) * d : 0;
                const float w = sat(d * 1.5f), n0 = 1 - w, l = w * (.42f + .95f * d + .8f * edge) * .25f;
                const int hi = h >> 8 & 255;
                const uint32_t z = qk[2 * hi] | (uint32_t)qk[2 * hi + 1] << 16;
                Ink c0 = ink(2 * n0 + l * (int)(z >> 20), 2 * n0 + l * (int)(z >> 10 & 1023), 8 * n0 + l * (int)(z & 1023));
                for (int k2 = 0; k2 < n; k2++) {
                    const int sx = x - neb.sx[star[k2]], sy = j - neb.sy[star[k2]];
                    if (sx > -4 && sx < 4 && (sx == 0 || sy == 0)) {
                        const int r = sx + sy < 0 ? -sx - sy : sx + sy;
                        c0 = mix(c0, ink(255, 250, 235), sat(neb.sl[star[k2]] * (r == 0 ? 1.4f : r == 1 ? .6f : r == 2 ? .3f : .12f)));
                    }
                }
                row[at] = pack(light(c0, gain));
            }
        }
        return 1;
    }
    case 6: {
        const float Y = (y + .5f - 120) * .021f, u0 = .75f * vs(1.7f * Y + t * .32f);
        QROW {
            float u = (x + .5f - 120) * .021f + u0, v = Y + quick.plasma.c1[x];
            float f = vs(2.9f * u + 1.4f * v) + vc(2.3f * v - 1.1f * u) + .7f * vs(rootf(u * u + v * v) * 4.1f - t * .54f) +
                      .35f * vc(5.2f * u + 3.1f * v);
            row[o] = quick.plasma.c[bound((int)((f + 3.2f) * 320), 0, 2047)];
        }
        return 1;
    }
    case 8: case 21: {
        const QGrid g = world == 8 ? qgrid(qc.v, j) : qgrid(phy.trail, j);
        QROW row[o] = qk[qat(&g, x) >> 3];
        return 1;
    }
    case 11: {
        const float Y = (y + .5f - 110) * (1.f / 88), nx = hyp.nx, ny = hyp.ny, d = hyp.d, rr = hyp.r2;
        const uint16_t dark = qpack(ink(3, 3, 8));
        QROW {
            const float X = (x + .5f - 120) * (1.f / 88), r2 = X * X + Y * Y;
            if (r2 >= 1) {
                row[o] = dark;
                continue;
            }
            float zx = X * qp.ct - Y * qp.st, zy = X * qp.st + Y * qp.ct;
            const float nr = zx + hyp.wx, ni = zy + hyp.wy;
            const float dr = 1 + hyp.wx * zx + hyp.wy * zy, di = hyp.wx * zy - hyp.wy * zx;
            const float den = 1 / maxf(1e-6f, dr * dr + di * di);
            zx = (nr * dr + ni * di) * den, zy = (ni * dr - nr * di) * den;
            int flips = 0, inv = 0;
            float p = 0, e2 = 0;
            for (int it = 0; it < 28; it++) {
                int moved = 0;
                if (zy < 0) zy = -zy, flips++, moved = 1;
                p = zx * nx + zy * ny;
                if (p > 0) zx -= 2 * p * nx, zy -= 2 * p * ny, p = -p, flips++, moved = 1;
                const float ex = zx - d;
                e2 = ex * ex + zy * zy;
                if (e2 < rr) {
                    const float k = rr / e2;
                    zx = d + ex * k, zy *= k, inv++, flips++, moved = 1;
                }
                if (!moved) break;
            }
            const float ex = zx - d;
            const float edge = minf(minf(zy, -(zx * nx + zy * ny)), rootf(ex * ex + zy * zy) - qp.r);
            const float rim = sat((1 - r2) * 7), line = sat(1 - edge * 40 * (1 + 2 * r2)) * (1 - r2) * .9f * rim;
            const float l = (flips & 1 ? .7625f : 1.1f) * (1 - .55f * r2) * (.5f + .5f * hyp.fade) * rim * (1 - line);
            const Ink *q = &qp.tile[inv % 7];
            row[o] = pack(ink(gain * (q->r * l + 250 * line), gain * (q->g * l + 240 * line), gain * (q->b * l + 220 * line)));
        }
        return 1;
    }
    case 24: {
        const float zoom[2] = {apo.zoom * (1.f / 90), apo.ozoom * (1.f / 90)};
        const float thin[2] = {.25f / (apo.zoom * .00275f), .25f / (apo.ozoom * .00275f)};
        const int fade = apo.rf > 0 ? (int)(apo.rf * 16) + ((int)(apo.rf * 16) < apo.rf * 16) : 0;
        QROW {
            const int old = fade && ((x & 3) * 4 + (y & 3) * 7 + ((x >> 2) ^ (y >> 2)) * 5) % 16 < fade;
            const float ct = old ? apo.oct : apo.ct, st = old ? apo.ost : apo.st;
            const float X = (x + .5f - 120) * zoom[old], Y = (y + .5f - 110) * zoom[old];
            float px = X * ct - Y * st + (old ? apo.ocx : apo.cx), py = X * st + Y * ct + (old ? apo.ocy : apo.cy);
            float scale = 1, orb = 1e9f;
            for (int i = 0, n = old ? apo.oit : apo.it; i < n; i++) {
                px -= 2 * flr(.5f * px + .5f), py -= 2 * flr(.5f * py + .5f);
                const float r2 = px * px + py * py, k = apo.s / maxf(r2, 1e-4f);
                orb = minf(orb, r2);
                px *= k, py *= k, scale *= k;
            }
            const float d = vf(py) * thin[old], w = d < scale ? .85f * (1 - d / scale) : 0;
            const int i = (int)(rootf(orb) * (256 / 1.5f));
            Ink a = quick.apollonian.col[i > 255 ? 255 : i];
            if (w > 0) a = mix(a, ink(255, 246, 228), w);
            row[o] = pack(light(a, gain));
        }
        return 1;
    }
    case 26: {
        const float cx1 = 120 + 40 * vc(moi.a), dy1 = y - 110 - 30 * vs(moi.a * 1.3f);
        const float cx2 = 120 + 45 * vc(moi.b + 2), dy2 = y - 110 - 28 * vs(moi.b * 0.9f + 1), dr = moi.drift * .15915494f;
        /* (the phases, squares of the distance, by their differences) */
        uint32_t p = qturn(moi.k1 * (cx1 * cx1 + dy1 * dy1) + dr + .25f), q = qturn(moi.k2 * (cx2 * cx2 + dy2 * dy2) - dr + .25f);
        uint32_t dp = qturn(moi.k1 * (1 - 2 * cx1)), dq = qturn(moi.k2 * (1 - 2 * cx2));
        const uint32_t ddp = qturn(2 * moi.k1), ddq = qturn(2 * moi.k2);
        for (int x = 0, o = 0; x < 240; x++, p += dp, dp += ddp, q += dq, dq += ddq) {
            if (dx == 2 && x & 1) continue;
            if (!need || need[x])
                row[o] = qk[(quick.moire.s[p >> 22] * quick.moire.s[q >> 22] >> 20) + 256];
            o++;
        }
        return 1;
    }
    case 27: { /* (nine, three, three and one sixteenths of the four cells round it) */
        const int k = (j - 1) >> 1;
        const uint16_t *a = fbk.px[fbk.cur][k < 0 ? 0 : k], *b = fbk.px[fbk.cur][k + 1 > WG_H - 1 ? WG_H - 1 : k + 1];
        const uint32_t wb = j & 1 ? 1 : 3, m = 0x07E0F81Fu;
        const uint32_t gn = (uint32_t)(gain * 256);
        QROW {
            const int i = x ? (x - 1) >> 1 : 0, n = x ? (i + 1 > WG_W - 1 ? WG_W - 1 : i + 1) : 0;
            const uint32_t wa = x & 1 ? 1 : 3;
            const uint32_t A = (a[i] | (uint32_t)a[i] << 16) & m, B = (a[n] | (uint32_t)a[n] << 16) & m;
            const uint32_t C = (b[i] | (uint32_t)b[i] << 16) & m, D = (b[n] | (uint32_t)b[n] << 16) & m;
            const uint32_t s = (A * (4 - wa) + B * wa) * (4 - wb) + (C * (4 - wa) + D * wa) * wb;
            uint32_t r = ((s >> 11 & 511) * gn + 2048) >> 12, g = ((s >> 21) * gn + 2048) >> 12, l = ((s & 511) * gn + 2048) >> 12;
            row[o] = (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (l > 31 ? 31 : l));
        }
        return 1;
    }
    case 29: { /* (the three rows it reads, each between two of the field's, once a row) */
        float v[3][RD_W];
        const float fy = (j + .5f) * (RD_H / 180.f) + RD_H + rd.oy;
        for (int k = 0; k < 3; k++) {
            const float Y = fy + (k - 1) * .35f;
            const int i = (int)Y;
            const float b = Y - i, *a = rd.v[i % RD_H], *n = rd.v[(i + 1) % RD_H];
            for (int q = 0; q < RD_W; q++) v[k][q] = a[q] + (n[q] - a[q]) * b;
        }
        QROW {
            const float fx = (x + .5f) * (RD_W / 240.f) + rd.ox;
            float s[3];
            for (int k = 0; k < 3; k++) {
                const float X = fx + (k - 1) * .35f + RD_W;
                int i = (int)X;
                const float a = X - i;
                while (i >= RD_W) i -= RD_W;
                const int n = i + 1 < RD_W ? i + 1 : 0;
                s[k] = v[k][i] + (v[k][n] - v[k][i]) * a;
            }
            const float h = sat(s[1] * 3.2f), w = sat(h * 1.6f), l = clampf(1 + (s[0] - s[2]) * 9, .35f, 1.8f) * gain;
            if (w <= 0) {
                row[o] = pack(ink(6 * l, 8 * l, 18 * l));
                continue;
            }
            const Ink col = fract_palette(.25f + .45f * h + .2f * c, cfg[SCENE] & 1);
            const float k = w * (.5f + .8f * h) * l, n = (1 - w) * l;
            row[o] = pack(ink(6 * n + col.r * k, 8 * n + col.g * k, 18 * n + col.b * k));
        }
        return 1;
    }
    case 30: {
        const float sg = chl.sign, sw = .5f + .5f * vs(chl.sweep), hw = .2f + .35f * chl.hi + .3f * sw;
        const float k0 = (1 - hw) * (1 - chl.blend), k1 = (1 - hw) * chl.blend;
        const float q[6] = {k0 * chl.cy[1][j], k0 * sg * chl.cy[0][j], k1 * chl.cy[3][j],
                            k1 * sg * chl.cy[2][j], hw * chl.cy[5][j], -hw * sg * chl.cy[4][j]};
        const uint32_t h0 = (uint32_t)(j * 19349663u) ^ (uint32_t)((int)chl.shake * 83492791u);
        QROW {
            const float f = chl.cx[0][x] * q[0] + chl.cx[1][x] * q[1] + chl.cx[2][x] * q[2] + chl.cx[3][x] * q[3] +
                            chl.cx[4][x] * q[4] + chl.cx[5][x] * q[5], af = vf(f), near = af * chl.sharp;
            if (near * .6f >= 1) { /* (no sand here, whatever its grain) */
                row[o] = qk[bound((int)((f + 3) * (512.f / 6)), 0, 511)];
                continue;
            }
            uint32_t hsh = (uint32_t)(x * 73856093u) ^ h0;
            hsh ^= hsh >> 13;
            hsh *= 0x5bd1e995u;
            const float grain = ((hsh >> 8) & 255) * (1.f / 255);
            float sand = sat(1 - near * (.6f + .8f * grain));
            sand = sand * (.5f + .5f * sand) * (.6f + .4f * grain);
            const Ink plate = mix(ink(8, 7, 14), ink(30, 22, 40), sat(.5f + .5f * f));
            const Ink col = mix(ink(255, 238, 205), fract_palette(.55f + .25f * af + .2f * c, cfg[SCENE] & 1), .35f);
            row[o] = pack(light(mix(mix(plate, light(col, .5f), sat(1 - af * 5) * .22f), col, sat(sand * 1.5f)), gain));
        }
        return 1;
    }
    }
    return 0;
}
