#include "fx.hpp"

#include <algorithm>
#include <cmath>

#include "art.hpp"
#include "palette.hpp"

void Fx::update(float dt) {
    for (Particle& p : parts) {
        p.life -= dt;
        p.vy += p.gravity * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vx *= (1.0f - std::min(1.0f, dt * 1.5f));
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
    for (Pop& p : pops) p.t += dt;
    pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop& p) { return p.t >= p.dur; }), pops.end());
    if (banner.dur > 0) {
        banner.t += dt;
        if (banner.t >= banner.dur) banner.dur = 0;
    }
    shake = std::max(0.0f, shake - dt * 6.0f);
}

void Fx::draw() const {
    for (const Particle& p : parts) {
        const float a = std::clamp(p.life / p.maxLife * 1.5f, 0.0f, 1.0f);
        art::rect(static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y)), p.size, p.size, pal::alpha(p.c, a));
    }
    for (const Pop& p : pops) {
        const float k = p.t / p.dur;
        const float ease = 1.0f - (1.0f - k) * (1.0f - k);
        const float a = k < 0.7f ? 1.0f : 1.0f - (k - 0.7f) / 0.3f;
        const int w = font::width(p.text, p.face);
        const int x = static_cast<int>(p.x) - w / 2;
        const int y = static_cast<int>(p.y - ease * p.rise);
        font::drawOutline(p.text, x, y, pal::alpha(p.c, a), pal::alpha(p.outline, a), p.face);
    }
}

void Fx::drawBanner(int cx, int cy) const {
    if (banner.dur <= 0) return;
    const float t = banner.t, d = banner.dur;
    float a = 1.0f;
    if (t < 0.15f) a = t / 0.15f;
    else if (t > d - 0.35f) a = std::max(0.0f, (d - t) / 0.35f);
    // Slides in from slightly below, settles, fades.
    const int slide = t < 0.2f ? static_cast<int>((0.2f - t) / 0.2f * 8) : 0;
    const int tw = font::width(banner.title, font::Big);
    const int sw = banner.sub.empty() ? 0 : font::width(banner.sub);
    const int w = std::max(tw, sw) + 24, h = banner.sub.empty() ? 26 : 38;
    const int x = cx - w / 2, y = cy - h / 2 + slide;
    art::rect(x + 2, y + 2, w, h, pal::alpha(pal::shadow, a));
    art::box(x, y, w, h, pal::alpha(pal::ink, a * 0.92f), pal::alpha(banner.c, a));
    font::drawOutline(banner.title, cx - tw / 2, y + 5, pal::alpha(banner.c, a), pal::alpha(pal::ink, a), font::Big);
    if (!banner.sub.empty()) font::draw(banner.sub, cx - sw / 2, y + 25, pal::alpha(pal::onSky, a));
}

void Fx::sparkle(float x, float y, int n, Color c, fc::Rng& rng, float speed) {
    if (reducedMotion) return;
    for (int i = 0; i < n; ++i) {
        const float ang = rng.range(0, 6.2832f);
        const float v = rng.range(speed * 0.4f, speed);
        parts.push_back(Particle{x, y, std::cos(ang) * v, std::sin(ang) * v - speed * 0.3f, 0, 0, 60.0f, c, 1});
        Particle& p = parts.back();
        p.maxLife = p.life = rng.range(0.35f, 0.7f);
    }
}

void Fx::dust(float x, float y, fc::Rng& rng) {
    if (reducedMotion) return;
    for (int i = 0; i < 3; ++i) {
        const float dir = (i - 1) * 1.0f;
        parts.push_back(Particle{x + dir * 3, y, dir * rng.range(8, 16), rng.range(-6, -2), 0, 0, 10.0f,
                                 pal::alpha(pal::tableLight, 0.9f), 1});
        Particle& p = parts.back();
        p.maxLife = p.life = rng.range(0.18f, 0.3f);
    }
}

void Fx::confetti(int width, int n, fc::Rng& rng) {
    if (reducedMotion) return;
    const Color cols[] = {pal::gold, pal::hearts, pal::diamonds, pal::clubs, pal::spades, pal::white, pal::goldLight};
    for (int i = 0; i < n; ++i) {
        parts.push_back(Particle{rng.range(0, static_cast<float>(width)), rng.range(-60, -2), rng.range(-12, 12),
                                 rng.range(10, 40), 0, 0, 30.0f, cols[rng.below(7)], rng.chance(0.3) ? 2 : 1});
        Particle& p = parts.back();
        p.maxLife = p.life = rng.range(2.5f, 4.5f);
    }
}

void Fx::pop(float x, float y, const std::string& text, Color c, Color outline, font::Face face, float dur, float rise) {
    if (pops.size() > 60) pops.erase(pops.begin());
    pops.push_back(Pop{x, y, 0, dur, reducedMotion ? 0.0f : rise, text, c, outline, face});
}

void Fx::showBanner(const std::string& title, const std::string& sub, Color c, float dur) {
    banner.title = title;
    banner.sub = sub;
    banner.c = c;
    banner.t = 0;
    banner.dur = dur;
}

void Fx::kick(float amount) {
    if (!shakeEnabled || reducedMotion) return;
    shake = std::max(shake, amount);
}

Vector2 Fx::shakeOffset(fc::Rng& rng) const {
    if (shake <= 0.05f) return Vector2{0, 0};
    const float s = std::min(shake, 3.0f);
    return Vector2{std::round(rng.range(-s, s)), std::round(rng.range(-s, s))};
}

void Fx::clear() {
    parts.clear();
    pops.clear();
    banner.dur = 0;
    shake = 0;
}
