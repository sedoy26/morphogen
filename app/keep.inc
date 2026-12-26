/* keep.inc: 14 PHOENIX, 15 LYAPUNOV, 16 TRICORN and 17 KALEIDO, kept from picture to picture. Included by spaces.inc.
 * A dot takes many steps, so none is worked out twice: a view is 240 columns and 180 rows, each kept at the place it was
 * worked out for. When the camera moves, a screen line shows the kept line nearest to it, and the furthest off are worked
 * out anew, as many as there is time for (the way of the deep zooms, deep.inc). Every dot shown is a real one: nothing
 * is blended. What it asks for: a view does not turn, and its set holds still; the camera goes no faster than the lines
 * can follow (cam_frame, keep_pace). A new dive is worked out whole behind the old one, then fades in over it.
 * A value is a byte, the colours a table made once a picture. */
#define KP_X 240
#define KP_Y 180
#define KP_BUDGET 40000 /* (steps a picture, at morph_budget 256) */
typedef struct {
    float a[KP_X], b[KP_Y];           /* the kept lines' places, from the view's origin, turned its way */
    uint8_t ca[KP_X], cb[KP_Y];       /* a screen line's kept line */
    float ox, oy, cr, sr;             /* the origin in the set, the turn */
    float x, y, s;                    /* the view now: its middle, its half width */
    float kx, ky, bead;               /* KALEIDO's constant, and how much smaller than the whole its beads may be;
                                       * PHOENIX's: the constant, the last step's share */
    int bits;                         /* LYAPUNOV's six steps, of A or B */
} KeepView;
typedef struct {
    uint8_t v[2][KP_Y][KP_X];
    KeepView w[2];
    uint16_t lut[2][256];             /* (a view's own: TRICORN's threads are as thin at every depth) */
    uint8_t light[256];               /* (a value's light: the camera's measure) */
    int cur, relays, scene, spent, most, turn, left;
} Keep;
_Static_assert(sizeof(Keep) <= sizeof pool, "keep.inc: the pool");
#define kp (*(Keep *)(void *)&pool)
#define KP_LIMIT 110 /* TRICORN's and PHOENIX's steps at most (the inside stops long before: the orbit comes round) */
/* Their values: 0 .. 47 inside; outside, how far the set is, by octaves (KP_OCT values each, from 4 down). Not the
 * steps' count: near the set that changes faster than the dots can show, and a thread thinner than a dot falls between
 * them. The distance tells every dot beside a thread that it is there, so the threads show whole, however thin */
