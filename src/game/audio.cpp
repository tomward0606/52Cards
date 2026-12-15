#include "audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "raylib.h"

namespace audio {

namespace {

constexpr int kRate = 44100;
constexpr int kMusicRate = 22050;
constexpr int kAliases = 6;
constexpr float kTau = 6.28318530718f;

struct Slot {
    Sound base{};
    Sound alias[kAliases]{};
    int next = 0;
    float cooldown = 0;
    float minGap = 0;
    bool loaded = false;
};

Slot g_sfx[SfxCount];
// The music and the rain are two looping streams.
struct Loop {
    Music music{};
    std::vector<unsigned char> wav;  // must outlive the stream
    bool loaded = false, paused = false;
    float vol = 0.5f, scale = 1.0f;  // setting, and the stream's own level
};
Loop g_music, g_rain;
bool g_ready = false;
float g_sfxVol = 0.8f;

using Buf = std::vector<float>;

enum Osc { Sine, Triangle, Square, Saw };

float osc(Osc w, float phase, float duty) {
    phase -= std::floor(phase);
    switch (w) {
    case Sine: return std::sin(phase * kTau);
    case Triangle: return phase < 0.5f ? 4 * phase - 1 : 3 - 4 * phase;
    case Square: return (phase < duty ? 1.0f : -1.0f) - (2 * duty - 1);  // centred: no DC offset at any duty
    default: return 2 * phase - 1;
    }
}

struct Noise {
    uint32_t s = 0x9E3779B9u;
    float next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return static_cast<float>(s & 0xFFFFFF) / static_cast<float>(0xFFFFFF) * 2 - 1;
    }
};

void ensure(Buf& b, size_t n) {
    if (b.size() < n) b.resize(n, 0.0f);
}

// A note with a pitch glide (f0 -> f1), linear attack and a curved decay.
void tone(Buf& b, int rate, float start, float dur, float f0, float f1, Osc w, float vol, float attack = 0.002f,
          float decayPow = 2.0f, float duty = 0.5f, float vibrato = 0.0f) {
    const int s0 = static_cast<int>(start * rate), n = static_cast<int>(dur * rate);
    ensure(b, s0 + n + 1);
    float phase = 0;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / rate;
        const float k = static_cast<float>(i) / n;
        float f = f0 * std::pow(f1 / f0, k);
        if (vibrato > 0) f *= 1.0f + vibrato * std::sin(t * kTau * 5.5f) * std::min(1.0f, t * 4);
        phase += f / rate;
        float env = t < attack ? t / attack : std::pow(1.0f - (t - attack) / std::max(1e-4f, dur - attack), decayPow);
        b[s0 + i] += osc(w, phase, duty) * vol * env;
    }
}

// Filtered noise; `bright` 0..1 sets a one-pole low-pass, `sweep` moves it over time.
void noise(Buf& b, int rate, float start, float dur, float vol, float attack, float decayPow, float bright,
           float sweep = 0, uint32_t seed = 1) {
    const int s0 = static_cast<int>(start * rate), n = static_cast<int>(dur * rate);
    ensure(b, s0 + n + 1);
    Noise rnd;
    rnd.s ^= seed * 2654435761u;
    float lp = 0, hp = 0;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / rate;
        const float k = static_cast<float>(i) / n;
        const float a = std::clamp(bright + sweep * k, 0.01f, 1.0f);
        lp += (rnd.next() - lp) * a;
        hp += (lp - hp) * 0.02f;  // remove rumble
        const float env = t < attack ? t / attack : std::pow(1.0f - (t - attack) / std::max(1e-4f, dur - attack), decayPow);
        b[s0 + i] += (lp - hp) * vol * env;
    }
}

float midiHz(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }

::Wave makeWave(const Buf& b, int rate, float gain) {
    ::Wave w{};
    w.frameCount = static_cast<unsigned int>(b.size());
    w.sampleRate = static_cast<unsigned int>(rate);
    w.sampleSize = 16;
    w.channels = 1;
    auto* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(b.size() * sizeof(int16_t))));
    for (size_t i = 0; i < b.size(); ++i) {
        const float v = std::tanh(b[i] * gain);
        data[i] = static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 32000.0f);
    }
    w.data = data;
    return w;
}

std::vector<unsigned char> wavFile(const std::vector<int16_t>& pcm, int r);

Buf makeSfx(Sfx s) {
    Buf b;
    const int r = kRate;
    switch (s) {
    case Deal: noise(b, r, 0, 0.065f, 0.55f, 0.004f, 2.0f, 0.35f, 0.25f, 3); break;
    case Land:
        tone(b, r, 0, 0.06f, 210, 105, Sine, 0.55f, 0.001f, 3.0f);
        noise(b, r, 0, 0.014f, 0.25f, 0.001f, 2.0f, 0.6f, 0, 5);
        break;
    case Flip:
        tone(b, r, 0, 0.032f, 1700, 1150, Square, 0.10f, 0.001f, 2.0f, 0.5f);
        noise(b, r, 0, 0.02f, 0.18f, 0.001f, 2.0f, 0.7f, 0, 7);
        break;
    case SuitHit: tone(b, r, 0, 0.09f, midiHz(79), midiHz(79), Triangle, 0.38f, 0.003f, 2.0f); break;
    case RankHit:
        tone(b, r, 0, 0.06f, midiHz(76), midiHz(76), Triangle, 0.32f, 0.003f, 2.0f);
        tone(b, r, 0.05f, 0.07f, midiHz(83), midiHz(83), Triangle, 0.32f, 0.003f, 2.0f);
        break;
    case Exact: {
        const float f = midiHz(84);  // C6
        tone(b, r, 0, 0.40f, f, f, Sine, 0.42f, 0.002f, 2.4f);
        tone(b, r, 0, 0.30f, f * 2, f * 2, Sine, 0.12f, 0.002f, 3.0f);
        tone(b, r, 0, 0.12f, f, f, Square, 0.05f, 0.002f, 2.0f, 0.25f);
        break;
    }
    case SuitDone: {
        const float notes[4] = {72, 76, 79, 84};
        for (int i = 0; i < 4; ++i)
            tone(b, r, i * 0.07f, 0.11f, midiHz(notes[i]), midiHz(notes[i]), Square, 0.16f, 0.003f, 1.5f, 0.25f);
        tone(b, r, 0.28f, 0.55f, midiHz(84), midiHz(84), Square, 0.13f, 0.005f, 1.6f, 0.25f, 0.004f);
        tone(b, r, 0.28f, 0.55f, midiHz(88), midiHz(88), Triangle, 0.20f, 0.005f, 1.6f);
        tone(b, r, 0.28f, 0.55f, midiHz(60), midiHz(60), Triangle, 0.25f, 0.005f, 1.6f);
        break;
    }
    case Buy:
        tone(b, r, 0, 0.065f, midiHz(83), midiHz(83), Square, 0.16f, 0.002f, 0.6f);
        tone(b, r, 0.06f, 0.22f, midiHz(88), midiHz(88), Square, 0.16f, 0.002f, 2.0f);
        break;
    case Denied:
        tone(b, r, 0, 0.09f, 150, 120, Square, 0.12f, 0.003f, 1.5f);
        tone(b, r, 0.08f, 0.11f, 120, 95, Square, 0.12f, 0.003f, 1.5f);
        break;
    case Click: tone(b, r, 0, 0.03f, 760, 640, Square, 0.12f, 0.001f, 2.0f); break;
    case Hover: tone(b, r, 0, 0.02f, 1250, 1250, Triangle, 0.14f, 0.001f, 2.0f); break;
    case Riffle: {
        float t = 0, gap = 0.034f;
        for (int i = 0; i < 14; ++i) {
            noise(b, r, t, 0.012f, 0.45f, 0.001f, 2.0f, 0.55f, 0, 11 + i);
            t += gap;
            gap *= 0.93f;
        }
        noise(b, r, t, 0.05f, 0.35f, 0.002f, 2.0f, 0.3f, 0, 99);
        break;
    }
    case Gather: noise(b, r, 0, 0.2f, 0.45f, 0.03f, 1.5f, 0.05f, 0.45f, 13); break;
    case Perfect: {
        const float lead[] = {72, 76, 79, 84, 0, 79, 84};
        const float len[] = {0.11f, 0.11f, 0.11f, 0.2f, 0.06f, 0.11f, 0.9f};
        float t = 0;
        for (int i = 0; i < 7; ++i) {
            if (lead[i] > 0)
                tone(b, r, t, len[i] + 0.04f, midiHz(lead[i]), midiHz(lead[i]), Square, 0.15f, 0.004f,
                     i == 6 ? 1.2f : 1.0f, 0.25f, i == 6 ? 0.006f : 0);
            t += len[i];
        }
        tone(b, r, 0.59f, 1.0f, midiHz(88), midiHz(88), Triangle, 0.18f, 0.01f, 1.2f);
        tone(b, r, 0.59f, 1.0f, midiHz(48), midiHz(48), Triangle, 0.3f, 0.01f, 1.2f);
        for (int i = 0; i < 10; ++i) {
            const float st = 0.6f + i * 0.08f;
            const float f = midiHz(96.0f + static_cast<float>((i * 5) % 12));
            tone(b, r, st, 0.12f, f, f, Sine, 0.08f, 0.002f, 2.5f);
        }
        break;
    }
    case Toggle:
        tone(b, r, 0, 0.03f, 900, 900, Triangle, 0.25f, 0.001f, 2.0f);
        tone(b, r, 0.035f, 0.04f, 1350, 1350, Triangle, 0.25f, 0.001f, 2.0f);
        break;
    case Purr: {
        // Two breaths of purring: a soft low rumble that pulses about 25
        // times a second, breathing out and then, a little quieter, in.
        Noise rnd;
        rnd.s = 0x5EED77u;
        const int n = static_cast<int>(1.6f * r);
        ensure(b, n);
        float lp = 0, lp2 = 0;
        for (int i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / r;
            const bool out = t < 0.8f;
            const float tt = out ? t : t - 0.9f, len = out ? 0.8f : 0.65f;
            lp += (rnd.next() - lp) * 0.06f;
            lp2 += (lp - lp2) * 0.06f;
            if (tt < 0 || tt > len) continue;
            const float pulse = std::pow(0.5f + 0.5f * std::sin(tt * kTau * (out ? 26.0f : 23.0f)), 3.0f);
            const float env = std::sin(3.14159265f * tt / len);
            const float body = lp2 * 7.0f + 0.3f * std::sin(tt * kTau * (out ? 104.0f : 92.0f));
            b[static_cast<size_t>(i)] += body * pulse * env * (out ? 0.55f : 0.4f);
        }
        break;
    }
    case Mrrp: {
        // Mochi's "mrrp?": a short rolled trill, closed-mouthed at first and
        // opening at the end, the pitch rising like a question.
        Noise rnd;
        rnd.s = 0xCA7CA7u;
        const float dur = 0.36f;
        const int n = static_cast<int>(dur * r);
        ensure(b, n);
        float phase = 0, lp = 0, lp2 = 0, breath = 0;
        for (int i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / r, u = t / dur;
            // 330 Hz rising to 560, settling back a little at the end.
            const float rise = u < 0.6f ? std::sin(u / 0.6f * 1.5707963f) : 1.0f - (u - 0.6f) / 0.4f * 0.25f;
            phase += kTau * (330.0f + 230.0f * rise) / r;
            if (phase > kTau) phase -= kTau;
            float v = 0;
            for (int h = 1; h <= 10; ++h) v += std::sin(phase * h) / std::pow(static_cast<float>(h), 0.9f);
            // The roll: about 27 flutters a second through the first two thirds.
            const float roll =
                u < 0.66f ? 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(t * kTau * 27.0f), 1.6f) : 1.0f;
            // The mouth: muffled, then opening near the end.
            const float open = u < 0.55f ? 0.0f : std::sin(std::min(1.0f, (u - 0.55f) / 0.3f) * 1.5707963f);
            lp += (v - lp) * (0.085f + 0.2f * open);
            lp2 += (lp - lp2) * 0.35f;
            breath += (rnd.next() - breath) * 0.2f;
            const float env = std::min(1.0f, t / 0.025f) * std::min(1.0f, (dur - t) / 0.09f);
            b[static_cast<size_t>(i)] += (lp2 * 0.36f * (1.0f - 0.4f * open) + breath * 0.025f) * roll * env;
        }
        break;
    }
    default: break;
    }
    // A tiny fade-out avoids clicks at the end.
    const int fade = std::min<int>(static_cast<int>(b.size()), 64);
    for (int i = 0; i < fade; ++i) b[b.size() - 1 - i] *= static_cast<float>(i) / fade;
    return b;
}

