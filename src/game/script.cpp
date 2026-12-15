#include "script.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "../core/rules.hpp"
#include "app.hpp"
#include "input.hpp"
#include "raylib.h"
#include "table.hpp"

namespace {

int keyCode(const std::string& n) {
    if (n == "SPACE") return KEY_SPACE;
    if (n == "ENTER") return KEY_ENTER;
    if (n == "ESCAPE" || n == "ESC") return KEY_ESCAPE;
    if (n == "BACKSPACE") return KEY_BACKSPACE;
    if (n == "A") return KEY_A;
    if (n == "UP") return KEY_UP;
    if (n == "DOWN") return KEY_DOWN;
    if (n == "LEFT") return KEY_LEFT;
    if (n == "RIGHT") return KEY_RIGHT;
    if (n == "TAB") return KEY_TAB;
    if (n == "F11") return KEY_F11;
    if (n.size() == 1 && n[0] >= '1' && n[0] <= '9') return KEY_ONE + (n[0] - '1');
    if (n == "0") return KEY_ZERO;
    return 0;
}

int upgradeByName(const std::string& n) {
    static const char* const kNames[fc::kUpgradeCount] = {"hearts", "diamonds", "clubs", "spades", "jacks",
                                                          "queens", "kings",    "aces",  "speed",  "sort", "auto"};
    for (int u = 0; u < fc::kUpgradeCount; ++u)
        if (n == kNames[u]) return u;
    return -1;
}

const char* const kRuleNames[fc::kRuleCount] = {"none", "court-holiday", "tight-budget", "low-ceiling", "hands-on",
                                                "slow-hands"};

int talentByName(const std::string& n) {
    static const char* const kNames[fc::kTalentCount] = {"old-habits", "big-tips", "bulk-discount", "warm-hands"};
    for (int t = 0; t < fc::kTalentCount; ++t)
        if (n == kNames[t]) return t;
    return -1;
}

int ruleByName(const std::string& n) {
    for (int r = 0; r < fc::kRuleCount; ++r)
        if (n == kRuleNames[r]) return r;
    return -1;
}

} // namespace

bool Script::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == '#') continue;
        lines_.push_back(line.substr(first));
        lineNo_.push_back(n);
    }
    loaded_ = true;
    return true;
}

bool Script::takeShot(std::string& file, int& scale) {
    if (shot_.empty()) return false;
    file = shot_;
    scale = shotScale_;
    shot_.clear();
    return true;
}

void Script::expect(App& app, std::istringstream& ss) {
    std::string what;
    ss >> what;
    std::string got, want;
    if (what == "screen") {
        ss >> want;
        got = app.inGame ? "table" : "title";
    } else if (what == "overlay") {
        ss >> want;
        static const char* const kNames[] = {"none", "pause",   "settings", "help",      "confirm",
                                             "win",  "seal",    "workshop", "collection"};
        got = kNames[static_cast<int>(app.overlay)];
    } else if (what == "level") {
        std::string name;
        ss >> name >> want;
        const int u = upgradeByName(name);
        got = u >= 0 ? std::to_string(app.game.lv[u]) : "?";
    } else if (what == "deals") {
        ss >> want;
        got = std::to_string(app.game.stats.deals);
    } else if (what == "points-at-least") {
        double n = 0;
        ss >> n;
        want = "true";
        got = app.game.points >= n ? "true" : "false";
    } else if (what == "auto") {
        ss >> want;
        got = app.game.autoDeal ? "on" : "off";
    } else if (what == "seals") {
        ss >> want;
        got = std::to_string(app.game.meta.seals);
    } else if (what == "decks") {
        ss >> want;
        got = std::to_string(app.game.meta.decks.size());
    } else if (what == "talent") {
        std::string name;
        ss >> name >> want;
        const int t = talentByName(name);
        got = t >= 0 ? std::to_string(app.game.meta.talents[t]) : "?";
    } else if (what == "rule") {
        ss >> want;
        got = kRuleNames[app.game.meta.rule];
    } else if (what == "back") {
        ss >> want;
        got = std::to_string(app.game.meta.back);
    } else {
        std::fprintf(stderr, "script: unknown expectation '%s'\n", what.c_str());
        failed_ = true;
        return;
    }
    ++checks_;
    if (got != want) {
        std::fprintf(stderr, "script line %d: expected %s %s, got %s\n", lineNo_[pc_ - 1], what.c_str(), want.c_str(),
                     got.c_str());
        failed_ = true;
    }
}

