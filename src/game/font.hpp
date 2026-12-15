// The game's own pixel font, drawn from bitmaps defined in font.cpp.
//
// Body: 5x7 capitals with descenders, the workhorse.
// Big / Huge: Body enlarged 2x / 4x with the Scale2x pixel-art filter, so
//   diagonals stay smooth instead of turning into chunky staircases.
// Tiny: 3x5 digits and J Q K A for the corner of each card.
// Text is UTF-8; the suit symbols, arrows, x and a few icons are included.
#pragma once
#include <string>
#include <vector>

#include "raylib.h"

namespace font {

enum Face { Body = 0, Big, Huge, Tiny, FaceCount };

void load();
void unload();

int width(const std::string& text, Face f = Body);
int lineHeight(Face f = Body);
int capHeight(Face f = Body);

void draw(const std::string& text, int x, int y, Color c, Face f = Body);
void drawShadow(const std::string& text, int x, int y, Color c, Color shadow, Face f = Body);
void drawOutline(const std::string& text, int x, int y, Color c, Color outline, Face f = Body);
void drawCentered(const std::string& text, int cx, int y, Color c, Face f = Body);
void drawRight(const std::string& text, int right, int y, Color c, Face f = Body);
// Draws one glyph (e.g. a suit symbol) at x, y.
void glyph(const char* utf8, int x, int y, Color c, Face f = Body);
int glyphWidth(const char* utf8, Face f = Body);

// Splits text into lines no wider than maxWidth (breaking at spaces; '\n' forces a break).
std::vector<std::string> wrap(const std::string& text, int maxWidth, Face f = Body);

} // namespace font
