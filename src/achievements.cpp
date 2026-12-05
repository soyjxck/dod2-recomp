// Drakengard 2 (SLUS-21373): achievements. The list is achievements/list.json
// (tools/make_achievements.py writes it, and says what each rule rests on);
// the runtime checks its rules against the game's memory once a vertical
// blank, keeps what is unlocked in the player's achievements.json and shows a
// pop-up (PS2Recomp's runtime/ps2_achievements.h). What is the game's own is
// here, and src/overrides.cpp puts it in:
//
//   - the list handed over when the game starts (src/main.cpp gives its text);
//   - the call from the game's vertical blank;
//   - the load of a save. FUN_0034b870(buffer, part) puts a save that has
//     been read from the memory card into the game's memory: with part 0 the
//     options (once as the game boots, and once more after a save's load),
//     with any other the story's variables (0x0057903C, 0x300 bytes) and
//     then the party (0x004C3B20: levels, weapons, the play time, the
//     kills), and it returns 1 when the save's tag was right. Every value a
//     rule looks at changes inside that one call, so the rules are not
//     checked while it runs and start over when it has returned;
//   - casual: an unlock made with a cheat on (src/cheats.cpp), or in a run a
//     test's switch drives (the bot, a pad script, a poke), is kept as such.
//
// DRAKENGARD2_ACHIEVEMENT_WATCH=1 says in the log, as "[watch] ...", each
// change of the words the rules read: the story's step table and route
// words, the chapter byte, the endings, the party, the levels, each
// weapon's record, the kills, the mission that runs, a jump of the play
// time. =2 adds the ones that change all through a fight: the mission's own
// kills, a fall of the health gauge, the mission's clock starting again.
// That is how a rule is tried against the game before its entry is turned on.

#include "game.h"
#include "game_settings.h"
#include "runtime/ps2_achievements.h"
#include "runtime/ps2_memory.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    constexpr uint32_t kSaveLoad = 0x0034B870u, kSaveLoadEnd = 0x0034BB9Cu;
    PS2Runtime::RecompiledFunction g_saveLoad = nullptr;
    bool g_loading = false; // a save is going into memory

    const char *g_list = "";
    const char *g_version = "";
    bool g_on = false;
    int g_watch = 0; // DRAKENGARD2_ACHIEVEMENT_WATCH

    bool set(const char *variable)
    {
        const char *value = std::getenv(variable);
        return value != nullptr && value[0] != '\0';
    }

    void saveLoad(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kSaveLoad && g_watch > 0)
            std::fprintf(stderr, "[watch] t=%.2fs the save's loader, part %u\n", drakengard2::emulatedSeconds(*runtime),
                         GPR_U32(ctx, 5));
        // The story and the party, not the options alone.
        if (ctx->pc == kSaveLoad && GPR_U32(ctx, 5) != 0u)
        {
            g_loading = true;
            ps2x::achievements::saveLoading();
        }
        g_saveLoad(rdram, ctx, runtime);
        // Back here with the function left behind: it has returned. (Were
        // it ever to wait inside, it would be entered again, through here.)
        if (g_loading && (ctx->pc < kSaveLoad || ctx->pc >= kSaveLoadEnd))
        {
            g_loading = false;
            ps2x::achievements::saveLoaded(GPR_U32(ctx, 2) == 1u);
        }
    }

    // ---- DRAKENGARD2_ACHIEVEMENT_WATCH --------------------------------------

    struct Watched
    {
        const char *name;
        uint32_t address;
        uint32_t size;   // bytes of one: 1, 2 or 4; 16 for a name
        uint32_t count;  // how many of them
        uint32_t stride; // bytes from one to the next
        int level;       // 1, or 2 for what changes all through a fight
        int columns;     // of a table, to say row and column; 0 for a plain list
    };

    constexpr Watched kWatched[] = {
        {"step", 0x0057918Cu, 2, 19 * 6, 2, 1, 6},
        {"route", 0x005792B4u, 2, 19, 2, 1, 0},
        {"chapter", 0x005792DAu, 1, 1, 1, 1, 0},
        {"endings", 0x005792F0u, 4, 1, 4, 1, 0},
        {"shown chapter", 0x005792F8u, 4, 1, 4, 1, 0},
        {"chapter script", 0x005792FCu, 4, 1, 4, 1, 0},
        {"verse label", 0x00579300u, 4, 2, 4, 1, 0},
        {"party", 0x0057903Cu, 4, 1, 4, 1, 0},
        {"weapon given", 0x0057904Cu, 1, 71, 1, 1, 0},
        {"place", 0x00579270u, 1, 29, 1, 1, 0},
        {"game state", 0x004C37A4u, 4, 1, 4, 1, 0},
        {"mission kills", 0x004C37ACu, 4, 1, 4, 2, 0},
        {"mission money", 0x004C37C4u, 4, 1, 4, 1, 0},
        {"most health", 0x004C3B24u, 4, 5, 4, 1, 0},
        {"level", 0x004C3B74u, 4, 5, 4, 1, 0},
        {"3b9c", 0x004C3B9Cu, 2, 1, 2, 1, 0},
        {"weapons owned", 0x004C3BA4u, 4, 1, 4, 1, 0},
        {"weapon owned", 0x004C3BA8u, 4, 71, 12, 1, 0},
        {"weapon level", 0x004C3BB0u, 4, 71, 12, 1, 0},
        {"weapon in hand", 0x004C3F0Cu, 4, 1, 4, 1, 0},
        {"money", 0x004C3F34u, 4, 1, 4, 1, 0},
        {"kills", 0x004C3FD8u, 4, 1, 4, 1, 0},
        {"chapter script name", 0x00565D6Cu, 16, 1, 16, 1, 0},
        {"mission", 0x00565D94u, 16, 1, 16, 1, 0},
    };
    constexpr uint32_t kPlayTime = 0x004C3FD4u, kMissionClock = 0x004C37C8u, kGauge = 0x0057521Cu;

    std::vector<uint8_t> g_before; // the watched bytes, a vertical blank ago
    uint32_t g_playTime = 0u, g_missionClock = 0u;
    float g_gauge = 0.0f;
    bool g_watched = false;

    uint32_t wordAt(const uint8_t *bytes, uint32_t size)
    {
        uint32_t value = 0u;
        std::memcpy(&value, bytes, size);
        return value;
    }

    std::string nameAt(const uint8_t *bytes)
    {
        std::string name;
        for (uint32_t n = 0; n < 16u && bytes[n] >= 0x20u && bytes[n] < 0x7Fu; ++n)
            name += static_cast<char>(bytes[n]);
        return name;
    }

    void watch(const uint8_t *rdram, int64_t tick)
    {
        const double seconds = static_cast<double>(tick) / 59.94;
        size_t total = 0;
        for (const Watched &watched : kWatched)
            total += static_cast<size_t>(watched.size) * watched.count;
        const bool first = g_before.size() != total;
        if (first)
            g_before.assign(total, 0u);
        size_t at = 0;
        for (const Watched &watched : kWatched)
        {
            for (uint32_t n = 0; n < watched.count; ++n, at += watched.size)
            {
                const uint8_t *now = rdram + ((watched.address + n * watched.stride) & PS2_RAM_MASK);
                uint8_t *before = g_before.data() + at;
                if (std::memcmp(now, before, watched.size) == 0)
                    continue;
                if (!first && watched.level <= g_watch)
                {
                    char which[32] = "";
                    if (watched.columns != 0)
                        std::snprintf(which, sizeof(which), "[%u][%u]", n / static_cast<uint32_t>(watched.columns),
                                      n % static_cast<uint32_t>(watched.columns));
                    else if (watched.count > 1u)
                        std::snprintf(which, sizeof(which), "[%u]", n);
                    if (watched.size == 16u)
                        std::fprintf(stderr, "[watch] t=%.2fs %s \"%s\" -> \"%s\"\n", seconds, watched.name,
                                     nameAt(before).c_str(), nameAt(now).c_str());
                    else
                        std::fprintf(stderr, "[watch] t=%.2fs %s%s %u -> %u (0x%X)\n", seconds, watched.name, which,
                                     wordAt(before, watched.size), wordAt(now, watched.size), wordAt(now, watched.size));
                }
                std::memcpy(before, now, watched.size);
            }
        }
        const uint32_t playTime = wordAt(rdram + kPlayTime, 4), missionClock = wordAt(rdram + kMissionClock, 4);
        float gauge = 0.0f;
        std::memcpy(&gauge, rdram + kGauge, sizeof(gauge));
        if (g_watched)
        {
            if (playTime < g_playTime || playTime - g_playTime > 30u)
                std::fprintf(stderr, "[watch] t=%.2fs play time %u -> %u\n", seconds, g_playTime, playTime);
            if (g_watch >= 2 && missionClock < g_missionClock)
                std::fprintf(stderr, "[watch] t=%.2fs mission clock %u -> %u\n", seconds, g_missionClock, missionClock);
            if (g_watch >= 2 && gauge < g_gauge)
                std::fprintf(stderr, "[watch] t=%.2fs gauge %.2f -> %.2f\n", seconds, g_gauge, gauge);
        }
        g_playTime = playTime;
        g_missionClock = missionClock;
        g_gauge = gauge;
        g_watched = true;
    }
}

