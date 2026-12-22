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

/* the building blocks: acid bass, dub stabs, fractal line, drift bed */
#define P_BASS 0, 0, 1, 73, 50, 16, 5, 0, 100, 2, 8, 42, 45, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 12, 0
#define P_DUB 1, 4, 1, 60, 42, 16, 2, 0, 100, 2, 20, 62, 42, 2, 20, 20, 42, 28, 9, 18, 0, 0, 66, 12, 0
#define P_BED 3, 5, 1, 39, 50, 32, 1, 0, 100, 2, 92, 92, 32, 2, 20, 38, 19, 45, 4, 34, 0, 0, 85, 12, 0

static const Preset presets[8] = {
    {"DEEP CURRENT", 2, 0, COMP_DEEP, 58, 28, 48, 40, 0, 2, 28,
     {{P_BASS},
      {P_DUB},
      {2, 7, 1, 54, 64, 16, 5, 0, 90, 2, 8, 42, 52, 3, 20, 6, 29, 30, 9, 18, 0, 0, 33, 20, 0},
      {P_BED}}},
    {"COUNTERPOINT", 9, 2, COMP_WALK, 60, 42, 52, 46, 8, 2, 129,
     {{0, 1, 1, 73, 50, 16, 6, 0, 100, 2, 8, 42, 45, 2, 30, 6, 4, 3, 9, 18, 0, 0, 45, 25, 0},
      {6, 3, 1, 46, 36, 12, 7, 0, 85, 2, 10, 50, 40, 2, 20, 18, 38, 30, 7, 22, 2, 0, 40, 15, 0},
      {2, 8, 1, 54, 64, 16, 6, 0, 92, 3, 8, 42, 50, 3, 20, 6, 29, 30, 9, 18, 0, 0, 36, 18, 0},
      {P_BED}}},
    {"CELL GARDEN", 4, 3, COMP_CINEMATIC, 62, 55, 58, 52, 0, 1, 230,
     {{0, 6, 1, 72, 50, 16, 6, 2, 100, 2, 8, 42, 48, 2, 40, 6, 4, 3, 9, 18, 0, 0, 45, 18, 0},
      {5, 6, 1, 50, 34, 13, 5, 0, 88, 2, 6, 48, 44, 3, 20, 10, 45, 35, 6, 24, 1, 3, 30, 30, 0},
      {4, 7, 1, 44, 68, 7, 4, 0, 80, 3, 4, 36, 50, 2, 24, 8, 30, 32, 11, 20, 3, 0, 28, 22, 0},
      {7, 5, 1, 34, 50, 32, 1, 0, 100, 2, 92, 92, 30, 2, 20, 38, 19, 50, 4, 34, 0, 0, 85, 12, 0}}},
    {"SLOW ASCENT", 5, 1, COMP_ASCENT, 42, 30, 40, 72, 0, 2, 331,
     {{0, 0, 1, 66, 50, 16, 3, 0, 100, 2, 20, 60, 30, 2, 30, 6, 4, 3, 9, 18, 0, 0, 70, 10, 0},
      {1, 4, 1, 52, 42, 16, 1, 0, 100, 2, 45, 85, 42, 2, 20, 20, 42, 40, 5, 20, 0, 0, 90, 12, 0},
      {2, 1, 1, 50, 62, 10, 4, 0, 85, 3, 12, 50, 48, 3, 20, 6, 45, 45, 8, 18, 0, 1, 40, 25, 0},
      {P_BED}}},
    {"MODAL WALK", 7, 4, COMP_WALK, 64, 50, 55, 44, 14, 2, 432,
     {{0, 7, 1, 72, 50, 16, 7, 1, 100, 2, 8, 42, 46, 2, 36, 6, 4, 3, 9, 18, 0, 0, 45, 20, 0},
      {6, 4, 1, 48, 40, 12, 3, 0, 100, 2, 15, 60, 40, 2, 20, 22, 38, 30, 6, 20, 0, 0, 55, 12, 0},
      {2, 3, 1, 50, 64, 6, 5, 0, 90, 3, 8, 42, 52, 3, 20, 6, 40, 30, 9, 18, 0, 0, 30, 15, 0},
      {3, 5, 1, 36, 50, 32, 1, 0, 100, 2, 92, 92, 34, 2, 20, 42, 19, 48, 3, 40, 2, 3, 85, 12, 0}}},
    {"PENTA DRIFT", 1, 5, COMP_DEEP, 56, 40, 44, 60, 0, 2, 533,
     {{0, 2, 1, 72, 50, 16, 5, 0, 100, 2, 8, 42, 42, 2, 32, 6, 4, 3, 9, 18, 0, 0, 45, 15, 0},
      {P_DUB},
      {5, 7, 1, 48, 62, 11, 5, 0, 85, 3, 6, 46, 46, 3, 20, 10, 40, 40, 7, 22, 0, 0, 32, 20, 0},
      {P_BED}}},
    {"NIGHT ENGINE", 0, 2, COMP_WALK, 70, 45, 62, 36, 20, 0, 634,
     {{0, 0, 1, 74, 50, 16, 7, 3, 100, 2, 6, 40, 55, 2, 55, 6, 6, 3, 12, 24, 0, 0, 42, 15, 0},
      {4, 0, 1, 44, 36, 9, 4, 0, 90, 2, 4, 36, 50, 2, 24, 8, 30, 28, 10, 20, 0, 0, 28, 20, 0},
      {2, 8, 1, 52, 64, 16, 6, 0, 92, 2, 8, 42, 52, 3, 20, 6, 32, 30, 9, 18, 0, 0, 33, 18, 0},
      {7, 5, 1, 30, 50, 32, 1, 0, 100, 2, 92, 92, 30, 2, 20, 38, 19, 46, 4, 34, 0, 0, 85, 12, 0}}},
    {"CONVERGENCE", 2, 0, COMP_WALK, 60, 35, 45, 62, 0, 3, 735,
     {{0, 0, 1, 62, 50, 16, 4, 0, 100, 2, 10, 46, 40, 2, 30, 6, 4, 3, 9, 18, 0, 0, 50, 12, 0},
      {2, 8, 1, 40, 64, 16, 4, 0, 80, 2, 8, 42, 48, 3, 20, 6, 32, 34, 9, 18, 0, 0, 36, 15, 0},
      {2, 7, 3, 54, 64, 16, 5, 0, 90, 2, 8, 42, 52, 3, 20, 6, 29, 30, 9, 18, 0, 0, 33, 20, 0},
      {3, 9, 1, 86, 50, 8, 6, 0, 100, 4, 50, 65, 56, 2, 20, 45, 33, 45, 12, 65, 0, 0, 60, 45, 0}}},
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
        cfg[MASK] = 15;
        cfg[FREEZE] = 0;
        cfg[CHORD] = 0;
        cfg[NOTE_A] = 0;
        for (int l = 0; l < 4; l++)
            for (int j = 0; j < LPARAMS; j++) lp[l][j] = p->layer[l][j];
        reseed();
        composition = p->comp;
        manual_harmony = 0;
        scene_store(s);
    }
    scene_load(0);
}
