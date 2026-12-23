/* DIVE: the Mandelbrot set (z^2 + c) and the Multibrot (z^3 + c), an endless zoom, both ways, in plain floats.
 * Included by graphics.inc.
 *
 * The set holds small copies of itself (minibrots). A journey is a chain of dives: from the whole set, along a fixed
 * path, into one copy, chosen from a table found offline (shallow, a few thousandths of the set: drawn with ~100
 * iterations, no precision trouble). When the copy fills the view it is the whole set, in its own coordinates, and
 * the next dive starts. Up is the same, backwards: out past the whole set, the set is a copy in a parent set (the
 * one it came from, or a new one), and the view is at the end of that dive.
 *
 * So the camera is a function of two things only: which copy the view is diving into, and how far (u, 0 the whole
 * set, 1 the copy filling the view). The notes move u (their steps: the zoom's speed); the way they point picks the
 * next copy. Nothing is searched while playing, nothing reacts to the picture: the same notes, the same journey,
 * and back the same way. */
#if defined __clang__
#pragma clang fp contract(off) /* as the device build: no fused multiply-adds, the same numbers on the host */
#endif

/* the copies, by their direction from the set's middle: nucleus (x, y), size (complex: its scale and turn), period */
static const float dive_z2[][5] = {
    {-1.2563679f, -0.3803210f, -1.6925384e-03f, 2.3320132e-03f, 5},
    {-0.5968916f, -0.6629807f, 2.0161466e-03f, 9.1533778e-04f, 6},
    {-0.5308278f, -0.6682887f, -2.5398653e-03f, -1.0970875e-04f, 7},
    {-0.1565202f, -1.0322471f, 6.9177953e-03f, 4.9094807e-03f, 4},
    {-0.0442124f, -0.9865810f, -3.3726282e-03f, -8.3981176e-04f, 5},
    {0.3592592f, -0.6425137f, 2.5012495e-03f, 4.1102582e-03f, 5},
    {0.4433256f, -0.3729624f, 7.4865312e-04f, 2.9098706e-03f, 6},
    {0.4433256f, 0.3729624f, 7.4865312e-04f, -2.9098706e-03f, 6},
    {0.3592592f, 0.6425137f, 2.5012495e-03f, -4.1102582e-03f, 5},
    {-0.0442124f, 0.9865810f, -3.3726282e-03f, 8.3981176e-04f, 5},
    {-0.1565202f, 1.0322471f, 6.9177953e-03f, -4.9094807e-03f, 4},
    {-0.5308278f, 0.6682887f, -2.5398653e-03f, 1.0970875e-04f, 7},
    {-0.5968916f, 0.6629807f, 2.0161466e-03f, -9.1533778e-04f, 6},
    {-1.2563679f, 0.3803210f, -1.6925384e-03f, -2.3320132e-03f, 5},
};
static const float dive_z3[][5] = {
    {-0.6726020f, -0.4794172f, -4.8016266e-04f, 3.2331639e-03f, 5},
    {-0.6888611f, -0.5220654f, -6.0364754e-03f, -2.9661783e-03f, 4},
    {-0.6239363f, -0.6387794f, -2.9427513e-03f, 1.0355303e-03f, 5},
    {-0.3501826f, -0.7547607f, -1.5776656e-04f, -2.2741170e-03f, 6},
    {-0.2931137f, -0.9767039f, -2.7784414e-03f, 2.7177947e-03f, 5},
    {-0.2732016f, -1.0815105f, 2.7927631e-03f, -8.3149590e-04f, 6},
    {-0.2644250f, -1.2604893f, -1.0930947e-02f, -1.3697907e-02f, 3},
    {-0.2266848f, -1.1634778f, 2.6343201e-03f, 3.7231812e-03f, 6},
    {-0.2235488f, -1.2185316f, -5.9055406e-04f, 5.3206241e-03f, 5},
    {-0.0692441f, -1.1935268f, -8.0177447e-04f, 2.2745291e-03f, 5},
    {0.0692441f, -1.1935268f, -8.0177447e-04f, -2.2745291e-03f, 5},
    {0.2235488f, -1.2185316f, -5.9055406e-04f, -5.3206241e-03f, 5},
    {0.2266848f, -1.1634778f, 2.6343201e-03f, -3.7231812e-03f, 6},
    {0.2644250f, -1.2604893f, -1.0930947e-02f, 1.3697907e-02f, 3},
    {0.2732016f, -1.0815105f, 2.7927631e-03f, 8.3149590e-04f, 6},
    {0.2931137f, -0.9767039f, -2.7784414e-03f, -2.7177947e-03f, 5},
    {0.3501826f, -0.7547607f, -1.5776656e-04f, 2.2741170e-03f, 6},
    {0.6239363f, -0.6387794f, -2.9427513e-03f, -1.0355303e-03f, 5},
    {0.6888611f, -0.5220654f, -6.0364754e-03f, 2.9661783e-03f, 4},
    {0.6726020f, -0.4794172f, -4.8016266e-04f, -3.2331639e-03f, 5},
    {0.6726020f, 0.4794172f, -4.8016266e-04f, 3.2331639e-03f, 5},
    {0.6888611f, 0.5220654f, -6.0364754e-03f, -2.9661783e-03f, 4},
    {0.6239363f, 0.6387794f, -2.9427513e-03f, 1.0355303e-03f, 5},
    {0.3501826f, 0.7547607f, -1.5776656e-04f, -2.2741170e-03f, 6},
    {0.2931137f, 0.9767039f, -2.7784414e-03f, 2.7177947e-03f, 5},
    {0.2732016f, 1.0815105f, 2.7927631e-03f, -8.3149590e-04f, 6},
    {0.2644250f, 1.2604893f, -1.0930947e-02f, -1.3697907e-02f, 3},
    {0.2266848f, 1.1634778f, 2.6343201e-03f, 3.7231812e-03f, 6},
    {0.2235488f, 1.2185316f, -5.9055406e-04f, 5.3206241e-03f, 5},
    {0.0692441f, 1.1935268f, -8.0177447e-04f, 2.2745291e-03f, 5},
    {-0.0692441f, 1.1935268f, -8.0177447e-04f, -2.2745291e-03f, 5},
    {-0.2235488f, 1.2185316f, -5.9055406e-04f, -5.3206241e-03f, 5},
    {-0.2266848f, 1.1634778f, 2.6343201e-03f, -3.7231812e-03f, 6},
    {-0.2644250f, 1.2604893f, -1.0930947e-02f, 1.3697907e-02f, 3},
    {-0.2732016f, 1.0815105f, 2.7927631e-03f, 8.3149590e-04f, 6},
    {-0.2931137f, 0.9767039f, -2.7784414e-03f, -2.7177947e-03f, 5},
    {-0.3501826f, 0.7547607f, -1.5776656e-04f, 2.2741170e-03f, 6},
    {-0.6239363f, 0.6387794f, -2.9427513e-03f, -1.0355303e-03f, 5},
    {-0.6888611f, 0.5220654f, -6.0364754e-03f, 2.9661783e-03f, 4},
    {-0.6726020f, 0.4794172f, -4.8016266e-04f, -3.2331639e-03f, 5},
};
#define DIVE_N2 (int)(sizeof dive_z2 / sizeof dive_z2[0])
#define DIVE_N3 (int)(sizeof dive_z3 / sizeof dive_z3[0])
#define DIVE_S0 1.5f    /* the whole set's view: its half-width */
#define DIVE_STK 64     /* the copies dived through, remembered for the way back */

