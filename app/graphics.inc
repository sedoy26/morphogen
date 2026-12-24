/* Native 240x240 RGB565. Continuous fields, analytic edge filtering,
 * fixed-size geometry caches; no framebuffer and no libm. */
typedef struct {
    float r, g, b;
} Ink;
static Ink ink(float r, float g, float b)
{
    return (Ink){r, g, b};
}
static float vf(float x)
{
    return x < 0 ? -x : x;
}
static float sat(float x)
{
    return minf(1, maxf(0, x));
}
static float flr(float x)
{
    int i = (int)x;
    return (float)(i - (x < i));
}
static float fract(float x)
{
    return x - flr(x);
}
static float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}
static Ink mix(Ink a, Ink b, float t)
{
    return ink(mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t));
}
static Ink light(Ink a, float t)
{
    return ink(a.r * t, a.g * t, a.b * t);
}
static uint16_t pack(Ink a)
{
    return (uint16_t)(((int)(sat(a.r / 255) * 31 + .5f) << 11) | ((int)(sat(a.g / 255) * 63 + .5f) << 5) |
                      (int)(sat(a.b / 255) * 31 + .5f));
}
static Ink unpack(uint16_t c)
{
    return ink((c >> 11) * 255.f / 31, ((c >> 5) & 63) * 255.f / 63, (c & 31) * 255.f / 31);
}
static float vs(float radians)
{
    return sn(radians * .15915494309f);
}
static float vc(float radians)
{
    return sn(radians * .15915494309f + .25f);
}
static float rootf(float x)
{
    if (x <= 0) return 0; /* bounded inputs, fast IEEE seed + Newton */
    union {
        float f;
        uint32_t i;
    } u = {x};
    u.i = (u.i >> 1) + 0x1fc00000u;
    float a = u.f;
    a = .5f * (a + x / a);
    return .5f * (a + x / a);
}
static float anglef(float y, float x)
{
    float ax = vf(x), ay = vf(y);
    float a = minf(ax, ay) / (maxf(ax, ay) + .000001f);
    float b = a * (.785398f + .273f * (1 - a));
    if (ay > ax) b = 1.5707963f - b;
    if (x < 0) b = 3.14159265f - b;
    return y < 0 ? -b : b;
}
static uint32_t vh(int x, int y)
{
    uint32_t q = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    q = (q ^ (q >> 13)) * 1274126177u;
    return q ^ (q >> 16);
}
static float randf(int x, int y)
{
    return (vh(x, y) & 65535) / 65535.f;
}
static float bayer(int x, int y)
{
    static uint8_t m[16] ENS_DATA = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return (m[(y & 3) * 4 + (x & 3)] + .5f) / 16;
}
/* Periodic square wave integrated over a pixel footprint (box filter).
 * Unlike a modulo threshold, unresolved rings approach their mean. */
static float integral(float x)
{
    float k = flr(x);
    return .5f * k + minf(x - k, .5f);
}
static float stripe(float x, float w)
{
    w = maxf(.001f, w);
    return sat((integral(x + w * .5f) - integral(x - w * .5f)) / w);
}
static float linecov(float d, float width, float aa)
{
    return sat((width + aa - vf(d)) / (2 * aa));
}
static Ink bg = {5, 8, 10};
static void blendpx(int x, Ink c, float a)
{
    if (x >= 0 && x < 240 && a > 0) row[x] = pack(mix(unpack(row[x]), c, sat(a)));
}
static void clearrow(Ink c)
{
    uint16_t q = pack(c);
    for (int x = 0; x < 240; x++) row[x] = q;
}
/* Thin vector segments, subpixel distance filter. Cached once per frame. */
typedef struct {
    float x0, y0, x1, y1;
    Ink c;
    float w;
} Seg;
static int nseg;
typedef struct {
    float x[4], y[4], z;
    Ink c;
    int outline;
    uint8_t shade[4];
} Quad;
#define TD 40
#define TX 121
static union {
    Seg segments[512];
    Quad polygons[336];
    uint8_t terrain[TD][TX];
    uint8_t fractal[14400];
    struct {
        uint8_t shown[14400], next[14400]; /* CLIFFORD: the picture's map, and the next one, built row by row */
    } clifford;
    uint16_t deepmu[180][240]; /* MANDELBROT, MULTIBROT: the picture's smooth counts (deep.inc) */
    uint16_t fine[180][240];   /* the camera's fractals: the whole picture, refined at its edges (app.c, morph_fine) */
    struct {
        float ax[2400], ay[2400], ah[2400];
        uint8_t trail[90][120];
    } physarum; /* (worlds.inc) */
    struct {
        uint8_t s[90][120];
        int n;
        uint16_t ink[8];
    } cyclic;
    struct {
        uint8_t v[90][120], h[90][120];
    } gyroid;
    struct {
        float a, b, drift, k1, k2;
    } moire;
    struct {
        uint16_t px[2][90][120];
        int cur;
    } feedback; /* (worlds.inc) */
    struct {
        uint8_t v[180][240], h[180][240];
        float ph[4], kick[4];
    } harmonograph;
    struct {
        float u[60][80], v[60][80], ox, oy;
    } reaction;
    struct {
        float cx[6][240], cy[6][180], blend, hi, shake, sharp, sweep, sign;
        int from, to;
    } chladni;
    struct {
        uint8_t v[180][240], h[90][120];
        float x[1500], y[1500], z[1500], rot;
    } attractor;
    struct {
        uint8_t d[90][120], h[90][120];
        int sx[24], sy[24];
        float sl[24], t;
    } nebula;
    struct {
        uint8_t v[90][120];
        float ph, k;
        int n;
    } quasi;
    struct {
        float t, turn, fade, d, r2, nx, ny, wx, wy;
        int ch;
    } hyperbolic;
    struct {
        float t, s, zoom, cx, cy, ct, st;
        float dep, tx, ty, hx, hy;          /* the dive: decades down, toward (tx, ty), from the view at (hx, hy) */
        float rf, ozoom, ocx, ocy, oct, ost; /* the old dive fading out under a new one: its share, its view */
        int it, oit, relays;
    } apollonian;
    struct {
        uint8_t trail[180][240], hue[90][120];
        float x[2000], y[2000], t;
    } flow;
} scratch MORPH_POOL;
#define segs scratch.segments
#define quads scratch.polygons
#define heights scratch.terrain
static void seg(float x, float y, float a, float b, Ink c, float w)
{
    if (nseg < 512) segs[nseg++] = (Seg){x, y, a, b, c, w};
}
static void drawseg(int y, Seg *s)
{
    float w = s->w + 1;
    if (y + .5f < minf(s->y0, s->y1) - w || y + .5f > maxf(s->y0, s->y1) + w) return;
    float dx = s->x1 - s->x0, dy = s->y1 - s->y0, dd = dx * dx + dy * dy + .0001f;
    float low = minf(s->x0, s->x1), hi = maxf(s->x0, s->x1);
    if (vf(dy) > .001f) {
        float p = sat((y + .5f - w - s->y0) / dy), q = sat((y + .5f + w - s->y0) / dy);
        low = minf(s->x0 + p * dx, s->x0 + q * dx);
        hi = maxf(s->x0 + p * dx, s->x0 + q * dx);
    }
    int a = bound((int)flr(low - w), 0, 239), b = bound((int)(hi + w), 0, 239);
    for (int x = a; x <= b; x++) {
        float u = x + .5f - s->x0, v = y + .5f - s->y0, k = sat((u * dx + v * dy) / dd);
        float d = rootf((u - k * dx) * (u - k * dx) + (v - k * dy) * (v - k * dy));
        blendpx(x, s->c, sat(s->w + .5f - d));
    }
}
/* Perspective checker tunnel: inverse polar texture mapping, smoothly curved
 * centreline, analytic footprint filtering and distance fog. */
static Ink tunnel(float x, float y, float t, float e, float c)
{
    float X = x - 120 - (10 + 16 * c) * vs(y * .016f + t * .33f),
          Y = y - 120 - (7 + 12 * c) * vc(x * .018f - t * .27f);
    float r = rootf(X * X + Y * Y + 12);
    float a = anglef(Y, X);
    float z = (132 + 26 * e) / r;
    float u = a * 1.90986f + .30f * z + .22f * vs(z * .65f + t * .42f) + t * .13f;
    float v = z * 2.15f - t * .48f;
    float fwU = (1.95f + .45f * z) / r, fwV = 310.f / (r * r);
    float p = stripe(u, fwU), q = stripe(v, fwV);
    float ch = p + q - 2 * p * q;
    float band = fract(v / 3 + .21f);
    float red = sat((.38f - band) * 24) * sat(band * 24);
    Ink pale = mix(ink(241, 233, 206), ink(246, 55, 26), red);
    Ink col = mix(ink(13, 17, 19), pale, ch);
    float fog = sat((r - 5) / 48);
    float lit = (.43f + .57f * fog) * (.74f + .26f * vc(a - 1.1f));
    float seam = (1 - linecov(fract(v) - .5f, .46f, maxf(.015f, fwV * .5f))) * .13f;
    col = light(col, lit + seam);
    return mix(ink(5, 7, 9), col, fog);
}
/* Terrain: a true projected height field. 40 depth slices, 120 sampled columns.
 * Near surfaces occlude far surfaces; per-slice slope lighting and atmospheric fog. */

static float heightfield(float x, float z, float e)
{
    float broad = vs(x * .42f + z * .17f) + .67f * vc(x * .83f - z * .28f) + .36f * vs(x * 1.9f + z * .49f) +
                  .15f * vc(x * 3.1f - z * .8f);
    float ridge = 2.2f * vf(broad) + .24f * vs(x * 6.4f + z * 2.1f);
    return .3f + ridge * (.65f + .45f * e);
}
static void terrainprep(float t, float e)
{
    for (int j = 0; j < TD; j++) {
        float z = .48f + j * .115f + j * j * .0028f;
        for (int x = 0; x < TX; x++) {
            float u = (x * 2 - 120) * z / 96.f;
            float h = heightfield(u, z + t * .42f, e);
            float sy = 91 + (118 - 25 * h) / z;
            heights[j][x] = (uint8_t)bound((int)(sy + .5f), 42, 239);
        }
    }
}
static Ink terrain(int x, int y, float t, float e)
{
    float X = x - 120.f, Y = y - 77.f;
    float sx = x - 156.f, sy = y - 65.f;
    float rr = rootf(sx * sx + sy * sy);
    Ink sky = mix(ink(4, 9, 20), ink(30, 18, 38), sat(y / 130.f));
    if (y < 120) {
        float star = randf(x, y);
        if (star > .996f) sky = mix(sky, ink(210, 205, 177), .7f);
        float glow = sat(1 - rr / 66);
        sky = mix(sky, ink(78, 28, 44), glow * glow * .55f);
        float a = sat(46.4f - rr);
        Ink sun = mix(ink(255, 215, 100), ink(239, 58, 39), sat((y - 28) / 87.f));
        if (y > 64 && ((y - 64) % 7) < (y - 64) / 19) a *= .05f;
        sky = mix(sky, sun, a);
    }
    float ridge = 102 - 27 * vf(vs(x * .019f + t * .05f) + .53f * vc(x * .052f - .4f)) - 5 * vs(x * .11f);
    if (y > ridge) sky = mix(sky, ink(14, 32, 41), sat(y - ridge + .5f));
    int i = x >> 1;
    float u = (x & 1) * .5f;
    for (int j = 0; j < TD; j++) {
        float h = mixf(heights[j][i], heights[j][i + 1], u);
        if (y + .5f >= h) {
            float near = 1 - j / (float)TD;
            float slope = (float)heights[j][i + 1] - heights[j][i];
            float dz = j + 1 < TD ? (float)heights[j + 1][i] - heights[j][i] : 0;
            float l = sat(.49f - slope * .085f + dz * .045f);
            Ink far = ink(22, 52, 61), dark = ink(3, 19, 21), bright = ink(57, 182, 133);
            Ink ground = mix(far, mix(dark, bright, l * .7f), near);
            float edge = sat(1.35f - (y + .5f - h));
            float grid = (x % ((j < 10) ? 6 : 4) == 0) ? .09f * edge : 0;
            float grain = bayer(x, y);
            float tex = randf(x / 2 + (int)(t * 3), y / 2 + j * 13);
            if (grain < l * .48f) ground = mix(ground, bright, (.07f + .21f * tex) * near);
            ground = mix(ground, mix(ink(45, 99, 102), ink(100, 224, 153), near), edge * (.5f + .45f * near) + grid);
            return mix(sky, ground, sat(y + .5f - h + .5f));
        }
    }
    return sky;
}
/* Structure: perspective-projected solid frame sculptures; face painter order,
 * Lambert-like face shading, analytic scanline polygon edges. */
typedef struct {
    float x, y, z;
} V3;
static int nq;
static V3 rot(V3 a, float x, float y, float z)
{
    float c = vc(x), s = vs(x), q = a.y * c - a.z * s;
    a.z = a.y * s + a.z * c;
    a.y = q;
    c = vc(y);
    s = vs(y);
    q = a.x * c + a.z * s;
    a.z = -a.x * s + a.z * c;
    a.x = q;
    c = vc(z);
    s = vs(z);
    q = a.x * c - a.y * s;
    a.y = a.x * s + a.y * c;
    a.x = q;
    return a;
}
static V3 cross(V3 a, V3 b)
{
    return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static V3 sub(V3 a, V3 b)
{
    return (V3){a.x - b.x, a.y - b.y, a.z - b.z};
}
static void quadadd(Quad q)
{
    if (nq >= 336) return;
    int n = nq++;
    while (n > 0 && quads[n - 1].z < q.z) {
        quads[n] = quads[n - 1];
        n--;
    }
    quads[n] = q;
}
static void box3(float x, float y, float z, float sx, float sy, float sz, float ax, float ay, float az, float t,
                 Ink c)
{
    V3 p[8];
    for (int i = 0; i < 8; i++) {
        V3 a = {x + ((i & 1) ? sx : -sx), y + ((i & 2) ? sy : -sy), z + ((i & 4) ? sz : -sz)};
        p[i] = rot(rot(a, ax, ay, az), .42f + .18f * vs(t * .25f), .58f + t * .16f, -.21f);
    }
    static const uint8_t faces[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 4, 6, 2},
                                        {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}};
    for (int j = 0; j < 6; j++) {
        V3 a = p[faces[j][0]], b = p[faces[j][1]], d = p[faces[j][2]];
        V3 n = cross(sub(b, a), sub(d, a));
        float len = rootf(n.x * n.x + n.y * n.y + n.z * n.z);
        if (len < .01f) continue;
        n.x /= len;
        n.y /= len;
        n.z /= len;
        if (n.x * a.x + n.y * a.y + n.z * (a.z + 340) > 0) continue;
        Quad q = {0};
        float l = sat(-.52f * n.x - .68f * n.y - .52f * n.z);
        q.c = light(c, .25f + .75f * l);
        q.outline = 1;
        for (int k = 0; k < 4; k++) {
            V3 v = p[faces[j][k]];
            float scale = 295 / (340 + v.z);
            q.x[k] = 120 + scale * v.x;
            q.y[k] = 120 + scale * v.y;
            q.z += v.z * .25f;
        }
        quadadd(q);
    }
}
static void frame3(float r, float w, float ax, float ay, float az, float t, Ink c)
{
    box3(0, -r + w / 2, 0, r, w / 2, w / 2, ax, ay, az, t, c);
    box3(0, r - w / 2, 0, r, w / 2, w / 2, ax, ay, az, t, c);
    box3(-r + w / 2, 0, 0, w / 2, r - w, w / 2, ax, ay, az, t, c);
    box3(r - w / 2, 0, 0, w / 2, r - w, w / 2, ax, ay, az, t, c);
}
/* STRUCTURE: impossible figures built of blocks (a Penrose triangle, a stepped one, a star, a loop, a spiral):
 * each a path of cubes whose two ends meet only seen down the cube's diagonal, from where the picture looks. While the
 * voices are together the view sits there and the figure closes, impossibly; as they drift apart the view swings off,
 * showing it never closed, and the blocks loosen and part. At a drift (the tension rising, or a chord change after a
 * long hold) it rebuilds: the blocks fly, one after another along the path, into the chord's next figure. A note pops
 * a block out, the pop running along the path; behind it, stars stream past as fast as the music moves. */
static V3 unit3(V3 p)
{
    float d = rootf(p.x * p.x + p.y * p.y + p.z * p.z);
    if (d < .0001f) return (V3){1, 0, 0};
    return (V3){p.x / d, p.y / d, p.z / d};
}
static float music_chord(void);
static float music_cohere(void);
static Ink fract_palette(float u, int julia);
#define ST_KEEP __attribute__((noinline)) /* (its own function: the device's jumps reach only so far) */
#define ST_B 24 /* blocks */
#define ST_STARS 72
#define ST_FIGS 5
/* the figures: legs of unit steps (axis 1 x, 2 y, 3 z; negative the other way, and a length), summing to (t, t, t):
 * the last block's next place is the first's, seen down the diagonal */
