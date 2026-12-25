/* waves.inc: WAVES, a sound of its own beside the ensemble (the first core, with the effects): textures and slow events,
 * no voices that drift and meet. Included by core.c. Four scene values: TYPE, LEVEL, MOTION (50 the middle: a quarter
 * .. four times as fast), TONE.
 *   1 OCEAN       surf: two swells of soft low noise, never in step
 *   2 SOLAR WIND  three thin resonances wandering through noise
 *   3 PULSAR      two low pings of different periods, turning round the listener
 *   4 WHISTLERS   long falling glides, now and then, far away in the hall
 *   5 AURORA      six high tones of the chord, each lighting up and going out
 *   6 DEEP FIELD  a sub drone on the root, slowly growling
 *   7 GLASS RAIN  drops on glass, on the scale
 *   8 MAGNETAR    two metal swarms, their partials sliding */
#define WAVES_N 9
static struct {
    int type, n[8];
    uint32_t rng;
    float g, ph[8], a[8], b[8], f[8], d[8], lo[6], bp[6], amp[8], t7[8], t;
} wv;
static float wvb[3][32]; /* left, right, to the hall */
static float wv_rnd(void)
{
    uint32_t x = wv.rng ? wv.rng : 0x9e3779b9u;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    wv.rng = x;
    return (float)(x >> 8) * (1.f / 16777216);
}
/* what it plays by, this block's or (the pipeline) the last's: TYPE, LEVEL, MOTION, TONE, the root, the chord, the scale,
 * playing or not */
