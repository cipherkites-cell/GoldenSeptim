// Cloud District Hold'em - No-Limit Texas Hold'em rules engine (header only, no game code).
// Cards 0..51: rank = c / 4 (0 = two .. 12 = ace), suit = c % 4 (swords, shields, dragons, septims).
// MSVC note: (std::min) / (std::max) in parentheses because of the windows.h macros.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace holdem {

// ---------------------------------------------------------------- random numbers (seeded, same on every PC)
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 1) : s(seed) {}
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t below(uint32_t n) { return (uint32_t)(((next() >> 32) * (uint64_t)n) >> 32); }
    double unit() { return (double)(next() >> 11) * (1.0 / 9007199254740992.0); }
};

inline int RankOf(int c) { return c >> 2; }
inline int SuitOf(int c) { return c & 3; }

// ---------------------------------------------------------------- hand value
// value = category << 20 | five ranks, 4 bits each (higher value = better hand)
enum Category { kHighCard, kPair, kTwoPair, kTrips, kStraight, kFlush, kFullHouse, kQuads, kStraightFlush };

inline uint32_t MakeValue(int cat, int a = 0, int b = 0, int c = 0, int d = 0, int e = 0) {
    return ((uint32_t)cat << 20) | ((uint32_t)a << 16) | ((uint32_t)b << 12) | ((uint32_t)c << 8) | ((uint32_t)d << 4) | (uint32_t)e;
}
inline int CategoryOf(uint32_t v) { return (int)(v >> 20); }

// highest card rank of a straight in a 13-bit rank mask, -1 if none (the wheel A-2-3-4-5 gives 3 = five high)
inline int StraightHigh(uint32_t m) {
    for (int h = 12; h >= 4; --h) {
        uint32_t need = 0x1Fu << (h - 4);
        if ((m & need) == need) return h;
    }
    if ((m & 0x100Fu) == 0x100Fu) return 3;
    return -1;
}

// the n highest ranks of mask (from the top), written to out
inline int TopRanks(uint32_t m, int n, int* out) {
    int k = 0;
    for (int r = 12; r >= 0 && k < n; --r)
        if (m & (1u << r)) out[k++] = r;
    return k;
}

// best five-card value of 5..7 cards
inline uint32_t Evaluate(const int* cards, int n) {
    int cnt[13] = {};
    uint32_t suitMask[4] = {}, all = 0;
    for (int i = 0; i < n; ++i) {
        int r = RankOf(cards[i]), s = SuitOf(cards[i]);
        cnt[r]++;
        suitMask[s] |= 1u << r;
        all |= 1u << r;
    }
    int flushSuit = -1;
    for (int s = 0; s < 4; ++s)
        if (std::popcount(suitMask[s]) >= 5) flushSuit = s;
    if (flushSuit >= 0) {
        int sh = StraightHigh(suitMask[flushSuit]);
        if (sh >= 0) return MakeValue(kStraightFlush, sh);
    }
    int quad = -1, trips[3], nt = 0, pairs[3], np = 0;
    for (int r = 12; r >= 0; --r) {
        if (cnt[r] == 4) quad = r;
        else if (cnt[r] == 3) trips[nt++] = r;
        else if (cnt[r] == 2) pairs[np++] = r;
    }
    if (quad >= 0) {
        int k[1];
        TopRanks(all & ~(1u << quad), 1, k);
        return MakeValue(kQuads, quad, k[0]);
    }
    if (nt >= 1 && (nt >= 2 || np >= 1)) {
        int pairRank = np ? pairs[0] : -1;
        if (nt >= 2) pairRank = (std::max)(pairRank, trips[1]);
        return MakeValue(kFullHouse, trips[0], pairRank);
    }
    if (flushSuit >= 0) {
        int t[5];
        TopRanks(suitMask[flushSuit], 5, t);
        return MakeValue(kFlush, t[0], t[1], t[2], t[3], t[4]);
    }
    int sh = StraightHigh(all);
    if (sh >= 0) return MakeValue(kStraight, sh);
    if (nt >= 1) {
        int k[2];
        TopRanks(all & ~(1u << trips[0]), 2, k);
        return MakeValue(kTrips, trips[0], k[0], k[1]);
    }
    if (np >= 2) {
        int k[1];
        TopRanks(all & ~(1u << pairs[0]) & ~(1u << pairs[1]), 1, k);
        return MakeValue(kTwoPair, pairs[0], pairs[1], k[0]);
    }
    if (np == 1) {
        int k[3];
        TopRanks(all & ~(1u << pairs[0]), 3, k);
        return MakeValue(kPair, pairs[0], k[0], k[1], k[2]);
    }
    int t[5];
    TopRanks(all, 5, t);
    return MakeValue(kHighCard, t[0], t[1], t[2], t[3], t[4]);
}

