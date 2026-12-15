#include "artkit.hpp"

#include <algorithm>
#include <cstdio>

#include "rlgl.h"

namespace artkit {

namespace {

const Spec kSpecs[Count] = {
    {"card-blanks.png", "Blank card faces", 150, 34, 30, 34, 5, 5},
    {"card-ranks.png", "Card ranks", 143, 9, 11, 9, 13, 13},
    {"card-pips.png", "Suit symbols", 64, 16, 16, 16, 4, 4},
    {"card-court.png", "Court marks", 21, 6, 7, 6, 3, 3},
    {"card-backs.png", "Card backs", 252, 32, 28, 32, 9, 9},
    {"card-backs-small.png", "Small card backs", 99, 17, 11, 17, 9, 9},
    {"cat.png", "Mochi the cat", 460, 34, 46, 34, 10, 10},
    {"table.png", "The table", kViewW, kTableH, kViewW, kTableH, 1, 1},
    {"window-view.png", "The view from the window", kViewW, kViewH, kViewW, kViewH, 1, 1},
    {"candle.png", "Candle", 20, 24, 20, 24, 1, 1},
    {"candle-flame.png", "Candle flame", 28, 10, 7, 10, 4, 4},
    {"mug.png", "Mug of tea", 18, 16, 18, 16, 1, 1},
    {"plant.png", "Pot plant", 16, 20, 16, 20, 1, 1},
    {"window-sill.png", "Window sill", kViewW, kSillH, kViewW, kSillH, 1, 1},
    {"window-mullion.png", "Window bars", 7, kViewH, 7, kViewH, 1, 1},
    {"stickers.png", "Stickers", 90, 27, 9, 9, 10, 30},
    {"upgrade-icons.png", "Upgrade badges", 176, 16, 16, 16, 11, 11},
    {"talent-icons.png", "Workshop badges", 90, 18, 18, 18, 5, 5},
    {"panel.png", "Paper panel", 24, 24, 24, 24, 1, 1},
    {"panel-tape.png", "Washi tape", 36, 6, 18, 6, 2, 2},
    {"buttons.png", "Buttons", 112, 16, 16, 16, 7, 7},
    {"spiral.png", "Notebook wire", 12, 9, 12, 9, 1, 1},
};

struct Slot {
    Image img{};
    Texture2D tex{};
    Texture2D shape{};  // the same in white, made when first needed
    bool on = false;
};
Slot g_slots[Count];
std::string g_folder;
std::vector<std::string> g_problems;
int g_count = 0;

std::string join(const std::string& dir, const std::string& file) {
    if (dir.empty()) return file;
    const char last = dir.back();
    return last == '/' || last == '\\' ? dir + file : dir + "/" + file;
}

std::string trimSlashes(std::string d) {
    while (d.size() > 1 && (d.back() == '/' || d.back() == '\\')) d.pop_back();
    return d;
}

std::string findFolder() {
    std::vector<std::string> tries;
    tries.push_back(join(GetWorkingDirectory(), "art"));
    std::string dir = trimSlashes(GetApplicationDirectory());
    for (int i = 0; i < 5 && !dir.empty(); ++i) {
        tries.push_back(join(dir, "art"));
        const std::string up = trimSlashes(GetPrevDirectoryPath(dir.c_str()));
        if (up == dir) break;
        dir = up;
    }
    for (const std::string& t : tries)
        if (DirectoryExists(t.c_str())) return t;
    return "";
}

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

}  // namespace

const Spec& spec(Id id) { return kSpecs[std::clamp(static_cast<int>(id), 0, Count - 1)]; }

void unload() {
    for (Slot& s : g_slots) {
        if (s.tex.id) UnloadTexture(s.tex);
        if (s.shape.id) UnloadTexture(s.shape);
        if (s.img.data) UnloadImage(s.img);
        s = Slot{};
    }
    g_count = 0;
}

void load(const std::string& dir) {
    unload();
    g_problems.clear();
    g_folder.clear();
    if (dir == "-") return;
    if (!dir.empty() && !DirectoryExists(dir.c_str())) {
        g_problems.push_back("There is no art folder at " + dir + ".");
    } else {
        g_folder = dir.empty() ? findFolder() : dir;
    }
    if (!g_folder.empty()) {
        for (int i = 0; i < Count; ++i) {
            const Spec& s = kSpecs[i];
            const std::string path = join(g_folder, s.file);
            if (!FileExists(path.c_str())) continue;
            Image img = LoadImage(path.c_str());
            if (!img.data) {
                g_problems.push_back(std::string(s.file) + " could not be read (save it as a PNG), so the built-in art is used.");
                continue;
            }
            if (img.width != s.w || img.height != s.h) {
                g_problems.push_back(std::string(s.file) + " is " + std::to_string(img.width) + "x" +
                                     std::to_string(img.height) + " but must be " + std::to_string(s.w) + "x" +
                                     std::to_string(s.h) + ", so the built-in art is used.");
                UnloadImage(img);
                continue;
            }
            ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            Slot& slot = g_slots[i];
            slot.img = img;
            slot.tex = LoadTextureFromImage(img);
            SetTextureFilter(slot.tex, TEXTURE_FILTER_POINT);
            slot.on = true;
            ++g_count;
        }
        // A PNG with a name the game doesn't know is probably a typo.
        FilePathList files = LoadDirectoryFilesEx(g_folder.c_str(), ".png", false);
        for (unsigned i = 0; i < files.count; ++i) {
            const std::string name = GetFileName(files.paths[i]);
            bool known = false, wrongCase = false;
            for (int k = 0; k < Count; ++k) {
                if (name == kSpecs[k].file) known = true;
                // On a filesystem that ignores case the file loaded anyway.
                else if (lower(name) == kSpecs[k].file) (g_slots[k].on ? known : wrongCase) = true;
            }
            if (known) continue;
            if (wrongCase) g_problems.push_back(name + ": file names must be lower case (" + lower(name) + ").");
            else g_problems.push_back(name + " is not one of the art files (art/README.md lists them).");
        }
        UnloadDirectoryFiles(files);
    }
    for (const std::string& p : g_problems) std::fprintf(stderr, "52 Cards art: %s\n", p.c_str());
}

int loadedCount() { return g_count; }
const std::string& folder() { return g_folder; }
const std::vector<std::string>& problems() { return g_problems; }

bool has(Id id) { return id >= 0 && id < Count && g_slots[id].on; }
const Image& image(Id id) { return g_slots[std::clamp(static_cast<int>(id), 0, Count - 1)].img; }
Texture2D texture(Id id) { return g_slots[std::clamp(static_cast<int>(id), 0, Count - 1)].tex; }

Rectangle cell(Id id, int i) {
    const Spec& s = spec(id);
    i = std::clamp(i, 0, s.count - 1);
    return Rectangle{static_cast<float>((i % s.cols) * s.cellW), static_cast<float>((i / s.cols) * s.cellH),
                     static_cast<float>(s.cellW), static_cast<float>(s.cellH)};
}

Color pixel(Id id, int x, int y) {
    const Image& im = image(id);
    if (!im.data || x < 0 || y < 0 || x >= im.width || y >= im.height) return BLANK;
    return static_cast<const Color*>(im.data)[static_cast<size_t>(y) * im.width + x];
}

void drawPart(Id id, Rectangle src, int x, int y, Color tint) {
    if (!has(id) || src.width <= 0 || src.height <= 0) return;
    DrawTextureRec(texture(id), src, Vector2{static_cast<float>(x), static_cast<float>(y)}, tint);
}

void drawCell(Id id, int i, int x, int y, Color tint) { drawPart(id, cell(id, i), x, y, tint); }

void drawNine(Id id, int i, int border, int x, int y, int w, int h, Color tint, bool silhouette) {
    if (!has(id) || w <= 0 || h <= 0) return;
    Slot& slot = g_slots[id];
    if (silhouette && !slot.shape.id) {
        Image white = ImageCopy(slot.img);
        Color* p = static_cast<Color*>(white.data);
        for (int k = 0; k < white.width * white.height; ++k) p[k] = Color{255, 255, 255, p[k].a};
        slot.shape = LoadTextureFromImage(white);
        SetTextureFilter(slot.shape, TEXTURE_FILTER_POINT);
        UnloadImage(white);
    }
    const Texture2D tex = silhouette ? slot.shape : slot.tex;
    const Rectangle c = cell(id, i);
    const int cw = static_cast<int>(c.width), ch = static_cast<int>(c.height);
    const int cx = static_cast<int>(c.x), cy = static_cast<int>(c.y);
    // Borders shrink on a box too small for them.
    const int bx = std::min(border, w / 2), by = std::min(border, h / 2);
    const int midW = cw - 2 * border, midH = ch - 2 * border;
    // Columns and rows of the box: the left border, repeats of the middle, the right border.
    auto spans = [](int size, int b, int mid, int cellSize, int border, std::vector<int>& at, std::vector<int>& len,
                    std::vector<int>& from) {
        at.push_back(0);
        len.push_back(b);
        from.push_back(0);
        for (int p = b; p < size - b; p += mid) {
            at.push_back(p);
            len.push_back(std::min(mid, size - b - p));
            from.push_back(border);
        }
        at.push_back(size - b);
        len.push_back(b);
        from.push_back(cellSize - b);
    };
    std::vector<int> ax, lx, fx, ay, ly, fy;
    spans(w, bx, std::max(1, midW), cw, border, ax, lx, fx);
    spans(h, by, std::max(1, midH), ch, border, ay, ly, fy);
    for (size_t r = 0; r < ay.size(); ++r)
        for (size_t k = 0; k < ax.size(); ++k) {
            if (lx[k] <= 0 || ly[r] <= 0) continue;
            DrawTextureRec(tex,
                           Rectangle{static_cast<float>(cx + fx[k]), static_cast<float>(cy + fy[r]),
                                     static_cast<float>(lx[k]), static_cast<float>(ly[r])},
                           Vector2{static_cast<float>(x + ax[k]), static_cast<float>(y + ay[r])}, tint);
        }
}

void unpremultiply(Image& img) {
    if (!img.data || img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return;
    Color* p = static_cast<Color*>(img.data);
    const size_t n = static_cast<size_t>(img.width) * img.height;
    for (size_t i = 0; i < n; ++i) {
        Color& c = p[i];
        if (c.a == 0) {
            c = BLANK;
            continue;
        }
        if (c.a == 255) continue;
        auto up = [&](unsigned char v) { return static_cast<unsigned char>(std::min(255, (v * 255 + c.a / 2) / c.a)); };
        c.r = up(c.r);
        c.g = up(c.g);
        c.b = up(c.b);
    }
}

Image render(int w, int h, const std::function<void()>& draw) {
    RenderTexture2D rt = LoadRenderTexture(w, h);
    BeginTextureMode(rt);
    ClearBackground(BLANK);
    // Colour blends as usual, but coverage adds up instead of being squared, so
    // after dividing out the alpha each pixel has its true colour.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD,
                              RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    draw();
    EndBlendMode();
    EndTextureMode();
    Image img = LoadImageFromTexture(rt.texture);
    UnloadRenderTexture(rt);
    ImageFlipVertical(&img);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unpremultiply(img);
    return img;
}

}  // namespace artkit
