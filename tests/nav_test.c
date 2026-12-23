/* tests/nav_test.c: the navigator (the endless worlds 8, 13, 19; MANDELBROT and MULTIBROT: tests/deep_test.c). For each world, a tune played for 30 s,
 * every frame drawn whole:
 *   - the fractal's detail fills the view: hardly a frame is plain background;
 *   - the zoom is seamless: no frame changes much more than the frames round it (the moves between maps
 *     included) and the camera stays finite and within its scale band;
 *   - the notes steer: the view travels the way they point (low keys left, high keys right, up the screen as
 *     the tune rises, down as it falls), as far as the edge lets it;
 *   - letting a key go changes nothing: the frame at the release is like any other;
 *   - silence: within ~8 s the zoom and the notes' travel stop (the set itself still moves with the voices).
 * It includes core.c itself, to read the camera. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static uint16_t fb[2][180][240];
static int tick;
static void check(const char *what, int ok, float v)
{
    printf("%-64s %8.3f  %s\n", what, v, ok ? "ok" : "FAIL");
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
static float detail(int slot) /* neighbours whose green differs clearly: fine structure */
{
    int n = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 1; x < 240; x++) {
            int a = fb[slot][y][x] >> 5 & 63, b = fb[slot][y][x - 1] >> 5 & 63;
            n += a - b > 4 || b - a > 4;
        }
    return n / (180.f * 239);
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
static void fresh(int world)
{
    morph_init(44100);
    morph_scene(0, 0);
    if (morph_get(19)) morph_set(62, 0);
    cam.world = -1;
    tick += 100;
    (void)world;
}
static void tune(int world)
{
    static const int mel[] = {55, 57, 59, 62, 64, 67, 69, 72, 74, 76, 79, 81, 79, 76, 72, 69, 64, 60, 57, 55, 52, 50};
    char what[96];
    fresh(world);
    float d[300], c[300];
    int flat = 0, bad = 0;
    for (int fr = 0; fr < 300; fr++) {
        int st = fr - 20;
        if (st >= 0 && st % 6 == 0 && st / 6 < 22) morph_local(mel[st / 6], 100);
        if (st >= 0 && st % 6 == 4 && st / 6 < 22) morph_local(mel[st / 6], 0);
        blocks();
        draw(world, fr & 1);
        d[fr] = detail(fr & 1);
        c[fr] = fr ? change() : 0;
        if (d[fr] < .02f) flat++, printf("  (world %d frame %d: plain, detail %.3f)\n", world, fr, d[fr]);
        bad += !(cam.s >= NAV_MIN * .99f && cam.s <= NAV_MAX && vf(cam.qx) + vf(cam.qy) < 10);
    }
    snprintf(what, sizeof what, "world %d: frames of plain background (of 300)", world);
    check(what, flat <= 15, (float)flat);
    snprintf(what, sizeof what, "world %d: the camera finite, in its band (bad frames)", world);
    check(what, bad == 0, (float)bad);
    /* seamless: against the median change of its neighbourhood (11 frames), no frame stands out */
    float worst = 0;
    int wf = 0;
    for (int fr = 6; fr < 294; fr++) {
        float w[11];
        for (int i = 0; i < 11; i++) w[i] = c[fr - 5 + i];
        for (int i = 0; i < 11; i++)
            for (int j = i + 1; j < 11; j++)
                if (w[j] < w[i]) {
                    float t = w[i];
                    w[i] = w[j];
                    w[j] = t;
                }
        /* a jump: three times its neighbourhood, and large in itself (5 of 63 levels; a playing frame changes
         * 7 .. 12): a small slide in a still stretch is not one */
        if (w[5] > .5f && c[fr] > 5 && c[fr] / w[5] > worst) worst = c[fr] / w[5], wf = fr;
    }
    printf("  (worst at frame %d: %.2f against %.2f)\n", wf, c[wf], c[wf] / (worst > 0 ? worst : 1));
    snprintf(what, sizeof what, "world %d: no frame jumps (worst change / local median)", world);
    check(what, worst < 3, worst);
}
/* the way the view travels in screen terms (half-widths; x right, y down) while one key is played again and
 * again (no step: no zoom) after another */
static void travel(int world, int note, int after, float *sx, float *sy)
{
    fresh(world);
    *sx = *sy = 0;
    for (int fr = 0; fr < 80; fr++) {
        if (fr == 5) morph_local(after, 100);
        if (fr == 7) morph_local(after, 0);
        if (fr >= 10 && fr % 5 == 0) morph_local(note, 100);
        if (fr >= 10 && fr % 5 == 3) morph_local(note, 0);
        float qx = cam.qx, qy = cam.qy, s = cam.s, cr = cam.cr, sr = cam.sr;
        int lev = cam.lev;
        blocks();
        draw(world, fr & 1);
        if (fr > 12 && cam.lev == lev && s > 0) {
            float dx = cam.qx - qx, dy = cam.qy - qy;
            *sx += (dx * cr + dy * sr) / s;
            *sy += (-dx * sr + dy * cr) / s;
        }
    }
}
/* it goes the way the notes point, as far as the edge lets it (along the edge, never off it): the travel has a
 * clear share along the way pointed (x from the key's place, -1 .. 1; y up as the tune rose, down as it fell) */
static void steer(int world)
{
    static const int cases[4][2] = {{50, 48}, {82, 80}, {66, 64}, {66, 68}};
    static const char *name[4] = {"a low key, rising: left and up", "a high key, rising: right and up",
                                  "the middle, rising: up", "the middle, falling: down"};
    char what[96];
    for (int i = 0; i < 4; i++) {
        float x, y, p = clampf((cases[i][0] - 66) / 18.f, -1, 1), hy = rootf(maxf(0, 1 - p * p));
        float wy = cases[i][0] > cases[i][1] ? -hy : hy; /* screen y is down */
        travel(world, cases[i][0], cases[i][1], &x, &y);
        float share = x * p + y * wy;
        snprintf(what, sizeof what, "world %d: %s (travel along it)", world, name[i]);
        check(what, share > .3f, share);
    }
}
static void letgo(int world)
{
    char what[96];
    fresh(world);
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
static void silence(int world) /* 8 s after the last note, a second: no zoom, no travel by the notes */
{
    char what[96];
    fresh(world);
    static const int mel[] = {60, 64, 67, 72, 76, 72, 67, 64};
    for (int fr = 0; fr < 80; fr++) {
        if (fr % 10 == 0) morph_local(mel[fr / 10], 100);
        if (fr % 10 == 5) morph_local(mel[fr / 10], 0);
        blocks();
        draw(world, fr & 1);
    }
    for (int fr = 0; fr < 80; fr++) blocks(), draw(world, fr & 1);
    float zoom = 0;
    for (int fr = 0; fr < 10; fr++) {
        float s = cam.s;
        int lev = cam.lev;
        blocks();
        draw(world, fr & 1);
        if (cam.lev == lev) zoom += vf(fract_log2(cam.s / s));
    }
    snprintf(what, sizeof what, "world %d: 8 s silent, a second: zoom (octaves)", world);
    check(what, zoom < .15f, zoom);
    snprintf(what, sizeof what, "world %d: 8 s silent: the notes' travel (its share)", world);
    check(what, cam.go < .05f, cam.go);
}
int main(void)
{
    static const int worlds[3] = {8, 13, 19};
    for (int i = 0; i < 3; i++) {
        tune(worlds[i]);
        steer(worlds[i]);
        letgo(worlds[i]);
        silence(worlds[i]);
    }
    printf(fails ? "nav: %d FAILED\n" : "nav: all ok\n", fails);
    return fails != 0;
}
