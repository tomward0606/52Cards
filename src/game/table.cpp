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
#include "widgets.hpp"

namespace {

constexpr int kIdShuffle = 100;
constexpr int kIdAuto = 101;
constexpr int kIdMenu = 102;
constexpr int kIdFact = 103;
constexpr int kFactW = 330;      // widest a comparison line may be
constexpr float kFactSeconds = 24;
constexpr int kIdPack = 104;
constexpr int kIdThrow = 105;
constexpr int kIdPutBack = 106;
constexpr int kIdUpgrade = 110;  // + upgrade index
constexpr int kIdSlot = 200;     // + slot, while placing a sticker
constexpr int kIdSticker = 300;  // + slot, a sticker on the row

constexpr float kPi = 3.14159265f;
constexpr int kPitch = 12;       // slot spacing
constexpr int kSectionGap = 3;   // extra space between suit sections
constexpr int kRowW = fc::kCards * kPitch - 1 + (fc::kSuits - 1) * kSectionGap;
constexpr int kEntryH = 32;      // one upgrade in a panel

const char* const kSuitGlyph[4] = {"\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3", "\xE2\x99\xA0"};
const char* const kStar = "\xE2\x98\x85";
const char* const kArrow = " \xE2\x86\x92 ";
const char* const kTimes = "\xC3\x97";
const char* const kDot = " \xC2\xB7 ";

Color upgradeColor(int u) {
    if (fc::isSuitUpgrade(u)) return pal::suit(u);
    if (fc::isRankUpgrade(u)) return pal::goldDark;
    if (u == fc::kSpeed) return pal::skyDeep;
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

float easeOut(float t) { return 1 - (1 - t) * (1 - t); }
float easeInOut(float t) { return t < 0.5f ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t); }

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
    // Try a few: a line has to fit in two rows under the odds.
    for (int tries = 0; tries < 8; ++tries) {
        fact_ = facts_.next(odds_, cycleSeconds());
        factLines_ = font::wrap(fact_.text, kFactW);
        if (factLines_.size() <= 2) break;
    }
    if (factLines_.size() > 2) factLines_.resize(2);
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
    fx_.confetti(L.W, 90, fxRng_);
    fx_.kick(2.0f);
    fx_.showBanner("DECK SEALED", "+" + std::to_string(seals) + " Seals. A fresh deck awaits.", pal::gold, 3.0f);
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
    L.tableTop = L.barH;
    L.tableBottom = L.H - 166;
    const int ty = L.tableTop;
    L.rowX = (L.W - kRowW) / 2;
    L.rowY = L.tableBottom - 64;
    L.deckX = L.rowX + 6;
    L.deckY = ty + 22;
    L.shuffle = {L.rowX + 26, ty + 14, 104, 26};
    L.autoSw = {L.rowX + 26, ty + 46, 104, 15};
    L.pack = {L.rowX + 26, ty + 64, 104, 15};
    L.menu = {L.W - 24, 7, 18, 18};
    L.sumX = L.rowX + 146;
    L.sumY = ty + 12;
    L.oddsRight = L.rowX + kRowW;
    L.panelY = L.tableBottom + 8;
    L.panelH = L.H - L.panelY - 6;
    L.panelW = (L.W - 28) / 3;
    const int x0 = (L.W - (3 * L.panelW + 12)) / 2;
    for (int i = 0; i < 3; ++i) L.panelX[i] = x0 + i * (L.panelW + 6);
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
        fx_.pop(static_cast<float>(L.oddsRight - 40), static_cast<float>(L.sumY + 8), text + " odds", pal::goldLight,
                pal::ink, font::Body, 1.4f, 10);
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
    if (dealer_.timing().interval >= 0.03)
        fx_.dust(static_cast<float>(slotX(pos) + art::kCardW / 2), static_cast<float>(L.rowY + art::kCardH), fxRng_);
}

void TableScreen::onReveal(int pos) {
    fc::GameState& g = app_.game;
    const fc::CardResult& r = deal_.cards[pos];
    fc::creditCard(g, r);
    const double gain = r.points + r.bonus;
    liveGain_ += gain;
    rateBuckets_[rateIndex_] += gain;
    if (gain > 0) gainBump_ = 1.0f;

    const float x = static_cast<float>(slotX(pos) + art::kCardW / 2);
    const float y = static_cast<float>(L.rowY - 2);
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
                const int first = pos - r.combo + 1;
                const float mid = static_cast<float>(slotX(first) + slotX(pos) + art::kCardW) * 0.5f;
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
            fx_.pop(x - kPitch / 2.0f, y - 10, kTimes + std::string("3"), pal::goldLight, pal::ink, font::Body, 1.0f, 12);
        }
        if (fc::rankOf(pos) == 5 && r.points > 0) wiggleType(fc::kLuckySevens);
        const int dealt = deal_.at[pos];
        if (r.match != fc::kExact && (dealt == pos - 1 || dealt == pos + 1)) wiggleType(fc::kNearMiss);
        if (r.completesSuit && liveSection_[fc::suitOf(pos)] < fc::kRanks) wiggleType(fc::kTwelve);
    }

    if (r.completesSuit) {
        const int s = fc::suitOf(pos);
        const int sx = slotX(s * fc::kRanks);
        const float cx = static_cast<float>(sx + (fc::kRanks * kPitch) / 2);
        dealer_.bounce(s * fc::kRanks, (s + 1) * fc::kRanks, 0.025f);
        for (int i = 0; i < 4; ++i)
            fx_.sparkle(static_cast<float>(sx + i * 50), static_cast<float>(L.rowY + 8), 8, pal::suitLight(s), fxRng_, 60);
        // The very first full suit gets the big announcement; after that a
        // bonus number over the section is enough.
        if (g.stats.suitsCompleted == 0 && !firstSuitShown_) {
            firstSuitShown_ = true;
            audio::play(audio::SuitDone);
            fx_.showBanner(std::string(kSuitGlyph[s]) + " " + fc::suitName(s) + " complete!",
                           "Your first full suit: +" + fc::wholeNumber(r.bonus) + " bonus",
                           pal::suitLight(s), 2.4f);
            fx_.kick(2.0f);
        } else {
            audio::play(audio::SuitDone, 0.55f);
            fx_.pop(cx, static_cast<float>(L.rowY - 12),
                    std::string(kSuitGlyph[s]) + " +" + fc::wholeNumber(r.bonus), pal::goldLight,
                    pal::ink, font::Big, 1.2f, 10);
        }
    }
}

