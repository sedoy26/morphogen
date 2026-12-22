# MORPHOGEN for the M-VAVE FM-1

A generative four-layer synth for the FM-1, on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0). It
follows an MPC's MIDI clock or runs on its own. Every scene is a progression that changes as it plays: a 16-bar chord
form or a weighted chord walk with cadences, key moves every 32 bars, four generators that answer the harmony, and a
visual world on the screen that moves with the music.

Started from MORPHOGEN 0.5.1 (`original/`, an engine and an uncompiled adapter). This tree has the engine
reworked (harmony, sync, governor, safety) and a real fm1-base adapter, built and tested against the FM-1's toolchain.

## The scenes

| # | Scene | Key | Harmony | What moves |
|---|---|---|---|---|
| 1 | DEEP CURRENT | D dorian | 16-bar form i–iv–vi–v… | Markov bass, Turing counterline, fractal FM bed |
| 2 | COUNTERPOINT | A minor | chord walk | two counterpoint voices against a walking bass |
| 3 | CELL GARDEN | E phrygian | cinematic form | cellular-automaton rhythms, resonant FM |
| 4 | SLOW ASCENT | F major | ascending form | arpeggio climbing over a drifting pad |
| 5 | MODAL WALK | G mixolydian | chord walk | walk, Euclid and Markov layers interlocking |
| 6 | PENTA DRIFT | C# pentatonic | deep form | drones and Turing loops, wide space |
| 7 | NIGHT ENGINE | C minor | chord walk | acid bass, glitch, dub chords |
| 8 | CONVERGENCE | D dorian | chord walk | 2–6 voices drifting apart and converging onto the chord |

Measured by `tests/engine_test.c` over 64 bars each: 4–6 distinct chords, 31–43 chord changes, 5–8 pitch classes
in the busiest layer, the walk scenes never repeating a 32-bar half.

## Controls

| | |
|---|---|
| PLAY | start / stop; joins a running MIDI clock (SYNC AUTO) |
| SEL + PLAY | panic: all notes off |
| PRESET encoder | scene (at the next bar while playing) |
| SELECT encoder | focused layer A–D |
| ALGO encoder | the focused layer's generator; HOME + ALGO: the scene's visual world |
| HOME | ACTIVITY, EVOLVE, COLOR, SPACE (a convergence layer: COHERENCE, SPREAD, GLITCH, GLIDE) |
| SEQ | LENGTH, HITS, ROTATE, PROB (a convergence layer: BARS, VOICES, HOLD, SPECTRUM) |
| SEL + SEQ | load the CONVERGENCE scene |
| GLO | ROOT, SCALE, CHORD, FORM (MANUAL, DEEP, ASCENT, CINEMA, WALK) |
| SEL + GLO | SETUP: TEMPO, SYNC (AUTO / INTERNAL), MIDI CHANNEL, COMMANDS; the header shows CPU %, voices, xruns |
| FX | DELAY, REVERB, SWING, MUTATION |
| EDIT | MACHINE, INDEX, RATIO, FEEDBACK |
| ENV | ATTACK, RELEASE, GATE, DETUNE |
| LFO | RATE, DEPTH, SHAPE, TARGET |
| SEL (alone) | MIXER: LEVEL, PAN, MODE, RANGE |
| SEL + white keys 1–4 | layers A–D on / off |
| REC / SEL + REC | capture 4 bars / 4 bars solo |
| SAVE | save the session (while playing: saved at the stop, a flash write would stall the sound) |
| SEL + SAVE | undo the last pattern change |
| ARP | keys: scale notes → chords (white I–VII, then roots) → chromatic |
| black keys | momentary transformations: ratchet, half, double, reverse, freeze, mutate, mirror, gate, drift, dub, void |
| OCT − / + | keyboard octave |

MIDI in: notes on the MIDI channel (default **16**, so an MPC's pads on channels 1–15 pass by) play the focused
layer; clock, Start, Stop, Continue; CC 20–23 for the HOME macros; program change for scenes; with COMMANDS on,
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
