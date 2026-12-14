// Build and run: g++ -std=c++20 -O2 -I../src tests/test_games.cpp -o test_games && ./test_games
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include "games/archery.h"
#include "games/fights.h"
#include "games/liars_dice.h"
#include "games/party_games.h"
#include "games/roulette.h"
#include "games/slots.h"
#include "games/small_games.h"
using namespace casino;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
    Rng rng(12345);
    // --- slots: exact RTP and a long simulation
    {
        std::map<slots::Sym, int> n;
        for (auto s : slots::kStrip) ++n[s];
        CHECK(n[slots::Sym::Septim] == 1 && n[slots::Sym::Dragon] == 2 && n[slots::Sym::Crown] == 3 &&
              n[slots::Sym::Sweetroll] == 4 && n[slots::Sym::Nirnroot] == 4 && n[slots::Sym::Skull] == 6);
        // 0.1.14: the result comes from the hidden odds (each win's "1 in N"); every combination still pays as Pays says
        double rtp = slots::ReturnWithOdds(slots::kDefaultOneIn);
        std::printf("slots: return to player with the default odds %.4f\n", rtp);
        CHECK(rtp > 1.119 && rtp < 1.129);   // 1.04 (his numbers): 112.4% (0.1.43: 100%)
        long long bet = 0, won = 0;
        int jackpots = 0;
        for (int i = 0; i < 4000000; ++i) {
            auto s = slots::PullWithOdds(rng, slots::kDefaultOneIn); bet += 1; won += s.multiplier;
            jackpots += s.multiplier == 1000;
            CHECK(slots::Pays(s.sym) == s.multiplier);
        }
        std::printf("slots: %d jackpots in 4M pulls (want about 400)\n", jackpots);
        CHECK(jackpots > 320 && jackpots < 480);
        std::printf("slots: simulated %.4f over 4M pulls\n", double(won) / bet);
        CHECK(std::fabs(double(won) / bet - rtp) < 0.01);
    }
    // --- roulette: every bet has the same 2.70% edge; colours 18/18
    {
        int red = 0;
        for (int n = 1; n <= 36; ++n) red += roulette::ColorOf(n) == roulette::Color::Red;
        CHECK(red == 18);
        std::vector<roulette::Bet> bets = {roulette::MakeStraight(17, 10), roulette::MakeDozen(2, 10), roulette::MakeColumn(3, 10),
                                           roulette::MakeOutside(roulette::BetKind::Red, 10), roulette::MakeOutside(roulette::BetKind::Even, 10),
                                           roulette::MakeOutside(roulette::BetKind::High, 10), roulette::MakeStraight(0, 10)};
        for (auto& b : bets) {
            double back = 0;
            for (int p = 0; p <= 36; ++p) back += roulette::Settle(b, p);
            double edge = 1.0 - back / 37.0 / b.stake;
            CHECK(std::fabs(edge - 1.0 / 37.0) < 1e-9);
        }
        std::printf("roulette: edge %.4f on every bet\n", 1.0 / 37.0);
        std::array<int, 37> seen{};
        for (int p : roulette::kWheel) ++seen[p];
        for (int c : seen) CHECK(c == 1);
    }
    // --- fights: Elo, odds, brackets
    {
        CHECK(std::fabs(fights::WinChance(1000, 1000) - 0.5) < 1e-9);
        CHECK(std::fabs(fights::WinChance(1200, 1000) + fights::WinChance(1000, 1200) - 1.0) < 1e-9);
        CHECK(std::fabs(fights::Odds(0.5) - 1.90) < 1e-9);   // 1.04: the bookie keeps 5%
        std::vector<fights::Fighter> f;
        const char* names[] = {"Uthgerd", "Njada", "Athis", "Ria", "Torvar", "Farkas", "Vilkas", "Aela", "Gorm", "Lydia"};
        for (int i = 0; i < 10; ++i) f.push_back({names[i], 900.0 + 30 * i});
        auto br = fights::Bracket::ByRating(f, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
        auto ch = fights::OutrightChances(f, br, rng);
        double sum = 0; for (double c : ch) sum += c;
        CHECK(std::fabs(sum - 1.0) < 1e-9);
        CHECK(ch[0] > ch[1]);                     // the top seed is the favourite over the bottom seed
        std::printf("fights: top seed %s %.1f%% to win the tournament, odds %.2f\n", f[br.seeds[0]].name.c_str(), ch[0] * 100, fights::Odds(ch[0]));
        auto a = f[0], b = f[1]; double before = a.rating + b.rating;
        fights::Record(a, b);
        CHECK(std::fabs(a.rating + b.rating - before) < 1e-9 && a.wins == 1 && b.losses == 1);
        auto pz = fights::PrizePot(8);
        CHECK(pz.first == 780 && pz.second == 390 && pz.semi == 65);
    }
    // --- archery
    {
        archery::Target t{0, 0, 0, 0};
        CHECK(archery::Score(t, 0, 0, 65) == 10);
        CHECK(archery::Score(t, 40, 0, 65) == 2);
        CHECK(archery::Score(t, 60, 0, 65) == 0);
        CHECK(archery::ScoreFromOffset(0.05f) == 10 && archery::ScoreFromOffset(0.55f) == 5 && archery::ScoreFromOffset(1.2f) == 0);
        double avgLow = 0, avgHigh = 0;
        for (int i = 0; i < 20000; ++i) { avgLow += archery::NpcArrow(15, rng); avgHigh += archery::NpcArrow(90, rng); }
        std::printf("archery: NPC skill 15 avg %.2f, skill 90 avg %.2f points per arrow\n", avgLow / 20000, avgHigh / 20000);
        CHECK(avgHigh > avgLow);
    }
    // --- liar's dice
    {
        CHECK(liars::IsRaise({3, 4}, {3, 2}) && liars::IsRaise({4, 1}, {3, 6}) && !liars::IsRaise({3, 2}, {3, 4}));
        CHECK(std::fabs(liars::AtLeast(0, 10, 1.0 / 6) - 1.0) < 1e-12);
        std::vector<std::vector<int>> cups = {{2, 2, 5, 6, 1}, {2, 3, 3, 4, 2}};
        CHECK(liars::BidWasRight({4, 2}, cups) && !liars::BidWasRight({5, 2}, cups));
        // an NPC holding three 6s does not call "liar" on "two 6s"
        auto d = liars::NpcTurn({2, 6}, {6, 6, 6, 1, 2}, 10, 0.1, rng);
        CHECK(!d.callLiar && liars::IsRaise(d.bid, {2, 6}));
        // and calls on an absurd bid
        auto d2 = liars::NpcTurn({12, 3}, {1, 2, 4, 5, 6}, 10, 0.0, rng);
        CHECK(d2.callLiar);
    }
    // --- small games
    {
        long long back = 0; for (int i = 0; i < 1000000; ++i) back += quick::CoinToss(0, 1, rng).payout;
        std::printf("coin toss: return %.4f (expected 0.98)\n", back / 1e6);
        CHECK(std::fabs(back / 1e6 - 0.98) < 0.005);
        long long hc = 0; for (int i = 0; i < 1000000; ++i) hc += quick::DrawHighCard(1, rng).payout;
        std::printf("high card: return %.4f (expected %.4f)\n", hc / 1e6, 2.0 * (1 - 1.0 / 13) / 2);
        std::vector<quick::Drinker> t(5); t[0].player = true; t[1].nordOrOrc = true;
        int round = 0; while (quick::StillIn(t) > 1 && round < 20) quick::DrinkRound(t, ++round, rng);
        CHECK(round <= quick::kPassOut);
        auto o = quick::CrabRace(rng);
        auto steps = quick::CrabSteps(o, 1000.f, 12, rng);
        std::array<float, 4> tot{}; for (auto& s : steps) for (int c = 0; c < 4; ++c) tot[c] += s[c];
        CHECK(tot[o[0]] > tot[o[1]] && tot[o[1]] > tot[o[2]] && tot[o[2]] > tot[o[3]]);
        auto dr = quick::Draw(rng); CHECK(dr[0] < dr[1] && dr[1] < dr[2] && dr[0] >= 1 && dr[2] <= 20);
    }
    // --- Kynareth's Wheel, mead slide, sweetrolls, brawl, membership, loans
    {
        using namespace casino::party;
        std::array<int, 6> cnt{};
        for (auto w : kWheel) ++cnt[static_cast<int>(w)];
        for (int i = 0; i < 6; ++i) CHECK(cnt[i] == kWheelCount[i]);
        for (int i = 0; i < 6; ++i) {
            double back = 0;
            for (int seg = 0; seg < 54; ++seg) back += WheelReturn(static_cast<WSym>(i), seg, 1);
            double rtp = back / 54.0;
            std::printf("wheel: %-9s pays %2d to 1, return %.3f\n", kWheelNames[i].data(), kWheelPays[i], rtp);
            CHECK(rtp > 0.92 && rtp < 0.97);
        }
        CHECK(SlidePoints(620) == 5 && SlidePoints(580) == 3 && SlidePoints(520) == 1 && SlidePoints(650) == 0 && SlidePoints(400) == 0);
        double lo = 0, hi = 0;
        for (int i = 0; i < 20000; ++i) { lo += SlidePoints(SlideDistance(NpcSlidePower(10, 3, rng), rng)); hi += SlidePoints(SlideDistance(NpcSlidePower(90, 0, rng), rng)); }
        std::printf("mead slide: clumsy drunk NPC %.2f points per slide, skilled sober NPC %.2f\n", lo / 20000, hi / 20000);
        CHECK(hi > lo);
        CHECK(GreenBand(0) > GreenBand(10) && GreenBand(100) >= 0.08f);
        int thin = 0, big = 0; for (int i = 0; i < 2000; ++i) { thin += NpcRolls(0.0f, rng); big += NpcRolls(1.0f, rng); }
        std::printf("sweetrolls: thin NPC %.1f rolls, heavy NPC %.1f rolls in 60 s\n", thin / 2000.0, big / 2000.0);
        CHECK(big > thin);
        auto bc = BrawlChances({1000, 1000, 1100, 900}, rng);
        CHECK(std::fabs(bc[0] + bc[1] + bc[2] + bc[3] - 1.0) < 1e-9 && bc[2] > bc[0] && bc[0] > bc[3]);
        std::printf("brawl: favourite %.1f%% (odds %.2f), underdog %.1f%% (odds %.2f)\n", bc[2] * 100, BrawlOdds(bc[2]), bc[3] * 100, BrawlOdds(bc[3]));
        CHECK(LevelFor(0) == Level::Copper && LevelFor(2000) == Level::Silver && LevelFor(10000) == Level::Gold);
        Loan l{1000, 10.0f};
        CHECK(Owed(l, 12.0f) == 1000 && Owed(l, 17.5f) == 1200 && Owed(l, 24.5f) == 1440 && Owed(l, 31.5f) == 1872);
        CHECK(!Overdue(l, 24.0f) && Overdue(l, 24.5f));
        MovingTarget fast{220, 3.5f};
        CHECK(MovingScore(7, fast) == 14 && std::fabs(TargetOffset(fast, 0)) < 1e-4f);
    }
    std::printf(fails ? "\n%d CHECKS FAILED\n" : "\nall checks passed\n", fails);
    return fails ? 1 : 0;
}
