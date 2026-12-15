#include "menus.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../core/facts.hpp"
#include "../core/stickers.hpp"
#include "../core/format.hpp"
#include "app.hpp"
#include "art.hpp"
#include "audio.hpp"
#include "font.hpp"
#include "input.hpp"
#include "palette.hpp"
#include "scene.hpp"
#include "ui.hpp"
#include "widgets.hpp"

namespace {

constexpr int kOverlayLayer = 10;

const char* const kStar = "\xE2\x98\x85";
const char* const kDot = " \xC2\xB7 ";
const char* const kTimes = "\xC3\x97";
const char* const kArrow = " \xE2\x86\x92 ";

#ifndef FC_VERSION
#define FC_VERSION "dev"
#endif

} // namespace

// ================================================================ title

TitleScreen::TitleScreen(App& app) : app_(app), rng_(app.seed ^ 0x7171u) {}

void TitleScreen::enter() {
    dealer_.clearTable();
    wait_ = 0.5f;
}

void TitleScreen::onFinish() { wait_ = 2.6f; }

void TitleScreen::drawAttract() {
    // The demo deal: cards at rest, then the ones turning over, then the
    // ones in the air. Cards in their exact place get a gold ring.
    const float flip = std::max(0.001f, static_cast<float>(dealer_.timing().flip));
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        if (s.state == Dealer::SlotState::Up) {
            scene::drawRest(s.card, true, p);
            if (s.card == p) {
                const ui::Rect r = scene::slotRect(p);
                art::frame(r.x - 1, r.y - 1, r.w + 2, r.h + 2, pal::alpha(pal::gold, 0.8f + 0.2f * s.flash));
                art::star(r.x + r.w - 4, r.y - 3);
            }
        } else if (s.state != Dealer::SlotState::Flipping) {
            scene::drawGhost(p);
        }
    }
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        if (s.state == Dealer::SlotState::Flipping) scene::drawPose(s.card, scene::flipPose(p, s.t / flip));
    }
    const bool riffling = dealer_.phase() == Dealer::Phase::Riffle && !app_.settings.reducedMotion;
    scene::drawDeck(dealer_.inDeck(), dealer_.phaseProgress(), riffling);
    for (const Dealer::Flyer& f : dealer_.flyers()) scene::drawPose(f.card, scene::flightPose(f, dealer_.inDeck()));
}

void TitleScreen::drawLogo(ui::Rect mist) {
    // "52 CARDS" written with a finger in the mist, a drip or two running
    // down from the letters, and the tagline underneath.
    scene::drawFog(mist);
    const Color wiped = pal::rgb(0x141830);
    const int cx = mist.cx();
    const font::Face face = font::width("52 CARDS", font::Huge) <= mist.w - 16 ? font::Huge : font::Big;
    const int w52 = font::width("52", face), wCards = font::width("CARDS", face);
    const int gap = face == font::Huge ? 14 : 8;
    const int lx = cx - (w52 + gap + wCards) / 2;
    const int ly = mist.y + (face == font::Huge ? 10 : 14);
    font::draw("52", lx, ly, pal::alpha(wiped, 0.92f), face);
    font::draw("CARDS", lx + w52 + gap, ly, pal::alpha(wiped, 0.92f), face);
    // Drips: where a stroke ends at the bottom of a letter, water gathers
    // and runs down a little way.
    const int base = ly + font::capHeight(face);
    const float still = app_.settings.reducedMotion ? 0.0f : 1.0f;
    static const float kAt[4] = {0.10f, 0.34f, 0.63f, 0.90f};
    const int textW = w52 + gap + wCards;
    for (int i = 0; i < 4; ++i) {
        const int x = lx + static_cast<int>(kAt[i] * static_cast<float>(textW));
        const float grow = still * static_cast<float>(std::fmod(t_ * 0.08 + i * 0.37, 1.0));
        const int len = 2 + static_cast<int>(grow * (6 + i * 2));
        art::rect(x, base, 1, len, pal::alpha(wiped, 0.6f));
        art::rect(x, base + len, 2, 2, pal::alpha(wiped, 0.75f));
        art::rect(x, base + len, 1, 1, pal::alpha(pal::rgb(0xDCE6FF), 0.55f));
    }
    const char* tag = "Shuffle until every card falls into place.";
    font::drawCentered(tag, cx, mist.y + mist.h - 17, pal::alpha(wiped, 0.75f));
}

void TitleScreen::drawIntro(int x, int y, int w) {
    // In front of the cards: what this is all about, or the saved game.
    if (!app_.hasSave) {
        const std::string digits = fc::factorial52Digits();
        // Break the 68 digits after a comma near the middle.
        size_t cut = digits.find(',', digits.size() / 2 - 2);
        if (cut == std::string::npos) cut = digits.size() / 2;
        const std::string a = digits.substr(0, cut + 1), b = digits.substr(cut + 1);
        font::draw("A deck of cards can be ordered in 52! ways. That's", x, y, pal::onSkyMuted);
        if (font::width(digits) <= w) {
            font::draw(digits, x, y + 11, pal::onSky);
            y -= 9;
        } else {
            font::draw(a, x, y + 11, pal::onSky);
            font::draw(b, x, y + 20, pal::onSky);
        }
        font::draw("Upgrades will tilt the odds.", x, y + 31, pal::onSkyMuted);
        font::draw("How long until a perfect deal?", x, y + 40, pal::goldLight);
        return;
    }
    const fc::GameState& g = app_.game;
    const std::string deck =
        g.meta.decks.empty() ? std::string() : "Deck " + std::to_string(g.meta.decks.size() + 1) + kDot;
    font::draw("YOUR GAME", x, y, pal::onSkyMuted);
    font::draw(deck + "Deal " + fc::withCommas(g.stats.deals) + kDot + "best " + std::to_string(g.stats.bestExact) +
                   kStar + kDot + fc::durationText(g.stats.playSeconds) + " played",
               x, y + 11, pal::onSky);
    font::draw("Perfect deal: " + widget::oddsString(fc::perfectProbability(fc::dealOdds(g))), x, y + 22, pal::onSky);
    if (g.stats.perfectDecks > 0)
        font::draw(std::string(kStar) + " Perfect deck found on deal " + fc::withCommas(g.firstPerfectDeal) + " " + kStar,
                   x, y + 33, pal::goldLight);
}

