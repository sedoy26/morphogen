/* tests/deep_test.c: the deep zooms (MANDELBROT, world 9; MULTIBROT, world 20). It includes core.c itself, to read
 * the camera.
 *   - the pair-of-floats arithmetic is exact enough: sums and products to ~2^-44 (against doubles, here only);
 *   - played for 90 s (a player noodling: small steps, leaps, rests), the fractal is on the screen: hardly a frame
 *     without its edge (edge pixels by the distance estimate, not colour bands); no frame jumps; the camera finite;
 *     the cost within its budget;
 *   - it is a deep zoom: a long climb takes it past where float32 ends (1e-7) with the edge still in view;
 *   - the notes steer: the view travels the way they point, and steadily (not this way and that);
 *   - letting a key go changes nothing; in silence the zoom and the notes' travel stop. */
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
static void draw(int world, int slot)
{
    tick++;
    for (int y = 20; y < 200; y++) {
        const uint16_t *r = morph_row(y, world, tick, 60, 50, -1, 0);
        for (int x = 0; x < 240; x++) fb[slot][y - 20][x] = r[x];
    }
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
static void fresh(int world, int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    if (morph_get(19)) morph_set(62, 0);
    cam.world = -1;
    deep.world = -1;
    tick += 100;
    (void)world;
}
static void arithmetic(void)
{
    double worst = 0;
    uint32_t h = 1;
    for (int i = 0; i < 2000; i++) {
        float v[4];
        for (int k = 0; k < 4; k++) {
            h = h * 1664525u + 1013904223u;
            v[k] = ((h >> 8) / 16777216.f - .5f) * 4;
        }
        dsf a = ds_norm(v[0], v[1] * 1e-8f), b = ds_norm(v[2], v[3] * 1e-8f);
        double A = (double)a.h + a.l, B = (double)b.h + b.l;
        dsf p = ds_mul(a, b), s = ds_add(a, b);
        double ep = ((double)p.h + p.l - A * B) / (A * B > 1e-3 || A * B < -1e-3 ? A * B : 1e-3);
        double es = ((double)s.h + s.l - (A + B)) / 4;
        if (ep < 0) ep = -ep;
        if (es < 0) es = -es;
        if (ep > worst) worst = ep;
        if (es > worst) worst = es;
    }
    check("pairs of floats: the worst relative error of a sum or product", worst < 6e-14, (float)worst);
}
static void session(int world, int scene)
{
    char what[96];
    fresh(world, scene);
    static float c[900];
    int plain = 0, bad = 0, n = 900;
    float cost = 0, smin = 9;
    uint32_t seed = 7 + scene;
    int k = 64, next = 30, off = -1;
    for (int fr = 0; fr < n; fr++) {
        if (fr == next && fr < n - 100) {
            seed = seed * 1103515245u + 12345u;
            int r = (seed >> 16) % 100, d = r < 40 ? 2 : r < 70 ? -2 : r < 80 ? 5 : r < 90 ? -5 : r < 95 ? 12 : -12;
            k += d;
            if (k < 48) k += 12;
            if (k > 84) k -= 12;
            morph_local(k, 100);
            off = fr + 3;
            next = fr + 4 + (int)((seed >> 8) % 12);
        }
        if (fr == off) morph_local(k, 0);
        blocks();
        draw(world, fr & 1);
        c[fr] = fr ? change() : 0;
        if (fr > 2 && deep.edgefrac < .01f) plain++;
        if (fr > 2) cost += deep.cost;
        smin = minf(smin, deep.s);
        bad += !(deep.s >= DEEP_SMIN && deep.s <= 1.6f && vf(deep.cx.h) + vf(deep.cy.h) < 4);
    }
    snprintf(what, sizeof what, "world %d scene %d: frames without the set's edge (of %d)", world, scene + 1, n);
    check(what, plain <= n / 50, (float)plain);
    snprintf(what, sizeof what, "world %d scene %d: the camera finite, in its band (bad frames)", world, scene + 1);
    check(what, bad == 0, (float)bad);
    snprintf(what, sizeof what, "world %d scene %d: iterations a computed pixel, mean", world, scene + 1);
    check(what, cost / (n - 3) < DEEP_BUDGET * 1.25f, cost / (n - 3));
    float worst = 0;
    int wf = 0;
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
        if (w[5] > .5f && c[fr] > 5 && c[fr] / w[5] > worst) worst = c[fr] / w[5], wf = fr;
    }
    printf("  (worst at frame %d: %.2f)\n", wf, c[wf]);
    snprintf(what, sizeof what, "world %d scene %d: no frame jumps (worst change / local median)", world, scene + 1);
    check(what, worst < 3, worst);
}
static float depth(void) /* decades below the first set, through the minibrots dived into */
{
    float d = -fract_log2(deep.s) * .30103f;
    for (int k = 0; k < deep.sp; k++)
        d -= fract_log2(rootf(deep.stk[k].szx * deep.stk[k].szx + deep.stk[k].szy * deep.stk[k].szy)) * .30103f;
    return d;
}
/* climbing for 90 s: past float32's end (7 decades), into minibrots that become whole sets (endless), the edge in
 * view all along */
