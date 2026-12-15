#include "format.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fc {

namespace {

// "1.23e45": for numbers too big to write out.
std::string scientific(double v) {
    int e = static_cast<int>(std::floor(std::log10(v)));
    double m = std::floor(v / std::pow(10.0, e) * 100) / 100;
    if (m >= 10) {  // log10 rounding at an exact power of ten
        m /= 10;
        ++e;
    }
    if (m < 1) {
        m *= 10;
        --e;
    }
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2fe%d", m, e);
    return buf;
}

// Short-scale names: index i is 10^(3i + 3).
const char* const kScales[] = {
    "thousand",         "million",          "billion",         "trillion",           "quadrillion",
    "quintillion",      "sextillion",       "septillion",      "octillion",          "nonillion",
    "decillion",        "undecillion",      "duodecillion",    "tredecillion",       "quattuordecillion",
    "quindecillion",    "sexdecillion",     "septendecillion", "octodecillion",      "novemdecillion",
    "vigintillion",     "unvigintillion",   "duovigintillion", "trevigintillion",    "quattuorvigintillion",
    "quinvigintillion", "sexvigintillion",  "septenvigintillion", "octovigintillion", "novemvigintillion",
    "trigintillion",    "untrigintillion",  "duotrigintillion",
};
constexpr int kScaleCount = static_cast<int>(sizeof kScales / sizeof kScales[0]);
constexpr double kNamedFrom = 1e15;  // below this every digit is written out

// For v >= kNamedFrom: the scale index and the value in that scale, rounded
// to 3 significant figures ("80.7"). Returns -1 past the last scale.
int scaleOf(double v, double& inScale) {
    int e = static_cast<int>(std::floor(std::log10(v)));
    double m = v / std::pow(10.0, e);
    // Round to 3 significant figures first: 999.6 trillion becomes 1.00 quadrillion.
    m = std::round(m * 100) / 100;
    if (m >= 10) {
        m /= 10;
        ++e;
    }
    const int idx = e / 3 - 1;
    if (idx < 0 || idx >= kScaleCount) return -1;
    inScale = m * std::pow(10.0, e % 3);
    return idx;
}

std::string threeFigures(double x) {
    char buf[32];
    if (x >= 100) std::snprintf(buf, sizeof buf, "%.0f", x);
    else if (x >= 10) std::snprintf(buf, sizeof buf, "%.1f", x);
    else std::snprintf(buf, sizeof buf, "%.2f", x);
    return buf;
}

} // namespace

std::string withCommas(int64_t n) {
    const bool neg = n < 0;
    // Negate in unsigned arithmetic so INT64_MIN works too.
    const uint64_t mag = neg ? 0 - static_cast<uint64_t>(n) : static_cast<uint64_t>(n);
    std::string digits = std::to_string(mag);
    std::string out;
    const int len = static_cast<int>(digits.size());
    for (int i = 0; i < len; ++i) {
        out += digits[i];
        const int left = len - 1 - i;
        if (left > 0 && left % 3 == 0) out += ',';
    }
    return neg ? "-" + out : out;
}

std::string wholeNumber(double v) {
    if (!std::isfinite(v)) return "?";
    if (std::fabs(v) >= 1e18) return v < 0 ? "-" + scientific(-v) : scientific(v);
    return withCommas(static_cast<int64_t>(v));
}

std::string shortNumber(double v) {
    if (!std::isfinite(v)) return "?";
    if (v < 0) return "-" + shortNumber(-v);
    if (v < 1e6) return withCommas(static_cast<int64_t>(std::floor(v)));
    static const char* const units[] = {"M", "B", "T", "Qa", "Qi", "Sx", "Sp", "Oc", "No", "Dc"};
    int idx = 0;
    double x = v / 1e6;
    while (x >= 1000 && idx < 9) {
        x /= 1000;
        ++idx;
    }
    if (x >= 1000) return scientific(v);  // past "Dc" (10^33)
    // Truncate rather than round so a price never shows as affordable early.
    char buf[32];
    if (x < 10) std::snprintf(buf, sizeof buf, "%.2f%s", std::floor(x * 100) / 100, units[idx]);
    else if (x < 100) std::snprintf(buf, sizeof buf, "%.1f%s", std::floor(x * 10) / 10, units[idx]);
    else std::snprintf(buf, sizeof buf, "%.0f%s", std::floor(x), units[idx]);
    return buf;
}

std::string percentText(double p) {
    char buf[32];
    const double v = p * 100;
    if (v <= 0) return "0%";
    if (v >= 100) return "100%";
    if (v < 0.1) return "<0.1%";
    if (v < 10) std::snprintf(buf, sizeof buf, "%.1f%%", std::floor(v * 10) / 10);
    else if (v < 99) std::snprintf(buf, sizeof buf, "%.0f%%", std::floor(v));
    else std::snprintf(buf, sizeof buf, "%.1f%%", std::floor(v * 10) / 10);
    return buf;
}

std::string durationText(double seconds) {
    if (!(seconds >= 0)) seconds = 0;   // also catches NaN
    seconds = std::min(seconds, 3.6e15);  // keep the hours in int64 range
    const int64_t t = static_cast<int64_t>(seconds);
    const int64_t h = t / 3600, m = (t / 60) % 60, s = t % 60;
    char buf[48];
    if (h > 0) std::snprintf(buf, sizeof buf, "%lld:%02lld:%02lld", static_cast<long long>(h), static_cast<long long>(m), static_cast<long long>(s));
    else std::snprintf(buf, sizeof buf, "%lld:%02lld", static_cast<long long>(m), static_cast<long long>(s));
    return buf;
}

