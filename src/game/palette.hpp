// The game's colour palette. Every colour on screen comes from here.
#pragma once
#include "raylib.h"

namespace pal {

constexpr Color rgb(unsigned v, unsigned char a = 255) {
    return Color{static_cast<unsigned char>(v >> 16), static_cast<unsigned char>((v >> 8) & 0xFF),
                 static_cast<unsigned char>(v & 0xFF), a};
}
inline Color alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(c.a * (a < 0 ? 0 : (a > 1 ? 1 : a)));
    return c;
}
inline Color mix(Color a, Color b, float t) {
    auto m = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(x + (y - x) * t + 0.5f);
    };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

// Ink and paper
constexpr Color ink = rgb(0x1F1B3A);      // outlines, main text
constexpr Color ink2 = rgb(0x3B3566);     // secondary dark
constexpr Color muted = rgb(0x6A6499);    // secondary text on paper
constexpr Color paper = rgb(0xFFFDF6);    // panels
constexpr Color paperShade = rgb(0xF1EADB);
constexpr Color paperHover = rgb(0xFFF3CF);

// Sky and table
constexpr Color skyDeep = rgb(0x4C5BB8);  // top bar
constexpr Color sky = rgb(0x6F82DA);      // lower area
constexpr Color skyLight = rgb(0x8193E2);
constexpr Color table = rgb(0x8FA2EE);    // the tablecloth
constexpr Color tableLight = rgb(0x9DAEF2);
constexpr Color tableDark = rgb(0x8195E6);
constexpr Color tableEdge = rgb(0x5E6FC9);
constexpr Color onSky = rgb(0xEEF0FF);    // text on sky/table
constexpr Color onSkyMuted = rgb(0xC9D0F7);

// Cards
constexpr Color cardFace = rgb(0xFFFBF2);
constexpr Color cardShade = rgb(0xE6DCC8);
constexpr Color back1 = rgb(0x3D3A8C);
constexpr Color back2 = rgb(0x5A56C0);

// Accents
constexpr Color gold = rgb(0xFFC93C);
constexpr Color goldDark = rgb(0xD9962B);
constexpr Color goldLight = rgb(0xFFE89A);
constexpr Color white = rgb(0xFFFFFF);
constexpr Color disabled = rgb(0xC4BFE0);
constexpr Color disabledText = rgb(0x7D78A6);
constexpr Color shadow = rgb(0x1F1B3A, 80);

// Suits: Hearts red, Diamonds blue, Clubs green, Spades purple.
constexpr Color hearts = rgb(0xD52F38);
constexpr Color diamonds = rgb(0x2874D0);
constexpr Color clubs = rgb(0x27864A);
constexpr Color spades = rgb(0x7451B8);
inline Color suit(int s) {
    constexpr Color c[4] = {hearts, diamonds, clubs, spades};
    return c[s & 3];
}
// Lighter versions for text on the dark top bar and for lock meters.
inline Color suitLight(int s) {
    constexpr Color c[4] = {rgb(0xFF8A90), rgb(0x8EC1FF), rgb(0x7FD89F), rgb(0xC3A8F5)};
    return c[s & 3];
}

} // namespace pal
