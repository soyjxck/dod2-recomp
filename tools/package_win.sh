#!/usr/bin/env bash
# Package a Windows release: dist/dod2-recomp-<version>-win64.zip, or
# dist/dod2-recomp-<version>-win64-NoAVX2.zip from a build for processors
# without AVX2
#
#   source tools/msvc_env.sh && tools/package_win.sh v0.1.0-alpha [build folder]
#
# Contents: drakengard2.exe; of the FFmpeg DLLs the build stages beside it,
# those it loads (found by following imports); the Visual C++ runtime,
# app-local, as Microsoft's redistribution terms allow; the settings as the
# repository has them, as settings.default.ini; the controller mappings
# (gamecontrollerdb.txt); recomplauncher.json, which RecompLauncher and
# Quiver Launcher read; the translations of the launcher, the setup and the
# settings menu, in lang (docs/TRANSLATING.md); the player guide as
# README.txt; the licences.
# Nothing of the game's data: players install it from their own disc with
# drakengard2.exe's setup.
#
# There is no settings.ini in it, so that a release unzipped over an older
# one, by hand or by a launcher's update, leaves the player's own alone.
# drakengard2.exe writes the file where there is none, from the copy the
# build put into it (CMakeLists.txt), which is the committed one: not the
# working copy, which the settings menu rewrites. settings.default.ini is
# that same text, to read and to copy from; the program does not read it.
#
# The kind of build is read from the build folder's CMakeCache.txt: one
# configured with -DPS2X_X86_AVX2=OFF is for processors without AVX2 and FMA,
# and its package is named so (docs/BUILDING.md has how to make it).
#
# Build first, with the version the program is to show:
#   cmake -S . -B build -DDRAKENGARD2_VERSION=v0.1.0-alpha && cmake --build build --target drakengard2
# The executable holds the recompiled game and whatever VU recordings the
# build was configured with. A build with none, made for another version, not
# a release build, or of sources that are not the commits it names (BUILD.txt
# in the package) is refused; ANY_BUILD=1 packages it all the same (for a
# test).
set -euo pipefail
cd "$(dirname "$0")/.."
ver=${1:?usage: package_win.sh <version> [build folder]}
build=${2:-build}
command -v dumpbin > /dev/null || { echo "package_win: dumpbin not found; source tools/msvc_env.sh first"; exit 1; }
[ -f "$build/drakengard2.exe" ] || { echo "package_win: $build/drakengard2.exe is not built"; exit 1; }

# What the build was configured with.
cached() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt" | tr -d '\r'; }
kind=
case "$(cached PS2X_X86_AVX2 | tr a-z A-Z)" in
    OFF | 0 | NO | FALSE | N)
        kind=-NoAVX2
        echo "package_win: a build for processors without AVX2 (PS2X_X86_AVX2=$(cached PS2X_X86_AVX2))"
        ;;
