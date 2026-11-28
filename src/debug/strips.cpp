// The pictures the game copies as columns of sprites, logged: see
// DRAKENGARD2_STRIPS below.

#include "game.h"
#include "runtime/ee_scheduler.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace
{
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
                     drakengard2::emulatedSeconds(*runtime), blended ? "blended" : "opaque",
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
}

void drakengard2::installStripsLog(PS2Runtime &runtime)
{
    if (!std::getenv("DRAKENGARD2_STRIPS") || !runtime.hasFunction(kStripsOpaque) || !runtime.hasFunction(kStripsBlended))
        return;
    g_stripsOpaque = hook(runtime, kStripsOpaque, &stripsOpaque);
    g_stripsBlended = hook(runtime, kStripsBlended, &stripsBlended);
}
