// Drakengard 2 (SLUS-21373): a picture wider than the game's 4:3, a wider
// field of view, and the shape of what the game draws flat over a scene.
// src/game_settings.h has what a settings menu changes while the game runs.
//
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
//
// "aspect = auto" is the shape of the window, or of the display when the
// game has the whole screen, and follows it: the window's size is looked
// at once a vertical blank, and what the scenes are made for (or, with
// the wider view off, what the 4:3 picture is stretched to) changes with
// it. No scene is made wider than 32:9, the widest shape the settings
// offer, and a window no wider than 4:3 shows the game's own picture.

#include "game.h"
#include "game_settings.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_settings.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <utility>

// The window's size as the window library has it (raylib.h, which is not
// included here): two integers it keeps, and the runtime fits the picture
// into the same two.
extern "C" int GetScreenWidth(void);
extern "C" int GetScreenHeight(void);

namespace
{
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
    // [display] aspect = auto: whether the window's shape is followed.
    //   0  no: the shape is the setting's own
    //   1  with the wider view: scenes are made for the window's shape
    //   2  without it: the 4:3 picture is stretched to the window's shape
    // The settings' thread and the game's both write what is asked for
    // (this and g_wideAspect), so they take turns.
    std::mutex g_askedMutex;
    int g_follow = 0;
    // The shape the picture is shown in while no wider scene is, where the
    // window is followed: 4:3 with the wider view, the window's own
    // without. 0 where it is not followed, and the shape is the runtime's
    // to show as [display] aspect says.
    std::atomic<float> g_windowShape{0.0f};
    constexpr float kWidestShape = 32.0f / 9.0f;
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
                                 drakengard2::emulatedSeconds(*runtime), key[0], GPR_U32(ctx, 4),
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
                                 drakengard2::emulatedSeconds(*runtime), view, f[0], f[1], f[2], f[3]);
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
    std::atomic<bool> g_hudNarrow{true};

    // The game's screens of its own (CFn...Task and CTaskMenu, in
    // tools/class_tables.py): tasks whose drawing function, the third in
    // their virtual table, draws only while a word of theirs is set and
    // otherwise returns. Most are whole screens laid out for 4:3: the
    // results of a mission, the status, the equipment, saving, the title.
    // Their picture is 4:3 from the vertical blank they come up in, and not
    // only once the scene before them has stopped: the results come in
    // over a second in which the mission's scene is still set up, unseen,
    // and went shrunk and stretched for that second. The pause menu is drawn
    // over the scene, which goes on being shown, and is laid out by a
    // layer of its own (pauseLayer below). Over: drawn over a scene too,
    // with the layer of play.
    // (CFnClearTask, CFnLoadTask, CFnTextDisp and CDispTask draw nothing
    // in that function; CTaskFileSelect is CFnSaveTask's and the load's.)
    enum class ScreenKind
    {
        Whole,
        Over,
        Pause
    };
    struct Screen
    {
        const char *name;
        uint32_t draw;   // the function
        uint32_t active; // the word of the task that says it is drawn
        ScreenKind kind;
    };
    // Whole only where it has been seen to be a screen of its own (in a
    // run with DRAKENGARD2_VIEW_LOG): one taken for whole that is drawn
    // over a scene would squeeze that scene. CFn2DEventTask is the bar and
    // the words of a story scene, over the scene; CFnStatusTask is the
    // pause menu (GAME, MISSION, STATUS, EXIT GAME). The others were not
    // reached yet: drawn over whatever is there, as before.
    constexpr Screen kScreens[] = {
        {"2DEvent", 0x002FBCFCu, 0x1ACu, ScreenKind::Over},   {"Chapter", 0x002FDE1Cu, 0x148u, ScreenKind::Whole},
        {"GetFriend", 0x002FF314u, 0x134u, ScreenKind::Over}, {"GetWeapon", 0x00300F30u, 0xE88u, ScreenKind::Over},
        {"Junk", 0x003058B0u, 0x144u, ScreenKind::Over},      {"Logo", 0x00306FF0u, 0x134u, ScreenKind::Whole},
        {"Option", 0x0030AEF4u, 0x14Cu, ScreenKind::Over},    {"Over", 0x0030BF30u, 0x128u, ScreenKind::Over},
        {"Result", 0x0030E01Cu, 0x134u, ScreenKind::Whole},   {"Roll", 0x0030E974u, 0x13Cu, ScreenKind::Over},
        {"Save", 0x0030FDC0u, 0x13Cu, ScreenKind::Whole},     {"SetWeapon", 0x00317628u, 0x15Cu, ScreenKind::Whole},
        {"Shop", 0x0031A170u, 0x15Cu, ScreenKind::Over},      {"Status", 0x0031FAF8u, 0x174u, ScreenKind::Pause},
        {"Story", 0x00320A2Cu, 0x138u, ScreenKind::Over},     {"Title", 0x0033C4F8u, 0x140u, ScreenKind::Whole},
        {"Town", 0x0033D2D8u, 0x140u, ScreenKind::Over},      {"UpDragon", 0x0033DA20u, 0x134u, ScreenKind::Over},
        {"Wmap", 0x003425D8u, 0x13Cu, ScreenKind::Over},      {"Menu", 0x001CD338u, 0x134u, ScreenKind::Over},
    };
    constexpr size_t kScreenCount = std::size(kScreens);
    std::array<PS2Runtime::RecompiledFunction, kScreenCount> g_screenDraw{};
    // The vertical blank each was last drawn in, and the word before the
    // one that says so (most keep their step there: for the log).
    std::array<std::atomic<int64_t>, kScreenCount> g_screenTick{};
    std::array<std::atomic<uint32_t>, kScreenCount> g_screenStep{};
    constexpr int64_t kScreenLingers = 3; // vertical blanks it still counts as up (one drawn at 20 frames a second)

    template <size_t I>
    void screenDraw(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kScreens[I].draw)
        {
            uint32_t up = 0, step = 0;
            std::memcpy(&up, rdram + ((GPR_U32(ctx, 4) + kScreens[I].active) & PS2_RAM_MASK), sizeof(up));
            std::memcpy(&step, rdram + ((GPR_U32(ctx, 4) + kScreens[I].active - 4u) & PS2_RAM_MASK), sizeof(step));
            if (up != 0u)
            {
                g_screenTick[I].store(static_cast<int64_t>(runtime->eeScheduler().currentVSyncTick()),
                                      std::memory_order_relaxed);
                g_screenStep[I].store(step, std::memory_order_relaxed);
            }
        }
        g_screenDraw[I](rdram, ctx, runtime);
    }

    template <size_t... I>
    constexpr std::array<PS2Runtime::RecompiledFunction, kScreenCount> screenHooks(std::index_sequence<I...>)
    {
        return {&screenDraw<I>...};
    }

    bool screenUp(size_t index, int64_t tick)
    {
        return tick - g_screenTick[index].load(std::memory_order_relaxed) <= kScreenLingers;
    }

    // Is a screen of that kind up at this vertical blank?
    bool screenUp(ScreenKind kind, int64_t tick)
    {
        for (size_t i = 0; i < kScreenCount; ++i)
            if (kScreens[i].kind == kind && screenUp(i, tick))
                return true;
        return false;
    }

    // DRAKENGARD2_VIEW_LOG: each screen as it comes up and goes.
    void logScreens(int64_t tick)
    {
        static const bool log = std::getenv("DRAKENGARD2_VIEW_LOG") != nullptr;
        if (!log)
            return;
        static std::array<bool, kScreenCount> was{};
        static std::array<uint32_t, kScreenCount> wasStep{};
        for (size_t i = 0; i < kScreenCount; ++i)
        {
            const bool up = screenUp(i, tick);
            const uint32_t step = g_screenStep[i].load(std::memory_order_relaxed);
            if (up != was[i] || (up && step != wasStep[i]))
            {
                was[i] = up;
                wasStep[i] = step;
                std::fprintf(stderr, "[view] t=%.2fs screen %s %s, step %u (a scene %s)\n",
                             static_cast<double>(tick) / 59.94, kScreens[i].name, up ? "up" : "gone", step,
                             tick - g_sceneTick.load(std::memory_order_relaxed) <= kSceneLingers ? "is set up" : "is not");
            }
        }
    }

    // What the game draws flat over a scene, in a picture `narrow` times as
    // wide as the game's 4:3 (ps2x::setFlatLayer), in play and under speech.
    // The boxes are in the 640 by 480 the game lays it out in, from what
    // PS2X_GS_DRAW_LOG showed of each thing (a cluster by the middle of its
    // first piece, text by its first letter's); a box that reaches past the
    // frame takes what slides in from beyond it. The first box that has a
    // cluster or a run of text decides for it.
    ps2x::FlatLayer playLayer(float narrow)
    {
        ps2x::FlatLayer flat;
        flat.narrow = narrow;
        // Text is drawn from the texture at block 16377, as in Drakengard.
        flat.text = 16377u;
        // A button in a line of text is drawn before the text, by itself.
        flat.pictures = 1u;
        using Side = ps2x::FlatLayer::Side;
        constexpr int kLeft = -1, kRight = 1, kMiddle = 2;
        constexpr int kClustersInside = 0, kClusters = 1, kText = 2;
        // The portrait of a story scene's speaker, one 256-pixel piece from
        // 380 across and 224 down: about the middle, with its words, which
        // start at 40 and are in no box (the player's choice, 2026-12-09).
        // (Only just around its middle, 508 across and 352 down: the button
        // of a lesson's "Continue" has its middle at 530 and 345.)
        flat.sides[0] = Side{500.0f, 344.0f, 516.0f, 360.0f, kMiddle, kClusters};
        // Top left: a speaker's portrait in a mission (0 to 104 across, 0
        // to 109 down, in one piece) and the buttons of a story scene's bar.
        flat.sides[1] = Side{-640.0f, -640.0f, 330.0f, 60.0f, kLeft, kClusters};
        // Along the left edge: the flight's height (0 to 64 across, 103 to
        // 415 down).
        flat.sides[2] = Side{-640.0f, 60.0f, 100.0f, 330.0f, kLeft, kClusters};
        // Bottom right, right of the middle: the weapon's emblem (546 to
        // 642 across, 400 down), the kills and their ring as it slides in
        // from the middle, the experience, and the button of a lesson's
        // "Continue" (514 across, 334 down).
        flat.sides[3] = Side{330.0f, 300.0f, 1280.0f, 1000.0f, kRight, kClusters};
        // Words: top left, the speech beside a mission's portrait (from 106
        // across) and the bar's words; low down right of the middle, the
        // name of a weapon's move (from 364), "Continue", "Kills". Words
        // low down that start left of the middle are speech, or a lesson
        // centred: about the middle.
        flat.sides[4] = Side{-640.0f, -640.0f, 330.0f, 80.0f, kLeft, kText};
        flat.sides[5] = Side{330.0f, 300.0f, 1280.0f, 1000.0f, kRight, kText};
        // The gauges and their ornament bottom left (0 to 293 across, 383
        // down), and the map top right (480 to 640, 8 above the frame).
        flat.sides[6] = Side{-32.0f, 330.0f, 300.0f, 512.0f, kLeft, kClustersInside};
        flat.sides[7] = Side{470.0f, -32.0f, 672.0f, 170.0f, kRight, kClustersInside};
        return flat;
    }

    // The pause menu: its buttons along the left edge, where they come in
    // from (0 to 248 across, 44 to 229 down), and the bar at the top with
    // its three buttons (16, 260 and 530 across) spread to the left edge,
    // the middle and the right edge (the player chose, 2026-12-09). The
    // words of a line keep with its picture. Its pages (MISSION, STATUS)
    // hide the scene, and are shown 4:3 as the game laid them out.
    ps2x::FlatLayer pauseLayer(float narrow)
    {
        ps2x::FlatLayer flat;
        flat.narrow = narrow;
        flat.text = 16377u;
        flat.pictures = 1u;
        using Side = ps2x::FlatLayer::Side;
        constexpr int kLeft = -1, kRight = 1, kMiddle = 2;
        constexpr int kBoth = 1 | 2; // clusters by their first piece's middle, and text
        flat.sides[0] = Side{-640.0f, -640.0f, 213.0f, 40.0f, kLeft, kBoth};
        flat.sides[1] = Side{213.0f, -640.0f, 427.0f, 40.0f, kMiddle, kBoth};
        flat.sides[2] = Side{427.0f, -640.0f, 1280.0f, 40.0f, kRight, kBoth};
        flat.sides[3] = Side{-640.0f, 40.0f, 300.0f, 330.0f, kLeft, kBoth};
        return flat;
    }

    // Once a vertical blank, where the window's shape is followed: what is
    // asked for is brought up to the window as it is now.
    void followWindow()
    {
        std::lock_guard<std::mutex> lock(g_askedMutex);
        if (g_follow == 0)
        {
            g_windowShape.store(0.0f, std::memory_order_relaxed);
            return;
        }
        const int width = GetScreenWidth(), height = GetScreenHeight();
        if (width <= 0 || height <= 0)
            return; // no window yet
        const float shape =
            std::clamp(static_cast<float>(width) / static_cast<float>(height), 4.0f / 3.0f, kWidestShape);
        const bool wider = g_follow == 1 && shape > 4.0f / 3.0f + 0.01f;
        g_wideAspect.store(wider ? shape : 0.0f, std::memory_order_relaxed);
        g_windowShape.store(g_follow == 1 ? 4.0f / 3.0f : shape, std::memory_order_relaxed);
    }

    void showShape(int64_t tick)
    {
        const float wideAspect = g_sceneAspect.load(std::memory_order_relaxed);
        // 0 the game's own shape (and not ours to set), 1 a scene, 2 the rest.
        static int shown = 0;
        static float shownAspect = 0.0f;
        static bool shownNarrow = false;
        static float shownWindow = 0.0f;
        if (wideAspect <= 0.0f && g_wideAspect.load(std::memory_order_relaxed) <= 0.0f)
        {
            const float window = g_windowShape.load(std::memory_order_relaxed);
            if (shown != 0 || window != shownWindow)
            {
                // As [display] aspect has it: its numbers, or where it
                // follows the window, the shape made of the window's.
                float across = 0.0f, up = 0.0f;
                const bool numbered =
                    window <= 0.0f && ps2x::settingPair("PS2X_ASPECT", "display.aspect", across, up);
                ps2x::setPresentationAspect(window > 0.0f ? window : numbered ? across / up : 0.0f);
                if (shown != 0)
                    ps2x::setFlatLayer(ps2x::FlatLayer{});
                shown = 0;
                shownWindow = window;
            }
            return;
        }
        // A whole screen of the game's own is 4:3 at once, whatever is set
        // up under it.
        const bool wide = wideAspect > 0.0f && tick - g_sceneTick.load(std::memory_order_relaxed) <= kSceneLingers &&
                          !screenUp(ScreenKind::Whole, tick);
        const bool narrow = wide && g_hudNarrow.load(std::memory_order_relaxed);
        const bool paused = wide && screenUp(ScreenKind::Pause, tick);
        static bool shownPaused = false;
        const int now = wide ? 1 : 2;
        if (now == shown && wideAspect == shownAspect && narrow == shownNarrow && paused == shownPaused)
            return;
        shown = now;
        shownAspect = wideAspect;
        shownNarrow = narrow;
        shownPaused = paused;
        static const bool log = std::getenv("DRAKENGARD2_VIEW_LOG") != nullptr;
        if (log)
            std::fprintf(stderr, "[view] t=%.2fs the picture is %s%s\n", static_cast<double>(tick) / 59.94,
                         wide ? "the wider one" : "4:3", paused ? ", under the pause menu" : "");
        ps2x::setPresentationAspect(wide ? wideAspect : 4.0f / 3.0f);
        const float by = narrow ? (4.0f / 3.0f) / wideAspect : 1.0f;
        ps2x::setFlatLayer(paused ? pauseLayer(by) : playLayer(by));
    }
}

