// The installer's pages (install/install.h does the work; ui/ui.h has what
// comes from the platform). The player adds their disc - an .iso, or the
// folder holding its files, picked or dropped on the window - it is checked
// as it is added, and a light shows what is still needed.
//
//   Welcome -> Game disc -> Install (space check) -> Installing -> Done / Failed
//
// Every size is in units of the font size and every position is relative to
// the window, so the pages are the same at any display scale.
#include "ui/ui.h"
#include "install/install.h"

#if defined(DRAKENGARD2_SETUP_UI)
#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"
#include "rlgl.h"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <mutex>
#include <thread>

#ifndef DRAKENGARD2_VERSION_STRING
#define DRAKENGARD2_VERSION_STRING "dev"
#endif

namespace dodsetup
{
    namespace
    {
        enum class Page { Welcome, Disc, Confirm, Installing, Done, Failed };

        const ImU32 kOk = IM_COL32(92, 184, 92, 255);
        const ImU32 kWarn = IM_COL32(217, 164, 65, 255);
        const ImVec4 kErrText = ImVec4(0.90f, 0.33f, 0.35f, 1.0f);
        const ImVec4 kDimText = ImVec4(0.58f, 0.58f, 0.63f, 1.0f);

        std::string gb(uint64_t bytes)
        {
            char text[32];
            if (bytes >= (1ull << 30))
                std::snprintf(text, sizeof(text), "%.1f GB", bytes / 1073741824.0);
            else
                std::snprintf(text, sizeof(text), "%.0f MB", bytes / 1048576.0 + 0.5);
            return text;
        }

        void style()
        {
            ImGuiStyle &s = ImGui::GetStyle();
            ImGui::StyleColorsDark(&s);
            s.WindowPadding = ImVec2(0, 0);
            s.FramePadding = ImVec2(14, 7);
            s.ItemSpacing = ImVec2(10, 8);
            s.FrameRounding = 4;
            s.ChildRounding = 0;
            s.GrabRounding = 4;
            s.WindowBorderSize = 0;
            s.ChildBorderSize = 0;
            s.ScrollbarSize = 12;
            ImVec4 *c = s.Colors;
            c[ImGuiCol_WindowBg] = ImVec4(0.059f, 0.059f, 0.071f, 1);
            c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
            c[ImGuiCol_Text] = ImVec4(0.91f, 0.90f, 0.89f, 1);
            c[ImGuiCol_TextDisabled] = kDimText;
            c[ImGuiCol_Button] = ImVec4(0.17f, 0.17f, 0.20f, 1);
            c[ImGuiCol_ButtonHovered] = ImVec4(0.25f, 0.25f, 0.29f, 1);
            c[ImGuiCol_ButtonActive] = ImVec4(0.31f, 0.31f, 0.36f, 1);
            c[ImGuiCol_PlotHistogram] = ImVec4(0.13f, 0.22f, 0.62f, 1);
            c[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.13f, 0.15f, 1);
            c[ImGuiCol_Separator] = ImVec4(0.20f, 0.20f, 0.23f, 1);
            c[ImGuiCol_NavCursor] = ImVec4(0.85f, 0.25f, 0.28f, 1);
            c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
        }

        // A path in dim text, on one line: if it does not fit, its middle
        // gives way to "..." (the drive and the file name tell paths apart).
        void pathLine(const char *prefix, const fs::path &p)
        {
            const std::string s = utf8(p), pre = prefix;
            const float available = ImGui::GetContentRegionAvail().x;
            const auto width = [](const std::string &text) { return ImGui::CalcTextSize(text.c_str()).x; };
            std::string out = pre + s;
            if (width(out) > available)
            {
                const auto lead = [&](size_t i)
                {
                    while (i > 0 && i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80)
                        --i;
                    return i;
                };
                // keep [0, head) and [tail, end), taking from the longer side
                size_t head = s.size() / 2, tail = s.size() / 2;
                for (;;)
                {
                    out = pre + s.substr(0, lead(head)) + "..." + s.substr(lead(tail));
                    if (width(out) <= available || (head == 0 && tail == s.size()))
                        break;
                    if (head > 0 && head >= s.size() - tail)
                        --head;
                    else
                        ++tail;
                }
            }
            ImGui::TextDisabled("%s", out.c_str());
        }

