/* tests/sounds_test.c: who plays what. The keys and the lead (the pulse, the phrases) in timbres of their own, the
 * grid layers' sixteen machines, and the scenes' casts: the parts unlike each other, and unlike the next scene's.
 * It includes core.c itself. */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
extern char *getenv(const char *);
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-78s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
#define N (44100 * 6)
static float buf[N];
static float peak;
static void hear(int n)
{
    peak = 0;
    for (int i = 0; i < n; i += 256) {
        morph_block(256);
        const float *a = morph_audio();
        for (int k = 0; k < 256 && i + k < n; k++) {
            buf[i + k] = a[2 * k] + a[2 * k + 1];
            peak = fmaxf(peak, fmaxf(fabsf(a[2 * k]), fabsf(a[2 * k + 1])));
        }
    }
}
static double rms(int from, int n)
{
    double s = 0;
    for (int i = from; i < from + n; i++) s += (double)buf[i] * buf[i];
    return sqrt(s / n);
}
static void dry(int scene)
{
    morph_init(44100);
    morph_scene(scene, 0);
    fxp[FX_WLEVEL] = fxp[HALL_MIX] = fxp[FX_DIR] = 0;
}
static int log2bands(double *f, int n) /* 20 bands of the sound's spectrum, their shares' roots; its strikes' share */
{
    double b[20] = {0}, t = 1e-12, m = 1e-9, d = 0, was = 0;
    for (int fr = 0; fr < 30; fr++) {
        const int at = n / 8 + fr * ((n - n / 8 - 2048) / 30);
        for (int k = 0; k < 40; k++) {
            const double cr = 2 * cos(2 * M_PI * 55 * pow(2, k * .2125) / 44100);
            double s1 = 0, s2 = 0;
            for (int i = 0; i < 2048; i++) {
                const double s0 = buf[at + i] * (.5 - .5 * cos(2 * M_PI * i / 2048)) + cr * s1 - s2;
                s2 = s1, s1 = s0;
            }
            b[k / 2] += s1 * s1 + s2 * s2 - cr * s1 * s2;
        }
    }
    for (int k = 0; k < 20; k++) t += b[k];
    for (int k = 0; k < 20; k++) f[k] = 3 * sqrt(b[k] / t);
    for (int i = 0; i + 441 < n; i += 441) {
        const double q = rms(i, 441);
        m += q, d += q > was ? q - was : 0, was = q;
    }
    f[20] = 12 * d / m;
    return 21;
}
static double apart(const double *a, const double *b)
{
    double s = 0;
    for (int i = 0; i < 21; i++) s += (a[i] - b[i]) * (a[i] - b[i]);
    return sqrt(s);
}
static void keys(void)
{
    static double f[17][21];
    int right = 1;
    double quiet = 9, loud = 0;
    for (int t = 0; t <= 16; t++) {
        dry(0);
        morph_set(RUN, 0);
        morph_set(70 + FX_KSND, t);
        morph_local(60, 100);
        hear(44100 * 2);
        right &= cv_key_timbre == (t ? t - 1 : lp[3][MACHINE]);
        const double r = rms(22050, 44100);
        quiet = fmin(quiet, r), loud = fmax(loud, r);
        log2bands(f[t], 44100 * 2);
    }
    check("KEYS SOUND 0 .. 16: the keys in that timbre (0: the ensemble's)", right, right);
    check("... the loudest over the quietest (dB)", 20 * log10(loud / quiet) < 16, 20 * log10(loud / quiet));
    check("... 0 on CHOIR and 1 (CHOIR) sound the same", apart(f[0], f[1]) < .05, apart(f[0], f[1]));
    /* a timbre turned while keys still ring: the moment of it steps no harder than the
     * same notes struck out of silence (the first 0.4 ms, and into it; the strike's own peak comes at 3 ms) */
    double worst = 0;
    int at = 0;
    for (int t = 1; t <= 16; t++) {
        float st[2] = {0, 0};
        for (int fresh = 0; fresh < 2; fresh++) {
            dry(0);
            morph_set(RUN, 0);
            morph_set(70 + FX_KSND, t == 1 ? 16 : t - 1);
            if (!fresh)
                for (int k = 0; k < 4; k++) morph_local(48 + 5 * k, 100);
            hear(8960); /* (whole blocks) */
            const float last = buf[8959];
            for (int k = 0; k < 4; k++) morph_local(48 + 5 * k, 0);
            morph_set(70 + FX_KSND, t);
            for (int k = 0; k < 4; k++) morph_local(50 + 3 * k + t, 100);
            hear(256);
            for (int i = 0; i < 16; i++) st[fresh] = fmaxf(st[fresh], fabsf(buf[i] - (i ? buf[i - 1] : last)));
        }
        if (st[0] - st[1] > worst) worst = st[0] - st[1], at = t;
    }
    char what[96];
    snprintf(what, sizeof what, "a voice taken from one timbre for another: no click (the step more, into %d)", at);
    check(what, worst < .05, worst);
}
static void lead(void)
{
    /* the pulse and the phrases on key voices of their own, in LEAD SOUND; the hands' voices left alone */
    int struck[KEY_N] = {0}, wrong = 0, stolen = 0, live = 0, sang = 0;
    dry(0);
    cfg[MASK] = 8;
    morph_set(70 + FX_KSND, 2), morph_set(70 + FX_LSND, 11);
    morph_set(70 + FX_PLEVEL, 70), morph_set(70 + FX_PDENS, 100), morph_set(70 + FX_HOFTEN, 100);
    pul_force = 1, phr_force = 1;
    if (!morph_get(RUN)) morph_set(62, 0);
    for (int b = 0; b < 30 * 172; b++) {
        morph_block(256);
        sang += phr.voice >= 0 && phr_lead;
        for (int k = 0; k < KEY_N; k++)
            if (cv[EN_N + k].kenv > .01f) {
                struck[k]++, live++;
                wrong += cv[EN_N + k].ktim != 11 || !cv[EN_N + k].kfab;
            }
    }
    check("LEAD SOUND: the pulse has a voice of its own", struck[KV_PULSE] > 100, struck[KV_PULSE]);
    check("... the phrases another", struck[KV_LEAD] > 50 && sang > 50, struck[KV_LEAD]);
    check("... no other key voice touched", !struck[0] && !struck[2], struck[0] + struck[2]);
    check("... all in the lead's timbre", !wrong && live, wrong);
    for (int k = 0; k < 4; k++) morph_local(60 + 2 * k, 100);
    for (int b = 0; b < 8 * 172; b++) {
        morph_block(256);
        for (int k = 0; k < KEY_N; k++) stolen += !cv[EN_N + k].kgate || cv[EN_N + k].kfab || cv[EN_N + k].ktim != 2;
    }
    check("four keys held: all four stay the hand's, the lead back on the ensemble", !stolen, stolen);
    for (int k = 0; k < 4; k++) morph_local(60 + 2 * k, 0);
    /* on the FM-1: never more voices than there is time for */
    dry(0);
    cfg[MASK] = 8, cv_share = 1, cv_cap = 6, lp[3][HITS] = 8;
    morph_set(70 + FX_LSND, 11), morph_set(70 + FX_PLEVEL, 70), morph_set(70 + FX_HOFTEN, 100);
    if (!morph_get(RUN)) morph_set(62, 0);
    int most = 0, over = 0, least = 99;
    for (int b = 0; b < 30 * 172; b++) {
        if (b % 700 == 300) morph_local(60, 100), morph_local(64, 100);
        if (b % 700 == 500) morph_local(60, 0), morph_local(64, 0);
        morph_block(256);
        int n = 0, own = 0;
        for (int j = 0; j < EN_N + KEY_N; j++) n += j < EN_N ? cv[j].env > .001f : cv[j].kenv > 0;
        for (int j = 0; j < EN_N; j++) own += cv[j].env > .5f;
        over = n > 6 ? over + 1 : 0;
        if (b > 300) most = over > most ? over : most, least = own < least ? own : least;
    }
    check("sharing the time: never over 6 voices for longer than one takes to fade out aside, 55 ms (blocks)", most <= 10, most);
    check("... at least two of the ensemble's stay", least >= 2, least);
    cv_share = 0, pul_force = phr_force = -9;
}
static void machines(void)
{
    static double f[16][21];
    double near = 9;
    int a = 0, b = 0;
    for (int m = 0; m < 16; m++) {
        dry(0);
        cfg[MASK] = 2;
        int *p = lp[1];
        p[MACHINE] = m, p[GEN] = 0, p[LENGTH] = 4, p[HITS] = 1, p[ROTATE] = 0, p[PROB] = 100, p[LEVEL] = 80, p[ATTACK] = 4, p[RELEASE] = 40;
        p[INDEX] = 50, p[RATIO] = 2, p[FEEDBACK] = 30, p[DETUNE] = 10, p[DELAY] = p[REVERB] = 0, p[GATE] = 50, p[OCTAVE] = 2;
        if (!morph_get(RUN)) morph_set(62, 0);
        hear(44100 * 4);
        const double r = rms(44100, 44100 * 3);
        char what[96];
        snprintf(what, sizeof what, "machine %d sounds, and never clips (peak)", m);
        check(what, r > .002 && peak < .95f && r == r, peak);
        log2bands(f[m], 44100 * 4);
        for (int k = 0; k < m; k++)
            if (apart(f[m], f[k]) < near) near = apart(f[m], f[k]), a = k, b = m;
    }
    char what[96];
    snprintf(what, sizeof what, "no two machines alike (the nearest: %d and %d)", a, b);
    check(what, near > .2, near); /* (shares of power: overtones 15 dB down, plain to hear, count for little here) */
    /* every value of the knobs, the lowest and the highest notes: bounded */
    int bad = 0;
    uint32_t seed = 7;
    for (int k = 0; k < 160; k++) {
        dry(k % 24);
        cfg[MASK] = 7;
        for (int l = 0; l < 3; l++) {
            static const uint8_t P[] = {ATTACK, RELEASE, INDEX, FEEDBACK, DETUNE, LFO_RATE, LFO_DEPTH, GATE};
            for (unsigned i = 0; i < sizeof P; i++) seed = seed * 1103515245u + 12345u, morph_layer_set(l, P[i], (seed >> 16) % 101);
            seed = seed * 1103515245u + 12345u;
            morph_layer_set(l, MACHINE, (k + l * 5) % 16), morph_layer_set(l, RATIO, 1 + (seed >> 16) % 8);
            morph_layer_set(l, OCTAVE, (seed >> 20) % 5), morph_layer_set(l, LFO_TARGET, (seed >> 24) % 12);
        }
        if (!morph_get(RUN)) morph_set(62, 0);
        hear(44100);
        bad += !(peak <= 1.001f) || !(rms(0, 44100) >= 0);
    }
    check("any knobs, any register: bounded", !bad && !stat_sick, bad);
}
static void casts(void)
{
    static double f[24][3][21];
    int same = 0, pairs = 0, alike = 0;
    double low = 9;
    for (int s = 0; s < 24; s++) {
        for (int l = 0; l < 3; l++) {
            dry(s);
            cfg[MASK] = 1 << l;
            if (!morph_get(RUN)) morph_set(62, 0);
            hear(N);
            low = fmin(low, rms(0, N));
            log2bands(f[s][l], N);
        }
        for (int l = 0; l < 3; l++)
            for (int k = 0; k < l; k++) alike += apart(f[s][l], f[s][k]) < .5;
        const int d = lp[3][MACHINE] + 1;
        same += !fxp[FX_KSND] || !fxp[FX_LSND] || fxp[FX_KSND] == fxp[FX_LSND] || fxp[FX_KSND] == d || fxp[FX_LSND] == d;
    }
    check("every scene: the keys, the lead and the ensemble three timbres", !same, same);
    check("every scene: A, B and C unlike each other (pairs alike)", !alike, alike);
    check("every part to be heard alone (the quietest, RMS)", low > .003, low);
    for (int l = 0; l < 3; l++)
        for (int s = 0; s < 24; s++)
            for (int k = 0; k < s; k++) pairs += apart(f[s][l], f[k][l]) < .5;
    check("from scene to scene: at most a tenth of the 828 pairs alike (157 of A's 276 were)", pairs <= 82, pairs);
}
/* the keys play the layer selected: a key on A, B, C and D four sounds, in every scene, stopped, the layer on or off */
static void selected(void)
{
    static double f[24][4][21];
    int alike = 0, hang = 0, next = 0, worst = -1;
    double low = 9, high = 0, near = 9, clip = 0;
    for (int s = 0; s < 24; s++) {
        for (int l = 0; l < 4; l++) {
            dry(s);
            if (morph_get(RUN)) morph_set(62, 0);
            cfg[FOCUS] = l;
            morph_local(60, 100);
            hear(44100 * 2);
            const double r = rms(0, 44100);
            if (getenv("SHOW")) printf("   %2d %c machine %2d rms %.4f peak %.2f\n", s + 1, 'A' + l, l < 3 ? lp[l][MACHINE] : fxp[FX_KSND], r, peak);
            low = fmin(low, peak), high = fmax(high, peak), clip = fmax(clip, peak);
            log2bands(f[s][l], 44100 * 2);
            cfg[FOCUS] = (l + 1) & 3; /* (let go with another layer selected: let go all the same) */
            morph_local(60, 0);
            for (int i = 0; i < 16; i++) hang += v[i].manual && v[i].gate != 0;
            for (int i = 0; i < KEY_N; i++) hang += cv[EN_N + i].kgate;
            for (int k = 0; k < l; k++) {
                const double d = apart(f[s][l], f[s][k]);
                alike += d < .4;
                if (getenv("SHOW") && d < .6) printf("   near: %d %c%c %.2f\n", s + 1, 'A' + k, 'A' + l, d);
                if (d < near) near = d, worst = s * 100 + k * 10 + l;
            }
        }
        for (int l = 0; l < 4 && s; l++) next += apart(f[s][l], f[s - 1][l]) < .5;
    }
    /* MIDI the same: two layers playing the channel's notes (MODE 0), one of them selected, in registers far apart */
    int midi = 0;
    for (int l = 0; l < 4; l++) {
        dry(20);
        cfg[FOCUS] = l;
        lp[1][MODE] = 0, cfg[MASK] = 15;
        if (morph_get(RUN)) morph_set(62, 0);
        morph_midi(0x90 | (morph_get(CHAN) & 15), 60, 100), morph_midi(0x90 | (morph_get(CHAN) & 15), 72, 100);
        int on = 0, own = 0;
        for (int i = 0; i < 16; i++) on += v[i].manual && v[i].gate != 0, own += v[i].manual && v[i].gate != 0 && v[i].layer == l;
        for (int i = 0; i < KEY_N; i++) on += cv[EN_N + i].kgate, own += l == 3 && cv[EN_N + i].kgate;
        midi += own != 2;
        morph_midi(0x80 | (morph_get(CHAN) & 15), 60, 0);
        int left = 0;
        for (int i = 0; i < 16; i++) left += v[i].manual && v[i].gate != 0;
        for (int i = 0; i < KEY_N; i++) left += cv[EN_N + i].kgate;
        midi += left * 2 != on;
        morph_midi(0x80 | (morph_get(CHAN) & 15), 72, 0);
        for (int i = 0; i < 16; i++) midi += v[i].manual && v[i].gate != 0;
    }
    check("a MIDI note plays the layer selected, and only it is let go", !midi, midi);
    char what[96];
    snprintf(what, sizeof what, "a key on A, B, C, D: four sounds in every scene (pairs alike; nearest %.2f at %d)", near, worst);
    check(what, !alike, alike);
    check("... another in the next scene (of 92, alike)", next <= 9, next);
    check("... all to be heard (the quietest's peak)", low > .04, low);
    check("... none far over another (dB)", 20 * log10(high / low) < 18, 20 * log10(high / low));
    check("... none clipping", clip < .95, clip);
    check("... let go with another layer selected, none hangs", !hang, hang);
}
int main(void)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    selected();
    keys();
    lead();
    machines();
    casts();
    printf(fails ? "sounds: %d FAILED\n" : "sounds: all ok\n", fails);
    return fails != 0;
}
