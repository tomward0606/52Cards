// The art kit (art/README.md). For every file of art the game can take from
// the art folder: a template the size of the file with guide lines on it, the
// built-in art laid out exactly as a replacement would be, and a big labelled
// guide sheet. Plus an overview of them all and the game's palette.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/rules.hpp"
#include "../core/stickers.hpp"
#include "art.hpp"
#include "artkit.hpp"
#include "canvas.hpp"
#include "font.hpp"
#include "palette.hpp"
#include "rlgl.h"
#include "scene.hpp"
#include "widgets.hpp"

namespace artkit {

namespace {

// Guide colours, the same on every template.
constexpr Color kCyan{0, 200, 255, 180};      // edges: a card, a cell, a part of the frame
constexpr Color kRed{255, 64, 64, 220};       // what things stand on: anchors, the table, edges
constexpr Color kYellow{255, 206, 0, 170};    // zones
constexpr Color kGreen{40, 220, 110, 210};    // where other parts go
constexpr Color kMagenta{255, 70, 210, 200};  // what shows on smaller windows
constexpr Color kWhite{235, 235, 255, 160};   // things drawn in front
constexpr Color kGrid{150, 170, 255, 120};    // perspective
constexpr Color kTintA{90, 150, 255, 50}, kTintB{255, 130, 190, 50};  // cells, alternating
constexpr Color kHatch{150, 150, 160, 130};
const char* const kNotUsed = "Not used: leave it empty";

// The canvas sizes the guides show, besides the biggest (960 x 540, where the
// whole of the view and the table shows).
struct CanvasSize {
    int w, h;
};
const CanvasSize kWindows[] = {{640, 360}, {683, 384}, {800, 450}};

std::string str(int v) { return std::to_string(v); }
std::string dims(int w, int h) { return str(w) + " x " + str(h); }
std::string windowName(CanvasSize c) { return dims(c.w, c.h) + " game"; }
int iround(float v) { return static_cast<int>(std::lround(v)); }
Color opaque(Color c) { return Color{c.r, c.g, c.b, 255}; }

struct Info {
    std::vector<std::string> cells;  // what each cell is
    std::vector<Guide> guides;
    std::vector<std::string> notes;
};

void add(Info& in, Mark m, Color c, int x, int y, int w, int h, const std::string& label) {
    in.guides.push_back(Guide{m, c, x, y, w, h, label});
}
void segment(Info& in, Color c, Vector2 a, Vector2 b, const std::string& label) {
    const int x0 = iround(a.x), y0 = iround(a.y);
    add(in, Mark::Segment, c, x0, y0, iround(b.x) - x0, iround(b.y) - y0, label);
}

// ------------------------------------------------------------ what goes where

Info info(Id id) {
    Info in;
    const Spec& s = spec(id);
    switch (id) {
    case CardBlanks: {
        const char* const rows[5] = {"far row", "2nd row", "3rd row", "near row", "deck"};
        for (int i = 0; i < 5; ++i) {
            const int w = scene::spriteW(i), h = scene::spriteH(i), x = i * s.cellW;
            in.cells.push_back(std::string(rows[i]) + ", " + dims(w, h));
            add(in, Mark::Box, kCyan, x, 0, w, h, "The card: fill this box exactly, from its top left corner");
            add(in, Mark::Unused, kHatch, x + w, 0, s.cellW - w, s.cellH, kNotUsed);
            add(in, Mark::Unused, kHatch, x, h, w, s.cellH - h, kNotUsed);
            const scene::FaceLayout f = scene::faceLayout(w, h);
            add(in, Mark::Box, kGreen, x + f.rank.x, f.rank.y, f.rank.w, f.rank.h,
                "The rank goes on top here (card-ranks.png)");
            add(in, Mark::Box, kYellow, x + f.pip.x, f.pip.y, f.pip.w, f.pip.h,
                "The suit symbol goes on top here (card-pips.png)");
            add(in, Mark::Box, kMagenta, x + f.court.x, f.court.y, f.court.w, f.court.h,
                "Jacks, Queens and Kings get their mark here (card-court.png)");
        }
        in.notes = {
            "One blank card face in each cell, at the size the cards are on that row of the table: they get smaller "
            "towards the back. The last size is for the deck and the cards in the air.",
            "The game puts the rank, the suit symbol and the court mark on top, in the boxes shown, so keep those "
            "spots plain.",
            "Built in: an ink outline with rounded corners, a cream face and a shaded bottom row.",
        };
        break;
    }
    case CardRanks:
        for (int r = 0; r < 13; ++r) {
            in.cells.push_back(fc::rankLabel(r));
            add(in, Mark::Line, kRed, r * s.cellW, 7, s.cellW, 1, "Just under the built-in letters, which are 7 tall");
        }
        in.notes = {
            "The rank in the top left corner of every card: 2 to 10, J, Q, K, A.",
            "Draw them in white (greys for shading are fine): the game tints each one with its suit's colour, so the "
            "same 2 turns red on Hearts and blue on Diamonds.",
            "Each cell sits 3 pixels in from the card's left and top edges, on every size of card.",
        };
        break;
    case CardPips:
        for (int k = 0; k < 4; ++k) {
            in.cells.push_back(fc::suitName(k));
            add(in, Mark::Area, kYellow, k * s.cellW, 0, 11, 4, "On the smallest cards this corner shares room with the rank");
        }
        in.notes = {
            "The big suit symbol on each card, in full colour.",
            "The cell is centred across the card, with its bottom row 2 pixels above the card's bottom edge.",
            "Suit colours: Hearts #D52F38, Diamonds #2874D0, Clubs #27864A, Spades #7451B8.",
        };
        break;
    case CardCourt:
        in.cells = {"Jack", "Queen", "King"};
        in.notes = {
            "A little mark in the top right corner of the Jacks, Queens and Kings. Built in: the same gold crown on "
            "all three, but each can have its own.",
            "The cell's top left corner is 10 pixels in from the card's right edge and 2 down from its top.",
        };
        break;
    case CardBacks:
        for (int b = 0; b < s.count; ++b) {
            in.cells.push_back(fc::backName(b));
            const int x = b * s.cellW;
            const char* band = "The border: every size of card shows all of it";
            add(in, Mark::Area, kYellow, x, 0, s.cellW, 4, band);
            add(in, Mark::Area, kYellow, x, s.cellH - 4, s.cellW, 4, band);
            add(in, Mark::Area, kYellow, x, 4, 4, s.cellH - 8, band);
            add(in, Mark::Area, kYellow, x + s.cellW - 4, 4, 4, s.cellH - 8, band);
            const int w0 = scene::spriteW(0), h0 = scene::spriteH(0);
            add(in, Mark::Box, kRed, x + 4 + (s.cellW - w0) / 2, 4 + (s.cellH - h0) / 2, w0 - 8, h0 - 8,
                "On the smallest cards only this much of the middle shows");
        }
        in.notes = {
            "Each card back at full size, 28 x 32: the deck and the cards in the air show it like this.",
            "Smaller cards keep the 4-pixel border whole and show only the middle of the rest, cropped around its "
            "centre. Keep the important part of the picture inside the red box.",
            "Classic is the back you start with; the others are unlocked as the game goes on.",
        };
        break;
    case CardBacksSmall:
        for (int b = 0; b < s.count; ++b) in.cells.push_back(fc::backName(b));
        in.notes = {
            "The same card backs, tiny: the menus use them to show your decks and to pick a back.",
            "Built in: an ink outline, a cream border, the pattern and a small mark in the middle.",
        };
        break;
    case Cat:
        in.cells = {"asleep, breathing in",  "asleep, breathing out", "asleep, ear twitch", "asleep, tail curl",
                    "head up, at the cards", "head up, at you",       "slow blink",         "pleased, purring",
                    "sitting up",            "sitting up, tail swish"};
        for (int f = 0; f < s.count; ++f) {
            const int x = f * s.cellW;
            add(in, Mark::Box, kYellow, x, 8, s.cellW, 26, "Asleep, Mochi fits in here: clicks and strokes land in this box");
            add(in, Mark::Line, kCyan, x + s.cellW / 2, 0, 1, s.cellH, "Mochi's middle, over the cat's spot on the table");
            add(in, Mark::Line, kRed, x, s.cellH - 1, s.cellW, 1, "The table: Mochi lies on this row");
        }
        in.notes = {
            "Frames 1 to 4 are asleep. The game breathes between 1 and 2 every couple of seconds, and now and then "
            "shows 3 (an ear twitches) or 4 (the tail curls).",
            "5 to 8 are a look round when you set a record: head up at the cards, a glance at you, a slow blink, and "
            "pleased (shown while you stroke Mochi).",
            "9 and 10 are sitting up for a perfect deck, swapped every 0.3 seconds so the tail swishes.",
            "Awake, Mochi can reach above the yellow box. The game adds the shadow, the Zzz, the ! and the hearts.",
        };
        break;
    case Table: {
        const int ty = scene::tableY();
        auto at = [&](float X, float Z) {
            Vector2 v = scene::project(X, Z);
            v.y -= static_cast<float>(ty);
            return v;
        };
        for (float X = -495; X <= 495; X += 30)
            segment(in, kGrid, at(X, scene::kBackZ), at(X, -100),
                    "Perspective: lines running straight away from you, 30 units apart (one per column of cards)");
        for (float Z = scene::kBackZ; Z > -100; Z -= 30)
            segment(in, kGrid, at(-700, Z), at(700, Z),
                    "Perspective: lines across the table, also 30 units apart; closer together further back");
        const Rectangle m = scene::matArea();
        const char* mat = "The edge of the built-in felt mat";
        const float x0 = m.x, x1 = m.x + m.width, z0 = m.y, z1 = m.y + m.height;
        segment(in, kYellow, at(x0, z0), at(x1, z0), mat);
        segment(in, kYellow, at(x1, z0), at(x1, z1), mat);
        segment(in, kYellow, at(x1, z1), at(x0, z1), mat);
        segment(in, kYellow, at(x0, z1), at(x0, z0), mat);
        for (int pos = 0; pos < fc::kCards; ++pos) {
            const ui::Rect r = scene::slotRect(pos);
            add(in, Mark::Box, kGreen, r.x, r.y - ty, r.w, r.h,
                "The 52 cards lie here, Hearts at the back to Spades at the front");
        }
        const int front = scene::frontY() - ty;
        add(in, Mark::Area, kWhite, 0, front, s.w, s.h - front,
            "The deck, the buttons and the last deal's score are drawn over this strip");
        const Vector2 c = scene::propBase(0), g = scene::propBase(1);
        add(in, Mark::Box, kRed, iround(c.x) - 10, iround(c.y) - 21 - ty, 20, 24, "The candle stands here (candle.png)");
        add(in, Mark::Box, kRed, iround(g.x) - 7, iround(g.y) - 15 - ty, 18, 16, "The mug stands here (mug.png)");
        const ui::Rect cat = scene::catRect();
        add(in, Mark::Box, kRed, cat.x, cat.y - ty, cat.w, cat.h, "Mochi sleeps here (cat.png)");
        for (const CanvasSize& k : kWindows) {
            const int w = k.w - scene::kSidebarW;
            add(in, Mark::Box, kMagenta, (s.w - w) / 2, 0, w, s.h, "What shows in a " + windowName(k));
        }
        in.notes = {
            "The table top seen from the chair: from the bottom of the screen up to the wall under the window sill. "
            "Draw it in perspective: each square of the blue grid is 30 x 30 on the table.",
            "The middle of the image is the middle of the scene. A smaller game window shows only the middle (the "
            "magenta boxes); all of it shows when the game is 960 x 540.",
            "The cards lie on the green boxes. The built-in table has a felt mat under them; paint whatever you like.",
            "Paint the candlelight into the table yourself: the game only adds a soft glow around the flame. Leave out "
            "the candle, the mug and Mochi, which are drawn on top from their own files.",
        };
        break;
    }
    case WindowView: {
        for (const CanvasSize& k : kWindows) {
            const int w = k.w - scene::kSidebarW, gb = k.h - 260;
            add(in, Mark::Box, kMagenta, (s.w - w) / 2, s.h - gb, w, gb, "What shows in a " + windowName(k));
        }
        // The window bars and the misted patch, which stand in front of the view.
        for (const CanvasSize& k : {kWindows[0], CanvasSize{Canvas::kMaxW, Canvas::kMaxH}}) {
            const int w = k.w - scene::kSidebarW;
            scene::layout(w, k.h);
            const int ox = (s.w - w) / 2, oy = s.h - scene::glassBottom();
            const ui::Rect pane = scene::centrePane();
            const std::string bars = "The window bars in a " + windowName(k);
            add(in, Mark::Area, kWhite, ox + pane.x - 6, oy, 7, scene::glassBottom(), bars);
            add(in, Mark::Area, kWhite, ox + pane.x + pane.w, oy, 7, scene::glassBottom(), bars);
            if (k.w == kWindows[0].w) {
                const ui::Rect mist = scene::mistRect();
                add(in, Mark::Box, kYellow, ox + mist.x, oy + mist.y, mist.w, mist.h,
                    "The misted glass where the odds are written, in a " + windowName(k));
            }
        }
        scene::layout(kViewW, Canvas::kMaxH);
        in.notes = {
            "The night outside: sky and city. The game adds the rain, the drops on the glass and the fairy lights.",
            "The bottom of the image is the bottom of the glass. A shorter game window shows only the bottom part and "
            "a narrower one only the middle (the magenta boxes), so keep the best bits low and central.",
            "The window bars, the misted patch and the fairy lights are drawn in front of it.",
        };
        break;
    }
    case Candle:
        add(in, Mark::Point, kRed, 10, 21, 1, 1, "This pixel stands on the candle's spot on the table");
        add(in, Mark::Point, kYellow, 9, 2, 1, 1, "The top of the wick: the flame sits just above it");
        in.notes = {
            "The candle in its dish, without the flame.",
            "The game adds the shadow under it and the glow of the flame, and draws the flame from candle-flame.png.",
        };
        break;
    case CandleFlame:
        in.cells = {"short", "tall", "leaning left", "leaning right"};
        for (int i = 0; i < 4; ++i) {
            add(in, Mark::Line, kCyan, i * 7 + 3, 0, 1, s.cellH, "Straight above the wick");
            add(in, Mark::Point, kRed, i * 7 + 3, s.cellH - 1, 1, 1, "The foot of the flame, just above the wick");
        }
        in.notes = {
            "Four flames the game flickers between: short and tall while the air is still, leaning left and right "
            "as it sways.",
            "The game adds the warm glow around it.",
        };
        break;
    case Mug:
        add(in, Mark::Point, kRed, 7, 15, 1, 1, "This pixel stands on the mug's spot on the table");
        add(in, Mark::Line, kGreen, 5, 0, 1, 2, "Steam rises here, from 2 pixels above the top of the mug");
        add(in, Mark::Line, kGreen, 9, 0, 1, 2, "Steam rises here, from 2 pixels above the top of the mug");
        in.notes = {
            "A mug of tea. The steam rises in columns 5 and 9, starting 2 pixels above the highest pixel you draw, so "
            "a taller mug still steams from its rim.",
            "The game adds the shadow under it and the steam.",
        };
        break;
    case Plant:
        add(in, Mark::Point, kRed, 8, 19, 1, 1, "This pixel stands on the sill");
        add(in, Mark::Line, kYellow, 0, 15, s.w, 1, "The back of the sill's top, behind the pot");
        in.notes = {
            "A pot plant on the window sill, near its right-hand end.",
            "The pot stands 4 rows in front of the back of the sill (the yellow line), so it sits on the sill's top.",
        };
        break;
    case WindowSill: {
        add(in, Mark::Area, kCyan, 0, 0, s.w, 4, "The rail at the bottom of the glass");
        add(in, Mark::Area, kYellow, 0, 4, s.w, 7, "The top of the sill");
        add(in, Mark::Area, kGreen, 0, 11, s.w, 4, "The front of the sill; the table starts below it");
        for (const CanvasSize& k : kWindows) {
            const int w = k.w - scene::kSidebarW;
            add(in, Mark::Box, kMagenta, (s.w - w) / 2, 0, w, s.h, "What shows in a " + windowName(k));
        }
        for (const CanvasSize& k : {kWindows[0], CanvasSize{Canvas::kMaxW, Canvas::kMaxH}}) {
            const int w = k.w - scene::kSidebarW;
            add(in, Mark::Box, kRed, w - 55 + (s.w - w) / 2, 0, 16, 9, "The plant stands here in a " + windowName(k));
        }
        in.notes = {
            "The bottom of the window: the rail under the glass, then the sill, its top lit and its front in shade.",
            "The middle of the image is the middle of the scene; a narrower game window shows only the middle.",
        };
        break;
    }
    case WindowMullion:
        add(in, Mark::Area, kCyan, 0, 0, 6, s.h, "The bar");
        add(in, Mark::Area, kYellow, 6, 0, 1, s.h, "Its shadow on the glass");
        for (const CanvasSize& k : kWindows) {
            const int gb = k.h - 260;
            add(in, Mark::Line, kMagenta, 0, s.h - gb, s.w, 1, "The top of what shows in a " + windowName(k));
        }
        in.notes = {
            "One upright bar of the window; the game draws two. The bottom of the image meets the rail at the bottom "
            "of the glass, and a shorter game window shows only the bottom part.",
            "The last column is the bar's shadow on the glass: semi-transparent black works well.",
        };
        break;
    case Stickers:
        for (int t = 0; t < s.count; ++t) {
            in.cells.push_back(fc::stickerName(t));
            const Rectangle r = cell(id, t);
            add(in, Mark::Box, kYellow, static_cast<int>(r.x), static_cast<int>(r.y), s.cellW, s.cellH,
                "The edge: built in, its colour shows the rarity (white, blue or gold)");
        }
        in.notes = {
            "Draw each whole sticker, edge and all. Transparent pixels let the table show through: the built-in ones "
            "have their corners cut off.",
            "The game adds a shadow on the table, an outline when it's shown big in the album, and the shine on "
            "foil stickers.",
        };
        break;
    case UpgradeIcons:
        for (int u = 0; u < s.count; ++u) in.cells.push_back(fc::upgradeName(u));
        in.notes = {"The badge beside each upgrade in the notebook."};
        break;
    case TalentIcons:
        for (int t = 0; t < s.count; ++t) in.cells.push_back(fc::talentName(t));
        in.notes = {"The badge beside each talent in the Workshop, where Seals are spent between decks."};
        break;
    case Panel:
        add(in, Mark::Area, kYellow, 8, 0, 8, s.h, "Repeats to fill the panel; the corners stay as drawn");
        add(in, Mark::Area, kYellow, 0, 8, s.w, 8, "Repeats to fill the panel; the corners stay as drawn");
        in.notes = {
            "The paper behind every menu. The 8 x 8 corners are kept as drawn; the edges and the middle repeat to "
            "fill a panel of any size, so keep them plain or make them tile.",
            "The game adds the shadow (the same shape, darkened) and the tape.",
        };
        break;
    case PanelTape:
        in.cells = {"left (pink)", "right (mint)"};
        in.notes = {"Two strips of washi tape across the top corners of a panel, half above its edge. "
                    "Semi-transparent looks like real tape."};
        break;
    case Buttons:
        in.cells = {"gold", "gold, hover", "gold, pressed", "paper", "paper, hover", "paper, pressed", "disabled"};
        for (int i = 0; i < s.count; ++i) {
            add(in, Mark::Area, kYellow, i * 16 + 5, 0, 6, 16, "Repeats to fit the button; the corners stay as drawn");
            add(in, Mark::Area, kYellow, i * 16, 5, 16, 6, "Repeats to fit the button; the corners stay as drawn");
        }
        in.notes = {
            "The 5 x 5 corners are kept; the edges and the middle repeat to fit the label. Buttons are 14 to 26 "
            "pixels tall.",
            "Gold is for the main action, paper for the rest. The game draws a pressed button one pixel lower and "
            "adds the shadow line under the others.",
        };
        break;
    case Spiral:
        add(in, Mark::Line, kRed, 5, 0, 1, s.h, "The left edge of the notebook's page");
        in.notes = {"One loop of the notebook's wire binding, repeated every 9 pixels down the left edge of the page."};
        break;
    default:
        break;
    }
    return in;
}

// ------------------------------------------------------------ templates

void blendPx(Image& img, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= img.width || y >= img.height || c.a == 0) return;
    Color& d = static_cast<Color*>(img.data)[static_cast<size_t>(y) * img.width + x];
    const float a = c.a / 255.0f, da = d.a / 255.0f;
    const float oa = a + da * (1 - a);
    auto ch = [&](unsigned char s, unsigned char t) {
        return static_cast<unsigned char>(std::lround((s * a + t * da * (1 - a)) / oa));
    };
    d = Color{ch(c.r, d.r), ch(c.g, d.g), ch(c.b, d.b), static_cast<unsigned char>(std::lround(oa * 255))};
}

void fill(Image& img, int x, int y, int w, int h, Color c) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) blendPx(img, xx, yy, c);
}

