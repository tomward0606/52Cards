// Particles, floating numbers, banners and screen shake.
#pragma once
#include <string>
#include <vector>

#include "../core/rng.hpp"
#include "font.hpp"
#include "raylib.h"

struct Fx {
    struct Particle {
        float x, y, vx, vy, life, maxLife, gravity;
        Color c;
        int size;
    };
    struct Pop {
        float x, y, t, dur, rise;
        std::string text;
        Color c, outline;
        font::Face face;
    };
    struct Banner {
        std::string title, sub;
        Color c;
        float t = 0, dur = 0;
    };

    std::vector<Particle> parts;
    std::vector<Pop> pops;
    Banner banner;
    float shake = 0;
    bool reducedMotion = false;
    bool shakeEnabled = true;

    void update(float dt);
    void draw() const;
    void drawBanner(int cx, int cy) const;

    void sparkle(float x, float y, int n, Color c, fc::Rng& rng, float speed = 40);
    void dust(float x, float y, fc::Rng& rng);
    void confetti(int width, int n, fc::Rng& rng);
    void pop(float x, float y, const std::string& text, Color c, Color outline, font::Face face = font::Body,
             float dur = 0.9f, float rise = 14);
    void showBanner(const std::string& title, const std::string& sub, Color c, float dur = 1.8f);
    void kick(float amount);
    Vector2 shakeOffset(fc::Rng& rng) const;
    void clear();
};