#define KP_IN 48
#define KP_OCT 10
/* the distance as a value: the orbit's end z, |z|^2 = m; g2, how far it moves for a step in the set, squared, by |z| */
SP_INL int keep_far(float m, float g2, int d)
{
    const float l = m * fract_log2(m) * .34657f, o = .5f * fract_log2w(g2 / (l * l)) + 2; /* (octaves under 4) */
    const int k = (int)(o * KP_OCT + d * (1 / 16.f));
    return KP_IN + (o < 0 ? 0 : k > 255 - KP_IN ? 255 - KP_IN : k);
}
SP_INL int keep_near_axis(const float *ox, const float *oy, int n, int d) /* inside: how near the orbit comes to the axis */
{
    float trap = 9;
    for (int i = 1; i <= n; i++) trap = minf(trap, vf(ox[i]) + vf(oy[i]) * .5f);
    const int k = (int)(rootf(trap) * 60 + d * (1 / 16.f));
    return k > KP_IN - 1 ? KP_IN - 1 : k;
}
SP_INL int keep_tricorn(const KeepView *w, float a, float b, int d)
{
    const float eps = minf(1e-4f, .02f * w->s);
    float ox[KP_LIMIT + 1], oy[KP_LIMIT + 1]; /* (the orbit) */
    float zx = 0, zy = 0, xx = 0, yy = 0, m = 0, qx = 9, qy = 0;
    int n = 0, next = 8;
    ox[0] = oy[0] = 0;
    for (; n < KP_LIMIT; n++) {
        const float xy = zx * zy;
        zx = xx - yy + a, zy = b - xy - xy;
        ox[n + 1] = zx, oy[n + 1] = zy;
        xx = zx * zx, yy = zy * zy, m = xx + yy;
        if (m >= 256) break;
        if (vf(zx - qx) + vf(zy - qy) < eps) break; /* (back where it was: inside) */
        if (n == next) qx = zx, qy = zy, next += next;
    }
    if (m >= 256) {
        /* how z changes with c and with c's mirror (z^2 mirrored has both): A' = 2 z* B* + 1, B' = 2 z* A* */
        float ar = 0, ai = 0, br = 0, bi = 0;
        for (int i = 0; i <= n; i++) {
            const float x = ox[i] + ox[i], y = oy[i] + oy[i];
            const float cr = x * br - y * bi + 1, ci = -(x * bi + y * br), dr = x * ar - y * ai, di = -(x * ai + y * ar);
            ar = cr, ai = ci, br = dr, bi = di;
        }
        kp.spent += 2 * n + 6;
        const float gr = zx * (ar + br) + zy * (ai + bi), gi = zx * (ai - bi) + zy * (br - ar);
        return keep_far(m, gr * gr + gi * gi, d);
    }
    kp.spent += n + n / 2 + 4;
    return keep_near_axis(ox, oy, n, d);
}
/* PHOENIX: z' = z^2 + c + p times the z before, from every z (turned on its side, as it is known) */
SP_INL int keep_phoenix(const KeepView *w, float a, float b, int d)
{
    const float eps = minf(1e-4f, .02f * w->s), c = w->kx, p = w->ky;
    float ox[KP_LIMIT + 1], oy[KP_LIMIT + 1];
    float zx = b, zy = a, px = 0, py = 0, xx = zx * zx, yy = zy * zy, m = xx + yy, qx = 9, qy = 0;
    int n = 0, next = 8;
    ox[0] = zx, oy[0] = zy;
    for (; n < KP_LIMIT && m < 256; n++) {
        const float xy = zx * zy, nx = xx - yy + c + p * px, ny = xy + xy + p * py;
        px = zx, py = zy, zx = nx, zy = ny;
        ox[n + 1] = zx, oy[n + 1] = zy;
        xx = zx * zx, yy = zy * zy, m = xx + yy;
        if (vf(zx - qx) + vf(zy - qy) < eps) break;
        if (n == next) qx = zx, qy = zy, next += next;
    }
    if (m >= 256) {
        float dx = 1, dy = 0, ex = 0, ey = 0;
        for (int i = 0; i < n; i++) {
            const float x = ox[i] + ox[i], y = oy[i] + oy[i], fx = x * dx - y * dy + p * ex, fy = x * dy + y * dx + p * ey;
            ex = dx, ey = dy, dx = fx, dy = fy;
        }
        kp.spent += n + n / 2 + 6;
        return keep_far(m, (dx * dx + dy * dy) * m, d);
    }
    kp.spent += n + n / 2 + 4;
    return keep_near_axis(ox, oy, n, d);
}
/* LYAPUNOV: the logistic map driven by A and B in turns, six steps round: does it settle (0 .. 175, by how fast) or not
 * (176 .. 255)? The logarithm of six steps' product, not of each */
