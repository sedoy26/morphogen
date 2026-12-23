/* DEEP: the Mandelbrot set (z^2 + c) and the Multibrot (z^3 + c), zoomed into for as long as the notes say.
 * Included by graphics.inc.
 *
 * No two depths look alike here: the decorations change all the way down. A float32 picture runs out at 1e-6; this
 * one keeps going to ~1e-11. The centre is held to ~48 bits as a pair of floats (exact sums and products, Dekker:
 * needs no fused multiply-add, which the device build turns off and the pragma below turns off here). One orbit, at
 * the centre, is iterated at that precision each frame; every pixel then iterates only its small difference from it,
 * in plain floats (perturbation), and takes the full value back as its own difference whenever that is smaller
 * (rebasing: no glitches, one reference).
 *
 * The camera goes by the picture it drew: each cell of the last frame counts its pixels near the set's edge (within
 * 1.5 pixels, by the distance estimate), inside, and its edge pixels' centre. It travels to a target point on the
 * edge (held in the set's coordinates, so it does not jump), picked where the edge is and the way the notes point;
 * zooms in only while the middle of the view is on the edge; zooms out by itself when the view holds no edge. */
#if defined __clang__
#pragma clang fp contract(off)
#endif
typedef struct {
    float h, l;
} dsf;
static dsf ds_norm(float h, float l)
{
    float s = h + l;
    return (dsf){s, l - (s - h)};
}
static dsf ds_sum(float a, float b) /* a + b exactly */
{
    float s = a + b, v = s - a;
    return (dsf){s, (a - (s - v)) + (b - v)};
}
static dsf ds_prod(float a, float b) /* a * b exactly */
{
    float p = a * b, t = 4097.f * a, ah = t - (t - a), al = a - ah;
    t = 4097.f * b;
    float bh = t - (t - b), bl = b - bh;
    return (dsf){p, ((ah * bh - p) + ah * bl + al * bh) + al * bl};
}
static dsf ds_add(dsf a, dsf b)
{
    dsf s = ds_sum(a.h, b.h), t = ds_sum(a.l, b.l);
    s = ds_norm(s.h, s.l + t.h);
    return ds_norm(s.h, s.l + t.l);
}
static dsf ds_mul(dsf a, dsf b)
{
    dsf p = ds_prod(a.h, b.h);
    return ds_norm(p.h, p.l + (a.h * b.l + a.l * b.h));
}
static dsf ds_addf(dsf a, float b) { return ds_add(a, (dsf){b, 0}); }

#define DEEP_N 2048         /* the reference orbit's length at most, and the iterations' */
#define DEEP_LAND .012f    /* after a dive, the view glides on to the scenes' start scale in the copy */
#define DEEP_SMIN 2e-11f    /* the half-width the centre's precision allows (a pixel 1e-13, the centre to 4e-15) */
#define DEEP_BUDGET 70.f  /* iterations a pixel, on average, at most */
#define DEEP_DIVE 1e-3f   /* deeper than this, the camera dives into a minibrot nearby */
#define DEEP_CW 16          /* the cells the picture is judged by: 16 x 12 of 15 x 15 pixels */
#define DEEP_CH 12
static float deep_zr[DEEP_N + 1] MORPH_POOL;
static float deep_zi[DEEP_N + 1] MORPH_POOL;
static struct {
    dsf cx, cy;                   /* the centre */
    float s, rot, cr, sr;         /* the half-width, the turn */
    float vx, vy;                 /* the travel, half-widths a second (screen) */
    float mx, my;                 /* its way, remembered (unit-ish, eased over seconds) */
    dsf tx, ty;                   /* the target on the edge */
    int has_t;
    float hx, hy, go;             /* the way the notes point (up positive), how much they lead */
    float lv[4];                  /* the four regions' bends */
    float lo, span;               /* the escape counts' range, for the colours (smoothed) */
    /* endless: the minibrot dived into (its nucleus, its size and turn as one complex number), the ones above */
    int lev, diving, sp, recn, recolor, dperiod, landing;
    float lx, ly;                 /* (landing: where, in the copy become the set) */
    int rec[16];                  /* the centre's orbit: the steps where it came closest to 0 yet (periods) */
    dsf nx, ny, gx, gy;           /* (g: where the dive aims: the nucleus) */
    float szx, szy, divefrom, searchage;
    struct {
        dsf x, y;
        float szx, szy;
    } stk[8];
    int maxit, refn, power, scene, world, n0;
    float sa[6];        /* the shared steps' cubic (a, b, c), complex */
    float cost;         /* the last picture's iterations a pixel */
    uint32_t iters, px;
    /* the last frame, by cell */
    uint16_t tot[DEEP_CW * DEEP_CH], edge[DEEP_CW * DEEP_CH], in[DEEP_CW * DEEP_CH], und[DEEP_CW * DEEP_CH];
    float ex[DEEP_CW * DEEP_CH], ey[DEEP_CW * DEEP_CH], it[DEEP_CW * DEEP_CH]; /* it: iterations spent */
    float ix[DEEP_CW * DEEP_CH], iy[DEEP_CW * DEEP_CH]; uint16_t inx[DEEP_CW * DEEP_CH]; /* computed inside pixels */
    float mulo, musum;
    int mun, hit, escmax, late;
    float bend[4][4];             /* each region: its centre (screen), its push (world, in half-widths) */
    /* what the tests read */
    float edgefrac, lostv, midv, dzv;
} deep = {.world = -1};

/* each scene's first view: its own corner of the set (seahorse valley, elephant valley, the antenna's minibrot, the
 * triple spirals, ...); the Multibrot's likewise */
