// The setup window: the installer's pages (ui/wizard.cpp, Dear ImGui in a
// raylib window, the libraries the runtime's debug panel already uses) and
// the little it needs from the platform (ui/pick_win.cpp, ui/pick_posix.cpp).
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace dodsetup
{
    // The native pickers, modal. Empty when cancelled, or where there is no
    // picker (pickersAvailable): files can always be dropped on the window.
    // `window` is the platform's handle of the setup window, or nullptr.
    bool pickersAvailable();
    std::vector<std::filesystem::path> pickFiles(void *window, const char *title);
    std::filesystem::path pickFolder(void *window, const char *title);

    // A .ttf that looks right on this platform for the wizard's text (Segoe
    // UI on Windows, the system's on a Mac); empty if none was found.
    std::string defaultFont();

    // The whole installer. `base` is where the game is installed
    // (install/install.h). Returns 0 when the game is installed and the
    // player chose to start it, 1 if they quit, -1 if no window could be
    // opened (the command line installs too).
    int runInstaller(const std::filesystem::path &base);
}