// A calm 16-bar loop in C major at 84 BPM: bass, arpeggio, melody and a
// whisper of percussion. Rendered once into a WAV in memory.
std::vector<unsigned char> renderMusic() {
    const int r = kMusicRate;
    const float beat = 60.0f / 84.0f, bar = beat * 4;
    const int bars = 16;
    Buf mel, arp, bass, perc;
    const int total = static_cast<int>(bar * bars * r);
    for (Buf* b : {&mel, &arp, &bass, &perc}) b->assign(total + r, 0.0f);

    struct Chord {
        float root;
        float tones[4];
    };
    const Chord chords[4] = {
        {48, {60, 64, 67, 71}},  // Cmaj7
        {45, {57, 60, 64, 67}},  // Am7
        {41, {57, 60, 64, 65}},  // Fmaj7 (voiced A C E F)
        {43, {55, 59, 62, 64}},  // G6
    };
    for (int bi = 0; bi < bars; ++bi) {
        const Chord& c = chords[(bi / 2) % 4];
        const float t0 = bi * bar;
        // Bass: root, fifth, root, octave, fifth.
        const float bassPat[5][3] = {{0, 0, 1.4f}, {1.5f, 7, 0.45f}, {2, 0, 0.9f}, {3, 12, 0.45f}, {3.5f, 7, 0.45f}};
        for (const auto& p : bassPat) {
            const float f = midiHz(c.root + p[1]);
            tone(bass, r, t0 + p[0] * beat, p[2] * beat, f, f, Triangle, 0.24f, 0.01f, 1.2f);
        }
        // Arpeggio in eighths, an octave up.
        const int order[8] = {0, 1, 2, 3, 2, 1, 0, 1};
        for (int e = 0; e < 8; ++e) {
            const float f = midiHz(c.tones[order[e]] + 12);
            tone(arp, r, t0 + e * beat * 0.5f, beat * 0.5f, f, f, Square, 0.045f, 0.006f, 2.5f, 0.25f);
        }
        // Percussion: a soft kick on 1 and 3, a faint tick on the off-beats.
        tone(perc, r, t0, 0.16f, 110, 45, Sine, 0.16f, 0.002f, 2.0f);
        tone(perc, r, t0 + 2 * beat, 0.16f, 110, 45, Sine, 0.13f, 0.002f, 2.0f);
        for (int e = 1; e < 8; e += 2)
            noise(perc, r, t0 + e * beat * 0.5f, 0.025f, 0.035f, 0.001f, 2.0f, 0.9f, 0, 31 + bi * 8 + e);
    }
    struct Note {
        int bar;
        float beat, midi, len;
    };
    const Note melody[] = {
        {0, 0, 76, 1}, {0, 1, 79, 1}, {0, 2, 81, 1.5f}, {0, 3.5f, 79, 0.5f},
        {1, 0, 76, 2}, {1, 2, 74, 1}, {1, 3, 72, 1},
        {2, 0, 72, 1}, {2, 1, 76, 1}, {2, 2, 81, 1.5f}, {2, 3.5f, 79, 0.5f},
        {3, 0, 76, 3},
        {4, 0, 77, 1}, {4, 1, 81, 1}, {4, 2, 84, 1.5f}, {4, 3.5f, 83, 0.5f},
        {5, 0, 81, 2}, {5, 2, 79, 1}, {5, 3, 77, 1},
        {6, 0, 79, 1}, {6, 1, 83, 1}, {6, 2, 86, 1}, {6, 3, 83, 1},
        {7, 0, 81, 2}, {7, 2, 79, 2},
        {8, 2, 76, 1}, {8, 3, 79, 1},
        {9, 0, 84, 2}, {9, 2, 83, 1}, {9, 3, 79, 1},
        {10, 0, 81, 1.5f}, {10, 1.5f, 79, 0.5f}, {10, 2, 76, 2},
        {12, 0, 77, 1}, {12, 1, 79, 1}, {12, 2, 81, 1}, {12, 3, 84, 1},
        {13, 0, 86, 2}, {13, 2, 84, 1}, {13, 3, 81, 1},
        {14, 0, 83, 1}, {14, 1, 81, 1}, {14, 2, 79, 1}, {14, 3, 74, 1},
        {15, 0, 72, 3},
    };
    for (const Note& n : melody) {
        const float f = midiHz(n.midi);
        const float st = n.bar * bar + n.beat * beat;
        tone(mel, r, st, n.len * beat * 0.95f, f, f, Square, 0.07f, 0.02f, 1.3f, 0.5f, 0.004f);
        tone(mel, r, st, n.len * beat * 0.95f, f, f, Triangle, 0.06f, 0.02f, 1.3f);
    }
    // Soften the square waves with a gentle low-pass, then mix.
    auto soften = [](Buf& b, float a) {
        float lp = 0;
        for (float& v : b) {
            lp += (v - lp) * a;
            v = lp;
        }
    };
    soften(mel, 0.35f);
    soften(arp, 0.25f);
    std::vector<int16_t> pcm(total);
    for (int i = 0; i < total; ++i) {
        const float v = std::tanh((mel[i] + arp[i] + bass[i] + perc[i]) * 1.1f) * 0.85f;
        pcm[i] = static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 30000.0f);
    }
    return wavFile(pcm, r);
}

