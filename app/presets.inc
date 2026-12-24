/* The eight factory scenes. Included by core.c.
 *
 * Every one is a progression, not a loop: at least three layers generate, the harmony is a 16-bar form or the
 * generative walk (harmony.inc), and the patterns mutate (EVOLVE, MUTATION). Layer lengths other than 16 run
 * against the bar (polymeter), so the parts realign only over many bars.
 *
 * Layer parameters, in enum order:
 *   MACHINE GEN MODE LEVEL PAN LENGTH HITS ROTATE PROB RANGE ATTACK RELEASE INDEX RATIO FEEDBACK DETUNE DELAY REVERB
 *   LFO_RATE LFO_DEPTH LFO_SHAPE LFO_TARGET GATE MUTATION LOCK
 * MACHINE: 0 ACID 1 DUB 2 FRACTAL 3 DRIFT 4 GLITCH 5 RESONANCE 6 POLY 7 TEXTURE
 * GEN: 0 euclid 1 turing 2 walk 3 arp 4 chord 5 drone 6 cellular 7 markov 8 counterpoint 9 convergence
 * MODE: 0 follow (MIDI) 1 generate 2 respond 3 off */

typedef struct {
    const char *name;
    uint8_t root, scale, comp, act, evo, color, space, swing, focus;
    uint16_t seed;
    uint8_t layer[4][LPARAMS];
} Preset;
/* each scene's ensemble tone (cutoff, resonance, bloom, drive, octave, width) and its hall and delay (size, damping,
 * mix, delay time 0 1/8 .. 4 1/2, delay feedback, hall modulation) */
static const uint8_t scene_tone[8][6] = {
    {72, 22, 55, 10, 2, 70}, {80, 18, 35, 25, 2, 55}, {88, 35, 45, 0, 3, 75}, {65, 15, 70, 0, 2, 85},
    {70, 30, 40, 30, 2, 50}, {60, 25, 60, 5, 2, 90},  {75, 40, 35, 20, 2, 65}, {55, 30, 80, 45, 1, 80}};
static const uint8_t scene_fx[8][6] = {
    {72, 45, 60, 2, 35, 50}, {55, 35, 45, 1, 45, 40}, {65, 25, 55, 3, 50, 70}, {90, 55, 70, 4, 30, 60},
    {60, 40, 50, 1, 40, 45}, {85, 50, 65, 3, 45, 80}, {70, 60, 55, 2, 55, 55}, {95, 65, 75, 4, 35, 90}};

/* each scene's sound fabric (ensemble.inc): the keys' attack, decay, sustain, release; the pulse's rate, length,
 * density, level; its figure's shape (0 up, 1 down, 2 up-down, 3 walk), span, stray, accent; the phrases' how often,
 * length, range, answer; the sends (pulse echo, pulse hall, keys echo, keys hall) */
static const uint8_t scene_fabric[8][20] = {
    {12, 45, 60, 55, 25, 20, 55, 45, 0, 30, 15, 35, 30, 40, 40, 60, 20, 55, 20, 45},
    {8, 40, 55, 45, 50, 60, 70, 50, 2, 50, 25, 45, 45, 55, 55, 75, 25, 45, 20, 40},
    {4, 35, 40, 50, 60, 40, 60, 55, 3, 60, 35, 50, 40, 45, 60, 60, 35, 50, 25, 45},
    {25, 60, 70, 75, 15, 100, 35, 35, 0, 70, 10, 25, 25, 60, 70, 50, 15, 70, 15, 60},
    {10, 45, 55, 55, 40, 40, 60, 45, 3, 45, 30, 40, 40, 50, 50, 65, 25, 50, 20, 45},
    {15, 50, 60, 65, 30, 60, 50, 40, 2, 55, 10, 30, 35, 50, 55, 55, 20, 60, 20, 55},
    {5, 30, 45, 40, 75, 20, 80, 65, 1, 40, 40, 60, 35, 40, 45, 70, 35, 40, 25, 35},
    {20, 55, 65, 70, 35, 80, 55, 50, 2, 65, 20, 40, 30, 55, 65, 60, 20, 65, 20, 55}};

/* the building blocks: acid bass, dub stabs, fractal line */
#define P_BASS 0, 0, 1, 62, 50, 16, 5, 0, 100, 2, 8, 42, 45, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 12, 0
#define P_DUB 1, 4, 1, 38, 42, 16, 2, 0, 100, 2, 20, 62, 42, 2, 20, 20, 42, 40, 9, 18, 0, 0, 66, 12, 0
/* THE ENSEMBLE (ensemble.inc): timbre, level, bars a cycle, voices, excursion reach, excursion %, tuning (1 just,
 * 2 quarter, 3 sixth, 4 harmonic), breathing (attack, release), brightness, span, unison width, glide, delay,
 * reverb, wander rate, wander depth, hold, grain */
