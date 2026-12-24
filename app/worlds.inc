/* The procedural worlds: each a small simulation or a formula, nothing stored but its own state, in the shared pool
 * (scratch, graphics.inc: one world draws at a time). Included by graphics.inc. The grids are 120 x 90, a cell a
 * 2 x 2 block of the screen's 240 x 180.
 *   21 PHYSARUM   slime mould: agents follow and lay trails; busy music speeds them, tension widens their sensing
 *                 (calm: long veins; tense: busy nets), notes drop food where their pitch falls;
 *   22 CYCLIC CA  each cell eaten by the next state: spirals; as many states as pitch classes sound, tension
 *                 quickens the waves, notes seed patches;
 *   23 GYROID     a slice through a gyroid's surface moving through it: a living labyrinth; busy music moves the
 *                 slice, tension thickens the walls, the chord turns it. */
#if defined __clang__
#pragma clang fp contract(off)
#endif
#define WG_W 120
#define WG_H 90
#define PHY_N 2400
static struct {
    int world, tick, nnote;
    uint32_t rng;
    float t, z, turn;
} wl = {-1, 0, 0, 1, 0, 0, 0};
static uint32_t wl_rand(void)
{
    wl.rng = wl.rng * 1664525u + 1013904223u;
    return wl.rng >> 8;
}
static float wl_randf(void) { return (wl_rand() & 0xFFFF) * (1.f / 65536); }
static float wl_t01(void) { return clampf(vis_tension * .5f + .5f, 0, 1); }
/* the seconds since the last picture (the music's real time; a picture: at least one step) */
static float wl_dt(void)
{
    static uint32_t last;
    float dt = (vis_ms - last) * .001f;
    last = vis_ms;
    return dt >= 0 && dt < .5f ? dt : .05f;
}
/* new notes since the last picture (at most 4), their places: x by pitch, y by a hash */
static int wl_notes(int *nx, int *ny)
{
    int n = vis_nnote - wl.nnote;
    wl.nnote = vis_nnote;
    if (n < 0 || n > 4) n = n < 0 ? 0 : 4;
    for (int i = 0; i < n; i++) {
        nx[i] = bound((int)((vis_lastn - 36 + 7 * i) * WG_W / 60.f), 4, WG_W - 5); /* (blobs of radius 4 fit) */
        ny[i] = 6 + (int)(wl_rand() % (WG_H - 12));
    }
    return n;
}
static int wl_enter(int world) /* 1 when the world was just entered (its state to set up) */
{
    if (wl.world == world) return 0;
    wl.world = world;
    wl.rng = 0x9e3779b9u ^ (uint32_t)(cfg[SCENE] * 7919 + world);
    wl.nnote = vis_nnote;
    wl.t = wl.z = wl.turn = 0;
    wl.tick = 0;
    return 1;
}
/* a grid's value between its cells, at screen pixel (x, y) */
static float wl_bilin(const uint8_t g[WG_H][WG_W], int x, int y)
{
    float fx = (x + .5f) * .5f - .5f, fy = (y - 20 + .5f) * .5f - .5f;
    fx = clampf(fx, 0, WG_W - 1.001f);
    fy = clampf(fy, 0, WG_H - 1.001f);
    int i = (int)fx, j = (int)fy;
    float a = fx - i, b = fy - j;
    float top = g[j][i] + (g[j][i + 1] - g[j][i]) * a, bot = g[j + 1][i] + (g[j + 1][i + 1] - g[j + 1][i]) * a;
    return (top + (bot - top) * b) * (1.f / 255);
}

