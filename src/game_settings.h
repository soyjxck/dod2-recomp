#pragma once

#include <string>

// Drakengard 2's own settings that can change while the game runs, for a
// settings menu. Any thread may call these; what they set is read by the
// game's thread within a frame. Nothing here reads or writes the settings
// file: src/overrides.cpp gives them their values from it at start.
namespace drakengard2
{
    // [display] widescreen with aspect: the shape the scenes are made for,
    // width over height; 0 for the game's own 4:3. While it is set, the
    // picture's shape in the window is the game's to say (this shape in
    // scenes, 4:3 elsewhere). At 0 the game leaves that to the runtime:
    // [display] aspect, or what ps2x::setPresentationAspect was last given
    // (so a menu changing the aspect with the wider view off calls that).
    float wideAspect();
    void setWideAspect(float widthOverHeight);

    // [display] aspect = auto: the picture takes the shape of the window (of
    // the display, on the whole screen) and follows it as it changes. With
    // `widerView` scenes are made for that shape, as setWideAspect makes
    // them for one; without, the 4:3 picture is stretched to it. It is
    // followed until setWideAspect is called again.
    void setAspectOfWindow(bool widerView);

    // [display] hud: fit (true: the gauges, map and text keep their shape
    // with a wider view) or stretch.
    bool hudFit();
    void setHudFit(bool fit);

    // [display] fov: how much of the scene is seen across and up, in percent
    // of the game's own (100); 50 to 200.
    float fieldOfView();
    void setFieldOfView(float percent);

    // [input] prompts: whose buttons the game shows. auto (by the device in
    // use), playstation, xbox, switch or keyboard.
    void setButtonPrompts(const std::string &asked);

    // [cheats] infinite_health: the player's health is put back as it falls.
    bool infiniteHealth();
    void setInfiniteHealth(bool on);

    // The list of achievements (achievements/list.json, as its text) and
    // the port's version, from src/main.cpp, which has both from the build:
    // before the game starts. Both must stay where they are.
    void setAchievementList(const char *json, const char *version);

    // The game's own lines for the settings menu (ps2x::addSettingRow), added
    // once: by the launcher before it opens, else as the game starts.
    void addSettingRows();
}
