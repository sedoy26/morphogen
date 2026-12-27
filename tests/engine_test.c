/* MORPHOGEN engine tests (host): every factory scene played and judged, transport and sync, the load governor's
 * voice cap, determinism, MIDI, scene data round trip, and a fuzz of every control. Built with ASan and UBSan by
 * tests/run.sh. Writes tests/out/scene-N.wav (16-bit stereo, 44.1 kHz) for listening. */
#include "../app/core.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int failures;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

enum { RATE = 44100 };
/* ids (core.c) */
enum { ACT, EVO, COLOR, SPACE, BPM, ROOT, EXT, RUN, MASK, SEED, FOCUS, VOL, FREEZE, SCENE, CHAN, CMD, STEP };
enum { G_CHORD = 25, G_COMP = 32, G_STATS = 51, G_CHANGES = 59, G_CAP = 60, G_ACTIVE = 61, G_TOGGLE = 62 };

typedef struct {
    double sum2, peak, dc;
    long n;
    int bad;
    uint32_t hash;
} Meter;

static FILE *wav;
static long wav_frames;
static void wav_open(const char *path)
{
    wav = fopen(path, "wb");
    wav_frames = 0;
    if (wav) fwrite("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x02\0\x44\xac\0\0\x10\xb1\x02\0\x04\0\x10\0data\0\0\0\0", 1, 44,
                    wav);
}
static void put32(uint32_t v, long at)
{
    unsigned char b[4] = {v, v >> 8, v >> 16, v >> 24};
    fseek(wav, at, SEEK_SET);
    fwrite(b, 1, 4, wav);
}
static void wav_close(void)
{
    if (!wav) return;
    put32((uint32_t)(36 + wav_frames * 4), 4);
    put32((uint32_t)(wav_frames * 4), 40);
    fclose(wav);
    wav = 0;
}

static void run(int frames, Meter *m)
{
    while (frames > 0) {
        int n = frames > 256 ? 256 : frames;
        morph_block(n);
        const float *a = morph_audio();
        for (int i = 0; i < 2 * n; i++) {
            float x = a[i];
            if (!isfinite(x) || fabsf(x) > 1.f) m->bad++;
            m->sum2 += (double)x * x;
            m->dc += x;
            if (fabs(x) > m->peak) m->peak = fabs(x);
            int16_t q = (int16_t)lrintf(x * 32767.f);
            m->hash = m->hash * 31u + (uint16_t)q;
            if (wav) fwrite(&q, 2, 1, wav);
        }
        if (wav) wav_frames += n;
        m->n += 2 * n;
        frames -= n;
    }
}
static double rms(const Meter *m) { return m->n ? sqrt(m->sum2 / m->n) : 0; }
static int popcount(int x)
{
    int c = 0;
    for (; x; x &= x - 1) c++;
    return c;
}
static int bar_frames(int bpm) { return RATE * 60 * 4 / bpm; }

