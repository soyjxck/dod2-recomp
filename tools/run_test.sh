#!/usr/bin/env bash
# Unattended test run on the emulated clock: runs the game unpaced (PS2X_TURBO),
# drives the pad from a script, dumps frames as PNGs and exits by itself.
# All times are emulated seconds since boot, so results do not depend on how
# fast the host runs.
#
# usage: tools/run_test.sh <exit-at-secs> [VAR=val ...]
#   PS2X_PAD_SCRIPT="left@3,cross@3.5"   input (see tools/scripts/*.pad)
#   PS2X_FRAME_DUMP_EVERY=5              periodic frames -> work/frames/
#   PS2X_FRAME_DUMP_AT=12,40.5           frames at specific times
#   FAST=0                               rasterise every frame (default: only
#                                        around the frames that get saved)
#   PS2X_SKIP_DRAW_UNTIL=60              no rasterising at all before t
#   PAD=tools/scripts/to_mission1.pad    read PS2X_PAD_SCRIPT from a file
#   WALL_LIMIT=600                       hard kill after this many real seconds
#   BIN=build-prof/drakengard2            run another build of the game
#   MC=work/saves/c1v2_done              start with a copy of that memory card
#                                        (default: an empty one). The card of a
#                                        test run is work/mc_test, never game/mc0.
#   PROFILE_AT=45 [PROFILE_SECS=8]       sample the game from that emulated time
#                                        into work/profile.txt (tools/profile.sh)
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXIT_AT="${1:?usage: tools/run_test.sh <exit-at-emulated-secs> [VAR=val ...]}"; shift
cd "$ROOT"
. "$ROOT/tools/game_env.sh"

FRAMES="${FRAMES:-work/frames}"
LOG="${LOG:-run.log}"
WALL_LIMIT="${WALL_LIMIT:-600}"
rm -rf "$FRAMES"; mkdir -p "$FRAMES"
rm -rf work/mc_test
if [ -n "${MC:-}" ]; then
    cp -R "$MC" work/mc_test || { echo "run_test: cannot copy the memory card $MC" >&2; exit 1; }
else
    mkdir -p work/mc_test
fi
export PS2X_MC_ROOT="$ROOT/work/mc_test"
# Nor do they read the player's settings.ini (SETTINGS=<file> to try one):
# a test is the game as it comes, whatever the player has set.
export PS2X_SETTINGS="${SETTINGS:-/dev/null}"

EXTRA=()
if [ -n "${PAD:-}" ]; then
    # One press per line or comma separated; '#' starts a comment.
    EXTRA+=("PS2X_PAD_SCRIPT=$(sed -e 's/#.*//' "$PAD" | tr '\n' ',' | tr -d ' \t' | sed -e 's/,,*/,/g' -e 's/^,//' -e 's/,$//')")
fi

START=$(date +%s)
env PS2X_TURBO=1 PS2X_PERF_LOG=10 PS2X_DRAW_NEAR_DUMPS="${FAST:-1}" \
    PS2X_FRAME_DUMP_DIR="$FRAMES" PS2X_EXIT_AT="$EXIT_AT" \
    ${EXTRA[@]+"${EXTRA[@]}"} "$@" \
    "${BIN:-build/drakengard2}" game/SLUS_213.73 > "$LOG" 2>&1 &
PID=$!
( sleep "$WALL_LIMIT"; kill -9 "$PID" 2>/dev/null ) > /dev/null 2>&1 &
WATCH=$!
if [ -n "${PROFILE_AT:-}" ]; then
    # Sample the game once the emulated clock gets there (needs a fine PS2X_PERF_LOG).
    ( while kill -0 "$PID" 2>/dev/null; do
          emu=$(grep -E '^\[perf\]' "$LOG" 2>/dev/null | tail -1 | sed -E 's/.*emu=([0-9.]+)s.*/\1/')
          if [ -n "$emu" ] && awk "BEGIN{exit !($emu >= $PROFILE_AT)}"; then
              "$ROOT/tools/profile.sh" "${PROFILE_SECS:-8}" 45 > "${PROFILE_OUT:-work/profile.txt}" 2>&1
              break
          fi
          sleep 1
      done ) > /dev/null 2>&1 &
fi
wait "$PID"; RC=$?
kill "$WATCH" 2>/dev/null
wait "$WATCH" 2>/dev/null
END=$(date +%s)

echo "exit=$RC wall=$((END - START))s emulated-target=${EXIT_AT}s frames=$(ls "$FRAMES" | wc -l | tr -d ' ') log=$LOG"
grep -E "^\[perf\]" "$LOG" | tail -3
# A run that ended before its time is a failed one, however the game left.
if ! grep -E "^\[run\] PS2X_EXIT_AT" "$LOG"; then
    echo "did NOT reach PS2X_EXIT_AT (hung, crashed or hit WALL_LIMIT)"
    [ "$RC" != 0 ] || RC=1
fi
# Callers under set -e get the game's status, not the last grep's.
grep -i -E "missing-target|No exact recompiled|fatal exception|terminate" "$LOG" | head -3 | cut -c1-200 || true
exit "$RC"
