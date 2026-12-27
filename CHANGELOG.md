# Changelog

## 0.7.0

**Seven new worlds, a deeper sound, a cast for every scene, piano keys, and six effects to play.**

### Fly over Titan, fall round a black hole

Eight new pictures, 36 worlds in all. Leave the FM-1 alone for six seconds and they take the whole screen; touch it and the bars are back.

- **TITAN, AURORA, CANYON**: flights over a land with a sky. A ringed planet mirrored in still water, northern lights over ice, red mesas.
- **BLACK HOLE**: a disc of glowing gas, its light bent the way a real one bends it.
- **KLEINIAN**: a double spiral of spheres you can fall into for ever.
- **HALOS**: rings of light, one a note, repeating down into a Julia set. It takes CHORD JULIA's place.
- **LOG FOLD** and **CURRENTS**: a plane folded into itself, and a body whose folds and detail stream.
- **TUNNEL** is a flight now: bends that hide what is ahead, walls that change every few seconds, a ring of light for every note.

### Sharper, and faster

Four fractals keep every line they have already worked out, so the time goes into new detail. Every dot is exact now, where 0.6.0 blended most of them. Measured on an FM-1 with music playing:

| World | Pictures a second, 0.6.0 | Now | Dots exact, 0.6.0 | Now |
| --- | --- | --- | --- | --- |
| PHOENIX | 6 | **26** | 27 % | **all** |
| TRICORN | 7 | **26** | 38 % | **all** |
| LYAPUNOV | 21 | **26** | 6 % | **all** |
| KALEIDO | 22 | **26** | 12 % | **all** |

PHOENIX's and TRICORN's finest threads show unbroken. KALEIDO's beads have clear colours and edges.

### Deeper sound

Everything now goes through a mastering chain that listens to each scene and corrects it.

- **Lows you can feel**: scenes that had nearly nothing under 80 Hz get a soft bass note on the chord's root. The others get the bass they were short of. Every bass gets overtones too, so a small speaker plays it.
- **Highs that sit in the mix**: the upper mids and the highs are each led down to a darker balance, and sudden harsh notes are held.
- **Cleaner**: the last limiter no longer bends every sound, only the peaks.
- **Even scenes**: the quietest and the loudest used to be about 9 dB apart. Now it is about 4.
- **Wider**: narrow scenes open up on headphones and speakers, the bass stays in the middle, and in mono nothing goes missing.
- **Room to breathe**: the drifting voices are worked out sixteen samples at a time instead of one by one, with the same sound. The heaviest scenes had been coming close to the processor's limit.
- **Yours to turn**: LOWS, HIGHS, GLUE and AMOUNT on the MASTER page (SEL + GLO, twice), WIDTH, REVERB, ECHO and WARMTH on MASTER 2 (once more). AMOUNT at 0 is the sound without it.

### Every scene its own cast

- Layers A, B and C have eight more machines: KICK, BELL, CHIP, FLUTE, VOX, SNARE, ORGAN and HAT. Each of the 24 scenes picks its own, in its own registers.
- The keys have a sound of their own, and so do the pulse and the phrases, another in every scene. SOUNDS (ENV, third page) sets both.
- Scenes you have changed and saved keep their sound. The others become the new ones.

### Play it like a piano, bend it like a record

- **The keys are a piano's**: every key a semitone. NOTES (the scene's scale) and CHORDS are still there, on SEL + ARP.
- **They play the layer you have selected**: A, B and C each with their own machine and register, D with the keys' own sound. Four instruments in every scene.
- **Six effects over everything you hear**: hold FX and press OP1 to OP6, the first six black keys, for DIVE, CRUSH, GATE, RING, WASH or RADIO. Tap to keep one on, or hold it. The top of the screen names those that are on, their keys glow, and the picture plays along.

### Changed controls

- SELECT turns through the visual worlds. The layer it used to choose is now SEL + SELECT: hold SEL and turn.
- HOME + ALGORITHM does nothing of its own any more.
- The screen effects (HOME + a button) are named at the top while they are on. SEL + PLAY ends them, and they are no longer saved.

## 0.6.0

The first release for the FM-1 itself.

- 24 scenes: eight for the ensemble alone and sixteen genres, from DUB TECHNO to FELT PIANO.
- The ensemble: six voices that part and meet, sixteen timbres, four tunings.
- WAVES: eight textures beside the notes.
- The pulse, phrases that sing a motif, a director that plays the long arc, and MACROS for the whole piece.
- A long hall, a tempo echo, four illusions, two LFOs a layer.
- 29 visual worlds at the screen's own resolution, with six effects over them.
- A fractal that grows its branches at power-on, computed there and then. While an update is written, the same one grows with it.
- Follows a MIDI clock; scenes by Program Change; CCs for the big controls.
- A guided first five minutes in the browser version.

It began as MORPHOGEN 0.5.1, a simulator and an engine (`original/`).