static struct {
    int world, power, scene, init;
    int t, sp, lev, recolor;      /* t: the copy dived into; lev: dives down less dives up (it never ends) */
    unsigned char stk[DIVE_STK];  /* the copies above, for the way back up */
    float u;                      /* how far into the dive: 0 the whole set, 1 the copy filling the view */
    float s, rot, cx, cy, cr, sr; /* the view: half-width, turn, centre (the current set's coordinates) */
    float spin, flow, hx, hy;     /* the music's turn, the colours' flow, the way the notes point */
    int maxit;
    float lo, span, mulo, musum;  /* the colours' range: eased, and this frame's */
    int mun;
    uint32_t iters, px, inside;   /* this frame's cost and its inside (for the tests) */
    float cost, insidefrac;
    float lv[4], bend[4][4];      /* the four regions' bends: centre (screen), push (half-widths) */
    /* a swap's dissolve: for a moment, a share of the pixels (shrinking, dithered) still drawn as the level before,
     * in its own colours: the copy's surroundings and the set's do not quite agree */
    float fade, fnx, fny, fsx, fsy, olo, ospan;
    int fdir, fmaxit;             /* fdir: +1 the level before was the set above (the copy in it), -1 the copy */
} deep;

static const float *dive_copy(int t) { return deep.power == 3 ? dive_z3[t] : dive_z2[t]; }
static int dive_count(void) { return deep.power == 3 ? DIVE_N3 : DIVE_N2; }
static float dive_home(void) { return deep.power == 3 ? 0 : -.6f; }
static float dive_decades(int t) /* how deep a dive is: the copy's size, in decades */
{
    const float *m = dive_copy(t);
    return -.30103f * fract_log2(rootf(m[2] * m[2] + m[3] * m[3]));
}
/* the next copy: the one the way the notes point (on the screen, as the view is turned now); no way, the next of
 * the table after the last (so silence, too, has its one journey) */
