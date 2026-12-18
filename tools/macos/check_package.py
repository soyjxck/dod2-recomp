"""Mount a local DMG read-only and exercise the bundled launcher and runtime."""
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
dmg = Path(sys.argv[1]).resolve(strict=True)
out = Path(tempfile.mkdtemp(prefix="mac-test-", dir=root / "work"))
print(out, flush=True)
volume = out / "volume"
base = out / "install"
base.mkdir()
(base / "game").symlink_to(root / "game")
app = volume / "Drakengard 2 Recompiled.app"
binary = app / "Contents/MacOS/drakengard2"
env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2X_", "DRAKENGARD2_"))}
env.update(DRAKENGARD2_INSTALL_BASE=str(base), DRAKENGARD2_UPDATE_CHECK="0",
           DRAKENGARD2_WINDOW_HIDDEN="1", PS2X_WINDOW_HIDDEN="1", PS2X_UI_LANGUAGE="es")


def launch(name, *args, **extra):
    with (out / (name + ".log")).open("w") as log:
        subprocess.run([binary, *args], cwd=out, env={**env, **extra}, timeout=100,
                       stdout=log, stderr=subprocess.STDOUT, check=True)


def dimensions(png):
    with png.open("rb") as file:
        header = file.read(24)
    assert header[:8] == b"\x89PNG\r\n\x1a\n"
    return struct.unpack(">II", header[16:])


subprocess.run(["hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint", volume, dmg], check=True)
try:
    subprocess.run(["codesign", "--verify", "--strict", "--deep", app], check=True)
    launch("check", "--check", root / "game")
    launch("launcher", "--launcher", DRAKENGARD2_LAUNCHER_AUTO="quit",
           DRAKENGARD2_LAUNCHER_GRAB=str(out / "launcher"))
    assert (out / "launcher_0.png").stat().st_size > 10000
    assert "api = metal" in (base / "settings.ini").read_text().splitlines()
    assert "[video] Metal" in (out / "launcher.log").read_text(errors="replace")
    print("Launcher", dimensions(out / "launcher_0.png"))
    database = app / "Contents/Resources/gamecontrollerdb.txt"
    assert database.read_bytes() == (root / "third_party/gamecontrollerdb/gamecontrollerdb.txt").read_bytes()
    assert "platform:Mac OS X" in database.read_text()
    for mode in ("off", "borderless"):
        frames = out / mode
        frames.mkdir()
        launch(mode, "--play", PS2X_FULLSCREEN=mode, PS2X_TURBO="1", PS2X_EXIT_AT="12",
               PS2X_WINDOW="960x540", PS2X_FRAME_DUMP_DIR=str(frames), PS2X_FRAME_DUMP_AT="10",
               PS2X_WINDOW_DUMP="1", PS2X_DEBUG_PANEL="0")
        size = dimensions(next(frames.glob("w_*.png")))
        print(mode, size)
        if mode == "off":
            assert size in ((960, 540), (1920, 1080)), size
        else:
            assert min(size) > 0
        text = (out / (mode + ".log")).read_text(errors="replace")
        assert "gamecontrollerdb.txt] Text file loaded successfully" in text
        assert "PS2X_EXIT_AT reached" in text
        assert "drawing in software" not in text
        assert "[video] Metal" in text and "[metal] GPU error" not in text
        assert "[metal] GS triangle draw encoded" in text
finally:
    subprocess.run(["hdiutil", "detach", volume], check=True)
