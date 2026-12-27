/* app/master.inc: the mastering chain, over everything (the music, the keys, the effects), before the last soft limiter.
 * One for all scenes: it listens and corrects each by what it lacks, so no scene has settings of its own.
 *   balance   four bands (the deep lows, under 110 Hz; between; 800 Hz .. 3.2 kHz; over that), measured over seconds and led to
 *             a darker slope than finished records' 5 dB an octave (Pestana, Ma, Reiss, AES 135, 2013): these are bleeps and grain
 *   harsh     a burst in the upper two bands, over what they are led to, is held within 15 ms
 *   sub       a scene with nothing down there cannot be given it by an EQ: a soft sine on the chord's root (49 .. 92 Hz)
 *             and its octave and twelfth (what a small speaker plays of a bass) fill what is missing, as loud as the music is;
 *             running only
 *   overtones the music's own deep lows, folded: their octave, 90 .. 300 Hz, for the same reason
 *   lows      in the middle: their sides taken out
 *   glue      a slow compressor in the log domain, 2:1, a soft knee, the lows not driving it, a dry part kept
 *   peaks     held under the last limiter's cut
 *   width     over 300 Hz only, and measured too: the music's own sides raised, then, where a scene is nearly all middle, a
 *             scattered copy of the middle added to one side and taken from the other: in mono all of it cancels
 *   warmth    under 800 Hz bent softly: overtones, nearer and fuller (WARMTH; 0, as it comes: none)
 *   REVERB, ECHO  the scenes' own hall and echo (core.c), 50 as each scene has them: less under, more over, where a scene has none too
 *   level     quiet scenes and loud ones brought nearer (8 dB at most), over seconds
 * The measuring rests in silence, in a tail and while an effect is on (it would undo DIVE), and the sub steps back for it. AMOUNT 0: not a sample is changed. */
