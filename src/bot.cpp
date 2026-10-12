// Drakengard 2 (SLUS-21373): a player that is not one, for test runs to get
// through what a pad script cannot: DRAKENGARD2_BOT=1.
//
// While a scene is being drawn it holds the pad (ps2_stubs::setPadOverrideState;
// what PS2X_PAD_SCRIPT presses is still added to it) and plays:
//   - To a place the mission marks TARGET, before anything else.
//   - Else to the nearest thing that can be picked up, and over it; or
//     that can be hit, and hits it: one way of striking at a time, the next
//     after six seconds or when the game has stopped to say something (the
//     tutorial's crystals each want one way and say so when given another).
//     A minute of that and the thing is left alone for a minute.
//   - Else straight ahead, turning right when that gets it nowhere: what
//     comes next is often set off by where the player walks.
//   - Something in the way: jumps, then round it to the right, to the left,
//     and after nine seconds the player is put down just short of where it
//     was going (the next time onto it, then past it). That is cheating,
//     and it can go wrong.
//   - Hurt in the last ten seconds, it walks with its guard up.
//   - Cross for a message the mission has stopped for; in a scene of the
//     story Cross for speech and Start to skip it.
// With no scene (a menu, a results screen, GAME OVER's "Continue?") it taps
// Cross every second and a half once three seconds have passed, and lets
// the pad go in between. DRAKENGARD2_BOT_MENUS=0 leaves those to a script.
// DRAKENGARD2_BOT_THEN="cross@3,triangle@6.5,down@8,...": the buttons to
// tap instead each time a scene has ended, in seconds from then (a pad
// script cannot know when the bot will be done with a mission): cross,
// circle, triangle, square, start, select, up, down, left, right, l1, r1,
// l2, r2. A semicolon begins the list for the next time a scene ends; the
// last list serves all the times after it.
// tools/scripts/bot_start.pad gets a run from boot to the first scene.
//
// What it knows of the game:
//   - The things in a mission (CActor..., CDropItem...: tools/class_tables.py)
//     keep their virtual table at +0x64 and begin with a matrix: right,
//     up, forward and, at +0x30, where they are. Y is down. The player on
//     foot, CActorPlayerGround, is a static at 0x495700; the others are
//     made in the heap as a mission needs them.
//   - What a mission marks TARGET as a place is a list of positions: the
//     first at the pointer in 0x4C39D0 and how many in 0x4C39E0. A
//     position is x, y, z and 0.5.
//   - The view (0x560E80) has the camera's own matrix at +0x80: right, up,
//     forward, position. The left stick moves the player by it.
//   - The word at 0x4C37A0 is 0xFE while the mission stands still for a
//     message that waits for Cross (a line of the tutorial, speech), and 0
//     in play.
//   - In a scene of the story the player stands at 0, 0.
//   - The player's health as the gauge shows it, 100 when full, is the
//     float at 0x57521C. The health itself is the integer at +0x2F0 of
//     the player: the gauge is made at 0x32AC4C from it and from the most
//     it can be, which the player's method at +0xE8 of its table gives.
//   - A crystal of the tutorial (CActorSw) has 1 at +0x14C while it is
//     the one to strike, and 0 once it has been struck the way the lesson
//     asks. Struck another way it lights, the lesson is said again and it
//     goes out.
//   - L2 is the guard.

#include "bot.h"

#include "ps2_runtime.h"
#include "runtime/ps2_memory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ps2_stubs
{
    void setPadOverrideState(uint16_t buttons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry);
    void clearPadOverrideState();
}

namespace
{
    constexpr uint32_t kPlayer = 0x00495700u;
    constexpr uint32_t kPlayerTable = 0x00595560u; // CActorPlayerGround
    constexpr uint32_t kThingTable = 0x64u;
    constexpr uint32_t kThingPlace = 0x30u;
    constexpr uint32_t kTargets = 0x004C39D0u;
    constexpr uint32_t kTargetCount = 0x004C39E0u;
    constexpr uint32_t kView = 0x00560E80u;
    constexpr uint32_t kHeld = 0x004C37A0u;
    constexpr uint32_t kHealth = 0x0057521Cu;
    constexpr uint32_t kHitPoints = 0x2F0u;
    constexpr uint32_t kHeapFrom = 0x00700000u, kHeapTo = 0x01F00000u;
    constexpr uint32_t kOne = 0x3F800000u;
    constexpr uint32_t kSwitch = 0x00598188u; // CActorSw
    constexpr uint16_t kSquare = 1u << 15, kCross = 1u << 14, kCircle = 1u << 13, kTriangle = 1u << 12, kL2 = 1u << 8,
                       kStart = 1u << 3;
    constexpr float kQuarter = 1.5707963f;

