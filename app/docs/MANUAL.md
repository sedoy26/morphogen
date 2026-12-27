# MORPHOGEN

MORPHOGEN turns the M-VAVE FM-1 into a synth that writes its own music, and lets you steer. Press PLAY and it starts composing: chords that move, voices that drift apart and meet again, bass, lines and rhythms that never settle into a loop. Hold a key and it follows you. Turn a knob and the whole piece leans that way.

![MORPHOGEN playing the scene DEEP CURRENT: a fractal fills the screen, the page ENSEMBLE and its four values below it](img/home.png "DEEP CURRENT, just after PLAY")

---

## Contents

1. Install
2. Your first five minutes
3. The screen and the controls
4. Playing the keys
5. Steering the whole piece
6. The scenes
7. The sound
8. Effects and textures
9. The pictures
10. Sequencing the other layers
11. Saving
12. MIDI and USB audio
13. If something goes wrong

---

## 1. Install

You can try everything first in the [browser](../emu/). It runs the same code as the FM-1, with sound.

To put it on an FM-1:

1. Connect the FM-1 to your computer with a USB data cable and switch it on.
2. Open the [installer](../install/) in Chrome or Edge. Other browsers can't reach USB MIDI devices this way.
3. Press Install and allow MIDI when the browser asks.
4. Leave the cable in until it says it is done. It takes about a minute.

![The update screen at 42 percent: a fractal island with half-grown branches, UPDATING, DO NOT UNPLUG, DO NOT POWER OFF](img/update.png "The branches grow as the update is written")

That picture is the progress bar: a bare island at 0 percent, every branch at 100. Then the FM-1 restarts, and the same picture grows again at every power-on.

From a terminal, use `python3 base/tools/fm1_install.py morphogen-VERSION.fwsc` in the source repository.

You can go back at any time. The installer's last section puts M-VAVE's own firmware back, and any other FM-1 firmware installs over this one. MORPHOGEN can't read projects or samples made with another firmware, so save those first. You install at your own risk.

---

## 2. Your first five minutes

The [browser version](../emu/) walks you through these steps on the instrument itself.

1. **Press PLAY.** The music starts and keeps changing. Give it half a minute.
2. **Hold a key, or a few.** They are laid out as a piano's. The voices gather round the chord you hold and drift off when you let go.
3. **Turn PRESETS.** That's another scene. While music plays, it comes in at the next bar.
4. **Turn KNOB 1** on the first screen. On most scenes it is COHERENCE: high, the voices lock into one chord; low, they wander.
5. **Press FX four times** to reach WAVES and turn KNOB 1 for a texture: surf, solar wind, a pulsar. KNOB 2 is how loud.
6. **Turn SELECT** for another picture.
7. **Hold FX and tap OP1,** the first black key. Everything goes under water, and the screen says DIVE. The same again ends it.
8. **Press SAVE** if you like where you ended up. SAVE is lit whenever there is something to keep.

---

## 3. The screen and the controls

