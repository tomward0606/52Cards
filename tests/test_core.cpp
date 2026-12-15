// Unit tests for the rules module. Run: ctest, or ./52cards_tests
#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>
#include <cstdio>
#include <filesystem>
#include <string>

#include "../src/core/facts.hpp"
#include "../src/core/format.hpp"
#include "../src/core/rules.hpp"
#include "../src/core/save.hpp"
#include "../src/core/stickers.hpp"

using namespace fc;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failures;                                                           \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                           \
    } while (0)

#define CHECK_EQ_STR(a, b)                                                          \
    do {                                                                            \
        ++g_checks;                                                                 \
        const std::string _a = (a), _b = (b);                                       \
        if (_a != _b) {                                                             \
            ++g_failures;                                                           \
            std::printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__,       \
                        _a.c_str(), _b.c_str());                                    \
        }                                                                           \
    } while (0)

static Levels allSuits(int suitLv, int rankLv) {
    Levels lv{};
    for (int u = kHearts; u <= kSpades; ++u) lv[u] = suitLv;
    for (int u = kJacks; u <= kAces; ++u) lv[u] = rankLv;
    lv[kSort] = suitLv;  // Tidy Piles moves with the suits in these tests
    return lv;
}

static void testNames() {
    CHECK_EQ_STR(cardName(0), "Two of Hearts");
    CHECK_EQ_STR(cardName(10), "Queen of Hearts");
    CHECK_EQ_STR(cardName(21), "Ten of Diamonds");
    CHECK_EQ_STR(cardName(51), "Ace of Spades");
    CHECK(rankUpgradeFor(8) == -1);
    CHECK(rankUpgradeFor(9) == kJacks);
    CHECK(rankUpgradeFor(12) == kAces);
    CHECK(rankForUpgrade(kQueens) == 10);
}

static void testDealsAreValid() {
    Rng rng(1);
    const Levels cases[] = {Levels{}, allSuits(5, 3), allSuits(12, 10), allSuits(25, 20), allSuits(25, 0)};
    for (const Levels& lv : cases) {
        int invalid = 0;
        for (int i = 0; i < 20000; ++i) invalid += !isValidArrangement(generateDeal(lv, rng));
        CHECK(invalid == 0);
    }
}

static void testUniformShuffle() {
    // With no upgrades the deal is a fair shuffle: on average 1 exact card,
    // 12 same-suit cards and 3 same-rank cards per deal.
    Rng rng(2);
    const int n = 60000;
    double exact = 0, suit = 0, rank = 0;
    std::array<int, kCards> firstSlot{};
    for (int i = 0; i < n; ++i) {
        const DealResult r = scoreDeal(generateDeal(Levels{}, rng));
        exact += r.exact;
        suit += r.suitOnly;
        rank += r.rankOnly;
        ++firstSlot[r.at[0]];
    }
    CHECK(std::fabs(exact / n - 1.0) < 0.03);
    CHECK(std::fabs(suit / n - 12.0) < 0.08);
    CHECK(std::fabs(rank / n - 3.0) < 0.05);
    for (int c = 0; c < kCards; ++c) CHECK(std::abs(firstSlot[c] - n / 52) < 160);  // ~1154 each
}

static void testStacking() {
    Levels lv{};
    lv[kHearts] = 10;
    const double heartOnly = lockChance(lv, 10);  // Queen of Hearts
    lv[kHearts] = 0;
    lv[kQueens] = 10;
    const double queenOnly = lockChance(lv, 10);
    CHECK(std::fabs(lockChance(lv, 23) - queenOnly) < 1e-12);  // Queen of Diamonds gets it too
    CHECK(lockChance(lv, 8) == 0.0);                            // Ten of Hearts does not
    lv[kHearts] = 10;
    const double both = lockChance(lv, 10);
    CHECK(both > heartOnly && both > queenOnly);
    CHECK(std::fabs(both - (1 - (1 - heartOnly) * (1 - queenOnly))) < 1e-12);
    CHECK(lockChance(allSuits(25, 20), 0) <= 1.0);
    CHECK(lockChance(allSuits(25, 20), 51) > lockChance(allSuits(25, 20), 0));
}

static void testTidyPiles() {
    // Sorting is one track for all suits; suit levels only lock.
    Levels lv{};
    lv[kHearts] = 20;
    CHECK(sortChance(lv, kHearts) == 0 && sortChance(lv, kSpades) == 0);
    CHECK(lockChance(lv, 0) > 0.8 && lockChance(lv, 13) == 0);
    lv[kSort] = 20;
    for (int s = 0; s < kSuits; ++s) CHECK(std::fabs(sortChance(lv, s) - balance().sortTop) < 1e-12);
    CHECK(maxLevel(kSort) == balance().sortMax && upgradeCost(kSort, 0) == balance().sortCostBase);
    CHECK(std::string(upgradeName(kSort)) == "Tidy Piles");

    // Sorting alone never puts a card in its exact place more than chance,
    // but it fills sections: with every stray sorted, each card is in its suit's section.
    Levels piles{};
    piles[kSort] = 20;
    Balance saved = balance();
    balance().sortTop = 1.0;
    Rng rng(21);
    for (int i = 0; i < 200; ++i) {
        const Arrangement at = generateDeal(piles, rng);
        int inSection = 0;
        for (int p = 0; p < kCards; ++p) inSection += suitOf(at[p]) == suitOf(p);
        CHECK(inSection == kCards);
    }
    balance() = saved;

    // The odds need every suit: three suits and Tidy Piles maxed leave the
    // fourth suit far from done.
    Levels three = allSuits(20, 15);
    three[kSpades] = 0;
    CHECK(perfectProbability(three) < 1e-6 && perfectProbability(allSuits(20, 15)) > 0.15);
}

static void testUpgradesBiasTheDeal() {
    Rng rng(3);
    double before = 0, after = 0;
    for (int i = 0; i < 4000; ++i) before += scoreDeal(generateDeal(Levels{}, rng)).exact;
    Levels lv{};
    lv[kHearts] = 15;
    int heartsExact = 0, othersExact = 0;
    for (int i = 0; i < 4000; ++i) {
        const DealResult r = scoreDeal(generateDeal(lv, rng));
        after += r.exact;
        for (int p = 0; p < kCards; ++p)
            if (r.cards[p].match == kExact) (suitOf(p) == 0 ? heartsExact : othersExact)++;
    }
    CHECK(after > before * 3);
    CHECK(heartsExact > othersExact * 5);
}

