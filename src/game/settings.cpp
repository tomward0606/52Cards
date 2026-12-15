#include "settings.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "../core/save.hpp"

namespace {
const char* kFile = "settings.txt";
}

void Settings::load() {
    std::string text;
    if (!fc::readTextFile(fc::dataDir() / kFile, text)) return;
    const auto kv = fc::parseKeyValues(text);
    auto geti = [&](const char* k, int def) {
        const auto it = kv.find(k);
        return it == kv.end() ? def : std::atoi(it->second.c_str());
    };
    fullscreen = geti("fullscreen", fullscreen) != 0;
    music = std::clamp(geti("music", music), 0, 10);
    sfx = std::clamp(geti("sfx", sfx), 0, 10);
    rain = std::clamp(geti("rain", rain), 0, 10);
    shake = geti("shake", shake) != 0;
    reducedMotion = geti("reducedMotion", reducedMotion) != 0;
}

void Settings::save() const {
    std::string s = "# 52 Cards settings\n";
    s += "fullscreen=" + std::to_string(fullscreen ? 1 : 0) + "\n";
    s += "music=" + std::to_string(music) + "\n";
    s += "sfx=" + std::to_string(sfx) + "\n";
    s += "rain=" + std::to_string(rain) + "\n";
    s += "shake=" + std::to_string(shake ? 1 : 0) + "\n";
    s += "reducedMotion=" + std::to_string(reducedMotion ? 1 : 0) + "\n";
    fc::writeTextFileAtomic(fc::dataDir() / kFile, s);
}
