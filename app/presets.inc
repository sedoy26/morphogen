/* The twenty-four factory scenes: the first eight, the ensemble alone with its pulse and phrases; the other sixteen,
 * genres, each with the grid parts its style needs on (scene_mask). Included by core.c.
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
static const uint8_t scene_tone[NSCENES][6] = {
    {72, 22, 55, 10, 2, 70}, {92, 10, 15, 5, 3, 45}, {78, 25, 30, 0, 2, 75}, {65, 15, 70, 0, 2, 85},
    {70, 30, 40, 30, 2, 50}, {60, 25, 60, 5, 2, 90},  {52, 45, 30, 35, 1, 65}, {55, 30, 80, 45, 2, 80},
    /* DUB TECHNO .. ARP RUSH */
    {48, 25, 40, 15, 1, 75}, {62, 30, 35, 30, 2, 55}, {82, 20, 45, 0, 3, 70}, {44, 20, 55, 25, 2, 95},
    {75, 45, 35, 35, 2, 60}, {100, 10, 30, 0, 3, 90},  {52, 15, 40, 20, 2, 55}, {85, 25, 50, 10, 3, 85},
    /* CINE TENSION .. FELT PIANO */
    {50, 25, 65, 30, 1, 80}, {70, 50, 40, 20, 2, 95}, {96, 5, 20, 0, 1, 85}, {58, 40, 55, 25, 2, 65},
    {90, 15, 35, 0, 2, 75}, {55, 45, 50, 25, 2, 85}, {45, 20, 60, 85, 1, 90}, {70, 5, 15, 0, 2, 40}};
static const uint8_t scene_fx[NSCENES][6] = {
    {72, 45, 60, 2, 35, 50}, {55, 35, 45, 1, 45, 40}, {65, 25, 55, 3, 50, 70}, {90, 55, 70, 4, 30, 60},
    {60, 40, 50, 1, 40, 45}, {85, 50, 65, 3, 45, 80}, {70, 60, 55, 2, 55, 55}, {95, 65, 75, 4, 35, 90},
    {80, 60, 55, 3, 72, 45}, {50, 35, 35, 1, 50, 30}, {60, 40, 45, 1, 35, 40}, {98, 70, 85, 4, 45, 85},
    {55, 30, 40, 0, 55, 50}, {92, 50, 70, 4, 20, 70}, {65, 70, 45, 2, 30, 40}, {85, 40, 60, 3, 50, 60},
    {88, 50, 65, 4, 35, 60}, {80, 35, 60, 3, 65, 95}, {90, 40, 65, 4, 25, 30}, {70, 40, 45, 3, 62, 50},
    {70, 35, 45, 2, 20, 25}, {65, 40, 45, 1, 68, 70}, {96, 60, 70, 4, 40, 50}, {55, 60, 40, 2, 15, 20}};
/* the layers playing (A bass, B, C, D the ensemble): the first eight the ensemble alone (its pulse and phrases the
 * sequence, the grid parts kept, muted); the genres theirs */
static const uint8_t scene_mask[NSCENES] = {8,  8,  8,  8,  8,  8,  8, 8,  15, 13, 14, 11,
                                             15, 8, 15, 11, 11, 14, 10, 13, 15, 15, 9, 14};

/* each scene's sound fabric (ensemble.inc): the keys' attack, decay, sustain, release; the pulse's rate, length,
 * density, level; its figure's shape (0 up, 1 down, 2 up-down, 3 walk), span, stray, accent; the phrases' how often,
 * length, range, answer; the sends (pulse echo, pulse hall, keys echo, keys hall) */
