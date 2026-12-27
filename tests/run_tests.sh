#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The release's tests on GitHub: the engine's, side by side (the quick ones under ASan and UBSan; GCC's make the others
# take many minutes), and the simulator through its scenarios. tests/run.sh is all of them, every one with sanitizers:
# run it before a release (docs/RELEASING.md). Left out here: what compares with sound recorded on another compiler or
# measures time (sound, fabric, camera, worlds, pipe), and the emulator's.
set -eu
cd "$(dirname "$0")/.."
OUT=tests/out/ci
rm -rf "$OUT"
mkdir -p "$OUT"
PY=python3
[ -x base/.venv/bin/python ] && PY=base/.venv/bin/python
export OUT
cat > "$OUT/one.sh" <<'EOF'
t=$1; at=$(date +%s)
src="tests/${t}_test.c"
[ "$t" = engine ] || [ "$t" = zoom ] && src="app/core.c $src"
san=
case $t in harmony|clicks|ranges|vistune|zoom) san="-fsanitize=address,undefined -fno-sanitize-recover=undefined" ;; esac
cc -O2 -g -w $san -ffp-contract=off $src -o "$OUT/$t" -lm > "$OUT/$t.log" 2>&1 &&
    "$OUT/$t" >> "$OUT/$t.log" 2>&1 && ! grep -q "FAIL\|runtime error" "$OUT/$t.log" && echo "  ok   $t ($(($(date +%s) - at)) s)" && exit 0
echo "  FAIL $t"
grep "FAIL\|error\|ERROR" "$OUT/$t.log" | head -5
touch "$OUT/failed"
EOF
N=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)
echo "== the engine"
printf '%s\n' ${TESTS:-engine clicks deep director genres blocks lfo harmony keep master melody perf ranges relay screen sounds spaces stars vistune zoom} |
    xargs -P "$N" -I{} sh "$OUT/one.sh" {}
[ ! -e "$OUT/failed" ] || exit 1
[ -z "${TESTS:-}" ] || exit 0
echo "== the update screen"
cc -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined \
   -Iapp/boot -Ibase/bsp/loader tests/ldr_screen_test.c -o "$OUT/ldr_screen_test"
"$OUT/ldr_screen_test" "$OUT" || exit 1
echo "== the simulator"
$PY tools/build.py app --host > "$OUT/host-build.log" 2>&1 || { tail -20 "$OUT/host-build.log"; exit 1; }
for t in play sync save governor powercut worlds scenes scenes16 tone arp perf master pages screen knobs visuals whole; do
    app/build/host/morphogen_host tests/host/$t.txt "$OUT" > "$OUT/$t.log" 2>&1 || true
    grep "FAIL\|ERROR" "$OUT/$t.log" && exit 1
    grep -q "^host:" "$OUT/$t.log" || { echo "  FAIL $t did not finish"; exit 1; }
    echo "  ok   $t"
done
for v in v2 v3 v4 v4b v5 v6 v7; do
    mkdir -p tests/out/host
    gunzip -c "tests/host/$v.img.gz" > "tests/out/host/$v.img"
    app/build/host/morphogen_host "tests/host/${v}load.txt" tests/out/host > "$OUT/$v.log" 2>&1 || true
    grep "FAIL\|ERROR" "$OUT/$v.log" && exit 1
    echo "  ok   a session from version ${v#v}"
done
echo "ALL PASS"
