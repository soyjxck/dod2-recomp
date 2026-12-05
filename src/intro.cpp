// Drakengard 2 (SLUS-21373): from the start of the game straight to its
// title screen, past the logos and the opening movie. [game] skip_intro in
// settings.ini (DRAKENGARD2_SKIP_INTRO), off unless asked for, read when the
// game starts. src/overrides.cpp puts it in.
//
// What the game does from its start is done by tasks: objects with a state
// each, which FUN_001cc7e8 runs once a frame while they are awake. The
// script that drives the start wakes one, waits for it to sleep again and
// goes on to the next:
//
//   CFnLogoTask, a static at 0x572048, run by FUN_00306598, its state at
//     +0x130. Woken, it fades the picture out at once and loads
//     2d/fn_logo.bin (state 1). Then come four screens, 4 seconds each from
//     the sixth second: Ubisoft, and three counted at +0x13C (Square Enix,
//     cavia, Project Dragonsphere). Each is faded in over half a second,
//     held for 180 frames (+0x138 counts them down, and START ends the
//     hold) and faded out. State 9 is the first with the file loaded,
//     before anything is drawn. State 6 is between two logos: once the
//     picture has faded it counts one more logo done, and after the third
//     it asks for the task to sleep (state 8).
//   MOVIE::CTaskMovie, a static at 0x60D070, run by FUN_0019b41c, its state
//     at +0xD78. The script asks it for the opening movie, mvaaaa.pss (the
//     name is kept at +0xDA8), with START as the button that skips it
//     (+0xD80). In state 0xD the movie plays. For its first 30 frames no
//     button is looked at (+0xD8C counts them down). After that START, in
//     the pad's new presses, sets +0xD90; then the picture and the sound
//     fade over ten frames (+0xD94) and the player is told to stop. The
//     movie begins 22 seconds from the start.
//   CFnTitleTask, a static at 0x576ED0, run by FUN_0033a17c: the title
//     screen, 30 seconds from the start when START has cut the movie short.
//     Its state 7 is the wait for START.
//
// With the setting on:
//   - The logo task is sent to its last step the first time it runs with
//     its file loaded (state 9): the count of logos is made 2 and the state
//     6, and the game's own code counts the third logo done and puts the
//     task to sleep. None of the four screens is drawn, and the sounds
//     that go with two of them are not asked for.
//   - The opening movie is skipped the way START skips it: +0xD90 is set as
//     soon as the game would look at the pad (state 0xD, the 30 frames
//     over), and the game fades the movie and stops it as it does for a
//     press. Half a second of it is seen. Only a movie named mvaaaa is
//     touched.
//   - Both end for good the first time the title task runs: the title
//     screen is reached, and from then on the game is as it was made,
//     whatever it plays when nobody presses START there. As a guard they
//     also end once a scene is drawn, or 90 emulated seconds from the
//     start.
//
// DRAKENGARD2_SKIP_INTRO=taps is another way to the same place, to tell
// which of the two is at fault should one be. Nothing of the game's is
// written: START is pressed for the player, nine vertical blanks in every
// eighteen (a tap of the pad scripts, which is how they skip the movie),
// until the title task runs. Each logo then fades in and out, a second or
// so apiece.
//
// Each step is said once in the log, as "[intro] ...".

