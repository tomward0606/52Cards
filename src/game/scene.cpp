#include "scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../core/rules.hpp"
#include "art.hpp"
#include "artkit.hpp"
#include "canvas.hpp"
#include "font.hpp"
#include "palette.hpp"

namespace scene {

namespace {

#include "cat_frames.inc"

constexpr float kPi = 3.14159265f;
// The view: a row of cards is this many pixels below the horizon at the near
// row, the eye this many table units in front of it, and each row back is
// shown this much smaller than the one in front.
constexpr float kK = 735.0f;
constexpr float kD = 800.0f;
constexpr float kQ = 0.951f;
constexpr float kPitch = 30.0f;   // column spacing, table units
constexpr float kZBack = kBackZ;
constexpr int kFrontH = 72;       // the strip in front of the cards
constexpr int kCardW0 = 26, kCardH0 = 30;  // a card on the near row, pixels

// Things on the table, in table units.
constexpr float kCandleX = -196, kCandleZ = 172;
constexpr float kMugX = -158, kMugZ = 164;
constexpr float kCatX = 150, kCatZ = 182;

constexpr int kBacks = 9;
constexpr int kSprites = 52 + kBacks;  // faces, then one back per style
constexpr int kCellW = 30, kCellH = 34, kAtlasCols = 34;

struct Geo {
    int w = 0, h = 0;
    float cx = 0, yh = 0;
    float rowS[kRows]{}, rowZ[kRows]{}, rowY[kRows]{};
    int tableY = 0, sillY = 0, glassBottom = 0, frontY = 0;
    int mull[2]{};
    float deckX = 0, deckZ = 0;
};
Geo G;

int g_sw[kSizes]{}, g_sh[kSizes]{};
Texture2D g_atlas{};
Texture2D g_cat{};
Texture2D g_table{}, g_sky{}, g_fog{};
int g_fogW = 0, g_fogH = 0;

const char* const kSuitGlyph[4] = {"\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3", "\xE2\x99\xA0"};

uint32_t mixBits(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
uint32_t hash2(int a, int b) {
    return mixBits(static_cast<uint32_t>(a) * 0x9E3779B1u ^ mixBits(static_cast<uint32_t>(b) + 0x632BE5ABu));
}
float unit(uint32_t h) { return static_cast<float>(h & 0xFFFFFFu) / 16777215.0f; }
float bayer(int x, int y) {
    static const int m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return (static_cast<float>(m[y & 3][x & 3]) + 0.5f) / 16.0f;
}
float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
// Quantises a light level to a shade, dithering only near the boundaries so
// most of a surface is flat colour, as in hand-made pixel art.
int shade(float l, int x, int y, int levels) {
    const float fl = std::floor(l), f = l - fl;
    const float up = f < 0.3f ? 0.0f : (f > 0.7f ? 1.0f : (f - 0.3f) / 0.4f);
    return std::clamp(static_cast<int>(fl) + (bayer(x, y) < up ? 1 : 0), 0, levels - 1);
}
// A soft glow: stepped rings of light added to what is below.
void glow(int x, int y, float r, Color c, float strength) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 4; i >= 1; --i) DrawCircle(x, y, r * static_cast<float>(i) / 4.0f, pal::alpha(c, strength / 4.0f));
    EndBlendMode();
}
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
int iround(float v) { return static_cast<int>(std::lround(v)); }
void px(int x, int y, Color c) { DrawRectangle(x, y, 1, 1, c); }

Color blend(Color under, Color over, float a) {
    a = clampf(a, 0, 1);
    return Color{static_cast<unsigned char>(under.r + (over.r - under.r) * a),
                 static_cast<unsigned char>(under.g + (over.g - under.g) * a),
                 static_cast<unsigned char>(under.b + (over.b - under.b) * a), under.a};
}

void unproject(float x, float y, float& X, float& Z) {
    const float s = (y - G.yh) / kK;
    X = (x - G.cx) / s;
    Z = kD / s - kD;
}

Rectangle spriteSrc(int size, int id) {
    const int i = size * kSprites + id;
    return Rectangle{static_cast<float>((i % kAtlasCols) * kCellW + 1), static_cast<float>((i / kAtlasCols) * kCellH + 1),
                     static_cast<float>(g_sw[size]), static_cast<float>(g_sh[size])};
}

int sizeForWidth(float w) {
    int best = 0;
    for (int i = 1; i < kSizes; ++i)
        if (std::fabs(static_cast<float>(g_sw[i]) - w) < std::fabs(static_cast<float>(g_sw[best]) - w)) best = i;
    return best;
}

int deckThickness(int count) { return count <= 0 ? 0 : std::clamp((count + 7) / 8, 1, 7); }

// ------------------------------------------------------------ card sprites

// The built-in pieces of a card face. A replacement for any of them comes
// from the art folder (artkit.hpp); the rest stay as drawn here.
void drawBlankBuiltin(int x, int y, int w, int h) {
    art::rect(x + 1, y, w - 2, 1, pal::ink);
    art::rect(x + 1, y + h - 1, w - 2, 1, pal::ink);
    art::rect(x, y + 1, 1, h - 2, pal::ink);
    art::rect(x + w - 1, y + 1, 1, h - 2, pal::ink);
    art::rect(x + 1, y + 1, w - 2, h - 2, pal::cardFace);
    art::rect(x + 1, y + h - 2, w - 2, 1, pal::cardShade);
    // Rounded corners.
    px(x + 1, y + 1, pal::ink);
    px(x + w - 2, y + 1, pal::ink);
    px(x + 1, y + h - 2, pal::ink);
    px(x + w - 2, y + h - 2, pal::ink);
}

// Jack, Queen and King wear a little gold crown; x, y is the top left of a
// 7 x 6 court mark.
void drawCrownBuiltin(int x, int y) {
    const int cx = x + 1, cy = y + 1;
    for (int i = 0; i < 5; i += 2) px(cx + i, cy, pal::goldDark);
    art::rect(cx, cy + 1, 5, 2, pal::gold);
    px(cx + 2, cy + 1, pal::goldLight);
}

}  // namespace

FaceLayout faceLayout(int w, int h) {
    return FaceLayout{ui::Rect{3, 3, 11, 9}, ui::Rect{(w - 16) / 2, h - 18, 16, 16}, ui::Rect{w - 10, 2, 7, 6}};
}