void TitleScreen::drawCover(int x, int w, int h) {
    // A notebook pinned to the wall, closed: a cloth cover with a paper label
    // held on by washi tape, and the menu written on the label.
    art::wall(x - 8, 0, w + 12, h);
    const int cy = 4, ch = h - 8;
    art::rect(x + 3, cy + 3, w, ch, pal::alpha(pal::rgb(0x000000), 0.45f));
    const Color cover = pal::rgb(0x3E5873), coverDark = pal::rgb(0x34495F), coverLight = pal::rgb(0x56718D);
    art::rect(x, cy, w, ch, cover);
    for (int yy = cy + 1; yy < cy + ch; yy += 2) art::rect(x + 1, yy, w - 2, 1, coverDark);  // the cloth's weave
    art::rect(x, cy, w, 1, coverLight);
    art::rect(x + w - 1, cy, 1, ch, coverDark);
    art::spiral(x, cy, ch);

    const bool has = app_.hasSave;
    const bool collection = has && !app_.game.meta.decks.empty();
    const int n = (has ? 2 : 1) + (collection ? 1 : 0) + 3;
    const int bw = w - 40, bh = 20, step = bh + 6;
    const int lw = bw + 16, lh = 26 + n * step + 4;
    const int lx = x + 20 + (w - 20 - lw) / 2;
    const int ly = std::max(cy + 16, cy + (ch - lh) / 2 - 10);
    art::panel(lx, ly, lw, lh, true);
    font::drawCentered("52 CARDS", lx + lw / 2, ly + 8, pal::ink);
    art::dottedH(lx + 8, ly + 19, lw - 16, pal::muted);

    const int bx = lx + 8;
    int by = ly + 26;
    ui::setDefaultFocus(2000);
    if (has) {
        if (widget::button(2000, ui::Rect{bx, by, bw, bh}, "Continue", art::ButtonStyle::Gold)) app_.request = Request::Play;
        by += step;
        if (widget::button(2001, ui::Rect{bx, by, bw, bh}, "New game")) app_.openOverlay(Overlay::ConfirmNew);
    } else {
        if (widget::button(2000, ui::Rect{bx, by, bw, bh}, "Play", art::ButtonStyle::Gold)) app_.request = Request::NewGame;
    }
    by += step;
    if (collection) {
        if (widget::button(2005, ui::Rect{bx, by, bw, bh}, "Collection")) app_.openOverlay(Overlay::Collection);
        by += step;
    }
    if (widget::button(2002, ui::Rect{bx, by, bw, bh}, "How to play")) app_.openOverlay(Overlay::Help);
    by += step;
    if (widget::button(2003, ui::Rect{bx, by, bw, bh}, "Settings")) app_.openOverlay(Overlay::Settings);
    by += step;
    if (widget::button(2004, ui::Rect{bx, by, bw, bh}, "Quit")) app_.request = Request::Quit;

    font::drawCentered("v" FC_VERSION, x + 20 + (w - 20) / 2, cy + ch - 14, pal::alpha(pal::rgb(0xD6DEE8), 0.7f));
}

void TitleScreen::frame(float dt) {
    const int W = app_.canvas.w, H = app_.canvas.h;
    const int sceneW = W - scene::kSidebarW;
    scene::layout(sceneW, H);
    ui::setLayer(0);

    // A demo deal keeps the table alive behind the menu (silent: this screen
    // only listens for the end of a deal).
    dealer_.update(dt, *this);
    if (!dealer_.busy()) {
        wait_ -= dt;
        if (wait_ <= 0) {
            fc::Levels lv{};
            for (int u = fc::kHearts; u <= fc::kSpades; ++u) lv[u] = 13;
            lv[fc::kSort] = 13;
            for (int u = fc::kJacks; u <= fc::kAces; ++u) lv[u] = 10;
            const fc::Arrangement at = fc::generateDeal(lv, rng_);
            deal_ = fc::scoreDeal(at);
            dealer_.start(at, fc::dealTiming(8), app_.settings.reducedMotion);
            wait_ = 99;
        }
    }

    // The room, as in the game: the window, the table, the candle, the mug
    // and the cat, who can be stroked here too.
    t_ += dt;
    petted_ = std::max(0.0f, petted_ - dt);
    const bool still = app_.settings.reducedMotion;
    scene::drawWindow(t_, still);
    drawLogo(scene::mistRect());
    scene::drawWindowFrame(t_, still);
    scene::drawTable();
    scene::drawProps(t_, still, petted_);
    {
        const ui::State st = ui::item(2100, scene::catRect(), true, false);
        if (st.clicked) {
            if (petted_ <= 0.5f) audio::play(audio::Purr, 0.9f);
            petted_ = 2.0f;
        }
        ui::tip(2100, {{"Mochi", pal::ink}, {"Fast asleep. The rain makes cats sleepy.", pal::ink2}});
    }
    drawAttract();

    const ui::Rect deck = scene::deckRect();
    const int ix = deck.x + deck.w + 14;
    drawIntro(ix, scene::frontY() + 8, sceneW - 8 - ix);
    font::drawRight("Mouse, keyboard or gamepad", sceneW - 6, H - 11, pal::onSkyMuted);

    drawCover(sceneW + 8, W - sceneW - 12, H);

    if (app_.overlay == Overlay::None && g_in.back) {
        // Esc on the title does nothing drastic: it points at Quit, and a
        // second Esc or Enter confirms.
        if (ui::focused() == 2004) app_.request = Request::Quit;
        else ui::setFocus(2004);
    }
}

// ================================================================ menus

