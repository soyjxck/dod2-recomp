// Drakengard 2 (SLUS-21373): the two places where the game waits by going
// round a loop, the job thread's idle loop and the movie player's wait for
// its clock. Each lets emulated time pass in larger steps while there is
// nothing for the loop to see. DRAKENGARD2_SPIN=1 leaves both as the game has
// them.

#include "game.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_memory.h"

#include <cstdlib>
#include <cstring>

namespace
{
    // ---- Waiting for a job --------------------------------------------------
    // One of the threads the game starts runs jobs posted to it: 64 slots of
    // { function, argument, address of a flag to clear } at 0x6CE710, the
    // next one to run at gp+0x1530 (FUN_002d3224, the lowest priority of
    // all). With no job posted it does not sleep: it reads the slot again
    // and again, seven instructions a turn at 0x2D3230, whenever no other
    // thread has work, which is while the main thread waits for the vertical
    // blank. On a console that is what an idle processor does. Here every
    // turn is charged 32 cycles and costs the host about as long as real
    // work, so the part of a frame the game has to spare is paid for in
    // full: 8% of the EE thread in the tutorial, far more on a menu.
    //
    // The loop cannot see a job arrive except after something else has run,
    // and that takes a checkpoint. So an empty slot is left to wait for the
    // next checkpoint 4,096 cycles at a time; the loop itself runs again as
    // soon as there is a job, or anything else to do.
    constexpr uint32_t kJobLoop = 0x002D3230u;
    constexpr uint32_t kJobSlots = 0x006CE710u;
    constexpr uint32_t kJobIndexFromGp = 0x1530u;
    constexpr uint32_t kJobIdleCycles = 4096u;
    PS2Runtime::RecompiledFunction g_jobLoop = nullptr;

    void jobLoop(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kJobLoop)
        {
            EeScheduler &scheduler = runtime->eeScheduler();
            uint32_t index = 0, function = 0;
            std::memcpy(&index, rdram + ((GPR_U32(ctx, 28) + kJobIndexFromGp) & PS2_RAM_MASK), sizeof(index));
            if (index < 64u)
                std::memcpy(&function, rdram + ((kJobSlots + index * 16u) & PS2_RAM_MASK), sizeof(function));
            else
                function = 1u; // not the state this was written for: leave it to the game
            if (function == 0u)
            {
                while (!scheduler.checkpointDue(kJobIdleCycles))
                {
                }
                ctx->pc = kJobLoop;
                return;
            }
        }
        g_jobLoop(rdram, ctx, runtime);
    }

    // ---- Waiting in a movie ---------------------------------------------------
    // The movie player (FUN_0019c7dc) waits by a clock of the game's own:
    // the EE's second timer, set to count the lines of the picture (mode
    // 0x83) and put back to zero at 0x10211C. At 0x19C9EC the player hands
    // the decoder what has come off the disc (FUN_0019d1d4) until there is
    // no more to hand over, reads the count (FUN_00102104, three
    // instructions) and goes round again until 375 lines have gone by, of
    // the 525 to a frame of the movie. A turn of that is two calls and a
    // dozen instructions, and a million of them are taken in a second of a
    // movie. A turn costs the host what it costs a console, a microsecond,
    // and little of that is the game's own work: each call goes through the
    // runtime, which looks at its timers and at the IOP, and the loop is
    // generated in two pieces that go back to the scheduler between them.
    // So in a movie the EE thread was busy all the time, the opening movie
    // ran at 0.9 of its speed unpaced, and at the game's own pace it could
    // not keep up.
    //
    // The count is read for that loop by a hook that lets the time pass
    // first, 512 cycles at a go, until the count is there or something else
    // is due (a checkpoint: an interrupt, another thread). The loop then goes
    // round as it did, so the decoder is still fed whenever anything has
    // happened, and the wait ends within 512 cycles of where it did: the
    // first 56 seconds from boot give the same pictures and the same sound,
    // to the byte.
    constexpr uint32_t kTimerCount = 0x00102104u;
    constexpr uint32_t kMovieWaitReturn = 0x0019CA04u;
    constexpr uint32_t kMovieWaitLines = 375u;
    constexpr uint32_t kMovieWaitStep = 512u;
    constexpr uint32_t kTimer1Count = 0x10000800u;
    PS2Runtime::RecompiledFunction g_timerCount = nullptr;

    void timerCount(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kTimerCount && GPR_U32(ctx, 31) == kMovieWaitReturn)
        {
            EeScheduler &scheduler = runtime->eeScheduler();
            PS2Memory &memory = runtime->memory();
            while ((memory.readIORegister(kTimer1Count) & 0xFFFFu) < kMovieWaitLines &&
                   !scheduler.checkpointDue(kMovieWaitStep))
            {
            }
        }
        g_timerCount(rdram, ctx, runtime);
    }
}

void drakengard2::installWaits(PS2Runtime &runtime)
{
    // (DRAKENGARD2_SPIN=0 is the same as not set.)
    const char *spin = std::getenv("DRAKENGARD2_SPIN");
    if (spin && *spin && *spin != '0')
        return;
    if (const auto original = hook(runtime, kJobLoop, &jobLoop))
        g_jobLoop = original;
    if (const auto original = hook(runtime, kTimerCount, &timerCount))
        g_timerCount = original;
}
