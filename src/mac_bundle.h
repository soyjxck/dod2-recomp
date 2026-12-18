#pragma once

#include <cstdlib>
#include <filesystem>
#include <mach-o/dyld.h>
#include <vector>

// The launcher changes directory to Application Support before starting the
// runtime. Resolve immutable resources independently of the working directory.
inline void configureMacBundle()
{
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> path(size);
    if (_NSGetExecutablePath(path.data(), &size) != 0)
        return;
    const auto macOS = std::filesystem::path(path.data()).parent_path();
    if (macOS.filename() != "MacOS" || macOS.parent_path().filename() != "Contents")
        return;
    const auto resources = macOS.parent_path() / "Resources";
    setenv("PS2X_LANG_DIR", (resources / "lang").c_str(), 0);
    // Let players supply a controller database beside their settings.
    const char *base = std::getenv("DRAKENGARD2_INSTALL_BASE");
    const char *home = std::getenv("HOME");
    const auto data = base && *base ? std::filesystem::path(base)
                                    : std::filesystem::path(home ? home : "") / "Library/Application Support/Drakengard 2 Recompiled";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(data / "gamecontrollerdb.txt", ec))
        setenv("PS2X_GAMEPAD_DB", (resources / "gamecontrollerdb.txt").c_str(), 0);
}
