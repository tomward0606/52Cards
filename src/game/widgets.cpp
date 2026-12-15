#include "widgets.hpp"

#include <cmath>
#include <cstdio>

#include "../core/format.hpp"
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

} // namespace widget