void TableScreen::onFinish() {
    fc::GameState& g = app_.game;
    fc::recordDealStats(g, deal_);

    // Deal-wide sticker bonuses, paid now that every card is known.
    float by = static_cast<float>(L.sumY + 52);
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
        fx_.pop(static_cast<float>(L.sumX + font::width(text) / 2), by, text, pal::goldLight, pal::ink, font::Body,
                2.2f, 6);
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
                const float gx = static_cast<float>(slotX(slot) + art::kCardW / 2);
                fx_.sparkle(gx, static_cast<float>(L.rowY - 3), 10, pal::white, fxRng_, 50);
                fx_.pop(gx, static_cast<float>(L.rowY - 12), "Glass broke!", pal::white, pal::ink, font::Body, 1.6f, 10);
            }
        audio::play(audio::Denied, 0.8f, 1.4f);
        refresh();
        app_.saveSoon = true;
    }

    // Found packs.
    if (g.packsFoundNew != 0) {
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
        fx_.pop(static_cast<float>(L.pack.x + font::width(text) / 2), static_cast<float>(L.pack.y + L.pack.h + 6), text,
                pal::goldLight, pal::ink, font::Body, 2.6f, 4);
        fx_.sparkle(static_cast<float>(L.pack.cx()), static_cast<float>(L.pack.cy()), 12, pal::goldLight, fxRng_, 50);
        audio::play(audio::Buy, 0.9f, 1.25f);
        g.packsFoundNew = 0;
        app_.saveSoon = true;
    }

    if (deal_.exact > bestBefore_ && g.stats.deals > 1 && !deal_.perfect) {
        const int gw = font::width("+" + fc::wholeNumber(liveGain_), font::Big);
        fx_.pop(static_cast<float>(L.sumX + gw + 60), static_cast<float>(L.sumY + 14),
                "New best: " + std::to_string(deal_.exact) + " " + kStar, pal::goldLight, pal::ink, font::Body, 1.8f, 8);
        audio::play(audio::Toggle, 0.8f, 1.5f);
    }
    if (deal_.perfect) {
        audio::play(audio::Perfect);
        fx_.confetti(L.W, 180, fxRng_);
        fx_.kick(3.0f);
        fx_.showBanner("PERFECT DECK!", "Every card in its place", pal::gold, 3.5f);
        dealer_.bounce(0, fc::kCards, 0.018f);
        autoTimer_ = 4.5f;  // let it sink in before auto-deal carries on
        app_.saveSoon = true;
        if (g.firstPerfectDeal == g.stats.deals) winTimer_ = 3.0f;
    }
}

// ---------------------------------------------------------------- geometry

int TableScreen::slotX(int p) const { return L.rowX + p * kPitch + (p / fc::kRanks) * kSectionGap; }

Vector2 TableScreen::deckTop() const {
    const int layers = std::max(1, std::min(5, (dealer_.inDeck() + 11) / 12));
    return Vector2{static_cast<float>(L.deckX - (layers - 1)), static_cast<float>(L.deckY - (layers - 1))};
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

    // Background below the table.
    art::skyband(0, L.tableBottom, L.W, L.H - L.tableBottom, pal::sky, pal::skyLight);

    const Vector2 shake = fx_.shakeOffset(fxRng_);
    rlPushMatrix();
    rlTranslatef(shake.x, shake.y, 0);
    drawTable();
    fx_.draw();
    rlPopMatrix();

    drawPanels();
    drawTopBar();
    fx_.drawBanner(L.W / 2, L.rowY - 26);
}

void TableScreen::drawTable() {
    const int th = L.tableBottom - L.tableTop;
    art::tablecloth(0, L.tableTop, L.W, th);
    art::rect(0, L.tableBottom - 2, L.W, 2, pal::tableEdge);
    art::rect(0, L.tableBottom, L.W, 2, pal::alpha(pal::ink, 0.18f));

    drawRow();
    drawDeck();
    drawFlyers();  // under the buttons and text, which sit "above" the table
    drawControls();
    drawPackButton();
    drawSummary();
    drawOdds();

    // The hint line above the row (while placing a sticker, its strip instead).
    const bool placing = fc::heldSticker(app_.game) >= 0;
    const std::string h = placing ? std::string() : hint();
    if (placing) drawPlacing();
    if (!h.empty()) {
        const int cx = L.rowX + kRowW / 2;
        const std::string full = "\xC2\xBB " + h;
        const int w = font::width(full);
        const int x = cx - w / 2, y = L.rowY - 17;
        font::draw("\xC2\xBB", x + 1, y + 1, pal::alpha(pal::ink, 0.25f));
        font::draw("\xC2\xBB", x, y, pal::gold);
        const int tx = x + font::width("\xC2\xBB ") + 1;
        font::draw(h, tx + 1, y + 1, pal::alpha(pal::ink, 0.25f));
        font::draw(h, tx, y, pal::onSky);
    }

    // Legend along the bottom of the table.
    const int ly = L.tableBottom - 12;
    const std::vector<widget::Run> legend = {
        {std::string(kStar) + " ", pal::gold},
        {"exact place      ", pal::onSky},
        {std::string(kSuitGlyph[0]) + kSuitGlyph[1] + kSuitGlyph[2] + kSuitGlyph[3] + " ", pal::onSky},
        {"right suit      ", pal::onSky},
        {"\xE2\x96\xA1 ", pal::onSky},
        {"right rank      ", pal::onSky},
        {"\xE2\x96\xAC ", pal::onSky},
        {"lock chance", pal::onSky},
    };
    const int lw = widget::runsWidth(legend);
    widget::drawRuns(legend, L.rowX + kRowW / 2 - lw / 2, ly);
}

