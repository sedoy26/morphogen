/* app/perf.inc: the six effects on the buttons (SEL + the first row and HOME), over the finished mix, so that they are
 * heard in every scene, on every layer, on the keys, running or stopped; and what each does to the picture.
 *   DIVE   everything under water: a resonant low-pass that wobbles  the picture ripples
 *   CRUSH  few samples, few levels, fewer and more by sixteenths     the picture in blocks
 *   GATE   chopped in sixteenths, on the beat                        blinds run down the picture
 *   RING   multiplied by a figure of the chord's root and fifth     the picture doubled
 *   WASH   all of it into the echo and the hall, breathing on the beatthe picture smeared
 *   RADIO  a small speaker, driven, its reception coming and going   lines and static
 * Off, not a sample is changed. (The picture's part: perf_pic, graphics.inc) */
enum { PF_DIVE, PF_CRUSH, PF_GATE, PF_RING, PF_WASH, PF_RADIO, PF_N };
static int pf_on; /* bits */
static struct {
    int live;
    float g[PF_N];                  /* how far in each is (about 6 ms) */
    float lp[2][2], sway, cut;      /* DIVE */
    float env, hl[2], hold, keep;       /* CRUSH */
    float ph, len, chop, swell;           /* GATE */
    float rp, rinc;                 /* RING */
    float hp[2][2], lo[2][2];       /* RADIO */
    float tuned, recv;
    int step;
    uint32_t seed;
} pfx;
void morph_perf(int mask) { pf_on = mask & ((1 << PF_N) - 1); }
static void perf_begin(int frames) /* a block */
{
    float most = 0;
    for (int k = 0; k < PF_N; k++) {
        if (!(pf_on >> k & 1) && pfx.g[k] < .0005f) pfx.g[k] = 0;
        most = maxf(most, pfx.g[k]);
    }
    const int was = pfx.live;
    pfx.live = pf_on || most > 0;
    if (!pfx.live) return;
    if (!was || !(absf(pfx.lp[0][0]) + absf(pfx.lp[1][0]) + absf(pfx.lp[0][1]) + absf(pfx.lp[1][1]) < 100)) {
        const float len = pfx.len;
        for (unsigned i = 0; i < sizeof pfx / sizeof(int); i++) ((int *)&pfx)[i] = 0;
        pfx.live = 1, pfx.len = len, pfx.chop = pfx.swell = pfx.recv = 1;
        if (was) for (int k = 0; k < PF_N; k++) pfx.g[k] = (float)(pf_on >> k & 1);
    }
    pfx.len = sr * 15.f / cfg[BPM];
    if (cfg[RUN]) { /* the gate on the music's own sixteenths */
        if (!cfg[EXT]) pfx.ph = (float)(step & 3) * pfx.len + pfx.len - countdown - (float)frames;
        else if (step != pfx.step) pfx.ph = (float)(step & 3) * pfx.len;
        pfx.step = step;
        if (pfx.ph < 0) pfx.ph += 4 * pfx.len;
    }
    pfx.sway += (float)frames / sr * 1.7f;
    if (pfx.sway >= 1) pfx.sway -= 1;
    pfx.cut = 6.2831853f * 240 * cv_exp2(1.7f * sn1(pfx.sway)) / sr; /* (75 .. 780 Hz, 1.7 times a second) */
    const int six = (int)(pfx.ph / pfx.len) & 3; /* (CRUSH's and RING's own figures, a step a sixteenth) */
    static const float TUNED[4] = {1, .3f, .75f, .12f}; /* (RADIO's reception) */
    pfx.tuned = TUNED[(six * 3 + 1) & 3];
    static const uint8_t KEEP[4] = {16, 72, 30, 120}, UP[4] = {0, 7, 12, 19};
    pfx.keep = KEEP[six];
    pfx.rinc = hz[bound(72 + (cfg[ROOT] + degree(cfg[CHORD])) % 12 + UP[six], 0, 127)] / sr;
}
static void perf_tick(float *l, float *r) /* a sample */
{
    float x[2] = {*l, *r};
    for (int k = 0; k < PF_N; k++) pfx.g[k] += ((float)(pf_on >> k & 1) - pfx.g[k]) * .004f;
    if (pfx.g[PF_RING] > 0) {
        const float m = 1.6f * sn1(pfx.rp), g = pfx.g[PF_RING];
        pfx.rp = wrap(pfx.rp + pfx.rinc);
        for (int c = 0; c < 2; c++) x[c] += (x[c] * m - x[c]) * g;
    }
    if (pfx.g[PF_CRUSH] > 0 || pfx.g[PF_RADIO] > 0) {
        const float a = maxf(absf(x[0]), absf(x[1]));
        pfx.env += (a - pfx.env) * (a > pfx.env ? .02f : .0004f);
    }
    if (pfx.g[PF_CRUSH] > 0) {
        const float g = pfx.g[PF_CRUSH];
        if ((pfx.hold += 1) >= pfx.keep) {
            const float q = maxf(pfx.env * .9f, 1e-5f);
            pfx.hold = 0;
            for (int c = 0; c < 2; c++) pfx.hl[c] = q * (float)(int)(x[c] / q + (x[c] < 0 ? -.5f : .5f));
        }
        for (int c = 0; c < 2; c++) x[c] += (.9f * pfx.hl[c] - x[c]) * g;
    }
    if (pfx.g[PF_RADIO] > 0) {
        pfx.seed = pfx.seed * 1664525u + 1013904223u;
        pfx.recv += (pfx.tuned - pfx.recv) * .002f;
        const float hiss = (float)(int32_t)pfx.seed * (1 / 2147483648.f) * pfx.env * .5f, up = .55f / (pfx.env + .02f); /* (as hard driven whatever comes) */
        for (int c = 0; c < 2; c++) {
            float *h = pfx.hp[c], *o = pfx.lo[c];
            h[0] += .15f * (x[c] - h[0]);
            const float a = x[c] - h[0];
            h[1] += .15f * (a - h[1]);
            o[0] += .28f * (up * 6 * (a - h[1]) + hiss * up - o[0]);
            const float d = o[0] / (1 + 3 * absf(o[0]));
            o[1] += .28f * (d - o[1]);
            x[c] += (o[1] * pfx.recv * (pfx.env + .002f) * 6.f - x[c]) * pfx.g[PF_RADIO];
        }
    }
    if (pfx.g[PF_DIVE] > 0)
        for (int c = 0; c < 2; c++) { /* (a state-variable low-pass, resonance about 2.5) */
            float *s = pfx.lp[c];
            s[0] += pfx.cut * s[1];
            s[1] += pfx.cut * (x[c] - s[0] - .32f * s[1]);
            x[c] += (1.05f * s[0] - x[c]) * pfx.g[PF_DIVE];
        }
    if ((pfx.ph += 1) >= 4 * pfx.len) pfx.ph -= 4 * pfx.len;
    if (pfx.g[PF_WASH] > 0) { /* (each beat drawn back, then coming in) */
        const float b = pfx.ph / (4 * pfx.len), to = .12f + 1.25f * b * b * (3 - 2 * b);
        pfx.swell += (to - pfx.swell) * .0012f;
        for (int c = 0; c < 2; c++) x[c] *= 1 + (pfx.swell - 1) * pfx.g[PF_WASH];
    }
    if (pfx.g[PF_GATE] > 0) {
        float in = pfx.ph / pfx.len;
        in -= (float)(int)in;
        pfx.chop += ((in < .5f ? 1.f : .03f) - pfx.chop) * .012f;
        for (int c = 0; c < 2; c++) x[c] *= 1 + (pfx.chop - 1) * pfx.g[PF_GATE];
    }
    *l = x[0], *r = x[1];
}
