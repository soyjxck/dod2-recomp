#!/usr/bin/env python3
"""Per-thread self time from a `sample` report (tools/profile.sh keeps one).

usage: tools/profile_threads.py <report> [top-n]

For every thread that did real work: how much of the sampling window it was
busy, and the symbols its time went to. Tells which thread is the bottleneck,
which the whole-process table of tools/profile.sh cannot.
"""
import re
import sys
from collections import Counter

IDLE = re.compile(r"__workq_kernreturn|mach_msg2_trap|semaphore_wait|__semwait_signal|start_wqthread|"
                  r"__psynch_cvwait|kevent|__ulock_wait|__select|__sigsuspend|_pthread_cond_wait")
LINE = re.compile(r"^([ +!:|]*)(\d+) (.*)$")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    top = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    threads = []  # (name, total, Counter of self samples)
    stack = []    # (depth, count, name, children total)
    current = None

    def close(depth):
        while stack and stack[-1][0] >= depth:
            _, count, name, below = stack.pop()
            if count > below:
                current[2][name] += count - below

    in_graph = False
    for raw in open(sys.argv[1], errors="ignore"):
        line = raw.rstrip("\n")
        if line.startswith("Call graph:"):
            in_graph = True
            continue
        if not in_graph:
            continue
        if line.startswith("Total number in stack") or line.startswith("Sort by top of stack"):
            break
        m = LINE.match(line)
        if not m:
            continue
        depth, count, rest = len(m.group(1)), int(m.group(2)), m.group(3)
        if rest.startswith("Thread_"):
            if current:
                close(0)
            current = [rest.split("  ")[0], count, Counter()]
            threads.append(current)
            stack.clear()
            continue
        if current is None:
            continue
        close(depth)
        name = re.sub(r"\s+\(in [^)]*\).*$", "", rest)
        if stack:
            parent = stack[-1]
            stack[-1] = (parent[0], parent[1], parent[2], parent[3] + count)
        stack.append((depth, count, name, 0))
    if current:
        close(0)

    for name, total, self_time in threads:
        busy = sum(n for symbol, n in self_time.items() if not IDLE.search(symbol))
        if total == 0 or busy < total * 0.02:
            continue
        print(f"{name}: busy {100 * busy / total:.0f}%")
        shown = 0
        for symbol, n in self_time.most_common():
            if IDLE.search(symbol):
                continue
            print(f"   {100 * n / total:5.1f}%  {symbol[:110]}")
            shown += 1
            if shown >= top:
                break


if __name__ == "__main__":
    main()