/* ------------------------------------------------------------------------------------------------ PHYSARUM --- */
#define phy scratch.physarum
static void physarum_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) {
        for (int i = 0; i < PHY_N; i++) {
            phy.ax[i] = wl_randf() * WG_W;
            phy.ay[i] = wl_randf() * WG_H;
            phy.ah[i] = wl_randf() * 6.2831853f;
        }
        for (int j = 0; j < WG_H; j++)
            for (int i = 0; i < WG_W; i++) phy.trail[j][i] = 0;
    }
    float dt = wl_dt(), act = vis_activity, ten = wl_t01();
    int steps = bound((int)(dt / .05f + .5f), 1, 3);
    if (wl.tick++ == 0) steps = 8; /* (entered: a few steps at once, so the first picture has its trails) */
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int k = 0; k < nn; k++) /* food where the note falls */
        for (int dy = -3; dy <= 3; dy++)
            for (int dx = -3; dx <= 3; dx++)
                if (dx * dx + dy * dy <= 9) phy.trail[ny[k] + dy][nx[k] + dx] = 255;
    float sa = .35f + .8f * ten, ra = .8f * sa, so = 7, ss = .5f + 1.6f * act;
    float decay = .86f + .08f * (1 - act);
    for (int st = 0; st < steps; st++) {
        for (int i = 0; i < PHY_N; i++) {
            float h = phy.ah[i], x = phy.ax[i], y = phy.ay[i], v[3];
            for (int k = 0; k < 3; k++) {
                float a = h + (k - 1) * sa;
                int sx = ((int)(x + so * vc(a)) % WG_W + WG_W) % WG_W, sy = ((int)(y + so * vs(a)) % WG_H + WG_H) % WG_H;
                v[k] = phy.trail[sy][sx];
            }
            /* (left alone they herd: every agent on one lane, the picture two parallel lines. So a crowded trail
             * ahead turns them off it, each heading wobbles a little, and now and then one sets out afresh) */
            if (v[1] > 200)
                h += (wl_rand() & 1) ? ra : -ra;
            else if (v[1] >= v[0] && v[1] >= v[2]) {
            } else if (v[1] < v[0] && v[1] < v[2])
                h += (wl_rand() & 1) ? ra : -ra;
            else
                h += v[0] > v[2] ? -ra : ra;
            h += (wl_randf() - .5f) * .16f;
            if ((wl_rand() & 1023) == 0) {
                x = wl_randf() * WG_W;
                y = wl_randf() * WG_H;
                h = wl_randf() * 6.2831853f;
            }
            x += ss * vc(h);
            y += ss * vs(h);
            if (x < 0) x += WG_W;
            if (x >= WG_W) x -= WG_W;
            if (y < 0) y += WG_H;
            if (y >= WG_H) y -= WG_H;
            phy.ax[i] = x;
            phy.ay[i] = y;
            phy.ah[i] = h;
            uint8_t *p = &phy.trail[(int)y % WG_H][(int)x % WG_W];
            *p = (uint8_t)(*p > 215 ? 255 : *p + 40);
        }
        /* the trails spread and fade: each cell the mean of its 3 x 3, less a share (in place, a row behind) */
        uint8_t above[WG_W], cur[WG_W];
        for (int i = 0; i < WG_W; i++) above[i] = phy.trail[WG_H - 1][i];
        uint8_t first[WG_W];
        for (int i = 0; i < WG_W; i++) first[i] = phy.trail[0][i];
        for (int j = 0; j < WG_H; j++) {
            for (int i = 0; i < WG_W; i++) cur[i] = phy.trail[j][i];
            const uint8_t *below = j + 1 < WG_H ? phy.trail[j + 1] : first;
            for (int i = 0; i < WG_W; i++) {
                int l = (i + WG_W - 1) % WG_W, r = (i + 1) % WG_W;
                int s = above[l] + above[i] + above[r] + cur[l] + cur[i] + cur[r] + below[l] + below[i] + below[r];
                phy.trail[j][i] = (uint8_t)(s * decay * (1.f / 9));
            }
            for (int i = 0; i < WG_W; i++) above[i] = cur[i];
        }
    }
}
static Ink physarum_px(int x, int y, float c)
{
    float v = wl_bilin(phy.trail, x, y);
    v = rootf(v);
    Ink col = fract_palette(.15f + .55f * v + .2f * c, cfg[SCENE] & 1);
    /* (the light from the trail itself: the palette drifts through its dark colours too) */
    return mix(ink(4, 6, 12), light(col, .55f + .9f * v), sat(v * 1.4f));
}

/* ----------------------------------------------------------------------------------------------- CYCLIC CA --- */
#define cyc scratch.cyclic
static void cyclic_seed(int x0, int y0, int r, int n)
{
    for (int j = y0 - r; j <= y0 + r; j++)
        for (int i = x0 - r; i <= x0 + r; i++) cyc.s[(j + WG_H) % WG_H][(i + WG_W) % WG_W] = (uint8_t)(wl_rand() % n);
}
static void cyclic_prep(int world, float e, float c)
{
    (void)e;
    int pcs = 0;
    for (int k = 0; k < 12; k++) pcs += vis_pcw[k] > .15f;
    int n = bound(pcs - 1, 3, 5);
    if (wl_enter(world)) {
        cyc.n = n;
        cyclic_seed(WG_W / 2, WG_H / 2, 60, n);
    }
    if (n != cyc.n) { /* the states rescaled: the same picture, more or fewer colours */
        for (int j = 0; j < WG_H; j++)
            for (int i = 0; i < WG_W; i++) cyc.s[j][i] = (uint8_t)(cyc.s[j][i] * n / cyc.n);
        cyc.n = n;
    }
    float dt = wl_dt(), act = vis_activity, ten = vis_tension;
    int thr = ten > .3f ? 2 : 3; /* (3 of 8 the next state: spirals form; 2: quicker, wilder waves) */
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int k = 0; k < nn; k++) cyclic_seed(nx[k], ny[k], 4, n);
    wl.t += dt * (2 + 8 * act); /* steps a second */
    int steps = 0;
    while (wl.t >= 1 && steps < 4) wl.t -= 1, steps++;
    if (wl.t > 1) wl.t = 0;
    for (int st = 0; st < steps; st++) {
        uint8_t above[WG_W], cur[WG_W], first[WG_W];
        for (int i = 0; i < WG_W; i++) above[i] = cyc.s[WG_H - 1][i], first[i] = cyc.s[0][i];
        int changed = 0;
        for (int j = 0; j < WG_H; j++) {
            for (int i = 0; i < WG_W; i++) cur[i] = cyc.s[j][i];
            const uint8_t *below = j + 1 < WG_H ? cyc.s[j + 1] : first;
            for (int i = 0; i < WG_W; i++) {
                int l = (i + WG_W - 1) % WG_W, r = (i + 1) % WG_W, nxt = (cur[i] + 1) % n;
                int k = (above[l] == nxt) + (above[i] == nxt) + (above[r] == nxt) + (cur[l] == nxt) + (cur[r] == nxt) +
                        (below[l] == nxt) + (below[i] == nxt) + (below[r] == nxt);
                if (k >= thr) cyc.s[j][i] = (uint8_t)nxt, changed++;
            }
            for (int i = 0; i < WG_W; i++) above[i] = cur[i];
        }
        if (changed < 40) cyclic_seed((int)(wl_rand() % WG_W), (int)(wl_rand() % WG_H), 12, n); /* (never still) */
    }
    for (int k = 0; k < 8; k++) /* the states' colours, this picture */
        cyc.ink[k] = pack(fract_palette(k / (float)n * .8f + .2f * c, cfg[SCENE] & 1));
}
static Ink cyclic_px(int x, int y, float c)
{
    (void)c;
    int i = bound(x >> 1, 0, WG_W - 1), j = bound((y - 20) >> 1, 0, WG_H - 1);
    return unpack(cyc.ink[cyc.s[j][i] & 7]);
}

