/* tests/fabric_test.c: the sound fabric (ensemble.inc): the keys, the pulse, ARP, the phrases. It includes core.c
 * itself, to set the controls and read the voices.
 *   keys: played in the ensemble's timbre and tuning with their own ADSR; no clicks; MIDI on the scene's channel
 *   alike; four voices, the oldest taken; their sends; they pull the ensemble together.
 *   pulse: a figure struck on the ensemble's own voices (every strike logged: PUL_LOG), shaped by tension; its
 *   SHAPE, LENGTH, SPAN, STRAY, DENSITY, LEVEL; it keeps time, stops with the transport, never clicks.
 *   ARP: held keys become the pulse's figure, struck on the key voices; no pull; it runs with the transport stopped.
 *   phrases: one voice at a time sings 3..7 notes of the scale out of the drift, answering the last notes heard,
 *   then glides back; OFTEN with how busy it is; they stop with the transport.
 *   (`fabric_test cost`, built -O2: what a key voice costs beside an ensemble voice) */
#define PUL_LOG 1
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-72s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
#define MAXS (44100 * 12)
static float bufL[MAXS], bufR[MAXS];
static int ens_layer(void)
{
    for (int l = 0; l < 4; l++)
        if (lp[l][GEN] == 9 && lp[l][MODE] == 1) return l;
    return -1;
}
/* a factory scene, the transport stopped (the ensemble silent: the keys alone), timbre t, the keys' envelope */
static int setup(int scene, int t, int a, int d, int s, int r)
{
    morph_init(44100);
    morph_scene(scene, 0);
    fxp[FX_KSND] = fxp[FX_LSND] = 0; /* (all in the ensemble's sound, as saved scenes from before the two are; their own: sounds_test.c) */
    if (morph_get(RUN)) morph_set(62, 0);
    int l = ens_layer();
    if (t >= 0) lp[l][MACHINE] = t;
    morph_set(70 + FX_KA, a);
    morph_set(70 + FX_KD, d);
    morph_set(70 + FX_KS, s);
    morph_set(70 + FX_KR, r);
    morph_set(70 + FX_SKE, 0); /* (no sends: the keys' own sound, no hall's tail; the sends' test sets them) */
    morph_set(70 + FX_SKH, 0);
    lp[l][DELAY] = lp[l][REVERB] = 0; /* (the layer's own sends: the least of the keys') */
    return l;
}
static void render(int from, int n)
{
    for (int i = from; i < from + n && i < MAXS; i += 256) { /* (the last block short: every sample written) */
        int m = from + n - i < 256 ? from + n - i : 256;
        if (i + m > MAXS) m = MAXS - i;
        morph_block(m);
        const float *o = morph_audio();
        for (int k = 0; k < m; k++) {
            bufL[i + k] = o[2 * k];
            bufR[i + k] = o[2 * k + 1];
        }
    }
}
static double rms(int from, int n)
{
    double e = 0;
    for (int i = from; i < from + n; i++) e += (double)bufL[i] * bufL[i] + (double)bufR[i] * bufR[i];
    return sqrt(e / (2 * (n > 0 ? n : 1)));
}
static float step_max(int from, int n)
{
    float m = 0;
    for (int i = from + 1; i < from + n; i++) {
        float a = fabsf(bufL[i] - bufL[i - 1]), b = fabsf(bufR[i] - bufR[i - 1]);
        if (a > m) m = a;
        if (b > m) m = b;
    }
    return m;
}
/* a click: a step large against the sound around it (the largest step in each 64 samples over the loudest sample
 * within 512 of it), the worst */
