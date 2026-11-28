// DRAKENGARD2_THREADDUMP=<secs>: what the game's threads, the GS and the IOP
// are doing, printed every five emulated seconds from then on.
// DRAKENGARD2_GSLOG=1 with it writes what the GS was sent to work/gslog.txt,
// and DRAKENGARD2_PEEK=addr:words[,...] prints words of the game's memory.

#include "game.h"
#include "runtime/ee_scheduler.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/ps2_memory.h"
#include "ps2x/iop/iop_types.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    // DRAKENGARD2_THREADDUMP=<secs>: from that many emulated seconds after boot,
    // print EE threads, GS state/history and IOP stats every 5 emulated seconds.
    void startThreadDumper(PS2Runtime &runtime, int afterSeconds)
    {
        std::thread([&runtime, afterSeconds]
                    {
            static const char *kReasons[] = {"none", "sleep", "sema", "evflag", "vsync", "external", "mpeg"};
            auto waitUntilEmulated = [&](double seconds)
            {
                while (drakengard2::emulatedSeconds(runtime) < seconds)
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
            };
            waitUntilEmulated(afterSeconds);
            runtime.gs().setDebugHistoryPaused(false);
            for (double next = afterSeconds + 1.0;; next += 5.0)
            {
                waitUntilEmulated(next);
                std::fprintf(stderr, "[dump] emu=%.2fs\n", drakengard2::emulatedSeconds(runtime));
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
            } })
            .detach();
    }
}

void drakengard2::installThreadDump(PS2Runtime &runtime)
{
    if (const char *after = std::getenv("DRAKENGARD2_THREADDUMP"))
        startThreadDumper(runtime, std::atoi(after));
}
