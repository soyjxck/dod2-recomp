// The game's entry point: Drakengard 2 as the fork's launcher library is to
// know it. PS2Recomp/ps2xLauncher/include/ps2x_launcher.h says what the
// program then does: the setup that installs the game from the player's own
// disc, the launcher it opens on, and the runtime (PS2Recomp's
// ps2xRuntime/src/main.cpp, compiled here as ps2x_runtime_main) on
//
//   drakengard2 <guest executable>
//
// as tools/play.sh, tools/run_test.sh and the recording scripts start it.
#include "ps2x_launcher.h"
#include "runtime/ps2_lang.h" // TR_NOOP

#include "achievement_list.h" // generated: kAchievementList, achievements/list.json
#include "app_version.h"      // generated: DRAKENGARD2_VERSION_STRING
#include "default_settings.h" // generated: kDefaultSettings, the settings.ini the port ships
#include "game_settings.h"

#include <cstdint>
#include <cstring>
#include <fstream>

int ps2x_runtime_main(int argc, char *argv[]);

namespace
{
    // The picture behind the launcher: the dragon on the seal, from the
    // opening movie of the player's own copy, 28 seconds into it, in the group
    // of pictures after 0xEDB800 bytes. D_MOVIE.BIN is a "dpk" archive of the
    // game's movies: "dpk\0", the count of its entries at +0x10, and from
    // +0x20 32 bytes for each: a hash of the movie's name (16 bytes), its size
    // twice, where it starts. The opening movie is found there by its hash, so
    // that the picture is found in any version of the archive: the US disc
    // has the movie at 0x5D840000, the undub's at 0x4F7C0000.
    bool keyArt(const std::filesystem::path &gameFolder, ps2x::launcher::Picture *picture)
    {
        static const uint8_t kOpeningMovie[16] = {0x60, 0x77, 0x4B, 0xE1, 0xA4, 0x02, 0x90, 0x13,
                                                  0xC6, 0x25, 0x84, 0xB6, 0x86, 0x34, 0x04, 0x6B};
        constexpr uint64_t kSkip = 0xEDB800;
        const auto le32 = [](const uint8_t *p)
        { return static_cast<uint32_t>(p[0]) | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; };
        const std::filesystem::path archive = gameFolder / "D_MOVIE.BIN";
        std::ifstream in(archive, std::ios::binary);
        uint8_t head[0x20] = {};
        if (!in.read(reinterpret_cast<char *>(head), sizeof(head)) || std::memcmp(head, "dpk", 4) != 0)
            return false;
        const uint32_t count = le32(head + 0x10);
        for (uint32_t i = 0; i < count && i < 4096; ++i)
        {
            uint8_t entry[32] = {};
            if (!in.read(reinterpret_cast<char *>(entry), sizeof(entry)))
                return false;
            if (std::memcmp(entry, kOpeningMovie, sizeof(kOpeningMovie)) != 0)
                continue;
            if (le32(entry + 16) <= kSkip)
                return false;
            return ps2x::launcher::movieFrame(archive, le32(entry + 24), kSkip, 10, picture);
        }
        return false;
    }
}