// Rain on the window, as a seamless 16-second loop: the hiss of rain on the
// glass and the street, drops tapping the pane, a heavier drip now and then
// and a low murmur of the city.
std::vector<unsigned char> renderRain() {
    const int r = kMusicRate;
    const float loopSec = 16.0f, fadeSec = 2.0f;
    const int n = static_cast<int>(loopSec * r), f = static_cast<int>(fadeSec * r);
    Buf b(static_cast<size_t>(n + f), 0.0f);
    Noise rnd;
    rnd.s = 0xC0FFEEu;
    float lp1 = 0, lp2 = 0, hp = 0, low = 0, low2 = 0, lowHp = 0;
    for (int i = 0; i < n + f; ++i) {
        const float t = static_cast<float>(i) / r;
        const float swell = 0.78f + 0.14f * std::sin(t * kTau / 6.4f) + 0.08f * std::sin(t * kTau / 2.9f + 1.3f);
        const float w = rnd.next();
        lp1 += (w - lp1) * 0.42f;
        lp2 += (lp1 - lp2) * 0.42f;
        hp += (lp2 - hp) * 0.09f;
        low += (w - low) * 0.035f;
        low2 += (low - low2) * 0.035f;
        lowHp += (low2 - lowHp) * 0.004f;  // nothing below ~15 Hz
        b[static_cast<size_t>(i)] += (lp2 - hp) * 0.16f * swell + (low2 - lowHp) * 0.45f;
    }
    // Drops on the glass: mostly soft taps, now and then a louder one.
    Noise ev;
    ev.s = 0xD20Bu;
    auto u01 = [&] { return 0.5f + 0.5f * ev.next(); };
    uint32_t seed = 100;
    for (float t = 0.01f; t < loopSec + fadeSec - 0.1f;) {
        t += -std::log(std::max(1e-4f, 1.0f - u01())) / 22.0f;
        const float k = u01();
        const float amp = 0.012f + 0.07f * k * k * k;
        const float fq = 1900.0f + 2600.0f * u01();
        tone(b, r, t, 0.006f + 0.016f * u01(), fq, fq * 0.86f, Sine, amp, 0.0004f, 3.0f);
        noise(b, r, t, 0.004f, amp * 0.9f, 0.0002f, 2.0f, 0.85f, 0, seed++);
    }
    // Heavier drips from the frame above: a little rising "plip".
    for (float t = 0.4f; t < loopSec + fadeSec - 0.2f;) {
        t += 0.9f + 2.2f * u01();
        const float fq = 520.0f + 380.0f * u01();
        tone(b, r, t, 0.05f, fq, fq * 2.1f, Sine, 0.035f + 0.03f * u01(), 0.001f, 2.5f);
    }
    b.resize(static_cast<size_t>(n + f));
    // Fold the extra end over the start so the loop has no seam.
    for (int i = 0; i < f; ++i) {
        const float k = static_cast<float>(i) / f;
        b[static_cast<size_t>(i)] = b[static_cast<size_t>(i)] * std::sqrt(k) + b[static_cast<size_t>(n + i)] * std::sqrt(1 - k);
    }
    std::vector<int16_t> pcm(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        pcm[static_cast<size_t>(i)] =
            static_cast<int16_t>(std::clamp(std::tanh(b[static_cast<size_t>(i)] * 2.2f) * 0.9f, -1.0f, 1.0f) * 30000.0f);
    return wavFile(pcm, r);
}

// Mono 16-bit PCM in a WAV container.
std::vector<unsigned char> wavFile(const std::vector<int16_t>& pcm, int r) {
    std::vector<unsigned char> wav(44 + pcm.size() * 2);
    auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&wav[at], &v, 4); };
    auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&wav[at], &v, 2); };
    std::memcpy(&wav[0], "RIFF", 4);
    put32(4, static_cast<uint32_t>(36 + pcm.size() * 2));
    std::memcpy(&wav[8], "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);
    put16(22, 1);
    put32(24, static_cast<uint32_t>(r));
    put32(28, static_cast<uint32_t>(r * 2));
    put16(32, 2);
    put16(34, 16);
    std::memcpy(&wav[36], "data", 4);
    put32(40, static_cast<uint32_t>(pcm.size() * 2));
    std::memcpy(&wav[44], pcm.data(), pcm.size() * 2);
    return wav;
}

} // namespace

