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
            if (v[1] >= v[0] && v[1] >= v[2]) {
            } else if (v[1] < v[0] && v[1] < v[2])
                h += (wl_rand() & 1) ? ra : -ra;
            else
                h += v[0] > v[2] ? -ra : ra;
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
