/* tests/deep_test.c: the dives (MANDELBROT, world 9; MULTIBROT, world 20; BURNING SHIP, world 12). It includes core.c itself, to read the
 * camera.
 *   - repeatable: the same notes, the same pictures, to the pixel;
 *   - reversible: a climb and the same steps back down end where they started;
 *   - endless both ways: rising, through copy after copy; falling, through set after set above;
 *   - light: the iterations a frame, on average and at the worst frame (no spikes);
 *   - detailed: the share of the view near the set's edge (by the distance estimate, in doubles, here only), hardly
 *     a frame without it, and not mostly inside;
 *   - seamless: no frame jumps, a copy becoming the set included;
 *   - letting a key go changes nothing; in silence a slow drift in;
 *   - the music steers: voices apart dive, together rise (back the same way), busy is faster; the keys pick the
 *     copies at a fork, and early in a dive turn it to another. */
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
    morph_set(MASK, 15); /* (the grid parts on: a steady source of notes, so busy music, whatever the scenes' default) */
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
                } else if (deep.power == 4) { /* the burning ship: the fold's signs on the derivative */
                    double ax = zx < 0 ? -zx : zx, ay = zy < 0 ? -zy : zy;
                    double fx = zx < 0 ? -dx : dx, fy = zy < 0 ? -dy : dy;
                    ex = 2 * (ax * fx - ay * fy) + 1;
                    ey = 2 * (ax * fy + ay * fx);
                    nx = ax * ax - ay * ay + cx;
                    ny = 2 * ax * ay + cy;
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
    uint32_t seed = 7 + scene, worst = 0, over = 0, budget = world == 20 ? DEEP_BUDGET20 : DEEP_BUDGET9;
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
/* the music steers: voices apart (tension) dive in, voices together (settled) rise out, retracing the copies */
static void play(int world, int fr0, int frames, int busy)
{
    static const int mel[] = {60, 62, 64, 67, 69, 72, 69, 67};
    for (int fr = fr0; fr < fr0 + frames; fr++) {
        if (busy && fr % 2 == 0) morph_local(mel[(fr / 2) % 8] + 12, 70), morph_local(mel[(fr / 2) % 8] + 12, 0);
        blocks();
        draw(world, fr & 1);
    }
}
static void steer(int world)
{
    char what[96];
    fresh(world, 0);
    morph_set(62, 0); /* (the transport on: the ensemble plays) */
    morph_set(34, 2); /* the voices held apart */
    play(world, 0, 5, 0);
    float t0 = deep.travel;
    int lev0 = deep.lev, t00 = deep.t, deepest = 0;
    static float c[1300];
    for (int fr = 0; fr < 600; fr++) {
        blocks();
        vis_chordkick = vis_kick = vis_hit = vis_bloom = vis_pal = 0; /* (the camera alone: not the music's flashes, nor its colour steps) */
        draw(world, fr & 1);
        c[fr] = fr ? change() : 0;
        if (deep.lev > deepest) deepest = deep.lev;
    }
    snprintf(what, sizeof what, "world %d: a minute of voices apart: decades in", world);
    check(what, deep.travel - t0 >= 3, deep.travel - t0);
    snprintf(what, sizeof what, "world %d: ... copies become sets (how many)", world);
    check(what, deepest - lev0 >= 2, (float)(deepest - lev0));
    snprintf(what, sizeof what, "world %d: ... seamless (worst change / local median)", world);
    float j = jumps(c, 600);
    check(what, j < 3, j);
    morph_set(34, 1); /* together: back out the way it came */
    float t1 = deep.travel;
    int back = 0;
    for (int fr = 0; fr < 1300 && !back; fr++) {
        play(world, fr, 1, 0);
        back = deep.lev == lev0 && deep.t == t00;
    }
    snprintf(what, sizeof what, "world %d: voices together: rising, back through the same copies", world);
    check(what, back && deep.travel < t1, (float)back);
    float t2 = deep.travel;
    play(world, 0, 100, 0);
    snprintf(what, sizeof what, "world %d: ... and on out, 10 s (decades)", world);
    check(what, deep.travel - t2 <= -.5f, deep.travel - t2);
    play(world, 0, 500, 0);
    snprintf(what, sizeof what, "world %d: ... on above the first set (levels)", world);
    check(what, deep.lev < lev0, (float)(deep.lev - lev0));
    morph_set(34, 0);
}
/* busy playing travels faster than sparse, the tension the same */
static void busy(int world)
{
    char what[96];
    float d[2];
    for (int b = 0; b < 2; b++) {
        fresh(world, 0);
        morph_set(62, 0);
        morph_set(34, 2);
        play(world, 0, 30, b);
        float t0 = deep.travel;
        play(world, 30, 100, b);
        d[b] = deep.travel - t0;
    }
    snprintf(what, sizeof what, "world %d: dense notes travel further than none, 10 s (ratio)", world);
    check(what, d[1] >= 1.3f * d[0] && d[0] > 0, d[1] / maxf(d[0], 1e-6f));
    morph_set(34, 0);
}
/* the keys pick the branch at a fork: two keys, two copies; no key for 8 s, the chord's */
static int fork_with(int world, int key)
{
    fresh(world, 0);
    morph_set(62, 0);
    morph_set(34, 2);
    blocks();
    draw(world, 0); /* (the dive starts: its level known) */
    int t0 = deep.t, lev0 = deep.lev;
    for (int fr = 0; fr < 3000 && deep.lev == lev0; fr++) {
        if (key >= 0 && fr % 40 == 0) morph_local(key, 90), morph_local(key, 0);
        blocks();
        draw(world, fr & 1);
    }
    (void)t0;
    morph_set(34, 0);
    return deep.lev > lev0 ? deep.t : -1;
}
static void forks(int world)
{
    char what[96];
    int a = fork_with(world, 60), b = fork_with(world, 67), c = fork_with(world, 60), n = fork_with(world, -1);
    snprintf(what, sizeof what, "world %d: at a fork, two keys take two copies (%d, %d)", world, a, b);
    check(what, a >= 0 && b >= 0 && a != b, (float)(a != b));
    snprintf(what, sizeof what, "world %d: the same key, the same copy", world);
    check(what, a == c, (float)(a == c));
    snprintf(what, sizeof what, "world %d: no key: the chord picks (a copy)", world);
    check(what, n >= 0, (float)n);
}
/* a key early in a dive turns it to another copy, gliding (no frame jump); late, it does not */
static void reaim(int world)
{
    char what[96];
    fresh(world, 0);
    morph_set(62, 0);
    morph_set(34, 2);
    for (int fr = 0; fr < 3000 && !(deep.u < .15f && deep.lev > 0); fr++) blocks(), draw(world, fr & 1);
    int t = deep.t, k = 48, moved = 0;
    static float c[60];
    for (int tries = 0; tries < 12 && !moved; tries++, k += 1) {
        morph_local(k, 90), morph_local(k, 0);
        blocks();
        draw(world, 0);
        moved = deep.t != t;
    }
    for (int fr = 0; fr < 60; fr++) blocks(), draw(world, fr & 1), c[fr] = fr ? change() : 0;
    snprintf(what, sizeof what, "world %d: a key at the dive's start: another copy", world);
    check(what, moved, (float)moved);
    snprintf(what, sizeof what, "world %d: ... gliding (worst change / local median)", world);
    float j = jumps(c, 60);
    check(what, j < 3, j);
    for (int fr = 0; fr < 3000 && deep.u < .5f; fr++) blocks(), draw(world, fr & 1);
    t = deep.t;
    for (int kk = 48; kk < 60; kk++) morph_local(kk, 90), morph_local(kk, 0), blocks(), draw(world, 0);
    snprintf(what, sizeof what, "world %d: a key halfway down: the same copy", world);
    check(what, deep.t == t || deep.u < .3f, (float)(deep.t == t));
    morph_set(34, 0);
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
    /* each pixel's stored count computed anew at its line's own coordinate, and that line where the pixel should be
     * (the burning ship's counts are noise: at a hundredth of a pixel off, others; so not against the pixel's own) */
    int same = 0;
    float worstoff = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) {
            same += deep_cache[dl.cb[y]][dl.ca[x]] == deep_cell(dl.a[dl.ca[x]], dl.b[dl.cb[y]]);
            worstoff = maxf(worstoff, maxf(vf(dl.a[dl.ca[x]] - deep_icol(x)), vf(dl.b[dl.cb[y]] - deep_irow(y))) / (deep.s / 120));
        }
    snprintf(what, sizeof what, "world %d: a held view, after 1 s the full render's (share of pixels)", world);
    check(what, same >= .99f * 180 * 240, same / (180.f * 240));
    snprintf(what, sizeof what, "world %d: ... each line where it should be (the worst, pixels)", world);
    check(what, worstoff <= .05f, worstoff);
}
static void silence(int world)
{
    char what[96];
    fresh(world, 0);
    for (int fr = 0; fr < 20; fr++) blocks(), draw(world, fr & 1);
    float t0 = deep.travel;
    for (int fr = 0; fr < 100; fr++) blocks(), draw(world, fr & 1);
    snprintf(what, sizeof what, "world %d: 10 s of silence: a slow drift in (decades)", world);
    check(what, deep.travel - t0 >= .3f && deep.travel - t0 <= 1, deep.travel - t0);
}
/* a key's turn early in a dive, then a level swap while the view still glides: the camera carries on where it was
 * (the view's centre after the swap where the one before maps to, within a frame's own motion), going down (fast,
 * voices apart) and going up (the voices settled at once) */
