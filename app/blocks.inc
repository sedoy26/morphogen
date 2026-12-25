/* blocks.inc: a whole 240 x 180 picture, drawn off screen in the memory its world leaves free: what the world does not
 * use of the shared pool, and the 22.8 KB after it. Exact where that is enough (87 KB: most worlds). Where it is not,
 * each square of 4 x 4 pixels is kept the smallest way that is right to pic_q (a channel's error, in green's 64
 * steps), and pic_q follows the room, picture by picture: 0 one colour; 1 two colours and two bits a pixel; 2 the same
 * for its upper and lower half apart; 3 every pixel as it is. A band of four rows: 60 squares' two bits, then the
 * squares. Included by core.c (-O2) */
#define BLK_INL static inline __attribute__((always_inline))
BLK_INL uint32_t blk_spread(uint32_t p) { return (p | p << 16) & 0x07E0F81Fu; }
BLK_INL uint16_t blk_mix(uint16_t a, uint16_t b, uint32_t w) /* w of b, /32 */
{
    uint32_t q = ((blk_spread(a) * (32u - w) + blk_spread(b) * w) >> 5) & 0x07E0F81Fu;
    return (uint16_t)(q | q >> 16);
}
BLK_INL int blk_abs(int x) { return x < 0 ? -x : x; }
BLK_INL int blk_diff(uint16_t a, uint16_t b) /* the widest channel's difference, in 64ths */
{
    int r = 2 * blk_abs((a >> 11) - (b >> 11)), g = blk_abs((a >> 5 & 63) - (b >> 5 & 63)), l = 2 * blk_abs((a & 31) - (b & 31));
    return r > g ? (r > l ? r : l) : (g > l ? g : l);
}
BLK_INL int blk_two(const uint16_t *p, int n, uint16_t *ends, uint32_t *idx) /* n pixels as two colours; the error */
{
    uint16_t a = p[0], b;
    int m = 0, worst = 0;
    for (int i = 1; i < n; i++) {
        int d = blk_diff(p[i], p[0]);
        if (d > m) m = d, a = p[i];
    }
    b = a, m = 0;
    for (int i = 0; i < n; i++) {
        int d = blk_diff(p[i], a);
        if (d > m) m = d, b = p[i];
    }
    const uint16_t c1 = blk_mix(a, b, 11), c2 = blk_mix(a, b, 21);
    uint32_t bits = 0;
    for (int i = n - 1; i >= 0; i--) {
        int e = blk_diff(p[i], a), k = 0, d = blk_diff(p[i], c1);
        if (d < e) e = d, k = 1;
        d = blk_diff(p[i], c2);
        if (d < e) e = d, k = 2;
        d = blk_diff(p[i], b);
        if (d < e) e = d, k = 3;
        bits = bits << 2 | (uint32_t)k;
        if (e > worst) worst = e;
    }
    ends[0] = a, ends[1] = b, *idx = bits;
    return worst;
}
/* four rows of 240 pixels to out; q: the error allowed; spare: the half words there are over 4 a square. The end */
PIC_RAM static uint16_t *blk_pack(const uint16_t *px, uint16_t *out, int q, int spare)
{
    uint16_t *head = out;
    out += 8;
    for (int g = 0; g < 60; g += 8) {
        uint32_t modes = 0;
        for (int s = 0; s < 8 && g + s < 60; s++, px += 4) {
            uint16_t p[16];
            uint32_t other = 0;
            for (int i = 0; i < 4; i++) {
                const uint16_t *r = px + i * 240;
                p[4 * i] = r[0], p[4 * i + 1] = r[1], p[4 * i + 2] = r[2], p[4 * i + 3] = r[3];
                other |= (uint32_t)((r[0] ^ px[0]) | (r[1] ^ px[0]) | (r[2] ^ px[0]) | (r[3] ^ px[0]));
            }
            if (!other) {
                *out++ = p[0], spare += 3;
                continue;
            }
            int mode = 3;
            if (q > 0 || spare < 12) {
                uint16_t e[2], f[2], h[2];
                uint32_t b, bu, bl;
                mode = 1;
                if (blk_two(p, 16, e, &b) > q && spare >= 2) {
                    int u = blk_two(p, 8, f, &bu), l = blk_two(p + 8, 8, h, &bl);
                    mode = (u > q || l > q) && spare >= 12 ? 3 : 2;
                }
                if (mode == 1) {
                    out[0] = e[0], out[1] = e[1], out[2] = (uint16_t)b, out[3] = (uint16_t)(b >> 16);
                    out += 4;
                } else if (mode == 2) {
                    out[0] = f[0], out[1] = f[1], out[2] = (uint16_t)bu, out[3] = h[0], out[4] = h[1], out[5] = (uint16_t)bl;
                    out += 6, spare -= 2;
                }
            }
            if (mode == 3) {
                for (int i = 0; i < 16; i++) out[i] = p[i];
                out += 16, spare -= 12;
            }
            modes |= (uint32_t)mode << (2 * s);
        }
        *head++ = (uint16_t)modes;
    }
    return out;
}
/* a pixel's brightness, 0 .. 219: red and blue as they are seen beside green */
static inline __attribute__((always_inline)) int blk_key(uint32_t p) { return (int)((p >> 10 & 62) + (p >> 4 & 126) + (p & 31)); }
/* the lattice's rows u and v (121 pixels each, every other of every other screen row) into two screen rows: the three
 * pixels between four that agree to T, their blend; where they do not, asked for in need (the second row's; the first
 * row's the same but at even x, already there). How many squares ask */
