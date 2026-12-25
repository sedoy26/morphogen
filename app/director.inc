/* The big controls and the director. Included by core.c, before the harmony.
 *
 * DENSITY, MEMORY and TENSION (the MACROS page; 50 the middle: nothing changed) each move many things at once, on top
 * of what the scene's own pages say, never rewriting them:
 *   DENSITY  how many of a pattern's steps strike, how often the pulse strikes and the phrases sing
 *   MEMORY   up: the patterns, the chord walk and the motif change less, and the scene's own theme comes back;
 *            down: they change more
 *   TENSION  up: the voices wander further and meet less, the pulse quickens, the harmony puts off the tonic;
 *            down: it comes home
 *
 * The director (the DIRECTOR page) leads the scene through eight states, moving the same controls and the ensemble's
 * coherence by DEPTH: still, emerging, in orbit, gathering, resolved, fractured, dissolving, the theme's return. AUTO
 * moves on by itself, PACE sets how soon; HOLD stays; OFF does nothing. Turning STATE goes there at once. The hands
 * come first: a COHERENCE set by hand, a held key, FREEZE, a capture are never touched. */
enum { DIR_OFF, DIR_AUTO, DIR_HOLD };
enum { DS_STILL, DS_EMERGE, DS_ORBIT, DS_GATHER, DS_RESOLVE, DS_FRACTURE, DS_DISSOLVE, DS_RETURN, DS_N };
enum { MD_COH, MD_DENS, MD_TENS, MD_PHR, MD_BRI, MD_N };
static const int8_t dir_move[DS_N][MD_N] = {
    /* coherence, density, tension, phrases, brightness (-100 .. 100) */
    {35, -75, -50, -60, -35}, /* STILL */
    {-10, -30, -15, 30, -10}, /* EMERGE */
    {-30, 0, 5, 20, 0},       /* ORBIT */
    {20, 50, 45, 0, 35},      /* GATHER */
    {90, 10, -75, 10, 15},    /* RESOLVE */
    {-85, 30, 90, -30, 35},   /* FRACTURE */
    {-45, -50, 20, -20, -30}, /* DISSOLVE */
    {30, 5, -35, 75, 5},      /* RETURN */
};
static float dir_v[MD_N];         /* the director's moves now, gliding (-1 .. 1, DEPTH in them) */
static float md_v[MD_N];          /* ... with the MACROS: what the engine plays by */
static int md_evo;                /* EVOLVE as MEMORY leaves it, 0 .. 100 */
static int dir_age, dir_last = -1; /* bars in this state; the state */
static int tacet;                 /* the parts resting now (bits 0 .. 3 the layers, 4 the pulse): SILENCE */
static void mot_home(void);       /* (ensemble.inc: the scene's own theme back) */

static uint32_t dir_hash(uint32_t a)
{
    uint32_t h = (uint32_t)(cfg[SEED] + 1) * 2654435761u ^ a * 0x27d4eb2fu;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}
/* the controls as they stand (once a block, and at a step) */
static void macro_now(void)
{
    for (int i = 0; i < MD_N; i++) md_v[i] = dir_v[i];
    md_v[MD_DENS] = clampf(md_v[MD_DENS] + (fxp[FX_DENS] - 50) * .02f, -1, 1);
    md_v[MD_TENS] = clampf(md_v[MD_TENS] + (fxp[FX_TENS] - 50) * .02f, -1, 1);
    md_v[MD_PHR] = clampf(md_v[MD_PHR] + .5f * (md_v[MD_DENS] - dir_v[MD_DENS]), -1, 1);
    const int m = fxp[FX_MEM];
    md_evo = bound(cfg[EVO] * (100 - m) / 50, 0, 100);
}
/* x (0 .. 100) moved toward 100 or toward 0 by d (-1 .. 1) */
ENS_INL static int toward(int x, float d) { return (int)(d >= 0 ? x + (100 - x) * .7f * d : x * (1 + .85f * d)); }

static void director_reset(void) /* a scene begins */
{
    dir_last = -1;
    dir_age = 0;
    tacet = 0;
}
static void director_step(int s) /* a sixteenth */
{
    const int held = cfg[FREEZE] || cap_end || cap_wait;
    if (fxp[FX_DSTATE] != dir_last) { /* a new scene, or STATE turned: there now */
        dir_last = fxp[FX_DSTATE];
        dir_age = 0;
        if (dir_last == DS_RETURN && fxp[FX_DIR] != DIR_OFF) mot_home();
    } else if (s % 16 == 0 && s > 0 && !held && fxp[FX_DIR] == DIR_AUTO) {
        static const uint8_t bars[6] = {24, 16, 12, 8, 4, 2};
        int len = bars[bound(fxp[FX_DPACE] * 6 / 101, 0, 5)];
        if (dir_last == DS_ORBIT) len *= 2;
        if (dir_last == DS_RESOLVE || dir_last == DS_FRACTURE) len = (len + 1) / 2;
        if (++dir_age >= len) {
            int to = (dir_last + 1) % DS_N;
            if (to == DS_FRACTURE && dir_hash((uint32_t)s) % 100 >= 55) to = DS_DISSOLVE; /* (not every time) */
            dir_last = fxp[FX_DSTATE] = to;
            dir_age = 0;
            if (to == DS_RETURN) mot_home();
        }
    }
    const float depth = fxp[FX_DIR] == DIR_OFF ? 0 : fxp[FX_DDEPTH] * .0001f;
    for (int i = 0; i < MD_N; i++) dir_v[i] += (dir_move[dir_last][i] * depth - dir_v[i]) * .06f; /* (about a bar) */
    if (s % 32 == 0 && !held) { /* SILENCE: which parts rest for the next two bars (the bass half as often) */
        tacet = 0;
        for (int l = 0; l < 5; l++)
            if (dir_hash((uint32_t)(s / 32 * 8 + l) + 77u) % 200 < (uint32_t)(l ? fxp[FX_SIL] : fxp[FX_SIL] / 2))
                tacet |= 1 << l;
    }
    macro_now();
}
