#include "table.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../core/format.hpp"
#include "app.hpp"
#include "art.hpp"
#include "audio.hpp"
#include "font.hpp"
#include "input.hpp"
#include "palette.hpp"
#include "rlgl.h"
#include "scene.hpp"
#include "widgets.hpp"

namespace {

constexpr int kIdShuffle = 100;
constexpr int kIdAuto = 101;
constexpr int kIdMenu = 102;
constexpr int kIdFact = 103;
constexpr int kIdPack = 104;
constexpr int kIdThrow = 105;
constexpr int kIdPutBack = 106;
constexpr int kIdDeck = 107;
constexpr int kIdCat = 108;
constexpr int kIdUpgrade = 110;  // + upgrade index
constexpr int kIdSlot = 200;     // + slot, while placing a sticker
constexpr int kIdSticker = 300;  // + slot, a sticker on the table

constexpr float kPi = 3.14159265f;
constexpr float kFactSeconds = 24;
constexpr int kBand = 12;           // the notebook's ruled lines
constexpr int kEntryH = 2 * kBand;  // one upgrade in the notebook

// Writing in the mist: where a finger wipes the glass, the night shows through.
constexpr Color kWiped = pal::rgb(0x141830);
// The notebook: blue rules, a pink margin and a spiral binding.
constexpr Color kRule = pal::rgb(0xD3DCEB);
constexpr Color kMarginLine = pal::rgb(0xF0B3BE);

const char* const kSuitGlyph[4] = {"\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3", "\xE2\x99\xA0"};
const char* const kStar = "\xE2\x98\x85";
const char* const kArrow = " \xE2\x86\x92 ";
const char* const kTimes = "\xC3\x97";
const char* const kDot = " \xC2\xB7 ";

Color upgradeColor(int u) {
    if (fc::isSuitUpgrade(u)) return pal::suit(u);
    if (fc::isRankUpgrade(u)) return pal::goldDark;
    if (u == fc::kSpeed) return pal::speed;
    if (u == fc::kSort) return pal::goldDark;
    return pal::clubs;
}

// Number keys 1-9 and 0 buy upgrades 0-9 in order (0 is Tidy Piles); A is Auto-Deal.
std::string keyName(int u) {
    if (u == fc::kAuto) return "A";
    return u == 9 ? "0" : std::to_string(u + 1);
}

std::string fixed1(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    return b;
}

std::string pct(double p) { return fc::percentText(p); }

// The little sideways shake of a refused click, in pixels.
int wobble(float t) { return t > 0 ? static_cast<int>(std::lround(std::sin(t * 30.0f) * 2 * t)) : 0; }

// A sticker sits on the near left corner of its slot.
ui::Rect stickerSpot(int slot) {
    const ui::Rect r = scene::slotRect(slot);
    return ui::Rect{r.x - 3, r.y + r.h - 7, 9, 9};
}

} // namespace

TableScreen::TableScreen(App& app)
    : app_(app), dealRng_(app.seed), fxRng_(app.seed ^ 0x5EEDF00Dull), packRng_(app.seed ^ 0x57C4E25ull) {}

// ---------------------------------------------------------------- lifecycle

void TableScreen::enter() {
    dealer_.clearTable();
    fx_.clear();
    shown_ = false;
    liveGain_ = 0;
    liveExact_ = liveSuit_ = liveRank_ = liveRun_ = liveBestRun_ = 0;
    liveSection_.fill(0);
    autoTimer_ = -1;
    winTimer_ = -1;
    wantDeal_ = false;
    flash_.fill(0);
    denied_.fill(0);
    shimmer_.fill(0);
    firstSuitShown_ = false;
    rateBuckets_.fill(0);
    rate_ = 0;
    heldFrom_ = -1;
    wiggle_.fill(0);
    packDenied_ = placeDenied_ = throwArmed_ = 0;
    refresh();
    oddsLogShown_ = std::log10(std::max(odds_, 1e-300));

    // Each save tells its own stories: the comparisons follow its own seed.
    fc::GameState& g = app_.game;
    if (g.meta.factSeed == 0) g.meta.factSeed = (app_.seed * 0x9E3779B97F4A7C15ull) | 1;
    facts_.reseed(g.meta.factSeed ^ (static_cast<uint64_t>(g.stats.deals + g.meta.deals) * 0xD1B54A32D192ED03ull));
    nextFact();
    // A pack was open when the game was saved: show it again.
    if (!g.offer.empty() && fc::heldSticker(g) < 0) app_.openOverlay(Overlay::Pack);
}

void TableScreen::nextFact() {
    // Try a few: a line has to fit in the mist under the odds.
    for (int tries = 0; tries < 8; ++tries) {
        fact_ = facts_.next(odds_, cycleSeconds());
        factLines_ = font::wrap(fact_.text, factW_);
        if (static_cast<int>(factLines_.size()) <= factRows_) break;
    }
    if (static_cast<int>(factLines_.size()) > factRows_) factLines_.resize(static_cast<size_t>(factRows_));
    fc::markFactSeen(app_.game.meta, fact_.factId);
    factOdds_ = odds_;
    factTimer_ = kFactSeconds;
    factAge_ = 0;
}

void TableScreen::settle() { dealer_.finishNow(*this); }

void TableScreen::celebrateSeal(int seals) {
    const double oddsBefore = oddsLogShown_;
    enter();
    oddsLogShown_ = oddsBefore;  // the odds readout slides back to 1 in 8.07x10^67
    audio::play(audio::SuitDone);
    fx_.confetti(L.sceneW, 90, fxRng_);
    fx_.kick(2.0f);
    fx_.showBanner("DECK SEALED", "+" + std::to_string(seals) + " Seals. A fresh deck awaits.", pal::gold, 3.0f);
    wake(scene::CatMood::Cheer, "Sat up to see the deck sealed.");
}

void TableScreen::refresh() {
    dealOdds_ = fc::dealOdds(app_.game);
    odds_ = fc::perfectProbability(dealOdds_);
    expect_ = expectFor(app_.game.lv);
    nextValid_.fill(false);
    previewSlot_ = -2;
}

TableScreen::Expect TableScreen::expectFor(const fc::Levels& lv) const {
    // A fixed seed keeps the numbers steady from one look to the next, and
    // using the same seed for "now" and "next" makes the difference reliable.
    fc::Rng rng(12345);
    const fc::DealOdds odds = fc::dealOdds(app_.game, lv);
    const fc::ScoreContext ctx = fc::scoreContext(app_.game);
    constexpr int kDeals = 1500;
    Expect e;
    for (int i = 0; i < kDeals; ++i) {
        const fc::DealResult d = fc::scoreDeal(fc::generateDeal(odds, rng), ctx);
        e.exact += d.exact;
        e.points += d.total;
    }
    e.exact /= kDeals;
    e.points /= kDeals;
    return e;
}

const TableScreen::Expect& TableScreen::nextExpect(int u) {
    if (!nextValid_[u]) {
        fc::Levels lv = app_.game.lv;
        if (lv[u] < fc::levelCap(app_.game, u)) ++lv[u];
        next_[u] = expectFor(lv);
        nextValid_[u] = true;
    }
    return next_[u];
}

double TableScreen::cycleSeconds() const {
    const fc::DealTiming t = fc::dealTiming(app_.game.lv[fc::kSpeed]);
    return t.dealSeconds() + (app_.game.autoDeal ? t.autoPause * fc::stickerPauseFactor(app_.game) : 1.0);
}

// ---------------------------------------------------------------- update

void TableScreen::computeLayout() {
    L.W = app_.canvas.w;
    L.H = app_.canvas.h;
    L.sideW = scene::kSidebarW;
    L.sceneW = L.W - L.sideW;
    L.sideX = L.sceneW;
    scene::layout(L.sceneW, L.H);
    L.frontY = scene::frontY();

    // In front of the cards: the deck, the buttons beside it, then the
    // last deal's score and a hint.
    const ui::Rect deck = scene::deckRect();
    const int bx = deck.x + deck.w + 12;
    L.shuffle = {bx, L.frontY + 8, 100, 24};
    L.autoSw = {bx, L.frontY + 36, 100, 14};
    L.pack = {bx, L.frontY + 54, 100, 14};
    L.sumX = bx + 112;
    L.sumY = L.frontY + 6;
    L.sumW = L.sceneW - 8 - L.sumX;

    // The notebook's page, and the menu button in its top corner.
    L.page = {L.sideX + 8, 4, L.sideW - 12, L.H - 8};
    L.menu = {L.page.x + L.page.w - 21, L.page.y + 4, 17, 17};

    L.fog = scene::mistRect();
    const int w = L.fog.w - 16;
    const int rows = std::clamp((L.fog.h - 49) / 9, 1, 3);
    if (w != factW_ || rows != factRows_) {
        factW_ = w;
        factRows_ = rows;
        factLines_ = font::wrap(fact_.text, factW_);
        if (static_cast<int>(factLines_.size()) > factRows_) factLines_.resize(static_cast<size_t>(factRows_));
    }
}

void TableScreen::handleKeys() {
    if (app_.overlay != Overlay::None) return;
    fc::GameState& g = app_.game;
    const bool holding = fc::heldSticker(g) >= 0;
    if (holding && g_in.pause && heldFrom_ >= 0) {
        // Esc while moving a sticker puts it back where it was.
        g_in.pause = g_in.back = false;
        placeAt(heldFrom_);
        return;
    }
    if (g_in.pause) {
        g_in.pause = g_in.back = false;
        audio::play(audio::Click);
        app_.openOverlay(Overlay::Pause);
        // Opened with a key or the Start button: show the focus at once, on
        // the menu's default item (Resume), so arrows move straight on.
        ui::setFocus(0);
        return;
    }
    if (g_in.shuffle) {
        if (!dealer_.busy()) wantDeal_ = true;
    }
    if (holding) return;  // place the sticker first
    if (g_in.stickers) openPack();
    if (g_in.autoToggle) {
        if (app_.game.lv[fc::kAuto] > 0) setAuto(!app_.game.autoDeal);
        else tryBuy(fc::kAuto);
    }
    if (g_in.buyKey >= 0 && g_in.buyKey < fc::kUpgradeCount) {
        const int u = g_in.buyKey;
        if (u == fc::kAuto && app_.game.lv[u] > 0) setAuto(!app_.game.autoDeal);
        else tryBuy(u);
    }
}

