// Drakengard 2 (SLUS-21373): the game's own parts of the port, put in when
// the game starts (src/game.h says what each is):
//
//   src/voices.cpp         the undub's Japanese voices, if asked
//   src/view.cpp           a wider picture, a wider field of view, the HUD
//   src/waits.cpp          the two loops the game waits in
//   src/prompts.cpp        the pictures of buttons, for the device in use
//   src/intro.cpp          past the logos and the opening movie, if asked
//   src/cheats.cpp         cheats, off unless the settings turn one on
//   src/achievements.cpp   achievements: the list's rules, a save's load
//   src/settings_rows.cpp  the game's lines in the settings menu
//   src/bot.cpp            a player for test runs
//   src/debug/             aids for following what the game does
//
// The last three and the prompts put themselves in; the rest are put in here.

#include "game.h"
#include "bot.h"
#include "game_overrides.h"
#include "runtime/ps2_native.h"
#include "runtime/ee_scheduler.h"

namespace
{
    // What is done once a vertical blank runs from the game's own handler of
    // it (FUN_001d34b0).
    constexpr uint32_t kVblankHandler = 0x001D34B0u;
    PS2Runtime::RecompiledFunction g_vblankHandler = nullptr;

    void vblankHandler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kVblankHandler)
        {
            static int64_t last = -1;
            const int64_t tick = static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick());
            if (tick != last)
            {
                last = tick;
                drakengard2::viewFrame(tick);
                const bool scene = drakengard2::sceneDrawn(tick);
                drakengard2::botTick(rdram, runtime, tick, scene);
                drakengard2::cheatsFrame(rdram, scene);
                ps2x::native::frame(tick);
                drakengard2::achievementsFrame(rdram, tick);
            }
        }
        g_vblankHandler(rdram, ctx, runtime);
    }

    void apply(PS2Runtime &runtime)
    {
        using namespace drakengard2;
        // First: the disc is the undub's where the settings ask for its voices.
        installVoices(runtime);
        installView(runtime);
        if (const auto original = hook(runtime, kVblankHandler, &vblankHandler))
            g_vblankHandler = original;
        installWaits(runtime);
        // Native bodies in place of generated functions, where the build has
        // any (the runtime's ps2_native.h; CMakeLists.txt says where they are
        // taken from): they run unless DRAKENGARD2_NATIVE=off, and
        // docs/DEBUGGING.md has the switches that check, time and record them.
        ps2x::native::install(runtime, "DRAKENGARD2_NATIVE", "on");
        installIntro(runtime);
        installCheats(runtime);
        installAchievements(runtime);
        installStripsLog(runtime);
        installRamDumps(runtime);
        installScriptTrace(runtime);
        installThreadDump(runtime);
        installTraces(runtime);
    }
}

PS2_REGISTER_GAME_OVERRIDE("Drakengard 2 (USA)", "SLUS_213.73", drakengard2::kEntryPoint, 0u, apply)
