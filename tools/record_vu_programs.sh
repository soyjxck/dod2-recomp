#!/usr/bin/env bash
# Record the VU1 microprograms the game runs, then rebuild with them compiled
# into the runtime (see "Compiled VU1 programs" in PS2Recomp/ps2xRuntime/Readme.md).
# Recordings add up: run it again after reaching new parts of the game, or
# play normally with PS2_VU_PROGRAM_PROFILE=$PWD/work/vu_profile set and run
# this with 0 to just take in what was recorded and rebuild.
#
# usage: tools/record_vu_programs.sh [exit-at-emulated-secs] [VAR=val ...]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
EXIT_AT="${1:-114}"; shift || true

# Unpaced and without rasterising, but with VU1 running so it can be recorded.
if [ "$EXIT_AT" != 0 ]; then
    LOG=work/vu_record.log FRAMES=work/vu_record_frames PAD="${PAD:-tools/scripts/to_mission1.pad}" \
        tools/run_test.sh "$EXIT_AT" PS2X_FF_KEEP_VU1=1 PS2_VU_PROGRAM_PROFILE="$ROOT/work/vu_profile" "$@"
fi
[ -f work/vu_profile/entries.txt ] || { echo "nothing is recorded in work/vu_profile"; exit 1; }

echo "recorded: $(wc -l < work/vu_profile/entries.txt | tr -d ' ') entry points in $(ls work/vu_profile/*.code | wc -l | tr -d ' ') code images"
# The programs found in the executable depend on what is recorded; the build
# takes both (CMakeLists.txt).
python3 PS2Recomp/tools/find_vu_programs.py --game game/SLUS_213.73 \
    --recorded work/vu_profile --output work/vu_profile_found
cmake -S . -B build > /dev/null
# (A build that fails ends the script with its status: the filter may find nothing.)
cmake --build build -j "${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" 2>&1 |
    { grep -E "compile_vu_programs|error|Linking CXX executable drakengard2" || true; }