esac
name=dod2-recomp-$ver-win64$kind
out=dist/$name
if [ "${ANY_BUILD:-0}" != 1 ]; then
    [ -n "$(cached PS2X_VU_PROGRAM_PROFILES)" ] && [ -n "$(cached PS2X_VU_AOT_IMAGES)" ] || {
        echo "package_win: $build has no VU recordings compiled in (tools/record_vu_programs.sh, tools/record_vu_blocks.sh): it would run several times slower"
        exit 1
    }
    [ "$(cached DRAKENGARD2_VERSION)" = "$ver" ] || {
        echo "package_win: $build was configured as version '$(cached DRAKENGARD2_VERSION)', not '$ver' (cmake -S . -B $build -DDRAKENGARD2_VERSION=$ver, and build)"
        exit 1
    }
    [ "$(cached DRAKENGARD2_BODIES_UNPROVEN)" != ON ] || {
        echo "package_win: $build has the native bodies that are not yet proven in it (cmake -S . -B $build -DDRAKENGARD2_BODIES_UNPROVEN=OFF, and build)"
        exit 1
    }
    [ "$(cached CMAKE_BUILD_TYPE)" = Release ] || {
        echo "package_win: $build is a '$(cached CMAKE_BUILD_TYPE)' build, not a Release one"
        exit 1
    }
    [ "$(cached DRAKENGARD2_EXE)" = drakengard2 ] || {
        echo "package_win: $build links the program as '$(cached DRAKENGARD2_EXE)' (cmake -S . -B $build -DDRAKENGARD2_EXE=drakengard2, and build)"
        exit 1
    }
    [ "$build/drakengard2.exe" -nt "$build/CMakeCache.txt" ] || {
        echo "package_win: $build/drakengard2.exe is older than its configuration: build it"
        exit 1
    }
    # The package says which sources it was built from, so they must be those:
    # nothing changed but settings.ini, of which the program holds the
    # committed one.
    changed=$(git status --porcelain --untracked-files=no | grep -v ' settings\.ini$' || true)
    [ -z "$changed" ] && [ -z "$(git -C PS2Recomp status --porcelain --untracked-files=no)" ] || {
        echo "package_win: the tree or PS2Recomp has changes that are not committed:"
        echo "$changed"
        git -C PS2Recomp status --porcelain --untracked-files=no
        exit 1
    }
    # The settings.ini the program writes where a player has none is the copy
    # the build holds, and the package says it is this commit's.
    held=$(tr -d '\r' < "$build/gen/default_settings.h" 2> /dev/null | sed -n 's/^static const char kDefaultSettings\[\] = {\(.*\)0};$/\1/p' | sed 's/0x//g; s/,//g' || true)
    [ -n "$held" ] && [ "$held" = "$(git show HEAD:settings.ini | od -An -v -tx1 | tr -d ' \n')" ] || {
        echo "package_win: $build holds another settings.ini than this commit's (configure it again, and build)"
        exit 1
    }
    # The translations are of the sentences this build says: the lists and
    # the catalogues in step with the two trees' sources, and no translation
    # with other parts than its English.
    python3 PS2Recomp/tools/lang.py check > /dev/null && python3 PS2Recomp/tools/lang.py check --game . > /dev/null || {
        echo "package_win: the translations are out of step with the sources (python3 PS2Recomp/tools/lang.py check, and the same with --game .)"
        exit 1
    }
fi
rm -rf "dist/${name:?}" "dist/${name:?}.zip"
mkdir -p "$out/licenses"

cp "$build/drakengard2.exe" "$out/"

# The DLLs beside the executable that it loads, directly or through another.
imports() {
    dumpbin -nologo -dependents "$1" | tr -d '\r' | grep -iE '^[[:space:]]+[A-Za-z0-9_.+-]+\.dll$' | tr -d ' '
}
queue=$(imports "$build/drakengard2.exe")
while [ -n "$queue" ]; do
    set -- $queue
    dll=$1
    shift
    queue="$*"
    [ -f "$build/$dll" ] && [ ! -f "$out/$dll" ] || continue
    cp "$build/$dll" "$out/"
    queue="$queue $(imports "$build/$dll" | tr '\n' ' ')"
done

