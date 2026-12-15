#include "font.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace font {

namespace {

// Glyph rows separated by spaces, '#' = ink. Rows 0-6 sit on the baseline
// (capitals are 7 tall, lower case 5), rows 7-8 hold descenders.
struct GlyphSrc {
    uint32_t cp;
    const char* rows;
};

const GlyphSrc kBody[] = {
    {' ', "..."},
    {'!', "# # # # # . #"},
    {'"', "#.# #.#"},
    {'#', ".#.#. .#.#. ##### .#.#. ##### .#.#. .#.#."},
    {'$', "..#.. .#### #.#.. .###. ..#.# ####. ..#.."},
    {'%', "##..# ##..# ...#. ..#.. .#... #..## #..##"},
    {'&', ".##.. #..#. #.#.. .#... #.#.# #..#. .##.#"},
    {'\'', "# #"},
    {'(', ".# #. #. #. #. #. .#"},
    {')', "#. .# .# .# .# .# #."},
    {'*', "..... ..#.. #.#.# .###. #.#.# ..#.."},
    {'+', "..... ..#.. ..#.. ##### ..#.. ..#.."},
    {',', ".. .. .. .. .. .. .# #."},
    {'-', ".... .... .... ####"},
    {'.', ". . . . . . #"},
    {'/', "....# ....# ...#. ..#.. .#... #.... #...."},
    {'0', ".###. #...# #..## #.#.# ##..# #...# .###."},
    {'1', "..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###."},
    {'2', ".###. #...# ....# ...#. ..#.. .#... #####"},
    {'3', ".###. #...# ....# ..##. ....# #...# .###."},
    {'4', "...#. ..##. .#.#. #..#. ##### ...#. ...#."},
    {'5', "##### #.... ####. ....# ....# #...# .###."},
    {'6', ".###. #.... #.... ####. #...# #...# .###."},
    {'7', "##### ....# ...#. ..#.. ..#.. ..#.. ..#.."},
    {'8', ".###. #...# #...# .###. #...# #...# .###."},
    {'9', ".###. #...# #...# .#### ....# ....# .###."},
    {':', ". . # . . # ."},
    {';', ".. .. .# .. .. .# #."},
    {'<', "...# ..#. .#.. #... .#.. ..#. ...#"},
    {'=', ".... .... #### .... ####"},
    {'>', "#... .#.. ..#. ...# ..#. .#.. #..."},
    {'?', ".###. #...# ....# ...#. ..#.. ..... ..#.."},
    {'@', ".###. #...# #.### #.#.# #.### #.... .###."},
    {'A', ".###. #...# #...# ##### #...# #...# #...#"},
    {'B', "####. #...# #...# ####. #...# #...# ####."},
    {'C', ".###. #...# #.... #.... #.... #...# .###."},
    {'D', "####. #...# #...# #...# #...# #...# ####."},
    {'E', "##### #.... #.... ####. #.... #.... #####"},
    {'F', "##### #.... #.... ####. #.... #.... #...."},
    {'G', ".###. #...# #.... #.### #...# #...# .####"},
    {'H', "#...# #...# #...# ##### #...# #...# #...#"},
    {'I', "### .#. .#. .#. .#. .#. ###"},
    {'J', "..### ....# ....# ....# #...# #...# .###."},
    {'K', "#...# #..#. #.#.. ##... #.#.. #..#. #...#"},
    {'L', "#.... #.... #.... #.... #.... #.... #####"},
    {'M', "#...# ##.## #.#.# #.#.# #...# #...# #...#"},
    {'N', "#...# ##..# #.#.# #..## #...# #...# #...#"},
    {'O', ".###. #...# #...# #...# #...# #...# .###."},
    {'P', "####. #...# #...# ####. #.... #.... #...."},
    {'Q', ".###. #...# #...# #...# #.#.# #..#. .##.#"},
    {'R', "####. #...# #...# ####. #.#.. #..#. #...#"},
    {'S', ".###. #...# #.... .###. ....# #...# .###."},
    {'T', "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#.."},
    {'U', "#...# #...# #...# #...# #...# #...# .###."},
    {'V', "#...# #...# #...# #...# #...# .#.#. ..#.."},
    {'W', "#...# #...# #...# #.#.# #.#.# ##.## #...#"},
    {'X', "#...# #...# .#.#. ..#.. .#.#. #...# #...#"},
    {'Y', "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#.."},
    {'Z', "##### ....# ...#. ..#.. .#... #.... #####"},
    {'[', "## #. #. #. #. #. ##"},
    {'\\', "#.... #.... .#... ..#.. ...#. ....# ....#"},
    {']', "## .# .# .# .# .# ##"},
    {'^', "..#.. .#.#. #...#"},
    {'_', "..... ..... ..... ..... ..... ..... ..... #####"},
    {'`', "#. .#"},
    {'a', "..... ..... .###. ....# .#### #...# .####"},
    {'b', "#.... #.... ####. #...# #...# #...# ####."},
    {'c', ".... .... .### #... #... #... .###"},
    {'d', "....# ....# .#### #...# #...# #...# .####"},
    {'e', "..... ..... .###. #...# ##### #.... .###."},
    {'f', "..## .#.. #### .#.. .#.. .#.. .#.."},
    {'g', "..... ..... .#### #...# #...# #...# .#### ....# .###."},
    {'h', "#.... #.... ####. #...# #...# #...# #...#"},
    {'i', "# . # # # # #"},
    {'j', "..# ... ..# ..# ..# ..# ..# ..# ##."},
    {'k', "#... #... #..# #.#. ##.. #.#. #..#"},
    {'l', "#. #. #. #. #. #. .#"},
    {'m', "..... ..... ##.#. #.#.# #.#.# #.#.# #.#.#"},
    {'n', "..... ..... ####. #...# #...# #...# #...#"},
    {'o', "..... ..... .###. #...# #...# #...# .###."},
    {'p', "..... ..... ####. #...# #...# #...# ####. #.... #...."},
    {'q', "..... ..... .#### #...# #...# #...# .#### ....# ....#"},
    {'r', ".... .... #.## ##.. #... #... #..."},
    {'s', "..... ..... .#### #.... .###. ....# ####."},
    {'t', ".#. .#. ### .#. .#. .#. ..#"},
    {'u', "..... ..... #...# #...# #...# #...# .####"},
    {'v', "..... ..... #...# #...# #...# .#.#. ..#.."},
    {'w', "..... ..... #...# #...# #.#.# #.#.# .#.#."},
    {'x', "..... ..... #...# .#.#. ..#.. .#.#. #...#"},
    {'y', "..... ..... #...# #...# #...# #...# .#### ....# .###."},
    {'z', "..... ..... ##### ...#. ..#.. .#... #####"},
    {'{', "..# .#. .#. #.. .#. .#. ..#"},
    {'|', "# # # # # # # # #"},
    {'}', "#.. .#. .#. ..# .#. .#. #.."},
    {'~', "..... ..... .##.# #.##."},
    {0x00D7, "... ... #.# .#. #.#"},                                       // multiplication sign
    {0x2192, "..... ..#.. ...#. ##### ...#. ..#.."},                       // right arrow
    {0x2190, "..... ..#.. .#... ##### .#... ..#.."},                       // left arrow
    {0x2191, "..#.. .###. #.#.# ..#.. ..#.. ..#.. ..#.."},                 // up arrow
    {0x2193, "..#.. ..#.. ..#.. ..#.. #.#.# .###. ..#.."},                 // down arrow
    {0x00B7, ". . . #"},                                                   // middle dot
    {0x2026, "..... ..... ..... ..... ..... ..... #.#.#"},                 // ellipsis
    {0x2665, ".##.##. ####### ####### ####### .#####. ..###.. ...#..."},   // heart
    {0x2666, "...#... ..###.. .#####. ####### .#####. ..###.. ...#..."},   // diamond
    {0x2663, "..###.. ..###.. ####### ####### ##.#.## ...#... ..###.."},   // club
    {0x2660, "...#... ..###.. .#####. ####### ####### ##.#.## ..###.."},   // spade
    {0x2605, "...#... ..###.. ####### .#####. ..###.. .##.##. ##...##"},   // star
    {0x2713, "..... ....# ...#. #.#.. .#..."},                             // check mark
    {0x266A, "..##. ..#.# ..#.. ..#.. ###.. ###.."},                       // note
    {0x2261, "..... ##### ..... ##### ..... #####"},                       // menu
    {0x2022, "... ... ### ### ###"},                                       // bullet
    {0x25A1, "..... ..... ##### #...# #...# #...# #####"},                 // hollow square
    {0x25AC, "....... ....... ....... ....... ####### #######"},           // bar
    {0x221E, "....... ....... .##.##. #..#..# .##.##."},                   // infinity
    {0x00BB, "..... #.#.. .#.#. ..#.# .#.#. #.#.."},                       // double arrow
    {0x25B6, "#.... ##... ###.. ####. ###.. ##... #...."},                 // play
    // Superscript digits (for "10^67"): the Tiny digits, sitting at cap height.
    {0x2070, "### #.# #.# #.# ###"},
    {0x00B9, ".# ## .# .# .#"},
    {0x00B2, "### ..# ### #.. ###"},
    {0x00B3, "### ..# .## ..# ###"},
    {0x2074, "#.# #.# ### ..# ..#"},
    {0x2075, "### #.. ### ..# ###"},
    {0x2076, "### #.. ### #.# ###"},
    {0x2077, "### ..# ..# .#. .#."},
    {0x2078, "### #.# ### #.# ###"},
    {0x2079, "### #.# ### ..# ###"},
};

const GlyphSrc kTiny[] = {
    {' ', ".."},
    {'0', "### #.# #.# #.# ###"},
    {'1', ".# ## .# .# .#"},
    {'2', "### ..# ### #.. ###"},
    {'3', "### ..# .## ..# ###"},
    {'4', "#.# #.# ### ..# ..#"},
    {'5', "### #.. ### ..# ###"},
    {'6', "### #.. ### #.# ###"},
    {'7', "### ..# ..# .#. .#."},
    {'8', "### #.# ### #.# ###"},
    {'9', "### #.# ### ..# ###"},
    {'J', "..# ..# ..# #.# .#."},
    {'Q', ".#. #.# #.# ##. .##"},
    {'K', "#.# #.# ##. #.# #.#"},
    {'A', ".#. #.# ### #.# #.#"},
    {'+', "... .#. ### .#. ..."},
    {'x', "... #.# .#. #.# ..."},
};

struct Bitmap {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    uint8_t at(int x, int y) const { return (x < 0 || y < 0 || x >= w || y >= h) ? 0 : px[y * w + x]; }
};

struct Glyph {
    Rectangle src;  // in the atlas
    int w;          // advance without spacing
};

struct FaceData {
    Texture2D atlas{};
    std::unordered_map<uint32_t, Glyph> glyphs;
    int spacing = 1, line = 11, cap = 7;
};

FaceData g_faces[FaceCount];

Bitmap parse(const char* rows, int height) {
    std::vector<std::string> lines;
    std::string cur;
    for (const char* p = rows;; ++p) {
        if (*p == ' ' || *p == 0) {
            lines.push_back(cur);
            cur.clear();
            if (*p == 0) break;
        } else {
            cur += *p;
        }
    }
    Bitmap b;
    for (const auto& l : lines) b.w = std::max(b.w, static_cast<int>(l.size()));
    b.h = height;
    b.px.assign(b.w * b.h, 0);
    for (int y = 0; y < static_cast<int>(lines.size()) && y < height; ++y)
        for (int x = 0; x < static_cast<int>(lines[y].size()); ++x) b.px[y * b.w + x] = lines[y][x] == '#';
    return b;
}

// Scale2x (EPX), fill-only: doubles a bitmap and fills the inside corners of
// diagonal steps so curves and slants come out smooth. Unlike plain EPX it
// never shaves a filled pixel, so square corners stay square (otherwise a D
// turns into an O).
Bitmap scale2x(const Bitmap& s) {
    Bitmap d;
    d.w = s.w * 2;
    d.h = s.h * 2;
    d.px.assign(d.w * d.h, 0);
    for (int y = 0; y < s.h; ++y) {
        for (int x = 0; x < s.w; ++x) {
            const uint8_t p = s.at(x, y), a = s.at(x, y - 1), b = s.at(x + 1, y), c = s.at(x - 1, y),
                          dd = s.at(x, y + 1);
            uint8_t e0 = p, e1 = p, e2 = p, e3 = p;
            if (!p) {
                if (c == a && c != dd && a != b) e0 = a;
                if (a == b && a != c && b != dd) e1 = b;
                if (dd == c && dd != b && c != a) e2 = c;
                if (b == dd && b != a && dd != c) e3 = dd;
            }
            d.px[(2 * y) * d.w + 2 * x] = e0;
            d.px[(2 * y) * d.w + 2 * x + 1] = e1;
            d.px[(2 * y + 1) * d.w + 2 * x] = e2;
            d.px[(2 * y + 1) * d.w + 2 * x + 1] = e3;
        }
    }
    return d;
}

void build(FaceData& face, const std::vector<std::pair<uint32_t, Bitmap>>& glyphs) {
    const int maxRow = 1024;
    int x = 0, y = 0, rowH = 0, totalW = 0;
    std::vector<Rectangle> placed;
    for (const auto& [cp, bmp] : glyphs) {
        if (x + bmp.w + 1 > maxRow) {
            x = 0;
            y += rowH + 1;
            rowH = 0;
        }
        placed.push_back(Rectangle{static_cast<float>(x), static_cast<float>(y), static_cast<float>(bmp.w),
                                   static_cast<float>(bmp.h)});
        x += bmp.w + 1;
        rowH = std::max(rowH, bmp.h);
        totalW = std::max(totalW, x);
    }
    const int atlasW = std::max(1, totalW), atlasH = y + rowH;
    Image img = GenImageColor(atlasW, atlasH, Color{0, 0, 0, 0});
    for (size_t i = 0; i < glyphs.size(); ++i) {
        const Bitmap& b = glyphs[i].second;
        const Rectangle& r = placed[i];
        for (int gy = 0; gy < b.h; ++gy)
            for (int gx = 0; gx < b.w; ++gx)
                if (b.px[gy * b.w + gx])
                    ImageDrawPixel(&img, static_cast<int>(r.x) + gx, static_cast<int>(r.y) + gy, WHITE);
        face.glyphs[glyphs[i].first] = Glyph{r, b.w};
    }
    face.atlas = LoadTextureFromImage(img);
    SetTextureFilter(face.atlas, TEXTURE_FILTER_POINT);
    UnloadImage(img);
}

uint32_t nextCodepoint(const std::string& s, size_t& i) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
        ++i;
        return c;
    }
    int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
    uint32_t cp = c & (0x3F >> extra);
    ++i;
    for (int k = 0; k < extra && i < s.size(); ++k, ++i) cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
    return cp;
}

