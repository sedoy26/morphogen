/* Native 240x240 RGB565. Continuous fields, analytic edge filtering,
 * fixed-size geometry caches; no framebuffer and no libm. */
typedef struct {
    float r, g, b;
} Ink;
static Ink ink(float r, float g, float b)
{
    return (Ink){r, g, b};
}
static float vf(float x)
{
    return x < 0 ? -x : x;
}
static float minf(float a, float b)
{
    return a < b ? a : b;
}
static float maxf(float a, float b)
{
    return a > b ? a : b;
}
static float sat(float x)
{
    return minf(1, maxf(0, x));
}
static float flr(float x)
{
    int i = (int)x;
    return (float)(i - (x < i));
}
static float fract(float x)
{
    return x - flr(x);
}
static float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}
static Ink mix(Ink a, Ink b, float t)
{
    return ink(mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t));
}
static Ink light(Ink a, float t)
{
    return ink(a.r * t, a.g * t, a.b * t);
}
static uint16_t pack(Ink a)
{
    return (uint16_t)(((int)(sat(a.r / 255) * 31 + .5f) << 11) | ((int)(sat(a.g / 255) * 63 + .5f) << 5) |
                      (int)(sat(a.b / 255) * 31 + .5f));
}
static Ink unpack(uint16_t c)
{
    return ink((c >> 11) * 255.f / 31, ((c >> 5) & 63) * 255.f / 63, (c & 31) * 255.f / 31);
}
static float vs(float radians)
{
    return sn(radians * .15915494309f);
}
static float vc(float radians)
{
    return sn(radians * .15915494309f + .25f);
}
static float rootf(float x)
{
    if (x <= 0) return 0; /* bounded inputs, fast IEEE seed + Newton */
    union {
        float f;
        uint32_t i;
    } u = {x};
    u.i = (u.i >> 1) + 0x1fc00000u;
    float a = u.f;
    a = .5f * (a + x / a);
    return .5f * (a + x / a);
}
static float anglef(float y, float x)
{
    float ax = vf(x), ay = vf(y);
    float a = minf(ax, ay) / (maxf(ax, ay) + .000001f);
    float b = a * (.785398f + .273f * (1 - a));
    if (ay > ax) b = 1.5707963f - b;
    if (x < 0) b = 3.14159265f - b;
    return y < 0 ? -b : b;
}
static uint32_t vh(int x, int y)
{
    uint32_t q = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    q = (q ^ (q >> 13)) * 1274126177u;
    return q ^ (q >> 16);
}
static float randf(int x, int y)
{
    return (vh(x, y) & 65535) / 65535.f;
}
static float bayer(int x, int y)
{
    static const uint8_t m[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return (m[(y & 3) * 4 + (x & 3)] + .5f) / 16;
}
/* Periodic square wave integrated over a pixel footprint (box filter).
 * Unlike a modulo threshold, unresolved rings approach their mean. */
static float integral(float x)
{
    float k = flr(x);
    return .5f * k + minf(x - k, .5f);
}
static float stripe(float x, float w)
{
    w = maxf(.001f, w);
    return sat((integral(x + w * .5f) - integral(x - w * .5f)) / w);
}
static float linecov(float d, float width, float aa)
{
    return sat((width + aa - vf(d)) / (2 * aa));
}
static Ink bg = {5, 8, 10};
static void blendpx(int x, Ink c, float a)
{
    if (x >= 0 && x < 240 && a > 0) row[x] = pack(mix(unpack(row[x]), c, sat(a)));
}
static void clearrow(Ink c)
{
    uint16_t q = pack(c);
    for (int x = 0; x < 240; x++) row[x] = q;
}
/* Thin vector segments, subpixel distance filter. Cached once per frame. */
typedef struct {
    float x0, y0, x1, y1;
    Ink c;
    float w;
} Seg;
static int nseg;
typedef struct {
    float x[4], y[4], z;
    Ink c;
    int outline;
    uint8_t shade[4];
} Quad;
#define TD 40
#define TX 121
static union {
    Seg segments[512];
    Quad polygons[336];
    uint8_t terrain[TD][TX];
    uint8_t fractal[14400];
} scratch MORPH_POOL;
#define segs scratch.segments
#define quads scratch.polygons
#define heights scratch.terrain
static void seg(float x, float y, float a, float b, Ink c, float w)
{
    if (nseg < 512) segs[nseg++] = (Seg){x, y, a, b, c, w};
}
static void drawseg(int y, Seg *s)
{
    float w = s->w + 1;
    if (y + .5f < minf(s->y0, s->y1) - w || y + .5f > maxf(s->y0, s->y1) + w) return;
    float dx = s->x1 - s->x0, dy = s->y1 - s->y0, dd = dx * dx + dy * dy + .0001f;
    float low = minf(s->x0, s->x1), hi = maxf(s->x0, s->x1);
    if (vf(dy) > .001f) {
        float p = sat((y + .5f - w - s->y0) / dy), q = sat((y + .5f + w - s->y0) / dy);
        low = minf(s->x0 + p * dx, s->x0 + q * dx);
        hi = maxf(s->x0 + p * dx, s->x0 + q * dx);
    }
    int a = bound((int)flr(low - w), 0, 239), b = bound((int)(hi + w), 0, 239);
    for (int x = a; x <= b; x++) {
        float u = x + .5f - s->x0, v = y + .5f - s->y0, k = sat((u * dx + v * dy) / dd);
        float d = rootf((u - k * dx) * (u - k * dx) + (v - k * dy) * (v - k * dy));
        blendpx(x, s->c, sat(s->w + .5f - d));
    }
}
/* Perspective checker tunnel: inverse polar texture mapping, smoothly curved
 * centreline, analytic footprint filtering and distance fog. */
static Ink tunnel(float x, float y, float t, float e, float c)
{
    float X = x - 120 - (10 + 16 * c) * vs(y * .016f + t * .33f),
          Y = y - 120 - (7 + 12 * c) * vc(x * .018f - t * .27f);
    float r = rootf(X * X + Y * Y + 12);
    float a = anglef(Y, X);
    float z = (132 + 26 * e) / r;
    float u = a * 1.90986f + .30f * z + .22f * vs(z * .65f + t * .42f) + t * .13f;
    float v = z * 2.15f - t * .48f;
    float fwU = (1.95f + .45f * z) / r, fwV = 310.f / (r * r);
    float p = stripe(u, fwU), q = stripe(v, fwV);
    float ch = p + q - 2 * p * q;
    float band = fract(v / 3 + .21f);
    float red = sat((.38f - band) * 24) * sat(band * 24);
    Ink pale = mix(ink(241, 233, 206), ink(246, 55, 26), red);
    Ink col = mix(ink(13, 17, 19), pale, ch);
    float fog = sat((r - 5) / 48);
    float lit = (.43f + .57f * fog) * (.74f + .26f * vc(a - 1.1f));
    float seam = (1 - linecov(fract(v) - .5f, .46f, maxf(.015f, fwV * .5f))) * .13f;
    col = light(col, lit + seam);
    return mix(ink(5, 7, 9), col, fog);
}
/* Terrain: a true projected height field. 40 depth slices, 120 sampled columns.
 * Near surfaces occlude far surfaces; per-slice slope lighting and atmospheric fog. */

static float heightfield(float x, float z, float e)
{
    float broad = vs(x * .42f + z * .17f) + .67f * vc(x * .83f - z * .28f) + .36f * vs(x * 1.9f + z * .49f) +
                  .15f * vc(x * 3.1f - z * .8f);
    float ridge = 2.2f * vf(broad) + .24f * vs(x * 6.4f + z * 2.1f);
    return .3f + ridge * (.65f + .45f * e);
}
static void terrainprep(float t, float e)
{
    for (int j = 0; j < TD; j++) {
        float z = .48f + j * .115f + j * j * .0028f;
        for (int x = 0; x < TX; x++) {
            float u = (x * 2 - 120) * z / 96.f;
            float h = heightfield(u, z + t * .42f, e);
            float sy = 91 + (118 - 25 * h) / z;
            heights[j][x] = (uint8_t)bound((int)(sy + .5f), 42, 239);
        }
    }
}
static Ink terrain(int x, int y, float t, float e)
{
    float X = x - 120.f, Y = y - 77.f;
    float sx = x - 156.f, sy = y - 65.f;
    float rr = rootf(sx * sx + sy * sy);
    Ink sky = mix(ink(4, 9, 20), ink(30, 18, 38), sat(y / 130.f));
    if (y < 120) {
        float star = randf(x, y);
        if (star > .996f) sky = mix(sky, ink(210, 205, 177), .7f);
        float glow = sat(1 - rr / 66);
        sky = mix(sky, ink(78, 28, 44), glow * glow * .55f);
        float a = sat(46.4f - rr);
        Ink sun = mix(ink(255, 215, 100), ink(239, 58, 39), sat((y - 28) / 87.f));
        if (y > 64 && ((y - 64) % 7) < (y - 64) / 19) a *= .05f;
        sky = mix(sky, sun, a);
    }
    float ridge = 102 - 27 * vf(vs(x * .019f + t * .05f) + .53f * vc(x * .052f - .4f)) - 5 * vs(x * .11f);
    if (y > ridge) sky = mix(sky, ink(14, 32, 41), sat(y - ridge + .5f));
    int i = x >> 1;
    float u = (x & 1) * .5f;
    for (int j = 0; j < TD; j++) {
        float h = mixf(heights[j][i], heights[j][i + 1], u);
        if (y + .5f >= h) {
            float near = 1 - j / (float)TD;
            float slope = (float)heights[j][i + 1] - heights[j][i];
            float dz = j + 1 < TD ? (float)heights[j + 1][i] - heights[j][i] : 0;
            float l = sat(.49f - slope * .085f + dz * .045f);
            Ink far = ink(22, 52, 61), dark = ink(3, 19, 21), bright = ink(57, 182, 133);
            Ink ground = mix(far, mix(dark, bright, l * .7f), near);
            float edge = sat(1.35f - (y + .5f - h));
            float grid = (x % ((j < 10) ? 6 : 4) == 0) ? .09f * edge : 0;
            float grain = bayer(x, y);
            float tex = randf(x / 2 + (int)(t * 3), y / 2 + j * 13);
            if (grain < l * .48f) ground = mix(ground, bright, (.07f + .21f * tex) * near);
            ground = mix(ground, mix(ink(45, 99, 102), ink(100, 224, 153), near), edge * (.5f + .45f * near) + grid);
            return mix(sky, ground, sat(y + .5f - h + .5f));
        }
    }
    return sky;
}
/* Structure: perspective-projected solid frame sculptures; face painter order,
 * Lambert-like face shading, analytic scanline polygon edges. */
typedef struct {
    float x, y, z;
} V3;
static int nq;
static V3 rot(V3 a, float x, float y, float z)
{
    float c = vc(x), s = vs(x), q = a.y * c - a.z * s;
    a.z = a.y * s + a.z * c;
    a.y = q;
    c = vc(y);
    s = vs(y);
    q = a.x * c + a.z * s;
    a.z = -a.x * s + a.z * c;
    a.x = q;
    c = vc(z);
    s = vs(z);
    q = a.x * c - a.y * s;
    a.y = a.x * s + a.y * c;
    a.x = q;
    return a;
}
static V3 cross(V3 a, V3 b)
{
    return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static V3 sub(V3 a, V3 b)
{
    return (V3){a.x - b.x, a.y - b.y, a.z - b.z};
}
static void quadadd(Quad q)
{
    if (nq >= 336) return;
    int n = nq++;
    while (n > 0 && quads[n - 1].z < q.z) {
        quads[n] = quads[n - 1];
        n--;
    }
    quads[n] = q;
}
static void box3(float x, float y, float z, float sx, float sy, float sz, float ax, float ay, float az, float t,
                 Ink c)
{
    V3 p[8];
    for (int i = 0; i < 8; i++) {
        V3 a = {x + ((i & 1) ? sx : -sx), y + ((i & 2) ? sy : -sy), z + ((i & 4) ? sz : -sz)};
        p[i] = rot(rot(a, ax, ay, az), .42f + .18f * vs(t * .25f), .58f + t * .16f, -.21f);
    }
    static const uint8_t faces[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 4, 6, 2},
                                        {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}};
    for (int j = 0; j < 6; j++) {
        V3 a = p[faces[j][0]], b = p[faces[j][1]], d = p[faces[j][2]];
        V3 n = cross(sub(b, a), sub(d, a));
        float len = rootf(n.x * n.x + n.y * n.y + n.z * n.z);
        if (len < .01f) continue;
        n.x /= len;
        n.y /= len;
        n.z /= len;
        if (n.x * a.x + n.y * a.y + n.z * (a.z + 340) > 0) continue;
        Quad q = {0};
        float l = sat(-.52f * n.x - .68f * n.y - .52f * n.z);
        q.c = light(c, .25f + .75f * l);
        q.outline = 1;
        for (int k = 0; k < 4; k++) {
            V3 v = p[faces[j][k]];
            float scale = 295 / (340 + v.z);
            q.x[k] = 120 + scale * v.x;
            q.y[k] = 120 + scale * v.y;
            q.z += v.z * .25f;
        }
        quadadd(q);
    }
}
static void frame3(float r, float w, float ax, float ay, float az, float t, Ink c)
{
    box3(0, -r + w / 2, 0, r, w / 2, w / 2, ax, ay, az, t, c);
    box3(0, r - w / 2, 0, r, w / 2, w / 2, ax, ay, az, t, c);
    box3(-r + w / 2, 0, 0, w / 2, r - w, w / 2, ax, ay, az, t, c);
    box3(r - w / 2, 0, 0, w / 2, r - w, w / 2, ax, ay, az, t, c);
}
/* 2:3 torus knot swept by a circular section. Face normals and depth lighting. */
static V3 unit3(V3 p)
{
    float d = rootf(p.x * p.x + p.y * p.y + p.z * p.z);
    if (d < .0001f) return (V3){1, 0, 0};
    return (V3){p.x / d, p.y / d, p.z / d};
}
static V3 knot(float u)
{
    float r = 58 + 24 * vc(3 * u);
    return (V3){r * vc(2 * u), r * vs(2 * u), 24 * vs(3 * u)};
}
static void knotr(float u, float t, float e, V3 *p)
{
    V3 center = knot(u), tan = unit3(sub(knot(u + .002f), knot(u - .002f)));
    V3 side = unit3(cross(tan, (V3){0, 0, 1})), up = unit3(cross(side, tan));
    float r = 12 + 4 * e + 2 * vs(6 * u + t * .36f);
    for (int k = 0; k < 10; k++) {
        float a = k * .62831853f + u;
        V3 q = {center.x + r * (side.x * vc(a) + up.x * vs(a)), center.y + r * (side.y * vc(a) + up.y * vs(a)),
                center.z + r * (side.z * vc(a) + up.z * vs(a))};
        p[k] = rot(q, .55f + .25f * vs(t * .19f), .4f + t * .18f, -.2f + t * .06f);
    }
}
static void structureprep(float t, float e)
{
    nq = 0;
    V3 a[10], b[10];
    knotr(0, t, e, a);
    for (int i = 0; i < 60; i++) {
        knotr((i + 1) * 6.283185307f / 60, t, e, b);
        for (int k = 0; k < 10; k++) {
            int j = (k + 1) % 10;
            V3 p[4] = {a[k], b[k], b[j], a[j]};
            V3 n = unit3(cross(sub(p[1], p[0]), sub(p[3], p[0]))); /* normal outward check via center */
            V3 ct =
                rot(knot((i + .5f) * 6.283185307f / 60), .55f + .25f * vs(t * .19f), .4f + t * .18f, -.2f + t * .06f);
            V3 outward = sub(p[0], ct);
            if (n.x * outward.x + n.y * outward.y + n.z * outward.z < 0) {
                n.x = -n.x;
                n.y = -n.y;
                n.z = -n.z;
            }
            if (n.x * p[0].x + n.y * p[0].y + n.z * (p[0].z + 330) > 0) continue;
            float diffuse = sat(-.52f * n.x - .65f * n.y - .55f * n.z);
            float rim = (1 - vf(n.z));
            float spec = sat(-.32f * n.x - .42f * n.y - .85f * n.z);
            spec *= spec;
            spec *= spec;
            spec *= spec;
            float u = (i + .5f) / 60;
            Ink metal = mix(ink(28, 128, 139), ink(220, 154, 73), .5f + .5f * vs(u * 18.84956f + t * .08f));
            Ink col = mix(ink(9, 15, 28), metal, .24f + .76f * diffuse);
            col = mix(col, ink(235, 249, 235), .7f * spec);
            col = mix(col, ink(64, 100, 155), rim * .14f);
            Quad q = {0};
            q.c = mix(ink(12, 21, 32), metal, .92f);
            q.outline = 3;
            for (int z = 0; z < 4; z++) {
                float sc = 350 / (330 + p[z].z);
                q.x[z] = 120 + sc * p[z].x;
                q.y[z] = 120 + sc * p[z].y;
                q.z += p[z].z * .25f;
                V3 cc = rot(knot((i + (z == 1 || z == 2)) * 6.283185307f / 60), .55f + .25f * vs(t * .19f),
                            .4f + t * .18f, -.2f + t * .06f);
                V3 nn = unit3(sub(p[z], cc));
                float l = sat(-.52f * nn.x - .65f * nn.y - .55f * nn.z);
                float h = sat(-.32f * nn.x - .42f * nn.y - .85f * nn.z);
                h *= h;
                h *= h;
                h *= h;
                q.shade[z] = (uint8_t)(sat(.17f + .66f * l + .17f * h) * 255);
            }
            quadadd(q);
        }
        for (int k = 0; k < 10; k++) a[k] = b[k];
    }
}

static void polygonrow(int y, Quad *q)
{
    float xx[4], ss[4], yy = y + .5f;
    int n = 0;
    for (int j = 0; j < 4; j++) {
        int k = (j + 1) & 3;
        float a = q->y[j], b = q->y[k];
        if ((a <= yy && b > yy) || (b <= yy && a > yy)) {
            float t = (yy - a) / (b - a);
            xx[n] = mixf(q->x[j], q->x[k], t);
            ss[n] = mixf(q->shade[j], q->shade[k], t);
            n++;
        }
    }
    if (n < 2) return;
    float l = xx[0], r = xx[0], sl = ss[0], sr = ss[0];
    for (int j = 1; j < n; j++) {
        if (xx[j] < l) {
            l = xx[j];
            sl = ss[j];
        }
        if (xx[j] > r) {
            r = xx[j];
            sr = ss[j];
        }
    }
    for (int x = bound((int)flr(l), 0, 239); x <= bound((int)r, 0, 239); x++) {
        float a = sat(minf(r, x + 1) - maxf(l, x));
        Ink col = q->c;
        if (q->outline == 3) {
            float v = mixf(sl, sr, sat((x + .5f - l) / (r - l + .001f))) / 255.f;
            col = light(q->c, .35f + v * .85f);
            col = mix(col, ink(235, 249, 239), sat((v - .67f) * 2.1f) * .7f);
        }
        if (q->outline == 2) {
            float u = sat((x + .5f - l) / (r - l + .001f));
            float v = sat((y + .5f - minf(minf(q->y[0], q->y[1]), minf(q->y[2], q->y[3]))) / 100);
            col = light(col, .78f + .24f * u + .16f * v);
            if (bayer(x, y) < .25f) col = light(col, .97f);
        }
        blendpx(x, col, a);
    }
    if (q->outline == 1 || q->outline == 2) {
        blendpx((int)l, light(q->c, 1.35f), .45f);
        blendpx((int)r, light(q->c, 1.35f), .45f);
    }
}
/* Plotter: bounded, correlated perturbations of an ordered lattice. */
/* Pen plotter: nine interlocking curved string-art tiles, each built entirely
 * from straight chords. Controlled phase and palette instead of random boxes. */
static void plotprep(float t, float e, float c)
{
    nseg = 0;
    static const Ink p[9] = {{245, 78, 87},   {112, 174, 248}, {246, 205, 74},  {117, 224, 169}, {232, 234, 216},
                             {190, 120, 246}, {244, 179, 93},  {105, 202, 240}, {236, 89, 158}};
    for (int j = 0; j < 9; j++) {
        int ix = j % 3, iy = j / 3;
        float cx = 40 + ix * 80, cy = 40 + iy * 80;
        float shift = .17f * vs(t * .28f + j * .61f);
        float ang = (j % 4) * .785398f + .14f * vs(t * .19f + j * .3f);
        float r = 29 + 6 * e + (j == 4 ? 4 : 0);
        int n = 44;
        for (int k = 0; k < n; k++) {
            float u = (k + .5f) / n;
            float a = 6.2831853f * u + shift;
            float b = 6.2831853f * ((j % 3 == 0   ? 2.f
                                     : j % 3 == 1 ? 3.f
                                                  : 4.f) *
                                        u +
                                    .17f * vs(u * 6.2831853f + shift) + .16f + c * .13f);
            float x = r * vc(a), y = r * vs(a), xx = r * vc(b), yy = r * vs(b); /* mildly squared circular boundary */
            x *= 1 + .17f * vf(vc(a));
            y *= 1 + .17f * vf(vs(a));
            xx *= 1 + .17f * vf(vc(b));
            yy *= 1 + .17f * vf(vs(b));
            Ink col = mix(p[j], p[(j + 1) % 9], .12f + .22f * vs(a));
            float bright = .47f + .53f * (k % 5 == 0 ? 1 : .7f);
            seg(cx + x * vc(ang) - y * vs(ang), cy + x * vs(ang) + y * vc(ang), cx + xx * vc(ang) - yy * vs(ang),
                cy + xx * vs(ang) + yy * vc(ang), light(col, bright), k % 7 == 0 ? .75f : .49f);
        }
    }
}

/* Matter: domain-warped continuous periodic field, contour ridges and
 * ordered stipple. This is a material shader, not a reaction-diffusion solver. */
static Ink matter(int x, int y, float t, float e, float c)
{
    float X = (x - 120) * (.045f + .014f * c), Y = (y - 120) * (.045f + .014f * c);
    float u = X + .83f * vs(Y * 1.35f + t * .27f) + .34f * vc(X * 2.2f - Y);
    float v = Y + .77f * vc(X * 1.42f - t * .22f) + .25f * vs(Y * 2.1f + X);
    float f = vs(2.6f * u) + vc(2.4f * v) + .62f * vs(1.9f * (u + v)) + .24f * vc(4.8f * (u - v));
    float d = vf(f);
    float grain = bayer(x, y);
    float a = sat((.50f - d) * 2.5f);
    float core = sat((.13f - d) * 9);
    float shadow = sat((.85f - d) * 1.3f);
    Ink base = ink(7, 11, 12), mid = ink(89, 112, 111), white = ink(228, 225, 199);
    Ink col = mix(base, mid, shadow * .5f);
    if (grain < a * .82f) col = mix(col, white, .78f);
    col = mix(col, white, core * .95f);
    if (f > 1.75f && grain < .12f + e * .18f) col = mix(col, ink(239, 73, 40), .84f);
    return col;
}
/* Signal: a score-like matrix. Smooth continuous phase for scroll, grouped
 * data columns, microtextural ticks, stable panel hierarchy. */
static Ink signal(int x, int y, float t, float e, float c, int step)
{
    (void)t;
    (void)e;
    (void)c;
    Ink black = ink(7, 11, 13), grid = ink(23, 34, 37), paper = ink(220, 228, 214), red = ink(252, 88, 62);
    static const Ink colors[4] = {{223, 229, 211}, {246, 193, 99}, {106, 215, 181}, {157, 166, 235}};
    if (y < 16 || y >= 212) return black;
    if (x >= 5 && x < 9) {
        int l = (y - 16) / 49;
        return ((y - 16) % 49 >= 5 && (y - 16) % 49 < 45) ? light(colors[l], (cfg[MASK] & (1 << l)) ? .85f : .2f)
                                                          : black;
    }
    if (x < 12 || x >= 228) return black;
    int lane = (y - 16) / 49, yy = (y - 16) % 49, l = bound(lane, 0, 3);
    int slot = (x - 12) * 16 / 216;
    int left = 12 + (slot * 216 + 15) / 16, right = 12 + ((slot + 1) * 216 + 15) / 16;
    int s0 = step < 0 ? 0 : (step / 16) * 16;
    int len = bound(lp[l][LENGTH], 1, 32), j = (s0 + slot + lp[l][ROTATE]) % len,
        hits = bound(lp[l][HITS] + (cfg[ACT] - 50) / 14, 0, len);
    int gate = arranged_gate(l, j, hits, len, s0 + slot);
    if (lp[l][MODE] != 1) gate = 0;
    int enabled = cfg[MASK] & (1 << l);
    Ink col = enabled ? colors[l] : ink(75, 84, 86);
    Ink a = black;
    if (yy == 0 || yy == 48) a = grid;
    if (x == left && slot % 4 == 0) a = grid;
    if (yy == 44) {
        a = enabled ? light(col, .32f) : grid;
    }
    if (x >= left + 1 && x < right - 1 && gate) {
        int pitch = bound(seq[l][j], 0, 6);
        int py = 35 - pitch * 4;
        if (yy >= py && yy < py + 4) a = col;
        if (yy >= 45 && yy <= 47) a = light(col, .7f);
    }
    if (slot == (step < 0 ? 0 : step % 16) && step >= 0) {
        if (x == left) a = red;
        if (gate && yy >= 35 - bound(seq[l][j], 0, 6) * 4 && yy < 39 - bound(seq[l][j], 0, 6) * 4) a = paper;
    }
    return a;
}

/* Plasma: smoothly warped scalar potential, perceptually ordered palette and
 * contour lines, instead of unrelated RGB sine channels. */
static Ink palette(float v)
{
    static const Ink p[7] = {{8, 12, 31},    {33, 26, 92},    {73, 42, 158}, {32, 131, 179},
                             {45, 215, 171}, {225, 225, 105}, {254, 113, 68}};
    float x = sat(v) * 5.999f;
    int i = (int)x;
    return mix(p[i], p[i + 1], x - i);
}
static Ink plasma(float x, float y, float t, float e, float c)
{
    float X = (x - 120) * .021f, Y = (y - 120) * .021f;
    float u = X + .75f * vs(1.7f * Y + t * .32f), v = Y + .8f * vc(1.9f * X - t * .25f);
    float f = vs(2.9f * u + 1.4f * v) + vc(2.3f * v - 1.1f * u) + .7f * vs(rootf(u * u + v * v) * 4.1f - t * .54f) +
              .35f * vc(5.2f * u + 3.1f * v);
    float q = .5f + f * (.12f + .06f * e);
    Ink a = palette(q);
    float l = linecov(fract(q * (10 + 5 * c)) - .5f, .035f, .055f);
    a = mix(a, light(a, 1.4f), l * .8f);
    float edge = linecov(fract(q * (10 + 5 * c)) - .62f, .025f, .045f);
    return light(a, 1 - edge * .36f);
}
/* Recursive architectural corridor: stable projected ring corners, consistent
 * perspective ratios, lit quadrilateral surfaces. */
static void recursionprep(float t, float e, float c)
{
    nq = 0;
    float x[19][4], y[19][4];
    for (int j = 0; j < 19; j++) {
        float scale = 1;
        for (int i = 0; i < j; i++) scale *= .81f;
        float size = 172 * scale;
        float a = (.10f + .13f * c) * j + .13f * vs(t * .28f + j * .21f);
        float cx = 120 + 30 * vs(j * .26f + t * .23f) * (1 - scale),
              cy = 120 + 22 * vc(j * .33f + t * .21f) * (1 - scale);
        for (int k = 0; k < 4; k++) {
            float q = a + (k + .5f) * 1.5707963f;
            x[j][k] = cx + size * 1.4142f * vc(q);
            y[j][k] = cy + size * 1.4142f * vs(q);
        }
    }
    for (int j = 0; j < 18; j++) {
        float fade = .35f + .65f * (18 - j) / 18.f;
        for (int k = 0; k < 4; k++) {
            int b = (k + 1) % 4;
            Quad q = {{x[j][k], x[j][b], x[j + 1][b], x[j + 1][k]},
                      {y[j][k], y[j][b], y[j + 1][b], y[j + 1][k]},
                      (float)j,
                      {0, 0, 0},
                      2};
            static const Ink p[4] = {{224, 241, 222}, {43, 159, 165}, {226, 95, 61}, {52, 61, 112}};
            Ink a = p[k], bb = p[(k + 1) % 4];
            float phase = .5f + .5f * vs(j * .65f + t * .08f);
            Ink col = mix(a, bb, .18f + .32f * phase);
            float band = j % 3 == 1 ? .48f : 1.f;
            q.c = light(col, fade * band * (.82f + .18f * e));
            quadadd(q);
        }
    }
}
/* FRACTAL WORLDS: quadratic escape-time, affine IFS and recursive branching.
 * No full framebuffer, libm, dynamic allocation or new static scratch memory. */
static float fract_log2(float x)
{
    union {
        float f;
        uint32_t i;
    } u = {maxf(x, .000001f)};
    int e = (int)((u.i >> 23) & 255) - 127;
    u.i = (u.i & 0x7fffffu) | 0x3f800000u;
    float z = u.f - 1;
    return e + z * (1.3465558f - .3465558f * z);
}
static Ink fract_palette(float u, int julia)
{
    static const Ink j[8] = {{8, 9, 24},      {28, 25, 76},    {47, 65, 136}, {37, 151, 167},
                             {154, 223, 203}, {253, 224, 153}, {202, 82, 53}, {8, 9, 24}};
    static const Ink m[8] = {{10, 7, 24},    {57, 20, 77},    {131, 36, 101}, {212, 78, 62},
                             {255, 160, 63}, {255, 232, 169}, {42, 107, 125}, {10, 7, 24}};
    float q = fract(u) * 7;
    int k = (int)q;
    float a = q - k;
    a = a * a * (3 - 2 * a);
    const Ink *p = julia ? j : m;
    return mix(p[k], p[k + 1], a);
}
static Ink quadratic(int x, int y, float t, float e, float c, int julia)
{
    float X = (x + .5f - 120) / 120, Y = (y + .5f - 120) / 120;
    float a, b, zx, zy;
    int limit = julia ? 56 : 112;
    if (julia) {
        float rot = .13f * vs(t * .19f), s = 1.08f + .12f * vc(t * .17f);
        zx = s * (X * vc(rot) - Y * vs(rot));
        zy = s * (X * vs(rot) + Y * vc(rot));
        a = -.79f + .012f * vs(t * .16f) + .018f * (c - .5f);
        b = .155f + .012f * vc(t * .13f) + .012f * (e - .5f);
    } else {
        float s = .0015f + .0013f * (.5f + .5f * vs(t * .12f));
        float rot = .22f * vs(t * .09f);
        a = -.745428f + s * (X * vc(rot) - Y * vs(rot)) + .00016f * vs(t * .16f);
        b = .113009f + s * (X * vs(rot) + Y * vc(rot)) + .00012f * vc(t * .14f);
        zx = 0;
        zy = 0;
        if ((a + .999f) * (a + .999f) + b * b < .0625f) return ink(7, 8, 19);
    }
    float m = zx * zx + zy * zy, trap = 10;
    int n = 0;
    for (; n < limit && m < 64; n++) {
        float nx = zx * zx - zy * zy + a;
        zy = 2 * zx * zy + b;
        zx = nx;
        m = zx * zx + zy * zy;
        trap = minf(trap, vf(zy) + .16f * vf(zx));
    }
    if (n == limit) {
        float glow = .10f + .25f * sat((.11f - trap) * 8);
        return mix(ink(5, 7, 17), julia ? ink(21, 69, 76) : ink(86, 28, 66), glow);
    }
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    float u = sm * (julia ? .068f : .048f) + .14f * c + .035f * vs(t * .09f);
    Ink col = fract_palette(u, julia);
    float ridge = .83f + .17f * vc(sm * 6.2831853f);
    float gain = .49f + .51f * sat(sm / 10);
    return light(col, gain * ridge);
}
/* Two-bit native-pixel density map fits the existing scratch union. */
#define ifsmap scratch.fractal
static int ifsget(int x, int y)
{
    if (x < 0 || x >= 240 || y < 0 || y >= 240) return 0;
    int q = y * 240 + x;
    return (ifsmap[q >> 2] >> ((q & 3) * 2)) & 3;
}
static void ifsput(int x, int y)
{
    if (x < 0 || x >= 240 || y < 0 || y >= 240) return;
    int q = y * 240 + x, s = (q & 3) * 2;
    int a = (ifsmap[q >> 2] >> s) & 3;
    if (a < 3) ifsmap[q >> 2] += (uint8_t)(1 << s);
}
static void ifsprep(float t, float e, float c)
{
    for (int i = 0; i < 14400; i++) ifsmap[i] = 0;
    uint32_t r = 0x9e3779b9u;
    float x = 0, y = 0;
    float sw = .18f * vs(t * .18f), lean = .10f * vs(t * .11f);
    int count = 14000 + (int)(e * 10000);
    for (int i = 0; i < count; i++) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        int k = r % 100;
        float xx = x, yy = y;
        if (k < 1) {
            x = 0;
            y = .16f * yy;
        } else if (k < 86) {
            x = .85f * xx + .04f * yy;
            y = -.04f * xx + .85f * yy + 1.6f;
        } else if (k < 93) {
            x = .20f * xx - .26f * yy;
            y = .23f * xx + .22f * yy + 1.6f;
        } else {
            x = -.15f * xx + .28f * yy;
            y = .26f * xx + .24f * yy + .44f;
        }
        if (i < 20) continue; /* Four fronds in a rotationally symmetric botanical print. */
        float u = (x - .25f) * (12.5f + 2 * c) + lean * y * y, v = (y - .55f) * 10.4f;
        for (int j = 0; j < 4; j++) {
            float a = j * 1.5707963f + sw;
            int px = (int)(120 + u * vc(a) - v * vs(a)), py = (int)(120 + u * vs(a) + v * vc(a));
            ifsput(px, py);
        }
    }
}
static Ink ifspixel(int x, int y, float c)
{
    int a = ifsget(x, y);
    int b = ifsget(x - 1, y) + ifsget(x + 1, y) + ifsget(x, y - 1) + ifsget(x, y + 1);
    float d = sat((a * .30f + b * .045f));
    float v = sat((rootf((x - 120.f) * (x - 120.f) + (y - 120.f) * (y - 120.f))) / 120);
    Ink col = mix(ink(61, 188, 171), ink(246, 199, 99), sat(v + c * .35f));
    col = mix(col, ink(235, 249, 218), a == 3 ? .55f : 0);
    return mix(ink(4, 9, 15), col, d);
}
/* A radial binary tree: shared branch lengths and angles, no random noise. */
static void branch(float x, float y, float a, float len, int depth, float bend, float t, int side)
{
    float x1 = x + len * vc(a), y1 = y + len * vs(a);
    Ink col = mix(ink(237, 193, 111), ink(62, 190, 196), (6 - depth) / 6.f);
    if (side & 1) col = mix(col, ink(176, 110, 225), .28f);
    seg(x, y, x1, y1, col, .38f + depth * .10f);
    if (depth <= 0) return;
    float k = .68f + .025f * vs(t * .18f + depth);
    branch(x1, y1, a - bend - .10f * vs(depth * .7f + t * .13f), len * k, depth - 1, bend, t, side);
    branch(x1, y1, a + bend + .08f * vc(depth * .9f + t * .15f), len * k, depth - 1, bend, t, side);
}
static void branchprep(float t, float e, float c)
{
    nseg = 0;
    float bend = .47f + .25f * c;
    for (int j = 0; j < 4; j++) {
        float a = j * 1.5707963f + t * .035f;
        branch(120 + 3 * vc(a), 120 + 3 * vs(a), a, 30 + 4 * e, 6, bend, t, j);
    }
}


