#!/usr/bin/env bash
# Package a Windows release: dist/dod2-recomp-<version>-win64.zip
#
#   source tools/msvc_env.sh && tools/package_win.sh v0.1.0 [build folder]
#
# Contents: drakengard2.exe; of the FFmpeg DLLs the build stages beside it,
# those it loads (found by following imports); the Visual C++ runtime,
# app-local, as Microsoft's redistribution terms allow; settings.ini; the
# player guide as README.txt; the licences. Nothing of the game's data:
# players install it from their own disc with drakengard2.exe's setup.
#
# Build first, with the version the setup window is to show:
#   cmake -S . -B build -DDRAKENGARD2_VERSION=v0.1.0 && cmake --build build --target drakengard2
# and check build/drakengard2.exe is the one you mean to ship. It holds the
# recompiled game and whatever VU recordings the build was configured with.
set -euo pipefail
cd "$(dirname "$0")/.."
ver=${1:?usage: package_win.sh <version> [build folder]}
build=${2:-build}
name=dod2-recomp-$ver-win64
out=dist/$name
command -v dumpbin > /dev/null || { echo "package_win: dumpbin not found; source tools/msvc_env.sh first"; exit 1; }
[ -f "$build/drakengard2.exe" ] || { echo "package_win: $build/drakengard2.exe is not built"; exit 1; }
rm -rf "$out" "dist/$name.zip"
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

crt=$(ls -d "$(cygpath -u "${VCINSTALLDIR:?source tools/msvc_env.sh first}")"/Redist/MSVC/*/x64/Microsoft.VC*.CRT 2> /dev/null | sort | tail -1)
[ -n "$crt" ] || { echo "package_win: the Visual C++ redistributable folder was not found"; exit 1; }
for dll in msvcp140.dll vcruntime140.dll vcruntime140_1.dll; do cp "$crt/$dll" "$out/"; done

# Windows line endings, for Notepad.
crlf() { sed 's/\r$//; s/$/\r/' "$1" > "$2"; }
crlf settings.ini "$out/settings.ini"
crlf docs/PLAYING.md "$out/README.txt"
crlf THIRD_PARTY_NOTICES.md "$out/THIRD_PARTY_NOTICES.txt"
crlf PS2Recomp/LICENSE "$out/licenses/PS2Recomp-LICENSE.txt"
crlf "$build/_deps/raylib-src/LICENSE" "$out/licenses/raylib-LICENSE.txt"
crlf "$build/_deps/imgui-src/LICENSE.txt" "$out/licenses/imgui-LICENSE.txt"
crlf "$build/_deps/rlimgui-src/LICENSE" "$out/licenses/rlImGui-LICENSE.txt"
for file in licenses/*; do crlf "$file" "$out/licenses/$(basename "$file")"; done

# Nothing the player supplies, and no leftovers of a run.
for bad in 'SLUS_213.73' 'SYSTEM.CNF' '*.BIN' '*.IRX' 'mc0' 'mc1' '*.iso' '*.log' 'imgui.ini'; do
    if find "$out" -iname "$bad" | grep -q .; then echo "package_win: $bad in the package"; exit 1; fi
done

powershell -NoProfile -Command "Compress-Archive -Path '$out' -DestinationPath 'dist/$name.zip' -CompressionLevel Optimal"
ls -la "dist/$name.zip"
ls "$out"
(cd "$out" && sha256sum drakengard2.exe)
