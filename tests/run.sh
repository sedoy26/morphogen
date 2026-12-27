#!/bin/sh
# MORPHOGEN's tests, all of them: the engine (sanitizers, every scene's progression, torture, fuzz), the FM-1 build
# and its checks (stack, RAM, flash, no doubles, no 64-bit multiply beside a load, register access), the host simulator
# (plain and with sanitizers) through every scenario in tests/host, damaged and forged flash, the browser emulator.
#   tests/run.sh [FUZZ_ROUNDS]
set -eu
cd "$(dirname "$0")/.."
PY=base/.venv/bin/python
NODE=base/.toolchain/node/bin/node
OUT=tests/out
HO=$OUT/host
mkdir -p "$HO"
fail() { echo "FAIL: $*"; exit 1; }

echo "== engine (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off \
   app/core.c tests/engine_test.c -o "$OUT/engine_test" -lm
"$OUT/engine_test" "${1:-3000}" | tee "$OUT/engine.log" | grep -E "^scene [0-9]|^torture|^fuzz|PASS|FAIL"
grep -q "ALL PASS" "$OUT/engine.log" || fail engine

echo "== the notes steer the zoom (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined app/core.c tests/zoom_test.c \
   -o "$OUT/zoom_test" -lm
"$OUT/zoom_test" | tee "$OUT/zoom.log" | tail -1
grep -q "zoom: all ok" "$OUT/zoom.log" || { cat "$OUT/zoom.log"; fail zoom; }
echo "== the journey fractals never stop at a depth (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/relay_test.c -o "$OUT/relay_test" -lm
"$OUT/relay_test" | tee "$OUT/relay.log" | tail -1
grep -q "relay: all ok" "$OUT/relay.log" || { cat "$OUT/relay.log"; fail relay; }
echo "== the screen effects (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/screen_test.c -o "$OUT/screen_test" -lm
"$OUT/screen_test" | tee "$OUT/screen.log" | tail -1
grep -q "screen: all ok" "$OUT/screen.log" || { cat "$OUT/screen.log"; fail screen; }
echo "== the forms (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/harmony_test.c -o "$OUT/harmony_test" -lm
"$OUT/harmony_test" | tee "$OUT/harmony.log" | tail -1
grep -q "harmony: all ok" "$OUT/harmony.log" || { cat "$OUT/harmony.log"; fail harmony; }
echo "== the motif melodies (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/melody_test.c -o "$OUT/melody_test" -lm
"$OUT/melody_test" | tee "$OUT/melody.log" | tail -1
grep -q "melody: all ok" "$OUT/melody.log" || { cat "$OUT/melody.log"; fail melody; }
echo "== the stars (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/stars_test.c -o "$OUT/stars_test" -lm
"$OUT/stars_test" | tee "$OUT/stars.log" | tail -1
grep -q "stars: all ok" "$OUT/stars.log" || { cat "$OUT/stars.log"; fail stars; }
echo "== the picture's squares, and rows drawn at some pixels only (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/blocks_test.c -o "$OUT/blocks_test" -lm
"$OUT/blocks_test" | tee "$OUT/blocks.log" | tail -1
grep -q "blocks: all ok" "$OUT/blocks.log" || { cat "$OUT/blocks.log"; fail blocks; }
echo "== the VISUALS page's picture settings (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/vistune_test.c -o "$OUT/vistune_test" -lm
"$OUT/vistune_test" | tee "$OUT/vistune.log" | tail -1
grep -q "vistune: all ok" "$OUT/vistune.log" || { cat "$OUT/vistune.log"; fail vistune; }
echo "== the envelope and LFO ranges (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/ranges_test.c -o "$OUT/ranges_test" -lm
"$OUT/ranges_test" | tee "$OUT/ranges.log" | tail -1
grep -q "ranges: all ok" "$OUT/ranges.log" || { cat "$OUT/ranges.log"; fail ranges; }
echo "== the LFOs, the keys' times (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/lfo_test.c -o "$OUT/lfo_test" -lm
"$OUT/lfo_test" | tee "$OUT/lfo.log" | tail -1
grep -q "lfo: all ok" "$OUT/lfo.log" || { cat "$OUT/lfo.log"; fail lfo; }
echo "== nothing done makes the sound jump (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/clicks_test.c -o "$OUT/clicks_test" -lm
"$OUT/clicks_test" | tee "$OUT/clicks.log" | tail -1
grep -q "clicks: all ok" "$OUT/clicks.log" || { cat "$OUT/clicks.log"; fail clicks; }
echo "== the big controls, the director, the lines (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/director_test.c -o "$OUT/director_test" -lm
"$OUT/director_test" | tee "$OUT/director.log" | tail -1
grep -q "director: all ok" "$OUT/director.log" || { cat "$OUT/director.log"; fail director; }
echo "== the twenty-four scenes (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/genres_test.c -o "$OUT/genres_test" -lm
"$OUT/genres_test" | tee "$OUT/genres.log" | tail -1
grep -q "genres: all ok" "$OUT/genres.log" || { cat "$OUT/genres.log"; fail genres; }
echo "== the deep zooms (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/deep_test.c -o "$OUT/deep_test" -lm
"$OUT/deep_test" | tee "$OUT/deep.log" | tail -1
grep -q "deep: all ok" "$OUT/deep.log" || { cat "$OUT/deep.log"; fail deep; }