/* --------------------------------------------------------------------------------------------------- GYROID --- */
#define gyr scratch.gyroid
static void gyroid_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    wl_enter(world);
    float dt = wl_dt(), act = vis_activity, ten = wl_t01();
    wl.z += dt * (.15f + 1.4f * act);
    float want = music_chord() * 6.2831853f;
    float d = want - wl.turn;
    while (d > 3.14159265f) d -= 6.2831853f;
    while (d < -3.14159265f) d += 6.2831853f;
    wl.turn += d * minf(1, dt / 3);
    float w = .35f + .6f * ten, k = .2f, cr = vc(wl.turn), sr = vs(wl.turn), z = wl.z;
    float sz = vs(z), cz = vc(z);
    for (int j = 0; j < WG_H; j++)
        for (int i = 0; i < WG_W; i++) {
            float X0 = (i - WG_W / 2) * k, Y0 = (j - WG_H / 2) * k;
            float X = X0 * cr - Y0 * sr, Y = X0 * sr + Y0 * cr;
            float f = vs(X) * vc(Y) + vs(Y) * cz + sz * vc(X);
            float a = vf(f);
            float wall = a < w ? 1 - a / w : 0;
            gyr.v[j][i] = (uint8_t)(255 * sat(.08f + .92f * wall * (2 - wall) * (.7f + .3f * (f > 0))));
            gyr.h[j][i] = (uint8_t)(255 * fract(f * .12f + z * .03f + .05f * i / WG_W));
        }
}
static Ink gyroid_px(int x, int y, float c)
{
    float v = wl_bilin(gyr.v, x, y);
    int i = bound(x >> 1, 0, WG_W - 1), j = bound((y - 20) >> 1, 0, WG_H - 1);
    Ink col = fract_palette(.3f + .3f * gyr.h[j][i] * (1.f / 255) + .2f * c, cfg[SCENE] & 1);
    float lum = .2f + .3f * col.g / 255.f + .3f * col.r / 255.f;
    return mix(ink(6, 7, 16), light(col, (.7f + 1.2f * v) / maxf(.35f, lum)), sat(.1f + v));
}

/* ---------------------------------------------------------------------------------------------- SUPERSHAPES --- */
/* Gielis's superformula, r(θ) = (|cos(mθ/4)|^n2 + |sin(mθ/4)|^n3)^(-1/n1): a shape of m lobes, nested in rings
 * that flow out; the chord sets the lobes, tension sharpens them (n1 small: spikes), hits pulse the rings */
#define sup scratch.supershapes
static float wl_pow(float x, float y) { return x <= 1e-6f ? 0 : cam_pow2(y * fract_log2(x)); }
static void supershapes_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) sup.m = 3 + bound(cfg[CHORD], 0, 6), sup.phase = 0, sup.spin = 0;
    float dt = wl_dt(), act = vis_activity, ten = wl_t01();
    sup.m += (3 + bound(cfg[CHORD], 0, 6) - sup.m) * minf(1, dt / 1.5f);
    sup.phase += dt * (.12f + .9f * act);
    sup.spin += dt * (.05f + .25f * act) * (cfg[SCENE] & 1 ? -1 : 1);
    sup.pulse = vis_hit;
    float n1 = .25f + 2.2f * (1 - ten), n2 = 1.2f + .8f * ten, n3 = 1.2f + .8f * ten;
    float most = 0;
    int m0 = (int)sup.m;
    float mf = sup.m - m0;
    for (int i = 0; i < 256; i++) { /* (whole lobes only, the two nearest blended: no seam) */
        float th = i * (6.2831853f / 256), r = 0;
        for (int h = 0; h < 2; h++) {
            float m = (float)(m0 + h), a = vf(vc(m * th * .25f)), b = vf(vs(m * th * .25f));
            r += (h ? mf : 1 - mf) * wl_pow(wl_pow(a, n2) + wl_pow(b, n3), -1 / n1);
        }
        sup.r[i] = r;
        most = maxf(most, r);
    }
    for (int i = 0; i < 256; i++) sup.r[i] /= maxf(most, 1e-3f); /* (the widest lobe: 1) */
}
static Ink supershapes_px(int x, int y, float c)
{
    float X = (x + .5f - 120) / 80, Y = (y + .5f - 110) / 80;
    float r = rootf(X * X + Y * Y) + 1e-4f, th = anglef(Y, X) + sup.spin;
    int i = ((int)(th * (256 / 6.2831853f)) % 256 + 256) % 256;
    float q = r / maxf(sup.r[i], .05f); /* 1 on the shape's edge */
    float l = fract_log2(q) * 1.5f - sup.phase, band = fract(l), k = flr(l);
    float edge = 1 - sat(vf(band - .5f) * 2.2f);
    edge = edge * edge * edge;
    Ink col = fract_palette(.3f + .11f * k + .2f * c, cfg[SCENE] & 1);
    float glow = .25f + .9f * edge * (1 + .8f * sup.pulse);
    return mix(ink(5, 6, 14), light(col, glow * 1.4f), sat(.2f + edge + .25f * sat(1.2f - r)));
}