#define KP_CALM 176
SP_INL int keep_lyapunov(const KeepView *w, float a, float b, int d)
{
    a = clampf(a, 2.f, 3.9999f), b = clampf(b, 2.f, 3.9999f);
    const int q = w->bits;
    const float r0 = q & 1 ? a : b, r1 = q >> 1 & 1 ? a : b, r2 = q >> 2 & 1 ? a : b, r3 = q >> 3 & 1 ? a : b, r4 = q >> 4 & 1 ? a : b,
                r5 = q >> 5 & 1 ? a : b;
    float v = .5f, sum = 0;
#define KP_RUN(r) v = r * v * (1 - v)
#define KP_SUM(r) v = r * v * (1 - v), prod *= r * (1 - v - v)
    for (int i = 0; i < 4; i++) KP_RUN(r0), KP_RUN(r1), KP_RUN(r2), KP_RUN(r3), KP_RUN(r4), KP_RUN(r5);
    for (int i = 0; i < 9; i++) {
        float prod = 1;
        KP_SUM(r0), KP_SUM(r1), KP_SUM(r2), KP_SUM(r3), KP_SUM(r4), KP_SUM(r5);
        sum += fract_log2w(vf(prod) + 1e-18f);
    }
#undef KP_RUN
#undef KP_SUM
    kp.spent += 44;
    const float l = sum * (1 / 54.f), t = d * (1 / 16.f);
    if (l < 0) return (int)(rootf(minf(1, -l * .5f)) * (KP_CALM - 1.01f) + t);
    return KP_CALM + (int)(minf(1, l) * (255 - KP_CALM - 1.01f) + t);
}
/* KALEIDO: the Kali set (p = |p| / |p|^2 - c): beads, by the step that came nearest to the middle, and how near: 25
 * lights each, ten colours round. The steps go on for as long as their beads are KP_BEAD dots wide or so, half way
 * through the dive (smaller ones are dust): the same all through it, or a line's beads would not fit its neighbours' */
#define KP_STEPS 14
#define KP_LIGHTS 25
#define KP_BEAD 3.5f
SP_INL int keep_kaleido(const KeepView *w, float px, float py, int d)
{
    const float cx = w->kx, cy = w->ky, most = w->bead;
    float r = px * px + py * py, trap = .390625f, small = 1; /* (.625 squared: from there on, dark; how much smaller) */
    int at = 0, i = 0;
    for (; i < KP_STEPS; i++) {
        const float q = 1 / (r + 1e-4f);
        px = vf(px) * q - cx, py = vf(py) * q - cy;
        r = px * px + py * py, small *= q;
        if (i > 4 && small > most) {
            if (small > 8 * most) break;
            continue;
        }
        if (r < trap) trap = r, at = i;
    }
    kp.spent += i + 4;
    const int l = (int)((1 - rootf(trap) * 1.6f) * (KP_LIGHTS - 1) + d * (1 / 16.f));
    return (at >= 10 ? at - 10 : at) * KP_LIGHTS + (l < 0 ? 0 : l >= KP_LIGHTS ? KP_LIGHTS - 1 : l);
}
static int keep_dot(int world, const KeepView *w, float a, float b, int d)
{
    const float X = w->ox + a * w->cr - b * w->sr, Y = w->oy + a * w->sr + b * w->cr;
    return world == 16 ? keep_tricorn(w, X, Y, d) : world == 17 ? keep_kaleido(w, X, Y, d) : world == 14 ? keep_phoenix(w, X, Y, d) : keep_lyapunov(w, X, Y, d);
}
SP_INL float keep_col(const KeepView *w, int x) { return w->x + w->s * ((x - 119.5f) * (1.f / 120)); }
SP_INL float keep_line(const KeepView *w, int y) { return w->y + w->s * ((y - 89.5f) * (1.f / 120)); }
/* a screen column (or row) worked out where it should be, into a kept line no other shows (its own, or a free one) */
static void keep_do(int view, int row, int i)
{
    KeepView *w = &kp.w[view];
    const int len = row ? KP_Y : KP_X, across = row ? KP_X : KP_Y;
    uint8_t *c = row ? w->cb : w->ca;
    const uint8_t *o = row ? w->ca : w->cb;
    const float *at = row ? w->a : w->b;
    int k = c[i];
    if ((i > 0 && c[i - 1] == k) || (i < len - 1 && c[i + 1] == k)) {
        uint32_t used[8] = {0};
        for (int j = 0; j < len; j++) used[c[j] >> 5] |= 1u << (c[j] & 31);
        for (k = 0; used[k >> 5] >> (k & 31) & 1; k++) {
        }
    }
    const float p = row ? keep_line(w, i) : keep_col(w, i);
    for (int j = 0, was = -1; j < across; j++) {
        const int n = o[j];
        if (n == was) continue;
        was = n;
        const int d = sp_by[(k & 3) << 2 | (n & 3)];
        if (row) kp.v[view][k][n] = (uint8_t)keep_dot(sp_now, w, at[n], p, d);
        else kp.v[view][n][k] = (uint8_t)keep_dot(sp_now, w, p, at[n], d);
    }
    float *l = row ? w->b : w->a;
    l[k] = p, c[i] = (uint8_t)k;
    for (int way = -1; way < 2; way += 2) /* (its neighbours: theirs too if nearer. The kept lines stay in order) */
        for (int j = i + way; j >= 0 && j < len; j += way) {
            const float q = row ? keep_line(w, j) : keep_col(w, j);
            if (c[j] == k || vf(l[c[j]] - q) <= vf(p - q)) break;
            c[j] = (uint8_t)k;
        }
}
/* the view moved: each screen line to the kept line nearest to it (both in order) */
static void keep_near(KeepView *w, int row)
{
    const int len = row ? KP_Y : KP_X;
    uint8_t *c = row ? w->cb : w->ca, s[KP_X];
    const float *at = row ? w->b : w->a;
    int m = 0, k = 0;
    for (int i = 0; i < len; i++)
        if (!i || c[i] != s[m - 1]) s[m++] = c[i]; /* (the kept ones shown, in order already) */
    for (int i = 0; i < len; i++) {
        const float p = row ? keep_line(w, i) : keep_col(w, i);
        while (k + 1 < m && vf(at[s[k + 1]] - p) <= vf(at[s[k]] - p)) k++;
        c[i] = s[k];
    }
}
/* the line furthest from where it should be: in dots; every 4th before every 2nd before
 * the rest while they are far off (coarse to fine). The sum of them all in *sum */