static void testPerfectProbabilityBaseline() {
    const double p = perfectProbability(Levels{});
    CHECK(std::fabs(p / uniformPerfectProbability() - 1.0) < 1e-9);
    CHECK(std::fabs(uniformPerfectProbability() - 1.2397999308571486e-68) < 1e-80);
    const int sMax = balance().suitMax, rMax = balance().rankMax;
    CHECK(perfectProbability(allSuits(sMax, rMax)) > perfectProbability(allSuits(sMax - 1, rMax)));
    CHECK(perfectProbability(allSuits(sMax, rMax)) > 0.05);  // the finish is always reachable
    CHECK(perfectProbability(allSuits(10, 0)) > perfectProbability(allSuits(9, 0)));
}

// Compares the exact formula with brute-force deals under a few tunings.
// A negative lockTop or sortTop keeps the game's own value.
static void checkFormulaAgainstDeals(double lockTop, double sortTop, int suitLv, int rankLv, uint64_t seed) {
    Balance saved = balance();
    if (lockTop >= 0) balance().suitLockTop = lockTop;
    if (sortTop >= 0) balance().sortTop = sortTop;
    const Levels lv = allSuits(suitLv, rankLv);
    const double p = perfectProbability(lv);
    Rng rng(seed);
    const int n = 200000;
    int hits = 0;
    for (int i = 0; i < n; ++i) hits += scoreDeal(generateDeal(lv, rng)).perfect;
    const double measured = static_cast<double>(hits) / n;
    const double sigma = std::sqrt(p * (1 - p) / n);
    std::printf("  formula %.5f  measured %.5f  (lock top %.2f, sort top %.2f, levels %d/%d)\n", p, measured,
                balance().suitLockTop, balance().sortTop, suitLv, rankLv);
    CHECK(std::fabs(measured - p) < 4.5 * sigma + 1e-6);
    balance() = saved;
}

static void testPerfectProbabilityMatchesDeals() {
    checkFormulaAgainstDeals(0.95, 0.0, 25, 0, 11);   // locks only
    checkFormulaAgainstDeals(0.85, 1.0, 25, 0, 12);   // every stray sorted
    checkFormulaAgainstDeals(0.88, 0.5, 25, 0, 13);   // half sorted
    checkFormulaAgainstDeals(0.90, 0.6, 25, 20, 14);  // with court upgrades
    checkFormulaAgainstDeals(-1, -1, 18, 12, 15);     // the real tuning near the end
    checkFormulaAgainstDeals(-1, -1, 20, 15, 16);     // the real tuning at max
}

static void testScoring() {
    const Balance& b = balance();
    Arrangement id;
    for (int p = 0; p < kCards; ++p) id[p] = static_cast<int8_t>(p);
    DealResult r = scoreDeal(id);
    CHECK(r.perfect);
    CHECK(r.exact == 52 && r.bestCombo == 52 && r.suitsCompleted == 4);
    CHECK(std::fabs(r.total - (b.exactPoints * 52 * 53 / 2 + 4 * b.suitBonus)) < 1e-9);
    CHECK(r.cards[12].completesSuit && r.cards[51].completesSuit && !r.cards[11].completesSuit);

    Arrangement sw = id;
    std::swap(sw[0], sw[1]);  // 2 and 3 of Hearts swapped
    r = scoreDeal(sw);
    CHECK(r.cards[0].match == kSuitMatch && r.cards[1].match == kSuitMatch);
    CHECK(r.exact == 50 && r.suitsCompleted == 3 && !r.suitComplete[0]);
    CHECK(r.cards[2].combo == 1 && r.cards[12].combo == 11);

    Arrangement rk = id;
    std::swap(rk[0], rk[13]);  // Two of Hearts <-> Two of Diamonds
    r = scoreDeal(rk);
    CHECK(r.cards[0].match == kRankMatch && r.cards[13].match == kRankMatch);
    CHECK(r.rankOnly == 2 && r.suitOnly == 0);
    CHECK(std::fabs(r.cards[0].points - b.rankPoints) < 1e-12);
}

static void testEconomy() {
    for (int u = 0; u < kUpgradeCount; ++u) {
        double prev = 0;
        for (int l = 0; l < maxLevel(u); ++l) {
            const double c = upgradeCost(u, l);
            CHECK(c > 0 && c >= prev);
            prev = c;
        }
    }
    for (int l = 1; l <= balance().speedMax; ++l)
        CHECK(dealTiming(l).dealSeconds() < dealTiming(l - 1).dealSeconds());
    CHECK(dealTiming(0).interval > 0.1 && dealTiming(balance().speedMax).interval < 0.02);

    GameState s;
    CHECK(!purchase(s, kHearts));
    s.points = upgradeCost(kHearts, 0) + 1;
    CHECK(purchase(s, kHearts));
    CHECK(s.lv[kHearts] == 1 && std::fabs(s.points - 1) < 1e-9);
    s.lv[kAuto] = 0;
    s.points = 1e9;
    CHECK(purchase(s, kAuto) && s.autoDeal);
    CHECK(!purchase(s, kAuto));  // one level only
}

static void testSaveRoundTrip() {
    GameState s;
    s.points = 123456.75;
    for (int u = 0; u < kUpgradeCount; ++u) s.lv[u] = std::min(maxLevel(u), u + 1);
    s.autoDeal = true;
    s.stats.deals = 987;
    s.stats.exactCards = 23456;
    s.stats.bestExact = 41;
    s.stats.bestCombo = 17;
    s.stats.suitsCompleted = 9;
    s.stats.perfectDecks = 1;
    s.stats.earned = 1.5e7;
    s.stats.playSeconds = 7322.5;
    s.firstPerfectDeal = 950;
    s.firstPerfectTime = 7000.25;
    s.hints = 0x2F;
    s.history = {1, 2, 3, 52, 0};

    GameState t;
    CHECK(deserializeGame(serializeGame(s), t));
    CHECK(t.points == s.points && t.lv == s.lv && t.autoDeal == s.autoDeal);
    CHECK(t.stats.deals == s.stats.deals && t.stats.exactCards == s.stats.exactCards);
    CHECK(t.stats.bestExact == 41 && t.stats.bestCombo == 17 && t.stats.suitsCompleted == 9);
    CHECK(t.stats.perfectDecks == 1 && t.stats.earned == s.stats.earned && t.stats.playSeconds == s.stats.playSeconds);
    CHECK(t.firstPerfectDeal == 950 && t.firstPerfectTime == s.firstPerfectTime && t.hints == 0x2F);
    CHECK(t.history == s.history);

    GameState u;
    CHECK(!deserializeGame("points=5\n", u));  // not a save file
    CHECK(deserializeGame("game=52cards\nlevel.hearts=999\npoints=-4\nhistory=5,,99,x\n", u));
    CHECK(u.lv[kHearts] == maxLevel(kHearts) && u.points == 0);
    CHECK(u.history.size() == 3 && u.history[1] == 52 && u.history[2] == 0);
    CHECK(deserializeGame("game=52cards\r\npoints=12\r\n", u) && u.points == 12);  // Windows line endings

    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "52cards_test_save";
    fs::remove_all(dir);
    const fs::path file = dir / "save.txt";
    CHECK(writeTextFileAtomic(file, "first"));
    CHECK(writeTextFileAtomic(file, "second"));
    std::string text;
    CHECK(readTextFile(file, text) && text == "second");
    CHECK(readTextFile(fs::path(file).concat(".bak"), text) && text == "first");
    fs::remove_all(dir);
}