/* one factory scene, 64 bars at 120 BPM on the internal clock: sound, levels, the progression, the parts */
static void scene_test(int s)
{
    morph_init(RATE);
    morph_set(BPM, 120);
    morph_scene(s, 0);
    morph_set(G_STATS, 0);
    morph_set(G_TOGGLE, 1);
    CHECK(morph_get(RUN) == 1 && morph_get(EXT) == 0, "scene %d: PLAY runs on the internal clock", s);
    char path[64];
    snprintf(path, sizeof path, "tests/out/scene-%d.wav", s + 1);
    wav_open(path);
    Meter m = {0};
    int chords[64], bars = 64, bf = bar_frames(120);
    clock_t t0 = clock();
    /* the ensemble: how far its voices stray from their chord tones, how close they meet, and how many different
     * harmonies (its six first voices' pitches to a quarter tone) it passes through */
    float stray = 0, meet = 99, cohere_hi = 0, cohere_lo = 1;
    uint32_t harmonies[512];
    int nh = 0;
    for (int b = 0; b < bars; b++) {
        for (int q = 0; q < 8; q++) {
            run(bf / 8, &m);
            if (q == 4) chords[b] = morph_get(G_CHORD) + 7 * morph_get(ROOT);
            if (morph_get(37) < 0) continue;
            float dev = 0;
            uint32_t h = 2166136261u;
            for (int j = 0; j < 6; j++) {
                float d = abs(morph_get(38 + j) - morph_get(44 + j)) / 100.f;
                if (d > dev) dev = d;
                h = (h ^ (uint32_t)((morph_get(38 + j) + 12) / 25)) * 16777619u;
            }
            float c = morph_get(35) / 1000.f;
            if (c > cohere_hi) cohere_hi = c;
            if (c < cohere_lo) cohere_lo = c;
            if (dev > stray) stray = dev;
            if (c > .95f && dev < meet) meet = dev;
            int fresh = 1;
            for (int k = 0; k < nh; k++) fresh &= harmonies[k] != h;
            if (fresh && nh < 512) harmonies[nh++] = h;
        }
        run(bf - 8 * (bf / 8), &m);
    }
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC, audio = (double)bars * bf / RATE;
    wav_close();
    int layers = 0, melodic_pcs = 0, notes = 0;
    for (int l = 0; l < 4; l++) {
        int n = morph_get(51 + l), pcs = popcount(morph_get(55 + l));
        notes += n;
        layers += n > 0;
        if (pcs > melodic_pcs) melodic_pcs = pcs;
    }
    int distinct = 0, seen = 0;
    for (int b = 0; b < bars; b++)
        if (!(seen & 1 << (chords[b] % 31))) {
            seen |= 1 << (chords[b] % 31);
            distinct++;
        }
    int same_halves = !memcmp(chords, chords + 32, 32 * sizeof *chords);
    int conv = morph_get(37) >= 0;
    printf("scene %d %-14s rms %.3f peak %.3f dc %+.4f  layers %d notes %4d pcs %2d chords %d changes %3d  "
           "cpu %.2f%% of real time\n",
           s + 1, morph_preset_name(s), rms(&m), m.peak, m.dc / m.n, layers + conv, notes, melodic_pcs, distinct,
           morph_get(G_CHANGES), 100.0 * secs / audio);
    printf("         ensemble: strays %.2f semitones, meets within %.2f, coherence %.2f..%.2f, %d harmonies on the way\n",
           stray, meet, cohere_lo, cohere_hi, nh);
    CHECK(conv, "scene %d: no ensemble", s);
    CHECK(stray > .8f, "scene %d: the ensemble strays only %.2f semitones", s, stray);
    CHECK(meet < .25f, "scene %d: the ensemble meets only within %.2f semitones", s, meet);
    CHECK(cohere_hi > .95f && cohere_lo < .1f, "scene %d: coherence %.2f..%.2f", s, cohere_lo, cohere_hi);
    CHECK(nh >= 60, "scene %d: only %d harmonies on the way", s, nh);
    CHECK(!m.bad, "scene %d: %d samples not finite or beyond full scale", s, m.bad);
    CHECK(morph_get(67) == 0, "scene %d: %d blocks reset for a bad state", s, morph_get(67));
    CHECK(m.peak <= .981, "scene %d: peak %.3f", s, m.peak);
    CHECK(rms(&m) > .03 && rms(&m) < .40, "scene %d: rms %.3f outside .03 .. .40", s, rms(&m));
    CHECK(fabs(m.dc / m.n) < .01, "scene %d: DC %.4f", s, m.dc / m.n);
    /* the sound fabric: the factory scenes are the ensemble alone (its pulse and phrases the sequence, tests/sound_test.c);
     * the grid parts are kept, muted */
    CHECK(layers == 0, "scene %d: %d grid layers sounded (the fabric's scenes: none)", s, layers);
    (void)melodic_pcs;
    CHECK(distinct >= 4, "scene %d: %d distinct chords in 64 bars", s, distinct);
    CHECK(morph_get(G_CHANGES) >= 16, "scene %d: %d chord changes in 64 bars", s, morph_get(G_CHANGES));
    if (morph_get(33) == 4) CHECK(!same_halves, "scene %d: the walk repeated 32 bars exactly", s);
}

