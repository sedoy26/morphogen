/* THE ENSEMBLE: up to eight drifting voices that come together on the chord and fall apart again.
 *
 * Each voice is three oscillators (a centre and two unison partners whose spread widens as the voices scatter)
 * through one of eight timbres. Its pitch is continuous (MIDI float): a HOME, the chord tone it was given by voice
 * leading, plus, while the ensemble scatters, a WANDER: a microtonal offset on the tuning's grid, or an excursion to a
 * neighbouring scale tone, chosen afresh every one to three beats and glided to at the voice's own speed. The
 * voices move at different speeds, so between the chords they pass through harmonies of their own: clusters, quarter
 * tones, the harmonic series' 7th and 11th, a neighbour chord, before they meet again on the next chord, in just
 * intonation, and swell together.
 *
 * The cycle (COHERENCE) runs over LENGTH bars: scattered, arriving, held (GATE), departing. Chords come from the
 * harmony (harmony.inc); a chord change while the voices scatter is a voice-led move that each voice makes at its own
 * speed. No heap, no samples, no libm: table sines, polyBLEP saws, Chamberlin state-variable filters.
 *
 * The ensemble layer's parameters (a layer whose GEN is 9 and MODE 1; the first such layer plays):
 *   MACHINE  timbre: 0 CHOIR 1 GLASS 2 ORGAN 3 BOWED 4 VAPOR 5 SHIMMER 6 REED 7 ABYSS
 *   LENGTH   bars per cycle          HITS     voices (2..8, the governor may hold fewer)
 *   GATE     how long they hold      LFO_RATE how fast they wander       LFO_DEPTH how far (up to ~4.5 semitones)
 *   PROB     % of wanders that are excursions to other scale tones (the rest are microtonal)
 *   ROTATE   how far an excursion reaches (scale steps, 1..3)
 *   RANGE    tuning: 1 JUST (free) 2 QUARTER tones 3 SIXTH tones 4 HARMONIC series
 *   RATIO    voicing span (2 .. 5 octaves)   FEEDBACK unison width   DETUNE glide time   INDEX brightness
 *   MUTATION grain (noise bursts while scattered)   ATTACK / RELEASE the voices' breathing
 *   LEVEL PAN DELAY REVERB as any layer */
#define EN_N 8
typedef struct {
    float p, q, r, s;       /* oscillator phases: centre, two unison partners, modulator / sub */
    float inc, pitch, target, wander, wtarget, speed, sway;
    float env, amp, pan, panv;
    float lo1, bp1, lo2, bp2, lp;  /* filter states */
    float f1, f2, fmix, part[3];   /* control-rate: formant coefficients, organ partials */
    float burst;
    float tg, tr, th, t1, t2;      /* the tone filter (TPT state variable): coefficients, states */
    int deg, wait;
    uint32_t rng;
} CVoice;
static CVoice cv[EN_N];
static int cv_layer = -1, cv_override, cv_step = -2, cv_key = -1, cv_assigned;
static uint32_t cv_tick;
static float cv_fraction, cv_phase, cv_cohere, cv_gain, cv_noise;
static float cv_frequency(float n);

static void convergence_reset(void)
{
    for (int j = 0; j < EN_N; j++) {
        cv[j] = (CVoice){0};
        cv[j].rng = 0x9e3779b9u * (uint32_t)(j + 1) + 0x7f4a7c15u;
        cv[j].pan = (j % 2 ? 1.f : -1.f) * (.12f + .09f * (j / 2));
        /* each voice its own speed: some arrive early, some late, and the chords pass through others on the way */
        static const float sp[EN_N] = {1.f, .55f, 1.6f, .8f, 1.25f, .45f, 1.9f, .7f};
        cv[j].speed = sp[j];
        cv[j].part[0] = .5f;
        cv[j].part[1] = .3f;
        cv[j].part[2] = .2f;
    }
    cv_layer = -1;
    cv_override = 0;
    cv_tick = 0;
    cv_step = -2;
    cv_key = -1;
    cv_assigned = 0;
    cv_fraction = cv_phase = cv_cohere = cv_gain = cv_noise = 0;
}
static float cv_smooth(float x)
{
    x = clampf(x, 0, 1);
    return x * x * (3 - 2 * x);
}
static uint32_t cv_bits(CVoice *w)
{
    uint32_t x = w->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return w->rng = x ? x : 1;
}
static float cv_random(CVoice *w) /* -1 .. 1 */
{
    return (float)(cv_bits(w) & 65535) / 32768.f - 1.f;
}
static float cv_frequency(float n)
{
    n = clampf(n, 0, 126.99f);
    int k = (int)n;
    float x = n - k; /* exp2(x/12), cubic approximation */
    return hz[k] * (1 + x * (.057762265f + x * (.00166824f + x * .00003212f)));
}
/* the pitch of an absolute scale degree (0: the key's root, two octaves under middle C's octave) */
static float cv_degpitch(int d)
{
    return 36 + cfg[ROOT] + degree(d);
}
/* just intonation: cents off equal temperament for each interval above the chord's root, in semitones */
static float cv_just(int d)
{
    static const float ji[12] = {0,      .1173f, .0391f, .1564f,  -.1369f, -.0196f,
                                 -.0978f, .0196f, .1369f, -.1564f, -.0391f, -.1173f};
    int iv = ((degree(d) - degree(cfg[CHORD])) % 12 + 12) % 12;
    return ji[iv];
}
/* voice leading: each voice takes the chord tone near where it is and near its own register, the chord's tones
 * shared out so that each sounds before any doubles */
