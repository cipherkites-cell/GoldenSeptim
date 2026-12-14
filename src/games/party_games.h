#pragma once
// The games he picked on 2026-12-05: Kynareth's Wheel, the mead mug slide, the sweetroll eating contest, the
// free-for-all brawl, moving targets; plus membership levels and the moneylender.
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>
#include "fights.h"
#include "rng.h"

namespace casino::party {
// ---------------------------------------------------------------- Kynareth's Wheel (a big upright money wheel)
// 54 segments. Bet on a symbol; if the wheel stops on it, it pays N to 1. Every bet returns 92.6-96.3%.
enum class WSym : std::uint8_t { Septim, Sweetroll, Mead, Crown, Dragon, Kynareth };
inline constexpr std::string_view kWheelNames[] = {"Septim", "Sweetroll", "Mead", "Crown", "Dragon", "Kynareth"};
inline constexpr int kWheelPays[] = {1, 2, 9, 12, 24, 49};             // "N to 1"
inline constexpr int kWheelCount[] = {25, 17, 5, 4, 2, 1};
// The segment order on the wheel (the model must use it): segment 0 at the top under the pointer, then clockwise
// as you face the wheel. Each segment is 360/54 = 6.67 degrees.
using enum WSym;
inline constexpr std::array<WSym, 54> kWheel = {
    Kynareth, Septim, Sweetroll, Mead, Septim, Sweetroll, Septim, Crown, Sweetroll, Septim, Septim, Sweetroll, Septim, Septim,
    Dragon, Mead, Sweetroll, Septim, Sweetroll, Septim, Crown, Sweetroll, Septim, Septim, Sweetroll, Mead, Septim, Sweetroll,
    Septim, Septim, Sweetroll, Septim, Septim, Sweetroll, Crown, Septim, Mead, Sweetroll, Septim, Septim, Dragon, Sweetroll,
    Septim, Sweetroll, Septim, Septim, Sweetroll, Crown, Mead, Sweetroll, Septim, Septim, Septim, Sweetroll};
inline int SpinWheel(Rng& rng) { return rng.range(0, 53); }                     // the segment; the DLL turns the wheel to it
inline int WheelReturn(WSym bet, int segment, int stake) {                      // stake + win, or 0
    return kWheel[segment] == bet ? stake * (kWheelPays[static_cast<int>(bet)] + 1) : 0;
}

// ---------------------------------------------------------------- Mead mug slide (floor 3 bar, a contest for a pot)
// A power marker sweeps up and down; the player stops it. The mug slides power * kSlideReach units (+-3% luck).
// Zones from the start line: 500-560 Copper (1 point), 560-600 Silver (3), 600-640 Gold (5); past 640 it falls off
// the end of the bar (0, and the mug breaks); short of 500: 0. 3 slides each; the best total takes the pot
// (the barkeep keeps 10%).
inline constexpr float kSlideReach = 680.0f, kBarEnd = 640.0f;
inline float SlideDistance(float power, Rng& rng) { return power * kSlideReach * static_cast<float>(0.97 + 0.06 * rng.unit()); }
inline int SlidePoints(float d) {
    if (d > kBarEnd) return 0;
    if (d >= 600) return 5;
    if (d >= 560) return 3;
    if (d >= 500) return 1;
    return 0;
}
// An NPC's slide: they aim for the Gold zone; their hand shakes less with a higher skill (0..100) and more when drunk
// 0.1.39 (his test: "the NPCs had all 0-1"): they aimed at 620 (the gold zone's far half) with a shaky hand - a third of
// their slides flew off the end. Now: the gold zone's near middle (605), a steadier hand
inline float NpcSlidePower(int skill, int drunk, Rng& rng) {
    float sigma = 0.045f - 0.0003f * static_cast<float>(skill) + 0.008f * static_cast<float>(drunk);
    // Box-Muller
    double u1 = (std::max)(1e-9, rng.unit()), u2 = rng.unit();
    float g = static_cast<float>(std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307 * u2));
    return 605.0f / kSlideReach + g * sigma;
}

