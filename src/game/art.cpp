#include "art.hpp"

#include <algorithm>

#include "../core/rules.hpp"
#include "font.hpp"
#include "palette.hpp"

namespace art {

namespace {


const char* const kSuitGlyph[4] = {"\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3", "\xE2\x99\xA0"};  // ♥ ♦ ♣ ♠

void cardBody(int x, int y, Color fill, Color line) {
    rect(x + 1, y, kCardW - 2, 1, line);
    rect(x + 1, y + kCardH - 1, kCardW - 2, 1, line);
    rect(x, y + 1, 1, kCardH - 2, line);
    rect(x + kCardW - 1, y + 1, 1, kCardH - 2, line);
    rect(x + 1, y + 1, kCardW - 2, kCardH - 2, fill);
}

} // namespace

namespace {

// Card back styles (fc::CardBack order): two field colours, a pattern and the
// colour of the small mark in the middle.
struct BackStyle {
    Color a, b, mark;
    int pattern;  // 0 weave, 1 stripes, 2 diagonal, 3 checks, 4 grid, 5 stars, 6 columns
};
const BackStyle kBackStyles[] = {
    {pal::back1, pal::back2, pal::gold, 0},                                       // Classic
    {Color{140, 42, 46, 255}, Color{184, 68, 63, 255}, pal::goldLight, 0},       // Wax
    {Color{107, 74, 43, 255}, Color{142, 106, 62, 255}, pal::cardFace, 1},       // Shelf
    {Color{31, 111, 120, 255}, Color{47, 163, 166, 255}, pal::white, 2},         // Swift
    {Color{91, 44, 131, 255}, Color{242, 193, 78, 255}, pal::white, 3},          // Jester
    {Color{43, 92, 58, 255}, Color{62, 132, 86, 255}, pal::goldLight, 4},        // Ledger
    {Color{26, 30, 58, 255}, Color{46, 53, 99, 255}, pal::goldLight, 5},         // Midnight
    {Color{166, 124, 26, 255}, Color{224, 181, 74, 255}, pal::ink, 0},           // Gold Leaf
    {Color{122, 92, 62, 255}, Color{201, 166, 107, 255}, pal::cardFace, 6},      // Hourglass
};
constexpr int kBackStyleCount = static_cast<int>(sizeof kBackStyles / sizeof kBackStyles[0]);
Texture2D g_backs[kBackStyleCount]{};
int g_backStyle = 0;

bool patternOn(int pattern, int x, int y) {
    switch (pattern) {
    case 1: return y % 3 == 0;
    case 2: return (x + y) % 4 < 2;
    case 3: return ((x / 2) + (y / 2)) % 2 == 0;
    case 4: return x % 3 == 1 || y % 3 == 1;
    case 5: return (x * 7 + y * 3) % 11 == 0;
    case 6: return x % 2 == 0;
    default: return (x + y) % 3 == 0 || (x - y + 30) % 3 == 0;
    }
}

} // namespace

void load() {
    // Each card back: ink outline, cream border, a patterned field and a
    // small diamond in the middle.
    for (int i = 0; i < kBackStyleCount; ++i) {
        const BackStyle& st = kBackStyles[i];
        Image img = GenImageColor(kCardW, kCardH, Color{0, 0, 0, 0});
        for (int y = 0; y < kCardH; ++y) {
            for (int x = 0; x < kCardW; ++x) {
                const bool corner = (x == 0 || x == kCardW - 1) && (y == 0 || y == kCardH - 1);
                if (corner) continue;
                Color c;
                if (x == 0 || y == 0 || x == kCardW - 1 || y == kCardH - 1) c = pal::ink;
                else if (x == 1 || y == 1 || x == kCardW - 2 || y == kCardH - 2) c = pal::cardFace;
                else c = patternOn(st.pattern, x, y) ? st.b : st.a;
                ImageDrawPixel(&img, x, y, c);
            }
        }
        const int cx = kCardW / 2, cy = kCardH / 2;
        ImageDrawPixel(&img, cx, cy - 1, st.mark);
        ImageDrawPixel(&img, cx - 1, cy, st.mark);
        ImageDrawPixel(&img, cx, cy, i == 0 ? pal::goldLight : st.mark);
        ImageDrawPixel(&img, cx + 1, cy, st.mark);
        ImageDrawPixel(&img, cx, cy + 1, st.mark);
        g_backs[i] = LoadTextureFromImage(img);
        SetTextureFilter(g_backs[i], TEXTURE_FILTER_POINT);
        UnloadImage(img);
    }
}

void unload() {
    for (Texture2D& t : g_backs) {
        if (t.id) UnloadTexture(t);
        t = Texture2D{};
    }
}

void setCardBack(int style) { g_backStyle = style >= 0 && style < kBackStyleCount ? style : 0; }

void cardBackStyle(int x, int y, int style, float alpha) {
    if (style < 0 || style >= kBackStyleCount) style = 0;
    DrawTexture(g_backs[style], x, y, pal::alpha(WHITE, alpha));
}

void rect(int x, int y, int w, int h, Color c) {
    if (w > 0 && h > 0 && c.a > 0) DrawRectangle(x, y, w, h, c);
}

void frame(int x, int y, int w, int h, Color c) {
    rect(x, y, w, 1, c);
    rect(x, y + h - 1, w, 1, c);
    rect(x, y + 1, 1, h - 2, c);
    rect(x + w - 1, y + 1, 1, h - 2, c);
}

void box(int x, int y, int w, int h, Color fill, Color line) {
    rect(x + 1, y + 1, w - 2, h - 2, fill);
    rect(x + 1, y, w - 2, 1, line);
    rect(x + 1, y + h - 1, w - 2, 1, line);
    rect(x, y + 1, 1, h - 2, line);
    rect(x + w - 1, y + 1, 1, h - 2, line);
}

void panel(int x, int y, int w, int h, bool tape) {
    rect(x + 2, y + 2, w, h, pal::shadow);
    box(x, y, w, h, pal::paper, pal::ink);
    rect(x + 1, y + h - 2, w - 2, 1, pal::paperShade);
    if (tape) {
        const Color t = pal::alpha(pal::goldLight, 0.75f);
        rect(x + 8, y - 3, 16, 6, t);
        rect(x + w - 24, y - 3, 16, 6, t);
    }
}

void dottedH(int x, int y, int w, Color c) {
    for (int i = 0; i < w; i += 2) rect(x + i, y, 1, 1, c);
}

int button(int x, int y, int w, int h, ButtonStyle style, bool hover, bool pressed) {
    Color face, light, dark;
    switch (style) {
    case ButtonStyle::Gold:
        face = hover ? pal::mix(pal::gold, pal::goldLight, 0.35f) : pal::gold;
        light = pal::goldLight;
        dark = pal::goldDark;
        break;
    case ButtonStyle::Paper:
        face = hover ? pal::paperHover : pal::paper;
        light = pal::white;
        dark = pal::paperShade;
        break;
    default:
        face = pal::disabled;
        light = pal::mix(pal::disabled, pal::white, 0.3f);
        dark = pal::mix(pal::disabled, pal::ink, 0.15f);
        pressed = false;
        break;
    }
    const int off = pressed ? 1 : 0;
    if (!pressed) rect(x + 1, y + h, w - 2, 1, pal::shadow);
    box(x, y + off, w, h, face, pal::ink);
    rect(x + 1, y + off + 1, w - 2, 1, light);
    if (!pressed) rect(x + 1, y + h - 2, w - 2, 1, dark);
    return off;
}

void cardFace(int x, int y, int card, float alpha) {
    const int s = fc::suitOf(card), r = fc::rankOf(card);
    const Color sc = pal::alpha(pal::suit(s), alpha);
    cardBody(x, y, pal::alpha(pal::cardFace, alpha), pal::alpha(pal::ink, alpha));
    rect(x + 1, y + kCardH - 2, kCardW - 2, 1, pal::alpha(pal::cardShade, alpha));
    font::draw(fc::rankLabel(r), x + 2, y + 2, sc, font::Tiny);
    pip(s, x + 2, y + 8, sc);
}

void cardBack(int x, int y, float alpha) {
    DrawTexture(g_backs[g_backStyle], x, y, pal::alpha(WHITE, alpha));
}

void cardGhost(int x, int y, int card) {
    const int s = fc::suitOf(card), r = fc::rankOf(card);
    const Color line = pal::alpha(pal::ink, 0.22f);
    rect(x + 1, y, kCardW - 2, 1, line);
    rect(x + 1, y + kCardH - 1, kCardW - 2, 1, line);
    rect(x, y + 1, 1, kCardH - 2, line);
    rect(x + kCardW - 1, y + 1, 1, kCardH - 2, line);
    rect(x + 1, y + 1, kCardW - 2, kCardH - 2, pal::alpha(pal::cardFace, 0.30f));
    const Color sc = pal::alpha(pal::suit(s), 0.42f);
    font::draw(fc::rankLabel(r), x + 2, y + 2, sc, font::Tiny);
    pip(s, x + 2, y + 8, sc);
}

void cardNarrow(int x, int y, int w, bool faceUp) {
    w = std::clamp(w | 1, 1, kCardW);
    const int left = x + (kCardW - w) / 2;
    if (w <= 2) {
        rect(left, y, w, kCardH, pal::ink);
        return;
    }
    const Color fill = faceUp ? pal::cardFace : kBackStyles[g_backStyle].a;
    rect(left + 1, y, w - 2, 1, pal::ink);
    rect(left + 1, y + kCardH - 1, w - 2, 1, pal::ink);
    rect(left, y + 1, 1, kCardH - 2, pal::ink);
    rect(left + w - 1, y + 1, 1, kCardH - 2, pal::ink);
    rect(left + 1, y + 1, w - 2, kCardH - 2, fill);
    if (!faceUp && w >= 5) {
        rect(left + 1, y + 1, w - 2, 1, pal::cardFace);
        rect(left + 1, y + kCardH - 2, w - 2, 1, pal::cardFace);
        for (int yy = y + 3; yy < y + kCardH - 3; yy += 3) rect(left + 2, yy, w - 4, 1, kBackStyles[g_backStyle].b);
    }
    if (faceUp) rect(left + 1, y + kCardH - 2, w - 2, 1, pal::cardShade);
}

void cardGlow(int x, int y, Color c) {
    rect(x, y - 1, kCardW, 1, c);
    rect(x, y + kCardH, kCardW, 1, c);
    rect(x - 1, y, 1, kCardH, c);
    rect(x + kCardW, y, 1, kCardH, c);
}

void pip(int suit, int x, int y, Color c) { font::draw(kSuitGlyph[suit & 3], x, y, c); }

void star(int x, int y) {
    font::draw("\xE2\x98\x85", x + 1, y + 1, pal::goldDark);  // ★ shadow
    font::draw("\xE2\x98\x85", x, y, pal::gold);
}

void hollowSquare(int x, int y, Color c) { frame(x, y, 5, 5, c); }

void tablecloth(int x, int y, int w, int h) {
    rect(x, y, w, h, pal::table);
    // A quiet woven pattern: small diamonds on a 16 px grid, offset per row.
    for (int gy = 6, row = 0; gy < h - 2; gy += 12, ++row) {
        for (int gx = (row % 2) * 8 + 4; gx < w - 2; gx += 16) {
            rect(x + gx, y + gy - 1, 1, 1, pal::tableLight);
            rect(x + gx - 1, y + gy, 3, 1, pal::tableLight);
            rect(x + gx, y + gy + 1, 1, 1, pal::tableLight);
        }
    }
}

void skyband(int x, int y, int w, int h, Color base, Color dots) {
    rect(x, y, w, h, base);
    for (int gy = 4, row = 0; gy < h; gy += 8, ++row)
        for (int gx = (row % 2) * 6 + 3; gx < w; gx += 12) rect(x + gx, y + gy, 1, 1, dots);
}

} // namespace art