const Glyph* find(const FaceData& f, uint32_t cp) {
    auto it = f.glyphs.find(cp);
    if (it == f.glyphs.end()) it = f.glyphs.find('?');
    if (it == f.glyphs.end()) it = f.glyphs.find(' ');
    return it == f.glyphs.end() ? nullptr : &it->second;
}

} // namespace

void load() {
    std::vector<std::pair<uint32_t, Bitmap>> body, big, huge, tiny;
    for (const GlyphSrc& g : kBody) body.emplace_back(g.cp, parse(g.rows, 9));
    for (const auto& [cp, b] : body) big.emplace_back(cp, scale2x(b));
    for (const auto& [cp, b] : big) huge.emplace_back(cp, scale2x(b));
    for (const GlyphSrc& g : kTiny) tiny.emplace_back(g.cp, parse(g.rows, 5));

    build(g_faces[Body], body);
    g_faces[Body].spacing = 1;
    g_faces[Body].line = 11;
    g_faces[Body].cap = 7;
    build(g_faces[Big], big);
    g_faces[Big].spacing = 2;
    g_faces[Big].line = 22;
    g_faces[Big].cap = 14;
    build(g_faces[Huge], huge);
    g_faces[Huge].spacing = 4;
    g_faces[Huge].line = 44;
    g_faces[Huge].cap = 28;
    build(g_faces[Tiny], tiny);
    g_faces[Tiny].spacing = 1;
    g_faces[Tiny].line = 6;
    g_faces[Tiny].cap = 5;
}