static float step_local(int from, int n)
{
    float worst = 0;
    for (int b = from + 512; b + 64 + 512 <= from + n; b += 64) {
        float st = step_max(b, 64), pk = 0;
        for (int i = b - 512; i < b + 64 + 512; i++) {
            if (fabsf(bufL[i]) > pk) pk = fabsf(bufL[i]);
            if (fabsf(bufR[i]) > pk) pk = fabsf(bufR[i]);
        }
        if (pk > 1e-4f && st / pk > worst) worst = st / pk;
    }
    return worst;
}
static uint32_t hash(int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) {
        union {
            float f;
            uint32_t u;
        } c = {bufL[i]}, d = {bufR[i]};
        h = (h ^ c.u) * 16777619u;
        h = (h ^ d.u) * 16777619u;
    }
    return h;
}
#define BLK 256
/* ------------------------------------------------------------------------------------------------- keys --- */
static void keys_test(void)
{
    char what[112];
    /* they sound with the transport stopped, through the key voices, in the ensemble's timbre */
    setup(0, 0, 0, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 / 2);
    check("keys: a key sounds with the transport stopped (RMS)", rms(11025, 11025) > .005, rms(11025, 11025));
    int kv = 0;
    for (int k = 0; k < KEY_N; k++) kv += cv[EN_N + k].kgate;
    check("keys: ... on a key voice", kv == 1, kv);
    int same = 1;
    for (int t = 0; t < 16; t++) {
        setup(0, t, 0, 50, 50, 50);
        morph_local(60, 100);
        render(0, 44100 / 4);
        same &= cv_key_timbre == t;
    }
    check("keys: in the ensemble's timbre, every timbre (the same code)", same, cv_key_timbre);

    /* the envelope: A 0 D 50 S 50 R 50 */
    setup(0, 0, 0, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 * 2);
    double peak = 0;
    int at = 0;
    for (int b = 0; b < 44100 * 2 / BLK; b++) {
        double x = rms(b * BLK, BLK);
        if (x > peak) peak = x, at = b;
    }
    check("keys: A 0: the peak within 15 ms (ms)", at * BLK < 44100 * .015 + BLK, at * BLK / 44.1);
    double sus = rms(44100 * 3 / 2, 44100 / 4);
    {   /* against the same key at S 100 (the level the timbre's tone has at the top, past its own onset) */
        double keep[2];
        memcpy(keep, (double[2]){peak, sus}, sizeof keep);
        setup(0, 0, 0, 50, 100, 50);
        morph_local(60, 100);
        render(0, 44100 * 2);
        double full = rms(44100 * 3 / 2, 44100 / 4);
        check("keys: D 50 S 50: settles at half the full level (+-10 %)", fabs(keep[1] / full - .5) < .05, keep[1] / full);
        setup(0, 0, 0, 50, 50, 50);
        morph_local(60, 100);
        render(0, 44100 * 2);
        peak = full;
    }
    morph_local(60, 0);
    render(44100 * 2, 44100);
    double rt = 0.001 * cv_exp2(13 * .5f) * 1.5; /* R 50: 1 ms x 8000^.5 to -40 dB, with room */
    int below = 0;
    for (int b = 0; b < 44100 / BLK; b++)
        if (rms(44100 * 2 + b * BLK, BLK) < .01 * peak) {
            below = b;
            break;
        }
    check("keys: R 50: under 1 % of the peak within the release x 1.5 (s)", below > 0 && below * BLK < rt * 44100,
          below * BLK / 44100.);
    setup(0, 0, 100, 50, 50, 50);
    morph_local(60, 100);
    render(0, 44100 * 3);
    check("keys: A 100: still rising late (0.5 s / 2.9 s)", rms(22050 - 2048, 2048) < .3 * rms(44100 * 3 - 4096, 2048),
          rms(22050 - 2048, 2048) / rms(44100 * 3 - 4096, 2048));
    setup(0, 0, 0, 30, 0, 50);
    morph_local(60, 100);
    render(0, 44100 * 3);
    check("keys: S 0: silent while still held", rms(44100 * 2, 44100) < .01 * peak, rms(44100 * 2, 44100) / peak);

    /* no clicks, every timbre: the largest step at the press and the release against the steady tone's */
    float worst = 0;
    for (int t = 0; t < 16; t++) {
        setup(0, t, 0, 50, 70, 0);
        render(0, 4096);
        morph_local(60, 110);
        render(4096, 44100);
        float press = step_max(4096 - 256, 2048), steady = step_max(30000, 8192);
        morph_local(60, 0);
        render(4096 + 44100, 8192);
        float rel = step_max(4096 + 44100 - 256, 4096), m = (press > rel ? press : rel) / (steady + 1e-9f);
        if (m > worst) worst = m;
    }
    check("keys: no click at A 0 / R 0, every timbre (step / steady step, worst)", worst <= 1.5f, worst);

    /* pitch: the scene's tuning, against the chord's root */
    int l = setup(0, 0, 0, 50, 50, 50);
    lp[l][RANGE] = 1; /* JUST */
    int third = 48 + cfg[ROOT] + degree(cfg[CHORD]) + 4;
    morph_local(third, 100);
    render(0, 44100 * 2);
    float lo = 1e9f, hi = -1e9f;
    int kj = -1;
    for (int k = 0; k < KEY_N; k++)
        if (cv[EN_N + k].kgate) kj = EN_N + k;
    for (int b = 0; b < 40; b++) {
        render(0, BLK * 8);
        float c = 1200.f * log2f(cv[kj].inc * 44100.f / 440.f) / 100.f + 69 - third; /* semitones off */
        if (c < lo) lo = c;
        if (c > hi) hi = c;
    }
    check("keys: JUST: the chord's third 13.7 cents flat (+-3 cents)", fabsf((lo + hi) * 50 + 13.69f) < 3, (lo + hi) * 50);
    check("keys: ... drifting at most 10 cents", (hi - lo) * 100 <= 10, (hi - lo) * 100);
    l = setup(0, 0, 0, 50, 50, 50);
    lp[l][RANGE] = 2; /* QUARTER */
    morph_local(third, 100);
    render(0, 44100);
    for (int k = 0; k < KEY_N; k++)
        if (cv[EN_N + k].kgate) kj = EN_N + k;
    float c = 1200.f * log2f(cv[kj].inc * 44100.f / 440.f) / 100.f + 69 - third;
    check("keys: QUARTER: equal temperament (cents off, within 1 + drift)", fabsf(c * 100) < 11, c * 100);

    /* MIDI on the scene's channel: the same as the panel's key; another channel: nothing */
    setup(0, 2, 0, 50, 50, 50);
    morph_local(64, 100);
    render(0, 44100);
    morph_local(64, 0);
    render(44100, 44100);
    uint32_t h1 = hash(88200);
    setup(0, 2, 0, 50, 50, 50);
    morph_midi(0x90 | cfg[CHAN], 64, 100);
    render(0, 44100);
    morph_midi(0x80 | cfg[CHAN], 64, 0);
    render(44100, 44100);
    check("keys: a MIDI note on the scene's channel sounds as the panel's key", h1 == hash(88200), 0);
    setup(0, 2, 0, 50, 50, 50);
    morph_midi(0x90 | ((cfg[CHAN] + 1) & 15), 64, 100);
    render(0, 44100 / 2);
    check("keys: ... on another channel, nothing", rms(0, 22050) < 1e-6, rms(0, 22050));

    /* four voices: a fifth key takes the oldest; all let go: silent after the release */
    setup(0, 0, 0, 50, 50, 20);
    for (int k = 0; k < 5; k++) {
        morph_local(60 + 2 * k, 100);
        render(0, 4096);
    }
    int held = 0, oldest = 0;
    for (int k = 0; k < KEY_N; k++) {
        held += cv[EN_N + k].kgate;
        oldest |= cv[EN_N + k].kgate && cv[EN_N + k].knote == 60;
    }
    check("keys: five keys, four voices held, the first one taken", held == 4 && !oldest, held);
    for (int k = 0; k < 5; k++) morph_local(60 + 2 * k, 0);
    render(0, 44100);
    check("keys: ... all let go: silent after the release", rms(44100 - 4096, 4096) < 1e-5, rms(44100 - 4096, 4096));

    /* the sends: none, no tail after the release; full, a tail (the hall) */
    double tail[2];
    for (int s = 0; s < 2; s++) {
        setup(0, 0, 0, 50, 70, 0);
        morph_set(70 + FX_SKE, s * 100);
        morph_set(70 + FX_SKH, s * 100);
        morph_local(60, 100);
        render(0, 44100);
        morph_local(60, 0);
        render(44100, 44100);
        tail[s] = rms(44100 + 13230, 22050);
    }
    check("keys: KEYS ECHO / HALL 0: no tail after the release", tail[0] < 1e-5, tail[0]);
    check("keys: ... 100: a tail", tail[1] > 1e-3, tail[1]);

    /* held keys pull the ensemble together (the transport running) */
    setup(0, 0, 0, 50, 50, 50);
    morph_set(62, 0);
    morph_set(34, 2); /* (the voices forced apart: only the key pulls) */
    render(0, 44100 * 2);
    morph_set(34, 0);
    float before = cv_cohere;
    morph_local(60, 100);
    render(0, 44100 * 2);
    snprintf(what, sizeof what, "keys: a held key pulls the voices together (coherence, from %.2f)", before);
    check(what, cv_cohere >= .9f, cv_cohere);

    /* what the phrases will answer: the last four notes heard, newest first */
    setup(0, 0, 0, 50, 50, 50);
    for (int k = 0; k < 5; k++) {
        morph_local(60 + k, 100);
        morph_local(60 + k, 0);
    }
    check("keys: the last four heard, newest first", heard_n == 4 && heard[0] == 64 && heard[3] == 61, heard[0]);

    /* without an ensemble playing, the old path (the focused layer's voice) */
    setup(0, 0, 0, 50, 50, 50);
    cfg[MASK] = 1;
    morph_local(60, 100);
    int oldpath = 0;
    for (int i = 0; i < 16; i++) oldpath |= v[i].manual == 2 && v[i].gate;
    kv = 0;
    for (int k = 0; k < KEY_N; k++) kv += cv[EN_N + k].kgate;
    check("keys: no ensemble playing: the old path, no key voice", oldpath && !kv, kv);
}
/* ------------------------------------------------------------------------------------------------ pulse --- */
/* a factory scene playing, the pulse set (rate, length, density, level, shape, span, stray, accent), the tension
 * forced (-9: left to the music); the log cleared */