/* -------------------------------------------------------------------------------------------------- TRUCHET --- */
/* a grid of tiles, each two quarter arcs joining its edges' middles, one way or the other: together, long winding
 * paths. A note sends a wave of flips from where its pitch falls (each tile turning a quarter, smoothly); the tempo
 * sets the tiles' size; the grid drifts */
#define tru scratch.truchet
#define TRU_W 20
#define TRU_H 15
static void truchet_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) {
        for (int j = 0; j < TRU_H; j++)
            for (int i = 0; i < TRU_W; i++) tru.bit[j][i] = (uint8_t)(wl_rand() & 1), tru.p[j][i] = 0, tru.at[j][i] = -1;
        tru.time = tru.ox = tru.oy = 0;
        tru.size = 20;
    }
    float dt = wl_dt(), act = vis_activity;
    tru.time += dt;
    tru.ox += dt * (1.5f + 5 * act);
    tru.oy += dt * (.8f + 2 * act);
    tru.size += ((14 + 14 * sat((150 - cfg[BPM]) / 70.f)) - tru.size) * minf(1, dt);
    if (tru.size < 8) tru.size = 20;
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int k = 0; k < nn; k++) { /* a wave of flips from the note's place, outward */
        int ci = nx[k] * TRU_W / WG_W, cj = ny[k] * TRU_H / WG_H;
        for (int j = 0; j < TRU_H; j++)
            for (int i = 0; i < TRU_W; i++) {
                float d = rootf((float)((i - ci) * (i - ci) + (j - cj) * (j - cj)));
                if (d < 4 + 4 * act && tru.at[j][i] < 0) tru.at[j][i] = tru.time + d * .08f;
            }
    }
    if (nn == 0 && wl_rand() % 8 == 0) { /* (now and then, one tile alone: never quite still) */
        int i = (int)(wl_rand() % TRU_W), j = (int)(wl_rand() % TRU_H);
        if (tru.at[j][i] < 0) tru.at[j][i] = tru.time;
    }
    for (int j = 0; j < TRU_H; j++)
        for (int i = 0; i < TRU_W; i++) {
            if (tru.at[j][i] < 0 || tru.time < tru.at[j][i]) continue;
            tru.p[j][i] += dt / .5f;
            if (tru.p[j][i] >= 1) tru.p[j][i] = 0, tru.bit[j][i] ^= 1, tru.at[j][i] = -1;
        }
}
static Ink truchet_px(int x, int y, float c)
{
    float s = tru.size, fx = (x + tru.ox) / s, fy = (y - 20 + tru.oy) / s;
    int gi = (int)flr(fx), gj = (int)flr(fy);
    float u = fx - gi - .5f, v = fy - gj - .5f;
    int i = ((gi % TRU_W) + TRU_W) % TRU_W, j = ((gj % TRU_H) + TRU_H) % TRU_H;
    float p = tru.p[j][i], ang = p * 1.5707963f; /* a flip: the tile turning a quarter */
    if (p > 0) {
        float cr = vc(ang), sr = vs(ang), t = u * cr - v * sr;
        v = u * sr + v * cr;
        u = t;
    }
    float ax = tru.bit[j][i] ? -.5f : .5f; /* the arcs' corners: (ax, -.5) and (-ax, .5) */
    float d1 = vf(rootf((u - ax) * (u - ax) + (v + .5f) * (v + .5f)) - .5f);
    float d2 = vf(rootf((u + ax) * (u + ax) + (v - .5f) * (v - .5f)) - .5f);
    float d = minf(d1, d2) * s;
    float line = 1 - sat((d - 1.6f) / 1.2f), glow = sat(1 - d / (s * .35f));
    Ink col = fract_palette(.35f + .0025f * (x + y) + .03f * tru.time + .2f * c, cfg[SCENE] & 1); /* (one
                                                                                     * colour along a path) */
    return mix(light(ink(8, 10, 20), 1 + glow), light(col, 1.3f), line);
}

/* ----------------------------------------------------------------------------------------------------- MOIRE --- */
/* zone plates (rings closing in as they go out) laid over each other: their fringes are the beating of their
 * scales, set by the voices' intervals: a consonant chord's simple ratios stand still, dissonance crawls */
