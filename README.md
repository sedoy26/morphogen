# MORPHOGEN for the M-VAVE FM-1

**A synth that writes its own music, and lets you steer.**

![Eight of MORPHOGEN's visual worlds, moving with the music](docs/worlds.webp)

### [▶ Play it in your browser](https://sedoy26.github.io/morphogen/) · [Install it on an FM-1](https://sedoy26.github.io/morphogen/install/) · [Manual](https://sedoy26.github.io/morphogen/manual/) · [Cheat sheet](https://sedoy26.github.io/morphogen/cheatsheet.html)

Press PLAY and it starts composing. Six voices drift apart through quarter tones and the harmonic series, then meet on the next chord. Bass, lines and rhythms grow around them and never settle into a loop. Hold a key and it all follows you.

The browser version is the FM-1's own code, with sound, and it walks you through your first five minutes on the instrument itself.

## What's in it

| | |
| --- | --- |
| **24 scenes** | from DUB TECHNO and BERLIN SCHOOL to GAMELAN and TINTINNABULI, each with its own key, tuning, chords, rhythm and cast of instruments |
| **16 timbres** | choirs, glass and bowed strings, granular clouds, plucked strings, a blown tube, wavetables, 16-partial additive, Xenakis's stochastic synthesis |
| **Four instruments under the keys** | a piano keyboard that plays the layer you select: three machines out of sixteen, and a sound of the keys' own, others in every scene |
| **Six effects to play** | DIVE, CRUSH, GATE, RING, WASH and RADIO, over everything, on SEL + OP1 to OP6 |
| **A mastering chain** | that listens to each scene: bass where it was missing, highs that sit in the mix, scenes of even loudness |
| **8 textures** | surf, solar wind, a pulsar, whistlers, aurora, a deep drone, glass rain, a magnetar |
| **36 visual worlds** | flights over alien land, a black hole, endless fractal dives, slime mould, sand on a plate, hyperbolic tilings, impossible figures, all computed live and moved by the music |
| **A director** | that plays the long arc, from stillness to fracture and back |
| **Real tunings** | just intonation, quarter tones, sixth tones, the harmonic series, pelog |
| **A long hall** | an eight-line reverb up to about 15 seconds, a tempo echo, and four illusions for the ear |
| **MIDI** | follows a clock from an MPC or a DAW, scenes by Program Change, CCs for the big controls |

## Your first five minutes

1. Press **PLAY**.
2. Hold a **key**: they are a piano's. The voices gather round it.
3. Turn **PRESETS**. The next scene comes in at the bar.
4. Turn **KNOB 1**: how together the voices are.
5. Press **FX** four times and turn KNOB 1 for a texture.
6. Turn **SELECT** for another world.
7. Hold **SEL** and tap **OP1**, the first black key: everything under water. Again to end it.

| ![DEEP CURRENT](app/docs/img/home.png) | ![Timbres](app/docs/img/timbre.png) | ![Waves](app/docs/img/waves.png) | ![The director](app/docs/img/director.png) |
| :---: | :---: | :---: | :---: |
| The first page | TIMBRE (EDIT) | WAVES (FX, four times) | DIRECTOR (HOME, three times) |

## Install

Connect the FM-1 by USB, open the [installer](https://sedoy26.github.io/morphogen/install/) in Chrome or Edge, and press Install. It takes about a minute. Or, from a terminal, with a package from [Releases](https://github.com/sedoy26/morphogen/releases):

```
python3 base/tools/fm1_install.py morphogen-0.6.0.fwsc
```

The installer can put M-VAVE's own firmware back at any time, and any other FM-1 firmware installs over this one. MORPHOGEN can't read other firmwares' projects or samples, so save yours first. Both flash chips the FM-1 ships with are supported. You install at your own risk.

This is a 0.x version: how it saves may still change between releases. So far, every newer version has loaded what older ones saved.

## Build it

```
git clone --recursive https://github.com/sedoy26/morphogen
cd morphogen
base/tools/setup_toolchain.sh        # once: JieLi's toolchain and SDK (Docker on macOS)
./build.sh                           # app/build/morphogen.fwsc
./build.sh --host                    # the simulator, on your computer
./build.sh --web                     # the browser version (Emscripten)
tests/run.sh                         # every test: engine, simulator, browser
```

| Where | What |
| --- | --- |
| `app/core.c`, `app/*.inc` | the engine: harmony, sequencer, ensemble, effects, pictures |
| `app/app.c` | the FM-1's controls, screen, saving, and the governor that keeps the sound whole under load |
| `app/docs/MANUAL.md`, `app/site/` | the manual, the front page, the guided tour |
| `tools/` | the site and its pictures, all rendered from the firmware |
| `tests/` | the tests |
| [docs/ENGINE.md](docs/ENGINE.md) | how it works, in detail |
| `original/` | MORPHOGEN 0.5.1, where this started |

See [CONTRIBUTING.md](CONTRIBUTING.md) to report a problem or send a change, and [CHANGELOG.md](CHANGELOG.md) for what's new.

## Credits and licence

MPL-2.0 ([LICENSE](LICENSE)). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita ([Hügelton Instruments](https://hugelton.com)); everyone whose work they carry is in [CREDITS.md](CREDITS.md). All of the sound is synthesised: there are no samples.

M-VAVE and FM-1 are trademarks of their owners. MORPHOGEN is not affiliated with M-VAVE.