#include "game.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_memory.h"
#include "runtime/ps2_settings.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    constexpr uint32_t kLogoRun = 0x00306598u; // CFnLogoTask
    constexpr uint32_t kLogoState = 0x130u, kLogoCount = 0x13Cu;
    constexpr uint32_t kLogoLoaded = 9u, kLogoBetween = 6u, kLogoLast = 2u;
    constexpr uint32_t kMovieRun = 0x0019B41Cu; // MOVIE::CTaskMovie
    constexpr uint32_t kMovieState = 0xD78u, kMovieSkipButton = 0xD80u, kMovieQuiet = 0xD8Cu, kMovieSkip = 0xD90u,
                       kMovieName = 0xDA8u;
    constexpr uint32_t kMoviePlaying = 0xDu;
    constexpr char kOpeningMovie[] = "mvaaaa";
    constexpr uint32_t kTitleRun = 0x0033A17Cu; // CFnTitleTask
    constexpr uint32_t kPadRead = 0x0037FF30u;  // scePad2Read
    constexpr uint8_t kStartSwitch = 0x08u;     // in the first byte of what it hands back, active low
    constexpr int64_t kTapBlanks = 9;
    constexpr int64_t kLatest = 90 * 60; // vertical blanks

    enum Way { Off, Direct, Taps };
    Way g_way = Off; // set before the game runs
    std::atomic<bool> g_over{false};
    PS2Runtime::RecompiledFunction g_logoRun = nullptr, g_movieRun = nullptr, g_titleRun = nullptr, g_padRead = nullptr;

    bool inRam(uint32_t address)
    {
        return address >= 0x00100000u && address < PS2_RAM_SIZE - 0x1000u;
    }

    uint32_t word(const uint8_t *rdram, uint32_t address)
    {
        uint32_t value;
        std::memcpy(&value, rdram + (address & PS2_RAM_MASK), sizeof(value));
        return value;
    }

    void put(uint8_t *rdram, uint32_t address, uint32_t value)
    {
        std::memcpy(rdram + (address & PS2_RAM_MASK), &value, sizeof(value));
    }

    void say(PS2Runtime *runtime, const char *what)
    {
        std::fprintf(stderr, "[intro] t=%.2fs %s\n", drakengard2::emulatedSeconds(*runtime), what);
    }

    // Is it over: the title reached, or one of the guards?
    bool over(PS2Runtime *runtime)
    {
        if (g_over.load(std::memory_order_relaxed))
            return true;
        const int64_t tick = static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick());
        if (tick <= kLatest && !drakengard2::sceneDrawn(tick))
            return false;
        if (!g_over.exchange(true, std::memory_order_relaxed))
            say(runtime, "no title screen seen: the game is left to itself");
        return true;
    }

    void logoRun(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kLogoRun && !over(runtime))
        {
            const uint32_t task = GPR_U32(ctx, 4);
            if (inRam(task) && word(rdram, task + kLogoState) == kLogoLoaded)
            {
                put(rdram, task + kLogoCount, kLogoLast);
                put(rdram, task + kLogoState, kLogoBetween);
                say(runtime, "the logos are passed over");
            }
        }
        g_logoRun(rdram, ctx, runtime);
    }

    bool openingMovie(const uint8_t *rdram, uint32_t nameAt)
    {
        char name[0x60];
        std::memcpy(name, rdram + (nameAt & PS2_RAM_MASK), sizeof(name) - 1u);
        name[sizeof(name) - 1u] = '\0';
        return std::strstr(name, kOpeningMovie) != nullptr;
    }

    void movieRun(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kMovieRun && !over(runtime))
        {
            const uint32_t task = GPR_U32(ctx, 4);
            if (inRam(task) && word(rdram, task + kMovieState) == kMoviePlaying &&
                static_cast<int32_t>(word(rdram, task + kMovieQuiet)) <= 0 && word(rdram, task + kMovieSkipButton) != 0u &&
                word(rdram, task + kMovieSkip) == 0u && openingMovie(rdram, task + kMovieName))
            {
                put(rdram, task + kMovieSkip, 1u);
                say(runtime, "the opening movie is skipped");
            }
        }
        g_movieRun(rdram, ctx, runtime);
    }

    void titleRun(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kTitleRun && !g_over.exchange(true, std::memory_order_relaxed))
            say(runtime, "the title screen");
        g_titleRun(rdram, ctx, runtime);
    }

    void padRead(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const bool entered = ctx->pc == kPadRead;
        const uint32_t data = GPR_U32(ctx, 5);
        g_padRead(rdram, ctx, runtime);
        if (!entered || !inRam(data) || static_cast<int32_t>(GPR_U32(ctx, 2)) <= 0 || over(runtime))
            return;
        const int64_t tick = static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick());
        if ((tick / kTapBlanks) % 2 == 0)
            rdram[data & PS2_RAM_MASK] &= static_cast<uint8_t>(~kStartSwitch);
    }
}

void drakengard2::installIntro(PS2Runtime &runtime)
{
    const char *asked = ps2x::setting("DRAKENGARD2_SKIP_INTRO", "game.skip_intro");
    if (asked == nullptr)
        return;
    if (ps2x::settings_detail::lowered(asked) == "taps")
        g_way = Taps;
    else if (ps2x::settingOn("DRAKENGARD2_SKIP_INTRO", "game.skip_intro", false))
        g_way = Direct;
    else
        return;
    // Without the title's function there is no telling when to stop.
    g_titleRun = hook(runtime, kTitleRun, &titleRun);
    if (g_titleRun == nullptr)
    {
        g_way = Off;
        return;
    }
    if (g_way == Taps)
    {
        if (const auto original = hook(runtime, kPadRead, &padRead))
            g_padRead = original;
        return;
    }
    if (const auto original = hook(runtime, kLogoRun, &logoRun))
        g_logoRun = original;
    if (const auto original = hook(runtime, kMovieRun, &movieRun))
        g_movieRun = original;
}
