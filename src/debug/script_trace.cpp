// The calls into a part of the game, logged: see DRAKENGARD2_SCRIPT below.

#include "game.h"
#include "runtime/ee_scheduler.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

namespace
{
    // DRAKENGARD2_SCRIPT=<first>-<last>[,...] (hex guest addresses): log calls
    // to every function that starts in those ranges, to follow what a part
    // of the game is doing. A function that is waited on shows up as one
    // call per frame that keeps returning the same thing.
    std::map<uint32_t, PS2Runtime::RecompiledFunction> g_scriptOriginal;
    std::map<uint32_t, unsigned> g_scriptCalls;
    void scriptCall(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t pc = ctx->pc;
        const auto original = g_scriptOriginal.find(pc);
        if (original == g_scriptOriginal.end())
            return;
        const uint32_t a0 = GPR_U32(ctx, 4), a1 = GPR_U32(ctx, 5), caller = GPR_U32(ctx, 31);
        original->second(rdram, ctx, runtime);
        const unsigned calls = ++g_scriptCalls[pc];
        // DRAKENGARD2_SCRIPT_ALL=<n>: every call, up to n lines, instead of a sample.
        // DRAKENGARD2_SCRIPT_FROM=<secs>: and only from that emulated time.
        static long everyCall = std::getenv("DRAKENGARD2_SCRIPT_ALL") ? std::atol(std::getenv("DRAKENGARD2_SCRIPT_ALL")) : 0;
        static const uint64_t everyCallFrom =
            std::getenv("DRAKENGARD2_SCRIPT_FROM") ? static_cast<uint64_t>(std::atof(std::getenv("DRAKENGARD2_SCRIPT_FROM")) * 59.94) : 0u;
        const bool all = everyCall > 0 && runtime->eeScheduler().currentVSyncTick() >= everyCallFrom;
        if (all)
            --everyCall;
        if (all || calls <= 4u || (calls & (calls - 1u)) == 0u)
            std::fprintf(stderr, "[script] t=%.2fs %08x(a0=%08x a1=%08x) from %08x -> v0=%08x (call %u)\n",
                         drakengard2::emulatedSeconds(*runtime), pc, a0, a1, caller,
                         GPR_U32(ctx, 2), calls);
    }

    void watchRanges(PS2Runtime &runtime, const char *ranges)
    {
        // "first-last[,first-last...]"; a single address is a range of one.
        std::vector<std::pair<unsigned, unsigned>> wanted;
        for (const char *item = ranges; item && *item;)
        {
            unsigned first = 0, last = 0;
            const int fields = std::sscanf(item, "%x-%x", &first, &last);
            if (fields >= 1)
                wanted.emplace_back(first, fields == 2 ? last : first);
            item = std::strchr(item, ',');
            if (item)
                ++item;
        }
        FILE *file = std::fopen("config/functions.csv", "r");
        if (!file)
            return;
        char line[512];
        while (std::fgets(line, sizeof(line), file))
        {
            char name[256];
            unsigned start = 0;
            if (std::sscanf(line, "%255[^,],%x", name, &start) != 2 || std::strncmp(name, "entry_", 6) == 0)
                continue;
            bool inRange = false;
            for (const auto &range : wanted)
                inRange = inRange || (start >= range.first && start <= range.second);
            if (!inRange || !runtime.hasFunction(start) || g_scriptOriginal.count(start))
                continue;
            g_scriptOriginal[start] = runtime.lookupFunction(start);
            runtime.registerFunction(start, &scriptCall);
        }
        std::fclose(file);
        std::fprintf(stderr, "[script] watching %zu functions (%s)\n", g_scriptOriginal.size(), ranges);
    }
}

void drakengard2::installScriptTrace(PS2Runtime &runtime)
{
    if (const char *ranges = std::getenv("DRAKENGARD2_SCRIPT"))
        watchRanges(runtime, ranges);
}