// ---------------------------------------------------------------- table
enum Street { kPreflop, kFlop, kTurn, kRiver, kHandOver };
enum ActType { kFold, kCheck, kCall, kRaise /* also a first bet; 'to' = street total */ };

struct Action {
    ActType type = kFold;
    int to = 0;  // for kRaise: the player's total bet on this street after the action
    bool forceFold = false;  // 0.1.42 (his test: "fold counts as check"): the player's own Fold folds even when a check is free
};

// what happened, for the table (cards, chips, lines) and the log
enum EventKind {
    evHandStart,  // seat = button
    evBlindSmall, evBlindBig,  // seat, amount
    evDealHole,   // seat, a = card 1, b = card 2
    evFold, evCheck, evCall, evBet, evRaise,  // seat, amount = chips put in now, a = street total after, b = 1 if all-in
    evBoard,      // a = street (1 flop, 2 turn, 3 river), b = number of board cards now
    evRefund,     // seat, amount (uncalled bet back)
    evShow,       // seat, a = hand value (low 32 bits), b = category
    evWin,        // seat, amount, a = pot index (0 = main), b = 1 if won without showdown
    evHandEnd,
    evRunout      // (0.7.8) all in: no more betting before the river - the cards are turned up, the board runs out
};
struct Event {
    EventKind kind;
    int seat = -1;
    int amount = 0;
    int a = 0;
    int b = 0;
};

struct Seat {
    int person = -1;   // who sits here (-1 = empty chair)
    int stack = 0;     // chips in front of the player
    int bet = 0;       // put in on this street
    int total = 0;     // put in this hand
    bool inHand = false, folded = false, allIn = false, acted = false;
    int paid = 0;      // put in this hand, kept after the hand ends (total is zeroed then)
    int hole[2] = {-1, -1};
};

struct Legal {
    bool canCheck = false, canCall = false, canRaise = false;
    int toCall = 0;   // chips needed to call (already capped by the stack)
    int minTo = 0;    // smallest legal raise/bet total (an all-in below this is still allowed)
    int maxTo = 0;    // all-in total
};

class Table {
public:
    std::vector<Seat> seats;
    int smallBlind = 5, bigBlind = 10;
    int button = -1;
    int street = kHandOver;
    int toAct = -1;
    int currentBet = 0;   // highest street total the others must match
    int minRaise = 0;     // size of the last full raise (at least the big blind)
    int board[5] = {-1, -1, -1, -1, -1};
    int boardN = 0;
    int handNo = 0;
    bool runout = false;   // (0.7.8: the all-in runout of this hand was announced)
    std::vector<Event> events;   // events of the current hand (cleared at StartHand)
    std::vector<int> presetDeck; // tests only: the next hand uses this card order (used once)

    explicit Table(int nSeats = 4) : seats(nSeats) {}

