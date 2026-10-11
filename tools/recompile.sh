#!/usr/bin/env bash
# Regenerate recompiled/ from game/SLUS_213.73.
# config/drakengard2.toml (hand-edited) is merged with config/sdk_stubs.toml
# (tools/identify_sdk.py) and config/entry_points.toml + work/functions.csv
# (tools/prepare_function_map.py) into work/recomp.toml.
# Output is synced with checksums so unchanged files keep their mtimes and the
# C++ rebuild stays incremental.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
RECOMP="${PS2_RECOMP:-$ROOT/build-tools/ps2xRecomp/ps2_recomp}"
mkdir -p work
python3 tools/prepare_function_map.py
python3 tools/merge_config.py
rm -rf work/recompiled.new
"$RECOMP" work/recomp.toml > recomp.log 2>&1 || { tail -30 recomp.log; exit 1; }
grep -E "synthesized|Warnings:|completed" recomp.log | tail -4
mkdir -p recompiled
if command -v rsync >/dev/null; then
    # Not -a: its -t gives every file the new run's time, changed or not.
    rsync -rlpD --checksum --delete --out-format='%n' work/recompiled.new/ recompiled/ | wc -l | xargs echo "files changed:"
else
    python3 tools/sync_tree.py work/recompiled.new recompiled   # Windows (Git Bash has no rsync)
fi
echo "$(ls recompiled | wc -l) files in recompiled/"