static int dive_pick(int prev)
{
    float hl = rootf(deep.hx * deep.hx + deep.hy * deep.hy);
    int n = dive_count();
    if (hl < .15f) return (prev + 5) % n;
    float wx = deep.hx / hl, wy = -deep.hy / hl, best = -9; /* screen y down: a rising tune points up */
    int bi = 0;
    for (int i = 0; i < n; i++) {
        const float *m = dive_copy(i);
        float ax = m[0] - dive_home(), ay = m[1];
        float X = ax * deep.cr + ay * deep.sr, Y = -ax * deep.sr + ay * deep.cr, l = rootf(X * X + Y * Y) + 1e-6f;
        float v = (X * wx + Y * wy) / l - (i == prev) * .3f; /* (not the same again, if another is near as good) */
        if (v > best) best = v, bi = i;
    }
    return bi;
}
/* the view, from the copy and how far: the half-width shrinks evenly (in decades) from the whole set's to the
 * copy's; the centre goes from the set's middle to the copy's middle, keeping the copy where it was on the screen and
 * bringing it evenly to the centre; the turn, to the copy's */
static void dive_view(void)
{
    const float *m = dive_copy(deep.t);
    float H = dive_home(), a = rootf(m[2] * m[2] + m[3] * m[3]);
    float g = cam_pow2(fract_log2(a) * deep.u); /* |S|^u */
    float ex = m[0] + H * m[2], ey = m[1] + H * m[3]; /* the end: the copy's middle */
    deep.s = DIVE_S0 * g;
    float k = g * (1 - deep.u);
    deep.cx = ex + (H - ex) * k;
    deep.cy = ey + (0 - ey) * k;
    deep.rot = anglef(m[3], m[2]) * deep.u + deep.spin;
    deep.cr = vc(deep.rot);
    deep.sr = vs(deep.rot);
}
static void deep_init(int world)
{
    deep.world = world;
    deep.scene = cfg[SCENE];
    deep.power = world == 20 ? 3 : 2;
    deep.t = (deep.scene * 5 + 3) % dive_count(); /* each scene its own start, halfway down a dive */
    deep.u = .45f;
    deep.sp = deep.lev = 0;
    deep.spin = deep.flow = 0;
    deep.hx = deep.hy = 0;
    deep.lo = 0;
    deep.span = 30;
    deep.recolor = 1;
    deep.maxit = 128;
    for (int k = 0; k < 4; k++) deep.lv[k] = 0;
    deep.fade = 0;
    deep.init = 1;
    dive_view();
}
/* the speed along a dive: quick past the whole set's body and past the copy's (dark insides), slower in between,
 * where the spirals and branches are */
static float dive_mu(float X, float Y, int old);
static float dive_pace(float u) { return 1 + 1.4f * sat((.3f - u) / .25f) + 1.2f * sat((u - .85f) / .12f); }

