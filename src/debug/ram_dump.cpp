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
}

void drakengard2::installRamDumps(PS2Runtime &runtime)
{
    if (const char *times = std::getenv("DRAKENGARD2_RAMDUMP"))
        dumpAt(runtime, times);
}
