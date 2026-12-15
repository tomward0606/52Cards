// 52 Cards: the rules of the game, independent of graphics, sound and input.
//
// Everything that decides an outcome lives here: the target order, how
// upgrades bias a shuffle, how a deal is scored, what upgrades cost and the
// exact odds of a perfect deal. The game, the unit tests and the balance
// simulator all use this one implementation.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "rng.hpp"

namespace fc {

constexpr int kCards = 52;
constexpr int kSuits = 4;
constexpr int kRanks = 13;

// The target order: position p must hold card p.
// Card c has suit c / 13 (Hearts, Diamonds, Clubs, Spades) and
// rank c % 13 (2, 3, ..., 10, J, Q, K, A: ace high).
inline int suitOf(int card) { return card / kRanks; }
inline int rankOf(int card) { return card % kRanks; }
constexpr int kJackRank = 9;

const char* rankLabel(int rank);   // "2" ... "10", "J", "Q", "K", "A"
const char* rankName(int rank);    // "Two" ... "Ace"
const char* rankPlural(int rank);  // "Twos" ... "Aces"
const char* suitName(int suit);    // "Hearts" ...
const char* suitSingular(int suit);// "Heart" ...
std::string cardName(int card);    // "Queen of Hearts"

enum Upgrade : int {
    kHearts, kDiamonds, kClubs, kSpades,  // suit order: all 13 cards of a suit lock in place
    kJacks, kQueens, kKings, kAces,       // court accuracy: all 4 cards of a rank
    kSpeed,                               // dealing speed
    kSort,                                // Tidy Piles: stray cards join their suit's section
    kAuto,                                // deals again by itself (one level)
    kUpgradeCount
};
using Levels = std::array<int, kUpgradeCount>;

inline bool isSuitUpgrade(int u) { return u >= kHearts && u <= kSpades; }
inline bool isRankUpgrade(int u) { return u >= kJacks && u <= kAces; }
int rankUpgradeFor(int rank);  // kJacks..kAces for J, Q, K, A; -1 for number cards
int rankForUpgrade(int u);     // kJackRank.. for kJacks..kAces

// Every tunable number in one place. The game uses the defaults; the balance
// simulator can change them to try alternatives.
struct Balance {
    // Scoring
    double suitPoints = 1;     // right suit, wrong rank
    double rankPoints = 3;     // right rank, wrong suit
    double exactPoints = 10;   // the k-th exact card in an unbroken run scores k times this
    double suitBonus = 400;    // all 13 cards of one suit exact in the same deal

    // Suit order (Hearts, Diamonds, Clubs, Spades): each suit's own lock chance
    int    suitMax = 20;
    double suitLockTop = 0.84;   // lock chance at max level
    double suitLockShape = 1.3;  // 1 = linear, >1 slow start and strong finish
    double suitCostBase = 60;
    double suitCostGrowth = 1.68;

    // Tidy Piles: one track for all suits, because the four sections share
    // the row (once three are right, the last fills itself).
    int    sortMax = 20;
    double sortTop = 0.50;       // chance a stray card is pulled into its suit's section
    double sortCostBase = 50;
    double sortCostGrowth = 1.55;

    // Court accuracy (Jacks, Queens, Kings, Aces)
    int    rankMax = 15;
    double rankLockTop = 0.90;
    double rankLockShape = 1.0;
    double rankCostBase = 180;
    double rankCostGrowth = 1.7;

    // Dealing speed
    int    speedMax = 15;
    double intervalStart = 0.18;  // seconds between cards at level 0
    double intervalEnd = 0.008;   // seconds between cards at max level
    double speedCostBase = 20;
    double speedCostGrowth = 2.0;