/* MORE FRACTALS, each tied to the music: the ensemble's coherence (cv_cohere: 0 scattered, 1 on the chord), the
 * chord and the key. Escape-time loops are bounded; every float that indexes anything is masked or clamped. */
static float music_cohere(void)
{
    return clampf(cv_cohere, 0, 1);
}
static float music_chord(void) /* the chord as an angle, 0 .. 1 */
{
    return (bound(cfg[CHORD], 0, 6) + bound(cfg[ROOT], 0, 11) * .37f) / 7.f;
}
static Ink fire(float u)
{
    static const Ink f[8] = {{6, 4, 10},     {48, 10, 30},   {130, 22, 30},  {214, 70, 22},
                             {250, 160, 40}, {255, 236, 160}, {120, 200, 220}, {6, 4, 10}};
    float q = fract(u) * 7;
    int k = (int)q;
    float a = q - k;
    return mix(f[k & 7], f[(k + 1) & 7], a * a * (3 - 2 * a));
}
static Ink aurora(float u)
{
    static const Ink f[8] = {{4, 10, 20},   {10, 60, 80},  {30, 150, 130}, {170, 240, 170},
                             {250, 250, 220}, {200, 120, 240}, {60, 30, 120}, {4, 10, 20}};
    float q = fract(u) * 7;
    int k = (int)q;
    float a = q - k;
    return mix(f[k & 7], f[(k + 1) & 7], a * a * (3 - 2 * a));
}
/* BURNING SHIP: the armada under the ship, the zoom breathing with the ensemble */
static Ink burningship(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float s = .045f * (1 + .35f * vs(t * .07f)) * (1.25f - .4f * k);
    float X = (x + .5f - 120) / 120, Y = (y + .5f - 120) / 120;
    float a = -1.7616f + s * X + .002f * vs(t * .05f), b = -.0285f + s * Y;
    float zx = 0, zy = 0, m = 0;
    int n = 0, limit = 72;
    for (; n < limit && m < 16; n++) {
        float ax = vf(zx), ay = vf(zy);
        float nx = ax * ax - ay * ay + a;
        zy = 2 * ax * ay + b;
        zx = nx;
        m = zx * zx + zy * zy;
    }
    if (n == limit) return ink(4, 3, 8);
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(fire(sm * .045f + .2f * c + .05f * e), .45f + .55f * sat(sm / 14));
}
/* NEWTON: the basins of z^3 = 1, turned by the chord; apart, the method relaxes and the borders grow tendrils */
static Ink newton(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float th = 6.2831853f * (music_chord() + .01f * t);
    float zoom = 1.6f - .5f * k;
    float X = (x + .5f - 120) / 120 * zoom, Y = (y + .5f - 120) / 120 * zoom;
    float zx = X * vc(th) - Y * vs(th), zy = X * vs(th) + Y * vc(th);
    float relax = 1 + .85f * (1 - k) * (.6f + .4f * vs(t * .11f));
    int n = 0;
    for (; n < 28; n++) {
        float x2 = zx * zx - zy * zy, y2 = 2 * zx * zy;  /* z^2 */
        float x3 = x2 * zx - y2 * zy, y3 = x2 * zy + y2 * zx;  /* z^3 */
        float nx = x3 - 1, ny = y3;
        float dx = 3 * x2, dy = 3 * y2, dd = dx * dx + dy * dy + 1e-9f;
        float qx = (nx * dx + ny * dy) / dd, qy = (ny * dx - nx * dy) / dd;
        zx -= relax * qx;
        zy -= relax * qy;
        if (nx * nx + ny * ny < 1e-5f) break;
        if (zx * zx + zy * zy > 1e6f) break;
    }
    float ang = anglef(zy, zx);              /* which root: the three thirds of the circle */
    int root = ang > 1.0472f ? 1 : ang < -1.0472f ? 2 : 0;
    static const Ink col[3][2] = {{{30, 40, 110}, {120, 210, 255}},
                                  {{90, 20, 60}, {255, 140, 120}},
                                  {{20, 70, 50}, {190, 255, 170}}};
    float shade = sat(1 - n / 28.f);
    Ink base = mix(col[root][0], col[root][1], shade * shade);
    return mix(base, ink(255, 240, 210), sat((.18f - shade) * 3) * .4f * (1 - k) + .05f * c * e);
}
/* PHOENIX: z' = z^2 + c + p z_prev, p breathing with the ensemble */
static Ink phoenix(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float X = (x + .5f - 120) / 100, Y = (y + .5f - 120) / 100;
    float zx = Y, zy = X, px = 0, py = 0, m = 0;
    float ca = .5667f + .02f * vs(t * .09f), p = -.5f + .07f * (1 - k) * vc(t * .13f);
    int n = 0, limit = 64;
    for (; n < limit && m < 16; n++) {
        float nx = zx * zx - zy * zy + ca + p * px;
        float ny = 2 * zx * zy + p * py;
        px = zx;
        py = zy;
        zx = nx;
        zy = ny;
        m = zx * zx + zy * zy;
    }
    if (n == limit) return mix(ink(8, 6, 20), ink(40, 20, 70), sat(m * .5f));
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(aurora(sm * .05f + .3f * c + .1f * music_chord()), .4f + .6f * sat(sm / 12));
}
/* LYAPUNOV: the logistic map driven by a sequence of A and B taken from the chord; a and b kept under 4 */
static Ink lyapunov(int x, int y, float t, float e, float c)
{
    static const uint8_t SEQ[7] = {0x2a, 0x0f, 0x36, 0x19, 0x0d, 0x33, 0x2d}; /* six-step patterns of A and B */
    int bits = SEQ[bound(cfg[CHORD], 0, 6)];
    float k = music_cohere();
    float span = 1.f - .25f * k;
    float a = 3.0f + .95f * span * (x + .5f) / 240 + .03f * vs(t * .05f);
    float b = 2.55f + span * (239.5f - y) / 240 + .03f * vc(t * .04f);
    a = minf(a, 3.99f);
    b = minf(b, 3.99f);
    float v = .5f, sum = 0;
    for (int i = 0; i < 52; i++) {
        float r = (bits >> (i % 6)) & 1 ? a : b;
        v = clampf(r * v * (1 - v), 1e-6f, 1 - 1e-6f);
        if (i >= 12) sum += fract_log2(vf(r * (1 - 2 * v)) + 1e-6f);
    }
    float lam = sum / 40;
    if (lam < 0) {
        float s = rootf(sat(-lam * .5f));
        Ink band = fire(.32f + .35f * s + .1f * c);       /* contours of equal stability */
        return light(band, .55f + .45f * (.5f + .5f * vc(s * 25.f)));
    }
    return mix(ink(8, 14, 34), ink(30, 80, 130), sat(lam * .6f) * (.3f + .3f * e));
}
/* TRICORN: the mandelbrot's mirror (z conjugated), turning slowly */
static Ink tricorn(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float rot = t * .02f + 6.2831853f * music_chord() * .15f, s = 1.9f - .3f * k;
    float X = (x + .5f - 120) / 120 * s, Y = (y + .5f - 120) / 120 * s;
    float a = X * vc(rot) - Y * vs(rot) - .25f, b = X * vs(rot) + Y * vc(rot);
    float zx = 0, zy = 0, m = 0;
    int n = 0, limit = 56;
    for (; n < limit && m < 16; n++) {
        float nx = zx * zx - zy * zy + a;
        zy = -2 * zx * zy + b;
        zx = nx;
        m = zx * zx + zy * zy;
    }
    if (n == limit) return ink(6, 8, 14);
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(fract_palette(sm * .06f + .25f * c, 0), .5f + .5f * sat(sm / 10));
}
/* KALEIDO: the Kali set (p = |p| / |p|^2 - c), its constant drawn by the ensemble and the chord */
static Ink kaleido(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float th = t * .012f, z = .5f + .06f * vs(t * .05f);
    float X = (x + .5f - 120) / 120, Y = (y + .5f - 120) / 120;
    float px = (X * vc(th) - Y * vs(th)) * z, py = (X * vs(th) + Y * vc(th)) * z;
    float cx = .9f + .07f * vs(t * .07f) + .12f * (1 - k), cy = .6f + .06f * vc(t * .05f) - .2f * music_chord();
    float trap = 9, acc = 0;
    for (int i = 0; i < 6; i++) {
        float d = px * px + py * py + 1e-4f;
        px = vf(px) / d - cx;
        py = vf(py) / d - cy;
        float r = px * px + py * py;
        trap = minf(trap, r);
        acc += 1 / (1 + r * (1.5f + 1.5f * r)); /* ~exp(-1.5 r) */
    }
    float v = sat(acc * .37f);
    float glow = sat(1 - rootf(trap) * 1.5f);
    Ink col = aurora(.15f + .55f * v + .25f * c + .2f * music_chord());
    return mix(light(col, .15f + .85f * v * v), ink(255, 240, 200), glow * glow * .5f);
}
/* CLIFFORD: a strange attractor; the chord picks one of four shapes, the ensemble bends it. A shape that has
 * collapsed onto a few points (an orbit that settled) is drawn again from the first */