void TableScreen::drawRow() {
    const fc::GameState& g = app_.game;
    const float flip = static_cast<float>(dealer_.timing().flip);

    // Suit trays: a faint tint behind each section.
    for (int s = 0; s < fc::kSuits; ++s) {
        const int x = slotX(s * fc::kRanks) - 2;
        const int w = fc::kRanks * kPitch - 1 + 4;
        art::rect(x, L.rowY - 3, w, 37, pal::mix(pal::table, pal::suit(s), 0.14f));
        art::rect(x, L.rowY - 3, w, 1, pal::mix(pal::table, pal::suit(s), 0.30f));
        art::rect(x, L.rowY + 33, w, 1, pal::mix(pal::table, pal::white, 0.25f));
    }

    int hovered = -1;
    for (int p = 0; p < fc::kCards; ++p) {
        const Dealer::Slot& s = dealer_.slot(p);
        const int x = slotX(p);
        int y = L.rowY;
        if (s.bounce >= 0 && s.bounce <= 0.35f && !app_.settings.reducedMotion)
            y -= static_cast<int>(std::lround(std::sin(kPi * s.bounce / 0.35f) * 4));

        switch (s.state) {
        case Dealer::SlotState::Empty:
        case Dealer::SlotState::Incoming: art::cardGhost(x, L.rowY, p); break;
        case Dealer::SlotState::Flipping: {
            const float k = std::clamp(s.t / std::max(flip, 0.001f), 0.0f, 1.0f);
            const float c = std::cos(k * kPi);
            const int w = static_cast<int>(std::lround(std::fabs(c) * art::kCardW));
            const bool faceUp = k >= 0.5f;
            if (w >= art::kCardW) {
                if (faceUp) art::cardFace(x, y, s.card);
                else art::cardBack(x, y);
            } else {
                art::cardNarrow(x, y, std::max(1, w), faceUp);
            }
            break;
        }
        case Dealer::SlotState::Up: art::cardFace(x, y, s.card); break;
        }

        // Reveal glow, then a steady gold ring on exact cards.
        if (s.revealed && shown_) {
            const fc::Match m = deal_.cards[p].match;
            if (m == fc::kExact) {
                art::cardGlow(x, y, pal::alpha(pal::gold, 0.6f + 0.4f * s.flash));
            } else if (s.flash > 0) {
                const Color c = m == fc::kSuitMatch ? pal::suitLight(fc::suitOf(p))
                                                    : (m == fc::kRankMatch ? pal::white : pal::tableLight);
                art::cardGlow(x, y, pal::alpha(c, s.flash));
            }
            // Marker under the card.
            const int my = L.rowY + 20;
            if (m == fc::kExact) art::star(x + 2, my);
            else if (m == fc::kSuitMatch) art::pip(fc::suitOf(p), x + 2, my, pal::suit(fc::suitOf(p)));
            else if (m == fc::kRankMatch) art::hollowSquare(x + 3, my + 1, pal::ink2);
        }

        // Lock meter: how likely this card is to snap into place.
        const double lock = dealOdds_.lock[p];
        const int fill = static_cast<int>(std::lround(lock * art::kCardW));
        const int by = L.rowY + 29;
        art::rect(x, by, art::kCardW, 2, pal::alpha(pal::ink, 0.16f));
        Color bar = pal::suit(fc::suitOf(p));
        if (shimmer_[p] > 0) bar = pal::mix(bar, pal::white, shimmer_[p]);
        art::rect(x, by, fill, 2, bar);
        if (previewSlot_ >= 0 && fc::heldSticker(g) >= 0) {
            // Where the sticker in hand would go: what it changes.
            const double after = previewOdds_.lock[p];
            const int fillAfter = static_cast<int>(std::lround(after * art::kCardW));
            if (after > lock + 1e-9) art::rect(x + fill, by, std::max(1, fillAfter - fill), 2, pal::rgb(0x7FF2A8));
            else if (after < lock - 1e-9) art::rect(x + fillAfter, by, std::max(1, fill - fillAfter), 2, pal::hearts);
        }
        if (shimmer_[p] > 0.5f) art::rect(x, by - 1, art::kCardW, 1, pal::alpha(pal::white, (shimmer_[p] - 0.5f) * 2));

        if (ui::mouseOver(ui::Rect{x - 1, L.rowY - 2, kPitch, 36})) hovered = p;
    }

    const int overSticker = [&] {
        for (const fc::PlacedSticker& st : g.stickers)
            if (st.slot >= 0 && ui::mouseOver(ui::Rect{slotX(st.slot), L.rowY - 7, art::kCardW, 9})) return st.slot;
        return -1;
    }();
    if (overSticker >= 0) hovered = -1;  // the sticker shows its own tooltip
    drawStickers();

    if (hovered >= 0) {
        const int x = slotX(hovered);
        art::frame(x - 2, L.rowY - 2, art::kCardW + 4, art::kCardH + 4, pal::alpha(pal::white, 0.9f));
        slotTip(hovered);
    }

    // Section labels: a paper tag per suit with this deal's exact count.
    for (int s = 0; s < fc::kSuits; ++s) {
        const int cx = slotX(s * fc::kRanks) + (fc::kRanks * kPitch - 1) / 2;
        const int n = shown_ ? liveSection_[s] : 0;
        const bool done = n == fc::kRanks;
        const std::string label = std::string(fc::suitName(s)) + "  " + std::to_string(n) + "/13";
        const int w = font::width(label) + 16;
        const int x = cx - w / 2, y = L.rowY + 37;
        art::rect(x + 1, y + 1, w, 11, pal::alpha(pal::ink, 0.25f));
        art::box(x, y, w, 11, done ? pal::goldLight : pal::paper, pal::ink);
        art::pip(s, x + 3, y + 2, pal::suit(s));
        font::draw(label, x + 13, y + 2, done ? pal::ink : pal::ink2);
    }
}