namespace menus {

namespace {

struct PanelBox {
    int x, y, w, h;
};

PanelBox openPanel(App& app, int w, int h, const char* title) {
    const int W = app.canvas.w, H = app.canvas.h;
    widget::dim(W, H);
    PanelBox p{W / 2 - w / 2, H / 2 - h / 2, w, h};
    art::panel(p.x, p.y, p.w, p.h, true);
    font::drawCentered(title, W / 2, p.y + 9, pal::ink, font::Big);
    return p;
}

void goBack(App& app) {
    audio::play(audio::Click);
    if (app.overlay == Overlay::Settings || app.overlay == Overlay::Help || app.overlay == Overlay::Workshop ||
        app.overlay == Overlay::Collection || app.overlay == Overlay::Album)
        app.overlay = app.returnTo;
    else app.overlay = Overlay::None;
    app.returnTo = Overlay::None;
}

bool sliderRow(int id, int x, int y, int w, const char* label, int& value) {
    const ui::Rect r{x, y, w, 16};
    const ui::State st = ui::item(id, r);
    const int minusX = x + w - 102, barX = minusX + 16, plusX = barX + 64;
    if (st.hover || st.focused) art::rect(x, y, w, 16, pal::paperHover);
    font::draw(label, x + 6, y + 5, pal::ink);
    font::drawRight(value == 0 ? "Off" : std::to_string(value * 10) + "%", minusX - 6, y + 5, pal::muted);
    art::box(minusX, y + 2, 12, 12, pal::paper, pal::ink);
    art::rect(minusX + 3, y + 7, 6, 2, pal::ink);
    for (int i = 0; i < 10; ++i) art::rect(barX + i * 6, y + 4, 5, 8, i < value ? pal::gold : pal::paperShade);
    art::box(plusX, y + 2, 12, 12, pal::paper, pal::ink);
    art::rect(plusX + 3, y + 7, 6, 2, pal::ink);
    art::rect(plusX + 5, y + 5, 2, 6, pal::ink);
    if (st.focused) widget::focusRing(r);

    const int before = value;
    if (st.focused) {
        if (g_in.left) value = std::max(0, value - 1);
        if (g_in.right) value = std::min(10, value + 1);
    }
    if ((st.clicked || st.repeat) && !ui::keyboardMode()) {
        const int mx = static_cast<int>(g_in.mouse.x);
        if (mx >= minusX && mx < minusX + 12) value = std::max(0, value - 1);
        else if (mx >= plusX && mx < plusX + 12) value = std::min(10, value + 1);
        else if (mx >= barX && mx < barX + 60 && st.clicked) value = std::clamp((mx - barX) / 6 + 1, 0, 10);
    }
    return value != before;
}

bool toggleRow(int id, int x, int y, int w, const char* label, bool& value) {
    const ui::Rect r{x, y, w, 16};
    const ui::State st = ui::item(id, r);
    if (st.hover || st.focused) art::rect(x, y, w, 16, pal::paperHover);
    font::draw(label, x + 6, y + 5, pal::ink);
    const int px = x + w - 46;
    art::box(px, y + 2, 40, 12, value ? pal::clubs : pal::disabled, pal::ink);
    art::rect(value ? px + 27 : px + 2, y + 4, 11, 8, pal::white);
    font::draw(value ? "ON" : "OFF", value ? px + 6 : px + 16, y + 5, value ? pal::white : pal::ink2);
    if (st.focused) widget::focusRing(r);
    bool changed = st.clicked;
    if (st.focused && (g_in.left || g_in.right)) changed = true;
    if (changed) {
        value = !value;
        audio::play(audio::Toggle, 1.0f, value ? 1.15f : 0.9f);
    }
    return changed;
}

void pauseMenu(App& app) {
    const fc::GameState& g = app.game;
    const bool seal = fc::canSeal(g);
    const bool workshop = !g.meta.decks.empty() || g.meta.seals > 0;
    const bool collection = !g.meta.decks.empty();
    const bool album = g.meta.album != 0;
    const int n = 5 + seal + workshop + collection + album, bw = 150, bh = 22, gap = 6;
    const PanelBox p = openPanel(app, 190, 40 + n * (bh + gap) + 6, "Paused");
    ui::setDefaultFocus(1000);
    const int bx = p.x + p.w / 2 - bw / 2;
    int by = p.y + 36;
    if (widget::button(1000, ui::Rect{bx, by, bw, bh}, "Resume", art::ButtonStyle::Gold)) app.overlay = Overlay::None;
    by += bh + gap;
    if (seal) {
        const int pay = fc::sealsForDeck(g) + fc::ruleRewardDue(g);
        if (widget::button(1005, ui::Rect{bx, by, bw, bh}, "Seal deck (+" + std::to_string(pay) + ")"))
            app.overlay = Overlay::ConfirmSeal;
        by += bh + gap;
    }
    if (workshop) {
        if (widget::button(1006, ui::Rect{bx, by, bw, bh}, "Workshop")) app.openOverlay(Overlay::Workshop);
        by += bh + gap;
    }
    if (collection) {
        if (widget::button(1007, ui::Rect{bx, by, bw, bh}, "Collection")) app.openOverlay(Overlay::Collection);
        by += bh + gap;
    }
    if (album) {
        if (widget::button(1008, ui::Rect{bx, by, bw, bh}, "Sticker album")) app.openOverlay(Overlay::Album);
        by += bh + gap;
    }
    if (widget::button(1001, ui::Rect{bx, by, bw, bh}, "How to play")) app.openOverlay(Overlay::Help);
    by += bh + gap;
    if (widget::button(1002, ui::Rect{bx, by, bw, bh}, "Settings")) app.openOverlay(Overlay::Settings);
    by += bh + gap;
    if (widget::button(1003, ui::Rect{bx, by, bw, bh}, "Title screen")) app.request = Request::Title;
    by += bh + gap;
    if (widget::button(1004, ui::Rect{bx, by, bw, bh}, "Quit game")) app.request = Request::Quit;
    if (g_in.back) goBack(app);
}

void settingsMenu(App& app) {
    const int rows = 6, rowH = 19, w = 300;
    const PanelBox p = openPanel(app, w, 40 + rows * rowH + 40, "Settings");
    ui::setDefaultFocus(1100);
    Settings& s = app.settings;
    const int x = p.x + 12, rw = w - 24;
    int y = p.y + 36;
    bool changed = false;
    if (sliderRow(1100, x, y, rw, "Music", s.music)) {
        app.applyAudio();
        changed = true;
    }
    y += rowH;
    if (sliderRow(1101, x, y, rw, "Sound effects", s.sfx)) {
        app.applyAudio();
        audio::play(audio::Exact);
        changed = true;
    }
    y += rowH;
    if (sliderRow(1106, x, y, rw, "Rain", s.rain)) {
        app.applyAudio();
        changed = true;
    }
    y += rowH;
    bool fs = s.fullscreen;
    if (toggleRow(1102, x, y, rw, "Full screen (F11)", fs)) {
        app.setFullscreen(fs);
        changed = true;
    }
    y += rowH;
    changed |= toggleRow(1103, x, y, rw, "Screen shake", s.shake);
    y += rowH;
    changed |= toggleRow(1104, x, y, rw, "Reduced motion", s.reducedMotion);
    y += rowH + 8;
    if (changed) s.save();
    font::drawCentered("Reduced motion: no flying cards, confetti or shake.", p.x + w / 2, y - 4, pal::muted);
    const int bw = 120;
    if (widget::button(1105, ui::Rect{p.x + w / 2 - bw / 2, y + 8, bw, 20}, "Back")) goBack(app);
    else if (g_in.back) goBack(app);
}

void helpMenu(App& app) {
    const int w = std::min(app.canvas.w - 40, 420);
    struct Line {
        std::string text;
        Color c;
    };
    const std::vector<Line> lines = {
        {"Deal the whole deck in its exact order: Hearts from 2 up to Ace along the back row, then Diamonds, "
         "Clubs, and Spades nearest you. Each slot shows a faint ghost of the card that belongs there.",
         pal::ink2},
        {"", pal::ink},
        {std::string(kStar) + " Exact place: 10 points, times its place in a run of stars.", pal::ink},
        {"Right suit only: 1 point.  Right rank only: 3 points.", pal::ink},
        {"A whole suit exact in one deal: +400.", pal::ink},
        {"", pal::ink},
        {"Upgrades bias the shuffle. A suit upgrade locks the 13 cards of that suit into their exact place; a "
         "court upgrade helps the J, Q, K or A of every suit and stacks with suits. Tidy Piles pulls stray cards "
         "into their own suit's row. Quick Hands deals faster and Auto-Deal keeps going for you. Hover "
         "anything to see the numbers.",
         pal::ink2},
        {"", pal::ink},
        {"Sticker packs offer three stickers: keep one and stick it on a slot. Some care where they "
         "sit, the rest work from anywhere. They stay until you seal the deck; click one to move it.",
         pal::ink2},
        {"", pal::ink},
        {"Keys: Space shuffle, 1-9 and 0 buy, A buys or switches Auto-Deal, S stickers, Esc menu, F11 full screen.",
         pal::muted},
        {"Gamepad: X shuffle, Y auto-deal, LB stickers, A select, B back, Start menu.", pal::muted},
    };
    std::vector<Line> wrapped;
    for (const Line& l : lines) {
        if (l.text.empty()) {
            wrapped.push_back(l);
            continue;
        }
        for (const std::string& part : font::wrap(l.text, w - 28)) wrapped.push_back({part, l.c});
    }
    int th = 0;
    for (const Line& l : wrapped) th += l.text.empty() ? 5 : 10;
    const PanelBox p = openPanel(app, w, 40 + th + 38, "How to play");
    int y = p.y + 36;
    for (const Line& l : wrapped) {
        if (l.text.empty()) {
            y += 5;
            continue;
        }
        font::draw(l.text, p.x + 14, y, l.c);
        y += 10;
    }
    ui::setDefaultFocus(1200);
    const int bw = 120;
    if (widget::button(1200, ui::Rect{p.x + w / 2 - bw / 2, y + 8, bw, 20}, "Back", art::ButtonStyle::Gold)) goBack(app);
    else if (g_in.back) goBack(app);
}

void confirmNewMenu(App& app) {
    const int w = 260;
    const PanelBox p = openPanel(app, w, 104, "Start over?");
    const bool meta = !app.game.meta.decks.empty() || app.game.meta.seals > 0;
    font::drawCentered(meta ? "Points, upgrades, records, Seals, talents" : "Your points, upgrades and records",
                       p.x + w / 2, p.y + 36, pal::ink2);
    font::drawCentered(meta ? "and sealed decks will be erased." : "will be erased. Settings are kept.", p.x + w / 2,
                       p.y + 47, pal::ink2);
    ui::setDefaultFocus(1301);
    const int bw = 104, by = p.y + 68;
    if (widget::button(1300, ui::Rect{p.x + w / 2 - bw - 6, by, bw, 22}, "Start over", art::ButtonStyle::Gold)) {
        app.overlay = Overlay::None;
        app.request = Request::NewGame;
    }
    if (widget::button(1301, ui::Rect{p.x + w / 2 + 6, by, bw, 22}, "Cancel")) app.overlay = Overlay::None;
    else if (g_in.back) goBack(app);
}

void winMenu(App& app) {
    const fc::GameState& g = app.game;
    const int w = 330;
    const PanelBox p = openPanel(app, w, 196, "");
    const int cx = p.x + w / 2;
    const std::string title = std::string(kStar) + " PERFECT DECK " + kStar;
    font::drawOutline(title, cx - font::width(title, font::Big) / 2, p.y + 10, pal::gold, pal::ink, font::Big);
    font::drawCentered("Every card dealt into its exact place.", cx, p.y + 34, pal::ink2);
    int y = p.y + 52;
    auto row = [&](const std::string& label, const std::string& value, Color c) {
        font::draw(label, p.x + 24, y, pal::muted);
        font::drawRight(value, p.x + w - 24, y, c);
        y += 11;
    };
    row("Deal", fc::withCommas(g.firstPerfectDeal), pal::ink);
    row("Play time", fc::durationText(g.firstPerfectTime), pal::ink);
    row("Odds of a perfect deal now", widget::oddsString(fc::perfectProbability(fc::dealOdds(g))), pal::ink);
    row("With no upgrades", widget::oddsString(fc::uniformPerfectProbability()), pal::ink);
    y += 3;
    font::drawCentered("By luck alone, at one shuffle a second,", cx, y, pal::muted);
    font::drawCentered("that takes about " + widget::waitString(1.0 / fc::uniformPerfectProbability()) + ".", cx,
                       y + 10, pal::muted);
    const int pay = fc::sealsForDeck(g) + fc::ruleRewardDue(g);
    font::drawCentered("Seal this deck now for " + std::to_string(pay) + " Seals, or keep shuffling:", cx, y + 26,
                       pal::ink2);
    font::drawCentered("every 5 more perfect decks add 1 (up to +10).", cx, y + 36, pal::ink2);
    ui::setDefaultFocus(1400);
    const int bw = 98, by = p.y + p.h - 30;
    if (widget::button(1400, ui::Rect{cx - bw / 2 - bw - 6, by, bw, 22}, "Keep shuffling", art::ButtonStyle::Gold))
        app.overlay = Overlay::None;
    if (widget::button(1402, ui::Rect{cx - bw / 2, by, bw, 22}, "Seal (+" + std::to_string(pay) + ")"))
        app.overlay = Overlay::ConfirmSeal;
    if (widget::button(1401, ui::Rect{cx + bw / 2 + 6, by, bw, 22}, "Title screen")) {
        app.overlay = Overlay::None;
        app.request = Request::Title;
    }
    if (g_in.back) app.overlay = Overlay::None;
}

// ---------------------------------------------------------------- endgame

std::string minutesText(double seconds) {
    const int m = static_cast<int>(std::lround(seconds / 60));
    return m < 1 ? "under a minute" : std::to_string(m) + (m == 1 ? " minute" : " minutes");
}

void confirmSealMenu(App& app) {
    const fc::GameState& g = app.game;
    const int w = 320;
    const bool rules = fc::rulesUnlocked(g) || g.meta.decks.size() + 1 >= static_cast<size_t>(fc::kRulesUnlockAt);
    const PanelBox p = openPanel(app, w, rules ? 214 : 170, "Seal this deck?");
    const int cx = p.x + w / 2;
    const int base = fc::sealsForDeck(g), bonus = fc::sealBonus(g), reward = fc::ruleRewardDue(g);
    const std::string pay = "+" + std::to_string(base + reward) + " Seals";
    font::drawOutline(pay, cx - font::width(pay, font::Big) / 2, p.y + 32, pal::gold, pal::ink, font::Big);
    std::string parts = "10 for the perfect deck";
    if (bonus > 0) parts += ", +" + std::to_string(bonus) + " bonus";
    if (reward > 0) parts += ", +" + std::to_string(reward) + " House Rule";
    font::drawCentered(parts, cx, p.y + 54, pal::muted);
    font::drawCentered("Points, upgrades and this deck's records start over.", cx, p.y + 70, pal::ink2);
    font::drawCentered("Seals, talents and your Collection stay.", cx, p.y + 81, pal::ink2);
    int y = p.y + 98;

    // House Rule for the next deck: they open once three decks are sealed
    // (counting this one).
    if (rules) {
        const ui::Rect r{p.x + 16, y, w - 32, 16};
        const ui::State st = ui::item(1510, r);
        int& rule = app.nextRule;
        if (st.hover || st.focused) art::rect(r.x, r.y, r.w, r.h, pal::paperHover);
        font::draw("Next deck's House Rule", r.x + 6, y + 5, pal::ink);
        font::drawRight(std::string("< ") + fc::ruleName(rule) + " >", r.x + r.w - 6, y + 5, pal::ink);
        if (st.focused) widget::focusRing(r);
        int step = 0;
        if (st.focused && g_in.left) step = -1;
        if (st.focused && g_in.right) step = 1;
        if (st.clicked && !ui::keyboardMode()) step = g_in.mouse.x < r.x + r.w - 50 ? 1 : (g_in.mouse.x < r.x + r.w - 25 ? -1 : 1);
        if (step != 0) {
            rule = (rule + step + fc::kRuleCount) % fc::kRuleCount;
            audio::play(audio::Toggle);
        }
        font::drawCentered(fc::ruleText(rule), cx, y + 22, rule == fc::kNoRule ? pal::muted : pal::hearts);
        std::string rew;
        if (rule != fc::kNoRule)
            rew = (g.meta.rulesDone >> rule & 1u) ? "Completed before: no reward this time."
                                                   : "Seal a deck under it for +" + std::to_string(fc::ruleReward(rule)) +
                                                         " Seals and a card back.";
        font::drawCentered(rew, cx, y + 33, pal::clubs);
        y += 46;
    } else {
        const int left = fc::kRulesUnlockAt - static_cast<int>(g.meta.decks.size()) - 1;
        font::drawCentered("House Rules open after " + std::to_string(left + 1) + " sealed decks.", cx, y, pal::muted);
        y += 14;
    }

    ui::setDefaultFocus(1501);
    const int bw = 110, by = p.y + p.h - 30;
    if (widget::button(1500, ui::Rect{cx - bw - 6, by, bw, 22}, "Seal deck", art::ButtonStyle::Gold)) {
        app.lastSeals = fc::sealDeck(app.game, app.nextRule);
        app.overlay = Overlay::None;
        app.request = Request::Sealed;
    }
    if (widget::button(1501, ui::Rect{cx + 6, by, bw, 22}, "Cancel")) app.overlay = Overlay::None;
    else if (g_in.back) goBack(app);
}

void talentIcon(int t, int x, int y) {
    if (t == fc::kStickyFingers) {
        art::box(x, y, 18, 18, pal::spades, pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
        widget::sticker(fc::kMagnet, false, x + 4, y + 4);
        return;
    }
    static const Color kColors[fc::kTalentCount] = {pal::clubs, pal::gold, pal::diamonds, pal::hearts, pal::spades};
    static const char* const kGlyphs[fc::kTalentCount] = {"\xE2\x88\x9E", "+", "%", "\xC2\xBB", "+"};
    art::box(x, y, 18, 18, kColors[t], pal::ink);
    art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
    font::drawCentered(kGlyphs[t], x + 9, y + 6, t == fc::kBigTips ? pal::ink : pal::white);
}

std::string talentEffect(int t, int lv) {
    switch (t) {
    case fc::kOldHabits: return lv > 0 ? "Every deck starts with Auto-Deal" : "Start every deck with Auto-Deal";
    case fc::kBigTips: {
        fc::Talents a{}, b{};
        a[t] = lv;
        b[t] = lv + 1;
        auto x = [](double m) {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%g", m);
            return std::string(kTimes) + buf;
        };
        return "Points " + x(fc::pointMultiplier(a)) + (lv < fc::talentMax(t) ? kArrow + x(fc::pointMultiplier(b)) : "");
    }
    case fc::kBulkDiscount:
    {
        auto pct = [](int l) { return std::to_string(100 - l * 10) + "%"; };
        return "Upgrade prices " + pct(lv) + (lv < fc::talentMax(t) ? kArrow + pct(lv + 1) : "");
    }
    case fc::kStickyFingers:
        return "Sticker spots " + std::to_string(fc::kStickerBaseSpots + lv) +
               (lv < fc::talentMax(t) ? kArrow + std::to_string(fc::kStickerBaseSpots + lv + 1) : "") +
               " at the start of a deck";
    default:
        return "Start with Quick Hands Lv " + std::to_string(lv * 3) +
               (lv < fc::talentMax(t) ? kArrow + std::to_string((lv + 1) * 3) : "");
    }
}

// A typical time from a fresh deck to its first perfect deck, from the
// balance simulator: about 100 minutes x E^-0.9, where E is the point
// multiplier divided by the price factor (docs/ENDGAME.md).
double typicalDeckSeconds(const fc::Talents& t) {
    const double e = fc::pointMultiplier(t) / (1.0 - 0.1 * t[fc::kBulkDiscount]);
    return 6000.0 * std::pow(e, -0.9);
}

void workshopMenu(App& app) {
    fc::GameState& g = app.game;
    const int w = 340, rowH = 30;
    const PanelBox p = openPanel(app, w, 40 + fc::kTalentCount * rowH + 62, "Workshop");
    font::drawRight(std::to_string(g.meta.seals) + " Seals", p.x + w - 14, p.y + 14, pal::goldDark);
    ui::setDefaultFocus(1600);
    int y = p.y + 34;
    for (int t = 0; t < fc::kTalentCount; ++t) {
        const int lv = g.meta.talents[t], mx = fc::talentMax(t);
        const bool maxed = lv >= mx;
        const int cost = fc::talentCost(t, lv);
        const bool afford = fc::canBuyTalent(g, t);
        const ui::Rect r{p.x + 10, y, w - 20, rowH - 2};
        const ui::State st = ui::item(1600 + t, r);
        if (st.hover || st.focused) art::rect(r.x, r.y, r.w, r.h, pal::paperHover);
        if (t > 0) art::dottedH(r.x + 4, y - 1, r.w - 8, pal::paperShade);
        talentIcon(t, r.x + 4, y + 5);
        const int tx = r.x + 28, bx = r.x + r.w - 66;
        font::draw(fc::talentName(t), tx, y + 4, pal::ink);
        font::drawRight("Lv " + std::to_string(lv) + "/" + std::to_string(mx), bx - 6, y + 4,
                        maxed ? pal::goldDark : pal::muted);
        font::draw(talentEffect(t, lv), tx, y + 15, maxed ? pal::ink2 : pal::clubs);
        const art::ButtonStyle style = afford ? art::ButtonStyle::Gold : art::ButtonStyle::Disabled;
        const int off = art::button(bx, y + 5, 62, 18, style, st.hover || st.focused, st.down);
        font::drawCentered(maxed ? std::string(kStar) + " MAX" : std::to_string(cost) + " Seals", bx + 31, y + 11 + off,
                           maxed ? pal::goldDark : (afford ? pal::ink : pal::disabledText));
        if (st.focused) widget::focusRing(r);
        if (st.clicked) {
            if (fc::buyTalent(g, t)) {
                audio::play(audio::Buy);
                app.saveSoon = true;
            } else {
                audio::play(audio::Denied);
            }
        }
        y += rowH;
    }
    font::drawCentered("A typical new deck now: about " + minutesText(typicalDeckSeconds(g.meta.talents)) +
                           " to a perfect deck.",
                       p.x + w / 2, y + 6, pal::muted);
    font::drawCentered("Talents are permanent. Earn Seals by sealing perfected decks.", p.x + w / 2, y + 17,
                       pal::muted);
    const int bw = 120;
    if (widget::button(1690, ui::Rect{p.x + w / 2 - bw / 2, p.y + p.h - 28, bw, 20}, "Done", art::ButtonStyle::Gold))
        goBack(app);
    else if (g_in.back) goBack(app);
}

void collectionMenu(App& app) {
    fc::GameState& g = app.game;
    const fc::Meta& m = g.meta;
    const int w = std::min(app.canvas.w - 30, 420);
    const PanelBox p = openPanel(app, w, 252, "Collection");
    const int cx = p.x + w / 2;

    // Lifetime records.
    double best = 0;
    size_t bestIdx = 0;
    for (size_t i = 0; i < m.decks.size(); ++i)
        if (m.decks[i].firstPerfectSeconds > 0 && (best == 0 || m.decks[i].firstPerfectSeconds < best)) {
            best = m.decks[i].firstPerfectSeconds;
            bestIdx = i;
        }
    const int64_t lifePerfects = m.perfects + g.stats.perfectDecks;
    font::drawCentered(std::to_string(m.decks.size()) + " sealed" + kDot + fc::withCommas(lifePerfects) +
                           (lifePerfects == 1 ? " perfect deck" : " perfect decks") + kDot + "fastest " +
                           (best > 0 ? fc::durationText(best) : "-"),
                       cx, p.y + 32, pal::ink2);

    // The shelf: one sealed deck per run (the latest that fit).
    const int boxW = 16, boxH = 22, gapX = 6, gapY = 8;
    const int perRow = std::max(1, (w - 32 + gapX) / (boxW + gapX));
    const int rows = 2, fit = perRow * rows;
    const int count = static_cast<int>(m.decks.size());
    const int first = std::max(0, count - fit);
    const int shelfX = p.x + (w - (perRow * (boxW + gapX) - gapX)) / 2, shelfY = p.y + 46;
    for (int r = 0; r < rows; ++r)
        art::rect(p.x + 12, shelfY + r * (boxH + gapY) + boxH, w - 24, 2, pal::paperShade);
    for (int i = first; i < count; ++i) {
        const int k = i - first;
        const int x = shelfX + (k % perRow) * (boxW + gapX), y = shelfY + (k / perRow) * (boxH + gapY);
        const fc::DeckRecord& d = m.decks[static_cast<size_t>(i)];
        art::box(x, y, boxW, boxH, pal::paperShade, pal::ink);
        art::cardBackStyle(x + 2, y + 2, i == static_cast<int>(bestIdx) && best > 0 ? fc::kBackGoldLeaf : fc::kBackClassic);
        const Color seal = i == static_cast<int>(bestIdx) && best > 0 ? pal::gold : pal::hearts;
        art::rect(x + 10, y + 13, 5, 5, seal);
        art::frame(x + 10, y + 13, 5, 5, pal::ink);
        ui::tipArea(ui::Rect{x, y, boxW, boxH},
                    {{"Deck " + std::to_string(i + 1), pal::ink},
                     {"First perfect deck after " + fc::durationText(d.firstPerfectSeconds), pal::ink2},
                     {"Sealed after " + fc::durationText(d.seconds) + kDot + fc::withCommas(d.deals) + (d.deals == 1 ? " deal" : " deals"), pal::ink2},
                     {fc::withCommas(d.perfects) + (d.perfects == 1 ? " perfect deck" : " perfect decks") + kDot + "+" + std::to_string(d.seals) + " Seals",
                      pal::ink2},
                     {d.rule != fc::kNoRule ? std::string("House Rule: ") + fc::ruleName(d.rule) : "", pal::hearts},
                     {i == static_cast<int>(bestIdx) && best > 0 ? std::string(kStar) + " Your fastest deck" : "",
                      pal::goldDark}});
    }
    if (count == 0) font::drawCentered("Seal a perfected deck to start your shelf.", cx, shelfY + 24, pal::muted);
    if (first > 0) font::draw("+" + std::to_string(first) + " older", p.x + 14, shelfY + rows * (boxH + gapY) - 4, pal::muted);

    // Card backs.
    int y = shelfY + rows * (boxH + gapY) + 8;
    font::draw("Card back", p.x + 14, y, pal::muted);
    font::drawRight(fc::backName(m.back), p.x + w - 14, y, pal::ink);
    y += 12;
    const int cardGap = 8, total = fc::kBackCount * (art::kCardW + cardGap) - cardGap;
    int x = cx - total / 2;
    ui::setDefaultFocus(1790);
    for (int b = 0; b < fc::kBackCount; ++b) {
        const bool unlocked = m.backs >> b & 1u;
        const ui::Rect r{x - 2, y - 2, art::kCardW + 4, art::kCardH + 4};
        const ui::State st = ui::item(1710 + b, r);
        if (unlocked) art::cardBackStyle(x, y, b);
        else {
            art::box(x, y, art::kCardW, art::kCardH, pal::paperShade, pal::muted);
            font::drawCentered("?", x + art::kCardW / 2 + 1, y + 5, pal::muted);
        }
        if (b == m.back) art::frame(x - 2, y - 2, art::kCardW + 4, art::kCardH + 4, pal::gold);
        if (st.focused) widget::focusRing(r);
        if (st.clicked) {
            if (unlocked) {
                g.meta.back = b;
                audio::play(audio::Toggle);
                app.saveSoon = true;
            } else {
                audio::play(audio::Denied);
            }
        }
        ui::tip(1710 + b, {{fc::backName(b), pal::ink},
                           {unlocked ? (b == m.back ? "In use." : "Click to use it.") : fc::backHint(b),
                            unlocked ? pal::ink2 : pal::muted}});
        x += art::kCardW + cardGap;
    }
    y += art::kCardH + 10;
    const double life = m.playSeconds + g.stats.playSeconds;
    const int64_t lifeDeals = m.deals + g.stats.deals;
    font::drawCentered("Play time " + fc::durationText(life) + kDot + fc::withCommas(lifeDeals) +
                           (lifeDeals == 1 ? " deal" : " deals") + kDot + fc::shortNumber(m.earned + g.stats.earned) + " points earned",
                       cx, y, pal::muted);
    {
        int seen = 0;
        for (int f = 0; f < fc::factCount(); ++f) seen += fc::factSeen(m, f);
        font::drawCentered("Odd facts found beside the odds: " + std::to_string(seen) + " of " +
                               std::to_string(fc::factCount()),
                           cx, y + 11, pal::muted);
    }
    const int bw = 120;
    if (widget::button(1790, ui::Rect{cx - bw / 2, p.y + p.h - 28, bw, 20}, "Back", art::ButtonStyle::Gold)) goBack(app);
    else if (g_in.back) goBack(app);
}

// ---------------------------------------------------------------- stickers

void packMenu(App& app) {
    fc::GameState& g = app.game;
    if (g.offer.empty()) {
        app.overlay = Overlay::None;
        return;
    }
    const int n = static_cast<int>(g.offer.size());
    const int cardW = n > 3 ? 96 : 108, cardH = 124, gap = 8;
    const int w = std::max(260, n * cardW + (n - 1) * gap + 24);
    const PanelBox p = openPanel(app, w, 40 + cardH + 42, "Sticker pack");
    const int cx = p.x + w / 2;
    font::drawCentered("Keep one. It stays on the row until you seal this deck.", cx, p.y + 27, pal::muted);
    ui::setDefaultFocus(1800);
    int x = p.x + (w - (n * cardW + (n - 1) * gap)) / 2;
    const int y = p.y + 40;
    for (int i = 0; i < n; ++i) {
        const fc::StickerOffer o = g.offer[static_cast<size_t>(i)];
        const ui::Rect r{x, y, cardW, cardH};
        const ui::State st = ui::item(1800 + i, r);
        const int lift = (st.hover || st.focused) ? 2 : 0;
        art::rect(x + 2, y + 2, cardW, cardH, pal::alpha(pal::ink, 0.2f));
        art::box(x, y - lift, cardW, cardH, st.hover || st.focused ? pal::paperHover : pal::paperShade, pal::ink);
        const int rarity = fc::stickerRarity(o.type);
        widget::sticker(o.type, o.foil, x + cardW / 2 - 13, y + 8 - lift, 3);
        font::drawCentered(fc::stickerName(o.type), x + cardW / 2, y + 42 - lift, pal::ink);
        const std::string tag = std::string(fc::rarityName(rarity)) + (o.foil ? kDot + std::string("Foil") : "");
        font::drawCentered(tag, x + cardW / 2, y + 52 - lift, rarity == fc::kRare || o.foil ? pal::goldDark : pal::muted);
        const std::vector<std::string> lines = font::wrap(fc::stickerText(o.type), cardW - 12);
        for (size_t k = 0; k < lines.size() && k < 5; ++k)
            font::drawCentered(lines[k], x + cardW / 2, y + 65 + static_cast<int>(k) * 9 - lift, pal::ink2);
        font::drawCentered(fc::stickerPositional(o.type) ? "Where it sits matters" : "Works anywhere", x + cardW / 2,
                           y + cardH - 12 - lift, fc::stickerPositional(o.type) ? pal::clubs : pal::muted);
        if (!(g.meta.album >> o.type & 1u))
            font::drawRight("NEW", x + cardW - 4, y + 4 - lift, pal::hearts);
        if (st.focused) widget::focusRing(r);
        std::vector<ui::TipLine> tip = widget::stickerLines(o.type, o.foil);
        tip.push_back({"Click to keep it.", pal::clubs});
        ui::tip(1800 + i, tip);
        if (st.clicked && fc::takeOffer(g, i)) {
            audio::play(audio::Buy, 1.0f, 1.2f);
            app.overlay = Overlay::None;
            app.saveSoon = true;
            return;
        }
        x += cardW + gap;
    }
    const int bw = 90;
    if (widget::button(1890, ui::Rect{cx - bw / 2, p.y + p.h - 28, bw, 20}, "Skip")) {
        fc::skipOffer(g);
        app.overlay = Overlay::None;
        app.saveSoon = true;
    } else if (g_in.back) {
        // Esc points at Skip; a second Esc or Enter confirms.
        if (ui::focused() == 1890) {
            fc::skipOffer(g);
            app.overlay = Overlay::None;
            app.saveSoon = true;
        } else {
            ui::setFocus(1890);
        }
    }
}

void albumMenu(App& app) {
    const fc::Meta& m = app.game.meta;
    const int cols = 10, cell = 38, rows = (fc::kStickerCount + cols - 1) / cols;
    const int w = cols * cell + 28;
    const PanelBox p = openPanel(app, w, 40 + rows * cell + 52, "Sticker album");
    const int cx = p.x + w / 2;
    int found = 0, foil = 0;
    for (int t = 0; t < fc::kStickerCount; ++t) {
        found += (m.album >> t) & 1u;
        foil += (m.albumFoil >> t) & 1u;
    }
    font::drawCentered(std::to_string(found) + " of " + std::to_string(fc::kStickerCount) + " found" + kDot +
                           std::to_string(foil) + " in foil",
                       cx, p.y + 27, pal::muted);
    ui::setDefaultFocus(1990);
    const int gx = p.x + 14, gy = p.y + 40;
    for (int t = 0; t < fc::kStickerCount; ++t) {
        const int x = gx + (t % cols) * cell, y = gy + (t / cols) * cell;
        const ui::Rect r{x + 2, y + 2, cell - 4, cell - 4};
        const ui::State st = ui::item(1900 + t, r);
        const bool have = (m.album >> t) & 1u, shiny = (m.albumFoil >> t) & 1u;
        art::box(r.x, r.y, r.w, r.h, st.hover || st.focused ? pal::paperHover : pal::paperShade, pal::paperShade);
        if (have) {
            widget::sticker(t, shiny, x + cell / 2 - 13, y + cell / 2 - 13, 3);
        } else {
            font::drawCentered("?", x + cell / 2 + 1, y + cell / 2 - 3, pal::muted);
        }
        if (st.focused) widget::focusRing(r);
        if (have) {
            std::vector<ui::TipLine> tip = widget::stickerLines(t, false);
            tip.push_back({shiny ? std::string("Foil found too!") : "Not found in foil yet.",
                           shiny ? pal::goldDark : pal::muted});
            ui::tip(1900 + t, tip);
        } else {
            ui::tip(1900 + t, {{"Not found yet", pal::ink},
                               {std::string(fc::rarityName(fc::stickerRarity(t))) + " sticker", pal::muted},
                               {"Keep one from a pack to add it.", pal::muted}});
        }
    }
    font::drawCentered("Stickers come off when a deck is sealed. The album keeps every kind you kept.", cx,
                       gy + rows * cell + 4, pal::muted);
    const int bw = 120;
    if (widget::button(1990, ui::Rect{cx - bw / 2, p.y + p.h - 28, bw, 20}, "Back", art::ButtonStyle::Gold)) goBack(app);
    else if (g_in.back) goBack(app);
}

} // namespace

void frame(App& app) {
    if (app.overlay == Overlay::None) return;
    ui::setLayer(kOverlayLayer);
    switch (app.overlay) {
    case Overlay::Pause: pauseMenu(app); break;
    case Overlay::Settings: settingsMenu(app); break;
    case Overlay::Help: helpMenu(app); break;
    case Overlay::ConfirmNew: confirmNewMenu(app); break;
    case Overlay::Win: winMenu(app); break;
    case Overlay::ConfirmSeal: confirmSealMenu(app); break;
    case Overlay::Workshop: workshopMenu(app); break;
    case Overlay::Collection: collectionMenu(app); break;
    case Overlay::Pack: packMenu(app); break;
    case Overlay::Album: albumMenu(app); break;
    default: break;
    }
    ui::setLayer(0);
}

} // namespace menus
