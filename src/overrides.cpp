// Drakengard 2 (SLUS-21373) game overrides.
//
// One hook changes how the game runs: the job thread's idle loop lets
// emulated time pass in larger steps (see "Waiting for a job" below;
// DRAKENGARD2_SPIN=1 turns it off). The rest are the hooks used to bring the
// game up, all of them off unless their environment variable is set.
// DRAKENGARD2_TRACE=1 wraps a handful of guest functions with logging so a
// phase of the boot can be followed without rebuilding the runtime with its
// (very slow) per-function tracing.

#include "ps2_runtime.h"
#include "game_overrides.h"
#include "runtime/ps2_memory.h"
#include "runtime/ee_scheduler.h"
#include "runtime/gs/gs_frontend.h"
#include "ps2x/iop/iop_types.h"

#include <algorithm>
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

    void apply(PS2Runtime &runtime)
    {
        if (!std::getenv("DRAKENGARD2_SPIN"))
            installJobWait(runtime);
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
