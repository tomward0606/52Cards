#include "art.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "../core/rules.hpp"
#include "artkit.hpp"
#include "font.hpp"
#include "palette.hpp"

namespace art {

namespace {

const char* const kSuitGlyph[4] = {"\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3", "\xE2\x99\xA0"};  // ♥ ♦ ♣ ♠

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

int cardBackIndex() { return g_backStyle; }
int cardBackCount() { return kBackStyleCount; }

void drawBack(int style, int x, int y, int w, int h) {
    if (style < 0 || style >= kBackStyleCount) style = 0;
    const BackStyle& st = kBackStyles[style];
    for (int yy = 0; yy < h; ++yy) {
        for (int xx = 0; xx < w; ++xx) {
            const bool corner = (xx == 0 || xx == w - 1) && (yy == 0 || yy == h - 1);
            if (corner) continue;
            Color c;
            if (xx == 0 || yy == 0 || xx == w - 1 || yy == h - 1) c = pal::ink;
            else if (xx <= 2 || yy <= 2 || xx >= w - 3 || yy >= h - 3) c = pal::cardFace;
            else c = patternOn(st.pattern, xx, yy) ? st.b : st.a;
            DrawRectangle(x + xx, y + yy, 1, 1, c);
        }
    }
    // An inner rule, then a diamond in the middle.
    for (int xx = 3; xx < w - 3; ++xx) {
        DrawRectangle(x + xx, y + 3, 1, 1, pal::mix(st.a, pal::ink, 0.35f));
        DrawRectangle(x + xx, y + h - 4, 1, 1, pal::mix(st.a, pal::ink, 0.35f));
    }
    for (int yy = 3; yy < h - 3; ++yy) {
        DrawRectangle(x + 3, y + yy, 1, 1, pal::mix(st.a, pal::ink, 0.35f));
        DrawRectangle(x + w - 4, y + yy, 1, 1, pal::mix(st.a, pal::ink, 0.35f));
    }
    const int cx = x + w / 2, cy = y + h / 2;
    for (int dy = -4; dy <= 4; ++dy)
        for (int dx = -4; dx <= 4; ++dx) {
            const int d = std::abs(dx) + std::abs(dy);
            if (d == 4) DrawRectangle(cx + dx, cy + dy, 1, 1, pal::ink);
            else if (d <= 3) DrawRectangle(cx + dx, cy + dy, 1, 1, d == 0 ? pal::goldLight : st.mark);
        }
}

void cardBackStyle(int x, int y, int style, float alpha) {
    if (style < 0 || style >= kBackStyleCount) style = 0;
    if (artkit::has(artkit::CardBacksSmall)) artkit::drawCell(artkit::CardBacksSmall, style, x, y, pal::alpha(WHITE, alpha));
    else DrawTexture(g_backs[style], x, y, pal::alpha(WHITE, alpha));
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

namespace {
// The built-in panel paper (without its shadow) and a strip of tape.
void paperBuiltin(int x, int y, int w, int h) {
    box(x, y, w, h, pal::paper, pal::ink);
    rect(x + 1, y + h - 2, w - 2, 1, pal::paperShade);
}
void tapeBuiltin(int k, int x, int y) {
    rect(x, y, 18, 6, pal::alpha(k == 0 ? pal::pink : pal::mint, 0.85f));
    for (int i = 1; i < 18; i += 4) rect(x + i, y, std::min(2, 18 - i), 6, pal::alpha(pal::white, 0.35f));
}
constexpr int kPanelBorder = 8, kButtonBorder = 5;
}  // namespace

void panel(int x, int y, int w, int h, bool tape) {
    // An index card: soft shadow, cream paper and a strip of washi tape at
    // each top corner.
    if (artkit::has(artkit::Panel)) {
        // The shadow takes the shape of the paper.
        artkit::drawNine(artkit::Panel, 0, kPanelBorder, x + 2, y + 3, w, h, pal::alpha(pal::ink, 0.30f), true);
        artkit::drawNine(artkit::Panel, 0, kPanelBorder, x, y, w, h);
    } else {
        rect(x + 2, y + 3, w, h, pal::alpha(pal::ink, 0.30f));
        paperBuiltin(x, y, w, h);
    }
    if (tape) {
        for (int k = 0; k < 2; ++k) {
            const int tx = k == 0 ? x + 8 : x + w - 26;
            if (artkit::has(artkit::PanelTape)) artkit::drawCell(artkit::PanelTape, k, tx, y - 3);
            else tapeBuiltin(k, tx, y - 3);
        }
    }
}

void wall(int x, int y, int w, int h) {
    // The wall beside the window: dark plaster with the window's edge in shadow.
    rect(x, y, w, h, pal::rgb(0x1F151B));
    rect(x, y, 2, h, pal::rgb(0x120B10));
    rect(x + 2, y, 1, h, pal::rgb(0x2A1D24));
}

namespace {
// One loop of wire: a hole in the page (whose edge is at x) and the wire over it.
void loopBuiltin(int x, int yy) {
    rect(x + 4, yy, 3, 3, pal::rgb(0x3A2A36));
    rect(x - 4, yy + 1, 9, 1, pal::rgb(0xC9C4D6));
    rect(x - 4, yy + 2, 9, 1, pal::rgb(0x6F6A80));
    rect(x - 5, yy + 1, 1, 2, pal::rgb(0x4A4658));
}
}  // namespace

void spiral(int x, int y, int h) {
    // A hole in the page and a wire loop over its edge, every 9 pixels.
    for (int yy = y + 5; yy < y + h - 6; yy += 9) {
        if (artkit::has(artkit::Spiral)) artkit::drawCell(artkit::Spiral, 0, x - 5, yy);
        else loopBuiltin(x, yy);
    }
}

void dottedH(int x, int y, int w, Color c) {
    for (int i = 0; i < w; i += 2) rect(x + i, y, 1, 1, c);
}

namespace {
// The built-in button face, without the shadow under it.
void buttonBuiltin(int x, int y, int w, int h, ButtonStyle style, bool hover, bool pressed) {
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
    box(x, y, w, h, face, pal::ink);
    rect(x + 1, y + 1, w - 2, 1, light);
    if (!pressed) rect(x + 1, y + h - 2, w - 2, 1, dark);
}
// buttons.png: gold, gold hover, gold pressed, paper, paper hover, paper pressed, disabled.
int buttonCell(ButtonStyle style, bool hover, bool pressed) {
    if (style == ButtonStyle::Disabled) return 6;
    return (style == ButtonStyle::Paper ? 3 : 0) + (pressed ? 2 : (hover ? 1 : 0));
}
}  // namespace

int button(int x, int y, int w, int h, ButtonStyle style, bool hover, bool pressed) {
    if (style == ButtonStyle::Disabled) pressed = false;
    const int off = pressed ? 1 : 0;
    if (!pressed) rect(x + 1, y + h, w - 2, 1, pal::shadow);
    if (artkit::has(artkit::Buttons))
        artkit::drawNine(artkit::Buttons, buttonCell(style, hover, pressed), kButtonBorder, x, y + off, w, h);
    else
        buttonBuiltin(x, y + off, w, h, style, hover, pressed);
    return off;
}


void pip(int suit, int x, int y, Color c) { font::draw(kSuitGlyph[suit & 3], x, y, c); }

void star(int x, int y) {
    font::draw("\xE2\x98\x85", x + 1, y + 1, pal::goldDark);  // ★ shadow
    font::draw("\xE2\x98\x85", x, y, pal::gold);
}

namespace {

// Draws a sprite given as rows of characters, one colour per character.
struct Ink {
    char key;
    Color c;
};
void sprite(const char* const* rows, int n, int x, int y, const Ink* inks, int nInks, bool flip = false) {
    for (int r = 0; r < n; ++r) {
        const int len = static_cast<int>(std::char_traits<char>::length(rows[r]));
        for (int c = 0; c < len; ++c) {
            const char ch = rows[r][c];
            for (int i = 0; i < nInks; ++i)
                if (inks[i].key == ch) {
                    rect(flip ? x + len - 1 - c : x + c, y + r, 1, 1, inks[i].c);
                    break;
                }
        }
    }
}

} // namespace

void plant(int x, int y) {
    static const char* const kPlant[] = {
        "....g......",
        "...ggg..g..",
        ".g.gGg.gg..",
        "gGg.g.gGg..",
        ".gGggggG...",
        "..gGgGg.g..",
        "g..ggg.gGg.",
        ".gg.g.gg...",
        "...kkkkk...",
        "..kpppppk..",
        "..kPPPPPk..",
        "...kpppk...",
        "...kpppk...",
        "....kkk....",
    };
    const Ink inks[] = {{'g', pal::rgb(0x6FAF6A)}, {'G', pal::rgb(0x8FD08A)}, {'k', pal::ink},
                        {'p', pal::rgb(0xD98A62)}, {'P', pal::rgb(0xC0714C)}};
    sprite(kPlant, 14, x, y, inks, 5);
}

Image builtinArt(int id) {
    switch (id) {
    case artkit::CardBacksSmall:
        return artkit::render(kCardW * kBackStyleCount, kCardH, [] {
            for (int b = 0; b < kBackStyleCount; ++b) DrawTexture(g_backs[b], b * kCardW, 0, WHITE);
        });
    case artkit::Panel: return artkit::render(24, 24, [] { paperBuiltin(0, 0, 24, 24); });
    case artkit::PanelTape:
        return artkit::render(36, 6, [] {
            tapeBuiltin(0, 0, 0);
            tapeBuiltin(1, 18, 0);
        });
    case artkit::Buttons:
        return artkit::render(112, 16, [] {
            const ButtonStyle styles[3] = {ButtonStyle::Gold, ButtonStyle::Paper, ButtonStyle::Disabled};
            for (int i = 0; i < 7; ++i) buttonBuiltin(i * 16, 0, 16, 16, styles[i / 3], i % 3 == 1, i % 3 == 2);
        });
    case artkit::Spiral: return artkit::render(12, 9, [] { loopBuiltin(5, 0); });
    default: return Image{};
    }
}

} // namespace art