void drawGuide(Image& img, const Guide& g) {
    switch (g.mark) {
    case Mark::Box:
        fill(img, g.x, g.y, g.w, 1, g.c);
        if (g.h > 1) fill(img, g.x, g.y + g.h - 1, g.w, 1, g.c);
        fill(img, g.x, g.y + 1, 1, g.h - 2, g.c);
        if (g.w > 1) fill(img, g.x + g.w - 1, g.y + 1, 1, g.h - 2, g.c);
        break;
    case Mark::Area: fill(img, g.x, g.y, g.w, g.h, Color{g.c.r, g.c.g, g.c.b, static_cast<unsigned char>(g.c.a / 2)}); break;
    case Mark::Line:
    case Mark::Point: fill(img, g.x, g.y, g.w, g.h, g.c); break;
    case Mark::Unused:
        for (int yy = g.y; yy < g.y + g.h; ++yy)
            for (int xx = g.x; xx < g.x + g.w; ++xx)
                if ((xx + yy) % 3 == 0) blendPx(img, xx, yy, g.c);
        break;
    case Mark::Segment: {
        // Bresenham.
        int x0 = g.x, y0 = g.y;
        const int x1 = g.x + g.w, y1 = g.y + g.h;
        const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (int guard = 0; guard < 100000; ++guard) {
            blendPx(img, x0, y0, g.c);
            if (x0 == x1 && y0 == y1) break;
            const int e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x0 += sx;
            }
            if (e2 <= dx) {
                err += dx;
                y0 += sy;
            }
        }
        break;
    }
    }
}

