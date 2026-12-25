#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build MORPHOGEN: ./build.sh [--release X.Y.Z | --host | --web | --rfm1]   (tools/build.py: fm1-base's build and its options)
set -e
cd "$(dirname "$0")"
PY=python3
[ -x base/.venv/bin/python ] && PY=base/.venv/bin/python
exec "$PY" tools/build.py app "$@"