static const uint8_t scene_fabric[NSCENES][20] = {
    {12, 45, 60, 55, 25, 20, 55, 45, 0, 30, 15, 35, 30, 40, 40, 60, 20, 55, 20, 45},
    {8, 40, 55, 45, 50, 60, 70, 50, 2, 50, 25, 45, 45, 55, 55, 75, 25, 45, 20, 40},
    {4, 35, 40, 50, 60, 40, 60, 55, 3, 60, 35, 50, 40, 45, 60, 60, 35, 50, 25, 45},
    {25, 60, 70, 75, 15, 100, 35, 35, 0, 70, 10, 25, 25, 60, 70, 50, 15, 70, 15, 60},
    {10, 45, 55, 55, 40, 40, 60, 45, 3, 45, 30, 40, 40, 50, 50, 65, 25, 50, 20, 45},
    {15, 50, 60, 65, 30, 60, 50, 40, 2, 55, 10, 30, 35, 50, 55, 55, 20, 60, 20, 55},
    {5, 30, 45, 40, 75, 20, 80, 65, 1, 40, 40, 60, 35, 40, 45, 70, 35, 40, 25, 35},
    {20, 55, 65, 70, 35, 80, 55, 50, 2, 65, 20, 40, 30, 55, 65, 60, 20, 65, 20, 55},
    /* DUB TECHNO: chord stabs on the pulse, drowned in echo */
    {10, 45, 60, 55, 30, 25, 45, 35, 3, 25, 10, 35, 10, 35, 25, 40, 75, 50, 45, 45},
    /* ACID LINE: the line is the bass; the pulse a quiet tick */
    {5, 35, 50, 40, 55, 15, 40, 18, 2, 30, 15, 60, 20, 40, 35, 45, 30, 20, 25, 30},
    /* MINIMAL PULSE: a steady figure going up and down, few phrases */
    {6, 40, 50, 45, 65, 35, 85, 50, 2, 40, 8, 45, 12, 40, 30, 35, 35, 35, 25, 35},
    /* DARK AMBIENT: hardly a pulse; long keys */
    {40, 70, 75, 90, 8, 60, 15, 10, 3, 30, 10, 15, 15, 70, 40, 60, 20, 80, 20, 75},
    /* IDM GLITCH: a broken figure, strays and accents */
    {2, 30, 40, 30, 72, 20, 65, 40, 3, 75, 80, 75, 45, 45, 70, 70, 45, 35, 30, 35},
    /* BEATING DRONES: no pulse to speak of; held tones */
    {50, 75, 85, 95, 5, 80, 10, 6, 0, 20, 5, 10, 10, 80, 30, 50, 10, 85, 15, 80},
    /* LO-FI KEYS: soft chord stabs, a walking figure */
    {8, 50, 55, 60, 35, 40, 55, 40, 3, 40, 20, 40, 25, 45, 40, 55, 30, 45, 30, 45},
    /* ARP RUSH: a fast arpeggio climbing over two octaves */
    {4, 35, 55, 45, 95, 70, 95, 65, 0, 75, 5, 50, 20, 45, 40, 40, 45, 50, 30, 45},
    /* CINE TENSION: a low pulse that quickens, long lines */
    {25, 60, 70, 70, 35, 20, 50, 35, 3, 35, 45, 70, 40, 70, 55, 60, 25, 65, 20, 60},
    /* ALIEN SIGNAL: broken signals, wide leaps */
    {3, 45, 40, 60, 60, 80, 45, 45, 3, 90, 70, 65, 50, 60, 100, 40, 65, 60, 45, 60},
    /* TINTINNABULI: hardly a pulse, the two voices the whole of it */
    {6, 60, 45, 75, 12, 30, 30, 20, 0, 40, 0, 20, 100, 75, 50, 30, 20, 75, 15, 65},
    /* BERLIN SCHOOL: the sequencer is the bass and the line; the pulse shadows it */
    {10, 50, 65, 55, 60, 60, 60, 30, 2, 50, 10, 40, 30, 60, 60, 50, 45, 40, 35, 45},
    /* GAMELAN: the gongs' cycle in the grid, the pulse the frame's ticking */
    {2, 45, 30, 60, 45, 40, 60, 35, 2, 60, 5, 55, 25, 50, 45, 45, 10, 45, 10, 50},
    /* PSYDUB: a loose skank into the echo */
    {8, 40, 55, 50, 45, 35, 50, 40, 3, 45, 30, 50, 35, 50, 60, 65, 80, 45, 55, 45},
    /* DRONE METAL: no pulse; slow, heavy, held */
    {30, 70, 90, 85, 5, 60, 10, 8, 1, 15, 5, 40, 20, 80, 30, 30, 10, 60, 10, 55},
    /* FELT PIANO: a hand wandering, long rests */
    {4, 55, 35, 60, 35, 45, 40, 40, 3, 55, 10, 35, 55, 65, 60, 70, 15, 50, 10, 45}};
/* the stars: the share of chord changes a voice soars to a high chord tone (ensemble.inc, star_step) */
static const uint8_t scene_stars[NSCENES] = {35, 30, 30, 45, 30, 35, 25, 50, 40, 10, 25, 60,
                                              20, 70, 25, 50, 45, 55, 20, 35, 15, 20, 30, 25};
/* the MACROS (DENSITY, MEMORY, TENSION: 50 the middle), the director (DIRECTOR 0 OFF 1 AUTO 2 HOLD, STATE it begins
 * in, PACE, DEPTH), the lines (SECOND, SILENCE, LANES, VARY) */
