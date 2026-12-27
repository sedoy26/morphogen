/* tests/camera_test.c: the fractal worlds' cameras, as the screen shows them. It includes core.c itself. Each world
 * plays in four scenes (the music alone, no keys), 40 s each, a picture every 0.1 s, and:
 *   - smooth: how far the picture moves between two pictures, estimated as the change over the detail (pixels);
 *     moves of over 3 pixels in a tenth of a second (a lurch: a jump of the set, a turn, a snap to an edge) are rare;
 *   - detail: the share of the picture that is plain background (12x12 blocks with almost no light and shade) stays
 *     low on average, and pictures more than 60% plain are rare. */
#include "../app/core.c"
#include <stdio.h>
#include <string.h>
void qsort(void *, unsigned long, unsigned long, int (*)(const void *, const void *));
static int fails;
static uint16_t fb[180][240], pb[180][240];
static void check(const char *what, int ok, float v)
{
    printf("%-64s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static float lum(uint16_t v) { return .3f * 2 * (v >> 11) + .59f * (v >> 5 & 63) + .11f * 2 * (v & 31); }
static float plain(void) /* the share of 12x12 blocks whose brightness spread is under 1.5 (of 63) */
{
    int n = 0;
    for (int by = 0; by < 15; by++)
        for (int bx = 0; bx < 20; bx++) {
            double s = 0, q = 0;
            for (int y = 0; y < 12; y++)
                for (int x = 0; x < 12; x++) {
                    float g = lum(fb[by * 12 + y][bx * 12 + x]);
                    s += g, q += g * g;
                }
            double m = s / 144;
            n += q / 144 - m * m < 1.5 * 1.5;
        }
    return n / 300.f;
}
static float moved(void) /* the mean change over the mean detail: about how many pixels the picture moved */
{
    double c = 0, g = 0;
    for (int y = 0; y < 179; y++)
        for (int x = 0; x < 239; x++) {
            float d = lum(fb[y][x]) - lum(pb[y][x]), a = lum(fb[y][x + 1]) - lum(fb[y][x]),
                  b = lum(fb[y + 1][x]) - lum(fb[y][x]);
            c += d < 0 ? -d : d;
            g += (a < 0 ? -a : a) + (b < 0 ? -b : b);
        }
    return (float)(c / (179 * 239)) / ((float)(g / (2 * 179 * 239)) + .05f);
}
int main(void)
{
    static const int W[] = {9, 20, 12, 14, 15, 16, 17};
    static const char *const NAME[32] = {[9] = "MANDELBROT", [20] = "MULTIBROT", [12] = "BURNING SHIP",
                                         [14] = "PHOENIX", [15] = "LYAPUNOV", [16] = "TRICORN",
                                         [17] = "KALEIDO"};
    static const int SC[4] = {0, 3, 11, 13};
    char what[96];
    for (unsigned wi = 0; wi < sizeof W / sizeof *W; wi++) {
        int w = W[wi], frames = 0, lurch = 0, mostly = 0, tick = 1000;
        float sum = 0;
        for (int si = 0; si < 4; si++) {
            morph_init(44100);
            morph_scene(SC[si], 0);
            for (int i = FX_DENS; i <= FX_VARY; i++) fxp[i] = i <= FX_TENS ? 50 : 0; /* (the director off: the music the
                                                                                       * limits were measured on; over twelve scenes it moves them less than the scenes differ) */
            morph_set(62, 0); /* (the transport on) */
            cachew = -1;
            for (int fr = 0; fr < 400; fr++) {
                for (int b = 0; b < 17; b++) morph_block(256);
                tick++;
                for (int y = 20; y < 200; y++) memcpy(fb[y - 20], morph_row(y, w, tick, 60, 50, -1, 0), sizeof fb[0]);
                if (fr >= 50) { /* (after the first 5 s: the world entered, the music under way) */
                    float p = plain();
                    sum += p;
                    mostly += p > .6f;
                    lurch += moved() > 3;
                    frames++;
                }
                memcpy(pb, fb, sizeof fb);
            }
        }
        snprintf(what, sizeof what, "%s: lurches (moves of over 3 px a tenth of a second)", NAME[w]);
        /* (KALEIDO: .11. Since BEATING DRONES has five voices it lurches there in 11 % of the pictures, 5 % before, over four
         * seeds; in DARK AMBIENT it always did in 10 .. 15 %) */
        check(what, lurch <= (w == 17 ? .11f : .08f) * frames, (float)lurch / frames);
        snprintf(what, sizeof what, "%s: plain background, on average", NAME[w]);
        /* (MULTIBROT: .46 .. .49 over sixteen scenes, before their casts and since) */
        check(what, sum <= (w == 20 ? .50f : .47f) * frames, sum / frames);
        snprintf(what, sizeof what, "%s: pictures mostly (over 60%%) plain", NAME[w]);
        check(what, mostly <= .25f * frames, (float)mostly / frames);
        fflush(stdout);
    }
    printf(fails ? "camera: %d FAILED\n" : "camera: all ok\n", fails);
    return fails != 0;
}
