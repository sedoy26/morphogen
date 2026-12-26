/* tools/spaces_data.c: makes app/spaces_data.h, the maps app/spaces.inc keeps in flash:
 *   cc -O2 tools/spaces_data.c -o /tmp/sd -lm && /tmp/sd > app/spaces_data.h
 * two lands (128 x 128, tiling: the height, and the light baked on it) and the Kleinian spiral's tile (256 x 128: in
 * log-polar round its two ends the limit set repeats on a lattice; the signed distance to it, 128 the edge),
 * and the grain of the Black Hole's disc (128 distances x 128 round), and Log Fold's step (the log
 * of a complex number). */
#include <complex.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#define T 512
#define PI2 6.2831853f
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float sm(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static float hs(int x, int y, int s)
{
    uint32_t q = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    q = (q ^ (q >> 13)) * 1274126177u;
    return ((q ^ (q >> 16)) & 0xffffff) / 16777216.f;
}
static float ns(float x, float y, int p, int s, float *dx, float *dy) /* noise that tiles, and its slopes */
{
    int i = (int)floorf(x), j = (int)floorf(y);
    float a = x - i, b = y - j, u = a * a * a * (a * (a * 6 - 15) + 10), v = b * b * b * (b * (b * 6 - 15) + 10);
    float du = 30 * a * a * (a * (a - 2) + 1), dv = 30 * b * b * (b * (b - 2) + 1);
    int i0 = ((i % p) + p) % p, j0 = ((j % p) + p) % p, i1 = (i0 + 1) % p, j1 = (j0 + 1) % p;
    float A = hs(i0, j0, s), B = hs(i1, j0, s), C = hs(i0, j1, s), D = hs(i1, j1, s), k1 = B - A, k2 = C - A, k3 = A - B - C + D;
    *dx = du * (k1 + k3 * v), *dy = dv * (k2 + k3 * u);
    return A + k1 * u + k2 * v + k3 * u * v;
}
static float H[T][T];
static float at(float u, float v)
{
    int x = (int)floorf(u), y = (int)floorf(v);
    float a = u - x, b = v - y;
    x &= T - 1, y &= T - 1;
    int x1 = (x + 1) & (T - 1), y1 = (y + 1) & (T - 1);
    return (H[y][x] * (1 - a) + H[y][x1] * a) * (1 - b) + (H[y1][x] * (1 - a) + H[y1][x1] * a) * b;
}
static void out(const char *name, const uint8_t *d, int n)
{
    printf("static const uint8_t %s[%d] = {", name, n);
    for (int i = 0; i < n; i++) printf(i % 32 ? "%d," : "\n%d,", d[i]);
    printf("};\n");
}
static void land(int canyon)
{
    static const float S[2][3] = {{.22f, .56f, .30f}, {.40f, .67f, -.67f}};
    float lo = 9, hi = -9, amp = canyon ? 112 : 96;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float s = 0, am = 1, gx = 0, gy = 0, dx, dy, q1, q2;
            float wx = ns(x / 64.f, y / 64.f, 8, 40 + canyon, &q1, &q2) * .5f, wy = ns(x / 64.f, y / 64.f, 8, 50 + canyon, &q1, &q2) * .5f;
            for (int o = 0; o < 6; o++) {
                int p = 4 << o;
                float v = ns((x / (float)T) * p + (o < 3 ? wx : 0), (y / (float)T) * p + (o < 3 ? wy : 0), p, o + 10 * canyon + 3, &dx, &dy);
                gx += dx * am * .9f, gy += dy * am * .9f;
                if (!canyon) v = o < 4 ? 1 - fabsf(2 * v - 1) : v;
                s += am * v / (1 + .55f * (gx * gx + gy * gy));
                am *= .5f;
            }
            if (canyon) {
                float e = cl(s * .95f, 0, 1.4f), st = e * 6, fl = floorf(st);
                s = (fl + sm(.55f, .95f, st - fl)) / 6 + s * .10f;
            } else
                s = powf(s, 1.35f);
            H[y][x] = s;
            lo = fminf(lo, s), hi = fmaxf(hi, s);
        }
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) H[y][x] = (H[y][x] - lo) / (hi - lo);
    const float *w = S[canyon], ln = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), lx = w[0] / ln, ly = w[1] / ln, lz = w[2] / ln;
    static uint8_t h8[128 * 128], l8[128 * 128];
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) {
            float hh = 0, ll = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    int X = x * 4 + i, Y = y * 4 + j;
                    float h = H[Y][X], k = amp * .5f;
                    float dx = (H[Y][(X + 1) & 511] - H[Y][(X - 1) & 511]) * k, dy = (H[(Y + 1) & 511][X] - H[(Y - 1) & 511][X]) * k;
                    float m = 1 / sqrtf(dx * dx + dy * dy + 1), l = cl((-dx * lx - dy * lz + ly) * m, 0, 1), sh = 1, ao = 0;
                    for (int q = 1; q < 70; q++) {
                        float g = at(X + lx * q * 1.6f, Y + lz * q * 1.6f) * amp - (h * amp + ly * q * 1.6f);
                        sh = fminf(sh, 1 - cl(g / (q * .16f) + .35f, 0, 1));
                    }
                    for (int q = 0; q < 8; q++) ao += cl((at(X + cosf(q * .785f) * 7, Y + sinf(q * .785f) * 7) - h) * amp / 9, -.5f, 1);
                    ao = cl(1 - ao / 8 * 1.1f, .35f, 1.25f);
                    float peak = sm(.46f, .66f, h) * sm(.42f, .72f, m), rock = sm(.80f, .58f, m);
                    float alb = canyon ? .62f + .20f * sinf(h * 95) : .46f + .16f * sm(.18f, .6f, h) - .14f * rock + .5f * peak;
                    hh += h, ll += alb * (.92f * l * sh + .26f * ao);
                }
            h8[y * 128 + x] = (uint8_t)(hh / 16 * 255 + .5f);
            l8[y * 128 + x] = (uint8_t)(cl(powf(ll / 16, canyon ? .9f : 1.05f), 0, 1) * 255);
        }
    out(canyon ? "sp_canyon_h" : "sp_alps_h", h8, 128 * 128);
    out(canyon ? "sp_canyon_l" : "sp_alps_l", l8, 128 * 128);
}
typedef float complex Z;
#define TW 256
#define TH 128
static void spiral(void)
{
    const float a = 1.95859f, b = .0112785f;
    Z t0 = -b + I * a, sq = csqrtf(t0 * t0 + 4), z0 = (t0 + sq) / 2, z1 = (t0 - sq) / 2, la = -1 / (z0 * z0);
    if (cabsf(la) > 1) {
        Z q = z0;
        z0 = z1, z1 = q;
        la = -1 / (z0 * z0);
    }
    Z b1 = clogf(la), b2 = I * PI2; /* (the lattice's shortest two) */
    for (int k = 0; k < 60; k++) {
        if (cabsf(b1) > cabsf(b2)) {
            Z q = b1;
            b1 = b2, b2 = q;
        }
        float m = roundf(crealf(b2 * conjf(b1)) / crealf(b1 * conjf(b1)));
        if (m == 0) break;
        b2 -= m * b1;
    }
    static uint8_t t[TW * TH]; /* (across: the longer one) */
    for (int j = 0; j < TH; j++)
        for (int i = 0; i < TW; i++) {
            float ac = 0;
            for (int s = 0; s < 4; s++) {
                float u = (j + .25f + .5f * (s >> 1)) / TH, w = (i + .25f + .5f * (s & 1)) / TW;
                Z e = cexpf(u * b1 + w * b2), z = (z0 - z1 * e) / (1 - e);
                float dw = cabsf((z0 - z1) / ((z - z0) * (z - z1))), x = crealf(z), y = cimagf(z), dz = 1;
                int gone = 0, flip = 0;
                for (int q = 0; q < 400; q++) {
                    if (y < 0 || y > a) {
                        gone = 1;
                        break;
                    }
                    float k = b / a * y;
                    x += k + 1, x -= 2 * floorf(x / 2), x -= 1 + k;
                    float g = x + b * .5f;
                    if (y >= a * .5f + (2 * a - 1.95f) / 4 * (g < 0 ? -1 : 1) * (1 - expf(-(7.2f - (1.95f - a) * 15) * fabsf(g))))
                        x = -b - x, y = a - y, flip ^= 1;
                    float r = 1 / (x * x + y * y + 1e-12f);
                    dz *= r, x *= -r, y *= -r, x = -b - x, y = a + y;
                }
                float d = gone ? (y < 0 ? -y : y - a) : 0;
                d = 1 - expf(-d / (1 + .5f * d) / dz * dw * 13);
                ac += !gone ? -.8f : !((y < 0) ^ flip) ? d : -d;
            }
            t[j * TW + i] = (uint8_t)cl(128 + ac / 4 * 127, 1, 255);
        }
    printf("#define SPK_AX %.7ff /* the tile's sides in log-polar: down (A), across (B) */\n#define SPK_AY %.7ff\n#define SPK_BX %.7ff\n#define SPK_BY %.7ff\n",
           crealf(b1), cimagf(b1), crealf(b2), cimagf(b2));
    out("sp_spiral", t, TW * TH);
}
static float rn(int x, int y)
{
    uint32_t q = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    q = (q ^ (q >> 13)) * 1274126177u;
    return ((q ^ (q >> 16)) & 65535) / 65535.f;
}
static void gas(void) /* rings of gas, streaked along the way they go */
{
    printf("static const uint8_t sp_gas[128][128] = {");
    for (int i = 0; i < 128; i++) {
        printf("\n{");
        for (int j = 0; j < 128; j++) {
            float s = 0, am = .5f;
            for (int o = 0; o < 3; o++) {
                const int P = 4 << o;
                const float y = i * (.10f + .09f * (1 << o)), x = j * P * (1 / 128.f);
                const int X = (int)x, Y = (int)y;
                float a = x - X, b = y - Y;
                a = a * a * (3 - 2 * a), b = b * b * (3 - 2 * b);
                const float p = rn(X % P, Y + 99 * o) * (1 - a) + rn((X + 1) % P, Y + 99 * o) * a;
                const float q = rn(X % P, Y + 1 + 99 * o) * (1 - a) + rn((X + 1) % P, Y + 1 + 99 * o) * a;
                s += am * (p * (1 - b) + q * b), am *= .62f;
            }
            printf("%d,", (int)(255 * sm(.36f, .92f, s)));
        }
        printf("},");
    }
    printf("};\n");
}
static void step(void) /* log z: its real part and its angle, y >= 0; 16 points a unit from -4.75, 4096 a unit */
{
    printf("#define SPL_W 116\n#define SPL_H 52\n#define SPL_X0 %d\nstatic const int16_t sp_log[SPL_H][SPL_W][2] = {", 76 * 256);
    for (int j = 0; j < 52; j++) {
        printf("\n{");
        for (int i = 0; i < 116; i++) {
            const float x = (i - 76) / 16.f, y = j / 16.f, r = hypotf(x, y);
            printf("{%d,%d},", (int)lrintf(4096 * logf(r < .02f ? .02f : r)), (int)lrintf(4096 * (r > 0 ? atan2f(y, x) : 0)));
        }
        printf("},");
    }
    printf("};\n");
}
int main(void)
{
    printf("/* made by tools/spaces_data.c */\n");
    land(0);
    land(1);
    spiral();
    gas();
    step();
}
