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

#include "app_version.h"      // generated: DRAKENGARD2_VERSION_STRING
#include "default_settings.h" // generated: kDefaultSettings, the settings.ini the port ships
#include "game_settings.h"

int ps2x_runtime_main(int argc, char *argv[]);

namespace
{
    // The picture behind the launcher: the dragon on the seal, from the
    // opening movie of the player's own copy. D_MOVIE.BIN is an archive of the
    // game's movies; the opening one starts at 0x5D840000, and the picture is
    // 28 seconds into it, in the group of pictures after 0xEDB800 bytes.
    bool keyArt(const std::filesystem::path &gameFolder, ps2x::launcher::Picture *picture)
    {
        return ps2x::launcher::movieFrame(gameFolder / "D_MOVIE.BIN", 0x5D840000ull, 0xEDB800ull, 10, picture);
    }
}

int main(int argc, char *argv[])
{
    ps2x::launcher::Game game;
    game.name = "Drakengard 2";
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
        {"Drakengard 2 Recompiled", "This port of the game.",
         "\xC2\xA9 2026 soyjxck and the dod2-recomp contributors. MIT."},
        {"PS2Recomp", "The recompiler and the runtime this is built on.",
         "ran-j and its contributors; our fork, soyjxck/PS2Recomp. GPL-3.0."},
        {"DQ8-Recompiled", "Its fork of PS2Recomp gave the compiler for VU1 programs and several recompiler fixes.", ""},
        {"PCSX2", "The reference for how the hardware behaves.", ""},
        {"Ghidra, ghidra-emotionengine-reloaded", "The map of the game's functions.", ""},
        {"raylib, GLFW", "The window of the game, and this one.", "zlib licence."},
        {"Dear ImGui, rlImGui", "This launcher, the setup and the settings menu in the game.", "MIT; zlib licence."},
        {"Inter", "The typeface of this launcher and of the setup.",
         "\xC2\xA9 2016 The Inter Project Authors. SIL Open Font License 1.1."},
        {"FFmpeg", "The game's movies.", "LGPL-2.1-or-later."},
        {"Vulkan-Headers, volk", "Vulkan, where the picture is drawn through it.", "Apache-2.0 or MIT; MIT."},
        {"Octicons, Simple Icons", "The icons of the two links below.",
         "GitHub's mark, \xC2\xA9 GitHub Inc., MIT; Ko-fi's icon, CC0."},
    };
    game.creditsNote = "The full notices and each licence's text are beside the game, in THIRD_PARTY_NOTICES.txt and the "
                       "licenses folder. This project is not affiliated with or endorsed by Square Enix or Sony "
                       "Interactive Entertainment.";
    // The footer's links: the port's page, and .github/FUNDING.yml's.
    game.githubUrl = "https://github.com/soyjxck/dod2-recomp";
    game.kofiUrl = "https://ko-fi.com/soyjack";
    // What tools/game_env.sh sets for a game started from a source tree.
    game.environmentDefaults = {{"PS2X_DEBUG_PANEL", "0"}};
    game.runtimeMain = &ps2x_runtime_main;
    return ps2x::launcher::run(argc, argv, game);
}