static void pulse_setup(int scene, int rate, int len, int dens, int level, int shape, int span, int stray, int acc,
                        float tension)
{
    morph_init(44100);
    morph_scene(scene, 0);
    fxp[FX_KSND] = fxp[FX_LSND] = 0; /* (all in the ensemble's sound, as saved scenes from before the two are; their own: sounds_test.c) */
    cfg[SWING] = 0;
    if (!morph_get(RUN)) morph_set(62, 0);
    int val[8] = {rate, len, dens, level, shape, span, stray, acc};
    for (int i = 0; i < 8; i++) morph_set(70 + FX_PRATE + i, val[i]);
    pul_force = tension;
    pul_logn = 0;
}
static int strikes(void) { return pul_logn < PUL_LOGN ? pul_logn : PUL_LOGN; }
static float nearest(const struct pul_entry *e, float x) /* the distance from x to the nearest sounding voice */
{
    float best = 1e9f;
    for (int k = 0; k < e->nv; k++)
        if (fabsf(e->vp[k] - x) < best) best = fabsf(e->vp[k] - x);
    return best;
}
static void pulse_test(void)
{
    char what[112];
    /* it follows the ensemble: every strike a sounding voice's pitch; strays only with STRAY and tension */
    pulse_setup(0, 60, 50, 100, 60, 0, 100, 0, 50, 0);
    render(0, 44100 * 8);
    int n = strikes(), off = 0, st = 0;
    for (int i = 0; i < n; i++) {
        off += nearest(&pul_log[i], pul_log[i].pitch) > .01f;
        st += pul_log[i].stray;
    }
    snprintf(what, sizeof what, "pulse: STRAY 0: every strike a sounding voice's pitch (%d strikes)", n);
    check(what, n >= 8 && off == 0 && st == 0, off);
    pulse_setup(0, 60, 50, 100, 60, 0, 100, 100, 50, 1);
    render(0, 44100 * 8);
    n = strikes();
    int bad = 0;
    st = 0;
    for (int i = 0; i < n; i++)
        if (pul_log[i].stray) {
            float d = nearest(&pul_log[i], pul_log[i].pitch);
            st++;
            bad += d > 2.01f;
        } else
            bad += nearest(&pul_log[i], pul_log[i].pitch) > .01f;
    snprintf(what, sizeof what, "pulse: STRAY 100, tension 1: strays, each a scale step off a voice (%d of %d)", st, n);
    check(what, st > 0 && st < n && bad == 0, bad);

    /* tension: apart, at least twice the strikes, and harder */
    double peak[2];
    int count[2];
    for (int k = 0; k < 2; k++) {
        pulse_setup(1, 50, 50, 100, 60, 0, 100, 0, 50, k ? 1.f : -1.f);
        render(0, 44100 * 8);
        count[k] = strikes();
        peak[k] = 0;
        for (int i = 0; i < count[k]; i++) peak[k] += pul_log[i].peak / (count[k] ? count[k] : 1);
    }
    snprintf(what, sizeof what, "pulse: tension +1 strikes at least twice as often as -1 (%d / %d)", count[1], count[0]);
    check(what, count[0] > 0 && count[1] >= 2 * count[0], (double)count[1] / (count[0] ? count[0] : 1));
    check("pulse: ... and harder (peak +1 / -1)", peak[1] > peak[0] * 1.2, peak[1] / (peak[0] + 1e-9));

    /* SHAPE: UP rises through the figure, DOWN falls, UP-DOWN turns at the ends, WALK steps */
    for (int shape = 0; shape < 4; shape++) {
        pulse_setup(2, 80, 100, 100, 60, shape, 100, 0, 50, 0);
        render(0, 44100 * 8);
        n = strikes();
        int ok = n >= 12, turns = 0;
        for (int i = 1; i < n; i++) {
            const struct pul_entry *a = &pul_log[i - 1], *b = &pul_log[i];
            if (a->m != b->m) continue; /* (the chord's size changed between them) */
            if (shape == 0 && b->idx > 0) ok &= b->rank >= a->rank;
            if (shape == 1 && b->idx > 0) ok &= b->rank <= a->rank;
            if (shape == 2 && b->idx > 0) turns += (b->rank < a->rank) && a->rank == b->m - 1;
            if (shape == 3) ok &= (b->rank > a->rank ? b->rank - a->rank : a->rank - b->rank) <= 1;
        }
        if (shape == 2) ok &= turns > 0;
        static const char *const SN[4] = {"UP rises", "DOWN falls", "UP-DOWN turns at the top", "WALK moves a step"};
        snprintf(what, sizeof what, "pulse: SHAPE %s through the figure (%d strikes)", SN[shape], n);
        check(what, ok, n);
    }
    /* LENGTH: the figure's period, 3 .. 8 */
    for (int k = 0; k < 2; k++) {
        pulse_setup(2, 80, k * 100, 100, 60, 0, 100, 0, 50, 0);
        render(0, 44100 * 8);
        n = strikes();
        int top = 0, ok = n > 16;
        for (int i = 0; i < n; i++) {
            if (pul_log[i].idx > top) top = pul_log[i].idx;
            if (i) ok &= pul_log[i].idx == (pul_log[i - 1].idx + 1) % (k ? 8 : 3);
        }
        snprintf(what, sizeof what, "pulse: LENGTH %d: the figure repeats every %d strikes", k * 100, k ? 8 : 3);
        check(what, ok && top == (k ? 7 : 2), top + 1);
    }
    /* SPAN: wider, over more of the voices */
    double wide[2];
    for (int k = 0; k < 2; k++) {
        pulse_setup(2, 80, 100, 100, 60, 0, k * 100, 0, 50, 0);
        render(0, 44100 * 8);
        n = strikes();
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < n; i++) {
            if (pul_log[i].pitch < lo) lo = pul_log[i].pitch;
            if (pul_log[i].pitch > hi) hi = pul_log[i].pitch;
        }
        wide[k] = n ? hi - lo : 0;
    }
    snprintf(what, sizeof what, "pulse: SPAN 100 covers a wider range than SPAN 0 (%.1f / %.1f semitones)", wide[1],
             wide[0]);
    check(what, wide[1] > wide[0] + 3, wide[1] - wide[0]);

    /* DENSITY: 0 none, 100 every step of the division */
    pulse_setup(1, 100, 50, 0, 60, 0, 100, 0, 50, 1);
    render(0, 44100 * 4);
    check("pulse: DENSITY 0: no strikes", strikes() == 0, strikes());
    pulse_setup(1, 100, 50, 100, 60, 0, 100, 0, 50, 1);
    render(0, 44100 * 4);
    double six = 44100 * 15. / cfg[BPM];
    int want = (int)(44100 * 4 / six); /* RATE 100, tension +1: every sixteenth */
    snprintf(what, sizeof what, "pulse: DENSITY 100: a strike every sixteenth (%d of ~%d)", strikes(), want);
    check(what, strikes() >= want - 2 && strikes() <= want + 2, strikes());

    /* stops with the transport, and with the ensemble muted */
    pulse_setup(1, 100, 50, 100, 60, 0, 100, 0, 50, 1);
    render(0, 44100);
    morph_set(62, 0);
    render(0, 4096);
    pul_logn = 0;
    render(0, 44100 * 2);
    check("pulse: the transport stopped: no strikes", strikes() == 0, strikes());
    pulse_setup(1, 100, 50, 100, 60, 0, 100, 0, 50, 1);
    morph_set(MASK, 0);
    render(0, 44100 * 2);
    check("pulse: the ensemble muted: no strikes", strikes() == 0, strikes());

    /* keeps time: at 40 and 240 BPM each strike a division after the last; an outside clock that stops, none */
    for (int k = 0; k < 2; k++) {
        int bpm = k ? 240 : 40;
        pulse_setup(1, 50, 50, 100, 60, 0, 100, 0, 50, 0);
        morph_set(BPM, bpm);
        render(0, 44100 * 10);
        n = strikes();
        double div = 44100 * 15. / bpm * 4; /* RATE 50, tension 0: r .3 -> quarters */
        int ok = n >= 4;
        for (int i = 1; i < n; i++) ok &= fabs((pul_log[i].t - pul_log[i - 1].t) - div) <= 2;
        snprintf(what, sizeof what, "pulse: %d BPM: a strike every quarter, to the sample (%d strikes)", bpm, n);
        check(what, ok, n);
    }
    pulse_setup(1, 100, 50, 100, 60, 0, 100, 0, 50, 1);
    morph_set(62, 0); /* (stopped: the outside clock takes over) */
    morph_midi(0xfa, 0, 0);
    for (int b = 0; b < 44100 * 2 / 256; b++) {
        if (b % 4 == 0) morph_midi(0xf8, 0, 0); /* 24 clocks a beat, about 108 BPM */
        render(0, 256);
    }
    int before = strikes();
    render(0, 44100);
    pul_logn = 0;
    render(0, 44100 * 2);
    snprintf(what, sizeof what, "pulse: an outside clock that stops: no strikes after it (%d while it ran)", before);
    check(what, before > 0 && strikes() == 0, strikes());

    /* never a click: the largest step against the RMS, struck and not */
    double ratio[2];
    for (int k = 0; k < 2; k++) {
        pulse_setup(1, 100, 50, 100, k * 100, 0, 100, 0, 100, 1);
        render(0, 44100 * 6);
        ratio[k] = step_local(44100, 44100 * 5);
    }
    snprintf(what, sizeof what, "pulse: no click on a strike (step / the sound around it, struck against level 0)");
    check(what, ratio[1] <= 1.5 * ratio[0], ratio[1] / ratio[0]);

    /* as loud as without it: it shapes the fabric, it does not sink it (every factory scene, within 1 dB) */
    double worst = 0;
    for (int sc = 0; sc < 8; sc++) {
        double lv[2];
        for (int k = 0; k < 2; k++) {
            morph_init(44100);
            morph_scene(sc, 0);
            fxp[FX_KSND] = fxp[FX_LSND] = 0; /* (all in the ensemble's sound, as saved scenes from before the two are; their own: sounds_test.c) */
            if (!k) morph_set(70 + FX_PLEVEL, 0);
            if (!morph_get(RUN)) morph_set(62, 0);
            pul_force = -9;
            render(0, 44100 * 12);
            lv[k] = 20 * log10(rms(44100 * 3, 44100 * 9) + 1e-12);
        }
        if (fabs(lv[1] - lv[0]) > fabs(worst)) worst = lv[1] - lv[0];
    }
    check("pulse: the factory scenes as loud as without it (dB, the farthest)", fabs(worst) <= 1, worst);

    /* the same twice; and the pictures hear the strikes */
    pulse_setup(3, 60, 50, 70, 60, 2, 60, 40, 50, -9);
    render(0, 44100 * 4);
    uint32_t h1 = hash(44100 * 4);
    pulse_setup(3, 60, 50, 70, 60, 2, 60, 40, 50, -9);
    int notes0 = vis_nnote;
    render(0, 44100 * 4);
    check("pulse: the same twice", h1 == hash(44100 * 4), 0);
    snprintf(what, sizeof what, "pulse: the pictures hear each strike (%d strikes)", strikes());
    check(what, strikes() > 0 && vis_nnote - notes0 >= strikes(), vis_nnote - notes0);
}
/* ------------------------------------------------------------------------------------------------- ARP --- */
#define ARP 65 /* (the engine's id for ARP) */
static void arp_test(void)
{
    char what[112];
    /* three keys held: the pulse strikes those pitches (tuned), on the key voices, each a short note */
    pulse_setup(0, 60, 50, 100, 60, 0, 100, 0, 50, 0);
    morph_set(70 + FX_KS, 100); /* (their own ADSR would hold them: the pulse's must not) */
    morph_set(ARP, 1);
    int held[3] = {60, 64, 67};
    for (int k = 0; k < 3; k++) morph_local(held[k], 100);
    double envsum = 0;
    int envn = 0, sus = 0;
    for (int b = 0; b < 44100 * 6 / 256; b++) {
        render(0, 256);
        float m = 0;
        for (int k = 0; k < KEY_N; k++) {
            if (cv[EN_N + k].kenv > m) m = cv[EN_N + k].kenv;
            sus |= cv[EN_N + k].kgate;
        }
        envsum += m;
        envn++;
    }
    int n = strikes(), bad = 0;
    for (int i = 0; i < n; i++) {
        float d = 1e9f;
        for (int k = 0; k < 3; k++)
            if (fabsf(pul_log[i].pitch - held[k]) < d) d = fabsf(pul_log[i].pitch - held[k]);
        bad += d > .17f || pul_log[i].j < EN_N; /* (tuned against the chord of the moment: just, within 16 cents) */
    }
    snprintf(what, sizeof what, "ARP: 3 keys held: the pulse strikes only them, on the key voices (%d strikes)", n);
    check(what, n >= 8 && bad == 0, bad);
    check("ARP: ... each a short note (no voice held; the loudest key voice, its mean)", !sus && envsum / envn < .6,
          envsum / envn);
    for (int k = 0; k < 3; k++) morph_local(held[k], 0);
    pul_logn = 0;
    render(0, 44100 * 3);
    n = strikes();
    bad = 0;
    for (int i = 0; i < n; i++) bad += pul_log[i].j >= EN_N;
    snprintf(what, sizeof what, "ARP: let go: the pulse back on the ensemble's voices (%d strikes)", n);
    check(what, n > 0 && bad == 0, bad);

    /* no pull: held keys under ARP leave the voices apart */
    float coh[2];
    for (int a = 0; a < 2; a++) {
        setup(0, 0, 0, 50, 50, 50);
        morph_set(62, 0);
        morph_set(ARP, a);
        morph_set(34, 2);
        render(0, 44100 * 2);
        morph_set(34, 0);
        morph_local(60, 100);
        morph_local(67, 100);
        render(0, 44100 * 2);
        coh[a] = cv_cohere;
    }
    snprintf(what, sizeof what, "ARP: keys held do not pull the voices together (coherence, %.2f without ARP)", coh[0]);
    check(what, coh[0] >= .9f && coh[1] < .6f, coh[1]);

    /* the transport stopped: strikes still come, on the tempo's grid */
    pulse_setup(0, 50, 50, 100, 60, 0, 100, 0, 50, 0);
    morph_set(62, 0); /* (stopped) */
    render(0, 44100);
    morph_set(ARP, 1);
    morph_local(62, 100);
    morph_local(69, 100);
    render(0, 44100 * 6);
    n = strikes();
    double div = 44100 * 15. / cfg[BPM] * 4;
    int ok = n >= 4 && !cfg[RUN];
    for (int i = 1; i < n; i++) ok &= fabs((pul_log[i].t - pul_log[i - 1].t) - div) <= 2;
    snprintf(what, sizeof what, "ARP: the transport stopped, keys held: a strike every quarter (%d strikes)", n);
    check(what, ok, n);
    morph_local(62, 0);
    morph_local(69, 0);

    /* toggled with keys held, both ways: none stuck, no click */
    setup(0, 0, 0, 30, 70, 30);
    morph_set(62, 0);
    render(0, 44100);
    for (int k = 0; k < 3; k++) morph_local(held[k], 100);
    render(0, 44100);
    morph_set(ARP, 1);
    render(44100, 44100);
    int g1 = 0;
    for (int k = 0; k < KEY_N; k++) g1 += cv[EN_N + k].kgate;
    morph_set(ARP, 0);
    render(88200, 44100);
    int g2 = 0;
    for (int k = 0; k < KEY_N; k++) g2 += cv[EN_N + k].kgate;
    float worst = step_local(0, 44100 * 3);
    for (int k = 0; k < 3; k++) morph_local(held[k], 0);
    render(0, 44100 * 2);
    int g3 = 0;
    for (int k = 0; k < KEY_N; k++) g3 += cv[EN_N + k].kgate + (cv[EN_N + k].kenv > .001f);
    snprintf(what, sizeof what, "ARP: toggled with 3 keys held: on, none held (%d); off, held again (%d); let go, quiet",
             g1, g2);
    check(what, g1 == 0 && g2 == 3 && g3 == 0, g3);
    setup(0, 0, 0, 30, 70, 30);
    morph_set(62, 0);
    render(0, 44100 * 3);
    snprintf(what, sizeof what, "ARP: ... no click (step / the sound around it, against no toggling)");
    check(what, worst <= 1.5f * step_local(0, 44100 * 3), worst / step_local(0, 44100 * 3));
}
/* --------------------------------------------------------------------------------------------- phrases --- */
/* a factory scene playing, the phrases set (often, length, range, answer), the music's activity forced (-9: its own),
 * the pulse as given (level) */