namespace {

void drawFaceSprite(int card, int size, int x, int y, int w, int h) {
    const int s = fc::suitOf(card), r = fc::rankOf(card);
    const Color sc = pal::suit(s);
    const FaceLayout f = faceLayout(w, h);
    if (artkit::has(artkit::CardBlanks))
        artkit::drawPart(artkit::CardBlanks,
                         Rectangle{static_cast<float>(size * 30), 0, static_cast<float>(w), static_cast<float>(h)}, x, y);
    else
        drawBlankBuiltin(x, y, w, h);
    if (artkit::has(artkit::CardRanks)) artkit::drawCell(artkit::CardRanks, r, x + f.rank.x, y + f.rank.y, sc);
    else font::draw(fc::rankLabel(r), x + f.rank.x, y + f.rank.y, sc);
    if (artkit::has(artkit::CardPips)) artkit::drawCell(artkit::CardPips, s, x + f.pip.x, y + f.pip.y);
    else font::draw(kSuitGlyph[s], x + f.pip.x + 1, y + f.pip.y + 2, sc, font::Big);
    if (r >= 9 && r <= 11) {
        if (artkit::has(artkit::CardCourt)) artkit::drawCell(artkit::CardCourt, r - 9, x + f.court.x, y + f.court.y);
        else drawCrownBuiltin(x + f.court.x, y + f.court.y);
    }
}

// A card back from card-backs.png, drawn at 28 x 32 or smaller: the 4-pixel
// border is kept whole and the middle is cropped around its centre.
void drawBackArt(int style, int x, int y, int w, int h) {
    const Rectangle c = artkit::cell(artkit::CardBacks, style);
    const int cx = static_cast<int>(c.x), cy = static_cast<int>(c.y);
    const int cw = static_cast<int>(c.width), ch = static_cast<int>(c.height), b = 4;
    const int ox = (cw - w) / 2, oy = (ch - h) / 2;  // how much of the middle is cropped off each side
    const int mw = w - 2 * b, mh = h - 2 * b;
    auto part = [&](int sx, int sy, int pw, int ph, int dx, int dy) {
        artkit::drawPart(artkit::CardBacks,
                         Rectangle{static_cast<float>(cx + sx), static_cast<float>(cy + sy), static_cast<float>(pw),
                                   static_cast<float>(ph)},
                         x + dx, y + dy);
    };
    part(0, 0, b, b, 0, 0);
    part(cw - b, 0, b, b, w - b, 0);
    part(0, ch - b, b, b, 0, h - b);
    part(cw - b, ch - b, b, b, w - b, h - b);
    part(b + ox, 0, mw, b, b, 0);
    part(b + ox, ch - b, mw, b, b, h - b);
    part(0, b + oy, b, mh, 0, b);
    part(cw - b, b + oy, b, mh, w - b, b);
    part(b + ox, b + oy, mw, mh, b, b);
}

void buildAtlas() {
    if (g_atlas.id) UnloadTexture(g_atlas);
    const int atlasW = kAtlasCols * kCellW;
    const int atlasH = ((kSizes * kSprites + kAtlasCols - 1) / kAtlasCols) * kCellH;
    Image img = artkit::render(atlasW, atlasH, [] {
        for (int size = 0; size < kSizes; ++size)
            for (int id = 0; id < kSprites; ++id) {
                const Rectangle r = spriteSrc(size, id);
                const int x = static_cast<int>(r.x), y = static_cast<int>(r.y), w = g_sw[size], h = g_sh[size];
                if (id < fc::kCards) drawFaceSprite(id, size, x, y, w, h);
                else if (artkit::has(artkit::CardBacks)) drawBackArt(id - fc::kCards, x, y, w, h);
                else art::drawBack(id - fc::kCards, x, y, w, h);
            }
    });
    g_atlas = LoadTextureFromImage(img);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_POINT);
    UnloadImage(img);
}

Image catImageBuiltin() {
    Image img = GenImageColor(kCatSpriteW * kCatFrameCount, kCatSpriteH, BLANK);
    for (int f = 0; f < kCatFrameCount; ++f)
        for (int y = 0; y < kCatSpriteH; ++y)
            for (int x = 0; x < kCatSpriteW; ++x) {
                Color c;
                switch (kCatFrames[f][y][x]) {
                case 'k': c = pal::rgb(0x3B2420); break;
                case 'o': c = pal::rgb(0xE9975C); break;
                case 'l': c = pal::rgb(0xF6B27A); break;
                case 'd': c = pal::rgb(0xC46B35); break;
                case 's': c = pal::rgb(0xB8612F); break;
                case 'w': c = pal::rgb(0xFFF2E2); break;
                case 'p': c = pal::rgb(0xF2A0AE); break;
                default: continue;
                }
                ImageDrawPixel(&img, f * kCatSpriteW + x, y, c);
            }
    return img;
}