#define moi scratch.moire
static void moire_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) moi.a = moi.b = moi.drift = 0, moi.k2 = .0016f;
    float dt = wl_dt(), act = vis_activity;
    float p0 = 0, p1 = 0, w0 = 0, w1 = 0; /* the two halves of the ensemble's voices, their mean pitches */
    for (int j = 0; j < EN_N; j++) {
        float a = cv[j].env + .01f;
        if (j & 1) p1 += a * cv[j].pitch, w1 += a;
        else p0 += a * cv[j].pitch, w0 += a;
    }
    float iv = vis_ensw > .05f ? p1 / w1 - p0 / w0 : (float)(bound(cfg[CHORD], 0, 6) * 2 + 3);
    float ratio = cam_pow2(clampf(iv, -24, 24) / 12);
    moi.k1 = .0016f;
    moi.k2 += (.0016f * ratio - moi.k2) * minf(1, dt / .4f);
    if (moi.k2 <= 0) moi.k2 = .0016f;
    moi.a += dt * (.07f + .3f * act);
    moi.b -= dt * (.05f + .22f * act);
    moi.drift += dt * (.2f + .8f * act);
}
static Ink moire_px(int x, int y, float c)
{
    float cx1 = 120 + 40 * vc(moi.a), cy1 = 110 + 30 * vs(moi.a * 1.3f);
    float cx2 = 120 + 45 * vc(moi.b + 2), cy2 = 110 + 28 * vs(moi.b * 0.9f + 1);
    float d1 = (x - cx1) * (x - cx1) + (y - cy1) * (y - cy1), d2 = (x - cx2) * (x - cx2) + (y - cy2) * (y - cy2);
    float g1 = vc(moi.k1 * d1 * 6.2831853f + moi.drift), g2 = vc(moi.k2 * d2 * 6.2831853f - moi.drift);
    float m = g1 * g2; /* (the product: the fringes) */
    Ink col = fract_palette(.35f + .2f * m + .2f * c, cfg[SCENE] & 1);
    return light(col, .25f + .9f * (m * .5f + .5f));
}

/* -------------------------------------------------------------------------------------------------- FEEDBACK --- */
/* video feedback: each picture the last one, zoomed and turned a little about the middle, fading and its colours
 * drifting, with new marks: the notes at the rim (by pitch class, round the circle), a slow emitter in the middle */
#define fbk scratch.feedback
static void feedback_prep(int world, float e, float c)
{
    (void)e;
    if (wl_enter(world)) {
        for (int j = 0; j < WG_H; j++) /* (entered: soft rings to fall in, not a black screen) */
            for (int i = 0; i < WG_W; i++) {
                float X = (i - WG_W / 2) * (1.f / 40), Y = (j - WG_H / 2) * (1.f / 40), r = rootf(X * X + Y * Y);
                float ring = .5f + .5f * vc(r * 9);
                fbk.px[0][j][i] = pack(light(fract_palette(.3f + .3f * r + .2f * c, cfg[SCENE] & 1), .9f * ring * ring));
            }
        fbk.cur = 0;
    }
    float dt = wl_dt(), act = vis_activity, ten = vis_tension;
    wl.t += dt;
    float zoom = 1 - dt * (.25f + 1.2f * act), turn = dt * (.12f + .5f * ten), cr = vc(turn), sr = vs(turn);
    float fade = 1 - dt * .35f;
    int src = fbk.cur, dst = src ^ 1;
    Ink tint = fract_palette(.35f + .1f * vs(wl.t * .2f) + .2f * c, cfg[SCENE] & 1);
    for (int j = 0; j < WG_H; j++)
        for (int i = 0; i < WG_W; i++) {
            float X = (i - WG_W / 2) * zoom, Y = (j - WG_H / 2) * zoom; /* (zooming in: read nearer the middle) */
            float sx = X * cr - Y * sr + WG_W / 2, sy = X * sr + Y * cr + WG_H / 2;
            Ink k = {0, 0, 0};
            if (sx >= 0 && sx < WG_W - 1 && sy >= 0 && sy < WG_H - 1) { /* (between cells: no blocks) */
                int a = (int)sx, b = (int)sy;
                float u = sx - a, v = sy - b;
                const uint16_t *r0 = fbk.px[src][b], *r1 = fbk.px[src][b + 1];
                k = mix(mix(unpack(r0[a]), unpack(r0[a + 1]), u), mix(unpack(r1[a]), unpack(r1[a + 1]), u), v);
            }
            Ink o = {k.r * fade, k.g * fade, k.b * fade};
            float lum = (o.r + o.g + o.b) * (1.f / 765);
            /* the colours drift toward the moment's tint as they fade (tension: faster) */
            fbk.px[dst][j][i] = pack(mix(o, light(tint, 1.6f * lum), .05f + .12f * sat(ten)));
        }
    fbk.cur = dst;
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int k = 0; k < nn; k++) { /* a mark at the rim, round by the note's pitch class */
        float th = ((vis_lastn + 7 * k) % 12) * (6.2831853f / 12);
        int mx = WG_W / 2 + (int)(50 * vc(th)), my = WG_H / 2 + (int)(38 * vs(th));
        uint16_t col = pack(light(fract_palette(.3f + .08f * ((vis_lastn + k) % 12) + .2f * c, cfg[SCENE] & 1), 1.5f));
        for (int dy = -4; dy <= 4; dy++)
            for (int dx = -4; dx <= 4; dx++)
                if (dx * dx + dy * dy <= 17) fbk.px[dst][bound(my + dy, 0, WG_H - 1)][bound(mx + dx, 0, WG_W - 1)] = col;
    }
    { /* the emitter: a small figure turning in the middle, as bright as the music is loud */
        uint16_t col = pack(light(fract_palette(.4f + .1f * vs(wl.t * .3f) + .2f * c, cfg[SCENE] & 1),
                                  1 + 1.2f * clampf(vis_level * 4, 0, 1)));
        for (int arm = 0; arm < 3; arm++) { /* three arms, each a short stroke, turning */
            float th = wl.t * 1.1f + arm * 2.0943951f;
            for (int r = 4; r < 16; r += 2) {
                int mx = WG_W / 2 + (int)(r * vc(th + r * .05f)), my = WG_H / 2 + (int)(r * vs(th + r * .05f));
                fbk.px[dst][my][mx] = fbk.px[dst][my][mx + 1] = col;
            }
        }
    }
}
static Ink feedback_px(int x, int y, float c)
{
    (void)c;
    float fx = clampf((x + .5f) * .5f - .5f, 0, WG_W - 1.001f), fy = clampf((y - 20 + .5f) * .5f - .5f, 0, WG_H - 1.001f);
    int i = (int)fx, j = (int)fy;
    float a = fx - i, b = fy - j;
    const uint16_t (*p)[WG_W] = fbk.px[fbk.cur];
    Ink top = mix(unpack(p[j][i]), unpack(p[j][i + 1]), a), bot = mix(unpack(p[j + 1][i]), unpack(p[j + 1][i + 1]), a);
    return mix(top, bot, b);
}