    int Players() const {  // seats with someone who still has chips
        int n = 0;
        for (auto& s : seats) n += (s.person >= 0 && s.stack > 0);
        return n;
    }
    int Pot() const {
        int p = 0;
        for (auto& s : seats) p += s.total;
        return p;
    }
    int InHandCount() const {
        int n = 0;
        for (auto& s : seats) n += (s.inHand && !s.folded);
        return n;
    }
    int CanActCount() const {
        int n = 0;
        for (auto& s : seats) n += (s.inHand && !s.folded && !s.allIn);
        return n;
    }
    bool HandRunning() const { return street != kHandOver; }

    // Starts a hand: moves the button, posts blinds, deals. False if fewer than 2 players have chips.
    bool StartHand(Rng& rng) {
        events.clear();
        if (Players() < 2) { street = kHandOver; return false; }
        ++handNo;
        runout = false;
        for (auto& s : seats) {
            s.bet = s.total = s.paid = 0;
            s.folded = s.allIn = s.acted = false;
            s.inHand = (s.person >= 0 && s.stack > 0);
            s.hole[0] = s.hole[1] = -1;
        }
        button = NextInHand(button);
        boardN = 0;
        for (int& b : board) b = -1;
        // shuffle (tests may give a fixed deck)
        for (int i = 0; i < 52; ++i) deck_[i] = i;
        for (int i = 51; i > 0; --i) std::swap(deck_[i], deck_[rng.below((uint32_t)(i + 1))]);
        if (presetDeck.size() == 52) { for (int i = 0; i < 52; ++i) deck_[i] = presetDeck[i]; presetDeck.clear(); }
        deckPos_ = 0;
        events.push_back({evHandStart, button});
        int sb, bb;
        if (Players() == 2) { sb = button; bb = NextInHand(button); }
        else { sb = NextInHand(button); bb = NextInHand(sb); }
        Post(sb, smallBlind, evBlindSmall);
        Post(bb, bigBlind, evBlindBig);
        currentBet = bigBlind;
        minRaise = bigBlind;
        bbSeat_ = bb;
        // two cards each, one at a time from the small blind
        for (int round = 0; round < 2; ++round) {
            int s = sb;
            for (int k = 0; k < (int)seats.size(); ++k) {
                if (seats[s].inHand) seats[s].hole[round] = deck_[deckPos_++];
                s = (s + 1) % (int)seats.size();
            }
        }
        for (int i = 0; i < (int)seats.size(); ++i)
            if (seats[i].inHand) events.push_back({evDealHole, i, 0, seats[i].hole[0], seats[i].hole[1]});
        street = kPreflop;
        toAct = FindNext(bb);
        if (toAct < 0) FinishStreet();
        return true;
    }

    Legal GetLegal(int seat) const {
        Legal L;
        const Seat& s = seats[seat];
        int owe = currentBet - s.bet;
        L.maxTo = s.bet + s.stack;
        if (owe <= 0) L.canCheck = true;
        else { L.canCall = true; L.toCall = (std::min)(owe, s.stack); }
        L.minTo = (std::min)(currentBet + (std::max)(minRaise, bigBlind), L.maxTo);
        // a raise needs chips beyond a call, and the betting must be open for this player
        L.canRaise = L.maxTo > currentBet && !s.acted;
        // everyone else all-in: nobody left to raise against
        if (L.canRaise) {
            int others = 0;
            for (int i = 0; i < (int)seats.size(); ++i)
                if (i != seat && seats[i].inHand && !seats[i].folded && !seats[i].allIn) ++others;
            if (others == 0) L.canRaise = false;
        }
        return L;
    }