static void dive(int world)
{
    char what[96];
    fresh(world, 0);
    int note = 50, lostframes = 0;
    float deepest = 0;
    for (int fr = 0; fr < 900; fr++) {
        if (fr % 8 == 0) { /* up a third, down a second: rising, slowly */
            note += (fr / 8) % 2 ? -2 : 3;
            morph_local(note, 100);
        }
        if (fr % 8 == 5) morph_local(note, 0);
        blocks();
        draw(world, fr & 1);
        if (fr > 100 && deep.edgefrac < .01f) lostframes++;
        deepest = maxf(deepest, depth());
    }
    snprintf(what, sizeof what, "world %d: a long climb goes deep (decades, all told)", world);
    check(what, deepest > 9, deepest);
    snprintf(what, sizeof what, "world %d: ... through minibrots become whole sets (how many)", world);
    check(what, deep.lev >= 1, (float)deep.lev);
    snprintf(what, sizeof what, "world %d: the edge in view on the way (frames without, of 800)", world);
    check(what, lostframes < 24, (float)lostframes);
}
/* one key played again and again (no step: no zoom) after another: the travel, in screen terms (x right, y down),
 * summed, and summed by size (how steady its way) */
static void travel(int world, int note, int after, float *sx, float *sy, float *len)
{
    fresh(world, 0);
    *sx = *sy = *len = 0;
    float px = 0, py = 0;
    for (int fr = 0; fr < 90; fr++) {
        if (fr == 5) morph_local(after, 100);
        if (fr == 7) morph_local(after, 0);
        if (fr >= 10 && fr % 5 == 0) morph_local(note, 100);
        if (fr >= 10 && fr % 5 == 3) morph_local(note, 0);
        dsf cx = deep.cx, cy = deep.cy;
        blocks();
        draw(world, fr & 1);
        if (fr > 15) {
            dsf dx = ds_add(deep.cx, (dsf){-cx.h, -cx.l}), dy = ds_add(deep.cy, (dsf){-cy.h, -cy.l});
            float X, Y;
            deep_unoffset(dx.h + dx.l, dy.h + dy.l, &X, &Y);
            px += X;
            py += Y;
            if (fr % 10 == 0) { /* a second's travel at a time; a second of resting (under a tenth) is not travel */
                float l = rootf(px * px + py * py);
                if (l > .1f) *len += l, *sx += px, *sy += py;
                px = py = 0;
            }
        }
    }
}
static void steer(int world)
{
    static const int cases[4][2] = {{50, 48}, {82, 80}, {66, 64}, {66, 68}};
    static const char *name[4] = {"a low key, rising: left and up", "a high key, rising: right and up",
                                  "the middle, rising: up", "the middle, falling: down"};
    char what[96];
    for (int i = 0; i < 4; i++) {
        float x, y, len, p = clampf((cases[i][0] - 66) / 18.f, -1, 1), hy = rootf(maxf(0, 1 - p * p));
        float wy = cases[i][0] > cases[i][1] ? -hy : hy; /* screen y is down */
        travel(world, cases[i][0], cases[i][1], &x, &y, &len);
        float total = rootf(x * x + y * y) + 1e-6f, share = (x * p + y * wy) / total;
        snprintf(what, sizeof what, "world %d: %s (cosine of the way)", world, name[i]);
        check(what, share > .35f && (total > .5f || len < 1), share);
        /* steadily: on its way (net / path), or at rest where the set ends that way (little path): no jitter */
        snprintf(what, sizeof what, "world %d: %s, steadily (net / path; path)", world, name[i]);
        check(what, total / (len + 1e-6f) > .6f || len < 1, len < 1 ? len : total / (len + 1e-6f));
    }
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
    for (int fr = 0; fr < 10; fr++) blocks(), draw(world, fr & 1);
    float zoom = vf(fract_log2(deep.s / s));
    snprintf(what, sizeof what, "world %d: 8 s silent, a second: zoom (octaves)", world);
    check(what, zoom < .05f, zoom);
    snprintf(what, sizeof what, "world %d: 8 s silent: the notes' lead", world);
    check(what, deep.go < .05f, deep.go);
}
int main(void)
{
    arithmetic();
    static const int worlds[2] = {9, 20};
    for (int i = 0; i < 2; i++) {
        for (int sc = 0; sc < 8; sc += 3) session(worlds[i], sc);
        dive(worlds[i]);
        steer(worlds[i]);
        letgo(worlds[i]);
        silence(worlds[i]);
    }
    printf(fails ? "deep: %d FAILED\n" : "deep: all ok\n", fails);
    return fails != 0;
}