static void cv_assign(int voices, int span, int low)
{
    static const int tones[6] = {0, 2, 4, 6, 8, 10}; /* triad, 7th, 9th, 11th */
    int ntones = 4 + (cfg[COLOR] > 40) + (cfg[COLOR] > 75);
    int count = cfg[SCALE] == 5 ? 5 : 7;
    int used[12] = {0}, taken[128] = {0};
    for (int j = 0; j < voices; j++) {
        CVoice *w = &cv[j];
        float centre = low + span * (j + .5f) / voices;
        int best = 0, found = 0; /* (a degree under the key's root is negative: found says whether one was) */
        float bestscore = 1e9f;
        for (int t = 0; t < ntones; t++)
            for (int o = -1; o < 8; o++) {
                int d = cfg[CHORD] + tones[t] + count * o;
                float n = cv_degpitch(d);
                if (n < low - 1 || n > low + span + 1 || n < 24 || n > 108) continue;
                int pc = ((int)n % 12 + 12) % 12;
                float move = cv_assigned ? absf(n - w->target) : 0;
                float score = .35f * absf(n - centre) + 4.f * used[pc] + (taken[(int)n] ? 9.f : 0) + move +
                              (move > 5 ? 3.f * (move - 5) : 0); /* a voice steps, it does not leap */
                if (score < bestscore) {
                    bestscore = score;
                    best = d;
                    found = 1;
                }
            }
        if (!found) best = cfg[CHORD] + count * (2 + j / 3);
        float n = cv_degpitch(best);
        used[((int)n % 12 + 12) % 12]++;
        taken[bound((int)n, 0, 127)] = 1;
        w->deg = best;
        w->target = n;
        if (!cv_assigned) w->pitch = n + ((j % 2) ? 1.3f : -1.1f); /* the first chord: the voices come in from apart */
    }
    cv_assigned = 1;
}
/* a voice's next wander: an excursion to another scale tone, or a microtonal offset on the tuning's grid */
static void cv_wander(CVoice *w, const int *p, float depth)
{
    float r = cv_random(w) * .5f + .5f;
    if (r * 100 < p[PROB]) {
        int reach = 1 + bound(p[ROTATE], 0, 31) % 3;
        int st = 1 + (int)(cv_bits(w) % (uint32_t)reach);
        if (cv_bits(w) & 1) st = -st;
        w->wtarget = cv_degpitch(w->deg + st) - cv_degpitch(w->deg);
        if (p[RANGE] != 1) w->wtarget += .5f * depth * cv_random(w) / 4.5f; /* and off the grid of 12 */
    } else {
        float a = depth * cv_random(w);
        switch (p[RANGE]) {
        case 2: a = (float)(int)(a * 2 + (a < 0 ? -.5f : .5f)) * .5f; break;    /* quarter tones */
        case 3: a = (float)(int)(a * 3 + (a < 0 ? -.5f : .5f)) / 3.f; break;    /* sixth tones */
        case 4: {                                                               /* the harmonic series' colours */
            static const float h[6] = {-.3118f, .0391f, -.4868f, .4053f, -.1369f, .1564f};
            a = (float)(int)(a * .5f) * 2 + h[cv_bits(w) % 6u];
            break;
        }
        }
        w->wtarget = a;
    }
}
static void convergence_render(float *L, float *R, float *sl, float *srout, float *rev)
{
    int active = -1;
    for (int l = 0; l < 4; l++)
        if ((cfg[MASK] & (1 << l)) && lp[l][GEN] == 9 && lp[l][MODE] == 1) {
            active = l;
            break;
        }
    if (active >= 0 && active != cv_layer) {
        if (cv_gain < .0005f) {
            cv_layer = active;
            cv_assigned = 0;
            cv_key = -1;
        } else
            active = -1;
    }
    int on = active >= 0 && active == cv_layer && cfg[RUN] && !(fxmask & (1 << 10));
    cv_gain += ((on ? 1.f : 0.f) - cv_gain) / (1 + sr * (on ? .25f : .6f));
    if (cv_gain < .00001f && !on) {
        cv_gain = 0;
        return;
    }
    if (cv_layer < 0) return;
    int *p = lp[cv_layer];
    int voices = bound(p[HITS], 2, cv_cap);
    int timbre = bound(p[MACHINE], 0, 15);
    if (step != cv_step) {
        cv_step = step;
        cv_fraction = 0;
    } else if (cfg[RUN])
        cv_fraction = clampf(cv_fraction + cfg[BPM] / (15.f * sr), 0, .999f);
    float scatter = 1 - cv_cohere;
    float bright = clampf((p[INDEX] + cfg[COLOR]) * .005f + .3f * cv_cohere, 0, 1.2f);
    if ((cv_tick++ & 31) == 0) { /* control rate: every 32 samples */
        int span = 18 + 6 * bound(p[RATIO], 1, 8), low = 38 - (timbre == 7 ? 12 : 0);
        int key = cfg[ROOT] * 4096 + cfg[CHORD] * 64 + cfg[SCALE] * 8 + voices + (cfg[COLOR] > 40) * 16 +
                  (cfg[COLOR] > 75) * 32 + span * 65536;
        if (key != cv_key) {
            cv_key = key;
            cv_assign(voices, span, low);
        }
        int bars = cap_end ? cap_bars : bound(p[LENGTH], 1, 32);
        int start = cap_end ? cap_end - cap_bars * 16 : 0;
        int pos = step - start;
        if (pos < 0) pos = 0;
        cv_phase = ((pos % (bars * 16)) + cv_fraction) / (bars * 16);
        float hold = .08f + .0032f * p[GATE];
        float arrival = .5f - hold * .5f, depart = .5f + hold * .5f;
        float coherent =
            cv_smooth((cv_phase - (arrival - .24f)) / .24f) * (1 - cv_smooth((cv_phase - depart) / .30f));
        if (!cap_end) {
            if (cfg[NOTE_A]) coherent = (cfg[NOTE_A] - 1) * .01f;
            if (cv_override == 2)
                coherent = 0;
            else if (cv_override == 1 || cfg[FREEZE] || (fxmask & (1 << 4)))
                coherent = 1;
        }
        /* a held key pulls the voices together onto the chord it plays */
        if (!cap_end)
            for (int i = 0; i < 16; i++)
                if (v[i].manual && v[i].gate) {
                    coherent = maxf(coherent, .95f);
                    break;
                }
        cv_cohere += (coherent - cv_cohere) * clampf(32.f / (sr * .10f), 0, 1);
        scatter = 1 - cv_cohere;
        float t = (float)(step % (32 * 16)) + cv_fraction;
        float rate = .5f + p[LFO_RATE] * .03f;
        float depth = .25f + p[LFO_DEPTH] * .043f;
        int beat = (int)(sr * 60.f / (cfg[BPM] * 32.f));
        float glide = clampf(32.f / (sr * (.05f + p[DETUNE] * .02f)), 0, 1);
        float breathe = .5f + (p[ATTACK] + p[RELEASE]) * .01f;
        for (int j = 0; j < EN_N; j++) {
            CVoice *w = &cv[j];
            if (j >= voices && w->env < .00001f) continue;
            if (--w->wait <= 0) {
                cv_wander(w, p, depth);
                w->wait = (int)(beat * (.6f + 2.4f * (cv_random(w) * .5f + .5f)) / rate) + 1;
            }
            w->wander += (w->wtarget - w->wander) * glide * w->speed * .6f;
            w->sway = sn(t * .02f * rate * (.67f + j * .13f) + j * .371f) * depth * .25f;
            float home = w->target + (p[RANGE] == 1 || p[RANGE] == 4 ? cv_just(w->deg) * cv_cohere : 0);
            float desired = home + scatter * (w->wander + w->sway);
            w->pitch += (desired - w->pitch) * clampf(glide * w->speed * (1 + 3 * cv_cohere), 0, 1);
            float oct = 12.f * (bound(p[OCTAVE], 0, 4) - 2);
            w->inc = cv_frequency(w->pitch + oct + (timbre == 4 ? 12 : 0)) / sr;
            /* the tone filter: CUTOFF, opened by BLOOM as the voices meet, tracking the pitch half way */
            float fnote = 30 + p[CUTOFF] * 1.02f + p[BLOOM] * .42f * (cv_cohere - .4f) + .5f * (w->pitch + oct - 60);
            float fc = minf(cv_frequency(clampf(fnote, 20, 140)), sr * .45f) / sr;
            w->tg = sn(fc * .5f) / maxf(sn(fc * .5f + .25f), .05f);   /* tan(pi fc / sr) */
            w->tr = 2.f - 1.9f * p[RESO] * .01f;                      /* 2R: 2 flat .. .1 ringing */
            w->th = 1.f / (1 + w->tr * w->tg + w->tg * w->tg);
            /* breathing: apart, each voice swells on its own; together, they swell as one */
            float own = .5f + .5f * sn(t * .011f * breathe * (.8f + .31f * j) + j * .618f);
            w->amp = (.55f + .45f * cv_cohere) * (1 - .55f * scatter * own);
            w->panv = clampf(w->pan * (1 + .5f * scatter) + .18f * scatter * sn(t * .007f + j * .29f), -.9f, .9f);
            /* timbre controls: formants for the choir (ah when together, a vowel of its own apart), partials */
            static const float F1[5] = {730, 570, 300, 530, 270}, F2[5] = {1090, 840, 870, 1840, 2290};
            float vw = clampf(scatter * (2.f + 2.f * sn(t * .009f * (.7f + .23f * j) + j * .5f)), 0, 3.999f);
            int vi = (int)vw;
            float vf = vw - vi, k = 6.2831853f / sr;
            w->f1 = clampf((F1[vi] + (F1[vi + 1] - F1[vi]) * vf) * (1 + .15f * bright) * k, .005f, .9f);
            w->f2 = clampf((F2[vi] + (F2[vi + 1] - F2[vi]) * vf) * (1 + .15f * bright) * k, .005f, .9f);
            w->fmix = clampf(cv_frequency(w->pitch) * (2.5f + 9.f * bright) * k, .01f, .95f);
            for (int h = 0; h < 3; h++)
                w->part[h] = (.45f - .1f * h) * (1 + .6f * scatter * sn(t * .013f * (1 + h + j * .2f) + h + j));
            float chance = (.0006f + p[MUTATION] * .0001f) * scatter * scatter * 44100.f / sr;
            if (cv_random(w) * .5f + .5f < chance) w->burst = .4f + .6f * absf(cv_random(w));
        }
    }
    float grit = p[MUTATION] * .01f;
    float width = p[FEEDBACK] * .00055f * (.35f + .65f * scatter);
    float level = p[LEVEL] * .01f * cv_gain * (.30f + .10f * cfg[ACT] * .01f);
    float gainv = level / (1.2f + .35f * voices);
    static const float tg[16] = {1.15f, .85f, .62f, .95f, 1.05f, .75f, .62f, .5f,
                                 .5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f};
    gainv *= tg[timbre];
    float drive = p[DRIVE] * .01f, spread = p[WIDTH] * .0167f;
    int filter = p[CUTOFF] < 100 || p[BLOOM] > 0 || p[RESO] > 0;
    float noise_sum = 0;
    for (int j = 0; j < EN_N; j++) {
        CVoice *w = &cv[j];
        float target = j < voices ? 1.f : 0.f;
        w->env += (target - w->env) / (1 + sr * .12f);
        if (w->env < .00001f) {
            w->env = 0;
            continue;
        }
        float inc = w->inc, i1 = inc * (1 + width), i2 = inc * (1 - width * .93f);
        w->p = wrap(w->p + inc);
        w->q = wrap(w->q + i1);
        w->r = wrap(w->r + i2);
        float z;
        switch (timbre) {
        case 0: { /* CHOIR: three saws, two formants */
            float x = (saw(w->p, inc) + saw(w->q, i1) + saw(w->r, i2)) * .33f;
            w->lo1 += w->f1 * w->bp1;
            w->bp1 += w->f1 * (x - w->lo1 - .16f * w->bp1);
            w->lo2 += w->f2 * w->bp2;
            w->bp2 += w->f2 * (x - w->lo2 - .20f * w->bp2);
            w->lp += .08f * (x - w->lp);
            z = .32f * w->bp1 + .22f * w->bp2 + .45f * w->lp;
            break;
        }
        case 1: { /* GLASS: FM pairs at 7:2, a sub partner; the index opens as they scatter */
            w->s = wrap(w->s + inc * 3.5f);
            float m = sn(w->s), idx = .10f + .45f * bright * (.4f + .6f * scatter);
            z = sn(w->p + idx * m) + .7f * sn(w->q + idx * .6f * m) + .5f * sn(w->r);
            w->lp += .35f * (z - w->lp);
            z = w->lp * .6f;
            break;
        }
        case 2: /* ORGAN: drifting partials on the centre, pure unison partners */
            z = sn(w->p) + w->part[0] * sn(2 * w->p) + w->part[1] * sn(3 * w->p) + w->part[2] * sn(5 * w->p) +
                .55f * (sn(w->q) + sn(w->r));
            z *= .45f;
            break;
        case 3: { /* BOWED: saws and bow noise through a resonant low-pass that follows the pitch */
            uint32_t h = cv_bits(w);
            float x = (saw(w->p, inc) + saw(w->q, i1) + saw(w->r, i2)) * .33f +
                      .10f * ((float)(h & 65535) / 32768.f - 1);
            w->lo1 += w->fmix * w->bp1;
            w->bp1 += w->fmix * (x - w->lo1 - .5f * w->bp1);
            z = w->lo1 * .8f;
            break;
        }
        case 4: { /* VAPOR: noise rung at the pitch (an octave up), a breath of sine under it */
            uint32_t h = cv_bits(w);
            float x = (float)(h & 65535) / 32768.f - 1;
            float f = clampf(w->inc * 6.2831853f, .002f, .9f);
            w->lo1 += f * w->bp1;
            w->bp1 += f * (x - w->lo1 - .025f * w->bp1);
            z = .16f * w->bp1 + .30f * sn(w->r);
            break;
        }
        case 5: /* SHIMMER: octaves and the twelfth, glittering apart */
            z = sn(w->p) + .5f * sn(2 * w->q) + .3f * sn(3 * w->r) * (.5f + .5f * scatter) +
                .22f * sn(4 * w->p) * w->part[0] * 2;
            z *= .55f;
            break;
        case 6: { /* REED: two pulse waves, the width breathing */
            float pw = .5f + .35f * w->part[1];
            float x = saw(w->p, inc) - saw(wrap(w->p + pw), inc) + saw(w->q, i1) - saw(wrap(w->q + pw), i1);
            w->lp += w->fmix * .5f * (x - w->lp);
            z = w->lp * .45f;
            break;
        }
        default: { /* ABYSS: an octave under, the fifth above, saturated */
            w->s = wrap(w->s + i2 * .5f);
            z = soft(1.4f * (sn(w->p) + .9f * sn(w->s) + .3f * sn(3 * w->q) + .2f * sn(2 * w->p + .3f * sn(w->s))));
            break;
        }
        }
        float texture = 0;
        if (w->burst > .0001f) {
            uint32_t h = cv_bits(w);
            texture = w->burst * scatter * ((float)(h & 65535) / 32768.f - 1) * (.15f + .85f * grit);
            w->burst *= 1.f - 1.f / (sr * (.03f + .10f * grit));
        }
        z = z * (1 - .5f * w->burst * scatter) + texture * .5f;
        if (drive > .001f) z = soft(z * (1 + 6.f * drive)) / (1 + 1.6f * drive);
        if (filter) {
            float hp = (z - w->tr * w->t1 - w->tg * w->t1 - w->t2) * w->th;
            float bp = w->tg * hp + w->t1;
            w->t1 = w->tg * hp + bp;
            float lo = w->tg * bp + w->t2;
            w->t2 = w->tg * bp + lo;
            z = lo + .35f * p[RESO] * .01f * bp;
        }
        z *= w->env * w->amp * gainv;
        float pan = clampf(w->panv * spread + (p[PAN] - 50) * .009f, -.95f, .95f);
        float l = z * (1 - pan), r = z * (1 + pan);
        *L += l;
        *R += r;
        *sl += l * p[DELAY] * .01f;
        *srout += r * p[DELAY] * .01f;
        *rev += z * p[REVERB] * .01f;
        noise_sum += absf(texture);
    }
    cv_noise += (clampf(noise_sum, 0, 1) - cv_noise) * .001f;
}