echo "== the procedural worlds (ASan, UBSan; then their cost, -O2)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/worlds_test.c -o "$OUT/worlds_test" -lm
"$OUT/worlds_test" | tee "$OUT/worlds.log" | tail -1
grep -q "worlds: all ok" "$OUT/worlds.log" || { cat "$OUT/worlds.log"; fail worlds; }
cc -O2 -ffp-contract=off tests/worlds_test.c -o "$OUT/worlds_cost" -lm
"$OUT/worlds_cost" cost | tee "$OUT/worlds-cost.log" | tail -1
grep -q "worlds: all ok" "$OUT/worlds-cost.log" || { cat "$OUT/worlds-cost.log"; fail "worlds cost"; }
echo "== the whole-screen worlds (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/spaces_test.c -o "$OUT/spaces_test" -lm
"$OUT/spaces_test" | tee "$OUT/spaces.log" | tail -1
grep -q "spaces: all ok" "$OUT/spaces.log" || { cat "$OUT/spaces.log"; fail spaces; }
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/keep_test.c -o "$OUT/keep_test" -lm
"$OUT/keep_test" | tee "$OUT/keep.log" | tail -1
grep -q "keep: all ok" "$OUT/keep.log" || { cat "$OUT/keep.log"; fail keep; }
echo "== the fractal cameras: smooth, and on the detail (-O2)"
cc -O2 -ffp-contract=off tests/camera_test.c -o "$OUT/camera_test" -lm
"$OUT/camera_test" | tee "$OUT/camera.log" | tail -1
grep -q "camera: all ok" "$OUT/camera.log" || { cat "$OUT/camera.log"; fail camera; }
echo "== who plays what: the keys, the lead, the machines, the casts (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/sounds_test.c -o "$OUT/sounds_test" -lm
"$OUT/sounds_test" | tee "$OUT/sounds.log" | tail -1
grep -q "sounds: all ok" "$OUT/sounds.log" || { cat "$OUT/sounds.log"; fail sounds; }
echo "== the six effects over the mix (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/perf_test.c -o "$OUT/perf_test" -lm
{ "$OUT/perf_test"; "$OUT/perf_test" master; } | tee "$OUT/perf.log" | tail -1
[ "$(grep -c "perf: all ok" "$OUT/perf.log")" = 2 ] || { cat "$OUT/perf.log"; fail perf; }
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/master_test.c -o "$OUT/master_test" -lm
"$OUT/master_test" | tee "$OUT/master.log" | tail -1
grep -q "master: all ok" "$OUT/master.log" || { cat "$OUT/master.log"; fail master; }
echo "== the ensemble's sound (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/sound_test.c \
   -o "$OUT/sound_test" -lm
