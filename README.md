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
| 2 | COUNTERPOINT | A minor | chord walk | ORGAN | quarter tones | NEWTON |
| 3 | CELL GARDEN | E phrygian | cinematic form | GLASS (FM) | sixth tones | JULIA |
| 4 | SLOW ASCENT | F major | ascending form | SHIMMER | just | CHORD JULIA |
| 5 | MODAL WALK | G mixolydian | chord walk | REED | harmonic series | BURNING SHIP |
| 6 | PENTA DRIFT | C# pentatonic | deep form | VAPOR (rung noise) | quarter tones | PHOENIX |
| 7 | NIGHT ENGINE | C minor | chord walk | BOWED | sixth tones | TRICORN |
| 8 | CONVERGENCE | D dorian | chord walk | ABYSS | harmonic series | MANDELBROT |

Measured by `tests/engine_test.c` over 64 bars each: the ensemble strays 2.5–5.4 semitones from its chord tones and
meets again within 0.01–0.12, passes through 350–440 different harmonies (to a quarter tone), 4–6 distinct chords,
31–43 chord changes.

Twenty visual worlds (HOME + ALGO). JULIA, CHORD JULIA, MANDELBROT and NEWTON zoom endlessly: a Julia set is
self-similar at each of its repelling periodic points (zoomed by the cycle's multiplier and turned by its angle, it is
the same picture again), so the camera zooms within one such band and wraps, seamlessly, for ever; pixels near the
point jump through the linear region straight to where they escape, so the cost is the same at any depth. MANDELBROT
does it at Misiurewicz points (checked offline in float32: the same escape counts, shifted by the period), NEWTON at
its pole. The sets are made from the music as they are drawn: JULIA's constant follows the voices' strays from their
chord tones, CHORD JULIA's sits at the chord's angle on the main cardioid's edge and leaves it as the voices scatter,
NEWTON relaxes as they scatter; the periodic point is tracked as the set changes.

What you hear, you see at once (measured by `tests/link_test.c`: the loudness and the zoom's pulse correlate at
0.5-0.7 with no lag, gone by ~90 ms): the accents pump the zoom (the envelope against its own recent average), a bass
note punches it, every other note flicks the view's angle by its pitch and steps the colour bands, the voices'
microtonal bend twists the view (up one way, down the other, back as they return), a chord change turns it, the zoom
surges on each beat, goes in as the voices converge and drifts back out as they scatter.

Over that, how things move is how the music moves: the engine measures the ensemble's pitch drift (semitones a second), the
note density and the hits, smoothed quickly when it rises and slowly when it settles. The zoom's speed (about 0.1 to
0.7 decades a second), the turning (its direction from whether the voices stray up or down), the drift of the view,
and how fast the sets change all follow it: a held, still chord gives a slow, smooth glide; fast drifting voices a
rush. Bass hits punch the zoom; the palette cycles faster when the ensemble meets. The other fractals (BURNING SHIP,
TRICORN, PHOENIX, LYAPUNOV, KALEIDO, CLIFFORD) take journeys into their known detail and back, on the same musical
clock.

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
