/* Harmony: the chord of each bar, a scale degree (cfg[CHORD]), by composition profile. Included by core.c.
 *
 * DEEP, ASCENT and CINEMATIC are 16-bar forms: an 8-bar statement and its answer, the answer reharmonised and
 * ending on a cadence, the last two bars of each phrase quickening toward the turn.
 * WALK is generative: a weighted walk over the degrees (functional pulls: subdominant to dominant, dominant home,
 * the submediant everywhere), kept as a 4-chord phrase memory. Each 8-bar phrase replays the remembered chords
 * with some redrawn (more with EVOLVE), and closes on a cadence: its last chord split, the dominant in bar 8.
 * Every 32 bars the key centre may move a fourth up and, 32 bars later, back home.
 * All of it is deterministic from SEED (its own random stream, so the layers' streams are untouched). */

/* COSMIC is a 16-bar form whose key lifts a major third every 16 bars (home, +4, +8, home: the three keys a major
 * third apart, each arrival a new sky); PEDAL two chords, hypnotic (dub, minimal); DARK the flat second against the
 * tonic (phrygian's own), sinking. (the numbers kept from release to release: sessions store them) */
enum { COMP_MANUAL, COMP_DEEP, COMP_ASCENT, COMP_CINEMATIC, COMP_WALK, COMP_COSMIC, COMP_PEDAL, COMP_DARK,
       COMP_SLOW, COMP_LAMENT, COMP_N };

static const uint8_t harmony_forms[COMP_N - 1][16] = {
    {0, 0, 3, 3, 5, 5, 4, 4, 5, 5, 3, 3, 0, 6, 4, 4}, /* DEEP: i iv VI v | VI iv i VII v */
    {0, 0, 2, 2, 3, 3, 5, 4, 0, 2, 3, 5, 6, 6, 4, 4}, /* ASCENT: rising roots, harmonic rhythm doubling */
    {0, 0, 5, 5, 2, 2, 6, 6, 0, 0, 5, 5, 3, 3, 4, 4}, /* CINEMATIC: i VI III VII | i VI iv v */
    {0},                                              /* (WALK: generated) */
    {0, 0, 5, 5, 2, 2, 6, 6, 0, 0, 3, 3, 5, 5, 6, 6}, /* COSMIC: i VI III VII | i iv VI VII, the VII lifting */
    {0, 0, 0, 0, 3, 3, 0, 0, 0, 0, 0, 0, 3, 3, 5, 6}, /* PEDAL: i iv i | i iv VI VII */
    {0, 0, 1, 1, 0, 0, 6, 6, 0, 0, 1, 1, 5, 5, 1, 0}, /* DARK: i bII i VII | i bII VI bII i */
    {0, 0, 0, 0, 5, 5, 5, 5, 3, 3, 3, 3, 6, 6, 6, 6}, /* SLOW: i VI iv VII, four bars each (the Berlin school's) */
    {0, 0, 6, 6, 5, 5, 4, 4, 0, 0, 6, 6, 3, 3, 4, 4}, /* LAMENT: the bass stepping down, i VII VI v | i VII iv v */
};

/* walk weights, from (row) to (column) */
static const uint8_t harmony_walk[7][7] = {
    {0, 2, 6, 9, 4, 9, 5},  /* i   -> iv, VI, III, VII */
    {2, 0, 1, 3, 10, 1, 6}, /* ii  -> v, VII */
    {3, 1, 0, 6, 2, 9, 4},  /* III -> VI, iv */
    {6, 4, 2, 0, 10, 3, 6}, /* iv  -> v, i, VII */
    {12, 1, 2, 2, 0, 7, 1}, /* v   -> i, deceptive VI */
    {3, 6, 6, 9, 6, 0, 4},  /* VI  -> iv, ii, III, v */
    {10, 1, 6, 3, 4, 2, 0}, /* VII -> i, III */
};

static uint8_t walk_mem[4];
static int walk_valid, key_moved, key_home, chord_changes;
static uint32_t harmony_rng;

static uint32_t harmony_random(void)
{
    uint32_t x = harmony_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return harmony_rng = x ? x : 1u;
}

static void harmony_reset(void)
{
    harmony_rng = (uint32_t)(cfg[SEED] + 1) * 2654435761u ^ 0x68A12u;
    walk_valid = 0;
    key_moved = 0;
}

