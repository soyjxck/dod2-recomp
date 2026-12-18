"""Replay both APIs on isolated cards, comparing GS and composited frames."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

root = Path(__file__).resolve().parents[2]
binary = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/drakengard2"
path = Path(tempfile.mkdtemp(prefix="metal-compare-", dir=root / "work"))
print(path, flush=True)
script = (root / "tools/scripts/mission1_play.pad").read_text()
pad = ",".join(re.sub(r"\s+", "", line.split("#")[0]) for line in script.splitlines())
env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2X_", "DRAKENGARD2_"))}
times = "10,31,45,70,90,95,101,111,120,130,140,150,153"
for api in ("opengl", "metal"):
    folder = path / api
    folder.mkdir()
    (folder / "game").symlink_to(root / "game")
    (folder / "card").mkdir()
    log = folder / "run.log"
    with log.open("w") as out:
        subprocess.run([binary, "game/SLUS_213.73"], cwd=folder, stdout=out, stderr=subprocess.STDOUT,
                       timeout=300, check=True, env=dict(env, PS2X_SETTINGS="/dev/null",
                       PS2X_GRAPHICS_API=api, PS2X_GS_RENDERER="gpu", PS2X_GS_SCALE="2",
                       PS2X_MC_ROOT=str(folder / "card"), PS2X_TURBO="1", PS2X_PERF_LOG="5",
                       PS2X_PAD_SCRIPT=re.sub(",+", ",", pad).strip(","), PS2X_WINDOW_HIDDEN="1",
                       PS2X_WINDOW="960x540", PS2X_ASPECT="16:9", DRAKENGARD2_WIDESCREEN="on",
                       PS2X_EXIT_AT="154", PS2X_DEBUG_PANEL="0", PS2X_WINDOW_DUMP="1",
                       PS2X_FRAME_DUMP_AT=times, PS2X_FRAME_DUMP_DIR=str(folder)))
    text = log.read_text(errors="replace")
    if ("PS2X_EXIT_AT reached" not in text or "drawing in software" in text
            or "[metal] GPU error" in text or "could not start" in text
            or (api == "metal") != ("[video] Metal" in text)
            or (api == "metal") != ("[metal] GS triangle draw encoded" in text)
            or not re.search(r"\[pad-script\] t=153\.\d+s square", text)):
        raise RuntimeError(f"Invalid replay or renderer in {log}")
    print(api, "completed", flush=True)

errors = []
for prefix in ("f", "w"):
    for t in times.split(","):
        images = []
        for api in ("opengl", "metal"):
            files = list((path / api).glob(f"{prefix}_*.png"))
            capture = min(files, key=lambda f: abs(float(f.stem[2:]) - int(t)))
            if abs(float(capture.stem[2:]) - int(t)) > 0.05:
                raise RuntimeError(f"Missing {prefix} capture at {t}s for {api}")
            images.append(Image.open(capture).convert("RGB"))
        if images[0].size != images[1].size:
            raise RuntimeError(f"Size mismatch for {prefix} at {t}s")
        diff = ImageChops.difference(*images)
        maximum = max(high for _, high in diff.getextrema())
        print(prefix, t, "maximum RGB delta", maximum)
        if maximum > 8:
            errors.append((prefix, t))
if errors:
    sys.exit(f"Inspect differences in {path} at {errors}")