static const int8_t ST_LEGS[ST_FIGS][8][2] = {
    {{1, 7}, {2, 7}, {3, 7}},                                 /* the Penrose triangle */
    {{1, 5}, {-3, 2}, {2, 5}, {-1, 2}, {3, 5}, {-2, 2}},      /* an impossible star (six legs) */
    {{1, 3}, {2, 3}, {1, 3}, {2, 3}, {3, 6}},                 /* a stepped Penrose triangle */
    {{1, 6}, {3, 1}, {2, 6}, {3, 1}, {-1, 2}, {3, 1}, {-2, 2}, {3, 1}}, /* a loop climbing for ever */
    {{1, 6}, {2, 6}, {3, 3}, {-1, 3}, {-2, 3}}};              /* a spiral */
static struct {
    float last, spin, drift, tilt, phi, glowc, scale, sinceb, prevten;
    int init, fig, seen, n, chord;
    uint32_t lastms; /* (real time: the rebuilds' pace and flight) */
    float drawdt;    /* (this picture's step, for the drawing) */
    float march;     /* how far the blocks have marched along the path, in blocks */
    int builds;      /* rebuilds so far: which figure next */
    float cx[ST_B], cy[ST_B], cz[ST_B]; /* the figure's cells, in path order */
    float px[ST_B], py[ST_B], pz[ST_B];  /* the blocks now */
    float fx[ST_B], fy[ST_B], fz[ST_B];  /* where they flew from */
    float tx[ST_B], ty[ST_B], tz[ST_B];  /* where they go */
    float sz[ST_B], szt[ST_B], prog[ST_B], ax[ST_B], ay[ST_B], az[ST_B];
    float wk[4], wa[4], wd[4];            /* the pops: where along the path, how strong, which way */
    float sx[ST_STARS], sy[ST_STARS], sd[ST_STARS];
} stc;
static int st_cells(int f, float *x, float *y, float *z) /* a figure's blocks, centred; how many */
{
    int n = 0, cx = 0, cy = 0, cz = 0;
    for (int l = 0; l < 8 && ST_LEGS[f][l][1]; l++) {
        int a = ST_LEGS[f][l][0], d = a < 0 ? -1 : 1;
        a = a < 0 ? -a : a;
        for (int k = 0; k < ST_LEGS[f][l][1] && n < ST_B; k++) {
            x[n] = (float)cx, y[n] = (float)cy, z[n] = (float)cz, n++;
            cx += a == 1 ? d : 0, cy += a == 2 ? d : 0, cz += a == 3 ? d : 0;
        }
    }
    float mx = 0, my = 0, mz = 0;
    for (int i = 0; i < n; i++) mx += x[i], my += y[i], mz += z[i];
    for (int i = 0; i < n; i++) x[i] -= mx / n, y[i] -= my / n, z[i] -= mz / n;
    return n;
}
static ST_KEEP void st_rebuild(int f) /* the blocks fly to figure f: each from where it is, one after another */
{
    float x[ST_B], y[ST_B], z[ST_B];
    int n = st_cells(f, x, y, z);
    for (int i = 0; i < ST_B; i++) {
        stc.fx[i] = stc.px[i], stc.fy[i] = stc.py[i], stc.fz[i] = stc.pz[i];
        int j = i < n ? i : n - 1; /* (a block too many folds into the last) */
        stc.cx[i] = x[j], stc.cy[i] = y[j], stc.cz[i] = z[j];
        stc.szt[i] = i < n ? 1 : 0;
        stc.prog[i] = -.06f * i; /* (the stagger: a wave along the path) */
        uint32_t h = (uint32_t)(i * 2654435761u) ^ (uint32_t)(f * 40503u + stc.seen);
        h ^= h >> 13;
        stc.ax[i] = (int)(h % 9) - 4.f, stc.ay[i] = (int)(h / 9 % 9) - 4.f, stc.az[i] = (int)(h / 81 % 9) - 4.f;
    }
    stc.fig = f;
    stc.n = n;
    stc.sinceb = 0;
}
static void st_draw(V3 f, V3 R, V3 U, float e);
static ST_KEEP void structureprep(float t, float e)
{
    nq = 0;
    float dt = t - stc.last, act = vis_activity, ten = vis_tension, coh = music_cohere();
    float rdt = (vis_ms - stc.lastms) * .001f; /* (real seconds: the music's clock runs fast or slow) */
    stc.last = t;
    stc.lastms = vis_ms;
    if (!(rdt >= 0 && rdt < .5f)) rdt = 0;
    if (!stc.init || dt < 0 || dt > 2) { /* (a new start: the chord's figure, standing) */
        stc.init = 1;
        dt = rdt = 0;
        stc.chord = bound(cfg[CHORD], 0, 6);
        stc.fig = stc.chord % ST_FIGS;
        float x[ST_B], y[ST_B], z[ST_B];
        stc.n = st_cells(stc.fig, x, y, z);
        for (int i = 0; i < ST_B; i++) {
            int j = i < stc.n ? i : stc.n - 1;
            stc.px[i] = stc.tx[i] = stc.fx[i] = stc.cx[i] = x[j];
            stc.py[i] = stc.ty[i] = stc.fy[i] = stc.cy[i] = y[j];
            stc.pz[i] = stc.tz[i] = stc.fz[i] = stc.cz[i] = z[j];
            stc.sz[i] = stc.szt[i] = i < stc.n ? 1 : 0;
            stc.prog[i] = 1;
        }
        stc.spin = stc.drift = stc.tilt = stc.phi = stc.sinceb = stc.march = 0;
        stc.builds = 0;
        stc.scale = 0; /* (set at once, below) */
        stc.prevten = ten;
        stc.seen = vis_nnote;
        for (int i = 0; i < 4; i++) stc.wa[i] = 0;
        uint32_t h = 2463534242u;
        for (int i = 0; i < ST_STARS; i++) {
            h ^= h << 13, h ^= h >> 17, h ^= h << 5;
            stc.sx[i] = (int)(h % 601) - 300.f;
            h ^= h << 13, h ^= h >> 17, h ^= h << 5;
            stc.sy[i] = (int)(h % 601) - 300.f;
            stc.sd[i] = 40 + (float)(i * 1100 / ST_STARS);
        }
    }
    /* it never stands: a rebuild every 4 .. 7 s while the music plays (sooner as it moves), every 10 s in silence,
     * and at once (4 s after the last) on a chord change or the tension rising past a third */
    stc.sinceb += rdt;
    int ch = bound(cfg[CHORD], 0, 6), go = 0;
    float every = act > .05f ? 7 - 3 * sat(act) : 10;
    if (stc.sinceb > every) go = 1;
    if (stc.sinceb > 4 && ((stc.prevten < .3f && ten >= .3f) || ch != stc.chord)) go = 1;
    stc.chord = ch;
    stc.prevten = ten;
    if (go) {
        int f = (ch + ++stc.builds) % ST_FIGS;
        st_rebuild(f == stc.fig ? (f + 1) % ST_FIGS : f);
    }
    /* the march: the blocks travel the path for ever, as the steps of an endless stair (seen down the diagonal the
     * last block's step to the first is a step like any other; off it, a leap across) */
    stc.march += rdt * (.5f + 2.5f * sat(act));
    while (stc.n > 0 && stc.march >= stc.n) stc.march -= stc.n;
    for (int i = 0; i < ST_B; i++) {
        if (i >= stc.n) {
            stc.tx[i] = stc.cx[i], stc.ty[i] = stc.cy[i], stc.tz[i] = stc.cz[i];
            continue;
        }
        float u = i + stc.march;
        while (u >= stc.n) u -= stc.n;
        int k = (int)u, k2 = (k + 1) % stc.n;
        float fr = u - k;
        if (k >= stc.n) k = stc.n - 1;
        stc.tx[i] = stc.cx[k] + (stc.cx[k2] - stc.cx[k]) * fr;
        stc.ty[i] = stc.cy[k] + (stc.cy[k2] - stc.cy[k]) * fr;
        stc.tz[i] = stc.cz[k] + (stc.cz[k2] - stc.cz[k]) * fr;
    }
    int flying = 0;
    for (int i = 0; i < ST_B; i++) {
        stc.prog[i] = minf(1, stc.prog[i] + rdt / 2.2f);
        float s = sat(stc.prog[i]), m = s * s * (3 - 2 * s), arc = vs(3.1415927f * s);
        flying += s < 1;
        stc.px[i] = stc.fx[i] + (stc.tx[i] - stc.fx[i]) * m + stc.ax[i] * arc;
        stc.py[i] = stc.fy[i] + (stc.ty[i] - stc.fy[i]) * m + stc.ay[i] * arc;
        stc.pz[i] = stc.fz[i] + (stc.tz[i] - stc.fz[i]) * m + stc.az[i] * arc;
        stc.sz[i] += (stc.szt[i] - stc.sz[i]) * minf(1, rdt / .6f);
    }
    /* the notes: a pop from where the pitch class falls on the path, each way in turn */
    if (vis_nnote != stc.seen) {
        stc.seen = vis_nnote;
        int k = 0;
        for (int i = 1; i < 4; i++)
            if (stc.wa[i] < stc.wa[k]) k = i;
        stc.wk[k] = (vis_lastn % 12) * stc.n / 12.f;
        stc.wa[k] = .5f + .5f * vis_lastv;
        stc.wd[k] = (vis_nnote & 1) ? 1 : -1;
    }
    for (int i = 0; i < 4; i++) {
        stc.wk[i] += stc.wd[i] * dt * (5 + 8 * act);
        stc.wa[i] *= 1 - minf(1, dt / 1.2f);
    }
    /* the view: down the diagonal while the voices are together; off it as they drift, and while it rebuilds */
    float want = .5f * (1 - coh) + .25f * sat(ten) + (flying > ST_B / 3 ? .3f : 0);
    stc.drift += (want - stc.drift) * minf(1, dt / 1.5f);
    stc.phi += dt * (.25f + .5f * act);
    stc.spin += dt * (.06f + .25f * act);
    stc.glowc = music_chord();
    stc.drawdt = dt;
    V3 f = unit3((V3){1, 1, 1});
    V3 r0 = unit3(cross((V3){0, 0, 1}, f)), u0 = cross(f, r0); /* (the diagonal's own right and up) */
    float tl = stc.drift * .6f;
    f = unit3((V3){f.x + tl * (vc(stc.phi) * r0.x + vs(stc.phi) * u0.x), f.y + tl * (vc(stc.phi) * r0.y + vs(stc.phi) * u0.y),
                   f.z + tl * (vc(stc.phi) * r0.z + vs(stc.phi) * u0.z)});
    V3 rr = unit3(cross((V3){0, 0, 1}, f)), uu = cross(f, rr);
    float cs = vc(stc.spin * .4f), sn = vs(stc.spin * .4f); /* (turning round the line of sight: the illusion keeps) */
    V3 R = {cs * rr.x + sn * uu.x, cs * rr.y + sn * uu.y, cs * rr.z + sn * uu.z};
    V3 U = {-sn * rr.x + cs * uu.x, -sn * rr.y + cs * uu.y, -sn * rr.z + cs * uu.z};
    st_draw(f, R, U, e);
    /* the stars stream toward the eye */
    float v = 60 + 520 * act * act + 160 * vis_hit;
    for (int i = 0; i < ST_STARS; i++) {
        stc.sd[i] -= v * dt;
        if (stc.sd[i] < 20) stc.sd[i] += 1100;
    }
}
static ST_KEEP void st_draw(V3 f, V3 R, V3 U, float e) /* the blocks, as faces in depth order */
{
    float dt = stc.drawdt;
    float gap = .06f + .32f * stc.drift; /* (loosened as it drifts: the blocks part) */
    float ext = 0;
    for (int i = 0; i < stc.n; i++) {
        float X = stc.cx[i] * R.x + stc.cy[i] * R.y + stc.cz[i] * R.z, Y = stc.cx[i] * U.x + stc.cy[i] * U.y + stc.cz[i] * U.z;
        ext = maxf(ext, maxf(vf(X) + .9f, vf(Y) * 1.25f + .9f));
    }
    if (stc.scale <= 0) stc.scale = 95 / maxf(ext, 2);
    stc.scale += (95 / maxf(ext, 2) - stc.scale) * minf(1, dt / 1.5f);
    float S = stc.scale * (1 + .3f * gap);
    for (int i = 0; i < ST_B; i++) {
        if (stc.sz[i] < .03f) continue;
        float pop = 0;
        for (int k = 0; k < 4; k++) {
            float d = i - stc.wk[k];
            pop += stc.wa[k] / (1 + d * d * .6f);
        }
        pop = minf(pop, 1.2f);
        float h = .5f * stc.sz[i] * (1 - gap) * (1 + .35f * pop);
        V3 c = {stc.px[i] * (1 + gap), stc.py[i] * (1 + gap), stc.pz[i] * (1 + gap)};
        Ink base = fract_palette(.45f * i / maxf(1, stc.n) + stc.glowc, 0);
        { /* (the palette's hue, its brightness held up: no block lost in the dark) */
            int mx = base.r > base.g ? (base.r > base.b ? base.r : base.b) : (base.g > base.b ? base.g : base.b);
            if (mx < 200) base = light(base, 200.f / (mx + 8));
        }
        base = mix(base, ink(255, 240, 210), .55f * sat(pop));
        float depth = c.x * f.x + c.y * f.y + c.z * f.z; /* (far: large) */
        static const int8_t NRM[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (int fc = 0; fc < 6; fc++) {
            V3 n = {NRM[fc][0], NRM[fc][1], NRM[fc][2]};
            float facing = -(n.x * f.x + n.y * f.y + n.z * f.z);
            if (facing <= .02f) continue;
            V3 a = {n.y ? 1.f : 0, n.z ? 1.f : 0, n.x ? 1.f : 0}, b = cross(n, a); /* (the face's two edges) */
            Quad q = {0};
            float l = .45f + .55f * sat(.5f * n.z + .35f * n.x - .2f * n.y + .4f);
            q.c = light(base, (.35f + .75f * l) * (.8f + .3f * e));
            q.outline = 1;
            static const int8_t SG[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (int k = 0; k < 4; k++) {
                V3 v = {c.x + h * (n.x + SG[k][0] * a.x + SG[k][1] * b.x), c.y + h * (n.y + SG[k][0] * a.y + SG[k][1] * b.y),
                        c.z + h * (n.z + SG[k][0] * a.z + SG[k][1] * b.z)};
                q.x[k] = 120 + S * (v.x * R.x + v.y * R.y + v.z * R.z);
                q.y[k] = 110 - S * (v.x * U.x + v.y * U.y + v.z * U.z);
            }
            q.z = depth * 10 - facing;
            quadadd(q);
        }
    }
}
static ST_KEEP void structure_row(int y) /* the deep behind it: a glow in the chord's colour, the stars streaming */
{
    Ink tint = fract_palette(stc.glowc, 0);
    float dy = (y + .5f - 110) * (y + .5f - 110), flash = .55f + .35f * vis_hit + .2f * vis_chordkick;
    for (int x = 0; x < 240; x++) {
        float dx = x + .5f - 120, g = flash / (1 + (dx * dx + dy) * (1 / 2600.f));
        row[x] = pack(mix(ink(4, 6, 10), tint, .22f * g));
    }
    for (int i = 0; i < ST_STARS; i++) {
        float sc = 280 / stc.sd[i], sy = 110 + stc.sy[i] * sc;
        if (sy < y - 1.5f || sy > y + 1.5f) continue;
        float sx = 120 + stc.sx[i] * sc, near = sat(1 - stc.sd[i] / 1100);
        float len = 1 + 4 * near * sat((60 + 520 * vis_activity * vis_activity) / 300); /* (a streak, outward) */
        float a = (1 - vf(sy - y) / 1.5f) * (.25f + .75f * near);
        float dir = sx < 120 ? -1 : 1;
        for (int k = 0; k < (int)len; k++) blendpx((int)(sx + dir * k), ink(220, 230, 255), a * (1 - k / (len + 1)));
    }
}

static void polygonrow(int y, Quad *q)
{
    float xx[4], ss[4], yy = y + .5f;
    int n = 0;
    for (int j = 0; j < 4; j++) {
        int k = (j + 1) & 3;
        float a = q->y[j], b = q->y[k];
        if ((a <= yy && b > yy) || (b <= yy && a > yy)) {
            float t = (yy - a) / (b - a);
            xx[n] = mixf(q->x[j], q->x[k], t);
            ss[n] = mixf(q->shade[j], q->shade[k], t);
            n++;
        }
    }
    if (n < 2) return;
    float l = xx[0], r = xx[0], sl = ss[0], sr = ss[0];
    for (int j = 1; j < n; j++) {
        if (xx[j] < l) {
            l = xx[j];
            sl = ss[j];
        }
        if (xx[j] > r) {
            r = xx[j];
            sr = ss[j];
        }
    }
    for (int x = bound((int)flr(l), 0, 239); x <= bound((int)r, 0, 239); x++) {
        float a = sat(minf(r, x + 1) - maxf(l, x));
        Ink col = q->c;
        if (q->outline == 3) {
            float v = mixf(sl, sr, sat((x + .5f - l) / (r - l + .001f))) / 255.f;
            col = light(q->c, .35f + v * .85f);
            col = mix(col, ink(235, 249, 239), sat((v - .67f) * 2.1f) * .7f);
        }
        if (q->outline == 2) {
            float u = sat((x + .5f - l) / (r - l + .001f));
            float v = sat((y + .5f - minf(minf(q->y[0], q->y[1]), minf(q->y[2], q->y[3]))) / 100);
            col = light(col, .78f + .24f * u + .16f * v);
            if (bayer(x, y) < .25f) col = light(col, .97f);
        }
        blendpx(x, col, a);
    }
    if (q->outline == 1 || q->outline == 2) {
        blendpx((int)l, light(q->c, 1.35f), .45f);
        blendpx((int)r, light(q->c, 1.35f), .45f);
    }
}
/* Plotter: bounded, correlated perturbations of an ordered lattice. */
/* Pen plotter: nine interlocking curved string-art tiles, each built entirely
 * from straight chords. Controlled phase and palette instead of random boxes. */
static void plotprep(float t, float e, float c)
{
    nseg = 0;
    static const Ink p[9] = {{245, 78, 87},   {112, 174, 248}, {246, 205, 74},  {117, 224, 169}, {232, 234, 216},
                             {190, 120, 246}, {244, 179, 93},  {105, 202, 240}, {236, 89, 158}};
    for (int j = 0; j < 9; j++) {
        int ix = j % 3, iy = j / 3;
        float cx = 40 + ix * 80, cy = 40 + iy * 80;
        float shift = .17f * vs(t * .28f + j * .61f);
        float ang = (j % 4) * .785398f + .14f * vs(t * .19f + j * .3f);
        float r = 29 + 6 * e + (j == 4 ? 4 : 0);
        int n = 44;
        for (int k = 0; k < n; k++) {
            float u = (k + .5f) / n;
            float a = 6.2831853f * u + shift;
            float b = 6.2831853f * ((j % 3 == 0   ? 2.f
                                     : j % 3 == 1 ? 3.f
                                                  : 4.f) *
                                        u +
                                    .17f * vs(u * 6.2831853f + shift) + .16f + c * .13f);
            float x = r * vc(a), y = r * vs(a), xx = r * vc(b), yy = r * vs(b); /* mildly squared circular boundary */
            x *= 1 + .17f * vf(vc(a));
            y *= 1 + .17f * vf(vs(a));
            xx *= 1 + .17f * vf(vc(b));
            yy *= 1 + .17f * vf(vs(b));
            Ink col = mix(p[j], p[(j + 1) % 9], .12f + .22f * vs(a));
            float bright = .47f + .53f * (k % 5 == 0 ? 1 : .7f);
            seg(cx + x * vc(ang) - y * vs(ang), cy + x * vs(ang) + y * vc(ang), cx + xx * vc(ang) - yy * vs(ang),
                cy + xx * vs(ang) + yy * vc(ang), light(col, bright), k % 7 == 0 ? .75f : .49f);
        }
    }
}

/* Matter: domain-warped continuous periodic field, contour ridges and
 * ordered stipple. This is a material shader, not a reaction-diffusion solver. */
static Ink matter(int x, int y, float t, float e, float c)
{
    float X = (x - 120) * (.045f + .014f * c), Y = (y - 120) * (.045f + .014f * c);
    float u = X + .83f * vs(Y * 1.35f + t * .27f) + .34f * vc(X * 2.2f - Y);
    float v = Y + .77f * vc(X * 1.42f - t * .22f) + .25f * vs(Y * 2.1f + X);
    float f = vs(2.6f * u) + vc(2.4f * v) + .62f * vs(1.9f * (u + v)) + .24f * vc(4.8f * (u - v));
    float d = vf(f);
    float grain = bayer(x, y);
    float a = sat((.50f - d) * 2.5f);
    float core = sat((.13f - d) * 9);
    float shadow = sat((.85f - d) * 1.3f);
    Ink base = ink(7, 11, 12), mid = ink(89, 112, 111), white = ink(228, 225, 199);
    Ink col = mix(base, mid, shadow * .5f);
    if (grain < a * .82f) col = mix(col, white, .78f);
    col = mix(col, white, core * .95f);
    if (f > 1.75f && grain < .12f + e * .18f) col = mix(col, ink(239, 73, 40), .84f);
    return col;
}
/* Signal: a score-like matrix. Smooth continuous phase for scroll, grouped
 * data columns, microtextural ticks, stable panel hierarchy. */
static Ink signal(int x, int y, float t, float e, float c, int step)
{
    (void)t;
    (void)e;
    (void)c;
    Ink black = ink(7, 11, 13), grid = ink(23, 34, 37), paper = ink(220, 228, 214), red = ink(252, 88, 62);
    static const Ink colors[4] = {{223, 229, 211}, {246, 193, 99}, {106, 215, 181}, {157, 166, 235}};
    if (y < 16 || y >= 212) return black;
    if (x >= 5 && x < 9) {
        int l = (y - 16) / 49;
        return ((y - 16) % 49 >= 5 && (y - 16) % 49 < 45) ? light(colors[l], (cfg[MASK] & (1 << l)) ? .85f : .2f)
                                                          : black;
    }
    if (x < 12 || x >= 228) return black;
    int lane = (y - 16) / 49, yy = (y - 16) % 49, l = bound(lane, 0, 3);
    int slot = (x - 12) * 16 / 216;
    int left = 12 + (slot * 216 + 15) / 16, right = 12 + ((slot + 1) * 216 + 15) / 16;
    int s0 = step < 0 ? 0 : (step / 16) * 16;
    int len = bound(lp[l][LENGTH], 1, 32), j = (s0 + slot + lp[l][ROTATE]) % len,
        hits = bound(lp[l][HITS] + (cfg[ACT] - 50) / 14, 0, len);
    int gate = arranged_gate(l, j, hits, len, s0 + slot);
    if (lp[l][MODE] != 1) gate = 0;
    int enabled = cfg[MASK] & (1 << l);
    Ink col = enabled ? colors[l] : ink(75, 84, 86);
    Ink a = black;
    if (yy == 0 || yy == 48) a = grid;
    if (x == left && slot % 4 == 0) a = grid;
    if (yy == 44) {
        a = enabled ? light(col, .32f) : grid;
    }
    if (x >= left + 1 && x < right - 1 && gate) {
        int pitch = bound(seq[l][j], 0, 6);
        int py = 35 - pitch * 4;
        if (yy >= py && yy < py + 4) a = col;
        if (yy >= 45 && yy <= 47) a = light(col, .7f);
    }
    if (slot == (step < 0 ? 0 : step % 16) && step >= 0) {
        if (x == left) a = red;
        if (gate && yy >= 35 - bound(seq[l][j], 0, 6) * 4 && yy < 39 - bound(seq[l][j], 0, 6) * 4) a = paper;
    }
    return a;
}

/* Plasma: smoothly warped scalar potential, perceptually ordered palette and
 * contour lines, instead of unrelated RGB sine channels. */
static Ink palette(float v)
{
    static Ink p[7] ENS_DATA = {{8, 12, 31},    {33, 26, 92},    {73, 42, 158}, {32, 131, 179},
                             {45, 215, 171}, {225, 225, 105}, {254, 113, 68}};
    float x = sat(v) * 5.999f;
    int i = (int)x;
    return mix(p[i], p[i + 1], x - i);
}
static Ink plasma(float x, float y, float t, float e, float c)
{
    float X = (x - 120) * .021f, Y = (y - 120) * .021f;
    float u = X + .75f * vs(1.7f * Y + t * .32f), v = Y + .8f * vc(1.9f * X - t * .25f);
    float f = vs(2.9f * u + 1.4f * v) + vc(2.3f * v - 1.1f * u) + .7f * vs(rootf(u * u + v * v) * 4.1f - t * .54f) +
              .35f * vc(5.2f * u + 3.1f * v);
    float q = .5f + f * (.12f + .06f * e);
    Ink a = palette(q);
    float l = linecov(fract(q * (10 + 5 * c)) - .5f, .035f, .055f);
    a = mix(a, light(a, 1.4f), l * .8f);
    float edge = linecov(fract(q * (10 + 5 * c)) - .62f, .025f, .045f);
    return light(a, 1 - edge * .36f);
}
/* Recursive architectural corridor: stable projected ring corners, consistent
 * perspective ratios, lit quadrilateral surfaces. */
static void recursionprep(float t, float e, float c)
{
    nq = 0;
    float x[19][4], y[19][4];
    for (int j = 0; j < 19; j++) {
        float scale = 1;
        for (int i = 0; i < j; i++) scale *= .81f;
        float size = 172 * scale;
        float a = (.10f + .13f * c) * j + .13f * vs(t * .28f + j * .21f);
        float cx = 120 + 30 * vs(j * .26f + t * .23f) * (1 - scale),
              cy = 120 + 22 * vc(j * .33f + t * .21f) * (1 - scale);
        for (int k = 0; k < 4; k++) {
            float q = a + (k + .5f) * 1.5707963f;
            x[j][k] = cx + size * 1.4142f * vc(q);
            y[j][k] = cy + size * 1.4142f * vs(q);
        }
    }
    for (int j = 0; j < 18; j++) {
        float fade = .35f + .65f * (18 - j) / 18.f;
        for (int k = 0; k < 4; k++) {
            int b = (k + 1) % 4;
            Quad q = {{x[j][k], x[j][b], x[j + 1][b], x[j + 1][k]},
                      {y[j][k], y[j][b], y[j + 1][b], y[j + 1][k]},
                      (float)j,
                      {0, 0, 0},
                      2};
            static const Ink p[4] = {{224, 241, 222}, {43, 159, 165}, {226, 95, 61}, {52, 61, 112}};
            Ink a = p[k], bb = p[(k + 1) % 4];
            float phase = .5f + .5f * vs(j * .65f + t * .08f);
            Ink col = mix(a, bb, .18f + .32f * phase);
            float band = j % 3 == 1 ? .48f : 1.f;
            q.c = light(col, fade * band * (.82f + .18f * e));
            quadadd(q);
        }
    }
}
/* FRACTAL WORLDS: quadratic escape-time, affine IFS and recursive branching.
 * No full framebuffer, libm, dynamic allocation or new static scratch memory. */
static float fract_log2(float x)
{
    union {
        float f;
        uint32_t i;
    } u = {maxf(x, .000001f)};
    int e = (int)((u.i >> 23) & 255) - 127;
    u.i = (u.i & 0x7fffffu) | 0x3f800000u;
    float z = u.f - 1;
    return e + z * (1.3465558f - .3465558f * z);
}
/* THE CAMERA: every fractal world dives into its own detail and comes back out. A journey: from the whole set, ~3000x
 * down into the busiest part of the picture (each frame measures the detail of a 15 x 15 grid of cells and steers
 * towards the busiest one near the centre, so it never lands on a flat area), a hold, then back out to the whole.
 * Bass hits punch the zoom; the journey runs on the music's clock. Float precision bounds the depth. */
typedef struct {
    float hx, hy, hs, decades, rot; /* home centre and half-width (world units), the deepest dive, rotation speed */
    int mode; /* 4 endless (a self-similar point; see cam_endless); 0 straight in at the centre; 1 probe: dive to where the fractal itself escapes slowest (its edge); 2 steer by the picture's
               * detail; 3 the known places of a list */
} CamHome;
static const CamHome cam_home[32] = {
    [12] = {-.5f, -.45f, 1.6f, 2.0f, 0, 3},    [13] = {0, 0, .15f, 1, .03f, 4},
    [14] = {0, 0, 1.25f, 3.0f, .04f, 1},       [15] = {3.47f, 3.05f, .5f, 1.0f, 0, 2},
    [16] = {-.25f, 0, 1.9f, 2.6f, .03f, 3},    [17] = {0, 0, .55f, .9f, .02f, 2},
    [18] = {0, 0, 2.7f, .6f, 0, 0},            [19] = {0, 0, .01f, 1, .05f, 4}};
/* the burning ship is noise almost everywhere deep down, the tricorn smooth bands: their known places are not (the
 * ship's armada and mini ships along the antenna; the tricorn's spiked filaments), found offline in float32 */
static const float ship_spots[5][2] = {
    {-1.7616f, -.0285f}, {-1.748125f, -.000625f}, {-1.617292f, -.002708f}, {-1.749375f, -.002292f},
    {-1.555625f, -.006458f}};
static const float tricorn_spots[5][2] = {
    {.745521f, 1.284479f}, {-1.079271f, .136562f}, {.650521f, 1.181562f}, {.674271f, -1.019271f},
    {.694063f, -.876771f}};
static struct {
    int world, journey, iter;
    float t, last, u, depth, x, y, s, rot, cr, sr, peakx, peaky, punch, tx, ty, gx, gy, refined, chord, spin;
    /* the endless worlds (the navigator): the point looked at (qx, qy), the set's constant (ca, cb), the colours'
     * offset (the level, as a float), the scale, the turn and the level of the moves, the way, how far it goes */
    float qx, qy, ox, oy, coff, speed, sway, ca, cb, cchord;
    float ns, nrot, hx, hy, go, lv[4], bx, by, br, svx, svy; /* (sv: the move onto the edge, eased) */
    int lev, ninit, arm, zworld, scene, bulbdeg, relays;
    /* the journeys never stop at a depth: at the floor (or a flat place) a new dive fades in over the old, both still
     * zooming; out past the whole set, a deep view the same way. The old view while it fades: centre, half-width, turn,
     * iterations; rf its share of the pixels (1 .. 0); deepx, deepy where the last deep dive was (the way back in) */
    float rf, rx, ry, rs, rcr, rsr, deepx, deepy, rspan; /* rspan: the new dive's length, decades (its fade: within half) */
    int riter, niter;
    float dz;
    float jang; /* the dives' turn per journey, eased */
    float kch, sbx, sby; /* KALEIDO's chord, eased; the dives' steering, eased */
    float tdir; /* the dives' way (PHOENIX .. KALEIDO): the tension's, eased */
    float vox, voy; /* the view slid toward the detail (screen half-widths), the point it follows kept */
    /* the instant links: scale (the pump, the punch) and angle (the voices' bend, the notes' nudges, chord turns) */
    float mscale, mangle, nudge, turn, turnto, prevcohere, cohv;
    int lastchord;
    float sum[225], prevrow[240], prevl;
    int count[225], target;
} cam = {.world = -1, .target = -1, .zworld = -1};
static float cam_exp2(float x) /* 2^x, x in [-24, 0] */
{
    float f = 1;
    for (int i = 0; i < 24 && x < -1; i++) {
        f *= .5f;
        x += 1;
    }
    return f * hall_exp2(clampf(x, -1, 0));
}
static float cam_ease(float x)
{
    x = clampf(x, 0, 1);
    return .5f * x + .5f * x * x * (3 - 2 * x);
}
static float music_chord(void);
static float music_cohere(void);
static float julia_dev;
static float cam_calm(void);
/* the parameters the worlds' sets are drawn with now; shared by the worlds and by the camera's probe */
static void julia_c(float t, float e, float c, float *a, float *b) /* the endless camera's, set each frame */
{
    (void)t;
    (void)e;
    (void)c;
    *a = cam.ca;
    *b = cam.cb;
}
static void chord_c(float t, float *a, float *b)
{
    (void)t;
    *a = cam.ca;
    *b = cam.cb;
}
static void phoenix_p(float t, float *ca, float *p)
{
    float calm = cam_calm(), k = music_cohere();
    *ca = .5667f + .02f * calm * vs(t * .09f);
    *p = -.5f + .07f * calm * (1 - k) * vc(t * .13f);
}
static float newton_relax(float t)
{
    (void)t;
    return cam.ca;
}
/* how long a point of the world takes to escape (to converge, for Newton): limit if it never does */
static int cam_probe(int world, float X, float Y, float t, int limit)
{
    float zx = 0, zy = 0, a = X, b = Y, px = 0, py = 0, p = 0;
    if (world == 8) {
        zx = X;
        zy = Y;
        julia_c(t, .5f, .5f, &a, &b);
    } else if (world == 19) {
        zx = X;
        zy = Y;
        chord_c(t, &a, &b);
    } else if (world == 14) {
        zx = Y;
        zy = X;
        phoenix_p(t, &a, &p);
        b = 0;
    } else if (world == 13) {
        float relax = newton_relax(t);
        zx = X;
        zy = Y;
        for (int n = 0; n < limit; n++) {
            float x2 = zx * zx - zy * zy, y2 = 2 * zx * zy, x3 = x2 * zx - y2 * zy, y3 = x2 * zy + y2 * zx;
            float nx = x3 - 1, ny = y3, dx = 3 * x2, dy = 3 * y2, dd = dx * dx + dy * dy + 1e-9f;
            if (nx * nx + ny * ny < 1e-5f) return n;
            if (zx * zx + zy * zy > 1e8f) {
                zx *= .6667f;
                zy *= .6667f;
                continue;
            }
            zx -= relax * (nx * dx + ny * dy) / dd;
            zy -= relax * (ny * dx - nx * dy) / dd;
        }
        return limit;
    }
    for (int n = 0; n < limit; n++) {
        float nx, ny;
        if (world == 16) {
            nx = zx * zx - zy * zy + a;
            ny = -2 * zx * zy + b;
        } else if (world == 14) {
            nx = zx * zx - zy * zy + a + p * px;
            ny = 2 * zx * zy + p * py;
            px = zx;
            py = zy;
        } else {
            nx = zx * zx - zy * zy + a;
            ny = 2 * zx * zy + b;
        }
        zx = nx;
        zy = ny;
        if (zx * zx + zy * zy > 16) return n;
    }
    return limit;
}
static uint32_t cam_rand(uint32_t *h)
{
    *h ^= *h << 13;
    *h ^= *h >> 17;
    *h ^= *h << 5;
    return *h;
}
/* a target near the set's edge: of n points in a square of half-width r around (x, y), the one that escapes last
 * (and does escape) */
static void cam_seek(int world, float x, float y, float r, int n, int limit)
{
    uint32_t h = (uint32_t)cam.journey * 2654435761u + (uint32_t)(cam.refined * 977) + 1u;
    int best = -1;
    for (int i = 0; i < n; i++) {
        float X = x + r * ((cam_rand(&h) & 65535) / 32768.f - 1);
        float Y = y + r * .75f * ((cam_rand(&h) & 65535) / 32768.f - 1);
        int k = cam_probe(world, X, Y, cam.t, limit);
        if (k < limit && k > best) {
            best = k;
            cam.gx = X;
            cam.gy = Y;
        }
    }
}
/* ---- THE NAVIGATOR: the endless worlds (Julia sets, Newton's basins) ----
 * A Julia set is completely invariant: its map f takes it onto itself, conformally. So the view at a point z0 of
 * it, scale s, angle r, is (near enough: to a pixel at these scales) the view at f(z0), scale s |f'(z0)|, angle
 * r + arg f'(z0), every escape count one lower. The camera zooms freely, and when it is too close for float
 * precision it moves itself on by a map (too far out: back, through a preimage the music picks), the colours
 * shifted by the counts: it never ends, and the point it looks at goes anywhere on the set. The notes steer it:
 * their step zooms (up: in, down: out), their place on the keys points the way (low: left, high: right; up the
 * screen as the tune rises, down as it falls). The point is held on the set's edge, and drawn to where the picture
 * is busiest; it zooms in only while it is on the edge.
 * The branches move by themselves: at the step where the view's orbit has grown to the whole set's size, each
 * part of it is pushed by the voices whose region of the plane it passes through (four regions, two voices each,
 * and the notes played: each its pitch's region, up or down with its step): the branches that go there bend with
 * them, the others keep still. */
#define NAV_LO 1.2e-3f /* the scale band the moves keep the view in */
#define NAV_HI 8e-3f
#define NAV_MIN 2.5e-4f /* float precision: no closer */
#define NAV_MAX .5f
/* the scenes' Julia sets (world 9): connected, fine branches crowding the edge, a little inside */
static const float nav_gallery[8][2] = {{-.4f, .6f},     {-.7269f, .1889f},     {-.70176f, -.3842f}, {.355f, .355f},
                                        {-.54f, .54f},   {-.835f, -.2321f}, {-.4f, -.59f},      {-.75f, .11f}};
static float nav_c[2];     /* the set's constant (Newton: its relaxation, in [0]) */
static float nav_a[3];     /* Julia: its attracting fixed point (x, y), and 1 if there is one */
static float nav_w[4][4];  /* the bend: each region's centre (x, y) and push (x, y) */
static int nav_wj = -99;   /* the step it bends at, and its share of the next step */
static float nav_wf;
static void nav_bend(float *x, float *y, float w)
{
    float px = 0, py = 0;
    for (int k = 0; k < 4; k++) {
        float dx = *x - nav_w[k][0], dy = *y - nav_w[k][1], b = 1 / (1 + 8 * (dx * dx + dy * dy));
        px += b * nav_w[k][2];
        py += b * nav_w[k][3];
    }
    *x += w * px;
    *y += w * py;
}
static void nav_f(int newton, float x, float y, float *fx, float *fy, float *dx, float *dy)
{
    if (!newton) { /* z^2 + c */
        *fx = x * x - y * y + nav_c[0];
        *fy = 2 * x * y + nav_c[1];
        *dx = 2 * x;
        *dy = 2 * y;
        return;
    }
    /* z - a (z^3 - 1) / (3 z^2) = z - a (z / 3 - 1 / (3 z^2)); its derivative 1 - a (1/3 + 2 / (3 z^3)) */
    float a = nav_c[0], x2 = x * x - y * y, y2 = 2 * x * y, x3 = x2 * x - y2 * y, y3 = x2 * y + y2 * x;
    float m2 = x2 * x2 + y2 * y2 + 1e-24f, m3 = x3 * x3 + y3 * y3 + 1e-24f;
    *fx = x - a * (x / 3 - x2 / m2 / 3);
    *fy = y - a * (y / 3 + y2 / m2 / 3);
    *dx = 1 - a * (1.f / 3 + 2 * x3 / m3 / 3);
    *dy = a * 2 * y3 / m3 / 3;
}
/* the preimages of w under the map (2, or 3 for Newton), in a fixed order */
static int nav_pre(int newton, float wx, float wy, float out[3][2])
{
    if (!newton) { /* +- the root of w - c */
        float x = wx - nav_c[0], y = wy - nav_c[1], r = rootf(x * x + y * y);
        float a = rootf(maxf(0, (r + x) * .5f)), b = rootf(maxf(0, (r - x) * .5f));
        if (y < 0) b = -b;
        out[0][0] = a, out[0][1] = b, out[1][0] = -a, out[1][1] = -b;
        return 2;
    }
    /* (3 - a) z^3 - 3 w z^2 + a = 0, monic: z^3 + p z^2 + q, its three roots together (Durand-Kerner) */
    float a = nav_c[0], u = 1 / (3 - a), px = -3 * wx * u, py = -3 * wy * u, q = a * u;
    float r = 1 + rootf(rootf(px * px + py * py)) + rootf(vf(q));
    float zx[3] = {r * .4f, r * -.62f, r * .22f}, zy[3] = {r * .9f, r * .33f, r * -.97f};
    for (int it = 0; it < 40; it++)
        for (int i = 0; i < 3; i++) {
            float x = zx[i], y = zy[i];
            /* p(z) = (z + p) z^2 + q */
            float sx = x + px, sy = y + py, x2 = x * x - y * y, y2 = 2 * x * y;
            float vx = sx * x2 - sy * y2 + q, vy = sx * y2 + sy * x2;
            float dx = 1, dy = 0; /* the product of (z - z_j) over the others */
            for (int j = 0; j < 3; j++) {
                if (j == i) continue;
                float ex = x - zx[j], ey = y - zy[j], nx = dx * ex - dy * ey;
                dy = dx * ey + dy * ex;
                dx = nx;
            }
            float dd = dx * dx + dy * dy + 1e-30f;
            zx[i] = x - (vx * dx + vy * dy) / dd;
            zy[i] = y - (vy * dx - vx * dy) / dd;
        }
    for (int i = 0; i < 3; i++) { /* ordered by angle */
        int lo = 0;
        for (int j = 0; j < 3; j++) lo += anglef(zy[j], zx[j]) < anglef(zy[i], zx[i]) || (anglef(zy[j], zx[j]) == anglef(zy[i], zx[i]) && j < i);
        out[lo][0] = zx[i];
        out[lo][1] = zy[i];
    }
    return 3;
}
/* which side of the edge a point is on: Julia, held (-1) or gone (0); Newton, its root (0 .. 2, 3 none yet) */
static int nav_class(int newton, float x, float y)
{
    for (int n = 0; n < 96; n++) {
        if (!newton) {
            float nx = x * x - y * y + nav_c[0];
            y = 2 * x * y + nav_c[1];
            x = nx;
            if (x * x + y * y > 64) return 0;
            continue;
        }
        float fx, fy, dx, dy;
        nav_f(1, x, y, &fx, &fy, &dx, &dy);
        x = fx;
        y = fy;
        if (!(vf(x) + vf(y) < 1e6f)) return 3;
        float ex = x - 1, ey = y;
        if (ex * ex + ey * ey < 1e-4f) return 0;
        ex = x + .5f, ey = y - .8660254f;
        if (ex * ex + ey * ey < 1e-4f) return 1;
        ey = y + .8660254f;
        if (ex * ex + ey * ey < 1e-4f) return 2;
    }
    return newton ? 3 : -1;
}
/* the camera's point onto the set's edge. From outside a Julia set: the distance estimate (|z| ln|z| / |z'|, the
 * orbit's own measure of how far the set is) along the escape's gradient. Elsewhere (inside it, in Newton's
 * basins): out on rings of growing radius for the nearest point on the edge's other side, and halved onto it */
static void nav_snap(int newton, float *x, float *y)
{
    if (!newton) {
        float zx = *x, zy = *y, dx = 1, dy = 0, m = zx * zx + zy * zy;
        for (int n = 0; n < 160 && m < 1e6f; n++) {
            float ndx = 2 * (zx * dx - zy * dy), ndy = 2 * (zx * dy + zy * dx);
            dx = ndx;
            dy = ndy;
            float nx = zx * zx - zy * zy + nav_c[0];
            zy = 2 * zx * zy + nav_c[1];
            zx = nx;
            m = zx * zx + zy * zy;
            if (!(dx * dx + dy * dy < 1e30f)) return;
        }
        if (m >= 1e6f) {
            float dm = dx * dx + dy * dy;
            if (!(dm > 1e-30f)) return;
            float r = rootf(m), de = .5f * r * fract_log2(r) * .6931472f / rootf(dm);
            float gx = (dx * zx + dy * zy) / (r * r), gy = (dy * zx - dx * zy) / (r * r); /* z' / z: conj, outward */
            float gl = rootf(gx * gx + gy * gy) + 1e-30f;
            *x -= de * gx / gl;
            *y += de * gy / gl;
            return;
        }
    }
    int c0 = nav_class(newton, *x, *y);
    float r = .25f * cam.s, a0 = .7f * cam.lev;
    for (int ring = 0; ring < 8; ring++, r *= 2)
        for (int i = 0; i < 8; i++) {
            float a = a0 + .7853982f * i, px = *x + r * vc(a), py = *y + r * vs(a);
            if (nav_class(newton, px, py) == c0) continue;
            float lo = 0, hi = 1; /* the edge between: halved onto */
            for (int b = 0; b < 10; b++) {
                float mid = .5f * (lo + hi);
                if (nav_class(newton, *x + (px - *x) * mid, *y + (py - *y) * mid) == c0) lo = mid;
                else hi = mid;
            }
            *x += (px - *x) * hi;
            *y += (py - *y) * hi;
            return;
        }
}
static float nav_stray(int k) /* the stray of region k's two voices from their chord tones, semitones */
{
    float s = 0, w = 0;
    for (int j = k; j < EN_N; j += 4) {
        float a = cv[j].env + .02f;
        s += a * clampf(cv[j].pitch - cv[j].target, -6, 6);
        w += a;
    }
    return s / w;
}
/* the centre of the p/q bulb on the main cardioid (where the q-cycle's multiplier is 0: f_c^q(0) = 0, Newton's
 * method in c from just outside the cardioid's edge at angle p/q), and its radius, roughly */
static void nav_bulb(int deg, float *cx, float *cy, float *rad)
{
    static const int P[7] = {1, 2, 1, 3, 1, 2, 1}, Q[7] = {3, 5, 4, 5, 5, 3, 6};
    int p = P[deg], q = Q[deg];
    float th = 6.2831853f * p / q, lx = vc(th), ly = vs(th);
    float bx = .5f * lx - .25f * (lx * lx - ly * ly), by = .5f * ly - .5f * lx * ly; /* lambda/2 - lambda^2/4 */
    float nx = .5f * (lx - (lx * lx - ly * ly)), ny = .5f * (ly - 2 * lx * ly); /* lambda (1 - lambda) / 2 */
    float nl = rootf(nx * nx + ny * ny) + 1e-9f, r = vs(3.1415927f * p / q) / (q * q);
    float x = bx + r * nx / nl, y = by + r * ny / nl;
    for (int it = 0; it < 40; it++) {
        float zx = 0, zy = 0, dx = 0, dy = 0; /* z, dz/dc */
        for (int i = 0; i < q; i++) {
            float ndx = 2 * (zx * dx - zy * dy) + 1, ndy = 2 * (zx * dy + zy * dx);
            float nzx = zx * zx - zy * zy + x, nzy = 2 * zx * zy + y;
            dx = ndx, dy = ndy, zx = nzx, zy = nzy;
        }
        float dd = dx * dx + dy * dy;
        if (!(dd > 1e-20f)) break;
        x -= (zx * dx + zy * dy) / dd;
        y -= (zy * dx - zx * dy) / dd;
    }
    *cx = x;
    *cy = y;
    *rad = r;
}
static void cam_music(float dt) /* the angle drifts slowly with the voices' bend */
{
    cam.mscale = 1;
    cam.nudge += (clampf(vis_stray, -4, 4) * .2f - cam.nudge) * minf(1, dt / 2.5f);
    cam.mangle = cam.nudge;
}
static float cam_pow2(float x) { return x <= 0 ? cam_exp2(maxf(x, -24)) : 1 / cam_exp2(maxf(-x, -24)); }
static void cam_endless(int world, float dt, float bx, float by)
{
    int newton = world == 13;
    /* how lively the set is: with the zoom's speed */
    float m = clampf(vf(vis_zoomv), 0, 1);
    cam.speed += (m - cam.speed) * minf(1, dt / .5f);
    float sp = .15f * cam.speed;
    /* the set: its constant from the voices and the chord, as before */
    float tx = 0, ty = 0;
    if (world == 8) { /* around the classic -0.79 + 0.155i, pushed by the voices' strays and the chord */
        float st = clampf(vis_stray / 3, -1, 1);
        tx = -.79f + .025f * st + .012f * vs(cam.sway);
        ty = .155f + .02f * (music_chord() - .5f) + .012f * vc(cam.sway * 1.3f);
    } else if (world == 19) { /* the chord's bulb of the Mandelbrot set: as many spiral arms as its period */
        int deg = bound(cfg[CHORD], 0, 6);
        if (deg != cam.bulbdeg) {
            cam.bulbdeg = deg;
            nav_bulb(deg, &cam.bx, &cam.by, &cam.br);
        }
        float st = clampf(vis_stray / 3, -1, 1), th = 6.2831853f * cam.sway * .3f;
        /* near the bulb's rim, inside: the set's arms branch and spiral there (deep inside, a smooth curve; outside,
         * dust); round the rim with the voices, closer to it as they scatter */
        float r = cam.br * (.85f + .1f * (1 - music_cohere())), a = th + 1.2f * st;
        tx = cam.bx + r * vc(a);
        ty = cam.by + r * vs(a);
    } else if (world == 9) { /* the scene's own set, nudged by the chord */
        const float *g = nav_gallery[cam.scene & 7];
        tx = g[0] + .012f * vc(6.2831853f * music_chord()) + .006f * vs(cam.sway);
        ty = g[1] + .012f * vs(6.2831853f * music_chord()) + .006f * vc(cam.sway * 1.3f);
    } else { /* NEWTON: relaxed as the voices scatter */
        tx = 1 + .5f * (1 - music_cohere()) * (.6f + .4f * vs(cam.sway));
    }
    cam.sway += dt * (.05f + .6f * sp);
    /* (slower the closer the view: the set moving by a little is the view moving by a lot) */
    float k = minf(1, dt * (.1f + .6f * sp) * clampf(cam.ns / .02f, .005f, 1));
    if (newton || world == 19) { /* (deep in, the smallest change of the constant leaps the fine edges: it waits
                                  * for a wide view to change) */
        float z = clampf(cam.ns / .05f, 0, 1);
        k = minf(1, dt * .3f * z * z);
    }
    if (!cam.ninit) cam.ca = tx, cam.cb = ty;
    cam.ca += (tx - cam.ca) * k;
    cam.cb += (ty - cam.cb) * k;
    nav_c[0] = cam.ca;
    nav_c[1] = newton ? 0 : cam.cb;
    if (!newton) { /* (1 - root(1 - 4c)) / 2, attracting if |2 alpha| < 1 */
        float rx = 1 - 4 * nav_c[0], ry = -4 * nav_c[1], r = rootf(rx * rx + ry * ry);
        float a = rootf(maxf(0, (r + rx) * .5f)), b = rootf(maxf(0, (r - rx) * .5f));
        if (ry < 0) b = -b;
        nav_a[0] = .5f - .5f * a;
        nav_a[1] = -.5f * b;
        nav_a[2] = nav_a[0] * nav_a[0] + nav_a[1] * nav_a[1] < .2f; /* |2 alpha| < .9: falls fast enough to draw */
    }
    /* the bend: four regions round the set, each pushed by its two voices' stray, each its own slow way round */
    for (int i = 0; i < 4; i++) {
        float st = clampf(nav_stray(i) / 2 + vis_bend[i], -1, 1); /* the voices' stray, and the notes played */
        cam.lv[i] += (st - cam.lv[i]) * minf(1, dt / 2.5f);
        float a = 1.5707963f * i + .4f, d = cam.sway * (.7f + .23f * i) + 1.9f * i, r = newton ? .75f : .8f;
        nav_w[i][0] = r * vc(a);
        nav_w[i][1] = r * vs(a);
        nav_w[i][2] = .08f * cam.lv[i] * vc(d);
        nav_w[i][3] = .08f * cam.lv[i] * vs(d);
    }
    if (!cam.ninit) { /* a point of the set to start from: the pole's (or the fixed point's) preimages, the scene's way */
        cam.ninit = 1;
        cam.lev = 0;
        cam.ns = 4e-3f;
        cam.nrot = 0;
        cam.qx = newton ? .3f : .5f;
        cam.qy = newton ? .2f : 0;
        nav_snap(newton, &cam.qx, &cam.qy);
        uint32_t hsh = (uint32_t)cam.scene * 2654435761u + (uint32_t)world * 40503u + 1u;
        for (int i = 0; i < 9; i++) {
            float pre[3][2];
            int n = nav_pre(newton, cam.qx, cam.qy, pre);
            int j = (int)(cam_rand(&hsh) % (uint32_t)n);
            cam.qx = pre[j][0];
            cam.qy = pre[j][1];
        }
        cam.lev = 2520 - 9;
        cam.svx = cam.svy = 0;
        cam.hx = 0;
        cam.hy = 1;
    }
    /* held on the edge: the point moved onto it (a third of the view a frame at most) */
    float sx = cam.qx, sy = cam.qy;
    nav_snap(newton, &sx, &sy);
    float ex = sx - cam.qx, ey = sy - cam.qy, el = rootf(ex * ex + ey * ey), kk = minf(1, dt * 5);
    /* how far off the edge: 0 on it, 1 a view away (twice the estimate: the distance estimate reads low) */
    float lost = clampf((2 * el / cam.ns - .25f) / .5f, 0, 1);
    {   /* the edge ahead (where the notes point): not rushed to, it comes; behind or beside: held to, fully, so the
         * way turns along the edge, never off it */
        float hl0 = rootf(cam.hx * cam.hx + cam.hy * cam.hy) + 1e-6f, X = cam.hx / hl0, Y = -cam.hy / hl0;
        float wx = X * cam.cr - Y * cam.sr, wy = X * cam.sr + Y * cam.cr; /* the way, on the set */
        float along = ex * wx + ey * wy, keep = .1f + .9f * (1 - cam.go);
        keep += (1 - keep) * lost;
        if (along > 0) {
            ex -= (1 - keep) * along * wx;
            ey -= (1 - keep) * along * wy;
        }
    }
    float cap = cam.ns * (.5f + 1.2f * lost) * dt; /* half-widths a second: on the edge, gently; lost, quicker */
    if (el * kk > cap) kk = cap / el;
    {   /* eased (most of a second): the nearest edge point hopping from branch to branch is a glide, not a jerk;
         * lost, at once */
        float a = minf(1, dt / .8f + .3f * lost);
        cam.svx += (ex * kk - cam.svx) * a;
        cam.svy += (ey * kk - cam.svy) * a;
    }
    cam.qx += cam.svx;
    cam.qy += cam.svy;
    el *= 1 - kk;
    /* the zoom: the notes' steps; in only as far as the point is on the edge (never into nothing) */
    float zin = cam.dz * 3.3219f; /* octaves in */
    if (zin > 0) zin *= clampf(1 - (el / cam.ns - .1f) / .3f, 0, 1);
    if (el > 1.5f * cam.ns) /* lost (the set moved away): back out until the edge is in the view again */
        zin = minf(zin, -dt * minf(2, fract_log2(el / cam.ns)));
    cam.ns = clampf(cam.ns * cam_pow2(-zin), NAV_MIN, NAV_MAX);
    for (int i = 0; i < 4 && zin > 0 && cam.ns < NAV_LO; i++) { /* too close: on by the fewest maps that widen it */
        float x = cam.qx, y = cam.qy, gx = 1, gy = 0, g = 1;
        int j = 0;
        while (j < 8) {
            float fx, fy, dx, dy;
            nav_f(newton, x, y, &fx, &fy, &dx, &dy);
            float nx = gx * dx - gy * dy;
            gy = gx * dy + gy * dx;
            gx = nx;
            x = fx;
            y = fy;
            j++;
            g = rootf(gx * gx + gy * gy);
            if (g > 1.3f || !(vf(x) + vf(y) < 3)) break;
        }
        if (!(g > 1.3f && cam.ns * g < .05f && vf(x) + vf(y) < 3)) break;
        cam.qx = x;
        cam.qy = y;
        cam.svx = cam.svy = 0;
        cam.ns *= g;
        cam.nrot += anglef(gy, gx);
        cam.lev = (cam.lev + j) % 2520;
    }
    for (int i = 0; i < 4 && zin < 0 && cam.ns > NAV_HI; i++) { /* too far: one map back, the arm the music picks */
        float pre[3][2], fx, fy, dx, dy, g = 0;
        int pl = (cam.lev + 2519) % 2520, n = nav_pre(newton, cam.qx, cam.qy, pre), j = 0;
        for (int t = 0; t < n; t++) {
            j = (cam.arm + t) % n;
            nav_f(newton, pre[j][0], pre[j][1], &fx, &fy, &dx, &dy);
            g = rootf(dx * dx + dy * dy);
            if (g > 1.3f && cam.ns / g > NAV_LO) break;
            g = 0;
        }
        if (g == 0) break;
        cam.qx = pre[j][0];
        cam.qy = pre[j][1];
        cam.svx = cam.svy = 0;
        cam.ns /= g;
        cam.nrot -= anglef(dy, dx);
        cam.lev = pl;
    }
    for (int i = 0; i < 8 && cam.nrot > 3.1415927f; i++) cam.nrot -= 6.2831853f;
    for (int i = 0; i < 8 && cam.nrot < -3.1415927f; i++) cam.nrot += 6.2831853f;
    /* the view turns with the voices' strays and with the moves */
    float st = clampf(vis_stray / 2, -1, 1);
    cam.spin += dt * .02f * (st >= 0 ? 1 : -1) * (.3f + .7f * vf(st));
    cam_music(dt);
    cam.punch += (vis_bass - cam.punch) * .5f;
    cam.s = cam.ns;
    cam.rot = cam.nrot + cam.spin + cam.mangle;
    cam.cr = vc(cam.rot);
    cam.sr = vs(cam.rot);
    /* the way: where the notes point, as fast as they come; silent, a slow drift */
    float hl = rootf(cam.hx * cam.hx + cam.hy * cam.hy) + 1e-6f;
    float tgx = vis_navp, tgy = (vis_navup >= 0 ? 1 : -1) * rootf(maxf(0, 1 - vis_navp * vis_navp));
    cam.hx += (tgx - cam.hx / hl) * minf(1, dt / .4f);
    cam.hy += (tgy - cam.hy / hl) * minf(1, dt / .4f);
    hl = rootf(cam.hx * cam.hx + cam.hy * cam.hy) + 1e-6f;
    float go = clampf(1 - (vis_zoomhold - 3) / 2.5f, 0, 1);
    cam.go += (go - cam.go) * minf(1, dt / .5f);
    float v = (.04f + .45f * cam.go) * (1 - .8f * lost); /* half-widths a second; slower off the edge */
    /* screen x right, y down; to the set by the view's turn */
    /* to the busiest part: firmly while played, gently while still; like the edge, not rushed to when ahead */
    float pull = .15f + .45f * cam.go, ux = cam.hx / hl, uy = -cam.hy / hl, along = bx * ux + by * uy;
    if (along > 0) {
        bx -= .8f * cam.go * along * ux;
        by -= .8f * cam.go * along * uy;
    }
    float X = v * ux * dt + pull * bx * dt, Y = v * uy * dt + pull * by * dt;
    cam.qx += cam.s * (X * cam.cr - Y * cam.sr);
    cam.qy += cam.s * (X * cam.sr + Y * cam.cr);
    cam.arm = (vis_navp > 0) + bound(cfg[CHORD], 0, 6);
    /* where to bend: the step at which the view, carried along the point's orbit, has grown to the whole set's
     * size (between two steps, by the log of its size: it moves smoothly as the view zooms) */
    nav_wj = -99;
    {
        float x = cam.qx, y = cam.qy, gx = 1, gy = 0, prev = fract_log2(cam.ns);
        for (int n = 0; n < 40; n++) {
            float fx, fy, dx, dy;
            nav_f(newton, x, y, &fx, &fy, &dx, &dy);
            float nx = gx * dx - gy * dy;
            gy = gx * dy + gy * dx;
            gx = nx;
            x = fx;
            y = fy;
            float g = gx * gx + gy * gy;
            if (!(g > 1e-30f && g < 1e30f) || !(vf(x) + vf(y) < 1e4f)) break;
            float l = fract_log2(cam.ns) + .5f * fract_log2(g);
            if (l >= 1) { /* between step n and n + 1 */
                nav_wf = clampf((1 - prev) / (l - prev + 1e-6f), 0, 1);
                nav_wj = n;
                break;
            }
            prev = l;
        }
    }
    cam.ox = cam.oy = 0;
    cam.coff = (float)cam.lev;
    cam.depth = 1;
    cam.iter = 0;
#ifdef CAMDEBUG
    fprintf(stderr, "NAV q %.6f %.6f s %.3e lev %d rot %.3f h %.2f %.2f go %.2f detail %.2f %.2f hold %.3f lost %.2f\n",
            cam.qx, cam.qy, cam.s, cam.lev, cam.rot, cam.hx, cam.hy, cam.go, bx, by, rootf(ex * ex + ey * ey) * kk / cam.ns,
            lost);
#endif
}
static int cam_old; /* this pixel is the fading old view's (a relay) */
static void cam_offset(int x, int y, float *wx, float *wy) /* a pixel's offset from the camera's point */
{
    float X = (x + .5f - 120) / 120 + cam.vox, Y = (y + .5f - 110) / 120 + cam.voy;
    *wx = cam.s * (X * cam.cr - Y * cam.sr);
    *wy = cam.s * (X * cam.sr + Y * cam.cr);
}

static void deep_frame(int world, float dt, float dz);
static void cam_frame(int world)
{
    const CamHome *h = &cam_home[world];
    float now = vis_clock;
    if (world != cam.world || cfg[SCENE] != cam.scene) { /* a new world, or a new scene: a new picture */
        cam.world = world;
        cam.scene = cfg[SCENE];
        cam.u = 0;
        cam.chord = cam.cchord = music_chord();
        cam.coff = cam.spin = 0;
        cam.ninit = 0;
        cam.zworld = -1; /* no zoom carried over */
        cam.go = cam.speed = cam.sway = 0;
        cam.bulbdeg = -1;
        for (int i = 0; i < 4; i++) cam.lv[i] = 0;
        cam.lastchord = -1;
        cam.prevcohere = cv_cohere;
        cam.cohv = cam.nudge = cam.turn = cam.turnto = 0;
        cam.mscale = 1;
        cam.depth = 0;
        cam.x = cam.tx = cam.gx = h->hx;
        cam.y = cam.ty = cam.gy = h->hy;
        cam.last = now;
        cam.journey++;
        cam.target = -1;
        cam.rf = 0;
        cam.deepx = h->hx;
        cam.deepy = h->hy;
        cam.vox = cam.voy = 0;
        cam.tdir = 0;
        cam.kch = music_chord();
        cam.jang = .9f * cam.journey;
        cam.sbx = cam.sby = 0;
    }
    float dt = now - cam.last;
    if (dt < 0 || dt > 2) dt = 0;
    cam.last = now;
    cam.t = now;
    cam.iter = 0;
    { /* (the chord as an angle, eased over three seconds the short way round: a chord change glides) */
        float d = music_chord() - cam.kch;
        d -= (float)(int)(d + (d >= 0 ? .5f : -.5f));
        cam.kch += d * minf(1, (dt > 0 ? dt : 0) / 3);
        cam.kch -= (float)(int)cam.kch;
        if (cam.kch < 0) cam.kch += 1;
    }
    /* real time, for the instant links and the endless worlds (whose pace is the music's own) */
    static uint32_t lastms;
    uint32_t ms = vis_ms;
    float rdt = (ms - lastms) * .001f;
    lastms = ms;
    if (!(rdt >= 0 && rdt < .5f)) rdt = .05f;
    /* the zoom since the last frame, exactly, however long the frame took */
    static float lastpos;
    float dz = vis_zoompos - lastpos;
    lastpos = vis_zoompos;
    if (dz > 50) dz -= 100;
    if (dz < -50) dz += 100;
    if (world != cam.zworld) {
        cam.zworld = world;
        dz = 0;
    }
    /* the journey fractals end (whole set, float precision); the endless ones never do */
    cam.dz = dz;
    if (h->mode >= 1 && h->mode <= 3) { /* the dives go as the deep zoom does: the tension sets the way (apart: in;
                                         * settled: out; between: a slow drift in), eased over two seconds, the music's
                                         * business the speed; a melody's steps add to it */
        float ten = vis_tension, act = vis_activity;
        float want = ten > .15f ? (ten - .15f) / .85f : ten < -.15f ? (ten + .15f) / .85f : 0;
        cam.tdir += (want - cam.tdir) * minf(1, rdt / 2);
        float rate = .04f * (1 - act) + (.03f + .5f * act * act) * cam.tdir;
        dz = rate * rdt + .3f * dz;
        cam.dz = dz;
    }
    if (world == 9 || world == 20 || world == 12) { /* the deep zoom steers itself (deep.inc) */
        deep_frame(world, rdt, dz);
        return;
    }
    if (h->mode == 4) { /* where the last frame was busiest: the detail above the mean, weighted, its centre */
        float mean = 0, wsum = 0, bx = 0, by = 0;
        int nc = 0;
        for (int i = 0; i < 225; i++)
            if (cam.count[i] >= 8) mean += cam.sum[i] / cam.count[i], nc++;
        mean /= nc > 0 ? nc : 1;
        for (int i = 0; i < 225; i++) {
            if (cam.count[i] < 8) continue;
            float w = maxf(0, cam.sum[i] / cam.count[i] - mean);
            w *= w;
            bx += w * ((i % 15) * 16 + 8.5f - 120) / 120;
            by += w * ((i / 15) * 12 + 26.5f - 110) / 120;
            wsum += w;
        }
        if (wsum > 1e-6f) bx /= wsum, by /= wsum;
        else bx = by = 0;
        { /* the frame slides (over two seconds) to centre the detail; the edge point the journey follows stays */
            float k = minf(1, rdt / 2) * .7f;
            cam.vox = clampf(cam.vox + bx * k, -.6f, .6f);
            cam.voy = clampf(cam.voy + by * k, -.6f, .6f);
        }
        bx -= cam.vox, by -= cam.voy; /* (the busiest part from the point, for the journey) */
        cam_endless(world, rdt, bx, by);
        for (int i = 0; i < 225; i++) cam.sum[i] = 0, cam.count[i] = 0;
        return;
    }
    if (h->decades <= 0) {
        cam.depth = 0;
        cam.s = 1;
        cam.cr = 1;
        cam.sr = 0;
        return;
    }
    /* the picture's busiest cell of the last frame (steering mode): fine structure, the mean contrast between
     * neighbouring pixels, weighted to the centre, a little chance per journey, the last choice kept unless
     * another is clearly busier */
    float best = 0, bx = 0, by = 0, peak = 0, keep = 0, mean = 0, wsum = 0, cxd = 0, cyd = 0;
    int bi = -1, nc = 0;
    for (int i = 0; i < 225; i++)
        if (cam.count[i] >= 8) mean += cam.sum[i] / cam.count[i], nc++;
    mean /= nc > 0 ? nc : 1;
    for (int i = 0; i < 225; i++) { /* (the detail above the mean, weighted, its centre: where the frame slides) */
        if (cam.count[i] < 8) continue;
        float w = maxf(0, cam.sum[i] / cam.count[i] - mean);
        w *= w;
        cxd += w * ((i % 15) * 16 + 8.5f - 120) / 120;
        cyd += w * ((i / 15) * 12 + 26.5f - 110) / 120;
        wsum += w;
    }
    if (wsum > 1e-6f) cxd /= wsum, cyd /= wsum;
    for (int i = 0; i < 225; i++) {
        if (cam.count[i] < 8) continue;
        float detail = cam.sum[i] / cam.count[i];
        float ox = (i % 15 - 7) / 7.5f, oy = (i / 15 - 7) / 7.5f * .75f;
        uint32_t hsh = (uint32_t)(i * 2654435761u) ^ (uint32_t)(cam.journey * 40503u);
        hsh ^= hsh >> 13;
        float score = detail * (1.3f - .55f * rootf(ox * ox + oy * oy)) * (.7f + .6f * (hsh & 255) / 255.f);
        peak = maxf(peak, detail);
        if (i == cam.target) keep = score;
        if (score > best) {
            best = score;
            bi = i;
        }
    }
    if (cam.target >= 0 && keep > .55f * best) bi = cam.target;
    if (bi >= 0) {
        bx = (bi % 15 - 7) / 7.5f;
        by = (bi / 15 - 7) / 7.5f * .75f;
    }
    cam.target = bi;
    for (int i = 0; i < 225; i++) cam.sum[i] = 0, cam.count[i] = 0;

    /* the depth follows the notes: each step up zooms in, each step down out, nothing played holds; the dive's
     * target is chosen as it leaves the whole set, and is new each time it comes back to it */
    (void)dt;
    float prevd = cam.depth;
    int flat = h->mode == 2 && cam.rf <= 0 && prevd > .6f && peak < .12f; /* flat: no deeper here (a new dive
                                                                           * fading in: on, while it steers) */
    /* deep enough: float precision */
    float floor = maxf(vf(cam.tx) + vf(cam.ty), .25f) * 1.6e-4f;
    float maxd = minf(h->decades, fract_log2(h->hs / floor) * .30103f);
    float d = prevd + (flat ? minf(cam.dz, 0) : cam.dz);
    /* never a stop: in at the floor (or a flat place), a new dive from a decade down; out past the whole set, a deep
     * view. The old one fades out under it, zooming on */
    int relay = 0;
    if (h->mode != 0 && cam.rf <= 0) {
        if (cam.dz > 0 && ((prevd > .8f && d >= maxd - .02f) || flat)) relay = 1; /* (flat: from .6 down) */
        else if (cam.dz < 0 && d <= -.35f) relay = -1;
    }
    if (cam.rf > 0) { /* the old view zooms on as the new one does */
        cam.rs *= cam_pow2(-3.3219f * cam.dz);
        cam.rf -= maxf(rdt / 1.2f, vf(cam.dz) / (.45f * cam.rspan));
    }
    if (relay) {
        cam.rx = cam.x + cam.s * (cam.vox * cam.cr - cam.voy * cam.sr); /* (the old view as it was shown, slid) */
        cam.ry = cam.y + cam.s * (cam.vox * cam.sr + cam.voy * cam.cr);
        cam.vox = cam.voy = 0;
        cam.rs = cam.s;
        cam.rcr = cam.cr;
        cam.rsr = cam.sr;
        cam.riter = cam.iter;
        cam.rf = 1;
        cam.relays++;
        cam.journey++;
        if (h->mode == 1) {
            cam.chord = music_chord();
            cam_seek(world, h->hx, h->hy, h->hs * .9f, 128, 56);
        } else if (h->mode == 3) {
            const float(*spots)[2] = world == 16 ? tricorn_spots : ship_spots;
            cam.gx = spots[cam.journey % 5][0];
            cam.gy = spots[cam.journey % 5][1];
        } else {
            cam.gx = relay > 0 ? h->hx : cam.deepx;
            cam.gy = relay > 0 ? h->hy : cam.deepy;
        }
        cam.tx = cam.x = cam.gx;
        cam.ty = cam.y = cam.gy;
        maxd = minf(h->decades, fract_log2(h->hs / (maxf(vf(cam.tx) + vf(cam.ty), .25f) * 1.6e-4f)) * .30103f);
        d = relay > 0 ? minf(1, maxd * .4f) : maxd * .7f;
        cam.rspan = maxf(.2f, relay > 0 ? maxd - d : d + .35f);
        cam.refined = d;
        prevd = d;
    }
    d = clampf(d, -.7f, maxd); /* below 0: further out than the whole set, it shrinks into the dark */
    if (h->mode == 2 && d > 1.2f) cam.deepx = cam.x, cam.deepy = cam.y;
    if (prevd <= .02f && d > .02f) { /* the dive starts: where to */
        cam.journey++;
        cam.refined = 0;
        if (h->mode == 1) {
            cam.gx = h->hx;
            cam.gy = h->hy;
            cam.chord = music_chord();
            cam_seek(world, h->hx, h->hy, h->hs * .9f, 128, world == 13 ? 28 : 56);
        } else if (h->mode == 3) {
            const float(*spots)[2] = world == 16 ? tricorn_spots : ship_spots;
            cam.gx = spots[cam.journey % 5][0];
            cam.gy = spots[cam.journey % 5][1];
        }
        cam.tx = cam.gx;
        cam.ty = cam.gy;
        maxd = minf(h->decades, fract_log2(h->hs / (maxf(vf(cam.tx) + vf(cam.ty), .25f) * 1.6e-4f)) * .30103f);
        d = minf(d, maxd);
    }
    cam.u = .08f * sat(d / .3f); /* for cam_calm: the whole set (0) or a dive */
    cam.depth = d;
    cam.iter = (int)(26 * d);
    cam.niter = cam.iter; /* (the old view's pixels, while it fades: its own depth's, cam.riter) */
    if (h->rot > 0) { /* a chord turns the view: the short way round, at most a slow turn a second (at once, it lurches) */
        float d = 6.2831853f * music_chord() - cam.spin;
        d -= 6.2831853f * (float)(int)(d / 6.2831853f + (d >= 0 ? .5f : -.5f));
        cam.spin += clampf(d * minf(1, dt * .8f), -.12f * dt, .12f * dt);
        float j = .9f * cam.journey - cam.jang; /* (each journey its own angle: turned to, not jumped to) */
        cam.jang += clampf(j * minf(1, dt * .8f), -.12f * dt, .12f * dt);
    }
    cam.rot = h->rot > 0 ? .3f * h->rot * now + cam.jang + cam.spin : 0;
    cam.rot += cam.mangle;
    cam.cr = vc(cam.rot);
    cam.sr = vs(cam.rot);
    cam.punch += (vis_bass - cam.punch) * .5f;
    float zoom = cam_exp2(-3.3219f * d);
    cam_music(rdt);
    cam.s = h->hs * zoom * cam.mscale;
    if (h->mode == 1 && d > cam.refined + .45f) { /* deeper: find the edge again, closer */
        cam.refined = d;
        cam_seek(world, cam.tx, cam.ty, cam.s * .7f, 48, world == 13 ? 28 + cam.iter / 2 : 56 + cam.iter);
    }
    if (h->mode == 1 || h->mode == 3) {
        /* the target pinned where it was on the whole set's view, drifting to the centre as the view closes in */
        float k = minf(1, dt * 1.5f);
        cam.tx += (cam.gx - cam.tx) * k;
        cam.ty += (cam.gy - cam.ty) * k;
        float pull = zoom >= 1 ? 1 : zoom * rootf(zoom);
        cam.x = cam.tx + (h->hx - cam.tx) * pull;
        cam.y = cam.ty + (h->hy - cam.ty) * pull;
    } else if (d <= .02f || h->mode == 0) {
        cam.x = h->hx;
        cam.y = h->hy;
    } else if (d > prevd) { /* in: steer towards the detail, in screen terms (the way eased over a second) */
        float e = minf(1, rdt);
        cam.sbx += (bx - cam.sbx) * e;
        cam.sby += (by - cam.sby) * e;
        float k = minf(1, rdt * 1.1f) * (.25f + .75f * sat(d));
        cam.x += (cam.sbx * cam.cr - cam.sby * cam.sr) * cam.s * k;
        cam.y += (cam.sbx * cam.sr + cam.sby * cam.cr) * cam.s * k;
    } else if (d < prevd && prevd > 0) { /* out: back towards the whole set's centre as the depth falls */
        float k = 1 - d / prevd;
        cam.x += (h->hx - cam.x) * k;
        cam.y += (h->hy - cam.y) * k;
    }
    if (h->mode >= 1 && h->mode <= 3) { /* diving, the frame slides (over two seconds) to centre the detail, the
                                         * dive's own point kept; on the whole set, it comes home */
        float on = sat((d - .2f) / .5f), k = minf(1, rdt / 2);
        cam.vox += (on * clampf(cam.vox + cxd, -.6f, .6f) - cam.vox) * k;
        cam.voy += (on * clampf(cam.voy + cyd, -.6f, .6f) - cam.voy) * k;
    }
#ifdef CAMDEBUG
    fprintf(stderr, "cam t %.2f u %.3f d %.2f s %.2e x %.6f y %.6f\n", now, cam.u, d, cam.s, cam.x, cam.y);
#endif
}
static void cam_map(int x, int y, float *wx, float *wy)
{
    float X = (x + .5f - 120) / 120, Y = (y + .5f - 110) / 120;
    if (cam_old) {
        *wx = cam.rx + cam.rs * (X * cam.rcr - Y * cam.rsr);
        *wy = cam.ry + cam.rs * (X * cam.rsr + Y * cam.rcr);
        return;
    }
    X += cam.vox, Y += cam.voy;
    *wx = cam.x + cam.s * (X * cam.cr - Y * cam.sr);
    *wy = cam.y + cam.s * (X * cam.sr + Y * cam.cr);
}
static float cam_calm(void) /* 1 showing the whole set, 0 on a dive: the set itself moves with the music only then */
{
    if (cam.world < 0 || cam_home[cam.world].decades <= 0 || cam_home[cam.world].mode == 4) return 1;
    return 1 - cam_ease((cam.u - .03f) / .05f) * (1 - cam_ease((cam.u - .93f) / .05f));
}
static void cam_measure(int x, int y, Ink a)
{
    if (y < 20 || y >= 200) return;
    int i = (y - 20) / 12 * 15 + x / 16;
    float l = (a.r + 2 * a.g + a.b) * (1 / 1020.f) * 10;
    if (x > 0) {
        cam.sum[i] += vf(l - cam.prevl) + vf(l - cam.prevrow[x]);
        cam.count[i]++;
    }
    cam.prevl = l;
    cam.prevrow[x] = l;
}
static Ink fract_palette(float u, int julia)
{
    static Ink j[8] ENS_DATA = {{8, 9, 24},      {28, 25, 76},    {47, 65, 136}, {37, 151, 167},
                             {154, 223, 203}, {253, 224, 153}, {202, 82, 53}, {8, 9, 24}};
    static Ink m[8] ENS_DATA = {{10, 7, 24},    {57, 20, 77},    {131, 36, 101}, {212, 78, 62},
                             {255, 160, 63}, {255, 232, 169}, {42, 107, 125}, {10, 7, 24}};
    float q = fract(u + vis_pal) * 7;
    int k = (int)q;
    float a = q - k;
    a = a * a * (3 - 2 * a);
    const Ink *p = julia ? j : m;
    return mix(p[k], p[k + 1], a);
}
#include "deep.inc"
#include "worlds.inc"
/* the endless Julia sets, through the navigator: each count its level's constant; the colours from the count plus
 * the level, which a move leaves unchanged; inside, the orbit's closest pass (a trap) draws the shapes in the dark */
static Ink navjulia(int x, int y, float t, float e, float c, int style)
{
    float wx, wy;
    cam_offset(x, y, &wx, &wy);
    float zx = cam.qx + wx, zy = cam.qy + wy, m = zx * zx + zy * zy, trap = 10;
    int n = 0, limit = 72;
    for (; n < limit && m < 64; n++) {
        if (n == nav_wj) nav_bend(&zx, &zy, 1 - nav_wf);
        else if (n == nav_wj + 1) nav_bend(&zx, &zy, nav_wf);
        float nx = zx * zx - zy * zy + nav_c[0];
        zy = 2 * zx * zy + nav_c[1];
        zx = nx;
        m = zx * zx + zy * zy;
        trap = minf(trap, style == 2 ? vf(zx * zy) : vf(zy) + .16f * vf(zx));
        if (nav_a[2] > 0) {
            float ax = zx - nav_a[0], ay = zy - nav_a[1], am = ax * ax + ay * ay;
            if (am < 4e-4f) { /* inside, fallen to the attracting point: bands by how long it took */
                float sc = n + cam.coff;
                Ink in = fract_palette(sc * (1 / 18.f) + .5f + music_chord() + .2f * c, style != 1);
                return light(in, (.45f + .25f * vc(sc * .6981317f)) * (.55f + .45f * sat(n / 20.f)));
            }
        }
    }
    if (n == limit) { /* inside: rings round the orbit's closest pass */
        float tr = rootf(trap);
        Ink in = fract_palette(tr * 2.2f + .5f * c + .1f * style, style != 1);
        return light(in, .35f + .4f * sat((.35f - tr) * 3));
    }
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    float raw = sm, sc = sm + cam.coff; /* periods dividing 2520: a move leaves the colours as they were */
    float gain = .3f + .7f * sat(raw / 14);
    gain *= gain;
    if (style == 2)
        return light(fract_palette(sc * (1 / 18.f) + music_chord() + .2f * c, 1), (.7f + .3f * vc(sc * .6981317f) + .05f * e) * (.4f + .6f * gain));
    float u = sc * (style == 0 ? 1 / 15.f : 1 / 21.f) + .14f * c + .035f * vs(t * .09f);
    Ink col = fract_palette(u, style == 0);
    float ridge = .83f + .17f * vc(sc * 6.2831853f);
    return light(col, gain * ridge);
}
/* Two-bit native-pixel density map fits the existing scratch union. */
#define ifsmap scratch.fractal /* (CLIFFORD: scratch.clifford.shown, the same bytes) */
static int ifsget(int x, int y)
{
    if (x < 0 || x >= 240 || y < 0 || y >= 240) return 0;
    int q = y * 240 + x;
    return (ifsmap[q >> 2] >> ((q & 3) * 2)) & 3;
}
static void ifsput(int x, int y)
{
    if (x < 0 || x >= 240 || y < 0 || y >= 240) return;
    int q = y * 240 + x, s = (q & 3) * 2;
    int a = (ifsmap[q >> 2] >> s) & 3;
    if (a < 3) ifsmap[q >> 2] += (uint8_t)(1 << s);
}
/* IFS: an iterated function system that the chord blends between six classic shapes (fern, spiral, maple leaf,
 * dragon, Sierpinski, crystal), over three seconds; its maps breathe with the music (tension harder), three copies
 * turn about the middle at the music's pace, and the view refits itself to the shape as it changes */
static const float IFS_SET[6][4][7] = {
    {{0, 0, 0, .16f, 0, 0, .01f}, {.85f, .04f, -.04f, .85f, 0, 1.6f, .85f}, {.2f, -.26f, .23f, .22f, 0, 1.6f, .07f},
     {-.15f, .28f, .26f, .24f, 0, .44f, .07f}},
    {{.787879f, -.424242f, .242424f, .859848f, 1.758647f, 1.408065f, .9f},
     {-.121212f, .257576f, .151515f, .05303f, -6.721654f, 1.377236f, .05f},
     {.181818f, -.136364f, .090909f, .181818f, 6.086107f, 1.568035f, .05f}, {0, 0, 0, 0, 0, 0, 0}},
    {{.14f, .01f, 0, .51f, -.08f, -1.31f, .1f}, {.43f, .52f, -.45f, .5f, 1.49f, -.75f, .35f},
     {.45f, -.49f, .47f, .47f, -1.62f, -.74f, .35f}, {.49f, 0, 0, .51f, .02f, 1.62f, .2f}},
    {{.824074f, .281482f, -.212346f, .864198f, -1.88229f, -.110607f, .787473f},
     {.088272f, .520988f, -.463889f, -.377778f, .78536f, 8.095795f, .212527f}, {0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0}},
    {{.5f, 0, 0, .5f, 0, 0, .33f}, {.5f, 0, 0, .5f, .5f, 0, .33f}, {.5f, 0, 0, .5f, .25f, .433f, .34f},
     {0, 0, 0, 0, 0, 0, 0}},
    {{.255f, 0, 0, .255f, .3726f, .6714f, .25f}, {.255f, 0, 0, .255f, .1146f, .2232f, .25f},
     {.255f, 0, 0, .255f, .6306f, .2232f, .25f}, {.37f, -.642f, .642f, .37f, .6356f, -.0061f, .25f}}};
static struct {
    int init, from, to;
    uint32_t last;
    float blend, ph, turn, cx, cy, sc;
} ifs_st;
static void ifsprep(float t, float e, float c)
{
    (void)t;
    (void)c;
    for (int i = 0; i < 14400; i++) ifsmap[i] = 0;
    int ch = bound(cfg[CHORD], 0, 6) % 6;
    float dt = (vis_ms - ifs_st.last) * .001f;
    ifs_st.last = vis_ms;
    if (!ifs_st.init || !(dt >= 0 && dt < .5f)) dt = .05f;
    if (!ifs_st.init) ifs_st = (__typeof__(ifs_st)){1, ch, ch, vis_ms, 1, 0, 0, 0, 0, 0};
    if (ch != ifs_st.to) ifs_st.from = ifs_st.to, ifs_st.to = ch, ifs_st.blend = 0;
    ifs_st.blend = minf(1, ifs_st.blend + dt / 3);
    float act = vis_activity, ten = clampf(vis_tension * .5f + .5f, 0, 1);
    ifs_st.ph += dt * (.25f + 1.2f * act);
    ifs_st.turn += dt * (.06f + .4f * act);
    if (ifs_st.ph > 6283.185f) ifs_st.ph -= 6283.185f;
    if (ifs_st.turn > 6283.185f) ifs_st.turn -= 6283.185f;
    float b = ifs_st.blend, m[4][7], pt = 0;
    b = b * b * (3 - 2 * b);
    for (int k = 0; k < 4; k++) {
        for (int q = 0; q < 7; q++) m[k][q] = IFS_SET[ifs_st.from][k][q] + (IFS_SET[ifs_st.to][k][q] - IFS_SET[ifs_st.from][k][q]) * b;
        float w = (.04f + .1f * ten) * m[k][6] * 4; /* (each map breathes: a small turn and a sway) */
        float a = w * vs(ifs_st.ph * (.7f + .37f * k) + k), cs = vc(a), sn_ = vs(a);
        float a0 = m[k][0], a1 = m[k][1], a2 = m[k][2], a3 = m[k][3];
        m[k][0] = a0 * cs - a2 * sn_, m[k][1] = a1 * cs - a3 * sn_;
        m[k][2] = a0 * sn_ + a2 * cs, m[k][3] = a1 * sn_ + a3 * cs;
        m[k][4] += w * .6f * vc(ifs_st.ph * (.5f + .23f * k));
        pt += m[k][6];
    }
    uint32_t r = 0x9e3779b9u;
    float x = 0, y = 0, lox = 1e9f, hix = -1e9f, loy = 1e9f, hiy = -1e9f;
    int count = 12000 + (int)(e * 8000);
    float cx = ifs_st.cx, cy = ifs_st.cy, sc = ifs_st.sc > 0 ? ifs_st.sc : 1;
    float ct[3], st[3];
    for (int j = 0; j < 3; j++) ct[j] = vc(ifs_st.turn + j * 2.0943951f), st[j] = vs(ifs_st.turn + j * 2.0943951f);
    for (int i = 0; i < count; i++) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        float u = (r % 10000) * (pt / 10000);
        int k = 0;
        while (k < 3 && u >= m[k][6]) u -= m[k][6], k++;
        float xx = x, yy = y;
        x = m[k][0] * xx + m[k][1] * yy + m[k][4];
        y = m[k][2] * xx + m[k][3] * yy + m[k][5];
        if (!(x > -1e3f && x < 1e3f && y > -1e3f && y < 1e3f)) x = y = 0;
        if (i < 20) continue;
        lox = minf(lox, x), hix = maxf(hix, x), loy = minf(loy, y), hiy = maxf(hiy, y);
        float U = (x - cx) * sc + 52, V = (y - cy) * sc; /* (each copy out from the middle) */
        for (int j = 0; j < 3; j++) ifsput((int)(120 + U * ct[j] - V * st[j]), (int)(120 + U * st[j] + V * ct[j]));
    }
    /* the view follows the shape: its middle and size, eased (no jump as the chord changes it) */
    float ncx = (lox + hix) * .5f, ncy = (loy + hiy) * .5f, ext = maxf(hix - lox, hiy - loy);
    float nsc = 120 / maxf(ext, 1e-3f), k = ifs_st.sc > 0 ? minf(1, dt * 2) : 1;
    ifs_st.cx += (ncx - ifs_st.cx) * k, ifs_st.cy += (ncy - ifs_st.cy) * k, ifs_st.sc += (nsc - ifs_st.sc) * k;
    /* (centred on the shape's middle, a copy reaches from the centre: the three make a rosette) */
}
static Ink ifspixel(int x, int y, float c)
{
    int a = ifsget(x, y);
    int b = ifsget(x - 1, y) + ifsget(x + 1, y) + ifsget(x, y - 1) + ifsget(x, y + 1);
    float d = sat((a * .30f + b * .045f));
    float v = sat((rootf((x - 120.f) * (x - 120.f) + (y - 120.f) * (y - 120.f))) / 120);
    Ink col = mix(ink(61, 188, 171), ink(246, 199, 99), sat(v + c * .35f));
    col = mix(col, ink(235, 249, 218), a == 3 ? .55f : 0);
    return mix(ink(4, 9, 15), col, d);
}
/* A radial binary tree: shared branch lengths and angles, no random noise. */
static void branch(float x, float y, float a, float len, int depth, float bend, float t, int side)
{
    float x1 = x + len * vc(a), y1 = y + len * vs(a);
    Ink col = mix(ink(237, 193, 111), ink(62, 190, 196), (6 - depth) / 6.f);
    if (side & 1) col = mix(col, ink(176, 110, 225), .28f);
    seg(x, y, x1, y1, col, .38f + depth * .10f);
    if (depth <= 0) return;
    float k = .68f + .025f * vs(t * .18f + depth);
    branch(x1, y1, a - bend - .10f * vs(depth * .7f + t * .13f), len * k, depth - 1, bend, t, side);
    branch(x1, y1, a + bend + .08f * vc(depth * .9f + t * .15f), len * k, depth - 1, bend, t, side);
}
static void branchprep(float t, float e, float c)
{
    nseg = 0;
    float bend = .47f + .25f * c;
    for (int j = 0; j < 4; j++) {
        float a = j * 1.5707963f + t * .035f;
        branch(120 + 3 * vc(a), 120 + 3 * vs(a), a, 30 + 4 * e, 6, bend, t, j);
    }
}


/* MORE FRACTALS, each tied to the music: the ensemble's coherence (cv_cohere: 0 scattered, 1 on the chord), the
 * chord and the key. Escape-time loops are bounded; every float that indexes anything is masked or clamped. */
static float music_cohere(void)
{
    return clampf(cv_cohere, 0, 1);
}
static float music_chord(void) /* the chord as an angle, 0 .. 1 */
{
    return (bound(cfg[CHORD], 0, 6) + bound(cfg[ROOT], 0, 11) * .37f) / 7.f;
}
static Ink fire(float u)
{
    static Ink f[8] ENS_DATA = {{6, 4, 10},     {48, 10, 30},   {130, 22, 30},  {214, 70, 22},
                             {250, 160, 40}, {255, 236, 160}, {120, 200, 220}, {6, 4, 10}};
    float q = fract(u + vis_pal) * 7;
    int k = (int)q;
    float a = q - k;
    return mix(f[k & 7], f[(k + 1) & 7], a * a * (3 - 2 * a));
}
static Ink aurora(float u)
{
    static Ink f[8] ENS_DATA = {{4, 10, 20},   {10, 60, 80},  {30, 150, 130}, {170, 240, 170},
                             {250, 250, 220}, {200, 120, 240}, {60, 30, 120}, {4, 10, 20}};
    float q = fract(u + vis_pal) * 7;
    int k = (int)q;
    float a = q - k;
    return mix(f[k & 7], f[(k + 1) & 7], a * a * (3 - 2 * a));
}

/* BURNING SHIP: the armada under the ship, the zoom breathing with the ensemble */
static Ink burningship(int x, int y, float t, float e, float c)
{
    float a, b;
    cam_map(x, y, &a, &b);
    float zx = 0, zy = 0, m = 0;
    int n = 0, limit = 64 + cam.iter;
    for (; n < limit && m < 16; n++) {
        float ax = vf(zx), ay = vf(zy);
        float nx = ax * ax - ay * ay + a;
        zy = 2 * ax * ay + b;
        zx = nx;
        m = zx * zx + zy * zy;
    }
    if (n == limit) return ink(4, 3, 8);
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(fire(sm * .045f + .2f * c + .05f * e), .45f + .55f * sat(sm / 14));
}
/* NEWTON: the basins of z^3 = 1, turned by the chord; apart, the method relaxes and the borders grow tendrils */
static Ink newton(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float zx, zy;
    cam_offset(x, y, &zx, &zy); /* through the navigator: each step its level's relaxation */
    zx += cam.qx;
    zy += cam.qy;
    int n = 0, limit = 48;
    for (; n < limit; n++) {
        float relax = nav_c[0];
        if (n == nav_wj) nav_bend(&zx, &zy, 1 - nav_wf);
        else if (n == nav_wj + 1) nav_bend(&zx, &zy, nav_wf);
        float x2 = zx * zx - zy * zy, y2 = 2 * zx * zy;  /* z^2 */
        float x3 = x2 * zx - y2 * zy, y3 = x2 * zy + y2 * zx;  /* z^3 */
        float nx = x3 - 1, ny = y3;
        float dx = 3 * x2, dy = 3 * y2, dd = dx * dx + dy * dy + 1e-9f;
        float qx = (nx * dx + ny * dy) / dd, qy = (ny * dx - nx * dy) / dd;
        if (nx * nx + ny * ny < 1e-5f) break;
        if (zx * zx + zy * zy > 1e8f) { /* far out (from near the pole): Newton's step is z (1 - relax / 3) */
            zx *= 1 - relax * .3333f;
            zy *= 1 - relax * .3333f;
            continue;
        }
        zx -= relax * qx;
        zy -= relax * qy;
    }
    (void)t;
    float ang = anglef(zy, zx);              /* which root: the three thirds of the circle */
    int root = ang > 1.0472f ? 1 : ang < -1.0472f ? 2 : 0;
    static Ink col[3][2] ENS_DATA = {{{30, 40, 110}, {120, 210, 255}},
                                  {{90, 20, 60}, {255, 140, 120}},
                                  {{20, 70, 50}, {190, 255, 170}}};
    float shade = n >= limit ? 0 : .5f + .5f * vc((n + cam.coff) * 1.0471976f); /* bands of 6, flowing inward */
    Ink base = mix(col[root][0], col[root][1], shade * shade);
    return mix(base, ink(255, 240, 210), sat((.18f - shade) * 3) * .4f * (1 - k) + .05f * c * e);
}
/* PHOENIX: z' = z^2 + c + p z_prev, p breathing with the ensemble */
static Ink phoenix(int x, int y, float t, float e, float c)
{
    float X, Y, ca, p;
    cam_map(x, y, &X, &Y);
    phoenix_p(t, &ca, &p);
    float zx = Y, zy = X, px = 0, py = 0, m = 0;
    int n = 0, limit = 64 + cam.iter / 2; /* (deeper, a little more: a dive never stops, the cost must hold) */
    for (; n < limit && m < 16; n++) {
        float nx = zx * zx - zy * zy + ca + p * px;
        float ny = 2 * zx * zy + p * py;
        px = zx;
        py = zy;
        zx = nx;
        zy = ny;
        m = zx * zx + zy * zy;
    }
    if (n == limit) return mix(ink(8, 6, 20), ink(40, 20, 70), sat(m * .5f));
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(aurora(sm * .05f + .3f * c + .1f * music_chord()), .4f + .6f * sat(sm / 12));
}
/* LYAPUNOV: the logistic map driven by a sequence of A and B taken from the chord; a and b kept under 4 */
static Ink lyapunov(int x, int y, float t, float e, float c)
{
    static uint8_t SEQ[7] ENS_DATA = {0x2a, 0x0f, 0x36, 0x19, 0x0d, 0x33, 0x2d}; /* six-step patterns of A and B */
    int bits = SEQ[bound(cfg[CHORD], 0, 6)];
    float a, b;
    cam_map(x, 220 - y, &a, &b);
    a = clampf(a, 2.f, 3.99f);
    b = clampf(b, 2.f, 3.99f);
    float v = .5f, sum = 0;
    int steps = 52 + cam.iter;
    for (int i = 0; i < steps; i++) {
        float r = (bits >> (i % 6)) & 1 ? a : b;
        v = clampf(r * v * (1 - v), 1e-6f, 1 - 1e-6f);
        if (i >= 12) sum += fract_log2(vf(r * (1 - 2 * v)) + 1e-6f);
    }
    float lam = sum / (steps - 12);
    if (lam < 0) {
        float s = rootf(sat(-lam * .5f));
        Ink band = fire(.32f + .35f * s + .1f * c);       /* contours of equal stability */
        return light(band, .55f + .45f * (.5f + .5f * vc(s * 25.f)));
    }
    return mix(ink(8, 14, 34), ink(30, 80, 130), sat(lam * .6f) * (.3f + .3f * e));
}
/* TRICORN: the mandelbrot's mirror (z conjugated), turning slowly */
static Ink tricorn(int x, int y, float t, float e, float c)
{
    float a, b;
    cam_map(x, y, &a, &b);
    float zx = 0, zy = 0, m = 0, trap = 9;
    int n = 0, limit = 56 + cam.iter;
    for (; n < limit && m < 16; n++) {
        float nx = zx * zx - zy * zy + a;
        zy = -2 * zx * zy + b;
        zx = nx;
        m = zx * zx + zy * zy;
        trap = minf(trap, vf(zx) + vf(zy) * .5f);
    }
    if (n == limit) { /* inside: dim rings round the orbit's closest pass by the axis (not a flat hole) */
        float tr = rootf(trap);
        return light(fract_palette(tr * 2.6f + .6f + .25f * c, 0), .12f + .3f * sat((.5f - tr) * 2) * (.6f + .4f * vc(tr * 40)));
    }
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(fract_palette(sm * .06f + .25f * c, 0), (.5f + .5f * sat(sm / 10)) * (.86f + .14f * vc(sm * 6.2831853f)));
}
/* KALEIDO: the Kali set (p = |p| / |p|^2 - c), its constant drawn by the ensemble and the chord */
static Ink kaleido(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float px, py, calm = cam_calm();
    cam_map(x, y, &px, &py);
    float cx = .9f + calm * (.07f * vs(t * .07f) + .12f * (1 - k)), cy = .6f + calm * .06f * vc(t * .05f) - .2f * cam.kch;
    /* the iterations grow with the depth, the next one faded in (a whole one at once: the pattern jumps) */
    float itf = 6 + 26 * maxf(0, cam_old ? 0 : cam.depth) / 2;
    int its = (int)itf;
    float f = itf - its, trap = 9, acc = 0, trap0 = 9, acc0 = 0;
    for (int i = 0; i <= its; i++) {
        if (i == its) trap0 = trap, acc0 = acc;
        float d = px * px + py * py + 1e-4f;
        px = vf(px) / d - cx;
        py = vf(py) / d - cy;
        float r = px * px + py * py;
        trap = minf(trap, r);
        acc += 1 / (1 + r * (1.5f + 1.5f * r)); /* ~exp(-1.5 r) */
    }
    float v = sat((1 - f) * acc0 * 2.2f / its + f * acc * 2.2f / (its + 1));
    float glow = sat(1 - rootf((1 - f) * trap0 + f * trap) * 1.5f);
    Ink col = aurora(.15f + .55f * v + .25f * c + .2f * cam.kch);
    return mix(light(col, .15f + .85f * v * v), ink(255, 240, 200), glow * glow * .5f);
}
/* CLIFFORD: a strange attractor; the chord picks one of four shapes, the ensemble bends it. A shape that has
 * collapsed onto a few points (an orbit that settled) is drawn again from the first */
/* CLIFFORD: the attractor's points for the next picture are plotted a share at every row of this one (into
 * clifford.next), so no row carries the whole setup; at the picture's start the next map becomes the shown one */
static struct {
    float x, y, a, b, cc, d;
    int left, per, fresh, set, tick;
} cl = {.1f, .1f, 0, 0, 0, 0, 0, 0, 0, 0, -1};
static void clifford_next(float t, float e)
{
    static const float P[4][4] = {{1.7f, 1.7f, .6f, 1.2f}, {1.5f, -1.8f, 1.6f, .9f},
                                  {-1.4f, 1.6f, 1.0f, .7f}, {1.6f, -.6f, -1.2f, 1.6f}};
    float k = music_cohere();
    const float *p = P[cl.set];
    cl.a = p[0] + .03f * vs(t * .021f);
    cl.b = p[1] + .03f * vc(t * .017f);
    cl.cc = p[2] + .05f * (1 - k) * vs(t * .03f);
    cl.d = p[3] + .03f * vc(t * .025f);
    cl.x = cl.y = .1f;
    cl.left = (int)((36000 + e * 20000) * (1 + 1.2f * cam.depth) * (morph_budget < 100 ? 100 : morph_budget) / 256);
    cl.per = cl.left / 180 + 1;
    cl.fresh = 0;
    for (int i = 0; i < 14400; i++) scratch.clifford.next[i] = 0;
    for (int i = 0; i < 16; i++) { /* (onto the attractor first) */
        float nx = vs(cl.a * cl.y) + cl.cc * vc(cl.a * cl.x), ny = vs(cl.b * cl.x) + cl.d * vc(cl.b * cl.y);
        cl.x = nx;
        cl.y = ny;
    }
}
static void clifford_plot(int n)
{
    uint8_t *m = scratch.clifford.next;
    for (; n > 0 && cl.left > 0; n--, cl.left--) {
        float nx = vs(cl.a * cl.y) + cl.cc * vc(cl.a * cl.x), ny = vs(cl.b * cl.x) + cl.d * vc(cl.b * cl.y);
        cl.x = nx;
        cl.y = ny;
        float X = (cl.x - cam.x) / cam.s, Y = (cl.y - cam.y) / cam.s;
        int px = (int)(120 + 120 * X), py = (int)(110 + 120 * Y);
        if (px < 0 || px >= 240 || py < 0 || py >= 240) continue;
        int q = py * 240 + px, sh = (q & 3) * 2, v = (m[q >> 2] >> sh) & 3;
        cl.fresh += v == 0;
        if (v < 3) m[q >> 2] += (uint8_t)(1 << sh);
    }
}
static void cliffordprep(float t, float e, float c)
{
    (void)c;
    if (cl.tick < 0) { /* (the first picture: built at once) */
        cl.set = bound(cfg[CHORD], 0, 6) % 4;
        clifford_next(t, e);
        clifford_plot(1 << 30);
    } else
        clifford_plot(1 << 30); /* (whatever the last picture left) */
    for (int i = 0; i < 14400; i++) scratch.clifford.shown[i] = scratch.clifford.next[i];
    /* a sparse attractor (its points on a few cycles) is no picture: the first set instead, next time */
    cl.set = cl.fresh < 2500 * (morph_budget < 100 ? 100 : morph_budget) / 256 ? 0 : bound(cfg[CHORD], 0, 6) % 4;
    clifford_next(t, e);
    cl.tick = 0;
}
static Ink cliffordpixel(int x, int y, float c)
{
    int a = ifsget(x, y);
    int b = ifsget(x - 1, y) + ifsget(x + 1, y) + ifsget(x, y - 1) + ifsget(x, y + 1);
    float d = sat(a * .34f + b * .08f);
    Ink col = aurora(.40f + .30f * d + .2f * c + .25f * music_chord());
    return mix(ink(3, 5, 12), col, sat(d * 1.3f));
}
/* CHORD JULIA: the Julia set whose constant the voices push: as they stray from their chord tones it wanders, as they
 * meet it settles on the chord's own shape */
#define WORLD_N 31 /* the visual worlds (app.c's NWORLDS the same) */
static int cachew = -1, cachet = -1, cachee = -1, cachec = -1;
/* THE SCREEN EFFECTS (HOME + the first row's buttons, printed OP1 .. OP6), over any world, a row at a time:
 * 1 MIRROR the left half mirrored onto the right; 2 PIXELS blocks of 4, 8 or 12 pixels (busier: bigger), the block's
 * top row kept for the rows under it; 4 POSTER four levels a channel; 8 DUOTONE the brightness between two colours of
 * the chord's; 16 STROBE a beat brightens the picture; 32 HUE DRIFT the colours turn round the grey axis, faster as
 * the music moves. What a picture needs is set at its first row (the picture's rows come in order, top down) */
static struct {
    int block;
    float ang, last, m[3][3];
    Ink lo, hi;
    float gain;
    uint16_t top[240];
} sfx = {4, 0, 0, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}, {255, 255, 255}, 1, {0}};
static void screen_fx(int y, int fx, uint16_t *row) /* fx: the effects' bits, COLOUR << 8 */
{
    int turn = fx >> 8 & 127;
    if (y == 20) { /* a new picture */
        float now = vis_ms * .001f, dt = now - sfx.last;
        if (!(dt >= 0 && dt < .5f)) dt = 0;
        sfx.last = now;
        sfx.block = vis_activity > .66f ? 12 : vis_activity > .33f ? 8 : 4;
        sfx.ang += dt * (.15f + .6f * vis_activity + .9f * vis_motion);
        if (sfx.ang > 6.2831853f) sfx.ang -= 6.2831853f;
        float an = (fx & 32 ? sfx.ang : 0) + bound(turn, 0, 100) * .062831853f;
        float c = vc(an), sn = vs(an), k = (1 - c) / 3, r = .57735027f * sn; /* (about (1, 1, 1)) */
        sfx.m[0][0] = sfx.m[1][1] = sfx.m[2][2] = c + k;
        sfx.m[0][1] = sfx.m[1][2] = sfx.m[2][0] = k - r;
        sfx.m[0][2] = sfx.m[1][0] = sfx.m[2][1] = k + r;
        float ch = music_chord();
        sfx.lo = light(fract_palette(.1f + .7f * ch, cfg[SCENE] & 1), .18f);
        sfx.hi = fract_palette(.55f + .7f * ch, cfg[SCENE] & 1);
        sfx.hi = mix(sfx.hi, ink(255, 250, 240), .35f);
        float b = maxf(vis_kick, vis_hit);
        sfx.gain = 1 + 1.6f * b * b;
    }
    if (fx & 1)
        for (int x = 120; x < 240; x++) row[x] = row[239 - x];
    int yy = y - 20, B = sfx.block;
    if ((fx & 2) && yy % B) { /* (under a block's top row: the top row's, as it was drawn) */
        for (int x = 0; x < 240; x++) row[x] = sfx.top[x];
        return;
    }
    if (fx & 2)
        for (int x = 0; x < 240; x++) row[x] = row[x - x % B];
    if ((fx & 60) || turn)
        for (int x = 0; x < 240; x++) {
            Ink a = unpack(row[x]);
            if ((fx & 32) || turn)
                a = ink(sfx.m[0][0] * a.r + sfx.m[0][1] * a.g + sfx.m[0][2] * a.b,
                        sfx.m[1][0] * a.r + sfx.m[1][1] * a.g + sfx.m[1][2] * a.b,
                        sfx.m[2][0] * a.r + sfx.m[2][1] * a.g + sfx.m[2][2] * a.b);
            if (fx & 8) a = mix(sfx.lo, sfx.hi, sat((.3f * a.r + .59f * a.g + .11f * a.b) / 255));
            if ((fx & 16) && sfx.gain > 1) a = light(a, sfx.gain);
            uint16_t q = pack(a);
            if (fx & 4) { /* (each channel to the nearest of 0, 1/3, 2/3, all: black stays black) */
                int r = ((q >> 11) * 3 + 15) / 31, g = ((q >> 5 & 63) * 3 + 31) / 63, b = ((q & 31) * 3 + 15) / 31;
                q = (uint16_t)((r * 31 / 3) << 11 | (g * 21) << 5 | b * 31 / 3);
            }
            row[x] = q;
        }
    if (fx & 2)
        for (int x = 0; x < 240; x++) sfx.top[x] = row[x];
}