int main(int argc, char *argv[])
{
    // What is said here in words is said in English, and the launcher shows
    // it in the player's language (runtime/ps2_lang.h): TR_NOOP marks it for
    // lang/drakengard2.pot, the list the translations in lang/ are made from
    // (docs/TRANSLATING.md). After a change to any of it:
    // python PS2Recomp/tools/lang.py update --game .
    ps2x::launcher::Game game;
    game.name = TR_NOOP("Drakengard 2");
    game.titleWord = "DRAKENGARD";
    game.titleMark = "2";
    game.program = "drakengard2";
    game.environment = "DRAKENGARD2";
    game.version = DRAKENGARD2_VERSION_STRING;

    game.serial = "SLUS-21373";
    game.release = "US";
    game.bootFile = "SLUS_213.73";
    game.bootSha1 = "17b982ee72c7ff7d922d05576555c5c0dd0aebb6";
    game.discGigabytes = 3.3;

    game.accent = {178, 34, 48};
    game.accentBright = {214, 58, 70};
    game.addSettingRows = &drakengard2::addSettingRows;
    game.keyArt = &keyArt;
    game.defaultSettings = kDefaultSettings;
    // The list of achievements: the launcher's panel reads it, and the
    // game's side of them is told here where it is (src/achievements.cpp).
    game.achievements = kAchievementList;
    drakengard2::setAchievementList(kAchievementList, DRAKENGARD2_VERSION_STRING);
    game.repository = "soyjxck/dod2-recomp";
#if defined(DRAKENGARD2_NOAVX2)
    // The build for processors without AVX2 (CMakeLists.txt). A release has
    // it as another zip than the one the launcher's update looks for, and
    // that one holds a program this processor cannot run: so this one says
    // what it is, and has no release to look for.
    game.version = DRAKENGARD2_VERSION_STRING " (NoAVX2)";
    game.repository = "";
#endif
    // The launcher's Credits panel: what README.md thanks and what
    // THIRD_PARTY_NOTICES.md lists, in fewer words; keep the three in step.
    // ("\xC2\xA9" is the copyright sign.)
    game.credits = {
        {"Drakengard 2 Recompiled", TR_NOOP("This port of the game."),
         TR_NOOP("\xC2\xA9 2026 soyjxck and the dod2-recomp contributors. MIT.")},
        {"PS2Recomp", TR_NOOP("The recompiler and the runtime this is built on."),
         TR_NOOP("ran-j and its contributors; our fork, soyjxck/PS2Recomp. GPL-3.0.")},
        {"DQ8-Recompiled",
         TR_NOOP("Its fork of PS2Recomp gave the compiler for VU1 programs and several recompiler fixes."), ""},
        {"PCSX2", TR_NOOP("The reference for how the hardware behaves."), ""},
        {"Ghidra, ghidra-emotionengine-reloaded", TR_NOOP("The map of the game's functions."), ""},
        {"raylib, GLFW", TR_NOOP("The window of the game, and this one."), TR_NOOP("zlib licence.")},
        {"Dear ImGui, rlImGui", TR_NOOP("This launcher, the setup and the settings menu in the game."),
         TR_NOOP("MIT; zlib licence.")},
        {"Inter", TR_NOOP("The typeface of this launcher and of the setup."),
         TR_NOOP("\xC2\xA9 2016 The Inter Project Authors. SIL Open Font License 1.1.")},
        {"FFmpeg", TR_NOOP("The game's movies."), "LGPL-2.1-or-later."},
        {"Vulkan-Headers, volk", TR_NOOP("Vulkan, where the picture is drawn through it."),
         TR_NOOP("Apache-2.0 or MIT; MIT.")},
        {"rcheevos", TR_NOOP("The achievements' rules are checked with it."),
         TR_NOOP("\xC2\xA9 2018 RetroAchievements.org. MIT.")},
        {"Octicons, Simple Icons", TR_NOOP("The icons of the two links below."),
         TR_NOOP("GitHub's mark, \xC2\xA9 GitHub Inc., MIT; Ko-fi's icon, CC0.")},
    };
    game.creditsNote = TR_NOOP("The full notices and each licence's text are beside the game, in "
                               "THIRD_PARTY_NOTICES.txt and the licenses folder. This project is not affiliated with or "
                               "endorsed by Square Enix or Sony Interactive Entertainment.");
    // The footer's links: the port's page, and .github/FUNDING.yml's.
    game.githubUrl = "https://github.com/soyjxck/dod2-recomp";
    game.kofiUrl = "https://ko-fi.com/soyjack";
    // What tools/game_env.sh sets for a game started from a source tree.
    game.environmentDefaults = {{"PS2X_DEBUG_PANEL", "0"}};
    game.runtimeMain = &ps2x_runtime_main;
    return ps2x::launcher::run(argc, argv, game);
}
