/* One shared continuous six-voice ensemble. Uses existing layer parameters,
 * no heap, no sample buffers, no transcendental functions in audio loop. */
typedef struct {
    float p, q, r, inc, pitch, target, lp, hp, burst, env, pan;
    uint32_t rng;
} CVoice;
static CVoice cv[6];
static int cv_layer = -1, cv_override, cv_step = -2;
static uint32_t cv_tick;
static float cv_fraction, cv_phase, cv_cohere, cv_gain, cv_noise;
static void convergence_reset(void)
{
    for (int j = 0; j < 6; j++) {
        cv[j] = (CVoice){0};
        cv[j].rng = 0x9e3779b9u * (j + 1);
        cv[j].pan = (j % 2 ? 1.f : -1.f) * (.16f + .15f * (j / 2));
    }
    cv_layer = -1;
    cv_override = cv_tick = 0;
    cv_step = -2;
    cv_fraction = cv_phase = cv_cohere = cv_gain = cv_noise = 0;
}
static float cv_smooth(float x)
{
    x = clampf(x, 0, 1);
    return x * x * (3 - 2 * x);
}
static float cv_random(CVoice *w)
{
    uint32_t x = w->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return (float)(x & 65535) / 32768.f - 1.f;
}
static float cv_frequency(float n)
{
    int k = bound((int)n, 0, 126);
    float x = clampf(n - k, 0, 1); /* exp2(x/12), cubic approximation */
    return hz[k] * (1 + x * (.057762265f + x * (.00166824f + x * .00003212f)));
}
static float cv_target(int j)
{
    static const int degs[6] = {0, 4, 2, 6, 8, 11};
    static const int centers[6] = {43, 55, 62, 69, 76, 83};
    static const float ji[12] = {0,      11.73f, 3.91f,  15.64f,  -13.69f, -1.96f,
                                 -9.78f, 1.955f, 13.69f, -15.64f, -3.91f,  -11.73f};
    int root = cfg[ROOT] + degree(cfg[CHORD]);
    int iv = degree(cfg[CHORD] + degs[j]) - degree(cfg[CHORD]);
    int n = voiced(48 + root + iv, centers[j], centers[j] - 6, centers[j] + 6);
    return n + ji[(iv % 12 + 12) % 12] * .01f;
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
            for (int j = 0; j < 6; j++) {
                cv[j].pitch = cv_target(j) + ((j % 2) ? 1.8f : -1.6f);
                cv[j].target = cv_target(j);
                cv[j].inc = cv_frequency(cv[j].pitch) / sr;
            }
        } else
            active = -1;
    }
    int on = active >= 0 && active == cv_layer && cfg[RUN] && !(fxmask & (1 << 10));
    cv_gain += ((on ? 1.f : 0.f) - cv_gain) / (1 + sr * (on ? .12f : .18f));
    if (cv_gain < .00001f && !on) {
        cv_gain = 0;
        return;
    }
    if (cv_layer < 0) return;
    int *p = lp[cv_layer];
    if (step != cv_step) {
        cv_step = step;
        cv_fraction = 0;
    } else if (cfg[RUN])
        cv_fraction = clampf(cv_fraction + cfg[BPM] / (15.f * sr), 0, .999f);
    if ((cv_tick++ & 31) == 0) {
        int bars = cap_end ? cap_bars : bound(p[LENGTH], 1, 32);
        int start = cap_end ? cap_end - cap_bars * 16 : 0;
        int pos = step - start;
        if (pos < 0) pos = 0;
        cv_phase = ((pos % (bars * 16)) + cv_fraction) / (bars * 16);
        float hold = .08f + .0032f * p[GATE];
        float arrival = .5f - hold * .5f, depart = .5f + hold * .5f;
        float coherent =
            cv_smooth((cv_phase - (arrival - .22f)) / .22f) * (1 - cv_smooth((cv_phase - depart) / .26f));
        if (!cap_end) {
            if (cfg[NOTE_A]) coherent = (cfg[NOTE_A] - 1) * .01f;
            if (cv_override == 2)
                coherent = 0;
            else if (cv_override == 1 || cfg[FREEZE] || (fxmask & (1 << 4)))
                coherent = 1;
        }
        cv_cohere += (coherent - cv_cohere) * clampf(32.f / (sr * .10f), 0, 1);
        float scatter = 1 - cv_cohere;
        float t = (float)(step % (32 * 16)) + cv_fraction;
        float speed = .045f + p[LFO_RATE] * .003f;
        for (int j = 0; j < 6; j++) {
            CVoice *w = &cv[j];
            w->target = cv_target(j);
            float motion = .67f * sn(t * speed * (.67f + j * .14f) + j * .371f) +
                           .33f * sn(t * speed * .47f * (1 + j * .31f) + j * .713f);
            float bend = (.10f + p[LFO_DEPTH] * .052f) * motion * scatter;
            float desired = w->target + bend;
            float coeff = clampf(32.f / (sr * (.035f + p[DETUNE] * .012f)), 0, 1);
            w->pitch += (desired - w->pitch) * coeff;
            w->inc = cv_frequency(w->pitch) / sr;
            float chance = (.0007f + p[MUTATION] * .00011f) * scatter * scatter * 44100.f / sr;
            if (cv_random(w) * .5f + .5f < chance) w->burst = .45f + .55f * absf(cv_random(w));
        }
    }
    float scatter = 1 - cv_cohere;
    int voices = bound(p[HITS], 2, cv_cap);
    float grit = p[MUTATION] * .01f;
    float bright = (p[INDEX] + cfg[COLOR]) * .005f;
    float level = p[LEVEL] * .01f * cv_gain * (.16f + .11f * cfg[ACT] * .01f) / 3.f;
    float noise_sum = 0;
    for (int j = 0; j < 6; j++) {
        CVoice *w = &cv[j];
        float target = j < voices ? 1.f : 0.f;
        w->env += (target - w->env) / (1 + sr * .08f);
        if (w->env < .00001f) continue;
        w->p = wrap(w->p + w->inc);
        w->q = wrap(w->q + w->inc * (2.f + scatter * (.09f + j * .067f)));
        w->r = wrap(w->r + w->inc * (3.f + scatter * .419f));
        float carrier = sn(w->p + sn(w->q) * (.025f + bright * .075f + scatter * .21f));
        float harmonic = .68f * carrier + .19f * sn(w->p * 2) + .08f * sn(w->p * 3) + .05f * sn(w->p * 4);
        float white = cv_random(w);
        w->lp += (white - w->lp) * (.035f + bright * .07f);
        w->hp += (w->lp - w->hp) * .008f;
        float noise = (w->lp - w->hp) * 2.1f;
        w->burst *= 1.f - 1.f / (sr * (.035f + .12f * grit));
        float metal = sn(w->r + sn(w->q) * .32f) * sn(w->p * 2);
        float texture = (noise * .62f + metal * .38f) * scatter * (.13f + .87f * grit);
        float glitch = w->burst * scatter * (noise * .64f + metal * .36f);
        float tone = harmonic * (.28f + .72f * cv_cohere) * (1 - .60f * w->burst * scatter);
        float z = (tone + texture * .62f + glitch * .65f) * level * w->env;
        float pan = clampf(w->pan + (p[PAN] - 50) * .009f, -.85f, .85f);
        float l = z * (1 - pan), r = z * (1 + pan);
        *L += l;
        *R += r;
        *sl += l * p[DELAY] * .01f;
        *srout += r * p[DELAY] * .01f;
        *rev += z * p[REVERB] * .01f;
        noise_sum += absf(texture) + absf(glitch);
    }
    cv_noise += (clampf(noise_sum / 3.f, 0, 1) - cv_noise) * .001f;
}
