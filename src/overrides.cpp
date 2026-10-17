// Drakengard 2 (SLUS-21373) game overrides.
//
// Two hooks change how the game runs, both of them where it waits by going
// round a loop: the job thread's idle loop and the movie player's wait for
// its clock let emulated time pass in larger steps (see "Waiting for a job"
// and "Waiting in a movie" below; DRAKENGARD2_SPIN=1 turns both off). The
// rest are the hooks used to bring the game up, all of them off unless their
// environment variable is set.
// DRAKENGARD2_TRACE=1 wraps a handful of guest functions with logging so a
// phase of the boot can be followed without rebuilding the runtime with its
// (very slow) per-function tracing.

#include "ps2_runtime.h"
#include "game_overrides.h"
#include "game_settings.h"
#include "bot.h"
#include "runtime/ps2_memory.h"
#include "runtime/ee_scheduler.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/ps2_settings.h"
#include "ps2x/iop/iop_types.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    constexpr uint32_t kEntryPoint = 0x00100008u;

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
    void installTraces(PS2Runtime &runtime, std::index_sequence<I...>)
    {
        ((runtime.hasFunction(kTraced[I].address)
              ? (g_original[I] = runtime.lookupFunction(kTraced[I].address),
                 (void)runtime.registerFunction(kTraced[I].address, &tracedCall<I>))
              : (void)0),
         ...);
    }

    // DRAKENGARD2_THREADDUMP=<secs>: from that many emulated seconds after boot,
    // print EE threads, GS state/history and IOP stats every 5 emulated seconds.
    void startThreadDumper(PS2Runtime &runtime, int afterSeconds)
    {
        std::thread([&runtime, afterSeconds]
                    {
            static const char *kReasons[] = {"none", "sleep", "sema", "evflag", "vsync", "external", "mpeg"};
            // Emulated seconds since boot (vblanks), like the runtime's test knobs.
            auto emulatedSeconds = [&runtime]
            { return static_cast<double>(runtime.eeScheduler().currentVSyncTick()) / 59.94; };
            auto waitUntilEmulated = [&](double seconds)
            {
                while (emulatedSeconds() < seconds)
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
            };
            waitUntilEmulated(afterSeconds);
            runtime.gs().setDebugHistoryPaused(false);
            for (double next = afterSeconds + 1.0;; next += 5.0)
            {
                waitUntilEmulated(next);
                std::fprintf(stderr, "[dump] emu=%.2fs\n", emulatedSeconds());
                const EeKernelSnapshot snap = runtime.eeScheduler().snapshot();
                std::fprintf(stderr, "[threads] running=%d cycle=%llu\n", snap.runningThreadId,
                             static_cast<unsigned long long>(snap.eeCycle));
                for (const EeThreadSnapshot &t : snap.threads)
                {
                    const unsigned reason = static_cast<unsigned>(t.waitReason);
                    std::fprintf(stderr, "[threads]   tid=%d status=%u wait=%s/%d pc=0x%x ra=0x%x entry=0x%x prio=%d\n",
                                 t.id, static_cast<unsigned>(t.status), reason < 7 ? kReasons[reason] : "?",
                                 t.waitId, t.pc, t.ra, t.entry, t.currentPriority);
                }
                for (const EeSemaphoreSnapshot &sema : snap.semaphores)
                    if (sema.waiters)
                        std::fprintf(stderr, "[threads]   sema %d count=%d/%d waiters=%u\n",
                                     sema.id, sema.count, sema.maxCount, sema.waiters);
                const GSRegisters &regs = runtime.memory().gs();
                std::fprintf(stderr, "[gs] pmode=0x%llx smode2=0x%llx dispfb1=0x%llx dispfb2=0x%llx display2=0x%llx\n",
                             (unsigned long long)regs.pmode, (unsigned long long)regs.smode2,
                             (unsigned long long)regs.dispfb1, (unsigned long long)regs.dispfb2,
                             (unsigned long long)regs.display2);
                // The ring only holds 512 events (less than one 3D frame), so poll
                // it for a while and merge by sequence number.
                std::vector<GSDebugHistoryEntry> history;
                {
                    uint64_t lastSeq = 0;
                    for (int poll = 0; poll < 400; ++poll)
                    {
                        auto chunk = runtime.gs().getDebugHistory();
                        std::sort(chunk.begin(), chunk.end(),
                                  [](const GSDebugHistoryEntry &a, const GSDebugHistoryEntry &b) { return a.seq < b.seq; });
                        for (const auto &e : chunk)
                        {
                            if (e.seq > lastSeq || history.empty())
                            {
                                history.push_back(e);
                                lastSeq = e.seq;
                            }
                        }
                        std::this_thread::sleep_for(std::chrono::microseconds(500));
                    }
                }
                std::map<unsigned, unsigned> primCounts;
                std::map<unsigned, unsigned> primVerts;
                for (const auto &e : history)
                    if (e.kind == GSDebugEventKind::Draw)
                    {
                        ++primCounts[static_cast<unsigned>(e.prim.type)];
                        primVerts[static_cast<unsigned>(e.prim.type)] += e.vertexCount;
                    }
                std::fprintf(stderr, "[gs] draws by prim type (0 pt,1 line,2 strip-line,3 tri,4 tri-strip,5 tri-fan,6 sprite):");
                for (const auto &[type, count] : primCounts)
                    std::fprintf(stderr, " %u:x%u(%u verts)", type, count, primVerts[type]);
                std::fprintf(stderr, "\n");
                unsigned draws = 0, shown = 0;
                for (auto it = history.rbegin(); it != history.rend(); ++it)
                {
                    if (it->kind != GSDebugEventKind::Draw)
                        continue;
                    ++draws;
                    if (shown++ < 24)
                        std::fprintf(stderr, "[gs]   draw prim=%u tme=%d abe=%d fbp=0x%x fbw=%u psm=0x%x fbmsk=0x%x zbp=0x%x zmsk=%d test=0x%llx verts=%u x=[%.0f,%.0f] y=[%.0f,%.0f] z=[%.0f,%.0f] a=[%u,%u] scis=%u-%u,%u-%u\n",
                                     (unsigned)it->prim.type, it->prim.tme, it->prim.abe, it->frame.fbp, it->frame.fbw,
                                     it->frame.psm, it->frame.fbmsk, it->zbuf.zbp, it->zbuf.zmask,
                                     (unsigned long long)it->test, it->vertexCount, it->xMin, it->xMax, it->yMin, it->yMax,
                                     it->zMin, it->zMax, it->aMin, it->aMax,
                                     it->scissor.x0, it->scissor.x1, it->scissor.y0, it->scissor.y1);
                }
                unsigned kinds[5] = {};
                for (const auto &e : history)
                    if (static_cast<unsigned>(e.kind) < 5)
                        ++kinds[static_cast<unsigned>(e.kind)];
                std::fprintf(stderr, "[gs] %u draws in history (%zu events: gif=%u reg=%u draw=%u xfer=%u present=%u)\n",
                             draws, history.size(), kinds[0], kinds[1], kinds[2], kinds[3], kinds[4]);
                // DRAKENGARD2_GSLOG=1: the history, event by event, to
                // work/gslog.txt: every register with what was written to
                // it, every transfer and what was shown. The history is a
                // short ring read while the game runs, so the log has gaps
                // (the sequence numbers show them); it is a few frames long.
                if (std::getenv("DRAKENGARD2_GSLOG"))
                {
                    FILE *out = !history.empty() ? std::fopen("work/gslog.txt", "w") : nullptr;
                    for (size_t i = 0; out && i < history.size(); ++i)
                    {
                        const GSDebugHistoryEntry &e = history[i];
                        std::fprintf(out, "%llu ", (unsigned long long)e.seq);
                        switch (e.kind)
                        {
                        case GSDebugEventKind::GifTag:
                            std::fprintf(out, "tag flg=%u nreg=%u nloop=%u bytes=%u\n", e.gifFlg, e.gifNreg, e.gifNloop, e.gifSizeBytes);
                            break;
                        case GSDebugEventKind::Register:
                            std::fprintf(out, "reg %02x = %016llx\n", e.reg, (unsigned long long)e.regValue);
                            break;
                        case GSDebugEventKind::Draw:
                            std::fprintf(out, "draw prim=%u verts=%u fbp=0x%x tbp=0x%x x=[%.1f,%.1f] y=[%.1f,%.1f]\n",
                                         (unsigned)e.prim.type, e.vertexCount, e.frame.fbp, (unsigned)e.tex0.tbp0,
                                         e.xMin, e.xMax, e.yMin, e.yMax);
                            break;
                        case GSDebugEventKind::Transfer:
                            std::fprintf(out, "xfer dir=%u sbp=0x%x sbw=%u spsm=0x%x (%u,%u) -> dbp=0x%x dbw=%u dpsm=0x%x (%u,%u) %ux%u pixels=%u\n",
                                         e.trxdir, e.bitbltbuf.sbp, e.bitbltbuf.sbw, e.bitbltbuf.spsm, e.trxpos.ssax, e.trxpos.ssay,
                                         e.bitbltbuf.dbp, e.bitbltbuf.dbw, e.bitbltbuf.dpsm, e.trxpos.dsax, e.trxpos.dsay,
                                         e.trxreg.rrw, e.trxreg.rrh, e.transferPixels);
                            break;
                        case GSDebugEventKind::Present:
                            std::fprintf(out, "present display fbp=0x%x source fbp=0x%x %ux%u preferred=%d\n",
                                         e.displayFbp, e.sourceFbp, e.width, e.height, e.usedPreferred ? 1 : 0);
                            break;
                        }
                    }
                    if (out)
                    {
                        std::fclose(out);
                        std::fprintf(stderr, "[gs] work/gslog.txt: %zu events\n", history.size());
                    }
                }
                // Histogram of GS register writes and GIF tag shapes in the history:
                // shows what kind of packets arrive (e.g. XYZ2 kicks vs XYZ3/ADC no-kick).
                std::map<unsigned, unsigned> regCounts;
                std::map<std::string, unsigned> tagShapes;
                unsigned adcSet = 0, xyzWrites = 0;
                for (const auto &e : history)
                {
                    if (e.kind == GSDebugEventKind::Register)
                    {
                        ++regCounts[e.reg];
                        if (e.reg == 0x04 || e.reg == 0x05) // XYZF2 / XYZ2
                        {
                            ++xyzWrites;
                        }
                        if (e.reg == 0x0c || e.reg == 0x0d) // XYZF3 / XYZ3: no drawing kick
                        {
                            ++adcSet;
                        }
                    }
                    else if (e.kind == GSDebugEventKind::GifTag)
                    {
                        char shape[48];
                        std::snprintf(shape, sizeof(shape), "flg=%u nreg=%u nloop=%u", e.gifFlg, e.gifNreg, e.gifNloop);
                        ++tagShapes[shape];
                    }
                }
                std::fprintf(stderr, "[gs] reg writes:");
                for (const auto &[reg, count] : regCounts)
                    std::fprintf(stderr, " 0x%02x x%u", reg, count);
                std::fprintf(stderr, "  (kick XYZ2/XYZF2=%u, no-kick XYZ3/XYZF3=%u)\n", xyzWrites, adcSet);
                std::vector<std::pair<unsigned, std::string>> shapes;
                for (const auto &[shape, count] : tagShapes)
                    shapes.emplace_back(count, shape);
                std::sort(shapes.rbegin(), shapes.rend());
                for (size_t i = 0; i < shapes.size() && i < 14; ++i)
                    std::fprintf(stderr, "[gs]   tag %s x%u\n", shapes[i].second.c_str(), shapes[i].first);
                {
                    // Where do the non-sprite draws land? Screen space is the GS
                    // window (XYOFFSET.. +640x448 here); count on/off-screen and depth.
                    unsigned total = 0, flatMaxZ = 0, onScreen = 0, tiny = 0, hugeCoords = 0;
                    float gxMin = 1e9f, gxMax = -1e9f, gyMin = 1e9f, gyMax = -1e9f;
                    double gzMin = 1e18, gzMax = -1e18;
                    for (const auto &e : history)
                    {
                        if (e.kind != GSDebugEventKind::Draw || static_cast<unsigned>(e.prim.type) == 6u)
                            continue;
                        ++total;
                        if (e.zMin == e.zMax && e.zMax >= 65535.0)
                            ++flatMaxZ;
                        if ((e.xMax - e.xMin) <= 32.0f && (e.yMax - e.yMin) <= 32.0f)
                            ++tiny;
                        if (e.xMax < 0.0f || e.xMin > 4096.0f || e.yMax < 0.0f || e.yMin > 4096.0f)
                            ++hugeCoords;
                        if (e.xMax >= 1728.0f && e.xMin <= 2368.0f && e.yMax >= 1824.0f && e.yMin <= 2272.0f)
                            ++onScreen;
                        gxMin = std::min(gxMin, e.xMin); gxMax = std::max(gxMax, e.xMax);
                        gyMin = std::min(gyMin, e.yMin); gyMax = std::max(gyMax, e.yMax);
                        gzMin = std::min(gzMin, e.zMin); gzMax = std::max(gzMax, e.zMax);
                    }
                    std::fprintf(stderr, "[gs] 3d draws: total=%u flat-at-max-z=%u tiny(<=32px)=%u overlapping-screen=%u out-of-range=%u x=[%.0f,%.0f] y=[%.0f,%.0f] z=[%.0f,%.0f]\n",
                                 total, flatMaxZ, tiny, onScreen, hugeCoords, gxMin, gxMax, gyMin, gyMax, gzMin, gzMax);
                    // The draws that cover the most of the screen: what a mostly
                    // wrong picture is made of.
                    std::vector<std::pair<float, const GSDebugHistoryEntry *>> byArea;
                    for (const auto &e : history)
                    {
                        if (e.kind != GSDebugEventKind::Draw || static_cast<unsigned>(e.prim.type) == 6u)
                            continue;
                        const float w = std::min(e.xMax, 2368.0f) - std::max(e.xMin, 1728.0f);
                        const float h = std::min(e.yMax, 2272.0f) - std::max(e.yMin, 1824.0f);
                        if (w > 0.0f && h > 0.0f)
                            byArea.emplace_back(w * h, &e);
                    }
                    std::sort(byArea.begin(), byArea.end(), [](const auto &l, const auto &r) { return l.first > r.first; });
                    for (size_t i = 0; i < byArea.size() && i < 24; ++i)
                    {
                        const GSDebugHistoryEntry &e = *byArea[i].second;
                        std::fprintf(stderr, "[gs]   big 3d draw #%llu %2.0f%% of screen prim=%u iip=%d tme=%d fge=%d abe=%d tbp=0x%x psm=0x%x tfx=%u test=0x%llx alpha=0x%llx x=[%.0f,%.0f] y=[%.0f,%.0f] z=[%.0f,%.0f] a=[%u,%u]\n",
                                     (unsigned long long)e.seq, byArea[i].first * 100.0f / (640.0f * 448.0f),
                                     (unsigned)e.prim.type, e.prim.iip, e.prim.tme, e.prim.fge, e.prim.abe,
                                     (unsigned)e.tex0.tbp0, (unsigned)e.tex0.psm, (unsigned)e.tex0.tfx,
                                     (unsigned long long)e.test, (unsigned long long)e.alpha,
                                     e.xMin - 1728.0f, e.xMax - 1728.0f, e.yMin - 1824.0f, e.yMax - 1824.0f, e.zMin, e.zMax, e.aMin, e.aMax);
                    }
                }
                unsigned triShown = 100;
                for (const auto &e : history)
                    if (e.kind == GSDebugEventKind::Draw && static_cast<unsigned>(e.prim.type) != 6u && triShown++ < 10)
                        std::fprintf(stderr, "[gs]   3d draw prim=%u tme=%d abe=%d fbp=0x%x zbp=0x%x zmsk=%d test=0x%llx verts=%u x=[%.0f,%.0f] y=[%.0f,%.0f] z=[%.0f,%.0f] scis=%u-%u,%u-%u\n",
                                     (unsigned)e.prim.type, e.prim.tme, e.prim.abe, e.frame.fbp, e.zbuf.zbp, e.zbuf.zmask,
                                     (unsigned long long)e.test, e.vertexCount, e.xMin, e.xMax, e.yMin, e.yMax, e.zMin, e.zMax,
                                     e.scissor.x0, e.scissor.x1, e.scissor.y0, e.scissor.y1);
                // DRAKENGARD2_PEEK=addr:words[,addr:words...] dumps guest RAM (hex words).
                if (const char *peek = std::getenv("DRAKENGARD2_PEEK"))
                {
                    std::string spec = peek;
                    size_t pos = 0;
                    while (pos < spec.size())
                    {
                        size_t end = spec.find(',', pos);
                        if (end == std::string::npos)
                            end = spec.size();
                        const std::string item = spec.substr(pos, end - pos);
                        const uint32_t addr = static_cast<uint32_t>(std::strtoul(item.c_str(), nullptr, 16));
                        const size_t colon = item.find(':');
                        const uint32_t words = colon == std::string::npos ? 4u : static_cast<uint32_t>(std::atoi(item.c_str() + colon + 1));
                        for (uint32_t w = 0; w < words; w += 8)
                        {
                            std::fprintf(stderr, "[peek] %08x:", addr + w * 4);
                            for (uint32_t k = w; k < words && k < w + 8; ++k)
                                std::fprintf(stderr, " %08x", runtime.memory().read32(addr + k * 4));
                            std::fprintf(stderr, "\n");
                        }
                        pos = end + 1;
                    }
                }
                const ps2x::iop::DebugSnapshot iop = runtime.iopDebugSnapshot();
                std::fprintf(stderr, "[iop] cycles=%llu insns=%llu modules=%u threads=%u rpcServers=%u\n",
                             (unsigned long long)iop.emulatorCycles, (unsigned long long)iop.emulatorInstructions,
                             iop.emulatorLoadedModules, iop.emulatorThreads, iop.emulatorRpcServers);
                for (const auto &line : iop.diagnostics)
                    std::fprintf(stderr, "[iop]   %s\n", line.c_str());
                (void)next;
            } })
            .detach();
    }

    // --- Waiting for the vertical blank -------------------------------------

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
                         static_cast<double>(runtime->eeScheduler().currentVSyncTick()) / 59.94, pc, a0, a1, caller,
                         GPR_U32(ctx, 2), calls);
    }

    void installScriptTrace(PS2Runtime &runtime, const char *ranges)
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

    // DRAKENGARD2_RAMDUMP=<secs>[,<secs>...]: write the EE's memory to
    // work/ram_<secs>.bin when the emulated clock gets there, for comparing
    // two moments offline (tools/ram_diff.py). Taken from another thread
    // while the game runs, so a dump is not of one instant.
    void startRamDumps(PS2Runtime &runtime, const char *spec)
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

    // DRAKENGARD2_STRIPS=1: the game copies whole pictures as columns of
    // sprites (a frame to the display buffer, a movie frame to the screen)
    // through two helpers that are handed a table of corners: FUN_00101c10
    // (opaque) and FUN_00101ccc (blended).
    // Print each different table once: who asked, the texture, the blend,
    // and the corners of its first and last strip with their sixteenths.
    // The helpers and their arguments are Drakengard's 0x124710 and
    // 0x1247CC, instruction for instruction.
    constexpr uint32_t kStripsOpaque = 0x00101C10u;
    constexpr uint32_t kStripsBlended = 0x00101CCCu;
    PS2Runtime::RecompiledFunction g_stripsOpaque = nullptr;
    PS2Runtime::RecompiledFunction g_stripsBlended = nullptr;

    void logStrips(const uint8_t *rdram, PS2Runtime *runtime, bool blended, uint32_t caller, uint32_t table,
                   uint32_t count, uint64_t tex0, uint64_t alpha, uint64_t rgbaq)
    {
        if (count == 0u || count > 64u)
            return;
        // A strip is four doublewords: UV, XYZ2, UV, XYZ2.
        uint64_t first[4] = {}, last[4] = {};
        std::memcpy(first, rdram + (table & PS2_RAM_MASK), sizeof(first));
        std::memcpy(last, rdram + ((table + (count - 1u) * 32u) & PS2_RAM_MASK), sizeof(last));
        static std::map<std::vector<uint64_t>, unsigned> seen;
        const std::vector<uint64_t> key{caller, blended ? 1u : 0u, count, tex0, alpha, first[0], first[1], first[2], first[3]};
        if (seen[key]++ != 0u)
            return;
        const auto part = [](uint64_t word, unsigned shift)
        { return static_cast<double>((word >> shift) & 0xFFFFu) / 16.0; };
        const auto corners = [&part](const char *name, const uint64_t *strip)
        {
            // In pixels and texels, then the words themselves: a corner
            // above or left of the offset wraps round in its sixteen bits.
            std::fprintf(stderr, " | %s uv (%g, %g)-(%g, %g) xy (%g, %g)-(%g, %g) words %llx %llx %llx %llx", name,
                         part(strip[0], 0), part(strip[0], 16), part(strip[2], 0), part(strip[2], 16),
                         part(strip[1], 0), part(strip[1], 16), part(strip[3], 0), part(strip[3], 16),
                         (unsigned long long)strip[0], (unsigned long long)strip[1], (unsigned long long)strip[2],
                         (unsigned long long)strip[3]);
        };
        std::fprintf(stderr, "[strips] t=%.2fs %s x%u from %08x tex0=%016llx (tbp=0x%x tbw=%u psm=0x%x %ux%u) alpha=%016llx rgbaq=%08x",
                     static_cast<double>(runtime->eeScheduler().currentVSyncTick()) / 59.94, blended ? "blended" : "opaque",
                     count, caller, (unsigned long long)tex0, static_cast<unsigned>(tex0 & 0x3FFFu),
                     static_cast<unsigned>((tex0 >> 14) & 0x3Fu), static_cast<unsigned>((tex0 >> 20) & 0x3Fu),
                     1u << ((tex0 >> 26) & 0xFu), 1u << ((tex0 >> 30) & 0xFu), (unsigned long long)alpha,
                     static_cast<unsigned>(rgbaq));
        corners("first", first);
        if (count > 1u)
            corners("last", last);
        std::fprintf(stderr, "\n");
    }

    void stripsOpaque(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        // (packet, context flag, RGBAQ, TEX0, table in t0, count in t1)
        if (ctx->pc == kStripsOpaque)
            logStrips(rdram, runtime, false, GPR_U32(ctx, 31), GPR_U32(ctx, 8), GPR_U32(ctx, 9), GPR_U64(ctx, 7), 0u,
                      GPR_U64(ctx, 6));
        g_stripsOpaque(rdram, ctx, runtime);
    }

    void stripsBlended(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        // (packet, context flag, RGBAQ, ALPHA, TEX0 in t0, table in t1, count in t2)
        if (ctx->pc == kStripsBlended)
            logStrips(rdram, runtime, true, GPR_U32(ctx, 31), GPR_U32(ctx, 9), GPR_U32(ctx, 10), GPR_U64(ctx, 8),
                      GPR_U64(ctx, 7), GPR_U64(ctx, 6));
        g_stripsBlended(rdram, ctx, runtime);
    }

    void installStripsLog(PS2Runtime &runtime)
    {
        if (!runtime.hasFunction(kStripsOpaque) || !runtime.hasFunction(kStripsBlended))
            return;
        g_stripsOpaque = runtime.lookupFunction(kStripsOpaque);
        g_stripsBlended = runtime.lookupFunction(kStripsBlended);
        runtime.registerFunction(kStripsOpaque, &stripsOpaque);
        runtime.registerFunction(kStripsBlended, &stripsBlended);
    }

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

    void installJobWait(PS2Runtime &runtime)
    {
        if (!runtime.hasFunction(kJobLoop))
            return;
        g_jobLoop = runtime.lookupFunction(kJobLoop);
        runtime.registerFunction(kJobLoop, &jobLoop);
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

    void installMovieWait(PS2Runtime &runtime)
    {
        if (!runtime.hasFunction(kTimerCount))
            return;
        g_timerCount = runtime.lookupFunction(kTimerCount);
        runtime.registerFunction(kTimerCount, &timerCount);
    }

    // ---- The view ---------------------------------------------------------
    // The game builds every projection with libvu0's sceVu0ViewScreenMatrix
    // (0x382BE8 here): matrix in a0, then in the float registers the
    // distance to the screen (f12), the aspect in x and y (f13, f14), the
    // screen's centre (f15, f16), the depth range (f17, f18) and the near
    // plane (f19); the far plane is on the stack.
    //
    // DRAKENGARD2_VIEW_LOG=1: print each different set of them, with who
    // asked, and each change of the picture's shape.
    //
    // A scene's camera is a block of numbers (0x4CF400 in play) that
    // FUN_002a10a4 turns into what the scene is drawn and culled by:
    //   +0x40, +0x44  the picture's size in pixels (integers)
    //   +0x48         a scale
    //   +0x54         the distance to the screen, 1
    //   +0x58, +0x5C  the size of the screen at that distance
    //   +0x78, +0x7C  the angles of view up and across, made here: twice
    //                 the arc tangent of half the screen's size (over the
    //                 scale) over the distance
    //   +0x80..+0xC0  the planes that bound the view, made from the angles
    //                 by FUN_002a0e54, the last thing FUN_002a10a4 calls
    // and the matrix at +0x00 is sceVu0ViewScreenMatrix's, with the aspect
    // in x the picture's width over the screen's (times the scale), 710.4
    // in play, and the same in y.
    //
    // A picture wider than 4:3 ("aspect" in the settings file's [display],
    // unless its "widescreen" is off; or DRAKENGARD2_WIDESCREEN=1 or a
    // ratio, "16:9", "21:9", and 0 for never): the scene is made for a
    // picture that wide. The screen's width (+0x58) is made that many times
    // its height before FUN_002a10a4 reads it. The aspect in x shrinks by as
    // much, so more is seen to the sides and what is seen comes out squeezed
    // into the same 640 pixels, to be shown stretched back out (the
    // runtime's presentation aspect); and the angle across and the planes
    // are the wider screen's, so that nothing at the sides is left out.
    //
    // The number is changed where the game keeps it, and not in what
    // FUN_002a10a4 builds from it, because others read it as well:
    // FUN_0028f0e0 copies the camera into the block at gp-0x14B4 with
    // aspects it works out again (+0x108, +0x10C), and FUN_0028f348 makes a
    // matrix from one over them.
    //
    // What is drawn goes through a second block, the view (0x560E80), which
    // takes the camera's matrices and keeps numbers of its own: the
    // picture's width and height in pixels (+0x114, +0x118: 640, 480) and
    // the distance to the screen in the same pixels (+0x11C, 710.4).
    // FUN_002d2b3c is given the angle up (to +0x108) and makes the one
    // across (+0x104) from it and the width over the height: the angles
    // polygons are cut off by at the picture's edges. The width, height and
    // distance go on to the camera things are drawn with (0x532080, +0x240
    // on), which decides by them what of an open place's ground is in view
    // at all. So the width is the number that is changed, to as many times
    // 640 as the picture is wider, before FUN_002d2b3c reads it: with only
    // the angle across corrected, the rooms of the tutorial were whole and
    // the royal duel's arena lost squares of its ground at both sides.
    // FUN_002e20d0 calls FUN_002d2b3c for every frame a scene is drawn in,
    // and nothing calls it for a menu, a movie or a screen of text.
    //
    // A wider field of view ("fov" in [display], in percent, or
    // DRAKENGARD2_FOV) is the same done in both directions: the camera's
    // screen made that many times as wide and as high, so that a fifth more
    // is seen across and up at 120, with the view's picture made as much
    // larger for what is culled. Only a camera whose screen is the game's
    // own 4:3 is changed, as for the wider view.
    constexpr uint32_t kViewScreenMatrix = 0x00382BE8u;
    constexpr uint32_t kSceneCamera = 0x002A10A4u;
    constexpr uint32_t kViewAngles = 0x002D2B3Cu;
    PS2Runtime::RecompiledFunction g_viewScreenMatrix = nullptr;
    PS2Runtime::RecompiledFunction g_sceneCamera = nullptr;
    PS2Runtime::RecompiledFunction g_viewAngles = nullptr;
    // Width over height, 0 for the game's own: what is asked for, and what
    // the scene's camera was last built for. (They differ while a prompt
    // or speech holds a scene still and the setting is changed: the camera
    // is not built again until the scene moves, and until then the rest
    // goes by what it was built for.)
    std::atomic<float> g_wideAspect{0.0f};
    std::atomic<float> g_sceneAspect{0.0f};
    // How many times the game's view across and up: 1 is its own. What the
    // camera was last built for goes to the view, as the aspect does.
    std::atomic<float> g_fov{1.0f};
    std::atomic<float> g_sceneFov{1.0f};
    // The vertical blank in which a scene was last set up for drawing.
    std::atomic<int64_t> g_sceneTick{-100000};
    constexpr int64_t kSceneLingers = 12; // vertical blanks without a scene before the picture is 4:3 again

    void viewScreenMatrix(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kViewScreenMatrix)
        {
            static const bool log = std::getenv("DRAKENGARD2_VIEW_LOG") != nullptr;
            if (log)
            {
                static std::map<std::array<uint32_t, 9>, unsigned> seen;
                std::array<uint32_t, 9> key{};
                key[0] = GPR_U32(ctx, 31);
                for (int i = 0; i < 8; ++i)
                    std::memcpy(&key[1 + i], &ctx->f[12 + i], sizeof(uint32_t));
                if (seen[key]++ == 0u && seen.size() < 400u)
                    std::fprintf(stderr,
                                 "[view] t=%.2fs from %08x into %08x: scrz=%g ax=%g ay=%g centre=(%g, %g) z=%g..%g near=%g\n",
                                 static_cast<double>(runtime->eeScheduler().currentVSyncTick()) / 59.94, key[0], GPR_U32(ctx, 4),
                                 ctx->f[12], ctx->f[13], ctx->f[14], ctx->f[15], ctx->f[16], ctx->f[17], ctx->f[18], ctx->f[19]);
            }
        }
        g_viewScreenMatrix(rdram, ctx, runtime);
    }

    // A screen's size as the game made it and as it was changed here, to
    // tell the game's own numbers from what was put in their place: the
    // width (0 for a screen that is not 4:3, which is left alone) and the
    // height, and what replaced them (0 while the game's are there). Kept
    // for each block, so that two cameras built in turn do not take each
    // other's numbers for their own.
    struct ScreenKept
    {
        float own = 0.0f, ownHeight = 0.0f;
        float put = 0.0f, putHeight = 0.0f;
    };

    // Makes the screen whose width and height are the floats at these
    // addresses `across` times as wide and `up` times as high as the game
    // made it, when that is 4:3. Returns whether it is.
    bool widenScreen(uint8_t *rdram, uint32_t widthAt, uint32_t heightAt, ScreenKept &kept, float across, float up)
    {
        float width = 0.0f, height = 0.0f;
        std::memcpy(&width, rdram + (widthAt & PS2_RAM_MASK), sizeof(width));
        std::memcpy(&height, rdram + (heightAt & PS2_RAM_MASK), sizeof(height));
        if (!(height > 0.0f) || !std::isfinite(width) || !std::isfinite(height))
            return false;
        if (!(kept.putHeight > 0.0f && height == kept.putHeight))
        {
            kept.putHeight = 0.0f;
            kept.ownHeight = height;
        }
        if (!(kept.put > 0.0f && width == kept.put))
        {
            kept.put = 0.0f;
            kept.own = std::fabs(width / kept.ownHeight - 4.0f / 3.0f) < 0.01f ? width : 0.0f;
        }
        if (kept.own <= 0.0f)
            return false;
        // (With nothing to change, the game's numbers are not touched, or
        // are put back to the bit.)
        const float wanted = kept.own * across, wantedHeight = kept.ownHeight * up;
        if (wanted != width)
            std::memcpy(rdram + (widthAt & PS2_RAM_MASK), &wanted, sizeof(wanted));
        if (wantedHeight != height)
            std::memcpy(rdram + (heightAt & PS2_RAM_MASK), &wantedHeight, sizeof(wantedHeight));
        kept.put = wanted != kept.own ? wanted : 0.0f;
        kept.putHeight = wantedHeight != kept.ownHeight ? wantedHeight : 0.0f;
        return true;
    }

    void sceneCamera(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kSceneCamera)
        {
            const uint32_t camera = GPR_U32(ctx, 4);
            static std::map<uint32_t, ScreenKept> kept;
            const float wideAspect = g_wideAspect.load(std::memory_order_relaxed);
            const float fov = g_fov.load(std::memory_order_relaxed);
            const float across = (wideAspect > 0.0f ? wideAspect * 0.75f : 1.0f) * fov;
            const bool built = widenScreen(rdram, camera + 0x58u, camera + 0x5Cu, kept[camera], across, fov);
            g_sceneAspect.store(built && wideAspect > 0.0f ? wideAspect : 0.0f, std::memory_order_relaxed);
            g_sceneFov.store(built ? fov : 1.0f, std::memory_order_relaxed);
        }
        g_sceneCamera(rdram, ctx, runtime);
    }

    void viewAngles(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kViewAngles)
        {
            // (One call by itself is no scene: the game makes one as it starts.)
            static int64_t last = -100000;
            const int64_t now = static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick());
            if (now - last <= kSceneLingers)
                g_sceneTick.store(now, std::memory_order_relaxed);
            last = now;

            // The view's picture is made as wide (and with a wider field
            // of view as high) as the camera's screen was, the same way.
            const uint32_t view = GPR_U32(ctx, 4);
            static std::map<uint32_t, ScreenKept> kept;
            const float wideAspect = g_sceneAspect.load(std::memory_order_relaxed);
            const float fov = g_sceneFov.load(std::memory_order_relaxed);
            widenScreen(rdram, view + 0x114u, view + 0x118u, kept[view], (wideAspect > 0.0f ? wideAspect * 0.75f : 1.0f) * fov,
                        fov);
            static const bool log = std::getenv("DRAKENGARD2_VIEW_LOG") != nullptr;
            if (log)
            {
                static std::array<uint32_t, 4> last{};
                std::array<uint32_t, 4> now{};
                std::memcpy(now.data(), rdram + ((view + 0x114u) & PS2_RAM_MASK), 12u);
                std::memcpy(&now[3], &ctx->f[12], sizeof(uint32_t));
                if (now != last)
                {
                    last = now;
                    float f[4];
                    std::memcpy(f, now.data(), sizeof(f));
                    std::fprintf(stderr, "[view] t=%.2fs view %08x: %g by %g at %g, angle up %g\n",
                                 static_cast<double>(runtime->eeScheduler().currentVSyncTick()) / 59.94, view, f[0], f[1], f[2], f[3]);
                }
            }
        }
        g_viewAngles(rdram, ctx, runtime);
    }

    // With a wider view only the scenes are drawn for the wider picture:
    // the movies, the menus and the screens of text are still 4:3, and are
    // shown that way. A scene is on while its view is being set up
    // (FUN_002d2b3c above), which the game does for every frame it draws one
    // in: also under speech and the tutorial's prompts, when the camera
    // rests and FUN_002a10a4 is not called.
    //
    // What the game draws flat over a scene (the gauges, the map, text) is
    // still laid out for 4:3 and would be shown stretched with the scene;
    // the GS draws it narrower by as much (ps2x::setFlatLayer). "hud =
    // stretch" in the settings file's [display], or DRAKENGARD2_HUD=stretch,
    // leaves it as the game sends it.
    //
    // The job runs once a vertical blank, from the game's own handler of it
    // (FUN_001d34b0).
    constexpr uint32_t kVblankHandler = 0x001D34B0u;
    PS2Runtime::RecompiledFunction g_vblankHandler = nullptr;
    std::atomic<bool> g_hudNarrow{true};

    void wideJob(int64_t tick)
    {
        const float wideAspect = g_sceneAspect.load(std::memory_order_relaxed);
        // 0 the game's own shape (and not ours to set), 1 a scene, 2 the rest.
        static int shown = 0;
        static float shownAspect = 0.0f;
        static bool shownNarrow = false;
        if (wideAspect <= 0.0f && g_wideAspect.load(std::memory_order_relaxed) <= 0.0f)
        {
            if (shown != 0)
            {
                // As [display] aspect has it.
                float across = 0.0f, up = 0.0f;
                const bool numbered = ps2x::settingPair("PS2X_ASPECT", "display.aspect", across, up);
                ps2x::setPresentationAspect(numbered ? across / up : 0.0f);
                ps2x::setFlatLayer(ps2x::FlatLayer{});
                shown = 0;
            }
            return;
        }
        const bool wide = wideAspect > 0.0f && tick - g_sceneTick.load(std::memory_order_relaxed) <= kSceneLingers;
        const bool narrow = wide && g_hudNarrow.load(std::memory_order_relaxed);
        const int now = wide ? 1 : 2;
        if (now == shown && wideAspect == shownAspect && narrow == shownNarrow)
            return;
        shown = now;
        shownAspect = wideAspect;
        shownNarrow = narrow;
        static const bool log = std::getenv("DRAKENGARD2_VIEW_LOG") != nullptr;
        if (log)
            std::fprintf(stderr, "[view] t=%.2fs the picture is %s\n", static_cast<double>(tick) / 59.94,
                         wide ? "the wider one" : "4:3");
        ps2x::setPresentationAspect(wide ? wideAspect : 4.0f / 3.0f);
        ps2x::FlatLayer flat;
        flat.narrow = narrow ? (4.0f / 3.0f) / wideAspect : 1.0f;
        // Text is drawn from the texture at block 16377, as in Drakengard.
        flat.text = 16377u;
        // A button in a line of text is drawn before the text, by itself.
        flat.pictures = 1u;
        // The clusters in the corners keep to their sides of the picture:
        // the gauges and their ornament bottom left, the map top right, the
        // weapon's emblem (in a scene with speech, the speaker's portrait,
        // and under a prompt its button) bottom right, the buttons a scene
        // with speech shows top left.
        // (The map and the emblem hang a few pixels over the frame, the
        // map 8 above it and the emblem 2 to its right: the boxes reach
        // past the edges for them. A portrait starts at 380 across and 224
        // down.)
        flat.sides[0] = {-32.0f, 330.0f, 300.0f, 512.0f, -1};
        flat.sides[1] = {470.0f, -32.0f, 672.0f, 170.0f, 1};
        flat.sides[2] = {370.0f, 200.0f, 672.0f, 512.0f, 1};
        flat.sides[3] = {-32.0f, -32.0f, 330.0f, 60.0f, -1};
        ps2x::setFlatLayer(flat);
    }

    void vblankHandler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kVblankHandler)
        {
            static int64_t last = -1;
            const int64_t tick = static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick());
            if (tick != last)
            {
                last = tick;
                wideJob(tick);
                drakengard2::botTick(rdram, runtime, tick, tick - g_sceneTick.load(std::memory_order_relaxed) <= kSceneLingers);
            }
        }
        g_vblankHandler(rdram, ctx, runtime);
    }

    void installView(PS2Runtime &runtime)
    {
        if (const char *wide = std::getenv("DRAKENGARD2_WIDESCREEN"))
        {
            float across = 16.0f, up = 9.0f;
            if (std::sscanf(wide, "%f:%f", &across, &up) < 2)
                across = 16.0f, up = 9.0f;
            if (across > 0.0f && up > 0.0f && std::strcmp(wide, "0") != 0)
                g_wideAspect = across / up;
        }
        else if (ps2x::settingOn(nullptr, "display.widescreen", true))
        {
            // The settings file: a picture wider than 4:3 shows more,
            // unless it says to stretch the old one.
            float across = 0.0f, up = 0.0f;
            if (ps2x::settingPair("PS2X_ASPECT", "display.aspect", across, up) && across / up > 4.0f / 3.0f + 0.01f)
                g_wideAspect = across / up;
        }
        if (const char *hud = ps2x::setting("DRAKENGARD2_HUD", "display.hud"))
            g_hudNarrow = std::strcmp(hud, "stretch") != 0;
        if (const char *fov = ps2x::setting("DRAKENGARD2_FOV", "display.fov"))
            drakengard2::setFieldOfView(static_cast<float>(std::atof(fov)));

        if (!runtime.hasFunction(kViewScreenMatrix) || !runtime.hasFunction(kSceneCamera) ||
            !runtime.hasFunction(kViewAngles) || !runtime.hasFunction(kVblankHandler))
            return;
        g_viewAngles = runtime.lookupFunction(kViewAngles);
        runtime.registerFunction(kViewAngles, &viewAngles);
        g_viewScreenMatrix = runtime.lookupFunction(kViewScreenMatrix);
        runtime.registerFunction(kViewScreenMatrix, &viewScreenMatrix);
        g_sceneCamera = runtime.lookupFunction(kSceneCamera);
        runtime.registerFunction(kSceneCamera, &sceneCamera);
        g_vblankHandler = runtime.lookupFunction(kVblankHandler);
        runtime.registerFunction(kVblankHandler, &vblankHandler);
    }

    void apply(PS2Runtime &runtime)
    {
        installView(runtime);
        // (DRAKENGARD2_SPIN=0 is the same as not set.)
        const char *spin = std::getenv("DRAKENGARD2_SPIN");
        if (!spin || !*spin || *spin == '0')
        {
            installJobWait(runtime);
            installMovieWait(runtime);
        }
        if (std::getenv("DRAKENGARD2_STRIPS"))
            installStripsLog(runtime);
        if (const char *dumps = std::getenv("DRAKENGARD2_RAMDUMP"))
            startRamDumps(runtime, dumps);
        if (const char *range = std::getenv("DRAKENGARD2_SCRIPT"))
            installScriptTrace(runtime, range);
        if (const char *dump = std::getenv("DRAKENGARD2_THREADDUMP"))
            startThreadDumper(runtime, std::atoi(dump));
        const char *trace = std::getenv("DRAKENGARD2_TRACE");
        if ((trace && trace[0] == '1') || std::getenv("DRAKENGARD2_DMADUMP_AFTER"))
        {
            installTraces(runtime, std::make_index_sequence<kTracedCount>{});
            std::fprintf(stderr, "[drakengard2] tracing %zu guest functions\n", kTracedCount);
        }
    }
}

PS2_REGISTER_GAME_OVERRIDE("Drakengard 2 (USA)", "SLUS_213.73", kEntryPoint, 0u, apply)

// src/game_settings.h
namespace drakengard2
{
    float wideAspect() { return g_wideAspect.load(std::memory_order_relaxed); }
    void setWideAspect(float widthOverHeight)
    {
        g_wideAspect.store(widthOverHeight > 4.0f / 3.0f + 0.01f ? widthOverHeight : 0.0f, std::memory_order_relaxed);
    }
    bool hudFit() { return g_hudNarrow.load(std::memory_order_relaxed); }
    void setHudFit(bool fit) { g_hudNarrow.store(fit, std::memory_order_relaxed); }
    float fieldOfView() { return g_fov.load(std::memory_order_relaxed) * 100.0f; }
    void setFieldOfView(float percent)
    {
        g_fov.store(std::isfinite(percent) && percent > 0.0f ? std::clamp(percent, 50.0f, 200.0f) / 100.0f : 1.0f,
                    std::memory_order_relaxed);
    }
}