        // a bullet whose text wraps under itself
        void bullet(const char *text)
        {
            ImGui::Bullet();
            ImGui::PushTextWrapPos(0);
            ImGui::TextUnformatted(text);
            ImGui::PopTextWrapPos();
        }

        // a status light at the start of a line of text
        void light(ImU32 colour, bool filled)
        {
            const float h = ImGui::GetTextLineHeight(), r = h * 0.28f;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const ImVec2 centre(p.x + h * 0.5f, p.y + h * 0.5f);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            if (filled)
                draw->AddCircleFilled(centre, r, colour);
            else
                draw->AddCircle(centre, r, colour, 0, h * 0.09f);
            ImGui::Dummy(ImVec2(h, h));
            ImGui::SameLine();
        }

        struct Wizard
        {
            fs::path base;
            Page page = Page::Welcome;
            bool pageNew = true;
            Status have;
            Source disc;                    // what the player added
            std::vector<std::string> notes; // why the last files added were refused
            struct Check
            {
                fs::path path;
                std::future<std::pair<Source, std::string>> result;
            };
            std::vector<Check> checks; // files being recognised
            char typed[1024] = "";     // the path field, where there is no picker

            // the install, on its own thread
            std::thread worker;
            std::atomic<bool> cancel{false}, finished{false};
            std::atomic<uint64_t> done{0}, total{1};
            std::mutex whatMutex;
            std::string what, error;
            bool ok = false;
            std::chrono::steady_clock::time_point started;

            // tests: DRAKENGARD2_SETUP_AUTO=<n> presses the primary button of
            // the next n pages; with DRAKENGARD2_SETUP_GRAB=<prefix> every
            // page is saved as <prefix>_<n>.png
            int pageFrames = 0, autoLeft = 0, grabs = 0;
            std::string grab;

            float u() const { return ImGui::GetFontSize(); }

            void go(Page next)
            {
                page = next;
                pageNew = true;
                pageFrames = 0;
            }

