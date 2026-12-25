/* tests/genres_test.c: the twenty-four scenes. The first eight as they were; the sixteen genres after them (9 DUB
 * TECHNO .. 24 FELT PIANO), each:
 *   - named, selectable (the engine, MIDI command notes 86 .. 101, Program Change 0 .. 23);
 *   - playing its own layers (the grid parts its genre needs on, the others silent);
 *   - as loud as the first eight (their median, within half to twice), never clipping;
 *   - itself: the busiest and the calmest far apart in notes a bar.
 * It includes core.c itself. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
int strcmp(const char *, const char *);
static int fails;
static void check(const char *what, int ok, float v)
{
    printf("%-66s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static const char *const GENRES[16] = {"DUB TECHNO", "ACID LINE",    "MINIMAL PULSE", "DARK AMBIENT",
                                      "IDM GLITCH", "BEATING DRONES", "LO-FI KEYS",  "ARP RUSH",
                                      "CINE TENSION", "ALIEN SIGNAL", "TINTINNABULI", "BERLIN SCHOOL",
                                      "GAMELAN",    "PSYDUB",       "DRONE METAL", "FELT PIANO"};
static void start(int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    if (!morph_get(RUN)) morph_set(62, 0);
}
/* 20 s: the loudness (RMS), the peak, the notes each layer struck, the notes a second all told */
static void listen(int scene, float *rms, float *peak, int notes[4])
{
    start(scene);
    double s = 0;
    long n = 0;
    *peak = 0;
    int counted[4] = {0};
    for (int b = 0; b < 20 * 44100 / 256; b++) {
        morph_block(256);
        const float *a = morph_audio();
        if (b < 4 * 44100 / 256) continue; /* (the first 4 s: the scene settling) */
        for (int i = 0; i < 512; i++) {
            s += a[i] * a[i], n++;
            *peak = maxf(*peak, vf(a[i]));
        }
        for (int l = 0; l < 4; l++) counted[l] += stat_notes[l], stat_notes[l] = 0;
    }
    *rms = (float)__builtin_sqrt(s / n);
    for (int l = 0; l < 4; l++) notes[l] = counted[l];
}
int main(void)
{
    char what[112];
    for (int s = 8; s < 24; s++) {
        snprintf(what, sizeof what, "scene %d is %s", s + 1, GENRES[s - 8]);
        check(what, !strcmp(morph_preset_name(s), GENRES[s - 8]), s + 1);
    }
    check("scene 1 is still DEEP CURRENT", !strcmp(morph_preset_name(0), "DEEP CURRENT"), 1);
    start(0);
    morph_set(RUN, 0); /* (stopped: at once; playing, the scene waits for the bar) */
    morph_scene(13, 0);
    check("the engine selects scene 14", morph_get(SCENE) == 13, morph_get(SCENE));
    start(0);
    morph_set(CMD, 1);
    morph_set(RUN, 0);
    morph_midi(0x90 | morph_get(CHAN), 86 + 5, 100);
    check("command note 91: scene 14", morph_get(SCENE) == 13, morph_get(SCENE));
    morph_midi(0x90 | morph_get(CHAN), 65 + 2, 100);
    check("command note 67: scene 3, as before", morph_get(SCENE) == 2, morph_get(SCENE));
    start(0);
    morph_set(RUN, 0);
    morph_midi(0xC0 | morph_get(CHAN), 23, 0);
    check("Program Change 23: scene 24", morph_get(SCENE) == 23, morph_get(SCENE));
    morph_set(CMD, 1);
    morph_midi(0x90 | morph_get(CHAN), 94, 100);
    check("command note 94: scene 17", morph_get(SCENE) == 16, morph_get(SCENE));
    morph_midi(0x90 | morph_get(CHAN), 107, 100);
    check("command note 107: the director's FRACTURE", morph_get(70 + FX_DSTATE) == 5, morph_get(70 + FX_DSTATE));
    morph_midi(0xC0 | morph_get(CHAN), 15, 0);
    check("Program Change 15: scene 16", morph_get(SCENE) == 15, morph_get(SCENE));
    morph_midi(0xC0 | morph_get(CHAN), 4, 0);
    check("Program Change 4: scene 5", morph_get(SCENE) == 4, morph_get(SCENE));

    float rms[24], peak[24], old[8];
    int notes[24][4];
    for (int s = 0; s < 24; s++) listen(s, &rms[s], &peak[s], notes[s]);
    for (int i = 0; i < 8; i++) old[i] = rms[i];
    for (int i = 0; i < 8; i++)
        for (int j = i + 1; j < 8; j++)
            if (old[j] < old[i]) {
                float t = old[i];
                old[i] = old[j], old[j] = t;
            }
    float med = .5f * (old[3] + old[4]);
    printf("the first eight's loudness, median RMS %.4f\n", med);
    float most = 0, least = 1e9f;
    for (int s = 8; s < 24; s++) {
        const char *g = GENRES[s - 8];
        snprintf(what, sizeof what, "%s: loudness against the first eight's (RMS ratio)", g);
        check(what, rms[s] > .5f * med && rms[s] < 2 * med, rms[s] / med);
        snprintf(what, sizeof what, "%s: no clipping (peak)", g);
        check(what, peak[s] < .98f, peak[s]);
        int mask = morph_scene_get(s, MASK), bad = 0, grid = 0;
        for (int l = 0; l < 4; l++) {
            int on = mask >> l & 1, gen9 = morph_scene_get(s, 32 + l * LPARAMS + GEN) == 9;
            if (!gen9) grid += on;
            if (on && !gen9 && notes[s][l] == 0) bad++;      /* (a grid layer on: it plays) */
            if (!on && !gen9 && notes[s][l] > 0) bad++;      /* (off: silent) */
        }
        snprintf(what, sizeof what, "%s: its layers play, the others silent (layers wrong)", g);
        check(what, bad == 0, bad);
        snprintf(what, sizeof what, "%s: grid parts on (how many)", g);
        check(what, s == 13 ? grid == 0 : grid >= 1, grid);
        float nps = 0;
        for (int l = 0; l < 4; l++) nps += notes[s][l];
        nps /= 16;
        most = maxf(most, nps);
        least = minf(least, nps);
        printf("  %-16s RMS %.4f  peak %.3f  notes/s %.1f  mask %d  (notes A %d B %d C %d D %d)\n", g, rms[s], peak[s],
               nps, mask, notes[s][0], notes[s][1], notes[s][2], notes[s][3]);
    }
    check("the genres differ: the busiest against the calmest (notes a second, ratio)", most > 4 * maxf(least, .25f),
          most / maxf(least, .25f));
    printf(fails ? "genres: %d FAILED\n" : "genres: all ok\n", fails);
    return fails != 0;
}