static const float deep_start[2][8][3] = { /* found by a search: busy with edge, cheap to draw (tools: offline) */
    {{.16259f, -.63937f, .01f}, {-.38359f, .66578f, .01f}, {-.12994f, -.98447f, .01f}, {.27011f, .60995f, .01f},
     {-1.23707f, -.16356f, .01f}, {-.06364f, .88148f, .01f}, {-.36040f, -.66289f, .01f}, {-.72111f, .34173f, .01f}},
    {{.63577f, -.29594f, .01f}, {-.36032f, .73844f, .01f}, {.40657f, -.70791f, .01f}, {-.26024f, 1.05861f, .01f},
     {.27006f, -.98447f, .01f}, {.25086f, .76326f, .01f}, {.57128f, .64204f, .01f}, {.55181f, -.11681f, .01f}}};

static void deep_step(dsf *zx, dsf *zy, dsf cx, dsf cy) /* z = z^d + c, to the double precision */
{
    dsf nx, ny;
    if (deep.power == 3) { /* (x + iy)^3 = x^3 - 3xy^2 + i(3x^2y - y^3) */
        dsf x2 = ds_mul(*zx, *zx), y2 = ds_mul(*zy, *zy);
        dsf a = ds_add(x2, ds_mul((dsf){-3, 0}, y2)), b = ds_add(ds_mul((dsf){3, 0}, x2), (dsf){-y2.h, -y2.l});
        nx = ds_add(ds_mul(*zx, a), cx);
        ny = ds_add(ds_mul(*zy, b), cy);
    } else {
        dsf xy = ds_mul(*zx, *zy), y2 = ds_mul(*zy, *zy);
        nx = ds_add(ds_add(ds_mul(*zx, *zx), (dsf){-y2.h, -y2.l}), cx);
        ny = ds_add(ds_add(xy, xy), cy);
    }
    *zx = nx;
    *zy = ny;
}
static void deep_dz(float zx, float zy, float *dx, float *dy) /* the derivative's step: f'(z) d + 1 */
{
    float fx = 2 * zx, fy = 2 * zy;
    if (deep.power == 3) fx = 3 * (zx * zx - zy * zy), fy = 6 * zx * zy;
    float nx = fx * *dx - fy * *dy + 1;
    *dy = fx * *dy + fy * *dx;
    *dx = nx;
}
/* the nucleus of period p nearest the point given (Newton's method on f^p(0) = 0, to the double precision) */
static int deep_nucleus(int p, dsf *ox, dsf *oy, float tol)
{
    dsf cx = *ox, cy = *oy;
    for (int it = 0; it < 16; it++) {
        dsf zx = {0, 0}, zy = {0, 0};
        float dx = 0, dy = 0;
        for (int j = 0; j < p; j++) {
            deep_dz(zx.h, zy.h, &dx, &dy);
            deep_step(&zx, &zy, cx, cy);
            if (zx.h * zx.h + zy.h * zy.h > 1e4f || dx * dx + dy * dy > 1e34f) return 0;
        }
        float zxf = zx.h + zx.l, zyf = zy.h + zy.l, den = dx * dx + dy * dy;
        if (!(den > 0)) return 0;
        float sx = (zxf * dx + zyf * dy) / den, sy = (zyf * dx - zxf * dy) / den;
        cx = ds_addf(cx, -sx);
        cy = ds_addf(cy, -sy);
        if (sx * sx + sy * sy < tol * tol) {
            *ox = cx;
            *oy = cy;
            return 1;
        }
    }
    return 0;
}
static void deep_csqrt(float a, float b, float *x, float *y)
{
    float r = rootf(a * a + b * b);
    *x = rootf(maxf(0, (r + a) * .5f));
    *y = rootf(maxf(0, (r - a) * .5f)) * (b < 0 ? -1 : 1);
}
/* the minibrot's size and turn: near its nucleus n, c = n + size c' maps the whole set onto it. With
 * l_m = f'(z_1) .. f'(z_m), L = l_(p-1), b = 1/l_0 + .. + 1/l_(p-1): size = 1 / (b L^(d/(d-1))) (the renormalised
 * map z^d + c'; for d = 2, Heiland-Allen's estimate) */
