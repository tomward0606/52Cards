#include "menus.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../core/format.hpp"
#include "app.hpp"
#include "art.hpp"
#include "audio.hpp"
#include "font.hpp"
#include "input.hpp"
#include "palette.hpp"
#include "ui.hpp"
#include "widgets.hpp"

namespace {

constexpr float kPi = 3.14159265f;
constexpr int kPitch = 12;
constexpr int kSectionGap = 3;
constexpr int kRowW = fc::kCards * kPitch - 1 + (fc::kSuits - 1) * kSectionGap;
constexpr int kOverlayLayer = 10;

const char* const kStar = "\xE2\x98\x85";
const char* const kDot = " \xC2\xB7 ";

int rowSlotX(int rowX, int p) { return rowX + p * kPitch + (p / fc::kRanks) * kSectionGap; }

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

void TitleScreen::drawAttractRow(int rowX, int rowY) {
    const float flip = static_cast<float>(dealer_.timing().flip);
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        const int x = rowSlotX(rowX, p);
        switch (s.state) {
        case Dealer::SlotState::Empty:
        case Dealer::SlotState::Incoming: art::cardGhost(x, rowY, p); break;
        case Dealer::SlotState::Flipping: {
            const float k = std::clamp(s.t / std::max(flip, 0.001f), 0.0f, 1.0f);
            const int w = static_cast<int>(std::lround(std::fabs(std::cos(k * kPi)) * art::kCardW));
            if (w >= art::kCardW) {
                if (k >= 0.5f) art::cardFace(x, rowY, s.card);
                else art::cardBack(x, rowY);
            } else {
                art::cardNarrow(x, rowY, std::max(1, w), k >= 0.5f);
            }
            break;
        }
        case Dealer::SlotState::Up: art::cardFace(x, rowY, s.card); break;
        }
        if (s.revealed && s.card == p) art::cardGlow(x, rowY, pal::alpha(pal::gold, 0.6f + 0.4f * s.flash));
    }
    // Cards in flight slide in from just off the left edge of the screen.
    const Vector2 deck{-16.0f, static_cast<float>(rowY - 30)};
    for (const Dealer::Flyer& f : dealer_.flyers()) {
        const float k = std::clamp(f.t / std::max(f.dur, 0.001f), 0.0f, 1.0f);
        const float e = 1 - (1 - k) * (1 - k);
        const Vector2 b{static_cast<float>(rowSlotX(rowX, f.pos)), static_cast<float>(rowY)};
        const float x = deck.x + (b.x - deck.x) * e;
        const float y = deck.y + (b.y - deck.y) * e - std::sin(k * kPi) * 10;
        art::cardBack(static_cast<int>(x), static_cast<int>(y));
    }
}