void TableScreen::drawDeck() {
    const int n = dealer_.inDeck();
    art::box(L.deckX - 5, L.deckY - 9, art::kCardW + 10, art::kCardH + 14, pal::tableDark, pal::tableEdge);
    if (n <= 0) {
        // Every card is out: a dotted outline marks where the deck sits.
        for (int i = 0; i < art::kCardW; i += 2) {
            art::rect(L.deckX + i, L.deckY, 1, 1, pal::tableEdge);
            art::rect(L.deckX + i, L.deckY + art::kCardH - 1, 1, 1, pal::tableEdge);
        }
        for (int i = 0; i < art::kCardH; i += 2) {
            art::rect(L.deckX, L.deckY + i, 1, 1, pal::tableEdge);
            art::rect(L.deckX + art::kCardW - 1, L.deckY + i, 1, 1, pal::tableEdge);
        }
        font::drawCentered("0", L.deckX + art::kCardW / 2, L.deckY + art::kCardH + 8, pal::onSkyMuted, font::Tiny);
        return;
    }
    const int layers = std::max(1, std::min(5, (n + 11) / 12));
    if (dealer_.phase() == Dealer::Phase::Riffle && !app_.settings.reducedMotion) {
        // The riffle: the deck splits in two, the halves bow apart and
        // interleave back together.
        const float k = dealer_.phaseProgress();
        const int split = static_cast<int>(std::lround(std::sin(k * kPi) * 7));
        for (int i = 0; i < 3; ++i) {
            const int lift = (k > 0.5f && (i % 2 == 0)) ? 1 : 0;
            art::cardBack(L.deckX - split - i, L.deckY - i - lift);
            art::cardBack(L.deckX + split - i, L.deckY - i - (1 - lift));
        }
    } else {
        for (int i = 0; i < layers; ++i) art::cardBack(L.deckX - i, L.deckY - i);
    }
    font::drawCentered(std::to_string(n), L.deckX + art::kCardW / 2, L.deckY + art::kCardH + 8, pal::onSky,
                       font::Tiny);
}

void TableScreen::drawFlyers() {
    // Cards drop out of the deck and glide along the table into their slot:
    // a curve that starts heading down and ends heading sideways. Height is
    // shown by a drop shadow that grows as the card rises.
    const Vector2 deck = deckTop();
    for (const Dealer::Flyer& f : dealer_.flyers()) {
        const float k = std::clamp(f.t / std::max(f.dur, 0.001f), 0.0f, 1.0f);
        Vector2 a = deck;
        Vector2 b{static_cast<float>(slotX(f.pos)), static_cast<float>(L.rowY)};
        if (f.gather) std::swap(a, b);
        const float e = f.gather ? easeInOut(k) : easeOut(k);
        const Vector2 c = f.gather ? Vector2{b.x, a.y} : Vector2{a.x, b.y};
        const float u = 1 - e;
        const float x = u * u * a.x + 2 * u * e * c.x + e * e * b.x;
        const float y = u * u * a.y + 2 * u * e * c.y + e * e * b.y;
        const int lift = static_cast<int>(std::lround(std::sin(k * kPi) * 4));
        const int ix = static_cast<int>(std::lround(x)), iy = static_cast<int>(std::lround(y)) - lift;
        const Color sh = pal::alpha(pal::ink, 0.22f);
        art::rect(ix + 1 + lift, iy + 2 + lift, art::kCardW - 2, art::kCardH, sh);
        art::rect(ix + lift, iy + 3 + lift, art::kCardW, art::kCardH - 2, sh);
        art::cardBack(ix, iy);
    }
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
        font::drawCentered("DEALING", r.cx(), r.y + 6, pal::disabledText, font::Big);
    } else {
        font::drawCentered("SHUFFLE", r.cx(), r.y + 6 + off, pal::ink, font::Big);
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
            font::drawCentered("No Auto-Deal", a.cx(), a.y + 4, pal::onSkyMuted);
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
        const int shakeX =
            denied_[fc::kAuto] > 0
                ? static_cast<int>(std::lround(std::sin(denied_[fc::kAuto] * 30.0f) * 2 * denied_[fc::kAuto]))
                : 0;
        const int boff = art::button(a.x + shakeX, a.y, a.w, a.h, afford ? art::ButtonStyle::Gold : art::ButtonStyle::Disabled,
                                     bs.hover || bs.focused, bs.down);
        if (!afford && cost > 0)
            art::rect(a.x + shakeX + 2, a.y + a.h - 3, static_cast<int>((a.w - 4) * std::clamp(g.points / cost, 0.0, 1.0)),
                      1, pal::goldDark);
        font::drawCentered("Auto-Deal " + fc::shortNumber(cost), a.cx() + shakeX, a.y + 4 + boff,
                           afford ? pal::ink : pal::disabledText);
        if (flash_[fc::kAuto] > 0) art::rect(a.x, a.y, a.w, a.h, pal::alpha(pal::goldLight, flash_[fc::kAuto]));
        if (bs.focused) widget::focusRing(a);
        upgradeTip(fc::kAuto);
        return;
    }
    const ui::State as = ui::item(kIdAuto, a);
    if (as.clicked) setAuto(!g.autoDeal);
    art::box(a.x, a.y, a.w, a.h, as.hover || as.focused ? pal::paperHover : pal::paper, pal::ink);
    const int tx = a.x + 5, tyy = a.y + 3;
    art::box(tx, tyy, 19, 9, g.autoDeal ? pal::clubs : pal::disabled, pal::ink);
    art::rect(g.autoDeal ? tx + 11 : tx + 2, tyy + 2, 6, 5, pal::white);
    // Short label: "AUTO-DEAL: OFF" does not fit the 104 px switch.
    const int labelMid = (tx + 24 + a.x + a.w - 4) / 2;
    font::drawCentered(g.autoDeal ? "AUTO: ON" : "AUTO: OFF", labelMid, a.y + 4, g.autoDeal ? pal::ink : pal::muted);
    if (as.focused) widget::focusRing(a);
    ui::tip(kIdAuto, {{g.autoDeal ? "Auto-Deal is on" : "Auto-Deal is off", pal::ink},
                      {"Deals again by itself after every deal.", pal::ink2},
                      {"Key: A   Gamepad: Y", pal::muted}});
}

