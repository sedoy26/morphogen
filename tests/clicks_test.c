/* tests/clicks_test.c: nothing the player or the sequencer does makes the synth layers' sound jump. A soft held tone
 * (DRIFT), and while it sounds: the layer off and on, its LEVEL turned from end to end, the GATE trick, a scene change,
 * a square and a random LFO on the loudness, a new note taking its voice. The sharpest corner in the sound (its second
 * difference) against the undisturbed tone's own.
 * It includes core.c itself (CORE: another one). */
#ifndef CORE
#define CORE "../app/core.c"
#endif
#include CORE
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
void *memset(void *, int, unsigned long);
static int fails;
static void check(const char *what, int ok, float x)
{
    printf("%-66s %10.4g  %s\n", what, x, ok ? "ok" : "FAIL");
    fails += !ok;
}
static float l1, l2;
static float corner(int blocks) /* the largest second difference over so many blocks */
{
    float most = 0;
    for (int b = 0; b < blocks; b++) {
        morph_block(256);
        const float *a = morph_audio();
        for (int i = 0; i < 256; i++) {
            float d = absf(a[2 * i] - 2 * l1 + l2);
            l2 = l1, l1 = a[2 * i];
            most = maxf(most, d);
        }
    }
    return most;
}
static float tone(void) /* one held note on layer C alone, dry; its own corners once it stands */
{
    morph_init(44100);
    morph_scene(0, 0);
    morph_set(MASK, 4);
    static const int P[][2] = {{MACHINE, 3}, {GEN, 5}, {MODE, 2}, {LEVEL, 100}, {ATTACK, 60}, {RELEASE, 90}, {INDEX, 0},
                               {DELAY, 0}, {REVERB, 0}, {LFO_DEPTH, 0}, {DETUNE, 0}, {PAN, 50}};
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) morph_layer_set(2, P[i][0], P[i][1]);
    cfg[COLOR] = 0;
    fxp[HALL_MIX] = 0;
    l1 = l2 = 0;
    note(50, 2, 120, 1 << 28, 0);
    corner(300);
    return corner(100);
}
/* each layer engine, a note struck and let go: the block rendered whole, or in odd pieces (the voices are worked out
 * in runs of up to 16 samples: where they are cut must not be heard) */
static void struck(int machine, const int *cut, int ncut, float *o, int n)
{
    tone();
    memset(v, 0, sizeof v);
    phase = 0;
    declick = 0, offL = offR = 0;
    morph_layer_set(2, MACHINE, machine);
    morph_layer_set(2, LFO_DEPTH, 40);
    note(57, 2, 110, 3001, 0);
    for (int at = 0, c = 0; at < n;) {
        int m = cut[c++ % ncut];
        if (m > n - at) m = n - at;
        morph_block(m);
        for (int i = 0; i < m; i++) o[at + i] = vbuf[vcur][0][i];
        at += m;
    }
}
static void runs_test(void)
{
    enum { N = 11025 };
    static float a[N], b[N];
    static const int whole[1] = {256}, odd[5] = {37, 5, 16, 91, 1};
    for (int m = 0; m < 8; m++) {
        struck(m, whole, 1, a, N);
        struck(m, odd, 5, b, N);
        float d = 0, e = 0;
        for (int i = 0; i < N; i++) d += (a[i] - b[i]) * (a[i] - b[i]), e += a[i] * a[i];
        char what[96];
        snprintf(what, sizeof what, "engine %d: the same note however the block is cut (difference's share)", m);
        check(what, e > 0 && d < 1e-4f * e, d / (e + 1e-20f));
    }
}
int main(void)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    float own = tone();
    printf("the tone's own corners: %.5f\n", own);
    corner(3);
    morph_set(MASK, 0);
    float x = corner(20);
    morph_set(MASK, 4);
    x = maxf(x, corner(20));
    check("a layer switched off and on (corners against the tone's)", x < 3 * own, x / own);

    tone();
    morph_layer_set(2, LEVEL, 0);
    x = corner(10);
    morph_layer_set(2, LEVEL, 100);
    x = maxf(x, corner(10));
    check("LEVEL turned from end to end", x < 3 * own, x / own);

    tone();
    morph_fx(7, 1);
    cfg[RUN] = 0;
    x = corner(100);
    check("the GATE trick on a held note", x < 6 * own, x / own);

    for (int shape = 1; shape < 4; shape++) {
        tone();
        morph_layer_set(2, LFO_TARGET, 2);
        morph_layer_set(2, LFO_SHAPE, shape);
        morph_layer_set(2, LFO_RATE, 90);
        morph_layer_set(2, LFO_DEPTH, 100);
        x = corner(400);
        check(shape == 1 ? "a square LFO on the loudness" : shape == 2 ? "a triangle LFO" : "a random LFO", x < 4 * own, x / own);
    }
    tone();
    morph_scene_set(5, 32 + 4 * LPARAMS + 128 + FX_WLEVEL, 0); /* (its texture's own noise is no click) */
    morph_scene(5, 0);
    x = corner(20);
    check("a scene change under a sounding note", x < 4 * own, x / own);

    tone();
    voice_cap = 1;
    note(50, 2, 120, 1 << 28, 0);
    x = corner(20);
    check("a new note taking a sounding voice", x < 4 * own, x / own);
    runs_test();
    printf(fails ? "clicks: %d FAILED\n" : "clicks: all ok\n", fails);
    return fails != 0;
}
