/* app/master.inc: the mastering chain, over everything (the music, the keys, the effects), before the last soft limiter.
 * One for all scenes: it listens and corrects each by what it lacks, so no scene has settings of its own.
 *   balance   three bands (the deep lows, under 110 Hz; over 800 Hz; between), measured over seconds and led toward the slope of
 *             finished records: about 5 dB an octave down from 100 Hz to 4 kHz (Pestana, Ma, Reiss, AES 135, 2013)
 *   sub       a scene with nothing down there cannot be given it by an EQ: a soft sine on the chord's root (49 .. 92 Hz)
 *             and a little of its octave (for small speakers) fills what is missing, as loud as the music is; running only
 *   lows      in the middle: their sides taken out
 *   glue      a slow compressor in the log domain, 2:1, a soft knee, the lows not driving it, a dry part kept
 *   peaks     held under the last limiter's cut
 *   level     quiet scenes and loud ones brought nearer (6 dB at most), over seconds
 * The measuring rests in silence, in a tail and while an effect is on (it would undo DIVE), and the sub steps back for it. AMOUNT 0: not a sample is changed. */
enum { MA_LOWS, MA_HIGHS, MA_GLUE, MA_AMOUNT, MA_N };
static int ma_set[MA_N] = {50, 50, 50, 100};
#define MA_SUB 32
#ifndef MA_TL
#define MA_TL 0.f     /* lows against the middle, dB */
#define MA_TH -6.f     /* highs against the middle */
#define MA_SUBL .9f    /* the sub, full, against the middle */
#define MA_PEAK .62f    /* the greatest sample (the last limiter cuts from .75) */
#define MA_LEVEL -20.f /* the level led to (before the last limiter) */
#endif
static struct {
    float on;                       /* AMOUNT, gliding */
    float lo[2], md[2], l1, l2;     /* the bands' one-pole filters; the deep lows' (two poles, 110 Hz: only measured) */
    float gl, gh, gs, gc;           /* gains now: lows, highs, sub, compressor and level */
    float dl, dh, ds, dc;           /* their steps a sample */
    float el, em, eh;               /* energies, these 32 samples */
    float al, am, ah, all;          /* the same over seconds; the loudness's (the lows a quarter) */
    float env, red, lev;            /* the sub's follower, the compressor's reduction (dB), the level's gain (dB) */
    float ph, inc;
    float pk;                       /* the peaks' follower */
    int n, scene, fresh;
} ma;
void morph_master(int i, int v) { if (i >= 0 && i < MA_N) ma_set[i] = bound(v, 0, 100); }
int morph_master_get(int i) { return i >= 0 && i < MA_N ? ma_set[i] : 0; }
static void ma_reset(void)
{
    for (unsigned i = 0; i < sizeof ma / sizeof(int); i++) ((int *)&ma)[i] = 0;
    ma.scene = -1;
}
static float ma_db(float p) /* a power in dB (within .1) */
{
    union {
        float f;
        uint32_t u;
    } x = {p + 1e-12f};
    const int e = (int)(x.u >> 23) - 127;
    x.u = (x.u & 0x7FFFFF) | 0x3F800000;
    return 3.0103f * ((float)e + (-.33582878f * x.f + 2.f) * x.f - 1.65871022f);
}
static float ma_gain(float db) { return cv_exp2(db * .16609640f); }
static void ma_step(float vol) /* every 32 samples: where the gains go next */
{
    const float k = 1.f / MA_SUB, u = 1 / maxf(vol * vol, 1e-4f), dt = MA_SUB / (float)sr; /* (what VOLUME does is no quiet music) */
    const float el = ma.el * k * u, em = ma.em * k * u, eh = ma.eh * k * u, all = el + em + eh;
    ma.el = ma.em = ma.eh = 0;
    if (ma.scene != cfg[SCENE]) ma.scene = cfg[SCENE], ma.fresh = (int)(3.f / dt);
    /* (15 dB under the music's own level is a tail, not music: turned up, it would not fade) */
    if (all > 2e-6f && !pfx.live && (ma.fresh > 0 || all > .03f * ma.all)) { /* (quick for 3 s after a change of scene, then slow) */
        const float a = dt / (ma.fresh > 0 ? .8f : 6.f);
        if (ma.fresh > 0) ma.fresh--;
        /* (one loud note among many soft is not the scene: FELT PIANO's low one, every 16 s, passed for a bass) */
        ma.al += (minf(el, 4 * ma.al + 1e-5f) - ma.al) * a, ma.am += (minf(em, 4 * ma.am + 1e-5f) - ma.am) * a;
        ma.ah += (minf(eh, 4 * ma.ah + 1e-5f) - ma.ah) * a, ma.all += (.25f * el + em + eh - ma.all) * a;
    }
    const float mid = ma_db(ma.am), lows = ma_db(ma.al) - mid, highs = ma_db(ma.ah) - mid;
    const float on = ma.on, wantl = MA_TL + (ma_set[MA_LOWS] - 50) * .16f, wanth = MA_TH + (ma_set[MA_HIGHS] - 50) * .16f;
    const float bl = clampf(wantl - lows, -2, 7), bh = clampf(wanth - highs, -7, 3);
    /* the sub: what the shelf cannot bring, against the middle's own movement */
    const float lack = clampf((wantl - lows - 3) * .1f, 0, 1);
    ma.env += (em + .5f * eh - ma.env) * dt / (em + .5f * eh > ma.env ? .08f : .5f);
    const float sub = cfg[RUN] ? lack * MA_SUBL * ma_gain((ma_set[MA_LOWS] - 50) * .16f) * ma_gain(ma_db(ma.env)) : 0;
    /* the level, then the glue over it */
    const float now = ma_db(.25f * el + em + eh) + ma.lev, slow = ma_db(ma.all);
    ma.lev += (clampf((MA_LEVEL - slow) * .7f, -6, 6) - ma.lev) * dt / (ma.fresh > 0 ? .5f : 3.f);
    const float over = now - (MA_LEVEL - 3), knee = 5;
    float red = over < -knee ? 0 : over > knee ? .5f * over : .5f * (over + knee) * (over + knee) / (4 * knee);
    red = minf(red, 12);
    ma.red += (red - ma.red) * dt / (red > ma.red ? .03f : .3f);
    const float glue = ma_set[MA_GLUE] * .01f * 1.4f; /* (50: 70 % of it, the rest dry) */
    const float gc = ma_gain((ma.lev - minf(glue, 1.4f) * (ma.red - 2)) * on);
    ma.dl = (ma_gain(bl * on) - 1 - ma.gl) * k * .05f, ma.dh = (ma_gain(bh * on) - 1 - ma.gh) * k * .05f;
    ma.ds = (sub * vol * on * (pfx.live ? .3f : 1.f) - ma.gs) * k * .1f, ma.dc = (gc - 1 - ma.gc) * k * .3f;
    /* the chord's root, G1 .. F#2, gliding */
    const int pc = ((cfg[ROOT] + degree(cfg[CHORD])) % 12 + 12) % 12;
    const float inc = hz[31 + (pc + 5) % 12] / sr;
    ma.inc = ma.inc > 0 ? ma.inc + (inc - ma.inc) * dt / .06f : inc;
}
static int ma_begin(void) /* a block: is there anything to do */
{
    if (!ma_set[MA_AMOUNT] && ma.on < .001f) {
        if (ma.on != 0) ma.on = ma.gl = ma.gh = ma.gs = ma.gc = 0;
        return 0;
    }
    if (!(absf(ma.lo[0]) + absf(ma.lo[1]) + absf(ma.md[0]) + absf(ma.md[1]) + ma.all + ma.env < 1e4f))
        ma_reset();
    ma.on += (ma_set[MA_AMOUNT] * .01f - ma.on) * .1f;
    return 1;
}
static void ma_tick(float *l, float *r, float vol) /* a sample */
{
    const float a = *l, b = *r;
    ma.lo[0] += .0225f * (a - ma.lo[0]), ma.lo[1] += .0225f * (b - ma.lo[1]); /* 160 Hz */
    ma.md[0] += .1077f * (a - ma.md[0]), ma.md[1] += .1077f * (b - ma.md[1]); /* 800 Hz */
    const float m = .5f * (ma.lo[0] + ma.lo[1]), s = (ma.lo[0] - m) * ma.on, ha = a - ma.md[0], hb = b - ma.md[1];
    const float ca = ma.md[0] - ma.lo[0], cb = ma.md[1] - ma.lo[1];
    ma.l1 += .0156f * (.5f * (a + b) - ma.l1), ma.l2 += .0156f * (ma.l1 - ma.l2);
    ma.el += 2 * ma.l2 * ma.l2, ma.em += ca * ca + cb * cb, ma.eh += ha * ha + hb * hb;
    ma.gl += ma.dl, ma.gh += ma.dh, ma.gs += ma.ds, ma.gc += ma.dc;
    float w = ma.gl * m;
    if (ma.gs > 1e-6f) w += ma.gs * (sn1(ma.ph) + .3f * sn1(wrap(2 * ma.ph)));
    ma.ph = wrap(ma.ph + ma.inc);
    const float g = 1 + ma.gc;
    float x = (a - s + w + ma.gh * ha) * g, y = (b + s + w + ma.gh * hb) * g;
    ma.pk = maxf(ma.pk * .9997f, maxf(absf(x), absf(y))); /* (peaks held under what the last limiter bends, not cuts: 75 ms) */
    if (ma.pk > MA_PEAK) {
        const float k = 1 + (MA_PEAK / ma.pk - 1) * ma.on;
        x *= k, y *= k;
    }
    *l = x, *r = y;
    if (++ma.n >= MA_SUB) ma.n = 0, ma_step(vol);
}
