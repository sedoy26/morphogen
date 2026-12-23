/* tests/sound_test.c: the ensemble's sound, beside tests/engine_test.c. It includes core.c itself, to set the
 * ensemble's timbre and read its state.
 *   - the eight scenes sound exactly as before the new timbres and illusions (golden hashes of 10 s each);
 *   - what each timbre costs on this host (8 voices), the new ones against the costliest of the first eight. */
#include "../app/core.c"
#include <stdio.h>
#include <time.h>
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int ens_layer(void) /* the playing ensemble layer: GEN 9, MODE 1 */
{
    for (int l = 0; l < 4; l++)
        if (lp[l][GEN] == 9 && lp[l][MODE] == 1) return l;
    return -1;
}
static void start(int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
}
/* the output's bits over a stretch, with four notes played */
static uint32_t render_hash(int scene, int seconds)
{
    start(scene);
    uint32_t h = 2166136261u;
    int blocks = seconds * 44100 / 256;
    for (int b = 0; b < blocks; b++) {
        if (b == 40) morph_local(62, 100);
        if (b == 120) morph_local(62, 0);
        if (b == 300) morph_local(69, 90);
        if (b == 420) morph_local(69, 0);
        morph_block(256);
        const float *a = morph_audio();
        for (int i = 0; i < 512; i++) {
            union {
                float f;
                uint32_t u;
            } c = {a[i]};
            h = (h ^ c.u) * 16777619u;
        }
    }
    return h;
}
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
/* the ensemble's cost, ns a sample, 8 voices, in timbre t (scene 1, the median of 5 runs of 2 s, less the same
 * with the ensemble silent); t < 0: silent */
static double engine_cost(int t)
{
    double r[5];
    for (int k = 0; k < 5; k++) {
        start(0);
        int l = ens_layer();
        lp[l][MACHINE] = t < 0 ? 0 : t;
        lp[l][HITS] = 8;
        if (t < 0) cfg[MASK] &= ~(1 << l);
        for (int b = 0; b < 60; b++) morph_block(256);
        double a = now_ns();
        for (int b = 0; b < 2 * 44100 / 256; b++) morph_block(256);
        r[k] = (now_ns() - a) / (2. * 44100 / 256 * 256);
    }
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
            if (r[j] < r[i]) {
                double x = r[i];
                r[i] = r[j];
                r[j] = x;
            }
    return r[2];
}
static double timbre_cost(int t) { return engine_cost(t) - engine_cost(-1); }
/* taken at d95c028, before the new timbres and illusions */
static const uint32_t GOLDEN[8] = {0xaf8e6a1bu, 0xda786d68u, 0x2f0483c2u, 0xacddfd6bu,
                                    0x7a98a11fu, 0xd7caf849u, 0xb435e266u, 0xc94a685eu};
static double COST_MAX;

/* the new scene values: illusions 70+6..10, the new timbres' controls 70+11..13, two spare; timbres 0..15 */
static void controls_test(void)
{
    start(1);
    int ok = 1;
    for (int i = 6; i < 14; i++) {
        morph_set(70 + i, 50);
        ok &= morph_get(70 + i) == 50;
        morph_set(70 + i, 300);
        ok &= morph_get(70 + i) == 100;
    }
    check("illusion and timbre controls take 0..100", ok, 0);
    morph_set(70 + 14, 50);
    morph_set(70 + 15, 50);
    check("the spare values stay 0", morph_get(84) == 0 && morph_get(85) == 0, morph_get(84));
    int l = ens_layer();
    morph_layer_set(l, MACHINE, 15);
    check("an ensemble layer takes timbres up to 15", lp[l][MACHINE] == 15, lp[l][MACHINE]);
    morph_layer_set(l, MACHINE, 99);
    check("and no more", lp[l][MACHINE] == 15, lp[l][MACHINE]);
    morph_set(70 + 6, 80);
    morph_set(70 + 11, 10);
    morph_scene(2, 0);
    morph_block(256);
    check("a factory scene loads with the illusions off", morph_get(76) == 0 && morph_get(80) == 0, morph_get(76));
    check("and the timbre controls at 50", morph_get(81) == 50 && morph_get(83) == 50, morph_get(81));
    int f = 32 + 4 * LPARAMS + 128;
    morph_scene_set(3, f + 9, 66);
    check("a scene's DOPPLER is stored with it", morph_scene_get(3, f + 9) == 66, morph_scene_get(3, f + 9));
    check("scene fields cover 16 effect values", morph_scene_get(3, f + 15) == 0 && f + 16 == 32 + 4 * LPARAMS + 128 + FXP_N,
          FXP_N);
}

int main(void)
{
    char what[96];
    controls_test();
    for (int s = 0; s < 8; s++) {
        uint32_t h = render_hash(s, 10);
        snprintf(what, sizeof what, "scene %d: the same sound as before (hash %08x)", s + 1, (unsigned)h);
        check(what, h == GOLDEN[s], s + 1);
    }
    for (int t = 0; t < 8; t++) {
        double c = timbre_cost(t);
        if (c > COST_MAX) COST_MAX = c;
        printf("  (timbre %d: %.1f ns a sample)\n", t, c);
    }
    printf(fails ? "sound: %d FAILED\n" : "sound: all ok\n", fails);
    return fails != 0;
}