void init() {
    InitAudioDevice();
    g_ready = IsAudioDeviceReady();
    if (!g_ready) return;
    const float gaps[SfxCount] = {0.03f, 0.03f, 0.03f, 0.025f, 0.025f, 0.02f, 0.1f, 0.03f,
                                  0.1f,  0.02f, 0.04f, 0.1f,  0.1f,   0.5f, 0.05f, 1.2f, 2.0f};
    for (int i = 0; i < SfxCount; ++i) {
        ::Wave w = makeWave(makeSfx(static_cast<Sfx>(i)), kRate, 1.0f);
        Slot& s = g_sfx[i];
        s.base = LoadSoundFromWave(w);
        UnloadWave(w);
        for (Sound& a : s.alias) a = LoadSoundAlias(s.base);
        s.minGap = gaps[i];
        s.loaded = true;
    }
    auto start = [](Loop& l, std::vector<unsigned char> wav, float scale) {
        l.wav = std::move(wav);
        l.scale = scale;
        l.music = LoadMusicStreamFromMemory(".wav", l.wav.data(), static_cast<int>(l.wav.size()));
        l.loaded = IsMusicValid(l.music);
        if (!l.loaded) return;
        l.music.looping = true;
        PlayMusicStream(l.music);
        SetMusicVolume(l.music, l.vol * l.scale);
        if (l.vol <= 0) {
            PauseMusicStream(l.music);
            l.paused = true;
        }
    };
    start(g_music, renderMusic(), 0.8f);
    start(g_rain, renderRain(), 0.6f);
}

