Third-party software
====================

A packaged Windows build of Drakengard 2 Recompiled (tools/package_win.sh)
contains the software below. The licence texts ship in the package's
`licenses` folder; the libraries raylib bundles and the two fonts Dear
ImGui embeds carry their notices in their own sources, and are named here. The port's own code is under the MIT licence
(`LICENSE.txt` in the package); the program as a whole, which links the
GPL-3.0 runtime, is distributed under the GNU General Public License
version 3.

Linked into the executable
--------------------------

| Software | Licence | Source |
|---|---|---|
| PS2Recomp runtime and launcher (ps2xRuntime, ps2xIOP, ps2xLauncher): our fork of ran-j/PS2Recomp | GPL-3.0 | https://github.com/soyjxck/PS2Recomp |
| raylib 5.5, with the libraries it bundles (stb, miniaudio and others, each under its own permissive licence) | zlib | https://github.com/raysan5/raylib |
| GLFW 3.4, as raylib bundles it | zlib | https://www.glfw.org |
| Dear ImGui 1.92.7, with the ProggyClean font it embeds (Tristan Grimmer, MIT) and ProggyForever (Disco Hello and Tristan Grimmer, MIT) | MIT | https://github.com/ocornut/imgui |
| rlImGui | zlib | https://github.com/raylib-extras/rlImGui |
| Font Awesome 6 Free (the Solid font), as rlImGui embeds it | SIL OFL 1.1 | https://fontawesome.com |
| Vulkan-Headers 1.4.341 | Apache-2.0 or MIT | https://github.com/KhronosGroup/Vulkan-Headers |
| volk 1.4.341, which loads Vulkan's functions | MIT | https://github.com/zeux/volk |
| rcheevos (revision eea6461f, its runtime part: `src/runtime` and `src/util`), which checks the achievements' rules; in the runtime fork as `ps2xRuntime/third_party/rcheevos` | MIT, © 2018 RetroAchievements.org (`rcheevos-LICENSE.txt`) | https://github.com/RetroAchievements/rcheevos |
| XZ Embedded (release 2024-12-30, the decoder: `xz_dec_stream.c`, `xz_dec_lzma2.c`, `xz_crc32.c` and their headers), which reads the compressed parts of a patch the setup applies (the undub's); in the runtime fork as `ps2xRuntime/third_party/xz-embedded` | 0BSD, by Lasse Collin and the XZ Embedded contributors (`xz-embedded-COPYING.txt`) | https://tukaani.org/xz/embedded.html |
| Inter 4.1 (four faces), the launcher's and the setup's typeface, built in by the runtime fork's ps2xLauncher | SIL OFL 1.1 | https://rsms.me/inter |
| The GitHub mark from Octicons, © GitHub Inc., and the Ko-fi icon from Simple Icons: the icons of the launcher's links to the port's page on GitHub and to Ko-fi, built in by the runtime fork's ps2xLauncher as outlines. Both are their owners' trademarks, used only to link to them | MIT and CC0 (`link-icons-LICENSE.txt`) | https://github.com/primer/octicons and https://github.com/simple-icons/simple-icons |

Shipped beside it as DLLs
-------------------------

The FFmpeg libraries decode the game's movies. They are the unmodified LGPL
shared build `ffmpeg-n7.1-241205-lgpl-amd64-shared` from
https://github.com/System233/ffmpeg-msvc-prebuilt, built from the FFmpeg
sources at tag n7.1 (https://github.com/FFmpeg/FFmpeg/tree/n7.1). They are
separate DLLs and can be replaced by another build of the same version.

| Software | Files | Licence | Source |
|---|---|---|---|
| FFmpeg 7.1 | avcodec-61.dll, avutil-59.dll, swresample-5.dll, swscale-8.dll | LGPL-2.1-or-later | https://ffmpeg.org |
| libvpx 1.15.0 | inside avcodec-61.dll | BSD-3-Clause, with a patent grant | https://chromium.googlesource.com/webm/libvpx |
| libwebp | libwebp.dll, libwebpmux.dll, libsharpyuv.dll | BSD-3-Clause | https://chromium.googlesource.com/webm/libwebp |
| libjxl | jxl.dll, jxl_cms.dll, jxl_threads.dll | BSD-3-Clause | https://github.com/libjxl/libjxl |
| Highway | inside the libjxl DLLs | Apache-2.0 or BSD-3-Clause | https://github.com/google/highway |
| skcms | inside jxl_cms.dll | BSD-3-Clause | https://skia.googlesource.com/skcms |
| Brotli | brotlicommon.dll, brotlidec.dll, brotlienc.dll | MIT | https://github.com/google/brotli |
| zlib | zlib1.dll | zlib | https://zlib.net |
| Microsoft Visual C++ runtime | msvcp140.dll, vcruntime140.dll, vcruntime140_1.dll | Microsoft redistributable terms | https://visualstudio.microsoft.com |

Built from source on macOS or Linux, the program uses the system's FFmpeg
instead of these DLLs.

Shipped beside it as data
-------------------------

| Software | Files | Licence | Source |
|---|---|---|---|
| SDL_GameControllerDB (revision f510b744, the copy Drakengard 3 Recompiled ships), the community's mappings for controllers the window library has no layout of its own for; in the repository as `third_party/gamecontrollerdb` | gamecontrollerdb.txt | zlib, © Sam Lantinga | https://github.com/mdqinc/SDL_GameControllerDB |

The game
--------

No part of Drakengard 2 is in this repository. A packaged executable contains
machine code recompiled from the game's own executable, and the player's copy
of the disc supplies everything else. Nor is the undub's patch, or anything
of it: the setup applies the copy a player brings.
