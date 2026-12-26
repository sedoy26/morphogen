/* settle.inc: PHOENIX, the same picture for a fraction of the steps. Included by graphics.inc. Three things, worked
 * out once a picture, in the pool's end (the camera's fractals leave it free):
 *   - the start: a view is small, so its first steps carry it whole, smoothly, to about the set's own size: done at
 *     every 8th pixel, between them a blend (a square where that would not be smooth: pixel by pixel);
 *   - its long orbits creep, a square of 8 pixels hardly changing: each square goes on from the start by its corners
 *     alone for as long as a blend of them is right, and its pixels take over from there;
 *   - the colours, by the count */
#define SG_W 31
#define SG_H 24
#define SM_ONE 64               /* a step, in the map's values */
#ifndef SQ_TOL
#define SQ_TOL .05f             /* PHOENIX's squares: a blend off by this much of the square at most (under half a pixel) */
#define SQ_ERR .002f            /* ... and by this */
#endif
#define SQ_FAR 1e8f             /* (a start that is no use) */
#ifndef SP_LIMIT
#define SP_LIMIT 52             /* PHOENIX's steps at most (deeper, more: cam.iter / 2) */
#define SP_FADE 14              /* its colours fade into the dark over the last of them */
#endif
#ifndef STAT
#define STAT(x) (void)0         /* (the tests count) */
#endif
typedef struct {
    float z[SG_H][SG_W][2];
    float p[SG_H][SG_W][2];                                /* the step before */
    struct { int n; float v[4][4]; } sq[SG_W - 1];         /* (a row of squares: the steps done; z, the one before) */
    uint16_t lut[1600];            /* (0: not worked out yet) */
} Settle;
_Static_assert(sizeof(Settle) <= sizeof pool.tail, "settle.inc: the pool's end");
#define stl (*(Settle *)(void *)pool.tail)
static uint32_t sg_bad[SG_H];
static struct {
    int n0, grid;
    int row; /* the squares' row there is */
} sq;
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
/* once a picture, the camera set: the start */
static void settle_prep(int world)
{
    if (world != 14) return;
    for (int i = 0; i < 1600; i++) stl.lut[i] = 0;
    float (*z)[SG_W][2] = stl.z;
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
            z[j][i][0] = x, z[j][i][1] = y, stl.p[j][i][0] = px, stl.p[j][i][1] = py;
        }
    settle_flags(&z[0][0][0], 2, .004f);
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
            for (int m = 0; m < 2; m++) o[k][m] = stl.z[j + b][i + a][m], o[k][2 + m] = stl.p[j + b][i + a][m];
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
    stl.sq[i].n = n;
    for (int k = 0; k < 4; k++)
        for (int m = 0; m < 4; m++) stl.sq[i].v[k][m] = o[k][m];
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
            zx = stl.z[j][i][0], zy = stl.z[j][i][1], px = stl.p[j][i][0], py = stl.p[j][i][1];
            n = sq.n0;
        } else cam_map(x, y, &zy, &zx);
    } else {
        if (sq.row != j) {
            sq.row = j;
            for (int k = 0; k < SG_W - 1; k++) stl.sq[k].n = -1;
        }
        if (stl.sq[i].n < 0) settle_square(i, j, limit);
        const float (*v)[4] = (const float (*)[4])stl.sq[i].v, fx = a * .125f, fy = b * .125f;
        float o[4];
        for (int k = 0; k < 4; k++) {
            const float s = v[0][k] + (v[1][k] - v[0][k]) * fx, t = v[2][k] + (v[3][k] - v[2][k]) * fx;
            o[k] = s + (t - s) * fy;
        }
        zx = o[0], zy = o[1], px = o[2], py = o[3];
        n = stl.sq[i].n;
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
static uint16_t settle_px(int x, int y, float c, int measure)
{
    int k = settle_phoenix(x, y);
    int at = k < 0 || morph_plain ? -1 : k >> 2; /* the colours' table: 16 a step */
    if (at >= 1600) at = -1;
    if (at >= 0) { /* (the colour of the entry's middle, whichever pixel asks first) */
        if (!measure && stl.lut[at]) return stl.lut[at];
        k = (k & ~3) + 2;
    }
    const Ink a = phoenix_ink(k, c);
    if (measure && (cam.depth > 0 || cam_home[14].decades > 0)) cam_measure(x, y, a);
    const uint16_t v = pack(light(a, px_gain));
    if (at >= 0) stl.lut[at] = v;
    return v;
}