Image makeTemplate(Id id, const Info& in) {
    const Spec& s = spec(id);
    Image img = GenImageColor(s.w, s.h, BLANK);
    if (s.count > 1)
        for (int i = 0; i < s.count; ++i) {
            const Rectangle r = cell(id, i);
            fill(img, static_cast<int>(r.x), static_cast<int>(r.y), s.cellW, s.cellH, i % 2 ? kTintB : kTintA);
        }
    else
        fill(img, 0, 0, s.w, s.h, kTintA);
    for (const Guide& g : in.guides) drawGuide(img, g);
    return img;
}

// ------------------------------------------------------------ guide sheets

constexpr int kM = 32;  // margin
const Color kPaper = pal::paper, kInk = pal::ink, kMuted = pal::muted;
const Color kSlate{52, 44, 62, 255};

int lh(font::Face f) { return font::lineHeight(f); }

bool lightColour(Color c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b > 150; }

// A numbered tag in a guide's colour.
constexpr int kTagH = 20;
int tagWidth(int n) { return font::width(str(n), font::Big) + 8; }
void drawTag(int n, int x, int y, Color c) {
    const Color fillC = opaque(c);
    art::rect(x - 1, y - 1, tagWidth(n) + 2, kTagH + 2, kInk);
    art::rect(x, y, tagWidth(n), kTagH, fillC);
    font::draw(str(n), x + 4, y + 3, lightColour(fillC) ? kInk : pal::white, font::Big);
}

