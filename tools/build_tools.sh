#!/usr/bin/env bash
# Build the PS2Recomp host tools (ps2_recomp, ps2_analyzer) out-of-tree in build-tools/.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cmake -S "$ROOT/PS2Recomp" -B "$ROOT/build-tools" -G Ninja -DCMAKE_BUILD_TYPE=Release -Wno-dev \
    -DPS2X_BUILD_RUNTIME=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_STUDIO=OFF
cmake --build "$ROOT/build-tools" --target ps2_recomp ps2_analyzer
