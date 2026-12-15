// Pixel-art drawing: cards, panels, buttons and small decorations.
// All coordinates are canvas pixels (see canvas.hpp).
#pragma once
#include "raylib.h"

namespace art {

constexpr int kCardW = 11;
constexpr int kCardH = 17;

void load();
void unload();

void rect(int x, int y, int w, int h, Color c);
void frame(int x, int y, int w, int h, Color c);                 // 1 px outline
void box(int x, int y, int w, int h, Color fill, Color line);    // outline with clipped corners
void panel(int x, int y, int w, int h, bool tape = true);        // paper panel with shadow
void dottedH(int x, int y, int w, Color c);                      // dotted horizontal rule
void wall(int x, int y, int w, int h);                           // the wall beside the window
void spiral(int x, int y, int h);  // a notebook's wire binding down its left edge at x

enum class ButtonStyle { Gold, Paper, Disabled };
// Chunky bevelled button; returns the y offset applied for the pressed look.
int button(int x, int y, int w, int h, ButtonStyle style, bool hover, bool pressed);

// The small card backs (kCardW x kCardH), for previews in the menus.
void setCardBack(int style);                                 // fc::CardBack
void cardBackStyle(int x, int y, int style, float alpha = 1.0f);  // a specific style
int cardBackIndex();                                         // the style in use
int cardBackCount();
// A card back of any size in a given style, pixel by pixel (for the table's
// cards, drawn once into a sprite sheet).
void drawBack(int style, int x, int y, int w, int h);

void pip(int suit, int x, int y, Color c);  // 7x7 suit symbol
void star(int x, int y);                    // 7x7 gold star
void plant(int x, int y);                   // a little pot plant, 11x14

// For the art kit (artkit.hpp): the built-in art for a file (an artkit::Id),
// laid out the way a replacement would be.
Image builtinArt(int id);

} // namespace art
