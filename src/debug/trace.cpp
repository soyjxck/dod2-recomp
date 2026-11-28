// DRAKENGARD2_TRACE=1 wraps a handful of guest functions with logging, so that
// a phase of the game can be followed without rebuilding the runtime with its
// (very slow) per-function tracing.

#include "game.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace
{
    struct Traced
    {
        uint32_t address;
        const char *name;
        int32_t peekA0 = -1; // if >= 0, also print the u32 at a0 + peekA0
        bool showReturn = false; // print v0 (and the peek again) after the call
    };

    // Guest functions worth watching while bringing the game up. The ELF has
    // no symbols: these are SDK routines, named by the signature scan
    // (config/sdk_stubs.toml) or by matching the ones Drakengard binds by
    // hand (tools/match_functions.py).
    constexpr uint32_t kDmaSend = 0x0037F968u;
    constexpr Traced kTraced[] = {
        {0x003ABAF0u, "AddDmacHandler"},
        {0x003ABB40u, "EnableDmac"},
        {0x003ABB50u, "DisableDmac"},
        {kDmaSend, "sceDmaSend"},
        {0x00381670u, "sceGsResetGraph", -1, true},
        {0x00381810u, "sceGsSyncV", -1, true},
        {0x003B2E38u, "sceSifAllocIopHeap", -1, true},
        {0x003B2F28u, "sceSifFreeIopHeap", -1, true},
        {0x003B2EA8u, "sceSifAllocSysMemory", -1, true},
        {0x003AEDA0u, "sceSifBindRpc", -1, true},
        {0x003AEF70u, "sceSifCallRpc", -1, true},
        {0x003AF168u, "sceSifCheckStatRpc", -1, true},
        {0x0038C2C8u, "sceCdSearchFile", -1, true},
        {0x0038CF00u, "sceCdRead", -1, true},
        {0x0038C4F0u, "sceCdSync", -1, true},
        {0x0038D3F8u, "sceCdStInit", -1, true},
        {0x0038D428u, "sceCdStStart", -1, true},
        {0x0038D4F8u, "sceCdStRead", -1, true},
        {0x0038D728u, "sceCdStStat", -1, true},
        {0x0038D460u, "sceCdStSeekF", -1, true},
        {0x003841C8u, "sceMpegInit", -1, true},
        {0x00384278u, "sceMpegCreate", -1, true},
        {0x003846D0u, "sceMpegAddCallback", -1, true}, // a1: 0 error, 1 no data, 4 background
        {0x00383940u, "sceMpegDemuxPss", -1, true},
        {0x00384490u, "sceMpegAddBs", -1, true},
        {0x003844D0u, "sceMpegGetPicture", -1, true},
        {0x003845F8u, "sceMpegIsEnd", -1, true},
        {0x00383630u, "sceMpegDemuxPssRing", -1, true},
        {0x00383960u, "sceMpegAddStrCallback", -1, true},
        {0x0038EC78u, "sceMcGetInfo", -1, true},
        {0x0038EB58u, "sceMcSync", -1, true},
    };
    constexpr size_t kTracedCount = sizeof(kTraced) / sizeof(kTraced[0]);

    PS2Runtime::RecompiledFunction g_original[kTracedCount] = {};
    unsigned g_hits[kTracedCount] = {};

    // Print a source-chain DMA tag list (sceDmaSend a1) for the first few sends.
    void dumpDmaChain(const uint8_t *rdram, uint32_t tadr)
    {
        static const char *kIds[] = {"REFE", "CNT", "NEXT", "REF", "REFS", "CALL", "RET", "END"};
        uint32_t callStack[2] = {};
        int depth = 0;
        for (int n = 0; n < 48; ++n)
        {
            uint64_t tag = 0;
            std::memcpy(&tag, rdram + (tadr & PS2_RAM_MASK & ~0xFu), sizeof(tag));
            const uint32_t qwc = tag & 0xFFFFu, id = (tag >> 28) & 7u, irq = (tag >> 31) & 1u;
            const uint32_t addr = static_cast<uint32_t>(tag >> 32) & 0x7FFFFFF0u;
            std::fprintf(stderr, "    tag@0x%x %s qwc=0x%x addr=0x%x%s\n", tadr, kIds[id], qwc, addr, irq ? " IRQ" : "");
            switch (id)
            {
            case 0: case 7: return;                                           // REFE / END
            case 1: tadr = tadr + 16 + qwc * 16; break;                      // CNT
            case 2: tadr = addr; break;                                       // NEXT
            case 3: case 4: tadr += 16; break;                                // REF / REFS
            case 5: if (depth < 2) callStack[depth++] = tadr + 16 + qwc * 16; tadr = addr; break;
            case 6: if (depth == 0) return; tadr = callStack[--depth]; break; // RET
            }
            if (irq)
                return; // TIE is set by the game: an IRQ tag ends the transfer
        }
    }

    // DRAKENGARD2_DMADUMP_AFTER=<secs>: dump the next 24 sceDmaSend chains after
    // that many seconds (independent of DRAKENGARD2_TRACE).
    void lateDmaDump(const uint8_t *rdram, const R5900Context *ctx)
    {
        static const char *env = std::getenv("DRAKENGARD2_DMADUMP_AFTER");
        if (!env)
            return;
        using Clock = std::chrono::steady_clock;
        static const Clock::time_point start = Clock::now();
        static int remaining = 24;
        if (remaining <= 0 || std::chrono::duration<double>(Clock::now() - start).count() < std::atof(env))
            return;
        --remaining;
        std::fprintf(stderr, "[dma] send ch=0x%x tadr=0x%x\n", getRegU32(ctx, 4), getRegU32(ctx, 5));
        dumpDmaChain(rdram, getRegU32(ctx, 5));
    }

    // DRAKENGARD2_TRACE_AFTER=<secs>: reset all trace caps once, so a late
    // phase of the game gets a fresh window of trace output.
    void maybeResetTraceCaps()
    {
        static const char *env = std::getenv("DRAKENGARD2_TRACE_AFTER");
        static bool done = false;
        if (!env || done)
            return;
        using Clock = std::chrono::steady_clock;
        static const Clock::time_point start = Clock::now();
        if (std::chrono::duration<double>(Clock::now() - start).count() < std::atof(env))
            return;
        done = true;
        for (unsigned &hits : g_hits)
            hits = 0;
        std::fprintf(stderr, "[trace] ---- trace caps reset ----\n");
    }

    // DRAKENGARD2_TRACE_FROM=<secs>: keep the hooks silent (and nearly free)
    // until that many seconds after boot, so the early phases run at normal
    // speed and the caps are spent on the window of interest.
    bool traceActive()
    {
        static const char *env = std::getenv("DRAKENGARD2_TRACE_FROM");
        static bool active = env == nullptr;
        if (active)
            return true;
        using Clock = std::chrono::steady_clock;
        static const Clock::time_point start = Clock::now();
        if (std::chrono::duration<double>(Clock::now() - start).count() < std::atof(env))
            return false;
        active = true;
        std::fprintf(stderr, "[trace] ---- tracing from now ----\n");
        return true;
    }

    template <size_t I>
    void tracedCall(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (!traceActive())
        {
            g_original[I](rdram, ctx, runtime);
            return;
        }
        maybeResetTraceCaps();
        if (kTraced[I].address == kDmaSend)
            lateDmaDump(rdram, ctx);
        const uint32_t a0 = getRegU32(ctx, 4);
        if (g_hits[I]++ < (kTraced[I].showReturn ? 4000u : 64u))
        {
            std::fprintf(stderr, "[trace] %s a0=0x%x a1=0x%x a2=0x%x a3=0x%x t0=0x%x t1=0x%x ra=0x%x", kTraced[I].name,
                         a0, getRegU32(ctx, 5), getRegU32(ctx, 6), getRegU32(ctx, 7), getRegU32(ctx, 8),
                         getRegU32(ctx, 9), getRegU32(ctx, 31));
            if (kTraced[I].peekA0 >= 0)
            {
                uint32_t value = 0;
                std::memcpy(&value, rdram + ((a0 + kTraced[I].peekA0) & PS2_RAM_MASK), sizeof(value));
                std::fprintf(stderr, " [a0+0x%x]=0x%x", kTraced[I].peekA0, value);
            }
            std::fprintf(stderr, "\n");
            if (kTraced[I].address == kDmaSend && g_hits[I] < 40u)
                dumpDmaChain(rdram, getRegU32(ctx, 5));
        }
        g_original[I](rdram, ctx, runtime);
        if (kTraced[I].showReturn && g_hits[I] <= 4000u)
        {
            std::fprintf(stderr, "[trace]   %s -> v0=%d", kTraced[I].name, static_cast<int32_t>(getRegU32(ctx, 2)));
            if (kTraced[I].peekA0 >= 0)
            {
                int32_t value = 0;
                std::memcpy(&value, rdram + ((a0 + kTraced[I].peekA0) & PS2_RAM_MASK), sizeof(value));
                std::fprintf(stderr, " [a0+0x%x]=%d", kTraced[I].peekA0, value);
            }
            std::fprintf(stderr, "\n");
        }
    }

    template <size_t... I>
    void installEach(PS2Runtime &runtime, std::index_sequence<I...>)
    {
        ((runtime.hasFunction(kTraced[I].address)
              ? (g_original[I] = runtime.lookupFunction(kTraced[I].address),
                 (void)runtime.registerFunction(kTraced[I].address, &tracedCall<I>))
              : (void)0),
         ...);
    }
}

void drakengard2::installTraces(PS2Runtime &runtime)
{
    const char *trace = std::getenv("DRAKENGARD2_TRACE");
    if (!(trace && trace[0] == '1') && !std::getenv("DRAKENGARD2_DMADUMP_AFTER"))
        return;
    installEach(runtime, std::make_index_sequence<kTracedCount>{});
    std::fprintf(stderr, "[drakengard2] tracing %zu guest functions\n", kTracedCount);
}