static void dive_fade(int t, int dir, int maxit) /* a swap through copy t: the level before, for its dissolve */
{
    const float *m = dive_copy(t);
    deep.fnx = m[0];
    deep.fny = m[1];
    deep.fsx = m[2];
    deep.fsy = m[3];
    deep.fdir = dir;
    deep.fmaxit = maxit;
    deep.olo = deep.lo;
    deep.ospan = deep.span;
    deep.fade = 1;
}
static void deep_frame(int world, float dt, float dz)
{
    if (!deep.init || deep.world != world || deep.scene != cfg[SCENE]) { /* (its first frame: no time passed) */
        deep_init(world);
        dt = dz = 0;
    }
    /* the way the notes point: x their place on the keys, y the tune's rising or falling */
    float a = minf(1, dt / .8f);
    deep.hx += (vis_navp - deep.hx) * a;
    deep.hy += (vis_navtrend - deep.hy) * a;
    /* the zoom: the notes' decades, as progress along the dive (a deep dive takes longer) */
    deep.u += dz * dive_pace(deep.u) / dive_decades(deep.t);
    for (int i = 0; i < 4 && deep.u >= 1; i++) { /* the copy fills the view: it is the set; on into the next */
        float left = (deep.u - 1) * dive_decades(deep.t);
        if (deep.sp == DIVE_STK) {
            for (int k = 1; k < DIVE_STK; k++) deep.stk[k - 1] = deep.stk[k];
            deep.sp--;
        }
        deep.stk[deep.sp++] = (unsigned char)deep.t;
        dive_fade(deep.t, +1, 96 + (int)(36 * dive_copy(deep.t)[4]));
        deep.cr = vc(deep.spin); /* (the way picked as the new set is seen: turned by the music only) */
        deep.sr = vs(deep.spin);
        deep.t = dive_pick(deep.t);
        deep.u = left / dive_decades(deep.t);
        deep.lev++;
        deep.recolor = 1;
    }
    for (int i = 0; i < 4 && deep.u < 0; i++) { /* out past the whole set: it is a copy in the set above */
        float left = deep.u * dive_decades(deep.t);
        int prev = deep.t;
        if (deep.sp > 0) deep.t = deep.stk[--deep.sp];
        else { /* above where it started: a set above, the way the notes point (or the table's) */
            deep.cr = vc(deep.spin);
            deep.sr = vs(deep.spin);
            deep.t = dive_pick(prev);
        }
        deep.u = 1 + left / dive_decades(deep.t);
        dive_fade(deep.t, -1, 96);
        deep.lev--;
        deep.recolor = 1;
    }
    deep.fade = maxf(0, deep.fade - dt / .6f);
    /* the turn, slowly, with the voices' strays; the colours flow with the music's motion */
    deep.spin += dt * .03f * clampf(vis_stray / 3, -1, 1);
    deep.flow += dt * (.004f + .02f * vis_motion);
    dive_view();

    /* the branches bend: four regions, each pushed by two voices' strays and by the notes in it */
    for (int r = 0; r < 4; r++) {
        deep.lv[r] += (clampf(nav_stray(r) / 2 + vis_bend[r], -1, 1) - deep.lv[r]) * minf(1, dt / .3f);
        float ang = 1.5707963f * r + .785f, d = 6.2831853f * (deep.flow * 4 + .25f * r);
        deep.bend[r][0] = .55f * vc(ang);
        deep.bend[r][1] = .45f * vs(ang);
        deep.bend[r][2] = .05f * deep.lv[r] * vc(d);
        deep.bend[r][3] = .05f * deep.lv[r] * vs(d);
    }

    /* the iterations: the whole set's few, more toward a copy (its counts run its period's times longer) */
    deep.maxit = 96 + (int)(36 * dive_copy(deep.t)[4] * deep.u * deep.u * deep.u);
    /* the colours: from the frame's lowest count over the counts' spread; at once on a new set (so the copy's long
     * counts and the set's short ones look the same), else eased */
    if (deep.recolor) { /* a new set: its colours' range from a probe of this view now (the last frame's counts were
                         * the other set's, its period's times longer) */
        deep.mulo = 1e9f;
        deep.musum = 0;
        deep.mun = 0;
        for (int j = 0; j < 12; j++)
            for (int i = 0; i < 16; i++) {
                float mu = dive_mu((i + .5f) / 8 - 1, (j + .5f - 6) / 8, 0);
                if (mu < 0) continue;
                deep.mulo = minf(deep.mulo, mu);
                deep.musum += mu;
                deep.mun++;
            }
        if (deep.mun < 101) deep.mun = 101; /* (taken, however few) */
    }
    deep.cost = deep.px ? (float)deep.iters / deep.px : 0;
    deep.insidefrac = deep.px ? (float)deep.inside / deep.px : 0;
    if (deep.mun > 100) {
        float lo = deep.mulo, span = maxf(8, 2.5f * (deep.musum / deep.mun - deep.mulo));
        float b = deep.recolor ? 1 : minf(1, dt / .5f);
        deep.lo += (lo - deep.lo) * b;
        deep.span += (span - deep.span) * b;
        deep.recolor = 0;
    }
    deep.mulo = 1e9f;
    deep.musum = 0;
    deep.mun = 0;
    deep.iters = deep.px = deep.inside = 0;
}

