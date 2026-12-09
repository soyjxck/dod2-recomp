# What a game started from this tree runs with; sourced by play.sh and
# run_test.sh. Anything already set in the environment wins. src/main.cpp
# gives the installed game the same (Game::environmentDefaults): keep the two
# in step.
export PS2X_DEBUG_PANEL="${PS2X_DEBUG_PANEL:-0}" # the runtime's debugger starts hidden (F1 shows it)
# The translations of the settings menu (docs/TRANSLATING.md) are read from
# the two source trees, so that an edit to them shows without a build (a
# build copies them beside the program as it links, as a release has them).
# Only here, not in src/main.cpp: the installed game finds that folder by
# itself. ($ROOT is the caller's.)
export PS2X_LANG_DIR="${PS2X_LANG_DIR:-$ROOT/lang:$ROOT/PS2Recomp/lang}"