void shutdown() {
    if (!g_ready) return;
    for (Loop* l : {&g_music, &g_rain}) {
        if (!l->loaded) continue;
        StopMusicStream(l->music);
        UnloadMusicStream(l->music);
        l->loaded = false;
    }
    for (Slot& s : g_sfx) {
        if (!s.loaded) continue;
        for (Sound& a : s.alias) UnloadSoundAlias(a);
        UnloadSound(s.base);
        s.loaded = false;
    }
    CloseAudioDevice();
    g_ready = false;
}

bool ready() { return g_ready; }

void update(float dt) {
    if (!g_ready) return;
    for (Slot& s : g_sfx) s.cooldown = std::max(0.0f, s.cooldown - dt);
    for (Loop* l : {&g_music, &g_rain})
        if (l->loaded && !l->paused) UpdateMusicStream(l->music);
}

void play(Sfx id, float gain, float pitch) {
    if (!g_ready || id < 0 || id >= SfxCount || g_sfxVol <= 0) return;
    Slot& s = g_sfx[id];
    if (!s.loaded || s.cooldown > 0) return;
    Sound& a = s.alias[s.next];
    s.next = (s.next + 1) % kAliases;
    SetSoundVolume(a, std::clamp(gain * g_sfxVol, 0.0f, 1.0f));
    SetSoundPitch(a, pitch);
    PlaySound(a);
    s.cooldown = s.minGap;
}

