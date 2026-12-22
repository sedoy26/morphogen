#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cc=${CC:-cc}; t=$(mktemp); trap 'rm -f "$t"' EXIT
"$cc" -O2 app/core.c tests/core_test.c -o "$t" -lm
"$t"
"$cc" -O2 app/core.c tests/convergence_test.c -o "$t" -lm
"$t"
./build-browser.sh
node tests/wasm_test.cjs
# Optional browser test: Python playwright + /usr/bin/chromium, or adapt path.
if [[ "${BROWSER_TEST:-0}" == 1 ]]; then python3 tests/browser_test.py; fi