The top line shows the scene, where the tempo comes from (INT is the FM-1's own clock, EXT an outside one, WAIT an outside one that has gone quiet), the tempo, and RUN while it plays. The picture is in the middle. At the bottom is the current page: its name, the layer it acts on, the chord playing now, and four values. KNOB 1 to KNOB 4 change those four.

Turn a knob slowly for single steps. Spin it and the steps grow, so one quick spin crosses the whole range.

| Control | What it does |
| --- | --- |
| PLAY | Start and stop. SEL + PLAY silences every note. |
| PRESETS | The scene, 1 to 24. |
| SELECT | The picture: 36 visual worlds. |
| SEL + SELECT | Hold SEL and turn: the layer the pages act on, A, B, C or D. D is usually the ensemble. |
| ALGORITHM | How that layer makes its notes. |
| HOME | The first page. Again: MACROS, then DIRECTOR. |
| SEQ | PULSE, FIGURE, PHRASES, LINES, CYCLE. On layers A to C: SEQUENCE, LINES. |
| FX | EFFECTS, HALL, ECHO, WAVES, ILLUSION, ILLUSION 2, SENDS. |
| EDIT | TIMBRE (SOUND on layers A to C), then VISUALS. |
| ENV | BREATH (ENVELOPE on layers A to C), then KEYS, then SOUNDS. |
| LFO | TONE, LFO 1, LFO 2. On layers A to C: LFO, LFO 2. |
| GLO | HARMONY. SEL + GLO: SETUP, again: MASTER, again: MASTER 2. |
| FX + OP1 to OP6 (the first six black keys) | An effect over everything: see Effects you play, in part 4. |
| SEL | VOICES (MIXER on layers A to C). Hold it for the second functions. |
| REC | Holds what is playing for 4 bars, so you can play over it. SEL + REC: only the current layer. |
| ARP | Your held keys become the pulse's notes. |
| OCT− and OCT+ | The keys, up to two octaves down or up. |
| SAVE | Keeps everything. SEL + SAVE undoes the last pattern change. |
| SEL + SEQ | Sets the ensemble up afresh. |
| SEL + the first four white keys | Layers A, B, C and D on or off. |

---

## 4. Playing the keys

The keys are a piano's: every key a semitone, white and black, from F. They sound with the music stopped too, and play the layer you have selected (SEL + SELECT): A, B and C each their own machine, D the scene's keys sound. So every scene gives you four instruments.

While you hold keys, the voices pull together onto your chord. With **ARP** lit, your keys feed the pulse instead: hold a chord and it plays figures from it.

**SEL + ARP** changes what the keys are: PIANO, NOTES (the white keys are the scene's scale, so nothing sounds wrong) or CHORDS (white keys 1 to 7 choose the chord, the rest the root). SAVE keeps your choice.

![The KEYS page: attack, decay, sustain and release](img/keys.png "KEYS: ENV, pressed twice")

The KEYS page sets how your notes start and end with layer D selected, from 1 ms to about a minute. On A, B and C the layer's own ENVELOPE does.

**SOUNDS** (ENV, third page) picks who plays what. KEYS SOUND is the sound of your keys with layer D selected, LEAD SOUND that of the pulse and the phrases: any of the sixteen timbres, or AS VOICES, the same as the ensemble. PULSE LEVEL and PHRASES set how much of the lead you hear.

**Effects you play.** Hold FX and press one of the first six black keys, printed OP1 to OP6. They work on everything you hear, in every scene, on your keys too.

| FX + | Effect | What you hear |
| --- | --- | --- |
| OP1 | DIVE | Under water, wobbling |
| OP2 | CRUSH | Broken into coarse steps |
| OP3 | GATE | Chopped in sixteenths, on the beat |
| OP4 | RING | A robot's voice, in the chord |
| OP5 | WASH | All echo and hall, breathing with the beat |
| OP6 | RADIO | A small, driven speaker, its reception coming and going |

A tap turns one on, another tap turns it off. Hold the key longer and it lasts as long as you hold it; you can let go of FX. Use several at once if you like. While any is on, the top of the screen is lit and names it, its key glows, and the picture plays along: DIVE sways it, RING splits its colours. SEL + PLAY ends them all. They are not saved.

**The master.** Everything goes through one mastering chain at the end. It listens to the scene and corrects it: fuller lows that a small speaker plays too, calmer upper mids and highs, a soft bass note under scenes that have none, narrow scenes opened up, a gentle compressor, quiet scenes brought nearer to loud ones. Its pages are MASTER (SEL + GLO, twice) and MASTER 2 (three times), one for all scenes:

| Knob | What it does |
| --- | --- |
| LOWS | More or less bass than the chain would choose. 50 is its own choice. |
| HIGHS | The same for the upper mids and the highs. Turn it down if a scene is too sharp for you. |
| GLUE | How much it holds the loud and the quiet together. |
| AMOUNT | The whole chain. 0 is off: turn it to hear the difference. |
| WIDTH (MASTER 2) | How wide the stereo is. 50 opens narrow scenes, 100 is very wide, 0 leaves it alone. The bass stays in the middle. You hear it on headphones or two speakers. |
| REVERB (MASTER 2) | The hall, for everything at once. 50 is each scene's own, 0 none, 100 a cathedral. |
| ECHO (MASTER 2) | The same for the echo, in time with the tempo. |
| WARMTH (MASTER 2) | A soft, tape-like colour on the lows and mids. 0 is none. |

**The black keys, in NOTES and CHORDS,** act while you hold them. Many of them need layers A to C playing. From left to right: RATCHET, HALF-RATE, DOUBLE, REVERSE, FREEZE, MUTATE, MIRROR, GATE, DRIFT, DUB (the echoes pile up into the hall) and VOID (the parts drop out).

---

## 5. Steering the whole piece

![The MACROS page](img/macros.png "MACROS: HOME, pressed again")

**MACROS** (HOME again) moves everything at once. At 50 the scene is as it was made.

| Knob | Up | Down |
| --- | --- | --- |
| DENSITY | more happens | less happens |
| MEMORY | patterns stay, the theme returns | patterns change |
| TENSION | voices strain, the chords put off coming home | the music rests |
| EVOLVE | faster change | slower change |

![The DIRECTOR page](img/director.png "DIRECTOR: HOME, pressed a third time")

**DIRECTOR** (HOME a third time) plays the long arc for you. On AUTO it moves between eight states: STILL, EMERGE, ORBIT, GATHER, RESOLVE, FRACTURE, DISSOLVE and RETURN. Turn STATE to go to one now. HOLD keeps it there. PACE is how soon it moves on, DEPTH how strongly it leads. It never changes your settings, and your hands on the keys always win.

![The HARMONY page](img/harmony.png "HARMONY: GLO")

**HARMONY** (GLO) has the ROOT, the SCALE, the CHORD and the FORM, which is how the chords move:

| Form | The chords |
| --- | --- |
| MANUAL | stay where you put them |
| DEEP, ASCENT, CINEMA | 16-bar journeys |
| WALK | choose their own way, with cadences |
| COSMIC | 16 bars, then the key lifts a major third |
| PEDAL | two chords, hypnotic |
| DARK | the flat second against the tonic |
| SLOW | four bars a chord |
| LAMENT | a bass line stepping down |

---

## 6. The scenes

The first eight are the ensemble alone, with its pulse and its phrases. The rest bring their own bass, lines and rhythms. Every scene has its own cast: other machines on layers A to C (in the first eight they wait, switched off), another sound for your keys, another for the pulse and the phrases.

| | Scene | Key | What you hear |
| --- | --- | --- | --- |
| 1 | DEEP CURRENT | D dorian | A slow choir over a sixteen-bar journey |
| 2 | COUNTERPOINT | A minor | Organ lines that answer each other |
| 3 | CELL GARDEN | E phrygian | Glass in sixth tones, always changing |
| 4 | SLOW ASCENT | F major | A shimmer that climbs for minutes |
| 5 | MODAL WALK | G mixolydian | A reed walking through the modes |
| 6 | PENTA DRIFT | C# pentatonic | Breath and rung noise on five notes |
| 7 | NIGHT ENGINE | C minor | Bowed strings, restless |
| 8 | CONVERGENCE | D dorian | Deep voices parting and meeting |
| 9 | DUB TECHNO | C minor | A low thump, dub chords, a long echo |
| 10 | ACID LINE | A minor | A squelching bass that mutates, over a kick and hats |
| 11 | MINIMAL PULSE | E dorian | Two patterns, 12 steps against 13 |
| 12 | DARK AMBIENT | C# phrygian | A drone and a hall that never ends |
| 13 | IDM GLITCH | F# minor | Rhythms in 7, 11 and 9 steps |
| 14 | BEATING DRONES | D pentatonic | Close tones beating against each other |
| 15 | LO-FI KEYS | F dorian | A swung snare, round bass, soft organ chords |
| 16 | ARP RUSH | A minor | A fast arpeggio, always rising |
| 17 | CINE TENSION | C harmonic minor | A low ticking, a far bell |
| 18 | ALIEN SIGNAL | B lydian | Bleeps in 11 steps, whistlers falling |
| 19 | TINTINNABULI | A minor | A few bells, each with its shadow |
| 20 | BERLIN SCHOOL | E minor | A running sequencer and a slow filter |
| 21 | GAMELAN | D pelog | Struck metal, interlocking |
| 22 | PSYDUB | F phrygian dominant | Offbeat bass, chords into the echo |
| 23 | DRONE METAL | C# phrygian | One driven bass note, held |
| 24 | FELT PIANO | G major | Soft hammers and quiet chords |

---

## 7. The sound

**The ensemble** is up to six voices on the FM-1. Each wanders on its own through quarter tones, sixth tones or the harmonic series, then all of them meet on the next chord.

![The TIMBRE page](img/timbre.png "TIMBRE: EDIT")

**TIMBRE** (EDIT) picks one of sixteen sounds. BRIGHT colours it, SPAN spreads the voices, UNISON thickens each one.

| Timbres | What they are |
| --- | --- |
| CHOIR, GLASS, ORGAN, BOWED, VAPOR, SHIMMER, REED, ABYSS | sung, struck, blown and bowed ensembles |
| GRAIN | a cloud of short grains that scatters as the voices part |
| STRING | plucked and bowed strings |
| TUBE | a blown reed tube |
| TABLE | scanned wavetables, hollow to vowel |
| PARTIALS | up to 16 sines a voice, stretched off the harmonics |
| XENAKIS | a waveform redrawn at random as it plays |
| FOLD | a wave folded over and over |
| FM6 | three operators with feedback |

GRAIN, STRING, TUBE, TABLE, PARTIALS, XENAKIS, FOLD and FM6 also answer to DENSITY, TENSION and SPREAD on ILLUSION 2.

| Page | Values |
| --- | --- |
| ENSEMBLE (HOME) | COHERENCE, DRIFT, WANDER, EXCURSION: how far and how fast the voices stray |
| BREATH (ENV) | SWELL, FADE, GLIDE, GRAIN |
| TONE (LFO) | CUTOFF, RESONANCE, BLOOM (the filter opens as the voices meet), DRIVE |
| VOICES (SEL) | LEVEL, OCTAVE, WIDTH, PAN |
| CYCLE (SEQ, fifth page) | BARS, VOICES, HOLD, TUNING: JUST, QUARTER, SIXTH, HARMONIC |

**The LFOs.** There are two for each layer, each with its own RATE (from 200 seconds a turn on the ensemble), DEPTH, SHAPE and TARGET. One can move the other's rate.

![The PULSE page](img/pulse.png "PULSE: SEQ")

**The pulse** (SEQ) is a short figure made of the notes the voices hold. It gets quicker and harder as the music grows tense. FIGURE sets its shape. LEVEL 0 turns it off.

![The PHRASES page](img/phrases.png "PHRASES: SEQ, three times")

**Phrases** (SEQ, third page): now and then one voice steps out and sings the scene's motif. OFTEN is how often. On LINES (the fourth page), SECOND gives it a second voice, SILENCE leaves notes out, LANES lets pitches and rhythms loop at different lengths, and VARY tells a phrase backward, slower or broken up.

---

## 8. Effects and textures

![The EFFECTS page](img/effects.png "EFFECTS: FX")

Press FX to step through these pages.

| Page | Values |
| --- | --- |
| EFFECTS | DELAY, REVERB, SWING, MUTATION |
| HALL | SIZE (up to about 15 seconds), DAMP, MIX, MOTION |
| ECHO | TIME, FEEDBACK, ECHO SEND, HALL SEND |
| WAVES | the texture, LEVEL, MOTION, TONE |
| ILLUSION | HAAS, TARTINI, DEUTSCH, DOPPLER |
| ILLUSION 2 | WAVES level, DENSITY, TENSION, SPREAD |
| SENDS | how much of the pulse and the keys goes to the echo and the hall |

![The WAVES page over the world ATTRACTOR](img/waves.png "WAVES: FX, four times")

**WAVES** is a texture beside the notes:

| Texture | What it is |
| --- | --- |
| OCEAN | two swells of surf, never in step |
| SOLAR WIND | thin resonances wandering through noise |
| PULSAR | two low pings circling you |
| WHISTLERS | long falling glides, far off |
| AURORA | high tones of the chord, lighting up and going out |
| DEEP FIELD | a slow growl under everything |
| GLASS RAIN | drops on glass, in the scale |
| MAGNETAR | two sliding swarms of metal |

**ILLUSION** plays tricks on the ear. HAAS makes one wide, leaning sound. TARTINI adds the ghost tones two notes make together. DEUTSCH swaps the ears on every beat, best on headphones. DOPPLER flies the voices past you. All four at 100 on a heavy scene is more than the FM-1 can compute, and voices will drop out.

---

## 9. The pictures

![The VISUALS page over the world APOLLONIAN](img/visuals.png "VISUALS: EDIT, twice")

Turn SELECT to choose one of 36 worlds: fractals you dive into, slime mould, sand on a vibrating plate, a tiled hyperbolic plane, strange attractors, impossible figures, flights over alien land, a black hole. Each is computed while you listen and moved by the music.

Eight of them (HALOS, TITAN, AURORA, CANYON, KLEINIAN, BLACK HOLE, LOG FOLD, CURRENTS) take the whole screen when you have touched nothing for six seconds and no screen effect is on. Touch anything and the bars are back.

When the voices drift apart the fractals dive in; when they settle, they rise out. Your last key picks the branch.

VISUALS (EDIT, twice) also has SPEED, REACT (how much the beats flash) and COLOUR.

Six effects go over any world. Hold HOME and press:

| Button | Effect |
| --- | --- |
| FX | MIRROR |
| SEL | PIXELS |
| ENV | POSTER |
| LFO | DUOTONE |
| EDIT | STROBE. It flashes on the beat: leave it off if flashing pictures affect you. |
| GLO | HUE DRIFT |

---

## 10. Sequencing the other layers

Layers A, B and C are pattern layers: bass, chords, lines, rhythm. Hold SEL and turn SELECT to reach one. SEL + a white key (1 to 4) turns a layer on or off.

![The mixer page](img/mixer.png "SEL alone: levels")

| Page | Values |
| --- | --- |
| SEQUENCE (SEQ) | LENGTH, HITS, ROTATE, PROB |
| SOUND (EDIT) | MACHINE, INDEX, RATIO, FEEDBACK. The machines are ACID, DUB, FRACTAL, DRIFT, GLITCH, RESON, POLY, TEXTURE, KICK, BELL, CHIP, FLUTE, VOX, SNARE, ORGAN, HAT. |
| ENVELOPE (ENV) | ATTACK, RELEASE, GATE, DETUNE |
| MIXER (SEL) | LEVEL, PAN, MODE, RANGE |

ALGORITHM chooses how the layer writes: EUCLID, TURING, WALK, ARP, CHORD, DRONE, CELL, MARKOV, COUNTER, CONVERGE or MOTIF, which plays the same melody the voices sing. Give two layers different LENGTHs and they only line up again after many bars.

---

## 11. Saving

SAVE keeps all 24 scenes as you have changed them, the picture, the MASTER page, the keys' layout and ARP. Effects are not saved, neither the sound's nor the screen's. While music plays, it waits until you stop. Changing something never saves by itself; SAVE lights to remind you. In the browser, your work stays in that browser.

---

## 12. MIDI and USB audio

The FM-1 takes MIDI over USB and its MIDI input. Over USB, a computer can also record it as an audio input.

**Clock.** On SETUP (SEL + GLO), SYNC is AUTO: an outside Start and clock take over, from an MPC or a DAW. INTERNAL ignores them.

**Notes.** The channel is on SETUP; it is 16 until you change it. Notes play like the keys.

| Message | What it does |
| --- | --- |
| Program Change 0 to 23 | scenes 1 to 24 |
| CC 20 to 23 | ACTIVITY, EVOLVE, COLOR, SPACE |
| CC 24 | COHERENCE |
| CC 28 to 31 | CUTOFF, RESONANCE, BLOOM, DRIVE |
| CC 85 to 90 | hall SIZE, DAMP, MIX, echo TIME, FEEDBACK, hall MOTION |
| CC 102 to 105 | DENSITY, MEMORY, TENSION, DIRECTOR |
| CC 106 to 108 | the director's STATE, PACE, DEPTH |
| CC 109 to 112 | SECOND, SILENCE, LANES, VARY |
| CC 123 | all notes off |

With COMMANDS on (SETUP), notes on that channel are commands instead: 36 to 47 the root, 58 to 64 the chord, 65 to 72 and 86 to 101 the scenes, 73 to 83 the black keys, 102 to 109 the director's states.

---

## 13. If something goes wrong

| What happens | What to do |
| --- | --- |
| Voices drop out | The scene is asking for more than the FM-1 can compute. It sheds a few voices rather than crackling. Lower UNISON, turn the illusions down, or switch a layer off. |
| A note hangs | SEL + PLAY. |
| It doesn't start | After two failed starts it comes up in SAFE MODE, without sound. Install again over USB from there. |
| Nothing on the screen at all | If you let the installer add m-bootloader, hold REC while switching on for update mode. Otherwise see the hub's [rescue page](https://thefirmwarehub.com/tools/rescue/). |
| The installer can't find it | Use Chrome or Edge, a cable that carries data, and close other programs that use MIDI. |

Found a bug? [Open an issue](https://github.com/sedoy26/morphogen/issues) with the scene, what you pressed, and the version. The browser version's Copy session button gives you exactly that.