void playExact(int run) {
    static const float kSteps[] = {0, 2, 4, 7, 9, 12, 14, 16, 19, 21};
    const int i = std::clamp(run - 1, 0, 9);
    play(Exact, 0.9f, std::pow(2.0f, kSteps[i] / 12.0f));
}

void setVolumes(float music, float sfx, float rain) {
    g_sfxVol = std::clamp(sfx, 0.0f, 1.0f);
    g_music.vol = std::clamp(music, 0.0f, 1.0f);
    g_rain.vol = std::clamp(rain, 0.0f, 1.0f);
    if (!g_ready) return;
    for (Loop* l : {&g_music, &g_rain}) {
        if (!l->loaded) continue;
        SetMusicVolume(l->music, l->vol * l->scale);
        if (l->vol <= 0 && !l->paused) {
            PauseMusicStream(l->music);
            l->paused = true;
        } else if (l->vol > 0 && l->paused) {
            ResumeMusicStream(l->music);
            l->paused = false;
        }
    }
}

bool exportAll(const char* dir) {
    static const char* const kNames[SfxCount] = {"deal",   "land",   "flip",  "suit_hit", "rank_hit",
                                                 "exact",  "suit_done", "buy", "denied",  "click",
                                                 "hover",  "riffle", "gather", "perfect", "toggle",
                                                 "purr",   "mrrp"};
    bool ok = true;
    for (int i = 0; i < SfxCount; ++i) {
        ::Wave w = makeWave(makeSfx(static_cast<Sfx>(i)), kRate, 1.0f);
        ok &= ExportWave(w, TextFormat("%s/sfx_%s.wav", dir, kNames[i]));
        UnloadWave(w);
    }
    std::vector<unsigned char> music = renderMusic();
    ok &= SaveFileData(TextFormat("%s/music.wav", dir), music.data(), static_cast<int>(music.size()));
    std::vector<unsigned char> rain = renderRain();
    ok &= SaveFileData(TextFormat("%s/rain.wav", dir), rain.data(), static_cast<int>(rain.size()));
    return ok;
}

} // namespace audio
