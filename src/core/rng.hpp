// Small, fast, seedable random number generator (xoshiro256**).
// Kept engine-independent so the rules, tests and simulator share it.
#pragma once
#include <cstdint>

namespace fc {

class Rng {
public:
    explicit Rng(uint64_t seed = 0x52CA5D5u) { reseed(seed); }

    void reseed(uint64_t seed) {
        // SplitMix64 expands one seed into the four state words.
        for (auto& w : s_) {
            seed += 0x9E3779B97F4A7C15ull;
            uint64_t z = seed;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            w = z ^ (z >> 31);
        }
    }

    uint64_t next() {
        const uint64_t result = rotl(s_[1] * 5, 7) * 9;
        const uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }

    // Uniform double in [0, 1).
    double uniform() { return static_cast<double>(next() >> 11) * 0x1.0p-53; }

    // Uniform integer in [0, n). n must be > 0.
    int below(int n) { return static_cast<int>(uniform() * n); }

    bool chance(double p) { return uniform() < p; }

    // Uniform float in [a, b).
    float range(float a, float b) { return a + static_cast<float>(uniform()) * (b - a); }

private:
    static uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    uint64_t s_[4];
};

} // namespace fc
