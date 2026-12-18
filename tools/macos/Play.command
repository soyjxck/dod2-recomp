#!/bin/bash
# Run the local disc using the packaged runtime without importing it again.
set -euo pipefail
cd "$(dirname "$0")/../.."
shopt -s nullglob
apps=(dist/mac-arm64-*/*.app)
if (( ${#apps[@]} != 1 )) || [[ ! -f game/SLUS_213.73 ]]; then
    echo "Expected one packaged app and an extracted disc. See docs/MACOS.md."
    exit 1
fi
export PS2X_GRAPHICS_API="${PS2X_GRAPHICS_API:-metal}"
export PS2X_GS_RENDERER=gpu
export PS2X_GS_SCALE="${PS2X_GS_SCALE:-2}"
export PS2X_DEBUG_PANEL=0
exec "${apps[0]}/Contents/MacOS/drakengard2" game/SLUS_213.73
