#!/usr/bin/env bash
# Candidate integration only. Builds but NEVER flashes. See README.
set -euo pipefail
cd "$(dirname "$0")"
base="${FM1_BASE:-$PWD/base}"
if [[ ! -f "$base/tools/build.py" ]]; then
  echo 'Missing fm1-base. Obtain it with: git clone --recursive https://github.com/charlesvestal/fm1-base base' >&2
  exit 1
fi
python="${PYTHON:-python3}"
exec "$python" "$base/tools/build.py" "$PWD/app" "$@"