std::string millisText(double seconds) {
    char buf[32];
    const double ms = seconds * 1000;
    if (ms < 10) std::snprintf(buf, sizeof buf, "%.1f ms", ms);
    else std::snprintf(buf, sizeof buf, "%.0f ms", ms);
    return buf;
}

std::string secondsText(double seconds) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f s", seconds);
    return buf;
}

OddsText oddsText(double p) {
    OddsText o;
    if (p >= 0.01) {
        o.isPercent = true;
        o.lead = percentText(p);
        return o;
    }
    if (p <= 0) {
        o.lead = "never";
        return o;
    }
    const double x = 1.0 / p;
    if (x < 1e6) {
        o.lead = "1 in " + withCommas(static_cast<int64_t>(std::llround(x)));
        return o;
    }
    int e = static_cast<int>(std::floor(std::log10(x)));
    double m = x / std::pow(10.0, e);
    if (m >= 9.995) {  // 9.997 would print as 10.00
        m /= 10;
        ++e;
    }
    char buf[32];
    std::snprintf(buf, sizeof buf, "1 in %.2f", m);
    o.lead = buf;
    o.exponent = e;
    return o;
}

std::string oddsPlain(double p) {
    const OddsText o = oddsText(p);
    if (o.isPercent || o.exponent == 0) return o.lead;
    return o.lead + "e" + std::to_string(o.exponent);
}

std::string namedNumber(double v) {
    if (!(v == v)) return "?";
    if (v < 0) return "-" + namedNumber(-v);
    if (v < kNamedFrom) return withCommas(static_cast<int64_t>(std::llround(v)));
    double x = 0;
    const int idx = scaleOf(v, x);
    if (idx < 0) return std::isfinite(v) ? scientific(v) : "infinity";
    return threeFigures(x) + " " + kScales[idx];
}

std::string roughNumber(double v) {
    if (!(v == v)) return "?";
    if (v < 0) return "-" + roughNumber(-v);
    if (v < 10000) return withCommas(static_cast<int64_t>(std::llround(std::max(v, 1.0))));
    if (v < 1e6) {
        const double step = std::pow(10.0, std::floor(std::log10(v)) - 2);
        return withCommas(static_cast<int64_t>(std::llround(std::round(v / step) * step)));
    }
    double x = 0;
    const int idx = scaleOf(v, x);
    if (idx < 0) return std::isfinite(v) ? scientific(v) : "infinity";
    return threeFigures(x) + " " + kScales[idx];
}

std::string scaleName(double v) {
    if (!(v >= kNamedFrom)) return "";
    double x = 0;
    const int idx = scaleOf(v, x);
    return idx < 0 ? "" : kScales[idx];
}

std::string fullDigits(double v) {
    if (!(v >= 0) || !std::isfinite(v)) return "?";
    if (v < kNamedFrom) return withCommas(static_cast<int64_t>(std::llround(v)));
    const int e = static_cast<int>(std::floor(std::log10(v)));
    int64_t lead = std::llround(v / std::pow(10.0, e - 5));  // six significant digits
    int zeros = e - 5;
    if (lead >= 1000000) {  // rounding carried into a seventh digit
        lead /= 10;
        ++zeros;
    }
    std::string digits = std::to_string(lead) + std::string(static_cast<size_t>(zeros), '0');
    std::string out;
    const int n = static_cast<int>(digits.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out += ',';
        out += digits[static_cast<size_t>(i)];
    }
    return out;
}

const char* factorial52Digits() {
    return "80,658,175,170,943,878,571,660,636,856,403,766,975,289,505,440,883,277,824,000,000,000,000";
}

OddsWords oddsWords(double p) {
    OddsWords o;
    if (p >= 0.01) {
        o.number = percentText(p);
        return o;
    }
    if (!(p > 0)) {
        o.number = "never";
        return o;
    }
    const double x = 1.0 / p;
    if (x < kNamedFrom) {
        o.number = "1 in " + withCommas(static_cast<int64_t>(std::llround(x)));
        return o;
    }
    double inScale = 0;
    const int idx = scaleOf(x, inScale);
    if (idx < 0) {
        o.number = "1 in " + scientific(x);
        return o;
    }
    o.number = "1 in " + threeFigures(inScale);
    o.scale = kScales[idx];
    return o;
}

std::string waitWords(double s) {
    char buf[64];
    if (!(s < 1e300)) return "forever";
    if (s < 90) {
        const int n = static_cast<int>(std::lround(std::max(1.0, s)));
        return std::to_string(n) + (n == 1 ? " second" : " seconds");
    }
    if (s < 90 * 60) return std::to_string(std::lround(s / 60)) + " minutes";
    const double hours = s / 3600;
    if (hours < 48) {
        std::snprintf(buf, sizeof buf, "%.1f hours", hours);
        return buf;
    }
    const double days = hours / 24;
    if (days < 730) return std::to_string(std::lround(days)) + " days";
    const double years = days / 365.25;
    if (years < 1e6) return withCommas(std::llround(years)) + " years";
    // Millions and billions of years read better as words.
    double inScale = 0;
    const int idx = scaleOf(years, inScale);
    if (idx < 0) return scientific(years) + " years";
    return threeFigures(inScale) + " " + kScales[idx] + " years";
}

} // namespace fc