"$OUT/sound_test" | tee "$OUT/sound.log" | tail -1
grep -q "sound: all ok" "$OUT/sound.log" || { cat "$OUT/sound.log"; fail sound; }
cc -O2 -ffp-contract=off tests/sound_test.c -o "$OUT/sound_cost" -lm
"$OUT/sound_cost" cost | tee "$OUT/sound-cost.log" | tail -1
grep -q "cost: all ok" "$OUT/sound-cost.log" || { cat "$OUT/sound-cost.log"; fail "sound cost"; }
echo "== the sound fabric: keys (ASan, UBSan)"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/fabric_test.c \
   -o "$OUT/fabric_test" -lm
"$OUT/fabric_test" | tee "$OUT/fabric.log" | tail -1
grep -q "fabric: all ok" "$OUT/fabric.log" || { cat "$OUT/fabric.log"; fail fabric; }
cc -O2 -ffp-contract=off tests/fabric_test.c -o "$OUT/fabric_cost" -lm
"$OUT/fabric_cost" cost | tee "$OUT/fabric-cost.log" | tail -1
grep -q "fabric: all ok" "$OUT/fabric-cost.log" || { cat "$OUT/fabric-cost.log"; fail "fabric cost"; }
echo "== the pipeline: the ensemble on the second core, the same sound a block later (ASan, UBSan)"
# the pipeline (the device's second core): the same sound a block later
cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -ffp-contract=off tests/pipe_test.c \
   -o "$OUT/pipe_test" -lm
"$OUT/pipe_test" | tee "$OUT/pipe.log" | tail -1
grep -q "pipe: all ok" "$OUT/pipe.log" || { cat "$OUT/pipe.log"; fail pipe; }

echo "== the emulator page's help"
$PY tests/help_check.py > "$OUT/help.log" 2>&1 || { cat "$OUT/help.log"; fail "emulator help"; }
tail -1 "$OUT/help.log"

echo "== the update screen (ASan, UBSan)"
cc -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined \
   -Iapp/boot -Ibase/bsp/loader tests/ldr_screen_test.c -o "$OUT/ldr_screen_test"
"$OUT/ldr_screen_test" "$OUT" || fail "update screen"

echo "== FM-1 build and its checks"
$PY tools/build.py app > "$OUT/build.log" 2>&1 || { tail -30 "$OUT/build.log"; fail "device build"; }
grep -E "^  ok|FAIL|^package|^build " "$OUT/build.log"
grep -q "FAIL" "$OUT/build.log" && fail "build checks"

scenarios() {   # $1: the simulator
    for t in play sync save governor powercut worlds scenes scenes16 tone arp perf master pages screen knobs visuals whole corrupt-a; do
        "$1" tests/host/$t.txt "$HO" > "$HO/$t.log" 2>&1 || true
        grep -q "FAIL\|ERROR\|runtime error" "$HO/$t.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/$t.log" | head; fail "$t"; }
        echo "  ok   $t  $(grep '^host:' "$HO/$t.log" | cut -d, -f1)"
    done
    $PY - "$HO/saved.img" "$HO/damaged.img" <<'PYEOF'
import sys
d = bytearray(open(sys.argv[1], "rb").read())
for base in (0xFC000, 0xFD000, 0xDA000, 0xDB000, 0xD8000, 0xD9000):  # the session's sectors, the later scenes': bit errors all through
    for i in range(0x40, 0x400, 7):
        d[base + i] ^= 0x5A