void buildCat() {
    if (g_cat.id) UnloadTexture(g_cat);
    if (artkit::has(artkit::Cat)) {
        g_cat = LoadTextureFromImage(artkit::image(artkit::Cat));
    } else {
        Image img = catImageBuiltin();
        g_cat = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    SetTextureFilter(g_cat, TEXTURE_FILTER_POINT);
}

// ------------------------------------------------------------ baked layers

// Wood in six shades of lamplight, and the felt mat in six more.
const Color kWood[6] = {pal::rgb(0x24161A), pal::rgb(0x34211F), pal::rgb(0x472D25), pal::rgb(0x5C3B2D),
                        pal::rgb(0x714A36), pal::rgb(0x875B40)};
const Color kFelt[6] = {pal::rgb(0x1A1521), pal::rgb(0x221B2B), pal::rgb(0x2B2336), pal::rgb(0x352B41),
                        pal::rgb(0x40344D), pal::rgb(0x4B3D58)};

float candleLight(float X, float Z) {
    const float dx = X - kCandleX, dz = (Z - kCandleZ) * 1.15f;
    const float d2 = dx * dx + dz * dz;
    return std::exp(-d2 / (2 * 230.0f * 230.0f));
}

// The table top as the current layout shows it, tableY down to the bottom.
Image makeTable() {
    const int top = G.tableY, w = G.w, h = std::max(1, G.h - top);
    Image img = GenImageColor(w, h, BLANK);
    Color* pix = static_cast<Color*>(img.data);
    // The mat: under the grid, with room on the left for the row labels.
    const Rectangle m = matArea();
    const float mx0 = m.x, mx1 = m.x + m.width, mz0 = m.y, mz1 = m.y + m.height;
    const float mr = 12;
    for (int y = 0; y < h; ++y) {
        const float sy = static_cast<float>(top + y) + 0.5f;
        const float s = (sy - G.yh) / kK;
        const float z = kD / s - kD;
        const float pxPerZ = kK * kD / ((kD + z) * (kD + z));
        for (int x = 0; x < w; ++x) {
            const float X = (static_cast<float>(x) + 0.5f - G.cx) / s;
            // Light: the candle's pool, darker towards the edges and the front,
            // and in the shadow of the sill.
            float light = 1.25f + 3.6f * candleLight(X, z);
            light -= 0.9f * std::min(1.0f, (X / 380.0f) * (X / 380.0f));
            if (z < -30) light -= (-30 - z) * 0.010f;
            if (z > kZBack - 22) light -= (z - (kZBack - 22)) * 0.07f;

            // The mat.
            const float dx = std::max({mx0 + mr - X, 0.0f, X - (mx1 - mr)});
            const float dz = std::max({mz0 + mr - z, 0.0f, z - (mz1 - mr)});
            const bool inMat = dx * dx + dz * dz <= mr * mr;
            Color c;
            if (inMat) {
                float l = light - 0.2f;
                if (mixBits(static_cast<uint32_t>(x * 7919 + y * 104729)) % 29 == 0) l += 0.6f;  // felt fibres
                // Stitching just inside the edge.
                const float ex = std::min(X - mx0, mx1 - X) * s;   // pixels from the side edges
                const float ez = std::min(z - mz0, mz1 - z) * pxPerZ;  // pixels from the front and back edges
                const bool alongSide = ex >= 2.5f && ex < 3.5f && ez >= 2.5f;
                const bool alongEnd = ez >= 2.5f && ez < 3.5f && ex >= 2.5f;
                bool stitch = false;
                if (alongSide) stitch = std::fmod(z + 1000.0f, 9.0f) < 5.0f;
                if (alongEnd) stitch = std::fmod(X + 1000.0f, 9.0f) < 5.0f;
                const int lv = shade(l, x, y, 6);
                c = stitch ? pal::mix(kFelt[lv], pal::rgb(0xB9A4C4), 0.55f) : kFelt[lv];
            } else {
                // Planks run towards the window; each has its own shade, grain
                // and an end joint somewhere along it.
                const float pw = 38.0f;
                const float fi = std::floor(X / pw);
                const int plank = static_cast<int>(fi);
                const float u = X - fi * pw;
                const uint32_t hp = mixBits(static_cast<uint32_t>(plank + 5000) * 2654435761u);
                float l = light + (static_cast<int>(hp % 3) - 1) * 0.35f;
                const float g = std::sin(X * 0.55f + 2.2f * std::sin(z * 0.011f + plank * 1.3f) + plank * 2.1f);
                if (g > 0.92f) l -= 0.9f;
                else if (g < -0.97f) l += 0.5f;
                const float seamPx = std::min(u, pw - u) * s;
                const float jl = 230.0f + static_cast<float>((hp >> 8) % 140);
                const float jz = std::fmod(z + unit(hp >> 4) * jl + 4000.0f, jl);
                const float jointPx = std::min(jz, jl - jz) * pxPerZ;
                // The mat's own shadow on the wood in front of it.
                const bool matShadow = z < mz0 && z > mz0 - 7 && X > mx0 && X < mx1;
                if (matShadow) l -= 1.0f;
                int lv = shade(l, x, y, 6);
                if (seamPx < 0.5f || jointPx < 0.5f) lv = std::max(0, lv - 2);
                c = kWood[lv];
                // The front edge of the mat: its thickness.
                if (z < mz0 && (mz0 - z) * pxPerZ < 2.0f && X > mx0 + 2 && X < mx1 - 2) c = kFelt[1];
            }
            pix[static_cast<size_t>(y) * w + x] = c;
        }
    }
    return img;
}

void bakeTable() {
    if (g_table.id) UnloadTexture(g_table);
    g_table = Texture2D{};
    if (artkit::has(artkit::Table)) return;  // table.png is drawn instead
    Image img = makeTable();
    g_table = LoadTextureFromImage(img);
    SetTextureFilter(g_table, TEXTURE_FILTER_POINT);
    UnloadImage(img);
}

// The night outside, as wide as the scene and as tall as the glass.
Image makeSky() {
    const int w = G.w, h = std::max(1, G.glassBottom);
    Image img = GenImageColor(w, h, BLANK);
    Color* pix = static_cast<Color*>(img.data);
    const Color ramp[6] = {pal::rgb(0x0E1124), pal::rgb(0x13172E), pal::rgb(0x191E3A), pal::rgb(0x202646),
                           pal::rgb(0x282F53), pal::rgb(0x323862)};
    // Two rows of buildings: far ones faint, near ones darker with lit windows.
    // A column with no building stays sky all the way down.
    std::vector<int> farTop(static_cast<size_t>(w), h), nearTop(static_cast<size_t>(w), h);
    for (int layer = 0; layer < 2; ++layer) {
        int x = -static_cast<int>(hash2(layer, 1) % 20), id = 0;
        while (x < w) {
            const uint32_t hb = hash2(layer * 977 + id, 7);
            const int bw = layer == 0 ? 8 + static_cast<int>(hb % 16) : 12 + static_cast<int>(hb % 22);
            const int bh = layer == 0 ? 10 + static_cast<int>((hb >> 8) % 18) : 6 + static_cast<int>((hb >> 8) % 26);
            for (int i = std::max(0, x); i < std::min(w, x + bw); ++i) {
                if (layer == 0) farTop[static_cast<size_t>(i)] = h - bh;
                else nearTop[static_cast<size_t>(i)] = h - bh;
            }
            // An antenna now and then.
            if (layer == 1 && (hb >> 20) % 4 == 0 && x + bw / 2 >= 0 && x + bw / 2 < w)
                nearTop[static_cast<size_t>(x + bw / 2)] = h - bh - 4;
            x += bw + (layer == 0 ? 0 : static_cast<int>((hb >> 16) % 3));
            ++id;
        }
    }
    for (int y = 0; y < h; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        for (int x = 0; x < w; ++x) {
            const int lv = shade(t * 5.2f, x, y, 6);
            Color c = ramp[lv];
            if (y >= nearTop[static_cast<size_t>(x)]) {
                c = pal::rgb(0x111428);
                const uint32_t hw = hash2(x / 2 + 3, y / 3);
                if (x % 3 == 1 && y % 4 == 2 && y > nearTop[static_cast<size_t>(x)] + 2 && y < h - 2 && hw % 5 == 0) {
                    const uint32_t hc = hw >> 8;
                    c = hc % 7 == 0 ? pal::rgb(0x9FD3FF) : (hc % 3 == 0 ? pal::rgb(0xFFE2A8) : pal::rgb(0xFFC56E));
                }
            } else if (y >= farTop[static_cast<size_t>(x)]) {
                c = pal::rgb(0x1C2140);
                if (x % 4 == 2 && y % 5 == 3 && hash2(x, y + 99) % 9 == 0) c = pal::rgb(0x8A7A6A);
            }
            pix[static_cast<size_t>(y) * w + x] = c;
        }
    }
    // Street lights and windows far off, blurred by the rain on the glass.
    const Color bokeh[4] = {pal::rgb(0xFFB45C), pal::rgb(0xFFD9A0), pal::rgb(0x7FD1C9), pal::rgb(0xFF9AB0)};
    for (int i = 0; i < 16; ++i) {
        const uint32_t hb = hash2(i, 55);
        const int cx = static_cast<int>(unit(hb) * w), cy = h - 6 - static_cast<int>(unit(hb >> 5) * 26);
        const int r = 2 + static_cast<int>((hb >> 11) % 4);
        const Color bc = bokeh[(hb >> 17) % 4];
        for (int y = cy - r; y <= cy + r; ++y)
            for (int x = cx - r; x <= cx + r; ++x) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                const int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                if (d2 > r * r) continue;
                const bool rim = d2 > (r - 1) * (r - 1);
                Color& p = pix[static_cast<size_t>(y) * w + x];
                p = blend(p, bc, rim ? 0.55f : 0.34f);
            }
    }
    return img;
}

void bakeSky() {
    if (g_sky.id) UnloadTexture(g_sky);
    g_sky = Texture2D{};
    if (artkit::has(artkit::WindowView)) return;  // window-view.png is drawn instead
    Image img = makeSky();
    g_sky = LoadTextureFromImage(img);
    SetTextureFilter(g_sky, TEXTURE_FILTER_POINT);
    UnloadImage(img);
}

// Where the middle of a 776-wide replacement (the view, the sill, the table)
// lines up with the middle of the scene: the left edge of what shows.
int viewLeft() { return (artkit::kViewW - G.w) / 2; }

void bakeFog(int w, int h) {
    if (g_fog.id && g_fogW == w && g_fogH == h) return;
    if (g_fog.id) UnloadTexture(g_fog);
    g_fogW = w;
    g_fogH = h;
    std::vector<Color> pix(static_cast<size_t>(w) * h, BLANK);
    const Color fog = pal::rgb(0xB4BDD6);
    // A few clear tracks where drops have run down through the mist.
    std::vector<int> track(static_cast<size_t>(w), h);
    for (int i = 0; i < 7; ++i) {
        const uint32_t ht = hash2(i, 404);
        const int x = 6 + static_cast<int>(unit(ht) * (w - 12));
        track[static_cast<size_t>(x)] = h - 4 - static_cast<int>(unit(ht >> 9) * h * 0.45f);
    }
    const float r = 7.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            // Distance inside the rounded rectangle.
            const float fx = static_cast<float>(x) + 0.5f, fy = static_cast<float>(y) + 0.5f;
            const float qx = std::max(r - fx, fx - (static_cast<float>(w) - r));
            const float qy = std::max(r - fy, fy - (static_cast<float>(h) - r));
            float inside;
            if (qx > 0 && qy > 0) inside = r - std::sqrt(qx * qx + qy * qy);
            else inside = std::min({fx, fy, static_cast<float>(w) - fx, static_cast<float>(h) - fy});
            if (inside <= 0) continue;
            // Soft, dithered edge: the mist thins out over its last few pixels.
            const float edge = clampf(inside / 6.0f, 0, 1);
            if (edge < 1 && bayer(x, y) > edge * edge) continue;
            float a = 0.62f - 0.12f * static_cast<float>(y) / static_cast<float>(h);
            if (y >= track[static_cast<size_t>(x)]) a = 0.18f;
            if (mixBits(static_cast<uint32_t>(x * 31 + y * 977)) % 41 == 0) a *= 0.45f;  // tiny clear beads
            pix[static_cast<size_t>(y) * w + x] = pal::alpha(fog, a);
        }
    Image img{pix.data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    g_fog = LoadTextureFromImage(img);
    SetTextureFilter(g_fog, TEXTURE_FILTER_POINT);
}

