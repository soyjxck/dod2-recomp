// The game's entry point, in front of the runtime's (PS2Recomp's
// ps2xRuntime/src/main.cpp, compiled here as ps2x_runtime_main).
//
//   drakengard2                     the installed game: when it is not
//                                  installed yet, the setup window first
//                                  (ui/wizard.cpp), which copies it from the
//                                  player's own disc
//   drakengard2 --setup             the setup window even when installed
//   drakengard2 --install <disc>    the same install from the command line
//                                  (<disc>: the .iso, or the folder holding
//                                  the disc's files)
//   drakengard2 <guest executable>  the runtime on that file, as it is: what
//                                  tools/play.sh, tools/run_test.sh and the
//                                  recording scripts do
//
// The game is installed in installBase() (install/install.h): the folder of
// this program, or DRAKENGARD2_INSTALL_BASE.
#include "install/install.h"
#include "ui/ui.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

int ps2x_runtime_main(int argc, char *argv[]);

namespace
{
    using namespace dodsetup;

    // The arguments after the program's name, as UTF-8 whatever the code page.
    std::vector<std::string> arguments(int argc, char *argv[])
    {
        std::vector<std::string> out;
#if defined(_WIN32)
        (void)argc;
        (void)argv;
        int count = 0;
        if (wchar_t **wide = CommandLineToArgvW(GetCommandLineW(), &count))
        {
            for (int i = 1; i < count; ++i)
                out.push_back(utf8(fs::path(wide[i])));
            LocalFree(wide);
        }
#else
        for (int i = 1; i < argc; ++i)
            out.emplace_back(argv[i]);
#endif
        return out;
    }

    void setDefault(const char *name, const char *value)
    {
        if (const char *set = std::getenv(name); set && *set)
            return;
#if defined(_WIN32)
        _putenv_s(name, value);
#else
        setenv(name, value, 0);
#endif
    }

    // What tools/game_env.sh and tools/play.sh set for a game started from a
    // source tree. Keep the two in step.
    void defaultEnvironment()
    {
        setDefault("PS2X_DEBUG_PANEL", "0");
    }

#if defined(_WIN32)
    // Make `handle` the process's standard output and error, as a parent's
    // redirection would: the Win32 handles and the C runtime's descriptors 1
    // and 2, which the streams already use. (Not freopen: it moves the
    // streams onto new descriptors and leaves 1 and 2 without a handle.)
    void outputTo(HANDLE handle)
    {
        SetStdHandle(STD_OUTPUT_HANDLE, handle);
        SetStdHandle(STD_ERROR_HANDLE, handle);
        // Started with no standard handles at all (a double click), the
        // streams have no descriptor yet: give them one first.
        FILE *ignored = nullptr;
        if (_fileno(stdout) < 0)
            freopen_s(&ignored, "NUL", "w", stdout);
        if (_fileno(stderr) < 0)
            freopen_s(&ignored, "NUL", "w", stderr);
        const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_TEXT | _O_APPEND);
        if (fd < 0)
            return;
        _dup2(fd, 1);
        _dup2(fd, 2);
        if (_fileno(stdout) > 2)
            _dup2(fd, _fileno(stdout));
        if (_fileno(stderr) > 2)
            _dup2(fd, _fileno(stderr));
        if (fd > 2 && fd != _fileno(stdout) && fd != _fileno(stderr))
            _close(fd);
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        std::setvbuf(stderr, nullptr, _IONBF, 0);
    }

    DWORD WINAPI flushOutput(LPVOID)
    {
        for (;;)
        {
            Sleep(200);
            std::fflush(stdout);
        }
    }
