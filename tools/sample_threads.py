#!/usr/bin/env python3
"""Sampling profiler for the running game on Windows (no Performance Toolkit
needed): every few milliseconds, suspend each thread of the process, read its
instruction pointer and resume it; at the end resolve the addresses with
dbghelp against the PDB next to the executable and print the hottest symbols
per thread. With --stacks N the thread named by --stack-thread is also
walked N frames up each time (dbghelp's StackWalk64), and the report adds
what each symbol costs with everything it calls, and the commonest chains of
callers: who it is that takes a lock or the heap so often.

usage: tools/sample_threads.py [--secs 10] [--interval 0.002] [--pdb-dir build-prof] [--top 25]
                               [--stacks 0] [--stack-thread GameThread] [--pid N] [drakengard2.exe]
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import sys
import time
from collections import Counter, defaultdict

k32 = ctypes.windll.kernel32
dbghelp = ctypes.windll.dbghelp

TH32CS_SNAPTHREAD = 0x4
THREAD_ALL_ACCESS = 0x1FFFFF
PROCESS_ALL_ACCESS = 0x1FFFFF
CONTEXT_CONTROL = 0x00100001
CONTEXT_INTEGER = 0x00100002
IMAGE_FILE_MACHINE_AMD64 = 0x8664
ADDR_MODE_FLAT = 3


class THREADENTRY32(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ThreadID", wt.DWORD),
                ("th32OwnerProcessID", wt.DWORD), ("tpBasePri", wt.LONG), ("tpDeltaPri", wt.LONG),
                ("dwFlags", wt.DWORD)]


class M128A(ctypes.Structure):
    _fields_ = [("Low", ctypes.c_ulonglong), ("High", ctypes.c_longlong)]


class CONTEXT64(ctypes.Structure):
    _align_ = 16
    _fields_ = [("P1Home", ctypes.c_ulonglong), ("P2Home", ctypes.c_ulonglong), ("P3Home", ctypes.c_ulonglong),
                ("P4Home", ctypes.c_ulonglong), ("P5Home", ctypes.c_ulonglong), ("P6Home", ctypes.c_ulonglong),
                ("ContextFlags", wt.DWORD), ("MxCsr", wt.DWORD),
                ("SegCs", wt.WORD), ("SegDs", wt.WORD), ("SegEs", wt.WORD), ("SegFs", wt.WORD),
                ("SegGs", wt.WORD), ("SegSs", wt.WORD), ("EFlags", wt.DWORD),
                ("Dr0", ctypes.c_ulonglong), ("Dr1", ctypes.c_ulonglong), ("Dr2", ctypes.c_ulonglong),
                ("Dr3", ctypes.c_ulonglong), ("Dr6", ctypes.c_ulonglong), ("Dr7", ctypes.c_ulonglong),
                ("Rax", ctypes.c_ulonglong), ("Rcx", ctypes.c_ulonglong), ("Rdx", ctypes.c_ulonglong),
                ("Rbx", ctypes.c_ulonglong), ("Rsp", ctypes.c_ulonglong), ("Rbp", ctypes.c_ulonglong),
                ("Rsi", ctypes.c_ulonglong), ("Rdi", ctypes.c_ulonglong), ("R8", ctypes.c_ulonglong),
                ("R9", ctypes.c_ulonglong), ("R10", ctypes.c_ulonglong), ("R11", ctypes.c_ulonglong),
                ("R12", ctypes.c_ulonglong), ("R13", ctypes.c_ulonglong), ("R14", ctypes.c_ulonglong),
                ("R15", ctypes.c_ulonglong), ("Rip", ctypes.c_ulonglong),
                ("FltSave", ctypes.c_ubyte * 512), ("VectorRegister", M128A * 26),
                ("VectorControl", ctypes.c_ulonglong), ("DebugControl", ctypes.c_ulonglong),
                ("LastBranchToRip", ctypes.c_ulonglong), ("LastBranchFromRip", ctypes.c_ulonglong),
                ("LastExceptionToRip", ctypes.c_ulonglong), ("LastExceptionFromRip", ctypes.c_ulonglong)]


class SYMBOL_INFO(ctypes.Structure):
    _fields_ = [("SizeOfStruct", wt.ULONG), ("TypeIndex", wt.ULONG), ("Reserved", ctypes.c_ulonglong * 2),
                ("Index", wt.ULONG), ("Size", wt.ULONG), ("ModBase", ctypes.c_ulonglong), ("Flags", wt.ULONG),
                ("Value", ctypes.c_ulonglong), ("Address", ctypes.c_ulonglong), ("Register", wt.ULONG),
                ("Scope", wt.ULONG), ("Tag", wt.ULONG), ("NameLen", wt.ULONG), ("MaxNameLen", wt.ULONG),
                ("Name", ctypes.c_char * 1024)]


class ADDRESS64(ctypes.Structure):
    _fields_ = [("Offset", ctypes.c_ulonglong), ("Segment", wt.WORD), ("Mode", ctypes.c_int)]


class STACKFRAME64(ctypes.Structure):
    # (KdHelp is a kernel debugger's and is left as room enough for it.)
    _fields_ = [("AddrPC", ADDRESS64), ("AddrReturn", ADDRESS64), ("AddrFrame", ADDRESS64),
                ("AddrStack", ADDRESS64), ("AddrBStore", ADDRESS64), ("FuncTableEntry", ctypes.c_void_p),
                ("Params", ctypes.c_ulonglong * 4), ("Far", wt.BOOL), ("Virtual", wt.BOOL),
                ("Reserved", ctypes.c_ulonglong * 3), ("KdHelp", ctypes.c_ubyte * 512)]


def find_process(name):
    """The process of that name; of several, the one using the most memory (a
    game started from its launcher has the launcher's process waiting beside it)."""
    import subprocess
    out = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {name}", "/FO", "CSV", "/NH"],
                         capture_output=True, text=True).stdout
    found = []
    for line in out.splitlines():
        parts = [p.strip('"') for p in line.split('","')]
        if len(parts) > 4 and parts[0].lower() == name.lower():
            found.append((int("".join(c for c in parts[4] if c.isdigit()) or 0), int(parts[1])))
    return max(found)[1] if found else None