void unload() {
    for (FaceData& f : g_faces) {
        if (f.atlas.id) UnloadTexture(f.atlas);
        f = FaceData{};
    }
}

int width(const std::string& text, Face f) {
    const FaceData& face = g_faces[f];
    int w = 0, best = 0;
    bool any = false;
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = nextCodepoint(text, i);
        if (cp == '\n') {
            best = std::max(best, any ? w - face.spacing : 0);
            w = 0;
            any = false;
            continue;
        }
        if (const Glyph* g = find(face, cp)) {
            w += g->w + face.spacing;
            any = true;
        }
    }
    return std::max(best, any ? w - face.spacing : 0);
}

int lineHeight(Face f) { return g_faces[f].line; }
int capHeight(Face f) { return g_faces[f].cap; }

void draw(const std::string& text, int x, int y, Color c, Face f) {
    const FaceData& face = g_faces[f];
    int cx = x;
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = nextCodepoint(text, i);
        if (cp == '\n') {
            cx = x;
            y += face.line;
            continue;
        }
        const Glyph* g = find(face, cp);
        if (!g) continue;
        if (cp != ' ') DrawTextureRec(face.atlas, g->src, Vector2{static_cast<float>(cx), static_cast<float>(y)}, c);
        cx += g->w + face.spacing;
    }
}

