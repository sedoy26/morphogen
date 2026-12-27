/* tests/director_test.c: the big controls, the director and the lines (director.inc, ensemble.inc):
 *   - in the middle and OFF they change nothing (the same samples as with DEPTH 0);
 *   - DENSITY, TENSION, MEMORY each do what they say, measured;
 *   - the director goes round its states in AUTO, stays in HOLD, goes where STATE is turned, leaves the player's
 *     settings alone and gives way to a COHERENCE set by hand;
 *   - LANES lengthen a pattern's period, SILENCE leaves notes out, SECOND sings (its notes with the melody's), VARY
 *     uses all four ways, every phrase still ending on a chord tone.
 * It includes core.c itself. */
#define PUL_LOG 1
#include "../app/core.c"
int printf(const char *, ...);
static int fails;
static void check(const char *what, int ok, float x)
{
    printf("%-70s %10.4g  %s\n", what, x, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void plain(int scene) /* a scene with every new control in the middle or off, playing */
{
    morph_init(44100);
    morph_scene(scene, 0);
    for (int i = FX_DENS; i <= FX_VARY; i++) fxp[i] = i <= FX_TENS || i == FX_DPACE || i == FX_DDEPTH ? 50 : 0;
    for (int l = 0; l < 4; l++) stat_notes[l] = 0;
    morph_set(62, 0);
}
static uint32_t hash;
static float strayed, met; /* the voices' mean distance from their chord tones, their mean coherence */
static int run(int seconds) /* the notes the layers struck */
{
    int n = 0, k = 0;
    strayed = met = 0;
    for (int b = 0; b < seconds * 44100 / 256; b++) {
        morph_block(256);
        const float *a = morph_audio();
        for (int i = 0; i < 512; i++) hash = hash * 31u + (uint32_t)(int)(a[i] * 32767);
        for (int l = 0; l < 4; l++) n += stat_notes[l], stat_notes[l] = 0;
        for (int j = 0; j < 4; j++) strayed += absf(cv[j].pitch - cv[j].target);
        met += cv_cohere, k++;
    }
    strayed /= 4 * k, met /= k;
    return n;
}
int main(void)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    plain(12);
    hash = 0, run(10);
    uint32_t h0 = hash;
    plain(12);
    fxp[FX_DIR] = DIR_AUTO, fxp[FX_DDEPTH] = 0;
    hash = 0, run(10);
    check("DIRECTOR with DEPTH 0: the same samples as OFF", hash == h0, 0);

    int n[3];
    for (int k = 0; k < 3; k++) plain(12), fxp[FX_DENS] = (uint8_t)(k * 50), n[k] = run(30);
    check("DENSITY 0: fewer notes (against 50)", n[0] < .6f * n[1] && n[0] > 0, (float)n[0] / n[1]);
    check("DENSITY 100: more", n[2] > 1.3f * n[1], (float)n[2] / n[1]);
    float st[3], me[3];
    for (int k = 0; k < 3; k++) plain(0), fxp[FX_TENS] = k * 50, run(60), st[k] = strayed, me[k] = met;
    check("TENSION 100: the voices further apart (against 50)", st[2] > 1.2f * st[1], st[2] / st[1]);
    check("TENSION 0: closer", st[0] < .8f * st[1], st[0] / st[1]);
    check("TENSION 100: they meet less", me[2] < me[1], me[2] / me[1]);
    int home[3] = {0};
    for (int k = 0; k < 3; k++) {
        plain(0);
        composition = COMP_WALK;
        fxp[FX_TENS] = k * 50;
        macro_now();
        for (int b = 0; b < 256; b++) harmony_bar(b * 16), home[k] += cfg[CHORD] == 0;
    }
    check("TENSION: the walk less at home, high against low (bars)", home[2] < home[0], (float)home[2] / home[0]);
    int ch[2];
    for (int k = 0; k < 2; k++) {
        plain(1);
        fxp[FX_HOFTEN] = 100, phr_force = 1, cfg[EVO] = 50;
        fxp[FX_MEM] = k * 100;
        run(5);
        int8_t was[6];
        for (int i = 0; i < 6; i++) was[i] = mot.step[i];
        ch[k] = 0;
        for (int m = 0; m < 48; m++) {
            run(5);
            int d = 0;
            for (int i = 0; i < 6; i++) d |= was[i] != mot.step[i], was[i] = mot.step[i];
            ch[k] += d;
        }
    }
    phr_force = -9;
    check("MEMORY 100: the theme kept for four minutes (changes)", ch[1] == 0, ch[1]);
    check("MEMORY 0: it changes", ch[0] >= 2, ch[0]);

    plain(0);
    fxp[FX_DIR] = DIR_AUTO, fxp[FX_DPACE] = 100, fxp[FX_DDEPTH] = 100;
    int keep[4] = {fxp[FX_DENS], fxp[FX_TENS], cfg[EVO], fxp[FX_HOFTEN]}, seen = 0;
    float lo = 1, hi = 0;
    for (int s = 0; s < 120; s++) {
        run(1);
        seen |= 1 << fxp[FX_DSTATE];
        lo = minf(lo, met), hi = maxf(hi, met);
    }
    int states = 0;
    for (int i = 0; i < 8; i++) states += seen >> i & 1;
    check("AUTO: the states it went through in two minutes (of 8)", states >= 7, states);
    check("AUTO: the voices from apart to together", lo < .1f && hi > .9f, hi - lo);
    check("... the player's settings as they were", keep[0] == fxp[FX_DENS] && keep[1] == fxp[FX_TENS] && keep[2] == cfg[EVO] &&
          keep[3] == fxp[FX_HOFTEN], 0);
    fxp[FX_DIR] = DIR_HOLD, fxp[FX_DSTATE] = DS_RESOLVE;
    run(40);
    check("HOLD: it stays", fxp[FX_DSTATE] == DS_RESOLVE, fxp[FX_DSTATE]);
    run(16);
    check("RESOLVE held: together", met > .8f, met);
    morph_set(70 + FX_DSTATE, DS_FRACTURE);
    run(8), run(16);
    check("STATE turned to FRACTURE: apart", met < .3f, met);
    morph_set(50, 100); /* (COHERENCE by hand) */
    run(3), run(10);
    check("COHERENCE set by hand comes first", met > .95f, met);

    /* LANES: how many steps until a layer's notes come round again */
    int period[2];
    for (int k = 0; k < 2; k++) {
        plain(8);
        composition = 0, cfg[MASK] = 4, cfg[FREEZE] = 1, cfg[EVO] = 0;
        lp[2][GEN] = 1, lp[2][LENGTH] = 16, lp[2][HITS] = 16, lp[2][PROB] = 100, lp[2][MACHINE] = 2, lp[2][RANGE] = 2;
        fxp[FX_LANES] = k * 100;
        static int seqn[2048];
        for (int s = 0; s < 2048; s++) lastnote[2] = 0, advance(), seqn[s] = lastnote[2];
        int p = 1;
        for (; p < 1024; p++) {
            int same = 1;
            for (int s = 0; s + p < 2048 && same; s++) same = seqn[s] == seqn[s + p];
            if (same) break;
        }
        period[k] = p;
    }
    check("LANES 0: a pattern comes round with its phrase, 8 bars (steps)", period[0] <= 128, period[0]);
    check("LANES 100: in many more", period[1] >= 1000, period[1]);
    for (int k = 0; k < 2; k++) plain(12), fxp[FX_SIL] = k * 80, n[k] = run(60);
    check("SILENCE 80: parts rest (notes against none)", n[1] < .8f * n[0] && n[1] > .2f * n[0], (float)n[1] / n[0]);

    plain(0);
    fxp[FX_HOFTEN] = 100, fxp[FX_SECOND] = 100, fxp[FX_VARY] = 100, phr_force = 1;
    phr_logn = 0;
    int both = 0, sung = 0, clash = 0;
    for (int b = 0; b < 300 * 44100 / 256; b++) {
        morph_block(256);
        if (phr.voice >= 0) sung++, both += sec.voice >= 0 && sec.on;
        clash |= sec.voice >= 0 && (sec.voice == phr.voice || sec.voice == star.voice);
    }
    int ends = 0, m = phr_logn < PHR_LOGN ? phr_logn : PHR_LOGN;
    for (int i = 0; i < m; i++) {
        int last = (int)(phr_log[i].notes[phr_log[i].n - 1] + 1000.5f) - 1000, ok = 0;
        for (int t = 0; t < 5; t += 2) ok |= ((last - phr_log[i].root - degree(phr_log[i].chord + t)) % 12 + 12) % 12 == 0;
        ends += ok;
    }
    check("SECOND: a second voice while a phrase sings (share of the time)", both > .3f * sung, (float)both / sung);
    check("... never the melody's own voice, nor a star's", !clash, clash);
    check("VARY: each of the four ways used (the least)", vary_log[0] && vary_log[1] && vary_log[2] && vary_log[3],
          minf(minf(vary_log[0], vary_log[1]), minf(vary_log[2], vary_log[3])));
    check("... the phrases still end on a chord tone (share)", m > 10 && ends >= .85f * m, (float)ends / m);
    printf(fails ? "director: %d FAILED\n" : "director: all ok\n", fails);
    return fails != 0;
}