void TableScreen::drawSummary() {
    const int x = L.sumX, y = L.sumY;
    const bool busy = dealer_.busy();
    const char* label = shown_ ? (busy ? "THIS DEAL" : "LAST DEAL")
                               : (app_.game.stats.deals > 0 ? "WELCOME BACK" : "NO DEAL YET");
    font::draw(label, x, y, pal::onSkyMuted);

    const std::string gain = "+" + fc::wholeNumber(liveGain_);
    const int bump = gainBump_ > 0.5f ? 1 : 0;
    font::drawOutline(gain, x, y + 11 - bump, pal::gold, pal::ink, font::Big);
    font::draw("pts", x + font::width(gain, font::Big) + 4, y + 18 - bump, pal::onSky);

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
    widget::drawRuns(counts, x, y + 31);
    ui::tipArea(ui::Rect{x, y, 260, 40},
                {{"Scoring", pal::ink},
                 {std::string(kStar) + " Exact place: " + fc::wholeNumber(fc::balance().exactPoints) +
                      " points, times its place in an unbroken run (the 5th star in a row scores 50).",
                  pal::ink2},
                 {"Right suit only: " + fc::wholeNumber(fc::balance().suitPoints) +
                      "   Right rank only: " + fc::wholeNumber(fc::balance().rankPoints),
                  pal::ink2},
                 {"A whole suit exact in one deal: +" + fc::wholeNumber(fc::balance().suitBonus),
                  pal::ink2}});
}