static const uint8_t scene_dir[NSCENES][11] = {
    {50, 60, 50, 1, 1, 40, 55, 45, 15, 0, 30},  {50, 55, 50, 1, 2, 45, 45, 70, 10, 45, 35},
    {50, 45, 50, 1, 1, 50, 50, 30, 20, 60, 40}, {50, 65, 45, 1, 0, 25, 60, 40, 15, 30, 25},
    {50, 55, 50, 1, 2, 45, 50, 45, 15, 40, 35}, {50, 50, 50, 1, 1, 35, 55, 35, 25, 45, 30},
    {50, 45, 55, 1, 2, 60, 55, 30, 10, 50, 45}, {50, 60, 50, 1, 1, 40, 60, 50, 15, 0, 30},
    /* DUB TECHNO .. ARP RUSH */
    {50, 65, 50, 1, 2, 40, 40, 15, 12, 25, 20}, {50, 45, 50, 1, 2, 55, 40, 10, 8, 45, 30},
    {50, 75, 50, 1, 2, 25, 25, 20, 0, 0, 15},   {50, 60, 50, 1, 0, 15, 50, 35, 30, 20, 40},
    {50, 30, 55, 1, 2, 80, 55, 25, 20, 70, 60}, {50, 60, 50, 1, 2, 15, 35, 25, 10, 0, 20},
    {50, 60, 45, 1, 2, 45, 35, 35, 18, 35, 30}, {50, 55, 50, 1, 2, 50, 40, 25, 5, 40, 25},
    /* CINE TENSION .. FELT PIANO */
    {45, 55, 62, 1, 1, 45, 75, 40, 20, 20, 40}, {50, 35, 58, 1, 1, 60, 65, 40, 30, 80, 65},
    {50, 75, 40, 1, 2, 25, 30, 100, 22, 0, 25}, {50, 65, 50, 1, 1, 30, 45, 20, 6, 60, 25},
    {50, 75, 45, 1, 2, 35, 35, 25, 5, 0, 20},   {50, 50, 50, 1, 2, 50, 50, 30, 20, 55, 40},
    {45, 60, 58, 1, 1, 15, 55, 30, 10, 0, 20},  {48, 60, 42, 1, 2, 40, 40, 50, 35, 30, 45}};
/* the genres' illusions (HAAS, TARTINI, DEUTSCH, DOPPLER): BEATING DRONES' difference tones and phantom
 * melody; the others none */
static const uint8_t scene_illusion[NSCENES][4] = {[13] = {20, 55, 35, 0}, [17] = {25, 20, 0, 45}, [22] = {30, 40, 0, 0}};
/* the genres' textures (waves.inc): TYPE, LEVEL, MOTION, TONE; {0}: none, the notes alone */
static const uint8_t scene_wave[NSCENES][4] = {
    {1, 65, 40, 30}, {0, 0, 50, 40},  {7, 70, 55, 25}, {5, 65, 40, 30}, {0, 0, 50, 40},  {2, 65, 45, 35},
    {8, 60, 60, 45}, {3, 70, 45, 35},
    /* DUB TECHNO .. ARP RUSH */
    {1, 30, 25, 15}, {0, 0, 50, 40},  {0, 0, 50, 40},  {6, 70, 30, 25}, {7, 30, 85, 35}, {0, 0, 15, 10},
    {1, 25, 60, 25}, {5, 40, 70, 65},
    /* CINE TENSION .. FELT PIANO */
    {8, 45, 30, 25}, {4, 85, 55, 30}, {0, 0, 50, 40},  {2, 40, 35, 50}, {7, 30, 25, 30}, {4, 45, 40, 35},
    {8, 60, 20, 70}, {1, 35, 30, 20}};

/* the building blocks: acid bass, dub stabs, fractal line */
#define P_BASS 0, 0, 1, 62, 50, 16, 5, 0, 100, 2, 8, 42, 45, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 12, 0
#define P_DUB 1, 4, 1, 38, 42, 16, 2, 0, 100, 2, 20, 62, 42, 2, 20, 20, 42, 40, 9, 18, 0, 0, 66, 12, 0
/* THE ENSEMBLE (ensemble.inc): timbre, level, bars a cycle, voices, excursion reach, excursion %, tuning (1 just,
 * 2 quarter, 3 sixth, 4 harmonic), breathing (attack, release), brightness, span, unison width, glide, delay,
 * reverb, wander rate, wander depth, hold, grain */
