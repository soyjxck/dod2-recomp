# Runtime settings this game is known to be happy with; sourced by play.sh and
# run_test.sh. Anything already set in the environment wins.
#
# None yet. Drakengard runs with PS2X_GS_FINISH_DELAY_US=12000 (FINISH
# delivered up to 12 emulated ms after the display list is sent, so the GS
# draws while the EE builds the next frame); that is to be tried here once a
# 3D scene draws, and kept only if frames compare equal with and without it.
