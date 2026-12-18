"""Compare GPU scales on the same tutorial segment without touching player settings."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
app = Path(sys.argv[1]).resolve(strict=True)
binary = app / "Contents/MacOS/drakengard2"
pad = ",".join(line.partition("#")[0].strip().strip(",") for line in
               (root / "tools/scripts/mission1_play.pad").read_text().splitlines())
pad = re.sub(r",+", ",", re.sub(r"\s+", "", pad)).strip(",")
parent = Path(tempfile.mkdtemp(prefix="mac-perf-", dir=root / "work"))
print(parent, flush=True)
env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2X_", "DRAKENGARD2_"))}
for scale in sys.argv[2:] or ["3", "2", "1"]:
    if scale not in ("1", "2", "3", "4"):
        raise ValueError("Choose a scale from 1 to 4")
    trial = Path(tempfile.mkdtemp(prefix=f"x{scale}-", dir=parent))
    (trial / "game").symlink_to(root / "game")
    log = trial / "run.log"
    with log.open("w") as stream:
        subprocess.run([binary, "--play"], timeout=300, cwd=trial, check=True, stdout=stream,
                       stderr=subprocess.STDOUT, env=dict(env, DRAKENGARD2_INSTALL_BASE=str(trial),
                       PS2X_WINDOW_HIDDEN="1", PS2X_EXIT_AT="112", PS2X_TURBO="1", PS2X_PAD_SCRIPT=pad,
                       PS2X_GS_RENDERER="gpu", PS2X_GS_SCALE=scale, PS2X_PERF_LOG="5",
                       PS2X_FRAME_DUMP_DIR=str(trial), PS2X_FRAME_DUMP_AT="111"))
    text = log.read_text(errors="replace")
    if ("PS2X_EXIT_AT reached" not in text or "drawing in software" in text
            or "[metal] GPU error" in text or "[metal] GS triangle draw encoded" not in text):
        raise RuntimeError(f"Check GPU and exit status in {log}")
    if not re.search(r"\[pad-script\] t=10\d\.\d+s square", text):
        raise RuntimeError(f"Missing gameplay input in {log}")
    samples = [(float(t), float(w)) for t, w in re.findall(r'\[perf\] emu=([\d.]+)s wall=([\d.]+)s', text)
               if 88 <= float(t) <= 111]
    if len(samples) < 4:
        raise RuntimeError(f"Missing performance samples in {log}")
    (start, w0), (end, w1) = samples[0], samples[-1]
    print(f"{scale}x internal, {start}-{end}s, {(end-start)/(w1-w0):.2f}x real time", flush=True)
