#pragma once
// Wheel of the Divines: single-zero roulette. 0 = Akatosh (green). House edge 1/37 = 2.70% on every bet.
#include <algorithm>
#include <array>
#include <vector>
#include "rng.h"

namespace casino::roulette {
enum class Color : std::uint8_t { Green, Red, Black };
inline constexpr std::array<int, 18> kRed = {1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36};
inline Color ColorOf(int n) {
    if (n == 0) return Color::Green;
    return std::find(kRed.begin(), kRed.end(), n) != kRed.end() ? Color::Red : Color::Black;
}
// Wheel order (European), for the spin animation: the pocket's angle = index * 360/37
inline constexpr std::array<int, 37> kWheel = {0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10,
                                               5, 24, 16, 33, 1, 20, 14, 31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26};
// The Divine shown on a pocket (Akatosh on 0; the other eight in turn) - for the panel text
inline constexpr const char* kDivines[] = {"Akatosh", "Arkay", "Dibella", "Julianos", "Kynareth", "Mara", "Stendarr", "Talos", "Zenithar"};
inline const char* DivineOf(int n) { return n == 0 ? kDivines[0] : kDivines[1 + (n - 1) % 8]; }

enum class BetKind : std::uint8_t { Straight, Split, Street, Corner, Line, Dozen, Column, Red, Black, Odd, Even, Low, High };
struct Bet {
    BetKind kind;
    std::vector<int> numbers;   // the numbers covered (filled by the Make* helpers)
    int stake = 0;
};
inline int PayoutRatio(BetKind k) {   // "pays N to 1"
    switch (k) {
    case BetKind::Straight: return 35;
    case BetKind::Split: return 17;
    case BetKind::Street: return 11;
    case BetKind::Corner: return 8;
    case BetKind::Line: return 5;
    case BetKind::Dozen: case BetKind::Column: return 2;
    default: return 1;
    }
}
inline Bet MakeStraight(int n, int stake) { return {BetKind::Straight, {n}, stake}; }
inline Bet MakeDozen(int d /*1..3*/, int stake) {
    Bet b{BetKind::Dozen, {}, stake};
    for (int n = (d - 1) * 12 + 1; n <= d * 12; ++n) b.numbers.push_back(n);
    return b;
}
inline Bet MakeColumn(int c /*1..3*/, int stake) {
    Bet b{BetKind::Column, {}, stake};
    for (int n = c; n <= 36; n += 3) b.numbers.push_back(n);
    return b;
}
inline Bet MakeOutside(BetKind k, int stake) {
    Bet b{k, {}, stake};
    for (int n = 1; n <= 36; ++n) {
        bool in = (k == BetKind::Red && ColorOf(n) == Color::Red) || (k == BetKind::Black && ColorOf(n) == Color::Black) ||
                  (k == BetKind::Odd && n % 2 == 1) || (k == BetKind::Even && n % 2 == 0) || (k == BetKind::Low && n <= 18) ||
                  (k == BetKind::High && n >= 19);
        if (in) b.numbers.push_back(n);
    }
    return b;
}
// The amount returned to the player for a bet (stake + win, or 0)
inline int Settle(const Bet& b, int pocket) {
    bool hit = std::find(b.numbers.begin(), b.numbers.end(), pocket) != b.numbers.end();
    return hit ? b.stake * (PayoutRatio(b.kind) + 1) : 0;
}
inline int Spin(Rng& rng) { return rng.range(0, 36); }
}  // namespace casino::roulette