PIC_RAM static int blk_cells(const uint16_t *u, const uint16_t *v, int T, uint16_t *out, uint8_t (*need)[240])
{
    int n = 0, kb = blk_key(u[0]), kd = blk_key(v[0]), hb = (u[0] >> 11) - (u[0] & 31), hd = (v[0] >> 11) - (v[0] & 31);
    const int TK = T * 7 / 4; /* (a grey step of T in the brightness; a turn of the hue: red against blue) */
    for (int i = 0; i < 120; i++, out += 2) {
        const uint16_t a = u[i], b = u[i + 1], c = v[i], d = v[i + 1];
        const int ka = kb, kc = kd, ha = hb, hc = hd;
        kb = blk_key(b), kd = blk_key(d), hb = (b >> 11) - (b & 31), hd = (d >> 11) - (d & 31);
        int lo = ka < kb ? ka : kb, hi = ka < kb ? kb : ka, l2 = ha < hb ? ha : hb, h2 = ha < hb ? hb : ha;
        if (kc < lo) lo = kc;
        if (kc > hi) hi = kc;
        if (kd < lo) lo = kd;
        if (kd > hi) hi = kd;
        if (hc < l2) l2 = hc;
        if (hc > h2) h2 = hc;
        if (hd < l2) l2 = hd;
        if (hd > h2) h2 = hd;
        const int w = hi - lo >= TK || 2 * (h2 - l2) >= T;
        out[0] = a;
        need[0][2 * i] = 0;
        need[0][2 * i + 1] = need[1][2 * i] = need[1][2 * i + 1] = (uint8_t)w;
        n += w;
        if (w) continue;
        if (a == b && a == c && a == d) {
            out[1] = out[240] = out[241] = a;
            continue;
        }
        /* (means of two, a channel's lowest bit dropped first: no carries between them) */
        uint16_t t = (uint16_t)((a & b) + (((a ^ b) & 0xF7DE) >> 1)), m = (uint16_t)((c & d) + (((c ^ d) & 0xF7DE) >> 1));
        out[1] = t;
        out[240] = (uint16_t)((a & c) + (((a ^ c) & 0xF7DE) >> 1));
        out[241] = (uint16_t)((t & m) + (((t ^ m) & 0xF7DE) >> 1));
    }
    return n;
}
/* the picture's buffer: from the end of what the world keeps in the pool to the end of it all */
static uint32_t pic_pos; /* where the next band goes, half words */
static uint8_t pic_q[WORLD_N];
static uint16_t *pic_base(int world, uint32_t *cap)
{
    uint32_t n = 0; /* (bytes) */
    switch (world) {
    case 1: n = sizeof scratch.terrain; break;
    case 2: case 7: n = sizeof scratch.polygons; break;
    case 3: n = sizeof scratch.attractor; break;
    case 5: n = sizeof scratch.nebula; break;
    case 8: n = sizeof scratch.quasi; break;
    case 10: n = sizeof scratch.fractal; break;
    case 11: n = sizeof scratch.hyperbolic; break;
    case 18: n = sizeof scratch.clifford; break;
    case 21: n = sizeof scratch.physarum; break;
    case 22: n = sizeof scratch.cyclic; break;
    case 24: n = sizeof scratch.apollonian; break;
    case 25: n = sizeof scratch.flow; break;
    case 26: n = sizeof scratch.moire; break;
    case 27: n = sizeof scratch.feedback; break;
    case 29: n = sizeof scratch.reaction; break;
    case 30: n = sizeof scratch.chladni; break;
    case 0: case 4: case 6: break; /* (they keep nothing there) */
    default: n = sizeof scratch; break;
    }
    n = (n + 3u) & ~3u;
    *cap = (uint32_t)(sizeof pool - n - quick_size(world)) / 2u;
    return (uint16_t *)(void *)((char *)&pool + n);
}
const uint16_t *morph_pic(int world)
{
    uint32_t cap;
    return pic_base(world, &cap);
}
uint32_t morph_pic_at(void) { return pic_pos; }
static uint16_t blk_la[2][121], blk_band[4 * 240];
static uint8_t blk_need[2][240];
static void blk_lattice(uint16_t *dst, int k, int world, int tick, int energy, int color)
{
    morph_step = 2;
    const uint16_t *p = morph_row(20 + 2 * k, world, tick, energy, color, -1, 0);
    morph_step = 1;
    for (int i = 0; i < 120; i++) dst[i] = p[i];
    dst[120] = dst[119];
}
/* the picture's rows 2k and 2k + 1 (k 0 .. 89, in order); with every second pair, four rows to the
 * picture's buffer. How many pixels were computed */
