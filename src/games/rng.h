#pragma once
// Casino games core: pure C++ (no Skyrim/CommonLib), so every rule can be compiled and tested on its own.
// One RNG for all games. Seeded once from std::random_device; tests pass a fixed seed.
#include <cstdint>
#include <random>

namespace casino {
class Rng {
public:
    explicit Rng(std::uint64_t seed = std::random_device{}()) : eng_(seed) {}
    int range(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(eng_); }      // inclusive
    double unit() { return std::uniform_real_distribution<double>(0.0, 1.0)(eng_); }
    bool chance(double p) { return unit() < p; }
    std::mt19937_64& engine() { return eng_; }
private:
    std::mt19937_64 eng_;
};
}  // namespace casino
