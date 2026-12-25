/* tests/ranges_test.c: the grid layers' ATTACK, RELEASE, LFO RATE and GATE go further (0 .. 200, the ENVELOPE and LFO
 * pages), the first 100 as they were (every factory scene and saved session sounds the same):
 *   - 0 .. 100 exactly the old curves;
 *   - at 200: ATTACK 4 s, RELEASE 8 s, LFO RATE 20 Hz, GATE 2 beats;
 *   - above 100 an even curve: from one value to the next at most 6 %;
 *   - true: a note's measured rise and fall match the times the values name;
 *   - the engine takes 0 .. 200 for these four, the ensemble's own controls (SWELL, FADE, HOLD, WANDER) stay 0 .. 100.
 * It includes core.c itself. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static void check(const char *what, int ok, float v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static float worst_step(float (*f)(int))
{
    float w = 0;
    for (int x = 100; x < 250; x++) w = maxf(w, f(x + 1) / f(x) - 1);
    return w;
}
static float worst_old(float (*f)(int), float a, float b, float c)
{
    float w = 0;
    for (int x = 0; x <= 100; x++) {
        float old = a + b * x + c * x * x;
        w = maxf(w, vf(f(x) / old - 1));
    }
    return w;
}
/* a manual note on layer 0: the seconds to 63 % of its level, and after its end to 37 % */
static void measure(int a, int r, float *rise, float *fall)
{
    morph_init(44100);
    morph_layer_set(0, ATTACK, a);
    morph_layer_set(0, RELEASE, r);
    int len = 44100 * 9;
    note(48, 0, 100, len, 1);
    Voice *w = 0;
    for (int i = 0; i < 16; i++)
        if (v[i].gate > 0) w = &v[i];
    float level = w ? w->vel : 1;
    *rise = *fall = -1;
    for (int n = 0; w && n < 44100 * 20 / 64; n++) {
        morph_block(64);
        float t = (n + 1) * 64 / 44100.f;
        if (*rise < 0 && w->env >= .632f * level) *rise = t;
        if (t > 9 && *fall < 0 && w->env <= .368f * level) *fall = t - 9;
    }
}
int main(void)
{
    char what[112];
    check("ATTACK 0 .. 100: the old curve (worst off)", worst_old(morph_attack_s, .001f, 0, .000003f) < 1e-4f,
          worst_old(morph_attack_s, .001f, 0, .000003f));
    check("RELEASE 0 .. 100: the old curve (worst off)", worst_old(morph_release_s, .006f, 0, .000005f) < 1e-4f,
          worst_old(morph_release_s, .006f, 0, .000005f));
    check("LFO RATE 0 .. 100: the old curve (worst off)", worst_old(morph_lfo_hz, .035f, .025f, 0) < 1e-4f,
          worst_old(morph_lfo_hz, .035f, .025f, 0));
    check("GATE 0 .. 100: the old curve (worst off)", worst_old(morph_gate_beats, 30 / 220.f, 1 / 220.f, 0) < 1e-4f,
          worst_old(morph_gate_beats, 30 / 220.f, 1 / 220.f, 0));
    check("ATTACK at 200: 4 s", vf(morph_attack_s(200) - 4) < .1f, morph_attack_s(200));
    check("RELEASE at 200: 8 s", vf(morph_release_s(200) - 8) < .2f, morph_release_s(200));
    check("LFO RATE at 200: 20 Hz", vf(morph_lfo_hz(200) - 20) < .5f, morph_lfo_hz(200));
    check("GATE at 200: 2 beats", vf(morph_gate_beats(200) - 2) < .05f, morph_gate_beats(200));
    check("RELEASE at 250: over a minute; ATTACK 45 s, LFO RATE 56 Hz", morph_release_s(250) > 60 && morph_attack_s(250) > 30 && morph_lfo_hz(250) > 50, morph_release_s(250));
    check("ATTACK above 100: one value to the next at most 6 %", worst_step(morph_attack_s) <= .06f,
          worst_step(morph_attack_s));
    check("RELEASE above 100: one value to the next at most 6 %", worst_step(morph_release_s) <= .06f,
          worst_step(morph_release_s));
    check("LFO RATE above 100: one value to the next at most 6 %", worst_step(morph_lfo_hz) <= .06f,
          worst_step(morph_lfo_hz));
    check("GATE above 100: one value to the next at most 6 %", worst_step(morph_gate_beats) <= .06f,
          worst_step(morph_gate_beats));
    static const int AT[4] = {60, 120, 160, 190};
    for (int i = 0; i < 4; i++) {
        float rise, fall, ta = morph_attack_s(AT[i]), tr = morph_release_s(AT[i]);
        measure(AT[i], AT[i], &rise, &fall);
        snprintf(what, sizeof what, "ATTACK %d: the note's rise, s (it names %.3f)", AT[i], ta);
        check(what, vf(rise - ta) < .1f * ta + .003f, rise);
        snprintf(what, sizeof what, "RELEASE %d: the note's fall, s (it names %.3f)", AT[i], tr);
        check(what, vf(fall - tr) < .1f * tr + .003f, fall);
    }
    morph_init(44100);
    static const int P4[4] = {ATTACK, RELEASE, LFO_RATE, GATE};
    int took = 1;
    for (int i = 0; i < 4; i++) {
        morph_layer_set(0, P4[i], 300);
        took &= lp[0][P4[i]] == 250;
    }
    check("the engine takes up to 250 for the four", took, lp[0][ATTACK]);
    morph_scene_set(9, 32 + 1 * LPARAMS + RELEASE, 180); /* (a session loading a scene: the value kept) */
    check("a scene keeps RELEASE 180 (a session's load)", morph_scene_get(9, 32 + 1 * LPARAMS + RELEASE) == 180,
          morph_scene_get(9, 32 + 1 * LPARAMS + RELEASE));
    /* the ensemble (layer 3, GEN 9) reads them as 0 .. 100: 200 sounds as 100 */
    morph_scene(0, 0);
    morph_layer_set(3, ATTACK, 100);
    morph_layer_set(3, RELEASE, 100);
    float a100 = ens_breathe(3);
    morph_layer_set(3, ATTACK, 200);
    morph_layer_set(3, RELEASE, 200);
    check("the ensemble: SWELL and FADE above 100 the same as 100", ens_breathe(3) == a100, ens_breathe(3));
    printf(fails ? "ranges: %d FAILED\n" : "ranges: all ok\n", fails);
    return fails != 0;
}
