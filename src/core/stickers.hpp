// 52 Cards: stickers, the per-deck build (docs/REDESIGN.md, section 2, F1).
//
// Stickers are stuck onto slots of the 52-card row. Some care where they
// sit (a Magnet helps its own slot and its neighbours), the rest work from
// anywhere on the row. They come in packs: three on offer, keep one. They
// stay for the current deck and come off when it is sealed; every kind kept
// goes into the album for good.
//
// Every effect is one of three kinds, so the perfect-deal odds stay exact:
//  - a card's own lock chance, or a suit's Tidy Piles pull (DealOdds);
//  - scoring only (ScoreContext);
//  - pace or prices, which touch neither.
#pragma once
#include <string>
#include <vector>

#include "rng.hpp"
#include "rules.hpp"

namespace fc {

enum Sticker : int {
    // Odds: change lock or pull chances.
    kMagnet,        // this slot +30% lock, its neighbours +10%
    kAnchor,        // this slot always locks
    kBookends,      // first and last card of this section +30% lock
    kFavourite,     // this section +12% lock
    kHomebody,      // Tidy Piles pull +30% for this section's suit
    kRoyalGuard,    // J, Q, K, A of this section +25% lock
    kUnderdog,      // the lowest suit upgrade's cards +15% lock
    kNeatFreak,     // Tidy Piles pull +10% for every suit
    kCourtJester,   // the Tens get the Jacks upgrade too
    kSmallFry,      // every 2, 3 and 4 +10% lock
    kClover,        // every card +3% lock
    // Points.
    kSpotlight,     // an exact card here scores x5
    kBookmark,      // a miss here does not end the run
    kPair,          // this slot and the next both exact: both x3
    kLuckySevens,   // Sevens score x7
    kRoyalCourt,    // x1.5 for each suit with J, Q, K, A all exact
    kRainbow,       // x2 when every suit has 5+ exact cards
    kNearMiss,      // a card one slot from its place scores 10
    kSoClose,       // x10 when exactly two cards swapped places
    kTally,         // +5% points for every 100 deals since it was kept, up to x3
    kPiggyBank,     // after each deal, 0.5% of your banked points (up to the deal's own)
    kSlowSteady,    // points x2 while Quick Hands is Lv 5 or lower
    kNightOwl,      // points x1.5 while the game window is in the background
    kGlass,         // points x3; 1 deal in 60 it breaks
    kTwelve,        // a suit bonus needs only 12 of its 13 cards
    kCollector,     // +10% points for each different sticker on the row
    // Other.
    kMirror,        // works as a copy of the nearest sticker to its left
    kMetronome,     // Auto-Deal's pause between deals is halved
    kCoupon,        // upgrade prices -25%, points -20%
    kMagnifier,     // sticker packs offer one more sticker
    kStickerCount
};

enum StickerFamily : int { kFamilyOdds, kFamilyPoints, kFamilyOther };
enum Rarity : int { kCommon, kUncommon, kRare };

const char* stickerName(int t);
const char* stickerText(int t);      // what it does, one sentence
bool stickerPositional(int t);       // where it sits matters
StickerFamily stickerFamily(int t);
Rarity stickerRarity(int t);
const char* rarityName(int r);
// A 7x7 picture: seven rows of seven characters, '#' drawn and '.' empty.
const char* const* stickerIcon(int t);

constexpr int kStickerBaseSpots = 3;
constexpr int kStickerMaxSpots = 8;
constexpr double kFoilBonus = 1.25;   // each foil sticker: points x1.25
constexpr int kGlassBreakOdds = 60;   // Glass breaks 1 deal in this many

int stickerSpots(const GameState& s);    // how many may be on the row
int stickersPlaced(const GameState& s);  // how many are on the row now
int heldSticker(const GameState& s);     // index of the sticker in hand, or -1
int stickerAt(const GameState& s, int slot);  // index of the sticker on a slot, or -1
int stickerCount(const GameState& s, int type);  // on the row (Mirrors not counted as copies)

double packPrice(const GameState& s);    // the next pack bought with points
int packSize(const GameState& s);        // stickers on offer per pack
bool canBuyPack(const GameState& s);
// Opens a pack: pays for it (buyPack) or uses up a found one (openFoundPack)
// and puts its stickers on offer. Not while an offer or a held sticker waits.
bool buyPack(GameState& s, Rng& rng);
bool openFoundPack(GameState& s, Rng& rng);
void rollOffer(GameState& s, Rng& rng);  // the stickers on offer (distinct kinds)
// Keeps offer i: it goes into the hand, waiting to be stuck on.
bool takeOffer(GameState& s, int i);
void skipOffer(GameState& s);

enum class PlaceResult { Placed, Replaced, Swapped, Full, Invalid };
// Sticks the held sticker onto a slot. If another sticker is there, it is
// swapped to `swapTo` (where the held one came from) or, with swapTo < 0,
// replaced and lost. On an empty slot it needs a free spot.
PlaceResult placeHeld(GameState& s, int slot, int swapTo = -1);
bool pickUp(GameState& s, int slot);     // takes a sticker off the row into the hand
void discardHeld(GameState& s);          // the sticker in hand is thrown away

// What the stickers on the row do, for this deck's levels.
DealOdds dealOdds(const GameState& s);
DealOdds dealOdds(const GameState& s, const Levels& lv);
// Scoring for the next deal. `unfocused`: the game window is in the
// background (Night owl).
ScoreContext scoreContext(const GameState& s, bool unfocused = false);
double stickerPriceFactor(const GameState& s);   // Coupon
double stickerPauseFactor(const GameState& s);   // Metronome
// The sticker type a slot's sticker works as (a Mirror copies), or -1.
int effectiveSticker(const GameState& s, int index);
// Current Tally multiplier for a sticker kept at deal `since`.
double tallyMultiplier(const GameState& s, int64_t since);

// After each deal: Glass may break. Returns the types of stickers that came
// off the row (empty if none).
std::vector<int> afterDeal(GameState& s, Rng& rng);

} // namespace fc