void TableScreen::drawOdds() {
    const int right = L.oddsRight, y = L.sumY;
    font::drawRight("PERFECT DEAL ODDS", right, y, pal::onSkyMuted);
    // "1 in 80.7" big, then the scale word ("unvigintillion") small beside it.
    const double shownP = std::pow(10.0, oddsLogShown_);
    const fc::OddsWords ow = fc::oddsWords(shownP);
    const int sw = ow.scale.empty() ? 0 : font::width(ow.scale) + 4;
    const int vw = font::width(ow.number, font::Big);
    font::drawOutline(ow.number, right - sw - vw, y + 11, pal::goldLight, pal::ink, font::Big);
    if (!ow.scale.empty()) font::drawRight(ow.scale, right, y + 18, pal::goldLight);

    // Progress from 1 in 52! (empty) to certainty (full), on a log scale.
    const int bw = 168, bx = right - bw, by = y + 31;
    art::box(bx, by, bw, 6, pal::ink2, pal::ink);
    const double minLog = std::log10(fc::uniformPerfectProbability());
    const double k = std::clamp(1.0 - oddsLogShown_ / minLog, 0.0, 1.0);
    const int fw = static_cast<int>((bw - 2) * k);
    art::rect(bx + 1, by + 1, fw, 4, pal::gold);
    art::rect(bx + 1, by + 1, fw, 1, pal::goldLight);
    for (int i = 1; i < 7; ++i) art::rect(bx + (bw * i) / 7, by + 1, 1, 4, pal::alpha(pal::ink, 0.35f));

    const double wait = cycleSeconds() / std::max(odds_, 1e-300);
    font::drawRight("Expected wait: " + fc::waitWords(wait), right, y + 41, pal::onSkyMuted);

    // The full number, written out, for the curious.
    const fc::GameState& g = app_.game;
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
    ui::tipArea(ui::Rect{right - 180, y, 180, 50}, tip);

    // The comparison: fades in, and changes on a click. While a sticker is
    // being placed its strip sits here instead.
    if (fc::heldSticker(g) >= 0) return;
    const int lh = 9, fy = y + 53;
    const int fwMax = [&] {
        int m = 0;
        for (const std::string& l : factLines_) m = std::max(m, font::width(l));
        return m;
    }();
    const ui::Rect fr{right - fwMax - 2, fy - 1, fwMax + 4, lh * static_cast<int>(factLines_.size()) + 1};
    const ui::State fs = ui::item(kIdFact, fr);
    const float a = std::clamp(factAge_ * 2.5f, 0.0f, 1.0f);
    for (size_t i = 0; i < factLines_.size(); ++i)
        font::drawRight(factLines_[i], right, fy + static_cast<int>(i) * lh,
                        pal::alpha(fs.hover ? pal::white : pal::onSky, a));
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

void TableScreen::drawTopBar() {
    const fc::GameState& g = app_.game;
    art::skyband(0, 0, L.W, L.barH, pal::skyDeep, pal::mix(pal::skyDeep, pal::sky, 0.4f));
    art::rect(0, L.barH - 2, L.W, 2, pal::mix(pal::skyDeep, pal::ink, 0.35f));

    // Logo
    font::drawOutline("52", 8, 8, pal::gold, pal::ink, font::Big);
    const int cx = 8 + font::width("52", font::Big) + 6;
    font::drawOutline("CARDS", cx, 8, pal::paper, pal::ink, font::Big);

    // Points and the recent rate.
    const int px = cx + font::width("CARDS", font::Big) + 22;
    const std::string pts = fc::shortNumber(std::floor(g.points));
    font::drawOutline(pts, px, 8, pal::gold, pal::ink, font::Big);
    int ex = px + font::width(pts, font::Big) + 4;
    font::draw("pts", ex, 15, pal::onSky);
    ex += font::width("pts") + 8;
    if (rate_ > 0.05) font::draw("+" + fc::shortNumber(std::round(rate_)) + "/s", ex, 15, pal::onSkyMuted);
    ui::tipArea(ui::Rect{px, 4, ex + 40 - px, 24},
                {{"Points: " + fc::wholeNumber(g.points), pal::ink},
                 {"Spend them on upgrades below.", pal::ink2},
                 {"", pal::ink},
                 {"Earned in total: " + fc::wholeNumber(g.stats.earned), pal::muted},
                 {"Last 20 seconds: " + fc::shortNumber(std::round(rate_)) + " per second", pal::muted}});

    // Deal counter and play time.
    const int rx = L.menu.x - 8;
    const std::string deck =
        g.meta.decks.empty() ? std::string() : "Deck " + std::to_string(g.meta.decks.size() + 1) + kDot;
    font::drawRight(deck + "Deal " + fc::withCommas(g.stats.deals), rx, 6, pal::onSky);
    font::drawRight(fc::durationText(g.stats.playSeconds), rx, 17, pal::onSkyMuted);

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

// ---------------------------------------------------------------- panels

void TableScreen::drawPanels() {
    static const char* const kTitles[3] = {"Suits", "Court cards", "Dealer"};
    static const char* const kSubs[3] = {"13 cards each", "stack with suits", ""};
    for (int i = 0; i < 3; ++i) {
        const int x = L.panelX[i], y = L.panelY, w = L.panelW, h = L.panelH;
        art::panel(x, y, w, h, true);
        font::draw(kTitles[i], x + 8, y + 5, pal::ink);
        font::drawRight(kSubs[i], x + w - 8, y + 5, pal::muted);
        art::dottedH(x + 6, y + 15, w - 12, pal::muted);
    }
    const int ey = L.panelY + 18;
    for (int k = 0; k < 4; ++k) drawUpgrade(fc::kHearts + k, L.panelX[0] + 2, ey + k * kEntryH, L.panelW - 4);
    for (int k = 0; k < 4; ++k) drawUpgrade(fc::kJacks + k, L.panelX[1] + 2, ey + k * kEntryH, L.panelW - 4);
    drawUpgrade(fc::kSpeed, L.panelX[2] + 2, ey, L.panelW - 4);
    drawUpgrade(fc::kSort, L.panelX[2] + 2, ey + kEntryH, L.panelW - 4);
    const int ry = ey + 2 * kEntryH + 2;
    drawRecords(L.panelX[2] + 2, ry, L.panelW - 4, L.panelY + L.panelH - ry - 3);
}

void TableScreen::drawUpgradeIcon(int u, int x, int y) {
    if (fc::isSuitUpgrade(u)) {
        art::box(x, y, 18, 18, pal::suit(u), pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
        art::pip(u, x + 6, y + 5, pal::white);
    } else if (fc::isRankUpgrade(u)) {
        art::box(x, y, 18, 18, pal::gold, pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::goldLight);
        const char* label = fc::rankLabel(fc::rankForUpgrade(u));
        font::drawCentered(label, x + 9, y + 2, pal::ink, font::Big);
    } else if (u == fc::kSpeed) {
        art::box(x, y, 18, 18, pal::skyLight, pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
        font::draw("\xC2\xBB", x + 6, y + 6, pal::white);
        font::draw("\xC2\xBB", x + 3, y + 6, pal::alpha(pal::white, 0.5f));
    } else if (u == fc::kSort) {
        // Four little piles, one per suit.
        art::box(x, y, 18, 18, pal::paper, pal::ink);
        for (int k = 0; k < 4; ++k) {
            const int px = x + 2 + k * 4, h = 6 + (k % 2) * 2;
            art::rect(px, y + 15 - h, 3, h, pal::suit(k));
            art::rect(px, y + 15 - h, 3, 1, pal::alpha(pal::white, 0.4f));
        }
    } else {
        art::box(x, y, 18, 18, pal::clubs, pal::ink);
        art::rect(x + 1, y + 1, 16, 1, pal::alpha(pal::white, 0.35f));
        font::draw("\xE2\x88\x9E", x + 5, y + 6, pal::white);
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

    const ui::Rect r{x, y, w, kEntryH - 1};
    const ui::State st = ui::item(kIdUpgrade + u, r);
    if (st.clicked || (st.repeat && !ownedAuto && afford)) {
        if (ownedAuto) setAuto(!g.autoDeal);
        else tryBuy(u);
    }

    if (st.hover || st.focused) art::rect(x + 1, y, w - 2, kEntryH - 1, pal::paperHover);
    if (flash_[u] > 0) art::rect(x + 1, y, w - 2, kEntryH - 1, pal::alpha(pal::goldLight, flash_[u]));
    if (y > L.panelY + 20) art::dottedH(x + 4, y - 1, w - 8, pal::paperShade);

    drawUpgradeIcon(u, x + 4, y + 6);

    // Name and level
    const int tx = x + 27;
    const int bx = x + w - 60;  // cost button
    font::draw(fc::upgradeName(u), tx, y + 4, pal::ink);
    if (u != fc::kAuto) font::drawRight("Lv " + std::to_string(lv), bx - 5, y + 4, maxed ? pal::goldDark : pal::muted);

    // What it does now, and next.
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
    widget::drawRuns(fx, tx, y + 14);

    // Level pips
    if (u != fc::kAuto) {
        const int barX = tx, barY = y + 25, barW = bx - 6 - tx;
        const int seg = std::max(1, (barW + 1) / mx - 1);
        const Color on = upgradeColor(u);
        const int cap = fc::levelCap(g, u);
        for (int i = 0; i < mx; ++i)
            art::rect(barX + i * (seg + 1), barY, seg, i < cap ? 3 : 1, i < lv ? on : pal::paperShade);
    }

    // Cost button (a switch once Auto-Deal is owned).
    const int shakeX = denied_[u] > 0 ? static_cast<int>(std::lround(std::sin(denied_[u] * 30.0f) * 2 * denied_[u])) : 0;
    const int bY = y + 6;
    art::ButtonStyle style = art::ButtonStyle::Disabled;
    if (ownedAuto) style = art::ButtonStyle::Paper;
    else if (afford) style = art::ButtonStyle::Gold;
    const int off = art::button(bx + shakeX, bY, 56, 18, style, st.hover || st.focused, st.down);
    if (!maxed && !afford && !ownedAuto && cost > 0) {
        // Progress towards affording it.
        const int fw = static_cast<int>(52 * std::clamp(g.points / cost, 0.0, 1.0));
        art::rect(bx + shakeX + 2, bY + 15, fw, 1, pal::goldDark);
    }
    std::string label;
    Color lc = pal::ink;
    if (ruled && !ownedAuto) {
        label = "RULE";
        lc = pal::muted;
    } else if (maxed && !ownedAuto) {
        label = std::string(kStar) + " MAX";
        lc = pal::goldDark;
    } else if (ownedAuto) {
        label = g.autoDeal ? "ON" : "OFF";
        lc = g.autoDeal ? pal::clubs : pal::muted;
    } else {
        label = fc::shortNumber(cost);
        lc = afford ? pal::ink : pal::disabledText;
    }
    font::drawCentered(label, bx + shakeX + 28, bY + 6 + off, lc);
    if (st.focused) widget::focusRing(r);
    upgradeTip(u);
}

void TableScreen::drawRecords(int x, int y, int w, int h) {
    const fc::GameState& g = app_.game;
    const fc::Stats& s = g.stats;
    art::dottedH(x + 4, y - 1, w - 8, pal::paperShade);
    font::draw("Records", x + 6, y + 3, pal::muted);
    const int half = (w - 12) / 2;
    auto row = [&](int col, int line, const std::string& label, const std::string& value, Color vc) {
        const int lx = x + 6 + col * (half + 4), ly = y + 14 + line * 10;
        font::draw(label, lx, ly, pal::muted);
        font::drawRight(value, lx + half - 2, ly, vc);
    };
    row(0, 0, "Deals", fc::withCommas(s.deals), pal::ink);
    row(1, 0, "Best deal", std::to_string(s.bestExact) + kStar, pal::ink);
    row(0, 1, "Best run", kTimes + std::to_string(s.bestCombo), pal::ink);
    row(1, 1, "Full suits", fc::withCommas(s.suitsCompleted), pal::ink);
    row(0, 2, "Per deal", fc::shortNumber(std::round(expect_.points)), pal::ink);
    row(1, 2, "Perfect", fc::withCommas(s.perfectDecks), s.perfectDecks > 0 ? pal::goldDark : pal::ink);

    const int sy = y + 46, sh = h - 48;
    if (fc::canSeal(g) && sh >= 6) {
        // Seal meter: what sealing pays now, and the bonus filling up.
        const int bonus = fc::sealBonus(g), due = fc::ruleRewardDue(g);
        const int total = fc::sealsForDeck(g) + due;
        font::draw("Seal: +" + std::to_string(total) + " Seals", x + 6, sy, pal::goldDark);
        font::drawRight("bonus " + std::to_string(bonus) + "/10", x + w - 6, sy, pal::muted);
        const int mw = w - 12, my = sy + 10;
        art::rect(x + 6, my, mw, 3, pal::paperShade);
        art::rect(x + 6, my, mw * bonus / 10, 3, pal::gold);
        ui::tipArea(ui::Rect{x, sy - 2, w, 16},
                    {{"Seal this deck", pal::ink},
                     {"Sealing pays 10 Seals, plus 1 for every 5 more perfect decks (up to +10).", pal::ink2},
                     {due > 0 ? "House Rule reward: +" + std::to_string(due) + " Seals" : "", pal::clubs},
                     {"Seals buy permanent talents in the Workshop.", pal::ink2},
                     {"Points and upgrades start over; Seals and talents stay.", pal::muted},
                     {"Seal from the menu (Esc).", pal::muted}});
    } else if (sh >= 6 && !g.history.empty()) {
        // Sparkline: exact cards in each of the recent deals.
        const int n = std::min<int>(static_cast<int>(g.history.size()), (w - 12) / 2);
        const int start = static_cast<int>(g.history.size()) - n;
        for (int i = 0; i < n; ++i) {
            const int v = g.history[start + i];
            const int bh = std::max(1, v * sh / fc::kCards);
            art::rect(x + 6 + i * 2, sy + sh - bh, 1, bh, v == fc::kCards ? pal::gold : pal::skyLight);
        }
        art::rect(x + 6, sy + sh, (w - 12), 1, pal::paperShade);
    }
    ui::tipArea(ui::Rect{x, y, w, h},
                {{"Records", pal::ink},
                 {"Exact cards in total: " + fc::withCommas(s.exactCards), pal::ink2},
                 {"Average per deal: " + fixed1(s.deals ? static_cast<double>(s.exactCards) / s.deals : 0), pal::ink2},
                 {"Expected right now: " + fixed1(expect_.exact) + " exact, " +
                      fc::wholeNumber(expect_.points) + " points per deal",
                  pal::ink2},
                 {"Points earned: " + fc::wholeNumber(s.earned), pal::ink2},
                 {"Play time: " + fc::durationText(s.playSeconds), pal::ink2},
                 {"The bars show exact cards in your recent deals.", pal::muted}});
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
        t.push_back({"Every suit needs its own: a suit can find its section by luck, but never its order.", pal::muted});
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
        t.push_back({std::string("Quick Hands") + lvText, pal::skyDeep});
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
        t.push_back({"Cards that don't lock get pulled into their own suit's section, for every suit.", pal::ink2});
        t.push_back({"The sections share the row: once three suits are home, the last pile fills itself.",
                     pal::muted});
        t.push_back({"", pal::ink});
        t.push_back({"Pull to section: " + pct(fc::suitSort(lv)) + (maxed ? "" : kArrow + pct(fc::suitSort(lv + 1))),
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
        t.push_back({"Otherwise pulled into the " + std::string(fc::suitName(s)) + " section: " + pct(sort), pal::muted});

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
    ui::tipArea(ui::Rect{slotX(p) - 1, L.rowY - 2, kPitch, 36}, t);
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
    const float x = static_cast<float>(slotX(slot) + art::kCardW / 2);
    fx_.sparkle(x, static_cast<float>(L.rowY - 3), 8, widget::stickerFill(type), fxRng_, 40);
    if (r == fc::PlaceResult::Replaced)
        fx_.pop(x, static_cast<float>(L.rowY - 12), "Peeled off " + peeled, pal::white, pal::ink, font::Body, 1.4f, 10);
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
        const int x = slotX(st.slot);
        int y = L.rowY - 7;
        const float w = wiggle_[st.slot];
        if (w > 0 && !app_.settings.reducedMotion) y -= static_cast<int>(std::lround(std::sin(w * kPi) * 3));
        const bool inert = st.type == fc::kMirror && fc::effectiveSticker(g, i) < 0;
        widget::sticker(st.type, st.foil, x + 1, y, 1, inert ? 0.6f : 1.0f);
        if (w > 0.6f) art::frame(x, y - 1, 11, 11, pal::alpha(pal::white, (w - 0.6f) * 2.5f));
        if (holding) continue;  // the slots take the clicks while placing
        // Click to pick it up and move it.
        const ui::Rect r{x, L.rowY - 7, art::kCardW, 9};
        const ui::State s = ui::item(kIdSticker + st.slot, r, true, false);
        if (s.hover) art::frame(x, L.rowY - 8, 11, 11, pal::white);
        std::vector<ui::TipLine> tip = widget::stickerLines(st.type, st.foil);
        if (st.type == fc::kMirror) {
            const int eff = fc::effectiveSticker(g, i);
            tip.push_back({eff >= 0 ? std::string("Copying: ") + fc::stickerName(eff) : "Nothing to its left to copy.",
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
    const int shakeX = packDenied_ > 0 ? static_cast<int>(std::lround(std::sin(packDenied_ * 30.0f) * 2 * packDenied_)) : 0;
    const art::ButtonStyle style = holding ? art::ButtonStyle::Disabled
                                           : (found ? art::ButtonStyle::Gold
                                                    : (afford ? art::ButtonStyle::Paper : art::ButtonStyle::Disabled));
    const int off = art::button(a.x + shakeX, a.y, a.w, a.h, style, st.hover || st.focused, st.down);
    if (!found && !afford && !holding && price > 0)
        art::rect(a.x + shakeX + 2, a.y + a.h - 3, static_cast<int>((a.w - 4) * std::clamp(g.points / price, 0.0, 1.0)),
                  1, pal::goldDark);
    // A little sticker on the button, then the words.
    widget::sticker(fc::kSpotlight, found && static_cast<int>(app_.clock * 2) % 2 == 0, a.x + shakeX + 4, a.y + 3 + off);
    std::string label;
    if (holding) label = "Placing...";
    else if (found) label = "Open pack (" + std::to_string(g.packsWaiting) + ")";
    else label = "Stickers " + fc::shortNumber(price);
    font::drawCentered(label, a.cx() + shakeX + 6, a.y + 4 + off, holding || !afford ? pal::disabledText : pal::ink);
    if (st.focused) widget::focusRing(a);

    std::vector<ui::TipLine> t = {
        {"Sticker packs", pal::ink},
        {"Each pack shows " + std::to_string(fc::packSize(g)) + " stickers: keep one and stick it on the row.", pal::ink2},
        {"Stickers bend the rules for this deck, and come off when you seal it.", pal::ink2},
        {"", pal::ink},
        {"On the row: " + std::to_string(fc::stickersPlaced(g)) + " of " + std::to_string(fc::stickerSpots(g)) +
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
        const ui::Rect r{slotX(p) - 1, L.rowY - 9, kPitch, 45};
        const ui::State st = ui::item(kIdSlot + p, r);
        if (st.hover || st.focused) target = p;
        if (st.clicked) {
            placeAt(p);
            ui::setLayer(0);
            return;
        }
    }
    previewAt(target);

    // The strip: the sticker, what it does, and the way out.
    const int sx = L.rowX + 140, sy = L.sumY + 49, sw = kRowW - 140, sh = 28;
    const int shakeX = placeDenied_ > 0 ? static_cast<int>(std::lround(std::sin(placeDenied_ * 30.0f) * 2 * placeDenied_)) : 0;
    art::rect(sx + 1 + shakeX, sy + 1, sw, sh, pal::alpha(pal::ink, 0.25f));
    art::box(sx + shakeX, sy, sw, sh, pal::paper, pal::ink);
    widget::sticker(held.type, held.foil, sx + 5 + shakeX, sy + 5, 2);
    const int tx = sx + 28 + shakeX;
    const int bw = 62, bh = 13, by = sy + sh - bh - 3;
    const int textW = sw - 28 - 2 * bw - 14;
    std::vector<widget::Run> head = {{fc::stickerName(held.type), pal::ink},
                                     {kDot + std::string(fc::rarityName(fc::stickerRarity(held.type))),
                                      fc::stickerRarity(held.type) == fc::kRare ? pal::goldDark : pal::muted}};
    if (held.foil) head.push_back({kDot + std::string("foil"), pal::goldDark});
    widget::drawRuns(head, tx, sy + 3);
    const std::vector<std::string> lines = font::wrap(fc::stickerText(held.type), textW);
    for (size_t i = 0; i < lines.size() && i < 2; ++i)
        font::draw(lines[i], tx, sy + 12 + static_cast<int>(i) * 8, pal::ink2);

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
            say = "Row full: pick a sticker to replace";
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
        say = full ? "Row full: stick it over an old sticker" : (heldFrom_ >= 0 ? "Click a slot to move it" : "Click a slot to stick it on");
        say += " (" + std::to_string(fc::stickersPlaced(g)) + "/" + std::to_string(fc::stickerSpots(g)) + ")";
    }
    font::drawRight(say, sx + sw - 6 + shakeX, sy + 3, sc);

    const int b1 = sx + sw - 2 * bw - 9 + shakeX, b2 = sx + sw - bw - 5 + shakeX;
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

    // The sticker in hand follows the pointer, or sits on the chosen slot.
    if (target >= 0) {
        widget::sticker(held.type, held.foil, slotX(target) + 1, L.rowY - 9, 1, 0.9f);
        art::frame(slotX(target) - 1, L.rowY - 10, 13, 47, pal::alpha(pal::white, 0.8f));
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
    if (!boughtAny && canBuyAny) return "You can afford an upgrade: click one below, or press its number key.";
    if (!boughtAny) return "Stars in a row multiply: the 5th star in a run scores 50.";
    if (g.lv[fc::kSpeed] == 0 && g.stats.deals >= 3) return "Quick Hands deals faster: more deals, more points.";
    if (g.lv[fc::kAuto] == 0 && fc::canAfford(g, fc::kAuto))
        return "Auto-Deal is affordable: click it under SHUFFLE, or press A.";
    if (courtSum == 0 && suitMax >= 3) return "Court upgrades stack with suits: a Queen of Hearts gets both.";
    if (g.lv[fc::kAuto] > 0 && !g.autoDeal) return "Auto-Deal is off. Press A to switch it on.";
    if (g.lv[fc::kSort] == 0 && suitMax >= 4) return "Tidy Piles pulls stray cards into their own suit's section.";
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
        "A whole suit in place pays a big bonus.",
        "The bar under each card shows its lock chance.",
        "Hover an upgrade to see how it changes the perfect-deal odds.",
        "The bars in Records show your recent deals.",
    };
    const int i = static_cast<int>(app_.clock / 14.0) % 5;
    return kTips[i];
}
