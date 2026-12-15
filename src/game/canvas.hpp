// The low-resolution canvas the whole game is drawn on, scaled up to the
// window by a whole number so every pixel stays square and sharp.
//
// The canvas is at least 640x360. At 1280x720 it is shown at 2x, at 1920x1080
// at 3x, at 2560x1440 at 4x and at 3840x2160 at 6x. Other window shapes get a
// slightly larger canvas rather than black bars (e.g. 1280x800 -> 640x400).
#pragma once
#include "raylib.h"

struct Canvas {
    static constexpr int kBaseW = 640, kBaseH = 360;
    static constexpr int kMaxW = 960, kMaxH = 540;

    int w = kBaseW, h = kBaseH;
    int scale = 1, offX = 0, offY = 0;
    RenderTexture2D rt{};

    void update();  // follow the window size
    void begin();
    void end();
    void present(Color border) const;
    Vector2 toCanvas(Vector2 screen) const;
    Image capture() const;  // canvas pixels, upright
    void unload();
};