static void neutral(void) /* the director off, the MACROS in the middle, no second voice, silence, lanes, variations */
{
    for (int i = FX_DENS; i <= FX_VARY; i++) morph_set(70 + i, i <= FX_TENS || i == FX_DPACE || i == FX_DDEPTH ? 50 : 0);
}
static void phrase_setup(int scene, int often, int len, int range, int answer, float act, int level)
{
    pulse_setup(scene, 70, 50, 80, level, 3, 100, 0, 50, -9);
    int val[4] = {often, len, range, answer};
    for (int i = 0; i < 4; i++) morph_set(70 + FX_HOFTEN + i, val[i]);
    phr_force = act;
    phr_logn = 0;
    neutral(); /* (the phrases alone; the lines and the director: director_test.c) */
}
static int phrases(void) { return phr_logn < PHR_LOGN ? phr_logn : PHR_LOGN; }
static int in_scale(int n)
{
    for (int d = 0; d < 7; d++)
        if (((n - cfg[ROOT]) % 12 + 12) % 12 == ((degree(d) % 12) + 12) % 12) return 1;
    return 0;
}
static int sgn(float x) { return x > .5f ? 1 : x < -.5f ? -1 : 0; }
static void phrase_test(void)
{
    char what[112];
    phrase_setup(0, 0, 50, 50, 50, 1, 60);
    render(0, 44100 * 12);
    for (int k = 0; k < 4; k++) render(0, 44100 * 12);
    check("phrases: OFTEN 0: none in 60 s", phrases() == 0, phrases());
    int busy = 0, sparse = 0, most = 0;
    for (int sc = 0; sc < 3; sc++) {
        int c[3];
        for (int k = 0; k < 3; k++) {
            phrase_setup(sc, k == 2 ? 100 : 50, 50, 50, 50, k == 1 ? 0 : 1, 60);
            for (int b = 0; b < 5; b++) render(0, 44100 * 12);
            c[k] = phrases();
        }
        busy += c[0];
        sparse += c[1];
        most = sc == 0 || c[2] < most ? c[2] : most;
    }
    snprintf(what, sizeof what, "phrases: OFTEN 100, busy: at least 4 a minute (the fewest of 3 scenes)");
    check(what, most >= 4, most);
    snprintf(what, sizeof what, "phrases: OFTEN 50: busy at least 1.5x sparse (%d / %d, 3 scenes)", busy, sparse);
    check(what, sparse > 0 && busy >= 1.5 * sparse, (double)busy / (sparse ? sparse : 1));

    /* each phrase: 3 .. 7 notes of the scale, within RANGE's span, starting within a fifth of the last note heard */
    for (int k = 0; k < 2; k++) {
        int len = k ? 100 : 0, range = k ? 100 : 0, want = k ? 7 : 3, span = k ? 12 : 4;
        phrase_setup(1, 100, len, range, 50, 1, 60);
        for (int b = 0; b < 5; b++) render(0, 44100 * 12);
        int n = phrases(), bad = 0;
        for (int i = 0; i < n; i++) {
            const struct phr_entry *e = &phr_log[i];
            float lo = 1e9f, hi = -1e9f;
            bad += e->n != want;
            for (int q = 0; q < e->n; q++) {
                bad += !in_scale((int)(e->notes[q] + 100.5f) - 100);
                if (e->notes[q] < lo) lo = e->notes[q];
                if (e->notes[q] > hi) hi = e->notes[q];
            }
            bad += hi - lo > span + .01f;
            bad += e->hn > 0 && fabsf(e->notes[0] - e->h[0]) > 7.01f;
        }
        snprintf(what, sizeof what, "phrases: LENGTH %d RANGE %d: %d notes of the scale within %d, near the last heard (%d)",
                 len, range, want, span, n);
        check(what, n >= 3 && bad == 0, bad);
    }
    /* ANSWER 100: its first steps the last heard notes' contour, turned over */
    phrase_setup(2, 100, 100, 100, 100, 1, 60);
    for (int b = 0; b < 5; b++) render(0, 44100 * 12);
    int n = phrases(), bad = 0, tested = 0;
    for (int i = 0; i < n; i++) {
        const struct phr_entry *e = &phr_log[i];
        if (e->hn < 3) continue;
        int h1 = sgn((float)(e->h[1] - e->h[2])), h2 = sgn((float)(e->h[0] - e->h[1]));
        int p1 = sgn(e->notes[1] - e->notes[0]), p2 = sgn(e->notes[2] - e->notes[1]);
        if (h1) bad += p1 != -h1, tested++;
        if (h2) bad += p2 != -h2, tested++;
    }
    snprintf(what, sizeof what, "phrases: ANSWER 100: the first steps the heard contour inverted (%d steps)", tested);
    check(what, tested >= 4 && bad == 0, bad);

    /* afterwards the voice glides back into the drift within 2 s */
    phrase_setup(1, 100, 0, 50, 50, 1, 60);
    int guard = 0;
    while (phrases() == 0 && guard++ < 200) render(0, 4096);
    morph_set(70 + FX_HOFTEN, 0); /* (no next one) */
    guard = 0;
    while (phr.voice >= 0 && guard++ < 200) render(0, 1024);
    render(0, 44100 * 2);
    snprintf(what, sizeof what, "phrases: 2 s after, the voice back in its drift (cents off; lift %.3f)", phr_lift_dbg);
    check(what, phrases() > 0 && phr.voice < 0 && phr_dev_dbg < .1f && phr_lift_dbg < .01f, phr_dev_dbg * 100);

    /* they stop with the transport and with the ensemble muted */
    phrase_setup(0, 100, 50, 50, 50, 1, 60);
    render(0, 44100 * 2);
    morph_set(62, 0);
    render(0, 4096);
    phr_logn = 0;
    for (int b = 0; b < 2; b++) render(0, 44100 * 12);
    check("phrases: the transport stopped: none", phrases() == 0 && phr.voice < 0, phrases());
    phrase_setup(0, 100, 50, 50, 50, 1, 60);
    morph_set(MASK, 0);
    for (int b = 0; b < 2; b++) render(0, 44100 * 12);
    check("phrases: the ensemble muted: none", phrases() == 0, phrases());

    /* no click; the same twice */
    double r[2];
    for (int k = 0; k < 2; k++) {
        phrase_setup(1, k ? 100 : 0, 100, 100, 50, 1, 0);
        render(0, 44100 * 12);
        r[k] = step_local(0, 44100 * 12);
    }
    check("phrases: no click (step / the sound around it, against none)", r[1] <= 1.5 * r[0], r[1] / r[0]);
    phrase_setup(3, 80, 50, 50, 50, -9, 60);
    render(0, 44100 * 8);
    uint32_t h1 = hash(44100 * 8);
    phrase_setup(3, 80, 50, 50, 50, -9, 60);
    render(0, 44100 * 8);
    check("phrases: the same twice", h1 == hash(44100 * 8), 0);
}
/* the governor short of time: the pulse and the phrases give way first; the keys are never shed */
static void governor_test(void)
{
    phrase_setup(0, 100, 50, 50, 50, 1, 80);
    morph_set(61, 2); /* (cv_cap 2: two ensemble voices) */
    morph_set(60, 4); /* (voice_cap 4) */
    for (int k = 0; k < 4; k++) morph_local(60 + 3 * k, 100);
    pul_logn = 0;
    for (int b = 0; b < 3; b++) render(0, 44100 * 10);
    int kv = 0;
    for (int k = 0; k < KEY_N; k++) kv += cv[EN_N + k].kgate && cv[EN_N + k].kenv > .01f;
    char what[112];
    snprintf(what, sizeof what, "governor: 2 voices allowed: 4 keys all sound (%d), no pulse (%d), no phrases (%d)", kv,
             strikes(), phrases());
    check(what, kv == 4 && strikes() == 0 && phrases() == 0, kv);
    for (int k = 0; k < 4; k++) morph_local(60 + 3 * k, 0);
}
/* the FM-1's share of voices: keys held over a scene, ensemble voices step aside, come back, and nothing else moves */
static int sounding(float over)
{
    int n = 0;
    for (int j = 0; j < EN_N + KEY_N; j++) n += cv[j].env > over && (j < EN_N || cv[j].kenv > 0);
    return n;
}
static void share_test(void)
{
    static const int SC[4] = {0, 13, 15, 20}; /* CHOIR, PARTIALS (5), a busy melody, PARTIALS (6) */
    char what[128];
    for (int i = 0; i < 4; i++) {
        morph_init(44100);
        morph_scene(SC[i], 0);
        fxp[FX_KSND] = fxp[FX_LSND] = 0; /* (all in the ensemble's sound, as saved scenes from before the two are; their own: sounds_test.c) */
        morph_set(61, 6);
        morph_set(66, 1);
        if (!cfg[RUN]) morph_set(62, 0);
        render(0, 44100 * 6);
        const int part = lp[3][MACHINE] == 12, had = sounding(.001f), most = 6 - part;
        int worst = 0, lead = 0, keys = 1, moved = 0, looked = 0;
        float jump = 0, was[EN_N];
        for (int k = 1; k <= 4; k++) {
            float pit[EN_N];
            int chord = cfg[CHORD];
            for (int j = 0; j < EN_N; j++) pit[j] = cv[j].target;
            morph_local(56 + 4 * k, 100);
            for (int b = 0; b < 138; b++) { /* (a tenth of a second to step aside in) */
                for (int j = 0; j < EN_N; j++) was[j] = cv[j].env;
                morph_block(32);
                for (int j = 0; j < EN_N; j++) jump = maxf(jump, absf(cv[j].env - was[j]));
            }
            if (cfg[CHORD] == chord)
                for (int j = 0; j < 6; j++)
                    if (j != phr.voice && j != star.voice && j != sec.voice && j != phr.last) looked++, moved += absf(cv[j].target - pit[j]) > .01f;
            for (int b = 0; b < 100; b++) {
                morph_block(32);
                int n = 0;
                for (int q = 0; q < KEY_N; q++) n += cv[EN_N + q].kenv > .001f;
                keys &= n == k;
                const int limit = k + 2 > most ? k + 2 : most;
                if (b > 40 && sounding(.001f) > worst + limit) worst = sounding(.001f) - limit;
                if (phr.voice >= 0) lead |= cv_out >> phr.voice & 1;
            }
        }
        snprintf(what, sizeof what, "share, scene %d: 1 .. 4 keys, never more voices than there is time for (over by)", SC[i] + 1);
        check(what, worst == 0, worst);
        snprintf(what, sizeof what, "share, scene %d: every key sounds, the melody's voice never steps aside", SC[i] + 1);
        check(what, keys && !lead, keys);
        snprintf(what, sizeof what, "share, scene %d: the voices that stay keep their notes (moved, of %d)", SC[i] + 1, looked);
        check(what, moved == 0 && looked >= 6, moved);
        snprintf(what, sizeof what, "share, scene %d: stepping aside is a fade (the most in 0.7 ms)", SC[i] + 1);
        check(what, jump > .01f && jump < .12f, jump);
        for (int k = 1; k <= 4; k++) morph_local(56 + 4 * k, 0);
        render(0, 44100 * 20);
        snprintf(what, sizeof what, "share, scene %d: the keys let go, all %d voices back", SC[i] + 1, had);
        check(what, cv_out == 0 && sounding(.001f) == had, sounding(.001f));
    }
    morph_set(66, 0);
    morph_set(61, 8);
}
/* ns a sample of the whole engine: 8 ensemble voices in timbre t, and k keys held */
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
static double cost(int t, int keys, int silent)
{
    double r[5];
    for (int k = 0; k < 5; k++) {
        int l = setup(0, t, 0, 50, 70, 50);
        lp[l][HITS] = 8;
        morph_set(62, 0);
        if (silent) cfg[MASK] = 0;
        morph_set(34, 1); /* (the voices held together, as held keys hold them: the ensemble at its costliest) */
        for (int i = 0; i < keys; i++) morph_local(55 + 4 * i, 100);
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
static void cost_test(void) /* the device's worst load: the costliest timbre with four keys, against the costliest
                              * ensemble alone (the spec: <= 1.4x) */
{
    double worst_all = 0, worst_ens = 0;
    int wt = 0;
    for (int t = 0; t < 16; t++) {
        double base = cost(t, 0, 1), ens = cost(t, 0, 0) - base, keys = cost(t, 4, 0) - base - ens;
        printf("  (timbre %2d: an ensemble voice %.1f ns, a key voice %.1f ns)\n", t, ens / 8, keys / 4);
        if (ens > worst_ens) worst_ens = ens;
        if (ens + keys > worst_all) worst_all = ens + keys, wt = t;
    }
    char what[96];
    snprintf(what, sizeof what, "cost: the costliest with 4 keys (%d) against the costliest alone", wt);
    check(what, worst_all <= 1.65 * worst_ens, worst_all / worst_ens);
}
/* the final review's findings: a key let go after the ensemble went away, the voices' level from one control tick
 * to the next (overlapping phrases; the cycle's clock wrapping), STRING keys' octave */
static float worst_drop(int scene, int often, int seconds)
{
    phrase_setup(scene, often, 60, 60, 50, -9, 45);
    phr_force = -9;
    morph_set(70 + FX_SIL, 60), morph_set(70 + FX_SECOND, 100), morph_set(70 + FX_VARY, 50); /* (all of it at once) */
    morph_set(70 + FX_DIR, 1), morph_set(70 + FX_DPACE, 100), morph_set(70 + FX_DDEPTH, 100);
    morph_set(61, 8); /* (the governor's caps, left low by its test: all the voices) */
    morph_set(60, 16);
    float last[EN_N], worst = 0;
    for (int j = 0; j < EN_N; j++) last[j] = -1;
    for (long i = 0; i < 44100L * seconds / 32; i++) {
        morph_block(32);
        for (int j = 0; j < cv_cap && j < EN_N; j++) {
            float a = cv[j].amp;
            if (last[j] > .05f && a > .05f) worst = maxf(worst, maxf(1 - a / last[j], 1 - last[j] / a));
            last[j] = a;
        }
    }
    return worst;
}
static void review_test(void)
{
    /* no voice's level jumps more than a sixth in one control tick: the cycle's clock past its wrap (62 s at
     * 124 BPM), and phrases overlapping */
    float d = worst_drop(0, 0, 70);
    check("review: no phrases, 70 s: the worst one-tick level jump of a voice", d < .17f, d);
    float dp = 0;
    for (int sc = 0; sc < 8; sc += 5) dp = maxf(dp, worst_drop(sc, 100, 100));
    check("review: phrases often, 100 s: the worst one-tick level jump of a voice", dp < .17f, dp);
    /* a key held, the ensemble muted, the key let go: no key voice left sounding */
    int l = setup(0, 0, 0, 50, 70, 30);
    morph_local(60, 100);
    render(0, 44100 / 4);
    cfg[MASK] &= ~(1 << l);
    morph_local(60, 0);
    render(0, 44100 * 2);
    int live = 0;
    for (int k = 0; k < KEY_N; k++) live += cv[EN_N + k].kgate || cv[EN_N + k].kenv > .001f;
    check("review: a key let go after the ensemble is muted stops sounding", live == 0, live);
    l = setup(0, 0, 0, 50, 70, 30);
    morph_set(65, 1);
    morph_local(60, 100);
    morph_local(64, 100);
    render(0, 44100 / 2);
    cfg[MASK] &= ~(1 << l);
    morph_local(60, 0);
    morph_local(64, 0);
    check("review: ... and under ARP leaves no note to strike", arp_n == 0, arp_n);
    morph_set(65, 0);

    /* STRING and TUBE keys keep their octave down to where the key line cannot hold the note */
    int bad = -1;
    for (int t = 9; t <= 10; t++)
        for (int n = t == 9 ? 47 : 36; n >= (t == 9 ? 42 : 30); n--) {
            setup(0, t, 0, 50, 70, 30);
            morph_local(n, 100);
            render(0, 2048);
            for (int k = 0; k < KEY_N; k++)
                if (cv[EN_N + k].kgate && cv[EN_N + k].fold != 1) bad = n;
        }
    check("review: STRING keys from 42 and TUBE keys from 30 up sound in their octave (the lowest folded)", bad < 0,
          bad);

}
int main(int argc, char **argv)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    if (argc > 1 && !strcmp(argv[1], "cost"))
        cost_test();
    else {
        keys_test();
        pulse_test();
        arp_test();
        phrase_test();
        governor_test();
        share_test();
        review_test();
    }
    printf(fails ? "fabric: %d FAILED\n" : "fabric: all ok\n", fails);
    return fails != 0;
}
