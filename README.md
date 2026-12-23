# MORPHOGEN for the M-VAVE FM-1

A generative four-layer synth for the FM-1, on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0). It
follows an MPC's MIDI clock or runs on its own. Every scene is a progression that changes as it plays: a 16-bar chord
form or a weighted chord walk with cadences, key moves every 32 bars, four generators that answer the harmony, and a
visual world on the screen that moves with the music.

Started from MORPHOGEN 0.5.1 (`original/`, an engine and an uncompiled adapter). This tree has the engine
reworked (harmony, sync, governor, safety) and a real fm1-base adapter, built and tested against the FM-1's toolchain.

## The scenes

Every scene has THE ENSEMBLE at its heart (`app/ensemble.inc`): up to eight voices, each three oscillators, that
come together on the chord in just intonation, swell as one, then fall apart: each voice wanders on its own (quarter
tones, sixth tones, the harmonic series' 7th and 11th, excursions to neighbouring scale tones) at its own speed, so
between the chords they pass through harmonies of their own, and meet again on the next chord, voice-led. Under it,
the other three layers generate bass, lines and rhythms over the same harmony, and everything goes into THE HALL, an
eight-line feedback delay network reverb (up to ~15 s). Every voice has its own tone filter (a state-variable
low-pass with resonance that BLOOMs open as the voices meet, and tracks their pitch), drive, octave and stereo width.
Holding a key pulls the voices together onto the chord it plays; letting go lets them drift again.

| # | Scene | Key | Harmony | Ensemble | Tuning | Visual world |
|---|---|---|---|---|---|---|
| 1 | DEEP CURRENT | D dorian | 16-bar form | CHOIR (formants) | just | JULIA GARDEN |
| 2 | COUNTERPOINT | A minor | chord walk | ORGAN | quarter tones | NEWTON |
| 3 | CELL GARDEN | E phrygian | cinematic form | GLASS (FM) | sixth tones | JULIA |
| 4 | SLOW ASCENT | F major | ascending form | SHIMMER | just | CHORD JULIA |
| 5 | MODAL WALK | G mixolydian | chord walk | REED | harmonic series | JULIA GARDEN |
| 6 | PENTA DRIFT | C# pentatonic | deep form | VAPOR (rung noise) | quarter tones | CHORD JULIA |
| 7 | NIGHT ENGINE | C minor | chord walk | BOWED | sixth tones | NEWTON |
| 8 | CONVERGENCE | D dorian | chord walk | ABYSS | harmonic series | JULIA GARDEN |

Measured by `tests/engine_test.c` over 64 bars each: the ensemble strays 2.5–5.4 semitones from its chord tones and
meets again within 0.01–0.12, passes through 350–440 different harmonies (to a quarter tone), 4–6 distinct chords,
31–43 chord changes.

Twenty visual worlds (HOME + ALGO). JULIA, JULIA GARDEN, CHORD JULIA and NEWTON are navigated, endlessly. A Julia
set is completely invariant: its map takes it onto itself, conformally, so the view at a point of it is, to a pixel,
the view at the point's image, wider by the map's derivative and turned by its angle, every escape count one lower.
The camera zooms freely; when it gets too close for float precision it moves itself on by a map (too far out: back,
through a preimage the music picks), the colours shifted by the counts. It never ends, and the point it looks at can
go anywhere on the set.

The notes steer it. Their step sets the zoom's speed: each note changes it by its step from the last (up, faster in;
down, slower, then out; a 2nd 0.08 decades a second, a 5th 0.3, an octave 0.8), and it keeps that speed between
notes. Their place on the keys points the way the view travels: low keys left, high keys right, up the screen as the
tune rises, down as it falls. The view is held on the set's edge (from outside by the distance estimate, inside and
in Newton's basins by the nearest edge point found on growing rings) and drawn to where the picture is busiest: it
travels along the edge, never off it, and zooms in only while it is on it; lost, it backs out until the edge is in
view. About 3 s without a note, the zoom and the travel ease to a stop. Holding or letting go of a key changes
nothing on the screen (notes flash at their onset only). The notes you play (keys, MIDI) lead; after 4 s without them,
the generated lines do, each step measured within its own line, a chord by its first note.