    // The classes of things with a table of their own (tools/class_tables.py
    // CActor CDropItem), without the "CActor" or the "C", and what is done
    // about each. Left alone: the player's own, who only talks, what is
    // looked through or never drawn, the classes others are made from, and
    // (from Ah to TwC) what flies in the missions in the air.
    enum Kind
    {
        Leave,
        Hit,
        Take,
    };
    struct Class
    {
        uint32_t table;
        const char *name;
        Kind kind;
    };
    constexpr Class kClasses[] = {
        {0x00581ED0u, "Ah", Leave}, {0x00581AC0u, "AhFire", Leave}, {0x00580E90u, "AhLife", Leave},
        {0x005816B0u, "AhLight", Leave}, {0x005812A0u, "AhWater", Leave}, {0x00583BE8u, "An1", Leave},
        {0x005837B0u, "An2", Leave}, {0x00583378u, "An3", Leave}, {0x00582F40u, "An4", Leave},
        {0x00584260u, "Anhel", Leave}, {0x00584C78u, "Ba", Leave}, {0x00585068u, "Bh", Leave},
        {0x00585458u, "Bh1", Leave}, {0x00585870u, "Bh2", Leave}, {0x00586170u, "Bit1", Leave},
        {0x00587960u, "Cn", Leave}, {0x00587560u, "CnA", Leave}, {0x00587160u, "CnB", Leave},
        {0x00586D60u, "CnC", Leave}, {0x00586960u, "CnD", Leave}, {0x00586560u, "CnE", Leave},
        {0x0058AD28u, "CnZ", Leave}, {0x005822E0u, "EmtEnemy", Leave}, {0x00588178u, "Gc1", Leave},
        {0x005885A0u, "Gc3", Leave}, {0x005889C8u, "GcDead", Leave}, {0x00587D50u, "GcStop2", Leave},
        {0x00588ED8u, "Gd0", Leave}, {0x00589B08u, "Gf", Leave}, {0x00589700u, "Gf1", Leave},
        {0x005892F8u, "Gf2", Leave}, {0x0058D1E0u, "Kama", Leave}, {0x00589F10u, "Kelp", Leave},
        {0x0058C158u, "Kvm", Leave}, {0x0058A4A0u, "KvmAB", Leave}, {0x0058A8C0u, "KvmAE", Leave},
        {0x0058B120u, "KvmAttachment", Leave}, {0x0058B510u, "KvmEmtMotion", Leave},
        {0x0058BD40u, "KvmPathMotion", Leave}, {0x0058B928u, "KvmTest", Leave}, {0x0058C568u, "Legs", Leave},
        {0x0058C9C8u, "Legsb", Leave}, {0x005847F8u, "PathEnemy", Leave}, {0x00585D80u, "Sky", Leave},
        {0x0058CDD0u, "Sp", Leave}, {0x0058D6F8u, "St", Leave}, {0x0059E398u, "Tw", Leave},
        {0x0058DAE8u, "TwC", Leave}, {0x005939D0u, "AirBaseEnemy", Leave}, {0x00591890u, "Archer", Hit},
        {0x00593D88u, "BaseEnemy", Leave}, {0x005A4F38u, "Bm", Hit}, {0x005988D0u, "Box", Hit},
        {0x00591E50u, "Caim", Leave}, {0x00590D58u, "Chara", Leave}, {0x005A54A0u, "Da", Hit},
        {0x00592FD8u, "Dg", Hit}, {0x00592430u, "Dgh", Hit}, {0x00592A10u, "Dgk", Hit}, {0x005934C8u, "Eleg", Hit},
        {0x005A2058u, "FixCamera", Leave}, {0x00594128u, "Gb", Hit}, {0x00594708u, "Gbw", Hit},
        {0x00594CC8u, "Gg", Hit}, {0x00595080u, "GndBaseEnemy", Leave}, {0x00595A00u, "Gnom", Hit},
        {0x00595FD8u, "GsmA", Hit}, {0x00596598u, "GsmB", Hit}, {0x00596F38u, "GsmBb", Hit},
        {0x00596B90u, "GsmBs", Hit}, {0x005972E8u, "GsmC", Hit}, {0x00597808u, "Hg", Hit},
        {0x00599010u, "Item", Take}, {0x005A58F0u, "Kg", Hit}, {0x005A5EE8u, "Km", Hit}, {0x005993B0u, "Kn", Hit},
        {0x005A6578u, "Ks", Hit}, {0x00582B80u, "Live", Leave}, {0x00599970u, "Manas", Hit},
        {0x005A6C28u, "Megs", Hit}, {0x00599F50u, "Mi", Hit}, {0x0059A530u, "Npc", Leave},
        {0x005910E0u, "Object", Leave}, {0x0059A8E0u, "Og", Hit}, {0x0059AEA0u, "Player", Leave},
        {0x00591438u, "PlayerAir", Leave}, {0x005826E0u, "PlayerAirNowe", Leave},
        {0x00595560u, "PlayerGround", Leave}, {0x0059B2F8u, "Sg", Hit}, {0x0059B828u, "Sk", Hit},
        {0x0059BE00u, "Soldier", Hit}, {0x00598188u, "Sw", Hit}, {0x00597DE0u, "SwNoDraw", Leave},
        {0x005A7110u, "Sy", Hit}, {0x00598530u, "TBox", Hit}, {0x00598C70u, "Taru", Hit}, {0x0059C3C0u, "Tp", Hit},
        {0x0059C980u, "Uh", Hit}, {0x0059CE80u, "Uk", Hit}, {0x005A7730u, "Vl", Hit},
        {0x005A0F10u, "DropItem", Take}, {0x005A0B70u, "DropItemAir", Take}, {0x005A0C58u, "DropItemGold", Take},
        {0x005A0E28u, "DropItemHp", Take}, {0x005A0D40u, "DropItemMp", Take}};