// ------------------------------------------------------------ window frame

const Color kFrameDark = pal::rgb(0x2A1B18), kFrameMid = pal::rgb(0x4A3024), kFrameLight = pal::rgb(0x6E4934);

// An upright bar of the window, from the top of the glass down to gb.
void drawMullionBuiltin(int m, int gb) {
    art::rect(m, 0, 6, gb, kFrameMid);
    art::rect(m, 0, 1, gb, kFrameLight);
    art::rect(m + 5, 0, 1, gb, kFrameDark);
    art::rect(m + 6, 0, 1, gb, pal::alpha(pal::ink, 0.35f));
}

// The bottom rail of the window at gb, then the sill: its top in candlelight
// and its front in shade, down to where the table starts.
void drawSillBuiltin(int gb, int w) {
    art::rect(0, gb, w, 4, kFrameMid);
    art::rect(0, gb, w, 1, kFrameDark);
    art::rect(0, gb + 3, w, 1, kFrameLight);
    const int sy = gb + 4, ty = gb + artkit::kSillH;
    art::rect(0, sy, w, 7, pal::rgb(0x7A5139));
    art::rect(0, sy, w, 1, pal::rgb(0x936449));
    for (int x = 0; x < w; x += 23) art::rect(x + (x / 23 % 3) * 5, sy + 3, 9, 1, pal::rgb(0x6C4632));
    art::rect(0, sy + 7, w, ty - sy - 7, kFrameMid);
    art::rect(0, sy + 7, w, 1, pal::rgb(0xA0714F));
    art::rect(0, ty - 1, w, 1, kFrameDark);
}

// ------------------------------------------------------------ props

// The candle in its brass dish, standing on the table at bx, by.
void drawCandleBuiltin(int bx, int by) {
    DrawEllipse(bx, by - 1, 9, 3, pal::rgb(0x8A5E22));
    DrawEllipse(bx, by - 2, 8, 2, pal::rgb(0xD9A548));
    art::rect(bx - 2, by - 3, 5, 1, pal::rgb(0xF4CF7A));
    const int ch = 14, cw = 8;
    const int top = by - 3 - ch;
    art::rect(bx - cw / 2, top, cw, ch, pal::rgb(0xF4E7CE));
    art::rect(bx + cw / 2 - 2, top + 1, 2, ch - 1, pal::rgb(0xDCC9A8));
    art::rect(bx - cw / 2, top, 1, ch, pal::rgb(0xFFF8EA));
    art::frame(bx - cw / 2 - 1, top - 1, cw + 2, ch + 1, pal::alpha(pal::ink, 0.8f));
    // A drip of wax down the front.
    art::rect(bx - 2, top, 2, 4, pal::rgb(0xFFF8EA));
    art::rect(bx - 2, top + 4, 1, 2, pal::rgb(0xFFF8EA));
    art::rect(bx - 1, top - 2, 1, 2, pal::ink);  // wick
}

// The flame over the wick of a candle standing at bx, by: fh rows tall,
// swayed sway pixels to the side. Its foot is just above the wick, at by - 20.
void drawFlameBuiltin(int bx, int by, int fh, int sway) {
    const int fx = bx - 1 + sway, fy = by - 19 - fh;
    for (int i = 0; i < fh; ++i) {
        const int wdt = i < 2 ? 1 : (i < fh - 1 ? 3 : 1);
        const Color c = i < 2 ? pal::rgb(0xF5913E) : (i < fh - 2 ? pal::rgb(0xFFD27A) : pal::rgb(0xF5913E));
        art::rect(fx - wdt / 2 + (i < 2 ? -sway / 2 : 0), fy + i, wdt, 1, c);
    }
    px(fx, fy + fh - 3, pal::rgb(0xFFF6DC));
}
// The four cells of candle-flame.png: short, tall, leaning left, leaning right.
constexpr int kFlameH[4] = {6, 7, 6, 6}, kFlameSway[4] = {0, 0, -1, 1};

void drawCandle(double t, bool still) {
    const Vector2 b = project(kCandleX, kCandleZ);
    const int bx = iround(b.x), by = iround(b.y);
    DrawEllipse(bx + 5, by + 1, 11, 3, pal::alpha(pal::ink, 0.35f));  // shadow
    if (artkit::has(artkit::Candle)) artkit::drawCell(artkit::Candle, 0, bx - 10, by - 21);
    else drawCandleBuiltin(bx, by);
    // The flame flickers and sways.
    const float f = still ? 0.5f : 0.5f + 0.5f * static_cast<float>(std::sin(t * 13.0) * std::sin(t * 7.3 + 1.0));
    const int sway = still ? 0 : iround(static_cast<float>(std::sin(t * 5.1) * 0.6 + std::sin(t * 11.3) * 0.45));
    const int fh = 6 + (f > 0.7f ? 1 : 0);
    const int fx = bx - 1 + sway, fy = by - 19 - fh;
    glow(fx, fy + fh / 2, 30.0f + f * 3.0f, pal::rgb(0xFFB45C), 0.16f + f * 0.04f);
    if (artkit::has(artkit::CandleFlame))
        artkit::drawCell(artkit::CandleFlame, sway < 0 ? 2 : (sway > 0 ? 3 : (fh > 6 ? 1 : 0)), bx - 4, by - 29);
    else
        drawFlameBuiltin(bx, by, fh, sway);
}

// The mug standing on the table at bx, by (without its steam).
void drawMugBuiltin(int bx, int by) {
    const int w = 11, h = 11, x = bx - w / 2, y = by - h;
    const Color mug = pal::rgb(0xE7889B), mugDark = pal::rgb(0xC0657A), mugLight = pal::rgb(0xF7B3C0);
    art::rect(x, y + 1, w, h - 1, mug);
    art::rect(x + w - 3, y + 2, 2, h - 3, mugDark);
    art::rect(x + 1, y + 2, 1, h - 4, mugLight);
    art::frame(x - 1, y, w + 2, h + 1, pal::ink);
    // The tea, seen from above, and the rim.
    art::rect(x, y + 1, w, 2, pal::rgb(0xFBE6EA));
    art::rect(x + 1, y + 1, w - 2, 1, pal::rgb(0x6E3B26));
    // Handle.
    art::rect(x + w + 1, y + 3, 2, 1, pal::ink);
    art::rect(x + w + 3, y + 4, 1, 4, pal::ink);
    art::rect(x + w + 1, y + 8, 2, 1, pal::ink);
    art::rect(x + w + 1, y + 4, 2, 4, mugDark);
    // A little white heart on the side.
    px(x + 4, y + 5, pal::white);
    px(x + 6, y + 5, pal::white);
    art::rect(x + 4, y + 6, 3, 1, pal::white);
    px(x + 5, y + 7, pal::white);
}
int g_mugTop = 4;  // the top row of mug.png's picture, where the steam starts