/* the smooth escape count at a point of the screen (half-widths), or -1 inside */
static float dive_mu(float X, float Y, int old)
{
    for (int r = 0; r < 4; r++) { /* the regions' bends: the branches passing there move */
        float ax = X - deep.bend[r][0], ay = Y - deep.bend[r][1], w = 1 / (1 + 8 * (ax * ax + ay * ay));
        X += w * deep.bend[r][2];
        Y += w * deep.bend[r][3];
    }
    float cx = deep.cx + deep.s * (X * deep.cr - Y * deep.sr), cy = deep.cy + deep.s * (X * deep.sr + Y * deep.cr);
    float zx = 0, zy = 0, r2 = 0, qx = 0, qy = 0, eps = deep.s * 1e-4f;
    int n = 0, lim = deep.maxit, three = deep.power == 3, next = 8;
    if (old) { /* as the level before: the copy's place in the set above (N + S c), or the copy's own ((c - N) / S) */
        float sx = deep.fsx, sy = deep.fsy;
        if (deep.fdir > 0) {
            float tx = deep.fnx + sx * cx - sy * cy;
            cy = deep.fny + sx * cy + sy * cx;
            cx = tx;
            eps *= rootf(sx * sx + sy * sy);
        } else {
            float m2 = sx * sx + sy * sy, ax = cx - deep.fnx, ay = cy - deep.fny;
            cx = (ax * sx + ay * sy) / m2;
            cy = (ay * sx - ax * sy) / m2;
            eps /= rootf(m2);
        }
        lim = deep.fmaxit;
    }
    if (!three) { /* the main cardioid and the period-2 disc: inside, at once */
        float ax = cx - .25f, q = ax * ax + cy * cy;
        if (q * (q + ax) < .25f * cy * cy || (cx + 1) * (cx + 1) + cy * cy < .0625f) n = lim;
    }
    for (; n < lim; n++) {
        float tx;
        if (three) {
            float x2 = zx * zx, y2 = zy * zy;
            tx = zx * (x2 - 3 * y2) + cx;
            zy = zy * (3 * x2 - y2) + cy;
        } else {
            tx = zx * zx - zy * zy + cx;
            zy = 2 * zx * zy + cy;
        }
        zx = tx;
        r2 = zx * zx + zy * zy;
        if (r2 > 65536) break;
        if (vf(zx - qx) + vf(zy - qy) < eps) { /* back where it was: a cycle, inside */
            n = lim;
            break;
        }
        if (n == next) qx = zx, qy = zy, next *= 2;
    }
    deep.iters += (uint32_t)(n < lim ? n + 1 : lim);
    if (n >= lim) return -1;
    return n + 1 - fract_log2(maxf(1.0001f, .5f * fract_log2(r2))) * (three ? .63092975f : 1);
}
static Ink deep_pixel(int x, int y, float c, float *mu_out)
{
    static const unsigned char bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int old = deep.fade > (bayer[(y & 3) * 4 + ((x >> 1) & 3)] + .5f) / 16;
    float mu = dive_mu((x + .5f - 120) / 120, (y + .5f - 110) / 120, old);
    deep.px++;
    if (mu < 0) {
        deep.inside++;
        *mu_out = -1;
        Ink in = fract_palette(.62f + .15f * c + music_chord() * .5f, deep.scene & 1);
        return light(in, .08f);
    }
    *mu_out = old ? mu + 1000 : mu; /* (never stood in for by the other level's neighbours) */
    if (!old) {
        if (mu < deep.mulo) deep.mulo = mu;
        deep.musum += mu;
        deep.mun++;
    }
    /* the colours: the counts over their range, banded on a log scale (the far field slow, the edge's bands close),
     * flowing; the edge bright, the far field darker but never empty */
    float u = old ? maxf(0, (mu - deep.olo) / deep.ospan) : maxf(0, (mu - deep.lo) / deep.span);
    float v = fract_log2(1 + u) * 1.6f + .14f * c + deep.flow + .5f * (deep.scene & 2);
    Ink col = fract_palette(v, deep.scene & 1);
    float gain = .45f + .55f * sat(u * .8f);
    return light(col, gain * (.88f + .12f * vc(u * 18.849556f)));
}