/* the same scene twice: the same samples (seeded, no hidden state) */
static uint32_t scene_hash(int s, int bars)
{
    morph_init(RATE);
    morph_set(BPM, 128);
    morph_scene(s, 0);
    morph_set(G_TOGGLE, 1);
    Meter m = {0};
    run(bar_frames(128) * bars, &m);
    return m.hash;
}

static void clocks(int n, int frames_between)
{
    Meter m = {0};
    for (int i = 0; i < n; i++) {
        morph_midi(0xf8, 0, 0);
        run(frames_between, &m);
    }
}

static void sync_test(void)
{
    int tick = RATE * 60 / (120 * 24); /* 120 BPM */
    morph_init(RATE);
    /* AUTO: a Start with a clock takes over */
    morph_midi(0xfa, 0, 0);
    clocks(24 * 4, tick);
    CHECK(morph_get(EXT) == 1 && morph_get(RUN) == 1, "Start: following (ext %d run %d)", morph_get(EXT),
          morph_get(RUN));
    CHECK(morph_get(STEP) == 15, "Start + 96 clocks: step %d (expected 15)", morph_get(STEP));
    CHECK(abs(morph_get(BPM) - 120) <= 3, "tempo from the clock: %d", morph_get(BPM));
    morph_midi(0xfc, 0, 0);
    CHECK(morph_get(RUN) == 0, "Stop stops");
    /* Continue resumes */
    morph_midi(0xfb, 0, 0);
    clocks(6, tick);
    CHECK(morph_get(RUN) == 1, "Continue resumes");
    /* PLAY while the clock runs: stop, then join again */
    morph_set(G_TOGGLE, 1);
    CHECK(morph_get(RUN) == 0, "PLAY stops a followed transport");
    clocks(6, tick);
    CHECK(morph_get(RUN) == 0, "stopped: the clock alone does not restart it");
    morph_set(G_TOGGLE, 1);
    clocks(6, tick);
    CHECK(morph_get(RUN) == 1 && morph_get(EXT) == 1, "PLAY joins the running clock");
    /* the clock stops without a Stop: after half a second, stopped */
    Meter m = {0};
    run(RATE, &m);
    CHECK(morph_get(RUN) == 0, "clock lost: stopped");
    /* PLAY with no clock: the internal one */
    morph_set(G_TOGGLE, 1);
    CHECK(morph_get(RUN) == 1 && morph_get(EXT) == 0, "PLAY without a clock: internal");
    run(RATE, &m);
    CHECK(morph_get(STEP) > 4, "internal clock advances (step %d)", morph_get(STEP));
    /* INTERNAL sync: a Start is ignored */
    morph_init(RATE);
    morph_set(63, 1);
    morph_midi(0xfa, 0, 0);
    clocks(24, tick);
    CHECK(morph_get(EXT) == 0 && morph_get(RUN) == 0, "INTERNAL sync ignores Start");
    printf("sync: AUTO follow, Stop, Continue, PLAY stop/join, clock loss, internal fallback, INTERNAL\n");
}

static void governor_test(void)
{
    morph_init(RATE);
    morph_scene(1, 0);
    morph_set(G_TOGGLE, 1);
    Meter m = {0};
    run(RATE * 4, &m);
    morph_set(G_CAP, 4);
    run(RATE / 10, &m); /* the shed voices fade (3 ms) */
    int most = 0;
    for (int i = 0; i < 40; i++) {
        run(RATE / 20, &m);
        if (morph_get(G_ACTIVE) > most) most = morph_get(G_ACTIVE);
    }
    CHECK(most <= 4, "voice cap 4: %d voices sounding", most);
    CHECK(!m.bad && rms(&m) > .01, "capped: still sound (rms %.3f)", rms(&m));
    morph_set(G_CAP, 16);
    CHECK(morph_get(G_CAP) == 16, "cap restored");
    morph_set(G_CAP, 0);
    CHECK(morph_get(G_CAP) == 4, "cap floor is 4");
    printf("governor: voice cap holds, sound continues, bounds\n");
}

