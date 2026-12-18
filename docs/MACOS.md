# Apple Silicon development builds

Build from your own US disc as described in [Building](BUILDING.md). Keep the
extracted files in `game/` for the local disc check. From the repository root run

```sh
cmake --build build --target drakengard2
python3 tools/package_mac.py
```

The packager uses Xcode command line tools and the system disk image tools.
It creates a local app and a drag-to-Applications DMG in
`dist/mac-arm64-<commit>/`. Move the old output directory aside before repeating
a build of the same commit. The bundle contains the executable, libraries,
translations, controller database and notices. It excludes disc files, cards
and player settings. The executable itself contains recompiled code.
Keep this development image private. It has an ad hoc signature. Public
distribution would need a review of the linked libraries, licences and sources,
a supported deployment target, Developer ID signing and notarization.

Open the app and select the disc or extracted folder in Setup. It stores data in
`~/Library/Application Support/Drakengard 2 Recompiled/`. Updating the app leaves
that folder alone. To test with a different folder use `DRAKENGARD2_INSTALL_BASE`.
A controller database named `gamecontrollerdb.txt` in the data folder overrides
the bundled copy. `PS2X_GAMEPAD_DB` can point to a specific file.

## Play directly from the checkout

Double-click [Play.command](../tools/macos/Play.command) to start the existing
disc without installing it a second time. Keep one app under
`dist/mac-arm64-*/`. This shortcut uses the checkout's settings and cards,
separate from the installed app. It selects Metal GPU rendering at 2× for this run.
For a sharper image, use `PS2X_GS_SCALE=3 tools/macos/Play.command`.
The shortcut leaves saved resolution preferences unchanged.

## Verification

Replace the directory below with the one printed by the packager.

```sh
package=dist/mac-arm64-$(git rev-parse --short HEAD)
python3 tools/macos/check_package.py "$package/dod2-recomp-macos-arm64.dmg"
swift tools/macos/probe.swift
python3 tools/macos/benchmark.py "$package/Drakengard 2 Recompiled.app" 3 2 1
```

The disk image test mounts read-only, checks the signature, opens the Spanish
launcher, and captures windowed and borderless output. It uses a fresh folder
under `work/` with a link to the extracted disc. Check the printed capture
sizes against the display's backing scale. A 960 × 540 point window at 2×
produces a 1920 × 1080 capture. Test F11, exclusive mode and moving between
displays manually. The script avoids changing the desktop's display mode.

The benchmark uses separate settings and cards for each scale. Inspect the
last frame in each trial to confirm the same tutorial scene. The printed
rate covers roughly seconds 90–110 of the replay, excluding startup and
PNG capture. Compare repeated runs with other builds idle before changing
defaults. A value below 1 means slower than real time.

The probe lists controllers visible to GameController. The game uses GLFW
through raylib. For physical testing, connect the pad, start the app without
a pad script, check both sticks and triggers, then disconnect and reconnect
during play. Check the prompt layout and the L3 + R3 settings shortcut.

## Metal rendering

New Mac installations default to Metal. Existing installations keep their
saved API. Select Metal in the graphics settings and restart, or run with
`PS2X_GRAPHICS_API=metal` for one session. Keep `renderer = gpu` for native
GS rendering. Set `PS2X_GRAPHICS_API=opengl` to compare with OpenGL.

The Metal backend submits GS draws, texture and depth transfers, window
composition and ImGui through Metal. A CAMetalLayer presents the result.
Raylib still creates an OpenGL context for the host window and input, so
OpenGL initialization appears in the log even during a Metal run. Look for
`[video] Metal` followed by `[metal] GS triangle draw encoded` to confirm that
the game issued native draws. The standalone Swift probe only tests a compute
kernel and texture transfers.

To compare the two renderers, install Pillow in your Python environment and run

```sh
MTL_DEBUG_LAYER=1 python3 tools/macos/compare_metal.py
```

This replays all 154 seconds of the Mission 1 script on separate cards at
2× scale. It checks 13 GS captures and 13 composited window captures,
including the last attack sequence. It fails on a channel
difference greater than 8 out of 255. It prints the folder containing both
sets of images and logs. Pass a path to a different executable as the first
argument to test another build. The replay covers the opening and tutorial.
