#pragma once
// Fight Club and Tournament Arena: ratings (Elo), betting odds, tournament brackets.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include "rng.h"

namespace casino::fights {
inline constexpr double kStartRating = 1000.0;
inline constexpr double kK = 32.0;          // rating change speed
inline constexpr double kMargin = 0.05;     // the bookie keeps 5% (1.04: was 7%)

struct Fighter {
    std::string name;
    double rating = kStartRating;
    int wins = 0, losses = 0;
    bool fist = true, sword = true;         // which tournaments they enter
    int streak = 0;                         // 0.1.42: + wins in a row / - losses in a row (the form on the bookie's card)
};
inline void Streak(Fighter& f, bool a_won) { f.streak = a_won ? (f.streak > 0 ? f.streak + 1 : 1) : (f.streak < 0 ? f.streak - 1 : -1); }

inline double WinChance(double ra, double rb) { return 1.0 / (1.0 + std::pow(10.0, (rb - ra) / 400.0)); }
// Decimal odds shown at the bookie: a winning bet returns stake * odds (stake included). Never below 1.05.
inline double Odds(double p) { return (std::max)(1.05, (1.0 - kMargin) / (std::max)(p, 0.01)); }
inline void Record(Fighter& w, Fighter& l) {
    double e = WinChance(w.rating, l.rating);
    w.rating += kK * (1.0 - e);
    l.rating -= kK * (1.0 - e);
    ++w.wins; ++l.losses;
    Streak(w, true); Streak(l, false);   // 0.1.42
}
// Who wins a fight between NPCs (the player's own fights are real combat, not rolled)
inline bool RollFirstWins(const Fighter& a, const Fighter& b, Rng& rng) { return rng.chance(WinChance(a.rating, b.rating)); }

// 8-fighter single elimination. seeds: indexes into a fighter list, in bracket order (0v1, 2v3, 4v5, 6v7)
struct Bracket {
    std::array<int, 8> seeds{};
    // Seed by rating: 1v8, 4v5, 2v7, 3v6 (the best two can only meet in the final)
    static Bracket ByRating(const std::vector<Fighter>& f, std::vector<int> entrants) {
        std::sort(entrants.begin(), entrants.end(), [&](int a, int b) { return f[a].rating > f[b].rating; });
        entrants.resize(8);
        Bracket br;
        const int order[8] = {0, 7, 3, 4, 1, 6, 2, 5};
        for (int i = 0; i < 8; ++i) br.seeds[i] = entrants[order[i]];
        return br;
    }
};
// Chance of each entrant winning the whole tournament (10,000 simulated brackets) -> outright odds
inline std::array<double, 8> OutrightChances(const std::vector<Fighter>& f, const Bracket& br, Rng& rng, int sims = 10000) {
    std::array<double, 8> wins{};
    for (int s = 0; s < sims; ++s) {
        std::vector<int> round(br.seeds.begin(), br.seeds.end());
        std::vector<int> slot = {0, 1, 2, 3, 4, 5, 6, 7};
        while (round.size() > 1) {
            std::vector<int> next, nslot;
            for (size_t i = 0; i < round.size(); i += 2) {
                bool first = RollFirstWins(f[round[i]], f[round[i + 1]], rng);
                next.push_back(first ? round[i] : round[i + 1]);
                nslot.push_back(first ? slot[i] : slot[i + 1]);
            }
            round.swap(next); slot.swap(nslot);
        }
        wins[slot[0]] += 1.0;
    }
    for (auto& w : wins) w /= sims;
    return wins;
}
// Prize money: entry fees + the house's 500; 60% winner, 30% runner-up, 5% to each losing semi-finalist
struct Prizes { int first, second, semi; };
inline Prizes PrizePot(int entrants, int fee = 100, int house = 500) {
    int pot = entrants * fee + house;
    return {pot * 60 / 100, pot * 30 / 100, pot * 5 / 100};
}
}  // namespace casino::fights
