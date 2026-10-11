#!/usr/bin/env python3
"""Mirror <src> into <dst> by content: copy files whose bytes differ, delete
files that are no longer in <src>, and leave identical files untouched so their
mtimes (and the incremental C++ build) survive. Stand-in for
`rsync -a --checksum --delete` on hosts without rsync (Windows).

usage: tools/sync_tree.py <src> <dst>
"""
import shutil
import sys
from pathlib import Path

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
dst.mkdir(parents=True, exist_ok=True)
changed = 0
wanted = set()
for path in src.rglob("*"):
    if not path.is_file():
        continue
    rel = path.relative_to(src)
    wanted.add(rel)
    target = dst / rel
    if (target.is_file() and target.stat().st_size == path.stat().st_size
            and target.read_bytes() == path.read_bytes()):
        continue
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, target)
    changed += 1
for path in list(dst.rglob("*")):
    if path.is_file() and path.relative_to(dst) not in wanted:
        path.unlink()
        changed += 1
print(f"files changed: {changed}")