    // Auto-deal
    double autoCost = 500;
};
Balance& balance();

const char* upgradeName(int u);
int maxLevel(int u);
double upgradeCost(int u, int level);  // price of going from `level` to `level + 1`

double suitLock(int level);
double suitSort(int level);   // Tidy Piles level -> chance a stray card joins its section
double rankLock(int level);
double lockChance(const Levels& lv, int card);   // chance the card snaps into its own place
double sortChance(const Levels& lv, int suit);   // chance a stray card of the suit joins its section

// How long each phase of a deal takes, in seconds.
struct DealTiming {
    double gather;     // previous cards sweep back to the deck
    double riffle;     // the deck is shuffled
    double interval;   // time between one card leaving the deck and the next
    double flight;     // a card's trip from the deck to its slot
    double flip;       // a card turning face up
    double autoPause;  // breather before auto-deal starts the next deal
    double dealSeconds() const { return gather + riffle + interval * 51 + flight + flip; }
};
DealTiming dealTiming(int speedLevel);

// at[position] = card. Always a permutation of 0..51.
using Arrangement = std::array<int8_t, kCards>;

// The biased shuffle:
//  1. every card independently locks into its own position with lockChance;
//  2. each stray card, with its suit's sortChance, takes a random free slot in
//     its own suit's section (there is always room: see rules.cpp);
//  3. the remaining cards are shuffled uniformly into the remaining slots.
Arrangement generateDeal(const Levels& lv, Rng& rng);
bool isValidArrangement(const Arrangement& at);

// The per-card chances for one set of levels, worked out once so many deals
// can be generated quickly (used by the simulator).
struct DealOdds {
    std::array<double, kCards> lock{};
    std::array<double, kSuits> sort{};
};
DealOdds dealOdds(const Levels& lv);
Arrangement generateDeal(const DealOdds& odds, Rng& rng);

enum Match : uint8_t { kMiss = 0, kRankMatch, kSuitMatch, kExact };

struct CardResult {
    Match match = kMiss;
    uint8_t combo = 0;          // position in the current run of exact cards (1 = first)
    double points = 0;          // points for this card
    double bonus = 0;           // suit-complete bonus paid on this card
    bool completesSuit = false; // this card finished a fully exact suit
};

// Extra payouts worked out once the whole deal is known (from stickers).
enum DealBonusKind : uint8_t { kBonusRainbow, kBonusRoyal, kBonusClose, kBonusPiggy };
struct DealBonus {
    DealBonusKind kind;
    double factor;  // the deal's points were multiplied by this (1 for Piggy bank)
    double points;  // what it added
};

struct DealResult {
    Arrangement at{};
    std::array<CardResult, kCards> cards{};
    int exact = 0, suitOnly = 0, rankOnly = 0;
    int bestCombo = 0;
    int suitsCompleted = 0;
    std::array<bool, kSuits> suitComplete{};
    std::vector<DealBonus> bonuses;  // paid when the deal ends, after every card
    double bonusTotal = 0;
    double total = 0;                // cards and bonuses together
    bool perfect = false;
};

// How a deal is scored: the base rules plus whatever stickers change.
// A default ScoreContext scores by the plain rules. See stickers.hpp.
struct ScoreContext {
    double multiplier = 1;  // every card's points and bonus (Big Tips, some stickers)
    std::array<double, kCards> exactMult;  // an exact card in this slot scores this many times more
    std::array<bool, kCards> keepsRun{};   // a miss in this slot does not end the run
    std::array<bool, kCards> pairStart{};  // this slot and the next both exact: both x pairMult
    double pairMult = 3;
    std::array<double, kRanks> rankMult;   // every card of this rank, any match
    double nearMissPoints = 0;  // a card one slot from its own place scores this (0 = off)
    int suitBonusNeed = kRanks; // exact cards a suit needs for its bonus
    // Deal-wide, once all 52 are known.
    double rainbow = 1;         // x when every suit has rainbowNeed or more exact cards
    int rainbowNeed = 5;
    double royal = 1;           // x for each suit whose J, Q, K and A are all exact
    double soClose = 1;         // x when exactly two cards swapped places (50 exact)
    double piggy = 0;           // pays this many points, at most the deal's own points
    ScoreContext() {
        exactMult.fill(1);
        rankMult.fill(1);
    }
};

// `multiplier` scales every card's points and bonus (the Big Tips talent).
DealResult scoreDeal(const Arrangement& at, double multiplier = 1.0);
DealResult scoreDeal(const Arrangement& at, const ScoreContext& ctx);

// Exact probability that the next deal is perfect (all 52 in place).
double perfectProbability(const Levels& lv);
double perfectProbability(const DealOdds& odds);
// Probability of a perfect deal with no upgrades: 1 / 52!.
double uniformPerfectProbability();

constexpr int kHistory = 120;

struct Stats {
    int64_t deals = 0;
    int64_t exactCards = 0;     // exact cards over all deals
    int bestExact = 0;
    int bestCombo = 0;
    int64_t suitsCompleted = 0;
    int64_t perfectDecks = 0;
    double earned = 0;          // lifetime points
    double playSeconds = 0;
};

// ---------------------------------------------------------------- endgame
// After a perfect deck the player may seal the deck: the run resets and pays
// Seals, which buy permanent talents. House Rules are optional restrictions
// for one deck. See docs/ENDGAME.md.

enum Talent : int {
    kOldHabits,     // start every deck with Auto-Deal
    kBigTips,       // points x1.5 ... x5
    kBulkDiscount,  // upgrade prices -10% ... -60%
    kWarmHands,     // start with Quick Hands at level 3, 6, 9
    kStickyFingers, // +1 sticker spot per level
    kTalentCount
};
using Talents = std::array<int, kTalentCount>;

const char* talentName(int t);
int talentMax(int t);
int talentCost(int t, int level);  // Seals to go from `level` to `level + 1`
double pointMultiplier(const Talents& t);

enum Rule : int {
    kNoRule,
    kCourtHoliday,  // no court-card upgrades
    kTightBudget,   // upgrade prices x3
    kLowCeiling,    // suits stop at level 16
    kHandsOn,       // no Auto-Deal
    kSlowHands,     // no Quick Hands
    kRuleCount
};
const char* ruleName(int r);
const char* ruleText(int r);   // one line: what the rule forbids
int ruleReward(int r);         // one-time Seals for sealing a deck dealt under it
constexpr int kRulesUnlockAt = 3;      // sealed decks before House Rules open
constexpr int kLowCeilingLevel = 16;

// Card backs: cosmetic, unlocked by milestones.
enum CardBack : int {
    kBackClassic, kBackWax, kBackShelf, kBackSwift,
    kBackJester, kBackLedger, kBackMidnight, kBackGoldLeaf, kBackHourglass,
    kBackCount
};
const char* backName(int b);
const char* backHint(int b);  // how to unlock it

struct DeckRecord {
    int rule = kNoRule;
    double firstPerfectSeconds = 0;  // play time when its first perfect deck came
    double seconds = 0;              // play time when it was sealed
    int64_t deals = 0;
    int64_t perfects = 0;
    int seals = 0;                   // Seals it paid, rule reward included
};

struct Meta {
    int64_t seals = 0;               // unspent
    Talents talents{};
    std::vector<DeckRecord> decks;   // sealed decks, oldest first
    int rule = kNoRule;              // House Rule of the current deck
    uint32_t rulesDone = 0;          // bit r: rule r completed (reward paid)
    uint32_t backs = 1;              // bit b: card back b unlocked
    int back = kBackClassic;         // chosen card back
    // Totals over sealed decks (add the current deck's Stats for lifetime).
    int64_t deals = 0, perfects = 0;
    double earned = 0, playSeconds = 0;
    // Odd facts beside the odds: this save's own order of them, and which
    // fixed facts (facts.hpp) the player has seen, for the Collection.
    uint64_t factSeed = 0;  // 0 = not chosen yet
    std::array<uint64_t, 2> factsSeen{};
    // Sticker album: bit t set once a sticker of type t was kept (and in foil).
    uint64_t album = 0, albumFoil = 0;
};
inline bool factSeen(const Meta& m, int id) {
    return id >= 0 && id < 128 && ((m.factsSeen[static_cast<size_t>(id / 64)] >> (id % 64)) & 1u);
}
inline void markFactSeen(Meta& m, int id) {
    if (id >= 0 && id < 128) m.factsSeen[static_cast<size_t>(id / 64)] |= uint64_t{1} << (id % 64);
}

// A sticker on the row (stickers.hpp has the catalogue and the rules).
struct PlacedSticker {
    int type = 0;
    int slot = -1;      // 0..51 on the row; -1 = in hand, waiting to be stuck on
    bool foil = false;
    int64_t since = 0;  // deals dealt this deck when it was kept (for Tally)
};
struct StickerOffer {
    int type = 0;
    bool foil = false;
};

struct GameState {
    double points = 0;
    Levels lv{};
    bool autoDeal = false;        // auto-deal switched on (needs the upgrade)
    Stats stats;
    int64_t firstPerfectDeal = 0; // deal number of the first perfect deck, 0 = not yet
    double firstPerfectTime = 0;  // play time when it happened
    std::vector<uint8_t> history; // exact counts of recent deals, oldest first
    uint32_t hints = 0;           // tutorial hints already shown (bit flags)
    // Stickers: they belong to this deck and come off when it is sealed.
    std::vector<PlacedSticker> stickers;
    std::vector<StickerOffer> offer;  // an opened pack waiting for a pick (empty if none)
    int packsBought = 0;              // prices rise with each
    int packsOpened = 0;              // bought or found; more spots at 5 and 10
    int packsWaiting = 0;             // found packs not opened yet
    uint32_t packsFound = 0;          // which found-pack milestones this deck has reached
    uint32_t packsFoundNew = 0;       // set by the last recordDealStats: milestones it reached
    Meta meta;                        // kept when a deck is sealed
};

// Prices and caps for this game: talents and the House Rule applied.
double priceOf(const GameState& s, int u);           // price of the next level
double priceFactor(const GameState& s);              // multiplier on base prices
int levelCap(const GameState& s, int u);             // maxLevel, lowered by a House Rule
bool blockedByRule(const GameState& s, int u);       // the rule caps it below its max
inline double pointMultiplier(const GameState& s) { return pointMultiplier(s.meta.talents); }

bool isMaxed(const GameState& s, int u);
bool canAfford(const GameState& s, int u);
bool purchase(GameState& s, int u);

bool canSeal(const GameState& s);        // at least one perfect deck this deck
int sealBonus(const GameState& s);       // 0..10 from extra perfect decks
int sealsForDeck(const GameState& s);    // 10 + bonus (0 if it can't be sealed)
int ruleRewardDue(const GameState& s);   // one-time House Rule reward, else 0
bool rulesUnlocked(const GameState& s);
// Seals the deck: pays Seals, records it, unlocks card backs, resets the run
// and starts the next deck under `nextRule`. Returns the Seals paid (0 if
// the deck could not be sealed, in which case nothing changes).
int sealDeck(GameState& s, int nextRule);
// Gives the start-of-deck talents (Auto-Deal, Quick Hands levels) to the
// current deck if it has less. Called when a deck starts and after buying.
void applyStartingTalents(GameState& s);
bool canBuyTalent(const GameState& s, int t);
bool buyTalent(GameState& s, int t);

// Found packs: a free sticker pack the first time a deck reaches each of these.
enum FoundPack : int { kFoundSuit, kFoundRun20, kFoundRun30, kFoundRun40, kFoundPerfect, kFoundCount };

void creditCard(GameState& s, const CardResult& r);          // pay one revealed card
void creditBonus(GameState& s, double points);               // pay a deal's end bonuses
void recordDealStats(GameState& s, const DealResult& r);     // stats (and found packs) once a deal ends
void applyDeal(GameState& s, const DealResult& r);           // both, all at once

} // namespace fc
