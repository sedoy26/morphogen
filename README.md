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
| 1 | DEEP CURRENT | D dorian | 16-bar form | CHOIR (formants) | just | MANDELBROT |
| 2 | COUNTERPOINT | A minor | chord walk | ORGAN | quarter tones | MULTIBROT |
| 3 | CELL GARDEN | E phrygian | cinematic form | GLASS (FM) | sixth tones | MANDELBROT |
| 4 | SLOW ASCENT | F major | ascending form | SHIMMER | just | MULTIBROT |
| 5 | MODAL WALK | G mixolydian | chord walk | REED | harmonic series | MANDELBROT |
| 6 | PENTA DRIFT | C# pentatonic | deep form | VAPOR (rung noise) | quarter tones | MULTIBROT |
| 7 | NIGHT ENGINE | C minor | chord walk | BOWED | sixth tones | MULTIBROT |
| 8 | CONVERGENCE | D dorian | chord walk | ABYSS | harmonic series | MANDELBROT |

Measured by `tests/engine_test.c` over 64 bars each: the ensemble strays 2.5–5.4 semitones from its chord tones and
meets again within 0.01–0.12, passes through 350–440 different harmonies (to a quarter tone), 4–6 distinct chords,
31–43 chord changes.

Twenty-one visual worlds (HOME + ALGO). Every scene starts in one of the two deep zooms: MANDELBROT (z² + c) and
MULTIBROT (z³ + c). They are endless journeys into the set itself, not a picture scaled in and out:

- **Deep.** The view's centre is kept as a pair of floats (double-single arithmetic: ~1e-15 on a single-precision
  FPU); one reference orbit is iterated at that precision and every pixel as a small difference from it
  (perturbation, rebased when it would go wrong), the shared first iterations skipped by a series. So the view zooms
  to 1e-11 of the set's width, five decades past where float32 drowns.
- **Endless.** On the way down it looks for the minibrots ahead (the orbit's near returns, Newton's method for the
  nucleus, its size from the derivatives). Deep enough, it steers into one; when that copy fills the view it becomes
  the whole set (the coordinates renormalised, the old set remembered on a stack) and the view glides on, by itself,
  into a busy spot of its edge, and the journey goes on. Back out past the whole copy, it is a minibrot in the old
  set again.
- **On the set.** Each frame, statistics of the picture (per cell of a 16 × 12 grid: the pixels on the edge by the
  distance estimate, inside, undecided, their cost) choose where to go. It zooms in only where the middle of the view
  is edge; with too little edge or too much inside it backs out by itself; the target is always a busy stretch of
  edge. The iteration limit follows the view (more where the escape counts run late, fewer when it costs too much;
  a minibrot's period while diving into it), about 40–60 iterations a pixel, half the pixels interpolated where
  their neighbours agree.

The notes steer it. Their step sets the zoom's speed: each note changes it by its step from the last (up, faster in;
down, slower, then out; a 2nd 0.08 decades a second, a 5th 0.3, an octave 0.8), and it keeps that speed between
notes. Their place on the keys and the tune's direction point the way: low keys left, high keys right, up the screen
as the tune rises, down as it falls. The view goes the way they point along the edge, to a target a little ahead
that is kept unless a clearly better one turns up, with momentum, so the travel is steady, not a search; where the
set ends that way, it slides along the edge or rests. About 3 s without a note, the zoom and the travel ease to a
stop (a slow drift). Holding or letting go of a key changes nothing on the screen (notes flash at their onset only).
The notes you play (keys, MIDI) lead; after 4 s without them, the generated lines do.

The branches bend: four regions of the screen, each pushed by two of the ensemble's voices and by the notes played.
The palette runs along the escape counts the view holds (its range eased over a second), the edge itself lit.

JULIA, CHORD JULIA and NEWTON are navigated too, through their invariance: a Julia set's map takes it onto itself, so
when the view gets too close for float precision it moves itself on by a map (too far out: back, through a preimage
the music picks). JULIA's constant follows the voices' strays and the chord; CHORD JULIA sits in the chord's bulb of
the Mandelbrot set; NEWTON relaxes as the voices scatter. The other fractals dive into their known detail as you
climb and come back out as you fall.

`tests/deep_test.c` checks the deep zooms: the double-single arithmetic, every frame showing the set's edge in long
noodling sessions, the cost a pixel, no frame jumps, a 90-second climb through 20+ decades and several minibrots with
the edge in view, the travel the way the notes point and steadily, a release changing nothing, stopping in silence.
`tests/zoom_test.c` checks the zoom's rules, `tests/nav_test.c` the Julia and Newton navigation.

## Building and testing

```
base/tools/setup_toolchain.sh             # once: JieLi toolchain, SDK, node, venv (Docker)
tests/run.sh                              # everything below
base/.venv/bin/python base/tools/build.py app          # app/build/morphogen.fwsc
base/.venv/bin/python base/tools/build.py app --host   # app/build/host/morphogen_host SCRIPT OUTDIR
base/.venv/bin/python base/tools/build.py app --web    # app/build/emu (emcc: ~/emsdk)
```

`tests/run.sh` runs: the engine under ASan/UBSan (every scene's progression metrics, sync, MIDI, governor,
determinism, a 60-second torture per machine, fuzz); the camera tests (zoom, navigation, deep zooms) under ASan/UBSan; the FM-1 build with all its checks; every host scenario in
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
