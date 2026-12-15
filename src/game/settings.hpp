// Player preferences, stored apart from the save so a new game keeps them.
#pragma once

struct Settings {
    bool fullscreen = false;
    int music = 5;         // 0..10
    int sfx = 8;           // 0..10
    bool shake = true;     // screen shake on big moments
    bool reducedMotion = false;  // no card flights, flips or confetti

    void load();
    void save() const;
};