/* morph_step 2: every other pixel of the row (x 0, 2, .. 238) into row[0 .. 119], and no screen effects: the caller
 * fills the pixels between and then gives the whole row to morph_post (app.c draw_rows: the heavier worlds at half
 * the resolution each way) */
int morph_step = 1;
int morph_budget = 256; /* a picture's own work (a deep zoom's refinement, NEBULA's field, FLOW's particles, REACTION's steps, CLIFFORD's points), /256 */
void morph_post(int y, int st, int effect, uint16_t *row)
{
    /* (bits 24 .. 30: the VISUALS page's COLOUR, a turn of the colours, 0 .. 100 a whole turn) */
    if ((effect >> 16 & 63 || effect >> 24 & 127) && y >= 20 && y < 200)
        screen_fx(y, (effect >> 16 & 63) | (effect >> 24 & 127) << 8, row);
    for (int x = 0; x < 240; x++) {
        if (effect & (1 << 10)) row[x] = pack(light(unpack(row[x]), .12f));
        if (effect & (1 << 6)) row[x] ^= 0xffff;
        if (st >= 0 && y >= 238 && x / 15 == st % 16) row[x] = 0xf9a4;
    }
}
/* a picture's setting up, once (its first row's call, or morph_px's caller's): the camera, the world's prep */
void morph_begin(int world, int tick, int energy, int color)
{
    world = bound(world, 0, WORLD_N - 1);
    energy = bound(energy, 0, 100);
    color = bound(color, 0, 100);
    int ti = tick & 65535;
    if (cachew != world) { /* another world had the shared pool: what the dives and CLIFFORD kept there is gone */
        deep.init = 0;
        cl.tick = -1;
        ifs_st.init = 0;
        wl.world = -1;
    }
    if (cachew != world || cachet != ti) cam_frame(world); /* a new frame: the camera moves on */
    float t = cam.t, e = energy * .01f, c = color * .01f;
    if (cachew != world || cachet != ti) { /* (once a picture: the energy and colour are this picture's from its
                                           * first row, so a heavy world's setup never runs twice in a picture) */
        cachew = world;
        cachet = ti;
        cachee = energy;
        cachec = color;
        if (world == 1) terrainprep(t, e);
        if (world == 2) structureprep(t, e);
        if (world == 3) attractor_prep(world, e, c);
        if (world == 5) nebula_prep(world, e, c);
        if (world == 8) quasi_prep(world, e, c);
        if (world == 11) hyper_prep(world, e, c);
        if (world == 7) recursionprep(t, e, c);
        if (world == 10) ifsprep(t, e, c);
        if (world == 18) cliffordprep(t, e, c);
        if (world == 21) physarum_prep(world, e, c);
        if (world == 22) cyclic_prep(world, e, c);
        if (world == 23) gyroid_prep(world, e, c);
        if (world == 24) apollonian_prep(world, e, c);
        if (world == 25) flow_prep(world, e, c);
        if (world == 26) moire_prep(world, e, c);
        if (world == 27) feedback_prep(world, e, c);
        if (world == 28) harmonograph_prep(world, e, c);
        if (world == 29) reaction_prep(world, e, c);
        if (world == 30) chladni_prep(world, e, c);
        if (world == 19) { /* the voices' mean stray from their chord tones, signed */
            float dev = 0;
            for (int j = 0; j < EN_N; j++) dev += clampf(cv[j].pitch - cv[j].target, -6, 6);
            julia_dev = dev / EN_N;
        }
    }
}
/* the camera's fractals, a pixel: 13 NEWTON, 14 PHOENIX, 15 LYAPUNOV, 16 TRICORN, 17 KALEIDO, 19 CHORD JULIA */
static uint16_t fract_px(int world, int x, int y, float t, float e, float c, int measure)
{
    Ink a;
    if (world == 13) a = newton(x, y, t, e, c);
    else if (world == 19) a = navjulia(x, y, t, e, c, 2);
    else {
        /* a relay: the old view's share of the pixels, dithered, shrinking */
        cam_old = cam.rf > 0 && ((x & 3) * 4 + (y & 3) * 7 + ((x >> 2) ^ (y >> 2)) * 5) % 16 < cam.rf * 16;
        cam.iter = cam_old ? cam.riter : cam.niter;
        a = world == 14 ? phoenix(x, y, t, e, c)
            : world == 15 ? lyapunov(x, y, t, e, c)
            : world == 16 ? tricorn(x, y, t, e, c)
                          : kaleido(x, y, t, e, c);
        if (cam_old) {
            cam_old = 0;
            cam.iter = cam.niter;
            measure = 0;
        }
    }
    if (measure && (cam.depth > 0 || cam_home[world].decades > 0)) cam_measure(x, y, a);
    return pack(light(a, .9f + .15f * vis_hit + .2f * vis_kick + .2f * vis_chordkick + .12f * vis_bloom));
}
int morph_fractal(int world) { return world >= 13 && world <= 19 && world != 18; }
/* a pixel of the picture morph_begin set up (a camera fractal: morph_fractal); measure: for the camera's view of where
 * the detail is, the pixels in rows, left to right, top down (the camera's measure compares each with the last) */
