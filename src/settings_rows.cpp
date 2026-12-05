// Drakengard 2 (SLUS-21373): the game's own lines in the settings menu
// (runtime/ps2_settings_menu.h; F2, or L3 and R3 together), which the
// launcher's Settings show as well. The other lines for the picture, the
// sound and the mouse are the runtime's.
//
// What these change while the game runs goes through src/game_settings.h
// (the wider view, the HUD, the buttons shown, a cheat) and the runtime's
// ps2x::setPresentationAspect.

#include "game.h"
#include "game_overrides.h"
#include "game_settings.h"
#include "runtime/ps2_settings.h"
#include "runtime/ps2_settings_menu.h"

#include <cstdlib>
#include <string>

namespace
{
    // The picture's shape after the aspect or the wider view has changed.
    // By now ps2x::setting() gives what the menu has just set. With the
    // wider view on the shape is the game's: scenes in the aspect, the
    // rest 4:3. With it off (or an aspect no wider than 4:3) the game leaves
    // the shape to the runtime, which is told here. "auto" is the window's
    // shape, which the game then follows by itself.
    void shapeChanged(const std::string &)
    {
        const bool widerView = ps2x::settingOn("DRAKENGARD2_WIDESCREEN", "display.widescreen", true);
        const char *asked = ps2x::setting("PS2X_ASPECT", "display.aspect");
        if (asked != nullptr && ps2x::settings_detail::lowered(asked) == "auto")
        {
            drakengard2::setAspectOfWindow(widerView);
            return;
        }
        float across = 0.0f, up = 0.0f;
        if (!ps2x::settingPair("PS2X_ASPECT", "display.aspect", across, up))
            return; // "native": the game's own pixels, from the next start
        const float aspect = across / up;
        if (widerView && aspect > 4.0f / 3.0f + 0.01f)
            drakengard2::setWideAspect(aspect);
        else
        {
            drakengard2::setWideAspect(0.0f);
            ps2x::setPresentationAspect(aspect);
        }
    }

    void apply(PS2Runtime &)
    {
        drakengard2::addSettingRows();
    }
}

void drakengard2::addSettingRows()
{
    // The launcher adds them before it opens, and the game starts in that
    // same process when it could start no other: once is enough.
    static bool added = false;
    if (added)
        return;
    added = true;
    {
        // In the place of the runtime's line, which knows nothing of the wider view.
        ps2x::SettingRow row;
        row.page = "Graphics";
        row.key = "display.aspect";
        row.environment = "PS2X_ASPECT";
        row.label = "Aspect Ratio";
        row.description = "The shape of the picture. Automatic is the shape of the window, or of the screen in "
                          "full screen. With Widescreen on, scenes fill it and the menus and movies stay 4:3.";
        row.choices = {{"auto", "Automatic"}, {"4:3", "4:3"}, {"16:9", "16:9"}, {"16:10", "16:10"},
                       {"21:9", "21:9"}, {"32:9", "32:9"}};
        row.otherwise = 1; // 4:3, the runtime's own when nothing says
        row.apply = &shapeChanged;
        ps2x::addSettingRow(std::move(row));
    }
    {
        ps2x::SettingRow row;
        row.page = "Graphics";
        row.key = "display.widescreen";
        row.environment = "DRAKENGARD2_WIDESCREEN";
        row.after = "display.aspect";
        row.label = "Widescreen";
        row.description = "In a picture wider than 4:3: more of the scene to the sides, or the 4:3 picture stretched.";
        row.choices = {{"on", "More of the Scene"}, {"off", "Stretched"}};
        row.apply = &shapeChanged;
        ps2x::addSettingRow(std::move(row));
    }
    {
        ps2x::SettingRow row;
        row.page = "Graphics";
        row.key = "display.hud";
        row.environment = "DRAKENGARD2_HUD";
        row.after = "display.widescreen";
        row.label = "HUD";
        row.description = "With the wider scene, the gauges, the map and the text over it: in the shape they were "
                          "made, or as wide as the picture.";
        row.choices = {{"fit", "Original Shape"}, {"stretch", "Stretched"}};
        row.apply = [](const std::string &value) { drakengard2::setHudFit(value != "stretch"); };
        ps2x::addSettingRow(std::move(row));
    }
    {
        ps2x::SettingRow row;
        row.page = "Graphics";
        row.key = "display.fov";
        row.environment = "DRAKENGARD2_FOV";
        row.after = "display.hud";
        row.label = "Field of View";
        row.description = "How much of the scene is seen across and up: 120% is a fifth more than the game's own.";
        row.choices = {{"100", "Original"}, {"110", "110%"}, {"120", "120%"}, {"130", "130%"}, {"140", "140%"},
                       {"150", "150%"}};
        row.apply = [](const std::string &value)
        { drakengard2::setFieldOfView(static_cast<float>(std::atof(value.c_str()))); };
        ps2x::addSettingRow(std::move(row));
    }
    {
        ps2x::SettingRow row;
        row.page = "Graphics";
        row.key = "display.renderer";
        row.environment = "PS2X_GS_RENDERER";
        row.after = "display.fov";
        row.label = "Renderer";
        row.description = "What draws the picture: the graphics card, or the processor alone.";
        row.choices = {{"gpu", "Graphics Card"}, {"software", "Software"}};
        row.otherwise = 1; // the runtime's own choice when nothing says
        ps2x::addSettingRow(std::move(row));
    }
    {
        ps2x::SettingRow row;
        row.page = "Controls";
        row.key = "input.prompts";
        row.environment = "DRAKENGARD2_PROMPTS";
        row.label = "Button Prompts";
        row.description = "The buttons the game shows. Automatic follows the controller or the keyboard in use.";
        row.choices = {{"auto", "Automatic"}, {"playstation", "PlayStation"}, {"xbox", "Xbox"},
                       {"switch", "Nintendo Switch"}, {"keyboard", "Keyboard and Mouse"}};
        row.apply = &drakengard2::setButtonPrompts;
        ps2x::addSettingRow(std::move(row));
    }
    {
        // Read when the game starts (src/intro.cpp): a change waits for that.
        ps2x::SettingRow row;
        row.page = "System";
        row.key = "game.skip_intro";
        row.environment = "DRAKENGARD2_SKIP_INTRO";
        row.label = "Skip Intro";
        row.description = "Start at the title screen: the logos are left out and the opening movie is cut "
                          "short as it begins.";
        row.choices = {{"off", "Off"}, {"on", "On"}};
        ps2x::addSettingRow(std::move(row));
    }
    {
        // A page of their own, so that none is turned on by the way.
        ps2x::SettingRow row;
        row.page = "Cheats";
        row.key = "cheats.infinite_health";
        row.environment = "DRAKENGARD2_CHEAT_HEALTH";
        row.label = "Infinite Health";
        row.description = "A cheat. On foot, your health is put back whenever it falls; enemies are hurt as "
                          "usual. It does nothing yet in the missions flown on the dragon.";
        row.choices = {{"off", "Off"}, {"on", "On"}};
        row.apply = [](const std::string &value) { drakengard2::setInfiniteHealth(value == "on"); };
        ps2x::addSettingRow(std::move(row));
    }
}

PS2_REGISTER_GAME_OVERRIDE("Drakengard 2 (USA): settings menu", "SLUS_213.73", drakengard2::kEntryPoint, 0u, apply)
