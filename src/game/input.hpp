// One place that reads mouse, keyboard and gamepad each frame and turns them
// into game actions. Test scripts inject input here instead of the devices.
#pragma once
#include <vector>

#include "raylib.h"

struct Canvas;

struct Input {
    // Mouse, in canvas pixels.
    Vector2 mouse{-1000, -1000};
    bool mouseInside = false;
    bool mouseDown = false, mousePressed = false, mouseReleased = false, mouseMoved = false;
    float wheel = 0;

    // Actions this frame (keyboard or gamepad).
    bool up = false, down = false, left = false, right = false;
    bool confirm = false;     // Enter / gamepad A
    bool back = false;        // Esc / Backspace / gamepad B
    bool shuffle = false;     // Space / gamepad X
    bool autoToggle = false;  // A / gamepad Y
    bool stickers = false;    // S / gamepad left bumper: open a sticker pack
    bool pause = false;       // Esc / gamepad Start
    bool fullscreen = false;  // F11 / Alt+Enter
    bool reloadArt = false;   // F5: read the art folder again
    bool tab = false;
    int buyKey = -1;          // keys 1..9, 0 -> 0..9

    // Input injected by a test script for the next frame.
    struct Injected {
        bool active = false;
        bool hasMouse = false;
        Vector2 mouse{0, 0};
        bool press = false, release = false;
        std::vector<int> keys;  // raylib KEY_* codes
    } injected;

    void update(const Canvas& canvas, float dt);

private:
    bool scriptMouseDown_ = false;
    Vector2 lastMouse_{-1000, -1000};
    float navHold_ = 0, navRepeat_ = 0;
    int navDir_ = -1;
};

extern Input g_in;