static void testFormatting() {
    CHECK_EQ_STR(withCommas(0), "0");
    CHECK_EQ_STR(withCommas(999), "999");
    CHECK_EQ_STR(withCommas(1234567), "1,234,567");
    CHECK_EQ_STR(shortNumber(999999.9), "999,999");
    CHECK_EQ_STR(shortNumber(1234567), "1.23M");
    CHECK_EQ_STR(shortNumber(45678901), "45.6M");
    CHECK_EQ_STR(shortNumber(2.5e9), "2.50B");
    CHECK_EQ_STR(percentText(0), "0%");
    CHECK_EQ_STR(percentText(0.042), "4.2%");
    CHECK_EQ_STR(percentText(0.427), "42%");
    CHECK_EQ_STR(percentText(0.985), "98%");
    CHECK_EQ_STR(percentText(0.995), "99.5%");
    CHECK_EQ_STR(percentText(1.0), "100%");
    CHECK_EQ_STR(durationText(42), "0:42");
    CHECK_EQ_STR(durationText(3723), "1:02:03");
    CHECK_EQ_STR(millisText(0.18), "180 ms");
    const OddsText o = oddsText(uniformPerfectProbability());
    CHECK(!o.isPercent && o.exponent == 67);
    CHECK_EQ_STR(o.lead, "1 in 8.07");
    CHECK_EQ_STR(oddsText(1.0 / 412).lead, "1 in 412");
    CHECK(oddsText(0.25).isPercent);
    CHECK_EQ_STR(oddsText(0.25).lead, "25%");

    // Extremes (e.g. from an edited save file) must format, not overflow.
    CHECK_EQ_STR(withCommas(INT64_MIN), "-9,223,372,036,854,775,808");
    CHECK_EQ_STR(withCommas(-1234), "-1,234");
    CHECK_EQ_STR(wholeNumber(1234567.9), "1,234,567");
    CHECK_EQ_STR(wholeNumber(-5.7), "-5");
    CHECK_EQ_STR(wholeNumber(1e300), "1.00e300");
    CHECK_EQ_STR(wholeNumber(-2.5e20), "-2.50e20");
    CHECK_EQ_STR(wholeNumber(1e18), "1.00e18");
    CHECK_EQ_STR(wholeNumber(std::numeric_limits<double>::quiet_NaN()), "?");
    CHECK_EQ_STR(shortNumber(1e300), "1.00e300");
    CHECK_EQ_STR(shortNumber(1e36), "1.00e36");
    CHECK_EQ_STR(shortNumber(999.9e33), "999Dc");
    CHECK_EQ_STR(shortNumber(-2500000), "-2.50M");
    CHECK_EQ_STR(shortNumber(std::numeric_limits<double>::infinity()), "?");
    CHECK_EQ_STR(durationText(std::numeric_limits<double>::quiet_NaN()), "0:00");
    CHECK_EQ_STR(durationText(-5), "0:00");
    CHECK(!durationText(1e300).empty());
}

static Arrangement perfectArrangement() {
    Arrangement at;
    for (int c = 0; c < kCards; ++c) at[c] = static_cast<int8_t>(c);
    return at;
}

static void testSealing() {
    // Not sealable before a perfect deck; nothing changes.
    GameState s;
    s.points = 500;
    CHECK(!canSeal(s) && sealsForDeck(s) == 0 && sealDeck(s, kNoRule) == 0 && s.points == 500);

    // Seal formula: 10, +1 per 5 extra perfect decks, capped at +10.
    const int64_t perfects[] = {1, 5, 6, 11, 50, 51, 500};
    const int expected[] = {10, 10, 11, 12, 19, 20, 20};
    for (int i = 0; i < 7; ++i) {
        GameState g;
        g.stats.perfectDecks = perfects[i];
        CHECK(sealsForDeck(g) == expected[i]);
    }

    // What resets and what stays.
    s.points = 1e6;
    for (int u = 0; u < kUpgradeCount; ++u) s.lv[u] = std::min(maxLevel(u), 5);
    s.autoDeal = true;
    s.stats.deals = 4000;
    s.stats.perfectDecks = 1;
    s.stats.earned = 9e6;
    s.stats.playSeconds = 6000;
    s.firstPerfectDeal = 3990;
    s.firstPerfectTime = 5900;
    s.history = {10, 52};
    s.hints = 0x15;
    s.meta.rule = kTightBudget;  // ignored: House Rules aren't open yet
    CHECK(sealDeck(s, kCourtHoliday) == 10);
    CHECK(s.points == 0 && s.lv == Levels{} && !s.autoDeal);
    CHECK(s.stats.deals == 0 && s.stats.perfectDecks == 0 && s.firstPerfectDeal == 0 && s.history.empty());
    CHECK(s.hints == 0x15);
    CHECK(s.meta.seals == 10 && s.meta.decks.size() == 1 && s.meta.rule == kNoRule);
    CHECK(s.meta.decks[0].deals == 4000 && s.meta.decks[0].firstPerfectSeconds == 5900 && s.meta.decks[0].seals == 10);
    CHECK(s.meta.deals == 4000 && s.meta.perfects == 1 && s.meta.earned == 9e6 && s.meta.playSeconds == 6000);
    CHECK((s.meta.backs >> kBackWax & 1u) && !(s.meta.backs >> kBackSwift & 1u));
    // Tight Budget was active without House Rules being open (an edited
    // save): no reward.
    CHECK(!(s.meta.rulesDone >> kTightBudget & 1u));

    // A quick deck unlocks the Swift back.
    s.stats.perfectDecks = 1;
    s.firstPerfectTime = 600;
    sealDeck(s, kNoRule);
    CHECK(s.meta.backs >> kBackSwift & 1u);
}