/* A row of the picture. Every other pixel of every other row is computed; one between them is the mean of its two
 * neighbours when they are both outside and within half a count of each other (a smooth band), or both inside; else
 * computed too. The rows come in order (y, y + 1, ...) within a frame; a row asked out of turn is computed whole. */
static float deep_mu[2][240];
static uint16_t deep_px[2][240];
static int deep_ky = -1, deep_kt = -1; /* the key row held in [1]: its y, its frame */
static int deep_same(float a, float b) { return (a >= 0 && b >= 0 && vf(a - b) < .5f) || (a < 0 && b < 0); }
static void deep_key(int y, float c, float f, float *mu, uint16_t *px) /* a row: the even pixels, the odd between */
{
    for (int x = 0; x < 240; x += 2) px[x] = pack(light(deep_pixel(x, y, c, &mu[x]), f));
    for (int x = 1; x < 240; x += 2)
        if (x < 239 && deep_same(mu[x - 1], mu[x + 1])) {
            mu[x] = mu[x - 1] < 0 ? -1 : .5f * (mu[x - 1] + mu[x + 1]);
            px[x] = pack(mix(unpack(px[x - 1]), unpack(px[x + 1]), .5f));
        } else
            px[x] = pack(light(deep_pixel(x, y, c, &mu[x]), f));
}
static void deep_row(int y, int tick, float c, float f, uint16_t *out)
{
    int key = ((y - 20) & 1) == 0;
    if (key || y < 20 || y >= 199) {
        if (deep_kt == tick && deep_ky == y) { /* held from the row before */
            for (int x = 0; x < 240; x++) out[x] = deep_px[1][x], deep_mu[0][x] = deep_mu[1][x];
        } else {
            deep_key(y, c, f, deep_mu[0], out);
        }
        for (int x = 0; x < 240; x++) deep_px[0][x] = out[x];
        deep_ky = y; /* [0] now holds row y */
        deep_kt = tick;
        return;
    }
    /* an odd row: between the key row above (held in [0], if this frame's) and the next, computed now */
    if (!(deep_kt == tick && deep_ky == y - 1)) {
        deep_key(y, c, f, deep_mu[0], out);
        for (int x = 0; x < 240; x++) deep_px[0][x] = out[x];
        deep_ky = y;
        deep_kt = tick;
        return;
    }
    deep_key(y + 1, c, f, deep_mu[1], deep_px[1]);
    for (int x = 0; x < 240; x++) {
        float a = deep_mu[0][x], b = deep_mu[1][x];
        if (deep_same(a, b)) {
            out[x] = pack(mix(unpack(deep_px[0][x]), unpack(deep_px[1][x]), .5f));
        } else {
            float m;
            out[x] = pack(light(deep_pixel(x, y, c, &m), f));
        }
    }
    deep_ky = y + 1; /* [1] holds the next key row */
}
