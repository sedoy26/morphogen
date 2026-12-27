/* tests/screen_test.c: the screen effects (HOME + the first row's buttons; morph_row's effect bits 16 .. 21), drawn on
 * a few worlds:
 *   - off: the picture as it was, to the pixel;
 *   - MIRROR: the right half the left's mirror image;
 *   - PIXELS: blocks of 2 x 2 pixels or more, one colour each;
 *   - POSTER: four levels a channel;
 *   - DUOTONE: every pixel a blend of two colours;
 *   - STROBE: a beat brightens the picture, no beat leaves it be;
 *   - HUE DRIFT: the colours turn as the music moves, the brightness kept.
 * It includes core.c itself. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static uint16_t fb[180][240], ref[180][240];
static int tick;
static void check(const char *what, int ok, float v)
{
    printf("%-64s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void draw(int world, int effect, uint16_t out[180][240])
{
    tick++;
    for (int y = 20; y < 200; y++) {
        const uint16_t *r = morph_row(y, world, tick, 60, 50, -1, effect);
        for (int x = 0; x < 240; x++) out[y - 20][x] = r[x];
    }
}
static void start(int world)
{
    morph_init(44100);
    morph_scene(0, 0);
    cachew = -1; /* (the world entered anew) */
    cam.world = -1;
    deep.init = 0;
    vis_samples = 0;
    tick = 1000;
    for (int k = 0; k < 40; k++) morph_block(256);
    for (int i = 0; i < 3; i++) draw(world, 0, fb);
}
/* the same moment twice: the picture held (no time passes between the two draws but the clock's own) */
static void pair(int world, int effect)
{
    start(world);
    draw(world, 0, ref);
    start(world);
    draw(world, effect, fb);
}
static float lum(uint16_t c) { return .3f * (c >> 11) / 31 + .59f * (c >> 5 & 63) / 63 + .11f * (c & 31) / 31; }
static float mean_lum(uint16_t p[180][240])
{
    float s = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) s += lum(p[y][x]);
    return s / (180 * 240);
}
int main(void)
{
    static const int worlds[3] = {6, 9, 25};
    char what[96];
    for (int i = 0; i < 3; i++) {
        int w = worlds[i], n;
        pair(w, 0);
        n = 0;
        for (int y = 0; y < 180; y++)
            for (int x = 0; x < 240; x++) n += fb[y][x] != ref[y][x];
        snprintf(what, sizeof what, "world %d: no effect, the picture as it was (pixels changed)", w);
        check(what, n == 0, n);

        pair(w, 1 << 16);
        n = 0;
        for (int y = 0; y < 180; y++)
            for (int x = 0; x < 120; x++) n += fb[y][x] != fb[y][239 - x] || fb[y][x] != ref[y][x];
        snprintf(what, sizeof what, "world %d: MIRROR: the left half kept, the right its mirror (pixels off)", w);
        check(what, n == 0, n);

        pair(w, 1 << 17);
        n = 0;
        for (int y = 0; y < 180; y++)
            for (int x = 0; x < 240; x++) n += fb[y][x] != fb[y - y % sfx.block][x - x % sfx.block];
        snprintf(what, sizeof what, "world %d: PIXELS: blocks of one colour (pixels off)", w);
        check(what, n == 0, n);

        pair(w, 1 << 18);
        n = 0;
        for (int y = 0; y < 180; y++)
            for (int x = 0; x < 240; x++) {
                int r = fb[y][x] >> 11, g = fb[y][x] >> 5 & 63, b = fb[y][x] & 31;
                n += !(r == 0 || r == 10 || r == 20 || r == 31) || !(g == 0 || g == 21 || g == 42 || g == 63)
                     || !(b == 0 || b == 10 || b == 20 || b == 31);
            }
        snprintf(what, sizeof what, "world %d: POSTER: four levels a channel (pixels off)", w);
        check(what, n == 0, n);

        pair(w, 1 << 19);
        { /* two colours: the darkest and the lightest; every pixel on the line between, within the 565 steps */
            float lo = 9, hi = -1, a[3] = {0}, b[3] = {0};
            for (int y = 0; y < 180; y++)
                for (int x = 0; x < 240; x++) {
                    uint16_t c = fb[y][x];
                    float l = lum(c), v[3] = {(float)(c >> 11), (float)(c >> 5 & 63) / 2, (float)(c & 31)};
                    if (l < lo) lo = l, a[0] = v[0], a[1] = v[1], a[2] = v[2];
                    if (l > hi) hi = l, b[0] = v[0], b[1] = v[1], b[2] = v[2];
                }
            float worst = 0, d2 = 0;
            for (int k = 0; k < 3; k++) d2 += (b[k] - a[k]) * (b[k] - a[k]);
            for (int y = 0; y < 180; y++)
                for (int x = 0; x < 240; x++) {
                    uint16_t c = fb[y][x];
                    float v[3] = {(float)(c >> 11), (float)(c >> 5 & 63) / 2, (float)(c & 31)}, t = 0, e = 0;
                    for (int k = 0; k < 3; k++) t += (v[k] - a[k]) * (b[k] - a[k]);
                    t = d2 > 0 ? t / d2 : 0;
                    for (int k = 0; k < 3; k++) {
                        float q = v[k] - a[k] - t * (b[k] - a[k]);
                        e += q * q;
                    }
                    worst = maxf(worst, rootf(e));
                }
            snprintf(what, sizeof what, "world %d: DUOTONE: a blend of two colours (worst off the line, steps)", w);
            check(what, worst <= 1.6f && d2 > 30, worst);
        }

        start(w);
        vis_kick = 0, vis_hit = 0;
        draw(w, 0, ref);
        start(w);
        vis_kick = 0, vis_hit = 0;
        draw(w, 1 << 20, fb);
        float calm = mean_lum(fb) / maxf(1e-3f, mean_lum(ref));
        start(w);
        vis_kick = 1;
        draw(w, 0, ref);
        start(w);
        vis_kick = 1;
        draw(w, 1 << 20, fb);
        float beat = mean_lum(fb) / maxf(1e-3f, mean_lum(ref));
        snprintf(what, sizeof what, "world %d: STROBE: no beat, the picture as it was (brightness)", w);
        check(what, calm > .99f && calm < 1.01f, calm);
        snprintf(what, sizeof what, "world %d: STROBE: on a beat, brighter (brightness)", w);
        check(what, beat > 1.3f, beat);

        start(w);
        for (int k = 0; k < 60; k++) { /* 3 s: the hue drifts */
            for (int j = 0; j < 5; j++) morph_block(256);
            draw(w, 1 << 21, fb);
        }
        draw(w, 0, ref);
        draw(w, 1 << 21, fb);
        {
            float dc = 0, dl = 0;
            for (int y = 0; y < 180; y++)
                for (int x = 0; x < 240; x++) {
                    uint16_t p = fb[y][x], q = ref[y][x];
                    dc += vf((float)(p >> 11) - (q >> 11)) + vf((float)(p & 31) - (q & 31));
                    dl += vf(lum(p) - lum(q));
                }
            dc /= 180 * 240, dl /= 180 * 240;
            snprintf(what, sizeof what, "world %d: HUE DRIFT: the colours turned (mean red+blue change, steps)", w);
            check(what, dc > 1.5f, dc);
            snprintf(what, sizeof what, "world %d: HUE DRIFT: the brightness kept (mean change)", w);
            check(what, dl < .06f, dl);
        }
    }
    printf(fails ? "screen: %d FAILED\n" : "screen: all ok\n", fails);
    return fails != 0;
}
