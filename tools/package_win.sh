#!/usr/bin/env bash
# Package a Windows release: dist/dod2-recomp-<version>-win64.zip
#
#   source tools/msvc_env.sh && tools/package_win.sh v0.1.0-alpha [build folder]
#
# Contents: drakengard2.exe; of the FFmpeg DLLs the build stages beside it,
# those it loads (found by following imports); the Visual C++ runtime,
# app-local, as Microsoft's redistribution terms allow; settings.ini as the
# repository has it (not the working copy, which the settings menu rewrites);
# the player guide as README.txt; the licences. Nothing of the game's data:
# players install it from their own disc with drakengard2.exe's setup.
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
name=dod2-recomp-$ver-win64
out=dist/$name
command -v dumpbin > /dev/null || { echo "package_win: dumpbin not found; source tools/msvc_env.sh first"; exit 1; }
[ -f "$build/drakengard2.exe" ] || { echo "package_win: $build/drakengard2.exe is not built"; exit 1; }

# What the build was configured with.
cached() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt" | tr -d '\r'; }
if [ "${ANY_BUILD:-0}" != 1 ]; then
    [ -n "$(cached PS2X_VU_PROGRAM_PROFILES)" ] && [ -n "$(cached PS2X_VU_AOT_IMAGES)" ] || {
        echo "package_win: $build has no VU recordings compiled in (tools/record_vu_programs.sh, tools/record_vu_blocks.sh): it would run several times slower"
        exit 1
    }
    [ "$(cached DRAKENGARD2_VERSION)" = "$ver" ] || {
        echo "package_win: $build was configured as version '$(cached DRAKENGARD2_VERSION)', not '$ver' (cmake -S . -B $build -DDRAKENGARD2_VERSION=$ver, and build)"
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
    # nothing changed but settings.ini, which is shipped from the commit.
    changed=$(git status --porcelain --untracked-files=no | grep -v ' settings\.ini$' || true)
    [ -z "$changed" ] && [ -z "$(git -C PS2Recomp status --porcelain --untracked-files=no)" ] || {
        echo "package_win: the tree or PS2Recomp has changes that are not committed:"
        echo "$changed"
        git -C PS2Recomp status --porcelain --untracked-files=no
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
git show HEAD:settings.ini | sed 's/\r$//; s/$/\r/' > "$out/settings.ini"
crlf docs/PLAYING.md "$out/README.txt"
crlf LICENSE "$out/LICENSE.txt"
# The sources of this build, as the GPL of the runtime asks for them to be named.
printf '%s\r\n' "Drakengard 2 Recompiled $ver" \
    "https://github.com/soyjxck/dod2-recomp at $(git rev-parse HEAD)" \
    "https://github.com/soyjxck/PS2Recomp at $(git -C PS2Recomp rev-parse HEAD)" > "$out/BUILD.txt"
crlf THIRD_PARTY_NOTICES.md "$out/THIRD_PARTY_NOTICES.txt"
crlf PS2Recomp/LICENSE "$out/licenses/PS2Recomp-LICENSE.txt"
crlf "$build/_deps/raylib-src/LICENSE" "$out/licenses/raylib-LICENSE.txt"
crlf "$build/_deps/imgui-src/LICENSE.txt" "$out/licenses/imgui-LICENSE.txt"
crlf "$build/_deps/rlimgui-src/LICENSE" "$out/licenses/rlImGui-LICENSE.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSE.md" "$out/licenses/Vulkan-Headers-LICENSE.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSES/Apache-2.0.txt" "$out/licenses/Vulkan-Headers-Apache-2.0.txt"
crlf "$build/_deps/vulkan_headers-src/LICENSES/MIT.txt" "$out/licenses/Vulkan-Headers-MIT.txt"
crlf "$build/_deps/volk-src/LICENSE.md" "$out/licenses/volk-LICENSE.txt"
for file in licenses/*; do
    base=$(basename "$file")
    crlf "$file" "$out/licenses/${base%.md}$([ "${base%.md}" = "$base" ] || echo .txt)"
done

# Nothing the player supplies, and no leftovers of a run.
for bad in 'SLUS_213.73' 'SYSTEM.CNF' '*.BIN' '*.IRX' 'mc0' 'mc1' '*.iso' '*.log' 'imgui.ini'; do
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
ls "$out" "$out/licenses"
(cd dist && sha256sum "$name.zip")
