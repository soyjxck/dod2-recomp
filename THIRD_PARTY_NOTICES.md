Third-party software
====================

A packaged build of dod2-recomp (tools/package_win.sh) contains the software
below. The licence texts ship in the package's `licenses` folder.

Linked into the executable
--------------------------

| Software | Licence | Source |
|---|---|---|
| PS2Recomp runtime (ps2xRuntime, ps2xIOP), our fork | GPL-3.0 | https://github.com/soyjxck/PS2Recomp |
| raylib 5.5, with the libraries it bundles (GLFW, stb, miniaudio and others, each under its own permissive licence) | zlib | https://github.com/raysan5/raylib |
| Dear ImGui 1.92.7 | MIT | https://github.com/ocornut/imgui |
| rlImGui | zlib | https://github.com/raylib-extras/rlImGui |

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
| libwebp | libwebp.dll, libwebpmux.dll, libsharpyuv.dll | BSD-3-Clause | https://chromium.googlesource.com/webm/libwebp |
| libjxl | jxl.dll, jxl_cms.dll, jxl_threads.dll | BSD-3-Clause | https://github.com/libjxl/libjxl |
| Brotli | brotlicommon.dll, brotlidec.dll, brotlienc.dll | MIT | https://github.com/google/brotli |
| zlib | zlib1.dll | zlib | https://zlib.net |
| Microsoft Visual C++ runtime | msvcp140.dll, vcruntime140.dll, vcruntime140_1.dll | Microsoft redistributable terms | https://visualstudio.microsoft.com |

The game
--------

No part of Drakengard 2 is in this repository. A packaged executable contains
machine code recompiled from the game's own executable, and the player's copy
of the disc supplies everything else.