static float keep_worst(const KeepView *w, int *row, int *at, float *sum)
{
    const float px = 120 / w->s;
    float best = 0, all = 0;
    for (int r = 0; r < 2; r++) {
        const int len = r ? KP_Y : KP_X;
        const uint8_t *c = r ? w->cb : w->ca;
        const float *p = r ? w->b : w->a;
        for (int i = 0; i < len; i++) {
            const float e = vf(p[c[i]] - (r ? keep_line(w, i) : keep_col(w, i))) * px;
            all += e;
            const float q = e > 1 ? e * (i & 3 ? i & 1 ? 1 : 2 : 4) : e;
            if (q > best) best = q, *row = r, *at = i;
        }
    }
    *sum = all;
    return best;
}
static void keep_new(int view) /* the view the camera has now, from nothing: every 4th dot */
{
    KeepView *w = &kp.w[view];
    w->ox = cam.x + cam.s * (cam.vox * cam.cr - cam.voy * cam.sr), w->oy = cam.y + cam.s * (cam.vox * cam.sr + cam.voy * cam.cr);
    w->cr = cam.cr, w->sr = cam.sr, w->x = w->y = 0, w->s = cam.s;
    w->kx = .9f + .07f * vs(cam.t * .07f) + .12f * (1 - music_cohere()), w->ky = .6f + .06f * vc(cam.t * .05f) - .2f * cam.kch;
    if (sp_now == 14) phoenix_p(&w->kx, &w->ky);
    w->bits = lyap_bits();
    w->bead = .62f * 120 / (KP_BEAD * w->s * (cam.dz < 0 ? 2.f : .5f));
    for (int i = 0; i < KP_X; i++) w->a[i] = keep_col(w, i), w->ca[i] = (uint8_t)(i & ~3);
    for (int i = 0; i < KP_Y; i++) w->b[i] = keep_line(w, i), w->cb[i] = (uint8_t)(i & ~3);
    kp.left = KP_Y; /* (its rows to do) */
}
static void keep_colours(int world, int view, float c)
{
    const float px = 120 / kp.w[view].s;
    for (int i = 0; i < 256; i++) {
        Ink a;
        const int set = world == 16 || world == 14;
        if (world == 15 && i < KP_CALM) { /* contours of equal calm */
            const float t = i * (1.f / (KP_CALM - 1));
            a = fire(.32f + .35f * t + .1f * c);
            a = mix(a, ink(236, 88, 36), .6f * sat(1 - (a.r + a.g + a.b) * (1 / 330.f))); /* (never all dark, whatever the palette's turn) */
            a = light(a, .50f + .50f * (.5f + .5f * vc(t * 25.f - .7f * cam.t)));
            a = mix(a, ink(255, 244, 214), t * t * t * t * .8f);
        } else if (world == 15) {
            const float t = (i - KP_CALM) * (1.f / (255 - KP_CALM));
            a = mix(ink(5, 12, 36), ink(24, 84, 140), minf(1, t * .8f) * (.7f + .3f * sp_beat())); /* (chaos: speckle, kept quiet) */
        } else if (set && i < KP_IN) { /* inside: dim rings round the orbit's closest pass by the axis */
            const float tr = i * (1 / 60.f), u = tr * 2.6f + .6f + .25f * c;
            a = light(world == 16 ? fract_palette(u, 0) : aurora(u), .12f + .3f * sat((.5f - tr) * 2) * (.6f + .4f * vc(tr * 40)));
        } else if (set) {
            /* the set's distance: bands by octaves; near by, in dots, a glow, and the thread itself, a dot thin */
            const float o = (i - KP_IN) * (1.f / KP_OCT), q = px * cam_pow2(2 - o), near = sat(1.45f - 1.5f * q), glow = 1 / (1 + q * q * .035f);
            const float u = .12f + o * .085f + .25f * c;
            const Ink halo = world == 16 ? ink(255, 118, 30) : ink(40, 170, 235), deep = world == 16 ? ink(236, 128, 44) : ink(96, 120, 236);
            a = light(world == 16 ? fract_palette(u, 0) : aurora(u), (.50f + .38f * vc(6.2831853f * o - .8f * cam.t) * (1 - glow)) * (1 - .55f * glow));
            a = mix(a, halo, glow * glow * .75f);
            a = mix(a, world == 16 ? ink(255, 240, 205) : ink(228, 250, 255), near * near * (3 - 2 * near));
            /* (where they crowd, every dot is within a hair of one: by how near, from white to gold) */
            const float in = sat((o - 2 - fract_log2w(px) - 1.2f) * (1 / 4.f));
            a = mix(a, deep, .85f * in);
        } else { /* (each step's beads a colour, a slow wave of light out through them, their hearts bright on a beat) */
            const int at = i / KP_LIGHTS;
            const float l = (i - at * KP_LIGHTS) * (1.f / (KP_LIGHTS - 1)), wave = .5f + .5f * vc(6.2831853f * l + 1.3f * cam.t + .7f * at);
            a = light(aurora(.12f + .1f * at + .25f * c + .2f * cam.kch), .10f + l * l * (.80f + .30f * wave + .35f * sp_beat() * l));
        }
        const float l = (a.r + 2 * a.g + a.b) * .25f;
        if (view == kp.cur) kp.light[i] = world == 15 && i >= KP_CALM ? 40 : (uint8_t)(l > 255 ? 255 : l); /* (chaos draws no camera) */
        kp.lut[view][i] = sp_way(pack(light(a, px_gain)));
    }
}
/* the camera's view of where the detail is (cam_measure), from the picture as it is */
static void keep_measure(void)
{
    const KeepView *w = &kp.w[kp.cur];
    for (int y = 0; y < KP_Y; y += 8)
        for (int x = 0; x < KP_X; x += 8) {
            const float l = kp.light[kp.v[kp.cur][w->cb[y]][w->ca[x]]];
            Ink a = {l, l, l};
            cam_measure(x, y + 20, a);
        }
}
/* the view follows the camera, no faster than its lines can */
static void keep_follow(KeepView *w, float x, float y, float s, float dt)
{
    const float ax = x - w->ox, ay = y - w->oy, dx = ax * w->cr + ay * w->sr - w->x, dy = ay * w->cr - ax * w->sr - w->y;
    const float far = rootf(dx * dx + dy * dy) / s, may = KEEP_SLIDE * keep_pace * dt * (1 + 2 * maxf(0, far - .3f));
    const float k = far > may ? may / far : 1;
    w->x += dx * k, w->y += dy * k, w->s = s;
}
static void keep_prep(int world, float e, float c)
{
    (void)e;
    const int fresh = wl_enter(world);
    const float dt = wl_dt();
    if (fresh) {
        kp.cur = 0, kp.relays = cam.relays, kp.turn = 0;
        cam.rf = 0, keep_busy = 0, keep_pace = 1, kp.scene = cam.scene;
        keep_new(0);
    } else if (kp.relays != cam.relays || kp.scene != cam.scene) { /* a new dive (or scene): behind the old one, till it is whole */
        if (kp.scene != cam.scene) cam.rf = 1, cam.rs = kp.w[kp.cur].s, cam.rspan = 1;
        kp.relays = cam.relays, kp.scene = cam.scene, kp.cur ^= 1;
        keep_new(kp.cur);
        keep_busy = 1;
    }
    KeepView *w = &kp.w[kp.cur], *o = &kp.w[kp.cur ^ 1];
    if (!keep_busy) keep_follow(w, cam.x + cam.s * (cam.vox * cam.cr - cam.voy * cam.sr), cam.y + cam.s * (cam.vox * cam.sr + cam.voy * cam.cr), cam.s, dt);
    if (!kp.left) keep_near(w, 0), keep_near(w, 1);
    if (cam.rf > 0) o->s = cam.rs, keep_near(o, 0), keep_near(o, 1);
    kp.spent = 0, kp.most = KP_BUDGET / 256 * morph_budget;
    if (!kp.left) keep_measure();
    keep_colours(world, kp.cur, c);
    if (cam.rf > 0) keep_colours(world, kp.cur ^ 1, c);
}
static int keep_work(void) /* a line, or four rows of a new view's first dots; 0: the picture is ready */
{
    KeepView *w = &kp.w[kp.cur];
    if (kp.left) {
        const int y = KP_Y - kp.left;
        for (int x = 0; x < KP_X; x += 4) kp.v[kp.cur][y][x] = (uint8_t)keep_dot(sp_now, w, w->a[x], w->b[y], sp_by[(y & 3) << 2 | (x & 3)]);
        kp.left -= 4;
        if (!kp.left) keep_near(w, 0), keep_near(w, 1);
        return 1;
    }
    if (kp.spent >= kp.most) return 0;
    int row = 0, at = 0, view = kp.cur;
    float sum, worst;
    if (cam.rf > 0 && ++kp.turn % 3 == 0) view ^= 1; /* (the old view, as long as it shows) */
    worst = keep_worst(&kp.w[view], &row, &at, &sum);
    if (view == kp.cur) {
        sum *= 1.f / (KP_X + KP_Y); /* (the lines' mean distance from their places: a quarter of a dot at best on the move) */
        if (keep_busy && sum < .15f) keep_busy = 0;
        keep_pace = keep_busy ? .6f : clampf(1.6f - 1.6f * sum, .3f, 1);
        if (worst < .06f) return 0;
    } else if (worst < .06f) return 1;
    keep_do(view, row, at);
    return 1;
}
static void keep_row(int y, uint16_t *out)
{
    const uint16_t *lut = kp.lut[kp.cur], *was = kp.lut[kp.cur ^ 1];
    y -= 20;
    if (y < 0 || y >= KP_Y) {
        for (int x = 0; x < 240; x++) out[x] = 0;
        return;
    }
    const KeepView *w = &kp.w[kp.cur], *o = &kp.w[kp.cur ^ 1];
    const uint8_t *v = kp.v[kp.cur][w->cb[y]], *c = w->ca;
    if (!(cam.rf > 0)) {
        for (int x = 0; x < 240; x += 4)
            out[x] = lut[v[c[x]]], out[x + 1] = lut[v[c[x + 1]]], out[x + 2] = lut[v[c[x + 2]]], out[x + 3] = lut[v[c[x + 3]]];
        return;
    }
    /* the old view fading out over it: a true blend of the two */
    const uint8_t *q = kp.v[kp.cur ^ 1][o->cb[y]], *d = o->ca;
    const uint32_t old = (uint32_t)(cam_ease(cam.rf) * 32 + .5f);
    for (int x = 0; x < 240; x++) {
        const uint16_t a = lut[v[c[x]]], b = was[q[d[x]]];
        out[x] = a == b ? a : sp_way(blk_mix(sp_way(a), sp_way(b), old));
    }
}
