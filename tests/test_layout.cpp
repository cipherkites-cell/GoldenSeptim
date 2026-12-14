// g++ -std=c++20 -Isrc tests/test_layout.cpp -o test_layout && ./test_layout
#include <cstdio>
#include "layout_gen.h"
int main() {
    using namespace casino::layout;
    int bad = 0;
    for (auto& t : kTables) {
        if (t.seatCount < 1 || t.seatCount > 6) ++bad;
        if (t.kind == "holdem" && (t.seatCount != 5 || !t.hasDealer)) ++bad;
    }
    // 1.05: the resident guests - one per guest, valid chairs / spots, no chair given twice, each game table keeps a free chair
    if (kResidents.size() != kGuests.size() || kGuestHomes.size() != kGuests.size()) { std::printf("residents %zu, guests %zu, homes %zu\n", kResidents.size(), kGuests.size(), kGuestHomes.size()); ++bad; }
    std::array<std::array<int, 6>, kTables.size()> own{};
    std::array<int, kSpots.size()> spotTaken{};
    for (std::size_t g = 0; g < kResidents.size(); ++g) {
        const auto& r = kResidents[g];
        if (r.role == 0) {
            if (r.table < 0 || r.table >= int(kTables.size()) || r.seat < 0 || r.seat >= kTables[r.table].seatCount) { std::printf("guest %zu: bad chair\n", g); ++bad; continue; }
            if (kTables[r.table].cellId != r.cellId) { std::printf("guest %zu: chair in another room\n", g); ++bad; }
            if (own[r.table][r.seat]++) { std::printf("guest %zu: chair given twice\n", g); ++bad; }
        } else if (r.role == 1) {
            if (r.spot < 0 || r.spot >= int(kSpots.size())) { std::printf("guest %zu: bad spot\n", g); ++bad; continue; }
            if (kSpots[r.spot].cellId != r.cellId) { std::printf("guest %zu: spot in another room\n", g); ++bad; }
            if (spotTaken[r.spot]++) { std::printf("guest %zu: spot given twice\n", g); ++bad; }
        } else if (r.role != 2) { std::printf("guest %zu: role %d\n", g, r.role); ++bad; }
    }
    int seated = 0;
    for (std::size_t t = 0; t < kTables.size(); ++t) {
        int n = 0;
        for (int s = 0; s < kTables[t].seatCount; ++s) n += own[t][s];
        seated += n;
        if (kTables[t].seatQuests[0] && n >= kTables[t].seatCount) { std::printf("table %zu: no chair left for the player\n", t); ++bad; }
    }
    std::printf("%zu residents (%d seated)\n", kResidents.size(), seated);
    std::printf("%zu tables, %zu points of interest, %d problems\n", kTables.size(), kPoi.size(), bad);
    return bad;
}
