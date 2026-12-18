#!/usr/bin/env python3
"""Package the local Apple Silicon build for private testing. Run from any directory."""
import os
import plistlib
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRODUCT = "Drakengard 2 Recompiled"


def run(*args):
    return subprocess.check_output(args, text=True).strip()


def dependencies(binary):
    for line in run("otool", "-L", binary).splitlines()[1:]:
        name = line.strip().split(" (compatibility")[0]
        if not name.startswith(("/usr/lib/", "/System/Library/")):
            yield name


def bundle_libs(binary, frameworks, notices):
    pending = [binary]
    sources = {}
    minimum = (0,)
    while pending:
        dest = pending.pop()
        info = run("otool", "-l", dest)
        version = re.search(r"\bminos ([\d.]+)", info)[1]
        minimum = max(minimum, tuple(map(int, version.split("."))))
        run("lipo", "-verify_arch", "arm64", dest)
        changes = []
        if dest != binary:
            changes += ["-id", "@loader_path/" + dest.name]
        for path in re.findall(r"LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", info):
            changes += ["-delete_rpath", path]
        for name in dependencies(dest):
            source = Path(name)
            if dest != binary and source.name == dest.name:
                continue  # LC_ID_DYLIB
            if not source.is_absolute() or source.suffix != ".dylib":
                raise ValueError(f"Unsupported install name {name} in {dest}")
            real = source.resolve(strict=True)
            target = frameworks / source.name
            if target not in sources:
                sources[target] = real
                shutil.copyfile(real, target)
                pending.append(target)
                prefix = real.parent.parent
                for f in prefix.iterdir():
                    if f.is_file() and f.name.upper().startswith(("COPYING", "LICENSE", "LICENCE", "NOTICE")):
                        shutil.copyfile(f, notices / (prefix.parent.name + "-" + f.name))
            elif sources[target] != real:
                raise ValueError(f"Conflicting libraries for {target}")
            relative = "@executable_path/../Frameworks/" if dest == binary else "@loader_path/"
            changes += ["-change", name, relative + target.name]
        if changes:
            run("install_name_tool", *changes, dest)
    for path in [binary, *sources]:
        for name in dependencies(path):
            if not name.startswith(("@loader_path/", "@executable_path/../Frameworks/")) or not (frameworks / Path(name).name).is_file():
                raise ValueError(f"Unresolved dependency {name}")
        if path != binary:
            run("codesign", "-f", "-s", "-", path)
    return ".".join(map(str, minimum))


def make_icon(tmp, resources):
    # The largest entry in the project's ICO is a PNG.
    ico = Path("src/res/app.ico").read_bytes()
    count = struct.unpack_from("<H", ico, 4)[0]
    entries = [struct.unpack_from("<B7xII", ico, 6 + 16*i) for i in range(count)]
    _, size, offset = max(entries, key=lambda e: e[0] or 256)
    png = tmp / "source.png"
    png.write_bytes(ico[offset:offset+size])
    icons = tmp / "AppIcon.iconset"
    icons.mkdir()
    for points in (16, 32, 128, 256, 512):
        for scale, suffix in [(1, ""), (2, "@2x")]:
            side = str(points * scale)
            run("sips", "-z", side, side, png, "--out", icons / f"icon_{points}x{points}{suffix}.png")
    run("iconutil", "-c", "icns", icons, "-o", resources / "AppIcon.icns")


def package(tmp):
    stage = tmp / "volume"
    app = stage / (PRODUCT + ".app")
    contents = app / "Contents"
    resources = contents / "Resources"
    binary = contents / "MacOS/drakengard2"
    frameworks = contents / "Frameworks"
    notices = resources / "licenses"
    for directory in (frameworks, resources, binary.parent):
        directory.mkdir(parents=True)
    shutil.copy("build/drakengard2", binary)
    shutil.copytree("licenses", notices)
    for name in ("LICENSE", "THIRD_PARTY_NOTICES.md", "docs/PLAYING.md", "third_party/gamecontrollerdb/gamecontrollerdb.txt"):
        shutil.copy(name, resources)
    for lib, folder in {"PS2Recomp": "PS2Recomp", "controller": "third_party/gamecontrollerdb",
                        "rcheevos": "PS2Recomp/ps2xRuntime/third_party/rcheevos",
                        **{x: f"build/_deps/{x}-src" for x in ("raylib", "imgui", "rlimgui")}}.items():
        shutil.copy(next(Path(folder).glob("LICENSE*")), notices / (lib + "-LICENSE.txt"))
    for domain in ("ps2x", "drakengard2"):
        out = resources / "lang" / domain
        out.mkdir(parents=True)
        for f in (Path("build/lang") / domain).glob("*.po"):
            shutil.copy(f, out)
        if not list(out.glob("*.po")):
            raise ValueError(f"Missing translations for {domain}")
    make_icon(tmp, resources)
    minimum = bundle_libs(binary, frameworks, notices)
    version = re.search(r'VERSION_STRING "([^"]+)"', Path("build/gen/app_version.h").read_text())[1]
    number = version.lstrip("v") if re.fullmatch(r"v?\d+\.\d+\.\d+", version) else "0.0.0"
    info = dict(CFBundleExecutable=binary.name, CFBundleIdentifier="io.github.soyjxck.dod2-recomp",
                CFBundlePackageType="APPL", CFBundleName=PRODUCT, CFBundleIconFile="AppIcon",
                CFBundleVersion=number, CFBundleShortVersionString=number, LSMinimumSystemVersion=minimum,
                NSHighResolutionCapable=True, GCSupportsControllerUserInteraction=True,
                LSApplicationCategoryType="public.app-category.action-games", DOD2Build=version)
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    run("codesign", "--force", "-s", "-", app)
    run("codesign", "--verify", "--strict", "--deep", app)
    run(binary, "--check", ROOT / "game")
    (stage / "Applications").symlink_to("/Applications")
    dmg = tmp / "dod2-recomp-macos-arm64.dmg"
    run("hdiutil", "create", "-fs", "HFS+", "-format", "UDZO", "-volname", PRODUCT, "-srcfolder", stage, dmg)
    run("hdiutil", "verify", dmg)
    output = ROOT / "dist" / f"mac-arm64-{run('git', 'rev-parse', '--short', 'HEAD')}"
    output.mkdir(exist_ok=True)
    if (output / app.name).exists():
        raise FileExistsError(f"Move the previous app out of {output} before packaging again")
    app.rename(output / app.name)
    dmg.rename(output / dmg.name)
    print(output)


if __name__ == "__main__":
    os.chdir(ROOT)
    Path("dist").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "dist") as folder:
        package(Path(folder))