void drawMug(double t, bool still) {
    const Vector2 b = project(kMugX, kMugZ);
    const int bx = iround(b.x), by = iround(b.y);
    DrawEllipse(bx + 4, by, 9, 3, pal::alpha(pal::ink, 0.35f));
    int steamY = by - 13;
    if (artkit::has(artkit::Mug)) {
        artkit::drawCell(artkit::Mug, 0, bx - 7, by - 15);
        steamY = by - 15 + g_mugTop - 2;
    } else {
        drawMugBuiltin(bx, by);
    }
    // Steam.
    for (int i = 0; i < 2; ++i) {
        const double k = still ? 0.3 + 0.4 * i : std::fmod(t * 0.42 + i * 0.5, 1.0);
        for (int j = 0; j < 3; ++j) {
            const double kk = k + j * 0.06;
            const int sx = bx - 2 + i * 4 + iround(static_cast<float>(std::sin(kk * 7.0 + i * 2.0) * 1.5));
            const int sy = steamY - iround(static_cast<float>(kk * 13.0));
            px(sx, sy, pal::alpha(pal::rgb(0xE8E2F0), static_cast<float>(0.45 * (1.0 - kk))));
        }
    }
}

Vector2 catBase() { return project(kCatX, kCatZ); }

// Frames in cat_frames.inc (tools/make_cat.py draws them).
enum CatFrame { kInhale, kExhale, kEar, kTailCurl, kPeek, kLook, kBlink, kPleased, kSit, kSitSwish };
constexpr int kCatLoafH = 26;  // the sleeping loaf fills the bottom rows of a frame
constexpr float kStirTime = 1.2f, kPeekTime = 3.6f, kCheerTime = 4.4f;
const char* const kHeart = "\xE2\x99\xA5";

float reactionTime(CatMood m) {
    switch (m) {
    case CatMood::Stir: return kStirTime;
    case CatMood::Peek: return kPeekTime;
    case CatMood::Cheer: return kCheerTime;
    default: return 0;
    }
}

int catFrame(double t, bool still, const Cat& c) {
    if (still) return kExhale;
    const float k = c.t;
    switch (c.mood) {
    case CatMood::Stir:  // an ear, then the other, then the tail: still asleep
        if (k < 0.25f) return kEar;
        if (k < 0.45f) return kExhale;
        if (k < 0.65f) return kEar;
        return kTailCurl;
    case CatMood::Peek:  // head up to look at the cards, a glance at you, a slow blink, back down
        if (k < 0.20f) return kEar;
        if (k < 0.35f) return kBlink;
        if (k > 3.30f) return kExhale;
        if (k > 2.90f) return kBlink;
        if (c.petted > 0) return kPleased;
        if (k < 1.60f) return kPeek;
        if (k < 1.72f) return kBlink;
        if (k < 2.50f) return kLook;
        return kPeek;
    case CatMood::Cheer:  // up on its paws, tail swishing, then a pleased settle
        if (k < 0.15f) return kEar;
        if (k < 0.45f) return kPeek;
        if (k < 3.45f) return std::fmod(k - 0.45f, 0.6f) < 0.3f ? kSit : kSitSwish;
        if (k < 3.85f) return kPleased;
        if (k < 4.15f) return kBlink;
        return kExhale;
    default:
        break;
    }
    // Asleep: breathing, an ear twitching now and then, the tail tip curling.
    int f = std::fmod(t, 3.8) < 1.7 ? kInhale : kExhale;
    if (std::fmod(t, 13.0) < 0.22) f = kEar;
    if (std::fmod(t + 5.0, 9.0) < 0.5 || c.petted > 0) f = kTailCurl;
    return f;
}

void drawCat(double t, bool still, const Cat& cat) {
    const Vector2 b = catBase();
    const int bx = iround(b.x), by = iround(b.y);
    DrawEllipse(bx + 3, by - 1, 24, 4, pal::alpha(pal::ink, 0.35f));
    const int f = catFrame(t, still, cat);
    const int x = bx - kCatSpriteW / 2, y = by - kCatSpriteH + 1;
    const int top = by - kCatLoafH + 1;  // where the sleeping loaf's frame starts
    DrawTextureRec(g_cat,
                   Rectangle{static_cast<float>(f * kCatSpriteW), 0, static_cast<float>(kCatSpriteW),
                             static_cast<float>(kCatSpriteH)},
                   Vector2{static_cast<float>(x), static_cast<float>(y)}, WHITE);
    // Zzz, drifting up from the head, and back a moment after it wakes.
    const float zz = cat.mood == CatMood::Asleep ? clampf((cat.asleepFor - 0.8f) / 1.5f, 0, 1) : 0.0f;
    if (!still && zz > 0) {
        for (int i = 0; i < 3; ++i) {
            const float k = static_cast<float>(std::fmod(t * 0.28 + i / 3.0, 1.0));
            const float a = std::sin(k * kPi) * zz;
            const int zx = x + 4 + iround(k * 12.0f + std::sin(k * 9.0f) * 1.5f);
            const int zy = top + 6 - iround(k * 20.0f);
            font::draw(i == 1 ? "Z" : "z", zx, zy, pal::alpha(pal::rgb(0xDCE4FF), a * 0.85f));
        }
    }
    // A little "!" as it notices.
    if (cat.mood == CatMood::Peek && cat.t > 0.2f && cat.t < 1.2f) {
        const float k = (cat.t - 0.2f) / 1.0f;
        const int rise = iround(std::min(k * 6.0f, 1.0f) * 3.0f);
        font::draw("!", x + 11, top - 8 - rise, pal::alpha(pal::rgb(0xFFF0B8), 1.0f - clampf((k - 0.6f) / 0.4f, 0, 1)));
    }
    // Hearts rising while it sits up.
    if (cat.mood == CatMood::Cheer) {
        const float fade = clampf((3.7f - cat.t) / 0.4f, 0, 1);
        for (int i = 0; i < 3; ++i) {
            const float k0 = (cat.t - 0.6f) * 0.8f - static_cast<float>(i) / 3.0f;
            if (k0 < 0 || cat.t > 3.7f) continue;
            const float k = std::fmod(k0, 1.0f);
            const int hx = x + 27 + i * 5 + iround(std::sin(k * 6.0f + static_cast<float>(i) * 2.0f) * 2.0f);
            const int hy = top - 12 - iround(k * 14.0f);
            font::draw(kHeart, hx, hy,
                       pal::alpha(pal::rgb(i == 1 ? 0xFFC4CF : 0xFF8FA3), std::sin(k * kPi) * fade));
        }
    }
    // Hearts after a stroke.
    if (cat.petted > 0) {
        const bool up = cat.mood == CatMood::Peek || cat.mood == CatMood::Cheer;
        for (int i = 0; i < 3; ++i) {
            const float k = clampf((2.0f - cat.petted) * 0.7f - static_cast<float>(i) * 0.25f, 0, 1);
            if (k <= 0 || k >= 1) continue;
            font::draw(kHeart, x + 14 + i * 8 + iround(std::sin(k * 6.0f + static_cast<float>(i)) * 2.0f),
                       top + (up ? -2 : 4) - iround(k * 18.0f), pal::alpha(pal::rgb(0xFF8FA3), 1.0f - k));
        }
    }
}

}  // namespace

// ------------------------------------------------------------ public

namespace {
bool g_laidOut = false;  // the table and sky are baked for G's size

void forceLayout(int width, int height) {
    g_laidOut = false;
    layout(width, height);
}
}  // namespace

void load() {
    for (int r = 0; r < kRows; ++r) {
        const float s = std::pow(kQ, static_cast<float>(kRows - 1 - r));
        g_sw[r] = iround(kCardW0 * s);
        g_sh[r] = iround(kCardH0 * s);
    }
    g_sw[4] = 28;
    g_sh[4] = 32;
    reloadArt();
}

void reloadArt() {
    buildAtlas();
    buildCat();
    // The steam rises from the top of the mug's picture.
    g_mugTop = 4;
    if (artkit::has(artkit::Mug)) {
        const artkit::Spec& sp = artkit::spec(artkit::Mug);
        for (int y = sp.h - 1; y >= 0; --y)
            for (int x = 0; x < sp.w; ++x)
                if (artkit::pixel(artkit::Mug, x, y).a > 0) g_mugTop = y;
    }
    g_laidOut = false;  // re-bake the table and sky, or drop them for replacements
}