static int clifford_fill(const float *p, float t, float k, int count)
{
    for (int i = 0; i < 14400; i++) ifsmap[i] = 0;
    float a = p[0] + .03f * vs(t * .021f), b = p[1] + .03f * vc(t * .017f);
    float cc = p[2] + .05f * (1 - k) * vs(t * .03f), d = p[3] + .03f * vc(t * .025f);
    float x = .1f, y = .1f;
    int fresh = 0;
    for (int i = 0; i < count; i++) {
        float nx = vs(a * y) + cc * vc(a * x), ny = vs(b * x) + d * vc(b * y);
        x = nx;
        y = ny;
        if (i < 16) continue;
        int px = (int)(120 + x * 44), py = (int)(120 + y * 44);
        fresh += ifsget(px, py) == 0;
        ifsput(px, py);
    }
    return fresh;
}
static void cliffordprep(float t, float e, float c)
{
    static const float P[4][4] = {{1.7f, 1.7f, .6f, 1.2f}, {1.5f, -1.8f, 1.6f, .9f},
                                  {-1.4f, 1.6f, 1.0f, .7f}, {1.6f, -.6f, -1.2f, 1.6f}};
    float k = music_cohere();
    int count = 36000 + (int)(e * 20000);
    if (clifford_fill(P[bound(cfg[CHORD], 0, 6) % 4], t, k, count) < 2500) clifford_fill(P[0], t, k, count);
}
static Ink cliffordpixel(int x, int y, float c)
{
    int a = ifsget(x, y);
    int b = ifsget(x - 1, y) + ifsget(x + 1, y) + ifsget(x, y - 1) + ifsget(x, y + 1);
    float d = sat(a * .34f + b * .08f);
    Ink col = aurora(.40f + .30f * d + .2f * c + .25f * music_chord());
    return mix(ink(3, 5, 12), light(col, 1.25f), sat(d * 1.3f));
}
/* CHORD JULIA: the Julia set whose constant the voices push: as they stray from their chord tones it wanders, as they
 * meet it settles on the chord's own shape */