The branches move by themselves. At the step where the view, carried along its point's orbit, has grown to the whole
set's size, each part of it is pushed by the region of the plane it passes through: four regions, each bent by two
of the ensemble's voices (their stray from their chord tones) and by the notes played (each note its pitch's region,
up or down with its step, relaxing over ~5 s). The branches that pass there bend with them, the others keep still.

The sets: JULIA's constant follows the voices' strays and the chord; JULIA GARDEN is a different connected Julia set
per scene, nudged by the chord; CHORD JULIA sits in the chord's bulb of the Mandelbrot set (found by Newton's method:
I a 1/3 bulb, three spiral arms; ii 2/5, five; iii 1/4; ...), the voices moving it about inside; NEWTON relaxes as
the voices scatter. The set moves more slowly the closer the view (a little of the set is a lot of the view).
`tests/zoom_test.c` checks the zoom's rules, `tests/nav_test.c` the navigation in every endless world: hardly a
frame of plain background, no frame jumping, the travel the way the notes point, a release changing nothing, the
zoom and travel stopping in silence. The other fractals dive into their known detail as you climb and come back
out, past the whole set into the dark, as you fall.

## Controls

| | |
|---|---|
| PLAY | start / stop; joins a running MIDI clock (SYNC AUTO) |
| SEL + PLAY | panic: all notes off |
| PRESET encoder | scene (at the next bar while playing) |
| SELECT encoder | focused layer A–D |
| ALGO encoder | the focused layer's generator; HOME + ALGO: the scene's visual world |
| HOME | ACTIVITY, EVOLVE, COLOR, SPACE; on the ensemble (each scene starts focused on it): COHERENCE (AUTO or held), DRIFT, WANDER, EXCURSION |
| SEQ | LENGTH, HITS, ROTATE, PROB; on the ensemble: BARS a cycle, VOICES, HOLD, TUNING (JUST, QUARTER, SIXTH, HARMONIC) |
| SEL + SEQ | load the CONVERGENCE scene |
| GLO | ROOT, SCALE, CHORD, FORM (MANUAL, DEEP, ASCENT, CINEMA, WALK) |
| SEL + GLO | SETUP: TEMPO, SYNC (AUTO / INTERNAL), MIDI CHANNEL, COMMANDS; the header shows CPU %, voices, xruns |
| FX | DELAY, REVERB, SWING, MUTATION; FX again: HALL (SIZE, DAMP, MIX, MOTION); again: ECHO (TIME 1/8–1/2, FEEDBACK, the layer's ECHO and HALL SEND), the scene's |
| EDIT | MACHINE, INDEX, RATIO, FEEDBACK; on the ensemble: TIMBRE, BRIGHT, SPAN, UNISON |
| ENV | ATTACK, RELEASE, GATE, DETUNE; on the ensemble: SWELL, FADE, GLIDE, GRAIN |
| LFO | RATE, DEPTH, SHAPE, TARGET; on the ensemble: TONE (CUTOFF, RESONANCE, BLOOM, DRIVE) |
| SEL (alone) | MIXER: LEVEL, PAN, MODE, RANGE; on the ensemble: VOICES (LEVEL, OCTAVE, WIDTH, PAN) |
| SEL + white keys 1–4 | layers A–D on / off |
| REC / SEL + REC | capture 4 bars / 4 bars solo |
| SAVE | save the session (while playing: saved at the stop, a flash write would stall the sound) |
| SEL + SAVE | undo the last pattern change |
| ARP | keys: scale notes → chords (white I–VII, then roots) → chromatic |
| keys, on the ensemble | held: the voices come together on the chord |
| black keys | momentary transformations: ratchet, half, double, reverse, freeze, mutate, mirror, gate, drift, dub, void |
| OCT − / + | keyboard octave |

MIDI in: notes on the MIDI channel (default **16**, so an MPC's pads on channels 1–15 pass by) play the focused
layer; clock, Start, Stop, Continue; CC 20–23 for the HOME macros, 24 coherence, 25–27 drift, grain, glide, 28–31
the ensemble's CUTOFF, RESONANCE, BLOOM, DRIVE, 85–90 HALL SIZE, DAMP, MIX, ECHO TIME, FEEDBACK, HALL MOTION (map them
to the MPC's Q-Links); program change for scenes; with COMMANDS on,
notes 84/85 hold resolve / dissolve.

## Safety: what keeps the FM-1 out of trouble

- **Only the app slot is written.** fm1-base's update loader stays in the package (checked: `fm1_install.py`'s parser
  accepts it, identity `FM-1_61700`), so any later USB update works, back to DEL RIO or anything else.
- **Boot guard.** A start that fails is counted: after one, MORPHOGEN leaves its saved session alone and starts on the
  factory scenes; two in 30 s is fm1-base's safe mode (no sound, USB update works); REC held at power-on is the
  chip's own update mode.
- **Saved data cannot stop a start.** The session is loaded whole or not at all (length, magic, version, checksum on
  top of the store's CRC), and every value goes through the engine's clamps. Tested with damaged sectors, another
  firmware's object, random bytes and a record with every value at its extreme (`tests/forge_store.py`).
- **Saves only when stopped**, from the main loop. A power cut in the middle of a save leaves the old session or the
  new one (A/B sectors), tested.
- **CPU governor.** The FM-1's capacity for this engine has not been measured, so nothing assumes it: a block over
  90 % sheds two voices (16 → 4), then convergence voices (6 → 3); if blocks still run over, the engine is bypassed
  ("CPU LIMIT", silence) so the main loop always runs and the watchdog is fed. Calm blocks give voices back.
- **Bad numbers.** A filter or effect state that goes NaN or runs away is reset (counted, never seen in tests).
  Indices from floats are masked. No doubles, no 64-bit multiply beside a load, no register access (build checks).
- **Stacks** checked statically by the build: main 3.0 KB of 24 KB, interrupt 1.5 KB of 7.9 KB.

## Building and testing

```
base/tools/setup_toolchain.sh             # once: JieLi toolchain, SDK, node, venv (Docker)
tests/run.sh                              # everything below
base/.venv/bin/python base/tools/build.py app          # app/build/morphogen.fwsc
base/.venv/bin/python base/tools/build.py app --host   # app/build/host/morphogen_host SCRIPT OUTDIR
base/.venv/bin/python base/tools/build.py app --web    # app/build/emu (emcc: ~/emsdk)
```

`tests/run.sh` runs: the engine under ASan/UBSan (every scene's progression metrics, sync, MIDI, governor,
determinism, a 60-second torture per machine, fuzz); the FM-1 build with all its checks; every host scenario in
`tests/host/` with and without sanitizers (play, sync with an MPC's clock, save and reboot, governor and bypass,
power cut in a save, damaged flash, three forged sessions); the browser emulator under node (all scenes sound and
draw, clock follow, save and reload).

## First flash checklist

1. `tests/run.sh` passes on the build you flash; note the `build` id it prints.
2. `base/.venv/bin/python base/tools/fm1_install.py --info`: the FM-1 answers.
3. `base/.venv/bin/python base/tools/fm1_install.py --yes app/build/morphogen.fwsc`
4. `--info` again: `FM-1_61700`.
5. On the FM-1: PLAY, then SEL + GLO: the header's CPU % on each scene. Over ~80 % or xruns counting up: say so
   before playing it live (the governor holds it, but with fewer voices).
6. Plug the MPC: Start on the MPC runs it, Stop stops it, the tempo follows.

## Recovery

- Back to the previous firmware: `fm1_install.py --yes ~/workspace/music/mvave/delrio/release/delrio-1.0.1.fwsc`
  (any `.fwsc`, works from MORPHOGEN, from safe mode and from update mode).
- It will not start: power it on twice within 30 s → safe mode (screen says so, no sound), then install over USB.
- Nothing on the screen at all: hold REC while powering on → the chip's update mode; install over USB.
- A crash record: `base/.venv/bin/python base/tools/fm1_remote.py crashes` names the build and the address.

## Licence

MPL-2.0, as fm1-base and MORPHOGEN 0.5.1 (`LICENSE`).