static void testTalentsAndRules() {
    GameState s;
    s.meta.seals = 1000;
    // Big Tips scales every card.
    CHECK(scoreDeal(perfectArrangement()).total == 15380);
    CHECK(buyTalent(s, kBigTips) && pointMultiplier(s) == 1.5);
    CHECK(scoreDeal(perfectArrangement(), pointMultiplier(s)).total == 15380 * 1.5);
    CHECK(s.meta.seals == 1000 - 6);

    // Bulk Discount lowers prices; Tight Budget triples them.
    CHECK(priceOf(s, kSpeed) == 20);
    for (int i = 0; i < 3; ++i) buyTalent(s, kBulkDiscount);
    CHECK(std::fabs(priceFactor(s) - 0.7) < 1e-12 && priceOf(s, kSpeed) == 14);
    s.meta.rule = kTightBudget;
    CHECK(std::fabs(priceFactor(s) - 2.1) < 1e-12 && priceOf(s, kSpeed) == 42);
    s.meta.rule = kNoRule;

    // Start-of-deck talents apply at once, and to every new deck.
    CHECK(buyTalent(s, kOldHabits) && s.lv[kAuto] == 1 && s.autoDeal);
    CHECK(!buyTalent(s, kOldHabits));  // one level only
    CHECK(buyTalent(s, kWarmHands) && buyTalent(s, kWarmHands) && s.lv[kSpeed] == 6);
    s.stats.perfectDecks = 1;
    sealDeck(s, kNoRule);
    CHECK(s.lv[kAuto] == 1 && s.autoDeal && s.lv[kSpeed] == 6);

    // Seals run out.
    GameState poor;
    poor.meta.seals = 5;
    CHECK(!canBuyTalent(poor, kBigTips) && canBuyTalent(poor, kBulkDiscount));

    // House Rules open after three sealed decks.
    GameState r;
    for (int i = 0; i < kRulesUnlockAt; ++i) {
        CHECK(!rulesUnlocked(r));
        r.stats.perfectDecks = 1;
        sealDeck(r, kCourtHoliday);
        CHECK(r.meta.rule == (i + 1 >= kRulesUnlockAt ? kCourtHoliday : kNoRule));
    }
    CHECK(rulesUnlocked(r));
    r.points = 1e12;
    CHECK(levelCap(r, kJacks) == 0 && isMaxed(r, kJacks) && !purchase(r, kJacks) && blockedByRule(r, kJacks));
    CHECK(levelCap(r, kHearts) == maxLevel(kHearts) && purchase(r, kHearts));
    // The reward is paid once.
    CHECK(ruleRewardDue(r) == 15);
    r.stats.perfectDecks = 1;
    const int64_t before = r.meta.seals;
    CHECK(sealDeck(r, kCourtHoliday) == 25 && r.meta.seals == before + 25);
    CHECK((r.meta.rulesDone >> kCourtHoliday & 1u) && (r.meta.backs >> kBackJester & 1u));
    CHECK(ruleRewardDue(r) == 0);

    // Each rule caps the right upgrade.
    GameState q;
    q.meta.rule = kLowCeiling;
    CHECK(levelCap(q, kSpades) == kLowCeilingLevel && levelCap(q, kAces) == maxLevel(kAces));
    q.meta.rule = kHandsOn;
    q.meta.talents[kOldHabits] = 1;
    applyStartingTalents(q);
    CHECK(levelCap(q, kAuto) == 0 && q.lv[kAuto] == 0 && !q.autoDeal);
    q.meta.rule = kSlowHands;
    q.meta.talents[kWarmHands] = 3;
    applyStartingTalents(q);
    CHECK(levelCap(q, kSpeed) == 0 && q.lv[kSpeed] == 0);
}

static void testMetaSave() {
    GameState s;
    s.meta.seals = 37;
    s.meta.talents = {1, 4, 2, 3};
    s.meta.rule = kLowCeiling;
    s.meta.rulesDone = 1u << kCourtHoliday;
    s.meta.backs = 1u | 1u << kBackWax | 1u << kBackJester;
    s.meta.back = kBackJester;
    s.meta.deals = 12345;
    s.meta.perfects = 77;
    s.meta.earned = 4.5e9;
    s.meta.playSeconds = 36000.5;
    s.meta.decks = {{kNoRule, 6000.5, 8000, 4000, 30, 15}, {kCourtHoliday, 1500, 1900, 900, 1, 25}};
    s.lv[kHearts] = 20;  // above the Low Ceiling cap: clamped on load
    GameState t;
    CHECK(deserializeGame(serializeGame(s), t));
    const Meta& m = t.meta;
    CHECK(m.seals == 37 && m.talents == s.meta.talents && m.rule == kLowCeiling);
    CHECK(m.rulesDone == s.meta.rulesDone && m.backs == s.meta.backs && m.back == kBackJester);
    CHECK(m.deals == 12345 && m.perfects == 77 && m.earned == 4.5e9 && m.playSeconds == 36000.5);
    CHECK(m.decks.size() == 2 && m.decks[0].firstPerfectSeconds == 6000.5 && m.decks[1].rule == kCourtHoliday &&
          m.decks[1].seals == 25 && m.decks[0].perfects == 30);
    CHECK(t.lv[kHearts] == kLowCeilingLevel);

    // A save from before the endgame loads with an empty meta state.
    GameState old;
    CHECK(deserializeGame("game=52cards\nversion=1\npoints=42\nlevel.hearts=3\n", old));
    CHECK(old.points == 42 && old.lv[kHearts] == 3 && old.meta.seals == 0 && old.meta.decks.empty() &&
          old.meta.rule == kNoRule && old.meta.backs == 1);

    // Before version 3 suit levels also sorted: Tidy Piles starts at the lowest suit level.
    GameState v2;
    CHECK(deserializeGame("game=52cards\nversion=2\nlevel.hearts=12\nlevel.diamonds=9\nlevel.clubs=15\n"
                          "level.spades=10\n",
                          v2));
    CHECK(v2.lv[kSort] == 9 && v2.lv[kHearts] == 12);
    GameState v3;
    CHECK(deserializeGame("game=52cards\nversion=3\nlevel.hearts=12\nlevel.sort=4\n", v3) && v3.lv[kSort] == 4);
    GameState v3none;
    CHECK(deserializeGame("game=52cards\nversion=3\nlevel.hearts=12\n", v3none) && v3none.lv[kSort] == 0);

    // Corrupt values are clamped.
    GameState bad;
    CHECK(deserializeGame("game=52cards\nmeta.seals=-5\nmeta.talent.bigTips=99\nmeta.rule=42\nmeta.back=3\n", bad));
    CHECK(bad.meta.seals == 0 && bad.meta.talents[kBigTips] == talentMax(kBigTips) && bad.meta.rule == kRuleCount - 1 &&
          bad.meta.back == kBackClassic);
}