static void deep_size(int p, dsf cx, dsf cy, float *sx, float *sy)
{
    dsf zx = {0, 0}, zy = {0, 0};
    float lx = 1, ly = 0, bx = 1, by = 0;
    deep_step(&zx, &zy, cx, cy); /* z_1 = c */
    for (int j = 1; j < p; j++) {
        float x = zx.h + zx.l, y = zy.h + zy.l, fx = 2 * x, fy = 2 * y;
        if (deep.power == 3) fx = 3 * (x * x - y * y), fy = 6 * x * y;
        float nx = fx * lx - fy * ly;
        ly = fx * ly + fy * lx;
        lx = nx;
        float m = lx * lx + ly * ly;
        bx += lx / m;
        by -= ly / m;
        deep_step(&zx, &zy, cx, cy);
    }
    float px = lx * lx - ly * ly, py = 2 * lx * ly; /* L^2 */
    if (deep.power == 3) { /* L^1.5 */
        float qx, qy;
        deep_csqrt(lx, ly, &qx, &qy);
        px = lx * qx - ly * qy;
        py = lx * qy + ly * qx;
    }
    float dx = bx * px - by * py, dy = bx * py + by * px, m = dx * dx + dy * dy;
    *sx = dx / m;
    *sy = -dy / m;
}
static void deep_reference(void) /* the centre's orbit, to the double precision, kept as floats */
{
    dsf zx = {0, 0}, zy = {0, 0};
    int n = 0;
    deep_zr[0] = deep_zi[0] = 0;
    for (; n < deep.maxit; n++) {
        deep_step(&zx, &zy, deep.cx, deep.cy);
        deep_zr[n + 1] = zx.h + zx.l;
        deep_zi[n + 1] = zy.h + zy.l;
        if (zx.h * zx.h + zy.h * zy.h > 65536) {
            n++;
            break;
        }
    }
    deep.refn = n; /* Z_0 .. Z_refn are valid */
    /* the steps where the orbit comes nearer 0 than ever before: the periods of the minibrots nearby */
    float near = 1e30f;
    deep.recn = 0;
    for (int j = 1; j < n; j++) {
        float m = deep_zr[j] * deep_zr[j] + deep_zi[j] * deep_zi[j];
        if (m < near) {
            near = m;
            if (deep.recn == 16) {
                for (int i = 1; i < 16; i++) deep.rec[i - 1] = deep.rec[i];
                deep.recn--;
            }
            deep.rec[deep.recn++] = j;
        }
    }
    /* the iterations every pixel shares: while the orbit's difference is a cubic in the pixel's offset u (in
     * half-widths: |u| <= 1.5), d_k = a u + b u^2 + c u^3, the pixels start from it at step n0. Valid while the
     * cubic's last term is below a thousandth of a pixel's step, a / 120 */
    float ax = 0, ay = 0, bx = 0, by = 0, cx = 0, cy = 0;
    int k = 0, lim = deep.refn - 1;
    for (; k < lim; k++) {
        float Zx = deep_zr[k], Zy = deep_zi[k], na, nb, nc, nd, ne, nf;
        if (deep.power == 3) {
            float Px = 3 * (Zx * Zx - Zy * Zy), Py = 6 * Zx * Zy; /* 3Z^2 */
            float a2x = ax * ax - ay * ay, a2y = 2 * ax * ay;
            na = Px * ax - Py * ay + deep.s;
            nb = Px * ay + Py * ax;
            nc = Px * bx - Py * by + 3 * (Zx * a2x - Zy * a2y);
            nd = Px * by + Py * bx + 3 * (Zx * a2y + Zy * a2x);
            float abx = ax * bx - ay * by, aby = ax * by + ay * bx;
            ne = Px * cx - Py * cy + 6 * (Zx * abx - Zy * aby) + (a2x * ax - a2y * ay);
            nf = Px * cy + Py * cx + 6 * (Zx * aby + Zy * abx) + (a2x * ay + a2y * ax);
        } else {
            na = 2 * (Zx * ax - Zy * ay) + deep.s;
            nb = 2 * (Zx * ay + Zy * ax);
            nc = 2 * (Zx * bx - Zy * by) + ax * ax - ay * ay;
            nd = 2 * (Zx * by + Zy * bx) + 2 * ax * ay;
            ne = 2 * (Zx * cx - Zy * cy) + 2 * (ax * bx - ay * by);
            nf = 2 * (Zx * cy + Zy * cx) + 2 * (ax * by + ay * bx);
        }
        float c2 = ne * ne + nf * nf, a2 = na * na + nb * nb;
        if (c2 * 11.39f * 1e6f * 14400 > a2 || !(a2 < 1e30f)) break; /* |c| 1.5^3 > 1e-3 |a| / 120 */
        ax = na, ay = nb, bx = nc, by = nd, cx = ne, cy = nf;
    }
    deep.n0 = k;
    deep.sa[0] = ax, deep.sa[1] = ay, deep.sa[2] = bx, deep.sa[3] = by, deep.sa[4] = cx, deep.sa[5] = cy;
}

static void deep_screen(float x, float y, float *X, float *Y) /* a pixel's place, in half-widths */
{
    *X = (x + .5f - 120) / 120;
    *Y = (y + .5f - 110) / 120;
}
static void deep_offset(float X, float Y, float *wx, float *wy) /* screen (half-widths) -> the set, from the centre */
{
    *wx = deep.s * (X * deep.cr - Y * deep.sr);
    *wy = deep.s * (X * deep.sr + Y * deep.cr);
}
static void deep_unoffset(float wx, float wy, float *X, float *Y) /* the set (from the centre) -> screen */
{
    float a = wx / deep.s, b = wy / deep.s;
    *X = a * deep.cr + b * deep.sr;
    *Y = -a * deep.sr + b * deep.cr;
}

static void deep_init(int world)
{
    deep.world = world;
    deep.scene = cfg[SCENE];
    deep.power = world == 20 ? 3 : 2;
    const float *st = deep_start[deep.power == 3][deep.scene & 7];
    deep.cx = (dsf){st[0], 0};
    deep.cy = (dsf){st[1], 0};
    deep.s = st[2];
    deep.rot = 0;
    deep.vx = deep.vy = deep.mx = deep.my = 0;
    deep.has_t = 0;
    deep.hx = 0;
    deep.hy = 1;
    deep.go = 0;
    deep.lo = 0;
    deep.span = 40;
    deep.lev = deep.diving = deep.sp = deep.recn = deep.landing = 0;
    deep.searchage = 0;
    deep.recolor = 1;
    deep.maxit = 400;
    for (int k = 0; k < 4; k++) deep.lv[k] = 0;
    for (int i = 0; i < DEEP_CW * DEEP_CH; i++) deep.tot[i] = deep.edge[i] = deep.in[i] = deep.und[i] = 0;
    deep.mun = 0;
    deep.edgefrac = 1;
    deep.lostv = 0;
}

/* how good a place on the edge is to go to: busy (its cell's share of edge, squared: a lone line loses), cheap,
 * not inside; with the notes leading, ahead (0.35 .. 1.1 half-widths), the way they point and the way it went */