    // Applies the move of the seat whose turn it is. Illegal moves are made legal (raise clamped, check -> call/fold).
    void Apply(Action act) {
        if (street == kHandOver || toAct < 0) return;
        int i = toAct;
        Seat& s = seats[i];
        Legal L = GetLegal(i);
        if (act.type == kCheck && !L.canCheck) act.type = L.canCall ? kCall : kFold;
        if (act.type == kCall && !L.canCall) act.type = kCheck;
        if (act.type == kRaise && !L.canRaise) act.type = L.canCheck ? kCheck : kCall;
        if (act.type == kFold && L.canCheck && !act.forceFold) act.type = kCheck;  // never fold when checking is free (the AI)
        switch (act.type) {
        case kFold:
            s.folded = true;
            events.push_back({evFold, i});
            break;
        case kCheck:
            events.push_back({evCheck, i});
            break;
        case kCall: {
            int pay = L.toCall;
            Pay(i, pay);
            events.push_back({evCall, i, pay, s.bet, s.allIn ? 1 : 0});
            break;
        }
        case kRaise: {
            int to = (std::max)(act.to, L.minTo);
            to = (std::min)(to, L.maxTo);
            int pay = to - s.bet;
            bool wasBet = currentBet == 0;
            Pay(i, pay);
            int raiseBy = s.bet - currentBet;
            if (raiseBy >= minRaise) {   // full raise: betting opens again for everyone else
                minRaise = raiseBy;
                for (int k = 0; k < (int)seats.size(); ++k)
                    if (k != i) seats[k].acted = false;
            }
            if (s.bet > currentBet) currentBet = s.bet;
            events.push_back({wasBet ? evBet : evRaise, i, pay, s.bet, s.allIn ? 1 : 0});
            break;
        }
        }
        s.acted = true;
        if (InHandCount() == 1) { WinWithoutShowdown(); return; }
        toAct = FindNext(i);
        if (toAct < 0) FinishStreet();
    }

    int DeckCard(int k) const { return deck_[k]; }
    int DeckPos() const { return deckPos_; }

private:
    int deck_[52] = {};
    int deckPos_ = 0;
    int bbSeat_ = -1;

    int NextInHand(int from) const {
        int n = (int)seats.size();
        for (int k = 1; k <= n; ++k) {
            int i = ((from < 0 ? -1 : from) + k + n) % n;
            const Seat& s = seats[i];
            if (s.person >= 0 && (street == kHandOver || s.inHand) && (s.stack > 0 || s.inHand)) return i;
        }
        return -1;
    }

    void Pay(int i, int amount) {
        Seat& s = seats[i];
        amount = (std::min)(amount, s.stack);
        s.stack -= amount;
        s.bet += amount;
        s.total += amount;
        if (s.stack == 0) s.allIn = true;
    }

    void Post(int i, int amount, EventKind k) {
        Pay(i, amount);
        events.push_back({k, i, seats[i].bet, seats[i].bet, seats[i].allIn ? 1 : 0});
    }

    // next seat that must act after 'from', or -1 when the betting round is over
    int FindNext(int from) const {
        int n = (int)seats.size();
        int canAct = CanActCount();
        for (int k = 1; k <= n; ++k) {
            int i = (from + k) % n;
            const Seat& s = seats[i];
            if (!s.inHand || s.folded || s.allIn) continue;
            bool owes = s.bet < currentBet;
            if (!owes && s.acted) continue;
            if (!owes && canAct <= 1) continue;  // alone against all-in players and nothing to call
            return i;
        }
        return -1;
    }

    void ReturnUncalled() {
        // the biggest street bet above the second biggest was never called
        int top = -1, first = -1, second = 0;
        for (int i = 0; i < (int)seats.size(); ++i) {
            int b = seats[i].bet;
            if (b > first) { second = (std::max)(second, first); first = b; top = i; }
            else if (b > second) second = b;
        }
        if (top >= 0 && first > second) {
            int back = first - second;
            Seat& s = seats[top];
            s.stack += back;
            s.bet -= back;
            s.total -= back;
            if (s.stack > 0) s.allIn = false;
            events.push_back({evRefund, top, back});
        }
    }