static void midi_test(void)
{
    morph_init(RATE);
    morph_set(CHAN, 15);
    morph_set(CMD, 1);
    morph_midi(0x90, 40, 100); /* channel 1: not ours */
    CHECK(morph_get(ROOT) == 2, "other channel ignored");
    morph_midi(0x9f, 40, 100); /* channel 16, command: root E */
    CHECK(morph_get(ROOT) == 4, "command note sets the root (%d)", morph_get(ROOT));
    morph_midi(0xbf, 20, 127);
    CHECK(morph_get(ACT) == 100, "CC20 activity");
    morph_midi(0xcf, 3, 0);
    CHECK(morph_get(SCENE) == 3, "program change recalls a scene");
    morph_set(CMD, 0);
    morph_midi(0x9f, 60, 110);
    Meter m = {0};
    run(RATE / 4, &m);
    CHECK(rms(&m) > .001, "a note on channel 16 sounds");
    morph_midi(0xbf, 123, 0);
    morph_panic();
    Meter q = {0};
    run(RATE / 2, &q);
    CHECK(q.peak == 0, "panic: silence (peak %g)", q.peak);
    printf("midi: channel filter, commands, CC, program change, notes, panic\n");
}

static void scene_data_test(void)
{
    morph_init(RATE);
    enum { LP = 31, FIELDS = 32 + 4 * LP + 128 + 64 }; /* globals, 4 layers, patterns, the scene's effect values */
    int n = FIELDS;
    static int a[24][FIELDS];
    for (int s = 0; s < 24; s++)
        for (int f = 0; f < n; f++) a[s][f] = morph_scene_get(s, f);
    morph_init(RATE);
    for (int s = 0; s < 24; s++)
        for (int f = 0; f < n; f++) morph_scene_set(s, f, a[s][f]);
    int same = 1;
    for (int s = 0; s < 24; s++)
        for (int f = 0; f < n; f++) same &= morph_scene_get(s, f) == a[s][f];
    CHECK(same, "scene data round trip");
    morph_scene_set(2, 32 + 0, 99);  /* MACHINE out of range (16 timbres for an ensemble) */
    morph_scene_set(2, 16, 99);      /* composition out of range */
    morph_scene_set(2, 32 + 5, -40); /* LENGTH */
    morph_scene_set(2, 32 + 29, 9);                 /* OCTAVE: 0 .. 4 */
    morph_scene_set(2, 32 + 4 * LP + 128 + 3, 50);  /* echo TIME: 0 .. 4 */
    morph_scene_set(2, 32 + 4 * LP + 128 + 4, 300); /* echo FEEDBACK: 0 .. 95 */
    CHECK(morph_scene_get(2, 32) == 15 && morph_scene_get(2, 16) == 9 && /* (the last form, LAMENT) */ morph_scene_get(2, 37) == 1 &&
              morph_scene_get(2, 32 + 29) == 4 && morph_scene_get(2, 32 + 4 * LP + 128 + 3) == 4 &&
              morph_scene_get(2, 32 + 4 * LP + 128 + 4) == 95,
          "scene data clamped");
    morph_scene_set(0, 32 + 4 * LP + 128 + 47, 60); /* (inside the values: bounded) */
    morph_scene_set(0, 32 + 4 * LP + 128 + 48, 250); /* a second LFO's RATE: 0 .. 200 */
    CHECK(morph_scene_get(0, 32 + 4 * LP + 128 + 0) > 0 && morph_scene_get(0, 32 + 4 * LP + 128 + 7) == 0 &&
              morph_scene_get(0, 32 + 4 * LP + 128 + 47) == 16 && morph_scene_get(0, 32 + 4 * LP + 128 + 48) == 200 && morph_scene_get(0, 32 + 4 * LP + 128 + 68) == 0 &&
              morph_scene_get(0, 32 + 4 * LP + 128 + 16) == 12, /* (past the end: 0; the keys' ATTACK, factory) */
          "scene hall data present, bounded");
    printf("scenes: data round trip and clamping\n");
}

