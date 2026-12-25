/* settle.inc: CHORD JULIA and PHOENIX, the same pictures for a fraction of the steps. Included by graphics.inc.
 * Three things, worked out once a picture, in the pool's end (the camera's fractals leave it free):
 *   - the start: a view is small, so its first steps carry it whole, smoothly, to about the set's own size: done at
 *     every 8th pixel, between them a blend (a square where that would not be smooth: pixel by pixel);
 *   - the ends (CHORD JULIA): where a point goes from here on depends on nothing but where it is, so a map of
 *     the plane keeps how each place ends (its side, the steps left, or the trap ahead). A point stops as soon as
 *     it falls in a square of the map whose corners agree; near the edge they do not, and there a step throws it clear;
 *   - the colours, by the count.
 * PHOENIX remembers the step before, so there is no such map. Its long orbits creep, a square of 8 pixels hardly
 * changing: each square goes on from the start by its corners alone for as long as a blend of them is right, and its
 * pixels take over from there */
#define SG_W 31
#define SG_H 24
#define SM_N 72                 /* the map: 72 x 72 squares, -1.6 .. 1.6 */
#define SM_R 1.6f
#define SM_ONE 64               /* a step, in the map's values */
#ifndef SM_STEPS
#define SM_STEPS 30             /* (corners this close agree: steps, 64ths) */
#define SM_TRAP 40              /* (the trap's root, 4096ths) */
#endif
#ifndef SQ_TOL
#define SQ_TOL .05f             /* PHOENIX's squares: a blend off by this much of the square at most (under half a pixel) */
#define SQ_ERR .002f            /* ... and by this */
#endif
#define SQ_FAR 1e8f             /* (a start that is no use) */
#ifndef SM_SUREJ
#define SM_SUREJ 14             /* steps past the start: from here, corners of one kind will do (inside) */
#define SM_LASTJ 56             /* ... and here a point still on the edge is let be (sooner, and the camera, steering by the detail, lurches) */
#define SP_LIMIT 52             /* PHOENIX's steps at most (deeper, more: cam.iter / 2) */
#define SP_FADE 14              /* its colours fade into the dark over the last of them */
#endif
#define SM_OK 0x8000u           /* (in a corner: the square right and down of it is settled) */
#ifndef STAT
#define STAT(x) (void)0         /* (the tests count) */
#endif
typedef struct {
    float z[SG_H][SG_W][2];
    union {
        struct {
            float trap[SG_H][SG_W];
            uint16_t map[SM_N + 1][SM_N + 1];
        } m;
        struct {
            float p[SG_H][SG_W][2]; /* PHOENIX: the step before */
            struct { int n; float v[4][4]; } sq[SG_W - 1]; /* (a row of squares: the steps done; z, the one before) */
        } x;
    } u;
    uint16_t lut[1600];            /* (0: not worked out yet) */
} Settle;
_Static_assert(sizeof(Settle) <= sizeof pool.tail, "settle.inc: the pool's end");
#define stl (*(Settle *)(void *)pool.tail)
static uint32_t sg_bad[SG_H];
static struct {
    int world, n0, grid;
    float cx, cy; /* the constant the map (the gap's table) is of */
    int row;      /* PHOENIX: the squares' row there is */
} sq = {-1, 0, 0, 0, 0, 0};
/* a square is blended where its corners' neighbours lie nearly even: off by tol at most (an eighth of it shows) */
static void settle_flags(const float *a, int comps, float tol)
{
    for (int j = 0; j < SG_H; j++) sg_bad[j] = 0;
    for (int j = 0; j < SG_H; j++)
        for (int i = 0; i < SG_W; i++) {
            const float *p = a + (j * SG_W + i) * comps;
            float d = p[0] >= SQ_FAR ? SQ_FAR : 0;
            for (int k = 0; k < 2; k++) {
                if (i > 0 && i < SG_W - 1) d = maxf(d, vf(p[k - comps] - 2 * p[k] + p[k + comps]));
                if (j > 0 && j < SG_H - 1) d = maxf(d, vf(p[k - comps * SG_W] - 2 * p[k] + p[k + comps * SG_W]));
            }
            if (d < tol) continue;
            const uint32_t w = (i ? 3u << (i - 1) : 1u); /* (the four squares round it) */
            sg_bad[j] |= w;
            if (j) sg_bad[j - 1] |= w;
        }
}
static inline __attribute__((always_inline)) float settle_mix(const float *p, int comps, float u, float v)
{
    const float a = p[0] + (p[comps] - p[0]) * u, b = p[comps * SG_W] + (p[comps * SG_W + comps] - p[comps * SG_W]) * u;
    return a + (b - a) * v;
}
/* how a point ends: its class << 13 | what is left. 0 gone, the steps; 1 held,
 * the root of the trap ahead; 2 held, the steps to the attracting point */