// The usual light checks behind transparent art, or dark ones for art that is
// nearly white (the ranks are drawn in white to be tinted).
void checker(int x, int y, int w, int h, bool dark = false) {
    art::rect(x, y, w, h, dark ? Color{72, 64, 84, 255} : Color{250, 246, 240, 255});
    for (int yy = 0; yy < h; yy += 8)
        for (int xx = (yy / 8) % 2 * 8; xx < w; xx += 16)
            art::rect(x + xx, y + yy, std::min(8, w - xx), std::min(8, h - yy),
                      dark ? Color{60, 53, 70, 255} : Color{232, 226, 218, 255});
}

bool paleArt(const Image& img) {
    const Color* p = static_cast<const Color*>(img.data);
    double sum = 0;
    int n = 0;
    for (int i = 0; i < img.width * img.height; ++i)
        if (p[i].a > 0) {
            sum += 0.299 * p[i].r + 0.587 * p[i].g + 0.114 * p[i].b;
            ++n;
        }
    return n > 0 && sum / n > 225;
}

void pixelGrid(int x, int y, int w, int h, int S, Color c) {
    for (int i = 0; i <= w / S; ++i) art::rect(x + i * S, y, 1, h, c);
    for (int i = 0; i <= h / S; ++i) art::rect(x, y + i * S, w, 1, c);
}

