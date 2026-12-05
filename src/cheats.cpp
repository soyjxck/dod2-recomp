// Drakengard 2 (SLUS-21373): cheats, each off unless the player turns it on:
// [cheats] in settings.ini, the Cheats page of the settings menu and of the
// launcher. src/overrides.cpp puts them in.
//
// Infinite Health ([cheats] infinite_health, DRAKENGARD2_CHEAT_HEALTH). What
// it goes by is what the bot of the test runs found (src/bot.cpp has the
// whole of it, and DRAKENGARD2_BOT_HEALTH, which is this for the bot):
//   - The player on foot, CActorPlayerGround, is a static at 0x495700, and
//     keeps its virtual table (0x595560) at +0x64.
//   - Its health is the integer at +0x2F0. The gauge is made from it and
//     from the most it can be, which only a method of the player's gives.
// So once a vertical blank, while a scene is being drawn and that player is
// in it, the health is put back to the most it has been in the scene. The
// most it can be is never read: health that is gained raises what it is put
// back to, and a scene that begins with less than all of it keeps that
// much. Nothing else is touched, so enemies are hurt as before.
//
// The missions in the air have another player (CActorPlayerAir and its
// kin), and where that one is and keeps its health has not been looked for:
// the cheat does nothing there.

#include "game.h"
#include "game_settings.h"
#include "runtime/ps2_memory.h"
#include "runtime/ps2_settings.h"

#include <atomic>
#include <cstring>

namespace
{
    constexpr uint32_t kPlayer = 0x00495700u;
    constexpr uint32_t kPlayerTable = 0x00595560u; // CActorPlayerGround
    constexpr uint32_t kThingTable = 0x64u;
    constexpr uint32_t kHitPoints = 0x2F0u;

    std::atomic<bool> g_infiniteHealth{false};
}

void drakengard2::installCheats(PS2Runtime &)
{
    g_infiniteHealth = ps2x::settingOn("DRAKENGARD2_CHEAT_HEALTH", "cheats.infinite_health", false);
}

void drakengard2::cheatsFrame(uint8_t *rdram, bool scene)
{
    // The most health the player has had in this scene; none between scenes
    // and while the cheat is off, so that each begins with what is there.
    static int32_t most = 0;
    uint32_t table = 0;
    std::memcpy(&table, rdram + ((kPlayer + kThingTable) & PS2_RAM_MASK), sizeof(table));
    if (!g_infiniteHealth.load(std::memory_order_relaxed) || !scene || table != kPlayerTable)
    {
        most = 0;
        return;
    }
    int32_t points = 0;
    std::memcpy(&points, rdram + ((kPlayer + kHitPoints) & PS2_RAM_MASK), sizeof(points));
    if (points > most)
        most = points;
    else if (points < most)
        std::memcpy(rdram + ((kPlayer + kHitPoints) & PS2_RAM_MASK), &most, sizeof(most));
}

// src/game_settings.h
bool drakengard2::infiniteHealth() { return g_infiniteHealth.load(std::memory_order_relaxed); }
void drakengard2::setInfiniteHealth(bool on) { g_infiniteHealth.store(on, std::memory_order_relaxed); }
