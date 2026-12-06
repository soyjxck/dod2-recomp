#pragma once

// Drakengard 2 (SLUS-21373): what the game's own parts of the port share, and
// what each gives the others. src/overrides.cpp puts them in when the game
// starts.

#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"

#include <cstdint>

namespace drakengard2
{
    constexpr uint32_t kEntryPoint = 0x00100008u;

    // The guest function at `address` gives way to `replacement`; what was
    // there comes back, for the replacement to call. A function is entered
    // again where it left off after a wait, with ctx->pc inside it, so a
    // replacement does its own work only when ctx->pc is `address`.
    // nullptr, and nothing changed, where the game has no function there.
    inline PS2Runtime::RecompiledFunction hook(PS2Runtime &runtime, uint32_t address,
                                               PS2Runtime::RecompiledFunction replacement)
    {
        if (!runtime.hasFunction(address))
            return nullptr;
        const PS2Runtime::RecompiledFunction original = runtime.lookupFunction(address);
        runtime.registerFunction(address, replacement);
        return original;
    }

    // Emulated seconds since the game started, by the vertical blanks counted.
    inline double emulatedSeconds(PS2Runtime &runtime)
    {
        return static_cast<double>(runtime.eeScheduler().currentVSyncTick()) / 59.94;
    }

    // src/view.cpp: a wider picture, a wider field of view, and the HUD's
    // shape in them (src/game_settings.h has what a settings menu changes).
    void installView(PS2Runtime &runtime);
    // Once a vertical blank: the picture's shape for what is on now.
    void viewFrame(int64_t tick);
    // Is a scene being drawn at this vertical blank, and not a menu, a movie
    // or a screen of text?
    bool sceneDrawn(int64_t tick);

    // src/waits.cpp: the two loops the game waits in let emulated time pass
    // in larger steps. DRAKENGARD2_SPIN=1 leaves them as they are.
    void installWaits(PS2Runtime &runtime);

    // src/intro.cpp: [game] skip_intro, from the start straight to the
    // title screen. Nothing is put in unless the setting asks.
    void installIntro(PS2Runtime &runtime);

    // src/voices.cpp: [game] voices, the undub's Japanese voices in the
    // place of the English ones where both are installed. Before the game
    // first reads its disc.
    void installVoices(PS2Runtime &runtime);

    // src/cheats.cpp: what [cheats] in the settings turns on (src/game_settings.h
    // has what a settings menu changes).
    void installCheats(PS2Runtime &runtime);
    // Once a vertical blank; `scene` as sceneDrawn says.
    void cheatsFrame(uint8_t *rdram, bool scene);

    // src/achievements.cpp: the list of achievements handed to the runtime,
    // which checks its rules (src/game_settings.h has where the list comes
    // from), and the load of a save heard.
    void installAchievements(PS2Runtime &runtime);
    // Once a vertical blank, the game's menus and movies included.
    void achievementsFrame(const uint8_t *rdram, int64_t tick);

    // src/debug: aids for following what the game does, each off unless its
    // environment variable is set (docs/DEBUGGING.md).
    void installStripsLog(PS2Runtime &runtime);  // DRAKENGARD2_STRIPS
    void installRamDumps(PS2Runtime &runtime);   // DRAKENGARD2_RAMDUMP
    void installScriptTrace(PS2Runtime &runtime); // DRAKENGARD2_SCRIPT
    void installThreadDump(PS2Runtime &runtime); // DRAKENGARD2_THREADDUMP
    void installTraces(PS2Runtime &runtime);     // DRAKENGARD2_TRACE, DRAKENGARD2_DMADUMP_AFTER
}