void TableScreen::update(float dt) {
    sceneT_ += dt;  // the rain and the cat carry on behind menus
    cat_.still = app_.settings.reducedMotion;
    cat_.update(dt);
    if (app_.overlay != Overlay::None) return;  // menus pause the game
    fc::GameState& g = app_.game;
    g.stats.playSeconds += dt;

    dealer_.update(dt, *this);
    fx_.reducedMotion = app_.settings.reducedMotion;
    fx_.shakeEnabled = app_.settings.shake;
    fx_.update(dt);

    for (float& f : flash_) f = std::max(0.0f, f - dt * 2.5f);
    for (float& f : denied_) f = std::max(0.0f, f - dt * 3.0f);
    for (float& f : shimmer_) f = std::max(0.0f, f - dt * 1.6f);
    for (float& f : wiggle_) f = std::max(0.0f, f - dt * 2.5f);
    packDenied_ = std::max(0.0f, packDenied_ - dt * 3.0f);
    placeDenied_ = std::max(0.0f, placeDenied_ - dt * 3.0f);
    throwArmed_ = std::max(0.0f, throwArmed_ - dt);
    // A new comparison every so often, and as soon as the odds have moved.
    factTimer_ -= dt;
    factAge_ += dt;
    const bool oddsMoved = std::fabs(std::log10(std::max(odds_, 1e-300)) - std::log10(std::max(factOdds_, 1e-300))) > 0.3;
    if (factTimer_ <= 0 || (oddsMoved && factAge_ > 1.5f)) nextFact();
    gainBump_ = std::max(0.0f, gainBump_ - dt * 8.0f);

    // The odds readout glides to its new value so an upgrade is felt.
    const double target = std::log10(std::max(odds_, 1e-300));
    oddsLogShown_ += (target - oddsLogShown_) * std::min(1.0, dt * 5.0);
    if (std::fabs(target - oddsLogShown_) < 0.01) oddsLogShown_ = target;

    rateClock_ += dt;
    while (rateClock_ >= 1.0f) {
        rateClock_ -= 1.0f;
        rateIndex_ = (rateIndex_ + 1) % static_cast<int>(rateBuckets_.size());
        rateBuckets_[rateIndex_] = 0;
        double sum = 0;
        for (double b : rateBuckets_) sum += b;
        rate_ = sum / static_cast<double>(rateBuckets_.size());
    }

    if (winTimer_ >= 0) {
        winTimer_ -= dt;
        if (winTimer_ < 0) {
            app_.openOverlay(Overlay::Win);
            app_.saveSoon = true;
        }
    }

    // Auto-deal: a short breather after each deal, then go again.
    if (g.autoDeal && !dealer_.busy() && winTimer_ < 0) {
        if (autoTimer_ < 0)
            autoTimer_ = static_cast<float>(fc::dealTiming(g.lv[fc::kSpeed]).autoPause * fc::stickerPauseFactor(g));
        autoTimer_ -= dt;
        if (autoTimer_ <= 0) {
            autoTimer_ = -1;
            wantDeal_ = true;
        }
    } else if (!g.autoDeal) {
        autoTimer_ = -1;
    }
}

void TableScreen::startDeal() {
    if (dealer_.busy()) return;
    fc::GameState& g = app_.game;
    fc::Arrangement at = fc::generateDeal(dealOdds_, dealRng_);
    if (forcePerfect_) {
        for (int p = 0; p < fc::kCards; ++p) at[p] = static_cast<int8_t>(p);
        forcePerfect_ = false;
    }
    deal_ = fc::scoreDeal(at, fc::scoreContext(g, !app_.scripted && !IsWindowFocused()));
    shown_ = true;
    liveGain_ = 0;
    liveExact_ = liveSuit_ = liveRank_ = liveRun_ = liveBestRun_ = 0;
    liveSection_.fill(0);
    bestBefore_ = g.stats.bestExact;
    bestRunBefore_ = g.stats.bestCombo;
    autoTimer_ = -1;
    dealer_.start(at, fc::dealTiming(g.lv[fc::kSpeed]), app_.settings.reducedMotion);
}

void TableScreen::tryBuy(int u) {
    fc::GameState& g = app_.game;
    if (fc::isMaxed(g, u) || !fc::canAfford(g, u)) {
        audio::play(audio::Denied);
        denied_[u] = 1.0f;
        return;
    }
    const double before = odds_;
    fc::purchase(g, u);
    audio::play(audio::Buy, 1.0f, 1.0f + 0.02f * static_cast<float>(std::min(g.lv[u], 15)));
    flash_[u] = 1.0f;
    refresh();
    app_.saveSoon = true;

    // Show what the upgrade touched: the cards it helps shimmer.
    for (int p = 0; p < fc::kCards; ++p) {
        const bool hit = (fc::isSuitUpgrade(u) && fc::suitOf(p) == u) ||
                         (fc::isRankUpgrade(u) && fc::rankOf(p) == fc::rankForUpgrade(u)) || u == fc::kSort;
        if (hit) shimmer_[p] = 1.0f;
    }
    // And how much closer the perfect deck is.
    if (odds_ > before * 1.05 && before > 0) {
        const double factor = odds_ / before;
        std::string text = factor >= 1000 ? kTimes + fc::shortNumber(factor) : kTimes + fixed1(factor);
        fx_.pop(static_cast<float>(L.fog.x + L.fog.w - 40), static_cast<float>(L.fog.y + 30), text + " odds",
                pal::goldLight, pal::ink, font::Body, 1.4f, 10);
    }
    if (u == fc::kAuto) {
        g.autoDeal = true;
        fx_.pop(static_cast<float>(L.autoSw.cx()), static_cast<float>(L.autoSw.y), "Auto-Deal on!", pal::white,
                pal::ink);
    }
}

void TableScreen::setAuto(bool on) {
    fc::GameState& g = app_.game;
    if (g.lv[fc::kAuto] == 0) return;
    g.autoDeal = on;
    autoTimer_ = -1;
    audio::play(audio::Toggle, 1.0f, on ? 1.15f : 0.9f);
    app_.saveSoon = true;
}

// ---------------------------------------------------------------- dealer events

void TableScreen::onGather() { audio::play(audio::Gather, 0.8f); }

void TableScreen::onRiffle() { audio::play(audio::Riffle, 0.9f); }

void TableScreen::onLaunch(int) {
    audio::play(audio::Deal, 0.45f, fxRng_.range(0.94f, 1.08f));
}

void TableScreen::onLand(int pos) {
    audio::play(audio::Land, 0.35f, fxRng_.range(0.9f, 1.1f));
    if (dealer_.timing().interval >= 0.03) {
        const ui::Rect r = scene::slotRect(pos);
        fx_.dust(static_cast<float>(r.cx()), static_cast<float>(r.y + r.h), fxRng_);
    }
}

void TableScreen::onReveal(int pos) {
    fc::GameState& g = app_.game;
    const fc::CardResult& r = deal_.cards[pos];
    fc::creditCard(g, r);
    const double gain = r.points + r.bonus;
    liveGain_ += gain;
    rateBuckets_[rateIndex_] += gain;
    if (gain > 0) gainBump_ = 1.0f;

    const ui::Rect sr = scene::slotRect(pos);
    const float x = static_cast<float>(sr.cx());
    const float y = static_cast<float>(sr.y - 2);
    // At high speed one number per card turns into a smear, so fast deals
    // show one total per run of stars instead.
    const double interval = dealer_.timing().interval;
    const bool fast = interval < 0.04;
    switch (r.match) {
    case fc::kExact: {
        ++liveExact_;
        ++liveSection_[fc::suitOf(pos)];
        liveRun_ = r.combo;
        liveBestRun_ = std::max(liveBestRun_, liveRun_);
        audio::playExact(r.combo);
        fx_.sparkle(x, y + 8, 3 + std::min<int>(r.combo, 9), pal::gold, fxRng_);
        if (!fast) {
            fx_.pop(x, y - 2, "+" + fc::wholeNumber(r.points), pal::gold, pal::ink);
        } else {
            const bool runEnds = pos == fc::kCards - 1 || deal_.cards[pos + 1].match != fc::kExact;
            if (runEnds && r.combo >= 3) {
                double total = 0;
                for (int q = pos - r.combo + 1; q <= pos; ++q) total += deal_.cards[q].points;
                // Over the middle of the run, or of its part on this row.
                const int first = std::max(pos - r.combo + 1, scene::rowOf(pos) * fc::kRanks);
                const float mid = static_cast<float>(scene::slotRect(first).cx() + sr.cx()) * 0.5f;
                fx_.pop(mid, y - 2, "+" + fc::wholeNumber(total), pal::gold, pal::ink,
                        font::Body, 1.1f, 12);
            }
        }
        break;
    }
    case fc::kSuitMatch:
        ++liveSuit_;
        liveRun_ = 0;
        audio::play(audio::SuitHit, 0.6f);
        if (interval >= 0.1)
            fx_.pop(x, y, "+" + fc::wholeNumber(r.points), pal::suitLight(fc::suitOf(pos)), pal::ink,
                    font::Body, 0.6f, 8);
        break;
    case fc::kRankMatch:
        ++liveRank_;
        liveRun_ = 0;
        audio::play(audio::RankHit, 0.7f);
        if (interval >= 0.1)
            fx_.pop(x, y, "+" + fc::wholeNumber(r.points), pal::white, pal::ink, font::Body, 0.6f,
                    8);
        break;
    default:
        liveRun_ = 0;
        audio::play(audio::Flip, 0.5f);
        break;
    }

    // Stickers that just did something give a little hop.
    {
        const int si = fc::stickerAt(g, pos);
        const int eff = fc::effectiveSticker(g, si);
        if (si >= 0 && r.match == fc::kExact && fc::stickerPositional(g.stickers[static_cast<size_t>(si)].type))
            wiggle_[pos] = std::max(wiggle_[pos], 0.7f);
        if (eff == fc::kSpotlight && r.match == fc::kExact) {
            wiggle_[pos] = 1;
            fx_.pop(x, y - 10, kTimes + std::string("10"), pal::goldLight, pal::ink, font::Body, 1.0f, 12);
        }
        if (eff == fc::kBookmark && r.match != fc::kExact && pos > 0 && deal_.cards[pos - 1].match == fc::kExact) {
            wiggle_[pos] = 1;
            fx_.pop(x, y - 10, "run kept", pal::white, pal::ink, font::Body, 1.0f, 12);
        }
        if (pos > 0 && r.match == fc::kExact && deal_.cards[pos - 1].match == fc::kExact &&
            fc::effectiveSticker(g, fc::stickerAt(g, pos - 1)) == fc::kPair) {
            wiggle_[pos - 1] = 1;
            const float px = scene::rowOf(pos - 1) == scene::rowOf(pos)
                                 ? static_cast<float>(scene::slotRect(pos - 1).cx() + sr.cx()) * 0.5f
                                 : x;
            fx_.pop(px, y - 10, kTimes + std::string("3"), pal::goldLight, pal::ink, font::Body, 1.0f, 12);
        }
        if (fc::rankOf(pos) == 5 && r.points > 0) wiggleType(fc::kLuckySevens);
        const int dealt = deal_.at[pos];
        if (r.match != fc::kExact && (dealt == pos - 1 || dealt == pos + 1)) wiggleType(fc::kNearMiss);
        if (r.completesSuit && liveSection_[fc::suitOf(pos)] < fc::kRanks) wiggleType(fc::kTwelve);
    }

    if (r.completesSuit) {
        const int s = fc::suitOf(pos);
        const ui::Rect mid = scene::slotRect(s * fc::kRanks + 6);
        const float cx = static_cast<float>(mid.cx());
        dealer_.bounce(s * fc::kRanks, (s + 1) * fc::kRanks, 0.025f);
        for (int i = 0; i < 4; ++i) {
            const ui::Rect c = scene::slotRect(s * fc::kRanks + 1 + i * 3 + (i > 1 ? 1 : 0));
            fx_.sparkle(static_cast<float>(c.cx()), static_cast<float>(c.cy()), 8, pal::suitLight(s), fxRng_, 60);
        }
        // The very first full suit gets the big announcement; after that a
        // bonus number over the row is enough.
        if (g.stats.suitsCompleted == 0 && !firstSuitShown_) {
            firstSuitShown_ = true;
            audio::play(audio::SuitDone);
            fx_.showBanner(std::string(kSuitGlyph[s]) + " " + fc::suitName(s) + " complete!",
                           "Your first full suit: +" + fc::wholeNumber(r.bonus) + " bonus",
                           pal::suitLight(s), 2.4f);
            fx_.kick(2.0f);
            wake(scene::CatMood::Peek, "Woke up to see a whole suit.");
        } else {
            audio::play(audio::SuitDone, 0.55f);
            wake(scene::CatMood::Stir, "");
            fx_.pop(cx, static_cast<float>(mid.y - 12),
                    std::string(kSuitGlyph[s]) + " +" + fc::wholeNumber(r.bonus), pal::goldLight,
                    pal::ink, font::Big, 1.2f, 10);
        }
    }
}