void drawShadow(const std::string& text, int x, int y, Color c, Color shadow, Face f) {
    const int o = (f == Huge) ? 2 : 1;
    draw(text, x + o, y + o, shadow, f);
    draw(text, x, y, c, f);
}

void drawOutline(const std::string& text, int x, int y, Color c, Color outline, Face f) {
    // A soft letterpress drop rather than a full outline: a chunky shadow down
    // and to the right, and a faint edge on the other sides so light text
    // still reads on light paper.
    const int o = (f == Huge) ? 2 : 1;
    const Color edge{outline.r, outline.g, outline.b, static_cast<unsigned char>(outline.a * 0.35f)};
    draw(text, x - 1, y, edge, f);
    draw(text, x, y - 1, edge, f);
    draw(text, x + o, y, outline, f);
    draw(text, x, y + o, outline, f);
    draw(text, x + o, y + o, outline, f);
    draw(text, x + o, y + o + 1, Color{outline.r, outline.g, outline.b, static_cast<unsigned char>(outline.a * 0.4f)}, f);
    draw(text, x, y, c, f);
}

void drawCentered(const std::string& text, int cx, int y, Color c, Face f) { draw(text, cx - width(text, f) / 2, y, c, f); }

void drawRight(const std::string& text, int right, int y, Color c, Face f) { draw(text, right - width(text, f), y, c, f); }

void glyph(const char* utf8, int x, int y, Color c, Face f) { draw(utf8, x, y, c, f); }

int glyphWidth(const char* utf8, Face f) { return width(utf8, f); }

std::vector<std::string> wrap(const std::string& text, int maxWidth, Face f) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t nl = text.find('\n', start);
        const std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        std::string line;
        size_t i = 0;
        while (i < para.size()) {
            size_t sp = para.find(' ', i);
            const std::string word = para.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
            const std::string trial = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(trial, f) > maxWidth) {
                lines.push_back(line);
                line = word;
            } else {
                line = trial;
            }
            if (sp == std::string::npos) break;
            i = sp + 1;
        }
        lines.push_back(line);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

} // namespace font
