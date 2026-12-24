/* tests/harmony_test.c: the progressions (harmony.inc), the new forms:
 *   - COSMIC: the 16-bar form, and every 16 bars the key lifts a major third (home, +4, +8, home again: round the
 *     three keys a major third apart), the chords within each block the form's own;
 *   - PEDAL: hypnotic, two chords nearly all of the time (i at least 10 bars of 16, i and iv at least 14);
 *   - DARK: the flat second (degree 1 of phrygian) at least 4 bars of 16, the tonic at least 6;
 *   - the genres take them (DUB TECHNO, MINIMAL PULSE: PEDAL; DARK AMBIENT: DARK; BEATING DRONES, ARP RUSH, SLOW ASCENT,
 *     CONVERGENCE: COSMIC), the others as they were;
 *   - the key set by hand (ROOT) becomes COSMIC's home.
 * It includes core.c itself. */
#include "../app/core.c"
int printf(const char *, ...);
static int fails;
static void check(const char *what, int ok, float v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int chords[64], roots[64];
static void run(int scene, int form, int bars)
{
    morph_init(44100);
    morph_scene(scene, 0);
    morph_set(32, form);
    harmony_reset();
    for (int b = 0; b < bars; b++) {
        harmony_bar(b * 16);
        if (root_pending >= 0) cfg[ROOT] = root_pending, root_pending = -1;
        chords[b] = cfg[CHORD], roots[b] = cfg[ROOT];
    }
}
int main(void)
{
    run(8, COMP_COSMIC, 64);
    int home = roots[0], ok = 1;
    for (int b = 0; b < 64; b++) {
        static const int OFF[4] = {0, 4, 8, 0};
        ok &= roots[b] == (home + OFF[(b / 16) % 4]) % 12;
    }
    check("COSMIC: the key home, +4, +8, home, a block of 16 bars each", ok, roots[20] - home);
    ok = 1;
    for (int b = 0; b < 64; b++) ok &= chords[b] == harmony_forms[COMP_COSMIC - 1][b % 16];
    check("COSMIC: each block's chords the form's", ok, chords[1]);
    int distinct = 0, seen[7] = {0};
    for (int b = 0; b < 16; b++) distinct += !seen[chords[b]]++;
    check("COSMIC: at least 4 chords a block", distinct >= 4, distinct);

    run(8, COMP_PEDAL, 16);
    int i0 = 0, i04 = 0;
    for (int b = 0; b < 16; b++) i0 += chords[b] == 0, i04 += chords[b] == 0 || chords[b] == 3;
    check("PEDAL: i at least 10 bars of 16", i0 >= 10, i0);
    check("PEDAL: i and iv at least 14", i04 >= 14, i04);

    run(11, COMP_DARK, 16);
    int f2 = 0, t = 0;
    for (int b = 0; b < 16; b++) f2 += chords[b] == 1, t += chords[b] == 0;
    check("DARK: the flat second at least 4 bars of 16", f2 >= 4, f2);
    check("DARK: the tonic at least 6", t >= 6, t);

    static const struct {
        int scene, form;
        const char *what;
    } G[] = {{8, COMP_PEDAL, "DUB TECHNO: PEDAL"},       {10, COMP_PEDAL, "MINIMAL PULSE: PEDAL"},
             {11, COMP_DARK, "DARK AMBIENT: DARK"},      {13, COMP_COSMIC, "BEATING DRONES: COSMIC"},
             {15, COMP_COSMIC, "ARP RUSH: COSMIC"},      {3, COMP_COSMIC, "SLOW ASCENT: COSMIC"},
             {7, COMP_COSMIC, "CONVERGENCE: COSMIC"},    {0, COMP_DEEP, "DEEP CURRENT: DEEP, as it was"},
             {9, COMP_WALK, "ACID LINE: WALK, as it was"}, {12, COMP_CINEMATIC, "IDM GLITCH: CINEMATIC, as it was"}};
    for (unsigned i = 0; i < sizeof G / sizeof *G; i++) {
        morph_init(44100);
        morph_scene(G[i].scene, 0);
        check(G[i].what, composition == G[i].form, composition);
    }
    /* ROOT by hand: the new home */
    run(8, COMP_COSMIC, 20); /* (bar 19: lifted) */
    morph_set(ROOT, 7);
    for (int b = 20; b < 33; b++) {
        harmony_bar(b * 16);
        if (root_pending >= 0) cfg[ROOT] = root_pending, root_pending = -1;
    }
    check("COSMIC: ROOT set by hand is home (bar 32: home +8)", cfg[ROOT] == (7 + 8) % 12, cfg[ROOT]);
    printf(fails ? "harmony: %d FAILED\n" : "harmony: all ok\n", fails);
    return fails != 0;
}
