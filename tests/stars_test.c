/* tests/stars_test.c: the stars (ensemble.inc): at a chord change now and then (the scene's share), a voice of the
 * drift soars to a high tone of the chord, an octave or more above it, holds it, and sinks back:
 *   - they come: a few a minute in a scene with many (BEATING DRONES), fewer with few (ACID LINE), none at 0;
 *   - each at least an octave over its voice, on the chord's root, third, fifth or ninth;
 *   - never the voice singing a phrase; one at a time;
 *   - its voice back in the drift after (none left soaring 4 s on), none with the transport stopped.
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
static int bad_tone, bad_voice, overlap;
static void play(int scene, int force, int seconds)
{
    morph_init(44100);
    morph_scene(scene, 0);
    star_force = force;
    star_logn = 0;
    bad_tone = bad_voice = overlap = 0;
    if (!morph_get(RUN)) morph_set(62, 0);
    int was = -1;
    for (int b = 0; b < seconds * 44100 / 256; b++) {
        morph_block(256);
        if (star.voice >= 0 && star.voice == phr.voice) bad_voice++;
        if (star.voice >= 0 && was >= 0 && star.voice != was) overlap++;
        was = star.voice;
    }
    int n = star_logn < STAR_LOGN ? star_logn : STAR_LOGN;
    for (int i = 0; i < n; i++) {
        const struct star_entry *e = &star_log[i];
        int ok = e->pitch - e->from >= 11.5f, rel = 0;
        int p = (int)(e->pitch + 1000.5f) - 1000;
        for (int t = 0; t < 9; t++)
            if (t == 0 || t == 2 || t == 4 || t == 8) rel |= ((p - 36 - e->root - degree(e->chord + t)) % 12 + 12) % 12 == 0;
        bad_tone += !(ok && rel);
    }
}
int main(void)
{
    play(13, -1, 120);
    int many = star_logn;
    check("BEATING DRONES: stars come (2 minutes)", many >= 4, many);
    check("BEATING DRONES: each an octave over its voice, a chord tone (wrong)", bad_tone == 0, bad_tone);
    check("never the phrase's voice (blocks)", bad_voice == 0, bad_voice);
    check("one at a time (a star taken over by another)", overlap == 0, overlap);
    play(9, -1, 120);
    check("ACID LINE: fewer stars than BEATING DRONES", star_logn < many, star_logn);
    play(13, 0, 120);
    check("STARS 0: none", star_logn == 0, star_logn);
    play(13, 100, 30);
    morph_set(62, 0); /* (stop) */
    for (int b = 0; b < 4 * 44100 / 256; b++) morph_block(256);
    check("stopped: the star back in the drift within 4 s", star.voice < 0, star.voice);
    int after = star_logn;
    for (int b = 0; b < 20 * 44100 / 256; b++) morph_block(256);
    check("stopped: no more stars", star_logn == after, star_logn - after);
    printf(fails ? "stars: %d FAILED\n" : "stars: all ok\n", fails);
    return fails != 0;
}