/* the next chord of the walk from `from`; cadence: extra pull to the dominant (and to VII) */
static int harmony_pick(int from, int cadence, int avoid)
{
    int w[7], sum = 0;
    for (int d = 0; d < 7; d++) {
        w[d] = harmony_walk[from][d];
        if (cadence && d == 4) w[d] += 12;
        if (cadence && d == 6) w[d] += 3;
        if (md_v[MD_TENS] > 0 && d != 0) w[d] += (int)(md_v[MD_TENS] * (d == 1 || d == 6 ? 8 : d == 4 ? 5 : 0));
        if (md_v[MD_TENS] > 0 && d == 0) w[d] -= (int)(md_v[MD_TENS] * .7f * w[d]);
        if (md_v[MD_TENS] < 0 && d == 0 && from != 0) w[d] += (int)(-md_v[MD_TENS] * 10);
        if (d == avoid) w[d] /= 3;
        sum += w[d];
    }
    int pick = (int)(harmony_random() % (uint32_t)sum);
    for (int d = 0; d < 7; d++) {
        pick -= w[d];
        if (pick < 0) return d;
    }
    return 0;
}

static void walk_phrase(void)
{
    if (!walk_valid) {
        walk_mem[0] = 0;
        for (int i = 1; i < 4; i++) walk_mem[i] = (uint8_t)harmony_pick(walk_mem[i - 1], i == 3, -1);
        walk_valid = 1;
        return;
    }
    /* redraw some of slots 1..3 (the tonic opening stays): EVOLVE 0 keeps the loop, 100 redraws ~60 % */
    for (int i = 1; i < 4; i++)
        if ((int)(harmony_random() % 100u) < 10 + md_evo / 2 - (fxp[FX_MEM] > 50 ? (fxp[FX_MEM] - 50) / 5 : 0))
            walk_mem[i] = (uint8_t)harmony_pick(walk_mem[i - 1], i == 3, i < 3 ? walk_mem[i + 1] : -1);
}

/* the chord for absolute bar `bar` (called on each bar's first step) */
static int harmony_chord(int bar)
{
    int b = bar % 16;
    if (composition >= COMP_DEEP && composition <= COMP_CINEMATIC) return harmony_forms[composition - 1][b];
    if (composition == COMP_COSMIC && b == 0 && bar > 0) { /* the lift: home, +4, +8, home */
        static const uint8_t OFF[4] = {0, 4, 8, 0};
        if (!key_moved) key_home = cfg[ROOT]; /* (home: where it was when not lifted; ROOT by hand clears key_moved) */
        int off = OFF[(bar / 16) % 4];
        cfg[ROOT] = (key_home + off) % 12;
        key_moved = off != 0;
    }
    if (composition >= COMP_COSMIC) return harmony_forms[composition - 1][b];
    /* WALK */
    int slot = (bar % 8) / 2;
    if (bar % 8 == 0) {
        if (bar % 32 == 0 && bar > 0) { /* the key centre: a fourth up, or home again */
            if (key_moved) {
                cfg[ROOT] = key_home;
                key_moved = 0;
            } else if ((int)(harmony_random() % 100u) < md_evo) {
                key_home = cfg[ROOT];
                cfg[ROOT] = (cfg[ROOT] + 5) % 12;
                key_moved = 1;
            }
        }
        walk_phrase();
    }
    if (bar % 8 == 7 && walk_mem[3] != 4) return 4; /* the cadence: the last bar on the dominant */
    return walk_mem[slot];
}

static void harmony_bar(int s)
{
    if (!composition || manual_harmony || cfg[FREEZE] || cap_end || cap_wait) return;
    int c = harmony_chord(s / 16);
    /* TENSION in a form: high, the second half's tonic put off (a deceptive VI); low, a phrase's last chord comes home */
    if (composition != COMP_WALK) {
        if (md_v[MD_TENS] > .5f && c == 0 && s / 16 % 16 >= 8) c = 5;
        else if (md_v[MD_TENS] < -.5f && s / 16 % 8 == 7) c = 0;
    }
    if (c != cfg[CHORD]) chord_changes++;
    cfg[CHORD] = c;
}