static uint32_t settle_end(float zx, float zy)
{
    const float cx = nav_c[0], cy = nav_c[1];
    float xx = zx * zx, yy = zy * zy, trap = 10, sx = 1e9f, sy = 0;
    const int falls = nav_a[2] > 0;
    for (int n = 1; n <= 72; n++) {
        const float xy = zx * zy;
        zx = xx - yy + cx, zy = xy + xy + cy;
        xx = zx * zx, yy = zy * zy;
        const float m = xx + yy;
        if (m >= 64) return (uint32_t)(maxf(0, n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)))) * SM_ONE + .5f);
        trap = minf(trap, vf(zx * zy));
        if (falls && (zx - nav_a[0]) * (zx - nav_a[0]) + (zy - nav_a[1]) * (zy - nav_a[1]) < 4e-4f) return 2u << 13 | (uint32_t)((n - 1) * SM_ONE);
        if (zx - sx < 1e-3f && sx - zx < 1e-3f && zy - sy < 1e-3f && sy - zy < 1e-3f) break; /* round again */
        if (n == 8 || n == 16 || n == 32) sx = zx, sy = zy;
    }
    return 1u << 13 | (uint32_t)(minf(1.99f, rootf(trap)) * 4096);
}
static void settle_map(void)
{
    uint16_t(*m)[SM_N + 1] = stl.u.m.map;
    for (int j = 0; j <= SM_N / 2; j++)
        for (int i = 0; i <= SM_N; i++) {
            const uint32_t v = settle_end(i * (2 * SM_R / SM_N) - SM_R, j * (2 * SM_R / SM_N) - SM_R);
            m[j][i] = (uint16_t)v;
            /* the other half: -z */
            m[SM_N - j][SM_N - i] = (uint16_t)v;
        }
    for (int j = 0; j < SM_N; j++)
        for (int i = 0; i < SM_N; i++) {
            const int a = m[j][i] & 0x7FFF, b = m[j][i + 1] & 0x7FFF, c = m[j + 1][i] & 0x7FFF, d = m[j + 1][i + 1] & 0x7FFF;
            int lo = a < b ? a : b, hi = a < b ? b : a;
            lo = c < lo ? c : lo, hi = c > hi ? c : hi, lo = d < lo ? d : lo, hi = d > hi ? d : hi;
            const int k = a >> 13;
            if (lo >> 13 == hi >> 13 && hi - lo < (k == 1 ? SM_TRAP : SM_STEPS)) m[j][i] |= SM_OK;
        }
}
/* the map at z: its end, or -1 (off the map, or near an edge) */
static inline __attribute__((always_inline)) int settle_look(float zx, float zy, int sure)
{
    const float far = SM_R - 1e-4f;
    if (!(zx < far && zx > -far && zy < far && zy > -far)) return -1;
    const int u = (int)((zx + SM_R) * (256 * SM_N / (2 * SM_R))), v = (int)((zy + SM_R) * (256 * SM_N / (2 * SM_R)));
    const uint16_t *p = &stl.u.m.map[v >> 8][u >> 8];
    if (!(p[0] & SM_OK) && !(sure && (p[0] & 0x6000) == 0x2000 && !(((p[0] ^ p[1]) | (p[0] ^ p[SM_N + 1]) | (p[0] ^ p[SM_N + 2])) & 0x6000))) return -1;
    const int fu = u & 255, fv = v & 255, a = p[0] & 0x7FFF, c = p[SM_N + 1] & 0x7FFF;
    const int t = a * 256 + ((p[1] & 0x7FFF) - a) * fu, w = c * 256 + ((p[SM_N + 2] & 0x7FFF) - c) * fu;
    return (t + ((w - t) * fv >> 8)) >> 8;
}
/* once a picture, the camera set: the start, and the map when its constant moved */
static void settle_prep(int world)
{
    const int was = sq.world;
    sq.world = world;
    if (world != 14 && world != 19) return;
    for (int i = 0; i < 1600; i++) stl.lut[i] = 0;
    float (*z)[SG_W][2] = stl.z;
    if (world == 14) {
        const float ca = fq.ca, p = fq.p;
        float x, y, px, py;
        sq.row = -1;
        /* how many steps the view stays small for: its middle's, and how much they widen it */
        float gx = cam.s, gy = 0, hx = 0, hy = 0;
        x = cam.y, y = cam.x, px = py = 0;
        int n = 0;
        for (; n < 40 && gx * gx + gy * gy < .015f && x * x + y * y < 8; n++) {
            const float dx = 2 * (x * gx - y * gy) + p * hx, dy = 2 * (x * gy + y * gx) + p * hy;
            const float nx = x * x - y * y + ca + p * px, ny = 2 * x * y + p * py;
            hx = gx, hy = gy, gx = dx, gy = dy, px = x, py = y, x = nx, y = ny;
        }
        sq.n0 = n, sq.grid = n >= 3;
        if (!sq.grid) return;
        for (int j = 0; j < SG_H; j++)
            for (int i = 0; i < SG_W; i++) {
                float X, Y;
                cam_map(8 * i, 20 + 8 * j, &X, &Y);
                x = Y, y = X, px = py = 0;
                for (int k = 0; k < n; k++) {
                    const float nx = x * x - y * y + ca + p * px, ny = 2 * x * y + p * py;
                    px = x, py = y, x = nx, y = ny;
                    if (x * x + y * y > 16) {
                        x = y = SQ_FAR;
                        break;
                    }
                }
                z[j][i][0] = x, z[j][i][1] = y, stl.u.x.p[j][i][0] = px, stl.u.x.p[j][i][1] = py;
            }
        settle_flags(&z[0][0][0], 2, .004f);
        return;
    }
    int n = nav_wj > 0 ? nav_wj : 0;
    if (nav_wj < 0) { /* (no bend: the view stays small, all it is followed for, or its middle flies off) */
        float x = cam.qx, y = cam.qy, gx = cam.s, gy = 0;
        for (; n < 40; n++) {
            float fx, fy, dx, dy;
            nav_f(x, y, &fx, &fy, &dx, &dy);
            const float t = gx * dx - gy * dy;
            gy = gx * dy + gy * dx, gx = t, x = fx, y = fy;
            if (!(gx * gx + gy * gy < 1 && x * x + y * y < 4)) break;
        }
    }
    sq.n0 = n;
    const float cx = nav_c[0], cy = nav_c[1];
    for (int j = 0; j < SG_H; j++)
        for (int i = 0; i < SG_W; i++) {
            float x, y, trap = 10;
            cam_offset(8 * i, 20 + 8 * j, &x, &y);
            x += cam.qx, y += cam.qy;
            for (int k = 0; k < n; k++) {
                const float xy = x * y;
                x = x * x - y * y + cx, y = xy + xy + cy;
                trap = minf(trap, vf(x * y));
                if (!(x * x + y * y < 64)) {
                    x = y = SQ_FAR;
                    break;
                }
            }
            if (nav_wj >= 0) nav_bend(&x, &y, 1 - nav_wf);
            z[j][i][0] = x, z[j][i][1] = y;
            stl.u.m.trap[j][i] = trap;
        }
    settle_flags(&z[0][0][0], 2, .03f);
    if (was != world || vf(cx - sq.cx) > 2e-5f || vf(cy - sq.cy) > 2e-5f) {
        sq.cx = cx, sq.cy = cy;
        settle_map();
    }
}
static inline __attribute__((always_inline)) int settle_grid(int x, int y) /* the start's square there, or -1 */
{
    const int i = x >> 3, j = (y - 20) >> 3;
    if (y < 20 || y >= 200) return -1; /* (off the picture) */
    return sg_bad[j] >> i & 1 ? -1 : j * SG_W + i;
}
/* a pixel's end, as settle_end's, its steps from the first */
static int settle_nav(int x, int y)
{
    const float cx = nav_c[0], cy = nav_c[1];
    const int falls = nav_a[2] > 0, wj = nav_wj, q = morph_plain ? -1 : settle_grid(x, y);
    const int from = sq.n0 + (wj >= 0 ? 2 : 0), sure = from + SM_SUREJ, limit = morph_plain ? 72 : from + SM_LASTJ;
    float zx, zy, trap = 10;
    int n = 0; /* (steps done) */
    if (q >= 0) {
        const float u = (x & 7) * .125f, v = ((y - 20) & 7) * .125f, *z = &stl.z[0][0][0] + 2 * q;
        zx = settle_mix(z, 2, u, v), zy = settle_mix(z + 1, 2, u, v);
        trap = settle_mix(&stl.u.m.trap[0][0] + q, 1, u, v);
        n = sq.n0;
    } else {
        cam_offset(x, y, &zx, &zy);
        zx += cam.qx, zy += cam.qy;
    }
    int bend = wj < 0 ? 2 : q >= 0 ? 1 : 0; /* (the bends done) */
    for (; n < limit; n++) {
        if (bend < 2) {
            if (!bend && n == wj) nav_bend(&zx, &zy, 1 - nav_wf), bend = 1;
            else if (n == wj + 1) nav_bend(&zx, &zy, nav_wf), bend = 2;
        }
        if (bend == 2 && !morph_plain && (n < from + 3 || n & 1)) {
            const int k = settle_look(zx, zy, n >= sure);
            STAT(looks);
            if (k >= 0) {
                if (k >> 13 != 1) return k + n * SM_ONE;
                const int tr = (int)(minf(1.99f, rootf(trap)) * 4096);
                return 1 << 13 | (tr < (k & 8191) ? tr : (k & 8191));
            }
        }
        STAT(steps);
        const float xy = zx * zy;
        zx = zx * zx - zy * zy + cx, zy = xy + xy + cy;
        const float m = zx * zx + zy * zy;
        if (m >= 64) return (int)((n + 2 - fract_log2(maxf(.5f, .5f * fract_log2(m)))) * SM_ONE + .5f);
        trap = minf(trap, vf(zx * zy));
        if (falls && (zx - nav_a[0]) * (zx - nav_a[0]) + (zy - nav_a[1]) * (zy - nav_a[1]) < 4e-4f) return 2 << 13 | n * SM_ONE;
    }
    return 1 << 13 | (int)(minf(1.99f, rootf(trap)) * 4096);
}
static Ink julia_ink(int k, float e, float c)
{
    const float v = (k & 8191) * (1.f / SM_ONE), sc = v + cam.coff; /* periods dividing 2520: a move leaves the colours as they were */
    if (k >> 13 == 1) { /* inside: rings round the orbit's closest pass */
        const float tr = (k & 8191) * (1 / 4096.f);
        return light(fract_palette(tr * 2.2f + .5f * c + .2f, 1), .35f + .4f * sat((.35f - tr) * 3));
    }
    if (k >> 13 == 2) /* inside, fallen to the attracting point: bands by how long it took */
        return light(fract_palette(sc * (1 / 18.f) + .5f + music_chord() + .2f * c, 1),
                     (.45f + .25f * vc(sc * .6981317f)) * (.55f + .45f * sat(v / 20.f)));
    float gain = .3f + .7f * sat(v / 14);
    gain *= gain;
    return light(fract_palette(sc * (1 / 18.f) + music_chord() + .2f * c, 1), (.7f + .3f * vc(sc * .6981317f) + .05f * e) * (.4f + .6f * gain));
}
static Ink phoenix_ink(int k, float c)
{
    if (k < 0) return mix(ink(8, 6, 20), ink(40, 20, 70), sat(-k * (1 / 8192.f)));
    const float sm = k * (1.f / SM_ONE), out = sat((SP_LIMIT + cam.iter / 2 + 1 - sm) * (1.f / SP_FADE));
    return mix(ink(17, 10, 34), light(aurora(sm * .05f + .3f * c + .1f * music_chord()), .4f + .6f * sat(sm / 12)), out * (2 - out));
}
/* PHOENIX's square i, j, on from the start by its corners; the middles of its upper and lower side tell when a blend
 * would no longer do (its steps bend the same up and across, so across is enough) */