    const Class *classOf(uint32_t table)
    {
        for (const Class &one : kClasses)
        {
            if (one.table == table)
                return &one;
        }
        return nullptr;
    }

    // The ways to strike, one at a time.
    constexpr int kStyles = 7;
    constexpr const char *kStyleNames[kStyles] = {"blows", "a jump and a blow", "the slash upwards",
                                                 "a jump and the slash downwards", "the slash upwards and then downwards",
                                                 "a spell", "two jumps and a blow"};

    uint32_t word(const uint8_t *rdram, uint32_t address)
    {
        uint32_t value;
        std::memcpy(&value, rdram + (address & (PS2_RAM_SIZE - 4u)), sizeof(value));
        return value;
    }

    float real(const uint8_t *rdram, uint32_t address)
    {
        float value;
        std::memcpy(&value, rdram + (address & (PS2_RAM_SIZE - 4u)), sizeof(value));
        return value;
    }

    void store(uint8_t *rdram, uint32_t address, float value)
    {
        std::memcpy(rdram + (address & (PS2_RAM_SIZE - 4u)), &value, sizeof(value));
    }

    bool inRam(uint32_t address)
    {
        return address >= 0x00100000u && address < PS2_RAM_SIZE - 0x40u;
    }

    double seconds(int64_t tick)
    {
        return static_cast<double>(tick) / 59.94;
    }

    struct Thing
    {
        uint32_t base = 0;
        const Class *of = nullptr;
    };
    // A thing by its address and class: since when it has been struck at,
    // and until when it is left alone after that came to nothing.
    struct Visit
    {
        int64_t since = 0, leftUntil = 0;
    };

    // DRAKENGARD2_BOT_THEN: for each ending of a scene, the buttons to tap
    // and how many vertical blanks after it.
    struct Tap
    {
        int64_t ticks;
        uint16_t button;
    };
    std::vector<std::vector<Tap>> g_then;
    size_t g_endings = 0;