static float deep_score(float X, float Y, int i, const float *sc, float ux, float uy, float firm, float go, float ml,
                        float dmin)
{
    float t = deep.tot[i] > 0 ? deep.tot[i] : 1, d = rootf(X * X + Y * Y) + 1e-4f;
    float costly = deep.it[i] / t / DEEP_BUDGET;
    float v = sc[i] * sc[i] * rootf(sc[i]) * (1 - .6f * (deep.in[i] + deep.und[i]) / t) / (1 + costly * costly);
    float near = 1 / (1 + 4 * d * d);
    float along = (X * ux + Y * uy) / d, went = ml > .2f ? (X * deep.mx + Y * deep.my) / (d * ml) : 0;
    float ahead = (d > dmin && d < 1.2f) * (.3f + d) * (1 + 6 * firm * maxf(0, along) + 4 * maxf(0, went)) *
                  (1 - .9f * firm * maxf(0, -along)) * (1 - .9f * maxf(0, -went));
    return v * ((1 - go) * near + go * ahead);
}
/* the frame: read the last picture, steer, zoom, iterate the new centre's orbit */
static void deep_frame(int world, float dt, float dz)
{
    if (world != deep.world || cfg[SCENE] != deep.scene) deep_init(world);
    /* the last picture: its edge, its inside, by cell */
    float best = 0, all = 0, inn = 0, cnt = 0, mid = 0, midn = 0, midin = 0;
    float sc[DEEP_CW * DEEP_CH];
    for (int i = 0; i < DEEP_CW * DEEP_CH; i++) {
        float t = deep.tot[i] > 0 ? deep.tot[i] : 1;
        sc[i] = deep.edge[i] / t;
        all += deep.edge[i];
        inn += deep.in[i];
        cnt += deep.tot[i];
        int cx = i % DEEP_CW, cy = i / DEEP_CW;
        if (cx >= 6 && cx <= 9 && cy >= 4 && cy <= 7) mid += deep.edge[i], midin += deep.in[i], midn += deep.tot[i];
        if (sc[i] > best) best = sc[i];
    }
    int fresh = cnt < 100; /* nothing drawn yet */
    float edgefrac = fresh ? 1 : all / cnt, infrac = fresh ? 0 : inn / cnt;
    float midedge = midn > 0 ? mid / midn : 1, midinf = midn > 0 ? midin / midn : 0;
    deep.edgefrac = edgefrac;
    deep.midv = midedge;
    /* lost: no edge to speak of, or all inside */
    float lost = fresh ? 0 : clampf(1 - (edgefrac - .001f) / .005f, 0, 1);
    lost = maxf(lost, fresh ? 0 : clampf((infrac - .75f) / .2f, 0, 1));
    deep.lostv = lost;

    /* the notes: the way (pitch: left .. right; the tune rising: up, falling: down), how much they lead */
    /* (the key's place, and the tune's trend over its last notes: one step against it does not turn the view) */
    deep.hx += (vis_navp - deep.hx) * minf(1, dt / .8f);
    deep.hy += (vis_navtrend - deep.hy) * minf(1, dt / .8f);
    float hl = rootf(deep.hx * deep.hx + deep.hy * deep.hy) + 1e-6f, ux = deep.hx / hl, uy = -deep.hy / hl; /* screen: y down */
    float firm = minf(1, hl / .3f); /* how clearly they point */
    float go = clampf(1 - (vis_zoomhold - 3) / 2.5f, 0, 1);
    deep.go += (go - deep.go) * minf(1, dt / .5f);

    /* endless: deep down, find the minibrot nearby (the smallest still above the floor, within the view's reach)
     * and dive into it; filling the view it becomes the whole set, and the dive goes on in its coordinates */
    deep.searchage += dt;
    if (!deep.diving && deep.s < DEEP_DIVE && dz > 0 && deep.searchage > .5f) {
        /* the minibrots near the view: at the centre and ahead (the way the notes point), each point's orbit's
         * closest passes by 0 give the periods; the deepest whose minibrot is still above the floor, near */
        deep.searchage = 0;
        float best = 0, sx[6] = {0, .6f * ux}, sy[6] = {0, .6f * uy};
        int ns = 2, budget = 16; /* (Newton's tries in all) */
        for (int pass = 0; pass < 4; pass++) { /* and the edge points of the four busiest cells */
            float bv = 0;
            int bi = -1;
            for (int i = 0; i < DEEP_CW * DEEP_CH; i++) {
                int taken = 0;
                for (int q = 2; q < ns; q++)
                    taken |= vf(sx[q] - (deep.ex[i] / maxf(1, deep.edge[i]) + .5f - 120) / 120) < 1e-4f;
                if (deep.edge[i] >= 3 && !taken && sc[i] > bv) bv = sc[i], bi = i;
            }
            if (bi < 0) break;
            sx[ns] = (deep.ex[bi] / deep.edge[bi] + .5f - 120) / 120;
            sy[ns++] = (deep.ey[bi] / deep.edge[bi] + .5f - 110) / 120;
        }
        for (int k = 0; k < ns && budget > 0; k++) {
            float wx = 0, wy = 0;
            deep_offset(sx[k], sy[k], &wx, &wy);
            dsf px = ds_addf(deep.cx, wx), py = ds_addf(deep.cy, wy), zx = {0, 0}, zy = {0, 0};
            int rec[24], nrec = 0;
            float nearest = 1e30f;
            for (int p = 1; p <= 1024 && p <= deep.maxit * 2; p++) {
                deep_step(&zx, &zy, px, py);
                float m = zx.h * zx.h + zy.h * zy.h;
                if (m > 4) break;
                if (m < nearest) {
                    nearest = m;
                    if (nrec == 24) {
                        for (int r = 1; r < 24; r++) rec[r - 1] = rec[r];
                        nrec--;
                    }
                    rec[nrec++] = p;
                }
            }
            for (int r = nrec - 1; r >= 0 && budget > 0; r--) {
                int p = rec[r];
                dsf nx = px, ny = py;
                budget--;
                if (!deep_nucleus(p, &nx, &ny, deep.s * 1e-6f)) continue;
                float szx, szy;
                deep_size(p, nx, ny, &szx, &szy);
                float sz = rootf(szx * szx + szy * szy);
                if (!(sz == sz) || sz < 3 * DEEP_SMIN) continue; /* below the floor: one nearer the top */
                if (sz > .05f * deep.s) break;                  /* as big as the view: none deep enough here */
                dsf ox = ds_add(nx, (dsf){-deep.cx.h, -deep.cx.l}), oy = ds_add(ny, (dsf){-deep.cy.h, -deep.cy.l});
                float d = rootf((ox.h + ox.l) * (ox.h + ox.l) + (oy.h + oy.l) * (oy.h + oy.l)) / deep.s;
                float v = (d < 1.5f) * (k == 1 ? 1.3f : 1) / (1 + d);
                if (v > best) {
                    best = v;
                    deep.diving = 1;
                    deep.nx = nx;
                    deep.ny = ny;
                    deep.dperiod = p;
                    deep.gx = nx;
                    deep.gy = ny;
                    deep.szx = szx;
                    deep.szy = szy;
                    deep.divefrom = deep.s;
                }
                break;
            }
        }
    }
    if (deep.diving && deep.s > deep.divefrom * 4) deep.diving = 0; /* zoomed back out: off it */
    float divedist = 0;
    if (deep.diving) {
        float sz = rootf(deep.szx * deep.szx + deep.szy * deep.szy);
        dsf ox = ds_add(deep.nx, (dsf){-deep.cx.h, -deep.cx.l}), oy = ds_add(deep.ny, (dsf){-deep.cy.h, -deep.cy.l});
        float dx = ox.h + ox.l, dy = oy.h + oy.l;
        dsf gx = ds_add(deep.gx, (dsf){-deep.cx.h, -deep.cx.l}), gy = ds_add(deep.gy, (dsf){-deep.cy.h, -deep.cy.l});
        divedist = rootf((gx.h + gx.l) * (gx.h + gx.l) + (gy.h + gy.l) * (gy.h + gy.l)) / deep.s;
        if (deep.s < 1.2f * sz && divedist < .3f) { /* the minibrot fills the view: it is the whole set now */
            float m2 = deep.szx * deep.szx + deep.szy * deep.szy, ex = -dx, ey = -dy; /* (the centre from it) */
            if (deep.sp == 8) {
                for (int i = 1; i < 8; i++) deep.stk[i - 1] = deep.stk[i];
                deep.sp--;
            }
            deep.stk[deep.sp].x = deep.nx;
            deep.stk[deep.sp].y = deep.ny;
            deep.stk[deep.sp].szx = deep.szx;
            deep.stk[deep.sp].szy = deep.szy;
            deep.sp++;
            deep.cx = (dsf){(ex * deep.szx + ey * deep.szy) / m2, 0};
            deep.cy = (dsf){(ey * deep.szx - ex * deep.szy) / m2, 0};
            deep.s /= sz;
            deep.rot -= anglef(deep.szy, deep.szx);
            deep.diving = deep.has_t = 0;
            deep.lev++;
            deep.maxit = 400;
            divedist = 0;
            /* and on, not parked at it: a glide into a busy spot of it, as the scenes start at, the journey going on
             * at the edge (the copy's own deep inside, at its period's many more counts, never drawn) */
            const float *g = deep_start[deep.power == 3][(deep.scene + deep.lev) & 7];
            deep.landing = 1;
            deep.lx = g[0];
            deep.ly = g[1];
        } else {
            deep.tx = deep.gx;
            deep.ty = deep.gy;
            deep.has_t = 1;
        }
    }
    /* the target: a point on the edge ahead (a cell's edge pixels' centre, 0.35 .. 1.1 half-widths off), the way
     * the notes point and the way it was going, busy, cheap; judged afresh each frame, kept unless another is
     * clearly better: it is never reached, so the view goes on steadily. In silence, the nearest busy edge, eased
     * to. Diving, the minibrot's nucleus */
    float PX_T = 0, PY_T = 0, worth = 1; /* worth: how good the way ahead is (nothing good: it rests) */
    int keep = 0;
    float ml = rootf(deep.mx * deep.mx + deep.my * deep.my);
    float tgo = deep.go * (1 - lost) * (.25f + .75f * clampf((edgefrac - .005f) / .03f, 0, 1)); /* sparse: to the busy */
    #define DEEP_SCORE(X, Y, i, dmin) deep_score(X, Y, i, sc, ux, uy, firm, tgo, ml, dmin)
    float landdist = 0;
    if (deep.landing) {
        deep_unoffset(deep.lx - (deep.cx.h + deep.cx.l), deep.ly - (deep.cy.h + deep.cy.l), &PX_T, &PY_T);
        landdist = rootf(PX_T * PX_T + PY_T * PY_T);
        keep = 1;
    } else if (deep.diving) {
        dsf ox = ds_add(deep.gx, (dsf){-deep.cx.h, -deep.cx.l}), oy = ds_add(deep.gy, (dsf){-deep.cy.h, -deep.cy.l});
        deep_unoffset(ox.h + ox.l, oy.h + oy.l, &PX_T, &PY_T);
        keep = 1;
    } else if (!fresh && best > 0) {
        float bv = 0, cv = -1;
        int bi = -1;
        for (int i = 0; i < DEEP_CW * DEEP_CH; i++) {
            if (deep.edge[i] < 3) continue;
            float X = (deep.ex[i] / deep.edge[i] + .5f - 120) / 120, Y = (deep.ey[i] / deep.edge[i] + .5f - 110) / 120;
            float v = DEEP_SCORE(X, Y, i, .3f);
            if (v > bv) bv = v, bi = i;
        }
        if (deep.has_t) { /* the target held: its score now */
            dsf ox = ds_add(deep.tx, (dsf){-deep.cx.h, -deep.cx.l}), oy = ds_add(deep.ty, (dsf){-deep.cy.h, -deep.cy.l});
            deep_unoffset(ox.h + ox.l, oy.h + oy.l, &PX_T, &PY_T);
            int cx = (int)((PX_T * 120 + 120) / 15), cy = (int)((PY_T * 120 + 110 - 20) / 15);
            if (cx >= 0 && cx < DEEP_CW && cy >= 0 && cy < DEEP_CH && deep.edge[cy * DEEP_CW + cx] >= 3)
                cv = DEEP_SCORE(PX_T, PY_T, cy * DEEP_CW + cx, .1f); /* (held till nearly there) */
        }
        worth = clampf(maxf(bv, cv) / .12f, 0, 1);
        if (cv > 0 && cv >= .55f * bv) keep = 1;
        else if (bi >= 0) {
#ifdef DEEPDEBUG
            fprintf(stderr, "pick cell %d,%d sc %.2f bv %.3f held %.3f m %.2f %.2f u %.2f %.2f\n", bi % DEEP_CW, bi / DEEP_CW, sc[bi], bv, cv, deep.mx, deep.my, ux, uy);
#endif
            PX_T = (deep.ex[bi] / deep.edge[bi] + .5f - 120) / 120;
            PY_T = (deep.ey[bi] / deep.edge[bi] + .5f - 110) / 120;
            float wx, wy;
            deep_offset(PX_T, PY_T, &wx, &wy);
            deep.tx = ds_addf(deep.cx, wx);
            deep.ty = ds_addf(deep.cy, wy);
            deep.has_t = 1;
            keep = 1;
        }
    }
    #undef DEEP_SCORE
    /* the travel: toward the target, at the notes' pace (a target ahead is never reached); in silence and when
     * diving, eased onto it */
    float vmax = deep.diving || deep.landing ? .9f : (.06f + .5f * deep.go) * (1 + lost);
    float wantx = 0, wanty = 0;
    if (keep) {
        float tl = rootf(PX_T * PX_T + PY_T * PY_T) + 1e-6f, sp = minf(vmax, tl * 1.6f);
        if (tgo > .3f && !deep.diving && !deep.landing) { /* the place ahead not the way they point: slower, to rest */
            float al = (PX_T * ux + PY_T * uy) / tl;
            float w = worth * (1 - firm + firm * clampf((al + .15f) / .45f, 0, 1));
            sp = vmax * minf(1, tl / .2f) * (.1f + .9f * w);
        }
        wantx = PX_T / tl * sp;
        wanty = PY_T / tl * sp;
    }
    float k = minf(1, dt / .35f);
    deep.vx += (wantx - deep.vx) * k;
    deep.vy += (wanty - deep.vy) * k;
    float vl = rootf(deep.vx * deep.vx + deep.vy * deep.vy);
    if (vl > .02f) { /* the way it went, remembered for seconds (and not off the way the notes point) */
        float a = minf(1, dt / 2.5f);
        deep.mx += (deep.vx / vl - deep.mx) * a;
        deep.my += (deep.vy / vl - deep.my) * a;
    }
    float wx, wy;
    deep_offset(deep.vx * dt, deep.vy * dt, &wx, &wy);
    deep.cx = ds_addf(deep.cx, wx);
    deep.cy = ds_addf(deep.cy, wy);

    /* the zoom: the notes' (decades), in only on the edge and above the floor; lost, out by itself */
    if (deep.diving || deep.landing) lost = 0;
    if (deep.landing) { /* on in, by itself (going out instead: the landing given up), till at the spot */
        if (dz < -dt * .1f) deep.landing = 0;
        else dz = maxf(dz, dt * .6f) * clampf(1 - (landdist - .3f) / .5f, 0, 1);
        if (deep.s < DEEP_LAND * 1.2f && landdist < .3f) deep.landing = 0;
    }
    else if (dz > 0 && deep.diving) { /* into the minibrot, once it is in the middle; the last of it (its inside filling
                                  * the view, drawn at many more counts than the budget) quickly */
        float sz = rootf(deep.szx * deep.szx + deep.szy * deep.szy);
        if (deep.s < 6 * sz) dz = maxf(dz, dt * .6f);
        dz *= clampf(1 - (divedist - .3f) / .5f, 0, 1);
    }
    else if (dz > 0) {
        float ok = clampf((midedge - .01f) / .05f, 0, 1) * (1 - clampf((midinf - .5f) / .3f, 0, 1));
        if (deep.s > .5f) ok = maxf(ok, .7f); /* (the whole set: in, to an edge on the way) */
        float lg = fract_log2(deep.s / DEEP_SMIN) * .30103f; /* decades above the floor */
        dz *= ok * clampf(lg / 1.5f, 0, 1) * (1 - lost);
    }
    if (lost > 0) dz = minf(dz, -dt * .6f * lost);
    deep.dzv = dz;
    deep.s *= cam_pow2(-dz * 3.3219281f);
    float smax = deep.power == 3 ? 1.4f : 1.6f;
    if (deep.sp > 0 && deep.s > 1.55f) { /* out past the whole set: back into the set it was a minibrot of */
        deep.sp--;
        float szx = deep.stk[deep.sp].szx, szy = deep.stk[deep.sp].szy;
        float x = deep.cx.h + deep.cx.l, y = deep.cy.h + deep.cy.l;
        deep.cx = ds_addf(deep.stk[deep.sp].x, szx * x - szy * y);
        deep.cy = ds_addf(deep.stk[deep.sp].y, szx * y + szy * x);
        deep.s *= rootf(szx * szx + szy * szy);
        deep.rot += anglef(szy, szx);
        deep.has_t = deep.diving = deep.landing = 0;
        deep.lev--;
        deep.maxit = 400;
    }
    if (deep.s > smax) deep.s = smax;
    if (deep.s < DEEP_SMIN) deep.s = DEEP_SMIN;
    /* out at the top, the whole set, in the middle of the view */
    if (deep.s > .9f && !deep.landing) {
        float w = clampf((deep.s - .9f) / .6f, 0, 1) * minf(1, dt / .8f), mx = deep.power == 3 ? 0 : -.6f;
        float x = deep.cx.h + deep.cx.l, y = deep.cy.h + deep.cy.l;
        deep.cx = (dsf){x + (mx - x) * w, 0};
        deep.cy = (dsf){y - y * w, 0};
        if (w > 0) deep.has_t = 0;
    }
    /* never off the set's plane */
    if (deep.cx.h * deep.cx.h + deep.cy.h * deep.cy.h > 4) {
        float r = rootf(deep.cx.h * deep.cx.h + deep.cy.h * deep.cy.h);
        deep.cx = (dsf){deep.cx.h * 2 / r, 0};
        deep.cy = (dsf){deep.cy.h * 2 / r, 0};
    }

    /* the turn: slow, with the voices' bend, a chord's change nudging it */
    float st = clampf(vis_stray / 3, -1, 1);
    deep.rot += dt * .03f * st;
    deep.cr = vc(deep.rot);
    deep.sr = vs(deep.rot);

    /* the regions' bends: the two voices' strays and the notes (as the navigator's) */
    for (int r = 0; r < 4; r++) {
        deep.lv[r] += (clampf(nav_stray(r) / 2 + vis_bend[r], -1, 1) - deep.lv[r]) * minf(1, dt / .3f);
        float ang = 1.5707963f * r + .785f;
        deep.bend[r][0] = .55f * vc(ang);
        deep.bend[r][1] = .45f * vs(ang);
        float d = 6.2831853f * (cam.sway * .2f + .25f * r);
        deep.bend[r][2] = .07f * deep.lv[r] * vc(d);
        deep.bend[r][3] = .07f * deep.lv[r] * vs(d);
    }
    cam.sway += dt * (.05f + .3f * deep.go);

    /* the iterations: enough for the counts the last picture reached */
    if (!fresh) {
        /* raised while more than 1 pixel in 200 escapes in the limit's second half (the edge drawn too thin) */
        deep.cost = deep.px ? (float)deep.iters / deep.px : 0;
        if (deep.cost > DEEP_BUDGET) deep.maxit = deep.maxit * 7 / 8; /* over the budget: thinner edges */
        else if (deep.late > cnt * .005f && deep.cost < DEEP_BUDGET * .7f) deep.maxit = deep.maxit * 5 / 4;
        else if (deep.escmax < deep.maxit / 2) deep.maxit = deep.maxit * 9 / 10;
        deep.maxit = bound(deep.maxit, 192, DEEP_N);
        if (deep.diving) /* near the minibrot the counts are its period's multiples */
            deep.maxit = bound(deep.maxit, deep.dperiod * 8 < DEEP_N ? deep.dperiod * 8 : DEEP_N, DEEP_N);
        if (deep.mun > 0) { /* the colours: from the lowest count, over the counts' spread, eased */
            float lo = deep.mulo, span = maxf(12, 2.2f * (deep.musum / deep.mun - deep.mulo));
            float a = deep.recolor ? 1 : minf(1, dt / .8f);
            deep.recolor = 0;
            deep.lo += (lo - deep.lo) * a;
            deep.span += (span - deep.span) * a;
        }
    }
    deep_reference();
    for (int i = 0; i < DEEP_CW * DEEP_CH; i++)
        deep.tot[i] = deep.edge[i] = deep.in[i] = deep.und[i] = 0, deep.ex[i] = deep.ey[i] = deep.it[i] = deep.ix[i] = deep.iy[i] = 0, deep.inx[i] = 0;
    deep.mulo = 1e9f;
    deep.musum = 0;
    deep.mun = deep.hit = deep.escmax = deep.late = 0;
    deep.iters = deep.px = 0;
}

