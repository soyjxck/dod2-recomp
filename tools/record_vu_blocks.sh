#!/usr/bin/env bash
# Record the blocks of VU0 microcode the game runs that are not compiled yet,
# add them to work/vu_blocks.txt and rebuild with them compiled into the
# runtime. The game transforms every character with VU0 microprograms; left to
# the interpreter they are more than half of the EE thread in a fight.
# Run it again after reaching parts of the game that use other microcode, or
# play normally with PS2_VU_AOT_PROFILE=$PWD/work/vu_blocks.new.txt and run
# this with 0 to just merge and rebuild.
#
# usage: tools/record_vu_blocks.sh [exit-at-emulated-secs] [VAR=val ...]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
EXIT_AT="${1:-154}"; shift || true
NEW=work/vu_blocks.new.txt

# Unpaced and without rasterising: VU0 runs on the EE thread either way. The
# recorder starts its file afresh and lists only what ran uncompiled.
if [ "$EXIT_AT" != 0 ]; then
    rm -f "$NEW"
    LOG=work/vu_record.log FRAMES=work/vu_record_frames PAD="${PAD:-tools/scripts/mission1_play.pad}" \
        tools/run_test.sh "$EXIT_AT" PS2_VU_AOT_PROFILE="$ROOT/$NEW" "$@"
fi

if [ ! -s "$NEW" ]; then
    echo "no uncompiled VU0 blocks were recorded ($NEW is missing or empty); nothing to merge"
    exit 0
fi
BEFORE=0
[ -f work/vu_blocks.txt ] && BEFORE=$(grep -vc '^VU-BLOCKS' work/vu_blocks.txt || true)
{
    echo "VU-BLOCKS 1"
    { [ -f work/vu_blocks.txt ] && cat work/vu_blocks.txt; cat "$NEW"; } |
        { grep -v '^VU-BLOCKS' || true; } | LC_ALL=C sort -u
} > work/vu_blocks.merged.txt
mv work/vu_blocks.merged.txt work/vu_blocks.txt
AFTER=$(grep -vc '^VU-BLOCKS' work/vu_blocks.txt || true)
echo "blocks: $BEFORE -> $AFTER"
[ "$AFTER" = "$BEFORE" ] && { echo "nothing new; not rebuilding"; exit 0; }

cmake -S . -B build -DPS2X_VU_AOT_IMAGES="$ROOT/work/vu_blocks.txt" > /dev/null
# (A build that fails ends the script with its status: the filter may find nothing.)
cmake --build build -j "${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" 2>&1 |
    { grep -E "compile_vu_blocks|error|Linking CXX executable drakengard2" || true; }