open(sys.argv[2], "wb").write(d)
PYEOF
    gunzip -c tests/host/v2.img.gz > "$HO/v2.img"
    "$1" tests/host/v2load.txt "$HO" > "$HO/v2load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v2load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v2load.log" | head; fail "version-2 session"; }
    echo "  ok   a version-2 session loads"
    gunzip -c tests/host/v3.img.gz > "$HO/v3.img"
    "$1" tests/host/v3load.txt "$HO" > "$HO/v3load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v3load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v3load.log" | head; fail "version-3 session"; }
    echo "  ok   a version-3 session loads"
    gunzip -c tests/host/v4.img.gz > "$HO/v4.img"
    "$1" tests/host/v4load.txt "$HO" > "$HO/v4load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v4load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v4load.log" | head; fail "version-4 session"; }
    echo "  ok   a version-4 session (eight scenes) loads"
    gunzip -c tests/host/v4b.img.gz > "$HO/v4b.img"
    "$1" tests/host/v4bload.txt "$HO" > "$HO/v4bload.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v4bload.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v4bload.log" | head; fail "version-4 session, sixteen scenes"; }
    echo "  ok   a version-4 session (sixteen scenes) loads"
    gunzip -c tests/host/v5.img.gz > "$HO/v5.img"
    "$1" tests/host/v5load.txt "$HO" > "$HO/v5load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v5load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v5load.log" | head; fail "version-5 session"; }
    gunzip -c tests/host/v6.img.gz > "$HO/v6.img"
    "$1" tests/host/v6load.txt "$HO" > "$HO/v6load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v6load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v6load.log" | head; fail "version-6 session"; }
    gunzip -c tests/host/v7.img.gz > "$HO/v7.img"
    "$1" tests/host/v7load.txt "$HO" > "$HO/v7load.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/v7load.log" && { grep "FAIL\|ERROR\|runtime error" "$HO/v7load.log" | head; fail "version-7 session"; }
    echo "  ok   a version-5 session loads"
    "$1" tests/host/corrupt-b.txt "$HO" > "$HO/corrupt-b.log" 2>&1 || true
    grep -q "FAIL\|ERROR\|runtime error" "$HO/corrupt-b.log" && fail "damaged flash"
    echo "  ok   damaged flash: refused, factory scenes, saves again"
    for k in short garbage hostile hostile2 hostile4 hostile5 hostile6; do
        $PY tests/forge_store.py "$HO/saved.img" "$HO/forged.img" $k
        "$1" tests/host/forged.txt "$HO" > "$HO/forged-$k.log" 2>&1 || true
        grep -q "FAIL\|ERROR\|runtime error" "$HO/forged-$k.log" && fail "forged session: $k"
        echo "  ok   forged session ($k): starts, plays"
    done
}

echo "== host simulator"
$PY tools/build.py app --host > "$OUT/host-build.log" 2>&1 || fail "host build"
scenarios app/build/host/morphogen_host

echo "== host simulator, ASan and UBSan"
CC="$PWD/tests/cc-san.sh" $PY tools/build.py app --host > "$OUT/host-san-build.log" 2>&1 || fail "host build (sanitizers)"
mv app/build/host/morphogen_host app/build/host/morphogen_host_san
scenarios app/build/host/morphogen_host_san
$PY tools/build.py app --host > /dev/null 2>&1

echo "== browser emulator"
if [ -f "$HOME/emsdk/emsdk_env.sh" ]; then
    export EMSDK_PYTHON="${EMSDK_PYTHON:-$(command -v python3.11 || command -v python3)}"
    . "$HOME/emsdk/emsdk_env.sh" > /dev/null 2>&1
fi
if command -v emcc > /dev/null; then
    $PY tools/build.py app --web > "$OUT/web-build.log" 2>&1 || fail "web build"
    $PY tests/help_check.py app/build/emu/index.html > "$OUT/help-built.log" 2>&1 || { cat "$OUT/help-built.log"; fail "emulator help (built)"; }
    $NODE tests/emu_test.mjs | tee "$OUT/emu.log" | tail -3
    grep -q "FAIL" "$OUT/emu.log" && fail emulator
    $NODE tests/emu_sound_test.mjs > "$OUT/emu-sound.log" 2>&1; tail -1 "$OUT/emu-sound.log"
    grep -q "FAIL" "$OUT/emu-sound.log" && { grep FAIL "$OUT/emu-sound.log"; fail "emulator: timbres and illusions"; }
    $NODE tests/emu_vis_test.mjs > "$OUT/emu-vis.log" 2>&1; tail -1 "$OUT/emu-vis.log"
    if grep -q "FAIL" "$OUT/emu-vis.log"; then grep FAIL "$OUT/emu-vis.log"; fail "emulator: the picture holds up the sound"; fi
else
    echo "  (skipped: no emcc; ~/emsdk/emsdk_env.sh)"
fi
echo
echo "ALL PASS: $(grep '^package' "$OUT/build.log")"