void TableScreen::onFinish() {
    fc::GameState& g = app_.game;
    fc::recordDealStats(g, deal_);

    // Deal-wide sticker bonuses, paid now that every card is known.
    // They float up at the right of the last deal's score.
    float by = static_cast<float>(L.sumY + 4);
    for (const fc::DealBonus& b : deal_.bonuses) {
        fc::creditBonus(g, b.points);
        liveGain_ += b.points;
        rateBuckets_[rateIndex_] += b.points;
        gainBump_ = 1.0f;
        int type = fc::kPiggyBank;
        std::string what;
        char f[16];
        std::snprintf(f, sizeof f, "%g", std::round(b.factor * 100) / 100);
        switch (b.kind) {
        case fc::kBonusRainbow: type = fc::kRainbow; break;
        case fc::kBonusRoyal: type = fc::kRoyalCourt; break;
        case fc::kBonusClose: type = fc::kSoClose; break;
        default: break;
        }
        what = std::string(fc::stickerName(type)) + (b.kind == fc::kBonusPiggy ? "" : std::string(" ") + kTimes + f);
        wiggleType(type);
        const std::string text = what + "  +" + fc::shortNumber(b.points);
        fx_.pop(static_cast<float>(L.sumX + L.sumW - font::width(text) / 2 - 2), by, text, pal::goldLight, pal::ink,
                font::Body, 2.2f, 6);
        by += 10;
        audio::play(audio::Exact, 0.6f, 1.3f);
    }

    // Glass may break.
    std::vector<int> glassSlots;
    for (int i = 0; i < static_cast<int>(g.stickers.size()); ++i)
        if (g.stickers[static_cast<size_t>(i)].slot >= 0 && fc::effectiveSticker(g, i) == fc::kGlass)
            glassSlots.push_back(g.stickers[static_cast<size_t>(i)].slot);
    if (!fc::afterDeal(g, packRng_).empty()) {
        for (int slot : glassSlots)
            if (fc::stickerAt(g, slot) < 0) {
                const ui::Rect gr = scene::slotRect(slot);
                fx_.sparkle(static_cast<float>(gr.cx()), static_cast<float>(gr.cy()), 10, pal::white, fxRng_, 50);
                fx_.pop(static_cast<float>(gr.cx()), static_cast<float>(gr.y - 6), "Glass broke!", pal::white, pal::ink,
                        font::Body, 1.6f, 10);
            }
        audio::play(audio::Denied, 0.8f, 1.4f);
        refresh();
        app_.saveSoon = true;
    }

    // Found packs.
    const bool found = g.packsFoundNew != 0;
    if (found) {
        static const char* const kWhy[fc::kFoundCount] = {"your first full suit", "a run of 20", "a run of 30",
                                                          "a run of 40", "a perfect deck"};
        int n = 0, which = 0;
        for (int k = 0; k < fc::kFoundCount; ++k)
            if ((g.packsFoundNew >> k) & 1u) {
                ++n;
                which = k;
            }
        const std::string text = n == 1 ? std::string("Sticker pack found: ") + kWhy[which]
                                        : "+" + std::to_string(n) + " sticker packs found!";
        fx_.pop(static_cast<float>(L.pack.x + font::width(text) / 2), static_cast<float>(L.pack.y - 4), text,
                pal::goldLight, pal::ink, font::Body, 2.6f, 4);
        fx_.sparkle(static_cast<float>(L.pack.cx()), static_cast<float>(L.pack.cy()), 12, pal::goldLight, fxRng_, 50);
        audio::play(audio::Buy, 0.9f, 1.25f);
        g.packsFoundNew = 0;
        app_.saveSoon = true;
    }

    const bool newBest = deal_.exact > bestBefore_ && g.stats.deals > 1 && !deal_.perfect;
    const bool newRun = deal_.bestCombo > bestRunBefore_ && g.stats.deals > 1 && !deal_.perfect;
    if (newBest) {
        const int gw = font::width("+" + fc::wholeNumber(liveGain_), font::Big);
        fx_.pop(static_cast<float>(L.sumX + gw + 60), static_cast<float>(L.sumY + 14),
                "New best: " + std::to_string(deal_.exact) + " " + kStar, pal::goldLight, pal::ink, font::Body, 1.8f, 8);
        audio::play(audio::Toggle, 0.8f, 1.5f);
    }
    if (deal_.perfect) {
        audio::play(audio::Perfect);
        fx_.confetti(L.sceneW, 180, fxRng_);
        fx_.kick(3.0f);
        fx_.showBanner("PERFECT DECK!", "Every card in its place", pal::gold, 3.5f);
        dealer_.bounce(0, fc::kCards, 0.018f);
        autoTimer_ = 4.5f;  // let it sink in before auto-deal carries on
        app_.saveSoon = true;
        if (g.firstPerfectDeal == g.stats.deals) winTimer_ = 3.0f;
    }

    // Mochi wakes for the good ones; the biggest reason wins.
    if (deal_.perfect) wake(scene::CatMood::Cheer, "Sat up for a perfect deck!");
    else if (newBest) wake(scene::CatMood::Peek, "Woke up for your best deal yet.");
    else if (newRun) wake(scene::CatMood::Peek, "Woke up for your longest run yet.");
    else if (found) wake(scene::CatMood::Peek, "Heard a sticker pack rustle.");
}

void TableScreen::wake(scene::CatMood m, const char* why) {
    if (cat_.react(m, why) && cat_.mood != scene::CatMood::Stir) audio::play(audio::Mrrp, 0.7f);
}

// ---------------------------------------------------------------- geometry

ui::Rect TableScreen::slotHit(int p) const {
    const ui::Rect r = scene::slotRect(p);
    return ui::Rect{r.x - 2, r.y - 2, r.w + 4, r.h + 6};
}

// ---------------------------------------------------------------- frame

void TableScreen::frame(float dt) {
    computeLayout();
    handleKeys();
    update(dt);
    if (wantDeal_ && app_.overlay == Overlay::None) {
        wantDeal_ = false;
        startDeal();
    }

    ui::setLayer(0);
    ui::setDefaultFocus(kIdShuffle);

    // The room: the window with the odds written in its mist, then the table
    // and what lives on it.
    const bool still = app_.settings.reducedMotion;
    scene::drawWindow(sceneT_, still);
    drawOdds();
    scene::drawWindowFrame(sceneT_, still);
    scene::drawTable();
    scene::drawProps(sceneT_, still, cat_);
    drawCat();

    const Vector2 shake = fx_.shakeOffset(fxRng_);
    rlPushMatrix();
    rlTranslatef(shake.x, shake.y, 0);
    drawRow();
    drawDeck();
    drawFlyers();
    fx_.draw();
    rlPopMatrix();

    drawControls();
    drawPackButton();
    drawSummary();  // or, with a sticker in hand, the strip for placing it
    drawPanels();
    drawTopBar();
    const int bannerY = (scene::slotRect(fc::kRanks + 6).cy() + scene::slotRect(2 * fc::kRanks + 6).cy()) / 2;
    fx_.drawBanner(L.sceneW / 2, bannerY);
}

// ---------------------------------------------------------------- the table

void TableScreen::drawRow() {
    const fc::GameState& g = app_.game;
    const float flip = std::max(0.001f, static_cast<float>(dealer_.timing().flip));
    const bool still = app_.settings.reducedMotion;

    // Each row is one suit, in order. A tag on its left counts this deal's
    // exact cards in it.
    for (int s = 0; s < fc::kSuits; ++s) {
        const ui::Rect first = scene::slotRect(s * fc::kRanks);
        const int n = shown_ ? liveSection_[s] : 0;
        const bool done = n == fc::kRanks;
        const std::string num = std::to_string(n);
        const int w = 13 + font::width(num), h = 11;
        const int x = first.x - 5 - w, y = first.cy() - h / 2;
        art::rect(x + 1, y + 1, w, h, pal::alpha(pal::ink, 0.4f));
        art::box(x, y, w, h, done ? pal::goldLight : pal::paper, pal::ink);
        art::pip(s, x + 3, y + 2, pal::suit(s));
        font::draw(num, x + 11, y + 2, done ? pal::ink : pal::ink2);
        ui::tipArea(ui::Rect{x, y, w, h}, {{std::string(kSuitGlyph[s]) + " " + fc::suitName(s), pal::suit(s)},
                                           {"This row is the " + std::string(fc::suitName(s)) + ", from 2 up to Ace.", pal::ink2},
                                           {std::to_string(n) + " of 13 in their exact place this deal.", pal::muted}});
    }

    int hovered = -1;
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        const ui::Rect r = scene::slotRect(p);
        int dy = 0;
        if (s.bounce >= 0 && s.bounce <= 0.35f && !still)
            dy = -static_cast<int>(std::lround(std::sin(kPi * s.bounce / 0.35f) * 4));
        if (s.state == Dealer::SlotState::Up) scene::drawRest(s.card, true, p, dy);
        else if (s.state != Dealer::SlotState::Flipping) scene::drawGhost(p);

        // How it scored: a gold ring and a star for the exact place, a
        // fainter ring for the right suit or rank.
        if (s.revealed && shown_ && s.state == Dealer::SlotState::Up) {
            const fc::Match m = deal_.cards[p].match;
            const int y = r.y + dy;
            if (m == fc::kExact) {
                art::frame(r.x - 1, y - 1, r.w + 2, r.h + 2, pal::alpha(pal::gold, 0.8f + 0.2f * s.flash));
                if (s.flash > 0) art::frame(r.x - 2, y - 2, r.w + 4, r.h + 4, pal::alpha(pal::goldLight, s.flash));
                art::star(r.x + r.w - 4, y - 3);
            } else if (m == fc::kSuitMatch || m == fc::kRankMatch) {
                const Color c = m == fc::kSuitMatch ? pal::suitLight(fc::suitOf(p)) : pal::white;
                art::frame(r.x - 1, y - 1, r.w + 2, r.h + 2, pal::alpha(c, 0.3f + 0.7f * s.flash));
            }
        }

        // Lock meter: how likely this card is to snap into place.
        const double lock = dealOdds_.lock[p];
        const int fill = static_cast<int>(std::lround(lock * r.w));
        const int by = r.y + r.h + 2;
        art::rect(r.x, by, r.w, 2, pal::alpha(pal::ink, 0.5f));
        Color bar = pal::suitLight(fc::suitOf(p));
        if (shimmer_[p] > 0) bar = pal::mix(bar, pal::white, shimmer_[p]);
        art::rect(r.x, by, fill, 2, bar);
        if (previewSlot_ >= 0 && fc::heldSticker(g) >= 0) {
            // Where the sticker in hand would go: what it changes.
            const double after = previewOdds_.lock[p];
            const int fillAfter = static_cast<int>(std::lround(after * r.w));
            if (after > lock + 1e-9) art::rect(r.x + fill, by, std::max(1, fillAfter - fill), 2, pal::rgb(0x7FF2A8));
            else if (after < lock - 1e-9) art::rect(r.x + fillAfter, by, std::max(1, fill - fillAfter), 2, pal::hearts);
        }
        if (shimmer_[p] > 0.5f) art::rect(r.x, by - 1, r.w, 1, pal::alpha(pal::white, (shimmer_[p] - 0.5f) * 2));

        if (ui::mouseOver(slotHit(p))) hovered = p;
    }

    // Cards turning over rise above their neighbours.
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        if (s.state == Dealer::SlotState::Flipping) scene::drawPose(s.card, scene::flipPose(p, s.t / flip));
    }

    const int overSticker = [&] {
        for (const fc::PlacedSticker& st : g.stickers)
            if (st.slot >= 0 && ui::mouseOver(stickerSpot(st.slot))) return st.slot;
        return -1;
    }();
    if (overSticker >= 0) hovered = -1;  // the sticker shows its own tooltip
    drawStickers();

    if (hovered >= 0) {
        const ui::Rect r = scene::slotRect(hovered);
        art::frame(r.x - 2, r.y - 2, r.w + 4, r.h + 4, pal::alpha(pal::white, 0.9f));
        slotTip(hovered);
    }
}