#define E(tim, lev, bars, vox, reach, prob, tun, att, rel, idx, span, wid, gl, dly, rev, rate, depth, hold, grain)     \
    tim, 9, 1, lev, 50, bars, vox, reach, prob, tun, att, rel, idx, span, wid, gl, dly, rev, rate, depth, 0, 0, hold, \
        grain, 0
enum { CHOIR, GLASS, ORGAN, BOWED, VAPOR, SHIMMER, REED, ABYSS, GRAIN, STRING, TUBE, TABLE, PARTIALS, XENAKIS, FOLD,
       FM6 };

static const Preset presets[NSCENES] = {
    /* the choir in just intonation over a dub bass; eight voices drift a quarter of a tone and more, meet on the chord */
    {"DEEP CURRENT", 2, 0, COMP_DEEP, 58, 30, 48, 62, 0, 3, 28,
     {{P_BASS},
      {P_DUB},
      {2, 7, 1, 36, 64, 16, 4, 0, 85, 2, 8, 42, 52, 3, 20, 6, 29, 38, 9, 18, 0, 0, 33, 20, 0},
      {E(CHOIR, 58, 8, 8, 1, 30, 1, 50, 60, 40, 5, 45, 45, 15, 75, 25, 55, 35, 10)}}},
    /* an organ in quarter tones under two lines in counterpoint, a walking bass */
    {"COUNTERPOINT", 9, 2, COMP_WALK, 60, 42, 52, 58, 8, 3, 129,
     {{0, 1, 1, 64, 50, 16, 6, 0, 100, 2, 8, 42, 45, 2, 30, 6, 4, 3, 9, 18, 0, 0, 45, 25, 0},
      {6, 3, 1, 34, 36, 12, 7, 0, 85, 2, 10, 50, 40, 2, 20, 18, 38, 40, 7, 22, 2, 0, 40, 15, 0},
      {2, 8, 1, 40, 64, 16, 6, 0, 92, 3, 8, 42, 50, 3, 20, 6, 29, 40, 9, 18, 0, 0, 36, 18, 0},
      {E(ORGAN, 76, 4, 7, 2, 45, 2, 40, 50, 35, 4, 12, 40, 20, 65, 35, 42, 30, 5)}}},
    /* glass bells in sixth tones, cellular rhythms ticking through them */
    {"CELL GARDEN", 4, 3, COMP_CINEMATIC, 62, 55, 58, 64, 0, 3, 230,
     {{0, 6, 1, 64, 50, 16, 6, 2, 100, 2, 8, 42, 48, 2, 40, 6, 4, 3, 9, 18, 0, 0, 45, 18, 0},
      {5, 1, 1, 38, 34, 13, 5, 0, 88, 2, 6, 48, 44, 3, 20, 10, 45, 40, 6, 24, 1, 3, 30, 30, 0},
      {4, 7, 1, 32, 68, 7, 4, 0, 80, 3, 4, 36, 50, 2, 24, 8, 30, 36, 11, 20, 3, 0, 28, 22, 0},
      {E(FM6, 62, 6, 8, 3, 35, 3, 45, 55, 22, 5, 30, 50, 25, 70, 30, 60, 25, 30)}}},
    /* a shimmer of octaves, slow sixteen-bar breaths, an arpeggio climbing */
    {"SLOW ASCENT", 5, 1, COMP_COSMIC, 42, 30, 40, 76, 0, 3, 331,
     {{0, 0, 1, 58, 50, 16, 3, 0, 100, 2, 20, 60, 30, 2, 30, 6, 4, 3, 9, 18, 0, 0, 70, 10, 0},
      {1, 4, 1, 34, 42, 16, 1, 0, 100, 2, 45, 85, 42, 2, 20, 20, 42, 50, 5, 20, 0, 0, 90, 12, 0},
      {2, 1, 1, 40, 62, 10, 4, 0, 85, 3, 12, 50, 48, 3, 20, 6, 45, 50, 8, 18, 0, 1, 40, 25, 0},
      {E(SHIMMER, 52, 16, 8, 1, 25, 1, 70, 80, 45, 6, 25, 60, 30, 80, 15, 45, 45, 5)}}},
    /* reeds bending to the harmonic series' 7th and 11th over a modal walk */
    {"MODAL WALK", 7, 4, COMP_WALK, 64, 50, 55, 58, 14, 3, 432,
     {{0, 7, 1, 64, 50, 16, 7, 1, 100, 2, 8, 42, 46, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 20, 0},
      {6, 0, 1, 34, 40, 12, 3, 0, 100, 2, 15, 60, 40, 2, 20, 22, 38, 40, 6, 20, 0, 0, 55, 12, 0},
      {2, 3, 1, 38, 64, 6, 5, 0, 90, 3, 8, 42, 52, 3, 20, 6, 40, 36, 9, 18, 0, 0, 30, 15, 0},
      {E(TUBE, 74, 8, 6, 2, 40, 4, 40, 55, 40, 4, 6, 45, 20, 65, 30, 50, 30, 10)}}},
    /* breath through noise, rung at each voice's pitch, wide quarter-tone drift on the pentatonic */
    {"PENTA DRIFT", 1, 5, COMP_DEEP, 56, 40, 44, 72, 0, 3, 533,
     {{0, 2, 1, 62, 50, 16, 5, 0, 100, 2, 8, 42, 42, 2, 32, 6, 4, 3, 9, 18, 0, 0, 45, 15, 0},
      {P_DUB},
      {5, 7, 1, 36, 62, 11, 5, 0, 85, 3, 6, 46, 46, 3, 20, 10, 40, 45, 7, 22, 0, 0, 32, 20, 0},
      {E(GRAIN, 62, 12, 8, 1, 30, 2, 60, 70, 50, 5, 50, 55, 20, 80, 20, 70, 30, 15)}}},
    /* bowed strings in sixth tones against an acid bass and glitch */
    {"NIGHT ENGINE", 0, 2, COMP_WALK, 70, 45, 62, 56, 20, 3, 634,
     {{0, 0, 1, 66, 50, 16, 7, 3, 100, 2, 6, 40, 55, 2, 55, 6, 6, 3, 12, 24, 0, 0, 42, 15, 0},
      {4, 0, 1, 32, 36, 9, 4, 0, 90, 2, 4, 36, 50, 2, 24, 8, 30, 34, 10, 20, 0, 0, 28, 20, 0},
      {2, 8, 1, 40, 64, 16, 6, 0, 92, 2, 8, 42, 52, 3, 20, 6, 32, 36, 9, 18, 0, 0, 33, 18, 0},
      {E(BOWED, 60, 4, 6, 2, 40, 3, 35, 50, 45, 4, 15, 35, 25, 60, 35, 45, 30, 20)}}},
    /* the ensemble alone with a pulse: deep voices drifting through the harmonic series, meeting and parting */
    {"CONVERGENCE", 2, 0, COMP_COSMIC, 60, 35, 45, 70, 0, 3, 735,
     {{0, 0, 1, 56, 50, 16, 4, 0, 100, 2, 10, 46, 40, 2, 30, 6, 4, 3, 9, 18, 0, 0, 50, 12, 0},
      {2, 8, 1, 30, 64, 16, 4, 0, 80, 2, 8, 42, 48, 3, 20, 6, 32, 40, 9, 18, 0, 0, 36, 15, 0},
      {2, 7, 3, 54, 64, 16, 5, 0, 90, 2, 8, 42, 52, 3, 20, 6, 29, 30, 9, 18, 0, 0, 33, 20, 0},
      {E(ABYSS, 58, 8, 8, 2, 40, 4, 55, 65, 45, 6, 55, 50, 20, 75, 25, 85, 30, 15)}}},
    /* ----- the genres ----- */
    /* DUB TECHNO: a low thump on every beat, dub chords off the beat into a long echo, hats, a dark string pad */
    {"DUB TECHNO", 0, 2, COMP_PEDAL, 52, 25, 40, 72, 0, 3, 836,
     {{0, 0, 1, 60, 50, 16, 4, 0, 100, 1, 2, 22, 8, 1, 10, 4, 2, 3, 9, 10, 0, 0, 22, 4, 0},
      {1, 4, 1, 44, 40, 16, 3, 2, 100, 2, 6, 58, 40, 2, 20, 20, 85, 55, 5, 18, 0, 0, 38, 10, 0},
      {7, 0, 1, 24, 62, 16, 8, 1, 80, 2, 1, 14, 55, 2, 20, 6, 30, 25, 9, 18, 0, 0, 14, 15, 0},
      {E(STRING, 50, 8, 5, 1, 25, 1, 60, 75, 30, 4, 20, 50, 55, 85, 20, 40, 40, 5)}}},
    /* ACID LINE: a squelching resonant bass, turing-machine notes that mutate bar by bar, glitch ticks, a thin pad */
    {"ACID LINE", 9, 2, COMP_WALK, 72, 55, 55, 42, 12, 0, 937,
     {{0, 1, 1, 72, 50, 16, 11, 0, 95, 2, 2, 26, 45, 2, 88, 6, 12, 6, 7, 30, 0, 0, 38, 30, 0},
      {P_DUB},
      {4, 0, 1, 26, 64, 16, 5, 1, 85, 2, 2, 20, 45, 2, 20, 8, 25, 25, 11, 20, 0, 0, 22, 25, 0},
      {E(FOLD, 42, 8, 4, 1, 25, 1, 60, 70, 35, 4, 30, 40, 30, 60, 20, 35, 40, 5)}}},
    /* MINIMAL PULSE: two patterns of 12 and 13 steps against the bar, drifting apart and together (Reich), glass */
    {"MINIMAL PULSE", 4, 0, COMP_PEDAL, 62, 20, 50, 55, 0, 3, 1038,
     {{P_BASS},
      {5, 3, 1, 46, 30, 12, 7, 0, 100, 1, 2, 30, 35, 2, 15, 10, 30, 35, 6, 15, 0, 0, 45, 4, 0},
      {2, 7, 1, 38, 64, 13, 13, 0, 100, 2, 2, 32, 45, 3, 20, 6, 30, 35, 9, 18, 0, 0, 40, 4, 0},
      {E(GLASS, 55, 8, 6, 1, 20, 1, 40, 60, 45, 4, 5, 45, 25, 60, 20, 35, 40, 10)}}},
    /* DARK AMBIENT: a drone under everything, deep voices in phrygian, a hall that never ends */
    {"DARK AMBIENT", 1, 3, COMP_DARK, 30, 20, 30, 92, 0, 3, 1139,
     {{3, 5, 1, 52, 50, 16, 1, 0, 100, 1, 60, 95, 30, 1, 20, 30, 20, 70, 3, 30, 0, 0, 95, 5, 0},
      {5, 10, 1, 30, 40, 16, 3, 2, 80, 3, 30, 80, 30, 3, 20, 10, 60, 70, 7, 20, 0, 0, 120, 0, 0},
      {5, 7, 1, 30, 62, 11, 5, 0, 85, 3, 6, 46, 46, 3, 20, 10, 40, 45, 7, 22, 0, 0, 32, 20, 0},
      {E(ABYSS, 40, 16, 7, 1, 25, 1, 80, 90, 35, 5, 40, 60, 25, 95, 15, 45, 45, 15)}}},
    /* IDM GLITCH: bass in 7, glitch in 11, cellular noise in 9 steps: rhythms that never line up, Xenakis clouds */
    {"IDM GLITCH", 6, 2, COMP_CINEMATIC, 80, 70, 65, 45, 25, 3, 1240,
     {{0, 0, 1, 62, 50, 7, 3, 0, 90, 2, 2, 20, 40, 2, 50, 6, 6, 3, 13, 30, 0, 0, 30, 40, 0},
      {4, 1, 1, 34, 34, 11, 6, 2, 85, 3, 2, 22, 60, 3, 30, 10, 35, 30, 11, 26, 1, 0, 25, 45, 0},
      {7, 6, 1, 26, 66, 9, 5, 1, 80, 2, 1, 12, 50, 2, 20, 6, 30, 25, 15, 22, 3, 0, 12, 40, 0},
      {E(XENAKIS, 50, 4, 6, 3, 55, 3, 30, 45, 55, 5, 45, 40, 30, 55, 45, 60, 25, 30)}}},
    /* BEATING DRONES: five partials-voices (more are more than the FM-1 has time for) held long in the harmonic series, beating against each other; difference
     * tones and a phantom melody (the illusions) */
    {"BEATING DRONES", 2, 5, COMP_COSMIC, 35, 15, 45, 80, 0, 3, 1341,
     {{P_BASS},
      {P_DUB},
      {2, 7, 1, 36, 64, 16, 4, 0, 85, 2, 8, 42, 52, 3, 20, 6, 29, 38, 9, 18, 0, 0, 33, 20, 0},
      {E(PARTIALS, 88, 16, 5, 1, 15, 4, 80, 90, 40, 6, 40, 50, 15, 75, 10, 30, 85, 5)}}},
    /* LO-FI KEYS: soft detuned string chords on a swung walk, a round bass, hats */
    {"LO-FI KEYS", 5, 0, COMP_WALK, 55, 35, 38, 50, 35, 3, 1442,
     {{0, 2, 1, 56, 50, 16, 5, 0, 90, 2, 6, 40, 15, 1, 10, 8, 6, 10, 5, 15, 0, 0, 55, 15, 0},
      {5, 10, 1, 30, 58, 16, 5, 1, 85, 2, 8, 50, 25, 2, 15, 12, 35, 40, 6, 12, 0, 0, 60, 0, 0},
      {7, 0, 1, 22, 62, 16, 7, 2, 80, 2, 1, 16, 45, 2, 20, 6, 10, 20, 9, 18, 0, 0, 16, 15, 0},
      {E(TABLE, 70, 4, 4, 1, 20, 1, 35, 55, 30, 4, 35, 45, 25, 60, 25, 40, 50, 25)}}},
    /* ARP RUSH: a fast arpeggio climbing over an ascending form, offbeat bass, a shimmer */
    {"ARP RUSH", 9, 2, COMP_COSMIC, 85, 40, 70, 65, 0, 3, 1543,
     {{0, 0, 1, 60, 50, 16, 8, 1, 100, 1, 2, 18, 25, 1, 30, 4, 4, 3, 9, 10, 0, 0, 24, 5, 0},
      {2, 10, 1, 34, 38, 16, 7, 0, 90, 3, 4, 35, 40, 3, 25, 8, 45, 45, 9, 15, 0, 0, 40, 0, 0},
      {2, 8, 1, 36, 64, 16, 6, 0, 92, 3, 8, 42, 50, 3, 20, 6, 29, 40, 9, 18, 0, 0, 36, 18, 0},
      {E(SHIMMER, 66, 8, 7, 1, 20, 1, 40, 60, 50, 6, 20, 55, 30, 70, 20, 40, 35, 5)}}},
    /* CINE TENSION: harmonic minor over a bass that steps down; a low ticking ostinato, a far bell, bowed strings that
     * will not settle */
    {"CINE TENSION", 0, 7, COMP_LAMENT, 50, 30, 42, 74, 0, 3, 1644,
     {{0, 0, 1, 50, 50, 16, 8, 0, 100, 1, 3, 24, 12, 1, 24, 5, 6, 14, 5, 22, 0, 0, 26, 6, 0},
      {5, 10, 1, 24, 40, 16, 3, 2, 80, 3, 12, 85, 30, 3, 20, 12, 45, 65, 6, 18, 0, 0, 110, 0, 0},
      {P_DUB},
      {E(BOWED, 80, 8, 8, 1, 35, 2, 55, 65, 42, 5, 25, 45, 15, 72, 35, 50, 30, 15)}}},
    /* ALIEN SIGNAL: lydian; bleeps in 11 and a line in 13, stochastic voices in the harmonic series flying past */
    {"ALIEN SIGNAL", 11, 6, COMP_WALK, 55, 65, 62, 72, 0, 3, 1745,
     {{P_BASS},
      {4, 1, 1, 38, 30, 11, 4, 3, 75, 4, 2, 30, 55, 5, 30, 14, 60, 45, 60, 40, 3, 1, 22, 35, 0},
      {2, 7, 1, 48, 70, 13, 5, 0, 70, 4, 4, 48, 60, 5, 40, 10, 55, 45, 14, 30, 0, 3, 30, 30, 0},
      {E(XENAKIS, 58, 6, 7, 3, 50, 4, 45, 60, 50, 5, 60, 60, 40, 70, 40, 65, 25, 25)}}},
    /* TINTINNABULI: A minor, two chords; a melody by step and its bell under it, much silence (after Paert) */
    {"TINTINNABULI", 9, 2, COMP_PEDAL, 38, 15, 35, 80, 0, 3, 1846,
     {{P_BASS},
      {5, 10, 1, 30, 44, 16, 3, 0, 90, 2, 3, 90, 22, 2, 10, 4, 20, 65, 4, 8, 0, 0, 130, 0, 0},
      {2, 7, 1, 36, 64, 16, 4, 0, 85, 2, 8, 42, 52, 3, 20, 6, 29, 38, 9, 18, 0, 0, 33, 20, 0},
      {E(GLASS, 82, 8, 5, 1, 8, 1, 40, 65, 40, 4, 5, 30, 10, 72, 15, 14, 60, 0)}}},
    /* BERLIN SCHOOL: E minor, a chord for four bars; a sequencer running in sixteenths, its shadow in 12, slow pads */
    {"BERLIN SCHOOL", 4, 2, COMP_SLOW, 62, 30, 52, 62, 0, 3, 1947,
     {{0, 1, 1, 60, 46, 16, 13, 0, 100, 2, 2, 24, 35, 1, 58, 8, 28, 10, 2, 45, 0, 0, 24, 12, 0},
      {P_DUB},
      {2, 1, 1, 30, 66, 12, 8, 1, 95, 2, 2, 34, 45, 2, 24, 8, 48, 30, 3, 35, 0, 0, 26, 15, 0},
      {E(TABLE, 66, 8, 7, 1, 18, 1, 65, 75, 42, 5, 20, 45, 25, 65, 15, 35, 45, 5)}}},
    /* GAMELAN: pelog; a low gong each cycle, two metal parts interlocking (one's strokes in the other's gaps),
     * stretched partials beating (five voices: six are more than the FM-1 has time for) */
    {"GAMELAN", 2, 9, COMP_PEDAL, 60, 18, 45, 60, 0, 3, 2048,
     {{3, 5, 1, 44, 50, 32, 1, 0, 100, 1, 3, 95, 25, 1, 15, 22, 8, 50, 3, 12, 0, 0, 120, 0, 0},
      {5, 7, 1, 36, 34, 8, 4, 0, 100, 2, 1, 46, 48, 3, 15, 16, 12, 38, 5, 8, 0, 0, 40, 6, 0},
      {5, 7, 1, 34, 68, 8, 4, 1, 100, 3, 1, 42, 52, 3, 15, 20, 12, 38, 5, 8, 0, 0, 36, 6, 0},
      {E(PARTIALS, 62, 8, 5, 1, 12, 1, 35, 65, 48, 5, 8, 30, 10, 60, 18, 25, 45, 5)}}},
    /* PSYDUB: phrygian dominant; a bass off the beat, chords into a long echo, ticks in 13, breath */
    {"PSYDUB", 5, 8, COMP_PEDAL, 58, 45, 58, 64, 14, 3, 2149,
     {{0, 1, 1, 66, 50, 16, 7, 2, 95, 2, 3, 34, 42, 1, 62, 8, 14, 6, 6, 38, 0, 0, 36, 22, 0},
      {1, 4, 1, 40, 38, 16, 2, 2, 100, 2, 6, 56, 46, 2, 26, 20, 80, 50, 5, 24, 0, 3, 34, 10, 0},
      {4, 6, 1, 22, 66, 13, 5, 0, 85, 3, 2, 22, 50, 3, 24, 8, 55, 30, 9, 26, 0, 3, 18, 30, 0},
      {E(VAPOR, 72, 6, 7, 2, 30, 2, 50, 65, 48, 5, 45, 50, 40, 70, 30, 55, 30, 20)}}},
    /* DRONE METAL: phrygian, very slow; one bass note held and driven, folded voices beating under a great hall */
    {"DRONE METAL", 1, 3, COMP_DARK, 45, 12, 40, 70, 0, 3, 2250,
     {{0, 5, 1, 66, 50, 32, 1, 0, 100, 1, 25, 90, 30, 1, 40, 14, 6, 25, 1, 20, 0, 0, 200, 0, 0},
      {P_DUB},
      {2, 7, 1, 36, 64, 16, 4, 0, 85, 2, 8, 42, 52, 3, 20, 6, 29, 38, 9, 18, 0, 0, 33, 20, 0},
      {E(FOLD, 48, 16, 6, 1, 12, 4, 60, 85, 38, 4, 55, 65, 10, 60, 10, 28, 65, 15)}}},
    /* FELT PIANO: major; soft hammered notes that wander and stop, a quiet chord, plucked strings behind */
    {"FELT PIANO", 7, 1, COMP_WALK, 44, 35, 25, 55, 6, 3, 2351,
     {{P_BASS},
      {1, 4, 1, 34, 46, 16, 1, 2, 90, 2, 5, 80, 15, 1, 8, 6, 12, 40, 3, 8, 0, 0, 70, 5, 0},
      {5, 10, 1, 46, 56, 16, 5, 0, 82, 2, 2, 62, 18, 1, 8, 5, 14, 38, 3, 8, 0, 0, 60, 0, 0},
      {E(STRING, 56, 8, 5, 1, 12, 1, 45, 70, 28, 4, 4, 40, 12, 60, 18, 20, 50, 0)}}},
};

const char *morph_preset_name(int s) { return presets[(unsigned)s % NSCENES].name; }

/* build the scenes from the table; the live state is then scene 0 */
static void presets_build(void)
{
    for (int s = 0; s < NSCENES; s++) {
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
        cfg[MASK] = scene_mask[s];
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
        for (int j = 0; j < 4; j++) fxp[FX_HAAS + j] = scene_illusion[s][j];
        for (int j = 0; j < 4; j++) fxp[FX_WAVE + j] = scene_wave[s][j];
        for (int j = 0; j < 20; j++) fxp[FX_KA + j] = scene_fabric[s][j];
        for (int j = 0; j < 11; j++) fxp[FX_DENS + j] = scene_dir[s][j];
        reseed();
        composition = p->comp;
        manual_harmony = 0;
        scene_store(s);
    }
    scene_load(0);
}
