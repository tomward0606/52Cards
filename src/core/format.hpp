// Number and text formatting shared by the game, tests and tools.
#pragma once
#include <cstdint>
#include <string>

namespace fc {

std::string withCommas(int64_t n);       // 1234567 -> "1,234,567"
std::string wholeNumber(double v);       // withCommas for doubles, cut toward zero; safe
                                         // for any value ("1.00e21" past int64 range)
std::string shortNumber(double v);       // "999,999", "1.23M", "45.6B", ... "1.00e36"
std::string percentText(double p);       // 0.042 -> "4.2%", 0.42 -> "42%", 0.995 -> "99.5%"
std::string durationText(double seconds);// "0:42", "12:05", "1:02:03"
std::string millisText(double seconds);  // 0.18 -> "180 ms", 0.008 -> "8 ms"
std::string secondsText(double seconds); // 10.46 -> "10.5 s", 0.8 -> "0.8 s"

// "1 in 8.07 x 10^67" is returned as {false, "1 in 8.07", 67}.
// Odds of 1% or better come back as {true, "12%", 0}.
struct OddsText {
    bool isPercent = false;
    std::string lead;
    int exponent = 0;  // 0 = no "x 10^n" part
};
OddsText oddsText(double probability);
std::string oddsPlain(double probability);  // single-line ASCII form, for logs

// Numbers for people, not scientists (short scale: a billion is 10^9).
//   namedNumber(771142.4)  -> "771,142"           (every digit, below 10^15)
//   namedNumber(8.0658e67) -> "80.7 unvigintillion"
// Past the named scales (10^99) it falls back to "1.23e120".
std::string namedNumber(double v);
// For counts that are only roughly known ("about 481 fortnights"): whole
// numbers below 10,000, three significant figures above ("72,700"), and
// names from a million up ("1.35 billion").
std::string roughNumber(double v);
// The name of the scale namedNumber would use ("unvigintillion"), or "".
std::string scaleName(double v);
// Every digit, with commas. Below 10^15 the digits are exact; above, the
// first six are real and the rest are written as zeros (a double holds no
// more), so 8.0658e67 -> "80,658,200,000,...".
std::string fullDigits(double v);
// 52! written out in full: the starting odds, exactly.
const char* factorial52Digits();

// "1 in 771,142" / "1 in 80.7 unvigintillion" / "15%", split so a big
// number and a small scale word can be drawn in two sizes.
struct OddsWords {
    std::string number;  // "1 in 80.7", "1 in 771,142", "15%"
    std::string scale;   // "unvigintillion", or "" when there is none
    std::string joined() const { return scale.empty() ? number : number + " " + scale; }
};
OddsWords oddsWords(double probability);

// A wait in plain units: "42 seconds", "12 minutes", "3.5 hours", "41 days",
// "1,200 years", "43 million years", "2.6 novemdecillion years".
std::string waitWords(double seconds);

} // namespace fc
