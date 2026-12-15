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

// The look is a cosy desk at night (docs/REDESIGN.md section 1A): warm
// paper and wood under a lamp, a night window above, inked in soft aubergine.

// Ink and paper
constexpr Color ink = rgb(0x2E2235);      // outlines, main text (warm aubergine ink)
constexpr Color ink2 = rgb(0x4A3B52);     // secondary dark
constexpr Color muted = rgb(0x806D80);    // secondary text on paper
constexpr Color paper = rgb(0xFFF8EC);    // index cards and menus
constexpr Color paperShade = rgb(0xF0E3CC);
constexpr Color paperHover = rgb(0xFFEFC8);

// The scene. The old names are kept: "sky" is the desk in shadow below the
// lamp's pool of light, "table" the lit desk, "skyDeep" the night window.
constexpr Color skyDeep = rgb(0x262B4C);  // night sky in the window (top bar)
constexpr Color night = rgb(0x1B1F3A);    // the darkest part of the sky
constexpr Color sky = rgb(0x4A3127);      // desk wood in shadow (lower area)
constexpr Color skyLight = rgb(0x5A3D30); // its grain
constexpr Color table = rgb(0x6E4B36);    // desk wood in lamplight
constexpr Color tableLight = rgb(0x7D5841);
constexpr Color tableDark = rgb(0x5E3F2D);
constexpr Color tableEdge = rgb(0x3D281F);
constexpr Color mat = rgb(0x3A3142);      // the cutting mat under the row
constexpr Color matLine = rgb(0x463C50);  // its grid
constexpr Color lamp = rgb(0xFFD58A);     // lamplight
constexpr Color onSky = rgb(0xFBEFD9);    // text on the desk and window (cream)
constexpr Color onSkyMuted = rgb(0xD8BE9F);
constexpr Color speed = rgb(0x6F8FCB);    // Quick Hands

// Cards
constexpr Color cardFace = rgb(0xFFFBF2);
constexpr Color cardShade = rgb(0xE6DCC8);
constexpr Color back1 = rgb(0x5B3F6E);
constexpr Color back2 = rgb(0x8061A0);

// Accents
constexpr Color gold = rgb(0xF5C66B);     // honey
constexpr Color goldDark = rgb(0xD0954A);
constexpr Color goldLight = rgb(0xFFE6AA);
constexpr Color white = rgb(0xFFFFFF);
constexpr Color disabled = rgb(0xD4C7BA);
constexpr Color disabledText = rgb(0x8F7F86);
constexpr Color shadow = rgb(0x1E1520, 80);
constexpr Color pink = rgb(0xF4B6C2);     // washi tape
constexpr Color mint = rgb(0xA8E6C1);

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
