/* tunnel.inc: TUNNEL, a flight down a winding tube. Its middle bends as a road does and the near wall hides what is
 * round the corner; it is built in stretches (checks, a spiral, windows, checks on a twist), a lit gate between two.
 * Through the dark tiles there is an outside, with streaks of light going by. The music: a note sends a ring of light
 * down the tube, its colour by the pitch; a kick is a push forward; busy playing flies faster; the chord turns the
 * colours. The wall is a table by the radius (a quarter pixel an entry), made once a picture; a row then finds, circle
 * after circle inward, which piece of the tube each pixel looks at. Included by graphics.inc, before quick.inc. */
#define TB_N 832     /* the wall's entries */
#define TB_R 58      /* the circles the bends are worked out at */
#define TB_LAP 308.f /* the tube's length: then it is the same again (its bends', tiles' and stretches' common length) */
#define TB_PART 14.f /* a stretch */
#define TB_NOTES 6
#define TB_CELLS 40  /* the streaks round the outside */
typedef struct {
    float uo, w, iw;      /* the tiles' turn, a pixel's width in them, and 1 over it */
    uint8_t tile[3];      /* the lit wall's colour, fogged */
    uint8_t glow[3];      /* the light on it: rings, gates; and the far end's */
    uint8_t m0;           /* the tile is there: m0 + m1 p, p round the tube */
    int8_t m1;            /* (/255, /127) */
    uint8_t out, at;      /* the outside: how clear, how far along */
} TubeWall;
typedef struct {
    TubeWall wall[TB_N];
    float r[TB_R], r2[TB_R], x[TB_R], y[TB_R];
    uint8_t ph[TB_CELLS], streak[256];
    float s, v, push, roll, spin;        /* the way flown, the pace, a kick's push, the turns of the view and of the outside */
    struct { float z, k; Ink c; } note[TB_NOTES];
    int nn;
    Ink haze;
} Tube;
static float tube_x(float d) { return 2.3f * vs(d * (6.2831853f / 30.8f)) + 1.9f * vs(d * (6.2831853f / 77)); }
static float tube_y(float d) { return 1.5f * vc(d * (6.2831853f / 38.5f)) + .5f * vs(d * (6.2831853f / 22)); }
static Ink tube_hue(float h) { return ink(140 + 115 * sn(h + .25f), 140 + 115 * sn(h - .08f), 150 + 105 * sn(h - .42f)); }
static void tube_prep(Tube *q, int world, float e, float c)
{
    const float K = 132 + 26 * e, chord = music_chord();
    const int fresh = wl_enter(world);
    const float dt = wl_dt();
    if (fresh) {
        for (uint32_t i = 0; i < sizeof *q; i++) ((uint8_t *)q)[i] = 0;
        q->s = TB_PART * (cfg[SCENE] % 22) + 4;
        q->v = 1.5f;
        for (int i = 0; i < TB_CELLS; i++) q->ph[i] = (uint8_t)wl_rand();
        for (int i = 0; i < 256; i++) { /* a streak: a sharp head, a long tail */
            const float a = i * (1.f / 256), b = a < .72f ? 0 : a < .97f ? (a - .72f) * 4 : (1 - a) * 33;
            q->streak[i] = (uint8_t)(255 * b * b);
        }
    }
    /* the flight */
    const float go = 1.3f + 2.2f * sat(vis_activity) + .8f * sat(vis_motion);
    q->v += (go - q->v) * minf(1, dt * 1.2f);
    q->push = maxf(q->push * (1 - minf(1, dt * 3.5f)), 2.4f * minf(1, vis_kick));
    const float step = dt * minf(5.5f, q->v + q->push) * vis_speed;
    q->s += minf(step, .3f); /* (under half a tile a picture: more would seem to go backward) */
    if (q->s >= TB_LAP) q->s -= TB_LAP;
    q->spin += dt * .05f, q->spin -= flr(q->spin);
    const float s = q->s, h = .5f, bend = .45f + .8f * c;
    const float px = tube_x(s), py = tube_y(s), dx = (tube_x(s + h) - tube_x(s - h)) / (2 * h), dy = (tube_y(s + h) - tube_y(s - h)) / (2 * h);
    /* it leans into the turn */
    const float lean = 2.2f * bend * (tube_x(s + 3) - 2 * tube_x(s + 1.5f) + px);
    q->roll += (lean - q->roll) * minf(1, dt * 2.5f);
    const float co = vc(q->roll), si = vs(q->roll);
    float rr = 236;
    for (int i = 0; i < TB_R; i++, rr *= .93f) {
        const float z = K / rr, X = bend * rr * (tube_x(s + z) - px - dx * z), Y = bend * rr * (tube_y(s + z) - py - dy * z);
        q->r[i] = rr, q->r2[i] = rr * rr;
        q->x[i] = 120 + X * co - Y * si, q->y[i] = 120 + X * si + Y * co;
    }
    /* the notes' rings, away down the tube */
    int nx[4], ny[4];
    const int n = wl_notes(nx, ny);
    for (int i = 0; i < TB_NOTES; i++)
        if (q->note[i].k > 0) {
            q->note[i].z += dt * (4 + .55f * q->note[i].z);
            if (q->note[i].z > 26) q->note[i].k = 0;
        }
    for (int i = 0; i < n; i++) {
        const int j = q->nn;
        q->nn = (q->nn + 1) % TB_NOTES;
        q->note[j].z = 1.1f + .5f * i, q->note[j].k = .5f + .5f * sat(vis_lastv * vis_react);
        q->note[j].c = tube_hue((vis_lastn % 12) * (1.f / 12) + .37f * i + chord);
    }
    /* the wall */
    const float far = .10f + .75f * minf(1, maxf(vis_kick, .6f * vis_hit)) + .3f * vis_chordkick;
    const Ink end = tube_hue(chord + .55f);
    q->haze = light(end, .16f);
    Ink paint[4];
    for (int i = 0; i < 4; i++) paint[i] = mix(ink(250, 238, 210), tube_hue(chord + .27f * i + .3f * c), i ? .75f : 0);
    for (int i = 0; i < TB_N; i++) {
        TubeWall *g = &q->wall[i];
        const float r = maxf(3, i * .25f + .125f), ir = 1 / r, z = K * ir, d = s + z;
        const float fog = sat((r - 4) * (1 / 40.f)), v = d * 1.5f, fw = 1.5f * z * ir;
        const int part = (int)(d * (1 / TB_PART)), kind = (part % 22) & 3;
        const float in = d - part * TB_PART;
        const float hoops = stripe(v, fw);
        float turn = .25f * vs(d * (6.2831853f / 44)), slope = 0;
        float m0, m1;
        if (kind == 0) m0 = hoops, m1 = 1 - 2 * hoops;     /* checks */
        else if (kind == 1) m0 = 0, m1 = 1, slope = .55f;  /* a spiral of six */
        else if (kind == 2) m0 = 1, m1 = -stripe(v * (1 / 3.f), fw * (1 / 3.f)), slope = 0; /* windows */
        else m0 = hoops, m1 = 1 - 2 * hoops, slope = -.4f; /* checks on a twist */
        turn += slope * in;
        g->uo = turn - q->roll * 1.90986f;
        g->w = maxf(.001f, (1.91f + vf(slope) * z) * ir), g->iw = 1 / g->w;
        g->m0 = (uint8_t)(255 * sat(m0) + .5f), g->m1 = (int8_t)(127 * clampf(m1, -1, 1));
        const float band = fract(v * (1 / 6.f) + .1f);
        Ink a = paint[kind];
        if (band < .17f) a = kind == 0 ? ink(246, 55, 26) : light(a, .45f); /* every sixth hoop its own */
        const float lit = fog * (.35f + .5f * fog);
        g->tile[0] = (uint8_t)minf(255, a.r * lit), g->tile[1] = (uint8_t)minf(255, a.g * lit), g->tile[2] = (uint8_t)minf(255, a.b * lit);
        Ink gl = light(end, (1 - fog) * (1 - fog) * far);
        for (int k = 0; k < TB_NOTES; k++) {
            if (q->note[k].k <= 0) continue;
            const float b = (z - q->note[k].z) / (.35f + .16f * q->note[k].z), b2 = b * b;
            if (b2 >= 1) continue;
            const float l = (1 - b2) * (1 - b2) * q->note[k].k * minf(1, (27 - q->note[k].z) * .1f);
            gl.r += q->note[k].c.r * l, gl.g += q->note[k].c.g * l, gl.b += q->note[k].c.b * l;
        }
        const float near = sat((z - .75f) * .7f); /* (none on the wall beside the eye: it would be one flat colour) */
        gl = light(gl, .85f * near);
        const float gate = minf(in, TB_PART - in), wide = .10f + .5f * fw / 1.5f; /* the gate between two stretches */
        if (gate < .9f) {
            const float l = (gate < wide ? 1 : 0) + .4f * (1 - gate * (1 / .9f)) * (1 - gate * (1 / .9f)), k = l * (.25f + .75f * fog) * (.3f + .7f * near);
            const Ink w = mix(paint[(part + (in > TB_PART * .5f)) & 3], ink(255, 255, 255), .5f);
            gl.r += w.r * k, gl.g += w.g * k, gl.b += w.b * k;
        }
        g->glow[0] = (uint8_t)minf(255, gl.r), g->glow[1] = (uint8_t)minf(255, gl.g), g->glow[2] = (uint8_t)minf(255, gl.b);
        g->out = (uint8_t)(255 * fog);
        g->at = (uint8_t)(int)(256 * fract(d * .11f));
    }
}
static void tube_row(const Tube *q, int y, int dx, const uint8_t *need, float gain)
{
    /* the pieces: a pixel is on the wall between the last circle it is in and the first it is not */
    uint8_t piece[240];
    const float fy = y + .5f;
    int lo = 0, hi = 240, i = 0; /* (the pixels still inside every circle) */
    for (; i < TB_R && lo < hi; i++) {
        const float dy = fy - q->y[i], h2 = q->r2[i] - dy * dy;
        int a = hi, b = hi;
        if (h2 > 0) {
            const float h = rootf(h2);
            a = bound((int)(q->x[i] - h + .5f), lo, hi), b = bound((int)(q->x[i] + h + .5f), a, hi);
        }
        for (int x = lo; x < a; x++) piece[x] = (uint8_t)i;
        for (int x = b; x < hi; x++) piece[x] = (uint8_t)i;
        lo = a, hi = b;
    }
    for (int x = lo; x < hi; x++) piece[x] = TB_R - 1;
    const float k = 1.f / 255;
    for (int x = 0, o = 0; x < 240; x += dx, o++) {
        if (need && !need[x]) continue;
        const int n = piece[x] ? piece[x] : 1;
        const float fx = x + .5f, x0 = fx - q->x[n - 1], y0 = fy - q->y[n - 1], x1 = fx - q->x[n], y1 = fy - q->y[n];
        const float h0 = q->r2[n - 1] - x0 * x0 - y0 * y0, h1 = q->r2[n] - x1 * x1 - y1 * y1;
        const float f = h0 <= 0 ? 0 : h1 >= 0 ? 1 : h0 / (h0 - h1);
        const float a = anglef(y0 + (y1 - y0) * f, x0 + (x1 - x0) * f);
        const int at = bound((int)((q->r[n - 1] + (q->r[n] - q->r[n - 1]) * f) * 4), 0, TB_N - 1);
        const TubeWall *g = &q->wall[at];
        const float u = a * 1.90986f + g->uo, w = g->w * .5f;
        const float p = sat((integral(u + w) - integral(u - w)) * g->iw);
        const float ch = sat(g->m0 * k + g->m1 * (1.f / 127) * p);
        const float l = ch * (.76f + .24f * vc(a - 1.1f)), hole = 1 - ch, on = .14f + .86f * ch;
        /* outside: streaks along the tube, each its own place */
        const float c = (a * (1 / 6.2831853f) + 1 + q->spin) * TB_CELLS;
        const int cell = (int)c;
        const float side = c - cell - .5f, thin = maxf(0, 1 - 5 * side * side * 2);
        const float st = hole * thin * q->streak[(uint8_t)(g->at + q->ph[cell % TB_CELLS])] * g->out * k, sky = hole * g->out * k;
        row[o] = pack(ink(gain * (g->tile[0] * l + g->glow[0] * on + q->haze.r * sky + st * .75f),
                          gain * (g->tile[1] * l + g->glow[1] * on + q->haze.g * sky + st * .9f),
                          gain * (g->tile[2] * l + g->glow[2] * on + q->haze.b * sky + st)));
    }
}