static void testPlainNumbers() {
    CHECK_EQ_STR(namedNumber(771142.4), "771,142");
    CHECK_EQ_STR(namedNumber(999999999999999.0), "999,999,999,999,999");
    CHECK_EQ_STR(namedNumber(1e15), "1.00 quadrillion");
    CHECK_EQ_STR(namedNumber(8.0658175170943878e67), "80.7 unvigintillion");
    CHECK_EQ_STR(namedNumber(9.9996e17), "1.00 quintillion");  // rounding moves up a scale
    CHECK_EQ_STR(namedNumber(1e120), "1.00e120");             // past the named scales
    CHECK_EQ_STR(scaleName(8.07e67), "unvigintillion");
    CHECK_EQ_STR(scaleName(5000), "");

    CHECK_EQ_STR(roughNumber(481.2), "481");
    CHECK_EQ_STR(roughNumber(72724), "72,700");
    CHECK_EQ_STR(roughNumber(1.3457e9), "1.35 billion");
    CHECK_EQ_STR(roughNumber(2.1e51), "2.10 sexdecillion");

    CHECK_EQ_STR(fullDigits(9.18e11), "918,000,000,000");
    const std::string big = fullDigits(1.0 / uniformPerfectProbability());
    CHECK(big.size() == 90 && big.rfind("80,658,200,000", 0) == 0);
    const std::string exact = factorial52Digits();
    CHECK(exact.size() == 90 && exact.rfind("80,658,175,170,943,878,571,660,636", 0) == 0);
    CHECK(exact.substr(exact.size() - 15) == "000,000,000,000");  // 52! ends in 12 zeros

    CHECK_EQ_STR(oddsWords(0.15).number, "15%");
    CHECK(oddsWords(0.15).scale.empty());
    CHECK_EQ_STR(oddsWords(1.0 / 771142.0).joined(), "1 in 771,142");
    CHECK_EQ_STR(oddsWords(uniformPerfectProbability()).number, "1 in 80.7");
    CHECK_EQ_STR(oddsWords(uniformPerfectProbability()).scale, "unvigintillion");
    CHECK_EQ_STR(oddsWords(0).number, "never");

    CHECK_EQ_STR(waitWords(1), "1 second");
    CHECK_EQ_STR(waitWords(42), "42 seconds");
    CHECK_EQ_STR(waitWords(600), "10 minutes");
    CHECK_EQ_STR(waitWords(30 * 3600), "30.0 hours");
    CHECK_EQ_STR(waitWords(3 * 86400), "3 days");
    CHECK_EQ_STR(waitWords(41 * 86400), "41 days");
    CHECK_EQ_STR(waitWords(1200 * 365.25 * 86400), "1,200 years");
    CHECK_EQ_STR(waitWords(4.3e7 * 365.25 * 86400), "43.0 million years");
    CHECK_EQ_STR(waitWords(1.0 / uniformPerfectProbability()), "2.56 novemdecillion years");
    CHECK_EQ_STR(waitWords(1e305), "forever");
}

static bool printableAscii(const std::string& s) {
    for (unsigned char c : s)
        if (c < 32 || c > 126) return false;
    return true;
}

static void testFacts() {
    CHECK(factCount() >= 50);
    for (int i = 0; i < factCount(); ++i) {
        const Fact& f = fact(i);
        CHECK(f.odds >= 2 && !f.text.empty() && printableAscii(f.text) && f.source && *f.source);
        if (i > 0) CHECK(fact(i - 1).odds <= f.odds);  // sorted, for brackets
    }
    CHECK(deckSizeForOdds(3628800) == 10);
    CHECK(deckSizeForOdds(1.0 / uniformPerfectProbability()) == 52);
    CHECK_EQ_STR(timesInARow(8.02), "8");
    CHECK_EQ_STR(capitalized("rolling a six"), "Rolling a six");

    // Something to say at every magnitude, never the same line twice running,
    // and only characters the game's font can draw.
    FactPicker a(42), b(42), c(43);
    int differ = 0;
    for (double L = 0.8; L <= 68; L += 0.37) {
        const double p = std::max(std::pow(10.0, -L), uniformPerfectProbability());
        std::string last;
        for (int i = 0; i < 12; ++i) {
            const Comparison x = a.next(p, 2.0);
            CHECK(!x.text.empty() && printableAscii(x.text) && x.text != last);
            CHECK(x.factId >= -1 && x.factId < factCount());
            last = x.text;
            CHECK_EQ_STR(b.next(p, 2.0).text, x.text);  // the same seed tells the same story
            differ += c.next(p, 2.0).text != x.text;
        }
    }
    CHECK(differ > 100);  // another seed tells a different one

    // Seen facts and the seed survive a save.
    GameState s;
    s.meta.factSeed = 0xABCDEF0123456789ull;
    markFactSeen(s.meta, 3);
    markFactSeen(s.meta, 70);
    GameState t;
    CHECK(deserializeGame(serializeGame(s), t));
    CHECK(t.meta.factSeed == 0xABCDEF0123456789ull && factSeen(t.meta, 3) && factSeen(t.meta, 70) &&
          !factSeen(t.meta, 4));
    markFactSeen(t.meta, 500);  // out of range: ignored
    CHECK(!factSeen(t.meta, 500));
}

// ---------------------------------------------------------------- stickers

static GameState withStickers(const Levels& lv, std::initializer_list<std::pair<int, int>> list) {
    GameState s;
    s.lv = lv;
    s.meta.talents[kStickyFingers] = 3;
    s.packsOpened = 10;  // all 8 spots
    for (const auto& [type, slot] : list) {
        PlacedSticker p;
        p.type = type;
        p.slot = slot;
        s.stickers.push_back(p);
    }
    return s;
}

static void testStickerCatalogue() {
    CHECK(kStickerCount == 30);
    int rares = 0;
    for (int t = 0; t < kStickerCount; ++t) {
        CHECK(std::string(stickerName(t)).size() > 2);
        CHECK(std::string(stickerText(t)).back() == '.');
        const char* const* icon = stickerIcon(t);
        int ink = 0;
        for (int y = 0; y < 7; ++y) {
            CHECK(std::string(icon[y]).size() == 7);
            for (int x = 0; x < 7; ++x) ink += icon[y][x] == '#';
        }
        CHECK(ink >= 8);
        rares += stickerRarity(t) == kRare;
    }
    CHECK(rares == 5);
    for (int a = 0; a < kStickerCount; ++a)
        for (int b = a + 1; b < kStickerCount; ++b) CHECK(std::string(stickerName(a)) != stickerName(b));
}

