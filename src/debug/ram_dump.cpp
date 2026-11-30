// The game's memory written to a file at chosen moments: see
// DRAKENGARD2_RAMDUMP below.

#include "game.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_memory.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

namespace
{
    // DRAKENGARD2_RAMDUMP=<secs>[,<secs>...]: write the EE's memory to
    // work/ram_<secs>.bin when the emulated clock gets there, for comparing
    // two moments offline (tools/ram_diff.py). Taken from another thread
    // while the game runs, so a dump is not of one instant.
    void dumpAt(PS2Runtime &runtime, const char *spec)
    {
        std::vector<double> times;
        for (const char *item = spec; item && *item;)
        {
            times.push_back(std::atof(item));
            item = std::strchr(item, ',');
            if (item)
                ++item;
        }
        std::sort(times.begin(), times.end());
        std::thread([&runtime, times]
                    {
            for (const double seconds : times)
            {
                const uint64_t at = static_cast<uint64_t>(seconds * 59.94);
                while (runtime.eeScheduler().currentVSyncTick() < at)
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                const uint8_t *rdram = runtime.memory().getRDRAM();
                char path[64];
                std::snprintf(path, sizeof(path), "work/ram_%g.bin", seconds);
                if (FILE *file = rdram ? std::fopen(path, "wb") : nullptr)
                {
                    std::fwrite(rdram, 1, PS2_RAM_SIZE, file);
                    std::fclose(file);
                    std::fprintf(stderr, "[ramdump] %s\n", path);
                }
            } })
            .detach();
    }

    // DRAKENGARD2_POKE=<addr>=<value>@<secs>[-<secs>][,...]: write that
    // 32-bit word (both hex) into the EE's memory when the emulated clock
    // gets there; with a second time, keep writing it until then, so that
    // what the game writes there meanwhile does not stay. For trying what a
    // word of the game's state does (docs/DEBUGGING.md). Written from
    // another thread, so not at one instant of the game's own.
    struct Poke
    {
        uint32_t address = 0u;
        uint32_t value = 0u;
        double seconds = 0.0;
        double until = 0.0;
    };

    void pokeAt(PS2Runtime &runtime, const char *spec)
    {
        std::vector<Poke> pokes;
        for (const char *item = spec; item && *item;)
        {
            Poke poke;
            char *end = nullptr;
            poke.address = static_cast<uint32_t>(std::strtoul(item, &end, 16));
            if (*end == '=')
                poke.value = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16));
            if (*end == '@')
                poke.seconds = std::strtod(end + 1, &end);
            if (*end == '-')
                poke.until = std::strtod(end + 1, &end);
            if (poke.address + 4u <= PS2_RAM_SIZE)
                pokes.push_back(poke);
            item = std::strchr(end, ',');
            if (item)
                ++item;
        }
        // Each on a thread of its own: two may be held over the same time.
        for (const Poke &poke : pokes)
            std::thread([&runtime, poke]
                        {
                const uint64_t at = static_cast<uint64_t>(poke.seconds * 59.94);
                const uint64_t until = static_cast<uint64_t>(poke.until * 59.94);
                while (runtime.eeScheduler().currentVSyncTick() < at)
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                uint8_t *const rdram = runtime.memory().getRDRAM();
                if (!rdram)
                    return;
                uint32_t was = 0u;
                std::memcpy(&was, rdram + poke.address, sizeof(was));
                std::memcpy(rdram + poke.address, &poke.value, sizeof(poke.value));
                std::fprintf(stderr, "\n[poke] %08x: %08x -> %08x at %g s\n", poke.address, was, poke.value, poke.seconds);
                unsigned rewritten = 0u;
                while (runtime.eeScheduler().currentVSyncTick() < until)
                {
                    uint32_t now = 0u;
                    std::memcpy(&now, rdram + poke.address, sizeof(now));
                    if (now != poke.value)
                    {
                        std::memcpy(rdram + poke.address, &poke.value, sizeof(poke.value));
                        if (rewritten++ < 8u)
                            std::fprintf(stderr, "\n[poke] %08x: the game wrote %08x, back to %08x\n", poke.address, now, poke.value);
                    }
                    std::this_thread::yield();
                }
                if (until > at)
                    std::fprintf(stderr, "\n[poke] %08x: held to %g s, written back %u times\n", poke.address, poke.until, rewritten); })
                .detach();
    }
}

void drakengard2::installRamDumps(PS2Runtime &runtime)
{
    if (const char *times = std::getenv("DRAKENGARD2_RAMDUMP"))
        dumpAt(runtime, times);
    if (const char *pokes = std::getenv("DRAKENGARD2_POKE"))
        pokeAt(runtime, pokes);
}
