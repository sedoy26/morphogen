/* tests/vistune_test.c: the VISUALS page's picture settings (morph_vis_tune; COLOUR in morph_row's effect bits 24 ..
 * 30), over any world:
 *   - at their middle (SPEED 50, REACT 50, COLOUR 0) the picture as it was, to the pixel;
 *   - SPEED: the worlds' clocks (the music-paced one and the real one) run 4x at 100, a quarter at 0;
 *   - REACT: a beat's flash 0 at 0, twice at 100;
 *   - COLOUR: the colours turned round the grey axis, the brightness kept; 100 a full turn back to where it was.
 * It includes core.c itself. */
#include "../app/core.c"
int printf(const char *, ...);
static int fails;
static uint16_t fb[180][240], ref[180][240];
static void check(const char *what, int ok, float v)
{
    printf("%-64s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void draw(int world, int effect, uint16_t out[180][240])
{
    for (int y = 20; y < 200; y++) {
        const uint16_t *r = morph_row(y, world, 1000, 60, 50, -1, effect);
        for (int x = 0; x < 240; x++) out[y - 20][x] = r[x];
    }
}
static void start(int speed, int react)
{
    morph_init(44100);
    morph_scene(0, 0);
    morph_vis_tune(speed, react);
    cachew = -1;
    cam.world = -1;
    deep.init = 0;
    vis_samples = 0;
    morph_set(62, 0); /* (playing: notes, beats) */
}
static float lum(uint16_t c) { return .3f * (c >> 11) / 31 + .59f * (c >> 5 & 63) / 63 + .11f * (c & 31) / 31; }
/* the channels' plain mean (a turn round the grey axis keeps it) */
static float avg(uint16_t c) { return ((c >> 11) / 31.f + (c >> 5 & 63) / 63.f + (c & 31) / 31.f) / 3; }
static int differ(void)
{
    int n = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) n += fb[y][x] != ref[y][x];
    return n;
}
int main(void)
{
    /* the middle: as before (no morph_vis_tune call at all against SPEED 50 REACT 50) */
    static const int W[3] = {6, 9, 25};
    for (int i = 0; i < 3; i++) {
        morph_init(44100);
        morph_scene(0, 0);
        cachew = -1, cam.world = -1, deep.init = 0, vis_samples = 0;
        morph_set(62, 0);
        for (int k = 0; k < 400; k++) morph_block(256);
        draw(W[i], 0, ref);
        start(50, 50);
        for (int k = 0; k < 400; k++) morph_block(256);
        draw(W[i], 0, fb);
        check(i == 0 ? "SPEED 50, REACT 50: world 6 to the pixel (pixels off)"
              : i == 1 ? "SPEED 50, REACT 50: world 9 to the pixel (pixels off)"
                       : "SPEED 50, REACT 50: world 25 to the pixel (pixels off)",
              differ() == 0, differ());
    }
    /* SPEED: 10 s of music */
    float clk[3];
    uint32_t ms[3];
    static const int SP[3] = {0, 50, 100};
    for (int i = 0; i < 3; i++) {
        start(SP[i], 50);
        uint32_t ms0 = vis_ms; /* (it runs on from morph_init to morph_init) */
        for (int k = 0; k < 10 * 44100 / 256; k++) morph_block(256);
        clk[i] = vis_clock, ms[i] = vis_ms - ms0;
    }
    check("SPEED 100: the music-paced clock 4x SPEED 50's", vf(clk[2] / clk[1] - 4) < .05f, clk[2] / clk[1]);
    check("SPEED 0: the music-paced clock a quarter", vf(clk[0] / clk[1] - .25f) < .01f, clk[0] / clk[1]);
    check("SPEED 100: the real clock 4x", vf((float)ms[2] / ms[1] - 4) < .05f, (float)ms[2] / ms[1]);
    check("SPEED 0: the real clock a quarter", vf((float)ms[0] / ms[1] - .25f) < .01f, (float)ms[0] / ms[1]);
    /* REACT: the strongest flash over 10 s */
    float hit[3];
    for (int i = 0; i < 3; i++) {
        start(50, SP[i]);
        morph_scene(8, 0); /* (DUB TECHNO: beats) */
        hit[i] = 0;
        for (int k = 0; k < 10 * 44100 / 256; k++) {
            morph_block(256);
            hit[i] = maxf(hit[i], maxf(vis_hit, vis_kick));
        }
    }
    check("REACT 50: beats flash", hit[1] > .2f, hit[1]);
    check("REACT 0: no flash", hit[0] == 0, hit[0]);
    check("REACT 100: twice the flash", vf(hit[2] / hit[1] - 2) < .05f, hit[2] / hit[1]);
    /* COLOUR */
    start(50, 50);
    for (int k = 0; k < 400; k++) morph_block(256);
    draw(6, 0, ref);
    draw(6, 0, ref); /* (the same moment: the tick and the clock held) */
    draw(6, 33 << 24, fb);
    float dl = 0, dc = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) {
            dl += vf(avg(fb[y][x]) - avg(ref[y][x]));
            int a = ref[y][x], b = fb[y][x];
            dc += vf((float)(a >> 11) - (b >> 11)) + vf((float)(a & 31) - (b & 31));
        }
    dl /= 180 * 240, dc /= 180 * 240;
    check("COLOUR 33: the colours turned (mean channel change)", dc > 2, dc);
    check("COLOUR 33: the brightness kept (the channels' mean, mean change)", dl < .04f, dl);
    draw(6, 100 << 24, fb);
    int off = 0;
    for (int y = 0; y < 180; y++)
        for (int x = 0; x < 240; x++) off += vf(lum(fb[y][x]) - lum(ref[y][x])) > .05f;
    check("COLOUR 100: a full turn, back to the picture (pixels off)", off < 180 * 240 / 100, off);
    printf(fails ? "vistune: %d FAILED\n" : "vistune: all ok\n", fails);
    return fails != 0;
}