static void testStickerOdds() {
    const Levels lv = allSuits(12, 8);
    const DealOdds base = dealOdds(lv);
    // No stickers: the same odds as the levels alone.
    GameState plain;
    plain.lv = lv;
    CHECK(perfectProbability(dealOdds(plain)) == perfectProbability(lv));

    const GameState mag = withStickers(lv, {{kMagnet, 20}});
    const DealOdds m = dealOdds(mag);
    CHECK(std::fabs(m.lock[20] - (1 - (1 - base.lock[20]) * 0.7)) < 1e-12);
    CHECK(std::fabs(m.lock[19] - (1 - (1 - base.lock[19]) * 0.9)) < 1e-12);
    CHECK(std::fabs(m.lock[21] - (1 - (1 - base.lock[21]) * 0.9)) < 1e-12);
    CHECK(m.lock[22] == base.lock[22] && m.lock[18] == base.lock[18]);
    CHECK(perfectProbability(m) > perfectProbability(base));

    const DealOdds a = dealOdds(withStickers(lv, {{kAnchor, 7}}));
    CHECK(a.lock[7] == 1.0 && a.lock[8] == base.lock[8]);

    // Favourite: its own section only.
    const DealOdds f = dealOdds(withStickers(lv, {{kFavourite, 30}}));
    CHECK(f.lock[26] > base.lock[26] && f.lock[38] > base.lock[38] && f.lock[0] == base.lock[0]);

    const DealOdds h = dealOdds(withStickers(lv, {{kHomebody, 40}}));
    CHECK(h.sort[kSpades] > base.sort[kSpades] && h.sort[kHearts] == base.sort[kHearts]);
    const DealOdds nf = dealOdds(withStickers(lv, {{kNeatFreak, 0}}));
    for (int sct = 0; sct < kSuits; ++sct) CHECK(nf.sort[sct] > base.sort[sct]);

    // Underdog: the lowest suit (ties go to the later one).
    Levels uneven = lv;
    uneven[kDiamonds] = 3;
    const DealOdds u = dealOdds(withStickers(uneven, {{kUnderdog, 0}}));
    const DealOdds ub = dealOdds(uneven);
    CHECK(u.lock[13] > ub.lock[13] && u.lock[0] == ub.lock[0] && u.lock[51] == ub.lock[51]);
    const DealOdds tie = dealOdds(withStickers(lv, {{kUnderdog, 0}}));
    CHECK(tie.lock[51] > base.lock[51] && tie.lock[0] == base.lock[0]);

    // Court Jester: the Tens get the Jacks upgrade.
    const DealOdds j = dealOdds(withStickers(lv, {{kCourtJester, 0}}));
    CHECK(j.lock[8] > base.lock[8] && j.lock[7] == base.lock[7]);
    CHECK(std::fabs(j.lock[8] - (1 - (1 - base.lock[8]) * (1 - rankLock(lv[kJacks])))) < 1e-12);

    // Mirror copies the nearest sticker to its left, at its own slot.
    const GameState mir = withStickers(lv, {{kMagnet, 5}, {kAnchor, 10}, {kMirror, 30}});
    CHECK(effectiveSticker(mir, 2) == kAnchor);
    CHECK(dealOdds(mir).lock[30] == 1.0);
    const GameState lonely = withStickers(lv, {{kMirror, 3}, {kMagnet, 10}});
    CHECK(effectiveSticker(lonely, 0) == -1);
    CHECK(dealOdds(lonely).lock[3] == base.lock[3]);
    const GameState mm = withStickers(lv, {{kSpotlight, 2}, {kMirror, 5}, {kMirror, 9}});
    CHECK(effectiveSticker(mm, 2) == kSpotlight);

    // A held sticker does nothing until it is on the row.
    GameState held = withStickers(lv, {{kAnchor, 7}});
    held.stickers[0].slot = -1;
    CHECK(dealOdds(held).lock[7] == base.lock[7]);
}

// The exact formula still matches real deals with odds stickers on the row.
static void testStickerOddsMatchDeals() {
    const GameState s = withStickers(allSuits(18, 12), {{kMagnet, 4},
                                                        {kAnchor, 20},
                                                        {kHomebody, 30},
                                                        {kFavourite, 45},
                                                        {kRoyalGuard, 12},
                                                        {kCourtJester, 0},
                                                        {kSmallFry, 1},
                                                        {kMirror, 25}});
    const DealOdds o = dealOdds(s);
    const double p = perfectProbability(o);
    Rng rng(77);
    const int n = 200000;
    int hits = 0;
    for (int i = 0; i < n; ++i) hits += scoreDeal(generateDeal(o, rng)).perfect;
    const double measured = static_cast<double>(hits) / n;
    const double sigma = std::sqrt(p * (1 - p) / n);
    std::printf("  stickers: formula %.5f  measured %.5f\n", p, measured);
    CHECK(p > perfectProbability(allSuits(18, 12)) * 1.5);
    CHECK(std::fabs(measured - p) < 4.5 * sigma + 1e-6);
}

static Arrangement identity() {
    Arrangement at;
    for (int p = 0; p < kCards; ++p) at[p] = static_cast<int8_t>(p);
    return at;
}