static Ink deep_pixel(int x, int y, float c, float *mu_out)
{
    float X, Y, dx, dy;
    deep_screen(x, y, &X, &Y);
    float bx = 0, by = 0; /* the regions' bends: the branches passing there move */
    for (int r = 0; r < 4; r++) {
        float ax = X - deep.bend[r][0], ay = Y - deep.bend[r][1], w = 1 / (1 + 8 * (ax * ax + ay * ay));
        bx += w * deep.bend[r][2];
        by += w * deep.bend[r][3];
    }
    deep_offset(X + bx, Y + by, &dx, &dy);
    float cx = dx, cy = dy; /* the pixel's c, from the centre's */
    /* the shared steps, at once: the difference d = a u + b u^2 + c u^3 and its derivative (a + 2bu + 3cu^2) / s */
    float is = 1 / deep.s, ux = dx * is, uy = dy * is, u2x = ux * ux - uy * uy, u2y = 2 * ux * uy;
    float u3x = u2x * ux - u2y * uy, u3y = u2x * uy + u2y * ux;
    const float *A = deep.sa;
    float ex = A[0] * ux - A[1] * uy + A[2] * u2x - A[3] * u2y + A[4] * u3x - A[5] * u3y;
    float ey = A[0] * uy + A[1] * ux + A[2] * u2y + A[3] * u2x + A[4] * u3y + A[5] * u3x;
    float drx = (A[0] + 2 * (A[2] * ux - A[3] * uy) + 3 * (A[4] * u2x - A[5] * u2y)) * is;
    float dry = (A[1] + 2 * (A[2] * uy + A[3] * ux) + 3 * (A[4] * u2y + A[5] * u2x)) * is;
    float zx = 0, zy = 0, r2 = 0, dscale = 0, wz = 1; /* wz: |dz_n/dz_k|^2 from the start, to 0 inside */
    int m = deep.n0, n = deep.n0, n1 = deep.n0, lim = deep.maxit, three = deep.power == 3;
    for (; n < lim; n++) {
        float Zx = deep_zr[m], Zy = deep_zi[m];
        zx = Zx + ex;
        zy = Zy + ey;
        /* dz/dc, for the distance to the edge */
        float nrx, nry;
        if (three) {
            float qx = zx * zx - zy * zy, qy = 2 * zx * zy;
            nrx = 3 * (qx * drx - qy * dry) + 1;
            nry = 3 * (qx * dry + qy * drx);
            float Ax = 3 * (Zx * Zx - Zy * Zy), Ay = 6 * Zx * Zy;   /* 3Z^2 */
            float e2x = ex * ex - ey * ey, e2y = 2 * ex * ey;       /* e^2 */
            float Bx = 3 * Zx + ex, By = 3 * Zy + ey;               /* 3Z + e */
            float tx = Ax * ex - Ay * ey + (e2x * Bx - e2y * By);
            float ty = Ax * ey + Ay * ex + (e2x * By + e2y * Bx);
            ex = tx + cx;
            ey = ty + cy;
        } else {
            nrx = 2 * (zx * drx - zy * dry) + 1;
            nry = 2 * (zx * dry + zy * drx);
            float tx = 2 * (Zx * ex - Zy * ey) + ex * ex - ey * ey + cx;
            ey = 2 * (Zx * ey + Zy * ex) + 2 * ex * ey + cy;
            ex = tx;
        }
        drx = nrx;
        dry = nry;
        if (n > 0) /* (z_0 = 0: from z_1 on) a pass close by 0 counts no more than 1e-4 alone */
            wz *= maxf(1e-4f, (three ? 9 * (zx * zx + zy * zy) : 4) * (zx * zx + zy * zy));
        if (wz < 1e-30f) { /* drawn into an attracting cycle: inside */
            n = lim + 1;
            break;
        }
        if (wz > 1e20f) wz = 1e20f;
        if (drx * drx + dry * dry > 1e30f) drx *= 1e-10f, dry *= 1e-10f, dscale += 10;
        m++;
        zx = deep_zr[m] + ex;
        zy = deep_zi[m] + ey;
        r2 = zx * zx + zy * zy;
        if (r2 > 65536) break;
        if (r2 < ex * ex + ey * ey || m >= deep.refn) { /* rebase: the full value is the smaller difference */
            ex = zx;
            ey = zy;
            m = 0;
        }
    }
    int cell = (y - 20) / 15 * DEEP_CW + x / 15;
    if (cell < 0 || cell >= DEEP_CW * DEEP_CH) cell = 0;
    deep.iters += (uint32_t)((n > lim ? lim : n) - n1 + 1);
    deep.px++;
    deep.it[cell] += (n > lim ? lim : n) - n1 + 1;
    deep.tot[cell]++;
    if (n >= lim) { /* inside (n > lim: shown so), or not out by the limit (undecided: drawn dark alike) */
        int inside = n > lim;
        if (inside) deep.in[cell]++, deep.inx[cell]++, deep.ix[cell] += x, deep.iy[cell] += y;
        else deep.und[cell]++, deep.hit++;
        if (!inside) deep.inx[cell]++, deep.ix[cell] += x, deep.iy[cell] += y; /* (a minibrot, likely, too) */
        Ink in = fract_palette(.62f + .15f * c + music_chord() * .5f, deep.scene & 1);
        *mu_out = inside ? -1 : -3;
        return light(in, .07f);
    }
    if (n + 1 > deep.escmax) deep.escmax = n + 1;
    if (n * 2 > lim) deep.late++;
    /* the smooth count, and the distance to the edge in pixels: |z| ln|z| / |dz/dc|, over a pixel's width */
    float l2 = fract_log2(r2); /* log2 |z|^2 */
    float mu = n + 1 - fract_log2(maxf(1.0001f, .5f * l2)) * (three ? .63092975f : 1);
    float dl = rootf(drx * drx + dry * dry);
    float de = dl > 0 ? rootf(r2) * l2 * .34657359f / dl : 1e9f; /* ln|z| = log2(r2) * ln2 / 2 */
    if (dscale > 0) de *= cam_pow2(-dscale * 3.3219281f);
    float px = de / (deep.s / 120);
    if (px < 1.5f) deep.edge[cell]++, deep.ex[cell] += x, deep.ey[cell] += y;
    *mu_out = px < 2.5f ? -2 : mu; /* (near the edge: never stood in for) */
    if (mu < deep.mulo) deep.mulo = mu;
    deep.musum += mu;
    deep.mun++;
    /* the colours: the counts over their range (so every depth uses the whole palette), the scene's palette; bright
     * at the edge, the far background dark */
    float u = (mu - deep.lo) / deep.span;
    float lpx = fract_log2(maxf(px, .01f));
    float edge = 1 - sat(lpx / 7);           /* 1 at the edge .. 0 seven doublings off it */
    float gain = .22f + .78f * edge * edge;
    Ink col = fract_palette(fract_log2(1 + maxf(0, u)) * 1.4f + .14f * c + .5f * (deep.scene & 2),
                            deep.scene & 1);
    float ridge = .85f + .15f * vc(u * 18.849556f);
    if (px < .6f) gain = minf(1.15f, gain + .25f * (1 - px / .6f)); /* the edge itself lit */
    return light(col, gain * ridge);
}

