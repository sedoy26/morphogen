/* tests/deep_test.c: the dives (MANDELBROT, world 9; MULTIBROT, world 20). It includes core.c itself, to read the
 * camera.
 *   - repeatable: the same notes, the same pictures, to the pixel;
 *   - reversible: a climb and the same steps back down end where they started;
 *   - endless both ways: rising, through copy after copy; falling, through set after set above;
 *   - light: the iterations a frame, on average and at the worst frame (no spikes);
 *   - detailed: the share of the view near the set's edge (by the distance estimate, in doubles, here only), hardly
 *     a frame without it, and not mostly inside;
 *   - seamless: no frame jumps, a copy becoming the set included;
 *   - letting a key go changes nothing; in silence the zoom stops. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static uint16_t fb[2][180][240];
static int tick;
static void check(const char *what, int ok, float v)
{
    printf("%-64s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void blocks(void)
{
    for (int k = 0; k < 17; k++) morph_block(256); /* ~0.1 s */
}
static uint32_t frame_iters; /* the last frame's iterations, all told */
static void draw(int world, int slot)
{
    tick++;
    for (int y = 20; y < 200; y++) {
        const uint16_t *r = morph_row(y, world, tick, 60, 50, -1, 0);
        for (int x = 0; x < 240; x++) fb[slot][y - 20][x] = r[x];
    }
    frame_iters = deep.iters; /* (the camera's frame zeroes it before the first row) */
}
static float change(void) /* the mean change of green between the two frames */
{
    float s = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) {
            int a = fb[0][y][x] >> 5 & 63, b = fb[1][y][x] >> 5 & 63;
            s += a > b ? a - b : b - a;
        }
    return s / (180.f * 240);
}
static uint32_t sum(int slot)
{
    uint32_t h = 2166136261u;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) h = (h ^ fb[slot][y][x]) * 16777619u;
    return h;
}
static void fresh(int world, int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    if (morph_get(19)) morph_set(62, 0);
    cam.world = -1;
    deep.init = 0;
    vis_samples = 0; /* (the 20 ms clock's remainder: each run the same frame times) */
    tick += 100;
    (void)world;
}
/* the share of the view within 2 pixels of the set's edge, and inside (a 48 x 36 grid, doubles, the distance
 * estimate) */
