#pragma once
// Liar's Dice: 2-5 players, 5 dice each under a cup. Bid "count x face"; the next player raises or calls "Liar!".
// Ones are NOT wild (simple rules, easy to read on the panel).
#include <algorithm>
#include <cmath>
#include <vector>
#include "rng.h"

namespace casino::liars {
struct Bid { int count = 0; int face = 0; };            // face 1..6; count 0 = no bid yet
// A raise: more dice, or the same count with a higher face
inline bool IsRaise(const Bid& next, const Bid& cur) {
    if (next.face < 1 || next.face > 6 || next.count < 1) return false;
    return next.count > cur.count || (next.count == cur.count && next.face > cur.face);
}
inline int CountFace(const std::vector<std::vector<int>>& cups, int face) {
    int n = 0;
    for (auto& c : cups) n += static_cast<int>(std::count(c.begin(), c.end(), face));
    return n;
}
// P(at least k successes in n tries, p each)
inline double AtLeast(int k, int n, double p) {
    if (k <= 0) return 1.0;
    if (k > n) return 0.0;
    double s = 0.0;
    for (int i = k; i <= n; ++i) {
        double c = std::exp(std::lgamma(n + 1.0) - std::lgamma(i + 1.0) - std::lgamma(n - i + 1.0));
        s += c * std::pow(p, i) * std::pow(1 - p, n - i);
    }
    return s;
}
// The chance a bid is true, seen by one player (own dice known, others unknown)
inline double BidTrue(const Bid& b, const std::vector<int>& own, int otherDice) {
    int mine = static_cast<int>(std::count(own.begin(), own.end(), b.face));
    return AtLeast(b.count - mine, otherDice, 1.0 / 6.0);
}
struct Decision { bool callLiar = false; Bid bid; };
// NPC turn. bluff 0..0.3: how often they make a bid they do not believe in.
// 0.1.33 (his test: "Liar's Dice needs serious fixing ... game logic"): the old AI always took the most likely raise, so
// every opening was "one 2" and the bids crept up by one face at a time for many turns. Now a player bids like a person:
//  - calls "Liar!" when the bid looks false to him (under 35% from what he sees; a bluffer sometimes doesn't),
//  - else raises to the HIGHEST bid he still believes (60%+), preferring faces he holds; the opening bid is about the
//    number of dice of his best face he can expect on the whole table, minus one,
//  - with nothing he believes left, the smallest raise (a bluff) when the current bid is likely, else he calls.
inline Decision NpcTurn(const Bid& cur, const std::vector<int>& own, int otherDice, double bluff, Rng& rng) {
    const int total = static_cast<int>(own.size()) + otherDice;
    if (cur.count > 0 && BidTrue(cur, own, otherDice) < 0.35 && !rng.chance(bluff * 0.5)) return {true, {}};
    const double want = rng.chance(bluff) ? 0.40 : 0.60;      // how sure he wants to be
    Decision best{false, {}}; double bestScore = -1.0;
    for (int count = (std::max)(1, cur.count); count <= total; ++count)
        for (int face = 1; face <= 6; ++face) {
            Bid b{count, face};
            if (!IsRaise(b, cur)) continue;
            const double p = BidTrue(b, own, otherDice);
            if (p < want) continue;
            const int mine = static_cast<int>(std::count(own.begin(), own.end(), face));
            // higher bids first (pressure), then the faces he holds; a little noise so two players are not alike
            const double score = count * 10.0 + mine * 3.0 + p + rng.unit() * 2.0;
            if (score > bestScore) { bestScore = score; best.bid = b; }
        }
    if (best.bid.count > 0) {
        // not always the very highest: step down 0-2 counts sometimes (but still a raise)
        const int back = cur.count > 0 ? 0 : static_cast<int>(rng.unit() * 2.0);
        Bid b{ (std::max)(1, best.bid.count - back), best.bid.face };
        if (IsRaise(b, cur)) best.bid = b;
        return best;
    }
    // nothing he believes: the smallest raise if the current bid is still likely (a bluff), else "Liar!"
    if (cur.count > 0 && BidTrue(cur, own, otherDice) < 0.5) return {true, {}};
    Bid least = cur.count <= 0 ? Bid{1, 1} : cur.face < 6 ? Bid{cur.count, cur.face + 1} : Bid{cur.count + 1, 1};
    if (least.count > total) return {true, {}};
    return {false, least};   // ("small" is a macro in the Windows headers)
}
// Settle a call: true = the bid was right (the caller loses a die), false = the bidder loses a die
inline bool BidWasRight(const Bid& b, const std::vector<std::vector<int>>& cups) { return CountFace(cups, b.face) >= b.count; }
}  // namespace casino::liars