#define E(tim, lev, bars, vox, reach, prob, tun, att, rel, idx, span, wid, gl, dly, rev, rate, depth, hold, grain)     \
    tim, 9, 1, lev, 50, bars, vox, reach, prob, tun, att, rel, idx, span, wid, gl, dly, rev, rate, depth, 0, 0, hold, \
        grain, 0
enum { CHOIR, GLASS, ORGAN, BOWED, VAPOR, SHIMMER, REED, ABYSS };

static const Preset presets[8] = {
    /* the choir in just intonation over a dub bass; eight voices drift a quarter of a tone and more, meet on the chord */
    {"DEEP CURRENT", 2, 0, COMP_DEEP, 58, 30, 48, 62, 0, 3, 28,
     {{P_BASS},
      {P_DUB},
      {2, 7, 1, 36, 64, 16, 4, 0, 85, 2, 8, 42, 52, 3, 20, 6, 29, 38, 9, 18, 0, 0, 33, 20, 0},
      {E(CHOIR, 84, 8, 8, 1, 30, 1, 50, 60, 40, 5, 45, 45, 15, 75, 25, 55, 35, 10)}}},
    /* an organ in quarter tones under two lines in counterpoint, a walking bass */
    {"COUNTERPOINT", 9, 2, COMP_WALK, 60, 42, 52, 58, 8, 3, 129,
     {{0, 1, 1, 64, 50, 16, 6, 0, 100, 2, 8, 42, 45, 2, 30, 6, 4, 3, 9, 18, 0, 0, 45, 25, 0},
      {6, 3, 1, 34, 36, 12, 7, 0, 85, 2, 10, 50, 40, 2, 20, 18, 38, 40, 7, 22, 2, 0, 40, 15, 0},
      {2, 8, 1, 40, 64, 16, 6, 0, 92, 3, 8, 42, 50, 3, 20, 6, 29, 40, 9, 18, 0, 0, 36, 18, 0},
      {E(ORGAN, 76, 4, 7, 2, 45, 2, 40, 50, 35, 4, 35, 40, 20, 65, 35, 42, 30, 5)}}},
    /* glass bells in sixth tones, cellular rhythms ticking through them */
    {"CELL GARDEN", 4, 3, COMP_CINEMATIC, 62, 55, 58, 64, 0, 3, 230,
     {{0, 6, 1, 64, 50, 16, 6, 2, 100, 2, 8, 42, 48, 2, 40, 6, 4, 3, 9, 18, 0, 0, 45, 18, 0},
      {5, 1, 1, 38, 34, 13, 5, 0, 88, 2, 6, 48, 44, 3, 20, 10, 45, 40, 6, 24, 1, 3, 30, 30, 0},
      {4, 7, 1, 32, 68, 7, 4, 0, 80, 3, 4, 36, 50, 2, 24, 8, 30, 36, 11, 20, 3, 0, 28, 22, 0},
      {E(GLASS, 76, 6, 8, 3, 35, 3, 45, 55, 55, 5, 40, 50, 25, 70, 30, 60, 25, 30)}}},
    /* a shimmer of octaves, slow sixteen-bar breaths, an arpeggio climbing */
    {"SLOW ASCENT", 5, 1, COMP_ASCENT, 42, 30, 40, 76, 0, 3, 331,
     {{0, 0, 1, 58, 50, 16, 3, 0, 100, 2, 20, 60, 30, 2, 30, 6, 4, 3, 9, 18, 0, 0, 70, 10, 0},
      {1, 4, 1, 34, 42, 16, 1, 0, 100, 2, 45, 85, 42, 2, 20, 20, 42, 50, 5, 20, 0, 0, 90, 12, 0},
      {2, 1, 1, 40, 62, 10, 4, 0, 85, 3, 12, 50, 48, 3, 20, 6, 45, 50, 8, 18, 0, 1, 40, 25, 0},
      {E(SHIMMER, 78, 16, 8, 1, 25, 1, 70, 80, 45, 6, 30, 60, 30, 80, 15, 45, 45, 5)}}},
    /* reeds bending to the harmonic series' 7th and 11th over a modal walk */
    {"MODAL WALK", 7, 4, COMP_WALK, 64, 50, 55, 58, 14, 3, 432,
     {{0, 7, 1, 64, 50, 16, 7, 1, 100, 2, 8, 42, 46, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 20, 0},
      {6, 0, 1, 34, 40, 12, 3, 0, 100, 2, 15, 60, 40, 2, 20, 22, 38, 40, 6, 20, 0, 0, 55, 12, 0},
      {2, 3, 1, 38, 64, 6, 5, 0, 90, 3, 8, 42, 52, 3, 20, 6, 40, 36, 9, 18, 0, 0, 30, 15, 0},
      {E(REED, 74, 8, 6, 2, 40, 4, 40, 55, 40, 4, 40, 45, 20, 65, 30, 50, 30, 10)}}},
    /* breath through noise, rung at each voice's pitch, wide quarter-tone drift on the pentatonic */
    {"PENTA DRIFT", 1, 5, COMP_DEEP, 56, 40, 44, 72, 0, 3, 533,
     {{0, 2, 1, 62, 50, 16, 5, 0, 100, 2, 8, 42, 42, 2, 32, 6, 4, 3, 9, 18, 0, 0, 45, 15, 0},
      {P_DUB},
      {5, 7, 1, 36, 62, 11, 5, 0, 85, 3, 6, 46, 46, 3, 20, 10, 40, 45, 7, 22, 0, 0, 32, 20, 0},
      {E(VAPOR, 86, 12, 8, 1, 30, 2, 60, 70, 50, 5, 50, 55, 20, 80, 20, 70, 30, 15)}}},
    /* bowed strings in sixth tones against an acid bass and glitch */
    {"NIGHT ENGINE", 0, 2, COMP_WALK, 70, 45, 62, 56, 20, 3, 634,
     {{0, 0, 1, 66, 50, 16, 7, 3, 100, 2, 6, 40, 55, 2, 55, 6, 6, 3, 12, 24, 0, 0, 42, 15, 0},
      {4, 0, 1, 32, 36, 9, 4, 0, 90, 2, 4, 36, 50, 2, 24, 8, 30, 34, 10, 20, 0, 0, 28, 20, 0},
      {2, 8, 1, 40, 64, 16, 6, 0, 92, 2, 8, 42, 52, 3, 20, 6, 32, 36, 9, 18, 0, 0, 33, 18, 0},
      {E(BOWED, 76, 4, 6, 2, 40, 3, 35, 50, 45, 4, 45, 35, 25, 60, 35, 45, 30, 20)}}},
    /* the ensemble alone with a pulse: deep voices drifting through the harmonic series, meeting and parting */
    {"CONVERGENCE", 2, 0, COMP_WALK, 60, 35, 45, 70, 0, 3, 735,
     {{0, 0, 1, 56, 50, 16, 4, 0, 100, 2, 10, 46, 40, 2, 30, 6, 4, 3, 9, 18, 0, 0, 50, 12, 0},
      {2, 8, 1, 30, 64, 16, 4, 0, 80, 2, 8, 42, 48, 3, 20, 6, 32, 40, 9, 18, 0, 0, 36, 15, 0},
      {2, 7, 3, 54, 64, 16, 5, 0, 90, 2, 8, 42, 52, 3, 20, 6, 29, 30, 9, 18, 0, 0, 33, 20, 0},
      {E(ABYSS, 88, 8, 8, 2, 40, 4, 55, 65, 45, 6, 50, 50, 20, 75, 25, 85, 30, 15)}}},
};

