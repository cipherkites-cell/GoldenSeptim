// Cloud District Hold'em - opponent AI. It never looks at other players' cards: only its own two, the board
// and what the others did. Each person has a style; 'cheap' mode is for the tables the player is not at.
#pragma once
#include "holdem_engine.h"

namespace holdem {

struct Style {
    float tight = 0.5f;    // 0 plays many hands .. 1 plays only good ones
    float aggr = 0.5f;     // 0 calls .. 1 bets and raises
    float bluff = 0.1f;    // how often it bets with nothing
    float station = 0.1f;  // 0 folds to bets .. 1 calls almost everything
    float skill = 0.5f;    // 0 random mistakes, few simulations .. 1 sharp, many simulations, reads raises
};

// Ready styles (people pick one and may adjust it)
inline Style StyleCareful()  { return {0.75f, 0.35f, 0.04f, 0.10f, 0.55f}; }
inline Style StyleLoose()    { return {0.25f, 0.40f, 0.12f, 0.40f, 0.40f}; }
inline Style StyleBluffer()  { return {0.45f, 0.75f, 0.40f, 0.10f, 0.55f}; }
inline Style StyleStation()  { return {0.30f, 0.15f, 0.04f, 0.85f, 0.35f}; }
inline Style StyleShark()    { return {0.58f, 0.62f, 0.18f, 0.08f, 0.90f}; }
inline Style StyleManiac()   { return {0.15f, 0.90f, 0.35f, 0.25f, 0.40f}; }

// Chen-like starting hand score (about -1 .. 20)
inline float PreflopScore(int c1, int c2) {
    int r1 = RankOf(c1), r2 = RankOf(c2);
    if (r1 < r2) std::swap(r1, r2);
    static const float hi[13] = {1, 1.5f, 2, 2.5f, 3, 3.5f, 4, 4.5f, 5, 6, 7, 8, 10};
    float s = hi[r1];
    if (r1 == r2) return (std::max)(5.0f, s * 2);
    if (SuitOf(c1) == SuitOf(c2)) s += 2;
    int gap = r1 - r2 - 1;
    static const float gapCost[5] = {0, 1, 2, 4, 5};
    s -= gap >= 4 ? 5 : gapCost[gap];
    if (gap <= 1 && r1 < 10) s += 1;
    return s;
}

// Who raised before the flop (a read the better players use)
inline void PreflopRaisers(const Table& t, bool* raised) {
    for (size_t i = 0; i < t.seats.size(); ++i) raised[i] = false;
    for (auto& e : t.events) {
        if (e.kind == evBoard) break;
        if (e.kind == evRaise || e.kind == evBet) raised[e.seat] = true;
    }
}

// 1.0.1: who bet or raised after the flop (a read: they rarely do it with nothing)
inline void PostflopBettors(const Table& t, bool* bet) {
    for (size_t i = 0; i < t.seats.size(); ++i) bet[i] = false;
    bool flop = false;
    for (auto& e : t.events) {
        if (e.kind == evBoard) flop = true;
        else if (flop && (e.kind == evRaise || e.kind == evBet) && e.seat >= 0) bet[e.seat] = true;
    }
}

// 1.0.1: "nothing" with this board: no pair or better and no four to a flush
inline bool NothingHere(const int* hole, const Table& t) {
    if (t.boardN < 3) return false;
    int c[7] = {hole[0], hole[1]}, n = 2;
    int suits[4] = {};
    ++suits[SuitOf(hole[0])]; ++suits[SuitOf(hole[1])];
    for (int k = 0; k < t.boardN; ++k) { c[n++] = t.board[k]; ++suits[SuitOf(t.board[k])]; }
    for (int x : suits) if (x >= 4) return false;
    return CategoryOf(Evaluate(c, n)) == kHighCard;
}

// Chance to win at showdown against the players still in, by simulation.
inline double Equity(const Table& t, int seat, int sims, float skill, Rng& rng) {
    const Seat& me = t.seats[seat];
    bool used[52] = {};
    used[me.hole[0]] = used[me.hole[1]] = true;
    for (int k = 0; k < t.boardN; ++k) used[t.board[k]] = true;
    int rest[52], nRest = 0;
    for (int c = 0; c < 52; ++c) if (!used[c]) rest[nRest++] = c;
    int opp[10], nOpp = 0;
    for (int i = 0; i < (int)t.seats.size(); ++i)
        if (i != seat && t.seats[i].inHand && !t.seats[i].folded) opp[nOpp++] = i;
    if (nOpp == 0) return 1.0;
    bool raised[16], betPost[16];
    PreflopRaisers(t, raised);
    PostflopBettors(t, betPost);
    double won = 0;
    int deck[52];
    for (int sim = 0; sim < sims; ++sim) {
        for (int k = 0; k < nRest; ++k) deck[k] = rest[k];
        int n = nRest, pos = 0;
        auto draw = [&]() {
            int j = pos + (int)rng.below((uint32_t)(n - pos));
            std::swap(deck[pos], deck[j]);
            return deck[pos++];
        };
        int oh[10][2];
        for (int o = 0; o < nOpp; ++o) {
            oh[o][0] = draw();
            oh[o][1] = draw();
            // a skilled player expects a preflop raiser to hold a real hand: redraw weak ones (a few tries)
            if (raised[opp[o]] && rng.unit() < skill) {
                for (int tries = 0; tries < 3 && PreflopScore(oh[o][0], oh[o][1]) < 7.0f; ++tries) {
                    // put the two cards back at the end of the unused part and draw again
                    pos -= 2;
                    oh[o][0] = draw();
                    oh[o][1] = draw();
                }
            }
            // 1.0.1: and someone who bet or raised after the flop to hold something (a pair or a flush draw at least) -
            // without this the people called big bets with any pair, as if the bettor had a random hand
            if (betPost[opp[o]] && rng.unit() < 0.35 + 0.6 * skill) {
                for (int tries = 0; tries < 4 && NothingHere(oh[o], t); ++tries) {
                    pos -= 2;
                    oh[o][0] = draw();
                    oh[o][1] = draw();
                }
            }
        }
        int b[5];
        for (int k = 0; k < t.boardN; ++k) b[k] = t.board[k];
        for (int k = t.boardN; k < 5; ++k) b[k] = draw();
        int c[7] = {me.hole[0], me.hole[1], b[0], b[1], b[2], b[3], b[4]};
        uint32_t mine = Evaluate(c, 7);
        int ties = 0;
        bool lost = false;
        for (int o = 0; o < nOpp && !lost; ++o) {
            int d[7] = {oh[o][0], oh[o][1], b[0], b[1], b[2], b[3], b[4]};
            uint32_t v = Evaluate(d, 7);
            if (v > mine) lost = true;
            else if (v == mine) ++ties;
        }
        if (!lost) won += 1.0 / (1 + ties);
    }
    return won / sims;
}

struct Decision {
    Action action;
    double equity = 0;   // for the log / lines ("I had you!")
    bool bluff = false;
};

inline Decision Decide(const Table& t, int seat, const Style& st, Rng& rng, bool cheap = false) {
    Decision d;
    const Seat& me = t.seats[seat];
    Legal L = t.GetLegal(seat);
    int bb = t.bigBlind;
    int nOpp = t.InHandCount() - 1;
    int pot = t.Pot();
    int sims = cheap ? 60 : 200 + (int)(800 * st.skill);
    double eq = Equity(t, seat, sims, st.skill, rng);
    d.equity = eq;
    double noisy = eq + (rng.unit() - 0.5) * 0.22 * (1.0 - st.skill);
    double fair = 1.0 / (nOpp + 1);
    double strength = noisy / fair;   // 1.0 = an average hand here
    double stackBB = (double)(me.stack + me.bet) / bb;
    bool pre = t.street == kPreflop;

    auto raiseTo = [&](double sizeChips) {
        int to = t.currentBet + (std::max)((int)sizeChips, (std::max)(t.minRaise, bb));
        int left = L.maxTo - to;
        if (left < pot / 3) to = L.maxTo;         // nearly all-in anyway: go all-in
        to = (std::max)(to, L.minTo);
        to = (std::min)(to, L.maxTo);
        return Action{kRaise, to};
    };
    auto passive = [&]() { return L.canCheck ? Action{kCheck, 0} : Action{kFold, 0}; };

    // short stack before the flop: all-in or out
    if (pre && stackBB <= 10.0) {
        double push = 0.95 + 0.35 * st.tight - 0.2 * st.aggr;
        if (t.currentBet > bb) push += 0.30 + 0.25 * st.skill - 0.20 * st.station;   // 1.0.1: calling a raise or an all-in needs more than pushing first
        if (strength > push && (L.canRaise || L.canCall)) d.action = L.canRaise ? Action{kRaise, L.maxTo} : Action{kCall, 0};
        else d.action = passive();
        return d;
    }

    double enter = pre ? 0.85 + 0.45 * st.tight : 0.0;
    double raiseAt = (pre ? 1.35 : 1.45) + 0.35 * st.tight - 0.40 * st.aggr;
    // 1.0.1: after the flop "how good" is measured against the field differently: equity/fair made a heads-up player
    // need ~80% to bet (they checked nearly everything one on one). Now: the share of the way from an average hand to a
    // sure win, the same scale for one opponent or four.
    const double edge = (noisy - fair) / (1.0 - fair + 1e-9);
    const double betEdge = 0.30 + 0.25 * st.tight - 0.30 * st.aggr;
    const bool   strongNow = pre ? strength > raiseAt : edge > betEdge;
    const bool   veryStrongNow = pre ? strength > raiseAt * 1.12 : edge > betEdge + 0.22;
    const bool   unopened = pre && t.currentBet <= bb;   // nobody raised yet (limpers maybe): an open raise, not a 3-bet
    // 1.0.1: the pot odds count only what this player can win: a big stack's all-in beyond our own stack is not ours to
    // win (before, a short stack facing a huge all-in saw a giant pot and called with anything)
    const int callAmt = (std::min)(L.toCall, me.stack);
    const int mineAfter = me.total + callAmt;
    int winnable = 0;
    for (size_t i = 0; i < t.seats.size(); ++i)
        winnable += (int)i == seat ? me.total : (std::min)(t.seats[i].total, mineAfter);
    double potOdds = callAmt > 0 ? (double)callAmt / (winnable + callAmt) : 0.0;
    double need = potOdds * (1.0 - 0.40 * st.station) + 0.02 * st.tight;

    if (L.canCheck) {
        if (L.canRaise && strongNow && rng.unit() < 0.50 + 0.45 * st.aggr) {
            double size = pre ? bb * (2.0 + rng.unit()) + bb * (std::max)(0, nOpp - 1)
                              : pot * (0.45 + 0.5 * st.aggr * rng.unit() + 0.4 * (std::max)(0.0, edge - betEdge));
            d.action = raiseTo(size);
        } else if (!pre && L.canRaise && nOpp <= 2 && rng.unit() < st.bluff * 0.35) {
            d.action = raiseTo(pot * (0.4 + 0.3 * rng.unit()));
            d.bluff = true;
        } else d.action = Action{kCheck, 0};
        return d;
    }

    // facing a bet
    bool tooWeakToEnter = pre && strength < enter && L.toCall > bb / 2;
    const bool openRaise = unopened && L.canRaise && strength > raiseAt - 0.15 && rng.unit() < 0.55 + 0.40 * st.aggr;   // 1.0.1: open raises
    if (openRaise || (L.canRaise && veryStrongNow && rng.unit() < 0.35 + 0.50 * st.aggr)) {
        double size = openRaise ? bb * (2.0 + rng.unit()) + bb * (std::max)(0, nOpp - 2) * 0.5
                    : pre ? (t.currentBet * (2.2 + rng.unit())) - t.currentBet
                          : (pot + L.toCall) * (0.55 + 0.45 * st.aggr * rng.unit());
        d.action = raiseTo(size);
    } else if (!tooWeakToEnter && noisy >= need) {
        d.action = Action{kCall, 0};
    } else if (!pre && L.canRaise && nOpp == 1 && rng.unit() < st.bluff * 0.08) {
        d.action = raiseTo((pot + L.toCall) * 0.7);
        d.bluff = true;
    } else if (pre && L.toCall <= bb / 2 && strength > enter * 0.8) {
        d.action = Action{kCall, 0};   // small blind completes with a fair hand
    } else {
        d.action = Action{kFold, 0};
    }
    return d;
}

}  // namespace holdem
