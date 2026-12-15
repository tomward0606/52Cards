// A small immediate-mode UI layer: clickable items, keyboard and gamepad
// focus that moves spatially between them, hold-to-repeat, and tooltips.
//
// Items belong to layers; only the topmost layer drawn last frame (e.g. an
// open menu) receives input, so screens underneath go quiet automatically.
#pragma once
#include <string>
#include <vector>

#include "raylib.h"

namespace ui {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(Vector2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
    int cx() const { return x + w / 2; }
    int cy() const { return y + h / 2; }
};

struct State {
    bool hover = false;    // mouse over it
    bool down = false;     // mouse held on it
    bool clicked = false;  // activated this frame (mouse release or confirm key)
    bool focused = false;  // has keyboard/gamepad focus
    bool repeat = false;   // fires repeatedly while held (after a short delay)
};

void beginFrame(float dt);
void endFrame();

void setLayer(int layer);
int layer();

State item(int id, Rect r, bool enabled = true, bool focusable = true);
bool mouseOver(Rect r);  // hover test for non-item areas, respects layers

void setFocus(int id);  // and show it, as if reached with the keyboard
int focused();
bool keyboardMode();
void setDefaultFocus(int id);  // where focus lands when navigation starts

struct TipLine {
    std::string text;
    Color color{0, 0, 0, 255};
};
// Shows a tooltip for `id` if it is hovered (or focused, with keys).
void tip(int id, const std::vector<TipLine>& lines);
// Shows a tooltip next to `anchor` if the mouse is over it.
void tipArea(Rect anchor, const std::vector<TipLine>& lines);
void drawTooltip(int canvasW, int canvasH);

} // namespace ui