const char *morph_preset_name(int s) { return presets[s & 7].name; }

/* build the scenes from the table; the live state is then scene 0 */
static void presets_build(void)
{
    for (int s = 0; s < 8; s++) {
        const Preset *p = &presets[s];
        cfg[ROOT] = p->root;
        cfg[SCALE] = p->scale;
        cfg[ACT] = p->act;
        cfg[EVO] = p->evo;
        cfg[COLOR] = p->color;
        cfg[SPACE] = p->space;
        cfg[SWING] = p->swing;
        cfg[FOCUS] = p->focus;
        cfg[SEED] = p->seed;
        cfg[MASK] = 8; /* the ensemble alone: its pulse and phrases are the sequence (the grid parts kept, muted) */
        cfg[FREEZE] = 0;
        cfg[CHORD] = 0;
        cfg[NOTE_A] = 0;
        for (int l = 0; l < 4; l++) {
            for (int j = 0; j < LPARAMS; j++) lp[l][j] = p->layer[l][j];
            layer_defaults(lp[l]);
            if (lp[l][GEN] == 9)
                for (int j = 0; j < 6; j++) lp[l][CUTOFF + j] = scene_tone[s][j];
        }
        for (int j = 0; j < 6; j++) fxp[j] = scene_fx[s][j];
        fx_extras();
        for (int j = 0; j < 20; j++) fxp[FX_KA + j] = scene_fabric[s][j];
        reseed();
        composition = p->comp;
        manual_harmony = 0;
        scene_store(s);
    }
    scene_load(0);
}
