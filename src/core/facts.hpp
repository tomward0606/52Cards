// 52 Cards: odd facts to compare the perfect-deal odds with.
//
// The odds readout shows one comparison at a time: "Same odds as winning the
// EuroMillions jackpot with one ticket", "Like flipping heads 226 times in a
// row", "That's about 190 octodecillion times the age of the universe".
// Lines come from three sources, so there is always something to say at any
// magnitude from 1 in 2 to 1 in 52!:
//   - a library of fixed facts, each with its odds and where they come from;
//   - generators that work for any odds ("N heads in a row", "a perfect
//     shuffle of an N-card deck");
//   - time spans to measure the expected wait against.
// A picker draws from them with a per-save seed and avoids recent repeats,
// so every playthrough tells a different story.
#pragma once
#include <cstdint>
#include <deque>
#include <string>

namespace fc {

struct Fact {
    std::string text;    // a phrase that fits "Same odds as ...": "rolling a six"
    double odds = 0;     // 1 in this many
    const char* source;  // where the number comes from
};

int factCount();
const Fact& fact(int id);

// One line to show, and the fixed fact it used (-1 for generated lines), so
// the game can count which facts a player has seen.
struct Comparison {
    std::string text;
    int factId = -1;
};

class FactPicker {
public:
    explicit FactPicker(uint64_t seed = 1) : state_(seed ? seed : 1) {}
    void reseed(uint64_t seed) { state_ = seed ? seed : 1; }

    // A comparison for a perfect-deal chance p, given how long a deal takes
    // (for "how long" lines). Never the same line twice in a row, and it
    // avoids the last dozen or so.
    Comparison next(double p, double secondsPerDeal);

private:
    uint64_t rand();
    double unit() { return static_cast<double>(rand() >> 11) * 0x1.0p-53; }
    uint64_t state_;
    std::deque<uint64_t> recent_;
    uint64_t lastKey_ = ~uint64_t{0};
    int lastWording_ = -1;
};

// Pieces the picker uses, exposed for the tests.
std::string capitalized(std::string s);
std::string timesInARow(double count);  // 226 -> "226", 8.02 -> "8"
int deckSizeForOdds(double odds);       // the n with n! closest to odds (2..52)

} // namespace fc
