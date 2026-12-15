#include "rules.hpp"

#include <algorithm>
#include <cmath>

#include "stickers.hpp"

namespace fc {

namespace {

const char* const kRankLabels[kRanks] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
const char* const kRankNames[kRanks] = {"Two", "Three", "Four", "Five", "Six", "Seven", "Eight",
                                        "Nine", "Ten", "Jack", "Queen", "King", "Ace"};
const char* const kRankPlurals[kRanks] = {"Twos", "Threes", "Fours", "Fives", "Sixes", "Sevens", "Eights",
                                          "Nines", "Tens", "Jacks", "Queens", "Kings", "Aces"};
const char* const kSuitNames[kSuits] = {"Hearts", "Diamonds", "Clubs", "Spades"};
const char* const kSuitSingular[kSuits] = {"Heart", "Diamond", "Club", "Spade"};
const char* const kUpgradeNames[kUpgradeCount] = {"Hearts", "Diamonds", "Clubs", "Spades", "Jacks",
                                                  "Queens", "Kings", "Aces", "Quick Hands", "Tidy Piles", "Auto-Deal"};

double factorial(int n) {
    static const auto table = [] {
        std::array<double, kCards + 1> t{};
        t[0] = 1;
        for (int i = 1; i <= kCards; ++i) t[i] = t[i - 1] * i;
        return t;
    }();
    return table[n];
}

double curve(int level, int maxLv, double top, double shape) {
    if (level <= 0) return 0;
    if (level >= maxLv) return top;
    return top * std::pow(static_cast<double>(level) / maxLv, shape);
}

// Rounds a price to two significant figures so it reads cleanly.
double tidy(double c) {
    if (c < 100) return std::round(c);
    const double mag = std::pow(10.0, std::floor(std::log10(c)) - 1);
    return std::round(c / mag) * mag;
}

} // namespace

const char* rankLabel(int r) { return kRankLabels[r]; }
const char* rankName(int r) { return kRankNames[r]; }
const char* rankPlural(int r) { return kRankPlurals[r]; }
const char* suitName(int s) { return kSuitNames[s]; }
const char* suitSingular(int s) { return kSuitSingular[s]; }
std::string cardName(int c) { return std::string(rankName(rankOf(c))) + " of " + suitName(suitOf(c)); }

int rankUpgradeFor(int rank) { return rank >= kJackRank ? kJacks + (rank - kJackRank) : -1; }
int rankForUpgrade(int u) { return kJackRank + (u - kJacks); }

Balance& balance() {
    static Balance b;
    return b;
}

const char* upgradeName(int u) { return kUpgradeNames[u]; }

int maxLevel(int u) {
    const Balance& b = balance();
    if (isSuitUpgrade(u)) return b.suitMax;
    if (isRankUpgrade(u)) return b.rankMax;
    if (u == kSpeed) return b.speedMax;
    if (u == kSort) return b.sortMax;
    return 1;  // kAuto
}

double upgradeCost(int u, int level) {
    const Balance& b = balance();
    if (isSuitUpgrade(u)) return tidy(b.suitCostBase * std::pow(b.suitCostGrowth, level));
    if (isRankUpgrade(u)) return tidy(b.rankCostBase * std::pow(b.rankCostGrowth, level));
    if (u == kSpeed) return tidy(b.speedCostBase * std::pow(b.speedCostGrowth, level));
    if (u == kSort) return tidy(b.sortCostBase * std::pow(b.sortCostGrowth, level));
    return b.autoCost;
}

double suitLock(int level) {
    const Balance& b = balance();
    return curve(level, b.suitMax, b.suitLockTop, b.suitLockShape);
}

double suitSort(int level) {
    const Balance& b = balance();
    return curve(level, b.sortMax, b.sortTop, 1.0);
}

double rankLock(int level) {
    const Balance& b = balance();
    return curve(level, b.rankMax, b.rankLockTop, b.rankLockShape);
}

double lockChance(const Levels& lv, int card) {
    // Suit and court upgrades stack: the card stays loose only if both fail.
    const double s = suitLock(lv[suitOf(card)]);
    const int ru = rankUpgradeFor(rankOf(card));
    const double r = ru >= 0 ? rankLock(lv[ru]) : 0.0;
    return 1.0 - (1.0 - s) * (1.0 - r);
}

double sortChance(const Levels& lv, int) { return suitSort(lv[kSort]); }

DealTiming dealTiming(int speedLevel) {
    const Balance& b = balance();
    const double t = std::clamp(static_cast<double>(speedLevel) / b.speedMax, 0.0, 1.0);
    DealTiming d{};
    d.interval = b.intervalStart * std::pow(b.intervalEnd / b.intervalStart, t);
    d.flight = std::clamp(d.interval * 2.4, 0.10, 0.42);
    d.flip = std::clamp(d.interval * 1.3, 0.08, 0.22);
    d.gather = std::clamp(d.interval * 1.6, 0.10, 0.28);
    d.riffle = std::clamp(d.interval * 2.2, 0.12, 0.40);
    d.autoPause = std::clamp(d.interval * 5.0, 0.35, 1.0);
    return d;
}

DealOdds dealOdds(const Levels& lv) {
    DealOdds o;
    for (int c = 0; c < kCards; ++c) o.lock[c] = lockChance(lv, c);
    for (int s = 0; s < kSuits; ++s) o.sort[s] = sortChance(lv, s);
    return o;
}

Arrangement generateDeal(const Levels& lv, Rng& rng) { return generateDeal(dealOdds(lv), rng); }

Arrangement generateDeal(const DealOdds& odds, Rng& rng) {
    Arrangement at;
    at.fill(-1);

    // 1. Locks.
    int loose[kCards];
    int nLoose = 0;
    for (int c = 0; c < kCards; ++c) {
        if (rng.chance(odds.lock[c])) at[c] = static_cast<int8_t>(c);
        else loose[nLoose++] = c;
    }

    // 2. Sorting. A position is free exactly when its own card is loose, so a
    // suit's section has as many free slots as that suit has loose cards, and
    // only that suit's cards can take them here: a sorted card always fits.
    int rest[kCards];
    int nRest = 0;
    for (int i = nLoose - 1; i > 0; --i) std::swap(loose[i], loose[rng.below(i + 1)]);
    for (int i = 0; i < nLoose; ++i) {
        const int c = loose[i];
        const int s = suitOf(c);
        if (rng.chance(odds.sort[s])) {
            int free[kRanks];
            int nFree = 0;
            for (int p = s * kRanks; p < (s + 1) * kRanks; ++p)
                if (at[p] < 0) free[nFree++] = p;
            if (nFree > 0) {  // always true, kept as a guard
                at[free[rng.below(nFree)]] = static_cast<int8_t>(c);
                continue;
            }
        }
        rest[nRest++] = c;
    }

    // 3. A fair shuffle of whatever is left into the gaps.
    for (int i = nRest - 1; i > 0; --i) std::swap(rest[i], rest[rng.below(i + 1)]);
    int k = 0;
    for (int p = 0; p < kCards; ++p)
        if (at[p] < 0) at[p] = static_cast<int8_t>(rest[k++]);
    return at;
}

bool isValidArrangement(const Arrangement& at) {
    std::array<bool, kCards> seen{};
    for (int p = 0; p < kCards; ++p) {
        const int c = at[p];
        if (c < 0 || c >= kCards || seen[c]) return false;
        seen[c] = true;
    }
    return true;
}

DealResult scoreDeal(const Arrangement& at, double multiplier) {
    ScoreContext ctx;
    ctx.multiplier = multiplier;
    return scoreDeal(at, ctx);
}

DealResult scoreDeal(const Arrangement& at, const ScoreContext& ctx) {
    const Balance& b = balance();
    DealResult r;
    r.at = at;
    int run = 0;
    std::array<int, kSuits> exactInSuit{};
    for (int p = 0; p < kCards; ++p) {
        const int c = at[p];
        CardResult& cr = r.cards[p];
        if (c == p) {
            ++run;
            cr.match = kExact;
            cr.combo = static_cast<uint8_t>(run);
            cr.points = b.exactPoints * run * ctx.exactMult[p];
            ++r.exact;
            ++exactInSuit[suitOf(p)];
            r.bestCombo = std::max(r.bestCombo, run);
        } else {
            if (!ctx.keepsRun[p]) run = 0;
            if (suitOf(c) == suitOf(p)) {
                cr.match = kSuitMatch;
                cr.points = b.suitPoints;
                ++r.suitOnly;
            } else if (rankOf(c) == rankOf(p)) {
                cr.match = kRankMatch;
                cr.points = b.rankPoints;
                ++r.rankOnly;
            }
            if (ctx.nearMissPoints > 0 && (c == p - 1 || c == p + 1))
                cr.points = std::max(cr.points, ctx.nearMissPoints);
        }
        cr.points *= ctx.rankMult[rankOf(p)];
        // The last slot of a section decides whether the whole suit landed.
        if (rankOf(p) == kRanks - 1 && exactInSuit[suitOf(p)] >= ctx.suitBonusNeed) {
            cr.completesSuit = true;
            cr.bonus = b.suitBonus;
            r.suitComplete[suitOf(p)] = true;
            ++r.suitsCompleted;
        }
    }
    // Pairs need both cards, so they are paid once the row is known.
    for (int p = 0; p + 1 < kCards; ++p)
        if (ctx.pairStart[p] && r.cards[p].match == kExact && r.cards[p + 1].match == kExact) {
            r.cards[p].points *= ctx.pairMult;
            r.cards[p + 1].points *= ctx.pairMult;
        }
    double cards = 0;
    for (CardResult& cr : r.cards) {
        cr.points *= ctx.multiplier;
        cr.bonus *= ctx.multiplier;
        cards += cr.points + cr.bonus;
    }
    r.perfect = r.exact == kCards;

    // Deal-wide stickers multiply what the cards paid, one after another.
    double running = cards;
    auto multiply = [&](DealBonusKind kind, double factor) {
        if (factor <= 1) return;
        const double add = running * (factor - 1);
        r.bonuses.push_back({kind, factor, add});
        r.bonusTotal += add;
        running += add;
    };
    if (ctx.rainbow > 1) {
        bool all = true;
        for (int s = 0; s < kSuits; ++s) all &= exactInSuit[s] >= ctx.rainbowNeed;
        if (all) multiply(kBonusRainbow, ctx.rainbow);
    }
    if (ctx.royal > 1) {
        int courts = 0;
        for (int s = 0; s < kSuits; ++s) {
            bool all = true;
            for (int k = kJackRank; k < kRanks; ++k) all &= r.cards[s * kRanks + k].match == kExact;
            courts += all;
        }
        if (courts > 0) multiply(kBonusRoyal, std::pow(ctx.royal, courts));
    }
    if (ctx.soClose > 1 && r.exact == kCards - 2) multiply(kBonusClose, ctx.soClose);
    if (ctx.piggy > 0 && running > 0) {
        const double add = std::floor(std::min(ctx.piggy, running));
        if (add > 0) {
            r.bonuses.push_back({kBonusPiggy, 1, add});
            r.bonusTotal += add;
            running += add;
        }
    }
    r.total = running;
    return r;
}

double perfectProbability(const Levels& lv) { return perfectProbability(dealOdds(lv)); }

double perfectProbability(const DealOdds& odds) {
    // For each suit, u = its loose cards (they own exactly the u free slots in
    // its section). Of those, m are sorted: the m sorted cards land on their own
    // slots with probability (u-m)!/u!. The r = u-m unsorted cards from every
    // suit are then shuffled together: all right with probability 1/(sum r)!.
    // w[r] gathers P(u) * P(m | u) * (u-m)!/u! for each suit, and the suits
    // are combined by convolution over r.
    std::array<double, kCards + 1> total{};
    total[0] = 1;
    int span = 0;
    for (int s = 0; s < kSuits; ++s) {
        std::array<double, kRanks + 1> pu{};
        pu[0] = 1;
        for (int i = 0; i < kRanks; ++i) {
            const double p = odds.lock[s * kRanks + i];
            for (int u = i + 1; u >= 0; --u)
                pu[u] = pu[u] * p + (u > 0 ? pu[u - 1] * (1 - p) : 0.0);
        }
        const double q = odds.sort[s];
        std::array<double, kRanks + 1> w{};
        for (int u = 0; u <= kRanks; ++u) {
            if (pu[u] == 0) continue;
            for (int m = 0; m <= u; ++m) {
                const int r = u - m;
                const double binom = factorial(u) / (factorial(m) * factorial(r)) * std::pow(q, m) * std::pow(1 - q, r);
                w[r] += pu[u] * binom * factorial(r) / factorial(u);
            }
        }
        std::array<double, kCards + 1> next{};
        for (int n = 0; n <= span; ++n)
            for (int r = 0; r <= kRanks; ++r) next[n + r] += total[n] * w[r];
        total = next;
        span += kRanks;
    }
    double p = 0;
    for (int n = 0; n <= kCards; ++n) p += total[n] / factorial(n);
    return std::min(1.0, p);
}

double uniformPerfectProbability() { return 1.0 / factorial(kCards); }

bool isMaxed(const GameState& s, int u) { return s.lv[u] >= levelCap(s, u); }

bool canAfford(const GameState& s, int u) { return !isMaxed(s, u) && s.points >= priceOf(s, u); }

bool purchase(GameState& s, int u) {
    if (!canAfford(s, u)) return false;
    s.points -= priceOf(s, u);
    ++s.lv[u];
    if (u == kAuto) s.autoDeal = true;
    return true;
}

void creditCard(GameState& s, const CardResult& r) {
    const double gain = r.points + r.bonus;
    s.points += gain;
    s.stats.earned += gain;
}

void recordDealStats(GameState& s, const DealResult& r) {
    Stats& st = s.stats;
    ++st.deals;
    st.exactCards += r.exact;
    st.bestExact = std::max(st.bestExact, r.exact);
    st.bestCombo = std::max(st.bestCombo, r.bestCombo);
    st.suitsCompleted += r.suitsCompleted;
    if (r.perfect) {
        ++st.perfectDecks;
        if (s.firstPerfectDeal == 0) {
            s.firstPerfectDeal = st.deals;
            s.firstPerfectTime = st.playSeconds;
        }
    }
    s.history.push_back(static_cast<uint8_t>(r.exact));
    if (s.history.size() > static_cast<size_t>(kHistory)) s.history.erase(s.history.begin());

    // Found packs: one for each milestone, once a deck.
    uint32_t reached = 0;
    if (r.suitsCompleted > 0) reached |= 1u << kFoundSuit;
    if (r.bestCombo >= 20) reached |= 1u << kFoundRun20;
    if (r.bestCombo >= 30) reached |= 1u << kFoundRun30;
    if (r.bestCombo >= 40) reached |= 1u << kFoundRun40;
    if (r.perfect) reached |= 1u << kFoundPerfect;
    s.packsFoundNew = reached & ~s.packsFound;
    s.packsFound |= reached;
    for (int k = 0; k < kFoundCount; ++k) s.packsWaiting += (s.packsFoundNew >> k) & 1u;
}

void creditBonus(GameState& s, double points) {
    s.points += points;
    s.stats.earned += points;
}

void applyDeal(GameState& s, const DealResult& r) {
    for (const CardResult& c : r.cards) creditCard(s, c);
    creditBonus(s, r.bonusTotal);
    recordDealStats(s, r);
}

// ---------------------------------------------------------------- endgame

namespace {

struct TalentInfo {
    const char* name;
    int max;
    int costs[6];
};
const TalentInfo kTalents[kTalentCount] = {
    {"Old Habits", 1, {4}},
    {"Big Tips", 6, {6, 12, 18, 25, 32, 40}},
    {"Bulk Discount", 6, {5, 8, 12, 16, 20, 25}},
    {"Warm Hands", 3, {5, 8, 12}},
    {"Sticky Fingers", 3, {8, 14, 22}},
};
const double kTipsMultiplier[7] = {1, 1.5, 2, 2.5, 3, 4, 5};
constexpr int kWarmHandsStep = 3;  // Quick Hands levels per Warm Hands level

struct RuleInfo {
    const char* name;
    const char* text;
    int reward;
    int back;  // card back it unlocks
};
const RuleInfo kRules[kRuleCount] = {
    {"None", "No restrictions.", 0, -1},
    {"Court Holiday", "No court-card upgrades.", 15, kBackJester},
    {"Tight Budget", "Upgrades cost three times as much.", 15, kBackLedger},
    {"Low Ceiling", "Suit upgrades stop at level 16.", 20, kBackMidnight},
    {"Hands On", "No Auto-Deal: every deal is yours.", 10, kBackGoldLeaf},
    {"Slow Hands", "No Quick Hands: every card at full length.", 15, kBackHourglass},
};

struct BackInfo {
    const char* name;
    const char* hint;
};
const BackInfo kBacks[kBackCount] = {
    {"Classic", "The deck you started with."},
    {"Wax", "Seal your first deck."},
    {"Shelf", "Seal ten decks."},
    {"Swift", "Deal a perfect deck within 15 minutes of a new deck."},
    {"Jester", "Complete the Court Holiday House Rule."},
    {"Ledger", "Complete the Tight Budget House Rule."},
    {"Midnight", "Complete the Low Ceiling House Rule."},
    {"Gold Leaf", "Complete the Hands On House Rule."},
    {"Hourglass", "Complete the Slow Hands House Rule."},
};

} // namespace

const char* talentName(int t) { return kTalents[t].name; }
int talentMax(int t) { return kTalents[t].max; }
int talentCost(int t, int level) { return level >= 0 && level < kTalents[t].max ? kTalents[t].costs[level] : 0; }
double pointMultiplier(const Talents& t) { return kTipsMultiplier[std::clamp(t[kBigTips], 0, 6)]; }

const char* ruleName(int r) { return kRules[r].name; }
const char* ruleText(int r) { return kRules[r].text; }
int ruleReward(int r) { return kRules[r].reward; }
const char* backName(int b) { return kBacks[b].name; }
const char* backHint(int b) { return kBacks[b].hint; }

double priceFactor(const GameState& s) {
    const double discount = 1.0 - 0.1 * std::clamp(s.meta.talents[kBulkDiscount], 0, 6);
    return discount * (s.meta.rule == kTightBudget ? 3.0 : 1.0) * stickerPriceFactor(s);
}

double priceOf(const GameState& s, int u) {
    const double base = upgradeCost(u, s.lv[u]);
    const double f = priceFactor(s);
    return f == 1.0 ? base : tidy(base * f);
}

int levelCap(const GameState& s, int u) {
    const int mx = maxLevel(u);
    switch (s.meta.rule) {
    case kCourtHoliday: return isRankUpgrade(u) ? 0 : mx;
    case kLowCeiling: return isSuitUpgrade(u) ? std::min(mx, kLowCeilingLevel) : mx;
    case kHandsOn: return u == kAuto ? 0 : mx;
    case kSlowHands: return u == kSpeed ? 0 : mx;
    default: return mx;
    }
}

bool blockedByRule(const GameState& s, int u) { return levelCap(s, u) < maxLevel(u); }

bool canSeal(const GameState& s) { return s.stats.perfectDecks >= 1; }

int sealBonus(const GameState& s) {
    if (!canSeal(s)) return 0;
    return static_cast<int>(std::min<int64_t>(10, (s.stats.perfectDecks - 1) / 5));
}

int sealsForDeck(const GameState& s) { return canSeal(s) ? 10 + sealBonus(s) : 0; }

int ruleRewardDue(const GameState& s) {
    const int r = s.meta.rule;
    // A rule can only be chosen once they are unlocked; anything else came
    // from an edited save and earns nothing.
    if (r <= kNoRule || r >= kRuleCount || (s.meta.rulesDone >> r & 1u) || !rulesUnlocked(s)) return 0;
    return kRules[r].reward;
}

bool rulesUnlocked(const GameState& s) { return s.meta.decks.size() >= static_cast<size_t>(kRulesUnlockAt); }

void applyStartingTalents(GameState& s) {
    const Talents& t = s.meta.talents;
    if (t[kOldHabits] > 0 && levelCap(s, kAuto) > 0 && s.lv[kAuto] == 0) {
        s.lv[kAuto] = 1;
        s.autoDeal = true;
    }
    const int warm = std::min(t[kWarmHands] * kWarmHandsStep, levelCap(s, kSpeed));
    s.lv[kSpeed] = std::max(s.lv[kSpeed], warm);
}

int sealDeck(GameState& s, int nextRule) {
    if (!canSeal(s)) return 0;
    Meta& m = s.meta;
    DeckRecord rec;
    rec.rule = m.rule;
    rec.firstPerfectSeconds = s.firstPerfectTime;
    rec.seconds = s.stats.playSeconds;
    rec.deals = s.stats.deals;
    rec.perfects = s.stats.perfectDecks;
    const int reward = ruleRewardDue(s);
    rec.seals = sealsForDeck(s) + reward;
    if (reward > 0) {
        m.rulesDone |= 1u << m.rule;
        m.backs |= 1u << kRules[m.rule].back;
    }
    m.seals += rec.seals;
    m.decks.push_back(rec);
    m.deals += s.stats.deals;
    m.perfects += s.stats.perfectDecks;
    m.earned += s.stats.earned;
    m.playSeconds += s.stats.playSeconds;
    m.backs |= 1u << kBackWax;
    if (m.decks.size() >= 10) m.backs |= 1u << kBackShelf;
    if (s.firstPerfectTime > 0 && s.firstPerfectTime < 15 * 60) m.backs |= 1u << kBackSwift;

    // A fresh deck: everything but the meta state and tutorial hints.
    GameState next;
    next.hints = s.hints;
    next.meta = m;
    const bool allowed = nextRule > kNoRule && nextRule < kRuleCount && rulesUnlocked(next);
    next.meta.rule = allowed ? nextRule : kNoRule;
    applyStartingTalents(next);
    s = next;
    return rec.seals;
}

bool canBuyTalent(const GameState& s, int t) {
    const int lv = s.meta.talents[t];
    return lv < talentMax(t) && s.meta.seals >= talentCost(t, lv);
}

bool buyTalent(GameState& s, int t) {
    if (!canBuyTalent(s, t)) return false;
    s.meta.seals -= talentCost(t, s.meta.talents[t]);
    ++s.meta.talents[t];
    applyStartingTalents(s);
    return true;
}

} // namespace fc
