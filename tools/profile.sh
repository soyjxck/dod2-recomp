#!/usr/bin/env bash
# Sample the running game and print where the time goes (self time per
# symbol). For macOS (sample); on Windows use tools/sample_threads.py.
# usage: tools/profile.sh [seconds] [top-n] [process name]      (the game must be running)
set -uo pipefail
SECS="${1:-10}"
TOP="${2:-30}"
NAME="${3:-drakengard2}"
PID="$(pgrep -x "$NAME" | head -1)"
[ -n "$PID" ] || { echo "$NAME is not running" >&2; exit 1; }
OUT="$(mktemp -t dod2profile)"
sample "$PID" "$SECS" -file "$OUT" > /dev/null 2>&1
# `sample` ends with a self-time table: "Sort by top of stack, same collapsed".
awk -v top="$TOP" '
    /Sort by top of stack/ { on = 1; next }
    on && /^Binary Images/ { on = 0 }
    on && NF >= 2 {
        count = $NF; $NF = ""; sub(/ +\(in [^)]*\) *$/, "", $0)
        # Threads parked in the kernel are not work.
        if ($0 ~ /__workq_kernreturn|mach_msg2_trap|semaphore_wait|__semwait_signal|start_wqthread|__psynch_cvwait|kevent|__ulock_wait|__select|__sigsuspend/) next
        total += count; name[++n] = $0; hits[n] = count
    }
    END {
        for (i = 1; i <= n && i <= top; i++)
            printf "%5.1f%%  %s\n", 100 * hits[i] / total, name[i]
    }' "$OUT"
echo "(full report: $OUT)"