/* -------------------------------------------------------------------------------------------- HARMONOGRAPH --- */
/* 28: a harmonograph: four damped pendulums, two swinging the pen across, two along, at the ensemble's own
 * frequency ratios (each voice against the lowest). Voices on simple ratios draw closed, still figures; as they
 * stray the figure precesses and tangles. The curve fades as it is redrawn: a glowing trace. Notes kick a pendulum;
 * busy music turns the phases faster; tension lets the swing die sooner (tighter spirals) */
#define hgr scratch.harmonograph
static int wl_absi(int a) { return a < 0 ? -a : a; }
static void hgr_line(int x0, int y0, int x1, int y1, uint8_t hue)
{
    int dx = x1 - x0, dy = y1 - y0, n = wl_absi(dx) > wl_absi(dy) ? wl_absi(dx) : wl_absi(dy);
    if (n > 40) return; /* (a jump: the pen lifted) */
    for (int k = 0; k <= n; k++) {
        int x = n ? x0 + dx * k / n : x0, y = n ? y0 + dy * k / n : y0;
        if ((unsigned)x >= 240u || (unsigned)y >= 180u) continue;
        int v = hgr.v[y][x] + 90;
        hgr.v[y][x] = (uint8_t)(v > 255 ? 255 : v);
        hgr.h[y][x] = hue;
    }
}
static void harmonograph_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) {
        for (int j = 0; j < 180; j++)
            for (int i = 0; i < 240; i++) hgr.v[j][i] = 0, hgr.h[j][i] = 0;
        for (int k = 0; k < 4; k++) hgr.ph[k] = k * 1.3f, hgr.kick[k] = 0;
    }
    float dt = wl_dt(), act = vis_activity, ten = wl_t01();
    for (int j = 0; j < 180; j++) /* the old trace fades */
        for (int i = 0; i < 240; i++) hgr.v[j][i] = (uint8_t)(hgr.v[j][i] * 215 >> 8);
    /* the ratios: four voices' chord tones against the lowest, folded into one to two octaves; each voice's stray
     * from its tone detunes its pendulum a little, so a settled ensemble draws a still, closed figure and a
     * straying one makes it precess */
    int nv = bound(cv_cap, 2, EN_N);
    float lo = 999;
    for (int j = 0; j < nv; j++) lo = minf(lo, cv[j].target);
    static const float SIMPLE[8] = {1, 1.25f, 1.3333f, 1.5f, 1.6667f, 2, 2.5f, 3};
    float r[4];
    for (int k = 0; k < 4; k++) {
        const CVoice *w = &cv[(k * nv) / 4 + (k & 1)];
        float d = w->target - lo;
        while (d >= 19.5f) d -= 12;
        float q = cam_pow2(d * (1.f / 12)), best = 1;
        for (int i = 0; i < 8; i++) /* (the nearest simple ratio: the figure's shape) */
            if (vf(SIMPLE[i] - q) < vf(best - q)) best = SIMPLE[i];
        if (k == 0) best = 1;
        r[k] = best * (1 + .006f * clampf(w->pitch - w->target, -3, 3) + .0015f * k); /* (its stray: precession) */
    }
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int i = 0; i < nn; i++) hgr.kick[(nx[i] + i) & 3] = 1;
    for (int k = 0; k < 4; k++) {
        hgr.ph[k] += dt * (.04f + .35f * act) * (k + 1) * .37f;
        if (hgr.ph[k] > 6283.185f) hgr.ph[k] -= 6283.185f;
        hgr.kick[k] *= .9f;
    }
    float damp = (.5f + .9f * ten) / 130.f, amp = 84 * (1 + .1f * vis_hit); /* (the swing dies to a half .. a fifth) */
    int px = -999, py = -999;
    float s = 0;
    for (int q = 0; q < 2600; q++, s += .05f) {
        float fall = cam_pow2(-damp * s * 1.4427f);
        float a0 = 1 + .3f * hgr.kick[0], a1 = .25f + .3f * hgr.kick[1];
        float a2 = 1 + .3f * hgr.kick[2], a3 = .25f + .3f * hgr.kick[3];
        float x = (a0 * vs(r[0] * s + hgr.ph[0]) + a1 * vs(r[1] * s + hgr.ph[1])) / (a0 + a1);
        float y = (a2 * vs(r[2] * s * 1.0f + hgr.ph[2] + 1.5708f) + a3 * vs(r[3] * s + hgr.ph[3])) / (a2 + a3);
        int ix = 120 + (int)(x * fall * amp * 1.33f), iy = 90 + (int)(y * fall * amp);
        if (px > -999 && (q & 1 || fall > .6f)) /* (the pen lighter as the swing dies: no knot in the middle) */
            hgr_line(px, py, ix, iy, (uint8_t)(255 * fract(s * .004f + music_chord() * .5f)));
        px = ix, py = iy;
    }
}
static Ink harmonograph_px(int x, int y, float c)
{
    int j = y - 20;
    if (j < 0 || j >= 180) return ink(4, 5, 12);
    float v = hgr.v[j][x] * (1.f / 255);
    float glow = 0; /* (a soft halo: the neighbours) */
    if (x > 0 && x < 239 && j > 0 && j < 179)
        glow = (hgr.v[j][x - 1] + hgr.v[j][x + 1] + hgr.v[j - 1][x] + hgr.v[j + 1][x]) * (1.f / 1020);
    Ink col = fract_palette(.2f + .6f * hgr.h[j][x] * (1.f / 255) + .2f * c, cfg[SCENE] & 1);
    return mix(ink(4, 5, 12), light(col, .6f + 1.2f * v), sat(v * 1.3f + glow * .6f));
}

