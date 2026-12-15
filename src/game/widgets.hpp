// Small building blocks shared by every screen: labelled buttons, the
// keyboard focus ring, multi-coloured text and a few number formats that need
// the game's own glyphs (superscript exponents).
#pragma once
#include <string>
#include <vector>

#include "art.hpp"
#include "font.hpp"
#include "ui.hpp"

namespace widget {

void setClock(double seconds);  // animation time for blinking and pulsing
double clock();

// A bevelled button with a centred label. Plays a click and returns true
// when activated.
bool button(int id, ui::Rect r, const std::string& label, art::ButtonStyle style = art::ButtonStyle::Paper,
            bool enabled = true, font::Face face = font::Body);

// Pulsing gold outline for the item that has keyboard/gamepad focus.
void focusRing(ui::Rect r);

// Darkens everything drawn so far (behind a menu).
void dim(int w, int h, float amount = 0.55f);

// Text made of differently coloured pieces, drawn one after another.
struct Run {
    std::string text;
    Color color;
};
int runsWidth(const std::vector<Run>& runs, font::Face f = font::Body);
int drawRuns(const std::vector<Run>& runs, int x, int y, font::Face f = font::Body);  // returns the end x

// "1 in 8.07×10⁶⁷", "1 in 4,799" or "4.1%".
std::string oddsString(double probability);
// A long wait in friendly units: "40 seconds", "3.2 hours", "1.2×10⁹ years".
std::string waitString(double seconds);
// n written with superscript digits.
std::string superscript(int n);

// A sticker: a 9x9 badge (times `scale`) with its 7x7 picture, filled by
// family (odds, points, other) and edged by rarity. Foil ones shine.
void sticker(int type, bool foil, int x, int y, int scale = 1, float alpha = 1.0f);
Color stickerFill(int type);
Color rarityColor(int rarity);
// Tooltip lines for a sticker: name, rarity, what it does, where it works.
std::vector<ui::TipLine> stickerLines(int type, bool foil);

// The 16 x 16 badge of an upgrade (fc::Upgrade) and the 18 x 18 badge of a
// Workshop talent (fc::Talent).
void upgradeIcon(int u, int x, int y);
void talentIcon(int t, int x, int y);

// For the art kit (artkit.hpp): the built-in art for a file (an artkit::Id),
// laid out the way a replacement would be.
Image builtinArt(int id);

} // namespace widget