crt=$(ls -d "$(cygpath -u "${VCINSTALLDIR:?source tools/msvc_env.sh first}")"/Redist/MSVC/*/x64/Microsoft.VC*.CRT 2> /dev/null | sort | tail -1 || true)
[ -n "$crt" ] || { echo "package_win: the Visual C++ redistributable folder was not found"; exit 1; }
for dll in msvcp140.dll vcruntime140.dll vcruntime140_1.dll; do cp "$crt/$dll" "$out/"; done

# Windows line endings, for Notepad.
crlf() { sed 's/\r$//; s/$/\r/' "$1" > "$2"; }
# The settings as committed, to read and to copy from: the program writes its
# own copy of them to settings.ini where the player has none (above).
git show HEAD:settings.ini | sed 's/\r$//; s/$/\r/' > "$out/settings.default.ini"
# The controller mappings the runtime reads from beside the program, for the
# pads the window library has no layout of its own for.
cp third_party/gamecontrollerdb/gamecontrollerdb.txt "$out/"
crlf third_party/gamecontrollerdb/LICENSE.txt "$out/licenses/SDL_GameControllerDB-LICENSE.txt"
# RecompLauncher's (and Quiver Launcher's) description of the game: how it is
# set up, started and configured. At the top of the zip, beside the program.
git show HEAD:recomplauncher.json > "$out/recomplauncher.json"
# The translations, where the program reads them from: the library's
# catalogues in lang/ps2x and the game's own in lang/drakengard2. A language
# is the two files of one name (docs/TRANSLATING.md).
mkdir -p "$out/lang/ps2x" "$out/lang/drakengard2"
cp PS2Recomp/lang/*.po "$out/lang/ps2x/"
cp lang/*.po "$out/lang/drakengard2/"
crlf docs/PLAYING.md "$out/README.txt"
crlf LICENSE "$out/LICENSE.txt"
# The sources of this build, as the GPL of the runtime asks for them to be named.
printf '%s\r\n' "Drakengard 2 Recompiled $ver" \
    "https://github.com/soyjxck/dod2-recomp at $(git rev-parse HEAD)" \
    "https://github.com/soyjxck/PS2Recomp at $(git -C PS2Recomp rev-parse HEAD)" > "$out/BUILD.txt"
# Whether the program holds native bodies for the game's hottest functions
# (docs/BUILDING.md). They are in neither repository, so the lines above do
# not say, and a program without them is the same game at half the speed in
# a fight: a package made without them has to be known for what it is.
decomp=$(sed -n 's/^DRAKENGARD2_DECOMP_DIR:[A-Z]*=//p' "$build/CMakeCache.txt" | tr -d '\r')
if [ -n "$decomp" ] && ls "$decomp"/src/*.cpp > /dev/null 2>&1; then
    printf '%s\r\n' "Native bodies: $(ls "$decomp"/src/*.cpp | wc -l | tr -d ' ') sources, revision $(git -C "$decomp" rev-parse --short HEAD 2> /dev/null || echo unknown)" >> "$out/BUILD.txt"
else
    printf '%s\r\n' "Native bodies: none (the game's functions run as generated)" >> "$out/BUILD.txt"
    echo "package_win: NOTE: $build was built without native bodies (DRAKENGARD2_DECOMP_DIR): this package is the slower program"
fi
crlf THIRD_PARTY_NOTICES.md "$out/THIRD_PARTY_NOTICES.txt"
crlf PS2Recomp/LICENSE "$out/licenses/PS2Recomp-LICENSE.txt"
crlf "$build/_deps/raylib-src/LICENSE" "$out/licenses/raylib-LICENSE.txt"
crlf "$build/_deps/imgui-src/LICENSE.txt" "$out/licenses/imgui-LICENSE.txt"
crlf "$build/_deps/rlimgui-src/LICENSE" "$out/licenses/rlImGui-LICENSE.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSE.md" "$out/licenses/Vulkan-Headers-LICENSE.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSES/Apache-2.0.txt" "$out/licenses/Vulkan-Headers-Apache-2.0.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSES/MIT.txt" "$out/licenses/Vulkan-Headers-MIT.txt"
crlf "$build/_deps/volk-src/LICENSE.md" "$out/licenses/volk-LICENSE.txt"
# rcheevos, which checks the achievements' rules: in the runtime fork's tree.
crlf PS2Recomp/ps2xRuntime/third_party/rcheevos/LICENSE "$out/licenses/rcheevos-LICENSE.txt"
# XZ Embedded, which reads a patch the setup applies: in the runtime fork's tree too.
crlf PS2Recomp/ps2xRuntime/third_party/xz-embedded/COPYING "$out/licenses/xz-embedded-COPYING.txt"
for file in licenses/*; do
    base=$(basename "$file")
    crlf "$file" "$out/licenses/${base%.md}$([ "${base%.md}" = "$base" ] || echo .txt)"
done

# Nothing the player supplies or has made their own, and no leftovers of a run.
for bad in 'SLUS_213.73' 'SYSTEM.CNF' '*.BIN' '*.IRX' 'mc0' 'mc1' '*.iso' '*.log' 'imgui.ini' 'settings.ini' \
    'achievements.json'; do
    if find "$out" -iname "$bad" | grep -q .; then echo "package_win: $bad in the package"; exit 1; fi
done

# Zipped by Python: Windows PowerShell's Compress-Archive writes names with
# backslashes, which other systems' unzip tools take for part of a file's name.
python3 - "$name" << 'EOF'
import os, sys, zipfile
name = sys.argv[1]
with zipfile.ZipFile(f"dist/{name}.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for base, _dirs, files in os.walk(f"dist/{name}"):
        for file in sorted(files):
            full = os.path.join(base, file)
            z.write(full, os.path.relpath(full, "dist").replace(os.sep, "/"))
EOF
ls -la "dist/$name.zip"
# The linker's map of this build, beside the zip and not in it: the offsets
# of a crash report in a player's log are named from it (docs/DEBUGGING.md).
if [ -f "$build/drakengard2.map" ]; then
    cp "$build/drakengard2.map" "dist/$name.map"
else
    echo "package_win: $build has no drakengard2.map: a crash report of this build cannot be named"
fi
ls "$out" "$out/licenses" "$out/lang"/*
(cd dist && sha256sum "$name.zip")
