#include "save.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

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
                                                 "queens", "kings",  "aces",  "speed",  "auto"};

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
