#include "facts.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "format.hpp"

namespace fc {

namespace {

// ---------------------------------------------------------------- data

// Fixed facts. Card, dice and lottery odds are exact arithmetic (shown in the
// source column). Real-world figures are estimates and say so in the text or
// the source. Text is a phrase that reads after "Same odds as".
struct FactSeed {
    const char* text;
    double odds;
    const char* source;
};

const FactSeed kFactSeeds[] = {
    {"calling a coin toss right", 2, "1/2"},
    {"guessing the suit of a card from a shuffled deck", 4, "13/52"},
    {"rolling a six", 6, "1/6"},
    {"rolling a seven with two dice", 6, "6/36"},
    {"guessing someone's birth month", 12, "1/12"},
    {"drawing an ace from a shuffled deck", 13, "4/52"},
    {"rolling a double six", 36, "1/36"},
    {"picking the winner of a 40-horse race with a pin", 40, "1/40"},
    {"drawing the Ace of Spades from a shuffled deck", 52, "1/52"},
    {"being dealt pocket aces at hold'em", 221, "6 / C(52,2)"},
    {"guessing a stranger's birthday", 365, "1/365"},
    {"a full house in your first five cards", 694.17, "3,744 / 2,598,960"},
    {"opening a three-digit bike lock on the first try", 1000, "1/1,000"},
    {"a Yahtzee in a single throw", 1296, "6 / 6^5"},
    {"being born on 29 February", 1461, "one day in four years"},
    {"four of a kind in your first five cards", 4165, "624 / 2,598,960"},
    {"the next clover you pick having four leaves", 5076,
     "2017 survey of 5.7 million clovers (older estimates say 1 in 10,000)"},
    {"guessing a four-digit PIN first time", 10000, "1/10^4"},
    {"a straight flush in your first five cards", 64974, "40 / 2,598,960"},
    {"the top four cards of a shuffled deck all being aces", 270725, "1 / C(52,4)"},
    {"a royal flush in your first five cards", 649740, "4 / 2,598,960"},
    {"guessing a six-digit code first time", 1e6, "1/10^6"},
    {"being struck by lightning this year in the US", 1222000, "US National Weather Service"},
    {"a scrambled 2x2 pocket cube falling out solved", 3674160, "3,674,160 positions"},
    {"winning the UK Lotto jackpot with one ticket", 45057474, "C(59,6)"},
    {"winning the EuroMillions jackpot with one ticket", 139838160, "C(50,5) x C(12,2)"},
    {"winning the Mega Millions jackpot with one ticket", 290472336, "C(70,5) x 24, since April 2025"},
    {"winning the Powerball jackpot with one ticket", 292201338, "C(69,5) x 26"},
    {"shuffling just the 13 Hearts and getting them in order", 6227020800.0, "13!"},
    {"picking one particular person out of everyone on Earth", 8.2e9, "UN: about 8.2 billion people (2025)"},
    {"being dealt all 13 cards of one suit at bridge", 158753389900.0, "4 / C(52,13)"},
    {"picking one particular star in the Milky Way", 2e11, "NASA: 100 to 400 billion stars; 200 billion used"},
    {"guessing a 20-letter strand of DNA", 1099511627776.0, "4^20"},
    {"picking one particular second since the Big Bang", 4.35e17, "13.8 billion years in seconds"},
    {"picking one particular grain of sand on Earth's beaches", 7.5e18,
     "a rough, often-quoted estimate (University of Hawaii)"},
    {"a perfect March Madness bracket by coin flips", 9223372036854775808.0, "2^63"},
    {"a randomly scrambled 3x3 puzzle cube falling out solved", 43252003274489856000.0, "number of positions"},
    {"shuffling the 22 Major Arcana tarot cards into order", 1.1240007277776077e21, "22!"},
    {"guessing a finished sudoku grid", 6.670903752021073e21, "6,670,903,752,021,072,936,960 grids"},
    {"the top 13 cards of a shuffled deck being Hearts 2 to Ace, in order", 3.954242643911239e21, "52! / 39!"},
    {"picking one particular water molecule in a glass of water", 8.36e24, "250 ml / 18 g per mol x Avogadro"},
    {"a perfect bridge deal: every player gets a whole suit", 2.2351974068953664e27, "52! / (13!^4 x 4!)"},
    {"picking one particular atom in your body", 7e27, "a common estimate for a 70 kg adult"},
    {"flipping a coin 100 times and getting 100 heads", 1.2676506002282294e30, "2^100"},
    {"guessing a 128-bit encryption key first time", 3.402823669209385e38, "2^128"},
    {"picking one particular atom out of the whole Earth", 1.33e50, "a common estimate"},
};

// "a cat walking on a keyboard typing ..." facts. The keyboard has 26
// letters and a space bar, each as likely as the others: 1 in 27^length.
const char* const kCatPhrases[] = {
    "meow", "shuffle", "abracadabra", "once upon a time", "patience is a virtue", "the cat sat on the mat",
    "a watched pot never boils", "a stitch in time saves nine", "it was a dark and stormy night",
    "the early bird catches the worm", "good things come to those who wait",
    "where there is a will there is a way", "the quick brown fox jumps over the lazy dog",
};

// Things to do several times in a row: "flipping heads 226 times in a row".
struct Repeat {
    const char* phrase;
    double odds;
    bool yearly;  // "every year for N years" instead of "N times in a row"
};
const Repeat kRepeats[] = {
    {"flipping heads", 2, false},
    {"rolling a six", 6, false},
    {"drawing the Ace of Spades from a fresh shuffle", 52, false},
    {"guessing a stranger's birthday", 365, false},
    {"guessing a four-digit PIN", 10000, false},
    {"being dealt a royal flush", 649740, false},
    {"being struck by lightning", 1222000, true},
    {"winning the EuroMillions jackpot", 139838160, false},
    {"winning the Mega Millions jackpot", 290472336, false},
    {"a perfect bridge deal", 2.2351974068953664e27, false},
};

// Time spans to measure the expected wait against.
struct Span {
    const char* one;   // "a cup of tea"; for uncountable spans, the phrase after "times"
    const char* many;  // "cups of tea"; nullptr for uncountable spans
    double seconds;
};
constexpr double kYear = 365.25 * 86400;
const Span kSpans[] = {
    {"a cup of tea steeping", "cups of tea", 240},
    {"a soft-boiled egg", "soft-boiled eggs", 360},
    {"the time sunlight takes to reach Earth", nullptr, 499},
    {"an orbit of the space station", "orbits of the space station", 92 * 60},
    {"a football match", "football matches", 90 * 60},
    {"a film", "films", 2 * 3600},
    {"a night's sleep", "nights' sleep", 8 * 3600},
    {"a trip to the Moon", "trips to the Moon", 3 * 86400},
    {"a fortnight", "fortnights", 14 * 86400},
    {"a summer holiday", "summer holidays", 42 * 86400},
    {"an Olympic cycle", "Olympic cycles", 4 * kYear},
    {"a human lifetime", "human lifetimes", 80 * kYear},
    {"the time since the Moon landing", nullptr, 57 * kYear},
    {"the time since the printing press", nullptr, 585 * kYear},
    {"the age of the Great Pyramid", nullptr, 4500 * kYear},
    {"the time since the last ice age", nullptr, 11700 * kYear},
    {"the time since the dinosaurs died out", nullptr, 66e6 * kYear},
    {"the age of the Earth", nullptr, 4.54e9 * kYear},
    {"the age of the universe", nullptr, 13.8e9 * kYear},
    {"the time until the last stars burn out", nullptr, 1e14 * kYear},
};
constexpr double kPeople = 8.2e9;

std::vector<Fact> buildFacts() {
    std::vector<Fact> out;
    for (const FactSeed& f : kFactSeeds) out.push_back({f.text, f.odds, f.source});
    for (const char* phrase : kCatPhrases) {
        const double odds = std::pow(27.0, static_cast<double>(std::string(phrase).size()));
        out.push_back({std::string("a cat on a keyboard typing \"") + phrase + "\"", odds,
                       "27 keys (letters and space), 27^length"});
    }
    std::sort(out.begin(), out.end(), [](const Fact& a, const Fact& b) { return a.odds < b.odds; });
    return out;
}

const std::vector<Fact>& facts() {
    static const std::vector<Fact> f = buildFacts();
    return f;
}

double logFactorial(int n) {
    double s = 0;
    for (int i = 2; i <= n; ++i) s += std::log10(static_cast<double>(i));
    return s;
}

bool isCat(const Fact& f) { return f.text.rfind("a cat ", 0) == 0; }

enum Family { kSame, kBracket, kRow, kDeck, kWait, kEveryone, kHalf, kFamilies };

} // namespace

int factCount() { return static_cast<int>(facts().size()); }
const Fact& fact(int id) { return facts()[static_cast<size_t>(id)]; }

std::string capitalized(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

std::string timesInARow(double count) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f", std::round(count));
    return buf;
}

int deckSizeForOdds(double odds) {
    const double target = std::log10(std::max(odds, 1.0));
    int best = 2;
    double bestDiff = 1e300;
    for (int n = 2; n <= 52; ++n) {
        const double d = std::fabs(logFactorial(n) - target);
        if (d < bestDiff) {
            bestDiff = d;
            best = n;
        }
    }
    return best;
}

uint64_t FactPicker::rand() {
    // splitmix64
    uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

Comparison FactPicker::next(double p, double secondsPerDeal) {
    struct Candidate {
        Family family;
        int item;
        double weight;
    };
    if (!(p > 0)) p = 1e-300;
    const double odds = 1.0 / p;
    const double L = std::log10(odds);
    const double wait = secondsPerDeal / p;
    const std::vector<Fact>& fs = facts();
    std::vector<Candidate> cands;

    // Facts with about the same odds (within a factor of 2).
    int below = -1, above = -1;  // the nearest facts on each side, for brackets
    for (int i = 0; i < static_cast<int>(fs.size()); ++i) {
        const double d = std::log10(fs[static_cast<size_t>(i)].odds) - L;
        if (std::fabs(d) <= 0.3) cands.push_back({kSame, i, isCat(fs[static_cast<size_t>(i)]) ? 2.0 : 4.0});
        if (d < -0.3) below = i;
        if (d > 0.3 && above < 0) above = i;
    }
    // Brackets read best with two different kinds of fact: step past cat
    // facts to a nearby other one (within a factor of 30) when there is one.
    auto preferOther = [&](int i, int step) {
        for (int j = i; j >= 0 && j < static_cast<int>(fs.size()); j += step) {
            if (std::fabs(std::log10(fs[static_cast<size_t>(j)].odds) - L) > std::fabs(std::log10(fs[static_cast<size_t>(i)].odds) - L) + 1.5) break;
            if (!isCat(fs[static_cast<size_t>(j)])) return j;
        }
        return i;
    };
    if (below >= 0 && above >= 0) {
        below = preferOther(below, -1);
        above = preferOther(above, +1);
        cands.push_back({kBracket, below, 2});
        if (below > 0) cands.push_back({kBracket, preferOther(below - 1, -1), 1});
    }
    // N times in a row.
    // Only when the whole number of repeats lands within about a factor of 3
    // of the real odds: 2.5 perfect bridge deals can't be rounded to 3.
    for (int i = 0; i < static_cast<int>(std::size(kRepeats)); ++i) {
        const double step = std::log10(kRepeats[i].odds);
        const double n = L / step;
        if (n >= 2 && n <= 500 && std::fabs(std::round(n) - n) * step <= 0.5) cands.push_back({kRow, i, 1.5});
    }
    // A perfect shuffle of a smaller deck.
    if (odds >= 6) {
        const int n = deckSizeForOdds(odds);
        if (n < 52 && std::fabs(logFactorial(n) - L) < 0.6) cands.push_back({kDeck, n, 1.5});
    }
    // How long the wait is, measured in other things.
    // Spans the wait is 1.5 to 2,000 times as long as; past them all, the
    // longest few ("2.1 sexdecillion times the age of the universe").
    const int spans = static_cast<int>(std::size(kSpans));
    bool anySpan = false;
    for (int i = 0; i < spans; ++i) {
        const double ratio = wait / kSpans[i].seconds;
        if (ratio >= 1.5 && ratio < 2000) {
            cands.push_back({kWait, i, 2});
            anySpan = true;
        }
    }
    if (!anySpan && wait >= 2000 * kSpans[spans - 1].seconds)
        for (int i = spans - 4; i < spans; ++i) cands.push_back({kWait, i, 1});
    if (wait / kPeople >= 60) cands.push_back({kEveryone, 0, 1});
    if (p >= 1e-4) cands.push_back({kHalf, 0, 2});

    // Leave out what was shown recently, unless that leaves nothing.
    auto key = [](const Candidate& c) { return (static_cast<uint64_t>(c.family) << 32) | static_cast<uint32_t>(c.item); };
    std::vector<Candidate> fresh;
    for (const Candidate& c : cands)
        if (std::find(recent_.begin(), recent_.end(), key(c)) == recent_.end()) fresh.push_back(c);
    if (fresh.empty() && !cands.empty()) {
        // Everything here was shown lately: start over, but not with the
        // line just shown (unless it is the only one).
        const uint64_t last = recent_.empty() ? ~uint64_t{0} : recent_.back();
        recent_.clear();
        for (const Candidate& c : cands)
            if (key(c) != last) fresh.push_back(c);
        if (fresh.empty()) fresh = cands;
    }
    if (fresh.empty()) return {"Every order of 52 cards is exactly as likely as every other.", -1};

    double total = 0;
    for (const Candidate& c : fresh) total += c.weight;
    double r = unit() * total;
    Candidate pick = fresh.back();
    for (const Candidate& c : fresh) {
        r -= c.weight;
        if (r < 0) {
            pick = c;
            break;
        }
    }
    recent_.push_back(key(pick));
    while (recent_.size() > 16) recent_.pop_front();

    int v = static_cast<int>(rand() % 4);  // which wording
    if (key(pick) == lastKey_ && v == lastWording_) v = (v + 1) % 4;  // the only candidate: say it differently
    lastKey_ = key(pick);
    lastWording_ = v;
    Comparison out;
    switch (pick.family) {
    case kSame: {
        const Fact& f = fs[static_cast<size_t>(pick.item)];
        out.factId = pick.item;
        const bool close = std::fabs(std::log10(f.odds) - L) < 0.1;
        const std::string as = close ? "Same odds as " : "About as likely as ";
        switch (v) {
        case 0: out.text = as + f.text + "."; break;
        case 1: out.text = "Your next deal is " + std::string(close ? "as likely as " : "about as likely as ") + f.text + "."; break;
        case 2: out.text = capitalized(f.text) + "? " + (close ? "Same odds as your next deal." : "About the same odds."); break;
        default: out.text = "Perfect deck, or " + f.text + "? " + (close ? "Same odds." : "Roughly the same odds."); break;
        }
        break;
    }
    case kBracket: {
        const Fact& easy = fs[static_cast<size_t>(pick.item)];
        const Fact& hard = fs[static_cast<size_t>(above)];
        out.factId = (v % 2) ? above : pick.item;
        if (v % 2) out.text = "Rarer than " + easy.text + ", but likelier than " + hard.text + ".";
        else out.text = "Harder than " + easy.text + ". Easier than " + hard.text + ".";
        break;
    }
    case kRow: {
        const Repeat& rp = kRepeats[pick.item];
        const double n = L / std::log10(rp.odds);
        const std::string count = timesInARow(n);
        const std::string act = rp.yearly       ? std::string(rp.phrase) + " every year for " + count + " years"
                                : count == "2" ? std::string(rp.phrase) + " twice in a row"
                                               : std::string(rp.phrase) + " " + count + " times in a row";
        switch (v) {
        case 0: out.text = "Like " + act + "."; break;
        case 1: out.text = "About as likely as " + act + "."; break;
        case 2: out.text = "Picture " + act + ". Same odds, roughly."; break;
        default: out.text = "Your next deal: like " + act + "."; break;
        }
        break;
    }
    case kDeck: {
        const std::string n = std::to_string(pick.item);
        if (v % 2) out.text = "Same as a fair shuffle putting a " + n + "-card deck in perfect order.";
        else out.text = "About as likely as shuffling a " + n + "-card deck into new-deck order by luck.";
        break;
    }
    case kWait: {
        const Span& s = kSpans[pick.item];
        const double ratio = wait / s.seconds;
        const std::string n = roughNumber(ratio);
        if (s.many) {
            const std::string amount = ratio < 1.5 ? std::string(s.one) : n + " " + s.many;
            switch (v) {
            case 0: out.text = "At this pace, a perfect deck is about " + amount + " away."; break;
            case 1: out.text = "That's about " + amount + " of waiting."; break;
            case 2: out.text = "Time enough for about " + amount + "."; break;
            default: out.text = "Put the kettle on: that's about " + amount + "."; break;
            }
        } else {
            const std::string amount = n + " times " + s.one;
            if (v % 2) out.text = "The expected wait is about " + amount + ".";
            else out.text = "At this pace you'd wait about " + amount + ".";
        }
        break;
    }
    case kEveryone:
        out.text = "Even if everyone on Earth dealt too, you'd wait about " + waitWords(wait / kPeople) + ".";
        break;
    case kHalf: {
        const double n = std::ceil(std::log(0.5) / std::log1p(-std::min(p, 0.999999)));
        out.text = v % 2 ? "Half the time, a perfect deck turns up within " + roughNumber(n) + " deals."
                         : "Toss-up: it's 50/50 to land within the next " + roughNumber(n) + " deals.";
        break;
    }
    default: break;
    }
    return out;
}

} // namespace fc