uint16_t morph_px(int x, int y, int world, int measure)
{
    x = x < 0 ? 0 : x > 239 ? 239 : x;
    y = y < 20 ? 20 : y > 199 ? 199 : y;
    return fract_px(world, x, y, cam.t, cachee * .01f, cachec * .01f, measure);
}
uint16_t *morph_fine(void) { return &scratch.fine[0][0]; }
uint16_t *morph_row(int y, int world, int tick, int energy, int color, int st, int effect)
{
    y = bound(y, 0, 239);
    world = bound(world, 0, WORLD_N - 1);
    morph_begin(world, tick, energy, color);
    int ti = tick & 65535;
    float t = cam.t, e = bound(energy, 0, 100) * .01f, c = bound(color, 0, 100) * .01f;
    if (world == 2 || world == 7) {
        if (world == 2) structure_row(y);
        else clearrow(ink(5, 8, 10));
        for (int i = 0; i < nq; i++) polygonrow(y, &quads[i]);
        if (morph_step > 1) /* (drawn whole: every step-th kept, compact) */
            for (int x = 0, o = 0; x < 240; x += morph_step, o++) row[o] = row[x];
    } else if (world == 9 || world == 20 || world == 12) /* the deep zooms: a row at once (deep.inc) */
        deep_row(y, ti, c, .9f + .15f * vis_hit + .2f * vis_kick + .2f * vis_chordkick + .12f * vis_bloom, row);
    else
        for (int x = 0, o = 0, dx = morph_step; x < 240; x += dx, o++) {
            if (morph_fractal(world)) { /* (the camera's fractals: fract_px) */
                row[o] = fract_px(world, x, y, t, e, c, 1);
                continue;
            }
            Ink a;
            switch (world) {
            case 0: a = tunnel(x + .5f, y + .5f, t, e, c); break;
            case 1: a = terrain(x, y, t, e); break;
            case 4: a = matter(x, y, t, e, c); break;
            case 3: a = attractor_px(x, y, c); break;
            case 5: a = nebula_px(x, y, c); break;
            case 8: a = quasi_px(x, y, c); break;
            case 11: a = hyper_px(x, y, c); break;
            case 10: a = ifspixel(x, y, c); break;
            case 12: a = burningship(x, y, t, e, c); break;
            case 18:
                if (x == 0) clifford_plot(cl.per);
                a = cliffordpixel(x, y, c);
                break;
            case 21: a = physarum_px(x, y, c); break;
            case 22: a = cyclic_px(x, y, c); break;
            case 23: a = gyroid_px(x, y, c); break;
            case 24: a = apollonian_px(x, y, c); break;
            case 25: a = flow_px(x, y, c); break;
            case 26: a = moire_px(x, y, c); break;
            case 27: a = feedback_px(x, y, c); break;
            case 28: a = harmonograph_px(x, y, c); break;
            case 29: a = reaction_px(x, y, c); break;
            case 30: a = chladni_px(x, y, c); break;
            default: a = plasma(x + .5f, y + .5f, t, e, c); break;
            }
            if (cam.depth > 0 || cam_home[world].decades > 0) cam_measure(x, y, a);
            a = light(a, .9f + .15f * vis_hit + .2f * vis_kick + .2f * vis_chordkick + .12f * vis_bloom);
            row[o] = pack(a);
        }
    if (morph_step == 1) morph_post(y, st, effect, row);
    return row;
}