static const int *wv_in;
static void waves_read(int *to)
{
    for (int i = 0; i < 4; i++) to[i] = fxp[FX_WAVE + i];
    to[4] = cfg[ROOT], to[5] = cfg[CHORD], to[6] = cfg[SCALE], to[7] = cfg[RUN];
}
static float wv_note(int deg, int octave) /* a tone of the scale over the chord, its frequency a sample */
{
    const int d = wv_in[5] + deg, count = wv_in[6] == 5 ? 5 : 7;
    return cv_frequency(12.f * (octave + d / count) + wv_in[4] + scales[wv_in[6]][d % count]) / sr;
}
static void waves_reset(void)
{
    wv = (__typeof__(wv)){0};
}
static void waves_run(int n) /* the next n (32 at most) samples */
{
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < 32; i++) wvb[c][i] = 0;
    const int type = wv_in[0];
    const float dt = n / (float)sr, want = wv_in[7] && type == wv.type ? wv_in[1] * .01f : 0;
    const float g0 = wv.g, tone = wv_in[3] * .01f, r = cv_exp2((wv_in[2] - 50) * .04f);
    wv.g += (want - wv.g) * clampf(dt / (want > wv.g ? .8f : .25f), 0, 1);
    if (wv.g < .0005f && want == 0) {
        wv.g = 0;
        if (type != wv.type) { /* (the old one gone, the new one from its beginning) */
            const uint32_t keep = wv.rng;
            wv = (__typeof__(wv)){0};
            wv.type = type, wv.rng = keep;
        }
        return;
    }
    const float dg = (wv.g - g0) / n;
    wv.t = wv.t + dt * r > 4096 ? 0 : wv.t + dt * r;
    float *const L = wvb[0], *const R = wvb[1], *const H = wvb[2];
    float send = .5f;
    switch (wv.type) {
    case 1:
        for (int k = 0; k < 2; k++) {
            wv.ph[k] = wrap(wv.ph[k] + dt * r * (k ? .061f : .083f));
            const float x = wv.ph[k], e = x < .35f ? x * x * 8.16f : (1 - x) * (1 - x) * 2.37f;
            const float fc = clampf((90 + (350 + 1700 * tone) * e) * 6.2832f / sr, 0, .5f), a0 = wv.amp[k], a1 = 2.3f * (.12f + .88f * e);
            const float pl = k ? .35f : 1, pr = k ? 1 : .35f;
            wv.amp[k] = a1;
            for (int i = 0; i < n; i++) {
                const float w = 2 * wv_rnd() - 1;
                wv.lo[k] += fc * (w - wv.lo[k]);
                wv.bp[k] += fc * (wv.lo[k] - wv.bp[k]);
                const float z = wv.bp[k] * (a0 + (a1 - a0) * i / n);
                L[i] += z * pl, R[i] += z * pr;
            }
        }
        send = .25f;
        break;
    case 2:
        for (int k = 0; k < 3; k++) {
            const float way = sn(wv.t * (.031f + .013f * k) + k * .37f) + .6f * sn(wv.t * (.083f - .017f * k) + k * .71f);
            const float f = clampf(6.2832f * 260 * (1 + .9f * k) * cv_exp2(1.1f * way + 1.2f * (tone - .5f)) / sr, .002f, .8f);
            const float a0 = wv.amp[k], a1 = .30f * (.35f + .65f * sn(wv.t * (.047f + .019f * k) + k * .29f) * sn(wv.t * .021f + k * .5f + .2f));
            const float pl = 1 - .4f * k, pr = .2f + .4f * k;
            wv.amp[k] = a1;
            for (int i = 0; i < n; i++) {
                const float w = 2 * wv_rnd() - 1;
                wv.lo[k] += f * wv.bp[k];
                wv.bp[k] += f * (w - wv.lo[k] - .035f * wv.bp[k]);
                const float z = wv.bp[k] * (a0 + (a1 - a0) * i / n);
                L[i] += z * pl, R[i] += z * pr;
            }
        }
        send = .6f;
        break;
    case 3:
        for (int k = 0; k < 2; k++) {
            if ((wv.n[k] -= n) <= 0) {
                wv.n[k] = (int)(sr * (k ? 1.93f : 1.4f) / r);
                wv.a[k] = 1;
                wv.f[k] = k ? wv_note(4, 4) : wv_note(0, 3);
                wv.b[k] = wrap(wv.b[k] + (k ? .31f : .19f)); /* (its side) */
            }
            const float dec = 1 - (k ? 4.5f : 3.f) * r / sr, side = .8f * sn(wv.b[k]);
            for (int i = 0; i < n; i++) {
                wv.a[k] *= dec;
                wv.amp[k] += (wv.a[k] - wv.amp[k]) * .006f; /* (up in 4 ms: no click) */
                wv.ph[k] = wrap(wv.ph[k] + wv.f[k] * (1 + .5f * wv.amp[k] * wv.amp[k]));
                const float z = (k ? .13f : .34f) * wv.amp[k] * sn(wv.ph[k] + (.05f + .25f * tone) * wv.amp[k] * sn(2.01f * wv.ph[k]) + 1);
                L[i] += z * (1 - side), R[i] += z * (1 + side);
            }
        }
        break;
    case 4:
        for (int k = 0; k < 4; k++) {
            if ((wv.n[k] -= n) <= 0) {
                wv.n[k] = (int)(sr * (1.2f + 6 * wv_rnd()) / r);
                wv.f[k] = (1500 + 3500 * tone) * (.6f + .8f * wv_rnd()) / sr;
                wv.a[k] = .5f + .5f * wv_rnd();
                wv.b[k] = 1.6f * wv_rnd() - .8f;
                wv.d[k] = 1 - (.5f + 1.1f * wv_rnd()) * r / sr;
            }
            const float end = 240.f / sr;
            for (int i = 0; i < n; i++) {
                wv.f[k] = end + (wv.f[k] - end) * wv.d[k];
                wv.a[k] *= 1 - (1 - wv.d[k]) * .7f;
                wv.amp[k] += (wv.a[k] - wv.amp[k]) * .0008f;
                wv.ph[k] = wrap(wv.ph[k] + wv.f[k]);
                const float z = .19f * wv.amp[k] * sn(wv.ph[k]);
                L[i] += z * (1 - wv.b[k]), R[i] += z * (1 + wv.b[k]);
            }
        }
        send = 1.2f;
        break;
    case 5:
        for (int k = 0; k < 6; k++) {
            static const uint8_t DEG[6] = {0, 4, 7, 9, 11, 14};
            const float x = maxf(0, sn(wv.t * (.043f + .0117f * k) + k * .381f)), shake = 1 + .35f * sn(wv.t * (3.1f + .9f * k));
            const float a0 = wv.amp[k], a1 = .10f * x * x * shake, side = .9f * sn(k * .27f + wv.t * .011f);
            if (x < .01f || wv.f[k] == 0) wv.f[k] = wv_note(DEG[k], 5) * (tone > .5f ? 2 : 1); /* (a new pitch only while dark) */
            wv.amp[k] = a1;
            for (int i = 0; i < n; i++) {
                wv.ph[k] = wrap(wv.ph[k] + wv.f[k]);
                const float z = sn(wv.ph[k]) * (a0 + (a1 - a0) * i / n);
                L[i] += z * (1 - side), R[i] += z * (1 + side);
            }
        }
        send = .9f;
        break;
    case 6: {
        const float f = wv_note(0, 2), ix0 = wv.a[0], ix1 = (.02f + .30f * tone) * (1 + sn(wv.t * .037f)) * (1 + .5f * sn(wv.t * .11f));
        wv.f[0] += (f - wv.f[0]) * (wv.f[0] == 0 ? 1 : .01f);
        wv.a[0] = ix1;
        for (int i = 0; i < n; i++) {
            const float ix = ix0 + (ix1 - ix0) * i / n;
            wv.ph[0] = wrap(wv.ph[0] + wv.f[0]);
            wv.ph[1] = wrap(wv.ph[1] + wv.f[0] * 1.0031f);
            wv.ph[2] = wrap(wv.ph[2] + wv.f[0] * 1.4983f);
            const float m = ix * sn(wv.ph[2]);
            L[i] += .15f * sn(2 * wv.ph[0] + m + 1) + .12f * sn(wv.ph[1]);
            R[i] += .15f * sn(2 * wv.ph[1] - m + 1) + .12f * sn(wv.ph[0]);
        }
        send = .3f;
        break;
    }
    case 7:
        for (int k = 0; k < 7; k++) {
            if ((wv.n[k] -= n) <= 0) { /* a drop: its pitch, how hard, how long */
                wv.n[k] = (int)(sr * (.12f + 2.2f * wv_rnd() * wv_rnd()) / r);
                wv.f[k] = 2 * sn(.5f * minf(wv_note((int)(wv_rnd() * 10), 5 + (wv_rnd() < tone)), .2f));
                wv.a[k] = .08f + .24f * wv_rnd() * wv_rnd();
                wv.d[k] = 1 - (3 + 14 * wv_rnd()) / sr;
                wv.b[k] = 1.8f * wv_rnd() - .9f;
            }
            for (int i = 0; i < n; i++) {
                wv.a[k] *= wv.d[k];
                wv.amp[k] += (wv.a[k] - wv.amp[k]) * .03f; /* (up in a millisecond) */
                if (wv.ph[k] == 0 && wv.g > 0) wv.ph[k] = 1; /* (an oscillator of two multiplies: ph its cosine, ... */
                wv.ph[k] -= wv.f[k] * wv.t7[k];
                wv.t7[k] += wv.f[k] * wv.ph[k]; /* ... t7 its sine) */
                const float z = wv.amp[k] * wv.t7[k];
                L[i] += z * (1 - wv.b[k]), R[i] += z * (1 + wv.b[k]);
            }
            const float e = wv.ph[k] * wv.ph[k] + wv.t7[k] * wv.t7[k] - wv.f[k] * wv.ph[k] * wv.t7[k];
            const float back = e < 1.5f ? 1.5f - .5f * e : 2 / (1 + e);
            wv.ph[k] *= back, wv.t7[k] *= back;
        }
        send = .8f;
        break;
    case 8:
        for (int k = 0; k < 2; k++) {
            const float f = wv_note(k * 4, 3), ratio = 1.41f + .9f * sn(wv.t * (.013f + .007f * k) + k * .4f);
            const float ix0 = wv.b[k], ix1 = (.1f + .9f * tone) * (.5f + .5f * sn(wv.t * (.029f + .011f * k) + .3f * k));
            const float a0 = wv.amp[k], a1 = .27f * (.45f + .55f * sn(wv.t * (.023f + .017f * k) + .1f + .5f * k));
            wv.f[k] += (f - wv.f[k]) * (wv.f[k] == 0 ? 1 : .01f);
            wv.b[k] = ix1, wv.amp[k] = a1;
            for (int i = 0; i < n; i++) {
                const float u = (float)i / n;
                wv.ph[k] = wrap(wv.ph[k] + wv.f[k]);
                wv.ph[2 + k] = wrap(wv.ph[2 + k] + wv.f[k] * ratio);
                const float z = sn(wv.ph[k] + (ix0 + (ix1 - ix0) * u) * sn(wv.ph[2 + k]) + 2) * (a0 + (a1 - a0) * u);
                L[i] += z * (k ? .5f : 1), R[i] += z * (k ? 1 : .5f);
            }
        }
        send = .5f;
        break;
    default: break;
    }
    for (int i = 0; i < n; i++) {
        const float g = g0 + dg * (i + 1);
        L[i] *= g, R[i] *= g;
        H[i] = .5f * (L[i] + R[i]) * send;
    }
}
