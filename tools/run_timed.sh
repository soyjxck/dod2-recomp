#!/usr/bin/env bash
# Run the recompiled game for N seconds, then hard-kill it.
# usage: tools/run_timed.sh <secs> <logfile> [VAR=val ...]
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SECS="${1:?secs}"; LOG="${2:?logfile}"; shift 2
cd "$ROOT"
env "$@" build/drakengard2 game/SLUS_213.73 > "$LOG" 2>&1 &
PID=$!
( sleep "$SECS"; kill -9 "$PID" 2>/dev/null ) &
WATCH=$!
wait "$PID"; RC=$?
kill "$WATCH" 2>/dev/null
echo "exit=$RC log=$LOG lines=$(wc -l < "$LOG")"