static float swap_jump(float cx, float cy, float s, int t, int down)
{
    const float *m = dive_copy(t);
    float px, py; /* the old centre in the new level's coordinates */
    if (down) {
        float dx = cx - m[0], dy = cy - m[1], q = m[2] * m[2] + m[3] * m[3];
        px = (dx * m[2] + dy * m[3]) / q;
        py = (dy * m[2] - dx * m[3]) / q;
    } else {
        px = m[0] + cx * m[2] - cy * m[3];
        py = m[1] + cx * m[3] + cy * m[2];
    }
    float S = rootf(m[2] * m[2] + m[3] * m[3]), sn = down ? s / S : s * S;
    return rootf((px - deep.cx) * (px - deep.cx) + (py - deep.cy) * (py - deep.cy)) / maxf(sn, deep.s);
}
static void glides(int world)
{
    float worst[2] = {0, 0}, plain = 0, glide = 0; /* (plain: swaps down with no glide, the frame's own motion) */
    int seen[2] = {0, 0};
    for (int trial = 0; trial < 8; trial++)
        for (int up = 0; up < 2; up++) {
            fresh(world, trial);
            morph_set(62, 0);
            int fr = 0, k = 48;
            for (int lap = 0; lap < 4; lap++) {
                float lo = up ? 0 : .22f, hi = up ? .1f : .3f; /* (up: a turn near the dive's top) */
                for (; fr < 3000 && !(deep.u > lo && deep.u < hi && !deep.turned && deep.lev > 0); fr++) {
                    blocks();
                    vis_tension = 1, vis_activity = 1;
                    draw(world, fr & 1);
                }
                morph_local(k, 90), morph_local(k, 0);
                k = 48 + (k + 5) % 12;
                for (int f2 = 0; f2 < 80; f2++, fr++) {
                    blocks();
                    vis_tension = up && deep.turned ? -1 : 1, vis_activity = 1;
                    if (up && deep.turned) deep.dir = -1; /* (the worst case: the direction turned round at once) */
                    float cx = deep.cx, cy = deep.cy, sc = deep.s, og = deep.og;
                    int lv = deep.lev, t = deep.t;
                    draw(world, fr & 1);
                    if (deep.lev == lv && og > 0) /* (a gliding frame with no swap: how far it moves) */
                        glide = maxf(glide, rootf((deep.cx - cx) * (deep.cx - cx) + (deep.cy - cy) * (deep.cy - cy)) / deep.s);
                    if (og <= 0) {
                        if (deep.lev == lv + 1) plain = maxf(plain, swap_jump(cx, cy, sc, t, 1));
                    } else if (deep.lev == lv + 1) {
                        float j = swap_jump(cx, cy, sc, t, 1);
                        worst[0] = maxf(worst[0], j), seen[0]++;
                    } else if (deep.lev == lv - 1) {
                        float j = swap_jump(cx, cy, sc, deep.t, 0);
                        worst[1] = maxf(worst[1], j), seen[1]++;
                    }
                    if (deep.lev != lv && !up) break;
                }
            }
        }
    /* a swap frame moves no more than the glide's own frames (or, slow, half a half-width): before the fix, a swap
     * mid-glide threw the view 3 to 200 half-widths */
    float lim = maxf(.5f, glide);
    char what[112];
    snprintf(what, sizeof what, "world %d: swaps down while gliding (%d): the worst move, half-widths (at most %.2f)",
             world, seen[0], lim);
    check(what, (seen[0] > 0 || world == 12) && worst[0] <= lim, worst[0]); /* (the ship's copies are deep: no swap
                                                                              * comes within a glide) */
    snprintf(what, sizeof what, "world %d: swaps up while gliding (%d): the worst move, half-widths (at most %.2f)",
             world, seen[1], lim);
    check(what, seen[1] > 0 && worst[1] <= lim, worst[1]);
    (void)plain;
}
int main(void)
{
    static const int worlds[3] = {9, 20, 12};
    for (int i = 0; i < 3; i++) {
        for (int sc = 0; sc < 8; sc += 3) session(worlds[i], sc);
        repeat(worlds[i]);
        steer(worlds[i]);
        busy(worlds[i]);
        forks(worlds[i]);
        reaim(worlds[i]);
        glides(worlds[i]);
        letgo(worlds[i]);
        sharpen(worlds[i]);
        silence(worlds[i]);
    }
    printf(fails ? "deep: %d FAILED\n" : "deep: all ok\n", fails);
    return fails != 0;
}