    void readThen()
    {
        const char *text = std::getenv("DRAKENGARD2_BOT_THEN");
        if (text == nullptr)
            return;
        constexpr struct
        {
            const char *name;
            uint16_t button;
        } kNames[] = {{"cross", 1u << 14}, {"circle", 1u << 13}, {"triangle", 1u << 12}, {"square", 1u << 15},
                      {"start", 1u << 3}, {"select", 1u << 0}, {"up", 1u << 4}, {"right", 1u << 5},
                      {"down", 1u << 6}, {"left", 1u << 7}, {"l1", 1u << 10}, {"r1", 1u << 11},
                      {"l2", 1u << 8}, {"r2", 1u << 9}};
        g_then.emplace_back();
        std::string word;
        auto take = [&]
        {
            const size_t at = word.find('@');
            if (at != std::string::npos)
            {
                for (const auto &one : kNames)
                {
                    if (word.compare(0, at, one.name) == 0)
                        g_then.back().push_back({static_cast<int64_t>(std::atof(word.c_str() + at + 1) * 59.94), one.button});
                }
            }
            word.clear();
        };
        for (const char *c = text;; ++c)
        {
            if (*c == ',' || *c == ';' || *c == 0)
            {
                take();
                if (*c == ';')
                    g_then.emplace_back();
                if (*c == 0)
                    break;
            }
            else if (*c != ' ')
            {
                word += *c;
            }
        }
    }

    bool g_holding = false, g_everHeld = false;
    int64_t g_sceneEnded = 0, g_lastReport = 0, g_lastScan = -1000;
    std::vector<Thing> g_things;
    std::map<uint64_t, Visit> g_visits;
    // Where it is going: what (a marked place has its position for a name),
    // how near it has got and when it last got nearer.
    uint64_t g_goal = ~0ull;
    float g_nearest = 0.0f;
    int64_t g_nearerTick = 0;
    int g_putDowns = 0;
    // Striking: at what, which way, since when; whether the game has stopped
    // for a message since the last blow.
    uint64_t g_struckGoal = 0;
    int g_style = 0;
    int64_t g_styleSince = 0;
    bool g_wasHeld = false, g_struck = false;
    // With nothing to go to: which way it walks, and where it was when it last looked.
    bool g_exploring = false;
    float g_heading = 0.0f, g_exploreX = 0.0f, g_exploreZ = 0.0f;
    int64_t g_exploreTick = 0;
    // The health it last saw, and when it last fell.
    float g_health = 0.0f;
    int64_t g_hurtTick = -100000;
    // The most health the player has had in this scene (DRAKENGARD2_BOT_HEALTH).
    int32_t g_mostHealth = 0;

    // What in the heap begins as a thing of the game does: a known class's
    // table, behind a matrix and three vectors ending in 1.0.
    void scan(const uint8_t *rdram)
    {
        g_things.clear();
        for (uint32_t base = kHeapFrom; base < kHeapTo; base += 0x10u)
        {
            const uint32_t table = word(rdram, base + kThingTable);
            if (table < 0x00580000u || table >= 0x005B0000u || (table & 3u) != 0u)
                continue;
            if (word(rdram, base + 0x3Cu) != kOne || word(rdram, base + 0x4Cu) != kOne || word(rdram, base + 0x5Cu) != kOne)
                continue;
            const Class *of = classOf(table);
            if (of == nullptr)
                continue;
            // (Its matrix turns and does not stretch.)
            const float rx = real(rdram, base), ry = real(rdram, base + 4u), rz = real(rdram, base + 8u);
            const float length = rx * rx + ry * ry + rz * rz;
            if (!(length > 0.8f && length < 1.25f))
                continue;
            g_things.push_back({base, of});
        }
    }

    // The stick for a way to go in the world, by the camera: across and into the picture.
    void stickFor(const uint8_t *rdram, float dx, float dz, uint8_t &stickX, uint8_t &stickY)
    {
        const float across = dx * real(rdram, kView + 0x80u) + dz * real(rdram, kView + 0x88u);
        const float into = dx * real(rdram, kView + 0xA0u) + dz * real(rdram, kView + 0xA8u);
        const float length = std::sqrt(across * across + into * into);
        if (length > 0.001f)
        {
            stickX = static_cast<uint8_t>(std::clamp(128.0f + across / length * 127.0f, 0.0f, 255.0f));
            stickY = static_cast<uint8_t>(std::clamp(128.0f - into / length * 127.0f, 0.0f, 255.0f));
        }
    }

