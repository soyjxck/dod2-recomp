#!/usr/bin/env bash
# Launch the game normally (debug panel hidden; press F1 to show it).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/game_env.sh"
cd "$ROOT" && PS2X_DEBUG_PANEL="${PS2X_DEBUG_PANEL:-0}" exec build/drakengard2 game/SLUS_213.73