void Script::step(App& app, TableScreen& table) {
    if (!loaded_) return;
    g_in.injected.active = true;
    if (releasePending_) {
        g_in.injected.release = true;
        releasePending_ = false;
    }
    if (wait_ > 0) {
        --wait_;
        return;
    }
    while (pc_ < lines_.size()) {
        std::istringstream ss(lines_[pc_++]);
        std::string cmd;
        ss >> cmd;
        if (cmd == "wait") {
            ss >> wait_;
            wait_ = std::max(0, wait_ - 1);  // this frame counts as the first
            return;
        } else if (cmd == "move" || cmd == "click") {
            float x = 0, y = 0;
            ss >> x >> y;
            g_in.injected.hasMouse = true;
            g_in.injected.mouse = Vector2{x, y};
            if (cmd == "click") {
                g_in.injected.press = true;
                releasePending_ = true;
                return;  // the release goes out next frame
            }
        } else if (cmd == "key") {
            std::string name;
            ss >> name;
            const int k = keyCode(name);
            if (k) g_in.injected.keys.push_back(k);
            else std::fprintf(stderr, "script: unknown key %s\n", name.c_str());
        } else if (cmd == "shot") {
            ss >> shot_;
            shotScale_ = 1;
            ss >> shotScale_;
            shotScale_ = std::clamp(shotScale_, 1, 8);
            return;  // captured at the end of this frame
        } else if (cmd == "window") {
            int w = 0, h = 0;
            ss >> w >> h;
            if (w > 0 && h > 0) SetWindowSize(w, h);
            return;
        } else if (cmd == "points") {
            ss >> app.game.points;
        } else if (cmd == "level") {
            std::string name;
            int n = 0;
            ss >> name >> n;
            const int u = upgradeByName(name);
            if (u >= 0) {
                app.game.lv[u] = std::clamp(n, 0, fc::levelCap(app.game, u));
                table.refresh();
            }
        } else if (cmd == "auto") {
            std::string v;
            ss >> v;
            app.game.autoDeal = v == "on";
            if (app.game.autoDeal) app.game.lv[fc::kAuto] = 1;
        } else if (cmd == "seals") {
            ss >> app.game.meta.seals;
        } else if (cmd == "talent") {
            std::string name;
            int n = 0;
            ss >> name >> n;
            const int t = talentByName(name);
            if (t >= 0) {
                app.game.meta.talents[t] = std::clamp(n, 0, fc::talentMax(t));
                fc::applyStartingTalents(app.game);
                table.refresh();
            }
        } else if (cmd == "rule") {
            std::string name;
            ss >> name;
            const int r = ruleByName(name);
            if (r >= 0) app.nextRule = r;  // for the next sealed deck
        } else if (cmd == "deal") {
            table.scriptDeal();
        } else if (cmd == "finish") {
            table.settle();
        } else if (cmd == "perfect") {
            table.scriptForcePerfect();
        } else if (cmd == "stat") {
            std::string name;
            double v = 0;
            ss >> name >> v;
            fc::Stats& st = app.game.stats;
            if (name == "deals") st.deals = static_cast<int64_t>(v);
            else if (name == "best") st.bestExact = static_cast<int>(v);
            else if (name == "run") st.bestCombo = static_cast<int>(v);
            else if (name == "suits") st.suitsCompleted = static_cast<int64_t>(v);
            else if (name == "time") st.playSeconds = v;
            else if (name == "perfects") st.perfectDecks = static_cast<int64_t>(v);
        } else if (cmd == "setting") {
            std::string name;
            int v = 0;
            ss >> name >> v;
            if (name == "music") app.settings.music = v;
            else if (name == "sfx") app.settings.sfx = v;
            else if (name == "shake") app.settings.shake = v != 0;
            else if (name == "motion") app.settings.reducedMotion = v != 0;
            app.applyAudio();
        } else if (cmd == "go") {
            std::string where;
            ss >> where;
            if (where == "play") app.request = Request::Play;
            else if (where == "new") app.request = Request::NewGame;
            else if (where == "title") app.request = Request::Title;
            return;
        } else if (cmd == "menu") {
            std::string name;
            ss >> name;
            if (name == "pause") app.openOverlay(Overlay::Pause);
            else if (name == "settings") app.openOverlay(Overlay::Settings);
            else if (name == "help") app.openOverlay(Overlay::Help);
            else if (name == "confirm") app.openOverlay(Overlay::ConfirmNew);
            else if (name == "win") app.openOverlay(Overlay::Win);
            else if (name == "seal") app.openOverlay(Overlay::ConfirmSeal);
            else if (name == "workshop") app.openOverlay(Overlay::Workshop);
            else if (name == "collection") app.openOverlay(Overlay::Collection);
            else if (name == "none") app.overlay = Overlay::None;
        } else if (cmd == "expect") {
            expect(app, ss);
        } else if (cmd == "log") {
            std::string rest;
            std::getline(ss, rest);
            std::printf("script:%s\n", rest.c_str());
            std::fflush(stdout);
        } else if (cmd == "quit") {
            app.request = Request::Quit;
            return;
        } else {
            std::fprintf(stderr, "script: unknown command '%s'\n", cmd.c_str());
            failed_ = true;
        }
    }
    // Out of commands: stop.
    app.request = Request::Quit;
}
