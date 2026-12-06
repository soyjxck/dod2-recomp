// Drakengard 2 (SLUS-21373): the voices the game is given, English or
// Japanese. [game] voices in settings.ini (DRAKENGARD2_VOICES), read when the
// game starts; src/overrides.cpp puts it in.
//
// The Japanese voices are the community's undub (swosho's, v1.0a): the US
// disc with the four archives D_BGM, D_IMAGE, D_MOVIE and D_VOICE taken from
// the Japanese release, everything else, the executable included, as it was.
// The setup installs it from the patch or from a patched image, and keeps
// the undub's archives in game/undub beside the English ones (the launcher's
// Game::discVariants, src/main.cpp). With `japanese`, that folder is the
// runtime's disc overlay (runtime/ps2_disc_overlay.h): every file of it is
// given to the game in the place of the disc's own of the same name, by
// whatever way the game asks for it. With `english`, or with no undub beside
// the game, the disc is read as it is, which is the undub too where it was
// installed as the game itself.
//
// Nothing else changes: the game finds its files by name, and the subtitles,
// the pictures and the executable are the same in both.

#include "game.h"
#include "runtime/ps2_disc_overlay.h"
#include "runtime/ps2_settings.h"

#include <filesystem>
#include <iostream>
#include <string>

void drakengard2::installVoices(PS2Runtime &)
{
    const char *asked = ps2x::setting("DRAKENGARD2_VOICES", "game.voices");
    if (asked == nullptr || ps2x::settings_detail::lowered(asked) != "japanese")
        return;
    const std::filesystem::path folder = PS2Runtime::getIoPaths().cdRoot / "undub";
    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec))
    {
        std::cerr << "[voices] japanese: no undub beside the game (" << folder.string()
                  << "); the disc's own voices are played" << std::endl;
        return;
    }
    if (ps2x::disc::setOverlay(folder))
        std::cerr << "[voices] japanese: the undub's files in " << folder.string() << std::endl;
}
