/* tests/melody_test.c: the ensemble's phrases as melody (ensemble.inc), a motif developed through the form:
 *   - a scene's motif: its phrases share a contour (the motif's steps, or the same turned over), most of them (the
 *     random walk before it: one in eight or so);
 *   - each phrase ends on a tone of its chord (root, third, fifth);
 *   - rhythm: long and short notes within a phrase (not all the same length);
 *   - the motif changes over time with EVOLVE (a new one after a while at 100), stays at 0;
 *   - development: some phrases climb (the question), some fall (the answer).
 * It includes core.c itself. */
#define PUL_LOG 1
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static void check(const char *what, int ok, float v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void play(int scene, int evo, int seconds)
{
    morph_init(44100);
    morph_scene(scene, 0);
    morph_set(70 + FX_HOFTEN, 100);
    morph_set(70 + FX_HLEN, 75);
    morph_set(70 + FX_HRANGE, 100);
    morph_set(70 + FX_HANSWER, 0);
    morph_set(70 + FX_VARY, 0); /* (the motif as it is; told other ways: director_test.c) */
    morph_set(EVO, evo);
    phr_force = 1;
    phr_logn = 0;
    if (!morph_get(RUN)) morph_set(62, 0);
    for (int b = 0; b < seconds * 44100 / 256; b++) morph_block(256);
}
static int n_ph(void) { return phr_logn < PHR_LOGN ? phr_logn : PHR_LOGN; }
static int sg(float x) { return x > .5f ? 1 : x < -.5f ? -1 : 0; }
/* the contour: the signs of its steps */
static int contour(const struct phr_entry *e, int *c)
{
    for (int i = 1; i < e->n; i++) c[i - 1] = sg(e->notes[i] - e->notes[i - 1]);
    return e->n - 1;
}
int main(void)
{
    static const int SC[3] = {0, 3, 13};
    for (int si = 0; si < 3; si++) {
        play(SC[si], 20, 180);
        int n = n_ph(), same = 0, pairs = 0, ends = 0, varied = 0, up = 0, down = 0;
        for (int i = 0; i < n; i++) {
            const struct phr_entry *e = &phr_log[i];
            int last = (int)(e->notes[e->n - 1] + 1000.5f) - 1000, ok = 0;
            for (int t = 0; t < 5; t += 2) /* the chord's root, third, fifth */
                ok |= ((last - e->root - degree(e->chord + t)) % 12 + 12) % 12 == 0;
            ends += ok;
            int lv = 0;
            for (int k = 1; k < e->n; k++) lv |= e->lens[k] != e->lens[0];
            varied += lv;
            float rise = e->notes[e->n - 1] - e->notes[0];
            up += rise > 1.5f, down += rise < -1.5f;
            if (i == 0) continue;
            int a[6], b[6], m = contour(e, a);
            if (contour(&phr_log[i - 1], b) != m) continue;
            pairs++;
            int eq = 1, inv = 1;
            for (int k = 0; k < m; k++) eq &= a[k] == b[k], inv &= a[k] == -b[k];
            same += eq || inv;
        }
        char what[100];
        printf("scene %d: %d phrases, %d same-length pairs\n", SC[si] + 1, n, pairs);
        snprintf(what, sizeof what, "scene %d: phrases sharing the motif's contour (share of pairs)", SC[si] + 1);
        check(what, n >= 8 && pairs >= 6 && same >= .5f * pairs, pairs ? (float)same / pairs : 0);
        snprintf(what, sizeof what, "scene %d: phrases ending on a chord tone (share)", SC[si] + 1);
        check(what, n > 0 && ends >= .85f * n, n ? (float)ends / n : 0);
        snprintf(what, sizeof what, "scene %d: phrases with long and short notes (share)", SC[si] + 1);
        check(what, n > 0 && varied >= .5f * n, n ? (float)varied / n : 0);
        snprintf(what, sizeof what, "scene %d: questions climb and answers fall (the fewer of the two)", SC[si] + 1);
        check(what, up >= 2 && down >= 2, up < down ? up : down);
    }
    /* the grid's MOTIF generator (GEN 10): the same motif, a note a hit, the strong beats on chord tones */
    play(1, 0, 4);
    int rel_ok = 1, cum = 0, strong_ok = 1;
    for (int i = 0; i < 6; i++) {
        int d0 = mot_degree(i, 0, 0), d1 = mot_degree(i + 1, 0, 0);
        (void)cum;
        int want = mot.step[i] > 0 ? 1 : -1, got = d1 - d0;
        rel_ok &= got == 0 ? 0 : (got > 0) == (want > 0) || d1 - d0 >= 4 || d0 - d1 >= 4; /* (or wrapped by 7) */
        int sd = mot_degree(i, 0, 1), cnt = cfg[SCALE] == 5 ? 5 : 7, m = (sd % cnt + cnt) % cnt;
        strong_ok &= m == 0 || m == 2 || m == 4;
    }
    check("MOTIF: a hit to the next, the motif's steps", rel_ok, rel_ok);
    check("MOTIF: a strong beat on a chord tone", strong_ok, strong_ok);
    static const int LEADS[3] = {11, 14, 15}; /* DARK AMBIENT, LO-FI KEYS, ARP RUSH */
    for (int i = 0; i < 3; i++) {
        morph_init(44100);
        morph_scene(LEADS[i], 0);
        int on = morph_scene_get(LEADS[i], 32 + LPARAMS + GEN) == 10 && (morph_scene_get(LEADS[i], MASK) & 2);
        morph_set(62, 0);
        int notes = 0;
        for (int b = 0; b < 30 * 44100 / 256; b++) morph_block(256), notes += stat_notes[1], stat_notes[1] = 0;
        char what[100];
        snprintf(what, sizeof what, "%s: a MOTIF lead on layer B, playing (notes in 30 s)", morph_preset_name(LEADS[i]));
        check(what, on && notes >= 8, notes);
    }
    /* EVOLVE: the motif itself */
    int changed[2];
    for (int k = 0; k < 2; k++) {
        play(1, k ? 100 : 0, 10);
        int8_t first[6];
        for (int i = 0; i < 6; i++) first[i] = mot.step[i];
        int ch = 0;
        for (int b = 0; b < 240 * 44100 / 256; b++) {
            morph_block(256);
            for (int i = 0; i < 6; i++) ch |= mot.step[i] != first[i];
        }
        changed[k] = ch;
    }
    check("EVOLVE 0: the motif kept for 4 minutes", !changed[0], changed[0]);
    check("EVOLVE 100: the motif changes within 4 minutes", changed[1], changed[1]);
    printf(fails ? "melody: %d FAILED\n" : "melody: all ok\n", fails);
    return fails != 0;
}