/* ------------------------------------------------------------------------------------------ REACTION DIFFUSION --- */
/* 29: Gray-Scott reaction-diffusion, two chemicals on an 80 x 60 torus: V feeds on U and spreads slower; spots split
 * and grow into coral. Tension walks the feed and kill rates from coral (settled) through worms to splitting spots
 * (tense); notes drop V where their pitch falls; busy music runs more steps a picture. Shown embossed, lit from
 * the upper left */
#define rd scratch.reaction
#define RD_W 80
#define RD_H 60
static void rd_drop(int x0, int y0, int r)
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r) {
                int x = (x0 + i + RD_W) % RD_W, y = (y0 + j + RD_H) % RD_H;
                rd.u[y][x] = .5f;
                rd.v[y][x] = .5f;
            }
}
static void reaction_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    if (wl_enter(world)) {
        for (int j = 0; j < RD_H; j++)
            for (int i = 0; i < RD_W; i++) rd.u[j][i] = 1, rd.v[j][i] = 0;
        for (int k = 0; k < 40; k++) rd_drop((int)(wl_rand() % RD_W), (int)(wl_rand() % RD_H), 3);
        rd.ox = rd.oy = 0;
    }
    float act = vis_activity, ten = wl_t01(), dt = wl_dt();
    rd.ox += dt * (.4f + 2.5f * act); /* (the field drifts: the coral flows past) */
    rd.oy += dt * (.25f + 1.2f * act) * (cfg[SCENE] & 1 ? -1 : 1);
    if (rd.ox > RD_W) rd.ox -= RD_W;
    if (rd.oy > RD_H) rd.oy -= RD_H;
    if (rd.oy < 0) rd.oy += RD_H;
    if (wl_randf() < .06f + .3f * act) { /* (a patch cleared: it grows back) */
        int x0 = (int)(wl_rand() % RD_W), y0 = (int)(wl_rand() % RD_H);
        for (int j = -4; j <= 4; j++)
            for (int i = -4; i <= 4; i++)
                if (i * i + j * j <= 16) rd.u[(y0 + j + RD_H) % RD_H][(x0 + i + RD_W) % RD_W] = 1,
                                         rd.v[(y0 + j + RD_H) % RD_H][(x0 + i + RD_W) % RD_W] = 0;
    }
    int nx[4], ny[4], nn = wl_notes(nx, ny);
    for (int i = 0; i < nn; i++) rd_drop(nx[i] * RD_W / WG_W, ny[i] * RD_H / WG_H, 2);
    /* the rates: coral (.0545, .062), worms (.046, .063), restless waves and spots (.03, .057) */
    float F, K;
    if (ten < .5f) F = .0545f + (.046f - .0545f) * ten * 2, K = .062f + .001f * ten * 2;
    else F = .046f + (.03f - .046f) * (ten - .5f) * 2, K = .063f - .006f * (ten - .5f) * 2;
    int steps = 6 + (int)(6 * act);
    static float pu[RD_W], pv[RD_W], cu[RD_W], cvv[RD_W], fu[RD_W], fv[RD_W];
    for (int it = 0; it < steps; it++) {
        for (int i = 0; i < RD_W; i++) fu[i] = rd.u[0][i], fv[i] = rd.v[0][i], pu[i] = rd.u[RD_H - 1][i],
                                        pv[i] = rd.v[RD_H - 1][i];
        for (int j = 0; j < RD_H; j++) {
            for (int i = 0; i < RD_W; i++) cu[i] = rd.u[j][i], cvv[i] = rd.v[j][i];
            const float *nu = j + 1 < RD_H ? rd.u[j + 1] : fu, *nv = j + 1 < RD_H ? rd.v[j + 1] : fv;
            for (int i = 0; i < RD_W; i++) {
                int l = i ? i - 1 : RD_W - 1, r = i + 1 < RD_W ? i + 1 : 0;
                float lu = .2f * (cu[l] + cu[r] + pu[i] + nu[i]) + .05f * (pu[l] + pu[r] + nu[l] + nu[r]) - cu[i];
                float lv = .2f * (cvv[l] + cvv[r] + pv[i] + nv[i]) + .05f * (pv[l] + pv[r] + nv[l] + nv[r]) - cvv[i];
                float u = cu[i], v = cvv[i], uvv = u * v * v;
                rd.u[j][i] = clampf(u + 1.0f * lu - uvv + F * (1 - u), 0, 1);
                rd.v[j][i] = clampf(v + .5f * lv + uvv - (F + K) * v, 0, 1);
            }
            for (int i = 0; i < RD_W; i++) pu[i] = cu[i], pv[i] = cvv[i];
        }
    }
}
static float rd_at(float fx, float fy) /* (on the torus, drifted) */
{
    fx += rd.ox;
    fy += rd.oy;
    int i = (int)fx, j = (int)fy;
    float a = fx - i, b = fy - j;
    int i0 = i % RD_W, j0 = j % RD_H, i1 = (i0 + 1) % RD_W, j1 = (j0 + 1) % RD_H;
    float top = rd.v[j0][i0] + (rd.v[j0][i1] - rd.v[j0][i0]) * a;
    float bot = rd.v[j1][i0] + (rd.v[j1][i1] - rd.v[j1][i0]) * a;
    return top + (bot - top) * b;
}
static Ink reaction_px(int x, int y, float c)
{
    float fx = (x + .5f) * (RD_W / 240.f) + RD_W, fy = (y - 20 + .5f) * (RD_H / 180.f) + RD_H;
    float v = rd_at(fx, fy), d = rd_at(fx - .35f, fy - .35f) - rd_at(fx + .35f, fy + .35f);
    float h = sat(v * 3.2f);
    Ink col = fract_palette(.25f + .45f * h + .2f * c, cfg[SCENE] & 1);
    Ink base = mix(ink(6, 8, 18), light(col, .5f + .8f * h), sat(h * 1.6f));
    return light(base, clampf(1 + d * 9, .35f, 1.8f));
}