void TitleScreen::frame(float dt) {
    const int W = app_.canvas.w, H = app_.canvas.h;
    ui::setLayer(0);

    // A demo deal keeps the table alive behind the menu (silent: this screen
    // only listens for the end of a deal).
    dealer_.update(dt, *this);
    if (!dealer_.busy()) {
        wait_ -= dt;
        if (wait_ <= 0) {
            fc::Levels lv{};
            for (int u = fc::kHearts; u <= fc::kSpades; ++u) lv[u] = 13;
            for (int u = fc::kJacks; u <= fc::kAces; ++u) lv[u] = 10;
            const fc::Arrangement at = fc::generateDeal(lv, rng_);
            deal_ = fc::scoreDeal(at);
            dealer_.start(at, fc::dealTiming(8), app_.settings.reducedMotion);
            wait_ = 99;
        }
    }

    // Background: sky with a strip of tablecloth for the demo row.
    art::skyband(0, 0, W, H, pal::sky, pal::skyLight);
    const int rowX = (W - kRowW) / 2;
    const int logoY = std::max(22, H / 2 - 150);
    const int rowY = logoY + 78;
    art::tablecloth(0, rowY - 26, W, 54);
    art::rect(0, rowY - 27, W, 1, pal::tableEdge);
    art::rect(0, rowY + 28, W, 2, pal::tableEdge);
    art::rect(0, rowY + 30, W, 2, pal::alpha(pal::ink, 0.18f));
    drawAttractRow(rowX, rowY);

    // Logo
    const int w52 = font::width("52", font::Huge), wCards = font::width("CARDS", font::Huge);
    const int lx = W / 2 - (w52 + 14 + wCards) / 2;
    font::drawOutline("52", lx + 2, logoY + 2, pal::alpha(pal::ink, 0.35f), pal::alpha(pal::ink, 0.35f), font::Huge);
    font::drawOutline("52", lx, logoY, pal::gold, pal::ink, font::Huge);
    font::drawOutline("CARDS", lx + w52 + 14 + 2, logoY + 2, pal::alpha(pal::ink, 0.35f), pal::alpha(pal::ink, 0.35f),
                      font::Huge);
    font::drawOutline("CARDS", lx + w52 + 14, logoY, pal::paper, pal::ink, font::Huge);
    font::drawCentered("Shuffle until every card falls into place.", W / 2, logoY + 36, pal::onSky);

    // Menu
    const int bw = 150, bh = 22, gap = 6;
    int by = rowY + 42;
    const int bx = W / 2 - bw / 2;
    const bool has = app_.hasSave;
    ui::setDefaultFocus(2000);
    if (has) {
        if (widget::button(2000, ui::Rect{bx, by, bw, bh}, "Continue", art::ButtonStyle::Gold)) app_.request = Request::Play;
        by += bh + gap;
        if (widget::button(2001, ui::Rect{bx, by, bw, bh}, "New game")) app_.openOverlay(Overlay::ConfirmNew);
    } else {
        if (widget::button(2000, ui::Rect{bx, by, bw, bh}, "Play", art::ButtonStyle::Gold)) app_.request = Request::NewGame;
    }
    by += bh + gap;
    if (widget::button(2002, ui::Rect{bx, by, bw, bh}, "How to play")) app_.openOverlay(Overlay::Help);
    by += bh + gap;
    if (widget::button(2003, ui::Rect{bx, by, bw, bh}, "Settings")) app_.openOverlay(Overlay::Settings);
    by += bh + gap;
    if (widget::button(2004, ui::Rect{bx, by, bw, bh}, "Quit")) app_.request = Request::Quit;

    if (app_.overlay == Overlay::None && g_in.back) {
        // Esc on the title does nothing drastic: it points at Quit, and a
        // second Esc or Enter confirms.
        if (ui::focused() == 2004) app_.request = Request::Quit;
        else ui::setFocus(2004);
    }

    // The saved game at a glance.
    if (has) {
        const fc::GameState& g = app_.game;
        const std::string s = "Deal " + fc::withCommas(g.stats.deals) + kDot + "best " +
                              std::to_string(g.stats.bestExact) + kStar + kDot + "odds " +
                              widget::oddsString(fc::perfectProbability(g.lv)) + kDot +
                              fc::durationText(g.stats.playSeconds) + " played";
        font::drawCentered(s, W / 2, by + bh + 14, pal::onSky);
        if (g.stats.perfectDecks > 0)
            font::drawCentered(std::string(kStar) + " Perfect deck found on deal " +
                                   fc::withCommas(g.firstPerfectDeal) + " " + kStar,
                               W / 2, by + bh + 26, pal::goldLight);
    }

    if (!has) {
        font::drawCentered("A deck can be ordered in 52! ways: about " +
                               widget::oddsString(fc::uniformPerfectProbability()).substr(5) + ".",
                           W / 2, by + bh + 16, pal::onSkyMuted);
        font::drawCentered("Upgrades will tilt the odds. How long until a perfect deal?", W / 2, by + bh + 27,
                           pal::onSkyMuted);
    }
    font::draw("v" FC_VERSION, 6, H - 12, pal::onSkyMuted);
    font::drawRight("Mouse, keyboard or gamepad", W - 6, H - 12, pal::onSkyMuted);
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
    if (app.overlay == Overlay::Settings || app.overlay == Overlay::Help) app.overlay = app.returnTo;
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
    const int n = 5, bw = 150, bh = 22, gap = 6;
    const PanelBox p = openPanel(app, 190, 40 + n * (bh + gap) + 6, "Paused");
    ui::setDefaultFocus(1000);
    const int bx = p.x + p.w / 2 - bw / 2;
    int by = p.y + 36;
    if (widget::button(1000, ui::Rect{bx, by, bw, bh}, "Resume", art::ButtonStyle::Gold)) app.overlay = Overlay::None;
    by += bh + gap;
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
    const int rows = 5, rowH = 19, w = 300;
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
        {"Deal the whole deck in its exact order: Hearts from 2 up to Ace, then Diamonds, Clubs and Spades. "
         "Each slot shows a faint ghost of the card that belongs there.",
         pal::ink2},
        {"", pal::ink},
        {std::string(kStar) + " Exact place: 10 points, times its place in a run of stars.", pal::ink},
        {"Right suit only: 1 point.  Right rank only: 3 points.", pal::ink},
        {"A whole suit exact in one deal: +400.", pal::ink},
        {"", pal::ink},
        {"Upgrades bias the shuffle. A suit upgrade helps all 13 cards of that suit; a court upgrade helps the "
         "J, Q, K or A of every suit and stacks with suits. Quick Hands deals faster and Auto-Deal keeps going "
         "for you. Hover anything to see the numbers.",
         pal::ink2},
        {"", pal::ink},
        {"Keys: Space shuffle, A auto-deal, 1-9 and 0 buy, Esc menu, F11 full screen.", pal::muted},
        {"Gamepad: X shuffle, Y auto-deal, A select, B back, Start menu.", pal::muted},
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
    font::drawCentered("Your points, upgrades and records", p.x + w / 2, p.y + 36, pal::ink2);
    font::drawCentered("will be erased. Settings are kept.", p.x + w / 2, p.y + 47, pal::ink2);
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
    const int w = 300;
    const PanelBox p = openPanel(app, w, 170, "");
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
    row("Odds of a perfect deal now", widget::oddsString(fc::perfectProbability(g.lv)), pal::ink);
    row("With no upgrades", widget::oddsString(fc::uniformPerfectProbability()), pal::ink);
    y += 3;
    font::drawCentered("By luck alone, at one shuffle a second,", cx, y, pal::muted);
    font::drawCentered("that takes about " + widget::waitString(1.0 / fc::uniformPerfectProbability()) + ".", cx,
                       y + 10, pal::muted);
    ui::setDefaultFocus(1400);
    const int bw = 120, by = p.y + p.h - 30;
    if (widget::button(1400, ui::Rect{cx - bw - 6, by, bw, 22}, "Keep shuffling", art::ButtonStyle::Gold))
        app.overlay = Overlay::None;
    if (widget::button(1401, ui::Rect{cx + 6, by, bw, 22}, "Title screen")) {
        app.overlay = Overlay::None;
        app.request = Request::Title;
    }
    if (g_in.back) app.overlay = Overlay::None;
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
    default: break;
    }
    ui::setLayer(0);
}

} // namespace menus