static uint32_t rnd_state = 12345;
static int rnd(int n)
{
    rnd_state = rnd_state * 1664525u + 1013904223u;
    return (int)((rnd_state >> 8) % (uint32_t)n);
}
static void fuzz_test(int rounds)
{
    Meter m = {0};
    morph_init(RATE);
    morph_set(G_TOGGLE, 1);
    for (int r = 0; r < rounds; r++) {
        switch (rnd(9)) {
        case 0: morph_set(rnd(125) - 5, rnd(70000) - 1000); break;
        case 1: morph_layer_set(rnd(6) - 1, rnd(33) - 2, rnd(300) - 100); break;
        case 2: morph_midi(0x80 + rnd(0x80), rnd(128), rnd(128)); break;
        case 3: morph_fx(rnd(13) - 1, rnd(2)); break;
        case 4: morph_scene(rnd(26) - 1, rnd(2)); break;
        case 5: morph_local(rnd(128), rnd(128)); break;
        case 6: morph_capture(rnd(20) - 2, rnd(2)); break;
        case 7: morph_scene_set(rnd(25), rnd(400) - 20, rnd(70000) - 1000); break;
        case 8: morph_convergence_preset(); break;
        }
        if (rnd(50) == 0) morph_midi(0xf8, 0, 0);
        if (rnd(400) == 0) morph_midi(0xfa + rnd(3), 0, 0);
        if (rnd(30) == 0) morph_set(G_TOGGLE, 1);
        run(64 + rnd(256), &m);
        for (int w = 0; w < 12; w++) (void)morph_row(rnd(260) - 10, rnd(23) - 1, rnd(100000), rnd(120), rnd(120), rnd(40), rnd(8));
    }
    CHECK(!m.bad, "fuzz: %d bad samples", m.bad);
    CHECK(morph_get(67) == 0, "fuzz: %d blocks reset for a bad state", morph_get(67));
    printf("fuzz: %d rounds of random controls, MIDI, scenes and drawing: bounded and finite\n", rounds);
}

/* every layer at every extreme at once (each machine, index, ratio, feedback, LFO on pitch at full depth, the delay's
 * feedback transformations) for a minute each: finite, bounded, never a reset */
static void torture_test(void)
{
    static const int hi[] = {7, 9, 2, 100, 100, 32, 32, 31, 100, 48, 100, 100, 100, 16, 100, 100, 100, 100, 100, 100, 3, 3, 100, 100, 1};
    for (int machine = 0; machine < 8; machine++) {
        Meter m = {0};
        morph_init(RATE);
        for (int l = 0; l < 4; l++) {
            for (int k = 0; k < 25; k++) morph_layer_set(l, k, hi[k]);
            morph_layer_set(l, 0, machine);
            morph_layer_set(l, 1, l == 3 ? 9 : l);
            morph_layer_set(l, 2, 1);
            morph_layer_set(l, 21, 1);
            morph_layer_set(l, 24, 0);
        }
        morph_set(ACT, 100);
        morph_set(EVO, 100);
        morph_set(COLOR, 100);
        morph_set(SPACE, 100);
        morph_set(BPM, 240);
        morph_set(G_TOGGLE, 1);
        for (int b = 0; b < 60 * RATE / 256; b++) {
            if (b % 200 == 0) morph_fx(b / 200 % 11, 1);
            if (b % 200 == 100) morph_fx(b / 200 % 11, 0);
            if (b % 50 == 0) morph_local(24 + b % 90, 127);
            run(256, &m);
        }
        CHECK(!m.bad && m.peak <= .981, "torture %d: %d bad samples, peak %.3f", machine, m.bad, m.peak);
        CHECK(morph_get(67) == 0, "torture %d: %d blocks reset for a bad state", machine, morph_get(67));
        printf("torture %d: every control at its extreme for 60 s: peak %.3f rms %.3f, finite\n", machine, m.peak, rms(&m));
    }
}

int main(int argc, char **argv)
{
    int fuzz = argc > 1 ? atoi(argv[1]) : 20000;
    for (int s = 0; s < 8; s++) scene_test(s);
    for (int s = 0; s < 8; s += 3) CHECK(scene_hash(s, 8) == scene_hash(s, 8), "scene %d not deterministic", s);
    printf("determinism: scenes 1, 4, 7 replay sample for sample\n");
    sync_test();
    governor_test();
    midi_test();
    scene_data_test();
    torture_test();
    fuzz_test(fuzz);
    printf(failures ? "\n%d FAILED\n" : "\nALL PASS\n", failures);
    return failures != 0;
}
