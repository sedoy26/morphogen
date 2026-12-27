# How MORPHOGEN works

The engine's own notes, for anyone reading or changing the code. To play it, read the [manual](../app/docs/MANUAL.md).

Started from MORPHOGEN 0.5.1 (`original/`, an engine and an uncompiled adapter). This tree has the engine reworked
(harmony, sync, governor, safety) and a real fm1-base adapter, built and tested against the FM-1's toolchain.

## The scenes

Every scene has THE ENSEMBLE at its heart (`app/ensemble.inc`): up to eight voices, each three oscillators, that
come together on the chord in just intonation, swell as one, then fall apart: each voice wanders on its own (quarter
tones, sixth tones, the harmonic series' 7th and 11th, excursions to neighbouring scale tones) at its own speed, so
between the chords they pass through harmonies of their own, and meet again on the next chord, voice-led. Under it,
the other three layers generate bass, lines and rhythms over the same harmony, and everything goes into THE HALL, an
eight-line feedback delay network reverb (up to ~15 s). Every voice has its own tone filter (a state-variable
low-pass with resonance that BLOOMs open as the voices meet, and tracks their pitch), drive, octave and stereo width.
Holding a key pulls the voices together onto the chord it plays; letting go lets them drift again. The keys play in
the ensemble's tuning and a timbre of their own, on four voices of their own (see The sound fabric).

| # | Scene | Key | Harmony | Ensemble | Tuning | Visual world |
|---|---|---|---|---|---|---|
| 1 | DEEP CURRENT | D dorian | 16-bar form | CHOIR (formants) | just | MANDELBROT |
| 2 | COUNTERPOINT | A minor | chord walk | ORGAN | quarter tones | MULTIBROT |
| 3 | CELL GARDEN | E phrygian | cinematic form | FM6 | sixth tones | MANDELBROT |
| 4 | SLOW ASCENT | F major | ascending form | SHIMMER | just | MULTIBROT |
| 5 | MODAL WALK | G mixolydian | chord walk | TUBE | harmonic series | MANDELBROT |
| 6 | PENTA DRIFT | C# pentatonic | deep form | GRAIN | quarter tones | MULTIBROT |
| 7 | NIGHT ENGINE | C minor | chord walk | BOWED | sixth tones | MULTIBROT |
| 8 | CONVERGENCE | D dorian | chord walk | ABYSS | harmonic series | MANDELBROT |

The first eight are the ensemble alone with its pulse and phrases. The other sixteen are genres, each with the grid
parts its style needs switched on:

| # | Scene | Key | Harmony | Layers playing | Ensemble |
|---|---|---|---|---|---|
| 9 | DUB TECHNO | C minor | PEDAL | KICK on the beat, DUB chords into a long echo, HAT | STRING |
| 10 | ACID LINE | A minor | chord walk | ACID bass (turing notes), KICK, HAT | FOLD |
| 11 | MINIMAL PULSE | E dorian | PEDAL | RESON in 12 steps and CHIP in 13, phasing (Reich) | GLASS |
| 12 | DARK AMBIENT | C# phrygian | DARK | a DRIFT drone under everything, a slow BELL motif, an endless hall | ABYSS |
| 13 | IDM GLITCH | F# minor | cinematic form | CHIP bass in 7, GLITCH in 11, SNARE in 9 steps | XENAKIS |
| 14 | BEATING DRONES | D pentatonic | COSMIC | the ensemble alone, held long, difference tones | PARTIALS |
| 15 | LO-FI KEYS | F dorian | chord walk, swung | round FRACTAL bass, an ORGAN motif, SNARE | TABLE |
| 16 | ARP RUSH | A minor | COSMIC | offbeat ACID bass, a CHIP motif lead | SHIMMER |

The third eight:

| # | Scene | Key | Harmony | Layers playing | Ensemble |
|---|---|---|---|---|---|
| 17 | CINE TENSION | C harmonic minor | LAMENT | a low RESON ostinato, a far BELL | BOWED |
| 18 | ALIEN SIGNAL | B lydian | chord walk | CHIP bleeps in 11, a FLUTE line in 13 steps | XENAKIS, in the harmonic series |
| 19 | TINTINNABULI | A minor | PEDAL | a few notes of BELL | GLASS, every phrase with its bell voice |
| 20 | BERLIN SCHOOL | E minor | SLOW | a running ACID sequencer, its CHIP shadow in 12 | TABLE |
| 21 | GAMELAN | D pelog | PEDAL | a BELL gong a cycle, BELL and RESON interlocking | PARTIALS |
| 22 | PSYDUB | F phrygian dominant | PEDAL | an offbeat ACID bass, DUB chords into the echo, HAT in 13 | VAPOR |
| 23 | DRONE METAL | C# phrygian | DARK | one driven ACID note, held | FOLD |
| 24 | FELT PIANO | G major | chord walk | soft FRACTAL hammers, a quiet ORGAN chord | STRING |

PRESET goes 1 .. 24 and round; MIDI command notes 65 .. 72 pick scenes 1 .. 8, 86 .. 93 scenes 9 .. 16 and 94 .. 101
scenes 17 .. 24, Program Change 0 .. 23 any. The tempo is the instrument's (or the MPC's clock), not the scene's. The session keeps scenes 1 .. 8
in one store object, 9 .. 16 in a second and 17 .. 24 in a third (a session saved before them loads, the missing ones
from the factory).
`tests/genres_test.c` checks each genre: named, selectable, its own layers playing, as loud as the first eight, no
clipping, and the genres apart in how busy they are; `tests/host/scenes16.txt` and `v4load.txt` the PRESET walk and
the save.

