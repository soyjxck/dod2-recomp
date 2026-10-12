#pragma once

#include <cstdint>

class PS2Runtime;

// DRAKENGARD2_BOT=1: a player that is not one, for test runs to get through
// what a pad script cannot (src/bot.cpp).
namespace drakengard2
{
    // Once a vertical blank, from the game's own handler of it, on the
    // game's thread. `scene` says whether a scene is being drawn.
    void botTick(uint8_t *rdram, PS2Runtime *runtime, int64_t tick, bool scene);
}
