#include "save.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

#include "stickers.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fc {

namespace fs = std::filesystem;

namespace {

const char* const kUpgradeKeys[kUpgradeCount] = {"hearts", "diamonds", "clubs", "spades", "jacks",
                                                 "queens", "kings",  "aces",  "speed",  "sort", "auto"};
const char* const kTalentKeys[kTalentCount] = {"oldHabits", "bigTips", "bulkDiscount", "warmHands", "stickyFingers"};

std::string num(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.17g", v);
    return buf;
}

double toDouble(const std::string& s, double fallback) {
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || !std::isfinite(v)) return fallback;
    return v;
}

int64_t toInt(const std::string& s, int64_t fallback) {
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str()) return fallback;
    return v;
}

fs::path& overrideDir() {
    static fs::path p;
    return p;
}

} // namespace

std::string serializeGame(const GameState& s) {
    std::ostringstream o;
    o << "# 52 Cards save file\n";
    o << "game=52cards\n";
    o << "version=" << kSaveVersion << "\n";
    o << "points=" << num(s.points) << "\n";
    for (int u = 0; u < kUpgradeCount; ++u) o << "level." << kUpgradeKeys[u] << "=" << s.lv[u] << "\n";
    o << "autoDeal=" << (s.autoDeal ? 1 : 0) << "\n";
    o << "stats.deals=" << s.stats.deals << "\n";
    o << "stats.exactCards=" << s.stats.exactCards << "\n";
    o << "stats.bestExact=" << s.stats.bestExact << "\n";
    o << "stats.bestCombo=" << s.stats.bestCombo << "\n";
    o << "stats.suitsCompleted=" << s.stats.suitsCompleted << "\n";
    o << "stats.perfectDecks=" << s.stats.perfectDecks << "\n";
    o << "stats.earned=" << num(s.stats.earned) << "\n";
    o << "stats.playSeconds=" << num(s.stats.playSeconds) << "\n";
    o << "firstPerfectDeal=" << s.firstPerfectDeal << "\n";
    o << "firstPerfectTime=" << num(s.firstPerfectTime) << "\n";
    o << "hints=" << s.hints << "\n";
    o << "history=";
    for (size_t i = 0; i < s.history.size(); ++i) o << (i ? "," : "") << static_cast<int>(s.history[i]);
    o << "\n";
    // Stickers: type:slot:foil:since for each, and the pack waiting for a pick.
    o << "stickers=";
    for (size_t i = 0; i < s.stickers.size(); ++i) {
        const PlacedSticker& p = s.stickers[i];
        o << (i ? "," : "") << p.type << ":" << p.slot << ":" << (p.foil ? 1 : 0) << ":" << p.since;
    }
    o << "\n";
    o << "offer=";
    for (size_t i = 0; i < s.offer.size(); ++i) o << (i ? "," : "") << s.offer[i].type << ":" << (s.offer[i].foil ? 1 : 0);
    o << "\n";
    o << "packs.bought=" << s.packsBought << "\n";
    o << "packs.opened=" << s.packsOpened << "\n";
    o << "packs.waiting=" << s.packsWaiting << "\n";
    o << "packs.found=" << s.packsFound << "\n";

    const Meta& m = s.meta;
    o << "meta.seals=" << m.seals << "\n";
    for (int t = 0; t < kTalentCount; ++t) o << "meta.talent." << kTalentKeys[t] << "=" << m.talents[t] << "\n";
    o << "meta.rule=" << m.rule << "\n";
    o << "meta.rulesDone=" << m.rulesDone << "\n";
    o << "meta.backs=" << m.backs << "\n";
    o << "meta.back=" << m.back << "\n";
    o << "meta.deals=" << m.deals << "\n";
    o << "meta.perfects=" << m.perfects << "\n";
    o << "meta.earned=" << num(m.earned) << "\n";
    o << "meta.playSeconds=" << num(m.playSeconds) << "\n";
    o << "meta.factSeed=" << m.factSeed << "\n";
    o << "meta.factsSeen=" << m.factsSeen[0] << "," << m.factsSeen[1] << "\n";
    o << "meta.album=" << m.album << "\n";
    o << "meta.albumFoil=" << m.albumFoil << "\n";
    o << "meta.decks=" << m.decks.size() << "\n";
    // rule, first perfect (s), sealed at (s), deals, perfect decks, Seals paid
    for (size_t i = 0; i < m.decks.size(); ++i) {
        const DeckRecord& d = m.decks[i];
        o << "meta.deck." << i << "=" << d.rule << "," << num(d.firstPerfectSeconds) << "," << num(d.seconds) << ","
          << d.deals << "," << d.perfects << "," << d.seals << "\n";
    }
    return o.str();
}

std::map<std::string, std::string> parseKeyValues(const std::string& text) {
    std::map<std::string, std::string> kv;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return kv;
}

