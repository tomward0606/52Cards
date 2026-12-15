// Balance simulator for 52 Cards.
//
// Plays the game with the real rules, deal timings and prices, using a
// simple player model, and reports how long each stage takes. Use it to see
// the effect of a balance change before playing it:
//
//   52cards_sim                       summary over 24 runs
//   52cards_sim --timeline            minute-by-minute log of one run
//   52cards_sim --strategy cheapest   a player who always buys the cheapest thing
//   52cards_sim --set suitCostGrowth=1.4 --set exactPoints=12
//   52cards_sim --stickers glass:3,magnet:40,rainbow:0   a sticker build from the
//                                     first deal (names as in test scripts)
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../src/core/format.hpp"
#include "../src/core/rules.hpp"
#include "../src/core/stickers.hpp"

using namespace fc;

namespace {

struct Options {
    int runs = 24;
    double maxHours = 10;
    bool cheapest = false;
    bool timeline = false;
    bool table = false;
    uint64_t seed = 1;
    std::vector<PlacedSticker> stickers;  // on the row from the start
};

int stickerByName(const std::string& n) {
    for (int t = 0; t < kStickerCount; ++t) {
        std::string key;
        for (const char* c = stickerName(t); *c; ++c) {
            if (*c == ' ') key += '-';
            else if (*c != '\'') key += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        }
        if (key == n) return t;
    }
    return -1;
}

bool parseStickers(const std::string& list, std::vector<PlacedSticker>& out) {
    size_t start = 0;
    while (start < list.size()) {
        size_t end = list.find(',', start);
        if (end == std::string::npos) end = list.size();
        const std::string item = list.substr(start, end - start);
        const size_t colon = item.find(':');
        PlacedSticker p;
        p.type = stickerByName(item.substr(0, colon));
        p.slot = colon == std::string::npos ? 0 : std::atoi(item.c_str() + colon + 1);
        if (p.type < 0 || p.slot < 0 || p.slot >= kCards) return false;
        out.push_back(p);
        start = end + 1;
    }
    return true;
}

struct Milestones {
    double autoDeal = -1, firstSuit = -1, perfect = -1;
    double oddsAt[6] = {-1, -1, -1, -1, -1, -1};  // P crosses 1e-40, 1e-20, 1e-10, 1e-5, 1e-3, 1e-2
    double longestWait = 0;   // longest stretch without a purchase (after the first 2 minutes)
    int purchases = 0;
    int64_t deals = 0;
    Levels finalLevels{};
    double waitEarly = 0, waitMid = 0, waitLate = 0;  // mean time between purchases per phase
};

// Mean gap between purchases in the first quarter, middle half and last
// quarter of a run.
void phaseWaits(const std::vector<double>& buys, double end, Milestones& m) {
    double sum[3] = {0, 0, 0};
    int n[3] = {0, 0, 0};
    for (size_t i = 1; i < buys.size(); ++i) {
        const double f = buys[i] / end;
        const int k = f < 0.25 ? 0 : (f < 0.75 ? 1 : 2);
        sum[k] += buys[i] - buys[i - 1];
        ++n[k];
    }
    m.waitEarly = n[0] ? sum[0] / n[0] : 0;
    m.waitMid = n[1] ? sum[1] / n[1] : 0;
    m.waitLate = n[2] ? sum[2] / n[2] : 0;
}
const double kOddsMarks[6] = {1e-40, 1e-20, 1e-10, 1e-5, 1e-3, 1e-2};

// Seconds from one deal starting to the next: a person needs a moment to
// click again; auto-deal waits its own short pause.
double cycleSeconds(const GameState& s, const Levels& lv) {
    const DealTiming t = dealTiming(lv[kSpeed]);
    return t.dealSeconds() + (lv[kAuto] > 0 ? t.autoPause * stickerPauseFactor(s) : 0.9);
}
double cycleSeconds(const Levels& lv) { return cycleSeconds(GameState{}, lv); }

// Points per deal with these levels and the state's stickers.
double meanPoints(const GameState& s, const Levels& lv, uint64_t seed, int deals) {
    Rng rng(seed);
    const DealOdds odds = dealOdds(s, lv);
    GameState at = s;
    at.lv = lv;
    const ScoreContext ctx = scoreContext(at);
    double sum = 0;
    for (int i = 0; i < deals; ++i) sum += scoreDeal(generateDeal(odds, rng), ctx).total;
    return sum / deals;
}

double income(const GameState& s, const Levels& lv, uint64_t seed) {
    return meanPoints(s, lv, seed, 200) / cycleSeconds(s, lv);
}

// Picks the next upgrade to save for: best gain in points per second per
// point spent ("value"), or simply the cheapest one ("cheapest"). Court and
// suit upgrades also count their effect on the odds, since that is the goal.
int chooseTarget(const GameState& s, bool cheapest, uint64_t seed) {
    int best = -1;
    double bestScore = -1;
    const double base = income(s, s.lv, seed);
    const double baseLogP = std::log10(perfectProbability(dealOdds(s)));
    for (int u = 0; u < kUpgradeCount; ++u) {
        if (isMaxed(s, u)) continue;
        const double cost = upgradeCost(u, s.lv[u]);
        double score;
        if (cheapest) {
            score = 1.0 / cost;
        } else {
            Levels next = s.lv;
            ++next[u];
            const double gain = std::max(0.0, income(s, next, seed) - base);
            const double oddsGain = std::max(0.0, std::log10(perfectProbability(dealOdds(s, next))) - baseLogP);
            // Value one order of magnitude of odds like 1.5% more income.
            score = (gain + oddsGain * 0.015 * base) / cost;
        }
        if (score > bestScore) {
            bestScore = score;
            best = u;
        }
    }
    return best;
}

Milestones play(const Options& opt, uint64_t seed, bool log) {
    GameState s;
    s.stickers = opt.stickers;
    s.meta.talents[kStickyFingers] = 3;  // room for the whole build
    s.packsOpened = 10;
    Rng rng(seed);
    Milestones m;
    double t = 0, lastBuy = 0;
    double nextLog = 0;
    std::vector<int> recent;
    std::vector<double> buys;
    int target = chooseTarget(s, opt.cheapest, seed * 7919 + 1);
    while (t < opt.maxHours * 3600) {
        // Spend.
        while (target >= 0 && canAfford(s, target)) {
            const double cost = upgradeCost(target, s.lv[target]);
            purchase(s, target);
            ++m.purchases;
            if (t > 120) m.longestWait = std::max(m.longestWait, t - lastBuy);
            lastBuy = t;
            buys.push_back(t);
            if (target == kAuto) m.autoDeal = t;
            if (log)
                std::printf("  %8s  buy %-11s -> %2d  for %s\n", durationText(t).c_str(), upgradeName(target),
                            s.lv[target], shortNumber(cost).c_str());
            const double p = perfectProbability(dealOdds(s));
            for (int i = 0; i < 6; ++i)
                if (m.oddsAt[i] < 0 && p >= kOddsMarks[i]) m.oddsAt[i] = t;
            target = chooseTarget(s, opt.cheapest, seed * 7919 + m.purchases);
        }
        // Deal.
        const DealResult r = scoreDeal(generateDeal(dealOdds(s), rng), scoreContext(s));
        applyDeal(s, r);
        afterDeal(s, rng);
        t += cycleSeconds(s, s.lv);
        ++m.deals;
        recent.push_back(r.exact);
        if (recent.size() > 30) recent.erase(recent.begin());
        if (r.suitsCompleted > 0 && m.firstSuit < 0) m.firstSuit = t;
        if (r.perfect) {
            m.perfect = t;
            break;
        }
        if (log && t >= nextLog) {
            double avg = 0;
            for (int e : recent) avg += e;
            avg /= recent.size();
            std::printf("%8s  pts %-9s exact %4.1f  income %8s/s  odds %-14s deal %s\n", durationText(t).c_str(),
                        shortNumber(s.points).c_str(), avg, shortNumber(income(s, s.lv, 5)).c_str(),
                        oddsPlain(perfectProbability(dealOdds(s))).c_str(), secondsText(cycleSeconds(s, s.lv)).c_str());
            nextLog += 300;
        }
    }
    m.finalLevels = s.lv;
    phaseWaits(buys, t, m);
    return m;
}

double median(std::vector<double> v) {
    v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return x < 0; }), v.end());
    if (v.empty()) return -1;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

