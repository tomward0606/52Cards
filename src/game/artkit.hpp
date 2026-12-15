// Art you can replace. Every piece of art in the game is drawn in code, but
// each one listed here can be swapped for a PNG of your own: put the file in
// the art folder and the game uses it instead (press F5 to reload while the
// game runs). A file of the wrong size is ignored with a message, so the
// built-in art always stands in. art/README.md has the guide for each file.
//
// The art folder is the one given with --art DIR, or else the first folder
// called "art" found in the working directory or beside the game (or up to
// four folders above it, so a build inside the repository finds the repo's).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "raylib.h"

namespace artkit {

// In the order art/README.md lists them; the guide sheets are numbered the same way.
enum Id : int {
    CardBlanks,
    CardRanks,
    CardPips,
    CardCourt,
    CardBacks,
    CardBacksSmall,
    Cat,
    Table,
    WindowView,
    Candle,
    CandleFlame,
    Mug,
    Plant,
    WindowSill,
    WindowMullion,
    Stickers,
    UpgradeIcons,
    TalentIcons,
    Panel,
    PanelTape,
    Buttons,
    Spiral,
    Count
};

struct Spec {
    const char* file;   // the file name in the art folder
    const char* title;  // what it is
    int w, h;           // the image, in pixels
    int cellW, cellH;   // one frame or cell (the whole image if there is one)
    int cols, count;    // cells across, and in all
};
const Spec& spec(Id id);

// The view and the table are drawn this big and cropped to the window: the
// widest the scene gets (a 960 x 540 canvas less the notebook), and the
// tallest the glass and the table get.
constexpr int kViewW = 776, kViewH = 280, kTableH = 245, kSillH = 15;

// Looks for replacement art. An empty dir searches as described above;
// "-" turns replacements off.
void load(const std::string& dir = "");
void unload();
int loadedCount();
const std::string& folder();                   // the folder in use ("" if none)
const std::vector<std::string>& problems();    // files that were skipped, and why

bool has(Id id);
const Image& image(Id id);  // the replacement, in RGBA (only when has(id))
Texture2D texture(Id id);   // the same, on the GPU
Rectangle cell(Id id, int i);
Color pixel(Id id, int x, int y);  // a pixel of the replacement (BLANK outside it)

// Drawing a replacement: one cell, any part of the image, or a cell as a
// nine-slice (corners kept, edges and middle repeated to fill w x h).
void drawCell(Id id, int i, int x, int y, Color tint = WHITE);
void drawPart(Id id, Rectangle src, int x, int y, Color tint = WHITE);
// With silhouette, only the shape is drawn, all in the tint (for shadows).
void drawNine(Id id, int i, int border, int x, int y, int w, int h, Color tint = WHITE, bool silhouette = false);

// Runs `draw` into a new transparent w x h image. Semi-transparent pixels keep
// their true colour, so the image looks the same drawn over anything as the
// drawing would have.
Image render(int w, int h, const std::function<void()>& draw);
void unpremultiply(Image& img);

// Writes the art kit into dir: templates/ (each file's canvas with guide
// lines), current/ (the built-in art laid out exactly like a replacement),
// guides/ (big labelled sheets) and palette/. Needs the window open and the
// built-in art loaded (no replacements).
bool exportKit(const std::string& dir);

// ---- Guides, for the templates and guide sheets.
enum class Mark {
    Box,      // an outline
    Area,     // a tinted zone
    Line,     // a line one pixel wide (w or h is 1)
    Point,    // one pixel
    Unused,   // hatched: the game never shows this part
    Segment,  // a straight line from (x, y) to (x + w, y + h)
};
struct Guide {
    Mark mark;
    Color c;
    int x, y, w, h;
    std::string label;
};

}  // namespace artkit