    void FinishStreet() {
        ReturnUncalled();
        for (;;) {
            if (street == kRiver) { Showdown(); return; }
            if (CanActCount() <= 1 && !runout) {   // all in: two or more still in the hand, nobody can bet any more
                int live = 0;
                for (auto& s : seats) live += s.inHand && !s.folded;
                if (live >= 2) { runout = true; events.push_back({evRunout, -1, 0, street, live}); }
            }
            for (auto& s : seats) { s.bet = 0; s.acted = false; }
            currentBet = 0;
            minRaise = bigBlind;
            ++deckPos_;  // burn
            if (street == kPreflop) { for (int k = 0; k < 3; ++k) board[boardN++] = deck_[deckPos_++]; }
            else board[boardN++] = deck_[deckPos_++];
            ++street;
            events.push_back({evBoard, -1, 0, street, boardN});
            toAct = FindNext(button);
            if (toAct >= 0) return;   // betting on this street
            // nobody can bet: deal on
        }
    }

    void WinWithoutShowdown() {
        ReturnUncalled();
        int w = -1;
        for (int i = 0; i < (int)seats.size(); ++i)
            if (seats[i].inHand && !seats[i].folded) w = i;
        int pot = Pot();
        seats[w].stack += pot;
        events.push_back({evWin, w, pot, 0, 1});
        EndHand();
    }

    void Showdown() {
        int n = (int)seats.size();
        std::vector<uint32_t> val(n, 0);
        for (int i = 0; i < n; ++i) {
            const Seat& s = seats[i];
            if (!s.inHand || s.folded) continue;
            int c[7] = {s.hole[0], s.hole[1]};
            for (int k = 0; k < 5; ++k) c[2 + k] = board[k];
            val[i] = Evaluate(c, 7);
            events.push_back({evShow, i, 0, (int)val[i], CategoryOf(val[i])});
        }
        // side pots by contribution levels
        std::vector<int> levels;
        for (auto& s : seats) if (s.inHand && s.total > 0) levels.push_back(s.total);
        std::sort(levels.begin(), levels.end());
        levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
        int prev = 0, potIndex = 0;
        for (int lv : levels) {
            int amount = 0;
            for (auto& s : seats) amount += (std::max)(0, (std::min)(s.total, lv) - prev);
            uint32_t best = 0;
            std::vector<int> winners;
            for (int i = 0; i < n; ++i) {
                const Seat& s = seats[i];
                if (!s.inHand || s.folded || s.total < lv) continue;
                if (winners.empty() || val[i] > best) { best = val[i]; winners.assign(1, i); }
                else if (val[i] == best) winners.push_back(i);
            }
            prev = lv;
            if (amount == 0) continue;
            if (winners.empty()) {   // only folded money above every live player: give it to the last live player
                for (int i = 0; i < n; ++i) if (seats[i].inHand && !seats[i].folded) winners.assign(1, i);
            }
            if (winners.empty())   // nobody live at all (should not happen): the money goes to anyone still seated
                for (int i = 0; i < n; ++i) if (seats[i].person >= 0) { winners.assign(1, i); break; }
            if (winners.empty()) continue;
            int share = amount / (int)winners.size();
            int odd = amount - share * (int)winners.size();
            // odd chips go to the first winners left of the button
            std::vector<int> order;
            for (int k = 1; k <= n; ++k) {
                int i = (button + k) % n;
                if (std::find(winners.begin(), winners.end(), i) != winners.end()) order.push_back(i);
            }
            for (int i : order) {
                int got = share + (odd > 0 ? 1 : 0);
                if (odd > 0) --odd;
                seats[i].stack += got;
                events.push_back({evWin, i, got, potIndex, 0});
            }
            ++potIndex;
        }
        EndHand();
    }

    void EndHand() {
        street = kHandOver;
        toAct = -1;
        for (auto& s : seats) { s.paid = s.total; s.bet = 0; s.total = 0; s.allIn = false; }
        events.push_back({evHandEnd});
    }
};

}  // namespace holdem
