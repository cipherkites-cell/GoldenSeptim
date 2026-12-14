#pragma once
// Dwemer one-armed bandit: 3 reels x 20 stops. Since 0.1.14 the result comes from hidden odds per win (PullWithOdds);
// the old strip-only Pull (94.13%) stays for the tests.
#include <array>
#include <string_view>
#include <vector>
#include "rng.h"

namespace casino::slots {
enum class Sym : std::uint8_t { Septim, Dragon, Crown, Sweetroll, Nirnroot, Skull };
inline constexpr std::string_view kNames[] = {"Septim", "Dragon", "Crown", "Sweetroll", "Nirnroot", "Skull"};

// The reel strip (the same on all 3 reels). Order matters only for the look of the spin: rare symbols are spread out.
inline constexpr std::array<Sym, 20> kStrip = {
    Sym::Skull, Sym::Sweetroll, Sym::Crown, Sym::Nirnroot, Sym::Skull, Sym::Dragon, Sym::Sweetroll, Sym::Skull,
    Sym::Nirnroot, Sym::Crown, Sym::Septim, Sym::Skull, Sym::Sweetroll, Sym::Nirnroot, Sym::Skull, Sym::Crown,
    Sym::Dragon, Sym::Sweetroll, Sym::Skull, Sym::Nirnroot};

struct Spin {
    std::array<int, 3> stop{};          // index into kStrip per reel (the model's reel turns to this stop)
    std::array<Sym, 3> sym{};
    int multiplier = 0;                 // win = bet * multiplier (0 = lost)
};

// Pay table (x bet). 0.1.14 (his wish): x1000 / x100 / x50 / x20 / x5 for the three-alike wins (were 300 / 80 / 30 / 15 / 2).
inline int Pays(const std::array<Sym, 3>& s) {
    if (s[0] == s[1] && s[1] == s[2]) {
        switch (s[0]) {
        case Sym::Septim: return 1000;
        case Sym::Dragon: return 100;
        case Sym::Crown: return 50;
        case Sym::Sweetroll: return 20;
        case Sym::Nirnroot: return 20;
        case Sym::Skull: return 5;
        }
    }
    int septims = 0;
    for (auto v : s) septims += v == Sym::Septim;
    if (septims == 2) return 10;
    if (septims == 1) return 2;
    if (s[0] == s[1] && s[0] != Sym::Skull) return 1;     // first two reels match: the bet back
    return 0;
}

inline Spin Pull(Rng& rng) {
    Spin r;
    for (int i = 0; i < 3; ++i) {
        r.stop[i] = rng.range(0, static_cast<int>(kStrip.size()) - 1);
        r.sym[i] = kStrip[r.stop[i]];
    }
    r.multiplier = Pays(r.sym);
    return r;
}

// ---- 0.1.14 (his request): a hidden chance per win. Each pull rolls one number; it decides the outcome by the odds
// below ("1 in N"), then the reels are stopped on a combination that shows that outcome. The printed win tables
// (what each win pays) stay the same; only how often each win comes is set here (and in GoldenSeptim.ini).
enum class Outcome : std::uint8_t { Lose, BetBack, OneTop, ThreeLow, TwoTop, ThreeFifth, ThreeFourth, ThreeThird, ThreeSecond, Jackpot, kCount };
inline constexpr int kOutcomes = static_cast<int>(Outcome::kCount);
inline constexpr std::string_view kOutcomeKeys[kOutcomes] = {   // GoldenSeptim.ini: Slot<key>=N (1 in N pulls)
    "", "BetBack", "OneTop", "ThreeLow", "TwoTop", "ThreeFifth", "ThreeFourth", "ThreeThird", "ThreeSecond", "Jackpot"};
// defaults - 0.1.43 (his rule: fair): return to player 100% (was 112%), something back on about 1 pull in 3, the
// jackpot (x1000) once in 10,000 pulls (the Grand Jackpot of extras.cpp is off).
// 1.04 (his numbers after a player review: "the bigger wins come too rarely"): return to player 112.4%, something back on
// about 1 pull in 3.2 - three crowns 1 in 500 (was 600), three dragons 1 in 750 (was 1250)
inline constexpr std::array<double, kOutcomes> kDefaultOneIn = {0, 5, 15, 50, 110, 150, 150, 500, 750, 10000};

// which outcome a combination shows (the same order of rules as Pays)
inline Outcome OutcomeOf(const std::array<Sym, 3>& s) {
    if (s[0] == s[1] && s[1] == s[2]) {
        switch (s[0]) {
        case Sym::Septim: return Outcome::Jackpot;
        case Sym::Dragon: return Outcome::ThreeSecond;
        case Sym::Crown: return Outcome::ThreeThird;
        case Sym::Sweetroll: return Outcome::ThreeFourth;
        case Sym::Nirnroot: return Outcome::ThreeFifth;
        case Sym::Skull: return Outcome::ThreeLow;
        }
    }
    int septims = 0;
    for (auto v : s) septims += v == Sym::Septim;
    if (septims == 2) return Outcome::TwoTop;
    if (septims == 1) return Outcome::OneTop;
    if (s[0] == s[1] && s[0] != Sym::Skull) return Outcome::BetBack;
    return Outcome::Lose;
}

// every stop combination, sorted by the outcome it shows (built once)
inline const std::array<std::vector<std::array<int, 3>>, kOutcomes>& CombosByOutcome() {
    static const auto table = [] {
        std::array<std::vector<std::array<int, 3>>, kOutcomes> t;
        const int n = static_cast<int>(kStrip.size());
        for (int a = 0; a < n; ++a) for (int b = 0; b < n; ++b) for (int c = 0; c < n; ++c)
            t[static_cast<int>(OutcomeOf({kStrip[a], kStrip[b], kStrip[c]}))].push_back({a, b, c});
        return t;
    }();
    return table;
}

// the chance of each outcome (index = Outcome) from "1 in N" (0 or less = never)
inline std::array<double, kOutcomes> Chances(const std::array<double, kOutcomes>& a_oneIn) {
    std::array<double, kOutcomes> p{};
    double sum = 0;
    for (int i = 1; i < kOutcomes; ++i) { p[i] = a_oneIn[i] > 0 ? 1.0 / a_oneIn[i] : 0.0; sum += p[i]; }
    if (sum > 1.0) for (int i = 1; i < kOutcomes; ++i) p[i] /= sum;   // (odds that add up to more than every pull)
    p[0] = 1.0 - (sum > 1.0 ? 1.0 : sum);
    return p;
}

inline Spin PullWithOdds(Rng& rng, const std::array<double, kOutcomes>& a_oneIn) {
    const auto p = Chances(a_oneIn);
    double roll = rng.unit();   // the one hidden number
    int out = 0;
    for (int i = kOutcomes - 1; i >= 1; --i) {   // the rarest first
        if (roll < p[i]) { out = i; break; }
        roll -= p[i];
    }
    const auto& list = CombosByOutcome()[out];
    Spin r;
    r.stop = list[rng.range(0, static_cast<int>(list.size()) - 1)];
    for (int i = 0; i < 3; ++i) r.sym[i] = kStrip[r.stop[i]];
    r.multiplier = Pays(r.sym);
    return r;
}

// return to player of a set of odds (what each outcome pays x how often)
inline double ReturnWithOdds(const std::array<double, kOutcomes>& a_oneIn) {
    const auto p = Chances(a_oneIn);
    double rtp = 0;
    for (int i = 1; i < kOutcomes; ++i) {
        const auto& c = CombosByOutcome()[i][0];
        rtp += p[i] * Pays({kStrip[c[0]], kStrip[c[1]], kStrip[c[2]]});
    }
    return rtp;
}

// Exact return to player (sum over all 8000 stop combinations)
inline double ReturnToPlayer() {
    long long total = 0;
    for (auto a : kStrip) for (auto b : kStrip) for (auto c : kStrip) total += Pays({a, b, c});
    return static_cast<double>(total) / (20.0 * 20.0 * 20.0);
}
}  // namespace casino::slots