void TableScreen::drawDeck() {
    const int n = dealer_.inDeck();
    const bool busy = dealer_.busy();
    const bool riffling = dealer_.phase() == Dealer::Phase::Riffle && !app_.settings.reducedMotion;
    scene::drawDeck(n, dealer_.phaseProgress(), riffling);
    const ui::Rect d = scene::deckRect();
    font::drawCentered(std::to_string(n), d.cx(), d.y + d.h + 4, n > 0 ? pal::onSky : pal::onSkyMuted);

    // The deck deals too, when clicked.
    const ui::State st = ui::item(kIdDeck, ui::Rect{d.x - 2, d.y - 8, d.w + 4, d.h + 10}, true, false);
    if (st.clicked) {
        if (!busy) wantDeal_ = true;
        else audio::play(audio::Denied, 0.6f);
    }
    if (st.hover && !busy && n > 0) {
        const int th = std::clamp((n + 7) / 8, 1, 7);
        art::frame(d.x - 1, d.y - th - 1, d.w + 2, d.h + 2, pal::alpha(pal::goldLight, 0.9f));
    }
    ui::tip(kIdDeck, {{"The deck", pal::ink},
                      {n > 0 ? std::to_string(n) + " cards. Click to shuffle and deal." : "Every card is on the table.",
                       pal::ink2}});
}

void TableScreen::drawFlyers() {
    // Cards tossed from the deck spin a little and float down onto their
    // slots; when the table is cleared they turn over and are swept home.
    const int n = dealer_.inDeck();
    for (const Dealer::Flyer& f : dealer_.flyers()) scene::drawPose(f.card, scene::flightPose(f, n));
}

void TableScreen::drawCat() {
    // Mochi sleeps through most deals, wakes for the good ones and likes a stroke.
    const ui::State st = ui::item(kIdCat, scene::catRect(), true, false);
    if (st.clicked && cat_.pet()) audio::play(audio::Purr, 0.9f);
    ui::tip(kIdCat, {{"Mochi", pal::ink}, {cat_.tip(), pal::ink2}});
}

void TableScreen::drawControls() {
    const fc::GameState& g = app_.game;
    const bool busy = dealer_.busy();

    // SHUFFLE stays focusable while dealing so keyboard focus doesn't jump.
    const ui::State st = ui::item(kIdShuffle, L.shuffle);
    if (st.clicked) {
        if (!busy) wantDeal_ = true;
        else audio::play(audio::Denied, 0.6f);
    }
    const ui::Rect& r = L.shuffle;
    const int off = art::button(r.x, r.y, r.w, r.h, busy ? art::ButtonStyle::Disabled : art::ButtonStyle::Gold,
                                st.hover || st.focused, st.down && !busy);
    if (busy) {
        const float p = dealer_.dealProgress();
        art::rect(r.x + 2, r.y + r.h - 5, static_cast<int>((r.w - 4) * p), 2, pal::gold);
        font::drawCentered("DEALING", r.cx(), r.y + 5, pal::disabledText, font::Big);
    } else {
        font::drawCentered("SHUFFLE", r.cx(), r.y + 5 + off, pal::ink, font::Big);
        if (g.autoDeal && autoTimer_ >= 0) {
            const float pause =
                static_cast<float>(fc::dealTiming(g.lv[fc::kSpeed]).autoPause * fc::stickerPauseFactor(g));
            const float p = 1.0f - std::clamp(autoTimer_ / std::max(pause, 0.01f), 0.0f, 1.0f);
            art::rect(r.x + 2, r.y + r.h - 4 + off, static_cast<int>((r.w - 4) * p), 1, pal::goldDark);
        }
    }
    if (st.focused) widget::focusRing(r);
    {
        const fc::DealTiming t = fc::dealTiming(g.lv[fc::kSpeed]);
        ui::tip(kIdShuffle, {{"Shuffle and deal", pal::ink},
                             {"Deals all 52 cards. Each one that lands in its exact place scores.", pal::ink2},
                             {"", pal::ink},
                             {"A deal takes " + fc::secondsText(t.dealSeconds()) + " at your speed.", pal::muted},
                             {"Key: Space   Gamepad: X", pal::muted}});
    }

    // Auto-deal switch (once bought).
    const ui::Rect& a = L.autoSw;
    if (g.lv[fc::kAuto] == 0) {
        if (fc::blockedByRule(g, fc::kAuto)) {
            font::drawCentered("No Auto-Deal", a.cx(), a.y + 3, pal::onSkyMuted);
            ui::tipArea(a, {{"Auto-Deal", pal::ink},
                            {std::string("House Rule ") + fc::ruleName(g.meta.rule) + ": " + fc::ruleText(g.meta.rule),
                             pal::hearts}});
            return;
        }
        // Not owned yet: this is the button that buys it.
        const double cost = fc::priceOf(g, fc::kAuto);
        const bool afford = g.points >= cost;
        const ui::State bs = ui::item(kIdUpgrade + fc::kAuto, a);
        if (bs.clicked) tryBuy(fc::kAuto);
        const int shakeX = wobble(denied_[fc::kAuto]);
        const int boff = art::button(a.x + shakeX, a.y, a.w, a.h, afford ? art::ButtonStyle::Gold : art::ButtonStyle::Disabled,
                                     bs.hover || bs.focused, bs.down);
        if (!afford && cost > 0)
            art::rect(a.x + shakeX + 2, a.y + a.h - 3, static_cast<int>((a.w - 4) * std::clamp(g.points / cost, 0.0, 1.0)),
                      1, pal::goldDark);
        font::drawCentered("Auto-Deal " + fc::shortNumber(cost), a.cx() + shakeX, a.y + 3 + boff,
                           afford ? pal::ink : pal::disabledText);
        if (flash_[fc::kAuto] > 0) art::rect(a.x, a.y, a.w, a.h, pal::alpha(pal::goldLight, flash_[fc::kAuto]));
        if (bs.focused) widget::focusRing(a);
        upgradeTip(fc::kAuto);
        return;
    }
    const ui::State as = ui::item(kIdAuto, a);
    if (as.clicked) setAuto(!g.autoDeal);
    art::box(a.x, a.y, a.w, a.h, as.hover || as.focused ? pal::paperHover : pal::paper, pal::ink);
    const int tx = a.x + 4, tyy = a.y + 2;
    art::box(tx, tyy, 19, a.h - 4, g.autoDeal ? pal::clubs : pal::disabled, pal::ink);
    art::rect(g.autoDeal ? tx + 11 : tx + 2, tyy + 2, 6, a.h - 8, pal::white);
    const int labelMid = (tx + 23 + a.x + a.w - 4) / 2;
    font::drawCentered(g.autoDeal ? "AUTO: ON" : "AUTO: OFF", labelMid, a.y + 3, g.autoDeal ? pal::ink : pal::muted);
    if (as.focused) widget::focusRing(a);
    ui::tip(kIdAuto, {{g.autoDeal ? "Auto-Deal is on" : "Auto-Deal is off", pal::ink},
                      {"Deals again by itself after every deal.", pal::ink2},
                      {"Key: A   Gamepad: Y", pal::muted}});
}

void TableScreen::drawSummary() {
    if (fc::heldSticker(app_.game) >= 0) {
        drawPlacing();
        return;
    }
    const int x = L.sumX, y = L.sumY;
    const bool busy = dealer_.busy();
    const char* label = shown_ ? (busy ? "THIS DEAL" : "LAST DEAL")
                               : (app_.game.stats.deals > 0 ? "WELCOME BACK" : "NO DEAL YET");
    font::draw(label, x, y, pal::onSkyMuted);

    const std::string gain = "+" + fc::wholeNumber(liveGain_);
    const int bump = gainBump_ > 0.5f ? 1 : 0;
    font::drawOutline(gain, x, y + 9 - bump, pal::gold, pal::ink, font::Big);
    font::draw("pts", x + font::width(gain, font::Big) + 4, y + 16 - bump, pal::onSky);

    const std::vector<widget::Run> counts = {
        {std::string(kStar) + " ", pal::gold},
        {std::to_string(liveExact_) + " exact", pal::onSky},
        {kDot, pal::onSkyMuted},
        {std::to_string(liveSuit_) + " suit", pal::onSky},
        {kDot, pal::onSkyMuted},
        {std::to_string(liveRank_) + " rank", pal::onSky},
        {kDot, pal::onSkyMuted},
        {"best run ", pal::onSky},
        {kTimes + std::to_string(liveBestRun_), liveBestRun_ >= 5 ? pal::goldLight : pal::onSky},
    };
    widget::drawRuns(counts, x, y + 28);
    ui::tipArea(ui::Rect{x, y, L.sumW, 37},
                {{"Scoring", pal::ink},
                 {std::string(kStar) + " Exact place: " + fc::wholeNumber(fc::balance().exactPoints) +
                      " points, times its place in an unbroken run (the 5th star in a row scores 50).",
                  pal::ink2},
                 {"Right suit only: " + fc::wholeNumber(fc::balance().suitPoints) +
                      "   Right rank only: " + fc::wholeNumber(fc::balance().rankPoints),
                  pal::ink2},
                 {"A whole suit exact in one deal: +" + fc::wholeNumber(fc::balance().suitBonus),
                  pal::ink2}});

    // A hint, two lines at most.
    const std::string h = hint();
    if (h.empty()) return;
    std::vector<std::string> lines = font::wrap(h, L.sumW - 10);
    if (lines.size() > 2) lines.resize(2);
    const int hy = y + 41;
    font::draw("\xC2\xBB", x, hy, pal::gold);
    for (size_t i = 0; i < lines.size(); ++i) {
        const int ly = hy + static_cast<int>(i) * 9;
        font::draw(lines[i], x + 9, ly + 1, pal::alpha(pal::ink, 0.5f));
        font::draw(lines[i], x + 8, ly, pal::onSky);
    }
}