enum { MA_LOWS, MA_HIGHS, MA_GLUE, MA_AMOUNT, MA_WIDTH, MA_REVERB, MA_ECHO, MA_WARMTH, MA_N };
static int ma_set[MA_N] = {50, 50, 50, 100, 50, 50, 50, 0};
#define MA_SUB 32
#define MA_AP0 113
#define MA_AP1 251
#ifndef MA_TL
#define MA_TL 2.f     /* lows against the middle, dB */
#define MA_TP -11.f    /* 800 Hz .. 3.2 kHz against the middle */
#define MA_TH -21.f    /* over 3.2 kHz against the middle */
#define MA_OVER .7f    /* the overtones of the music's own lows */
#define MA_SUBL .9f    /* the sub, full, against the middle */
#define MA_PEAK .40f   /* the greatest sample (the last limiter, 2.15 times up, bends from .6) */
#define MA_LEVEL -19.5f /* the level led to (before the last limiter) */
#endif
static struct {
    float on;                       /* AMOUNT, gliding */
    float lo[2], md[2], hi[2], l1, l2, o1, o2;     /* the bands' one-pole filters; the deep lows' (two poles, 110 Hz: only measured) */
    float gl, gp, gh, gs, gc;       /* gains now: lows, upper middle, highs, sub, compressor and level */
    float dl, dp, dh, ds, dc;           /* their steps a sample */
    float el, em, ep, eh, eo;           /* energies, these 32 samples */
    float al, am, ap, ah, all, ao;         /* the same over seconds; the loudness's (the lows a quarter) */
    float env, red, lev;            /* the sub's follower, the compressor's reduction (dB), the level's gain (dB) */
    float fp, fh;                   /* the bursts' followers */
    float ph, inc;
    float pk;                       /* the peaks' follower */
    float gw, gx, dw, dx;           /* WIDTH: the sides' gain, the scattered middle's; their steps */
    float sl[2], ml[2], es, ew, as, aw; /* the sides and the middle over 300 Hz (two poles); energies, as above */
    int16_t scat[MA_AP0 + MA_AP1];    /* the scatter: two all-passes, 2.6 and 5.7 ms */
    int a0, a1;
    float hk, ek, wk;               /* REVERB and ECHO, -1 .. 1, WARMTH 0 .. 1, gliding */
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
    const float el = ma.el * k * u, em = ma.em * k * u, ep = ma.ep * k * u, eh = ma.eh * k * u, up = ep + eh, all = el + em + up;
    const float g2 = 1 + ma.gp, g3 = 1 + ma.gh, eo = ma.eo * k * u + g2 * g2 * ep + g3 * g3 * eh; /* (as the bands leave it; the ear's 3 dB more of the upper two) */
    const float es = ma.es * k * u, ew = ma.ew * k * u;
    ma.es = ma.ew = 0;
    ma.el = ma.em = ma.ep = ma.eh = ma.eo = 0;
    if (ma.scene != cfg[SCENE]) ma.scene = cfg[SCENE], ma.fresh = (int)(3.f / dt);
    /* (15 dB under the music's own level is a tail, not music: turned up, it would not fade) */
    if (all > 2e-6f && !pfx.live && (ma.fresh > 0 || all > .03f * ma.all)) { /* (quick for 3 s after a change of scene, then slow) */
        const float a = dt / (ma.fresh > 0 ? .8f : 6.f);
        if (ma.fresh > 0) ma.fresh--;
        /* (one loud note among many soft is not the scene: FELT PIANO's low one, every 16 s, passed for a bass) */
        ma.al += (minf(el, 4 * ma.al + 1e-5f) - ma.al) * a, ma.am += (minf(em, 4 * ma.am + 1e-5f) - ma.am) * a;
        ma.ah += (minf(eh, 4 * ma.ah + 1e-5f) - ma.ah) * a, ma.ap += (minf(ep, 4 * ma.ap + 1e-5f) - ma.ap) * a;
        ma.as += (minf(es, 4 * ma.as + 1e-5f) - ma.as) * a, ma.aw += (minf(ew, 4 * ma.aw + 1e-5f) - ma.aw) * a;
        ma.ao += (eo - ma.ao) * a;
        ma.all += (.25f * el + em + up - ma.all) * a;
    }
    const float mid = ma_db(ma.am), lows = ma_db(ma.al) - mid;
    const float on = ma.on, wantl = MA_TL + (ma_set[MA_LOWS] - 50) * .16f, tilt = (ma_set[MA_HIGHS] - 50) * .16f;
    const float bl = clampf(wantl - lows, -2, 8);
    /* (a burst: what the last 15 ms have over the band's place, half of it) */
    ma.fp += (ep - ma.fp) * dt / (ep > ma.fp ? .008f : .08f), ma.fh += (eh - ma.fh) * dt / (eh > ma.fh ? .005f : .06f);
    const float tp = mid + MA_TP + tilt, th = mid + MA_TH + tilt, sp = clampf(tp - ma_db(ma.ap), -14, 2), sh = clampf(th - ma_db(ma.ah), -16, 1);
    const float bp = sp - clampf(.5f * (ma_db(ma.fp) + sp - tp - 5), 0, 9), bh = sh - clampf(.5f * (ma_db(ma.fh) + sh - th - 5), 0, 12);
    /* the sub: what the shelf cannot bring, against the middle's own movement */
    const float lack = clampf((wantl - lows - 2) * .1f, 0, 1);
    ma.env += (em + .5f * up - ma.env) * dt / (em + .5f * up > ma.env ? .08f : .5f);
    const float sub = cfg[RUN] ? lack * MA_SUBL * ma_gain((ma_set[MA_LOWS] - 50) * .16f) * ma_gain(ma_db(ma.env)) : 0;
    /* the level, then the glue over it */
    const float now = ma_db(eo) + ma.lev, slow = ma_db(ma.ao);
    ma.lev += (clampf((MA_LEVEL - slow) * .8f, -9, 9) - ma.lev) * dt / (ma.fresh > 0 ? .5f : 3.f);
    const float over = now - (MA_LEVEL - 3), knee = 5;
    float red = over < -knee ? 0 : over > knee ? .5f * over : .5f * (over + knee) * (over + knee) / (4 * knee);
    red = minf(red, 12);
    ma.red += (red - ma.red) * dt / (red > ma.red ? .03f : .3f);
    const float glue = ma_set[MA_GLUE] * .01f * 1.4f; /* (50: 70 % of it, the rest dry) */
    const float gc = ma_gain((ma.lev - minf(glue, 1.4f) * (ma.red - 2)) * on);
    ma.dl = (ma_gain(bl * on) - 1 - ma.gl) * k * .05f, ma.dp = (ma_gain(bp * on) - 1 - ma.gp) * k * .12f, ma.dh = (ma_gain(bh * on) - 1 - ma.gh) * k * .15f;
    /* WIDTH 50: the sides led to 5.5 dB under the middle, 100: 1, 0: nothing done */
    const float wm = ma_set[MA_WIDTH] * .01f, wt = -10 + 9 * wm, wa = minf(4 * wm, 1) * on, ws = ma_db(ma.as) - ma_db(ma.aw);
    const float wb = clampf(wt - ws, 0, 6), left = ma_gain(2 * wt) - ma_gain(2 * (ws + wb)); /* (what the sides still lack, a power) */
    ma.dw = ((ma_gain(wb) - 1) * wa - ma.gw) * k * .05f;
    ma.dx = ((left > 1e-4f ? minf(ma_gain(ma_db(left)), .6f) : 0) * wa - ma.gx) * k * .05f;
    ma.ds = (sub * vol * on * (pfx.live ? .3f : 1.f) - ma.gs) * k * .1f, ma.dc = (gc - 1 - ma.gc) * k * .3f;
    /* the chord's root, G1 .. F#2, gliding */
    const int pc = ((cfg[ROOT] + degree(cfg[CHORD])) % 12 + 12) % 12;
    const float inc = hz[31 + (pc + 5) % 12] / sr;
    ma.inc = ma.inc > 0 ? ma.inc + (inc - ma.inc) * dt / .06f : inc;
}
static int ma_begin(void) /* a block: is there anything to do */
{
    if (!ma_set[MA_AMOUNT] && ma.on < .001f) {
        if (ma.on != 0) ma.hk = ma.ek = ma.wk = ma.on = ma.gl = ma.gp = ma.gh = ma.gs = ma.gc = ma.gw = ma.gx = 0;
        return 0;
    }
    if (!(absf(ma.lo[0]) + absf(ma.lo[1]) + absf(ma.md[0]) + absf(ma.md[1]) + absf(ma.hi[0]) + absf(ma.hi[1]) + absf(ma.o2) + absf(ma.sl[1]) + absf(ma.ml[1]) + ma.all + ma.env < 1e4f))
        ma_reset();
    return 1;
}
static void ma_glide(void) /* every 4 samples (the echo's step) */
{
    const float am = ma_set[MA_AMOUNT] * .01f;
    ma.on += (am - ma.on) * .002f;
    ma.hk += ((ma_set[MA_REVERB] - 50) * .02f * am - ma.hk) * .002f;
    ma.ek += ((ma_set[MA_ECHO] - 50) * .02f * am - ma.ek) * .002f;
    ma.wk += (ma_set[MA_WARMTH] * .01f * am - ma.wk) * .002f;
}
static void ma_tick(float *l, float *r, float vol) /* a sample */
{
    const float a = *l, b = *r;
    ma.lo[0] += .0225f * (a - ma.lo[0]), ma.lo[1] += .0225f * (b - ma.lo[1]); /* 160 Hz */
    ma.md[0] += .1077f * (a - ma.md[0]), ma.md[1] += .1077f * (b - ma.md[1]); /* 800 Hz */
    const float m = .5f * (ma.lo[0] + ma.lo[1]), s = (ma.lo[0] - m) * ma.on, ua = a - ma.md[0], ub = b - ma.md[1];
    ma.hi[0] += .3661f * (ua - ma.hi[0]), ma.hi[1] += .3661f * (ub - ma.hi[1]); /* 3.2 kHz */
    const float pa = ma.hi[0], pb = ma.hi[1], ha = ua - pa, hb = ub - pb;
    const float ca = ma.md[0] - ma.lo[0], cb = ma.md[1] - ma.lo[1];
    ma.l1 += .0156f * (.5f * (a + b) - ma.l1), ma.l2 += .0156f * (ma.l1 - ma.l2);
    ma.el += 2 * ma.l2 * ma.l2, ma.em += ca * ca + cb * cb, ma.ep += pa * pa + pb * pb, ma.eh += ha * ha + hb * hb;
    ma.gl += ma.dl, ma.gp += ma.dp, ma.gh += ma.dh, ma.gs += ma.ds, ma.gc += ma.dc;
    const float fold = absf(ma.l2); /* (its octave, and no more of the note itself) */
    ma.o1 += .0128f * (fold - ma.o1), ma.o2 += .042f * (fold - ma.o1 - ma.o2); /* 90 .. 300 Hz */
    float w = ma.gl * m + 2 * MA_OVER * ma.on * (1 + ma.gl) * ma.o2;
    if (ma.gs > 1e-6f) w += ma.gs * (.8f * sn1(ma.ph) + .6f * sn1(wrap(2 * ma.ph)) + .3f * sn1(wrap(3 * ma.ph)));
    ma.ph = wrap(ma.ph + ma.inc);
    const float g = 1 + ma.gc;
    float x = a - s + w + ma.gp * pa + ma.gh * ha, y = b + s + w + ma.gp * pb + ma.gh * hb;
    if (ma.wk > .001f) { /* the warmth: the more the louder, its level given back by the levelling */
        const float d = (1 + 27 * ma.wk) * (1 + ma.gc), u = d * ma.md[0], v = d * ma.md[1], in = minf(20 * ma.wk, 1), k = (1 + .7f * ma.wk) / d, e = .5f * ma.wk; /* (in: from none to 5 without a jump) */
        x += in * (k * (soft(u) + e * u * u / (1 + u * u)) - ma.md[0]), y += in * (k * (soft(v) + e * v * v / (1 + v * v)) - ma.md[1]);
    }
    /* the width */
    const float sd = .5f * (x - y), mi = .5f * (x + y);
    ma.sl[0] += .0418f * (sd - ma.sl[0]), ma.sl[1] += .0418f * (sd - ma.sl[0] - ma.sl[1]);
    ma.ml[0] += .0418f * (mi - ma.ml[0]), ma.ml[1] += .0418f * (mi - ma.ml[0] - ma.ml[1]);
    const float su = sd - ma.sl[0] - ma.sl[1], mu = mi - ma.ml[0] - ma.ml[1];
    ma.es += su * su, ma.ew += mu * mu;
    ma.gw += ma.dw, ma.gx += ma.dx;
    int16_t *const p0 = ma.scat + ma.a0, *const p1 = ma.scat + MA_AP0 + ma.a1;
    const float d0 = (float)*p0 * (1 / 16384.f), d1 = (float)*p1 * (1 / 16384.f);
    const float q0 = mu + .5f * d0, t0 = d0 - .5f * q0, q1 = t0 + .5f * d1, t1 = d1 - .5f * q1;
    *p0 = (int16_t)(clampf(q0, -1.99f, 1.99f) * 16384), *p1 = (int16_t)(clampf(q1, -1.99f, 1.99f) * 16384);
    if (++ma.a0 >= MA_AP0) ma.a0 = 0;
    if (++ma.a1 >= MA_AP1) ma.a1 = 0;
    const float wide = ma.gw * su + ma.gx * t1;
    x += wide, y -= wide;
    ma.eo += x * x + y * y;
    x *= g, y *= g;
    ma.pk = maxf(ma.pk * .9997f, maxf(absf(x), absf(y))); /* (peaks held under what the last limiter bends, not cuts: 75 ms) */
    if (ma.pk > MA_PEAK) {
        const float k = 1 + (MA_PEAK / ma.pk - 1) * ma.on;
        x *= k, y *= k;
    }
    *l = x, *r = y;
    if (++ma.n >= MA_SUB) ma.n = 0, ma_step(vol);
}