static void detail(float *edge, float *inside)
{
    int ne = 0, ni = 0, n = 0;
    for (int j = 0; j < 36; j++)
        for (int i = 0; i < 48; i++) {
            double X = (i * 5 + 2.5 - 120) / 120, Y = (j * 5 + 2.5 - 90) / 120;
            double cx = deep.cx + deep.s * (X * deep.cr - Y * deep.sr), cy = deep.cy + deep.s * (X * deep.sr + Y * deep.cr);
            double zx = 0, zy = 0, dx = 0, dy = 0, r2 = 0;
            int k = 0;
            for (; k < 3000 && r2 < 1e8; k++) {
                double nx, ny, ex, ey;
                if (deep.power == 3) {
                    double qx = zx * zx - zy * zy, qy = 2 * zx * zy;
                    ex = 3 * (qx * dx - qy * dy) + 1;
                    ey = 3 * (qx * dy + qy * dx);
                    nx = qx * zx - qy * zy + cx;
                    ny = qx * zy + qy * zx + cy;
                } else {
                    ex = 2 * (zx * dx - zy * dy) + 1;
                    ey = 2 * (zx * dy + zy * dx);
                    nx = zx * zx - zy * zy + cx;
                    ny = 2 * zx * zy + cy;
                }
                dx = ex, dy = ey, zx = nx, zy = ny;
                r2 = zx * zx + zy * zy;
            }
            n++;
            if (r2 < 1e8) {
                ni++;
                continue;
            }
            double r = __builtin_sqrt(r2), de = r * __builtin_log(r) / __builtin_sqrt(dx * dx + dy * dy);
            if (de < 2 * deep.s / 120) ne++;
        }
    *edge = (float)ne / n;
    *inside = (float)ni / n;
}
/* a player noodling: small steps mostly, some leaps, rests; the same for the same seed */
static void noodle(uint32_t *seed, int fr, int *k, int *next, int *off)
{
    if (fr == *next) {
        *seed = *seed * 1103515245u + 12345u;
        int r = (*seed >> 16) % 100, d = r < 40 ? 2 : r < 70 ? -2 : r < 80 ? 5 : r < 90 ? -5 : r < 95 ? 12 : -12;
        *k += d;
        if (*k < 48) *k += 12;
        if (*k > 84) *k -= 12;
        morph_local(*k, 100);
        *off = fr + 3;
        *next = fr + 4 + (int)((*seed >> 8) % 12);
    }
    if (fr == *off) morph_local(*k, 0);
}
static float jumps(const float *c, int n)
{
    float worst = 0;
    for (int fr = 6; fr < n - 6; fr++) {
        float w[11];
        for (int i = 0; i < 11; i++) w[i] = c[fr - 5 + i];
        for (int i = 0; i < 11; i++)
            for (int j = i + 1; j < 11; j++)
                if (w[j] < w[i]) {
                    float t = w[i];
                    w[i] = w[j];
                    w[j] = t;
                }
        if (w[5] > .5f && c[fr] > 5 && c[fr] / w[5] > worst) worst = c[fr] / w[5];
    }
    return worst;
}
static void session(int world, int scene)
{
    char what[96];
    fresh(world, scene);
    static float c[900];
    int n = 900, k = 64, next = 30, off = -1, plain = 0, full = 0, bad = 0;
    uint32_t seed = 7 + scene, worst = 0, over = 0, budget = world == 9 ? DEEP_BUDGET9 : DEEP_BUDGET20;
    double iters = 0;
    float esum = 0;
    for (int fr = 0; fr < n; fr++) {
        noodle(&seed, fr, &k, &next, &off);
        blocks();
        draw(world, fr & 1);
        c[fr] = fr ? change() : 0;
        iters += frame_iters;
        if (frame_iters > worst) worst = frame_iters;
        over += fr > 1 && frame_iters > budget * 1.02f; /* (the first picture of a world: built coarse, at once) */
        bad += !(deep.s > 0 && deep.s < 2 && deep.u >= 0 && deep.u < 1 && vf(deep.cx) + vf(deep.cy) < 4);
        if (fr % 5 == 0) {
            float e, in;
            detail(&e, &in);
            esum += e;
            plain += e < .03f;
            full += in > .7f;
        }
    }
    snprintf(what, sizeof what, "world %d scene %d: near the edge, mean share of the view", world, scene + 1);
    check(what, esum / (n / 5.f) > .12f, esum / (n / 5.f));
    snprintf(what, sizeof what, "world %d scene %d: views nearly without edge (of %d)", world, scene + 1, n / 5);
    check(what, plain <= n / 5 / 20, (float)plain);
    snprintf(what, sizeof what, "world %d scene %d: views mostly inside (of %d)", world, scene + 1, n / 5);
    check(what, full <= n / 5 / 20, (float)full);
    snprintf(what, sizeof what, "world %d scene %d: the camera finite, in its band (bad frames)", world, scene + 1);
    check(what, bad == 0, (float)bad);
    snprintf(what, sizeof what, "world %d scene %d: iterations a frame, mean (thousands)", world, scene + 1);
    check(what, iters / n < 900e3, (float)(iters / n / 1e3));
    snprintf(what, sizeof what, "world %d scene %d: iterations, the worst frame (thousands)", world, scene + 1);
    check(what, worst < 2800e3, worst / 1e3f);
    snprintf(what, sizeof what, "world %d scene %d: frames over the budget of %u (a level swap too)", world, scene + 1,
             budget);
    check(what, over == 0, (float)over);
    snprintf(what, sizeof what, "world %d scene %d: no frame jumps (worst change / local median)", world, scene + 1);
    float j = jumps(c, n);
    check(what, j < 3, j);
}
/* the same notes twice: the same pictures */
static void repeat(int world)
{
    char what[96];
    static uint32_t h[300];
    int same = 1;
    for (int pass = 0; pass < 2; pass++) {
        fresh(world, 2);
        tick = 5000; /* (the picture's animation runs on the frame count) */
        int k = 64, next = 10, off = -1;
        uint32_t seed = 99;
        for (int fr = 0; fr < 300; fr++) {
            noodle(&seed, fr, &k, &next, &off);
            blocks();
            draw(world, fr & 1);
            if (pass == 0) h[fr] = sum(fr & 1);
            else same &= h[fr] == sum(fr & 1);
        }
    }
    snprintf(what, sizeof what, "world %d: the same notes twice, the same pictures", world);
    check(what, same, (float)same);
}
/* a rising tune for a minute, then the same steps falling: back through the same copies, and on above the start */
static void climb(int world)
{
    char what[96];
    fresh(world, 0);
    for (int fr = 0; fr < 5; fr++) blocks(), draw(world, fr & 1);
    int t0 = deep.t, lev0 = deep.lev, note = 50, deepest = 0, back = 0;
    static float c[1300];
    for (int fr = 0; fr < 600; fr++) { /* up a third, down a second: rising */
        if (fr % 8 == 0) note += (fr / 8) % 2 ? -2 : 3, morph_local(note, 100);
        if (fr % 8 == 5) morph_local(note, 0);
        blocks();
        draw(world, fr & 1);
        c[fr] = fr ? change() : 0;
        if (deep.lev > deepest) deepest = deep.lev;
    }
    snprintf(what, sizeof what, "world %d: a minute's climb, copies become sets (how many)", world);
    check(what, deepest >= 3, (float)deepest);
    snprintf(what, sizeof what, "world %d: ... seamless (worst change / local median)", world);
    float j = jumps(c, 600);
    check(what, j < 3, j);
    for (int fr = 0; fr < 1300 && !back; fr++) { /* the same steps the other way */
        if (fr % 8 == 0) note -= (fr / 8) % 2 ? -2 : 3, morph_local(note, 100);
        if (fr % 8 == 5) morph_local(note, 0);
        blocks();
        draw(world, fr & 1);
        back = deep.lev == lev0 && deep.t == t0;
    }
    snprintf(what, sizeof what, "world %d: falling, back through the same copies to the first", world);
    check(what, back, (float)back);
    fresh(world, 0); /* and from the start, falling: sets above it */
    note = 96;
    lev0 = 0;
    for (int fr = 0; fr < 600; fr++) {
        if (fr % 8 == 0) note -= (fr / 8) % 2 ? -2 : 3, morph_local(note, 100);
        if (fr % 8 == 5) morph_local(note, 0);
        blocks();
        draw(world, fr & 1);
    }
    snprintf(what, sizeof what, "world %d: a minute falling, sets above the first (how many)", world);
    check(what, deep.lev <= lev0 - 2, (float)(lev0 - deep.lev));
}
static void letgo(int world)
{
    char what[96];
    fresh(world, 0);
    for (int fr = 0; fr < 20; fr++) blocks(), draw(world, fr & 1);
    morph_local(60, 100);
    float held = 0, at;
    for (int fr = 0; fr < 12; fr++) {
        blocks();
        draw(world, fr & 1);
        if (fr > 6) held = maxf(held, change());
    }
    morph_local(60, 0);
    blocks();
    draw(world, 0);
    at = change();
    snprintf(what, sizeof what, "world %d: the release frame changes no more than held ones", world);
    check(what, at <= 1.5f * held + .3f, at);
}
/* a view held still: within a second (50 pictures at the budget) the picture is the full render of that view */
static void sharpen(int world)
{
    char what[96];
    fresh(world, 1);
    int k = 64, next = 30, off = -1;
    uint32_t seed = 5;
    for (int fr = 0; fr < 200; fr++) noodle(&seed, fr, &k, &next, &off), blocks(), draw(world, fr & 1);
    for (int fr = 0; fr < 50; fr++) { /* the camera held: its frame with no time passed, then the rows */
        deep_frame(world, 0, 0);
        for (int y = 20; y < 200; y++) deep_row(y, tick, .5f, 1, fb[0][0]);
    }
    int same = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) same += deep_cache[dl.cb[y]][dl.ca[x]] == deep_cell(deep_icol(x), deep_irow(y));
    snprintf(what, sizeof what, "world %d: a held view, after 1 s the full render's (share of pixels)", world);
    check(what, same >= .99f * 180 * 240, same / (180.f * 240));
}
static void silence(int world)
{
    char what[96];
    fresh(world, 0);
    static const int mel[] = {60, 64, 67, 72, 76, 72, 67, 64};
    for (int fr = 0; fr < 80; fr++) {
        if (fr % 10 == 0) morph_local(mel[fr / 10], 100);
        if (fr % 10 == 5) morph_local(mel[fr / 10], 0);
        blocks();
        draw(world, fr & 1);
    }
    for (int fr = 0; fr < 80; fr++) blocks(), draw(world, fr & 1);
    float s = deep.s;
    int lev = deep.lev;
    for (int fr = 0; fr < 10; fr++) blocks(), draw(world, fr & 1);
    float zoom = lev == deep.lev ? vf(fract_log2(deep.s / s)) : 9;
    snprintf(what, sizeof what, "world %d: 8 s silent, a second: zoom (octaves)", world);
    check(what, zoom < .05f, zoom);
}
int main(void)
{
    static const int worlds[2] = {9, 20};
    for (int i = 0; i < 2; i++) {
        for (int sc = 0; sc < 8; sc += 3) session(worlds[i], sc);
        repeat(worlds[i]);
        climb(worlds[i]);
        letgo(worlds[i]);
        sharpen(worlds[i]);
        silence(worlds[i]);
    }
    printf(fails ? "deep: %d FAILED\n" : "deep: all ok\n", fails);
    return fails != 0;
}