static void testStickerScoring() {
    const Balance& b = balance();
    const Levels lv{};
    // Default context: the same as the plain rules.
    Arrangement at = identity();
    std::swap(at[0], at[13]);  // two rank matches
    std::swap(at[30], at[31]); // two suit matches (and near misses)
    const DealResult plain = scoreDeal(at, 2.0);
    ScoreContext two;
    two.multiplier = 2.0;
    const DealResult same = scoreDeal(at, two);
    CHECK(std::fabs(plain.total - same.total) < 1e-9 && same.bonuses.empty());

    // Spotlight on slot 10: x10 for that exact card.
    {
        const GameState s = withStickers(lv, {{kSpotlight, 10}});
        const ScoreContext c = scoreContext(s);
        const DealResult r = scoreDeal(identity(), c);
        CHECK(std::fabs(r.cards[10].points - b.exactPoints * 11 * 5) < 1e-9);
        CHECK(std::fabs(r.cards[11].points - b.exactPoints * 12) < 1e-9);
    }
    // Bookmark: the run survives a miss on its slot.
    {
        const GameState s = withStickers(lv, {{kBookmark, 30}, {kBookmark, 31}});
        const DealResult r = scoreDeal(at, scoreContext(s));
        CHECK(r.cards[31].match == kSuitMatch);
        CHECK(r.cards[32].combo == r.cards[29].combo + 1);  // both misses kept the run
        const GameState one = withStickers(lv, {{kBookmark, 30}});
        CHECK(scoreDeal(at, scoreContext(one)).cards[32].combo == 1);  // slot 31 still breaks it
        const DealResult n = scoreDeal(at);
        CHECK(n.cards[32].combo == 1);
    }
    // Pair: both exact, both x3.
    {
        const GameState s = withStickers(lv, {{kPair, 5}, {kPair, 29}});
        const DealResult r = scoreDeal(at, scoreContext(s));
        CHECK(std::fabs(r.cards[5].points - b.exactPoints * 5 * 3) < 1e-9);
        CHECK(std::fabs(r.cards[6].points - b.exactPoints * 6 * 3) < 1e-9);
        CHECK(std::fabs(r.cards[29].points - scoreDeal(at).cards[29].points) < 1e-9);  // 30 missed
    }
    // Lucky Sevens: every Seven, any match.
    {
        const GameState s = withStickers(lv, {{kLuckySevens, 0}});
        const DealResult r = scoreDeal(identity(), scoreContext(s));
        CHECK(std::fabs(r.cards[5].points - b.exactPoints * 6 * 7) < 1e-9);
        CHECK(std::fabs(r.cards[18].points - b.exactPoints * 19 * 7) < 1e-9);
    }
    // Near Miss: a card one slot from home scores 10.
    {
        const GameState s = withStickers(lv, {{kNearMiss, 0}});
        const DealResult r = scoreDeal(at, scoreContext(s));
        CHECK(std::fabs(r.cards[30].points - b.exactPoints) < 1e-9);
        CHECK(std::fabs(r.cards[0].points - b.rankPoints) < 1e-9);  // 13 slots away
    }
    // Twelve's Enough: a suit with one card out still pays its bonus.
    {
        Arrangement one = identity();
        std::swap(one[3], one[16]);
        const GameState s = withStickers(lv, {{kTwelve, 0}});
        const DealResult r = scoreDeal(one, scoreContext(s));
        CHECK(r.suitComplete[0] && r.suitComplete[1] && r.suitsCompleted == 4);
        CHECK(scoreDeal(one).suitsCompleted == 2);
    }
    // So Close: exactly one swap, deal x10, paid as a bonus.
    {
        Arrangement one = identity();
        std::swap(one[3], one[16]);
        const GameState s = withStickers(lv, {{kSoClose, 0}});
        const DealResult r = scoreDeal(one, scoreContext(s));
        const DealResult n = scoreDeal(one);
        CHECK(r.bonuses.size() == 1 && r.bonuses[0].kind == kBonusClose);
        CHECK(std::fabs(r.total - n.total * 10) < 1e-6);
        CHECK(scoreDeal(at, scoreContext(s)).bonuses.empty());  // 48 exact: no
    }
    // Rainbow and Royal Court stack one after the other.
    {
        const GameState s = withStickers(lv, {{kRainbow, 0}, {kRoyalCourt, 1}});
        const DealResult r = scoreDeal(identity(), scoreContext(s));
        const DealResult n = scoreDeal(identity());
        CHECK(r.bonuses.size() == 2);
        CHECK(std::fabs(r.total - n.total * 2 * std::pow(1.5, 4)) < 1e-6);
        Arrangement noHearts = identity();
        for (int k = 0; k < 6; ++k) std::swap(noHearts[2 * k], noHearts[2 * k + 1]);  // 0-11 out
        std::swap(noHearts[12], noHearts[25]);
        const DealResult nr = scoreDeal(noHearts, scoreContext(s));
        CHECK(nr.bonuses.size() == 1 && nr.bonuses[0].kind == kBonusRoyal);  // Hearts has no 5 exact
        CHECK(std::fabs(nr.bonuses[0].factor - 1.5 * 1.5) < 1e-9);  // Clubs and Spades only
    }
    // Piggy Bank: a share of the bank, at most the deal's own points.
    {
        GameState s = withStickers(lv, {{kPiggyBank, 0}});
        s.points = 100000;
        const DealResult r = scoreDeal(at, scoreContext(s));
        CHECK(r.bonuses.size() == 1 && std::fabs(r.bonusTotal - 500) < 1e-9);
        s.points = 1e12;
        const DealResult big = scoreDeal(at, scoreContext(s));
        CHECK(std::fabs(big.bonusTotal - std::floor(scoreDeal(at).total)) < 1e-6);
    }
    // Multipliers: Glass, Coupon, foil, Collector, Slow and Steady, Night Owl, Tally.
    {
        GameState s = withStickers(lv, {{kGlass, 0}, {kCoupon, 1}});
        CHECK(std::fabs(scoreContext(s).multiplier - 3 * 0.8) < 1e-12);
        s.stickers[0].foil = true;
        CHECK(std::fabs(scoreContext(s).multiplier - 3 * 0.8 * kFoilBonus) < 1e-12);
        const GameState col = withStickers(lv, {{kCollector, 0}, {kGlass, 1}, {kGlass, 2}, {kSpotlight, 3}});
        CHECK(std::fabs(scoreContext(col).multiplier - 9 * 1.3) < 1e-9);  // 3 kinds
        GameState slow = withStickers(lv, {{kSlowSteady, 0}});
        CHECK(std::fabs(scoreContext(slow).multiplier - 2.0) < 1e-12);
        slow.lv[kSpeed] = 6;
        CHECK(scoreContext(slow).multiplier == 1.0);
        const GameState owl = withStickers(lv, {{kNightOwl, 0}});
        CHECK(scoreContext(owl).multiplier == 1.0 && scoreContext(owl, true).multiplier == 1.5);
        GameState tally = withStickers(lv, {{kTally, 0}});
        tally.stats.deals = 250;
        CHECK(std::fabs(scoreContext(tally).multiplier - 1.10) < 1e-12);
        tally.stats.deals = 100000;
        CHECK(scoreContext(tally).multiplier == 3.0);
        GameState tips = withStickers(lv, {});
        tips.meta.talents[kBigTips] = 2;
        CHECK(scoreContext(tips).multiplier == 2.0);
    }
    // Coupon and Metronome: prices and pace.
    {
        GameState s = withStickers(lv, {{kCoupon, 0}, {kMetronome, 9}});
        CHECK(std::fabs(stickerPriceFactor(s) - 0.75) < 1e-12 && stickerPauseFactor(s) == 0.5);
        CHECK(priceOf(s, kHearts) < upgradeCost(kHearts, 0));
    }
}