            // the primary button of a page, in the accent colour
            bool primary(const char *label, float width, bool enabled = true)
            {
                ImGui::BeginDisabled(!enabled);
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.13f, 0.22f, 0.62f, 1));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.17f, 0.28f, 0.74f, 1));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.22f, 0.34f, 0.84f, 1));
                const bool pressed = ImGui::Button(label, ImVec2(width, 0));
                ImGui::PopStyleColor(3);
                ImGui::EndDisabled();
                if (enabled && autoLeft > 0 && pageFrames >= 45)
                {
                    --autoLeft;
                    return true;
                }
                return pressed;
            }

            // Called once the frame is drawn.
            void testGrab()
            {
                if (grab.empty() || pageFrames != 30)
                    return;
                rlDrawRenderBatchActive(); // what ImGui drew is still queued
                Image shot{};
                shot.width = GetRenderWidth();
                shot.height = GetRenderHeight();
                shot.mipmaps = 1;
                shot.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
                shot.data = rlReadScreenPixels(shot.width, shot.height);
                ExportImage(shot, (grab + "_" + std::to_string(grabs++) + ".png").c_str());
                UnloadImage(shot);
            }

            void add(const std::vector<fs::path> &paths)
            {
                if (paths.empty())
                    return;
                notes.clear();
                for (const fs::path &path : paths)
                    checks.push_back({path, std::async(std::launch::async, [path]
                                                       {
                                                           Source source;
                                                           std::string err;
                                                           if (!identify(path, &source, &err))
                                                               source = Source();
                                                           return std::make_pair(source, err);
                                                       })});
            }

            void pollChecks()
            {
                for (size_t i = 0; i < checks.size();)
                {
                    if (checks[i].result.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                    {
                        ++i;
                        continue;
                    }
                    auto [source, err] = checks[i].result.get();
                    const fs::path &path = checks[i].path;
                    if (source.set())
                        disc = source;
                    else
                        notes.push_back(utf8(path.filename().empty() ? path : path.filename()) + ": " + err);
                    checks.erase(checks.begin() + static_cast<long>(i));
                }
            }

            void pollDrops()
            {
                if (!IsFileDropped())
                    return;
                const FilePathList dropped = LoadDroppedFiles();
                std::vector<fs::path> paths;
                for (unsigned int i = 0; i < dropped.count; ++i)
                    paths.push_back(pathFromUtf8(dropped.paths[i]));
                UnloadDroppedFiles(dropped);
                if (page == Page::Welcome || page == Page::Disc || page == Page::Confirm)
                {
                    add(paths);
                    if (page == Page::Welcome)
                        go(Page::Disc);
                }
            }

            // After a native dialog the window never saw the keys and buttons go up.
            void forgetInput()
            {
                ImGui::GetIO().ClearInputKeys();
                ImGui::GetIO().ClearInputMouse();
            }

            void addButtons()
            {
                const float width = u() * 8;
                if (pickersAvailable())
                {
                    if (ImGui::Button("Add File...", ImVec2(width, 0)))
                    {
                        add(pickFiles(GetWindowHandle(), "Add your Drakengard 2 disc image"));
                        forgetInput();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Add Folder...", ImVec2(width, 0)))
                    {
                        const fs::path folder = pickFolder(GetWindowHandle(), "The folder that holds the disc's files");
                        if (!folder.empty())
                            add({folder});
                        forgetInput();
                    }
                }
                else
                {
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - width - ImGui::GetStyle().ItemSpacing.x);
                    const bool entered = ImGui::InputTextWithHint("##path", "the path of the .iso, or of the folder",
                                                                  typed, sizeof(typed),
                                                                  ImGuiInputTextFlags_EnterReturnsTrue);
                    ImGui::SameLine();
                    if ((ImGui::Button("Add", ImVec2(width, 0)) || entered) && typed[0] != '\0')
                    {
                        add({pathFromUtf8(typed)});
                        typed[0] = '\0';
                    }
                }
                if (!checks.empty())
                {
                    ImGui::SameLine();
                    ImGui::AlignTextToFramePadding();
                    static const char *const dots[] = {"", ".", "..", "..."};
                    ImGui::TextDisabled("Checking%s", dots[static_cast<int>(ImGui::GetTime() * 3) % 4]);
                }
                ImGui::TextDisabled("A file or folder can also be dropped onto this window.");
                for (const std::string &note : notes)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, kErrText);
                    ImGui::TextWrapped("%s", note.c_str());
                    ImGui::PopStyleColor();
                }
            }

            void heading(const char *text)
            {
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.45f);
                ImGui::TextUnformatted(text);
                ImGui::PopFont();
                ImGui::Spacing();
            }

            void para(const char *text)
            {
                ImGui::PushTextWrapPos(0);
                ImGui::TextUnformatted(text);
                ImGui::PopTextWrapPos();
                ImGui::Spacing();
            }

            // ---- the pages ----------------------------------------------

            void pageWelcome()
            {
                heading("Welcome");
                if (have.ready())
                {
                    para("Drakengard 2 is installed. You can start it, or install it again from your disc.");
                }
                else
                {
                    para("This copies Drakengard 2 from your own copy of the game. You will need:");
                    ImGui::Indent(u());
                    bullet("the game disc, US release (SLUS-21373): an .iso image of it, or a folder holding its files");
                    bullet("about 3.3 GB of free space");
                    ImGui::Unindent(u());
                    ImGui::Spacing();
                    para("Nothing is changed in what you add. Your saves are kept if you install again.");
                }
                pathLine(have.ready() ? "Installed in " : "Installing to ", base);
            }

            void pageDisc()
            {
                heading("Game disc");
                para("Add your disc below. It is checked as it is added.");
                const bool added = disc.set();
                light(added || have.disc ? kOk : kWarn, added || have.disc);
                ImGui::TextUnformatted("Game disc (SLUS-21373)");
                const float indent = ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.x;
                ImGui::Indent(indent);
                if (added)
                    pathLine("", disc.path);
                else if (have.disc)
                    ImGui::TextDisabled("Installed");
                else
                {
                    ImGui::PushTextWrapPos(0);
                    ImGui::TextDisabled("Add the .iso with Add File, or the folder holding the disc's files "
                                        "(SYSTEM.CNF, SLUS_213.73, ...) with Add Folder.");
                    ImGui::PopTextWrapPos();
                }
                ImGui::Unindent(indent);
                ImGui::Spacing();
                ImGui::Spacing();
                addButtons();
            }

            void pageConfirm()
            {
                heading("Install");
                if (!disc.set())
                {
                    para("Nothing new to install.");
                    return;
                }
                const uint64_t need = disc.bytes, space = freeBytes(base);
                para("Ready to install:");
                if (ImGui::BeginTable("plan", 2, ImGuiTableFlags_SizingStretchProp))
                {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted("Game disc");
                    ImGui::TableNextColumn();
                    ImGui::TextDisabled("%s", gb(need).c_str());
                    ImGui::EndTable();
                }
                ImGui::Separator();
                ImGui::Text("Needs %s; %s free on the drive.", gb(need).c_str(), gb(space).c_str());
                pathLine("To ", base);
                if (space != 0 && need > space)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, kErrText);
                    ImGui::TextWrapped("Not enough space. Free %s and come back.", gb(need - space).c_str());
                    ImGui::PopStyleColor();
                }
            }

            void pageInstalling()
            {
                heading("Installing");
                std::string step;
                {
                    const std::lock_guard<std::mutex> guard(whatMutex);
                    step = what;
                }
                ImGui::TextUnformatted(step.empty() ? "Starting..." : step.c_str());
                ImGui::Spacing();
                const uint64_t d = done, t = total != 0 ? total.load() : 1;
                char overlay[64] = "";
                if (!step.empty())
                    std::snprintf(overlay, sizeof(overlay), "%s of %s", gb(d).c_str(), gb(t).c_str());
                ImGui::ProgressBar(static_cast<float>(static_cast<double>(d) / static_cast<double>(t)),
                                   ImVec2(-FLT_MIN, u() * 1.6f), overlay);
                ImGui::Spacing();
                const double seconds =
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
                if (seconds > 3 && d > 0 && d < t)
                {
                    const double rate = d / seconds, left = (t - d) / rate;
                    ImGui::TextDisabled("%.0f MB/s, about %d min %02d s left", rate / 1048576.0,
                                        static_cast<int>(left) / 60, static_cast<int>(left) % 60);
                }
                if (cancel)
                    ImGui::TextDisabled("Cancelling...");
            }

            void pageDone()
            {
                heading("Installed");
                para("Drakengard 2 is ready to play.");
                pathLine("In ", base);
            }

            void pageFailed()
            {
                heading(cancel ? "Cancelled" : "Installation failed");
                if (!cancel)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, kErrText);
                    ImGui::PushTextWrapPos(0);
                    ImGui::TextUnformatted(error.c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::PopStyleColor();
                    ImGui::Spacing();
                }
                para(have.ready() ? "What was being copied has been removed; the game that was installed is as it was."
                                  : "What was being copied has been removed.");
            }

            void startInstall()
            {
                cancel = false;
                finished = false;
                done = 0;
                total = 1;
                {
                    const std::lock_guard<std::mutex> guard(whatMutex);
                    what.clear();
                }
                started = std::chrono::steady_clock::now();
                const Source source = disc;
                worker = std::thread([this, source]
                                     {
                                         std::string err;
                                         ok = install(
                                             base, source,
                                             [this](uint64_t d, uint64_t t, const std::string &step)
                                             {
                                                 done = d;
                                                 total = t != 0 ? t : 1;
                                                 {
                                                     const std::lock_guard<std::mutex> guard(whatMutex);
                                                     what = step;
                                                 }
                                                 return !cancel.load();
                                             },
                                             &err);
                                         error = err;
                                         finished = true;
                                     });
                go(Page::Installing);
            }

            // ---- the frame ----------------------------------------------

            // returns -1 to go on, else runInstaller's result
            int frame()
            {
                ++pageFrames;
                pollDrops();
                pollChecks();
                if (page == Page::Installing && finished)
                {
                    worker.join();
                    have = installed(base);
                    if (ok)
                    {
                        disc = Source();
                        go(Page::Done);
                    }
                    else
                        go(Page::Failed);
                }
                const ImGuiIO &io = ImGui::GetIO();
                ImGui::SetNextWindowPos(ImVec2(0, 0));
                ImGui::SetNextWindowSize(io.DisplaySize);
                ImGui::Begin("##setup", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
                const float U = u(), pad = U * 1.6f, footer = U * 3.4f, side = U * 12;
                ImDrawList *draw = ImGui::GetWindowDrawList();
                draw->AddRectFilled(ImVec2(0, 0), ImVec2(side, io.DisplaySize.y), IM_COL32(22, 22, 27, 255));

                // the side: title and steps
                ImGui::SetCursorPos(ImVec2(pad, pad));
                ImGui::BeginGroup();
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
                ImGui::TextUnformatted("DRAKENGARD 2");
                ImGui::PopFont();
                ImGui::TextDisabled("Recompiled  -  Setup");
                ImGui::Dummy(ImVec2(0, U * 1.5f));
                const char *const steps[] = {"Welcome", "Game disc", "Install"};
                const int at = page == Page::Welcome ? 0 : page == Page::Disc ? 1 : 2;
                for (int i = 0; i < 3; ++i)
                {
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    if (i == at)
                    {
                        draw->AddRectFilled(ImVec2(p.x - pad, p.y - 2),
                                            ImVec2(p.x - pad + U * 0.22f, p.y + ImGui::GetTextLineHeight() + 2),
                                            IM_COL32(34, 56, 158, 255));
                        ImGui::TextUnformatted(steps[i]);
                    }
                    else
                        ImGui::TextDisabled("%s", steps[i]);
                    ImGui::Dummy(ImVec2(0, U * 0.3f));
                }
                ImGui::EndGroup();
                ImGui::SetCursorPos(ImVec2(pad, io.DisplaySize.y - pad - ImGui::GetTextLineHeight()));
                ImGui::TextDisabled("Version %s", DRAKENGARD2_VERSION_STRING);

                // the page
                ImGui::SetCursorPos(ImVec2(side + pad, pad));
                ImGui::BeginChild("page", ImVec2(io.DisplaySize.x - side - pad * 2, io.DisplaySize.y - pad - footer),
                                  ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
                switch (page)
                {
                case Page::Welcome: pageWelcome(); break;
                case Page::Disc: pageDisc(); break;
                case Page::Confirm: pageConfirm(); break;
                case Page::Installing: pageInstalling(); break;
                case Page::Done: pageDone(); break;
                case Page::Failed: pageFailed(); break;
                }
                ImGui::EndChild();

                // the buttons, right-aligned
                const float width = U * 7.5f, gap = ImGui::GetStyle().ItemSpacing.x;
                ImGui::SetCursorPos(ImVec2(side + pad, io.DisplaySize.y - footer + U * 0.4f));
                draw->AddLine(ImVec2(side, io.DisplaySize.y - footer), ImVec2(io.DisplaySize.x, io.DisplaySize.y - footer),
                              IM_COL32(40, 40, 46, 255));
                const auto atRight = [&](int count)
                { ImGui::SetCursorPosX(io.DisplaySize.x - pad - count * width - (count - 1) * gap); };
                const bool focus = pageNew && io.NavVisible;
                pageNew = false;
                int result = -1;
                const bool busy = !checks.empty();
                switch (page)
                {
                case Page::Welcome:
                    atRight(have.ready() ? 3 : 2);
                    if (ImGui::Button("Quit", ImVec2(width, 0)))
                        result = 1;
                    ImGui::SameLine();
                    if (have.ready())
                    {
                        if (ImGui::Button("Install Again", ImVec2(width, 0)))
                            go(Page::Disc);
                        ImGui::SameLine();
                        if (focus)
                            ImGui::SetKeyboardFocusHere();
                        if (primary("Start Game", width))
                            result = 0;
                    }
                    else
                    {
                        if (focus)
                            ImGui::SetKeyboardFocusHere();
                        if (primary("Next", width))
                            go(Page::Disc);
                    }
                    break;
                case Page::Disc:
                    atRight(2);
                    if (ImGui::Button("Back", ImVec2(width, 0)))
                        go(Page::Welcome);
                    ImGui::SameLine();
                    if (focus)
                        ImGui::SetKeyboardFocusHere();
                    if (primary("Next", width, disc.set() && !busy))
                        go(Page::Confirm);
                    break;
                case Page::Confirm:
                {
                    const uint64_t space = freeBytes(base);
                    atRight(2);
                    if (ImGui::Button("Back", ImVec2(width, 0)))
                        go(Page::Disc);
                    ImGui::SameLine();
                    if (focus)
                        ImGui::SetKeyboardFocusHere();
                    if (primary("Install", width, disc.set() && !busy && !(space != 0 && disc.bytes > space)))
                        startInstall();
                    break;
                }
                case Page::Installing:
                    atRight(1);
                    ImGui::BeginDisabled(cancel.load());
                    if (ImGui::Button("Cancel", ImVec2(width, 0)))
                        cancel = true;
                    ImGui::EndDisabled();
                    break;
                case Page::Done:
                    atRight(2);
                    if (ImGui::Button("Quit", ImVec2(width, 0)))
                        result = 1;
                    ImGui::SameLine();
                    if (focus)
                        ImGui::SetKeyboardFocusHere();
                    if (primary("Start Game", width))
                        result = 0;
                    break;
                case Page::Failed:
                    atRight(2);
                    if (ImGui::Button("Quit", ImVec2(width, 0)))
                        result = 1;
                    ImGui::SameLine();
                    if (focus)
                        ImGui::SetKeyboardFocusHere();
                    if (primary("Back", width))
                    {
                        cancel = false;
                        go(disc.set() ? Page::Confirm : Page::Disc);
                    }
                    break;
                }
                ImGui::End();
                return result;
            }
        };
    }

    int runInstaller(const fs::path &base)
    {
        // raylib's own log goes to stdout; the setup has nothing to say there.
        SetTraceLogLevel(LOG_WARNING);
        InitWindow(900, 560, "Drakengard 2 Recompiled Setup");
        if (!IsWindowReady())
        {
            SetTraceLogLevel(LOG_INFO);
            return -1;
        }
        // A window in pixels: make it the same size on every display. On a
        // Mac the window is in points already.
        float scale = 1.0f;
#if !defined(__APPLE__)
        scale = std::clamp(GetWindowScaleDPI().y, 1.0f, 4.0f);
        if (scale > 1.0f)
        {
            const int monitor = GetCurrentMonitor();
            const int width = static_cast<int>(900 * scale), height = static_cast<int>(560 * scale);
            SetWindowSize(width, height);
            const Vector2 origin = GetMonitorPosition(monitor);
            SetWindowPosition(static_cast<int>(origin.x) + std::max(0, (GetMonitorWidth(monitor) - width) / 2),
                              static_cast<int>(origin.y) + std::max(0, (GetMonitorHeight(monitor) - height) / 2));
        }
#endif
        SetExitKey(KEY_NULL);
        SetTargetFPS(60);

        rlImGuiBeginInitImGui();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        const float fontSize = 18.0f * scale;
        const std::string font = defaultFont();
        if (!font.empty())
            if (ImFont *loaded = io.Fonts->AddFontFromFileTTF(font.c_str(), fontSize))
                io.FontDefault = loaded;
        rlImGuiEndInitImGui();
        style();
        ImGui::GetStyle().ScaleAllSizes(scale);
        ImGui::GetStyle().FontSizeBase = fontSize;

        int result = 1;
        {
            Wizard wizard;
            wizard.base = base;
            if (const char *count = std::getenv("DRAKENGARD2_SETUP_AUTO"))
                wizard.autoLeft = std::atoi(count);
            if (const char *prefix = std::getenv("DRAKENGARD2_SETUP_GRAB"))
                wizard.grab = prefix;
            if (const char *add = std::getenv("DRAKENGARD2_SETUP_ADD"); add && *add)
                wizard.add({pathFromUtf8(add)});
            wizard.have = installed(base);

            while (!WindowShouldClose())
            {
                BeginDrawing();
                ClearBackground(Color{15, 15, 18, 255});
                rlImGuiBegin();
                const int pressed = wizard.frame();
                rlImGuiEnd();
                wizard.testGrab();
                EndDrawing();
                if (pressed >= 0)
                {
                    result = pressed;
                    break;
                }
            }
            // the window was closed mid-install: stop the install first
            if (wizard.worker.joinable())
            {
                wizard.cancel = true;
                wizard.worker.join();
            }
            for (auto &check : wizard.checks)
                check.result.wait();
        }
        rlImGuiShutdown();
        // Leave raylib as the runtime expects to find it.
        SetTargetFPS(0);
        CloseWindow();
        SetTraceLogLevel(LOG_INFO);
        return result == 0 && installed(base).ready() ? 0 : 1;
    }
}
#else
// Built without the debug UI's libraries (PS2X_ENABLE_DEBUG_UI=OFF): no
// window; drakengard2 --install does the same from the command line.
namespace dodsetup
{
    int runInstaller(const fs::path &)
    {
        return -1;
    }
}
#endif