void TableScreen::drawOdds() {
    // The odds are written with a finger in the mist on the middle pane.
    const ui::Rect& f = L.fog;
    scene::drawFog(f);
    const fc::GameState& g = app_.game;
    const int cx = f.cx();
    const int y0 = f.y + 6;  // clear of the mist's thin edge
    auto wiped = [](float a) { return pal::alpha(kWiped, a); };

    font::drawCentered("PERFECT DEAL ODDS", cx, y0, wiped(0.62f));
    // "1 in 80.7" big, then the scale word ("unvigintillion") small beside it.
    const double shownP = std::pow(10.0, oddsLogShown_);
    const fc::OddsWords ow = fc::oddsWords(shownP);
    const int sw = ow.scale.empty() ? 0 : font::width(ow.scale) + 4;
    const int vw = font::width(ow.number, font::Big);
    const int nx = cx - (vw + sw) / 2;
    font::draw(ow.number, nx, y0 + 9, wiped(0.9f), font::Big);
    if (!ow.scale.empty()) font::draw(ow.scale, nx + vw + 4, y0 + 16, wiped(0.85f));
    const double wait = cycleSeconds() / std::max(odds_, 1e-300);
    font::drawCentered("Expected wait: " + fc::waitWords(wait), cx, y0 + 27, wiped(0.72f));

    // The full number, written out, for the curious.
    const bool atStart = odds_ == fc::uniformPerfectProbability();
    const std::string digits = atStart ? fc::factorial52Digits() : fc::fullDigits(1.0 / std::max(odds_, 1e-300));
    std::vector<ui::TipLine> tip = {{"Chance the next deal is perfect", pal::ink}, {fc::oddsWords(odds_).joined(), pal::goldDark}};
    if (odds_ < 0.01) {
        tip.push_back({"", pal::ink});
        tip.push_back({atStart ? "Every digit (exactly 52!):" : "Written out in full:", pal::muted});
        // Six groups of digits to a line, breaking only after a comma.
        std::string line = "1 in ";
        int groups = 0;
        size_t start = 0;
        while (start < digits.size()) {
            size_t comma = digits.find(',', start);
            const size_t end = comma == std::string::npos ? digits.size() : comma + 1;
            line += digits.substr(start, end - start);
            start = end;
            if (++groups == 6 || start >= digits.size()) {
                tip.push_back({line, pal::ink2});
                line = "     ";
                groups = 0;
            }
        }
    }
    tip.push_back({"", pal::ink});
    tip.push_back({"At your pace (" + fc::secondsText(cycleSeconds()) + " a deal) you can expect one in about " +
                       fc::waitWords(wait) + ".",
                   pal::ink2});
    if (g.stats.perfectDecks > 0) tip.push_back({"Perfect decks so far: " + fc::withCommas(g.stats.perfectDecks), pal::goldDark});
    ui::tipArea(ui::Rect{f.x, f.y, f.w, 40}, tip);

    // The comparison underneath: written in as it changes, and changed on a click.
    const int lh = 9, fy = y0 + 38;
    int fwMax = 0;
    for (const std::string& l : factLines_) fwMax = std::max(fwMax, font::width(l));
    const ui::Rect fr{cx - fwMax / 2 - 2, fy - 1, fwMax + 4, lh * static_cast<int>(factLines_.size()) + 1};
    const ui::State fs = ui::item(kIdFact, fr);
    const float a = std::clamp(factAge_ * 2.5f, 0.0f, 1.0f);
    for (size_t i = 0; i < factLines_.size(); ++i)
        font::drawCentered(factLines_[i], cx, fy + static_cast<int>(i) * lh, wiped((fs.hover ? 0.95f : 0.75f) * a));
    if (fs.focused) widget::focusRing(fr);
    if (fs.clicked) {
        audio::play(audio::Click, 0.6f);
        nextFact();
    }
    int seen = 0;
    for (int i = 0; i < fc::factCount(); ++i) seen += fc::factSeen(g.meta, i);
    std::vector<ui::TipLine> ft = {{"Odd facts", pal::ink}, {"Click for another comparison.", pal::ink2}};
    if (fact_.factId >= 0) ft.push_back({std::string("Source: ") + fc::fact(fact_.factId).source, pal::muted});
    ft.push_back({"Facts found: " + std::to_string(seen) + " of " + std::to_string(fc::factCount()), pal::goldDark});
    ui::tip(kIdFact, ft);
}

// ---------------------------------------------------------------- the notebook

void TableScreen::drawTopBar() {
    // The top of the notebook's page: points, the rate they come in at, the
    // deal count and the menu.
    const fc::GameState& g = app_.game;
    const ui::Rect& pg = L.page;
    const int x = pg.x + 20, y = pg.y;

    const std::string pts = fc::shortNumber(std::floor(g.points));
    const int pw = font::width(pts, font::Big);
    art::rect(x - 2, y + 11, pw + 4, 8, pal::alpha(pal::gold, 0.7f));  // a highlighter stroke
    font::draw(pts, x, y + 5, pal::ink, font::Big);
    font::draw("pts", x + pw + 4, y + 12, pal::muted);
    const int lineY = y + 2 * kBand + 3;
    if (rate_ > 0.05) font::draw("+" + fc::shortNumber(std::round(rate_)) + "/s", x, lineY, pal::clubs);
    const std::string deck =
        g.meta.decks.empty() ? std::string() : "Deck " + std::to_string(g.meta.decks.size() + 1) + kDot;
    font::drawRight(deck + "Deal " + fc::withCommas(g.stats.deals), pg.x + pg.w - 5, lineY, pal::ink2);
    ui::tipArea(ui::Rect{x - 2, y + 2, L.menu.x - x - 2, 3 * kBand - 4},
                {{"Points: " + fc::wholeNumber(g.points), pal::ink},
                 {"Spend them on the upgrades below.", pal::ink2},
                 {"", pal::ink},
                 {"Earned in total: " + fc::wholeNumber(g.stats.earned), pal::muted},
                 {"Last 20 seconds: " + fc::shortNumber(std::round(rate_)) + " per second", pal::muted},
                 {"Play time: " + fc::durationText(g.stats.playSeconds), pal::muted}});

    // Menu button
    const ui::State st = ui::item(kIdMenu, L.menu);
    const int off = art::button(L.menu.x, L.menu.y, L.menu.w, L.menu.h, art::ButtonStyle::Paper, st.hover || st.focused,
                                st.down);
    font::draw("\xE2\x89\xA1", L.menu.x + 6, L.menu.y + 5 + off, pal::ink);
    if (st.focused) widget::focusRing(L.menu);
    if (st.clicked) {
        audio::play(audio::Click);
        app_.openOverlay(Overlay::Pause);
    }
    ui::tip(kIdMenu, {{"Menu", pal::ink}, {"Settings, help and quit. Key: Esc", pal::muted}});
}

void TableScreen::drawPanels() {
    // The wall beside the window, and a spiral notebook pinned to it.
    art::wall(L.sideX, 0, L.sideW, L.H);
    const ui::Rect& pg = L.page;
    art::rect(pg.x + 3, pg.y + 3, pg.w, pg.h, pal::alpha(pal::rgb(0x000000), 0.45f));
    art::rect(pg.x, pg.y, pg.w, pg.h, pal::paper);
    art::rect(pg.x, pg.y + pg.h - 1, pg.w, 1, pal::paperShade);
    for (int y = pg.y + 3 * kBand - 1; y < pg.y + pg.h - 3; y += kBand) art::rect(pg.x + 1, y, pg.w - 2, 1, kRule);
    art::rect(pg.x + 16, pg.y, 1, pg.h, kMarginLine);
    art::spiral(pg.x, pg.y, pg.h);

    // Three groups of upgrades, one ruled band per heading and two per entry.
    static const char* const kTitles[3] = {"Suits", "Court cards", "Dealer"};
    static const char* const kSubs[3] = {"13 cards each", "stack with suits", ""};
    const int x = pg.x + 20, w = pg.x + pg.w - 5 - x;
    int y = pg.y + 3 * kBand;
    auto heading = [&](int i) {
        font::draw(kTitles[i], x, y + 3, pal::ink);
        font::drawRight(kSubs[i], x + w, y + 3, pal::muted);
        y += kBand;
    };
    heading(0);
    for (int k = 0; k < 4; ++k, y += kEntryH) drawUpgrade(fc::kHearts + k, x, y, w);
    heading(1);
    for (int k = 0; k < 4; ++k, y += kEntryH) drawUpgrade(fc::kJacks + k, x, y, w);
    heading(2);
    drawUpgrade(fc::kSpeed, x, y, w);
    y += kEntryH;
    drawUpgrade(fc::kSort, x, y, w);
    y += kEntryH;
    drawRecords(x, y, w, pg.y + pg.h - 2 - y);
}