// src/game_settings.h
void drakengard2::setAchievementList(const char *json, const char *version)
{
    g_list = json != nullptr ? json : "";
    g_version = version != nullptr ? version : "";
}

void drakengard2::installAchievements(PS2Runtime &runtime)
{
    if (const char *asked = std::getenv("DRAKENGARD2_ACHIEVEMENT_WATCH"))
        g_watch = std::atoi(asked);
    // The game's name where another launcher keeps achievements: the
    // repository's.
    ps2x::achievements::Identity identity;
    identity.game = "dod2-recomp";
    identity.version = g_version;
    g_on = ps2x::achievements::start(g_list, identity);
    if (!g_on)
        return;
    // A run that something other than a player drives.
    if (set("DRAKENGARD2_BOT") || set("DRAKENGARD2_BOT_HEALTH") || set("DRAKENGARD2_POKE") || set("PS2X_PAD_SCRIPT"))
        ps2x::achievements::casual("test");
    // DRAKENGARD2_ACHIEVEMENT_LOADS=0 leaves the save's loader alone: for a run
    // that tries whether the rules' own guard is enough to keep a loaded save
    // from unlocking anything.
    if (const char *loads = std::getenv("DRAKENGARD2_ACHIEVEMENT_LOADS"); loads != nullptr && loads[0] == '0')
        std::fprintf(stderr, "[achievements] DRAKENGARD2_ACHIEVEMENT_LOADS=0: a save's load is not heard\n");
    else if (const auto original = hook(runtime, kSaveLoad, &saveLoad))
        g_saveLoad = original;
    else
        std::fprintf(stderr, "[achievements] the game has no function at 0x%08X: a loaded save is told from play by "
                             "the rules alone\n",
                     kSaveLoad);
}

void drakengard2::achievementsFrame(const uint8_t *rdram, int64_t tick)
{
    if (g_watch > 0)
        watch(rdram, tick);
    if (!g_on)
        return;
    if (drakengard2::infiniteHealth())
        ps2x::achievements::casual("cheats");
    ps2x::achievements::frame(rdram, static_cast<uint64_t>(tick));
}