double quantile(std::vector<double> v, double q) {
    v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return x < 0; }), v.end());
    if (v.empty()) return -1;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, static_cast<size_t>(q * v.size()))];
}

std::string when(double t) { return t < 0 ? "never" : durationText(t); }

bool setBalance(const std::string& kv) {
    const size_t eq = kv.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = kv.substr(0, eq);
    const double v = std::atof(kv.c_str() + eq + 1);
    Balance& b = balance();
    struct Field { const char* name; double* d; int* i; };
    const Field fields[] = {
        {"suitPoints", &b.suitPoints, nullptr},       {"rankPoints", &b.rankPoints, nullptr},
        {"exactPoints", &b.exactPoints, nullptr},     {"suitBonus", &b.suitBonus, nullptr},
        {"suitMax", nullptr, &b.suitMax},             {"suitLockTop", &b.suitLockTop, nullptr},
        {"suitLockShape", &b.suitLockShape, nullptr}, {"sortTop", &b.sortTop, nullptr},
        {"sortMax", nullptr, &b.sortMax},             {"sortCostBase", &b.sortCostBase, nullptr},
        {"sortCostGrowth", &b.sortCostGrowth, nullptr},
        {"suitCostBase", &b.suitCostBase, nullptr},   {"suitCostGrowth", &b.suitCostGrowth, nullptr},
        {"rankMax", nullptr, &b.rankMax},             {"rankLockTop", &b.rankLockTop, nullptr},
        {"rankLockShape", &b.rankLockShape, nullptr}, {"rankCostBase", &b.rankCostBase, nullptr},
        {"rankCostGrowth", &b.rankCostGrowth, nullptr}, {"speedMax", nullptr, &b.speedMax},
        {"intervalStart", &b.intervalStart, nullptr}, {"intervalEnd", &b.intervalEnd, nullptr},
        {"speedCostBase", &b.speedCostBase, nullptr}, {"speedCostGrowth", &b.speedCostGrowth, nullptr},
        {"autoCost", &b.autoCost, nullptr},
    };
    for (const Field& f : fields) {
        if (key != f.name) continue;
        if (f.d) *f.d = v;
        else *f.i = static_cast<int>(v);
        return true;
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--runs" && i + 1 < argc) opt.runs = std::atoi(argv[++i]);
        else if (a == "--hours" && i + 1 < argc) opt.maxHours = std::atof(argv[++i]);
        else if (a == "--seed" && i + 1 < argc) opt.seed = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--strategy" && i + 1 < argc) opt.cheapest = std::strcmp(argv[++i], "cheapest") == 0;
        else if (a == "--timeline") opt.timeline = true;
        else if (a == "--table") opt.table = true;
        else if (a == "--stickers" && i + 1 < argc) {
            if (!parseStickers(argv[++i], opt.stickers)) {
                std::fprintf(stderr, "bad sticker list: %s\n", argv[i]);
                return 1;
            }
        } else if (a == "--set" && i + 1 < argc) {
            if (!setBalance(argv[++i])) {
                std::fprintf(stderr, "unknown balance setting: %s\n", argv[i]);
                return 2;
            }
        } else {
            std::fprintf(stderr, "usage: 52cards_sim [--runs N] [--hours H] [--seed S] [--strategy value|cheapest]"
                                 " [--timeline] [--table] [--set name=value]... [--stickers name:slot,...]\n");
            return 2;
        }
    }

    std::printf("Deal length: level 0 %s, max %s.  Starting odds %s.\n", secondsText(cycleSeconds(Levels{})).c_str(),
                secondsText(dealTiming(balance().speedMax).dealSeconds()).c_str(),
                oddsPlain(perfectProbability(Levels{})).c_str());

    if (opt.table) {
        // Odds and rewards when every suit is at level L and the court ranks
        // are at the same fraction of their maximum.
        std::printf("  L  lock   sort   court  odds            exact  points/deal\n");
        for (int L = 0; L <= balance().suitMax; ++L) {
            Levels lv{};
            for (int u = kHearts; u <= kSpades; ++u) lv[u] = L;
            lv[kSort] = L * balance().sortMax / balance().suitMax;
            for (int u = kJacks; u <= kAces; ++u) lv[u] = L * balance().rankMax / balance().suitMax;
            Rng rng(9);
            const DealOdds odds = dealOdds(lv);
            double exact = 0, pts = 0;
            for (int i = 0; i < 2000; ++i) {
                const DealResult r = scoreDeal(generateDeal(odds, rng));
                exact += r.exact;
                pts += r.total;
            }
            std::printf("%3d  %-5s  %-5s  %-5s  %-14s  %5.1f  %s\n", L, percentText(suitLock(L)).c_str(),
                        percentText(suitSort(lv[kSort])).c_str(), percentText(rankLock(lv[kJacks])).c_str(),
                        oddsPlain(perfectProbability(lv)).c_str(), exact / 2000, shortNumber(pts / 2000).c_str());
        }
        return 0;
    }

    if (opt.timeline) {
        const Milestones m = play(opt, opt.seed, true);
        std::printf("\nPerfect deck at %s after %lld deals, %d purchases. Longest wait between purchases %s.\n",
                    when(m.perfect).c_str(), static_cast<long long>(m.deals), m.purchases,
                    durationText(m.longestWait).c_str());
        return 0;
    }

    std::vector<double> perfect, autoDeal, firstSuit, waits;
    std::vector<double> odds[6];
    std::vector<double> purchases, deals, wEarly, wMid, wLate;
    Levels levelsSum{};
    for (int r = 0; r < opt.runs; ++r) {
        const Milestones m = play(opt, opt.seed + r, false);
        perfect.push_back(m.perfect);
        autoDeal.push_back(m.autoDeal);
        firstSuit.push_back(m.firstSuit);
        waits.push_back(m.longestWait);
        purchases.push_back(m.purchases);
        deals.push_back(static_cast<double>(m.deals));
        wEarly.push_back(m.waitEarly);
        wMid.push_back(m.waitMid);
        wLate.push_back(m.waitLate);
        for (int i = 0; i < 6; ++i) odds[i].push_back(m.oddsAt[i]);
        for (int u = 0; u < kUpgradeCount; ++u) levelsSum[u] += m.finalLevels[u];
    }
    int unfinished = 0;
    for (double p : perfect) unfinished += p < 0;
    std::printf("%d runs, %s player\n", opt.runs, opt.cheapest ? "cheapest-first" : "value-seeking");
    std::printf("  auto-deal bought      %s\n", when(median(autoDeal)).c_str());
    std::printf("  first full suit       %s\n", when(median(firstSuit)).c_str());
    const char* marks[6] = {"1e-40", "1e-20", "1e-10", "1e-5", "1e-3", "1e-2"};
    for (int i = 0; i < 6; ++i) std::printf("  odds reach %-6s     %s\n", marks[i], when(median(odds[i])).c_str());
    std::printf("  PERFECT DECK          median %s   (10%% %s, 90%% %s)%s\n", when(median(perfect)).c_str(),
                when(quantile(perfect, 0.1)).c_str(), when(quantile(perfect, 0.9)).c_str(),
                unfinished ? "  some runs never finished" : "");
    std::printf("  purchases %.0f, deals %.0f, longest wait %s (worst run %s)\n", median(purchases), median(deals),
                durationText(median(waits)).c_str(), durationText(quantile(waits, 0.99)).c_str());
    std::printf("  mean wait between purchases: early %s, middle %s, late %s\n", durationText(median(wEarly)).c_str(),
                durationText(median(wMid)).c_str(), durationText(median(wLate)).c_str());
    std::printf("  levels at the end:");
    for (int u = 0; u < kUpgradeCount; ++u)
        std::printf(" %s %.1f/%d%s", upgradeName(u), static_cast<double>(levelsSum[u]) / opt.runs, maxLevel(u),
                    u + 1 < kUpgradeCount ? "," : "\n");
    return unfinished ? 1 : 0;
}