void TableScreen::drawUpgradeIcon(int u, int x, int y) {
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

void TableScreen::drawUpgrade(int u, int x, int y, int w) {
    fc::GameState& g = app_.game;
    const int lv = g.lv[u], mx = fc::maxLevel(u);
    const bool maxed = fc::isMaxed(g, u);
    const bool ruled = maxed && fc::blockedByRule(g, u);  // stopped by the House Rule
    const bool ownedAuto = u == fc::kAuto && lv > 0;
    const double cost = maxed ? 0 : fc::priceOf(g, u);
    const bool afford = !maxed && g.points >= cost;

    const ui::Rect r{x - 2, y, w + 4, kEntryH - 1};
    const ui::State st = ui::item(kIdUpgrade + u, r);
    if (st.clicked || (st.repeat && !ownedAuto && afford)) {
        if (ownedAuto) setAuto(!g.autoDeal);
        else tryBuy(u);
    }
    if (st.hover || st.focused) art::rect(r.x, r.y, r.w, r.h, pal::paperHover);
    if (flash_[u] > 0) art::rect(r.x, r.y, r.w, r.h, pal::alpha(pal::goldLight, flash_[u]));

    drawUpgradeIcon(u, x, y + 4);
    const int tx = x + 20;

    // The price, on a little tag.
    std::string label;
    Color lc = pal::ink, tagFill = pal::disabled;
    if (ruled && !ownedAuto) {
        label = "RULE";
        lc = pal::muted;
        tagFill = pal::paperShade;
    } else if (maxed && !ownedAuto) {
        label = std::string(kStar) + "MAX";
        lc = pal::goldDark;
        tagFill = pal::paperShade;
    } else if (ownedAuto) {
        label = g.autoDeal ? "ON" : "OFF";
        lc = g.autoDeal ? pal::clubs : pal::muted;
        tagFill = pal::paper;
    } else {
        label = fc::shortNumber(cost);
        lc = afford ? pal::ink : pal::disabledText;
        tagFill = afford ? pal::gold : pal::disabled;
    }
    const int shakeX = wobble(denied_[u]);
    const int tagW = std::max(30, font::width(label) + 8);
    const int tagX = x + w - tagW + shakeX, tagY = y + 1 + (st.down ? 1 : 0);
    art::box(tagX, tagY, tagW, 11, tagFill, pal::ink);
    if (tagFill.r == pal::gold.r && tagFill.g == pal::gold.g) art::rect(tagX + 1, tagY + 1, tagW - 2, 1, pal::goldLight);
    font::drawCentered(label, tagX + tagW / 2, tagY + 2, lc);
    if (!maxed && !afford && !ownedAuto && cost > 0) {
        // Progress towards affording it.
        const int fw = static_cast<int>((tagW - 4) * std::clamp(g.points / cost, 0.0, 1.0));
        art::rect(tagX + 2, tagY + 9, fw, 1, pal::goldDark);
    }

    // Name, then what it does now and next.
    font::draw(fc::upgradeName(u), tx, y + 3, pal::ink);
    std::vector<widget::Run> fx;
    auto now = [&](const std::string& s) { fx.push_back({s, pal::ink2}); };
    auto next = [&](const std::string& s) {
        fx.push_back({kArrow, pal::muted});
        fx.push_back({s, pal::clubs});
    };
    if (fc::isSuitUpgrade(u)) {
        fx.push_back({"Lock ", pal::muted});
        now(pct(fc::suitLock(lv)));
        if (!maxed) next(pct(fc::suitLock(lv + 1)));
    } else if (fc::isRankUpgrade(u)) {
        fx.push_back({"Lock ", pal::muted});
        now(pct(fc::rankLock(lv)));
        if (!maxed) next(pct(fc::rankLock(lv + 1)));
    } else if (u == fc::kSpeed) {
        fx.push_back({"Deal ", pal::muted});
        now(fc::secondsText(fc::dealTiming(lv).dealSeconds()));
        if (!maxed) next(fc::secondsText(fc::dealTiming(lv + 1).dealSeconds()));
    } else if (u == fc::kSort) {
        fx.push_back({"Pull ", pal::muted});
        now(pct(fc::suitSort(lv)));
        if (!maxed) next(pct(fc::suitSort(lv + 1)));
    } else {
        fx.push_back({ownedAuto ? (g.autoDeal ? "Dealing by itself" : "Switched off") : "Deals by itself", pal::muted});
    }
    const std::string lvText = "Lv " + std::to_string(lv);
    const int lvW = font::width(lvText);
    if (u != fc::kAuto && widget::runsWidth(fx) > w - 20 - lvW - 4) fx.erase(fx.begin());  // drop "Lock " if short of room
    widget::drawRuns(fx, tx, y + 14);
    if (u != fc::kAuto) font::drawRight(lvText, x + w, y + 14, maxed ? pal::goldDark : pal::muted);

    // Level pips along the ruled line under the entry.
    if (u != fc::kAuto) {
        const int barW = w - 20;
        const int seg = std::max(1, (barW + 1) / mx - 1);
        const Color on = upgradeColor(u);
        const int cap = fc::levelCap(g, u);
        for (int i = 0; i < mx; ++i)
            art::rect(tx + i * (seg + 1), y + kEntryH - 2, seg, i < cap ? 2 : 1, i < lv ? on : pal::rgb(0xBCC6D8));
    }
    if (st.focused) widget::focusRing(r);
    upgradeTip(u);
}

void TableScreen::drawRecords(int x, int y, int w, int h) {
    const fc::GameState& g = app_.game;
    const fc::Stats& s = g.stats;
    const int half = (w - 6) / 2;
    int line = 0;
    auto row = [&](int col, const std::string& label, const std::string& value, Color vc) {
        const int lx = x + col * (half + 6), ly = y + line * kBand + 3;
        font::draw(label, lx, ly, pal::muted);
        font::drawRight(value, lx + half, ly, vc);
    };
    const int lines = std::max(0, h / kBand);
    const bool seal = fc::canSeal(g);
    const int statLines = std::min(3, lines - (seal ? 1 : 0));
    if (statLines > 0) {
        row(0, "Deals", fc::shortNumber(s.deals), pal::ink);
        row(1, "Best", std::to_string(s.bestExact) + kStar, pal::ink);
        ++line;
    }
    if (statLines > 1) {
        row(0, "Best run", kTimes + std::to_string(s.bestCombo), pal::ink);
        row(1, "Suits", fc::shortNumber(s.suitsCompleted), pal::ink);
        ++line;
    }
    if (statLines > 2) {
        row(0, "Per deal", fc::shortNumber(std::round(expect_.points)), pal::ink);
        row(1, "Perfect", fc::shortNumber(s.perfectDecks), s.perfectDecks > 0 ? pal::goldDark : pal::ink);
        ++line;
    }
    ui::tipArea(ui::Rect{x - 2, y, w + 4, line * kBand},
                {{"Records", pal::ink},
                 {"Exact cards in total: " + fc::withCommas(s.exactCards), pal::ink2},
                 {"Average per deal: " + fixed1(s.deals ? static_cast<double>(s.exactCards) / s.deals : 0), pal::ink2},
                 {"Expected right now: " + fixed1(expect_.exact) + " exact, " +
                      fc::wholeNumber(expect_.points) + " points per deal",
                  pal::ink2},
                 {"Full suits: " + fc::withCommas(s.suitsCompleted), pal::ink2},
                 {"Points earned: " + fc::wholeNumber(s.earned), pal::ink2},
                 {"Play time: " + fc::durationText(s.playSeconds), pal::ink2}});
    if (line >= lines) return;

    const int sy = y + line * kBand;
    if (seal) {
        // Seal meter: what sealing pays now, and the bonus filling up.
        const int bonus = fc::sealBonus(g), due = fc::ruleRewardDue(g);
        const int total = fc::sealsForDeck(g) + due;
        font::draw("Seal: +" + std::to_string(total), x, sy + 3, pal::goldDark);
        const int mx = x + font::width("Seal: +" + std::to_string(total)) + 6, mw = x + w - mx;
        art::rect(mx, sy + 5, mw, 3, pal::paperShade);
        art::rect(mx, sy + 5, mw * bonus / 10, 3, pal::gold);
        ui::tipArea(ui::Rect{x - 2, sy, w + 4, kBand},
                    {{"Seal this deck", pal::ink},
                     {"Sealing pays 10 Seals, plus 1 for every 5 more perfect decks (up to +10).", pal::ink2},
                     {"Bonus so far: " + std::to_string(bonus) + " of 10", pal::ink2},
                     {due > 0 ? "House Rule reward: +" + std::to_string(due) + " Seals" : "", pal::clubs},
                     {"Seals buy permanent talents in the Workshop.", pal::ink2},
                     {"Points and upgrades start over; Seals and talents stay.", pal::muted},
                     {"Seal from the menu (Esc).", pal::muted}});
        return;
    }
    // Room to spare: exact cards in each recent deal, as little bars.
    const int sh = (lines - line) * kBand - 4;
    if (sh < 6 || g.history.empty()) return;
    const int n = std::min<int>(static_cast<int>(g.history.size()), w / 2);
    const int start = static_cast<int>(g.history.size()) - n;
    for (int i = 0; i < n; ++i) {
        const int v = g.history[start + i];
        const int bh = std::max(1, v * sh / fc::kCards);
        art::rect(x + i * 2, sy + 2 + sh - bh, 1, bh, v == fc::kCards ? pal::gold : pal::speed);
    }
    ui::tipArea(ui::Rect{x - 2, sy, w + 4, sh + 4},
                {{"Recent deals", pal::ink}, {"Exact cards in each of your last deals.", pal::ink2}});
}

// ---------------------------------------------------------------- tooltips

void TableScreen::upgradeTip(int u) {
    const fc::GameState& g = app_.game;
    const int lv = g.lv[u], mx = fc::maxLevel(u);
    const bool maxed = fc::isMaxed(g, u);
    std::vector<ui::TipLine> t;
    const std::string lvText = "  Lv " + std::to_string(lv) + "/" + std::to_string(mx);
    fc::Levels nx = g.lv;
    if (!maxed) ++nx[u];

    if (fc::isSuitUpgrade(u)) {
        const std::string name = fc::suitName(u);
        t.push_back({std::string(kSuitGlyph[u]) + " " + name + lvText, pal::suit(u)});
        t.push_back({"All 13 " + name + " snap into their exact slot more often.", pal::ink2});
        t.push_back({"Every suit needs its own: a suit can find its row by luck, but never its order.", pal::muted});
        t.push_back({"", pal::ink});
        t.push_back({"Lock: " + pct(fc::suitLock(lv)) + (maxed ? "" : kArrow + pct(fc::suitLock(lv + 1))), pal::ink});
    } else if (fc::isRankUpgrade(u)) {
        const int r = fc::rankForUpgrade(u);
        t.push_back({std::string(fc::rankPlural(r)) + lvText, pal::goldDark});
        t.push_back({"All four " + std::string(fc::rankPlural(r)) +
                         " snap into place more often. Works on top of the suit upgrades.",
                     pal::ink2});
        t.push_back({"", pal::ink});
        t.push_back({"Lock: " + pct(fc::rankLock(lv)) + (maxed ? "" : kArrow + pct(fc::rankLock(lv + 1))), pal::ink});
        const int card = r;  // the Hearts card of this rank
        t.push_back({fc::cardName(card) + ": " + pct(fc::lockChance(g.lv, card)) +
                         (maxed ? "" : kArrow + pct(fc::lockChance(nx, card))),
                     pal::muted});
    } else if (u == fc::kSpeed) {
        t.push_back({std::string("Quick Hands") + lvText, pal::speed});
        t.push_back({"The dealer's hands get faster: more deals, more points.", pal::ink2});
        t.push_back({"", pal::ink});
        const fc::DealTiming a = fc::dealTiming(lv), b = fc::dealTiming(maxed ? lv : lv + 1);
        t.push_back({"Between cards: " + fc::millisText(a.interval) + (maxed ? "" : kArrow + fc::millisText(b.interval)),
                     pal::ink});
        t.push_back({"Whole deal: " + fc::secondsText(a.dealSeconds()) +
                         (maxed ? "" : kArrow + fc::secondsText(b.dealSeconds())),
                     pal::ink});
        if (!maxed) {
            const double pause = g.autoDeal ? a.autoPause : 1.0;
            const double pauseB = g.autoDeal ? b.autoPause : 1.0;
            const double perMinA = expect_.points * 60 / (a.dealSeconds() + pause);
            const double perMinB = expect_.points * 60 / (b.dealSeconds() + pauseB);
            t.push_back({"Points per minute: " + fc::shortNumber(std::round(perMinA)) + kArrow +
                             fc::shortNumber(std::round(perMinB)),
                         pal::ink});
        }
    } else if (u == fc::kSort) {
        t.push_back({std::string("Tidy Piles") + lvText, pal::goldDark});
        t.push_back({"Cards that don't lock get pulled into their own suit's row, for every suit.", pal::ink2});
        t.push_back({"The rows share the cards: once three suits are home, the last row fills itself.",
                     pal::muted});
        t.push_back({"", pal::ink});
        t.push_back({"Pull to its row: " + pct(fc::suitSort(lv)) + (maxed ? "" : kArrow + pct(fc::suitSort(lv + 1))),
                     pal::ink});
    } else {
        t.push_back({"Auto-Deal", pal::clubs});
        t.push_back({"Shuffles and deals again by itself after every deal.", pal::ink2});
        t.push_back({"Switch it on or off any time: A, or the switch under SHUFFLE.", pal::ink2});
    }

    if (u != fc::kAuto && u != fc::kSpeed && !maxed) {
        const Expect& e = nextExpect(u);
        t.push_back({"", pal::ink});
        t.push_back({"Exact cards per deal: " + fixed1(expect_.exact) + kArrow + fixed1(e.exact), pal::ink});
        t.push_back({"Points per deal: " + fc::shortNumber(std::round(expect_.points)) + kArrow +
                         fc::shortNumber(std::round(e.points)),
                     pal::ink});
        t.push_back({"Perfect deal odds:", pal::ink});
        t.push_back({widget::oddsString(odds_) + kArrow + widget::oddsString(fc::perfectProbability(fc::dealOdds(g, nx))),
                     pal::clubs});
    }

    t.push_back({"", pal::ink});
    if (maxed && fc::blockedByRule(g, u) && !(u == fc::kAuto && lv > 0)) {
        t.push_back({std::string("House Rule ") + fc::ruleName(g.meta.rule) + ": " + fc::ruleText(g.meta.rule),
                     pal::hearts});
    } else if (maxed && u != fc::kAuto) {
        t.push_back({std::string(kStar) + " Fully upgraded", pal::goldDark});
    } else if (u == fc::kAuto && lv > 0) {
        t.push_back({std::string("Owned. Click to switch it ") + (g.autoDeal ? "off." : "on."), pal::muted});
    } else {
        const double cost = fc::priceOf(g, u);
        const bool afford = g.points >= cost;
        t.push_back({"Cost: " + fc::wholeNumber(cost) + " points   Key: " + keyName(u),
                     afford ? pal::clubs : pal::hearts});
        if (!afford)
            t.push_back({"Need " + fc::wholeNumber(std::ceil(cost - g.points)) + " more", pal::muted});
    }
    ui::tip(kIdUpgrade + u, t);
}

void TableScreen::slotTip(int p) {
    const fc::GameState& g = app_.game;
    const int s = fc::suitOf(p), r = fc::rankOf(p);
    std::vector<ui::TipLine> t;
    t.push_back({fc::cardName(p), pal::suit(s)});
    t.push_back({"Slot " + std::to_string(p + 1) + " of 52", pal::muted});
    t.push_back({"", pal::ink});
    t.push_back({"Locks in place: " + pct(dealOdds_.lock[p]), pal::ink});
    const int ru = fc::rankUpgradeFor(r);
    if (ru >= 0)
        t.push_back({std::string(fc::suitName(s)) + " " + pct(fc::suitLock(g.lv[s])) + ", " + fc::rankPlural(r) + " " +
                         pct(fc::rankLock(g.lv[ru])),
                     pal::muted});
    else
        t.push_back({std::string("From the ") + fc::suitName(s) + " upgrade (Lv " + std::to_string(g.lv[s]) + ")",
                     pal::muted});
    if (std::fabs(dealOdds_.lock[p] - fc::lockChance(g.lv, p)) > 1e-9)
        t.push_back({"Stickers change it from " + pct(fc::lockChance(g.lv, p)), pal::clubs});
    const double sort = dealOdds_.sort[s];
    if (sort > 0)
        t.push_back({"Otherwise pulled into the " + std::string(fc::suitName(s)) + " row: " + pct(sort), pal::muted});

    const Dealer::Slot& sl = dealer_.slot(p);
    if (shown_ && sl.revealed && sl.card >= 0) {
        const fc::CardResult& cr = deal_.cards[p];
        t.push_back({"", pal::ink});
        t.push_back({"Dealt: " + fc::cardName(sl.card), pal::suit(fc::suitOf(sl.card))});
        switch (cr.match) {
        case fc::kExact:
            t.push_back({std::string(kStar) + " Exact: +" + fc::wholeNumber(cr.points) +
                             (cr.combo > 1 ? "  (run " + std::string(kTimes) + std::to_string(cr.combo) + ")" : ""),
                         pal::goldDark});
            break;
        case fc::kSuitMatch:
            t.push_back({"Right suit: +" + fc::wholeNumber(cr.points), pal::ink2});
            break;
        case fc::kRankMatch:
            t.push_back({"Right rank: +" + fc::wholeNumber(cr.points), pal::ink2});
            break;
        default: t.push_back({"No match", pal::muted}); break;
        }
        if (cr.bonus > 0)
            t.push_back({"Suit complete: +" + fc::wholeNumber(cr.bonus), pal::goldDark});
    }
    ui::tipArea(slotHit(p), t);
}

// ---------------------------------------------------------------- stickers

void TableScreen::wiggleType(int type) {
    const fc::GameState& g = app_.game;
    for (int i = 0; i < static_cast<int>(g.stickers.size()); ++i) {
        const int slot = g.stickers[static_cast<size_t>(i)].slot;
        if (slot >= 0 && fc::effectiveSticker(g, i) == type) wiggle_[slot] = 1;
    }
}

void TableScreen::openPack() {
    fc::GameState& g = app_.game;
    if (fc::heldSticker(g) >= 0) return;
    if (!g.offer.empty()) {
        app_.openOverlay(Overlay::Pack);
        return;
    }
    const bool ok = g.packsWaiting > 0 ? fc::openFoundPack(g, packRng_) : fc::buyPack(g, packRng_);
    if (!ok) {
        audio::play(audio::Denied);
        packDenied_ = 1;
        return;
    }
    audio::play(audio::Riffle, 0.9f, 1.3f);
    app_.openOverlay(Overlay::Pack);
    app_.saveSoon = true;
}

void TableScreen::previewAt(int slot) {
    if (slot == previewSlot_) return;
    previewSlot_ = slot;
    if (slot < 0) return;
    fc::GameState copy = app_.game;
    const fc::PlaceResult r = fc::placeHeld(copy, slot, heldFrom_);
    previewOdds_ = r == fc::PlaceResult::Full || r == fc::PlaceResult::Invalid ? dealOdds_ : fc::dealOdds(copy);
    previewP_ = fc::perfectProbability(previewOdds_);
}

void TableScreen::placeAt(int slot) {
    fc::GameState& g = app_.game;
    const int h = fc::heldSticker(g);
    if (h < 0) return;
    const int type = g.stickers[static_cast<size_t>(h)].type;
    const int there = fc::stickerAt(g, slot);
    const std::string peeled = there >= 0 ? fc::stickerName(g.stickers[static_cast<size_t>(there)].type) : "";
    const fc::DealOdds before = dealOdds_;
    const fc::PlaceResult r = fc::placeHeld(g, slot, heldFrom_);
    if (r == fc::PlaceResult::Full || r == fc::PlaceResult::Invalid) {
        audio::play(audio::Denied);
        placeDenied_ = 1;
        return;
    }
    heldFrom_ = -1;
    throwArmed_ = 0;
    wiggle_[slot] = 1;
    audio::play(audio::Buy, 0.9f, 1.15f);
    const ui::Rect spot = stickerSpot(slot);
    const float x = static_cast<float>(spot.cx());
    fx_.sparkle(x, static_cast<float>(spot.cy()), 8, widget::stickerFill(type), fxRng_, 40);
    if (r == fc::PlaceResult::Replaced)
        fx_.pop(x, static_cast<float>(scene::slotRect(slot).y - 6), "Peeled off " + peeled, pal::white, pal::ink,
                font::Body, 1.4f, 10);
    refresh();
    // The cards it helps shimmer, like after an upgrade.
    for (int p = 0; p < fc::kCards; ++p)
        if (std::fabs(dealOdds_.lock[p] - before.lock[p]) > 1e-9) shimmer_[p] = 1.0f;
    app_.saveSoon = true;
}

void TableScreen::drawStickers() {
    fc::GameState& g = app_.game;
    const bool holding = fc::heldSticker(g) >= 0;
    for (int i = 0; i < static_cast<int>(g.stickers.size()); ++i) {
        const fc::PlacedSticker st = g.stickers[static_cast<size_t>(i)];
        if (st.slot < 0) continue;
        const ui::Rect spot = stickerSpot(st.slot);
        int y = spot.y;
        const float w = wiggle_[st.slot];
        if (w > 0 && !app_.settings.reducedMotion) y -= static_cast<int>(std::lround(std::sin(w * kPi) * 3));
        const bool inert = st.type == fc::kMirror && fc::effectiveSticker(g, i) < 0;
        widget::sticker(st.type, st.foil, spot.x, y, 1, inert ? 0.6f : 1.0f);
        if (w > 0.6f) art::frame(spot.x - 1, y - 1, 11, 11, pal::alpha(pal::white, (w - 0.6f) * 2.5f));
        if (holding) continue;  // the slots take the clicks while placing
        // Click to pick it up and move it.
        const ui::Rect r{spot.x - 1, spot.y - 1, 11, 11};
        const ui::State s = ui::item(kIdSticker + st.slot, r, true, false);
        if (s.hover) art::frame(r.x, r.y, r.w, r.h, pal::white);
        std::vector<ui::TipLine> tip = widget::stickerLines(st.type, st.foil);
        if (st.type == fc::kMirror) {
            const int eff = fc::effectiveSticker(g, i);
            tip.push_back({eff >= 0 ? std::string("Copying: ") + fc::stickerName(eff) : "Nothing before it to copy.",
                           eff >= 0 ? pal::clubs : pal::hearts});
        }
        if (fc::effectiveSticker(g, i) == fc::kTally)
            tip.push_back({"Now: points " + std::string(kTimes) + fixed1(fc::tallyMultiplier(g, st.since)), pal::clubs});
        tip.push_back({"Slot " + std::to_string(st.slot + 1) + ": " + fc::cardName(st.slot), pal::muted});
        tip.push_back({"Click to move it.", pal::muted});
        ui::tipArea(r, tip);
        if (s.clicked && fc::pickUp(g, st.slot)) {
            heldFrom_ = st.slot;
            previewSlot_ = -2;
            audio::play(audio::Click);
            refresh();
            return;  // the list changed
        }
    }
}

void TableScreen::drawPackButton() {
    fc::GameState& g = app_.game;
    const ui::Rect& a = L.pack;
    const bool holding = fc::heldSticker(g) >= 0;
    const double price = fc::packPrice(g);
    const bool found = g.packsWaiting > 0;
    const bool afford = found || g.points >= price;
    const ui::State st = ui::item(kIdPack, a, !holding);
    if (st.clicked) openPack();
    const int shakeX = wobble(packDenied_);
    const art::ButtonStyle style = holding ? art::ButtonStyle::Disabled
                                           : (found ? art::ButtonStyle::Gold
                                                    : (afford ? art::ButtonStyle::Paper : art::ButtonStyle::Disabled));
    const int off = art::button(a.x + shakeX, a.y, a.w, a.h, style, st.hover || st.focused, st.down);
    if (!found && !afford && !holding && price > 0)
        art::rect(a.x + shakeX + 2, a.y + a.h - 3, static_cast<int>((a.w - 4) * std::clamp(g.points / price, 0.0, 1.0)),
                  1, pal::goldDark);
    // A little sticker on the button, then the words.
    widget::sticker(fc::kSpotlight, found && static_cast<int>(app_.clock * 2) % 2 == 0, a.x + shakeX + 3, a.y + 2 + off);
    std::string label;
    if (holding) label = "Placing...";
    else if (found) label = "Open pack (" + std::to_string(g.packsWaiting) + ")";
    else label = "Stickers " + fc::shortNumber(price);
    font::drawCentered(label, a.cx() + shakeX + 6, a.y + 3 + off, holding || !afford ? pal::disabledText : pal::ink);
    if (st.focused) widget::focusRing(a);

    std::vector<ui::TipLine> t = {
        {"Sticker packs", pal::ink},
        {"Each pack shows " + std::to_string(fc::packSize(g)) + " stickers: keep one and stick it on a slot.", pal::ink2},
        {"Stickers bend the rules for this deck, and come off when you seal it.", pal::ink2},
        {"", pal::ink},
        {"On the table: " + std::to_string(fc::stickersPlaced(g)) + " of " + std::to_string(fc::stickerSpots(g)) +
             " spots",
         pal::ink},
    };
    if (fc::stickerSpots(g) < fc::kStickerMaxSpots && g.packsOpened < 10)
        t.push_back({"One more spot after " + std::string(g.packsOpened < 5 ? "5" : "10") + " packs (opened " +
                         std::to_string(g.packsOpened) + ")",
                     pal::muted});
    t.push_back({"Free packs for your first full suit, runs of 20, 30 and 40, and a perfect deck.", pal::muted});
    t.push_back({"", pal::ink});
    if (found) t.push_back({"Found packs waiting: " + std::to_string(g.packsWaiting), pal::clubs});
    else
        t.push_back({"Next pack: " + fc::wholeNumber(price) + " points   Key: S", afford ? pal::clubs : pal::hearts});
    ui::tip(kIdPack, t);
}

void TableScreen::drawPlacing() {
    fc::GameState& g = app_.game;
    const int h = fc::heldSticker(g);
    if (h < 0) return;
    const fc::PlacedSticker held = g.stickers[static_cast<size_t>(h)];
    const bool full = heldFrom_ < 0 && fc::stickersPlaced(g) >= fc::stickerSpots(g);

    ui::setLayer(1);
    ui::setDefaultFocus(kIdSlot + (heldFrom_ >= 0 ? heldFrom_ : 0));
    int target = -1;
    for (int p = 0; p < fc::kCards; ++p) {
        const ui::State st = ui::item(kIdSlot + p, slotHit(p));
        if (st.hover || st.focused) target = p;
        if (st.clicked) {
            placeAt(p);
            ui::setLayer(0);
            return;
        }
    }
    previewAt(target);

    // The strip in front of the cards: the sticker, what it does, and the way out.
    const int shakeX = wobble(placeDenied_);
    const int sx = L.sumX - 4 + shakeX, sy = L.frontY + 4, sw = L.sumW + 8, sh = L.H - L.frontY - 8;
    art::rect(sx + 2, sy + 2, sw, sh, pal::alpha(pal::ink, 0.4f));
    art::box(sx, sy, sw, sh, pal::paper, pal::ink);
    widget::sticker(held.type, held.foil, sx + 5, sy + 5, 2);
    const int tx = sx + 28;
    std::vector<widget::Run> head = {{fc::stickerName(held.type), pal::ink},
                                     {kDot + std::string(fc::rarityName(fc::stickerRarity(held.type))),
                                      fc::stickerRarity(held.type) == fc::kRare ? pal::goldDark : pal::muted}};
    if (held.foil) head.push_back({kDot + std::string("foil"), pal::goldDark});
    widget::drawRuns(head, tx, sy + 4);
    const std::vector<std::string> lines = font::wrap(fc::stickerText(held.type), sw - 28 - 6);
    for (size_t i = 0; i < lines.size() && i < 2; ++i)
        font::draw(lines[i], tx, sy + 14 + static_cast<int>(i) * 9, pal::ink2);

    // What happens on the slot under the cursor.
    std::string say;
    Color sc = pal::muted;
    if (target >= 0) {
        const int there = fc::stickerAt(g, target);
        if (there >= 0 && heldFrom_ >= 0) say = "Swap with " + std::string(fc::stickerName(g.stickers[static_cast<size_t>(there)].type));
        else if (there >= 0) {
            say = "Replace " + std::string(fc::stickerName(g.stickers[static_cast<size_t>(there)].type));
            sc = pal::hearts;
        } else if (full) {
            say = "All spots used: pick a sticker to replace";
            sc = pal::hearts;
        } else {
            say = fc::cardName(target);
        }
        if (previewP_ > odds_ * 1.0001 && previewSlot_ == target) {
            const double f = previewP_ / std::max(odds_, 1e-300);
            say += std::string(kDot) + "odds " + kTimes + (f >= 100 ? fc::shortNumber(f) : fixed1(f));
            sc = pal::clubs;
        }
    } else {
        say = full ? "All spots used: stick it over an old one" : (heldFrom_ >= 0 ? "Click a slot to move it" : "Click a slot to stick it on");
        say += " (" + std::to_string(fc::stickersPlaced(g)) + "/" + std::to_string(fc::stickerSpots(g)) + ")";
    }
    const int bw = 62, bh = 13, by = sy + sh - bh - 3;
    font::draw(say, sx + 6, by + 3, sc);

    const int b1 = sx + sw - 2 * bw - 9, b2 = sx + sw - bw - 5;
    if (heldFrom_ >= 0) {
        if (widget::button(kIdPutBack, ui::Rect{b1, by, bw, bh}, "Put back")) {
            placeAt(heldFrom_);
            ui::setLayer(0);
            return;
        }
    }
    const std::string throwLabel = throwArmed_ > 0 ? "Sure?" : "Throw away";
    if (widget::button(kIdThrow, ui::Rect{b2, by, bw, bh}, throwLabel)) {
        if (throwArmed_ > 0) {
            fc::discardHeld(g);
            heldFrom_ = -1;
            throwArmed_ = 0;
            audio::play(audio::Gather, 0.8f);
            refresh();
            app_.saveSoon = true;
        } else {
            throwArmed_ = 2.0f;
        }
    }

    // The sticker in hand sits on the chosen slot, or follows the pointer.
    if (target >= 0) {
        const ui::Rect spot = stickerSpot(target);
        widget::sticker(held.type, held.foil, spot.x, spot.y - 1, 1, 0.9f);
        const ui::Rect hr = slotHit(target);
        art::frame(hr.x, hr.y, hr.w, hr.h, pal::alpha(pal::white, 0.8f));
    } else if (g_in.mouseInside && !ui::keyboardMode()) {
        widget::sticker(held.type, held.foil, static_cast<int>(g_in.mouse.x) + 3, static_cast<int>(g_in.mouse.y) + 3, 1,
                        0.85f);
    }
    ui::setLayer(0);
}

// ---------------------------------------------------------------- hints

std::string TableScreen::hint() const {
    const fc::GameState& g = app_.game;
    const bool busy = dealer_.busy();
    bool boughtAny = false, canBuyAny = false;
    for (int u = 0; u < fc::kUpgradeCount; ++u) {
        boughtAny |= g.lv[u] > 0;
        canBuyAny |= fc::canAfford(g, u);
    }
    int suitMax = 0, courtSum = 0;
    for (int u = fc::kHearts; u <= fc::kSpades; ++u) suitMax = std::max(suitMax, g.lv[u]);
    for (int u = fc::kJacks; u <= fc::kAces; ++u) courtSum += g.lv[u];

    if (g.stats.deals == 0 && !busy) return "Press SHUFFLE (or Space) to deal all 52 cards.";
    if (g.stats.deals == 0) return "Cards that land on their own ghost earn a gold star.";
    if (!boughtAny && canBuyAny) return "You can afford an upgrade: click it in the notebook, or press its number key.";
    if (!boughtAny) return "Stars in a row multiply: the 5th star in a run scores 50.";
    if (g.lv[fc::kSpeed] == 0 && g.stats.deals >= 3) return "Quick Hands deals faster: more deals, more points.";
    if (g.lv[fc::kAuto] == 0 && fc::canAfford(g, fc::kAuto))
        return "Auto-Deal is affordable: click it under SHUFFLE, or press A.";
    if (courtSum == 0 && suitMax >= 3) return "Court upgrades stack with suits: a Queen of Hearts gets both.";
    if (g.lv[fc::kAuto] > 0 && !g.autoDeal) return "Auto-Deal is off. Press A to switch it on.";
    if (g.lv[fc::kSort] == 0 && suitMax >= 4) return "Tidy Piles pulls stray cards into their own suit's row.";
    if (g.packsWaiting > 0) return "You found a sticker pack! Open it with the Stickers button, or press S.";
    if (g.packsOpened == 0 && g.points >= fc::packPrice(g) && g.lv[fc::kAuto] > 0)
        return "Sticker packs are on sale: a sticker on the row bends the rules for this deck.";
    if (suitMax == 0 && courtSum == 0)
        return "Save up for a suit upgrade: all 13 of its cards land in place more often.";
    if (fc::canSeal(g) && fc::sealBonus(g) < 10 && static_cast<int>(app_.clock / 14.0) % 2 == 0)
        return "Seal this deck from the menu for " + std::to_string(fc::sealsForDeck(g) + fc::ruleRewardDue(g)) +
               " Seals, or deal more perfect decks for a bigger bonus.";
    if (fc::canSeal(g) && fc::sealBonus(g) >= 10) return "Seal bonus full: seal this deck from the menu (Esc).";
    if (g.meta.rule != fc::kNoRule && static_cast<int>(app_.clock / 14.0) % 3 == 0)
        return std::string("House Rule ") + fc::ruleName(g.meta.rule) + ": " + fc::ruleText(g.meta.rule);
    static const char* const kTips[] = {
        "Hover any card to see its chance of landing in place.",
        "A whole row of one suit in place pays a big bonus.",
        "The bar under each card shows its lock chance.",
        "Hover an upgrade to see how it changes the perfect-deal odds.",
        "Click the writing on the window for another comparison.",
    };
    const int i = static_cast<int>(app_.clock / 14.0) % 5;
    return kTips[i];
}
