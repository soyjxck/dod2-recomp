#!/usr/bin/env bash
# Run the game of this tree, with its game/ folder and its settings.ini, as
# the runtime on the guest executable: no launcher, no setup.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/game_env.sh"
cd "$ROOT" && exec "${BIN:-build/drakengard2}" game/SLUS_213.73
