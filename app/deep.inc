/* DIVE: the Mandelbrot set (z^2 + c), the Multibrot (z^3 + c) and the burning ship ((|x| + i|y|)^2 + c), an endless
 * zoom, both ways, in plain floats.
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
/* the burning ship's copies (|x| + i|y|)^2 + c (found offline: a period-p nucleus, the size and turn that lay the whole
 * ship over the copy best, kept when the two agree well: their insides 74 % alike or more; none mirrored) */
static const float dive_ship[][5] = {
    {-0.8944127f, -0.9616879f, 1.9282285e-03f, 1.9282285e-03f, 5},
    {-0.7512860f, -1.0967363f, 2.1713238e-04f, 1.6661154e-04f, 7},
    {-0.5932900f, -1.0051732f, 4.0492223e-03f, 5.2770493e-03f, 4},
    {-0.5789290f, -1.0788994f, 4.5269995e-04f, 2.8293713e-04f, 5},
    {-0.4500283f, -1.0105782f, 3.5241168e-04f, 2.0346498e-04f, 6},
    {-0.4248607f, -1.0387817f, 7.3420742e-04f, -4.2389485e-04f, 5},
    {-0.4166552f, -1.0008515f, 3.6103022e-04f, 3.6103022e-04f, 7},
    {-0.3356648f, -1.0097852f, 1.4336278e-03f, 9.6738393e-04f, 5},
    {-0.1980421f, -1.1002695f, 7.2931540e-04f, -1.9541947e-04f, 5},
    {-0.1313254f, -1.0673048f, 3.8714703e-04f, -1.0373573e-04f, 7},
    {-1.4717699f, -0.1775199f, 1.9456260e-04f, 1.7219926e-04f, 7},
    {-1.4629272f, -0.1815137f, 2.5517114e-04f, 2.1038689e-04f, 7},
    {-1.3513669f, -0.3230490f, 5.4420907e-04f, 2.8929589e-04f, 7},
    {-1.2947154f, -0.3877214f, 2.5952978e-04f, 5.9891634e-05f, 7},
};
#define DIVE_NS (int)(sizeof dive_ship / sizeof dive_ship[0])
#define DIVE_N2 (int)(sizeof dive_z2 / sizeof dive_z2[0])
#define DIVE_N3 (int)(sizeof dive_z3 / sizeof dive_z3[0])
#define DIVE_S0 1.5f    /* the whole set's view: its half-width */
#define DIVE_STK 64     /* the copies dived through, remembered for the way back */
#define DEEP_BUDGET9 130000  /* a frame's iterations at most (a quarter of what a whole picture cost on average)  */
#define DEEP_BUDGET20 157000