void drawScaled(const Image& img, int x, int y, int S) {
    Texture2D t = LoadTextureFromImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    DrawTexturePro(t, Rectangle{0, 0, static_cast<float>(img.width), static_cast<float>(img.height)},
                   Rectangle{static_cast<float>(x), static_cast<float>(y), static_cast<float>(img.width * S),
                             static_cast<float>(img.height * S)},
                   Vector2{0, 0}, 0, WHITE);
    rlDrawRenderBatchActive();  // draws are batched: draw it before the texture goes
    UnloadTexture(t);
}

std::string number(int n) { return n < 10 ? "0" + str(n) : str(n); }

std::string sheetName(Id id) {
    std::string f = spec(id).file;
    return number(static_cast<int>(id) + 1) + "-" + f.substr(0, f.size() - 4) + ".png";
}

std::string cellsLine(const Spec& s) {
    std::string t = dims(s.w, s.h) + " pixels";
    if (s.count > 1) {
        t += ": " + str(s.count) + " cells of " + dims(s.cellW, s.cellH);
        t += s.count > s.cols ? ", " + str(s.cols) + " to a row" : " in a row";
    }
    return t + ".";
}

struct Group {
    std::string label;
    Color c;
    const Guide* first;
};

std::vector<Group> groups(const Info& in) {
    std::vector<Group> out;
    for (const Guide& g : in.guides) {
        bool seen = false;
        for (const Group& k : out) seen = seen || k.label == g.label;
        if (!seen) out.push_back(Group{g.label, g.c, &g});
    }
    return out;
}

Image makeSheet(Id id, const Info& in, const Image& tmpl, const Image& cur) {
    const Spec& s = spec(id);
    const int S = 2 * std::clamp(std::min(1000 / s.w, 400 / s.h), 1, 6);
    const int aw = s.w * S, ah = s.h * S;
    const std::string headT = std::string("TEMPLATE   art/templates/") + s.file;
    const std::string headC = std::string("BUILT IN   art/current/") + s.file;
    const int pw = std::max({aw, font::width(headT, font::Big), font::width(headC, font::Big)});  // a panel's width
    const bool side = 2 * pw + 3 * kM <= 1400;
    const int W = std::max(1100, side ? 2 * pw + 3 * kM : aw + 2 * kM);
    const int textW = W - 2 * kM;
    const font::Face B = font::Big;
    const std::vector<Group> gs = groups(in);
    const bool oneRow = s.count > 1 && s.count == s.cols;

    // Cell names under the template, for a single row of cells; listed below
    // for a grid of them.
    auto cellLabel = [&](int i) {
        return id == CardRanks ? in.cells[static_cast<size_t>(i)] : str(i + 1) + " " + in.cells[static_cast<size_t>(i)];
    };
    font::Face cellFace = B;
    int cellLines = 0;
    if (oneRow && !in.cells.empty()) {
        // In the big font if every name fits on two lines, else the small one.
        for (font::Face f : {font::Big, font::Body}) {
            cellFace = f;
            cellLines = 0;
            for (int i = 0; i < s.count; ++i)
                cellLines = std::max(cellLines, static_cast<int>(font::wrap(cellLabel(i), s.cellW * S - 16, f).size()));
            if (cellLines <= 2) break;
        }
    }
    const int cellH = cellLines * lh(cellFace) + (cellLines ? 8 : 0);
    const int listCols = 3, listRows = !oneRow && s.count > 1 ? (s.count + listCols - 1) / listCols : 0;
    // A wide, thin strip also gets a close-up of its left end.
    const int zoomW = 64, zoomS = 10;
    const bool zoom = ah < 80 && s.w > 300;
    const int zoomH = zoom ? lh(B) + 6 + s.h * zoomS + 24 : 0;

    // Heights, top to bottom.
    const int titleH = lh(font::Huge) + lh(B) + 16;
    const int panelH = lh(B) + 6 + ah + cellH + 24;
    const int panelsH = side ? panelH : 2 * panelH;
    const int listH = listRows ? lh(B) + 6 + listRows * lh(B) + 16 : 0;
    int legendH = lh(B) + 6;
    if (s.count > 1) legendH += kTagH + 8;
    for (const Group& g : gs)
        legendH += std::max(kTagH + 2, static_cast<int>(font::wrap(g.label, textW - 44, B).size()) * lh(B)) + 6;
    legendH += 16;
    int notesH = lh(B) + 6;
    for (const std::string& n : in.notes) notesH += static_cast<int>(font::wrap(n, textW - 20, B).size()) * lh(B) + 6;
    const int H = kM + titleH + panelsH + zoomH + listH + legendH + notesH + kM;

    return render(W, H, [&] {
        art::rect(0, 0, W, H, kPaper);
        int y = kM;
        font::draw(number(static_cast<int>(id) + 1) + "  " + s.file, kM, y, kInk, font::Huge);
        y += lh(font::Huge);
        font::draw(std::string(s.title) + ". " + cellsLine(s), kM, y, kMuted, B);
        y += lh(B) + 16;

        // The template, with numbered tags on the guides, then the built-in art.
        auto panel = [&](int x, int py, bool isTemplate) {
            font::draw(isTemplate ? headT : headC, x, py, kMuted, B);
            py += lh(B) + 6;
            if (isTemplate) art::rect(x, py, aw, ah, kSlate);
            else checker(x, py, aw, ah, paleArt(cur));
            drawScaled(isTemplate ? tmpl : cur, x, py, S);
            if (S >= 8) pixelGrid(x, py, aw, ah, S, isTemplate ? Color{255, 255, 255, 26} : Color{0, 0, 0, 20});
            if (isTemplate) {
                std::vector<Rectangle> placed;
                for (size_t n = 0; n < gs.size(); ++n) {
                    const Guide& g = *gs[n].first;
                    int tx = x + g.x * S + 2, ty = py + g.y * S + 2;
                    if (g.mark == Mark::Line && g.h == 1) ty = py + g.y * S - kTagH - 2;
                    if (g.mark == Mark::Line && g.w == 1) tx = x + g.x * S + S + 3;
                    if (g.mark == Mark::Point) {
                        tx = x + g.x * S + S + 3;
                        ty = py + g.y * S + S / 2 - kTagH / 2;
                    }
                    if (g.mark == Mark::Segment) {
                        tx = x + (g.x + g.w / 2) * S;
                        ty = py + (g.y + g.h / 2) * S;
                    }
                    const int tw = tagWidth(static_cast<int>(n) + 1);
                    tx = std::clamp(tx, x + 1, x + aw - tw - 1);
                    ty = std::clamp(ty, py + 1, std::max(py + 1, py + ah - kTagH - 1));
                    // Step along to the right of any tag already there.
                    for (bool moved = true; moved;) {
                        moved = false;
                        for (const Rectangle& r : placed)
                            if (tx < r.x + r.width + 3 && tx + tw + 3 > r.x && ty < r.y + r.height && ty + kTagH > r.y) {
                                tx = static_cast<int>(r.x + r.width) + 4;
                                moved = true;
                            }
                    }
                    placed.push_back(Rectangle{static_cast<float>(tx), static_cast<float>(ty), static_cast<float>(tw),
                                               static_cast<float>(kTagH)});
                    drawTag(static_cast<int>(n) + 1, tx, ty, gs[n].c);
                }
                if (!oneRow && s.count > 1)
                    for (int i = 0; i < s.count; ++i) {
                        const Rectangle r = cell(id, i);
                        const int cx = x + static_cast<int>(r.x) * S + 3, cy = py + static_cast<int>(r.y + r.height) * S - 12;
                        art::rect(cx - 1, cy - 1, font::width(str(i + 1)) + 4, 11, pal::alpha(kInk, 0.75f));
                        font::draw(str(i + 1), cx + 1, cy + 1, pal::white);
                    }
            }
            py += ah;
            if (oneRow && !in.cells.empty())
                for (int i = 0; i < s.count; ++i) {
                    const std::vector<std::string> lines = font::wrap(cellLabel(i), s.cellW * S - 16, cellFace);
                    for (size_t k = 0; k < lines.size(); ++k)
                        font::drawCentered(lines[k], x + i * s.cellW * S + s.cellW * S / 2,
                                           py + 6 + static_cast<int>(k) * lh(cellFace), kInk, cellFace);
                }
        };
        panel(kM, y, true);
        if (side) panel(kM * 2 + pw, y, false);
        else panel(kM, y + panelH, false);
        y += panelsH;

        if (zoom) {
            font::draw("CLOSE UP   the left " + str(zoomW) + " pixels of each", kM, y, kMuted, B);
            y += lh(B) + 6;
            for (int k = 0; k < 2; ++k) {
                Image part = ImageFromImage(k == 0 ? tmpl : cur, Rectangle{0, 0, static_cast<float>(zoomW),
                                                                           static_cast<float>(s.h)});
                const int zx = kM + k * (zoomW * zoomS + kM);
                if (k == 0) art::rect(zx, y, zoomW * zoomS, s.h * zoomS, kSlate);
                else checker(zx, y, zoomW * zoomS, s.h * zoomS);
                drawScaled(part, zx, y, zoomS);
                pixelGrid(zx, y, zoomW * zoomS, s.h * zoomS, zoomS, k == 0 ? Color{255, 255, 255, 26} : Color{0, 0, 0, 20});
                UnloadImage(part);
            }
            y += s.h * zoomS + 24;
        }

        if (listRows) {
            font::draw("CELLS", kM, y, kMuted, B);
            y += lh(B) + 6;
            const int colW = textW / listCols;
            for (int i = 0; i < s.count; ++i)
                font::draw(str(i + 1) + "  " + in.cells[static_cast<size_t>(i)], kM + (i / listRows) * colW,
                           y + (i % listRows) * lh(B), kInk, B);
            y += listRows * lh(B) + 16;
        }

        font::draw("GUIDES", kM, y, kMuted, B);
        y += lh(B) + 6;
        if (s.count > 1) {
            art::rect(kM, y, 14, kTagH, opaque(kTintA));
            art::rect(kM + 14, y, 14, kTagH, opaque(kTintB));
            font::draw("Tinted squares: one cell each", kM + 44, y + 3, kInk, B);
            y += kTagH + 8;
        }
        for (size_t n = 0; n < gs.size(); ++n) {
            drawTag(static_cast<int>(n) + 1, kM, y, gs[n].c);
            const std::vector<std::string> lines = font::wrap(gs[n].label, textW - 44, B);
            for (size_t k = 0; k < lines.size(); ++k) font::draw(lines[k], kM + 44, y + 3 + static_cast<int>(k) * lh(B), kInk, B);
            y += std::max(kTagH + 2, static_cast<int>(lines.size()) * lh(B)) + 6;
        }
        y += 16;

        font::draw("NOTES", kM, y, kMuted, B);
        y += lh(B) + 6;
        for (const std::string& n : in.notes) {
            const std::vector<std::string> lines = font::wrap(n, textW - 20, B);
            font::draw("-", kM, y, kInk, B);
            for (size_t k = 0; k < lines.size(); ++k) font::draw(lines[k], kM + 20, y + static_cast<int>(k) * lh(B), kInk, B);
            y += static_cast<int>(lines.size()) * lh(B) + 6;
        }
    });
}

