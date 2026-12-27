/* direct.inc: the worlds whose whole picture is in the pool already, a value a pixel at the screen's resolution (the
 * deep zooms' counts; the trails of ATTRACTOR, FLOW, HARMONOGRAPH). No room for a second one, and no need: their rows
 * are coloured as they go to the screen, fast enough to go at the panel's own pace. The colours come from tables made
 * once a picture (in pool.tail), the same colours as morph_row's to a step. Included by core.c (-O2) */
int morph_whole(int world) { return sp_world(world) && !keep_world(world); } /* (its rows go from -20 to 219) */
int morph_direct(int world) { return sp_world(world) || world == 3 || world == 9 || world == 12 || world == 20 || world == 25 || world == 28; }
#define DR_OCT 512 /* (entries an octave of 1 + u, u the count over the counts' spread) */
#define DR_N (8 * DR_OCT)
typedef struct {
    uint16_t c[2][DR_N]; /* the counts' colours; 1: the level's before (a swap's) */
} DeepInk;
typedef struct {
    Ink col[256];
    float k[256];
} TrailInk;
_Static_assert(sizeof(DeepInk) <= sizeof pool.tail && sizeof(TrailInk) <= sizeof pool.tail, "the colours' tables");
static struct {
    uint32_t have[2];   /* the octaves made, a bit each */
    float gain, pal, c; /* the picture's light and palette, as it began */
    uint16_t inside;
} dr;
#define dr_deep ((DeepInk *)(void *)pool.tail)
#define dr_trail ((TrailInk *)(void *)pool.tail)
static void dr_octave(int old, int oct) /* every 4th entry computed, those between blended */
{
    uint16_t *t = &dr_deep->c[old][oct * DR_OCT];
    const float base = (float)(1 << oct), pal = dr.pal - vis_pal;
    uint16_t a = pack(light(deep_ink(base - 1, dr.c, pal), dr.gain));
    for (int i = 0; i < DR_OCT; i += 4) {
        uint16_t b = pack(light(deep_ink(base * (1 + (i + 4) * (1.f / DR_OCT)) - 1, dr.c, pal), dr.gain));
        t[i] = a, t[i + 1] = blk_mix(a, b, 8), t[i + 2] = blk_mix(a, b, 16), t[i + 3] = blk_mix(a, b, 24);
        a = b;
    }
    dr.have[old] |= 1u << oct;
}
/* a picture begins: morph_begin, and its colours */
void morph_direct_begin(int world, int tick, int energy, int color)
{
    morph_begin(world, tick, energy, color);
    if (sp_world(world)) return;
    dr.gain = px_gain, dr.pal = vis_pal, dr.c = bound(color, 0, 100) * .01f;
    if (world == 9 || world == 12 || world == 20) {
        dr.have[0] = dr.have[1] = 0;
        dr.inside = pack(light(deep_inside(dr.c), dr.gain));
        return;
    }
    const float c = .2f * dr.c, h0 = world == 3 ? .25f : .2f, h1 = world == 3 ? .55f : world == 25 ? .5f : .6f;
    const float k0 = world == 25 ? .5f : .6f, k1 = world == 3 ? .9f : world == 25 ? 1.1f : 1.2f;
    for (int i = 0; i < 256; i++) {
        Ink a = fract_palette(h0 + h1 * i * (1.f / 255) + c, cfg[SCENE] & 1);
        if (world == 3) a = mix(a, ink(255, 245, 230), .25f);
        dr_trail->col[i] = light(a, dr.gain);
        dr_trail->k[i] = k0 + k1 * i * (1.f / 255);
    }
}
static void dr_deep_row(int yy, uint16_t *out)
{
    if (!dl.built) {
        for (int x = 0; x < 240; x++) out[x] = 0;
        return;
    }
    /* the bends every 8 pixels, straight between (within a twentieth of a pixel); in 256ths of a pixel */
    int bx[32], by[32];
    const float Y = (yy + 20.5f - 110) / 120;
    for (int i = 0; i <= 30; i++) {
        float X = (i * 8 + .5f - 120) / 120, dx = 0, dy = 0;
        for (int r = 0; r < 4; r++) {
            float ax = X - deep.bend[r][0], ay = Y - deep.bend[r][1], w = 1 / (1 + 8 * (ax * ax + ay * ay));
            dx += w * deep.bend[r][2], dy += w * deep.bend[r][3];
        }
        bx[i] = (int)flr(dx * (120 * 256) + .5f), by[i] = (int)flr(dy * (120 * 256) + .5f);
    }
    const float sc = 1.f / (65536.f * 32), m0 = sc / deep.span, a0 = 1 - (8 + deep.lo) / deep.span;
    const float m1 = sc / deep.ospan, a1 = 1 - (8 + deep.olo) / deep.ospan;
    for (int i = 0; i < 30; i++) {
        int px = bx[i] * 8, py = by[i] * 8;
        const int ex = bx[i + 1] - bx[i], ey = by[i + 1] - by[i];
        for (int x = i * 8; x < i * 8 + 8; x++, px += ex, py += ey) {
            int fx = x * 256 + (px >> 3), fy = yy * 256 + (py >> 3);
            fx = fx < 0 ? 0 : fx > 238 * 256 + 255 ? 238 * 256 + 255 : fx;
            fy = fy < 0 ? 0 : fy > 178 * 256 + 255 ? 178 * 256 + 255 : fy;
            const int sx = fx >> 8, sy = fy >> 8;
            const uint32_t ax = fx & 255, ay = fy & 255;
            const int c0 = dl.ca[sx], c1 = dl.ca[sx + 1], r0 = dl.cb[sy], r1 = dl.cb[sy + 1];
            const uint16_t *R0 = deep_cache[r0], *R1 = deep_cache[r1];
            const uint32_t q00 = R0[c0], q01 = R0[c1], q10 = R1[c0], q11 = R1[c1];
            const int kc = ax < 128 ? c0 : c1, kr = ay < 128 ? r0 : r1;
            uint32_t q;
            deep.px++;
            if (q00 == 0xFFFF || q01 == 0xFFFF || q10 == 0xFFFF || q11 == 0xFFFF) {
                q = deep_cache[kr][kc];
                if (q == 0xFFFF) {
                    deep.inside++;
                    out[x] = dr.inside;
                    continue;
                }
                q <<= 16;
            } else
                q = (q00 * (256 - ax) + q01 * ax) * (256 - ay) + (q10 * (256 - ax) + q11 * ax) * ay;
            const int old = dl.ga[kc] != deep.gen && dl.gb[kr] != deep.gen;
            if (!old && !((x | yy) & 3)) { /* (the colours' range: deep_frame) */
                float mu = q * sc - 8;
                if (mu < deep.mulo) deep.mulo = mu;
                deep.musum += mu;
                deep.mun++;
            }
            union {
                float f;
                int32_t i;
            } v = {old ? q * m1 + a1 : q * m0 + a0};
            int at = (v.i >> 14) - (127 << 9); /* (its octave and its 512th of it) */
            at = v.f <= 1 ? 0 : at >= DR_N ? DR_N - 1 : at;
            if (!(dr.have[old] >> (at >> 9) & 1)) dr_octave(old, at >> 9);
            out[x] = dr_deep->c[old][at];
        }
    }
}
/* a trail pixel: value v, hue h, w how much of it over the dark */
BLK_INL uint16_t dr_px(int v, int h, float w, const float *bg)
{
    const Ink *a = &dr_trail->col[h];
    w = w > 1 ? 1 : w;
    const float n = 1 - w, k = w * dr_trail->k[v];
    return pack(ink(bg[0] * n + a->r * k, bg[1] * n + a->g * k, bg[2] * n + a->b * k));
}
/* the picture's row yy (0 .. 179), in any order */
void morph_direct_row(int yy, int world, uint16_t *out)
{
    if (sp_world(world)) {
        sp_row(yy + 20, out); /* (yy -20 .. 219: the bars' place too) */
        return;
    }
    if (world == 9 || world == 12 || world == 20) {
        dr_deep_row(yy, out);
        return;
    }
    static const float BG[3][3] = {{3, 4, 10}, {4, 5, 10}, {4, 5, 12}};
    const float *b0 = BG[world == 3 ? 0 : world == 25 ? 1 : 2];
    const float bg[3] = {b0[0] * dr.gain, b0[1] * dr.gain, b0[2] * dr.gain};
    const uint16_t dark = pack(ink(bg[0], bg[1], bg[2]));
    const uint8_t *v = world == 3 ? att.v[yy] : world == 25 ? flw.trail[yy] : hgr.v[yy];
    const uint8_t *h = world == 3 ? att.h[yy >> 1] : world == 25 ? flw.hue[yy >> 1] : hgr.h[yy];
    const int half = world != 28, glow = world != 25 && yy > 0 && yy < 179;
    const float wv = (world == 3 ? 1.4f : world == 25 ? 1.6f : 1.3f) / 255, wg = (world == 3 ? .7f : .6f) / 1020;
    for (int x = 0; x < 240; x++) {
        const int g = glow && x > 0 && x < 239 ? v[x - 1] + v[x + 1] + v[x - 240] + v[x + 240] : 0;
        out[x] = v[x] | g ? dr_px(v[x], h[half ? x >> 1 : x], v[x] * wv + g * wg, bg) : dark;
    }
}