void unload() {
    for (Texture2D* t : {&g_atlas, &g_cat, &g_table, &g_sky, &g_fog}) {
        if (t->id) UnloadTexture(*t);
        *t = Texture2D{};
    }
    G = Geo{};
    g_laidOut = false;
}

void layout(int width, int height) {
    if (width == G.w && height == G.h && g_laidOut) return;
    g_laidOut = true;
    G.w = width;
    G.h = height;
    G.cx = static_cast<float>(width) / 2.0f;
    const float yn = static_cast<float>(height) - 98.0f;
    G.yh = yn - kK;
    for (int r = 0; r < kRows; ++r) {
        const float s = std::pow(kQ, static_cast<float>(kRows - 1 - r));
        G.rowS[r] = s;
        G.rowZ[r] = kD / s - kD;
        G.rowY[r] = G.yh + kK * s;
    }
    G.tableY = iround(G.yh + kK * scaleAt(kZBack));
    G.sillY = G.tableY - 11;
    G.glassBottom = G.sillY - 4;
    G.frontY = height - kFrontH;
    G.mull[0] = iround(static_cast<float>(width) * 0.19f) - 3;
    G.mull[1] = iround(static_cast<float>(width) * 0.81f) - 3;
    const ui::Rect d = deckRect();
    unproject(static_cast<float>(d.x) + d.w / 2.0f, static_cast<float>(d.y) + d.h / 2.0f, G.deckX, G.deckZ);
    bakeTable();
    bakeSky();
}

int width() { return G.w; }
int height() { return G.h; }
int tableY() { return G.tableY; }
int sillY() { return G.sillY; }
int glassBottom() { return G.glassBottom; }
int frontY() { return G.frontY; }
ui::Rect centrePane() { return ui::Rect{G.mull[0] + 6, 0, G.mull[1] - G.mull[0] - 6, G.glassBottom}; }

ui::Rect mistRect() {
    // Under the fairy lights, a little above the middle when the window is tall.
    const ui::Rect pane = centrePane();
    const int room = G.glassBottom - 3 - 14;
    const int h = std::min(76, room);
    return ui::Rect{pane.x + 6, 14 + std::max(0, room - h) / 3, pane.w - 12, h};
}

float scaleAt(float z) { return kD / (kD + z); }

Vector2 project(float x, float z, float height) {
    const float s = scaleAt(z);
    return Vector2{G.cx + x * s, G.yh + kK * s - height * s};
}

int rowOf(int pos) { return std::clamp(pos / kCols, 0, kRows - 1); }

Vector2 slotWorld(int pos) {
    const int r = rowOf(pos), c = pos % kCols;
    return Vector2{(static_cast<float>(c) - 6.0f) * kPitch, G.rowZ[r]};
}

ui::Rect slotRect(int pos) {
    const int r = rowOf(pos), c = pos % kCols;
    const float x = G.cx + (static_cast<float>(c) - 6.0f) * kPitch * G.rowS[r];
    const int w = g_sw[r], h = g_sh[r];
    return ui::Rect{iround(x - w / 2.0f), iround(G.rowY[r] - h / 2.0f), w, h};
}

int spriteW(int size) { return g_sw[std::clamp(size, 0, kSizes - 1)]; }
int spriteH(int size) { return g_sh[std::clamp(size, 0, kSizes - 1)]; }

ui::Rect deckRect() { return ui::Rect{12, G.frontY + 12, g_sw[4], g_sh[4]}; }
Vector2 deckWorld() { return Vector2{G.deckX, G.deckZ}; }

// ------------------------------------------------------------ window

void drawWindow(double t, bool still) {
    const int w = G.w, gh = G.glassBottom;
    if (artkit::has(artkit::WindowView))
        artkit::drawPart(artkit::WindowView,
                         Rectangle{static_cast<float>(viewLeft()), static_cast<float>(artkit::kViewH - gh),
                                   static_cast<float>(w), static_cast<float>(gh)},
                         0, 0);
    else
        DrawTexture(g_sky, 0, 0, WHITE);
    const double tt = still ? 0.0 : t;
    // Rain: a far layer of short faint streaks and a near layer of longer ones.
    for (int layer = 0; layer < 2; ++layer) {
        const int n = layer ? w / 18 : w / 6;
        const float speed = layer ? 300.0f : 170.0f;
        const int len = layer ? 9 : 5;
        const Color col = layer ? pal::alpha(pal::rgb(0xB8C6F0), 0.42f) : pal::alpha(pal::rgb(0x8E9CCB), 0.30f);
        for (int i = 0; i < n; ++i) {
            const uint32_t h = hash2(i, layer + 3);
            const float x0 = unit(h) * static_cast<float>(w + 40);
            const float sp = speed * (0.85f + 0.3f * unit(h >> 13));
            const float span = static_cast<float>(gh + len);
            const float y = std::fmod(unit(h >> 7) * span + static_cast<float>(tt) * sp, span) - len;
            for (int k = 0; k < len; ++k) {
                const int yy = iround(y) + k;
                if (yy < 0 || yy >= gh) continue;
                px(iround(x0 - (y + k) * 0.18f), yy, col);
            }
        }
    }
    // Beads of water on the glass, and a few drops running down it.
    for (int i = 0; i < w / 10; ++i) {
        const uint32_t h = hash2(i, 91);
        const int x = static_cast<int>(unit(h) * w), y = 2 + static_cast<int>(unit(h >> 8) * (gh - 6));
        px(x, y, pal::alpha(pal::rgb(0xDCE6FF), 0.55f));
        px(x, y + 1, pal::alpha(pal::rgb(0x0B0D1C), 0.35f));
        if ((h >> 20) % 3 == 0) px(x + 1, y, pal::alpha(pal::rgb(0xDCE6FF), 0.3f));
    }
    for (int i = 0; i < w / 45; ++i) {
        const uint32_t h = hash2(i, 177);
        const float period = 6.0f + 7.0f * unit(h);
        const float ph = static_cast<float>(std::fmod(tt / period + unit(h >> 5), 1.0));
        // Stick, slip, stick: always moving down, never quite steadily.
        const float f = ph - std::sin(2 * kPi * 4 * ph) / (2 * kPi * 4) * 0.9f;
        const float y0 = unit(h >> 9) * gh * 0.5f;
        const float y = y0 + f * (static_cast<float>(gh) - y0 + 4);
        const float x0 = unit(h >> 14) * w;
        for (int yy = iround(y0); yy < iround(y) && yy < gh; ++yy)
            px(iround(x0 + std::sin(yy * 0.15f + i) * 0.8f), yy, pal::alpha(pal::rgb(0xC9D4F5), 0.16f));
        const int hx = iround(x0 + std::sin(y * 0.15f + i) * 0.8f), hy = iround(y);
        if (hy < gh - 1) {
            px(hx, hy, pal::alpha(pal::rgb(0xEEF3FF), 0.75f));
            px(hx + 1, hy, pal::alpha(pal::rgb(0xC9D4F5), 0.45f));
            px(hx, hy + 1, pal::alpha(pal::rgb(0x0B0D1C), 0.4f));
            px(hx + 1, hy + 1, pal::alpha(pal::rgb(0x0B0D1C), 0.3f));
        }
    }
}

void drawFog(ui::Rect r) {
    bakeFog(r.w, r.h);
    DrawTexture(g_fog, r.x, r.y, WHITE);
}