static float julia_dev;
static Ink chordjulia(int x, int y, float t, float e, float c)
{
    float k = music_cohere();
    float th = 6.2831853f * music_chord() + 1.2f * julia_dev + .02f * vs(t * .05f);
    float r = .7885f + .015f * (1 - k) * vs(t * .21f);
    float a = r * vc(th), b = r * vs(th);
    float X = (x + .5f - 120) / 100, Y = (y + .5f - 120) / 100;
    float zx = X, zy = Y, m = zx * zx + zy * zy, trap = 9;
    int n = 0, limit = 60;
    for (; n < limit && m < 16; n++) {
        float nx = zx * zx - zy * zy + a;
        zy = 2 * zx * zy + b;
        zx = nx;
        m = zx * zx + zy * zy;
        trap = minf(trap, vf(zx * zy));
    }
    if (n == limit) return mix(ink(5, 6, 16), ink(90, 50, 140), sat((.05f - trap) * 20));
    float sm = n + 1 - fract_log2(maxf(.5f, .5f * fract_log2(m)));
    return light(fract_palette(sm * .055f + music_chord() + .2f * c, 1), .45f + .55f * sat(sm / 12) + .05f * e);
}

static int cachew = -1, cachet = -1, cachee = -1, cachec = -1;
uint16_t *morph_row(int y, int world, int tick, int energy, int color, int st, int effect)
{
    y = bound(y, 0, 239);
    world = bound(world, 0, 19);
    energy = bound(energy, 0, 100);
    color = bound(color, 0, 100);
    int ti = tick & 65535;
    float t = ti * .0375f, e = energy * .01f, c = color * .01f;
    if (cachew != world || cachet != ti || cachee != energy || cachec != color) {
        cachew = world;
        cachet = ti;
        cachee = energy;
        cachec = color;
        if (world == 1) terrainprep(t, e);
        if (world == 2) structureprep(t, e);
        if (world == 3) plotprep(t, e, c);
        if (world == 7) recursionprep(t, e, c);
        if (world == 10) ifsprep(t, e, c);
        if (world == 11) branchprep(t, e, c);
        if (world == 18) cliffordprep(t, e, c);
        if (world == 19) { /* the voices' mean stray from their chord tones, signed */
            float dev = 0;
            for (int j = 0; j < EN_N; j++) dev += clampf(cv[j].pitch - cv[j].target, -6, 6);
            julia_dev = dev / EN_N;
        }
    }
    if (world == 2 || world == 7) {
        clearrow(ink(5, 8, 10));
        for (int i = 0; i < nq; i++) polygonrow(y, &quads[i]);
    } else if (world == 3 || world == 11) {
        clearrow(ink(6, 7, 11));
        for (int i = 0; i < nseg; i++) drawseg(y, &segs[i]);
    } else
        for (int x = 0; x < 240; x++) {
            Ink a;
            switch (world) {
            case 0: a = tunnel(x + .5f, y + .5f, t, e, c); break;
            case 1: a = terrain(x, y, t, e); break;
            case 4: a = matter(x, y, t, e, c); break;
            case 5: a = signal(x, y, t, e, c, st); break;
            case 8:
            case 9: a = quadratic(x, y, t, e, c, world == 8); break;
            case 10: a = ifspixel(x, y, c); break;
            case 12: a = burningship(x, y, t, e, c); break;
            case 13: a = newton(x, y, t, e, c); break;
            case 14: a = phoenix(x, y, t, e, c); break;
            case 15: a = lyapunov(x, y, t, e, c); break;
            case 16: a = tricorn(x, y, t, e, c); break;
            case 17: a = kaleido(x, y, t, e, c); break;
            case 18: a = cliffordpixel(x, y, c); break;
            case 19: a = chordjulia(x, y, t, e, c); break;
            default: a = plasma(x + .5f, y + .5f, t, e, c); break;
            }
            row[x] = pack(a);
        }
    for (int x = 0; x < 240; x++) {
        if (effect & (1 << 10)) row[x] = pack(light(unpack(row[x]), .12f));
        if (effect & (1 << 6)) row[x] ^= 0xffff;
        if (st >= 0 && y >= 238 && x / 15 == st % 16) row[x] = 0xf9a4;
    }
    return row;
}
