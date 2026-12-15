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

} // namespace fc