void drakengard2::installView(PS2Runtime &runtime)
{
    const char *aspect = ps2x::setting("PS2X_ASPECT", "display.aspect");
    const bool ofWindow = aspect != nullptr && ps2x::settings_detail::lowered(aspect) == "auto";
    if (const char *wide = std::getenv("DRAKENGARD2_WIDESCREEN"))
    {
        float across = 16.0f, up = 9.0f;
        const bool ratio = std::sscanf(wide, "%f:%f", &across, &up) == 2;
        if (!ratio)
            across = 16.0f, up = 9.0f;
        if (std::strcmp(wide, "0") == 0)
        {
            if (ofWindow)
                setAspectOfWindow(false);
        }
        else if (ofWindow && !ratio)
            setAspectOfWindow(true); // on, and no ratio of its own: the window's
        else if (across > 0.0f && up > 0.0f)
            g_wideAspect = across / up;
    }
    else if (ofWindow)
    {
        setAspectOfWindow(ps2x::settingOn(nullptr, "display.widescreen", true));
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

    if (!runtime.hasFunction(kViewScreenMatrix) || !runtime.hasFunction(kSceneCamera) || !runtime.hasFunction(kViewAngles))
        return;
    g_viewAngles = hook(runtime, kViewAngles, &viewAngles);
    g_viewScreenMatrix = hook(runtime, kViewScreenMatrix, &viewScreenMatrix);
    g_sceneCamera = hook(runtime, kSceneCamera, &sceneCamera);

    // The game's screens: none is up before it is drawn.
    constexpr auto hooks = screenHooks(std::make_index_sequence<kScreenCount>{});
    for (size_t i = 0; i < kScreenCount; ++i)
    {
        g_screenTick[i].store(-100000, std::memory_order_relaxed);
        if (const auto original = runtime.hasFunction(kScreens[i].draw) ? hook(runtime, kScreens[i].draw, hooks[i]) : nullptr)
            g_screenDraw[i] = original;
    }
}

void drakengard2::viewFrame(int64_t tick)
{
    followWindow();
    logScreens(tick);
    showShape(tick);
}

bool drakengard2::sceneDrawn(int64_t tick)
{
    return tick - g_sceneTick.load(std::memory_order_relaxed) <= kSceneLingers;
}

// src/game_settings.h
float drakengard2::wideAspect() { return g_wideAspect.load(std::memory_order_relaxed); }
void drakengard2::setWideAspect(float widthOverHeight)
{
    std::lock_guard<std::mutex> lock(g_askedMutex);
    g_follow = 0;
    g_wideAspect.store(widthOverHeight > 4.0f / 3.0f + 0.01f ? widthOverHeight : 0.0f, std::memory_order_relaxed);
}
void drakengard2::setAspectOfWindow(bool widerView)
{
    // (What the scenes are made for comes at the next vertical blank, from
    // the window as it is then.)
    std::lock_guard<std::mutex> lock(g_askedMutex);
    g_follow = widerView ? 1 : 2;
    if (!widerView)
        g_wideAspect.store(0.0f, std::memory_order_relaxed);
}
bool drakengard2::hudFit() { return g_hudNarrow.load(std::memory_order_relaxed); }
void drakengard2::setHudFit(bool fit) { g_hudNarrow.store(fit, std::memory_order_relaxed); }
float drakengard2::fieldOfView() { return g_fov.load(std::memory_order_relaxed) * 100.0f; }
void drakengard2::setFieldOfView(float percent)
{
    g_fov.store(std::isfinite(percent) && percent > 0.0f ? std::clamp(percent, 50.0f, 200.0f) / 100.0f : 1.0f,
                std::memory_order_relaxed);
}
