// State shared by every screen: the window canvas, settings, the saved game
// and which screen or menu is showing.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../core/rng.hpp"
#include "../core/rules.hpp"
#include "canvas.hpp"
#include "settings.hpp"

// Menus drawn over the current screen.
enum class Overlay { None, Pause, Settings, Help, ConfirmNew, Win, ConfirmSeal, Workshop, Collection, Pack, Album };

// Screen changes asked for during a frame, carried out at its end.
enum class Request { None, Play, NewGame, Title, Quit, Sealed };  // Sealed: a deck was just sealed

struct App {
    Canvas canvas;
    Settings settings;
    fc::GameState game;
    bool hasSave = false;       // there is a game to continue
    bool inGame = false;        // the table is showing (otherwise the title)
    Overlay overlay = Overlay::None;
    Overlay returnTo = Overlay::None;  // where Settings and Help go back to
    Request request = Request::None;
    bool quit = false;          // leave the main loop
    double clock = 0;           // seconds since start, for animation
    bool scripted = false;      // driven by a test script
    uint64_t seed = 0;
    float saveTimer = 0;        // autosave countdown
    bool saveSoon = false;      // something worth saving changed
    int nextRule = 0;           // House Rule picked for the next deck (fc::Rule)
    int lastSeals = 0;          // Seals paid by the deck just sealed
    std::vector<std::string> notice;  // a few lines shown in the corner for a while
    float noticeTime = 0;             // seconds left to show them

    bool loadGame();
    bool saveGame();
    void resetGame();
    void applyAudio() const;
    void setFullscreen(bool on);
    void openOverlay(Overlay o);
};