void drawWindowFrame(double t, bool still) {
    const int w = G.w, gb = G.glassBottom;
    for (int m : G.mull) {
        if (artkit::has(artkit::WindowMullion))
            artkit::drawPart(artkit::WindowMullion,
                             Rectangle{0, static_cast<float>(artkit::kViewH - gb), 7, static_cast<float>(gb)}, m, 0);
        else
            drawMullionBuiltin(m, gb);
    }
    if (artkit::has(artkit::WindowSill))
        artkit::drawPart(artkit::WindowSill,
                         Rectangle{static_cast<float>(viewLeft()), 0, static_cast<float>(w),
                                   static_cast<float>(artkit::kSillH)},
                         0, gb);
    else
        drawSillBuiltin(gb, w);
    // A plant on the sill.
    if (artkit::has(artkit::Plant)) artkit::drawCell(artkit::Plant, 0, w - 55, G.sillY - 15);
    else art::plant(w - 52, G.sillY - 9);
    // Fairy lights strung along the top of the window.
    const int spans = 3;
    const float span = static_cast<float>(w) / spans;
    auto wireY = [&](float x) {
        const float u = std::fmod(x, span) / span;  // 0..1 across a span
        return 3.0f + 9.0f * 4.0f * u * (1.0f - u);
    };
    for (int x = 0; x < w; ++x) px(x, iround(wireY(static_cast<float>(x))), pal::rgb(0x1A1414));
    const Color bulbs[4] = {pal::rgb(0xFFD98A), pal::rgb(0xFFB86B), pal::rgb(0xFFE9C2), pal::rgb(0xFFA3A3)};
    int i = 0;
    for (float x = 9; x < static_cast<float>(w); x += 19, ++i) {
        const int bx = iround(x), by = iround(wireY(x)) + 1;
        const float tw = still ? 0.85f : 0.70f + 0.30f * static_cast<float>(std::sin(t * (1.1 + (i % 5) * 0.23) + i * 1.7));
        const Color c = bulbs[i % 4];
        glow(bx, by + 1, 6.0f, c, 0.30f * tw);
        art::rect(bx - 1, by, 2, 2, pal::alpha(c, tw));
        px(bx - 1, by, pal::alpha(pal::white, 0.6f * tw));
    }
}

void drawTable() {
    if (artkit::has(artkit::Table))
        artkit::drawPart(artkit::Table,
                         Rectangle{static_cast<float>(viewLeft()), 0, static_cast<float>(G.w),
                                   static_cast<float>(artkit::kTableH)},
                         0, G.tableY);
    else
        DrawTexture(g_table, 0, G.tableY, WHITE);
}

void drawProps(double t, bool still, const Cat& cat) {
    drawMug(t, still);
    drawCandle(t, still);
    drawCat(t, still, cat);
}

ui::Rect catRect() {
    const Vector2 b = catBase();
    return ui::Rect{iround(b.x) - kCatSpriteW / 2, iround(b.y) - kCatLoafH + 1, kCatSpriteW, kCatLoafH};
}

// ------------------------------------------------------------ Mochi

void Cat::update(float dt) {
    stirRest = std::max(0.0f, stirRest - dt);
    peekRest = std::max(0.0f, peekRest - dt);
    petted = std::max(0.0f, petted - dt);
    if (mood == CatMood::Asleep) {
        asleepFor += dt;
        return;
    }
    // A stroke keeps a curious cat up a little longer.
    const bool held = mood == CatMood::Peek && petted > 0 && t > 1.0f && t < 2.4f;
    if (!held) t += dt;
    if (t >= reactionTime(mood)) {
        mood = CatMood::Asleep;
        t = 0;
        asleepFor = 0;
        why = "";
    }
}

bool Cat::react(CatMood m, const char* reason) {
    if (still) return false;
    switch (m) {
    case CatMood::Stir:
        if (mood != CatMood::Asleep || stirRest > 0) return false;
        stirRest = 15.0f;
        break;
    case CatMood::Peek:
        if (mood == CatMood::Peek || mood == CatMood::Cheer) return false;
        if (peekRest > 0) return react(CatMood::Stir, reason);
        peekRest = 25.0f;
        stirRest = 15.0f;
        break;
    case CatMood::Cheer:
        if (mood == CatMood::Cheer) return false;
        peekRest = 25.0f;
        stirRest = 15.0f;
        break;
    default:
        return false;
    }
    mood = m;
    t = 0;
    why = reason ? reason : "";
    return true;
}

bool Cat::pet() {
    const bool starts = petted <= 0.5f;
    petted = 2.0f;
    return starts;
}

const char* Cat::name() const {
    switch (mood) {
    case CatMood::Stir: return "stir";
    case CatMood::Peek: return "peek";
    case CatMood::Cheer: return "cheer";
    default: return "asleep";
    }
}

const char* Cat::tip() const {
    const bool told = why != nullptr && why[0] != 0;
    switch (mood) {
    case CatMood::Stir: return "Twitching in a dream.";
    case CatMood::Peek:
        if (petted > 0) return "Purring. Mochi likes that.";
        return told ? why : "Awake for a moment, watching the cards.";
    case CatMood::Cheer: return told ? why : "Sitting up, delighted.";
    default: return petted > 0 ? "Purring, still fast asleep." : "Fast asleep. The rain makes cats sleepy.";
    }
}

// ------------------------------------------------------------ cards

namespace {
Pose poseAt(float X, float Z, float lift) {
    Pose p;
    const float s = scaleAt(Z);
    const float grow = 1.0f + lift * 0.006f;
    const Vector2 c = project(X, Z, lift);
    const Vector2 g = project(X, Z, 0);
    p.x = c.x;
    p.y = c.y;
    p.w = kCardW0 * s * grow;
    p.h = kCardH0 * s * grow;
    p.lift = lift;
    p.groundX = g.x;
    p.groundY = g.y;
    return p;
}
float spin(int pos) { return static_cast<float>(static_cast<int>(mixBits(static_cast<uint32_t>(pos) + 17u) % 7) - 3) * 4.0f; }
}  // namespace

Pose restPose(int pos) {
    const ui::Rect r = slotRect(pos);
    Pose p;
    p.x = r.x + r.w / 2.0f;
    p.y = r.y + r.h / 2.0f;
    p.w = static_cast<float>(r.w);
    p.h = static_cast<float>(r.h);
    p.groundX = p.x;
    p.groundY = p.y;
    return p;
}

Pose flipPose(int pos, float k) {
    k = clampf(k, 0, 1);
    const Vector2 s = slotWorld(pos);
    Pose p = poseAt(s.x, s.y, 12.0f * std::sin(kPi * k));
    p.turn = k;
    return p;
}

Pose flightPose(const Dealer::Flyer& f, int deckCount) {
    const float k = clampf(f.t / std::max(f.dur, 0.001f), 0, 1);
    const Vector2 s = slotWorld(f.pos);
    const float deckLift = static_cast<float>(deckThickness(deckCount));
    if (!f.gather) {
        // Tossed from the deck: quick out of the hand, settling as it arrives.
        const float e = 1 - (1 - k) * (1 - k);
        Pose p = poseAt(lerpf(G.deckX, s.x, e), lerpf(G.deckZ, s.y, e), deckLift * (1 - e) + 26.0f * std::sin(kPi * e));
        p.turn = 0;
        p.rot = (1 - e) * spin(f.pos);
        return p;
    }
    // Swept up: turned face down where it lies, then carried home.
    if (k < 0.25f) {
        const float kk = k / 0.25f;
        Pose p = poseAt(s.x, s.y, 9.0f * std::sin(kPi * kk));
        p.turn = 1 - kk;
        return p;
    }
    const float kk = (k - 0.25f) / 0.75f;
    const float e = kk < 0.5f ? 2 * kk * kk : 1 - 2 * (1 - kk) * (1 - kk);
    Pose p = poseAt(lerpf(s.x, G.deckX, e), lerpf(s.y, G.deckZ, e), 16.0f * std::sin(kPi * e) + deckLift * e);
    p.turn = 0;
    p.rot = e * spin(f.pos + 3) * 0.5f;
    return p;
}