Measured by `tests/engine_test.c` over 64 bars each: the ensemble strays 2.5–5.4 semitones from its chord tones and
meets again within 0.01–0.12, passes through 350–440 different harmonies (to a quarter tone), 4–6 distinct chords,
31–43 chord changes.

## The big controls and the director

HOME tapped again pages to **MACROS**, then **DIRECTOR** (`app/director.inc`). They act on top of what the scene's own
pages say and never rewrite it.

- **MACROS**: DENSITY (the patterns' hits, the pulse, the phrases), MEMORY (up: patterns, chord walk and motif change
  less and the scene's theme comes back; down: they change more), TENSION (up: the voices wander further and meet less,
  the harmony puts off the tonic; down: it comes home), EVOLVE. 50 is the middle: nothing changed.
- **DIRECTOR**: OFF, AUTO or HOLD; STATE (STILL, EMERGE, ORBIT, GATHER, RESOLVE, FRACTURE, DISSOLVE, RETURN), turned to
  go there at once; PACE; DEPTH. It moves the same controls and the ensemble's coherence. A COHERENCE set by hand, a
  held key, FREEZE and a capture come first.
- **LINES** (SEQ, after PHRASES; on a grid layer SEQ again): SECOND, a second voice with a phrase (by turns a chord tone
  under each note, as in Pärt's tintinnabuli, or a canon an octave under); SILENCE, notes left out and parts resting for
  two bars; LANES, a grid pattern's pitches, accents and lengths each looping in a time of its own (5 to 13 steps); VARY,
  phrases backward, slower, quicker or broken up.
- MIDI: CC 102 .. 112 are DENSITY, MEMORY, TENSION, DIRECTOR, STATE, PACE, DEPTH, SECOND, SILENCE, LANES, VARY; command
  notes 102 .. 109 the director's states.

Every factory scene starts with the director in AUTO. `tests/director_test.c` checks all this, `tests/clicks_test.c` that
switching a layer, a scene, a level or a stepped LFO under a sounding note makes no click.

## The sound fabric

Everything plays from the ensemble, as one fabric. The factory scenes leave the grid layers muted (they are still
there, in MIXER, for anyone who wants them); instead:

- **The pulse** (SEQ: PULSE, FIGURE): a short figure made of the notes the ensemble holds, struck on its own voices.
  Tension (voices apart, dissonance: what the pictures follow too) quickens it from half notes to sixteenths, strikes
  harder and lets notes STRAY a scale step off the chord; settled voices slow it to long notes that sink into the
  hall. PULSE: RATE, LENGTH (3–8 notes), DENSITY, LEVEL (0: off). FIGURE: SHAPE (UP, DOWN, UPDOWN, WALK), SPAN (how
  many of the voices), STRAY, ACCENT. It follows the tempo or the MPC's clock and stops with the transport.
- **Phrases** (SEQ: PHRASES): now and then one voice rises out of the drift and sings 3–7 notes of the scale, starting
  near the last thing heard and, with ANSWER, moving against its contour; then it sinks back. OFTEN (more when the
  music is busy), LENGTH, RANGE, ANSWER. The notes are the scene's **motif** (its steps and long-short rhythm, made
  from the scene's seed), developed through the form four bars a part: the statement, its sequence a step higher,
  the question (the motif or its inversion, whichever climbs), the answer (the one that falls); every phrase ends on a
  tone of its chord; EVOLVE redraws a step of the motif now and then. A grid layer's generator **MOTIF** plays the
  same motif, a note a hit, its strong beats on chord tones: the lead and the drift sing one melody.
- **Stars** (with the phrases: none at OFTEN 0): at a chord change, now and then (each scene its own share, most in
  BEATING DRONES and DARK AMBIENT), a voice of the drift soars to a high tone of the new chord, an octave or more over
  it, shines out three beats and sinks back.
- **Forms** (HARMONY: FORM): MANUAL, DEEP, ASCENT, CINEMA, WALK, and COSMIC (a 16-bar form whose key lifts a major
  third every 16 bars: home, +4, +8, home), PEDAL (two chords, hypnotic), DARK (the flat second against the tonic), SLOW (four bars a
  chord), LAMENT (the bass stepping down).
  SLOW ASCENT, CONVERGENCE, BEATING DRONES and ARP RUSH take COSMIC. `tests/harmony_test.c`, `melody_test.c` and
  `stars_test.c` check them.
- **Keys** (ENV: KEYS): the keys and MIDI notes on the scene's channel play in the ensemble's tuning and in KEYS SOUND
  (SOUNDS) when D is selected, with their own ATTACK, DECAY, SUSTAIN, RELEASE, and sound with the transport stopped. With no ensemble playing they
  keep the focused layer's own voice.
- On the FM-1 a block of sound has time for six voices of the ensemble, the keys' among them (five of PARTIALS): each key
  past that has one of the ensemble's step aside, never the melody's, and it comes back when the keys fall silent.
- **The layer selected**: with A, B or C selected the keys and MIDI notes play that layer's machine, with its ENVELOPE and
  in its register (OCTAVE), the layer on or off; with D selected they play KEYS SOUND. The ensemble gathers onto the keys
  either way, and with ARP on they feed the pulse.
- **Sounds** (ENV: … SOUNDS): KEYS SOUND and LEAD SOUND, each a timbre or AS VOICES (the ensemble's). With a LEAD SOUND
  the pulse and the phrases play on two of the four key voices, and give way to the ensemble's when four keys are held;
  AS VOICES they are played by the ensemble's voices as before, sample for sample. `tests/sounds_test.c` checks them, the
  sixteen machines, and that the scenes' parts are unlike each other.
- **ARP**: on (lit), the held keys become the pulse's notes, shaped by tension (and running, at the tempo, with the
  transport stopped); they no longer pull the voices together. Let go, the pulse returns to the ensemble.
  SEL + ARP steps the keyboard's layouts: PIANO (every key a semitone, from F; the first), NOTES, CHORDS.
- **Effects over the mix** (`app/perf.inc`): FX + the first six black keys (printed OP1 .. OP6): DIVE, CRUSH, GATE, RING,
  WASH, RADIO, after everything else and before the limiter, so every scene has them. A tap latches, a hold lasts while
  held. Each moves the picture a little too while it is on, never its detail
  (`perf_pic`, graphics.inc); the header, lit, names them (`draw_header`, app.c).
  `tests/perf_test.c` measures each in all 24 scenes and on the keys alone; `tests/host/perf.txt` checks the keys.
- **The ensemble in runs** (`app/ensemble.inc`, `convergence_render`): up to 16 samples at a time, never across a control tick, a
  step or an ARP strike; each voice works from locals and stores its state once a run (memory is the slowest thing on this chip).
- **Mastering** (`app/master.inc`), after the effects, before the limiter, one for all scenes: four bands (split at
  110 Hz, 800 Hz, 3.2 kHz) measured over seconds and led to a slope darker than finished records' (5 dB an octave down:
  Pestana, Ma, Reiss, AES 135), bursts in the upper two held within 15 ms; overtones of the lows (90 .. 300 Hz);
  a sine on the chord's root where a scene has no lows for a shelf to raise; mono lows; a 2:1 soft-knee log-domain
  compressor; a slow level by the chain's own output; width over 300 Hz
  (the sides raised to 6 dB at most, then two all-passes' scatter of the middle, added to one side and taken from the other: mono
  cancels it), WIDTH on MASTER 2; REVERB and ECHO there turn the scene's own hall and echo down, or feed them all of the music; WARMTH bends what is
  under 800 Hz; a last limiter that is straight up to .6. `tests/master_test.c` measures it in every scene. AMOUNT 0 changes not a sample.