#endif

    // The Windows build is a windowed program, so that a double click opens
    // no console. What it prints goes where a parent redirects it (the logs
    // of the tools here), else to the console of the terminal that started
    // it, else to drakengard2.log in `folder`, the run before it kept as
    // drakengard2.prev.log.
    void routeOutput(const fs::path &folder)
    {
#if defined(_WIN32)
        const HANDLE current = GetStdHandle(STD_ERROR_HANDLE);
        if (current != nullptr && current != INVALID_HANDLE_VALUE && GetFileType(current) != FILE_TYPE_UNKNOWN)
            return;
        if (AttachConsole(ATTACH_PARENT_PROCESS))
        {
            const HANDLE console = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (console != INVALID_HANDLE_VALUE)
                outputTo(console);
            return;
        }
        std::error_code ec;
        fs::create_directories(folder, ec);
        const fs::path log = folder / L"drakengard2.log";
        fs::rename(log, folder / L"drakengard2.prev.log", ec);
        // Append-only, so that the two streams never overwrite each other.
        const HANDLE file = CreateFileW(log.c_str(), FILE_APPEND_DATA | SYNCHRONIZE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        outputTo(file);
        // A line at a time into a file is a write, and under an antivirus's
        // scan a slow one, on whichever thread printed it: the game's lines
        // are buffered and written out five times a second. Errors are not,
        // so that the file ends where a crash did.
        static char buffer[1u << 16];
        std::setvbuf(stdout, buffer, _IOFBF, sizeof(buffer));
        if (const HANDLE thread = CreateThread(nullptr, 0, flushOutput, nullptr, 0, nullptr))
            CloseHandle(thread);
#else
        (void)folder;
#endif
    }

    // The game is started in a process of its own after the setup window: the
    // runtime then opens the first window of its process, as it always has.
    // Returns only if that could not be done.
    void restartWithoutArguments()
    {
        const fs::path self = executablePath();
#if defined(_WIN32)
        std::wstring command = L"\"" + self.wstring() + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (CreateProcessW(self.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup,
                           &process))
        {
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            std::exit(0);
        }
#else
        const std::string path = self.string();
        char *const arguments[] = {const_cast<char *>(path.c_str()), nullptr};
        execv(path.c_str(), arguments);
#endif
    }

    void noWindow(const fs::path &base)
    {
        const std::string text = "Setup could not open its window.\n\n"
                                 "The game can be installed from a command prompt instead:\n\n"
                                 "drakengard2 --install <the disc's .iso, or the folder holding its files>\n\n"
                                 "It is installed in " +
                                 utf8(base);
#if defined(_WIN32)
        std::wstring wide(text.size() + 1u, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), static_cast<int>(wide.size()));
        MessageBoxW(nullptr, wide.c_str(), L"Drakengard 2 Recompiled", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
#endif
        std::fprintf(stderr, "%s\n", text.c_str());
    }

    int usage()
    {
        std::printf("usage: drakengard2                      start the game (the setup first, if it is not installed)\n"
                    "       drakengard2 --setup              open the setup\n"
                    "       drakengard2 --install <disc>     install from an .iso or the folder holding the disc's files\n"
                    "       drakengard2 <guest executable>   run the runtime on that file\n");
        return 1;
    }
}

int main(int argc, char *argv[])
{
    routeOutput(installBase());
    const std::vector<std::string> args = arguments(argc, argv);
    if (!args.empty() && (args[0] == "--help" || args[0] == "-h"))
        return usage();
    if (!args.empty() && args[0] == "--install")
        return args.size() == 2 ? installCli(installBase(), pathFromUtf8(args[1])) : usage();
    const bool setup = !args.empty() && args[0] == "--setup";
    if (setup && args.size() != 1)
        return usage();
    if (!args.empty() && !setup)
        return ps2x_runtime_main(argc, argv);

    const fs::path base = installBase();
    std::error_code ec;
    fs::create_directories(base, ec);
    if (setup || !installed(base).ready())
    {
        const int result = runInstaller(base);
        if (result < 0)
        {
            noWindow(base);
            return 1;
        }
        if (result != 0)
            return 0; // the player quit
        std::fflush(nullptr);
        restartWithoutArguments();
    }

    // settings.ini, the memory cards and the guest executable are found from here.
    fs::current_path(base, ec);
    if (ec)
    {
        std::fprintf(stderr, "cannot enter %s: %s\n", utf8(base).c_str(), ec.message().c_str());
        return 1;
    }
    defaultEnvironment();
    std::string boot = bootPath();
    char *runtimeArguments[] = {argv[0], boot.data(), nullptr};
    return ps2x_runtime_main(2, runtimeArguments);
}