static void testStickerPacks() {
    GameState s;
    CHECK(stickerSpots(s) == 3);
    CHECK(packPrice(s) == 300 && !canBuyPack(s));
    s.points = 1000;
    Rng rng(5);
    CHECK(buyPack(s, rng));
    CHECK(std::fabs(s.points - 700) < 1e-9 && s.packsBought == 1 && packPrice(s) == 600);
    CHECK(s.offer.size() == 3 && s.offer[0].type != s.offer[1].type && s.offer[1].type != s.offer[2].type);
    CHECK(!buyPack(s, rng));  // one pack at a time
    const int kept = s.offer[1].type;
    CHECK(takeOffer(s, 1));
    CHECK(s.offer.empty() && heldSticker(s) == 0 && (s.meta.album >> kept & 1u));
    CHECK(!pickUp(s, 4));
    CHECK(placeHeld(s, 4) == PlaceResult::Placed && stickerAt(s, 4) == 0 && heldSticker(s) < 0);

    // Fill the three spots, then a fourth must go over an old one.
    auto give = [&](int type) {
        s.offer = {{type, false}};
        CHECK(takeOffer(s, 0));
    };
    give(kMagnet);
    CHECK(placeHeld(s, 10) == PlaceResult::Placed);
    give(kAnchor);
    CHECK(placeHeld(s, 20) == PlaceResult::Placed);
    give(kPair);
    CHECK(placeHeld(s, 30) == PlaceResult::Full && heldSticker(s) >= 0);
    CHECK(placeHeld(s, 10) == PlaceResult::Replaced);
    CHECK(stickersPlaced(s) == 3 && s.stickers[static_cast<size_t>(stickerAt(s, 10))].type == kPair);
    // Moving swaps with a sticker in the way.
    CHECK(pickUp(s, 20));
    CHECK(placeHeld(s, 4, 20) == PlaceResult::Swapped);
    CHECK(s.stickers[static_cast<size_t>(stickerAt(s, 4))].type == kAnchor && stickerAt(s, 20) >= 0);
    CHECK(pickUp(s, 4));
    discardHeld(s);
    CHECK(stickersPlaced(s) == 2 && heldSticker(s) < 0);

    // More spots after 5 and 10 packs, and from Sticky Fingers; never above 8.
    s.packsOpened = 5;
    CHECK(stickerSpots(s) == 4);
    s.packsOpened = 10;
    s.meta.talents[kStickyFingers] = 3;
    CHECK(stickerSpots(s) == kStickerMaxSpots);
    s.meta.talents[kStickyFingers] = 1;
    CHECK(stickerSpots(s) == 6);

    // Magnifier: one more on offer.
    s.offer.clear();
    give(kMagnifier);
    CHECK(placeHeld(s, 40) == PlaceResult::Placed);
    CHECK(packSize(s) == 4);
    rollOffer(s, rng);
    CHECK(s.offer.size() == 4);
    skipOffer(s);
    CHECK(s.offer.empty());

    // Offers over many packs: every kind turns up, rares least, some foil.
    std::array<int, kStickerCount> seen{};
    int foil = 0, rare = 0, total = 0;
    GameState t;
    for (int i = 0; i < 4000; ++i) {
        rollOffer(t, rng);
        for (const StickerOffer& o : t.offer) {
            ++seen[static_cast<size_t>(o.type)];
            foil += o.foil;
            rare += stickerRarity(o.type) == kRare;
            ++total;
        }
    }
    for (int k = 0; k < kStickerCount; ++k) CHECK(seen[static_cast<size_t>(k)] > 0);
    CHECK(rare > total / 30 && rare < total / 8);
    CHECK(foil > total / 16 && foil < total / 10);

    // Found packs: once a deck for each milestone.
    GameState f;
    DealResult r = scoreDeal(identity());
    recordDealStats(f, r);
    CHECK(f.packsWaiting == kFoundCount && f.packsFoundNew == (1u << kFoundCount) - 1);
    recordDealStats(f, r);
    CHECK(f.packsWaiting == kFoundCount && f.packsFoundNew == 0);
    CHECK(openFoundPack(f, rng) && f.packsWaiting == kFoundCount - 1 && f.packsOpened == 1 && f.packsBought == 0);
    CHECK(!openFoundPack(f, rng));  // the offer is still waiting

    // Glass breaks now and then; nothing else does.
    GameState g = withStickers(Levels{}, {{kGlass, 3}, {kMagnet, 4}});
    int breaks = 0;
    for (int i = 0; i < 5000 && breaks == 0; ++i) breaks += static_cast<int>(afterDeal(g, rng).size());
    CHECK(breaks == 1 && stickerAt(g, 3) < 0 && stickerAt(g, 4) >= 0);

    // Sealing clears the deck's stickers and packs; the album stays.
    GameState d = withStickers(Levels{}, {{kMagnet, 4}});
    d.meta.album = 0b1011;
    d.packsBought = 7;
    d.packsWaiting = 2;
    d.packsFound = 3;
    d.stats.perfectDecks = 1;
    CHECK(sealDeck(d, kNoRule) > 0);
    CHECK(d.stickers.empty() && d.packsBought == 0 && d.packsWaiting == 0 && d.packsFound == 0);
    CHECK(d.meta.album == 0b1011 && d.meta.talents[kStickyFingers] == 3);
}

static void testStickerSave() {
    GameState s = withStickers(allSuits(5, 2), {{kMagnet, 4}, {kTally, 50}});
    s.stickers[1].foil = true;
    s.stickers[1].since = 1234;
    PlacedSticker held;
    held.type = kGlass;
    s.stickers.push_back(held);
    s.packsBought = 4;
    s.packsOpened = 6;
    s.packsWaiting = 2;
    s.packsFound = 5;
    s.meta.album = (uint64_t{1} << kMagnet) | (uint64_t{1} << kTally) | (uint64_t{1} << kGlass);
    s.meta.albumFoil = uint64_t{1} << kTally;
    GameState l;
    CHECK(deserializeGame(serializeGame(s), l));
    CHECK(l.stickers.size() == 3 && l.stickers[1].type == kTally && l.stickers[1].slot == 50 &&
          l.stickers[1].foil && l.stickers[1].since == 1234);
    CHECK(heldSticker(l) == 2 && l.stickers[2].type == kGlass);
    CHECK(l.packsBought == 4 && l.packsOpened == 6 && l.packsWaiting == 2 && l.packsFound == 5);
    CHECK(l.meta.album == s.meta.album && l.meta.albumFoil == s.meta.albumFoil);
    CHECK(l.meta.talents[kStickyFingers] == 3);

    // An offer waiting for a pick survives a reload.
    GameState o;
    o.offer = {{kRainbow, true}, {kPair, false}, {kClover, false}};
    GameState lo;
    CHECK(deserializeGame(serializeGame(o), lo));
    CHECK(lo.offer.size() == 3 && lo.offer[0].type == kRainbow && lo.offer[0].foil && lo.offer[2].type == kClover);

    // Junk is dropped: bad types, two on one slot, more than the spots allow.
    std::string text = serializeGame(GameState{});
    text += "stickers=99:3:0:0,1:3:0:0,2:3:0:0,4:5:0:0,5:6:0:0,6:7:0:0\nmeta.album=18446744073709551615\n";
    GameState j;
    CHECK(deserializeGame(text, j));
    CHECK(stickersPlaced(j) == 3 && stickerAt(j, 3) >= 0 && j.stickers[0].type == 1);
    CHECK(j.meta.album == (uint64_t{1} << kStickerCount) - 1);
}

int main() {
    std::printf("52 Cards core tests\n");
    testNames();
    testDealsAreValid();
    testUniformShuffle();
    testStacking();
    testTidyPiles();
    testUpgradesBiasTheDeal();
    testPerfectProbabilityBaseline();
    testPerfectProbabilityMatchesDeals();
    testScoring();
    testEconomy();
    testSaveRoundTrip();
    testSealing();
    testTalentsAndRules();
    testMetaSave();
    testFormatting();
    testPlainNumbers();
    testFacts();
    testStickerCatalogue();
    testStickerOdds();
    testStickerOddsMatchDeals();
    testStickerScoring();
    testStickerPacks();
    testStickerSave();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