- **Sends** (FX: … ILLUSION 2, SENDS): PULSE ECHO, PULSE HALL, KEYS ECHO, KEYS HALL. The ensemble's DELAY and REVERB (EFFECTS) are
  the least of each: turned up, they are heard on the keys and the pulse too.

**The knobs.** Turned slowly, a detent moves a value by 1; turned fast, the steps grow (x2 from the 4th detent in
quick succession, x4 from the 10th, x8 from the 24th), so one quick spin crosses the whole range and a slow one sets it
exactly. A grid layer's ATTACK goes 1 ms to 45 s, RELEASE 6 ms to 95 s, LFO RATE 0.04 to 56 Hz, GATE half a step to 15
steps (0 .. 250, shown as the time itself; 0 .. 100 as they always were, so scenes and saves sound the same).
The KEYS page's ATTACK goes 1 ms to 33 s, DECAY 10 ms to 64 s, RELEASE 1 ms to 66 s (KEYS HALL and KEYS ECHO, on SENDS,
ring on after a short one), the ensemble's GLIDE 50 ms to 12 s. `tests/ranges_test.c`, `tests/lfo_test.c` and
`tests/host/knobs.txt` check them.

**The LFOs.** Each layer has two (LFO: LFO, LFO 2; on the ensemble TONE, LFO 1, LFO 2), each its own RATE, DEPTH, SHAPE
(SINE, SQUARE, TRI, RANDOM: a level a turn) and TARGET, on the ensemble's voices and the keys'. The ensemble's and every LFO 2
go from 200 s a turn to 50 a second. A grid layer's targets: INDEX, PITCH, AMP, PAN, CUTOFF, DETUNE, ECHO, HALL, DRIVE,
LFO RATE (the other LFO's), RATIO, FEEDBACK. The ensemble's: BRIGHT, PITCH, LEVEL, PAN, CUTOFF, UNISON, ECHO, HALL,
DRIVE, LFO RATE, RESON, WIDTH, COHERE, DRIFT. PITCH at DEPTH 100 is an octave each way. `tests/lfo_test.c` checks them.

Each button pages through its screens: ENV is BREATH (ENVELOPE on a grid layer), KEYS, SOUNDS; SEQ on the ensemble is
PULSE, FIGURE, PHRASES, LINES, CYCLE (on a grid layer SEQUENCE, LINES); FX is EFFECTS, HALL, ECHO, WAVES, ILLUSION, ILLUSION 2,
SENDS. Each scene has its own pulse, figure, phrase and key settings. When the FM-1 runs short of time, the pulse
and phrases give way before any key voice.

A session saved before the fabric loads with each scene's factory fabric settings, and a scene saved with every
layer on now plays the ensemble alone (other layer choices are kept).

## Timbres and illusions

The ensemble has sixteen timbres (TIMBRE page). The first eight are the scenes': CHOIR, GLASS, ORGAN, BOWED, VAPOR,
SHIMMER, REED, ABYSS. The other eight are each a synthesis method of its own, and each follows the ensemble: the
voices scattering, or meeting on the chord, changes the sound, and BRIGHT colours it.

| # | Timbre | What it is |
|---|---|---|
| 9 | GRAIN | granular: each voice a cloud of short grains of its own waveform, in phase (a tone) when the voices meet, scattered in time and pitch (SPREAD) apart; DENSITY sets how many |
| 10 | STRING | Karplus-Strong: two strings a voice, plucked at every wander (harder apart), bowed under so the chord sustains; TENSION: how long they ring |
| 11 | TUBE | a waveguide reed tube (odd partials, a clarinet's), breath noise apart; TENSION: how hard it is blown |
| 12 | TABLE | wavetable: eight single-cycle shapes scanned, pure and hollow apart, a vowel and buzz together |
| 13 | PARTIALS | additive: up to 16 sines a voice, each swelling on its own, stretched off the harmonic series apart (SPREAD) |
| 14 | XENAKIS | dynamic stochastic synthesis (GENDY): the cycle drawn through 6–12 breakpoints that take a random step every cycle, nearly still together, restless apart (SPREAD) |
| 15 | FOLD | a sine and a saw folded over and over (DENSITY, BRIGHT, wilder apart) |
| 16 | FM6 | three operators, the top one fed back on itself (TENSION), the ratios the scene's |

The ILLUSION pages (FX button: FX, HALL, ECHO, WAVES, ILLUSION, ILLUSION 2) play tricks on the ear with the ensemble, each
0 = off (every factory scene has them off and sounds as before). Headphones suit HAAS and DEUTSCH best;
all four are heard on one speaker too. They act on the ensemble, not on the keys or the grid layers. All four at 100
over a heavy scene (GAMELAN) are more than the FM-1 has time for: voices drop out.

- **HAAS**: alternate voices reach one ear first and the other up to 30 ms later, the lag swaying: one wide sound,
  leaning; a chorus on one speaker.
- **TARTINI**: the combination tones of neighbouring voices (f2 − f1, 2f1 − f2), synthesised a few dB under them
  (their octaves too, for a small speaker), so the low phantom notes slide and beat under the drift.
- **DEUTSCH**: on every beat the voices change ears, neighbours by pitch on opposite sides: melodies heard across the
  ears that neither ear plays (Deutsch's scale illusion). Every other beat the other line leads.
- **DOPPLER**: each voice flies around you as it wanders: its pitch bends with its speed (under a semitone), quieter
  and duller far away, from side to side, louder as it passes.

**The WAVES page** (FX, HALL, ECHO, WAVES): a texture beside the notes, with no voices of the ensemble in it. K1 its kind,
K2 LEVEL, K3 MOTION (a quarter to four times as fast, 50 the middle), K4 TONE. Most scenes come with one; OFF or LEVEL 0
is none.

| WAVES | What it is |
|---|---|
| OCEAN | surf: two swells of soft low noise, never in step |
| SOLAR WIND | three thin resonances wandering through noise |
| PULSAR | two low pings of different periods, turning round you |
| WHISTLERS | long falling glides, far away in the hall |
| AURORA | six high tones of the chord, each lighting up and going out |
| DEEP FIELD | a sub drone on the root, slowly growling |
| GLASS RAIN | drops on glass, on the scale |
| MAGNETAR | two metal swarms, their partials sliding |

ILLUSION 2 holds WAVES' level and the three controls the new timbres share: DENSITY, TENSION, SPREAD (each used as the table says;
50 by default).

**The VISUALS page** (EDIT, then EDIT again): K1 WORLD (a detent a world, the same as SELECT), K2 SPEED
(the pictures' clocks, a quarter at 0, as before at 50, 4x at 100), K3 REACT (the beats' flashes: none at 0, as before
at 50, twice at 100), K4 COLOUR (the colours turned round the grey axis, brightness kept: 0 the world's own, 100 a full
turn). For the whole instrument, like the world; SAVE keeps them (in the second store object).
`tests/vistune_test.c` and `tests/host/visuals.txt` check them.

Thirty-six visual worlds, one shown for every scene: a scene change keeps the picture; turn SELECT to choose
another (MANDELBROT out of the box). A session keeps the world its scene showed when it was saved.

Every picture is computed, none stored: a formula or a small simulation, its state in the screen's shared memory.

- **STRUCTURE**: impossible figures built of blocks (a Penrose triangle, a stepped one, a star, a loop climbing for
  ever, a spiral), each a path of cubes whose ends meet only seen down the cube's diagonal. It never stands: the
  blocks march along the path for ever, an endless stair (faster as the music moves), and every 4 to 7 s while
  playing (10 s in silence, sooner on a chord change or rising tension) they scatter and fly, one after another,
  into the next figure. While the voices are together the view sits on the diagonal and the figure closes,
  impossibly; as they drift apart it swings off and the blocks part. A note pops a block out, the pop running along
  the path; stars stream past as fast as the music moves.
- **PHYSARUM**: slime mould. Thousands of agents follow the trails they lay. Busy music speeds them; tension widens
  their sensing (calm: long veins, tense: a busy net); each note drops food where its pitch falls.
- **CYCLIC CA**: every cell is eaten by the next state: spirals. As many states as pitch classes sound (3 to 5);
  tension quickens the waves; notes seed new patches.
- **MOIRE**: two sets of rings over each other; their fringes are the interval between the two halves of the
  ensemble: simple ratios stand still, dissonance crawls.
- **ATTRACTOR**: Aizawa's strange attractor in three dimensions, 1500 points riding it as glowing threads, turning;
  tension opens its tube, notes throw points out where they fall.
- **NEBULA**: domain-warped noise (noise warped by noise warped by noise): gas folding and drifting; tension tears it
  into filaments, notes light stars.
- **QUASICRYSTAL**: plane waves from 5, 7 or 9 directions (the chord's) added: a never-repeating crystal that moves
  with the music.
- **HYPERBOLIC**: the Poincaré disc tiled by triangles {p, q} (the chord's), every point folded by three mirrors;
  busy music glides the disc through itself.
- **APOLLONIAN**: an Apollonian packing by repeated folding and inversion: circles in the gaps between circles;
  an endless dive toward the packing's limit set (a new dive fading in every ~2.6 decades), faster with busy music;
  tension changes its shape, the music turns the view.
- **FLOW**: 2000 particles in a curl-noise current leaving fading trails; tension makes it turbulent, notes release
  bursts.
- **HARMONOGRAPH**: four damped pendulums drawing at the ensemble's own ratios, each interval snapped to its
  nearest simple ratio and detuned by the voice's stray: settled voices draw still, closed figures; straying ones
  make them turn and tangle. Notes kick a pendulum.
- **REACTION**: Gray-Scott reaction-diffusion: coral grows; tension walks it to worms and restless spots, notes seed
  it, busy music runs it faster; it drifts, and patches clear and grow back.
- **CHLADNI**: sand on a vibrating plate gathers on the still lines of the chord's mode, the next chord's figure
  growing out of the last; tension adds a finer mode, settled voices gather the sand sharp.
- **FEEDBACK**: video feedback, each picture the last one zoomed, turned and fading, its colours drifting; the notes
  mark the rim by pitch class, a figure turns in the middle as loud as the music.

Over any world, the screen effects: hold HOME and press a button of the first row (FX to GLO) to turn one
on or off; several at once, named in the header; not saved, and PANIC ends them. FX: MIRROR (the left half mirrored); SEL:
PIXELS (blocks of 2, 3 or 4 pixels, bigger as the music gets busy); ENV: POSTER (four levels a channel); LFO:
DUOTONE (the brightness between two of the chord's colours); EDIT: STROBE (beats and hits flash the picture); GLO:
HUE DRIFT (the colours turn, faster as the music moves). Drawn a row at a time after the world's own row, so they
cost little and need no picture memory. `tests/screen_test.c` and `tests/host/screen.txt` check them.

Pictures are drawn at the screen's own 240 x 180: every other pixel each way, then the ones between wherever their
neighbours differ, and only smooth colour blended. A whole picture waits in the memory its world leaves free, exact in
all but a few worlds (`app/blocks.inc`). The aim is 20 pictures a second: a heavy world blends a little more to get
there, each to its own limit (`FS_MOST`, `app/app.c`), and past it comes later, not softer. Half the worlds are drawn
from tables made once a picture (`app/quick.inc`), the same pictures as their formulas (`tests/blocks_test.c`).

The dives, MANDELBROT (z² + c), MULTIBROT (z³ + c) and BURNING SHIP ((|x| + i|y|)² + c), are an endless zoom both
ways, in plain floats.

The set holds small copies of itself (minibrots; the burning ship's mini ships, found offline and kept where a copy's
inside matches the whole ship's). The journey is a chain of dives: from the whole set into one copy;
when the copy fills the view it is the whole set, in its own coordinates, and the next dive starts; out past the
whole set, the set is a copy in a set above, and the view is at the end of that dive. There is no first size and no
last: it goes down and up for ever, at the same cost.

Where the camera goes is the music's:

- **In or out: the tension.** Voices drifting apart, or dissonant chords, dive in; voices settled together rise out;
  in between, it hovers and drifts. The change of direction eases over two seconds, so a moment's change doesn't
  turn it round. Holding keys pulls the voices together, so the camera lifts while you hold a chord.
- **How fast: how busy.** Many notes and much motion: fast; sparse: slow; silence: a slow drift. Through a copy's
  dark body it never hovers.
- **Which branch: the keys.** At each fork (a new dive), the copies are ordered round the screen, and the degree of
  the last key you played (or, without one, the chord) picks which one comes next. A key early in a dive re-aims it
  once, gliding over two seconds.

The picture keeps what it already computed: as the view zooms, each screen line takes the nearest line it has, and
the spare time each frame refines the lines furthest from where they should be (the XaoS way). A frame costs the
same at every depth, and the sound never waits for the picture.

PHOENIX, LYAPUNOV, TRICORN and KALEIDO (`app/keep.inc`) keep their picture as lines, as the deep zooms do: when the
camera moves, each screen line takes the kept line nearest to it, and those furthest off are worked out anew. No pixel is
blended. For that a view does not turn and its set holds still (a new dive has its own), and the camera never goes faster
than the lines can follow (`KEEP_ZOOM`, `KEEP_SLIDE`, `keep_pace`). A new dive is worked out whole behind the old one
before it fades in. PHOENIX and TRICORN are coloured by the distance to the set, from the orbit's derivative, so a thread
thinner than a dot is still drawn unbroken; how thick it is, in dots, is decided in the colour table, at every zoom anew.
KALEIDO's beads are coloured by the step that came nearest to the middle; those too small to show are left out. LYAPUNOV
dives where calm and chaos meet. `tests/keep_test.c` checks the lines' distance from their places and the camera's pace.

PHOENIX, LYAPUNOV, TRICORN and KALEIDO dive as the deep zooms do
(voices apart: in; settled: out; a melody's steps, the phrases' too, add to it), toward the busiest detail,
and never stop at a depth: at float precision's floor (or a flat place)
a new dive fades in over the old one, both still zooming, and out past the whole set a deep view fades in the same
way. `tests/relay_test.c` checks they keep moving the way they are pushed; `tests/camera_test.c` that every fractal
world moves smoothly (few moves of over 3 pixels a tenth of a second) and shows detail, not plain background.

`tests/deep_test.c` checks the dives: the same notes give the same pictures; voices apart dive through copy after
copy, settled voices rise back out through the same copies, silence barely moves; busy playing moves faster than
sparse; the keys pick different branches, and an early key re-aims without a jump; a held view is sharp within a
second; no frame's iterations go over its budget. `tests/worlds_test.c` checks the computed worlds: each moves while
the music plays and more than in silence, is never blank, gives the same pictures for the same notes, and costs no
more than the worlds before it. `tests/emu_vis_test.mjs` steps the browser emulator through every world while
playing and checks the sound never waits for the picture. `tests/zoom_test.c` checks the zoom's rules.

### The worlds of `app/spaces.inc`

HALOS, TITAN, AURORA, CANYON, KLEINIAN, BLACK HOLE, LOG FOLD and CURRENTS each keep a table or a field in the
shared pool and draw every pixel of the 240 x 240 screen from it, a row at a time, straight to the panel. The costly
mathematics is done once, or a little a picture:

- HALOS: a picture's pixel at z is the last picture's at z^2 + c, a shade darker, and the notes' rings drawn
  over it. The set is never iterated: it is what is left of the rings after many pictures. z and -z are alike, so half
  is kept.
- TITAN, AURORA, CANYON: a column marches over a height map front to back; the picture keeps tone and haze in a
  byte, and sky, planet, curtains and the water's reflection are added as the rows go out.
- KLEINIAN: near its two ends the limit set repeats under a spiral, so one tile of signed distances (made by
  `tools/spaces_data.c`) wraps for ever.
- BLACK HOLE: each ray's path round the hole is worked out on entry, for every distance and angle; the camera only
  chooses where in that table the disc's plane lies.
- LOG FOLD: three steps a pixel, the logarithm from a table, and a map of the plane, folded a step out of itself, for
  the rest. A quarter of the pixels are worked out; one between is their mean where they agree, worked out where not.
- CURRENTS: a Turing pattern of four sizes, a cell a pixel, half the plane kept (the rest is it turned round); folds
  and detail are carried along the edges of the larger shapes. It moves every picture and grows every other one.

On the FM-1 the cost is the count of instructions, near three cycles each with their reads, whether the code runs from
flash or RAM, and playing takes about half the time. So the rows are written in the panel's byte order
(`morph_direct_be`), the loops unrolled by four, the colour tables hold light, white and dither's range at once and are
remade half a picture. Pictures a second on the device, GAMELAN playing, the VISUALS page open: HALOS 22,
KLEINIAN 18, BLACK HOLE 15, CANYON 15, AURORA 13, LOG FOLD 11, TITAN 11, CURRENTS 9.

`tests/spaces_test.c` checks that they start from any memory, move without a jump, are sharp to the pixel, fill the
whole screen and do their work in slices.

## The tests in detail

```
base/tools/setup_toolchain.sh             # once: JieLi toolchain, SDK, node, venv (Docker)
tests/run.sh                              # everything below
base/.venv/bin/python tools/build.py app          # app/build/morphogen.fwsc
base/.venv/bin/python tools/build.py app --host   # app/build/host/morphogen_host SCRIPT OUTDIR
base/.venv/bin/python tools/build.py app --web    # app/build/emu (emcc: ~/emsdk)
```

`tests/run.sh` runs: the engine under ASan/UBSan (every scene's progression metrics, sync, MIDI, governor,
determinism, a 60-second torture per machine, fuzz); the camera tests (zoom, navigation, deep zooms) under ASan/UBSan; the sound tests (`tests/sound_test.c`, ASan/UBSan:
the eight scenes bit-identical to before the new timbres, each illusion measured (the Haas delay, the Tartini tone's
level, the ears changing on the beat, the Doppler bend's sign and size, the gaps' rate and loudness), no click when
an illusion or a timbre is switched while playing, each new timbre's level, range, determinism and response to
scatter and BRIGHT; and an optimised build that checks each new timbre costs no more than the costliest of the first
eight, the illusions at most half a timbre); the FM-1 build with all its checks; every host scenario in
`tests/host/` with and without sanitizers (play, sync with an MPC's clock, save and reboot, governor and bypass,
power cut in a save, damaged flash, a session saved by the older MORPHOGEN (version 2: it still loads), four
forged sessions); the browser emulator under node (all scenes sound and
draw, clock follow, save and reload; the fabric's pages reached, named and sounding). `tests/fabric_test.c` (ASan,
and an optimised cost build) checks the fabric: the keys' ADSR, tuning, no clicks, MIDI alike, voice stealing and
cost; the pulse following the ensemble, shaped by tension, its SHAPE, LENGTH, SPAN, STRAY, DENSITY, keeping time
(40 and 240 BPM, an outside clock), as loud as without it; ARP; the phrases; the governor's order.