// Every file at a glance: what it is, its size and the built-in art.
Image makeOverview(const std::vector<Image>& cur) {
    const int W = 1640, colW = (W - 3 * kM) / 2, thumbH = 112;
    const font::Face B = font::Big;
    const int entryH = 2 * lh(B) + 8 + thumbH + 28;
    const int rows = (Count + 1) / 2;
    const int headH = lh(font::Huge) + 3 * lh(B) + 20;
    const int H = kM + headH + rows * entryH + kM;
    return render(W, H, [&] {
        art::rect(0, 0, W, H, kPaper);
        int y = kM;
        font::draw("52 CARDS: THE ART TO DRAW", kM, y, kInk, font::Huge);
        y += lh(font::Huge);
        font::draw("Save each picture as a PNG with exactly this name and size in the art folder, then press F5 in the "
                   "game.",
                   kM, y, kInk, B);
        y += lh(B);
        font::draw("Anything you haven't drawn yet stays as the built-in art shown here. art/README.md explains each one.",
                   kM, y, kInk, B);
        y += lh(B);
        font::draw("They are in the order to draw them: the cards first, then Mochi, the room and the little things.",
                   kM, y, kMuted, B);
        y += lh(B) + 20;
        for (int i = 0; i < Count; ++i) {
            const Spec& s = spec(static_cast<Id>(i));
            const int x = kM + (i % 2) * (colW + kM), ey = y + (i / 2) * entryH;
            font::draw(number(i + 1) + "  " + s.file, x, ey, kInk, B);
            font::drawRight(dims(s.w, s.h), x + colW, ey, kInk, B);
            font::draw(s.title, x, ey + lh(B), kMuted, B);
            if (s.count > 1)
                font::drawRight(str(s.count) + " cells of " + dims(s.cellW, s.cellH), x + colW, ey + lh(B), kMuted, B);
            const int ty = ey + 2 * lh(B) + 8;
            checker(x, ty, colW, thumbH, paleArt(cur[static_cast<size_t>(i)]));
            const float k = std::min({4.0f, static_cast<float>(colW) / s.w, static_cast<float>(thumbH) / s.h});
            const float sc = k >= 1 ? std::floor(k) : k;
            const int tw = static_cast<int>(s.w * sc), th = static_cast<int>(s.h * sc);
            Texture2D t = LoadTextureFromImage(cur[static_cast<size_t>(i)]);
            SetTextureFilter(t, sc >= 1 ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
            DrawTexturePro(t, Rectangle{0, 0, static_cast<float>(s.w), static_cast<float>(s.h)},
                           Rectangle{static_cast<float>(x + (colW - tw) / 2), static_cast<float>(ty + (thumbH - th) / 2),
                                     static_cast<float>(tw), static_cast<float>(th)},
                           Vector2{0, 0}, 0, WHITE);
            rlDrawRenderBatchActive();
            UnloadTexture(t);
        }
    });
}

// ------------------------------------------------------------ palette

struct Swatch {
    const char* name;
    unsigned rgb;
};
struct Family {
    const char* name;
    std::vector<Swatch> colours;
};
const std::vector<Family>& palette() {
    static const std::vector<Family> kFamilies = {
        {"Ink and paper",
         {{"Ink", 0x2E2235}, {"Ink, soft", 0x4A3B52}, {"Muted text", 0x806D80}, {"Paper", 0xFFF8EC},
          {"Paper shade", 0xF0E3CC}, {"Paper hover", 0xFFEFC8}, {"White", 0xFFFFFF}, {"Disabled", 0xD4C7BA},
          {"Disabled text", 0x8F7F86}}},
        {"Cards",
         {{"Card face", 0xFFFBF2}, {"Card shade", 0xE6DCC8}, {"Card edge", 0xB9A98F}, {"Hearts", 0xD52F38},
          {"Diamonds", 0x2874D0}, {"Clubs", 0x27864A}, {"Spades", 0x7451B8}, {"Hearts, light", 0xFF8A90},
          {"Diamonds, light", 0x8EC1FF}, {"Clubs, light", 0x7FD89F}, {"Spades, light", 0xC3A8F5}}},
        {"Gold and accents",
         {{"Gold", 0xF5C66B}, {"Gold, dark", 0xD0954A}, {"Gold, light", 0xFFE6AA}, {"Tape pink", 0xF4B6C2},
          {"Tape mint", 0xA8E6C1}, {"Sticker pink", 0xF5B8D8}, {"Quick Hands blue", 0x6F8FCB}, {"Heart pink", 0xFF8FA3},
          {"Heart pink, light", 0xFFC4CF}}},
        {"Card backs",
         {{"Classic", 0x5B3F6E}, {"Classic, light", 0x8061A0}, {"Wax", 0x8C2A2E}, {"Wax, light", 0xB8443F},
          {"Shelf", 0x6B4A2B}, {"Shelf, light", 0x8E6A3E}, {"Swift", 0x1F6F78}, {"Swift, light", 0x2FA3A6},
          {"Jester", 0x5B2C83}, {"Jester gold", 0xF2C14E}, {"Ledger", 0x2B5C3A}, {"Ledger, light", 0x3E8456},
          {"Midnight", 0x1A1E3A}, {"Midnight, light", 0x2E3563}, {"Gold Leaf", 0xA67C1A}, {"Gold Leaf, light", 0xE0B54A},
          {"Hourglass", 0x7A5C3E}, {"Hourglass, light", 0xC9A66B}}},
        {"Mochi",
         {{"Outline", 0x3B2420}, {"Fur", 0xE9975C}, {"Fur, light", 0xF6B27A}, {"Stripes", 0xC46B35},
          {"Fur, shade", 0xB8612F}, {"White fur", 0xFFF2E2}, {"Nose and ears", 0xF2A0AE}}},
        {"Table wood",
         {{"Wood 1", 0x24161A}, {"Wood 2", 0x34211F}, {"Wood 3", 0x472D25}, {"Wood 4", 0x5C3B2D}, {"Wood 5", 0x714A36},
          {"Wood 6", 0x875B40}}},
        {"Felt mat",
         {{"Felt 1", 0x1A1521}, {"Felt 2", 0x221B2B}, {"Felt 3", 0x2B2336}, {"Felt 4", 0x352B41}, {"Felt 5", 0x40344D},
          {"Felt 6", 0x4B3D58}, {"Stitching", 0xB9A4C4}}},
        {"Window frame and sill",
         {{"Frame, dark", 0x2A1B18}, {"Frame", 0x4A3024}, {"Frame, light", 0x6E4934}, {"Sill", 0x7A5139},
          {"Sill, lit edge", 0x936449}, {"Sill grain", 0x6C4632}, {"Sill front edge", 0xA0714F}}},
        {"Night sky and city",
         {{"Sky 1", 0x0E1124}, {"Sky 2", 0x13172E}, {"Sky 3", 0x191E3A}, {"Sky 4", 0x202646}, {"Sky 5", 0x282F53},
          {"Sky 6", 0x323862}, {"Near buildings", 0x111428}, {"Far buildings", 0x1C2140}, {"Window, warm", 0xFFC56E},
          {"Window, pale", 0xFFE2A8}, {"Window, blue", 0x9FD3FF}, {"Far window", 0x8A7A6A}, {"Street light", 0xFFB45C},
          {"Street light, pale", 0xFFD9A0}, {"Sign, teal", 0x7FD1C9}, {"Sign, pink", 0xFF9AB0}}},
        {"Rain and glass",
         {{"Rain, near", 0xB8C6F0}, {"Rain, far", 0x8E9CCB}, {"Drop", 0xDCE6FF}, {"Drop trail", 0xC9D4F5},
          {"Mist", 0xB4BDD6}, {"Zzz", 0xDCE4FF}}},
        {"Candle, mug and plant",
         {{"Brass, dark", 0x8A5E22}, {"Brass", 0xD9A548}, {"Brass, light", 0xF4CF7A}, {"Wax", 0xF4E7CE},
          {"Wax, shade", 0xDCC9A8}, {"Wax, light", 0xFFF8EA}, {"Flame, outer", 0xF5913E}, {"Flame", 0xFFD27A},
          {"Flame, core", 0xFFF6DC}, {"Mug", 0xE7889B}, {"Mug, shade", 0xC0657A}, {"Mug, light", 0xF7B3C0},
          {"Mug rim", 0xFBE6EA}, {"Tea", 0x6E3B26}, {"Steam", 0xE8E2F0}, {"Leaf", 0x6FAF6A}, {"Leaf, light", 0x8FD08A},
          {"Pot", 0xD98A62}, {"Pot, shade", 0xC0714C}}},
        {"Fairy lights and wire",
         {{"Bulb, warm", 0xFFD98A}, {"Bulb, orange", 0xFFB86B}, {"Bulb, pale", 0xFFE9C2}, {"Bulb, pink", 0xFFA3A3},
          {"Light wire", 0x1A1414}, {"Binding hole", 0x3A2A36}, {"Binding wire", 0xC9C4D6},
          {"Binding wire, shade", 0x6F6A80}, {"Binding wire, dark", 0x4A4658}}},
    };
    return kFamilies;
}

std::string hex(unsigned rgb) {
    char b[8];
    std::snprintf(b, sizeof b, "%06X", rgb & 0xFFFFFF);
    return b;
}

bool writeText(const std::string& path, const std::string& text) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

bool writePalette(const std::string& dir) {
    std::string gpl = "GIMP Palette\nName: 52 Cards\nColumns: 8\n#\n";
    std::string hx;
    for (const Family& fam : palette()) {
        gpl += "# " + std::string(fam.name) + "\n";
        for (const Swatch& s : fam.colours) {
            char line[96];
            std::snprintf(line, sizeof line, "%3u %3u %3u\t%s\n", (s.rgb >> 16) & 0xFF, (s.rgb >> 8) & 0xFF, s.rgb & 0xFF,
                          s.name);
            gpl += line;
            hx += hex(s.rgb) + "\n";
        }
    }
    bool ok = writeText(dir + "/palette.gpl", gpl) && writeText(dir + "/palette.hex", hx);
    // A sheet to look at and pick colours from.
    const int W = 1180, sw = 56, gap = 12, perRow = (W - 2 * kM + gap) / (sw + gap);
    const font::Face B = font::Big;
    int H = kM + lh(font::Huge) + lh(B) + 16;
    for (const Family& fam : palette()) {
        const int n = static_cast<int>(fam.colours.size());
        H += lh(B) + 6 + ((n + perRow - 1) / perRow) * (sw + 26) + 10;
    }
    H += kM;
    Image img = render(W, H, [&] {
        art::rect(0, 0, W, H, kPaper);
        int y = kM;
        font::draw("52 CARDS: THE PALETTE", kM, y, kInk, font::Huge);
        y += lh(font::Huge);
        font::draw("The colours of the built-in art. Use them, or any colours you like.", kM, y, kMuted, B);
        y += lh(B) + 16;
        for (const Family& fam : palette()) {
            font::draw(fam.name, kM, y, kInk, B);
            y += lh(B) + 6;
            const int n = static_cast<int>(fam.colours.size());
            for (int i = 0; i < n; ++i) {
                const int x = kM + (i % perRow) * (sw + gap), yy = y + (i / perRow) * (sw + 26);
                art::rect(x - 1, yy - 1, sw + 2, sw + 2, kInk);
                art::rect(x, yy, sw, sw, pal::rgb(fam.colours[static_cast<size_t>(i)].rgb));
                font::drawCentered(hex(fam.colours[static_cast<size_t>(i)].rgb), x + sw / 2, yy + sw + 6, kMuted);
            }
            y += ((n + perRow - 1) / perRow) * (sw + 26) + 10;
        }
    });
    ok = ExportImage(img, (dir + "/palette.png").c_str()) && ok;
    UnloadImage(img);
    return ok;
}

Image builtin(Id id) {
    Image img = scene::builtinArt(id);
    if (!img.data) img = art::builtinArt(id);
    if (!img.data) img = widget::builtinArt(id);
    return img;
}

std::string join(const std::string& dir, const std::string& name) {
    if (dir.empty()) return name;
    const char last = dir.back();
    return last == '/' || last == '\\' ? dir + name : dir + "/" + name;
}

}  // namespace