def thread_ids(pid):
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    entry = THREADENTRY32()
    entry.dwSize = ctypes.sizeof(entry)
    ids = []
    ok = k32.Thread32First(snap, ctypes.byref(entry))
    while ok:
        if entry.th32OwnerProcessID == pid:
            ids.append(entry.th32ThreadID)
        ok = k32.Thread32Next(snap, ctypes.byref(entry))
    k32.CloseHandle(snap)
    return ids


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--secs", type=float, default=10.0)
    ap.add_argument("--interval", type=float, default=0.002)
    ap.add_argument("--pdb-dir", default="build-prof")
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--stacks", type=int, default=0, help="frames to walk up on the --stack-thread")
    ap.add_argument("--stack-thread", default="GameThread")
    ap.add_argument("--pid", type=int, default=0, help="the process, where more than one of the name is running")
    ap.add_argument("exe", nargs="?", default="drakengard2.exe")
    args = ap.parse_args()

    pid = args.pid or find_process(args.exe)
    if not pid:
        sys.exit(f"{args.exe} is not running")
    k32.OpenProcess.restype = wt.HANDLE
    k32.SuspendThread.restype = wt.DWORD # (DWORD)-1 when it fails
    k32.OpenThread.restype = wt.HANDLE
    process = k32.OpenProcess(PROCESS_ALL_ACCESS, False, pid)
    handles = {tid: k32.OpenThread(THREAD_ALL_ACCESS, False, tid) for tid in thread_ids(pid)}
    dbghelp.SymInitialize.argtypes = [wt.HANDLE, ctypes.c_char_p, wt.BOOL]
    dbghelp.SymSetOptions(0x00000004 | 0x00000010)  # DEFERRED_LOADS | LOAD_LINES
    dbghelp.SymInitialize(process, os.path.abspath(args.pdb_dir).encode(), True)
    dbghelp.SymFromAddr.argtypes = [wt.HANDLE, ctypes.c_ulonglong, ctypes.POINTER(ctypes.c_ulonglong),
                                    ctypes.POINTER(SYMBOL_INFO)]
    dbghelp.StackWalk64.argtypes = [wt.DWORD, wt.HANDLE, wt.HANDLE, ctypes.POINTER(STACKFRAME64), ctypes.c_void_p,
                                    ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
    table_access = ctypes.cast(dbghelp.SymFunctionTableAccess64, ctypes.c_void_p)
    module_base = ctypes.cast(dbghelp.SymGetModuleBase64, ctypes.c_void_p)

    def thread_name(handle):
        try:
            k32.GetThreadDescription.argtypes = [wt.HANDLE, ctypes.POINTER(ctypes.c_wchar_p)]
            name = ctypes.c_wchar_p()
            if k32.GetThreadDescription(handle, ctypes.byref(name)) >= 0 and name.value:
                return name.value
        except AttributeError:
            pass
        return ""

    walked = None
    if args.stacks > 0:
        walked = next((tid for tid, handle in handles.items() if thread_name(handle) == args.stack_thread), None)
        if walked is None:
            sys.exit(f"no thread is named {args.stack_thread}")

    ctx = CONTEXT64()
    frame = STACKFRAME64()
    samples = defaultdict(Counter)
    stacks = Counter()
    total = 0
    end = time.perf_counter() + args.secs
    while time.perf_counter() < end:
        for tid, handle in handles.items():
            if k32.SuspendThread(handle) == 0xFFFFFFFF:
                continue
            ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER if tid == walked else CONTEXT_CONTROL
            if k32.GetThreadContext(handle, ctypes.byref(ctx)):
                samples[tid][ctx.Rip] += 1
                total += 1
                if tid == walked:
                    # (The walk changes the context it is given, which is
                    # read afresh for every sample.)
                    ctypes.memset(ctypes.byref(frame), 0, ctypes.sizeof(frame))
                    frame.AddrPC.Offset, frame.AddrPC.Mode = ctx.Rip, ADDR_MODE_FLAT
                    frame.AddrFrame.Offset, frame.AddrFrame.Mode = ctx.Rbp, ADDR_MODE_FLAT
                    frame.AddrStack.Offset, frame.AddrStack.Mode = ctx.Rsp, ADDR_MODE_FLAT
                    pcs = []
                    while len(pcs) < args.stacks and dbghelp.StackWalk64(
                            IMAGE_FILE_MACHINE_AMD64, process, handle, ctypes.byref(frame), ctypes.byref(ctx),
                            None, table_access, module_base, None) and frame.AddrPC.Offset:
                        pcs.append(frame.AddrPC.Offset)
                    stacks[tuple(pcs)] += 1
            k32.ResumeThread(handle)
        time.sleep(args.interval)

    def resolve(addr):
        info = SYMBOL_INFO()
        info.SizeOfStruct = 88
        info.MaxNameLen = 1000
        disp = ctypes.c_ulonglong()
        if dbghelp.SymFromAddr(process, addr, ctypes.byref(disp), ctypes.byref(info)):
            return info.Name.decode(errors="replace")
        return f"0x{addr:x}"

    def waiting(symbol):
        return symbol.startswith(("Nt", "Zw", "RtlSleep", "RtlWait", "WaitFor", "Sleep"))

    # Every thread is sampled on every tick, so a thread's share of the CPU is
    # the share of its samples that are not inside a wait.
    per_thread = []
    for tid, counter in samples.items():
        by_symbol = Counter()
        for addr, count in counter.items():
            by_symbol[resolve(addr)] += count
        n = sum(by_symbol.values())
        busy = sum(c for s, c in by_symbol.items() if not waiting(s))
        per_thread.append((busy, n, tid, by_symbol))
    per_thread.sort(reverse=True)
    ticks = max(1, max(n for _, n, _, _ in per_thread))
    print(f"pid {pid}: {ticks} ticks over {args.secs}s, {len(handles)} threads (busy = not in a wait)")
    for busy, n, tid, by_symbol in per_thread:
        if busy < ticks * 0.03:
            continue
        print(f"\n== thread {tid} {thread_name(handles[tid])!r}: busy {100.0 * busy / ticks:.0f}% of the time")
        for symbol, count in by_symbol.most_common(args.top):
            if waiting(symbol):
                continue
            print(f"  {100.0 * count / ticks:5.1f}%  {symbol}")

    if stacks:
        # A symbol's cost with all it calls: the samples it is anywhere in
        # the stack of. And the chains: each sample's stack by name, one
        # name for a run of frames of the same function.
        names = {}

        def name(addr):
            if addr not in names:
                names[addr] = resolve(addr)
            return names[addr]

        n = sum(stacks.values())
        inclusive = Counter()
        chains = Counter()
        for pcs, count in stacks.items():
            chain = []
            for pc in pcs:
                symbol = name(pc)
                if not chain or chain[-1] != symbol:
                    chain.append(symbol)
            for symbol in set(chain):
                inclusive[symbol] += count
            chains[tuple(chain)] += count
        print()
        print(f"== {args.stack_thread}, {n} stacks of up to {args.stacks} frames: with what it calls")
        for symbol, count in inclusive.most_common(args.top):
            print(f"  {100.0 * count / n:5.1f}%  {symbol}")
        print()
        print("== the commonest chains (innermost first)")
        for chain, count in chains.most_common(args.top):
            print(f"  {100.0 * count / n:5.1f}%  " + " < ".join(chain))


if __name__ == "__main__":
    main()
