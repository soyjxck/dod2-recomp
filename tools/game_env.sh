# What a game started from this tree runs with; sourced by play.sh and
# run_test.sh. Anything already set in the environment wins. src/main.cpp
# gives the installed game the same (Game::environmentDefaults): keep the two
# in step.
export PS2X_DEBUG_PANEL="${PS2X_DEBUG_PANEL:-0}" # the runtime's debugger starts hidden (F1 shows it)