bool deserializeGame(const std::string& text, GameState& out) {
    const auto kv = parseKeyValues(text);
    const auto game = kv.find("game");
    if (game == kv.end() || game->second != "52cards") return false;

    auto get = [&](const char* key) -> const std::string* {
        const auto it = kv.find(key);
        return it == kv.end() ? nullptr : &it->second;
    };
    auto getD = [&](const char* key, double def) { const auto* v = get(key); return v ? toDouble(*v, def) : def; };
    auto getI = [&](const char* key, int64_t def) { const auto* v = get(key); return v ? toInt(*v, def) : def; };

    GameState s;
    s.points = std::max(0.0, getD("points", 0));
    for (int u = 0; u < kUpgradeCount; ++u) {
        const std::string key = std::string("level.") + kUpgradeKeys[u];
        s.lv[u] = static_cast<int>(std::clamp<int64_t>(getI(key.c_str(), 0), 0, maxLevel(u)));
    }
    if (getI("version", 1) < 3 && !get("level.sort")) {
        // Before version 3 each suit level also sorted strays into its
        // section. Tidy Piles now does that for all suits, so it starts at
        // the lowest suit level: the odds a player had are kept or improved.
        int low = maxLevel(kSort);
        for (int u = kHearts; u <= kSpades; ++u) low = std::min(low, s.lv[u]);
        s.lv[kSort] = low;
    }
    s.autoDeal = getI("autoDeal", 0) != 0 && s.lv[kAuto] > 0;
    s.stats.deals = std::max<int64_t>(0, getI("stats.deals", 0));
    s.stats.exactCards = std::max<int64_t>(0, getI("stats.exactCards", 0));
    s.stats.bestExact = static_cast<int>(std::clamp<int64_t>(getI("stats.bestExact", 0), 0, kCards));
    s.stats.bestCombo = static_cast<int>(std::clamp<int64_t>(getI("stats.bestCombo", 0), 0, kCards));
    s.stats.suitsCompleted = std::max<int64_t>(0, getI("stats.suitsCompleted", 0));
    s.stats.perfectDecks = std::max<int64_t>(0, getI("stats.perfectDecks", 0));
    s.stats.earned = std::max(0.0, getD("stats.earned", 0));
    s.stats.playSeconds = std::max(0.0, getD("stats.playSeconds", 0));
    s.firstPerfectDeal = std::max<int64_t>(0, getI("firstPerfectDeal", 0));
    s.firstPerfectTime = std::max(0.0, getD("firstPerfectTime", 0));
    s.hints = static_cast<uint32_t>(getI("hints", 0));
    if (const auto* h = get("history")) {
        std::istringstream hs(*h);
        std::string item;
        while (std::getline(hs, item, ',')) {
            if (item.empty()) continue;
            s.history.push_back(static_cast<uint8_t>(std::clamp<int64_t>(toInt(item, 0), 0, kCards)));
        }
        if (s.history.size() > static_cast<size_t>(kHistory))
            s.history.erase(s.history.begin(), s.history.end() - kHistory);
    }

    auto fields = [](const std::string& item) {
        std::vector<std::string> f;
        std::istringstream is(item);
        std::string x;
        while (std::getline(is, x, ':')) f.push_back(x);
        return f;
    };
    auto items = [](const std::string& list) {
        std::vector<std::string> out;
        std::istringstream is(list);
        std::string x;
        while (std::getline(is, x, ','))
            if (!x.empty()) out.push_back(x);
        return out;
    };
    if (const auto* v = get("stickers")) {
        std::array<bool, kCards> used{};
        bool held = false;
        for (const std::string& it : items(*v)) {
            const auto f = fields(it);
            if (f.size() < 4) continue;
            PlacedSticker p;
            p.type = static_cast<int>(toInt(f[0], -1));
            p.slot = static_cast<int>(std::clamp<int64_t>(toInt(f[1], -1), -1, kCards - 1));
            p.foil = toInt(f[2], 0) != 0;
            p.since = std::max<int64_t>(0, toInt(f[3], 0));
            if (p.type < 0 || p.type >= kStickerCount) continue;
            // One sticker per slot and one in hand; anything else is dropped.
            if (p.slot >= 0 ? used[static_cast<size_t>(p.slot)] : held) continue;
            if (p.slot >= 0) used[static_cast<size_t>(p.slot)] = true;
            else held = true;
            s.stickers.push_back(p);
        }
    }
    if (const auto* v = get("offer")) {
        for (const std::string& it : items(*v)) {
            const auto f = fields(it);
            if (f.size() < 2) continue;
            const int t = static_cast<int>(toInt(f[0], -1));
            if (t >= 0 && t < kStickerCount && s.offer.size() < 5) s.offer.push_back({t, toInt(f[1], 0) != 0});
        }
    }
    s.packsBought = static_cast<int>(std::clamp<int64_t>(getI("packs.bought", 0), 0, 1000));
    s.packsOpened = static_cast<int>(std::clamp<int64_t>(getI("packs.opened", 0), 0, 100000));
    s.packsWaiting = static_cast<int>(std::clamp<int64_t>(getI("packs.waiting", 0), 0, 1000));
    s.packsFound = static_cast<uint32_t>(getI("packs.found", 0)) & ((1u << kFoundCount) - 1);

    Meta& m = s.meta;
    m.seals = std::max<int64_t>(0, getI("meta.seals", 0));
    for (int t = 0; t < kTalentCount; ++t) {
        const std::string key = std::string("meta.talent.") + kTalentKeys[t];
        m.talents[t] = static_cast<int>(std::clamp<int64_t>(getI(key.c_str(), 0), 0, talentMax(t)));
    }
    m.rule = static_cast<int>(std::clamp<int64_t>(getI("meta.rule", kNoRule), kNoRule, kRuleCount - 1));
    m.rulesDone = static_cast<uint32_t>(getI("meta.rulesDone", 0)) & ((1u << kRuleCount) - 1);
    m.backs = (static_cast<uint32_t>(getI("meta.backs", 1)) & ((1u << kBackCount) - 1)) | 1u;
    m.back = static_cast<int>(std::clamp<int64_t>(getI("meta.back", 0), 0, kBackCount - 1));
    if (!(m.backs >> m.back & 1u)) m.back = kBackClassic;
    m.deals = std::max<int64_t>(0, getI("meta.deals", 0));
    m.perfects = std::max<int64_t>(0, getI("meta.perfects", 0));
    m.earned = std::max(0.0, getD("meta.earned", 0));
    m.playSeconds = std::max(0.0, getD("meta.playSeconds", 0));
    if (const auto* v = get("meta.factSeed")) m.factSeed = std::strtoull(v->c_str(), nullptr, 10);
    if (const auto* v = get("meta.factsSeen")) {
        const size_t comma = v->find(',');
        m.factsSeen[0] = std::strtoull(v->substr(0, comma).c_str(), nullptr, 10);
        if (comma != std::string::npos) m.factsSeen[1] = std::strtoull(v->substr(comma + 1).c_str(), nullptr, 10);
    }
    const uint64_t allStickers = (uint64_t{1} << kStickerCount) - 1;
    if (const auto* v = get("meta.album")) m.album = std::strtoull(v->c_str(), nullptr, 10) & allStickers;
    if (const auto* v = get("meta.albumFoil")) m.albumFoil = std::strtoull(v->c_str(), nullptr, 10) & m.album;
    const int64_t decks = std::clamp<int64_t>(getI("meta.decks", 0), 0, 100000);
    for (int64_t i = 0; i < decks; ++i) {
        const auto* v = get(("meta.deck." + std::to_string(i)).c_str());
        if (!v) continue;
        std::istringstream ds(*v);
        std::string f[6];
        for (auto& x : f) std::getline(ds, x, ',');
        DeckRecord d;
        d.rule = static_cast<int>(std::clamp<int64_t>(toInt(f[0], 0), kNoRule, kRuleCount - 1));
        d.firstPerfectSeconds = std::max(0.0, toDouble(f[1], 0));
        d.seconds = std::max(0.0, toDouble(f[2], 0));
        d.deals = std::max<int64_t>(0, toInt(f[3], 0));
        d.perfects = std::max<int64_t>(0, toInt(f[4], 0));
        d.seals = static_cast<int>(std::clamp<int64_t>(toInt(f[5], 0), 0, 1000));
        m.decks.push_back(d);
    }
    // Levels above what the House Rule allows can only come from an edited save.
    for (int u = 0; u < kUpgradeCount; ++u) s.lv[u] = std::min(s.lv[u], levelCap(s, u));
    if (s.lv[kAuto] == 0) s.autoDeal = false;
    if (heldSticker(s) >= 0) s.offer.clear();  // one thing at a time: the hand first
    // More stickers on the row than spots (an edited save): the extras come off.
    while (stickersPlaced(s) > stickerSpots(s)) {
        for (size_t i = s.stickers.size(); i-- > 0;)
            if (s.stickers[i].slot >= 0) {
                s.stickers.erase(s.stickers.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
    }

    out = s;
    return true;
}

void setDataDir(const fs::path& dir) { overrideDir() = dir; }

fs::path dataDir() {
    fs::path dir = overrideDir();
    if (dir.empty()) {
#if defined(_WIN32)
        // The wide form: user names outside the ANSI code page stay intact.
        if (const wchar_t* appdata = _wgetenv(L"APPDATA"); appdata && *appdata) dir = fs::path(appdata) / L"52 Cards";
#elif defined(__APPLE__)
        if (const char* home = std::getenv("HOME")) dir = fs::path(home) / "Library" / "Application Support" / "52 Cards";
#else
        if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) dir = fs::path(xdg) / "52cards";
        else if (const char* home = std::getenv("HOME")) dir = fs::path(home) / ".local" / "share" / "52cards";
#endif
        if (dir.empty()) dir = fs::path("save");
    }
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

bool readTextFile(const fs::path& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool writeTextFileAtomic(const fs::path& path, const std::string& text) {
    std::error_code ec;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << text;
        out.flush();
        if (!out) return false;
    }
    if (fs::exists(path, ec)) {
        fs::path bak = path;
        bak += ".bak";
        fs::copy_file(path, bak, fs::copy_options::overwrite_existing, ec);
    }
#ifdef _WIN32
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    fs::rename(tmp, path, ec);
    return !ec;
#endif
}

} // namespace fc