// ---------------------------------------------------------------- Sweetroll eating contest (floor 3, pot)
// 60 seconds. Each sweetroll takes 3 bites. A bite: press Activate while the marker is in the green band.
// A miss = a cough: 2 seconds lost. Most sweetrolls eaten wins; a tie goes to whoever finished their last roll first.
inline constexpr float kContestSeconds = 60.0f, kCoughSeconds = 2.0f;
inline constexpr int kBitesPerRoll = 3;
// The green band gets narrower with each roll eaten (you get full): width as a fraction of the marker's sweep
inline float GreenBand(int rollsEaten) { return (std::max)(0.08f, 0.30f - 0.02f * static_cast<float>(rollsEaten)); }
// An NPC eater: sweetrolls eaten in 60 s, from their size (heavy build) and luck
inline int NpcRolls(float weight01, Rng& rng) {
    float rate = 0.18f + 0.10f * weight01;      // rolls per second (a good player with clean bites: about 15 in 60 s)
    return static_cast<int>(kContestSeconds * rate * static_cast<float>(0.85 + 0.3 * rng.unit()));
}

// ---------------------------------------------------------------- Free-for-all brawl (floor 2 fist ring, bets)
// 4 guests fight until one stands. The fight is real combat; the odds come from their ratings.
// Chance to win, by simulating random pair fights until one is left (10,000 times); the bookie keeps 10%.
inline std::array<double, 4> BrawlChances(const std::array<double, 4>& rating, Rng& rng, int sims = 10000) {
    std::array<double, 4> w{};
    for (int s = 0; s < sims; ++s) {
        std::vector<int> in = {0, 1, 2, 3};
        while (in.size() > 1) {
            int a = rng.range(0, static_cast<int>(in.size()) - 1), b = rng.range(0, static_cast<int>(in.size()) - 2);
            if (b >= a) ++b;
            bool aWins = rng.chance(fights::WinChance(rating[in[a]], rating[in[b]]));
            in.erase(in.begin() + (aWins ? b : a));
        }
        w[in[0]] += 1.0;
    }
    for (auto& x : w) x /= sims;
    return w;
}
inline double BrawlOdds(double p) { return (std::max)(1.05, 0.90 / (std::max)(p, 0.01)); }

// ---------------------------------------------------------------- Moving targets (Shooting Hall)
// A target slides along a rail: x(t) = A * sin(2 pi t / period). Faster rounds score double.
struct MovingTarget { float amplitude = 220.0f; float period = 6.0f; };
inline float TargetOffset(const MovingTarget& m, float t) { return m.amplitude * std::sin(6.2831853f * t / m.period); }
inline int MovingScore(int pointsOnFace, const MovingTarget& m) { return m.period <= 4.0f ? pointsOnFace * 2 : pointsOnFace; }

// ---------------------------------------------------------------- Membership levels
// 1 point per 10 gold bet (any game). Copper: everyone. Silver at 2,000 points, Gold at 10,000.
enum class Level : std::uint8_t { Copper, Silver, Gold };
inline Level LevelFor(long long points) { return points >= 10000 ? Level::Gold : points >= 2000 ? Level::Silver : Level::Copper; }
struct Perks { int maxBetTable; bool vipFloor; bool freeDrinks; int weeklyCashbackPct; int maxLoan; };
inline Perks PerksFor(Level l) {
    switch (l) {
    case Level::Gold: return {20000, true, true, 5, 5000};
    case Level::Silver: return {5000, true, true, 0, 1000};
    default: return {500, false, false, 0, 500};
    }
}

// ---------------------------------------------------------------- The moneylender
// One loan at a time, up to the level's limit. 20% interest per week (7 game days), due after 14 days.
// After that the debt grows 10% a week more and his enforcers start looking for you.
struct Loan { int principal = 0; float dayTaken = 0; };
inline int Owed(const Loan& l, float today) {
    if (l.principal <= 0) return 0;
    float days = (std::max)(0.0f, today - l.dayTaken);
    int weeks = static_cast<int>(days / 7.0f);
    double f = 1.0;
    for (int w = 0; w < weeks; ++w) f *= (w < 2 ? 1.20 : 1.30);                // 20%/week, 30%/week once overdue
    return static_cast<int>(std::ceil(l.principal * f));
}
inline bool Overdue(const Loan& l, float today) { return l.principal > 0 && today - l.dayTaken > 14.0f; }
}  // namespace casino::party