static void settle_square(int i, int j, int limit)
{
    const float ca = fq.ca, p = fq.p;
    float o[6][4];
    int n = 0;
    const int start = sq.grid && !(sg_bad[j] >> i & 1);
    for (int k = 0; k < 6; k++) {
        const int a = k & 1, b = k >> 1 & 1;
        if (!start) {
            cam_map(k < 4 ? 8 * (i + a) : 8 * i + 4, 20 + 8 * (j + (k < 4 ? b : k - 4)), &o[k][1], &o[k][0]);
            o[k][2] = o[k][3] = 0;
        } else if (k < 4) {
            for (int m = 0; m < 2; m++) o[k][m] = stl.z[j + b][i + a][m], o[k][2 + m] = stl.u.x.p[j + b][i + a][m];
        } else
            for (int m = 0; m < 4; m++) o[k][m] = .5f * (o[2 * (k - 4)][m] + o[2 * (k - 4) + 1][m]);
    }
    if (start) n = sq.n0;
    for (; n < limit; n++) {
        float w[6][2], far = 0;
        STAT(corners);
        for (int k = 0; k < 6; k++) {
            const float x = o[k][0], y = o[k][1], xy = x * y, xx = x * x, yy = y * y;
            if (xx + yy > far) far = xx + yy;
            w[k][0] = xx - yy + ca + p * o[k][2], w[k][1] = xy + xy + p * o[k][3];
        }
        if (far >= 4) break;
        const float ax = w[4][0] - .5f * (w[0][0] + w[1][0]), ay = w[4][1] - .5f * (w[0][1] + w[1][1]);
        const float bx = w[5][0] - .5f * (w[2][0] + w[3][0]), by = w[5][1] - .5f * (w[2][1] + w[3][1]);
        const float cx = w[1][0] - w[0][0], cy = w[1][1] - w[0][1], dx = w[3][0] - w[2][0], dy = w[3][1] - w[2][1];
        const float e = maxf(ax * ax + ay * ay, bx * bx + by * by);
        if (e > SQ_ERR * SQ_ERR || e > SQ_TOL * SQ_TOL * minf(cx * cx + cy * cy, dx * dx + dy * dy) + 1e-12f) break;
        for (int k = 0; k < 6; k++) o[k][2] = o[k][0], o[k][3] = o[k][1], o[k][0] = w[k][0], o[k][1] = w[k][1];
    }
    stl.u.x.sq[i].n = n;
    for (int k = 0; k < 4; k++)
        for (int m = 0; m < 4; m++) stl.u.x.sq[i].v[k][m] = o[k][m];
}
/* PHOENIX, a pixel: z' = z^2 + c + p z_prev, p breathing with the ensemble. The steps, 64ths; inside, -|z|^2, 4096ths */
static int settle_phoenix(int x, int y)
{
    const float ca = fq.ca, p = fq.p;
    const int limit = SP_LIMIT + cam.iter / 2, i = x >> 3, j = (y - 20) >> 3, a = x & 7, b = (y - 20) & 7;
    float zx, zy, px = 0, py = 0;
    int n = 0;
    if (cam_old || morph_plain || y < 20 || y >= 200) cam_map(x, y, &zy, &zx);
    else if (!a && !b) { /* (a corner: by itself) */
        if (sq.grid && stl.z[j][i][0] < SQ_FAR) {
            zx = stl.z[j][i][0], zy = stl.z[j][i][1], px = stl.u.x.p[j][i][0], py = stl.u.x.p[j][i][1];
            n = sq.n0;
        } else cam_map(x, y, &zy, &zx);
    } else {
        if (sq.row != j) {
            sq.row = j;
            for (int k = 0; k < SG_W - 1; k++) stl.u.x.sq[k].n = -1;
        }
        if (stl.u.x.sq[i].n < 0) settle_square(i, j, limit);
        const float (*v)[4] = (const float (*)[4])stl.u.x.sq[i].v, fx = a * .125f, fy = b * .125f;
        float o[4];
        for (int k = 0; k < 4; k++) {
            const float s = v[0][k] + (v[1][k] - v[0][k]) * fx, t = v[2][k] + (v[3][k] - v[2][k]) * fx;
            o[k] = s + (t - s) * fy;
        }
        zx = o[0], zy = o[1], px = o[2], py = o[3];
        n = stl.u.x.sq[i].n;
    }
    float xx = zx * zx, yy = zy * zy, m = xx + yy;
    for (; n < limit && m < 16; n++) {
        STAT(steps);
        const float xy = zx * zy, nx = xx - yy + ca + p * px, ny = xy + xy + p * py;
        px = zx, py = zy, zx = nx, zy = ny;
        xx = nx * nx, yy = ny * ny, m = xx + yy;
    }
    if (m < 16) return -1 - (int)(minf(m, 7) * 4096);
    return (int)((n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)))) * SM_ONE + .5f);
}
/* a pixel's colour, the light on it; measure: for the camera's view of the detail */
static uint16_t settle_px(int world, int x, int y, float e, float c, int measure)
{
    int k = world == 14 ? settle_phoenix(x, y) : settle_nav(x, y);
    int at = -1; /* the colours' table: 16 a step; a trap, 512 */
    if (world == 14) at = k < 0 ? -1 : k >> 2;
    else if (k >> 13 == 0) at = k >> 2 < 768 ? k >> 2 : -1;
    else if (k >> 13 == 1) at = (k & 8191) < 4096 ? 768 + ((k & 8191) >> 3) : -1;
    if (at >= 1600) at = -1;
    if (morph_plain) at = -1;
    if (at >= 0) { /* (the colour of the entry's middle, whichever pixel asks first) */
        if (!measure && stl.lut[at]) return stl.lut[at];
        k = k >> 13 ? (k & ~7) + 4 : (k & ~3) + 2;
    }
    const Ink a = world == 14 ? phoenix_ink(k, c) : julia_ink(k, e, c);
    if (measure && (cam.depth > 0 || cam_home[world].decades > 0)) cam_measure(x, y, a);
    const uint16_t v = pack(light(a, px_gain));
    if (at >= 0) stl.lut[at] = v;
    return v;
}