static struct {
    int world, power, scene, init;
    int t, sp, lev, recolor;      /* t: the copy dived into; lev: dives down less dives up (it never ends) */
    unsigned char stk[DIVE_STK];  /* the copies above, for the way back up */
    float u;                      /* how far into the dive: 0 the whole set, 1 the copy filling the view */
    float s, rot, cx, cy, cr, sr; /* the view: half-width, turn, centre (the current set's coordinates) */
    float R, A0, B0;              /* the level's turn (fixed along a dive), the centre in the turned frame */
    int gen;                      /* the level's number, for the picture's lines (a swap: all of them old) */
    float travel;                 /* decades travelled in, all told (out: less) */
    float dir;                    /* in (+) or out (-), eased */
    float ox, oy, og; /* a turn to another copy early in a dive: the centre's offset, gliding away; in the
                       * screen's half-widths (zooming shrinks it with the view; a swap, scaling and turning the
                       * view and the set alike, leaves it be) */
    int keyseen;                  /* the key presses seen (a new one may turn a young dive) */
    int turned;                   /* this dive was turned already (once a dive) */
    float gl;                     /* the glide's time left, seconds */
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

/* the picture's lines. The counts are kept in 240 stored columns by 180 stored rows: stored column k holds them at
 * one coordinate a[k] of the level's turned frame, stored row k at b[k], so a count is the set's at (a, b) of its
 * column and row. Each column x of the screen shows a stored column (ca[x]), each row a stored row (cb[y]): moving
 * the picture is choosing, for each, the stored line nearest where it should be (nothing copied); two may show the
 * same one, then a free one takes the new counts when it is computed anew */
static struct {
    float a[240], b[180];          /* the stored lines' coordinates */
    uint16_t ga[240], gb[180];     /* the level each was computed at */
    int16_t ca[240], cb[180];      /* the screen's lines: which stored line each shows */
    float ia[240], ib[180];        /* where the screen's lines should be, this frame */
    float pa[240], pb[180];        /* their claims on this frame's work */
    uint8_t na[240], nb[180];      /* how many screen lines show each stored line */
    int16_t sa[240], sb[180];      /* the shown stored lines, by coordinate */
    uint32_t stamp[240], now;      /* (each stored line computed once in a pass) */
    int pk, pi;                    /* a line the budget cut short (1 a column, 2 a row; 0 none), resumed next */
    float pv;                      /* (its coordinate: resumed only if it is still where it should be) */
    uint16_t line[240];
    int built;
} dl;
#define deep_cache scratch.deepmu
static void deep_cache_frame(void);
static Ink fire(float u); /* (graphics.inc: the burning ship's colours) */
/* the sets: 2 the Mandelbrot set, 3 the Multibrot, 4 the burning ship */
static const float *dive_copy(int t)
{
    return deep.power == 3 ? dive_z3[t] : deep.power == 4 ? dive_ship[t] : dive_z2[t];
}
static int dive_count(void) { return deep.power == 3 ? DIVE_N3 : deep.power == 4 ? DIVE_NS : DIVE_N2; }
static float dive_home(void) { return deep.power == 3 ? 0 : deep.power == 4 ? -.5f : -.6f; } /* (the middle: x) */
static float dive_homey(void) { return deep.power == 4 ? -.45f : 0; }                        /* (... y) */
static float dive_s0(void) { return deep.power == 4 ? 1.6f : DIVE_S0; } /* (the whole set's half-width) */
static float dive_decades(int t) /* how deep a dive is: the copy's size, in decades */
{
    const float *m = dive_copy(t);
    return -.30103f * fract_log2(rootf(m[2] * m[2] + m[3] * m[3]));
}
/* the next copy, at a fork: the copies in order round the set as the screen shows them, one picked by the last key
 * played (its pitch class over the root, the twelve spread over them), or with no key in 8 s by the chord; not the
 * one just left (the next round instead) */
static int dive_pick(int prev)
{
    int n = dive_count(), order[64], m = 0;
    float ang[64];
    for (int i = 0; i < n; i++) {
        const float *c = dive_copy(i);
        float ax = c[0] - dive_home(), ay = c[1] - dive_homey();
        float X = ax * deep.cr + ay * deep.sr, Y = -ax * deep.sr + ay * deep.cr, A = anglef(Y, X);
        int k = m++;
        while (k > 0 && ang[k - 1] > A) ang[k] = ang[k - 1], order[k] = order[k - 1], k--;
        ang[k] = A;
        order[k] = i;
    }
    int deg = vis_keyage < 8 ? vis_keydeg : bound(cfg[CHORD], 0, 6) * 12 / 7;
    int i = deg * n / 12;
    return order[i] == prev ? order[(i + 1) % n] : order[i];
}
/* the view, from the copy and how far: the half-width shrinks evenly (in decades) from the whole set's to the
 * copy's; the centre goes from the set's middle to the copy's middle, keeping the copy where it was on the screen and
 * bringing it evenly to the centre; the turn, to the copy's */
static void dive_view(void)
{
    const float *m = dive_copy(deep.t);
    float H = dive_home(), HY = dive_homey(), a = rootf(m[2] * m[2] + m[3] * m[3]);
    float g = cam_pow2(fract_log2(a) * deep.u); /* |S|^u */
    float ex = m[0] + H * m[2] - HY * m[3], ey = m[1] + H * m[3] + HY * m[2]; /* the end: the copy's middle, N + S H */
    deep.s = dive_s0() * g;
    float k = g * (1 - deep.u);
    deep.cx = ex + (H - ex) * k;
    deep.cy = ey + (HY - ey) * k;
    deep.rot = deep.R; /* (no turn along a dive: the picture's rows and columns stay rows and columns) */
    deep.cr = vc(deep.rot);
    deep.sr = vs(deep.rot);
    { /* (a turn to another copy: from where the view was, gliding) */
        float k = deep.s * deep.og;
        deep.cx += k * (deep.ox * deep.cr - deep.oy * deep.sr);
        deep.cy += k * (deep.ox * deep.sr + deep.oy * deep.cr);
    }
    deep.A0 = deep.cx * deep.cr + deep.cy * deep.sr;
    deep.B0 = -deep.cx * deep.sr + deep.cy * deep.cr;
}
static void deep_swap_down(int t);
static void deep_swap_up(int t);
static void deep_init(int world)
{
    deep.world = world;
    deep.scene = cfg[SCENE];
    deep.power = world == 20 ? 3 : world == 12 ? 4 : 2;
    deep.t = (deep.scene * 5 + 3) % dive_count(); /* each scene its own start, halfway down a dive */
    deep.u = .45f;
    deep.sp = deep.lev = 0;
    deep.spin = deep.flow = 0;
    deep.lo = 0;
    deep.span = 30;
    deep.recolor = 1;
    deep.maxit = 128;
    for (int k = 0; k < 4; k++) deep.lv[k] = 0;
    deep.fade = 0;
    deep.R = 0;
    deep.gen = 1;
    deep.travel = deep.dir = deep.ox = deep.oy = deep.og = deep.gl = 0;
    deep.turned = 0;
    deep.keyseen = vis_keys;
    deep.init = 1;
    dl.built = 0;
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
    /* the music steers: tension sets the way (apart: in; settled: out; between: hovering), the music's business the
     * speed; silence drifts slowly in. Decades a second */
    float ten = vis_tension, act = vis_activity;
    float want = ten > .15f ? (ten - .15f) / .85f : ten < -.15f ? (ten + .15f) / .85f : 0;
    deep.dir += (want - deep.dir) * minf(1, dt / 2);
    float rate = .04f * (1 - act) + (.03f + .7f * act * act) * deep.dir;
    if (deep.u > .82f && vf(rate) < .15f) rate = deep.dir < 0 ? -.15f : .15f; /* (never hovering in a copy's dark body:
                                                                                * on through it, or back out) */
    (void)dz;
    float step = rate * dt * dive_pace(deep.u);
    deep.travel += step;
    /* a key early in a dive in: on toward the copy it picks, from where the view is (the same size, the centre
     * gliding over a second) */
    if (vis_keys != deep.keyseen) {
        deep.keyseen = vis_keys;
        if (deep.u < .3f && deep.dir >= 0 && !deep.turned) {
            int t2 = dive_pick(deep.t);
            if (t2 != deep.t) {
                float cx = deep.cx, cy = deep.cy;
                deep.u = deep.u * dive_decades(deep.t) / dive_decades(t2);
                deep.t = t2;
                deep.og = 0;
                dive_view();
                float dx = (cx - deep.cx) / deep.s, dy = (cy - deep.cy) / deep.s; /* (the same size: s kept) */
                deep.ox = dx * deep.cr + dy * deep.sr;
                deep.oy = -dx * deep.sr + dy * deep.cr;
                deep.og = 1;
                deep.gl = 2;
                deep.turned = 1;
            }
        }
    }
    deep.gl = maxf(0, deep.gl - dt);
    {
        float g = deep.gl / 2; /* (eased: the glide starts and ends slowly) */
        deep.og = g * g * (3 - 2 * g);
    }
    deep.u += step / dive_decades(deep.t);
    for (int i = 0; i < 4 && deep.u >= 1; i++) { /* the copy fills the view: it is the set; on into the next */
        float left = (deep.u - 1) * dive_decades(deep.t);
        if (deep.sp == DIVE_STK) {
            for (int k = 1; k < DIVE_STK; k++) deep.stk[k - 1] = deep.stk[k];
            deep.sp--;
        }
        deep.stk[deep.sp++] = (unsigned char)deep.t;
        dive_fade(deep.t, +1, 96 + (int)(36 * dive_copy(deep.t)[4]));
        deep_swap_down(deep.t); /* (the copy is the set: its picture carries on, in the set's own coordinates) */
        deep.t = dive_pick(deep.t);
        deep.u = left / dive_decades(deep.t);
        deep.keyseen = vis_keys;
        deep.turned = 0; /* (a glide under way goes on: its offset is on the screen, which a swap keeps) */
        deep.lev++;
        deep.recolor = 1;
    }
    for (int i = 0; i < 4 && deep.u < 0; i++) { /* out past the whole set: it is a copy in the set above */
        float left = deep.u * dive_decades(deep.t);
        int prev = deep.t;
        if (deep.sp > 0) deep.t = deep.stk[--deep.sp];
        else /* above where it started: a set above, the way the notes point (or the table's) */
            deep.t = dive_pick(prev);
        deep_swap_up(deep.t); /* (the set is a copy in the set above) */
        deep.u = 1 + left / dive_decades(deep.t);
        dive_fade(deep.t, -1, 96);
        deep.lev--;
        deep.recolor = 1;
    }
    deep.fade = maxf(0, deep.fade - dt / .6f);
    /* the colours flow with the music's motion */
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
    deep_cache_frame();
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
    int n = 0, lim = deep.maxit, three = deep.power == 3, ship = deep.power == 4, next = 8;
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
    if (deep.power == 2) { /* the main cardioid and the period-2 disc: inside, at once */
        float ax = cx - .25f, q = ax * ax + cy * cy;
        if (q * (q + ax) < .25f * cy * cy || (cx + 1) * (cx + 1) + cy * cy < .0625f) n = lim;
    }
    for (; n < lim; n++) {
        float tx;
        if (three) {
            float x2 = zx * zx, y2 = zy * zy;
            tx = zx * (x2 - 3 * y2) + cx;
            zy = zy * (3 * x2 - y2) + cy;
        } else if (ship) {
            float ax = vf(zx), ay = vf(zy);
            tx = ax * ax - ay * ay + cx;
            zy = 2 * ax * ay + cy;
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
/* ------------------------------------------------------------------- the picture, kept from frame to frame --- */
/* the smooth count at a point of the level's turned frame (a, b), coded: 0xFFFF inside, else (mu + 8) * 32 */
static uint16_t deep_cell(float a, float b)
{
    float cx = a * deep.cr - b * deep.sr, cy = a * deep.sr + b * deep.cr;
    float zx = 0, zy = 0, r2 = 0, qx = 0, qy = 0, eps = deep.s * 1e-4f;
    int n = 0, lim = deep.maxit, three = deep.power == 3, ship = deep.power == 4, next = 8;
    if (deep.power == 2) { /* the main cardioid and the period-2 disc: inside, at once */
        float ax = cx - .25f, q = ax * ax + cy * cy;
        if (q * (q + ax) < .25f * cy * cy || (cx + 1) * (cx + 1) + cy * cy < .0625f) {
            deep.iters++;
            return 0xFFFF;
        }
    }
    for (; n < lim; n++) {
        float tx;
        if (three) {
            float x2 = zx * zx, y2 = zy * zy;
            tx = zx * (x2 - 3 * y2) + cx;
            zy = zy * (3 * x2 - y2) + cy;
        } else if (ship) {
            float ax = vf(zx), ay = vf(zy);
            tx = ax * ax - ay * ay + cx;
            zy = 2 * ax * ay + cy;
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
    if (n >= lim) return 0xFFFF;
    float mu = n + 1 - fract_log2(maxf(1.0001f, .5f * fract_log2(r2))) * (three ? .63092975f : 1);
    return (uint16_t)clampf((mu + 8) * 32, 0, 65534);
}
static float deep_icol(int x) { return deep.A0 + deep.s * ((x + .5f - 120) / 120); }
static float deep_irow(int y) { return deep.B0 + deep.s * ((y + 20 + .5f - 110) / 120); }
static uint32_t deep_budget(void) /* (morph_budget: the app's share of it, /256, for its pictures a second) */
{
    return (deep.power == 3 ? DEEP_BUDGET20 : DEEP_BUDGET9) / 256u * (uint32_t)morph_budget;
}
/* the shown stored lines, sorted by coordinate (they are nearly sorted already) */
static int deep_sorted(const float *v, const uint8_t *n, int16_t *out, int len)
{
    int m = 0;
    for (int k = 0; k < len; k++) {
        if (!n[k]) continue;
        int i = m++;
        while (i > 0 && v[out[i - 1]] > v[k]) out[i] = out[i - 1], i--;
        out[i] = (int16_t)k;
    }
    return m;
}
/* each screen line takes the shown stored line nearest where it should be (both in order: a walk finds them) */
static void deep_nearest(const float *v, const int16_t *sorted, int m, const float *want, int16_t *pick, int len)
{
    int k = 0;
    for (int i = 0; i < len; i++) {
        while (k + 1 < m && vf(v[sorted[k + 1]] - want[i]) <= vf(v[sorted[k]] - want[i])) k++;
        pick[i] = sorted[k];
    }
}
static void deep_counts(void)
{
    for (int k = 0; k < 240; k++) dl.na[k] = 0;
    for (int k = 0; k < 180; k++) dl.nb[k] = 0;
    for (int x = 0; x < 240; x++) dl.na[dl.ca[x]]++;
    for (int y = 0; y < 180; y++) dl.nb[dl.cb[y]]++;
}
/* screen column x computed anew where it should be, into its own stored column (a free one if it shares), at every
 * shown stored row: all of it, or nothing if the frame's budget runs out on the way */
static int deep_col(int x)
{
    int k = dl.ca[x];
    if (dl.na[k] > 1)
        for (k = 0; k < 240 && dl.na[k]; k++) {
        }
    float a = dl.ia[x];
    if (!(dl.pk == 1 && dl.pi == x && dl.pv == a)) dl.now++; /* (else on from where it was cut short) */
    for (int y = 0; y < 180; y++) {
        int r = dl.cb[y];
        if (dl.stamp[r] == dl.now) continue;
        if (deep.iters > deep_budget()) {
            dl.pk = 1, dl.pi = x, dl.pv = a;
            return 0;
        }
        dl.stamp[r] = dl.now;
        dl.line[r] = deep_cell(a, dl.b[r]);
    }
    dl.pk = 0;
    dl.now++;
    for (int y = 0; y < 180; y++) {
        int r = dl.cb[y];
        if (dl.stamp[r] == dl.now) continue;
        dl.stamp[r] = dl.now;
        deep_cache[r][k] = dl.line[r];
    }
    dl.na[dl.ca[x]]--;
    dl.na[k]++;
    dl.ca[x] = (int16_t)k;
    dl.a[k] = a;
    dl.ga[k] = (uint16_t)deep.gen;
    return 1;
}
static int deep_rowline(int y)
{
    int k = dl.cb[y];
    if (dl.nb[k] > 1)
        for (k = 0; k < 180 && dl.nb[k]; k++) {
        }
    float b = dl.ib[y];
    if (!(dl.pk == 2 && dl.pi == y && dl.pv == b)) dl.now++;
    for (int x = 0; x < 240; x++) {
        int c = dl.ca[x];
        if (dl.stamp[c] == dl.now) continue;
        if (deep.iters > deep_budget()) {
            dl.pk = 2, dl.pi = y, dl.pv = b;
            return 0;
        }
        dl.stamp[c] = dl.now;
        dl.line[c] = deep_cell(dl.a[c], b);
    }
    dl.pk = 0;
    dl.now++;
    for (int x = 0; x < 240; x++) {
        int c = dl.ca[x];
        if (dl.stamp[c] == dl.now) continue;
        dl.stamp[c] = dl.now;
        deep_cache[k][c] = dl.line[c];
    }
    dl.nb[dl.cb[y]]--;
    dl.nb[k]++;
    dl.cb[y] = (int16_t)k;
    dl.b[k] = b;
    dl.gb[k] = (uint16_t)deep.gen;
    return 1;
}
/* a screen line's claim on this frame's work: how far its stored line is from where it should be (in pixels), the
 * old level's first; every 4th line before every 2nd before the rest (coarse to fine) */
static float deep_claim(float have, float want, int gen, int i)
{
    float px = deep.s / 120, e = vf(have - want) / px;
    if (gen != deep.gen) e = 1000;
    else if (e < .01f) return 0;
    return e * ((i & 3) == 0 ? 4 : (i & 1) == 0 ? 2 : 1);
}
static void deep_cache_frame(void)
{
    for (int x = 0; x < 240; x++) dl.ia[x] = deep_icol(x);
    for (int y = 0; y < 180; y++) dl.ib[y] = deep_irow(y);
    if (!dl.built) { /* the first picture: every 4th count of every 4th line, shown for its neighbours too (then
                      * refined) */
        for (int x = 0; x < 240; x++) dl.a[x] = dl.ia[x], dl.ga[x] = (uint16_t)deep.gen, dl.ca[x] = (int16_t)(x & ~3);
        for (int y = 0; y < 180; y++) dl.b[y] = dl.ib[y], dl.gb[y] = (uint16_t)deep.gen, dl.cb[y] = (int16_t)(y & ~3);
        for (int y = 0; y < 180; y += 4)
            for (int x = 0; x < 240; x += 4) deep_cache[y][x] = deep_cell(dl.a[x], dl.b[y]);
        for (int k = 0; k < 240; k++) dl.stamp[k] = 0;
        dl.now = 0;
        dl.pk = 0;
        dl.built = 1;
        deep.iters = 0; /* (that picture's cost is its own: the budget is the frames') */
    }
    /* the picture moved: each screen line to the stored line nearest where it should be now */
    deep_counts();
    int ma = deep_sorted(dl.a, dl.na, dl.sa, 240), mb = deep_sorted(dl.b, dl.nb, dl.sb, 180);
    deep_nearest(dl.a, dl.sa, ma, dl.ia, dl.ca, 240);
    deep_nearest(dl.b, dl.sb, mb, dl.ib, dl.cb, 180);
    deep_counts();
    /* the stalest lines anew, as far as the budget goes */
    for (int x = 0; x < 240; x++) dl.pa[x] = deep_claim(dl.a[dl.ca[x]], dl.ia[x], dl.ga[dl.ca[x]], x);
    for (int y = 0; y < 180; y++) dl.pb[y] = deep_claim(dl.b[dl.cb[y]], dl.ib[y], dl.gb[dl.cb[y]], y);
    if (dl.pk == 1 && dl.pa[dl.pi] > 0) dl.pa[dl.pi] = 1e9f; /* (the line cut short: first) */
    else if (dl.pk == 2 && dl.pb[dl.pi] > 0) dl.pb[dl.pi] = 1e9f;
    else dl.pk = 0;
    for (;;) {
        float best = 0;
        int bi = -1, row = 0;
        for (int x = 0; x < 240; x++)
            if (dl.pa[x] > best) best = dl.pa[x], bi = x, row = 0;
        for (int y = 0; y < 180; y++)
            if (dl.pb[y] > best) best = dl.pb[y], bi = y, row = 1;
        if (bi < 0) break;
        if (!(row ? deep_rowline(bi) : deep_col(bi))) break; /* (the budget spent) */
        if (row) dl.pb[bi] = 0;
        else dl.pa[bi] = 0;
    }
}
static void deep_swap_down(int t) /* copy t fills the view and becomes the set: c' = (c - N) / S */
{
    const float *m = dive_copy(t);
    float S = rootf(m[2] * m[2] + m[3] * m[3]);
    float NA = m[0] * deep.cr + m[1] * deep.sr, NB = -m[0] * deep.sr + m[1] * deep.cr;
    for (int x = 0; x < 240; x++) dl.a[x] = (dl.a[x] - NA) / S;
    for (int y = 0; y < 180; y++) dl.b[y] = (dl.b[y] - NB) / S;
    deep.R -= anglef(m[3], m[2]);
    deep.cr = vc(deep.R);
    deep.sr = vs(deep.R);
    deep.gen++;
}
static void deep_swap_up(int t) /* the set becomes copy t in the set above: c = N + S c' */
{
    const float *m = dive_copy(t);
    float S = rootf(m[2] * m[2] + m[3] * m[3]);
    deep.R += anglef(m[3], m[2]);
    deep.cr = vc(deep.R);
    deep.sr = vs(deep.R);
    float NA = m[0] * deep.cr + m[1] * deep.sr, NB = -m[0] * deep.sr + m[1] * deep.cr;
    for (int x = 0; x < 240; x++) dl.a[x] = NA + S * dl.a[x];
    for (int y = 0; y < 180; y++) dl.b[y] = NB + S * dl.b[y];
    deep.gen++;
}
/* the colours: a count over its range (u), banded on a log scale (the far field slow, the edge's bands close), flowing;
 * the edge bright, the far field darker but never empty. pal: added to the palette's place */
static Ink deep_ink(float u, float c, float pal)
{
    float v = fract_log2(1 + u) * 1.6f + .14f * c + deep.flow + .5f * (deep.scene & 2);
    if (deep.power == 4) v = .12f + .38f * sat(fract_log2(1 + u) * .7f) + .14f * c + .3f * deep.flow;
    /* (the ship: one smooth gradient, no bands: its far field is noise, which bands would turn to confetti) */
    Ink col = deep.power == 4 ? fire(v + pal) : fract_palette(v + pal, deep.scene & 1);
    float gain = .45f + .55f * sat(u * .8f);
    return light(col, gain * (.88f + .12f * vc(u * 18.849556f)));
}
static Ink deep_inside(float c)
{
    return light(fract_palette(.62f + .15f * c + music_chord() * .5f, deep.scene & 1), .08f);
}
/* A row of the picture, from the kept counts: the branches' bends move where each pixel is read (a few pixels),
 * the old level's lines (just after a swap) in that level's colours until they are computed anew */
static void deep_row(int y, int tick, float c, float f, uint16_t *out)
{
    (void)tick;
    int yy = y - 20;
    if (yy < 0 || yy >= 180 || !dl.built) {
        for (int x = 0; x < 240; x++) out[x] = 0;
        return;
    }
    uint16_t inpx = pack(light(deep_inside(c), f));
    float Y = (y + .5f - 110) / 120;
    for (int x = 0, o = 0, step = morph_step; x < 240; x += step, o++) { /* (morph_step: every step-th, compact) */
        if (morph_need && !morph_need[x]) continue;
        float X = (x + .5f - 120) / 120, dx = 0, dy = 0;
        for (int r = 0; r < 4; r++) { /* the regions' bends: the branches passing there move */
            float ax = X - deep.bend[r][0], ay = Y - deep.bend[r][1], w = 1 / (1 + 8 * (ax * ax + ay * ay));
            dx += w * deep.bend[r][2];
            dy += w * deep.bend[r][3];
        }
        /* read between pixels (a bend glides, it does not step): the counts blended from the four around, or the
         * nearest if any of them is inside */
        float fx = x + dx * 120, fy = yy + dy * 120;
        fx = clampf(fx, 0, 238.999f);
        fy = clampf(fy, 0, 178.999f);
        int sx = (int)fx, sy = (int)fy;
        float ax = fx - sx, ay = fy - sy;
        int c0 = dl.ca[sx], c1 = dl.ca[sx + 1], r0 = dl.cb[sy], r1 = dl.cb[sy + 1];
        uint16_t q00 = deep_cache[r0][c0], q01 = deep_cache[r0][c1], q10 = deep_cache[r1][c0], q11 = deep_cache[r1][c1];
        int kc = ax < .5f ? c0 : c1, kr = ay < .5f ? r0 : r1;
        deep.px++;
        float mu;
        if (q00 == 0xFFFF || q01 == 0xFFFF || q10 == 0xFFFF || q11 == 0xFFFF) {
            uint16_t q = deep_cache[kr][kc];
            if (q == 0xFFFF) {
                deep.inside++;
                out[o] = inpx;
                continue;
            }
            mu = q * (1.f / 32) - 8;
        } else {
            float top = q00 + (q01 - (float)q00) * ax, bot = q10 + (q11 - (float)q10) * ax;
            mu = (top + (bot - top) * ay) * (1.f / 32) - 8;
        }
        int old = dl.ga[kc] != deep.gen && dl.gb[kr] != deep.gen;
        if (!old && (x & 3) == 0 && (yy & 3) == 0) {
            if (mu < deep.mulo) deep.mulo = mu;
            deep.musum += mu;
            deep.mun++;
        }
        float u = old ? maxf(0, (mu - deep.olo) / deep.ospan) : maxf(0, (mu - deep.lo) / deep.span);
        out[o] = pack(light(deep_ink(u, c, 0), f));
    }
}