int morph_pair(int k, int T, int world, int tick, int energy, int color)
{
    uint16_t *b = &blk_band[(k & 1) * 480];
    int px = 480;
    if (world == 2 || world == 7) { /* (drawn as polygons, a row whole whatever is asked of it) */
        for (int r = 0; r < 2; r++) {
            const uint16_t *p = morph_row(20 + 2 * k + r, world, tick, energy, color, -1, 0);
            for (int x = 0; x < 240; x++) b[r * 240 + x] = p[x];
        }
    } else {
        uint16_t *u = blk_la[k & 1], *v = blk_la[~k & 1];
        if (k == 0) blk_lattice(u, 0, world, tick, energy, color);
        if (k < 89) blk_lattice(v, k + 1, world, tick, energy, color);
        else
            for (int i = 0; i < 121; i++) v[i] = u[i];
        int n = ENS_FAR(blk_cells)(u, v, T, b, blk_need);
        for (int r = 0; r < 2 && n; r++) {
            morph_need = blk_need[r];
            const uint16_t *p = morph_row(20 + 2 * k + r, world, tick, energy, color, -1, 0);
            morph_need = 0;
            for (int x = 0; x < 240; x += 2)
                if (blk_need[1][x]) {
                    if (r) b[240 + x] = p[x];
                    b[r * 240 + x + 1] = p[x + 1];
                }
        }
        px = 120 + 3 * n;
    }
    if (k == 0) pic_pos = 0;
    if (k & 1) {
        uint32_t cap;
        uint16_t *base = pic_base(world, &cap);
        int left = 44 - (k >> 1); /* (the bands after this one: 8 + 4 x 60 each at least) */
        int q = pic_q[world];
        pic_pos = (uint32_t)(ENS_FAR(blk_pack)(blk_band, base + pic_pos, q, (int)(cap - pic_pos) - 248 * (left + 1)) - base);
        if (!left) { /* the next picture's error: from how full this one came out */
            if (cap >= 45 * MORPH_BAND) q = 0; /* (room for every pixel as it is) */
            else if (pic_pos > cap - cap / 16) q += 1 + q / 4;
            else if (pic_pos < cap - cap / 6 && q > 0) q--;
            pic_q[world] = (uint8_t)(q > 24 ? 24 : q);
        }
    }
    return px;
}
/* a band's four rows back; swap: their bytes the panel's way round. The next band */
const uint16_t *morph_unpack4(const uint16_t *in, uint16_t *px, int swap)
{
    const uint16_t *head = in;
    in += 8;
    for (int s = 0; s < 60; s++, px += 4) {
        const int mode = head[s >> 3] >> (2 * (s & 7)) & 3;
        if (mode == 0) {
            uint16_t c = *in++;
            if (swap) c = (uint16_t)(c << 8 | c >> 8);
            for (int r = 0; r < 4; r++) px[r * 240] = px[r * 240 + 1] = px[r * 240 + 2] = px[r * 240 + 3] = c;
        } else if (mode == 3) {
            for (int r = 0; r < 4; r++, in += 4)
                for (int x = 0; x < 4; x++) px[r * 240 + x] = swap ? (uint16_t)(in[x] << 8 | in[x] >> 8) : in[x];
        } else
            for (int h = 0; h < mode; h++) { /* (whole, or its halves) */
                uint16_t c[4] = {in[0], blk_mix(in[0], in[1], 11), blk_mix(in[0], in[1], 21), in[1]};
                uint32_t bits = in[2];
                if (mode == 1) bits |= (uint32_t)in[3] << 16;
                in += mode == 1 ? 4 : 3;
                if (swap)
                    for (int k = 0; k < 4; k++) c[k] = (uint16_t)(c[k] << 8 | c[k] >> 8);
                for (int r = h * 2; r < (mode == 1 ? 4 : h * 2 + 2); r++, bits >>= 8) {
                    uint16_t *d = px + r * 240;
                    d[0] = c[bits & 3], d[1] = c[bits >> 2 & 3], d[2] = c[bits >> 4 & 3], d[3] = c[bits >> 6 & 3];
                }
            }
    }
    return in;
}
