#include "app.hpp"

#include "../core/save.hpp"
#include "audio.hpp"
#include "raylib.h"

namespace {
const char* kSaveFile = "save.txt";
}

bool App::loadGame() {
    std::string text;
    fc::GameState loaded;
    const auto path = fc::dataDir() / kSaveFile;
    bool ok = fc::readTextFile(path, text) && fc::deserializeGame(text, loaded);
    if (!ok) {
        // The main file is missing or damaged: fall back to the previous version.
        auto bak = path;
        bak += ".bak";
        ok = fc::readTextFile(bak, text) && fc::deserializeGame(text, loaded);
    }
    if (ok) {
        game = loaded;
        hasSave = true;
    }
    return ok;
}

bool App::saveGame() {
    saveSoon = false;
    saveTimer = 0;
    const bool ok = fc::writeTextFileAtomic(fc::dataDir() / kSaveFile, fc::serializeGame(game));
    if (ok) hasSave = true;
    return ok;
}

void App::resetGame() {
    const uint32_t hints = game.hints;
    game = fc::GameState{};
    game.hints = hints;  // tutorial hints already seen stay seen
}

void App::applyAudio() const {
    audio::setVolumes(settings.music / 10.0f, settings.sfx / 10.0f, settings.rain / 10.0f);
}

void App::setFullscreen(bool on) {
    // Borderless full-screen keeps the desktop resolution: instant to switch
    // and friendly to alt-tab and multiple monitors.
    if (on != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    settings.fullscreen = on;
}

void App::openOverlay(Overlay o) {
    if (o == Overlay::Settings || o == Overlay::Help || o == Overlay::Workshop || o == Overlay::Collection ||
        o == Overlay::Album)
        returnTo = overlay;
    overlay = o;
}