void drawPose(int card, const Pose& p, float alpha) {
    // The shadow stays on the table and spreads and fades as the card rises.
    const float hgt = clampf(p.lift / 40.0f, 0, 1);
    const float sw = p.w * (1.0f + 0.12f * hgt), sh = p.h * (1.0f + 0.12f * hgt);
    const float sx = p.groundX + p.lift * 0.35f + 1, sy = p.groundY + p.lift * 0.22f + 2;
    DrawRectangle(iround(sx - sw / 2), iround(sy - sh / 2), iround(sw), iround(sh),
                  pal::alpha(pal::ink, (0.30f - 0.16f * hgt) * alpha));
    const float c = std::cos(p.turn * kPi);
    const bool faceUp = p.turn > 0.5f;
    const float hh = p.h * std::fabs(c);
    const Color tint = pal::alpha(WHITE, alpha);
    if (hh < 1.5f) {
        // Edge-on: just the card's edge.
        DrawRectangle(iround(p.x - p.w / 2), iround(p.y), iround(p.w), 1, pal::alpha(pal::ink, alpha));
        return;
    }
    const int size = sizeForWidth(p.w);
    const int id = faceUp ? std::clamp(card, 0, fc::kCards - 1) : fc::kCards + std::clamp(art::cardBackIndex(), 0, kBacks - 1);
    const Rectangle src = spriteSrc(size, id);
    const float dw = static_cast<float>(iround(p.w)), dh = static_cast<float>(std::max(1, iround(hh)));
    const Rectangle dst{static_cast<float>(iround(p.x)), static_cast<float>(iround(p.y)), dw, dh};
    DrawTexturePro(g_atlas, src, dst, Vector2{static_cast<float>(iround(dw / 2)), static_cast<float>(iround(dh / 2))},
                   p.rot, tint);
}

void drawRest(int card, bool faceUp, int pos, int dy, Color tint) {
    const ui::Rect r = slotRect(pos);
    const int size = rowOf(pos);
    DrawRectangle(r.x + 1, r.y + 2, r.w, r.h, pal::alpha(pal::ink, 0.30f));
    art::rect(r.x + 1, r.y + r.h + dy, r.w - 2, 1, pal::rgb(0xB9A98F));
    const int id = faceUp ? std::clamp(card, 0, fc::kCards - 1) : fc::kCards + std::clamp(art::cardBackIndex(), 0, kBacks - 1);
    DrawTextureRec(g_atlas, spriteSrc(size, id), Vector2{static_cast<float>(r.x), static_cast<float>(r.y + dy)}, tint);
}

void drawGhost(int pos) {
    const ui::Rect r = slotRect(pos);
    DrawTextureRec(g_atlas, spriteSrc(rowOf(pos), pos), Vector2{static_cast<float>(r.x), static_cast<float>(r.y)},
                   Color{214, 200, 236, 46});
}

void drawDeck(int count, float riffle, bool riffling) {
    const ui::Rect d = deckRect();
    if (count <= 0) {
        // Every card is out: a dotted outline where the deck sits.
        for (int i = 1; i < d.w - 1; i += 2) {
            px(d.x + i, d.y, pal::alpha(pal::onSkyMuted, 0.5f));
            px(d.x + i, d.y + d.h - 1, pal::alpha(pal::onSkyMuted, 0.5f));
        }
        for (int i = 1; i < d.h - 1; i += 2) {
            px(d.x, d.y + i, pal::alpha(pal::onSkyMuted, 0.5f));
            px(d.x + d.w - 1, d.y + i, pal::alpha(pal::onSkyMuted, 0.5f));
        }
        return;
    }
    const int back = fc::kCards + std::clamp(art::cardBackIndex(), 0, kBacks - 1);
    const Rectangle src = spriteSrc(4, back);
    auto stack = [&](int x, int thick, int lift) {
        DrawRectangle(x + 1, d.y + 3, d.w + 1, d.h, pal::alpha(pal::ink, 0.32f));
        for (int i = 0; i < thick; ++i)
            art::rect(x + 1, d.y + d.h - 1 - i - lift, d.w - 2, 1, i % 2 ? pal::cardShade : pal::rgb(0xB9A98F));
        DrawTextureRec(g_atlas, src, Vector2{static_cast<float>(x), static_cast<float>(d.y - thick - lift)}, WHITE);
    };
    const int thick = deckThickness(count);
    if (riffling) {
        // The deck splits in two, the halves bow apart and fall back together.
        const float k = clampf(riffle, 0, 1);
        const int split = iround(std::sin(k * kPi) * 11.0f);
        const int half = std::max(1, thick / 2);
        const bool hop = std::fmod(k * 14.0f, 2.0f) < 1.0f;
        stack(d.x - split, half, hop && k > 0.2f && k < 0.8f ? 1 : 0);
        stack(d.x + split, thick - half + 1, !hop && k > 0.2f && k < 0.8f ? 1 : 0);
        return;
    }
    stack(d.x, thick, 0);
}

// ------------------------------------------------------------ art kit

Rectangle matArea() {
    const float x0 = -6 * kPitch - 13 - 40, x1 = 6 * kPitch + 13 + 14;
    const float z0 = G.rowZ[3] - 24, z1 = G.rowZ[0] + 28;
    return Rectangle{x0, z0, x1 - x0, z1 - z0};
}

Vector2 propBase(int which) {
    switch (which) {
    case 0: return project(kCandleX, kCandleZ);
    case 1: return project(kMugX, kMugZ);
    default: return catBase();
    }
}

Image builtinArt(int id) {
    switch (id) {
    case artkit::CardBlanks:
        return artkit::render(150, 34, [] {
            for (int i = 0; i < kSizes; ++i) drawBlankBuiltin(i * 30, 0, g_sw[i], g_sh[i]);
        });
    case artkit::CardRanks:
        return artkit::render(143, 9, [] {
            for (int r = 0; r < 13; ++r) font::draw(fc::rankLabel(r), r * 11, 0, WHITE);
        });
    case artkit::CardPips:
        return artkit::render(64, 16, [] {
            for (int s = 0; s < 4; ++s) font::draw(kSuitGlyph[s], s * 16 + 1, 2, pal::suit(s), font::Big);
        });
    case artkit::CardCourt:
        return artkit::render(21, 6, [] {
            for (int i = 0; i < 3; ++i) drawCrownBuiltin(i * 7, 0);
        });
    case artkit::CardBacks:
        return artkit::render(252, 32, [] {
            for (int b = 0; b < kBacks; ++b) art::drawBack(b, b * 28, 0, 28, 32);
        });
    case artkit::Cat: return catImageBuiltin();
    case artkit::Table:
        forceLayout(artkit::kViewW, Canvas::kMaxH);
        return makeTable();
    case artkit::WindowView:
        forceLayout(artkit::kViewW, Canvas::kMaxH);
        return makeSky();
    case artkit::WindowSill: return artkit::render(artkit::kViewW, artkit::kSillH, [] { drawSillBuiltin(0, artkit::kViewW); });
    case artkit::WindowMullion: return artkit::render(7, artkit::kViewH, [] { drawMullionBuiltin(0, artkit::kViewH); });
    case artkit::Candle: return artkit::render(20, 24, [] { drawCandleBuiltin(10, 21); });
    case artkit::CandleFlame:
        return artkit::render(28, 10, [] {
            for (int i = 0; i < 4; ++i) drawFlameBuiltin(i * 7 + 4, 29, kFlameH[i], kFlameSway[i]);
        });
    case artkit::Mug: return artkit::render(18, 16, [] { drawMugBuiltin(7, 15); });
    case artkit::Plant: return artkit::render(16, 20, [] { art::plant(3, 6); });
    default: return Image{};
    }
}

}  // namespace scene
