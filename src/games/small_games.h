#pragma once
// The quick games at the bar and the cashier, the drinking contest and the mudcrab race.
#include <algorithm>
#include <array>
#include <numeric>
#include <vector>
#include "rng.h"

namespace casino::quick {
// Coin toss with the barkeep: call heads (0) or tails (1). 1 in 50 the coin lands on its edge: the house wins.
struct Toss { int side; bool edge; int payout; };
inline Toss CoinToss(int call, int stake, Rng& rng) {
    if (rng.range(1, 50) == 1) return {-1, true, 0};
    int side = rng.range(0, 1);
    return {side, false, side == call ? stake * 2 : 0};
}
// High card: one card each (2..14, ace high). Ties go to the house.
struct HighCard { int player, house, payout; };
inline HighCard DrawHighCard(int stake, Rng& rng) {
    int p = rng.range(2, 14), h = rng.range(2, 14);
    return {p, h, p > h ? stake * 2 : 0};
}

// Drinking contest. Each round every drinker who is still in drinks; NPCs roll to stay in.
struct Drinker { int stamina = 100; bool nordOrOrc = false; int drunk = 0; bool out = false; bool player = false; };
inline constexpr int kPassOut = 8;
inline double StayChance(const Drinker& d, int round) {
    double c = 0.97 - 0.07 * round + (d.nordOrOrc ? 0.06 : 0.0) + (d.stamina - 100) * 0.001;
    return std::clamp(c, 0.05, 0.99);
}
// One round: NPCs roll; the player only gains a drunk level (the DLL drains stamina and wobbles the screen)
inline void DrinkRound(std::vector<Drinker>& t, int round, Rng& rng) {
    for (auto& d : t) {
        if (d.out) continue;
        ++d.drunk;
        if (d.player) { if (d.drunk >= kPassOut) d.out = true; }
        else if (!rng.chance(StayChance(d, round))) d.out = true;
    }
}
inline int StillIn(const std::vector<Drinker>& t) { return static_cast<int>(std::count_if(t.begin(), t.end(), [](auto& d) { return !d.out; })); }

// Mudcrab race: 4 crabs, the finish order is rolled first, then the DLL moves the crabs toward that order.
// A winning crab bet returns 3.6x the stake (fair would be 4x): the house keeps 10%.
inline constexpr double kCrabOdds = 3.6;
inline std::array<int, 4> CrabRace(Rng& rng) {
    std::array<int, 4> order{0, 1, 2, 3};
    std::shuffle(order.begin(), order.end(), rng.engine());
    return order;                                       // order[0] wins
}
// The crabs' moves for the show: per step, how far each crab moves (finishers in the rolled order)
inline std::vector<std::array<float, 4>> CrabSteps(const std::array<int, 4>& order, float lane, int steps, Rng& rng) {
    std::array<float, 4> total{};
    for (int place = 0; place < 4; ++place) total[order[place]] = lane * (1.0f - 0.06f * place);   // at the end of the show
    std::vector<std::array<float, 4>> out(steps);
    for (int c = 0; c < 4; ++c) {
        std::vector<float> w(steps);
        for (auto& x : w) x = 0.4f + static_cast<float>(rng.unit());                                  // bursts
        float sum = std::accumulate(w.begin(), w.end(), 0.0f);
        for (int s = 0; s < steps; ++s) out[s][c] = total[c] * w[s] / sum;
    }
    return out;
}

// Weekly lottery: 3 numbers out of 1..20 per ticket
struct Ticket { std::array<int, 3> n; };
inline std::array<int, 3> Draw(Rng& rng) {
    std::vector<int> pool(20);
    std::iota(pool.begin(), pool.end(), 1);
    std::shuffle(pool.begin(), pool.end(), rng.engine());
    std::array<int, 3> d{pool[0], pool[1], pool[2]};
    std::sort(d.begin(), d.end());
    return d;
}
inline int Matches(const Ticket& t, const std::array<int, 3>& d) {
    int m = 0;
    for (int x : t.n) m += std::find(d.begin(), d.end(), x) != d.end();
    return m;
}
// 3 matches share 70% of the pot, 2 matches share 30% (paid by the DLL); 1 or 0: nothing
}  // namespace casino::quick
