#include <cstdio>
#include <map>
#include "games/slots.h"
using namespace casino; using namespace casino::slots;
int main() {
    auto& t = CombosByOutcome();
    for (int i = 0; i < kOutcomes; ++i) std::printf("%-12s combos %5zu pays %d\n", i ? kOutcomeKeys[i].data() : "Lose", t[i].size(),
        Pays({kStrip[t[i][0][0]], kStrip[t[i][0][1]], kStrip[t[i][0][2]]}));
    for (int i = 0; i < kOutcomes; ++i) for (auto& c : t[i]) { auto s = std::array<Sym,3>{kStrip[c[0]],kStrip[c[1]],kStrip[c[2]]}; if (Pays(s) != Pays({kStrip[t[i][0][0]],kStrip[t[i][0][1]],kStrip[t[i][0][2]]})) { std::puts("MIXED PAYS"); return 1; } }
    std::printf("RTP (formula) %.4f\n", ReturnWithOdds(kDefaultOneIn));
    Rng rng(7); long long bet = 0, won = 0; std::map<int,long long> n; const long long N = 20000000;
    for (long long i = 0; i < N; ++i) { auto s = PullWithOdds(rng, kDefaultOneIn); bet++; won += s.multiplier; n[(int)OutcomeOf(s.sym)]++; }
    std::printf("RTP (20M pulls) %.4f\n", double(won) / bet);
    for (auto& [k, v] : n) std::printf("  %-12s 1 in %.1f (want %.0f)\n", k ? kOutcomeKeys[k].data() : "Lose", double(N) / v, kDefaultOneIn[k]);
}
