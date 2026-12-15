#include "stickers.hpp"

#include <algorithm>
#include <cmath>

namespace fc {

namespace {

struct StickerInfo {
    const char* name;
    const char* text;
    bool positional;
    StickerFamily family;
    Rarity rarity;
    const char* icon[7];
};

// clang-format off
const StickerInfo kStickers[kStickerCount] = {
    {"Magnet", "This slot's card +30% lock, the slots either side +10%.", true, kFamilyOdds, kCommon,
     {"##...##", "##...##", "##...##", "##...##", "##...##", ".#####.", "..###.."}},
    {"Anchor", "This slot's card always locks in place.", true, kFamilyOdds, kRare,
     {"..###..", "..#.#..", "..###..", "...#...", "#..#..#", "##.#.##", ".#####."}},
    {"Bookends", "The first and last card of this section +30% lock.", true, kFamilyOdds, kCommon,
     {"##...##", "#.....#", "#.....#", "#.....#", "#.....#", "#.....#", "##...##"}},
    {"Favourite Suit", "This section's cards +12% lock.", true, kFamilyOdds, kCommon,
     {".##.##.", "#######", "#######", "#######", ".#####.", "..###..", "...#..."}},
    {"Homebody", "Tidy Piles pulls this section's suit home 30% more often.", true, kFamilyOdds, kUncommon,
     {"...#...", "..###..", ".#####.", "#######", ".##.##.", ".##.##.", ".##.##."}},
    {"Royal Guard", "The J, Q, K and A of this section +25% lock.", true, kFamilyOdds, kUncommon,
     {"#######", "#.....#", "#.###.#", "#.###.#", ".#.#.#.", "..#.#..", "...#..."}},
    {"Underdog", "Your lowest suit upgrade's 13 cards +15% lock.", false, kFamilyOdds, kUncommon,
     {"...#...", "..###..", ".#####.", "...#...", "...#...", "...#...", "#######"}},
    {"Neat Freak", "Tidy Piles pulls every suit home 10% more often.", false, kFamilyOdds, kCommon,
     {"...#...", "...#...", "...#...", "..###..", ".#####.", ".#.#.#.", "#.#.#.#"}},
    {"Court Jester", "The Tens count as court cards: the Jacks upgrade helps them too.", false, kFamilyOdds,
     kUncommon, {"#.....#", "##...##", ".##.##.", ".#####.", ".#####.", "#######", "#.#.#.#"}},
    {"Small Fry", "Every 2, 3 and 4 +10% lock.", false, kFamilyOdds, kCommon,
     {".......", "..###.#", ".#####.", "##.####", ".#####.", "..###.#", "......."}},
    {"Four-Leaf Clover", "Every card +3% lock.", false, kFamilyOdds, kRare,
     {".##.##.", "###.###", ".##.##.", "...#...", ".##.##.", "###.###", ".##.##."}},

    {"Spotlight", "An exact card in this slot scores x5.", true, kFamilyPoints, kCommon,
     {"#..#..#", ".#.#.#.", "..###..", "#######", "..###..", ".#.#.#.", "#..#..#"}},
    {"Bookmark", "A miss in this slot doesn't end your run of stars.", true, kFamilyPoints, kUncommon,
     {".#####.", ".#####.", ".#####.", ".#####.", ".##.##.", ".#...#.", "......."}},
    {"Pair", "This slot and the next both exact: both score x3.", true, kFamilyPoints, kCommon,
     {".......", "##...##", "##...##", "#######", "##...##", "##...##", "......."}},
    {"Lucky Sevens", "Sevens score x7.", false, kFamilyPoints, kCommon,
     {"#######", ".....##", "....##.", "...##..", "..##...", "..##...", "..##..."}},
    {"Royal Court", "Deal x1.5 for each suit whose J, Q, K and A are all exact.", false, kFamilyPoints,
     kUncommon, {".......", "#..#..#", "##.#.##", "#######", "#######", "#######", "......."}},
    {"Rainbow", "Deal x2 when every suit has 5 or more exact cards.", false, kFamilyPoints, kUncommon,
     {"..###..", ".#...#.", "#.###.#", "#.#.#.#", "#.#.#.#", "#.#.#.#", "......."}},
    {"Near Miss", "A card one slot away from its own place scores 10.", false, kFamilyPoints, kCommon,
     {".#####.", "#.....#", "#.###.#", "#.#.#.#", "#.###.#", "#.....#", ".#####."}},
    {"So Close", "Deal x10 when exactly two cards swapped places.", false, kFamilyPoints, kRare,
     {"....#..", "#######", "....#..", ".......", "..#....", "#######", "..#...."}},
    {"Tally", "Points +5% for every 100 deals since you kept it (up to x3).", false, kFamilyPoints, kCommon,
     {".......", "#.#.#.#", "#.#.#.#", "#######", "#.#.#.#", "#.#.#.#", "......."}},
    {"Piggy Bank", "After each deal, pays 0.5% of your banked points (no more than the deal itself).", false,
     kFamilyPoints, kUncommon, {"...##..", ".......", ".#####.", "##.####", "#######", ".#####.", ".#...#."}},
    {"Slow and Steady", "Points x2 while Quick Hands is level 5 or lower.", false, kFamilyPoints, kCommon,
     {".......", "..###..", ".#####.", ".######", "#######", ".#...#.", "......."}},
    {"Night Owl", "Points x1.5 while the game is in the background.", false, kFamilyPoints, kUncommon,
     {"..###..", ".##....", "##.....", "##.....", "##.....", ".##....", "..###.."}},
    {"Glass", "Points x3. Each deal has a 1 in 60 chance to break it.", false, kFamilyPoints, kRare,
     {"#######", "#.....#", ".#...#.", "..###..", "...#...", "...#...", ".#####."}},
    {"Twelve's Enough", "A suit bonus needs only 12 of its 13 cards exact.", false, kFamilyPoints, kUncommon,
     {".#..##.", "##.#..#", ".#....#", ".#...#.", ".#..#..", ".#.#...", "###.###"}},
    {"Collector", "Points +10% for each different sticker on the row.", false, kFamilyPoints, kUncommon,
     {"######.", "#....##", "#.##.##", "#....##", "#.##.##", "#....##", "######."}},

    {"Mirror", "Works as a copy of the nearest sticker to its left.", true, kFamilyOther, kRare,
     {".#####.", "#.....#", "#.#...#", "#..#..#", "#...#.#", "#.....#", ".#####."}},
    {"Metronome", "Auto-Deal's pause between deals is halved.", false, kFamilyOther, kCommon,
     {"....#..", "...#...", "..###..", "..#.#..", ".#...#.", ".#...#.", "#######"}},
    {"Coupon", "Upgrade prices -25%, but points -20%.", false, kFamilyOther, kUncommon,
     {"##...#.", "##..#..", "...#...", "..#....", ".#...##", "#....##", "......."}},
    {"Magnifier", "Sticker packs offer one more sticker to choose from.", false, kFamilyOther, kUncommon,
     {".###...", "#...#..", "#...#..", "#...#..", ".###...", ".....#.", "......#"}},
};
// clang-format on

const char* const kRarityNames[3] = {"Common", "Uncommon", "Rare"};
const int kRarityWeight[3] = {10, 6, 3};
constexpr int kFoilOdds = 12;       // 1 sticker in this many is foil
constexpr double kPackBase = 300;
constexpr double kPackGrowth = 2.0;

double tidyPrice(double c) {
    if (c < 100) return std::round(c);
    const double mag = std::pow(10.0, std::floor(std::log10(c)) - 1);
    return std::round(c / mag) * mag;
}

// Chance a lock (or pull) misses, after adding a boost of `b`.
void boost(double& miss, double b) { miss *= 1.0 - b; }

int countEffective(const GameState& s, int type) {
    int n = 0;
    for (int i = 0; i < static_cast<int>(s.stickers.size()); ++i)
        if (s.stickers[static_cast<size_t>(i)].slot >= 0 && effectiveSticker(s, i) == type) ++n;
    return n;
}

} // namespace

const char* stickerName(int t) { return kStickers[t].name; }
const char* stickerText(int t) { return kStickers[t].text; }
bool stickerPositional(int t) { return kStickers[t].positional; }
StickerFamily stickerFamily(int t) { return kStickers[t].family; }
Rarity stickerRarity(int t) { return kStickers[t].rarity; }
const char* rarityName(int r) { return kRarityNames[std::clamp(r, 0, 2)]; }
const char* const* stickerIcon(int t) { return kStickers[t].icon; }

int stickerSpots(const GameState& s) {
    const int n = kStickerBaseSpots + s.meta.talents[kStickyFingers] + (s.packsOpened >= 5) + (s.packsOpened >= 10);
    return std::min(n, kStickerMaxSpots);
}

int stickersPlaced(const GameState& s) {
    int n = 0;
    for (const PlacedSticker& p : s.stickers) n += p.slot >= 0;
    return n;
}

int heldSticker(const GameState& s) {
    for (size_t i = 0; i < s.stickers.size(); ++i)
        if (s.stickers[i].slot < 0) return static_cast<int>(i);
    return -1;
}

int stickerAt(const GameState& s, int slot) {
    if (slot < 0) return -1;
    for (size_t i = 0; i < s.stickers.size(); ++i)
        if (s.stickers[i].slot == slot) return static_cast<int>(i);
    return -1;
}

int stickerCount(const GameState& s, int type) {
    int n = 0;
    for (const PlacedSticker& p : s.stickers) n += p.slot >= 0 && p.type == type;
    return n;
}

int effectiveSticker(const GameState& s, int index) {
    if (index < 0 || index >= static_cast<int>(s.stickers.size())) return -1;
    const PlacedSticker& me = s.stickers[static_cast<size_t>(index)];
    if (me.type != kMirror) return me.type;
    if (me.slot < 0) return -1;
    int best = -1, bestSlot = -1;
    for (const PlacedSticker& p : s.stickers)
        if (p.slot >= 0 && p.slot < me.slot && p.type != kMirror && p.slot > bestSlot) {
            best = p.type;
            bestSlot = p.slot;
        }
    return best;
}

double tallyMultiplier(const GameState& s, int64_t since) {
    const int64_t hundreds = std::max<int64_t>(0, s.stats.deals - since) / 100;
    return std::min(3.0, 1.0 + 0.05 * static_cast<double>(hundreds));
}

// ---------------------------------------------------------------- packs

double packPrice(const GameState& s) {
    return tidyPrice(kPackBase * std::pow(kPackGrowth, s.packsBought) * (s.meta.rule == kTightBudget ? 3.0 : 1.0));
}

int packSize(const GameState& s) { return 3 + std::min(2, countEffective(s, kMagnifier)); }

bool canBuyPack(const GameState& s) { return s.offer.empty() && heldSticker(s) < 0 && s.points >= packPrice(s); }

void rollOffer(GameState& s, Rng& rng) {
    s.offer.clear();
    const int n = packSize(s);
    bool taken[kStickerCount] = {};
    for (int k = 0; k < n; ++k) {
        int total = 0;
        for (int t = 0; t < kStickerCount; ++t)
            if (!taken[t]) total += kRarityWeight[kStickers[t].rarity];
        int pick = rng.below(total), t = 0;
        for (; t < kStickerCount; ++t) {
            if (taken[t]) continue;
            pick -= kRarityWeight[kStickers[t].rarity];
            if (pick < 0) break;
        }
        t = std::min(t, kStickerCount - 1);
        taken[t] = true;
        s.offer.push_back({t, rng.below(kFoilOdds) == 0});
    }
}

bool buyPack(GameState& s, Rng& rng) {
    if (!canBuyPack(s)) return false;
    s.points -= packPrice(s);
    ++s.packsBought;
    ++s.packsOpened;
    rollOffer(s, rng);
    return true;
}

bool openFoundPack(GameState& s, Rng& rng) {
    if (s.packsWaiting <= 0 || !s.offer.empty() || heldSticker(s) >= 0) return false;
    --s.packsWaiting;
    ++s.packsOpened;
    rollOffer(s, rng);
    return true;
}

bool takeOffer(GameState& s, int i) {
    if (i < 0 || i >= static_cast<int>(s.offer.size()) || heldSticker(s) >= 0) return false;
    const StickerOffer o = s.offer[static_cast<size_t>(i)];
    s.offer.clear();
    PlacedSticker p;
    p.type = o.type;
    p.foil = o.foil;
    p.slot = -1;
    p.since = s.stats.deals;
    s.stickers.push_back(p);
    s.meta.album |= uint64_t{1} << o.type;
    if (o.foil) s.meta.albumFoil |= uint64_t{1} << o.type;
    return true;
}

void skipOffer(GameState& s) { s.offer.clear(); }

PlaceResult placeHeld(GameState& s, int slot, int swapTo) {
    const int h = heldSticker(s);
    if (h < 0 || slot < 0 || slot >= kCards) return PlaceResult::Invalid;
    const int there = stickerAt(s, slot);
    if (there >= 0) {
        if (swapTo >= 0 && swapTo < kCards && stickerAt(s, swapTo) < 0) {
            s.stickers[static_cast<size_t>(there)].slot = swapTo;
            s.stickers[static_cast<size_t>(h)].slot = slot;
            return PlaceResult::Swapped;
        }
        s.stickers[static_cast<size_t>(h)].slot = slot;
        s.stickers.erase(s.stickers.begin() + there);
        return PlaceResult::Replaced;
    }
    if (stickersPlaced(s) >= stickerSpots(s)) return PlaceResult::Full;
    s.stickers[static_cast<size_t>(h)].slot = slot;
    return PlaceResult::Placed;
}

bool pickUp(GameState& s, int slot) {
    if (heldSticker(s) >= 0 || !s.offer.empty()) return false;
    const int i = stickerAt(s, slot);
    if (i < 0) return false;
    s.stickers[static_cast<size_t>(i)].slot = -1;
    return true;
}

void discardHeld(GameState& s) {
    const int h = heldSticker(s);
    if (h >= 0) s.stickers.erase(s.stickers.begin() + h);
}

// ---------------------------------------------------------------- effects

DealOdds dealOdds(const GameState& s) { return dealOdds(s, s.lv); }

DealOdds dealOdds(const GameState& s, const Levels& lv) {
    DealOdds o = dealOdds(lv);
    std::array<double, kCards> miss;
    std::array<bool, kCards> anchor{};
    std::array<double, kSuits> sortMiss;
    miss.fill(1);
    sortMiss.fill(1);
    bool jester = false;

    for (int i = 0; i < static_cast<int>(s.stickers.size()); ++i) {
        const int slot = s.stickers[static_cast<size_t>(i)].slot;
        if (slot < 0) continue;
        const int sec = suitOf(slot), first = sec * kRanks;
        switch (effectiveSticker(s, i)) {
        case kMagnet:
            boost(miss[slot], 0.30);
            if (slot > 0) boost(miss[slot - 1], 0.10);
            if (slot + 1 < kCards) boost(miss[slot + 1], 0.10);
            break;
        case kAnchor: anchor[slot] = true; break;
        case kBookends:
            boost(miss[first], 0.30);
            boost(miss[first + kRanks - 1], 0.30);
            break;
        case kFavourite:
            for (int r = 0; r < kRanks; ++r) boost(miss[first + r], 0.12);
            break;
        case kHomebody: boost(sortMiss[sec], 0.30); break;
        case kRoyalGuard:
            for (int r = kJackRank; r < kRanks; ++r) boost(miss[first + r], 0.25);
            break;
        case kUnderdog: {
            int low = kHearts;
            for (int u = kHearts; u <= kSpades; ++u)
                if (lv[u] <= lv[low]) low = u;  // ties go to the later suit
            for (int r = 0; r < kRanks; ++r) boost(miss[low * kRanks + r], 0.15);
            break;
        }
        case kNeatFreak:
            for (double& m : sortMiss) boost(m, 0.10);
            break;
        case kCourtJester: jester = true; break;
        case kSmallFry:
            for (int c = 0; c < kCards; ++c)
                if (rankOf(c) <= 2) boost(miss[c], 0.10);
            break;
        case kClover:
            for (double& m : miss) boost(m, 0.03);
            break;
        default: break;
        }
    }
    if (jester) {
        const double j = rankLock(lv[kJacks]);
        for (int sct = 0; sct < kSuits; ++sct) boost(miss[sct * kRanks + kJackRank - 1], j);
    }
    // Untouched chances are left exactly as they were.
    for (int c = 0; c < kCards; ++c) {
        if (anchor[c]) o.lock[c] = 1.0;
        else if (miss[c] != 1.0) o.lock[c] = std::clamp(1.0 - (1.0 - o.lock[c]) * miss[c], 0.0, 1.0);
    }
    for (int sct = 0; sct < kSuits; ++sct)
        if (sortMiss[sct] != 1.0) o.sort[sct] = 1.0 - (1.0 - o.sort[sct]) * sortMiss[sct];
    return o;
}

ScoreContext scoreContext(const GameState& s, bool unfocused) {
    ScoreContext ctx;
    ctx.multiplier = pointMultiplier(s);
    bool kinds[kStickerCount] = {};
    int distinct = 0;
    for (int i = 0; i < static_cast<int>(s.stickers.size()); ++i) {
        const PlacedSticker& p = s.stickers[static_cast<size_t>(i)];
        if (p.slot < 0) continue;
        if (!kinds[p.type]) {
            kinds[p.type] = true;
            ++distinct;
        }
        if (p.foil) ctx.multiplier *= kFoilBonus;
        switch (effectiveSticker(s, i)) {
        case kSpotlight: ctx.exactMult[p.slot] *= 5; break;
        case kBookmark: ctx.keepsRun[p.slot] = true; break;
        case kPair:
            if (p.slot + 1 < kCards) ctx.pairStart[p.slot] = true;
            break;
        case kLuckySevens: ctx.rankMult[5] *= 7; break;
        case kRoyalCourt: ctx.royal *= 1.5; break;
        case kRainbow: ctx.rainbow *= 2; break;
        case kNearMiss: ctx.nearMissPoints = balance().exactPoints; break;
        case kSoClose: ctx.soClose *= 10; break;
        case kTally: ctx.multiplier *= tallyMultiplier(s, p.since); break;
        case kPiggyBank: ctx.piggy += 0.005 * s.points; break;
        case kSlowSteady:
            if (s.lv[kSpeed] <= 5) ctx.multiplier *= 2;
            break;
        case kNightOwl:
            if (unfocused) ctx.multiplier *= 1.5;
            break;
        case kGlass: ctx.multiplier *= 3; break;
        case kTwelve: ctx.suitBonusNeed = kRanks - 1; break;
        case kCoupon: ctx.multiplier *= 0.8; break;
        default: break;
        }
    }
    const int collectors = countEffective(s, kCollector);
    for (int k = 0; k < collectors; ++k) ctx.multiplier *= 1.0 + 0.1 * distinct;
    return ctx;
}

double stickerPriceFactor(const GameState& s) { return std::pow(0.75, countEffective(s, kCoupon)); }

double stickerPauseFactor(const GameState& s) { return countEffective(s, kMetronome) > 0 ? 0.5 : 1.0; }

std::vector<int> afterDeal(GameState& s, Rng& rng) {
    std::vector<int> gone;
    for (int i = static_cast<int>(s.stickers.size()) - 1; i >= 0; --i) {
        const PlacedSticker& p = s.stickers[static_cast<size_t>(i)];
        if (p.slot < 0 || effectiveSticker(s, i) != kGlass) continue;
        if (rng.below(kGlassBreakOdds) == 0) {
            gone.push_back(p.type);
            s.stickers.erase(s.stickers.begin() + i);
        }
    }
    return gone;
}

} // namespace fc
