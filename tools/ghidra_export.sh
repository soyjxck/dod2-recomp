#!/usr/bin/env bash
# Import the game ELF into a headless Ghidra project (EE language from
# ghidra-emotionengine-reloaded), auto-analyse it, and run PS2Recomp's
# ExportPS2Functions.java to produce config/ghidra.toml + config/functions.csv.
#
# macOS: Ghidra and openjdk@21 from Homebrew are found by themselves.
# Windows (Git Bash) / Linux: set GHIDRA_HOME to the Ghidra install (the
# folder that holds support/); C:\ghidra\ghidra_* is tried otherwise. Java is
# taken from JAVA_HOME or PATH.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ELF="${1:-$ROOT/game/SLUS_213.73}"
HEADLESS=analyzeHeadless
native() { printf '%s' "$1"; }
if command -v brew >/dev/null; then
    GHIDRA_HOME="${GHIDRA_HOME:-$(brew --prefix ghidra)/libexec}"
    export JAVA_HOME="${JAVA_HOME:-$(brew --prefix openjdk@21)/libexec/openjdk.jdk/Contents/Home}"
elif command -v cygpath >/dev/null; then
    GHIDRA_HOME="${GHIDRA_HOME:-$(ls -d /c/ghidra/ghidra_* 2>/dev/null | tail -1 || true)}"
    HEADLESS=analyzeHeadless.bat
    native() { cygpath -m "$1"; }   # the batch file wants C:/ paths
fi
[ -n "${GHIDRA_HOME:-}" ] && [ -e "$GHIDRA_HOME/support/$HEADLESS" ] || {
    echo "ghidra_export: Ghidra not found; set GHIDRA_HOME" >&2; exit 1; }
CPUS="$(sysctl -n hw.ncpu 2>/dev/null || nproc)"

mkdir -p "$ROOT/work/ghidra" "$ROOT/config"
"$GHIDRA_HOME/support/$HEADLESS" "$(native "$ROOT/work/ghidra")" drakengard2 \
    -import "$(native "$ELF")" -overwrite \
    -processor "r5900:LE:32:default" \
    -scriptPath "$(native "$ROOT/PS2Recomp/ps2xRecomp/tools/ghidra")" \
    -postScript ExportPS2Functions.java "$(native "$ROOT/config/ghidra.toml")" "$(native "$ROOT/config/functions.csv")" \
    -max-cpu "$CPUS"