    uint16_t strike(int style, int64_t beat)
    {
        switch (style)
        {
        case 0:
            return beat % 15 < 5 ? kSquare : 0u;
        case 1:
            return beat < 5 ? kCross : (beat >= 12 && beat < 18 ? kSquare : 0u);
        case 2:
            // (Once a second: it takes the player off the ground, and a
            // second press up there is another blow.)
            return beat < 5 ? kTriangle : 0u;
        case 3:
            return beat < 5 ? kCross : (beat >= 14 && beat < 20 ? kTriangle : 0u);
        case 4:
            return beat < 5 || (beat >= 22 && beat < 28) ? kTriangle : 0u;
        case 5:
            return beat % 30 < 5 ? kCircle : 0u;
        default:
            return beat < 5 || (beat >= 14 && beat < 19) ? kCross : (beat >= 26 && beat < 32 ? kSquare : 0u);
        }
    }
}

void drakengard2::botTick(uint8_t *rdram, PS2Runtime *, int64_t tick, bool scene)
{
    static const bool enabled = []
    {
        const char *value = std::getenv("DRAKENGARD2_BOT");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    if (!enabled)
        return;
    if (!scene || word(rdram, kPlayer + kThingTable) != kPlayerTable)
    {
        static const bool read = (readThen(), true);
        (void)read;
        if (g_holding)
        {
            g_holding = false;
            g_sceneEnded = tick;
            ++g_endings;
            std::fprintf(stderr, "[bot] t=%.2fs no scene, for the %zu. time (health %.0f)\n", seconds(tick), g_endings,
                         real(rdram, kHealth));
        }
        if (!g_then.empty() && g_everHeld)
        {
            // What was asked for, each for a tenth of a second.
            const std::vector<Tap> &taps = g_then[std::min(g_endings, g_then.size()) - 1u];
            uint16_t pressed = 0;
            for (const Tap &tap : taps)
            {
                if (tick - g_sceneEnded >= tap.ticks && tick - g_sceneEnded < tap.ticks + 6)
                    pressed |= tap.button;
            }
            if (pressed != 0u)
                ps2_stubs::setPadOverrideState(static_cast<uint16_t>(~pressed), 0x80u, 0x80u, 0x80u, 0x80u);
            else
                ps2_stubs::clearPadOverrideState();
            return;
        }
        // A menu, a results screen, "Continue?": Cross now and then.
        static const bool menus = []
        {
            const char *value = std::getenv("DRAKENGARD2_BOT_MENUS");
            return value == nullptr || value[0] != '0';
        }();
        if (menus && g_everHeld && tick - g_sceneEnded > 180 && (tick - g_sceneEnded) % 90 < 5)
            ps2_stubs::setPadOverrideState(static_cast<uint16_t>(~kCross), 0x80u, 0x80u, 0x80u, 0x80u);
        else
            ps2_stubs::clearPadOverrideState();
        return;
    }
    if (!g_holding)
    {
        g_holding = g_everHeld = true;
        g_goal = ~0ull;
        g_exploring = false;
        g_health = real(rdram, kHealth);
        g_mostHealth = 0;
        std::fprintf(stderr, "[bot] t=%.2fs a scene\n", seconds(tick));
    }

    // DRAKENGARD2_BOT_HEALTH=1: the player's health is put back every frame
    // to the most it has been in this scene, for the fights the bot would
    // lose and for what lies past them.
    static const bool unhurt = []
    {
        const char *value = std::getenv("DRAKENGARD2_BOT_HEALTH");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    if (unhurt)
    {
        const int32_t points = static_cast<int32_t>(word(rdram, kPlayer + kHitPoints));
        if (points > g_mostHealth)
            g_mostHealth = points;
        else if (points < g_mostHealth)
            std::memcpy(rdram + ((kPlayer + kHitPoints) & PS2_RAM_MASK), &g_mostHealth, sizeof(g_mostHealth));
    }
    if (tick - g_lastScan >= 30)
    {
        g_lastScan = tick;
        scan(rdram);
    }

    uint16_t pressed = 0;
    uint8_t stickX = 0x80u, stickY = 0x80u;
    const float x = real(rdram, kPlayer + kThingPlace), z = real(rdram, kPlayer + kThingPlace + 8u);
    const float health = real(rdram, kHealth);
    if (health < g_health - 0.5f)
        g_hurtTick = tick;
    g_health = health;
    const bool guarded = tick - g_hurtTick < 600;

    // Cross for what waits for it: a message the mission has stopped for,
    // and, the player stood nowhere, speech in a scene of the story, which
    // Start skips. (Not in play: Cross is the jump, and a blow from the air
    // is not the blow that was meant; Start is the pause menu.)
    const bool held = word(rdram, kHeld) != 0u;
    const bool story = x == 0.0f && z == 0.0f;
    g_wasHeld = g_wasHeld || held;
    if ((held && tick % 20 < 4) || (story && tick % 45 < 4))
        pressed |= kCross;
    if (story && tick % 120 >= 60 && tick % 120 < 64)
        pressed |= kStart;

    // Where to: a marked place before anything else, then the nearest thing
    // to pick up or to hit.
    bool going = false;
    Kind kind = Leave;
    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
    const Class *goalClass = nullptr;
    uint64_t goal = 0;
    const uint32_t count = word(rdram, kTargetCount);
    const uint32_t target = word(rdram, kTargets);
    if (count != 0u && count < 64u && inRam(target))
    {
        tx = real(rdram, target);
        ty = real(rdram, target + 4u);
        tz = real(rdram, target + 8u);
        going = true;
        // (Its name is where it is, so that another place is another goal.)
        goal = (static_cast<uint64_t>(word(rdram, target)) << 32) ^ word(rdram, target + 8u);
    }
    else if (!story)
    {
        float nearest = 1.0e12f;
        for (const Thing &thing : g_things)
        {
            if (thing.of->kind == Leave || word(rdram, thing.base + kThingTable) != thing.of->table)
                continue;
            if (thing.of->table == kSwitch && word(rdram, thing.base + 0x14Cu) == 0u)
                continue; // a crystal that is done with
            const uint64_t key = (static_cast<uint64_t>(thing.of->table) << 32) | thing.base;
            if (const auto visit = g_visits.find(key); visit != g_visits.end() && tick < visit->second.leftUntil)
                continue;
            const float ax = real(rdram, thing.base + kThingPlace), az = real(rdram, thing.base + kThingPlace + 8u);
            const float away = (ax - x) * (ax - x) + (az - z) * (az - z);
            if (away < nearest)
            {
                nearest = away;
                tx = ax;
                ty = real(rdram, thing.base + kThingPlace + 4u);
                tz = az;
                goal = key;
                goalClass = thing.of;
                kind = thing.of->kind;
                going = true;
            }
        }
    }

    float distance = -1.0f;
    const char *doing = story ? "in a scene of the story" : "nothing to go to, walking on";
    if (going && !held)
    {
        g_exploring = false;
        const float dx = tx - x, dz = tz - z;
        distance = std::sqrt(dx * dx + dz * dz);
        if (goal != g_goal)
            g_putDowns = 0;
        if (goal != g_goal || distance < g_nearest - 5.0f)
        {
            g_nearest = distance;
            g_nearerTick = tick;
        }
        g_goal = goal;
        const bool striking = kind == Hit && distance < 24.0f;
        // On the way: right up to what is to be hit, to be facing it; onto
        // what is to be picked up; not onto a marked place.
        const float near = kind == Hit ? 3.0f : (kind == Take ? 0.5f : 10.0f);
        const int64_t stopped = striking ? 0 : tick - g_nearerTick;
        float wayX = dx, wayZ = dz;
        doing = kind == Hit ? "to something to hit" : (kind == Take ? "to something to pick up" : "to the marked place");
        if (stopped >= 540)
        {
            // Nine seconds of getting no nearer: put down a little above
            // where it is, short of it the first time, then onto it, then
            // past it.
            const float short_ = std::min(static_cast<float>(20 - 20 * (g_putDowns % 3)) / std::max(distance, 0.001f), 1.0f);
            store(rdram, kPlayer + kThingPlace, tx - dx * short_);
            store(rdram, kPlayer + kThingPlace + 4u, ty - 15.0f);
            store(rdram, kPlayer + kThingPlace + 8u, tz - dz * short_);
            ++g_putDowns;
            g_nearerTick = tick;
            g_nearest = 1.0e9f;
            std::fprintf(stderr, "[bot] t=%.2fs no nearer than %.0f to (%.0f, %.0f) from (%.0f, %.0f): put down %s it\n",
                         seconds(tick), distance, tx, tz, x, z,
                         g_putDowns % 3 == 1 ? "short of" : (g_putDowns % 3 == 2 ? "onto" : "past"));
        }
        else if (stopped >= 60)
        {
            // Something in the way: over it, then round it to the right, then to the left.
            if (stopped < 150 || (stopped >= 270 && stopped < 330) || stopped >= 450)
            {
                pressed |= stopped % 30 < 5 ? kCross : 0u;
                doing = "jumping at what is in the way";
            }
            else
            {
                const bool right = stopped < 270;
                wayX = right ? dz : -dz;
                wayZ = right ? -dx : dx;
                doing = right ? "round what is in the way to the right" : "round what is in the way to the left";
            }
        }
        if (distance > near)
            stickFor(rdram, wayX, wayZ, stickX, stickY);
        if (guarded && !striking)
            pressed |= kL2;
        if (striking)
        {
            // One way of striking at a time. The next after six seconds of
            // one, or when the game has stopped to say something since the
            // last blow.
            if (goal != g_struckGoal || (g_struck && g_wasHeld) || tick - g_styleSince > 360)
            {
                g_style = goal != g_struckGoal ? 0 : (g_style + 1) % kStyles;
                g_struckGoal = goal;
                g_styleSince = tick;
                g_struck = false;
                std::fprintf(stderr, "[bot] t=%.2fs %s for the %s at %08x\n", seconds(tick), kStyleNames[g_style],
                             goalClass->name, static_cast<uint32_t>(goal));
            }
            g_wasHeld = false;
            doing = "striking";
            pressed = 0;
            // (Nothing for the first third of a second: the stick has to have turned the player first.)
            if (tick - g_styleSince >= 20)
            {
                g_struck = true;
                pressed |= strike(g_style, (tick - g_styleSince) % 60);
            }
            Visit &visit = g_visits[goal];
            if (visit.since == 0 || tick - visit.since > 7200)
                visit.since = tick;
            if (tick - visit.since > 3600)
            {
                // A minute of it and it is still there: the next, for a minute.
                visit.since = 0;
                visit.leftUntil = tick + 3600;
                std::fprintf(stderr, "[bot] t=%.2fs leaving the %s at %08x alone for a while\n", seconds(tick),
                             goalClass->name, static_cast<uint32_t>(goal));
            }
        }
    }
    else if (!held && !story)
    {
        // Nothing to go to: straight on the way the player faces, and a
        // quarter turn to the right when a second and a half has got him
        // nowhere. A jump or a blow now and then, for a lesson that waits
        // to see one.
        g_goal = ~0ull;
        if (!g_exploring)
        {
            g_exploring = true;
            g_heading = std::atan2(real(rdram, kPlayer + 0x20u), real(rdram, kPlayer + 0x28u));
            g_exploreX = x;
            g_exploreZ = z;
            g_exploreTick = tick;
        }
        else if (tick - g_exploreTick >= 90)
        {
            if (std::sqrt((x - g_exploreX) * (x - g_exploreX) + (z - g_exploreZ) * (z - g_exploreZ)) < 20.0f)
                g_heading -= kQuarter;
            g_exploreX = x;
            g_exploreZ = z;
            g_exploreTick = tick;
        }
        stickFor(rdram, std::sin(g_heading), std::cos(g_heading), stickX, stickY);
        if (tick % 240 < 5)
            pressed |= (tick / 240) % 2 == 0 ? kCross : kSquare;
        if (guarded)
            pressed |= kL2;
    }
    else
    {
        // (A message, or the story: the clock of getting nearer does not run.)
        g_nearerTick = tick;
        if (held)
            doing = "held for a message";
    }
    // Buttons are active low.
    ps2_stubs::setPadOverrideState(static_cast<uint16_t>(~pressed), stickX, stickY, 0x80u, 0x80u);

    if (tick >= g_lastReport + 300)
    {
        g_lastReport = tick;
        std::fprintf(stderr, "[bot] t=%.2fs at (%.0f, %.0f) %.0f up, health %.0f%s: %s", seconds(tick), x, z,
                     -real(rdram, kPlayer + kThingPlace + 4u), health, guarded ? " (guard up)" : "", doing);
        if (going)
            std::fprintf(stderr, " (%s%s%.0f, %.0f, %.0f away)", goalClass ? goalClass->name : "", goalClass ? " at " : "", tx, tz,
                         distance);
        std::fprintf(stderr, "; %u marked;", count);
        std::map<const Class *, unsigned> kinds;
        for (const Thing &thing : g_things)
            ++kinds[thing.of];
        for (const auto &one : kinds)
            std::fprintf(stderr, " %u %s", one.second, one.first->name);
        std::fprintf(stderr, "\n");
    }
}