/* --------------------------------------------------------------------------------------------------- CHLADNI --- */
/* 30: Chladni figures, sand on a vibrating square plate: it gathers where the plate stands still, the nodal lines
 * of cos(nπx)cos(mπy) − cos(mπx)cos(nπy). The chord picks the mode (n, m), a new chord's figure grows out of the
 * last over a second and a half; tension blends in a higher mode (finer, busier lines); scattered voices shake the
 * sand loose, settled voices let it gather sharp; busy music makes the grains dance */
#define chl scratch.chladni
static const uint8_t CHL_MODE[7][2] = {{3, 5}, {2, 7}, {4, 5}, {3, 7}, {5, 6}, {1, 8}, {4, 7}};
static void chladni_prep(int world, float e, float c)
{
    (void)e;
    (void)c;
    int ch = bound(cfg[CHORD], 0, 6);
    if (wl_enter(world)) chl.from = chl.to = ch, chl.blend = 1, chl.shake = chl.sweep = 0;
    float dt = wl_dt(), ten = wl_t01();
    if (ch != chl.to) chl.from = chl.to, chl.to = ch, chl.blend = 0;
    chl.blend = minf(1, chl.blend + dt / 1.5f);
    chl.hi = ten;
    chl.shake += dt * (2 + 18 * vis_activity);
    chl.sharp = 16 + 34 * cv_cohere;
    chl.sweep += dt * (.08f + .5f * vis_activity); /* (the drive sweeps slowly across the resonances) */
    if (chl.sweep > 6283.185f) chl.sweep -= 6283.185f;
    chl.sign = ch & 1 ? 1.f : -1.f;
    int n[6] = {CHL_MODE[chl.from][0], CHL_MODE[chl.from][1], CHL_MODE[chl.to][0], CHL_MODE[chl.to][1],
                CHL_MODE[chl.to][0] + 2, CHL_MODE[chl.to][1] + 3};
    for (int k = 0; k < 6; k++) {
        for (int i = 0; i < 240; i++) chl.cx[k][i] = vc(n[k] * 3.14159265f * (i + .5f) / 240);
        for (int j = 0; j < 180; j++) chl.cy[k][j] = vc(n[k] * 3.14159265f * (j + .5f) / 180);
    }
}
static Ink chladni_px(int x, int y, float c)
{
    int j = y - 20;
    if (j < 0 || j >= 180) return ink(5, 4, 8);
    float sg = chl.sign, sw = .5f + .5f * vs(chl.sweep);
    float fa = chl.cx[0][x] * chl.cy[1][j] + sg * chl.cx[1][x] * chl.cy[0][j];
    float fb = chl.cx[2][x] * chl.cy[3][j] + sg * chl.cx[3][x] * chl.cy[2][j];
    float fh = chl.cx[4][x] * chl.cy[5][j] - sg * chl.cx[5][x] * chl.cy[4][j];
    float f = fa + (fb - fa) * chl.blend;
    float hw = .2f + .35f * chl.hi + .3f * sw; /* (the higher mode: tension and the sweep) */
    f = f * (1 - hw) + fh * hw;
    uint32_t hsh = (uint32_t)(x * 73856093u) ^ (uint32_t)(j * 19349663u) ^ (uint32_t)((int)chl.shake * 83492791u);
    hsh ^= hsh >> 13;
    hsh *= 0x5bd1e995u;
    float grain = ((hsh >> 8) & 255) * (1.f / 255);
    float sand = sat(1 - vf(f) * chl.sharp * (.6f + .8f * grain));
    sand = sand * (.5f + .5f * sand) * (.6f + .4f * grain);
    Ink plate = mix(ink(8, 7, 14), ink(30, 22, 40), sat(.5f + .5f * f));
    Ink col = mix(ink(255, 238, 205), fract_palette(.55f + .25f * vf(f) + .2f * c, cfg[SCENE] & 1), .35f);
    float halo = sat(1 - vf(f) * 5) * .22f; /* (the plate glows near its still lines) */
    return mix(mix(plate, light(col, .5f), halo), col, sat(sand * 1.5f));
}
