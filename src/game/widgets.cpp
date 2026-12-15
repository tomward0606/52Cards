#include "widgets.hpp"

#include <cmath>
#include <cstdio>

#include "../core/format.hpp"
#include "../core/rules.hpp"
#include "../core/stickers.hpp"
#include "artkit.hpp"
#include "audio.hpp"
#include "palette.hpp"

namespace widget {

namespace {
double g_clock = 0;
}

void setClock(double s) { g_clock = s; }
double clock() { return g_clock; }

bool button(int id, ui::Rect r, const std::string& label, art::ButtonStyle style, bool enabled, font::Face face) {
    const ui::State st = ui::item(id, r, enabled);
    const art::ButtonStyle drawn = enabled ? style : art::ButtonStyle::Disabled;
    const int off = art::button(r.x, r.y, r.w, r.h, drawn, st.hover || st.focused, st.down);
    const Color text = enabled ? pal::ink : pal::disabledText;
    const int ty = r.y + (r.h - font::capHeight(face)) / 2 + off;
    font::drawCentered(label, r.cx(), ty, text, face);
    if (st.focused) focusRing(r);
    if (st.clicked) audio::play(audio::Click);
    return st.clicked;
}

void focusRing(ui::Rect r) {
    const float pulse = 0.55f + 0.45f * static_cast<float>(std::sin(g_clock * 6.0));
    const Color c = pal::alpha(pal::gold, pulse);
    art::frame(r.x - 2, r.y - 2, r.w + 4, r.h + 5, c);
    art::frame(r.x - 3, r.y - 3, r.w + 6, r.h + 7, pal::alpha(pal::ink, pulse * 0.6f));
}

void dim(int w, int h, float amount) { art::rect(0, 0, w, h, pal::alpha(pal::ink, amount)); }

int runsWidth(const std::vector<Run>& runs, font::Face f) {
    int w = 0;
    bool any = false;
    const int gap = f == font::Big ? 2 : (f == font::Huge ? 4 : 1);
    for (const Run& r : runs) {
        if (r.text.empty()) continue;
        if (any) w += gap;
        w += font::width(r.text, f);
        any = true;
    }
    return w;
}

int drawRuns(const std::vector<Run>& runs, int x, int y, font::Face f) {
    const int gap = f == font::Big ? 2 : (f == font::Huge ? 4 : 1);
    bool any = false;
    for (const Run& r : runs) {
        if (r.text.empty()) continue;
        if (any) x += gap;
        font::draw(r.text, x, y, r.color, f);
        x += font::width(r.text, f);
        any = true;
    }
    return x;
}

std::string superscript(int n) {
    static const char* const kDigits[10] = {"\xE2\x81\xB0", "\xC2\xB9",     "\xC2\xB2",     "\xC2\xB3",
                                            "\xE2\x81\xB4", "\xE2\x81\xB5", "\xE2\x81\xB6", "\xE2\x81\xB7",
                                            "\xE2\x81\xB8", "\xE2\x81\xB9"};
    const std::string digits = std::to_string(n < 0 ? -n : n);
    std::string out;
    for (char c : digits) out += kDigits[c - '0'];
    return out;
}

std::string oddsString(double p) { return fc::oddsWords(p).joined(); }

std::string waitString(double s) { return fc::waitWords(s); }

Color stickerFill(int type) {
    switch (fc::stickerFamily(type)) {
    case fc::kFamilyOdds: return pal::rgb(0xA8E6C1);    // mint
    case fc::kFamilyPoints: return pal::goldLight;       // butter
    default: return pal::rgb(0xF5B8D8);                  // pink
    }
}

Color rarityColor(int rarity) {
    if (rarity == fc::kRare) return pal::gold;
    if (rarity == fc::kUncommon) return pal::rgb(0x8EC1FF);
    return pal::white;
}

namespace {
// A sticker's own pixels, k x k each: from stickers.png, or else the built-in
// rim, fill and 7 x 7 picture. A pixel is left out where the sticker isn't.
bool stickerPixel(int type, int px, int py, Color& c) {
    if (artkit::has(artkit::Stickers)) {
        const Rectangle r = artkit::cell(artkit::Stickers, type);
        c = artkit::pixel(artkit::Stickers, static_cast<int>(r.x) + px, static_cast<int>(r.y) + py);
        return c.a > 0;
    }
    if (px < 0 || py < 0 || px > 8 || py > 8) return false;
    if ((px == 0 || px == 8) && (py == 0 || py == 8)) return false;  // the corners are rounded off
    if (px == 0 || px == 8 || py == 0 || py == 8) c = rarityColor(fc::stickerRarity(type));
    else c = fc::stickerIcon(type)[py - 1][px - 1] == '#' ? pal::ink2 : stickerFill(type);
    return true;
}

void stickerFace(int type, bool foil, int x, int y, int k, float alpha, int phase) {
    for (int py = 0; py < 9; ++py)
        for (int px = 0; px < 9; ++px) {
            Color c;
            if (!stickerPixel(type, px, py, c)) continue;
            c = pal::alpha(c, alpha);
            if (foil && ((px + py - phase) % 13 + 13) % 13 < 2) c = pal::mix(c, pal::white, 0.6f);
            art::rect(x + px * k, y + py * k, k, k, c);
        }
}
}  // namespace

void sticker(int type, bool foil, int x, int y, int scale, float alpha) {
    if (type < 0 || type >= fc::kStickerCount) return;
    const int k = scale;
    Color c;
    // A soft shadow on the table; an ink outline when drawn large.
    if (!artkit::has(artkit::Stickers)) {
        auto corner = [](int px, int py) { return (px == 0 || px == 8) && (py == 0 || py == 8); };
        if (k == 1) {
            for (int py = 0; py < 9; ++py)
                for (int px = 0; px < 9; ++px)
                    if (!corner(px, py) && (px == 8 || py == 8))
                        art::rect(x + px + 1, y + py + 1, 1, 1, pal::alpha(pal::ink, 0.3f * alpha));
        } else {
            art::rect(x - 1 + k, y - 1, 7 * k + 2, 9 * k + 2, pal::alpha(pal::ink, alpha));
            art::rect(x - 1, y - 1 + k, 9 * k + 2, 7 * k + 2, pal::alpha(pal::ink, alpha));
        }
    } else {
        // The same for a sticker of any shape: the shadow falls down and to
        // the right of it, and the outline follows its edge.
        for (int py = 0; py < 9; ++py)
            for (int px = 0; px < 9; ++px) {
                if (!stickerPixel(type, px, py, c)) continue;
                if (k == 1) {
                    Color below;
                    if (!stickerPixel(type, px + 1, py + 1, below) || px == 8 || py == 8)
                        art::rect(x + px + 1, y + py + 1, 1, 1, pal::alpha(pal::ink, 0.3f * alpha));
                } else {
                    art::rect(x + px * k - 1, y + py * k - 1, k + 2, k + 2, pal::alpha(pal::ink, alpha));
                }
            }
    }
    stickerFace(type, foil, x, y, k, alpha, static_cast<int>(clock() * 14.0));
}

void upgradeIcon(int u, int x, int y) {
    if (artkit::has(artkit::UpgradeIcons)) {
        artkit::drawCell(artkit::UpgradeIcons, u, x, y);
        return;
    }
    // 16 x 16 badges.
    if (fc::isSuitUpgrade(u)) {
        art::box(x, y, 16, 16, pal::suit(u), pal::ink);
        art::rect(x + 1, y + 1, 14, 1, pal::alpha(pal::white, 0.35f));
        art::pip(u, x + 5, y + 4, pal::white);
    } else if (fc::isRankUpgrade(u)) {
        art::box(x, y, 16, 16, pal::gold, pal::ink);
        art::rect(x + 1, y + 1, 14, 1, pal::goldLight);
        font::drawCentered(fc::rankLabel(fc::rankForUpgrade(u)), x + 8, y + 5, pal::ink);
    } else if (u == fc::kSpeed) {
        art::box(x, y, 16, 16, pal::speed, pal::ink);
        art::rect(x + 1, y + 1, 14, 1, pal::alpha(pal::white, 0.35f));
        font::draw("\xC2\xBB", x + 6, y + 5, pal::white);
        font::draw("\xC2\xBB", x + 3, y + 5, pal::alpha(pal::white, 0.5f));
    } else if (u == fc::kSort) {
        // Four little piles, one per suit.
        art::box(x, y, 16, 16, pal::paperShade, pal::ink);
        for (int k = 0; k < 4; ++k) {
            const int px = x + 2 + k * 3 + (k > 1 ? 1 : 0), h = 6 + (k % 2) * 2;
            art::rect(px, y + 13 - h, 2, h, pal::suit(k));
        }
    } else {
        art::box(x, y, 16, 16, pal::clubs, pal::ink);
        art::rect(x + 1, y + 1, 14, 1, pal::alpha(pal::white, 0.35f));
        font::draw("\xE2\x88\x9E", x + 4, y + 5, pal::white);
    }
}

void talentIcon(int t, int x, int y) {
    if (artkit::has(artkit::TalentIcons)) {
        artkit::drawCell(artkit::TalentIcons, t, x, y);
        return;
    }
    // 18 x 18 badges.
    if (t == fc::kStickyFingers) {
        art::box(x, y, 18, 18, pal::spades, pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
        sticker(fc::kMagnet, false, x + 4, y + 4);
        return;
    }
    static const Color kColors[fc::kTalentCount] = {pal::clubs, pal::gold, pal::diamonds, pal::hearts, pal::spades};
    static const char* const kGlyphs[fc::kTalentCount] = {"\xE2\x88\x9E", "+", "%", "\xC2\xBB", "+"};
    art::box(x, y, 18, 18, kColors[t], pal::ink);
    art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
    font::drawCentered(kGlyphs[t], x + 9, y + 6, t == fc::kBigTips ? pal::ink : pal::white);
}

Image builtinArt(int id) {
    switch (id) {
    case artkit::Stickers:
        return artkit::render(90, 27, [] {
            for (int t = 0; t < fc::kStickerCount; ++t) stickerFace(t, false, (t % 10) * 9, (t / 10) * 9, 1, 1.0f, 0);
        });
    case artkit::UpgradeIcons:
        return artkit::render(16 * fc::kUpgradeCount, 16, [] {
            for (int u = 0; u < fc::kUpgradeCount; ++u) upgradeIcon(u, u * 16, 0);
        });
    case artkit::TalentIcons:
        return artkit::render(18 * fc::kTalentCount, 18, [] {
            for (int t = 0; t < fc::kTalentCount; ++t) talentIcon(t, t * 18, 0);
        });
    default: return Image{};
    }
}

std::vector<ui::TipLine> stickerLines(int type, bool foil) {
    const char* const kFamilies[3] = {"odds", "points", "other"};
    std::vector<ui::TipLine> t;
    t.push_back({std::string(fc::stickerName(type)) + (foil ? "  (foil)" : ""), pal::ink});
    t.push_back({std::string(fc::rarityName(fc::stickerRarity(type))) + " " + kFamilies[fc::stickerFamily(type)] +
                     " sticker",
                 fc::stickerRarity(type) == fc::kRare ? pal::goldDark : pal::muted});
    t.push_back({fc::stickerText(type), pal::ink2});
    t.push_back({fc::stickerPositional(type) ? "Where it sits matters." : "Works from anywhere on the row.",
                 pal::muted});
    if (foil) t.push_back({"Foil: points x1.25 as well.", pal::goldDark});
    return t;
}

} // namespace widget