bool exportKit(const std::string& dir) {
    const std::string sub[4] = {join(dir, "templates"), join(dir, "current"), join(dir, "guides"), join(dir, "palette")};
    for (const std::string& d : sub)
        if (MakeDirectory(d.c_str()) != 0 || !DirectoryExists(d.c_str())) {
            std::fprintf(stderr, "52 Cards: cannot make the folder %s\n", d.c_str());
            return false;
        }
    bool ok = true;
    std::vector<Image> cur(Count);
    for (int i = 0; i < Count; ++i) {
        const Id id = static_cast<Id>(i);
        const Spec& s = spec(id);
        cur[static_cast<size_t>(i)] = builtin(id);
        const Image& img = cur[static_cast<size_t>(i)];
        if (img.width != s.w || img.height != s.h) {
            std::fprintf(stderr, "52 Cards: the built-in %s came out %dx%d, not %dx%d\n", s.file, img.width, img.height,
                         s.w, s.h);
            ok = false;
        }
    }
    scene::layout(kViewW, Canvas::kMaxH);
    for (int i = 0; i < Count && ok; ++i) {
        const Id id = static_cast<Id>(i);
        const Spec& s = spec(id);
        const Info in = info(id);
        Image tmpl = makeTemplate(id, in);
        Image sheet = makeSheet(id, in, tmpl, cur[static_cast<size_t>(i)]);
        ok = ExportImage(tmpl, join(sub[0], s.file).c_str()) && ok;
        ok = ExportImage(cur[static_cast<size_t>(i)], join(sub[1], s.file).c_str()) && ok;
        ok = ExportImage(sheet, join(sub[2], sheetName(id)).c_str()) && ok;
        UnloadImage(tmpl);
        UnloadImage(sheet);
    }
    if (ok) {
        Image over = makeOverview(cur);
        ok = ExportImage(over, join(sub[2], "00-overview.png").c_str());
        UnloadImage(over);
    }
    ok = ok && writePalette(sub[3]);
    for (Image& img : cur)
        if (img.data) UnloadImage(img);
    return ok;
}

}  // namespace artkit