/* A row of the picture. Every other pixel of every other row is computed; one between them is the mean of its two
 * neighbours when they are both outside, off the edge and within half a count of each other (a smooth band), else
 * computed too: the edges are always exact. The rows come in order (y, y + 1, ...) within a frame; a row asked out
 * of turn is computed whole. */
static float deep_mu[2][240];
static uint16_t deep_px[2][240];
static int deep_ky = -1, deep_kt = -1; /* the key row held in [1]: its y, its frame */
static int deep_same(float a, float b) { return (a >= 0 && b >= 0 && vf(a - b) < .5f) || (a < -.5f && a == b); }
static void deep_count(int x, int y, float mu)
{
    int cell = (y - 20) / 15 * DEEP_CW + x / 15;
    if (cell < 0 || cell >= DEEP_CW * DEEP_CH) return;
    deep.tot[cell]++;
    if (mu == -1) deep.in[cell]++;
    if (mu == -3) deep.und[cell]++;
}
static void deep_key(int y, float c, float f, float *mu, uint16_t *px) /* a row: the even pixels, the odd between */
{
    for (int x = 0; x < 240; x += 2) px[x] = pack(light(deep_pixel(x, y, c, &mu[x]), f));
    for (int x = 1; x < 240; x += 2)
        if (x < 239 && deep_same(mu[x - 1], mu[x + 1])) {
            mu[x] = mu[x - 1] < 0 ? mu[x - 1] : .5f * (mu[x - 1] + mu[x + 1]);
            px[x] = pack(mix(unpack(px[x - 1]), unpack(px[x + 1]), .5f));
            deep_count(x, y, mu[x]);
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
            deep_count(x, y, a < 0 ? a : .5f * (a + b));
        } else {
            float m;
            out[x] = pack(light(deep_pixel(x, y, c, &m), f));
        }
    }
    deep_ky = y + 1; /* [1] holds the next key row */
}
