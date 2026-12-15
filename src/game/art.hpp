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

enum class ButtonStyle { Gold, Paper, Disabled };
// Chunky bevelled button; returns the y offset applied for the pressed look.
int button(int x, int y, int w, int h, ButtonStyle style, bool hover, bool pressed);

void cardFace(int x, int y, int card, float alpha = 1.0f);
void cardBack(int x, int y, float alpha = 1.0f);           // in the chosen style
void setCardBack(int style);                                 // fc::CardBack
void cardBackStyle(int x, int y, int style, float alpha = 1.0f);  // a specific style (previews)
void cardGhost(int x, int y, int card);
// A card seen edge-on during a flip: `w` is its current width (odd, 1..kCardW),
// centred on the card's usual position.
void cardNarrow(int x, int y, int w, bool faceUp);
void cardGlow(int x, int y, Color c);    // 1 px ring around a card

void pip(int suit, int x, int y, Color c);  // 7x7 suit symbol
void star(int x, int y);                    // 7x7 gold star
void hollowSquare(int x, int y, Color c);   // 5x5 outline

void tablecloth(int x, int y, int w, int h);
void skyband(int x, int y, int w, int h, Color base, Color dots);

} // namespace art
