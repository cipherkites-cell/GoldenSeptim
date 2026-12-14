#pragma once
// GENERATED from casino_layout.json by gen_layout.py - do not edit by hand.
// Form ids are plugin-local: look them up with TESDataHandler::LookupForm(id, kPlugin).
#include <array>
#include <cstdint>
#include <string_view>

namespace casino::layout {
inline constexpr std::string_view kPlugin = "GoldenSeptim.esp";
struct Seat { std::uint32_t chair; float x, y, angle; };
struct Table { std::string_view cell; std::uint32_t cellId; std::string_view kind; std::uint32_t table; float x, y;
               int seatCount; std::array<Seat, 6> seats; bool hasDealer; float dealerX, dealerY, dealerAngle; int bet;   // bet: the table's one stake (0 = chosen at the table)
               int dealerSeat; std::uint32_t croupier; std::array<std::uint32_t, 6> seatQuests; };   // 0.1.12: the croupier's chair, the croupier (ACHR), a seat quest per chair (0 = none)
struct Poi { std::string_view cell; std::string_view kind; float x, y, z, w, h; };

inline constexpr std::array<Table, 36> kTables = {{
    Table{"CasinoHall", 0x000801, "blackjack", 0x001BFE, 170.0f, 512.0f, 2, {{{0x001315, 170.0f, 394.0f, 0.0f}, {0x001316, 288.0f, 512.0f, 270.0f}}}, true, 170.0f, 587.5f, 180.0f, 20, -1, 0x002056, {{0x001EE8, 0x001EEA}}},
    Table{"CasinoHall", 0x000801, "dice_poker", 0x001BFF, 1622.0f, 512.0f, 3, {{{0x001318, 1622.0f, 394.0f, 0.0f}, {0x001319, 1740.0f, 512.0f, 270.0f}, {0x00131B, 1504.0f, 512.0f, 90.0f}}}, true, 1622.0f, 587.5f, 180.0f, 50, -1, 0x002057, {{0x001EEE, 0x001EF0, 0x001EF4}}},
    Table{"CasinoHall", 0x000801, "blackjack", 0x001C00, 170.0f, 1024.0f, 2, {{{0x00131C, 170.0f, 906.0f, 0.0f}, {0x00131D, 288.0f, 1024.0f, 270.0f}}}, true, 170.0f, 1099.5f, 180.0f, 50, -1, 0x002058, {{0x001EF6, 0x001EF8}}},
    Table{"CasinoHall", 0x000801, "six_bones", 0x001C01, 1622.0f, 1024.0f, 3, {{{0x00131F, 1622.0f, 906.0f, 0.0f}, {0x001320, 1740.0f, 1024.0f, 270.0f}, {0x001322, 1504.0f, 1024.0f, 90.0f}}}, true, 1622.0f, 1099.5f, 180.0f, 100, -1, 0x002059, {{0x001EFC, 0x001EFE, 0x001F02}}},
    Table{"CasinoHall", 0x000801, "blackjack", 0x001C02, 170.0f, 1536.0f, 2, {{{0x001323, 170.0f, 1418.0f, 0.0f}, {0x001324, 288.0f, 1536.0f, 270.0f}}}, true, 170.0f, 1611.5f, 180.0f, 100, -1, 0x00205A, {{0x001F04, 0x001F06}}},
    Table{"CasinoHall", 0x000801, "dice_poker", 0x001C03, 1622.0f, 1536.0f, 3, {{{0x001326, 1622.0f, 1418.0f, 0.0f}, {0x001327, 1740.0f, 1536.0f, 270.0f}, {0x001329, 1504.0f, 1536.0f, 90.0f}}}, true, 1622.0f, 1611.5f, 180.0f, 200, -1, 0x00205B, {{0x001F0A, 0x001F0C, 0x001F10}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000A82, 185.0f, 300.0f, 5, {{{0x000A84, 185.0f, 175.0f, 0.0f}, {0x000A85, 80.0f, 275.0f, 90.0f}, {0x000A86, 290.0f, 275.0f, 270.0f}, {0x000A87, 80.0f, 371.0f, 90.0f}, {0x000A88, 290.0f, 371.0f, 270.0f}}}, true, 185.0f, 412.0f, 180.0f, 400, -1, 0x002026, {{0x001FCE, 0x001FD0, 0x001FD2, 0x001FD4, 0x001FD6}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000A89, 185.0f, 980.0f, 5, {{{0x000A8B, 185.0f, 1105.0f, 180.0f}, {0x00132A, 80.0f, 1005.0f, 90.0f}, {0x00132B, 290.0f, 1005.0f, 270.0f}, {0x00132C, 80.0f, 909.0f, 90.0f}, {0x00132D, 290.0f, 909.0f, 270.0f}}}, true, 185.0f, 868.0f, 0.0f, 400, -1, 0x002027, {{0x001FD8, 0x001FDA, 0x001FDC, 0x001FDE, 0x001FE0}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000A90, 640.0f, 300.0f, 5, {{{0x000A92, 640.0f, 175.0f, 0.0f}, {0x000A93, 535.0f, 275.0f, 90.0f}, {0x000A94, 745.0f, 275.0f, 270.0f}, {0x000A95, 535.0f, 371.0f, 90.0f}, {0x000A96, 745.0f, 371.0f, 270.0f}}}, true, 640.0f, 412.0f, 180.0f, 1000, -1, 0x002028, {{0x001FE2, 0x001FE4, 0x001FE6, 0x001FE8, 0x001FEA}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000A97, 640.0f, 980.0f, 5, {{{0x000A99, 640.0f, 1105.0f, 180.0f}, {0x00132E, 535.0f, 1005.0f, 90.0f}, {0x00132F, 745.0f, 1005.0f, 270.0f}, {0x001330, 535.0f, 909.0f, 90.0f}, {0x001331, 745.0f, 909.0f, 270.0f}}}, true, 640.0f, 868.0f, 0.0f, 1000, -1, 0x002029, {{0x001FEC, 0x001FEE, 0x001FF0, 0x001FF2, 0x001FF4}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000A9E, 1095.0f, 300.0f, 5, {{{0x000AA0, 1095.0f, 175.0f, 0.0f}, {0x000AA1, 990.0f, 275.0f, 90.0f}, {0x000AA2, 1200.0f, 275.0f, 270.0f}, {0x000AA3, 990.0f, 371.0f, 90.0f}, {0x000AA4, 1200.0f, 371.0f, 270.0f}}}, true, 1095.0f, 412.0f, 180.0f, 2000, -1, 0x00202A, {{0x001FF6, 0x001FF8, 0x001FFA, 0x001FFC, 0x001FFE}}},
    Table{"CasinoPokerRoom", 0x00080A, "holdem", 0x000AA5, 1095.0f, 980.0f, 5, {{{0x000AA7, 1095.0f, 1105.0f, 180.0f}, {0x001332, 990.0f, 1005.0f, 90.0f}, {0x001333, 1200.0f, 1005.0f, 270.0f}, {0x001334, 990.0f, 909.0f, 90.0f}, {0x001335, 1200.0f, 909.0f, 270.0f}}}, true, 1095.0f, 868.0f, 0.0f, 4000, -1, 0x00202B, {{0x002000, 0x002002, 0x002004, 0x002006, 0x002008}}},
    Table{"CasinoLounge", 0x00080C, "blackjack", 0x001C04, 260.0f, 560.0f, 3, {{{0x001336, 260.0f, 442.0f, 0.0f}, {0x001337, 378.0f, 560.0f, 270.0f}, {0x001339, 142.0f, 560.0f, 90.0f}}}, true, 260.0f, 635.5f, 180.0f, 50, -1, 0x00205F, {{0x001F12, 0x001F14, 0x001F18}}},
    Table{"CasinoLounge", 0x00080C, "blackjack", 0x001C05, 640.0f, 560.0f, 3, {{{0x00133A, 640.0f, 442.0f, 0.0f}, {0x00133B, 758.0f, 560.0f, 270.0f}, {0x00133D, 522.0f, 560.0f, 90.0f}}}, true, 640.0f, 635.5f, 180.0f, 100, -1, 0x002060, {{0x001F1A, 0x001F1C, 0x001F20}}},
    Table{"CasinoLounge", 0x00080C, "blackjack", 0x001C06, 1020.0f, 560.0f, 3, {{{0x00133E, 1020.0f, 442.0f, 0.0f}, {0x00133F, 1138.0f, 560.0f, 270.0f}, {0x001341, 902.0f, 560.0f, 90.0f}}}, true, 1020.0f, 635.5f, 180.0f, 200, -1, 0x002061, {{0x001F22, 0x001F24, 0x001F28}}},
    Table{"CasinoPleasureFloor", 0x000815, "six_bones", 0x001C1F, 250.0f, 530.0f, 3, {{{0x001343, 250.0f, 412.0f, 0.0f}, {0x001344, 368.0f, 530.0f, 270.0f}, {0x001346, 132.0f, 530.0f, 90.0f}}}, true, 250.0f, 605.5f, 180.0f, 50, -1, 0x00206D, {{0x001F2A, 0x001F2C, 0x001F30}}},
    Table{"CasinoPleasureFloor", 0x000815, "six_bones", 0x001C20, 700.0f, 530.0f, 3, {{{0x001347, 700.0f, 412.0f, 0.0f}, {0x001348, 818.0f, 530.0f, 270.0f}, {0x00134A, 582.0f, 530.0f, 90.0f}}}, true, 700.0f, 605.5f, 180.0f, 100, -1, 0x00206E, {{0x001F32, 0x001F34, 0x001F38}}},
    Table{"CasinoPleasureFloor", 0x000815, "dice_poker", 0x001C21, 250.0f, 1010.0f, 3, {{{0x00134B, 250.0f, 892.0f, 0.0f}, {0x00134C, 368.0f, 1010.0f, 270.0f}, {0x00134E, 132.0f, 1010.0f, 90.0f}}}, true, 250.0f, 1085.5f, 180.0f, 50, -1, 0x00206F, {{0x001F3A, 0x001F3C, 0x001F40}}},
    Table{"CasinoPleasureFloor", 0x000815, "liars_dice", 0x001C22, 700.0f, 1010.0f, 3, {{{0x00134F, 700.0f, 892.0f, 0.0f}, {0x001350, 818.0f, 1010.0f, 270.0f}, {0x001352, 582.0f, 1010.0f, 90.0f}}}, true, 700.0f, 1085.5f, 180.0f, 100, -1, 0x002070, {{0x001F42, 0x001F44, 0x001F48}}},
    Table{"CasinoVIP", 0x001378, "holdem", 0x0013F5, 640.0f, 1000.0f, 5, {{{0x0013F7, 640.0f, 875.0f, 0.0f}, {0x0013F8, 535.0f, 975.0f, 90.0f}, {0x0013F9, 745.0f, 975.0f, 270.0f}, {0x0013FA, 535.0f, 1071.0f, 90.0f}, {0x0013FB, 745.0f, 1071.0f, 270.0f}}}, true, 640.0f, 1112.0f, 180.0f, 10000, -1, 0x002039, {{0x00200A, 0x00200C, 0x00200E, 0x002010, 0x002012}}},
    Table{"CasinoVIP", 0x001378, "blackjack", 0x002E18, 300.0f, 900.0f, 3, {{{0x002E0C, 300.0f, 782.0f, 0.0f}, {0x002E0D, 418.0f, 900.0f, 270.0f}, {0x002E0E, 182.0f, 900.0f, 90.0f}}}, true, 300.0f, 975.5f, 180.0f, 500, -1, 0x002E16, {{0x002DDC, 0x002DDE, 0x002DE0}}},
    Table{"CasinoVIP", 0x001378, "dice_poker", 0x002E1B, 1000.0f, 1020.0f, 3, {{{0x002E0F, 1000.0f, 902.0f, 0.0f}, {0x002E10, 1118.0f, 1020.0f, 270.0f}, {0x002E11, 882.0f, 1020.0f, 90.0f}}}, true, 1000.0f, 1095.5f, 180.0f, 500, -1, 0x002E17, {{0x002DE2, 0x002DE4, 0x002DE6}}},
    Table{"CasinoPleasureFloor", 0x000815, "blackjack", 0x001CD4, 300.0f, 1500.0f, 3, {{{0x001CD5, 300.0f, 1382.0f, 0.0f}, {0x001CD6, 418.0f, 1500.0f, 270.0f}, {0x001CD8, 182.0f, 1500.0f, 90.0f}}}, true, 300.0f, 1575.5f, 180.0f, 50, -1, 0x002071, {{0x001F4A, 0x001F4C, 0x001F50}}},
    Table{"CasinoPleasureFloor", 0x000815, "shell", 0x001CDA, 700.0f, 1500.0f, 3, {{{0x001CDB, 700.0f, 1382.0f, 0.0f}, {0x001CDC, 818.0f, 1500.0f, 270.0f}, {0x001CDE, 582.0f, 1500.0f, 90.0f}}}, true, 700.0f, 1575.5f, 180.0f, 100, -1, 0x002072, {{0x001F52, 0x001F54, 0x001F58}}},
    Table{"CasinoPleasureFloor", 0x000815, "liars_dice", 0x001CE0, 1100.0f, 1600.0f, 3, {{{0x001CE1, 1100.0f, 1482.0f, 0.0f}, {0x001CE2, 1218.0f, 1600.0f, 270.0f}, {0x001CE4, 982.0f, 1600.0f, 90.0f}}}, true, 1100.0f, 1675.5f, 180.0f, 50, -1, 0x002073, {{0x001F5A, 0x001F5C, 0x001F60}}},
    Table{"CasinoPleasureFloor", 0x000815, "dice_poker", 0x001CE6, 700.0f, 2050.0f, 3, {{{0x001CE7, 700.0f, 1932.0f, 0.0f}, {0x001CE8, 818.0f, 2050.0f, 270.0f}, {0x001CEA, 582.0f, 2050.0f, 90.0f}}}, true, 700.0f, 2125.5f, 180.0f, 100, -1, 0x002074, {{0x001F62, 0x001F64, 0x001F68}}},
    Table{"CasinoPleasureFloor", 0x000815, "six_bones", 0x001CEC, 1100.0f, 2050.0f, 3, {{{0x001CED, 1100.0f, 1932.0f, 0.0f}, {0x001CEE, 1218.0f, 2050.0f, 270.0f}, {0x001CF0, 982.0f, 2050.0f, 90.0f}}}, true, 1100.0f, 2125.5f, 180.0f, 200, -1, 0x002075, {{0x001F6A, 0x001F6C, 0x001F70}}},
    Table{"CasinoPleasureFloor", 0x000815, "shell", 0x001CF2, 300.0f, 2550.0f, 3, {{{0x001CF3, 300.0f, 2432.0f, 0.0f}, {0x001CF4, 418.0f, 2550.0f, 270.0f}, {0x001CF6, 182.0f, 2550.0f, 90.0f}}}, true, 300.0f, 2625.5f, 180.0f, 50, -1, 0x002076, {{0x001F72, 0x001F74, 0x001F78}}},
    Table{"CasinoPleasureFloor", 0x000815, "liars_dice", 0x001CF8, 700.0f, 2550.0f, 3, {{{0x001CF9, 700.0f, 2432.0f, 0.0f}, {0x001CFA, 818.0f, 2550.0f, 270.0f}, {0x001CFC, 582.0f, 2550.0f, 90.0f}}}, true, 700.0f, 2625.5f, 180.0f, 200, -1, 0x002077, {{0x001F7A, 0x001F7C, 0x001F80}}},
    Table{"CasinoHall", 0x000801, "bar", 0x00227A, 320.0f, 1980.0f, 4, {{{0x00211C, 128.0f, 1906.0f, 0.0f}, {0x00211D, 256.0f, 1906.0f, 0.0f}, {0x00211E, 384.0f, 1906.0f, 0.0f}, {0x00211F, 512.0f, 1906.0f, 0.0f}}}, false, 0.0f, 0.0f, 0.0f, 0, -1, 0, {{0x002246, 0x002248, 0x00224A, 0x00224C}}},
    Table{"CasinoLounge", 0x00080C, "bar", 0x00227B, 888.0f, 140.0f, 3, {{{0x002127, 760.0f, 214.0f, 180.0f}, {0x002128, 888.0f, 214.0f, 180.0f}, {0x002129, 1016.0f, 214.0f, 180.0f}}}, false, 0.0f, 0.0f, 0.0f, 0, -1, 0, {{0x00224E, 0x002250, 0x002252}}},
    Table{"CasinoPleasureFloor", 0x000815, "bar", 0x00229E, 1788.0f, 2520.0f, 4, {{{0x002141, 1500.0f, 2446.0f, 0.0f}, {0x002142, 1692.0f, 2446.0f, 0.0f}, {0x002143, 1884.0f, 2446.0f, 0.0f}, {0x002144, 2076.0f, 2446.0f, 0.0f}}}, false, 0.0f, 0.0f, 0.0f, 0, -1, 0, {{0x002254, 0x002256, 0x002258, 0x00225A}}},
    Table{"CasinoPleasureFloor", 0x000815, "drinking", 0x00229F, 1820.0f, 2080.0f, 6, {{{0x00227D, 1690.0f, 1979.0f, 0.0f}, {0x00227E, 1820.0f, 1979.0f, 0.0f}, {0x00227F, 1950.0f, 1979.0f, 0.0f}, {0x002280, 1690.0f, 2181.0f, 180.0f}, {0x002281, 1820.0f, 2181.0f, 180.0f}, {0x002282, 1950.0f, 2181.0f, 180.0f}}}, false, 0.0f, 0.0f, 0.0f, 25, -1, 0, {{0x00225C, 0x00225E, 0x002260, 0x002262, 0x002264, 0x002266}}},
    Table{"CasinoPleasureFloor", 0x000815, "sweetroll", 0x0022A0, 1820.0f, 1660.0f, 6, {{{0x002283, 1690.0f, 1559.0f, 0.0f}, {0x002284, 1820.0f, 1559.0f, 0.0f}, {0x002285, 1950.0f, 1559.0f, 0.0f}, {0x002286, 1690.0f, 1761.0f, 180.0f}, {0x002287, 1820.0f, 1761.0f, 180.0f}, {0x002288, 1950.0f, 1761.0f, 180.0f}}}, false, 0.0f, 0.0f, 0.0f, 10, -1, 0, {{0x002268, 0x00226A, 0x00226C, 0x00226E, 0x002270, 0x002272}}},
    Table{"CasinoVIP", 0x001378, "bar", 0x00227C, 1050.0f, 608.0f, 3, {{{0x0016E7, 976.0f, 480.0f, 90.0f}, {0x0016E8, 976.0f, 608.0f, 90.0f}, {0x0016E9, 976.0f, 736.0f, 90.0f}}}, false, 0.0f, 0.0f, 0.0f, 0, -1, 0, {{0x002274, 0x002276, 0x002278}}},
    Table{"CasinoBloodmoonPit", 0x002F94, "bar", 0x0033F3, 448.0f, 520.0f, 4, {{{0x003248, 256.0f, 594.0f, 180.0f}, {0x003249, 384.0f, 594.0f, 180.0f}, {0x00324A, 512.0f, 594.0f, 180.0f}, {0x00324B, 640.0f, 594.0f, 180.0f}}}, false, 0.0f, 0.0f, 0.0f, 0, -1, 0, {{0x00337D, 0x00337F, 0x003381, 0x003383}}}
}};

inline constexpr std::array<Poi, 99> kPoi = {{
    Poi{"CasinoReception", "guest_book", 213.0f, 590.0f, 65.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "bar", 320.0f, 2080.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "cashier", 1640.0f, 2060.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "roulette_spot", 896.0f, 1800.0f, 0.0f, 600.0f, 600.0f},
    Poi{"CasinoHall", "roulette", 896.0f, 1860.0f, 94.4f, 90.0f, 90.0f},
    Poi{"CasinoReception", "events_board", -126.0f, 768.0f, 185.0f, 0.0f, 0.0f},
    Poi{"CasinoPokerRoom", "bar", 0.0f, 640.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoLounge", "hearth", 640.0f, 1300.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoLounge", "slot_machine", 1312.0f, 450.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoLounge", "slot_machine", 1312.0f, 560.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoLounge", "slot_machine", 1312.0f, 670.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoLounge", "slot_machine", 1312.0f, 780.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "ring_fist", 512.0f, 2048.0f, 0.0f, 768.0f, 768.0f},
    Poi{"CasinoFightClub", "ring_sword", 1792.0f, 2048.0f, 0.0f, 768.0f, 768.0f},
    Poi{"CasinoFightClub", "moneylender", 250.0f, 330.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "brawl", 512.0f, 2048.0f, 0.0f, 640.0f, 640.0f},
    Poi{"CasinoFightClub", "bookie", 640.0f, 1180.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "fighters_corner", 1820.0f, 800.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoShootingHall", "target_archery", 220.0f, 2500.0f, 130.0f, 0.0f, 0.0f},
    Poi{"CasinoShootingHall", "shooting_line", 416.0f, 470.0f, 0.0f, 640.0f, 0.0f},
    Poi{"CasinoShootingHall", "moving_target_rail", 400.0f, 2000.0f, 0.0f, 600.0f, 0.0f},
    Poi{"CasinoShootingHall", "moving_target", 400.0f, 2000.0f, 30.0f, 0.0f, 0.0f},
    Poi{"CasinoShootingHall", "target_throwing", 640.0f, 1381.0f, 71.0f, 80.0f, 80.0f},
    Poi{"CasinoPleasureFloor", "mead_slide", 1500.0f, 2520.0f, 80.7f, 640.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "kynareth_wheel", 2349.0f, 1720.0f, 0.0f, 260.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "sweetroll_contest", 1820.0f, 1660.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "sweetroll_plates", 1820.0f, 1660.0f, 64.2f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "bar", 1820.0f, 2650.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "drinking_table", 1820.0f, 2080.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_floor", 1792.0f, 768.0f, 0.0f, 768.0f, 768.0f},
    Poi{"CasinoPleasureFloor", "bards", 2284.0f, 770.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "drink_mugs", 1820.0f, 2080.0f, 64.2f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "music_hall_seats", 1792.0f, 230.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "music_hall", 1792.0f, 768.0f, 0.0f, 1280.0f, 1280.0f},
    Poi{"CasinoArena", "arena_pit", 896.0f, 1408.0f, 0.0f, 1024.0f, 1024.0f},
    Poi{"CasinoArena", "tournament_bookie", 290.0f, 120.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoArena", "champions_corner", 1420.0f, 380.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoArena", "champions_plaque", 1150.0f, -75.0f, 130.0f, 90.0f, 120.0f},
    Poi{"CasinoArena", "scoreboard", -75.0f, 120.0f, 90.0f, 91.0f, 96.0f},
    Poi{"CasinoBloodmoonPit", "beast_pit", 1408.0f, 2176.0f, 0.0f, 1024.0f, 1024.0f},
    Poi{"CasinoBloodmoonPit", "daedric_wheel", 1408.0f, 3117.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoBloodmoonPit", "wheel_players", 1408.0f, 2857.0f, 0.0f, 400.0f, 160.0f},
    Poi{"CasinoBloodmoonPit", "crab_track", 320.0f, 2176.0f, 0.0f, 640.0f, 1280.0f},
    Poi{"CasinoBloodmoonPit", "bar", 450.0f, 420.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoBloodmoonPit", "black_market", 2370.0f, 420.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoBloodmoonPit", "pitmaster", 966.7f, 1594.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoVIP", "bar", 1200.0f, 640.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoSpring", "pool", 1152.0f, 1152.0f, -40.0f, 1024.0f, 1024.0f},
    Poi{"CasinoSpring", "massage", 1818.0f, 286.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoSpring", "lounge", 1152.0f, 1152.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoSpring", "free_space", 1152.0f, 2176.0f, 0.0f, 2560.0f, 512.0f},
    Poi{"CasinoGuestRoom1", "guest_room", 384.5f, 256.5f, 0.0f, 930.0f, 674.0f},
    Poi{"CasinoQuarters", "corridor", 1152.0f, 512.0f, 0.0f, 2400.0f, 768.0f},
    Poi{"CasinoHall", "slot_machine", 0.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 110.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 220.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 330.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 440.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 550.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1243.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1353.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1463.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1573.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1683.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "slot_machine", 1793.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 60.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 170.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 280.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 390.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 500.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 610.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 1500.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 1610.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 1720.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 1830.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 1940.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "slot_machine", 2050.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 60.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 170.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 280.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 390.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 500.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "slot_machine", 610.0f, 187.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoVIP", "slot_machine", 300.0f, -32.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoVIP", "slot_machine", 980.0f, -32.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoReception", "gazette", -48.0f, 880.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "card_corner", 700.0f, 2000.0f, 0.0f, 1200.0f, 1400.0f},
    Poi{"CasinoLounge", "bard", 1080.0f, 1150.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoVIP", "bard", 260.0f, 1150.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoHall", "bard", 1250.0f, 2170.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_host", 1360.0f, 1380.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoSpring", "lutist", 570.0f, 1152.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "band", 2262.0f, 768.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_spot", 1580.0f, 560.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_spot", 1990.0f, 600.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_spot", 1980.0f, 1010.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "dance_spot", 1560.0f, 990.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoPleasureFloor", "guest_spots", 1300.0f, 1900.0f, 0.0f, 0.0f, 0.0f},
    Poi{"CasinoFightClub", "watch_spots", 1152.0f, 1605.0f, 0.0f, 1900.0f, 0.0f}
}};

// Base forms of our own records (ACTI / STAT / MISC / DOOR), plugin-local
inline constexpr std::uint32_t kBase_BETTABLE = 0x0018A7;
inline constexpr std::uint32_t kBase_ROULETTE = 0x0016F1;
inline constexpr std::uint32_t kBase_SLOTS = 0x0016F2;
inline constexpr std::uint32_t kBase_SLOTS1 = 0x0018CC;
inline constexpr std::uint32_t kBase_SLOTS5 = 0x0018CD;
inline constexpr std::uint32_t kBase_SLOTS20 = 0x00345E;
inline constexpr std::uint32_t kBase_SLOTS50 = 0x0018CE;
inline constexpr std::uint32_t kBase_SLOTS100 = 0x0018CF;
inline constexpr std::uint32_t kBase_KWHEEL = 0x0016F3;
inline constexpr std::uint32_t kBase_DWHEEL = 0x002F91;
inline constexpr std::uint32_t kBase_MTARGET = 0x0016F4;
inline constexpr std::uint32_t kBase_ARCHTARGET = 0x002694;
inline constexpr std::uint32_t kBase_TRAIL = 0x0016F5;
inline constexpr std::uint32_t kBase_STUCKDAGGER = 0x0020D9;
inline constexpr std::uint32_t kBase_TANKARD = 0x00210F;
inline constexpr std::uint32_t kBase_TSIGN_drinking_25 = 0x002110;
inline constexpr std::uint32_t kBase_TSIGN_meadslide_10 = 0x002112;
inline constexpr std::uint32_t kBase_TSIGN_sweetroll_10 = 0x002113;
inline constexpr std::uint32_t kBase_RSIGN_archery_25 = 0x002679;
inline constexpr std::uint32_t kBase_RSIGN_moving_50 = 0x00267A;
inline constexpr std::uint32_t kBase_RSIGN_throw_25 = 0x00267B;
inline constexpr std::uint32_t kBase_RSIGN_bookie_fist = 0x00267C;
inline constexpr std::uint32_t kBase_RSIGN_bookie_sword = 0x00267D;
inline constexpr std::uint32_t kBase_SWEETROLL = 0x002114;
inline constexpr std::uint32_t kBase_PLAQUE = 0x0016F6;
inline constexpr std::uint32_t kBase_MEADMARKS = 0x0016F7;
inline constexpr std::uint32_t kBase_EVENTS = 0x0016F8;
inline constexpr std::uint32_t kBase_SIGN = 0x0016F9;
inline constexpr std::uint32_t kBase_ROADSIGN = 0x00248D;
inline constexpr std::uint32_t kBase_LUTEDECO = 0x001BFA;
inline constexpr std::uint32_t kBase_DRUMDECO = 0x001BFB;
inline constexpr std::uint32_t kBase_FLUTEDECO = 0x001BFC;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_1 = 0x001E58;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_5 = 0x001E59;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_10 = 0x001E5A;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_25 = 0x001E5B;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_50 = 0x001E5C;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_100 = 0x001E5D;
inline constexpr std::uint32_t kBase_TSIGN_blackjack_250 = 0x001E5E;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_1 = 0x001E5F;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_5 = 0x001E60;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_10 = 0x001E61;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_25 = 0x001E62;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_50 = 0x001E63;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_100 = 0x001E64;
inline constexpr std::uint32_t kBase_TSIGN_dice_poker_250 = 0x001E65;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_1 = 0x001E66;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_5 = 0x001E67;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_10 = 0x001E68;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_25 = 0x001E69;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_50 = 0x001E6A;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_100 = 0x001E6B;
inline constexpr std::uint32_t kBase_TSIGN_six_bones_250 = 0x001E6C;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_1 = 0x001E6D;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_5 = 0x001E6E;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_10 = 0x001E6F;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_25 = 0x001E70;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_50 = 0x001E71;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_100 = 0x001E72;
inline constexpr std::uint32_t kBase_TSIGN_liars_dice_250 = 0x001E73;
inline constexpr std::uint32_t kBase_TSIGN_shell_1 = 0x001E74;
inline constexpr std::uint32_t kBase_TSIGN_shell_5 = 0x001E75;
inline constexpr std::uint32_t kBase_TSIGN_shell_10 = 0x001E76;
inline constexpr std::uint32_t kBase_TSIGN_shell_25 = 0x001E77;
inline constexpr std::uint32_t kBase_TSIGN_shell_50 = 0x001E78;
inline constexpr std::uint32_t kBase_TSIGN_shell_100 = 0x001E79;
inline constexpr std::uint32_t kBase_TSIGN_shell_250 = 0x001E7A;
inline constexpr std::uint32_t kBase_TSIGN_holdem_100 = 0x001FCC;
inline constexpr std::uint32_t kBase_TSIGN_holdem_500 = 0x002436;
inline constexpr std::uint32_t kBase_TSIGN_holdem_2500 = 0x002437;
inline constexpr std::uint32_t kBase_TSIGN_holdem_5000 = 0x0020DC;
inline constexpr std::uint32_t kBase_SIGN_Bar = 0x001DCA;
inline constexpr std::uint32_t kBase_SIGN_Bookie = 0x001DCB;
inline constexpr std::uint32_t kBase_SIGN_Cashier = 0x001DCC;
inline constexpr std::uint32_t kBase_SIGN_GuestQuarters = 0x001DCD;
inline constexpr std::uint32_t kBase_SIGN_Lounge = 0x001DCE;
inline constexpr std::uint32_t kBase_SIGN_MusicHall = 0x001DCF;
inline constexpr std::uint32_t kBase_SIGN_PokerRoom = 0x001DD0;
inline constexpr std::uint32_t kBase_SIGN_ShootingHall = 0x001DD1;
inline constexpr std::uint32_t kBase_SIGN_TournamentArena = 0x001DD2;
inline constexpr std::uint32_t kBase_SIGN_DibellasSpring = 0x001DD3;
inline constexpr std::uint32_t kBase_SIGN_Archery = 0x002697;
inline constexpr std::uint32_t kBase_SIGN_KnifeThrowing = 0x002698;
inline constexpr std::uint32_t kBase_SIGN_MovingTarget = 0x002699;
inline constexpr std::uint32_t kBase_SIGN_Reception = 0x00269A;
inline constexpr std::uint32_t kBase_SIGN_BookieFist = 0x00269B;
inline constexpr std::uint32_t kBase_SIGN_BookieSword = 0x00269C;
inline constexpr std::uint32_t kBase_SIGN_BloodmoonPit = 0x003358;
inline constexpr std::uint32_t kBase_SIGN_ToPit = 0x003359;
inline constexpr std::uint32_t kBase_SIGN_BeastFights = 0x003418;
inline constexpr std::uint32_t kBase_SIGN_MudcrabRace = 0x003419;
inline constexpr std::uint32_t kBase_SIGN_Gauntlet = 0x00341A;
inline constexpr std::uint32_t kBase_POSTER_FightNight = 0x001DD4;
inline constexpr std::uint32_t kBase_POSTER_GrandTournament = 0x001DD5;
inline constexpr std::uint32_t kBase_POSTER_MeadSlide = 0x001DD6;
inline constexpr std::uint32_t kBase_POSTER_SweetrollContest = 0x001DD7;
inline constexpr std::uint32_t kBase_POSTER_WheelNight = 0x001DD8;
inline constexpr std::uint32_t kBase_PAINT_Champions = 0x001DD9;
inline constexpr std::uint32_t kBase_PAINT_Dragon = 0x001DDA;
inline constexpr std::uint32_t kBase_PAINT_Founder = 0x001DDB;
inline constexpr std::uint32_t kBase_PAINT_Gamblers = 0x001DDC;
inline constexpr std::uint32_t kBase_PAINT_StillLife = 0x001DDD;
inline constexpr std::uint32_t kBase_PAINT_Wheel = 0x001DDE;
inline constexpr std::uint32_t kBase_PAINT_Dibella01 = 0x00346D;
inline constexpr std::uint32_t kBase_PAINT_Dibella02 = 0x00346E;
inline constexpr std::uint32_t kBase_PAINT_Dibella03 = 0x00346F;
inline constexpr std::uint32_t kBase_CUP = 0x001DDF;
inline constexpr std::uint32_t kBase_DICECUP = 0x001DE0;
inline constexpr std::uint32_t kBase_LUCKY = 0x001DE1;
inline constexpr std::uint32_t kBase_VAULTDOOR = 0x001DE2;
inline constexpr std::uint32_t kBase_GATE = 0x001E35;
inline constexpr std::uint32_t kBase_DICETRAY = 0x0016FA;
inline constexpr std::uint32_t kBase_CARDSHOE = 0x0016FB;
inline constexpr std::uint32_t kBase_DISCARD = 0x0016FC;
inline constexpr std::uint32_t kBase_GUESTBOOK = 0x0018A5;
inline constexpr std::uint32_t kBase_MASSAGEMAT = 0x00286A;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_10 = 0x00292E;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_25 = 0x00292F;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_50 = 0x002930;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_20 = 0x002DD0;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_100 = 0x002DD1;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_200 = 0x002DD2;
inline constexpr std::uint32_t kBase_TTEXT_blackjack_500 = 0x002DD3;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_10 = 0x002931;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_25 = 0x002932;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_50 = 0x002933;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_100 = 0x002DD4;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_200 = 0x002DD5;
inline constexpr std::uint32_t kBase_TTEXT_dice_poker_500 = 0x002DD6;
inline constexpr std::uint32_t kBase_TTEXT_six_bones_10 = 0x002934;
inline constexpr std::uint32_t kBase_TTEXT_six_bones_25 = 0x002935;
inline constexpr std::uint32_t kBase_TTEXT_six_bones_50 = 0x002936;
inline constexpr std::uint32_t kBase_TTEXT_six_bones_100 = 0x002DD7;
inline constexpr std::uint32_t kBase_TTEXT_six_bones_200 = 0x002DD8;
inline constexpr std::uint32_t kBase_TTEXT_liars_dice_25 = 0x002BF9;
inline constexpr std::uint32_t kBase_TTEXT_liars_dice_50 = 0x002937;
inline constexpr std::uint32_t kBase_TTEXT_liars_dice_100 = 0x002938;
inline constexpr std::uint32_t kBase_TTEXT_liars_dice_200 = 0x002DD9;
inline constexpr std::uint32_t kBase_TTEXT_shell_25 = 0x002939;
inline constexpr std::uint32_t kBase_TTEXT_shell_50 = 0x002BFA;
inline constexpr std::uint32_t kBase_TTEXT_shell_100 = 0x002DDA;
inline constexpr std::uint32_t kBase_TTEXT_holdem_100 = 0x00293A;
inline constexpr std::uint32_t kBase_TTEXT_holdem_500 = 0x00293B;
inline constexpr std::uint32_t kBase_TTEXT_holdem_2500 = 0x00293C;
inline constexpr std::uint32_t kBase_TTEXT_holdem_5000 = 0x00293D;
inline constexpr std::uint32_t kBase_TTEXT_holdem_400 = 0x002E37;
inline constexpr std::uint32_t kBase_TTEXT_holdem_1000 = 0x002E2D;
inline constexpr std::uint32_t kBase_TTEXT_holdem_2000 = 0x002E38;
inline constexpr std::uint32_t kBase_TTEXT_holdem_4000 = 0x002E39;
inline constexpr std::uint32_t kBase_TTEXT_holdem_10000 = 0x002E2E;
inline constexpr std::uint32_t kBase_SPRING_TOWEL = 0x0028EA;
inline constexpr std::uint32_t kBase_JACKPOT_BOARD = 0x002961;
inline constexpr std::uint32_t kBase_COIN_PILE = 0x002962;
inline constexpr std::uint32_t kBase_GAZETTE_STAND = 0x002963;
inline constexpr std::uint32_t kBase_TROPHY_SHELF = 0x002964;
inline constexpr std::uint32_t kBase_TROPHY_CUP = 0x002965;
inline constexpr std::uint32_t kBase_TROPHY_PLAQUE = 0x002966;
inline constexpr std::uint32_t kBase_BELT_STAND = 0x002967;
inline constexpr std::uint32_t kBase_CHAMP_BELT = 0x002968;
inline constexpr std::uint32_t kBase_SPRING_LOCKER = 0x00295C;
inline constexpr std::uint32_t kBase_SIGN_DanceContest = 0x00295D;
inline constexpr std::uint32_t kBase_DIBELLASTATUE = 0x00286B;
inline constexpr std::uint32_t kBase_RULES_BOOK = 0x002976;
inline constexpr std::uint32_t kBase_SIGNALS_BOARD = 0x002977;
inline constexpr std::uint32_t kBase_LEDGER = 0x002862;
inline constexpr std::uint32_t kBase_SLATE = 0x0016FD;
inline constexpr std::uint32_t kBase_TOKEN_C = 0x0016FE;
inline constexpr std::uint32_t kBase_TOKEN_S = 0x0016FF;
inline constexpr std::uint32_t kBase_TOKEN_G = 0x001700;
inline constexpr std::uint32_t kBase_CHIPS5_1 = 0x001701;
inline constexpr std::uint32_t kBase_CHIPS5_5 = 0x001702;
inline constexpr std::uint32_t kBase_CHIPS5_10 = 0x001703;
inline constexpr std::uint32_t kBase_CHIPS10_1 = 0x001704;
inline constexpr std::uint32_t kBase_CHIPS10_5 = 0x001705;
inline constexpr std::uint32_t kBase_CHIPS10_10 = 0x001706;
inline constexpr std::uint32_t kBase_CHIPS25_1 = 0x001707;
inline constexpr std::uint32_t kBase_CHIPS25_5 = 0x001708;
inline constexpr std::uint32_t kBase_CHIPS25_10 = 0x001709;
inline constexpr std::uint32_t kBase_CHIPS50_1 = 0x00170A;
inline constexpr std::uint32_t kBase_CHIPS50_5 = 0x00170B;
inline constexpr std::uint32_t kBase_CHIPS50_10 = 0x00170C;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_1 = 0x001C98;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_5 = 0x001C99;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_10 = 0x001C9A;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_50 = 0x001C9B;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_100 = 0x001C9C;
inline constexpr std::uint32_t kBase_SLOT_JarlsFortune_20 = 0x00345F;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_1 = 0x001C9D;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_5 = 0x001C9E;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_10 = 0x001C9F;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_50 = 0x001CA0;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_100 = 0x001CA1;
inline constexpr std::uint32_t kBase_SLOT_SanguinesDelight_20 = 0x003460;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_1 = 0x001CA2;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_5 = 0x001CA3;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_10 = 0x001CA4;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_50 = 0x001CA5;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_100 = 0x001CA6;
inline constexpr std::uint32_t kBase_SLOT_EmperorsPurse_200 = 0x002DDB;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_1 = 0x001CA7;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_5 = 0x001CA8;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_10 = 0x001CA9;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_50 = 0x001CAA;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_100 = 0x001CAB;
inline constexpr std::uint32_t kBase_SLOT_MoonsugarCaravan_20 = 0x003461;
inline constexpr std::uint32_t kBase_DICE_DIE = 0x001ECF;
inline constexpr std::uint32_t kBase_LIARS_CUP = 0x001FA3;
inline constexpr std::uint32_t kBase_DICE_BTN_roll = 0x001ED0;
inline constexpr std::uint32_t kBase_DICE_BTN_again = 0x001ED1;
inline constexpr std::uint32_t kBase_DICE_BTN_bank = 0x001ED2;
inline constexpr std::uint32_t kBase_DICE_BTN_throw = 0x001ED3;
inline constexpr std::uint32_t kBase_DICE_BTN_next = 0x001ED4;
inline constexpr std::uint32_t kBase_DICE_BTN_quit = 0x001ED5;
inline constexpr std::uint32_t kBase_PSWORD1ST = 0x0024AD;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Main = 0x00269D;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Games = 0x00269E;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Fight = 0x00269F;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Spring = 0x0026A0;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Bloodmoon = 0x0033F5;
inline constexpr std::uint32_t kBase_CASINO_BANNER_Hunt = 0x0033F6;
inline constexpr std::uint32_t kBase_BTN_Fold = 0x0026FF;
inline constexpr std::uint32_t kBase_BTN_Check = 0x002700;
inline constexpr std::uint32_t kBase_BTN_Call = 0x002701;
inline constexpr std::uint32_t kBase_BTN_Raise = 0x002702;
inline constexpr std::uint32_t kBase_BTN_AllIn = 0x002703;
inline constexpr std::uint32_t kBase_BTN_Look = 0x002704;
inline constexpr std::uint32_t kBase_BTN_Deal = 0x002705;
inline constexpr std::uint32_t kBase_BTN_Hit = 0x002706;
inline constexpr std::uint32_t kBase_BTN_Stand = 0x002707;
inline constexpr std::uint32_t kBase_BTN_Double = 0x002708;
inline constexpr std::uint32_t kBase_BTN_Roll = 0x002709;
inline constexpr std::uint32_t kBase_BTN_Throw = 0x00270A;
inline constexpr std::uint32_t kBase_BTN_Keep = 0x00270B;
inline constexpr std::uint32_t kBase_BTN_Next = 0x00270C;
inline constexpr std::uint32_t kBase_BTN_Leave = 0x00270D;
inline constexpr std::uint32_t kBase_RAISEBOARD = 0x00270E;
inline constexpr std::uint32_t kBase_CRAB_MUD = 0x00347F;
inline constexpr std::uint32_t kBase_CASINO_RUG = 0x0026A1;
inline constexpr std::uint32_t kBase_CASINO_BANNERSTAND = 0x0026A2;
inline constexpr std::uint32_t kBase_MOSAIC = 0x002D00;
inline constexpr std::uint32_t kBase_PETALS = 0x002D01;
inline constexpr std::uint32_t kBase_CHIPSTACKS = 0x002D05;
inline constexpr std::uint32_t kBase_CARDSPREAD = 0x002D07;
inline constexpr std::uint32_t kBase_DOOR_CURTAIN = 0x002D08;
inline constexpr std::uint32_t kBase_PAINT_TowerDusk = 0x002D09;
inline constexpr std::uint32_t kBase_PAINT_Charter = 0x002D0A;
inline constexpr std::uint32_t kBase_RUG_FIGHT = 0x002D0B;
inline constexpr std::uint32_t kBase_RUG_SPRING = 0x002D0C;
inline constexpr std::uint32_t kBase_RUG_VIP = 0x002D0D;
inline constexpr std::uint32_t kBase_RUG_ROOM = 0x002D0E;
inline constexpr std::uint32_t kBase_RUNNER_CASINO = 0x002D0F;
inline constexpr std::uint32_t kBase_RUNNER_SPRING = 0x002D10;
inline constexpr std::uint32_t kBase_POSTER_Fighter1 = 0x002D11;
inline constexpr std::uint32_t kBase_POSTER_Fighter2 = 0x002D12;
inline constexpr std::uint32_t kBase_POSTER_Fighter3 = 0x002D13;
inline constexpr std::uint32_t kBase_POSTER_Fighter4 = 0x002D14;
inline constexpr std::uint32_t kBase_POSTER_Beasts01 = 0x003470;
inline constexpr std::uint32_t kBase_POSTER_Beasts02 = 0x003471;
inline constexpr std::uint32_t kBase_POSTER_Beasts03 = 0x003472;
inline constexpr std::uint32_t kBase_ROOMDOOR1 = 0x00172A;
inline constexpr std::uint32_t kBase_ROOMDOOR2 = 0x00172B;
inline constexpr std::uint32_t kBase_ROOMDOOR3 = 0x00172C;
inline constexpr std::uint32_t kBase_ROOMDOOR4 = 0x00172D;
inline constexpr std::uint32_t kBase_ROOMDOOR5 = 0x00172E;
inline constexpr std::uint32_t kBase_ROOMDOOR6 = 0x00172F;
inline constexpr std::uint32_t kBase_ROOMDOOR7 = 0x001730;
inline constexpr std::uint32_t kBase_ROOMDOOR8 = 0x001731;
inline constexpr std::uint32_t kBase_ROOMDOOR9 = 0x001732;
inline constexpr std::uint32_t kBase_ROOMDOOR10 = 0x001733;
inline constexpr std::uint32_t kBase_REF_BARMAID = 0x003431;
inline constexpr std::uint32_t kBase_REF_TROPHY_CUP1 = 0x000000;
inline constexpr std::uint32_t kBase_REF_TROPHY_CUP2 = 0x000000;
inline constexpr std::uint32_t kBase_REF_TROPHY_CUP3 = 0x000000;
inline constexpr std::uint32_t kBase_REF_TROPHY_PLAQUE1 = 0x000000;
inline constexpr std::uint32_t kBase_REF_TROPHY_PLAQUE2 = 0x000000;
inline constexpr std::uint32_t kBase_REF_TROPHY_PLAQUE3 = 0x000000;
inline constexpr std::uint32_t kBase_REF_CHAMP_BELT = 0x000000;
inline constexpr std::uint32_t kBase_REF_ROULETTE_CROUPIER = 0x001E53;
inline constexpr std::uint32_t kBase_REF_WHEEL_HOST = 0x002BAC;
inline constexpr std::uint32_t kBase_CELL_F2 = 0x000813;
inline constexpr std::uint32_t kBase_CELL_AR = 0x001159;
inline constexpr std::uint32_t kBase_REF_BARKEEP = 0x00342A;
inline constexpr std::uint32_t kBase_REF_BARKEEP_POKER = 0x00342C;
inline constexpr std::uint32_t kBase_REF_BARKEEP_LOUNGE = 0x00342E;
inline constexpr std::uint32_t kBase_REF_BARKEEP_VIP = 0x003430;
inline constexpr std::uint32_t kBase_REF_LENDER = 0x002580;
inline constexpr std::uint32_t kBase_REF_CLERK = 0x001E52;
inline constexpr std::uint32_t kBase_REF_BOOKIE_FIST = 0x00208B;
inline constexpr std::uint32_t kBase_REF_BOOKIE_SWORD = 0x00208C;
inline constexpr std::uint32_t kBase_REF_BOOKIE_ARENA = 0x0020D2;
inline constexpr std::uint32_t kBase_REF_GUARD = 0x00254C;
inline constexpr std::uint32_t kBase_REF_PITMASTER = 0x00345A;
inline constexpr std::uint32_t kBase_REF_BARKEEP_PIT = 0x003436;
inline constexpr std::uint32_t kBase_REF_TRADER_PIT = 0x003437;
inline constexpr std::uint32_t kBase_REF_CRABKEEPER = 0x003445;
inline constexpr std::uint32_t kBase_REF_GAUNTLETMASTER = 0x00345B;
inline constexpr std::uint32_t kBase_REF_DRUMMER_PIT1 = 0x0033D9;
inline constexpr std::uint32_t kBase_REF_DRUMMER_PIT2 = 0x0033DA;
inline constexpr std::uint32_t kBase_REF_CRAB1 = 0x003411;
inline constexpr std::uint32_t kBase_REF_CRAB2 = 0x003412;
inline constexpr std::uint32_t kBase_REF_CRAB3 = 0x003413;
inline constexpr std::uint32_t kBase_REF_CRAB4 = 0x003414;
inline constexpr std::uint32_t kBase_FACT_PITTEAM_A = 0x003442;
inline constexpr std::uint32_t kBase_FACT_PITTEAM_B = 0x003443;
inline constexpr std::uint32_t kBase_FACT_CROUP_STAND = 0x0034DE;
inline constexpr std::uint32_t kBase_DISCO0 = 0x002BF4;
inline constexpr std::uint32_t kBase_DISCO1 = 0x002BF5;
inline constexpr std::uint32_t kBase_DISCO2 = 0x002BF6;
inline constexpr std::uint32_t kBase_DISCO3 = 0x002BF7;
inline constexpr std::uint32_t kBase_CMUG0 = 0x0021E0;
inline constexpr std::uint32_t kBase_CROLL0_0 = 0x002289;
inline constexpr std::uint32_t kBase_CROLL0_1 = 0x00228A;
inline constexpr std::uint32_t kBase_CROLL0_2 = 0x00228B;
inline constexpr std::uint32_t kBase_CMUG1 = 0x0021E4;
inline constexpr std::uint32_t kBase_CROLL1_0 = 0x00228C;
inline constexpr std::uint32_t kBase_CROLL1_1 = 0x00228D;
inline constexpr std::uint32_t kBase_CROLL1_2 = 0x00228E;
inline constexpr std::uint32_t kBase_CMUG2 = 0x0021E8;
inline constexpr std::uint32_t kBase_CROLL2_0 = 0x00228F;
inline constexpr std::uint32_t kBase_CROLL2_1 = 0x002290;
inline constexpr std::uint32_t kBase_CROLL2_2 = 0x002291;
inline constexpr std::uint32_t kBase_CMUG3 = 0x0021EC;
inline constexpr std::uint32_t kBase_CROLL3_0 = 0x002292;
inline constexpr std::uint32_t kBase_CROLL3_1 = 0x002293;
inline constexpr std::uint32_t kBase_CROLL3_2 = 0x002294;
inline constexpr std::uint32_t kBase_CMUG4 = 0x0021F0;
inline constexpr std::uint32_t kBase_CROLL4_0 = 0x002295;
inline constexpr std::uint32_t kBase_CROLL4_1 = 0x002296;
inline constexpr std::uint32_t kBase_CROLL4_2 = 0x002297;
inline constexpr std::uint32_t kBase_CMUG5 = 0x0021F4;
inline constexpr std::uint32_t kBase_CROLL5_0 = 0x002298;
inline constexpr std::uint32_t kBase_CROLL5_1 = 0x002299;
inline constexpr std::uint32_t kBase_CROLL5_2 = 0x00229A;
inline constexpr std::uint32_t kBase_CELL_QUARTERS = 0x001740;
inline constexpr std::uint32_t kBaseBed = 0x021376;   // Skyrim.esm UpperBedDouble01
inline constexpr std::uint32_t kBase_CELL_SPRING = 0x001925;
inline constexpr std::uint32_t kBase_CELL_ROOM1 = 0x001928;
inline constexpr std::uint32_t kBase_SND_CARD_DEAL = 0x001D99;
inline constexpr std::uint32_t kBase_SND_CARDS_SHUFFLE = 0x001D9A;
inline constexpr std::uint32_t kBase_SND_CHIPS_BET = 0x001D9B;
inline constexpr std::uint32_t kBase_SND_CHIPS_WIN = 0x001D9C;
inline constexpr std::uint32_t kBase_SND_CROWD_BOO = 0x001D9D;
inline constexpr std::uint32_t kBase_SND_CROWD_LOOP = 0x001D9E;
inline constexpr std::uint32_t kBase_SND_DICE_ROLL = 0x001D9F;
inline constexpr std::uint32_t kBase_SND_DICE_SHAKE = 0x001DA0;
inline constexpr std::uint32_t kBase_SND_FIGHT_GONG = 0x001DA1;
inline constexpr std::uint32_t kBase_SND_GATE_CLOSE = 0x001DA2;
inline constexpr std::uint32_t kBase_SND_GATE_OPEN = 0x001DA3;
inline constexpr std::uint32_t kBase_SND_GUESTBOOK_WRITE = 0x001DA4;
inline constexpr std::uint32_t kBase_SND_HALL_AMBIENCE_LOOP = 0x001DA5;
inline constexpr std::uint32_t kBase_SND_JACKPOT_CARAVAN = 0x001DA6;
inline constexpr std::uint32_t kBase_SND_JACKPOT_EMPEROR = 0x001DA7;
inline constexpr std::uint32_t kBase_SND_JACKPOT_JARL = 0x001DA8;
inline constexpr std::uint32_t kBase_SND_JACKPOT_SANGUINE = 0x001DA9;
inline constexpr std::uint32_t kBase_SND_KWHEEL_SPIN_START = 0x001DAA;
inline constexpr std::uint32_t kBase_SND_KWHEEL_TICK = 0x001DAB;
inline constexpr std::uint32_t kBase_SND_KWHEEL_WIN = 0x001DAC;
inline constexpr std::uint32_t kBase_SND_MEAD_SLIDE = 0x001DAD;
inline constexpr std::uint32_t kBase_SND_ROULETTE_BALL_DROP = 0x001DAE;
inline constexpr std::uint32_t kBase_SND_ROULETTE_BALL_LOOP = 0x001DAF;
inline constexpr std::uint32_t kBase_SND_ROULETTE_BELL = 0x001DB0;
inline constexpr std::uint32_t kBase_SND_ROULETTE_SPIN_START = 0x001DB1;
inline constexpr std::uint32_t kBase_SND_SLOT_COIN_IN = 0x001DB2;
inline constexpr std::uint32_t kBase_SND_SLOT_JACKPOT = 0x001DB3;
inline constexpr std::uint32_t kBase_SND_SLOT_LEVER_BACK = 0x001DB4;
inline constexpr std::uint32_t kBase_SND_SLOT_LEVER_PULL = 0x001DB5;
inline constexpr std::uint32_t kBase_SND_SLOT_LOSE = 0x001DB6;
inline constexpr std::uint32_t kBase_SND_SLOT_REEL_STOP_1 = 0x001DB7;
inline constexpr std::uint32_t kBase_SND_SLOT_REEL_STOP_2 = 0x001DB8;
inline constexpr std::uint32_t kBase_SND_SLOT_REEL_STOP_3 = 0x001DB9;
inline constexpr std::uint32_t kBase_SND_SLOT_REELS_LOOP = 0x001DBA;
inline constexpr std::uint32_t kBase_SND_SLOT_WIN_BIG = 0x001DBB;
inline constexpr std::uint32_t kBase_SND_SLOT_WIN_SMALL = 0x001DBC;
inline constexpr std::uint32_t kBase_SND_SPRING_SPLASH = 0x001DBD;
inline constexpr std::uint32_t kBase_SND_SPRING_WATER_LOOP = 0x001DBE;
inline constexpr std::uint32_t kBase_SND_TARGET_BULLSEYE = 0x001DBF;
inline constexpr std::uint32_t kBase_SND_TARGET_HIT = 0x001DC0;
inline constexpr std::uint32_t kBase_SND_TARGET_MOVE_LOOP = 0x001DC1;
inline constexpr std::uint32_t kBase_SND_UI_BET_CLICK = 0x001DC2;
inline constexpr std::uint32_t kBase_SND_UI_CASH_OUT = 0x001DC3;
inline constexpr std::uint32_t kBase_SND_VAULT_OPEN = 0x001DC4;
inline constexpr std::uint32_t kBase_SND_VAULT_WHEEL = 0x001DC5;
inline constexpr std::uint32_t kBase_NPC_CLERK = 0x001E4C;
inline constexpr std::uint32_t kBase_NPC_CROUPIER = 0x001E4E;
inline constexpr std::uint32_t kBase_NPC_BARKEEP = 0x001E4F;
inline constexpr std::uint32_t kBase_NPC_BARMAID = 0x001E50;
inline constexpr std::uint32_t kBase_NPC_CROUPIER_F = 0x001EDB;
inline constexpr std::uint32_t kBase_NPC_GUEST01 = 0x001EDC;
inline constexpr std::uint32_t kBase_NPC_GUEST02 = 0x001EDD;
inline constexpr std::uint32_t kBase_NPC_GUEST03 = 0x001EDE;
inline constexpr std::uint32_t kBase_NPC_GUEST04 = 0x001EDF;
inline constexpr std::uint32_t kBase_NPC_GUEST05 = 0x001EE0;
inline constexpr std::uint32_t kBase_NPC_GUEST06 = 0x001EE1;
inline constexpr std::uint32_t kBase_NPC_GUEST07 = 0x001EE2;
inline constexpr std::uint32_t kBase_NPC_GUEST08 = 0x001EE3;
inline constexpr std::uint32_t kBase_NPC_GUEST09 = 0x001EE4;
inline constexpr std::uint32_t kBase_NPC_GUEST10 = 0x001EE5;
inline constexpr std::uint32_t kBase_NPC_GUEST11 = 0x001EE6;
inline constexpr std::uint32_t kBase_NPC_GUEST12 = 0x001EE7;
inline constexpr std::uint32_t kBase_NPC_GUEST13 = 0x0021F8;
inline constexpr std::uint32_t kBase_NPC_GUEST14 = 0x0021F9;
inline constexpr std::uint32_t kBase_NPC_GUEST15 = 0x0021FA;
inline constexpr std::uint32_t kBase_NPC_GUEST16 = 0x0021FB;
inline constexpr std::uint32_t kBase_NPC_GUEST17 = 0x0021FC;
inline constexpr std::uint32_t kBase_NPC_GUEST18 = 0x0021FD;
inline constexpr std::uint32_t kBase_NPC_GUEST19 = 0x0021FE;
inline constexpr std::uint32_t kBase_NPC_GUEST20 = 0x0021FF;
inline constexpr std::uint32_t kBase_NPC_GUEST21 = 0x00221C;
inline constexpr std::uint32_t kBase_NPC_GUEST22 = 0x00221D;
inline constexpr std::uint32_t kBase_NPC_GUEST23 = 0x00221E;
inline constexpr std::uint32_t kBase_NPC_GUEST24 = 0x00221F;
inline constexpr std::uint32_t kBase_NPC_GUEST25 = 0x002220;
inline constexpr std::uint32_t kBase_NPC_GUEST26 = 0x002221;
inline constexpr std::uint32_t kBase_NPC_GUEST27 = 0x002228;
inline constexpr std::uint32_t kBase_NPC_GUEST28 = 0x002229;
inline constexpr std::uint32_t kBase_NPC_GUEST29 = 0x00222A;
inline constexpr std::uint32_t kBase_NPC_GUEST30 = 0x00222B;
inline constexpr std::uint32_t kBase_NPC_GUEST31 = 0x00222C;
inline constexpr std::uint32_t kBase_NPC_GUEST32 = 0x00222D;
inline constexpr std::uint32_t kBase_NPC_GUEST33 = 0x00222E;
inline constexpr std::uint32_t kBase_NPC_GUEST34 = 0x00222F;
inline constexpr std::uint32_t kBase_NPC_GUEST35 = 0x002230;
inline constexpr std::uint32_t kBase_NPC_GUEST36 = 0x002231;
inline constexpr std::uint32_t kBase_NPC_GUEST37 = 0x002E41;
inline constexpr std::uint32_t kBase_NPC_GUEST38 = 0x002E42;
inline constexpr std::uint32_t kBase_NPC_GUEST39 = 0x002E43;
inline constexpr std::uint32_t kBase_NPC_GUEST40 = 0x002E44;
inline constexpr std::uint32_t kBase_NPC_GUEST41 = 0x002E45;
inline constexpr std::uint32_t kBase_NPC_GUEST42 = 0x002E46;
inline constexpr std::uint32_t kBase_NPC_GUEST43 = 0x002E47;
inline constexpr std::uint32_t kBase_NPC_GUEST44 = 0x002E48;
inline constexpr std::uint32_t kBase_NPC_GUEST45 = 0x002E49;
inline constexpr std::uint32_t kBase_NPC_GUEST46 = 0x002E4A;
inline constexpr std::uint32_t kBase_NPC_GUEST47 = 0x002E4B;
inline constexpr std::uint32_t kBase_NPC_GUEST48 = 0x002E4C;
inline constexpr std::uint32_t kBase_NPC_GUEST49 = 0x002E4D;
inline constexpr std::uint32_t kBase_NPC_GUEST50 = 0x002E4E;
inline constexpr std::uint32_t kBase_NPC_GUEST51 = 0x002E4F;
inline constexpr std::uint32_t kBase_NPC_GUEST52 = 0x002E50;
inline constexpr std::uint32_t kBase_NPC_GUEST53 = 0x002E51;
inline constexpr std::uint32_t kBase_NPC_GUEST54 = 0x002E52;
inline constexpr std::uint32_t kBase_NPC_GUEST55 = 0x002E53;
inline constexpr std::uint32_t kBase_NPC_GUEST56 = 0x002E54;
inline constexpr std::uint32_t kBase_NPC_GUEST57 = 0x002E55;
inline constexpr std::uint32_t kBase_NPC_GUEST58 = 0x002E56;
inline constexpr std::uint32_t kBase_NPC_GUEST59 = 0x002E57;
inline constexpr std::uint32_t kBase_NPC_GUEST60 = 0x002E58;
inline constexpr std::uint32_t kBase_NPC_GUEST61 = 0x002E59;
inline constexpr std::uint32_t kBase_NPC_GUEST62 = 0x002E5A;
inline constexpr std::uint32_t kBase_NPC_GUEST63 = 0x002E5B;
inline constexpr std::uint32_t kBase_NPC_GUEST64 = 0x002E5C;
inline constexpr std::uint32_t kBase_NPC_GUEST65 = 0x002E5D;
inline constexpr std::uint32_t kBase_NPC_GUEST66 = 0x002E5E;
inline constexpr std::uint32_t kBase_NPC_GUEST67 = 0x002E5F;
inline constexpr std::uint32_t kBase_NPC_GUEST68 = 0x002E60;
inline constexpr std::uint32_t kBase_NPC_GUEST69 = 0x002E61;
inline constexpr std::uint32_t kBase_NPC_GUEST70 = 0x002E62;
inline constexpr std::uint32_t kBase_NPC_GUEST71 = 0x002E63;
inline constexpr std::uint32_t kBase_NPC_GUEST72 = 0x002E64;
inline constexpr std::uint32_t kBase_NPC_GUEST73 = 0x002E65;
inline constexpr std::uint32_t kBase_NPC_GUEST74 = 0x002E66;
inline constexpr std::uint32_t kBase_NPC_GUEST75 = 0x002E67;
inline constexpr std::uint32_t kBase_NPC_GUEST76 = 0x002E68;
inline constexpr std::uint32_t kBase_NPC_GUEST77 = 0x002E69;
inline constexpr std::uint32_t kBase_NPC_GUEST78 = 0x002E6A;
inline constexpr std::uint32_t kBase_NPC_GUEST79 = 0x002E6B;
inline constexpr std::uint32_t kBase_NPC_GUEST80 = 0x002E6C;
inline constexpr std::uint32_t kBase_NPC_GUEST81 = 0x002E6D;
inline constexpr std::uint32_t kBase_NPC_GUEST82 = 0x002E6E;
inline constexpr std::uint32_t kBase_NPC_GUEST83 = 0x002E6F;
inline constexpr std::uint32_t kBase_NPC_GUEST84 = 0x002E70;
inline constexpr std::uint32_t kBase_NPC_GUEST85 = 0x002E71;
inline constexpr std::uint32_t kBase_NPC_GUEST86 = 0x002E72;
inline constexpr std::uint32_t kBase_NPC_GUEST87 = 0x002E73;
inline constexpr std::uint32_t kBase_NPC_GUEST88 = 0x002E74;
inline constexpr std::uint32_t kBase_NPC_GUEST89 = 0x002E75;
inline constexpr std::uint32_t kBase_NPC_GUEST90 = 0x002E76;
inline constexpr std::uint32_t kBase_NPC_GUEST91 = 0x002E77;
inline constexpr std::uint32_t kBase_NPC_GUEST92 = 0x002E78;
inline constexpr std::uint32_t kBase_NPC_GUEST93 = 0x002E79;
inline constexpr std::uint32_t kBase_NPC_GUEST94 = 0x002E7A;
inline constexpr std::uint32_t kBase_NPC_GUEST95 = 0x002E7B;
inline constexpr std::uint32_t kBase_NPC_GUEST96 = 0x002E7C;
inline constexpr std::uint32_t kBase_NPC_GUEST97 = 0x002E7D;
inline constexpr std::uint32_t kBase_NPC_GUEST98 = 0x002E7E;
inline constexpr std::uint32_t kBase_NPC_GUEST99 = 0x002E7F;
inline constexpr std::uint32_t kBase_NPC_GUEST100 = 0x002E80;
inline constexpr std::uint32_t kBase_NPC_GUEST101 = 0x002E81;
inline constexpr std::uint32_t kBase_NPC_GUEST102 = 0x002E82;
inline constexpr std::uint32_t kBase_NPC_GUEST103 = 0x002E83;
inline constexpr std::uint32_t kBase_NPC_GUEST104 = 0x002E84;
inline constexpr std::uint32_t kBase_NPC_GUEST105 = 0x002E85;
inline constexpr std::uint32_t kBase_NPC_GUEST106 = 0x002E86;
inline constexpr std::uint32_t kBase_NPC_GUEST107 = 0x002E87;
inline constexpr std::uint32_t kBase_NPC_GUEST108 = 0x002E88;
inline constexpr std::uint32_t kBase_NPC_GUEST109 = 0x002E89;
inline constexpr std::uint32_t kBase_NPC_GUEST110 = 0x002E8A;
inline constexpr std::uint32_t kBase_NPC_GUEST111 = 0x002E8B;
inline constexpr std::uint32_t kBase_NPC_GUEST112 = 0x002E8C;
inline constexpr std::uint32_t kBase_NPC_GUEST113 = 0x002E8D;
inline constexpr std::uint32_t kBase_NPC_GUEST114 = 0x002E8E;
inline constexpr std::uint32_t kBase_NPC_GUEST115 = 0x002E8F;
inline constexpr std::uint32_t kBase_NPC_GUEST116 = 0x002E90;
inline constexpr std::uint32_t kBase_NPC_GUEST117 = 0x002E91;
inline constexpr std::uint32_t kBase_NPC_GUEST118 = 0x002E92;
inline constexpr std::uint32_t kBase_NPC_GUEST119 = 0x002E93;
inline constexpr std::uint32_t kBase_NPC_GUEST120 = 0x003360;
inline constexpr std::uint32_t kBase_NPC_GUEST121 = 0x003361;
inline constexpr std::uint32_t kBase_NPC_GUEST122 = 0x003362;
inline constexpr std::uint32_t kBase_NPC_GUEST123 = 0x003363;
inline constexpr std::uint32_t kBase_NPC_GUEST124 = 0x003364;
inline constexpr std::uint32_t kBase_NPC_GUEST125 = 0x003365;
inline constexpr std::uint32_t kBase_NPC_GUEST126 = 0x003366;
inline constexpr std::uint32_t kBase_NPC_GUEST127 = 0x003367;
inline constexpr std::uint32_t kBase_NPC_GUEST128 = 0x003368;
inline constexpr std::uint32_t kBase_NPC_GUEST129 = 0x003369;
inline constexpr std::uint32_t kBase_NPC_GUEST130 = 0x00336A;
inline constexpr std::uint32_t kBase_NPC_GUEST131 = 0x00336B;
inline constexpr std::uint32_t kBase_NPC_GUEST132 = 0x00336C;
inline constexpr std::uint32_t kBase_NPC_GUEST133 = 0x00336D;
inline constexpr std::uint32_t kBase_NPC_GUEST134 = 0x00336E;
inline constexpr std::uint32_t kBase_NPC_GUEST135 = 0x00336F;
inline constexpr std::uint32_t kBase_NPC_GUEST136 = 0x003370;
inline constexpr std::uint32_t kBase_NPC_GUEST137 = 0x003371;
inline constexpr std::uint32_t kBase_NPC_GUEST138 = 0x003372;
inline constexpr std::uint32_t kBase_NPC_GUEST139 = 0x003373;
inline constexpr std::uint32_t kBase_NPC_GUEST140 = 0x003374;
inline constexpr std::uint32_t kBase_NPC_GUEST141 = 0x003375;
inline constexpr std::uint32_t kBase_NPC_GUEST142 = 0x003376;
inline constexpr std::uint32_t kBase_NPC_GUEST143 = 0x003377;
inline constexpr std::uint32_t kBase_NPC_FIGHTER1 = 0x002079;
inline constexpr std::uint32_t kBase_NPC_FIGHTER2 = 0x00207A;
inline constexpr std::uint32_t kBase_NPC_FIGHTER3 = 0x00207B;
inline constexpr std::uint32_t kBase_NPC_FIGHTER4 = 0x00207C;
inline constexpr std::uint32_t kBase_NPC_FIGHTER5 = 0x00207D;
inline constexpr std::uint32_t kBase_NPC_FIGHTER6 = 0x00207E;
inline constexpr std::uint32_t kBase_NPC_FIGHTER7 = 0x00207F;
inline constexpr std::uint32_t kBase_NPC_FIGHTER8 = 0x002080;
inline constexpr std::uint32_t kBase_NPC_FIGHTER9 = 0x002099;
inline constexpr std::uint32_t kBase_NPC_FIGHTER10 = 0x00209A;
inline constexpr std::uint32_t kBase_NPC_FIGHTER11 = 0x00209B;
inline constexpr std::uint32_t kBase_NPC_FIGHTER12 = 0x00209C;
inline constexpr std::uint32_t kBase_NPC_FIGHTER13 = 0x00209D;
inline constexpr std::uint32_t kBase_NPC_FIGHTER14 = 0x00209E;
inline constexpr std::uint32_t kBase_NPC_FIGHTER15 = 0x00209F;
inline constexpr std::uint32_t kBase_NPC_FIGHTER16 = 0x0020A0;
inline constexpr std::uint32_t kBase_NPC_BOOKIE_FIST = 0x002081;
inline constexpr std::uint32_t kBase_NPC_BOOKIE_SWORD = 0x002082;
inline constexpr std::uint32_t kBase_NPC_BOOKIE_ARENA = 0x0020CB;
inline constexpr std::uint32_t kBase_NPC_RANGEMASTER = 0x0020DA;
inline constexpr std::uint32_t kBase_NPC_LENDER = 0x002200;
inline constexpr std::uint32_t kBase_NPC_GUARD = 0x0024A9;
inline constexpr std::uint32_t kBase_NPC_BARKEEP_POKER = 0x00257C;
inline constexpr std::uint32_t kBase_NPC_BARKEEP_LOUNGE = 0x00257D;
inline constexpr std::uint32_t kBase_NPC_BARKEEP_VIP = 0x00257E;
inline constexpr std::uint32_t kBase_NPC_BARD_LOUNGE = 0x001FA7;
inline constexpr std::uint32_t kBase_NPC_BARD_VIP = 0x001FA8;
inline constexpr std::uint32_t kBase_NPC_BARD_HALL = 0x002BAE;
inline constexpr std::uint32_t kBase_NPC_LUTIST = 0x001FA9;
inline constexpr std::uint32_t kBase_NPC_FLUTIST = 0x001FAA;
inline constexpr std::uint32_t kBase_NPC_DRUMMER = 0x001FAB;
inline constexpr std::uint32_t kBase_NPC_DANCER1 = 0x001FAC;
inline constexpr std::uint32_t kBase_NPC_DANCER2 = 0x001FAD;
inline constexpr std::uint32_t kBase_NPC_DANCER3 = 0x001FAE;
inline constexpr std::uint32_t kBase_NPC_DANCER4 = 0x0020EC;
inline constexpr std::uint32_t kBase_NPC_DANCER5 = 0x0020ED;
inline constexpr std::uint32_t kBase_NPC_DANCER6 = 0x0020EE;
inline constexpr std::uint32_t kBase_NPC_DANCER7 = 0x0020EF;
inline constexpr std::uint32_t kBase_NPC_DANCER8 = 0x0020F0;
inline constexpr std::uint32_t kBase_NPC_DANCER9 = 0x0020F1;
inline constexpr std::uint32_t kBase_NPC_DANCER10 = 0x0020F2;
inline constexpr std::uint32_t kBase_NPC_PATRON1 = 0x0020F3;
inline constexpr std::uint32_t kBase_NPC_PATRON2 = 0x0020F4;
inline constexpr std::uint32_t kBase_NPC_PATRON3 = 0x0020F5;
inline constexpr std::uint32_t kBase_NPC_PATRON4 = 0x0020F6;
inline constexpr std::uint32_t kBase_NPC_PATRON5 = 0x0020F7;
inline constexpr std::uint32_t kBase_NPC_PATRON6 = 0x0020F8;
inline constexpr std::uint32_t kBase_NPC_PATRON7 = 0x0020F9;
inline constexpr std::uint32_t kBase_NPC_BATHER1 = 0x002635;
inline constexpr std::uint32_t kBase_NPC_BATHER2 = 0x002636;
inline constexpr std::uint32_t kBase_NPC_BATHER3 = 0x002637;
inline constexpr std::uint32_t kBase_NPC_BATHER4 = 0x002638;
inline constexpr std::uint32_t kBase_NPC_BATHER5 = 0x00286C;
inline constexpr std::uint32_t kBase_NPC_BATHER6 = 0x00286D;
inline constexpr std::uint32_t kBase_NPC_BATHER7 = 0x00286E;
inline constexpr std::uint32_t kBase_NPC_BATHER8 = 0x00286F;
inline constexpr std::uint32_t kBase_NPC_BATHER9 = 0x002870;
inline constexpr std::uint32_t kBase_NPC_BATHER10 = 0x002871;
inline constexpr std::uint32_t kBase_NPC_BATHER11 = 0x002872;
inline constexpr std::uint32_t kBase_NPC_BATHER12 = 0x002873;
inline constexpr std::uint32_t kBase_NPC_BATHER13 = 0x002D15;
inline constexpr std::uint32_t kBase_NPC_BATHER14 = 0x002D16;
inline constexpr std::uint32_t kBase_NPC_BATHER15 = 0x002D17;
inline constexpr std::uint32_t kBase_NPC_BATHER16 = 0x002D18;
inline constexpr std::uint32_t kBase_NPC_MASSEUSE = 0x0028A9;
inline constexpr std::uint32_t kBase_NPC_DANCE_HOST = 0x00293E;
inline constexpr std::uint32_t kBase_NPC_SPRING_LUTIST = 0x0028EB;
inline constexpr std::uint32_t kBase_NPC_SPRING_ATTENDANT = 0x002874;
inline constexpr std::uint32_t kBase_NPC_PITMASTER = 0x003378;
inline constexpr std::uint32_t kBase_NPC_CRABKEEPER = 0x00341B;
inline constexpr std::uint32_t kBase_NPC_GAUNTLETMASTER = 0x00341C;
inline constexpr std::uint32_t kBase_NPC_BARKEEP_PIT = 0x003379;
inline constexpr std::uint32_t kBase_NPC_TRADER_PIT = 0x00337A;
inline constexpr std::uint32_t kBase_NPC_DRUMMER_PIT1 = 0x00337B;
inline constexpr std::uint32_t kBase_NPC_DRUMMER_PIT2 = 0x00337C;
inline constexpr std::uint32_t kBase_NPC_CRAB1 = 0x00340D;
inline constexpr std::uint32_t kBase_NPC_CRAB2 = 0x00340E;
inline constexpr std::uint32_t kBase_NPC_CRAB3 = 0x00340F;
inline constexpr std::uint32_t kBase_NPC_CRAB4 = 0x003410;
inline constexpr std::uint32_t kBase_NPC_BEAST_0 = 0x00341D;
inline constexpr std::uint32_t kBase_NPC_BEAST_1 = 0x00341E;
inline constexpr std::uint32_t kBase_NPC_BEAST_2 = 0x00341F;
inline constexpr std::uint32_t kBase_NPC_BEAST_3 = 0x003420;
inline constexpr std::uint32_t kBase_NPC_BEAST_4 = 0x003421;
inline constexpr std::uint32_t kBase_NPC_BEAST_5 = 0x003422;
inline constexpr std::uint32_t kBase_NPC_BEAST_6 = 0x003423;
inline constexpr std::uint32_t kBase_NPC_BEAST_7 = 0x003424;
inline constexpr std::uint32_t kBase_NPC_BEAST_8 = 0x003425;
inline constexpr std::uint32_t kBase_NPC_BEAST_9 = 0x003426;
inline constexpr std::uint32_t kBase_NPC_BEAST_10 = 0x003427;
inline constexpr std::uint32_t kBase_NPC_BEAST_11 = 0x003428;
inline constexpr std::uint32_t kBase_NPC_BEAST_12 = 0x003429;
inline constexpr std::uint32_t kBase_GUESTREF01 = 0x002F3C;
inline constexpr std::uint32_t kBase_GUESTREF02 = 0x002F3D;
inline constexpr std::uint32_t kBase_GUESTREF03 = 0x002F3E;
inline constexpr std::uint32_t kBase_GUESTREF04 = 0x002F3F;
inline constexpr std::uint32_t kBase_GUESTREF05 = 0x002F40;
inline constexpr std::uint32_t kBase_GUESTREF06 = 0x002F41;
inline constexpr std::uint32_t kBase_GUESTREF07 = 0x002EDF;
inline constexpr std::uint32_t kBase_GUESTREF08 = 0x002EE0;
inline constexpr std::uint32_t kBase_GUESTREF09 = 0x002EE1;
inline constexpr std::uint32_t kBase_GUESTREF10 = 0x002EE2;
inline constexpr std::uint32_t kBase_GUESTREF11 = 0x002EE3;
inline constexpr std::uint32_t kBase_GUESTREF12 = 0x002EE4;
inline constexpr std::uint32_t kBase_GUESTREF13 = 0x002EE5;
inline constexpr std::uint32_t kBase_GUESTREF14 = 0x002EE6;
inline constexpr std::uint32_t kBase_GUESTREF15 = 0x002EE7;
inline constexpr std::uint32_t kBase_GUESTREF16 = 0x002EE8;
inline constexpr std::uint32_t kBase_GUESTREF17 = 0x002EE9;
inline constexpr std::uint32_t kBase_GUESTREF18 = 0x002EEA;
inline constexpr std::uint32_t kBase_GUESTREF19 = 0x002EEB;
inline constexpr std::uint32_t kBase_GUESTREF20 = 0x002EEC;
inline constexpr std::uint32_t kBase_GUESTREF21 = 0x002EED;
inline constexpr std::uint32_t kBase_GUESTREF22 = 0x002EEE;
inline constexpr std::uint32_t kBase_GUESTREF23 = 0x002EEF;
inline constexpr std::uint32_t kBase_GUESTREF24 = 0x002EF0;
inline constexpr std::uint32_t kBase_GUESTREF25 = 0x002EF1;
inline constexpr std::uint32_t kBase_GUESTREF26 = 0x002EF2;
inline constexpr std::uint32_t kBase_GUESTREF27 = 0x002EF3;
inline constexpr std::uint32_t kBase_GUESTREF28 = 0x002EAC;
inline constexpr std::uint32_t kBase_GUESTREF29 = 0x002EAD;
inline constexpr std::uint32_t kBase_GUESTREF30 = 0x002EAE;
inline constexpr std::uint32_t kBase_GUESTREF31 = 0x002EAF;
inline constexpr std::uint32_t kBase_GUESTREF32 = 0x002EB0;
inline constexpr std::uint32_t kBase_GUESTREF33 = 0x002EB1;
inline constexpr std::uint32_t kBase_GUESTREF34 = 0x002EB2;
inline constexpr std::uint32_t kBase_GUESTREF35 = 0x002EB3;
inline constexpr std::uint32_t kBase_GUESTREF36 = 0x002EB4;
inline constexpr std::uint32_t kBase_GUESTREF37 = 0x002EB5;
inline constexpr std::uint32_t kBase_GUESTREF38 = 0x002EB6;
inline constexpr std::uint32_t kBase_GUESTREF39 = 0x002F06;
inline constexpr std::uint32_t kBase_GUESTREF40 = 0x002F07;
inline constexpr std::uint32_t kBase_GUESTREF41 = 0x002F08;
inline constexpr std::uint32_t kBase_GUESTREF42 = 0x002F09;
inline constexpr std::uint32_t kBase_GUESTREF43 = 0x002F0A;
inline constexpr std::uint32_t kBase_GUESTREF44 = 0x002F0B;
inline constexpr std::uint32_t kBase_GUESTREF45 = 0x002F0C;
inline constexpr std::uint32_t kBase_GUESTREF46 = 0x002F66;
inline constexpr std::uint32_t kBase_GUESTREF47 = 0x002F67;
inline constexpr std::uint32_t kBase_GUESTREF48 = 0x002F68;
inline constexpr std::uint32_t kBase_GUESTREF49 = 0x002F69;
inline constexpr std::uint32_t kBase_GUESTREF50 = 0x002F6A;
inline constexpr std::uint32_t kBase_GUESTREF51 = 0x002F6B;
inline constexpr std::uint32_t kBase_GUESTREF52 = 0x002F6C;
inline constexpr std::uint32_t kBase_GUESTREF53 = 0x002F6D;
inline constexpr std::uint32_t kBase_GUESTREF54 = 0x002F6E;
inline constexpr std::uint32_t kBase_GUESTREF55 = 0x002F6F;
inline constexpr std::uint32_t kBase_GUESTREF56 = 0x002F70;
inline constexpr std::uint32_t kBase_GUESTREF57 = 0x002F71;
inline constexpr std::uint32_t kBase_GUESTREF58 = 0x002F72;
inline constexpr std::uint32_t kBase_GUESTREF59 = 0x002F73;
inline constexpr std::uint32_t kBase_GUESTREF60 = 0x002F74;
inline constexpr std::uint32_t kBase_GUESTREF61 = 0x002F75;
inline constexpr std::uint32_t kBase_GUESTREF62 = 0x002F76;
inline constexpr std::uint32_t kBase_GUESTREF63 = 0x002F77;
inline constexpr std::uint32_t kBase_GUESTREF64 = 0x002F78;
inline constexpr std::uint32_t kBase_GUESTREF65 = 0x002F79;
inline constexpr std::uint32_t kBase_GUESTREF66 = 0x002F7A;
inline constexpr std::uint32_t kBase_GUESTREF67 = 0x002F7B;
inline constexpr std::uint32_t kBase_GUESTREF68 = 0x002F7C;
inline constexpr std::uint32_t kBase_GUESTREF69 = 0x002F7D;
inline constexpr std::uint32_t kBase_GUESTREF70 = 0x002EB7;
inline constexpr std::uint32_t kBase_GUESTREF71 = 0x002EB8;
inline constexpr std::uint32_t kBase_GUESTREF72 = 0x002EB9;
inline constexpr std::uint32_t kBase_GUESTREF73 = 0x002EBA;
inline constexpr std::uint32_t kBase_GUESTREF74 = 0x002EBB;
inline constexpr std::uint32_t kBase_GUESTREF75 = 0x002EBC;
inline constexpr std::uint32_t kBase_GUESTREF76 = 0x002EBD;
inline constexpr std::uint32_t kBase_GUESTREF77 = 0x002EBE;
inline constexpr std::uint32_t kBase_GUESTREF78 = 0x002F0D;
inline constexpr std::uint32_t kBase_GUESTREF79 = 0x002F7E;
inline constexpr std::uint32_t kBase_GUESTREF80 = 0x002F7F;
inline constexpr std::uint32_t kBase_GUESTREF81 = 0x002F80;
inline constexpr std::uint32_t kBase_GUESTREF82 = 0x002F81;
inline constexpr std::uint32_t kBase_GUESTREF83 = 0x002F18;
inline constexpr std::uint32_t kBase_GUESTREF84 = 0x002F19;
inline constexpr std::uint32_t kBase_GUESTREF85 = 0x002F1A;
inline constexpr std::uint32_t kBase_GUESTREF86 = 0x002F1B;
inline constexpr std::uint32_t kBase_GUESTREF87 = 0x002F1C;
inline constexpr std::uint32_t kBase_GUESTREF88 = 0x002F1D;
inline constexpr std::uint32_t kBase_GUESTREF89 = 0x002F1E;
inline constexpr std::uint32_t kBase_GUESTREF90 = 0x002F2A;
inline constexpr std::uint32_t kBase_GUESTREF91 = 0x002F2B;
inline constexpr std::uint32_t kBase_GUESTREF92 = 0x002F2C;
inline constexpr std::uint32_t kBase_GUESTREF93 = 0x002F2D;
inline constexpr std::uint32_t kBase_GUESTREF94 = 0x002F2E;
inline constexpr std::uint32_t kBase_GUESTREF95 = 0x002F2F;
inline constexpr std::uint32_t kBase_GUESTREF96 = 0x002F30;
inline constexpr std::uint32_t kBase_GUESTREF97 = 0x002F31;
inline constexpr std::uint32_t kBase_GUESTREF98 = 0x002F46;
inline constexpr std::uint32_t kBase_GUESTREF99 = 0x002F47;
inline constexpr std::uint32_t kBase_GUESTREF100 = 0x002EBF;
inline constexpr std::uint32_t kBase_GUESTREF101 = 0x002EC0;
inline constexpr std::uint32_t kBase_GUESTREF102 = 0x002EC1;
inline constexpr std::uint32_t kBase_GUESTREF103 = 0x002EF4;
inline constexpr std::uint32_t kBase_GUESTREF104 = 0x002EF5;
inline constexpr std::uint32_t kBase_GUESTREF105 = 0x002EF6;
inline constexpr std::uint32_t kBase_GUESTREF106 = 0x002EF7;
inline constexpr std::uint32_t kBase_GUESTREF107 = 0x002EF8;
inline constexpr std::uint32_t kBase_GUESTREF108 = 0x002EF9;
inline constexpr std::uint32_t kBase_GUESTREF109 = 0x002EFA;
inline constexpr std::uint32_t kBase_GUESTREF110 = 0x002EFB;
inline constexpr std::uint32_t kBase_GUESTREF111 = 0x002F0E;
inline constexpr std::uint32_t kBase_GUESTREF112 = 0x002F0F;
inline constexpr std::uint32_t kBase_GUESTREF113 = 0x002F82;
inline constexpr std::uint32_t kBase_GUESTREF114 = 0x002F83;
inline constexpr std::uint32_t kBase_GUESTREF115 = 0x002F42;
inline constexpr std::uint32_t kBase_GUESTREF116 = 0x002F43;
inline constexpr std::uint32_t kBase_GUESTREF117 = 0x002F32;
inline constexpr std::uint32_t kBase_GUESTREF118 = 0x002F33;
inline constexpr std::uint32_t kBase_GUESTREF119 = 0x002F1F;
inline constexpr std::uint32_t kBase_GUESTREF120 = 0x0033DB;
inline constexpr std::uint32_t kBase_GUESTREF121 = 0x0033DC;
inline constexpr std::uint32_t kBase_GUESTREF122 = 0x00345C;
inline constexpr std::uint32_t kBase_GUESTREF123 = 0x0033DE;
inline constexpr std::uint32_t kBase_GUESTREF124 = 0x00345D;
inline constexpr std::uint32_t kBase_GUESTREF125 = 0x0033E0;
inline constexpr std::uint32_t kBase_GUESTREF126 = 0x0033E1;
inline constexpr std::uint32_t kBase_GUESTREF127 = 0x0033E2;
inline constexpr std::uint32_t kBase_GUESTREF128 = 0x0033E3;
inline constexpr std::uint32_t kBase_GUESTREF129 = 0x0033E4;
inline constexpr std::uint32_t kBase_GUESTREF130 = 0x0033E5;
inline constexpr std::uint32_t kBase_GUESTREF131 = 0x0033E6;
inline constexpr std::uint32_t kBase_GUESTREF132 = 0x0033E7;
inline constexpr std::uint32_t kBase_GUESTREF133 = 0x0033E8;
inline constexpr std::uint32_t kBase_GUESTREF134 = 0x0033E9;
inline constexpr std::uint32_t kBase_GUESTREF135 = 0x0033EA;
inline constexpr std::uint32_t kBase_GUESTREF136 = 0x0033EB;
inline constexpr std::uint32_t kBase_GUESTREF137 = 0x0033EC;
inline constexpr std::uint32_t kBase_GUESTREF138 = 0x0033ED;
inline constexpr std::uint32_t kBase_GUESTREF139 = 0x0033EE;
inline constexpr std::uint32_t kBase_GUESTREF140 = 0x0033EF;
inline constexpr std::uint32_t kBase_GUESTREF141 = 0x0033F0;
inline constexpr std::uint32_t kBase_GUESTREF142 = 0x0033F1;
inline constexpr std::uint32_t kBase_GUESTREF143 = 0x0033F2;
inline constexpr std::uint32_t kBase_GUESTHOME01 = 0x002F34;
inline constexpr std::uint32_t kBase_GUESTHOME02 = 0x002F35;
inline constexpr std::uint32_t kBase_GUESTHOME03 = 0x002F36;
inline constexpr std::uint32_t kBase_GUESTHOME04 = 0x002F37;
inline constexpr std::uint32_t kBase_GUESTHOME05 = 0x002F38;
inline constexpr std::uint32_t kBase_GUESTHOME06 = 0x002F39;
inline constexpr std::uint32_t kBase_GUESTHOME07 = 0x002EC2;
inline constexpr std::uint32_t kBase_GUESTHOME08 = 0x002EC3;
inline constexpr std::uint32_t kBase_GUESTHOME09 = 0x002EC4;
inline constexpr std::uint32_t kBase_GUESTHOME10 = 0x002EC5;
inline constexpr std::uint32_t kBase_GUESTHOME11 = 0x002EC6;
inline constexpr std::uint32_t kBase_GUESTHOME12 = 0x002EC7;
inline constexpr std::uint32_t kBase_GUESTHOME13 = 0x002EC8;
inline constexpr std::uint32_t kBase_GUESTHOME14 = 0x002EC9;
inline constexpr std::uint32_t kBase_GUESTHOME15 = 0x002ECA;
inline constexpr std::uint32_t kBase_GUESTHOME16 = 0x002ECB;
inline constexpr std::uint32_t kBase_GUESTHOME17 = 0x002ECC;
inline constexpr std::uint32_t kBase_GUESTHOME18 = 0x002ECD;
inline constexpr std::uint32_t kBase_GUESTHOME19 = 0x002ECE;
inline constexpr std::uint32_t kBase_GUESTHOME20 = 0x002ECF;
inline constexpr std::uint32_t kBase_GUESTHOME21 = 0x002ED0;
inline constexpr std::uint32_t kBase_GUESTHOME22 = 0x002ED1;
inline constexpr std::uint32_t kBase_GUESTHOME23 = 0x002ED2;
inline constexpr std::uint32_t kBase_GUESTHOME24 = 0x002ED3;
inline constexpr std::uint32_t kBase_GUESTHOME25 = 0x002ED4;
inline constexpr std::uint32_t kBase_GUESTHOME26 = 0x002ED5;
inline constexpr std::uint32_t kBase_GUESTHOME27 = 0x002ED6;
inline constexpr std::uint32_t kBase_GUESTHOME28 = 0x002E96;
inline constexpr std::uint32_t kBase_GUESTHOME29 = 0x002E97;
inline constexpr std::uint32_t kBase_GUESTHOME30 = 0x002E98;
inline constexpr std::uint32_t kBase_GUESTHOME31 = 0x002E99;
inline constexpr std::uint32_t kBase_GUESTHOME32 = 0x002E9A;
inline constexpr std::uint32_t kBase_GUESTHOME33 = 0x002E9B;
inline constexpr std::uint32_t kBase_GUESTHOME34 = 0x002E9C;
inline constexpr std::uint32_t kBase_GUESTHOME35 = 0x002E9D;
inline constexpr std::uint32_t kBase_GUESTHOME36 = 0x002E9E;
inline constexpr std::uint32_t kBase_GUESTHOME37 = 0x002E9F;
inline constexpr std::uint32_t kBase_GUESTHOME38 = 0x002EA0;
inline constexpr std::uint32_t kBase_GUESTHOME39 = 0x002EFC;
inline constexpr std::uint32_t kBase_GUESTHOME40 = 0x002EFD;
inline constexpr std::uint32_t kBase_GUESTHOME41 = 0x002EFE;
inline constexpr std::uint32_t kBase_GUESTHOME42 = 0x002EFF;
inline constexpr std::uint32_t kBase_GUESTHOME43 = 0x002F00;
inline constexpr std::uint32_t kBase_GUESTHOME44 = 0x002F01;
inline constexpr std::uint32_t kBase_GUESTHOME45 = 0x002F02;
inline constexpr std::uint32_t kBase_GUESTHOME46 = 0x002F48;
inline constexpr std::uint32_t kBase_GUESTHOME47 = 0x002F49;
inline constexpr std::uint32_t kBase_GUESTHOME48 = 0x002F4A;
inline constexpr std::uint32_t kBase_GUESTHOME49 = 0x002F4B;
inline constexpr std::uint32_t kBase_GUESTHOME50 = 0x002F4C;
inline constexpr std::uint32_t kBase_GUESTHOME51 = 0x002F4D;
inline constexpr std::uint32_t kBase_GUESTHOME52 = 0x002F4E;
inline constexpr std::uint32_t kBase_GUESTHOME53 = 0x002F4F;
inline constexpr std::uint32_t kBase_GUESTHOME54 = 0x002F50;
inline constexpr std::uint32_t kBase_GUESTHOME55 = 0x002F51;
inline constexpr std::uint32_t kBase_GUESTHOME56 = 0x002F52;
inline constexpr std::uint32_t kBase_GUESTHOME57 = 0x002F53;
inline constexpr std::uint32_t kBase_GUESTHOME58 = 0x002F54;
inline constexpr std::uint32_t kBase_GUESTHOME59 = 0x002F55;
inline constexpr std::uint32_t kBase_GUESTHOME60 = 0x002F56;
inline constexpr std::uint32_t kBase_GUESTHOME61 = 0x002F57;
inline constexpr std::uint32_t kBase_GUESTHOME62 = 0x002F58;
inline constexpr std::uint32_t kBase_GUESTHOME63 = 0x002F59;
inline constexpr std::uint32_t kBase_GUESTHOME64 = 0x002F5A;
inline constexpr std::uint32_t kBase_GUESTHOME65 = 0x002F5B;
inline constexpr std::uint32_t kBase_GUESTHOME66 = 0x002F5C;
inline constexpr std::uint32_t kBase_GUESTHOME67 = 0x002F5D;
inline constexpr std::uint32_t kBase_GUESTHOME68 = 0x002F5E;
inline constexpr std::uint32_t kBase_GUESTHOME69 = 0x002F5F;
inline constexpr std::uint32_t kBase_GUESTHOME70 = 0x002EA1;
inline constexpr std::uint32_t kBase_GUESTHOME71 = 0x002EA2;
inline constexpr std::uint32_t kBase_GUESTHOME72 = 0x002EA3;
inline constexpr std::uint32_t kBase_GUESTHOME73 = 0x002EA4;
inline constexpr std::uint32_t kBase_GUESTHOME74 = 0x002EA5;
inline constexpr std::uint32_t kBase_GUESTHOME75 = 0x002EA6;
inline constexpr std::uint32_t kBase_GUESTHOME76 = 0x002EA7;
inline constexpr std::uint32_t kBase_GUESTHOME77 = 0x002EA8;
inline constexpr std::uint32_t kBase_GUESTHOME78 = 0x002F03;
inline constexpr std::uint32_t kBase_GUESTHOME79 = 0x002F60;
inline constexpr std::uint32_t kBase_GUESTHOME80 = 0x002F61;
inline constexpr std::uint32_t kBase_GUESTHOME81 = 0x002F62;
inline constexpr std::uint32_t kBase_GUESTHOME82 = 0x002F63;
inline constexpr std::uint32_t kBase_GUESTHOME83 = 0x002F10;
inline constexpr std::uint32_t kBase_GUESTHOME84 = 0x002F11;
inline constexpr std::uint32_t kBase_GUESTHOME85 = 0x002F12;
inline constexpr std::uint32_t kBase_GUESTHOME86 = 0x002F13;
inline constexpr std::uint32_t kBase_GUESTHOME87 = 0x002F14;
inline constexpr std::uint32_t kBase_GUESTHOME88 = 0x002F15;
inline constexpr std::uint32_t kBase_GUESTHOME89 = 0x002F16;
inline constexpr std::uint32_t kBase_GUESTHOME90 = 0x002F20;
inline constexpr std::uint32_t kBase_GUESTHOME91 = 0x002F21;
inline constexpr std::uint32_t kBase_GUESTHOME92 = 0x002F22;
inline constexpr std::uint32_t kBase_GUESTHOME93 = 0x002F23;
inline constexpr std::uint32_t kBase_GUESTHOME94 = 0x002F24;
inline constexpr std::uint32_t kBase_GUESTHOME95 = 0x002F25;
inline constexpr std::uint32_t kBase_GUESTHOME96 = 0x002F26;
inline constexpr std::uint32_t kBase_GUESTHOME97 = 0x002F27;
inline constexpr std::uint32_t kBase_GUESTHOME98 = 0x002F44;
inline constexpr std::uint32_t kBase_GUESTHOME99 = 0x002F45;
inline constexpr std::uint32_t kBase_GUESTHOME100 = 0x002EA9;
inline constexpr std::uint32_t kBase_GUESTHOME101 = 0x002EAA;
inline constexpr std::uint32_t kBase_GUESTHOME102 = 0x002EAB;
inline constexpr std::uint32_t kBase_GUESTHOME103 = 0x002ED7;
inline constexpr std::uint32_t kBase_GUESTHOME104 = 0x002ED8;
inline constexpr std::uint32_t kBase_GUESTHOME105 = 0x002ED9;
inline constexpr std::uint32_t kBase_GUESTHOME106 = 0x002EDA;
inline constexpr std::uint32_t kBase_GUESTHOME107 = 0x002EDB;
inline constexpr std::uint32_t kBase_GUESTHOME108 = 0x002EDC;
inline constexpr std::uint32_t kBase_GUESTHOME109 = 0x002EDD;
inline constexpr std::uint32_t kBase_GUESTHOME110 = 0x002EDE;
inline constexpr std::uint32_t kBase_GUESTHOME111 = 0x002F04;
inline constexpr std::uint32_t kBase_GUESTHOME112 = 0x002F05;
inline constexpr std::uint32_t kBase_GUESTHOME113 = 0x002F64;
inline constexpr std::uint32_t kBase_GUESTHOME114 = 0x002F65;
inline constexpr std::uint32_t kBase_GUESTHOME115 = 0x002F3A;
inline constexpr std::uint32_t kBase_GUESTHOME116 = 0x002F3B;
inline constexpr std::uint32_t kBase_GUESTHOME117 = 0x002F28;
inline constexpr std::uint32_t kBase_GUESTHOME118 = 0x002F29;
inline constexpr std::uint32_t kBase_GUESTHOME119 = 0x002F17;
inline constexpr std::uint32_t kBase_GUESTHOME120 = 0x0033BE;
inline constexpr std::uint32_t kBase_GUESTHOME121 = 0x0033BF;
inline constexpr std::uint32_t kBase_GUESTHOME122 = 0x003458;
inline constexpr std::uint32_t kBase_GUESTHOME123 = 0x0033C1;
inline constexpr std::uint32_t kBase_GUESTHOME124 = 0x003459;
inline constexpr std::uint32_t kBase_GUESTHOME125 = 0x0033C3;
inline constexpr std::uint32_t kBase_GUESTHOME126 = 0x0033C4;
inline constexpr std::uint32_t kBase_GUESTHOME127 = 0x0033C5;
inline constexpr std::uint32_t kBase_GUESTHOME128 = 0x0033C6;
inline constexpr std::uint32_t kBase_GUESTHOME129 = 0x0033C7;
inline constexpr std::uint32_t kBase_GUESTHOME130 = 0x0033C8;
inline constexpr std::uint32_t kBase_GUESTHOME131 = 0x0033C9;
inline constexpr std::uint32_t kBase_GUESTHOME132 = 0x0033CA;
inline constexpr std::uint32_t kBase_GUESTHOME133 = 0x0033CB;
inline constexpr std::uint32_t kBase_GUESTHOME134 = 0x0033CC;
inline constexpr std::uint32_t kBase_GUESTHOME135 = 0x0033CD;
inline constexpr std::uint32_t kBase_GUESTHOME136 = 0x0033CE;
inline constexpr std::uint32_t kBase_GUESTHOME137 = 0x0033CF;
inline constexpr std::uint32_t kBase_GUESTHOME138 = 0x0033D0;
inline constexpr std::uint32_t kBase_GUESTHOME139 = 0x0033D1;
inline constexpr std::uint32_t kBase_GUESTHOME140 = 0x0033D2;
inline constexpr std::uint32_t kBase_GUESTHOME141 = 0x0033D3;
inline constexpr std::uint32_t kBase_GUESTHOME142 = 0x0033D4;
inline constexpr std::uint32_t kBase_GUESTHOME143 = 0x0033D5;
inline constexpr std::uint32_t kBase_FIGHTERREF1 = 0x002083;
inline constexpr std::uint32_t kBase_FIGHTERREF2 = 0x002084;
inline constexpr std::uint32_t kBase_FIGHTERREF3 = 0x002085;
inline constexpr std::uint32_t kBase_FIGHTERREF4 = 0x002086;
inline constexpr std::uint32_t kBase_FIGHTERREF5 = 0x002087;
inline constexpr std::uint32_t kBase_FIGHTERREF6 = 0x002088;
inline constexpr std::uint32_t kBase_FIGHTERREF7 = 0x002089;
inline constexpr std::uint32_t kBase_FIGHTERREF8 = 0x00208A;
inline constexpr std::uint32_t kBase_FIGHTERREF9 = 0x0020A1;
inline constexpr std::uint32_t kBase_FIGHTERREF10 = 0x0020A2;
inline constexpr std::uint32_t kBase_FIGHTERREF11 = 0x0020A3;
inline constexpr std::uint32_t kBase_FIGHTERREF12 = 0x0020A4;
inline constexpr std::uint32_t kBase_FIGHTERREF13 = 0x0020A5;
inline constexpr std::uint32_t kBase_FIGHTERREF14 = 0x0020A6;
inline constexpr std::uint32_t kBase_FIGHTERREF15 = 0x0020A7;
inline constexpr std::uint32_t kBase_FIGHTERREF16 = 0x0020A8;
inline constexpr std::uint32_t kBase_FIGHTMARK_FIST_A = 0x00208D;
inline constexpr std::uint32_t kBase_FIGHTMARK_FIST_B = 0x00208E;
inline constexpr std::uint32_t kBase_FIGHTMARK_SWORD_A = 0x00208F;
inline constexpr std::uint32_t kBase_FIGHTMARK_SWORD_B = 0x002090;
inline constexpr std::uint32_t kBase_FIGHTHOME1 = 0x002091;
inline constexpr std::uint32_t kBase_FIGHTHOME2 = 0x002092;
inline constexpr std::uint32_t kBase_FIGHTHOME3 = 0x002093;
inline constexpr std::uint32_t kBase_FIGHTHOME4 = 0x002094;
inline constexpr std::uint32_t kBase_FIGHTHOME5 = 0x002095;
inline constexpr std::uint32_t kBase_FIGHTHOME6 = 0x002096;
inline constexpr std::uint32_t kBase_FIGHTHOME7 = 0x002097;
inline constexpr std::uint32_t kBase_FIGHTHOME8 = 0x002098;
inline constexpr std::uint32_t kBase_FIGHTHOME9 = 0x0020A9;
inline constexpr std::uint32_t kBase_FIGHTHOME10 = 0x0020AA;
inline constexpr std::uint32_t kBase_FIGHTHOME11 = 0x0020AB;
inline constexpr std::uint32_t kBase_FIGHTHOME12 = 0x0020AC;
inline constexpr std::uint32_t kBase_FIGHTHOME13 = 0x0020AD;
inline constexpr std::uint32_t kBase_FIGHTHOME14 = 0x0020AE;
inline constexpr std::uint32_t kBase_FIGHTHOME15 = 0x0020AF;
inline constexpr std::uint32_t kBase_FIGHTHOME16 = 0x0020B0;
inline constexpr std::uint32_t kBase_FIGHTEXIT_FIST = 0x0020CE;
inline constexpr std::uint32_t kBase_FIGHTEXIT_SWORD = 0x0020CF;
inline constexpr std::uint32_t kBase_ARENAMARK_A = 0x0020D4;
inline constexpr std::uint32_t kBase_ARENAMARK_B = 0x0020D5;
inline constexpr std::uint32_t kBase_ARENAEXIT = 0x0020D6;
inline constexpr std::uint32_t kBase_ARENAMARK_C = 0x0023E5;
inline constexpr std::uint32_t kBase_ARENAMARK_D = 0x0023E6;
inline constexpr std::uint32_t kBase_PITMARK_A = 0x003308;
inline constexpr std::uint32_t kBase_PITMARK_B = 0x003309;
inline constexpr std::uint32_t kBase_PITMARK_C = 0x00330A;
inline constexpr std::uint32_t kBase_PITMARK_D = 0x00330B;
inline constexpr std::uint32_t kBase_PITEXIT = 0x00330C;
inline constexpr std::uint32_t kBase_CRABSTART1 = 0x00333F;
inline constexpr std::uint32_t kBase_CRABFINISH1 = 0x003340;
inline constexpr std::uint32_t kBase_CRABSTART2 = 0x003341;
inline constexpr std::uint32_t kBase_CRABFINISH2 = 0x003342;
inline constexpr std::uint32_t kBase_CRABSTART3 = 0x003343;
inline constexpr std::uint32_t kBase_CRABFINISH3 = 0x003344;
inline constexpr std::uint32_t kBase_CRABSTART4 = 0x003345;
inline constexpr std::uint32_t kBase_CRABFINISH4 = 0x003346;
inline constexpr std::uint32_t kBase_BRAWLMARK_C = 0x002117;
inline constexpr std::uint32_t kBase_BRAWLMARK_D = 0x002118;
inline constexpr std::uint32_t kBase_DOOR_RECEPTION_HALL = 0x000804;
inline constexpr std::uint32_t kBase_DOOR_VIP = 0x000810;
inline constexpr std::uint32_t kBase_DOOR_EXIT = 0x000803;
inline constexpr std::uint32_t kBase_PRACTICE_SWORD = 0x002078;
inline constexpr std::uint32_t kBase_GUEST_HOME = 0x0024B2;
inline constexpr std::uint32_t kBase_ENT_BARD_LOUNGE = 0x002BEC;
inline constexpr std::uint32_t kBase_ENT_BARD_VIP = 0x002BEE;
inline constexpr std::uint32_t kBase_ENT_BARD_HALL = 0x002BEA;
inline constexpr std::uint32_t kBase_ENT_LUTIST = 0x001FBD;
inline constexpr std::uint32_t kBase_ENT_FLUTIST = 0x001FBE;
inline constexpr std::uint32_t kBase_ENT_DRUMMER = 0x001FBF;
inline constexpr std::uint32_t kBase_ENT_SPRING_LUTIST = 0x0028ED;
inline constexpr std::uint32_t kBase_ENT_DANCE_HOST = 0x002950;
inline constexpr std::uint32_t kBase_ENT_DANCER1 = 0x001FC0;
inline constexpr std::uint32_t kBase_ENT_DANCER2 = 0x001FC1;
inline constexpr std::uint32_t kBase_ENT_DANCER3 = 0x001FC2;
inline constexpr std::uint32_t kBase_ENT_DANCER4 = 0x002105;
inline constexpr std::uint32_t kBase_ENT_DANCER5 = 0x002106;
inline constexpr std::uint32_t kBase_ENT_DANCER6 = 0x002107;
inline constexpr std::uint32_t kBase_ENT_DANCER7 = 0x002108;
inline constexpr std::uint32_t kBase_ENT_DANCER8 = 0x002109;
inline constexpr std::uint32_t kBase_ENT_DANCER9 = 0x00210A;
inline constexpr std::uint32_t kBase_ENT_DANCER10 = 0x00210B;
inline constexpr std::uint32_t kBase_CELL_F3 = 0x000815;
inline constexpr std::uint32_t kBase_BJ_COIN = 0x001E7B;
inline constexpr std::uint32_t kBase_BJ_DECK = 0x001E7C;
inline constexpr std::uint32_t kBase_BJ_BTN_0 = 0x001E7D;
inline constexpr std::uint32_t kBase_BJ_BTN_1 = 0x001E7E;
inline constexpr std::uint32_t kBase_BJ_BTN_2 = 0x001E7F;
inline constexpr std::uint32_t kBase_BJ_BTN_3 = 0x001E80;
inline constexpr std::uint32_t kBase_BJ_BTN_4 = 0x001E81;
inline constexpr std::uint32_t kBase_BJ_BTN_5 = 0x001E82;
inline constexpr std::uint32_t kBase_BJ_BTN_6 = 0x001E83;
inline constexpr std::uint32_t kBase_BJ_CARD_00 = 0x001E84;
inline constexpr std::uint32_t kBase_BJ_CARD_01 = 0x001E85;
inline constexpr std::uint32_t kBase_BJ_CARD_02 = 0x001E86;
inline constexpr std::uint32_t kBase_BJ_CARD_03 = 0x001E87;
inline constexpr std::uint32_t kBase_BJ_CARD_04 = 0x001E88;
inline constexpr std::uint32_t kBase_BJ_CARD_05 = 0x001E89;
inline constexpr std::uint32_t kBase_BJ_CARD_06 = 0x001E8A;
inline constexpr std::uint32_t kBase_BJ_CARD_07 = 0x001E8B;
inline constexpr std::uint32_t kBase_BJ_CARD_08 = 0x001E8C;
inline constexpr std::uint32_t kBase_BJ_CARD_09 = 0x001E8D;
inline constexpr std::uint32_t kBase_BJ_CARD_10 = 0x001E8E;
inline constexpr std::uint32_t kBase_BJ_CARD_11 = 0x001E8F;
inline constexpr std::uint32_t kBase_BJ_CARD_12 = 0x001E90;
inline constexpr std::uint32_t kBase_BJ_CARD_13 = 0x001E91;
inline constexpr std::uint32_t kBase_BJ_CARD_14 = 0x001E92;
inline constexpr std::uint32_t kBase_BJ_CARD_15 = 0x001E93;
inline constexpr std::uint32_t kBase_BJ_CARD_16 = 0x001E94;
inline constexpr std::uint32_t kBase_BJ_CARD_17 = 0x001E95;
inline constexpr std::uint32_t kBase_BJ_CARD_18 = 0x001E96;
inline constexpr std::uint32_t kBase_BJ_CARD_19 = 0x001E97;
inline constexpr std::uint32_t kBase_BJ_CARD_20 = 0x001E98;
inline constexpr std::uint32_t kBase_BJ_CARD_21 = 0x001E99;
inline constexpr std::uint32_t kBase_BJ_CARD_22 = 0x001E9A;
inline constexpr std::uint32_t kBase_BJ_CARD_23 = 0x001E9B;
inline constexpr std::uint32_t kBase_BJ_CARD_24 = 0x001E9C;
inline constexpr std::uint32_t kBase_BJ_CARD_25 = 0x001E9D;
inline constexpr std::uint32_t kBase_BJ_CARD_26 = 0x001E9E;
inline constexpr std::uint32_t kBase_BJ_CARD_27 = 0x001E9F;
inline constexpr std::uint32_t kBase_BJ_CARD_28 = 0x001EA0;
inline constexpr std::uint32_t kBase_BJ_CARD_29 = 0x001EA1;
inline constexpr std::uint32_t kBase_BJ_CARD_30 = 0x001EA2;
inline constexpr std::uint32_t kBase_BJ_CARD_31 = 0x001EA3;
inline constexpr std::uint32_t kBase_BJ_CARD_32 = 0x001EA4;
inline constexpr std::uint32_t kBase_BJ_CARD_33 = 0x001EA5;
inline constexpr std::uint32_t kBase_BJ_CARD_34 = 0x001EA6;
inline constexpr std::uint32_t kBase_BJ_CARD_35 = 0x001EA7;
inline constexpr std::uint32_t kBase_BJ_CARD_36 = 0x001EA8;
inline constexpr std::uint32_t kBase_BJ_CARD_37 = 0x001EA9;
inline constexpr std::uint32_t kBase_BJ_CARD_38 = 0x001EAA;
inline constexpr std::uint32_t kBase_BJ_CARD_39 = 0x001EAB;
inline constexpr std::uint32_t kBase_BJ_CARD_40 = 0x001EAC;
inline constexpr std::uint32_t kBase_BJ_CARD_41 = 0x001EAD;
inline constexpr std::uint32_t kBase_BJ_CARD_42 = 0x001EAE;
inline constexpr std::uint32_t kBase_BJ_CARD_43 = 0x001EAF;
inline constexpr std::uint32_t kBase_BJ_CARD_44 = 0x001EB0;
inline constexpr std::uint32_t kBase_BJ_CARD_45 = 0x001EB1;
inline constexpr std::uint32_t kBase_BJ_CARD_46 = 0x001EB2;
inline constexpr std::uint32_t kBase_BJ_CARD_47 = 0x001EB3;
inline constexpr std::uint32_t kBase_BJ_CARD_48 = 0x001EB4;
inline constexpr std::uint32_t kBase_BJ_CARD_49 = 0x001EB5;
inline constexpr std::uint32_t kBase_BJ_CARD_50 = 0x001EB6;
inline constexpr std::uint32_t kBase_BJ_CARD_51 = 0x001EB7;
inline constexpr std::uint32_t kBase_SH_CUPWOOD = 0x001ECC;
inline constexpr std::uint32_t kBase_SH_COIN = 0x001ECD;
inline constexpr std::uint32_t kBase_SH_CUPMETAL = 0x001ECE;
inline constexpr std::uint32_t kBase_HC1_00 = 0x0022A7;
inline constexpr std::uint32_t kBase_HC1_01 = 0x0022A8;
inline constexpr std::uint32_t kBase_HC1_02 = 0x0022A9;
inline constexpr std::uint32_t kBase_HC1_03 = 0x0022AA;
inline constexpr std::uint32_t kBase_HC1_04 = 0x0022AB;
inline constexpr std::uint32_t kBase_HC1_05 = 0x0022AC;
inline constexpr std::uint32_t kBase_HC1_06 = 0x0022AD;
inline constexpr std::uint32_t kBase_HC1_07 = 0x0022AE;
inline constexpr std::uint32_t kBase_HC1_08 = 0x0022AF;
inline constexpr std::uint32_t kBase_HC1_09 = 0x0022B0;
inline constexpr std::uint32_t kBase_HC1_10 = 0x0022B1;
inline constexpr std::uint32_t kBase_HC1_11 = 0x0022B2;
inline constexpr std::uint32_t kBase_HC1_12 = 0x0022B3;
inline constexpr std::uint32_t kBase_HC1_13 = 0x0022B4;
inline constexpr std::uint32_t kBase_HC1_14 = 0x0022B5;
inline constexpr std::uint32_t kBase_HC1_15 = 0x0022B6;
inline constexpr std::uint32_t kBase_HC1_16 = 0x0022B7;
inline constexpr std::uint32_t kBase_HC1_17 = 0x0022B8;
inline constexpr std::uint32_t kBase_HC1_18 = 0x0022B9;
inline constexpr std::uint32_t kBase_HC1_19 = 0x0022BA;
inline constexpr std::uint32_t kBase_HC1_20 = 0x0022BB;
inline constexpr std::uint32_t kBase_HC1_21 = 0x0022BC;
inline constexpr std::uint32_t kBase_HC1_22 = 0x0022BD;
inline constexpr std::uint32_t kBase_HC1_23 = 0x0022BE;
inline constexpr std::uint32_t kBase_HC1_24 = 0x0022BF;
inline constexpr std::uint32_t kBase_HC1_25 = 0x0022C0;
inline constexpr std::uint32_t kBase_HC1_26 = 0x0022C1;
inline constexpr std::uint32_t kBase_HC1_27 = 0x0022C2;
inline constexpr std::uint32_t kBase_HC1_28 = 0x0022C3;
inline constexpr std::uint32_t kBase_HC1_29 = 0x0022C4;
inline constexpr std::uint32_t kBase_HC1_30 = 0x0022C5;
inline constexpr std::uint32_t kBase_HC1_31 = 0x0022C6;
inline constexpr std::uint32_t kBase_HC1_32 = 0x0022C7;
inline constexpr std::uint32_t kBase_HC1_33 = 0x0022C8;
inline constexpr std::uint32_t kBase_HC1_34 = 0x0022C9;
inline constexpr std::uint32_t kBase_HC1_35 = 0x0022CA;
inline constexpr std::uint32_t kBase_HC1_36 = 0x0022CB;
inline constexpr std::uint32_t kBase_HC1_37 = 0x0022CC;
inline constexpr std::uint32_t kBase_HC1_38 = 0x0022CD;
inline constexpr std::uint32_t kBase_HC1_39 = 0x0022CE;
inline constexpr std::uint32_t kBase_HC1_40 = 0x0022CF;
inline constexpr std::uint32_t kBase_HC1_41 = 0x0022D0;
inline constexpr std::uint32_t kBase_HC1_42 = 0x0022D1;
inline constexpr std::uint32_t kBase_HC1_43 = 0x0022D2;
inline constexpr std::uint32_t kBase_HC1_44 = 0x0022D3;
inline constexpr std::uint32_t kBase_HC1_45 = 0x0022D4;
inline constexpr std::uint32_t kBase_HC1_46 = 0x0022D5;
inline constexpr std::uint32_t kBase_HC1_47 = 0x0022D6;
inline constexpr std::uint32_t kBase_HC1_48 = 0x0022D7;
inline constexpr std::uint32_t kBase_HC1_49 = 0x0022D8;
inline constexpr std::uint32_t kBase_HC1_50 = 0x0022D9;
inline constexpr std::uint32_t kBase_HC1_51 = 0x0022DA;
inline constexpr std::uint32_t kBase_HC2_00 = 0x0022DB;
inline constexpr std::uint32_t kBase_HC2_01 = 0x0022DC;
inline constexpr std::uint32_t kBase_HC2_02 = 0x0022DD;
inline constexpr std::uint32_t kBase_HC2_03 = 0x0022DE;
inline constexpr std::uint32_t kBase_HC2_04 = 0x0022DF;
inline constexpr std::uint32_t kBase_HC2_05 = 0x0022E0;
inline constexpr std::uint32_t kBase_HC2_06 = 0x0022E1;
inline constexpr std::uint32_t kBase_HC2_07 = 0x0022E2;
inline constexpr std::uint32_t kBase_HC2_08 = 0x0022E3;
inline constexpr std::uint32_t kBase_HC2_09 = 0x0022E4;
inline constexpr std::uint32_t kBase_HC2_10 = 0x0022E5;
inline constexpr std::uint32_t kBase_HC2_11 = 0x0022E6;
inline constexpr std::uint32_t kBase_HC2_12 = 0x0022E7;
inline constexpr std::uint32_t kBase_HC2_13 = 0x0022E8;
inline constexpr std::uint32_t kBase_HC2_14 = 0x0022E9;
inline constexpr std::uint32_t kBase_HC2_15 = 0x0022EA;
inline constexpr std::uint32_t kBase_HC2_16 = 0x0022EB;
inline constexpr std::uint32_t kBase_HC2_17 = 0x0022EC;
inline constexpr std::uint32_t kBase_HC2_18 = 0x0022ED;
inline constexpr std::uint32_t kBase_HC2_19 = 0x0022EE;
inline constexpr std::uint32_t kBase_HC2_20 = 0x0022EF;
inline constexpr std::uint32_t kBase_HC2_21 = 0x0022F0;
inline constexpr std::uint32_t kBase_HC2_22 = 0x0022F1;
inline constexpr std::uint32_t kBase_HC2_23 = 0x0022F2;
inline constexpr std::uint32_t kBase_HC2_24 = 0x0022F3;
inline constexpr std::uint32_t kBase_HC2_25 = 0x0022F4;
inline constexpr std::uint32_t kBase_HC2_26 = 0x0022F5;
inline constexpr std::uint32_t kBase_HC2_27 = 0x0022F6;
inline constexpr std::uint32_t kBase_HC2_28 = 0x0022F7;
inline constexpr std::uint32_t kBase_HC2_29 = 0x0022F8;
inline constexpr std::uint32_t kBase_HC2_30 = 0x0022F9;
inline constexpr std::uint32_t kBase_HC2_31 = 0x0022FA;
inline constexpr std::uint32_t kBase_HC2_32 = 0x0022FB;
inline constexpr std::uint32_t kBase_HC2_33 = 0x0022FC;
inline constexpr std::uint32_t kBase_HC2_34 = 0x0022FD;
inline constexpr std::uint32_t kBase_HC2_35 = 0x0022FE;
inline constexpr std::uint32_t kBase_HC2_36 = 0x0022FF;
inline constexpr std::uint32_t kBase_HC2_37 = 0x002300;
inline constexpr std::uint32_t kBase_HC2_38 = 0x002301;
inline constexpr std::uint32_t kBase_HC2_39 = 0x002302;
inline constexpr std::uint32_t kBase_HC2_40 = 0x002303;
inline constexpr std::uint32_t kBase_HC2_41 = 0x002304;
inline constexpr std::uint32_t kBase_HC2_42 = 0x002305;
inline constexpr std::uint32_t kBase_HC2_43 = 0x002306;
inline constexpr std::uint32_t kBase_HC2_44 = 0x002307;
inline constexpr std::uint32_t kBase_HC2_45 = 0x002308;
inline constexpr std::uint32_t kBase_HC2_46 = 0x002309;
inline constexpr std::uint32_t kBase_HC2_47 = 0x00230A;
inline constexpr std::uint32_t kBase_HC2_48 = 0x00230B;
inline constexpr std::uint32_t kBase_HC2_49 = 0x00230C;
inline constexpr std::uint32_t kBase_HC2_50 = 0x00230D;
inline constexpr std::uint32_t kBase_HC2_51 = 0x00230E;
inline constexpr std::uint32_t kBase_HC3_00 = 0x00230F;
inline constexpr std::uint32_t kBase_HC3_01 = 0x002310;
inline constexpr std::uint32_t kBase_HC3_02 = 0x002311;
inline constexpr std::uint32_t kBase_HC3_03 = 0x002312;
inline constexpr std::uint32_t kBase_HC3_04 = 0x002313;
inline constexpr std::uint32_t kBase_HC3_05 = 0x002314;
inline constexpr std::uint32_t kBase_HC3_06 = 0x002315;
inline constexpr std::uint32_t kBase_HC3_07 = 0x002316;
inline constexpr std::uint32_t kBase_HC3_08 = 0x002317;
inline constexpr std::uint32_t kBase_HC3_09 = 0x002318;
inline constexpr std::uint32_t kBase_HC3_10 = 0x002319;
inline constexpr std::uint32_t kBase_HC3_11 = 0x00231A;
inline constexpr std::uint32_t kBase_HC3_12 = 0x00231B;
inline constexpr std::uint32_t kBase_HC3_13 = 0x00231C;
inline constexpr std::uint32_t kBase_HC3_14 = 0x00231D;
inline constexpr std::uint32_t kBase_HC3_15 = 0x00231E;
inline constexpr std::uint32_t kBase_HC3_16 = 0x00231F;
inline constexpr std::uint32_t kBase_HC3_17 = 0x002320;
inline constexpr std::uint32_t kBase_HC3_18 = 0x002321;
inline constexpr std::uint32_t kBase_HC3_19 = 0x002322;
inline constexpr std::uint32_t kBase_HC3_20 = 0x002323;
inline constexpr std::uint32_t kBase_HC3_21 = 0x002324;
inline constexpr std::uint32_t kBase_HC3_22 = 0x002325;
inline constexpr std::uint32_t kBase_HC3_23 = 0x002326;
inline constexpr std::uint32_t kBase_HC3_24 = 0x002327;
inline constexpr std::uint32_t kBase_HC3_25 = 0x002328;
inline constexpr std::uint32_t kBase_HC3_26 = 0x002329;
inline constexpr std::uint32_t kBase_HC3_27 = 0x00232A;
inline constexpr std::uint32_t kBase_HC3_28 = 0x00232B;
inline constexpr std::uint32_t kBase_HC3_29 = 0x00232C;
inline constexpr std::uint32_t kBase_HC3_30 = 0x00232D;
inline constexpr std::uint32_t kBase_HC3_31 = 0x00232E;
inline constexpr std::uint32_t kBase_HC3_32 = 0x00232F;
inline constexpr std::uint32_t kBase_HC3_33 = 0x002330;
inline constexpr std::uint32_t kBase_HC3_34 = 0x002331;
inline constexpr std::uint32_t kBase_HC3_35 = 0x002332;
inline constexpr std::uint32_t kBase_HC3_36 = 0x002333;
inline constexpr std::uint32_t kBase_HC3_37 = 0x002334;
inline constexpr std::uint32_t kBase_HC3_38 = 0x002335;
inline constexpr std::uint32_t kBase_HC3_39 = 0x002336;
inline constexpr std::uint32_t kBase_HC3_40 = 0x002337;
inline constexpr std::uint32_t kBase_HC3_41 = 0x002338;
inline constexpr std::uint32_t kBase_HC3_42 = 0x002339;
inline constexpr std::uint32_t kBase_HC3_43 = 0x00233A;
inline constexpr std::uint32_t kBase_HC3_44 = 0x00233B;
inline constexpr std::uint32_t kBase_HC3_45 = 0x00233C;
inline constexpr std::uint32_t kBase_HC3_46 = 0x00233D;
inline constexpr std::uint32_t kBase_HC3_47 = 0x00233E;
inline constexpr std::uint32_t kBase_HC3_48 = 0x00233F;
inline constexpr std::uint32_t kBase_HC3_49 = 0x002340;
inline constexpr std::uint32_t kBase_HC3_50 = 0x002341;
inline constexpr std::uint32_t kBase_HC3_51 = 0x002342;
inline constexpr std::uint32_t kBase_HC4_00 = 0x002343;
inline constexpr std::uint32_t kBase_HC4_01 = 0x002344;
inline constexpr std::uint32_t kBase_HC4_02 = 0x002345;
inline constexpr std::uint32_t kBase_HC4_03 = 0x002346;
inline constexpr std::uint32_t kBase_HC4_04 = 0x002347;
inline constexpr std::uint32_t kBase_HC4_05 = 0x002348;
inline constexpr std::uint32_t kBase_HC4_06 = 0x002349;
inline constexpr std::uint32_t kBase_HC4_07 = 0x00234A;
inline constexpr std::uint32_t kBase_HC4_08 = 0x00234B;
inline constexpr std::uint32_t kBase_HC4_09 = 0x00234C;
inline constexpr std::uint32_t kBase_HC4_10 = 0x00234D;
inline constexpr std::uint32_t kBase_HC4_11 = 0x00234E;
inline constexpr std::uint32_t kBase_HC4_12 = 0x00234F;
inline constexpr std::uint32_t kBase_HC4_13 = 0x002350;
inline constexpr std::uint32_t kBase_HC4_14 = 0x002351;
inline constexpr std::uint32_t kBase_HC4_15 = 0x002352;
inline constexpr std::uint32_t kBase_HC4_16 = 0x002353;
inline constexpr std::uint32_t kBase_HC4_17 = 0x002354;
inline constexpr std::uint32_t kBase_HC4_18 = 0x002355;
inline constexpr std::uint32_t kBase_HC4_19 = 0x002356;
inline constexpr std::uint32_t kBase_HC4_20 = 0x002357;
inline constexpr std::uint32_t kBase_HC4_21 = 0x002358;
inline constexpr std::uint32_t kBase_HC4_22 = 0x002359;
inline constexpr std::uint32_t kBase_HC4_23 = 0x00235A;
inline constexpr std::uint32_t kBase_HC4_24 = 0x00235B;
inline constexpr std::uint32_t kBase_HC4_25 = 0x00235C;
inline constexpr std::uint32_t kBase_HC4_26 = 0x00235D;
inline constexpr std::uint32_t kBase_HC4_27 = 0x00235E;
inline constexpr std::uint32_t kBase_HC4_28 = 0x00235F;
inline constexpr std::uint32_t kBase_HC4_29 = 0x002360;
inline constexpr std::uint32_t kBase_HC4_30 = 0x002361;
inline constexpr std::uint32_t kBase_HC4_31 = 0x002362;
inline constexpr std::uint32_t kBase_HC4_32 = 0x002363;
inline constexpr std::uint32_t kBase_HC4_33 = 0x002364;
inline constexpr std::uint32_t kBase_HC4_34 = 0x002365;
inline constexpr std::uint32_t kBase_HC4_35 = 0x002366;
inline constexpr std::uint32_t kBase_HC4_36 = 0x002367;
inline constexpr std::uint32_t kBase_HC4_37 = 0x002368;
inline constexpr std::uint32_t kBase_HC4_38 = 0x002369;
inline constexpr std::uint32_t kBase_HC4_39 = 0x00236A;
inline constexpr std::uint32_t kBase_HC4_40 = 0x00236B;
inline constexpr std::uint32_t kBase_HC4_41 = 0x00236C;
inline constexpr std::uint32_t kBase_HC4_42 = 0x00236D;
inline constexpr std::uint32_t kBase_HC4_43 = 0x00236E;
inline constexpr std::uint32_t kBase_HC4_44 = 0x00236F;
inline constexpr std::uint32_t kBase_HC4_45 = 0x002370;
inline constexpr std::uint32_t kBase_HC4_46 = 0x002371;
inline constexpr std::uint32_t kBase_HC4_47 = 0x002372;
inline constexpr std::uint32_t kBase_HC4_48 = 0x002373;
inline constexpr std::uint32_t kBase_HC4_49 = 0x002374;
inline constexpr std::uint32_t kBase_HC4_50 = 0x002375;
inline constexpr std::uint32_t kBase_HC4_51 = 0x002376;
inline constexpr std::uint32_t kBase_HC5_00 = 0x002377;
inline constexpr std::uint32_t kBase_HC5_01 = 0x002378;
inline constexpr std::uint32_t kBase_HC5_02 = 0x002379;
inline constexpr std::uint32_t kBase_HC5_03 = 0x00237A;
inline constexpr std::uint32_t kBase_HC5_04 = 0x00237B;
inline constexpr std::uint32_t kBase_HC5_05 = 0x00237C;
inline constexpr std::uint32_t kBase_HC5_06 = 0x00237D;
inline constexpr std::uint32_t kBase_HC5_07 = 0x00237E;
inline constexpr std::uint32_t kBase_HC5_08 = 0x00237F;
inline constexpr std::uint32_t kBase_HC5_09 = 0x002380;
inline constexpr std::uint32_t kBase_HC5_10 = 0x002381;
inline constexpr std::uint32_t kBase_HC5_11 = 0x002382;
inline constexpr std::uint32_t kBase_HC5_12 = 0x002383;
inline constexpr std::uint32_t kBase_HC5_13 = 0x002384;
inline constexpr std::uint32_t kBase_HC5_14 = 0x002385;
inline constexpr std::uint32_t kBase_HC5_15 = 0x002386;
inline constexpr std::uint32_t kBase_HC5_16 = 0x002387;
inline constexpr std::uint32_t kBase_HC5_17 = 0x002388;
inline constexpr std::uint32_t kBase_HC5_18 = 0x002389;
inline constexpr std::uint32_t kBase_HC5_19 = 0x00238A;
inline constexpr std::uint32_t kBase_HC5_20 = 0x00238B;
inline constexpr std::uint32_t kBase_HC5_21 = 0x00238C;
inline constexpr std::uint32_t kBase_HC5_22 = 0x00238D;
inline constexpr std::uint32_t kBase_HC5_23 = 0x00238E;
inline constexpr std::uint32_t kBase_HC5_24 = 0x00238F;
inline constexpr std::uint32_t kBase_HC5_25 = 0x002390;
inline constexpr std::uint32_t kBase_HC5_26 = 0x002391;
inline constexpr std::uint32_t kBase_HC5_27 = 0x002392;
inline constexpr std::uint32_t kBase_HC5_28 = 0x002393;
inline constexpr std::uint32_t kBase_HC5_29 = 0x002394;
inline constexpr std::uint32_t kBase_HC5_30 = 0x002395;
inline constexpr std::uint32_t kBase_HC5_31 = 0x002396;
inline constexpr std::uint32_t kBase_HC5_32 = 0x002397;
inline constexpr std::uint32_t kBase_HC5_33 = 0x002398;
inline constexpr std::uint32_t kBase_HC5_34 = 0x002399;
inline constexpr std::uint32_t kBase_HC5_35 = 0x00239A;
inline constexpr std::uint32_t kBase_HC5_36 = 0x00239B;
inline constexpr std::uint32_t kBase_HC5_37 = 0x00239C;
inline constexpr std::uint32_t kBase_HC5_38 = 0x00239D;
inline constexpr std::uint32_t kBase_HC5_39 = 0x00239E;
inline constexpr std::uint32_t kBase_HC5_40 = 0x00239F;
inline constexpr std::uint32_t kBase_HC5_41 = 0x0023A0;
inline constexpr std::uint32_t kBase_HC5_42 = 0x0023A1;
inline constexpr std::uint32_t kBase_HC5_43 = 0x0023A2;
inline constexpr std::uint32_t kBase_HC5_44 = 0x0023A3;
inline constexpr std::uint32_t kBase_HC5_45 = 0x0023A4;
inline constexpr std::uint32_t kBase_HC5_46 = 0x0023A5;
inline constexpr std::uint32_t kBase_HC5_47 = 0x0023A6;
inline constexpr std::uint32_t kBase_HC5_48 = 0x0023A7;
inline constexpr std::uint32_t kBase_HC5_49 = 0x0023A8;
inline constexpr std::uint32_t kBase_HC5_50 = 0x0023A9;
inline constexpr std::uint32_t kBase_HC5_51 = 0x0023AA;
inline constexpr std::uint32_t kBase_HC6_00 = 0x0023AB;
inline constexpr std::uint32_t kBase_HC6_01 = 0x0023AC;
inline constexpr std::uint32_t kBase_HC6_02 = 0x0023AD;
inline constexpr std::uint32_t kBase_HC6_03 = 0x0023AE;
inline constexpr std::uint32_t kBase_HC6_04 = 0x0023AF;
inline constexpr std::uint32_t kBase_HC6_05 = 0x0023B0;
inline constexpr std::uint32_t kBase_HC6_06 = 0x0023B1;
inline constexpr std::uint32_t kBase_HC6_07 = 0x0023B2;
inline constexpr std::uint32_t kBase_HC6_08 = 0x0023B3;
inline constexpr std::uint32_t kBase_HC6_09 = 0x0023B4;
inline constexpr std::uint32_t kBase_HC6_10 = 0x0023B5;
inline constexpr std::uint32_t kBase_HC6_11 = 0x0023B6;
inline constexpr std::uint32_t kBase_HC6_12 = 0x0023B7;
inline constexpr std::uint32_t kBase_HC6_13 = 0x0023B8;
inline constexpr std::uint32_t kBase_HC6_14 = 0x0023B9;
inline constexpr std::uint32_t kBase_HC6_15 = 0x0023BA;
inline constexpr std::uint32_t kBase_HC6_16 = 0x0023BB;
inline constexpr std::uint32_t kBase_HC6_17 = 0x0023BC;
inline constexpr std::uint32_t kBase_HC6_18 = 0x0023BD;
inline constexpr std::uint32_t kBase_HC6_19 = 0x0023BE;
inline constexpr std::uint32_t kBase_HC6_20 = 0x0023BF;
inline constexpr std::uint32_t kBase_HC6_21 = 0x0023C0;
inline constexpr std::uint32_t kBase_HC6_22 = 0x0023C1;
inline constexpr std::uint32_t kBase_HC6_23 = 0x0023C2;
inline constexpr std::uint32_t kBase_HC6_24 = 0x0023C3;
inline constexpr std::uint32_t kBase_HC6_25 = 0x0023C4;
inline constexpr std::uint32_t kBase_HC6_26 = 0x0023C5;
inline constexpr std::uint32_t kBase_HC6_27 = 0x0023C6;
inline constexpr std::uint32_t kBase_HC6_28 = 0x0023C7;
inline constexpr std::uint32_t kBase_HC6_29 = 0x0023C8;
inline constexpr std::uint32_t kBase_HC6_30 = 0x0023C9;
inline constexpr std::uint32_t kBase_HC6_31 = 0x0023CA;
inline constexpr std::uint32_t kBase_HC6_32 = 0x0023CB;
inline constexpr std::uint32_t kBase_HC6_33 = 0x0023CC;
inline constexpr std::uint32_t kBase_HC6_34 = 0x0023CD;
inline constexpr std::uint32_t kBase_HC6_35 = 0x0023CE;
inline constexpr std::uint32_t kBase_HC6_36 = 0x0023CF;
inline constexpr std::uint32_t kBase_HC6_37 = 0x0023D0;
inline constexpr std::uint32_t kBase_HC6_38 = 0x0023D1;
inline constexpr std::uint32_t kBase_HC6_39 = 0x0023D2;
inline constexpr std::uint32_t kBase_HC6_40 = 0x0023D3;
inline constexpr std::uint32_t kBase_HC6_41 = 0x0023D4;
inline constexpr std::uint32_t kBase_HC6_42 = 0x0023D5;
inline constexpr std::uint32_t kBase_HC6_43 = 0x0023D6;
inline constexpr std::uint32_t kBase_HC6_44 = 0x0023D7;
inline constexpr std::uint32_t kBase_HC6_45 = 0x0023D8;
inline constexpr std::uint32_t kBase_HC6_46 = 0x0023D9;
inline constexpr std::uint32_t kBase_HC6_47 = 0x0023DA;
inline constexpr std::uint32_t kBase_HC6_48 = 0x0023DB;
inline constexpr std::uint32_t kBase_HC6_49 = 0x0023DC;
inline constexpr std::uint32_t kBase_HC6_50 = 0x0023DD;
inline constexpr std::uint32_t kBase_HC6_51 = 0x0023DE;
inline constexpr std::uint32_t kBase_HC1_PACK = 0x0023DF;
inline constexpr std::uint32_t kBase_HC2_PACK = 0x0023E0;
inline constexpr std::uint32_t kBase_HC3_PACK = 0x0023E1;
inline constexpr std::uint32_t kBase_HC4_PACK = 0x0023E2;
inline constexpr std::uint32_t kBase_HC5_PACK = 0x0023E3;
inline constexpr std::uint32_t kBase_HC6_PACK = 0x0023E4;
inline constexpr std::uint32_t kBase_TALK_QUEST = 0x0023E7;
inline constexpr std::uint32_t kBase_TALK_GLOB_MEMBER = 0x0023EF;
inline constexpr std::uint32_t kBase_TALK_GLOB_LOAN = 0x0023F0;
inline constexpr std::uint32_t kBase_TALK_GLOB_JOINPRICE = 0x0023F1;
inline constexpr std::uint32_t kBase_TALK_GLOB_INTRO = 0x00268E;
inline constexpr std::uint32_t kBase_TALK_DO_INTRO = 0x0023F4;
inline constexpr std::uint32_t kBase_TALK_DO_INTRO_M = 0x002435;
inline constexpr std::uint32_t kBase_TALK_DO_JOIN = 0x0023FB;
inline constexpr std::uint32_t kBase_TALK_DO_MEMBER = 0x002401;
inline constexpr std::uint32_t kBase_TALK_DO_FIST = 0x002404;
inline constexpr std::uint32_t kBase_TALK_DO_FIST_ME = 0x002407;
inline constexpr std::uint32_t kBase_TALK_DO_SWORD = 0x00240D;
inline constexpr std::uint32_t kBase_TALK_DO_SWORD_ME = 0x002410;
inline constexpr std::uint32_t kBase_TALK_DO_ARENA = 0x002416;
inline constexpr std::uint32_t kBase_TALK_DO_BAR_CONTESTS = 0x00241F;
inline constexpr std::uint32_t kBase_TALK_DO_RANGE = 0x002425;
inline constexpr std::uint32_t kBase_TALK_DO_LOAN = 0x00242B;
inline constexpr std::uint32_t kBase_TALK_DO_LOAN_DEBT = 0x00242E;
inline constexpr std::uint32_t kBase_TALK_DO_PIT_FIGHT = 0x0034B6;
inline constexpr std::uint32_t kBase_TALK_DO_PIT_RACE = 0x0034BF;
inline constexpr std::uint32_t kBase_TALK_DO_PIT_GAUNT = 0x0034C8;
inline constexpr std::uint32_t kBase_TALK_DO_DANCE = 0x0034D1;
inline constexpr std::uint32_t kBase_TALK_DO_MASSAGE = 0x0034DD;
inline constexpr std::uint32_t kBase_VOICE_CLERK_BYE = 0x0029A8;
inline constexpr std::uint32_t kBase_VOICE_CLERK_LEVEL = 0x0029AC;
inline constexpr std::uint32_t kBase_VOICE_CLERK_JACKPOT = 0x0029AF;
inline constexpr std::uint32_t kBase_VOICE_GUARD_WEAPON = 0x0029B1;
inline constexpr std::uint32_t kBase_VOICE_GUARD_SPELL = 0x0029B5;
inline constexpr std::uint32_t kBase_VOICE_GUARD_BRAWL = 0x0029B8;
inline constexpr std::uint32_t kBase_VOICE_CRO_SIT = 0x0029BB;
inline constexpr std::uint32_t kBase_VOICE_CRO_BETS = 0x0029C2;
inline constexpr std::uint32_t kBase_VOICE_CRO_POOR = 0x0029C7;
inline constexpr std::uint32_t kBase_VOICE_CRO_LEAVE = 0x0029CC;
inline constexpr std::uint32_t kBase_VOICE_CRO_WIN = 0x0029D1;
inline constexpr std::uint32_t kBase_VOICE_CRO_LOSE = 0x0029D8;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_SHUFFLE = 0x0029DD;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_DEAL = 0x0029E2;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_ACT = 0x0029E7;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_DOUBLE = 0x0029EC;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_21 = 0x0029EF;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_BUST = 0x0029F4;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_DEALER_BUST = 0x0029F9;
inline constexpr std::uint32_t kBase_VOICE_CRO_BJ_PUSH = 0x0029FE;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_ROLL = 0x002A01;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_THREE = 0x002A06;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_STRAIGHT = 0x002A09;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_GOOD = 0x002A0C;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_NOTHING = 0x002A0F;
inline constexpr std::uint32_t kBase_VOICE_CRO_DICE_BANK = 0x002A14;
inline constexpr std::uint32_t kBase_VOICE_CRO_LIAR_START = 0x002A19;
inline constexpr std::uint32_t kBase_VOICE_CRO_LIAR_CALL = 0x002A1E;
inline constexpr std::uint32_t kBase_VOICE_CRO_LIAR_TRUE = 0x002A23;
inline constexpr std::uint32_t kBase_VOICE_CRO_LIAR_FALSE = 0x002A26;
inline constexpr std::uint32_t kBase_VOICE_CRO_SHELL_SHUFFLE = 0x002A29;
inline constexpr std::uint32_t kBase_VOICE_CRO_SHELL_PICK = 0x002A30;
inline constexpr std::uint32_t kBase_VOICE_CRO_SHELL_RIGHT = 0x002A35;
inline constexpr std::uint32_t kBase_VOICE_CRO_SHELL_WRONG = 0x002A3A;
inline constexpr std::uint32_t kBase_VOICE_CRO_SHELL_GOON = 0x002A3F;
inline constexpr std::uint32_t kBase_VOICE_CRO_ROU_BETS = 0x002A42;
inline constexpr std::uint32_t kBase_VOICE_CRO_ROU_CLOSE = 0x002A47;
inline constexpr std::uint32_t kBase_VOICE_CRO_ROU_SPIN = 0x002A4A;
inline constexpr std::uint32_t kBase_VOICE_CRO_RED = 0x002A4F;
inline constexpr std::uint32_t kBase_VOICE_CRO_BLACK = 0x002A52;
inline constexpr std::uint32_t kBase_VOICE_CRO_ROU_ZERO = 0x002A55;
inline constexpr std::uint32_t kBase_VOICE_CRO_WHEEL_SPIN = 0x002A58;
inline constexpr std::uint32_t kBase_VOICE_CRO_WHEEL_WIN = 0x002A5F;
inline constexpr std::uint32_t kBase_VOICE_CRO_WHEEL_LOSE = 0x002A64;
inline constexpr std::uint32_t kBase_VOICE_CRO_JACKPOT = 0x002A69;
inline constexpr std::uint32_t kBase_VOICE_CRO_HE_BLINDS = 0x002A6E;
inline constexpr std::uint32_t kBase_VOICE_CRO_FLOP = 0x002A71;
inline constexpr std::uint32_t kBase_VOICE_CRO_TURN = 0x002A73;
inline constexpr std::uint32_t kBase_VOICE_CRO_RIVER = 0x002A75;
inline constexpr std::uint32_t kBase_VOICE_CRO_HE_SHOWDOWN = 0x002A77;
inline constexpr std::uint32_t kBase_VOICE_CRO_HE_POT = 0x002A7A;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_CHECK = 0x002A7D;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_CALL = 0x002A80;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_RAISE = 0x002A83;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_FOLD = 0x002A86;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_ALLIN = 0x002A8A;
inline constexpr std::uint32_t kBase_VOICE_GUEST_HE_WIN = 0x002A8D;
inline constexpr std::uint32_t kBase_VOICE_GUEST_BJ_HIT = 0x002A90;
inline constexpr std::uint32_t kBase_VOICE_GUEST_BJ_STAND = 0x002A93;
inline constexpr std::uint32_t kBase_VOICE_GUEST_BJ_BUST = 0x002A96;
inline constexpr std::uint32_t kBase_VOICE_GUEST_BJ_21 = 0x002A99;
inline constexpr std::uint32_t kBase_VOICE_GUEST_DICE_ROLL = 0x002A9B;
inline constexpr std::uint32_t kBase_VOICE_GUEST_DICE_BAD = 0x002A9E;
inline constexpr std::uint32_t kBase_VOICE_GUEST_LIAR_RAISE = 0x002AA1;
inline constexpr std::uint32_t kBase_VOICE_GUEST_LIAR_CALL = 0x002AA4;
inline constexpr std::uint32_t kBase_VOICE_GUEST_WAIT = 0x002AA7;
inline constexpr std::uint32_t kBase_VOICE_GUEST_WIN = 0x002AAA;
inline constexpr std::uint32_t kBase_VOICE_GUEST_LOSE = 0x002AAE;
inline constexpr std::uint32_t kBase_VOICE_GUEST_SIT = 0x002AB2;
inline constexpr std::uint32_t kBase_VOICE_GUEST_LEAVE = 0x002AB4;
inline constexpr std::uint32_t kBase_VOICE_GUEST_SLOT_PULL = 0x002AB6;
inline constexpr std::uint32_t kBase_VOICE_GUEST_JACKPOT = 0x002AB9;
inline constexpr std::uint32_t kBase_VOICE_GUEST_CHEER = 0x002ABB;
inline constexpr std::uint32_t kBase_VOICE_GUEST_DANCE = 0x002AC0;
inline constexpr std::uint32_t kBase_VOICE_BAR_BOUGHT = 0x002AC3;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_ENTRY = 0x002AD0;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_SLIDE_TURN = 0x002AD2;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_SLIDE_GOOD = 0x002AD5;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_SLIDE_OFF = 0x002AD8;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_DRINK_START = 0x002ADB;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_DRINK_WOBBLE = 0x002ADE;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_ROLL_START = 0x002AE1;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_ROLL_CHOKE = 0x002AE4;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_TIME = 0x002AE6;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_WIN = 0x002AE9;
inline constexpr std::uint32_t kBase_VOICE_BARMAID_LOSE = 0x002AEC;
inline constexpr std::uint32_t kBase_VOICE_DANCE_HOW = 0x002AEF;
inline constexpr std::uint32_t kBase_VOICE_DANCE_ENTRY = 0x002AF1;
inline constexpr std::uint32_t kBase_VOICE_DANCE_COUNT = 0x002AF3;
inline constexpr std::uint32_t kBase_VOICE_DANCE_MUSIC = 0x002AF5;
inline constexpr std::uint32_t kBase_VOICE_DANCE_STREAK = 0x002AF8;
inline constexpr std::uint32_t kBase_VOICE_DANCE_MISS = 0x002AFD;
inline constexpr std::uint32_t kBase_VOICE_DANCE_STOP = 0x002B01;
inline constexpr std::uint32_t kBase_VOICE_DANCE_WIN = 0x002B03;
inline constexpr std::uint32_t kBase_VOICE_DANCE_LOSE = 0x002B06;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BET = 0x002B09;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BET_WON = 0x002B10;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BET_LOST = 0x002B17;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BOUT_WON = 0x002B1B;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BOUT_LOST = 0x002B22;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_IN = 0x002B29;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_ROUND1 = 0x002B30;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_ROUND2 = 0x002B34;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_ROUND3 = 0x002B38;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_ROUNDF = 0x002B3C;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BELL = 0x002B40;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_ROUND_END = 0x002B44;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_KO = 0x002B4B;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_POINTS = 0x002B55;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BRAWL_START = 0x002B5C;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BRAWL_OUT = 0x002B5F;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_BRAWL_END = 0x002B62;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_TOURNEY_START = 0x002B64;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_TOURNEY_FINAL = 0x002B66;
inline constexpr std::uint32_t kBase_VOICE_BOOKIE_CHAMPION = 0x002B68;
inline constexpr std::uint32_t kBase_VOICE_FIGHTER_TAUNT = 0x002B6A;
inline constexpr std::uint32_t kBase_VOICE_FIGHTER_HIT = 0x002B72;
inline constexpr std::uint32_t kBase_VOICE_FIGHTER_WIN = 0x002B75;
inline constexpr std::uint32_t kBase_VOICE_FIGHTER_LOSE = 0x002B7A;
inline constexpr std::uint32_t kBase_VOICE_RANGE_START_BOW = 0x002B7F;
inline constexpr std::uint32_t kBase_VOICE_RANGE_START_MOVING = 0x002B82;
inline constexpr std::uint32_t kBase_VOICE_RANGE_START_KNIVES = 0x002B84;
inline constexpr std::uint32_t kBase_VOICE_RANGE_BULLSEYE = 0x002B87;
inline constexpr std::uint32_t kBase_VOICE_RANGE_HIT = 0x002B8A;
inline constexpr std::uint32_t kBase_VOICE_RANGE_MISS = 0x002B8D;
inline constexpr std::uint32_t kBase_VOICE_RANGE_TIME = 0x002B90;
inline constexpr std::uint32_t kBase_VOICE_RANGE_WIN = 0x002B93;
inline constexpr std::uint32_t kBase_VOICE_RANGE_LOSE = 0x002B96;
inline constexpr std::uint32_t kBase_VOICE_CASHIER_LOAN = 0x002B98;
inline constexpr std::uint32_t kBase_VOICE_CASHIER_PAID = 0x002B9A;
inline constexpr std::uint32_t kBase_VOICE_CASHIER_DUE = 0x002B9C;
inline constexpr std::uint32_t kBase_VOICE_CASHIER_JACKPOT = 0x002B9F;
inline constexpr std::uint32_t kBase_VOICE_SPRING_LOCKER_IN = 0x002BA1;
inline constexpr std::uint32_t kBase_VOICE_SPRING_LOCKER_OUT = 0x002BA3;
inline constexpr std::uint32_t kBase_VOICE_MASSAGE_DURING = 0x002BA5;
inline constexpr std::uint32_t kBase_VOICE_MASSAGE_DONE = 0x002BA9;
inline constexpr std::uint32_t kBase_VOICE_HELLO = 0x00297A;

// Every slot machine base: bet (gold a pull) and theme (0 Dwemer, 1 Jarl, 2 Sanguine, 3 Emperor, 4 Moonsugar)
struct SlotBase { std::uint32_t base; int bet; int theme; };
inline constexpr std::array<SlotBase, 30> kSlotBases = {{
    SlotBase{0x0016F2, 10, 0},
    SlotBase{0x0018CC, 1, 0},
    SlotBase{0x0018CD, 5, 0},
    SlotBase{0x00345E, 20, 0},
    SlotBase{0x0018CE, 50, 0},
    SlotBase{0x0018CF, 100, 0},
    SlotBase{0x001C98, 1, 1},
    SlotBase{0x001C99, 5, 1},
    SlotBase{0x001C9A, 10, 1},
    SlotBase{0x001C9B, 50, 1},
    SlotBase{0x001C9C, 100, 1},
    SlotBase{0x00345F, 20, 1},
    SlotBase{0x001C9D, 1, 2},
    SlotBase{0x001C9E, 5, 2},
    SlotBase{0x001C9F, 10, 2},
    SlotBase{0x001CA0, 50, 2},
    SlotBase{0x001CA1, 100, 2},
    SlotBase{0x003460, 20, 2},
    SlotBase{0x001CA2, 1, 3},
    SlotBase{0x001CA3, 5, 3},
    SlotBase{0x001CA4, 10, 3},
    SlotBase{0x001CA5, 50, 3},
    SlotBase{0x001CA6, 100, 3},
    SlotBase{0x002DDB, 200, 3},
    SlotBase{0x001CA7, 1, 4},
    SlotBase{0x001CA8, 5, 4},
    SlotBase{0x001CA9, 10, 4},
    SlotBase{0x001CAA, 50, 4},
    SlotBase{0x001CAB, 100, 4},
    SlotBase{0x003461, 20, 4}
}};

// blackjack cards (SkyJack models): suit * 13 + rank (swords, shields, dragons, septims; ace..king)
inline constexpr std::array<std::uint32_t, 52> kBjCards = {{ 0x001E84, 0x001E85, 0x001E86, 0x001E87, 0x001E88, 0x001E89, 0x001E8A, 0x001E8B, 0x001E8C, 0x001E8D, 0x001E8E, 0x001E8F, 0x001E90, 0x001E91, 0x001E92, 0x001E93, 0x001E94, 0x001E95, 0x001E96, 0x001E97, 0x001E98, 0x001E99, 0x001E9A, 0x001E9B, 0x001E9C, 0x001E9D, 0x001E9E, 0x001E9F, 0x001EA0, 0x001EA1, 0x001EA2, 0x001EA3, 0x001EA4, 0x001EA5, 0x001EA6, 0x001EA7, 0x001EA8, 0x001EA9, 0x001EAA, 0x001EAB, 0x001EAC, 0x001EAD, 0x001EAE, 0x001EAF, 0x001EB0, 0x001EB1, 0x001EB2, 0x001EB3, 0x001EB4, 0x001EB5, 0x001EB6, 0x001EB7 }};

// blackjack buttons: hit, stand, double, less, more, deal, quit
inline constexpr std::array<std::uint32_t, 7> kBjButtons = {{ 0x001E7D, 0x001E7E, 0x001E7F, 0x001E80, 0x001E81, 0x001E82, 0x001E83 }};

// themed decks (his Cloud District Hold'em art): [deck-1][suit * 13 + rank], 1 heroes, 2 civil war, 3 Dawnguard, 4 Dibella, 5 guilds, 6 standard
inline constexpr std::array<std::array<std::uint32_t, 52>, 6> kThemeCards = {{
    {{ 0x0022A7, 0x0022A8, 0x0022A9, 0x0022AA, 0x0022AB, 0x0022AC, 0x0022AD, 0x0022AE, 0x0022AF, 0x0022B0, 0x0022B1, 0x0022B2, 0x0022B3, 0x0022B4, 0x0022B5, 0x0022B6, 0x0022B7, 0x0022B8, 0x0022B9, 0x0022BA, 0x0022BB, 0x0022BC, 0x0022BD, 0x0022BE, 0x0022BF, 0x0022C0, 0x0022C1, 0x0022C2, 0x0022C3, 0x0022C4, 0x0022C5, 0x0022C6, 0x0022C7, 0x0022C8, 0x0022C9, 0x0022CA, 0x0022CB, 0x0022CC, 0x0022CD, 0x0022CE, 0x0022CF, 0x0022D0, 0x0022D1, 0x0022D2, 0x0022D3, 0x0022D4, 0x0022D5, 0x0022D6, 0x0022D7, 0x0022D8, 0x0022D9, 0x0022DA }},
    {{ 0x0022DB, 0x0022DC, 0x0022DD, 0x0022DE, 0x0022DF, 0x0022E0, 0x0022E1, 0x0022E2, 0x0022E3, 0x0022E4, 0x0022E5, 0x0022E6, 0x0022E7, 0x0022E8, 0x0022E9, 0x0022EA, 0x0022EB, 0x0022EC, 0x0022ED, 0x0022EE, 0x0022EF, 0x0022F0, 0x0022F1, 0x0022F2, 0x0022F3, 0x0022F4, 0x0022F5, 0x0022F6, 0x0022F7, 0x0022F8, 0x0022F9, 0x0022FA, 0x0022FB, 0x0022FC, 0x0022FD, 0x0022FE, 0x0022FF, 0x002300, 0x002301, 0x002302, 0x002303, 0x002304, 0x002305, 0x002306, 0x002307, 0x002308, 0x002309, 0x00230A, 0x00230B, 0x00230C, 0x00230D, 0x00230E }},
    {{ 0x00230F, 0x002310, 0x002311, 0x002312, 0x002313, 0x002314, 0x002315, 0x002316, 0x002317, 0x002318, 0x002319, 0x00231A, 0x00231B, 0x00231C, 0x00231D, 0x00231E, 0x00231F, 0x002320, 0x002321, 0x002322, 0x002323, 0x002324, 0x002325, 0x002326, 0x002327, 0x002328, 0x002329, 0x00232A, 0x00232B, 0x00232C, 0x00232D, 0x00232E, 0x00232F, 0x002330, 0x002331, 0x002332, 0x002333, 0x002334, 0x002335, 0x002336, 0x002337, 0x002338, 0x002339, 0x00233A, 0x00233B, 0x00233C, 0x00233D, 0x00233E, 0x00233F, 0x002340, 0x002341, 0x002342 }},
    {{ 0x002343, 0x002344, 0x002345, 0x002346, 0x002347, 0x002348, 0x002349, 0x00234A, 0x00234B, 0x00234C, 0x00234D, 0x00234E, 0x00234F, 0x002350, 0x002351, 0x002352, 0x002353, 0x002354, 0x002355, 0x002356, 0x002357, 0x002358, 0x002359, 0x00235A, 0x00235B, 0x00235C, 0x00235D, 0x00235E, 0x00235F, 0x002360, 0x002361, 0x002362, 0x002363, 0x002364, 0x002365, 0x002366, 0x002367, 0x002368, 0x002369, 0x00236A, 0x00236B, 0x00236C, 0x00236D, 0x00236E, 0x00236F, 0x002370, 0x002371, 0x002372, 0x002373, 0x002374, 0x002375, 0x002376 }},
    {{ 0x002377, 0x002378, 0x002379, 0x00237A, 0x00237B, 0x00237C, 0x00237D, 0x00237E, 0x00237F, 0x002380, 0x002381, 0x002382, 0x002383, 0x002384, 0x002385, 0x002386, 0x002387, 0x002388, 0x002389, 0x00238A, 0x00238B, 0x00238C, 0x00238D, 0x00238E, 0x00238F, 0x002390, 0x002391, 0x002392, 0x002393, 0x002394, 0x002395, 0x002396, 0x002397, 0x002398, 0x002399, 0x00239A, 0x00239B, 0x00239C, 0x00239D, 0x00239E, 0x00239F, 0x0023A0, 0x0023A1, 0x0023A2, 0x0023A3, 0x0023A4, 0x0023A5, 0x0023A6, 0x0023A7, 0x0023A8, 0x0023A9, 0x0023AA }},
    {{ 0x0023AB, 0x0023AC, 0x0023AD, 0x0023AE, 0x0023AF, 0x0023B0, 0x0023B1, 0x0023B2, 0x0023B3, 0x0023B4, 0x0023B5, 0x0023B6, 0x0023B7, 0x0023B8, 0x0023B9, 0x0023BA, 0x0023BB, 0x0023BC, 0x0023BD, 0x0023BE, 0x0023BF, 0x0023C0, 0x0023C1, 0x0023C2, 0x0023C3, 0x0023C4, 0x0023C5, 0x0023C6, 0x0023C7, 0x0023C8, 0x0023C9, 0x0023CA, 0x0023CB, 0x0023CC, 0x0023CD, 0x0023CE, 0x0023CF, 0x0023D0, 0x0023D1, 0x0023D2, 0x0023D3, 0x0023D4, 0x0023D5, 0x0023D6, 0x0023D7, 0x0023D8, 0x0023D9, 0x0023DA, 0x0023DB, 0x0023DC, 0x0023DD, 0x0023DE }}
}};

// the themed decks' packs (the deck on the table)
inline constexpr std::array<std::uint32_t, 6> kThemePacks = {{ 0x0023DF, 0x0023E0, 0x0023E1, 0x0023E2, 0x0023E3, 0x0023E4 }};

// dice table buttons: roll, again, bank, throw, next, quit
inline constexpr std::array<std::uint32_t, 6> kDiceButtons = {{ 0x001ED0, 0x001ED1, 0x001ED2, 0x001ED3, 0x001ED4, 0x001ED5 }};

// the guests (persistent ACHRs, 0.1.12): they wait in the Guest Quarters, the DLL seats them at the tables
inline constexpr std::array<std::uint32_t, 143> kGuests = {{ 0x002F3C, 0x002F3D, 0x002F3E, 0x002F3F, 0x002F40, 0x002F41, 0x002EDF, 0x002EE0, 0x002EE1, 0x002EE2, 0x002EE3, 0x002EE4, 0x002EE5, 0x002EE6, 0x002EE7, 0x002EE8, 0x002EE9, 0x002EEA, 0x002EEB, 0x002EEC, 0x002EED, 0x002EEE, 0x002EEF, 0x002EF0, 0x002EF1, 0x002EF2, 0x002EF3, 0x002EAC, 0x002EAD, 0x002EAE, 0x002EAF, 0x002EB0, 0x002EB1, 0x002EB2, 0x002EB3, 0x002EB4, 0x002EB5, 0x002EB6, 0x002F06, 0x002F07, 0x002F08, 0x002F09, 0x002F0A, 0x002F0B, 0x002F0C, 0x002F66, 0x002F67, 0x002F68, 0x002F69, 0x002F6A, 0x002F6B, 0x002F6C, 0x002F6D, 0x002F6E, 0x002F6F, 0x002F70, 0x002F71, 0x002F72, 0x002F73, 0x002F74, 0x002F75, 0x002F76, 0x002F77, 0x002F78, 0x002F79, 0x002F7A, 0x002F7B, 0x002F7C, 0x002F7D, 0x002EB7, 0x002EB8, 0x002EB9, 0x002EBA, 0x002EBB, 0x002EBC, 0x002EBD, 0x002EBE, 0x002F0D, 0x002F7E, 0x002F7F, 0x002F80, 0x002F81, 0x002F18, 0x002F19, 0x002F1A, 0x002F1B, 0x002F1C, 0x002F1D, 0x002F1E, 0x002F2A, 0x002F2B, 0x002F2C, 0x002F2D, 0x002F2E, 0x002F2F, 0x002F30, 0x002F31, 0x002F46, 0x002F47, 0x002EBF, 0x002EC0, 0x002EC1, 0x002EF4, 0x002EF5, 0x002EF6, 0x002EF7, 0x002EF8, 0x002EF9, 0x002EFA, 0x002EFB, 0x002F0E, 0x002F0F, 0x002F82, 0x002F83, 0x002F42, 0x002F43, 0x002F32, 0x002F33, 0x002F1F, 0x0033DB, 0x0033DC, 0x00345C, 0x0033DE, 0x00345D, 0x0033E0, 0x0033E1, 0x0033E2, 0x0033E3, 0x0033E4, 0x0033E5, 0x0033E6, 0x0033E7, 0x0033E8, 0x0033E9, 0x0033EA, 0x0033EB, 0x0033EC, 0x0033ED, 0x0033EE, 0x0033EF, 0x0033F0, 0x0033F1, 0x0033F2 }};

// 0.1.32: each guest's home (an XMarker; same order as kGuests). 1.05: in his own room
inline constexpr std::array<std::uint32_t, 143> kGuestHomes = {{ 0x002F34, 0x002F35, 0x002F36, 0x002F37, 0x002F38, 0x002F39, 0x002EC2, 0x002EC3, 0x002EC4, 0x002EC5, 0x002EC6, 0x002EC7, 0x002EC8, 0x002EC9, 0x002ECA, 0x002ECB, 0x002ECC, 0x002ECD, 0x002ECE, 0x002ECF, 0x002ED0, 0x002ED1, 0x002ED2, 0x002ED3, 0x002ED4, 0x002ED5, 0x002ED6, 0x002E96, 0x002E97, 0x002E98, 0x002E99, 0x002E9A, 0x002E9B, 0x002E9C, 0x002E9D, 0x002E9E, 0x002E9F, 0x002EA0, 0x002EFC, 0x002EFD, 0x002EFE, 0x002EFF, 0x002F00, 0x002F01, 0x002F02, 0x002F48, 0x002F49, 0x002F4A, 0x002F4B, 0x002F4C, 0x002F4D, 0x002F4E, 0x002F4F, 0x002F50, 0x002F51, 0x002F52, 0x002F53, 0x002F54, 0x002F55, 0x002F56, 0x002F57, 0x002F58, 0x002F59, 0x002F5A, 0x002F5B, 0x002F5C, 0x002F5D, 0x002F5E, 0x002F5F, 0x002EA1, 0x002EA2, 0x002EA3, 0x002EA4, 0x002EA5, 0x002EA6, 0x002EA7, 0x002EA8, 0x002F03, 0x002F60, 0x002F61, 0x002F62, 0x002F63, 0x002F10, 0x002F11, 0x002F12, 0x002F13, 0x002F14, 0x002F15, 0x002F16, 0x002F20, 0x002F21, 0x002F22, 0x002F23, 0x002F24, 0x002F25, 0x002F26, 0x002F27, 0x002F44, 0x002F45, 0x002EA9, 0x002EAA, 0x002EAB, 0x002ED7, 0x002ED8, 0x002ED9, 0x002EDA, 0x002EDB, 0x002EDC, 0x002EDD, 0x002EDE, 0x002F04, 0x002F05, 0x002F64, 0x002F65, 0x002F3A, 0x002F3B, 0x002F28, 0x002F29, 0x002F17, 0x0033BE, 0x0033BF, 0x003458, 0x0033C1, 0x003459, 0x0033C3, 0x0033C4, 0x0033C5, 0x0033C6, 0x0033C7, 0x0033C8, 0x0033C9, 0x0033CA, 0x0033CB, 0x0033CC, 0x0033CD, 0x0033CE, 0x0033CF, 0x0033D0, 0x0033D1, 0x0033D2, 0x0033D3, 0x0033D4, 0x0033D5 }};

// 1.05: the resident guests - each lives in one room: role 0 = his own chair (table, seat: kTables), 1 = a spot (kSpots), 2 = wanders
struct Resident { std::uint32_t cellId; int role; int table; int seat; int spot; };
inline constexpr std::array<Resident, 143> kResidents = {{
    Resident{0x001378, 0, 19, 1, -1},
    Resident{0x001378, 0, 19, 3, -1},
    Resident{0x001378, 0, 19, 4, -1},
    Resident{0x001378, 0, 20, 2, -1},
    Resident{0x001378, 0, 21, 1, -1},
    Resident{0x001378, 0, 34, 0, -1},
    Resident{0x00080A, 0, 11, 0, -1},
    Resident{0x00080A, 0, 11, 2, -1},
    Resident{0x00080A, 0, 11, 4, -1},
    Resident{0x00080A, 0, 10, 0, -1},
    Resident{0x00080A, 0, 10, 1, -1},
    Resident{0x00080A, 0, 10, 2, -1},
    Resident{0x00080A, 0, 10, 4, -1},
    Resident{0x00080A, 0, 9, 0, -1},
    Resident{0x00080A, 0, 9, 1, -1},
    Resident{0x00080A, 0, 9, 2, -1},
    Resident{0x00080A, 0, 8, 0, -1},
    Resident{0x00080A, 0, 8, 1, -1},
    Resident{0x00080A, 0, 8, 2, -1},
    Resident{0x00080A, 0, 8, 3, -1},
    Resident{0x00080A, 0, 7, 0, -1},
    Resident{0x00080A, 0, 7, 1, -1},
    Resident{0x00080A, 0, 7, 3, -1},
    Resident{0x00080A, 0, 6, 0, -1},
    Resident{0x00080A, 0, 6, 1, -1},
    Resident{0x00080A, 0, 6, 2, -1},
    Resident{0x00080A, 0, 6, 3, -1},
    Resident{0x000801, 0, 0, 0, -1},
    Resident{0x000801, 0, 1, 0, -1},
    Resident{0x000801, 0, 1, 1, -1},
    Resident{0x000801, 0, 2, 0, -1},
    Resident{0x000801, 0, 3, 0, -1},
    Resident{0x000801, 0, 3, 1, -1},
    Resident{0x000801, 0, 4, 0, -1},
    Resident{0x000801, 0, 5, 0, -1},
    Resident{0x000801, 0, 5, 1, -1},
    Resident{0x000801, 0, 29, 0, -1},
    Resident{0x000801, 0, 29, 1, -1},
    Resident{0x00080C, 0, 12, 0, -1},
    Resident{0x00080C, 0, 12, 2, -1},
    Resident{0x00080C, 0, 13, 0, -1},
    Resident{0x00080C, 0, 13, 1, -1},
    Resident{0x00080C, 0, 14, 0, -1},
    Resident{0x00080C, 0, 14, 1, -1},
    Resident{0x00080C, 0, 30, 2, -1},
    Resident{0x000815, 0, 15, 0, -1},
    Resident{0x000815, 0, 15, 2, -1},
    Resident{0x000815, 0, 16, 0, -1},
    Resident{0x000815, 0, 16, 2, -1},
    Resident{0x000815, 0, 17, 0, -1},
    Resident{0x000815, 0, 17, 2, -1},
    Resident{0x000815, 0, 18, 0, -1},
    Resident{0x000815, 0, 18, 2, -1},
    Resident{0x000815, 0, 22, 2, -1},
    Resident{0x000815, 0, 23, 2, -1},
    Resident{0x000815, 0, 24, 1, -1},
    Resident{0x000815, 0, 24, 2, -1},
    Resident{0x000815, 0, 25, 1, -1},
    Resident{0x000815, 0, 25, 2, -1},
    Resident{0x000815, 0, 26, 1, -1},
    Resident{0x000815, 0, 26, 2, -1},
    Resident{0x000815, 0, 27, 2, -1},
    Resident{0x000815, 0, 28, 1, -1},
    Resident{0x000815, 0, 28, 2, -1},
    Resident{0x000815, 0, 31, 3, -1},
    Resident{0x000815, 0, 32, 4, -1},
    Resident{0x000815, 0, 32, 5, -1},
    Resident{0x000815, 0, 33, 2, -1},
    Resident{0x000815, 0, 33, 5, -1},
    Resident{0x000801, 1, -1, -1, 44},
    Resident{0x000801, 1, -1, -1, 45},
    Resident{0x000801, 1, -1, -1, 46},
    Resident{0x000801, 1, -1, -1, 47},
    Resident{0x000801, 1, -1, -1, 24},
    Resident{0x000801, 1, -1, -1, 25},
    Resident{0x000801, 1, -1, -1, 20},
    Resident{0x000801, 1, -1, -1, 21},
    Resident{0x00080C, 1, -1, -1, 52},
    Resident{0x000815, 1, -1, -1, 0},
    Resident{0x000815, 1, -1, -1, 2},
    Resident{0x000815, 1, -1, -1, 8},
    Resident{0x000815, 1, -1, -1, 9},
    Resident{0x000813, 1, -1, -1, 28},
    Resident{0x000813, 1, -1, -1, 29},
    Resident{0x000813, 1, -1, -1, 30},
    Resident{0x000813, 1, -1, -1, 31},
    Resident{0x000813, 1, -1, -1, 32},
    Resident{0x000813, 1, -1, -1, 33},
    Resident{0x000813, 1, -1, -1, 48},
    Resident{0x001159, 1, -1, -1, 34},
    Resident{0x001159, 1, -1, -1, 35},
    Resident{0x001159, 1, -1, -1, 36},
    Resident{0x001159, 1, -1, -1, 37},
    Resident{0x001159, 1, -1, -1, 38},
    Resident{0x001159, 1, -1, -1, 39},
    Resident{0x001159, 1, -1, -1, 40},
    Resident{0x001159, 1, -1, -1, 41},
    Resident{0x000814, 1, -1, -1, 42},
    Resident{0x000814, 1, -1, -1, 43},
    Resident{0x000801, 2, -1, -1, -1},
    Resident{0x000801, 2, -1, -1, -1},
    Resident{0x000801, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080A, 2, -1, -1, -1},
    Resident{0x00080C, 2, -1, -1, -1},
    Resident{0x00080C, 2, -1, -1, -1},
    Resident{0x000815, 2, -1, -1, -1},
    Resident{0x000815, 2, -1, -1, -1},
    Resident{0x001378, 2, -1, -1, -1},
    Resident{0x001378, 2, -1, -1, -1},
    Resident{0x001159, 2, -1, -1, -1},
    Resident{0x001159, 2, -1, -1, -1},
    Resident{0x000813, 2, -1, -1, -1},
    Resident{0x002F94, 0, 35, 0, -1},
    Resident{0x002F94, 0, 35, 1, -1},
    Resident{0x002F94, 1, -1, -1, 54},
    Resident{0x002F94, 1, -1, -1, 55},
    Resident{0x002F94, 1, -1, -1, 56},
    Resident{0x002F94, 1, -1, -1, 57},
    Resident{0x002F94, 1, -1, -1, 58},
    Resident{0x002F94, 1, -1, -1, 59},
    Resident{0x002F94, 1, -1, -1, 60},
    Resident{0x002F94, 1, -1, -1, 61},
    Resident{0x002F94, 1, -1, -1, 62},
    Resident{0x002F94, 1, -1, -1, 63},
    Resident{0x002F94, 1, -1, -1, 64},
    Resident{0x002F94, 1, -1, -1, 65},
    Resident{0x002F94, 1, -1, -1, 66},
    Resident{0x002F94, 1, -1, -1, 67},
    Resident{0x002F94, 1, -1, -1, 68},
    Resident{0x002F94, 1, -1, -1, 69},
    Resident{0x002F94, 1, -1, -1, 70},
    Resident{0x002F94, 1, -1, -1, 71},
    Resident{0x002F94, 2, -1, -1, -1},
    Resident{0x002F94, 2, -1, -1, -1},
    Resident{0x002F94, 2, -1, -1, -1},
    Resident{0x002F94, 2, -1, -1, -1}
}};

// the eight house fighters (persistent ACHRs): 1-4 fists, 5-8 sword
inline constexpr std::array<std::uint32_t, 16> kFighters = {{ 0x002083, 0x002084, 0x002085, 0x002086, 0x002087, 0x002088, 0x002089, 0x00208A, 0x0020A1, 0x0020A2, 0x0020A3, 0x0020A4, 0x0020A5, 0x0020A6, 0x0020A7, 0x0020A8 }};

// the marks where a bout starts: fist A, fist B, sword A, sword B (invisible XMarkers)
inline constexpr std::array<std::uint32_t, 4> kFightMarks = {{ 0x00208D, 0x00208E, 0x00208F, 0x002090 }};

// each fighter's own spot in the corner (XMarkers): he is moved back there after a bout
inline constexpr std::array<std::uint32_t, 16> kFighterHomes = {{ 0x002091, 0x002092, 0x002093, 0x002094, 0x002095, 0x002096, 0x002097, 0x002098, 0x0020A9, 0x0020AA, 0x0020AB, 0x0020AC, 0x0020AD, 0x0020AE, 0x0020AF, 0x0020B0 }};

// the table signs (0.1.11): activate one to play at that table; kind and bet from the record name
struct TableSign { std::uint32_t base; std::string_view kind; int bet; };
inline constexpr std::array<TableSign, 42> kTableSigns = {{
    TableSign{0x001E58, "blackjack", 1},
    TableSign{0x001E5A, "blackjack", 10},
    TableSign{0x001E5D, "blackjack", 100},
    TableSign{0x001E5B, "blackjack", 25},
    TableSign{0x001E5E, "blackjack", 250},
    TableSign{0x001E59, "blackjack", 5},
    TableSign{0x001E5C, "blackjack", 50},
    TableSign{0x001E5F, "dice_poker", 1},
    TableSign{0x001E61, "dice_poker", 10},
    TableSign{0x001E64, "dice_poker", 100},
    TableSign{0x001E62, "dice_poker", 25},
    TableSign{0x001E65, "dice_poker", 250},
    TableSign{0x001E60, "dice_poker", 5},
    TableSign{0x001E63, "dice_poker", 50},
    TableSign{0x002110, "drinking", 25},
    TableSign{0x001FCC, "holdem", 100},
    TableSign{0x002437, "holdem", 2500},
    TableSign{0x002436, "holdem", 500},
    TableSign{0x0020DC, "holdem", 5000},
    TableSign{0x001E6D, "liars_dice", 1},
    TableSign{0x001E6F, "liars_dice", 10},
    TableSign{0x001E72, "liars_dice", 100},
    TableSign{0x001E70, "liars_dice", 25},
    TableSign{0x001E73, "liars_dice", 250},
    TableSign{0x001E6E, "liars_dice", 5},
    TableSign{0x001E71, "liars_dice", 50},
    TableSign{0x002112, "meadslide", 10},
    TableSign{0x001E74, "shell", 1},
    TableSign{0x001E76, "shell", 10},
    TableSign{0x001E79, "shell", 100},
    TableSign{0x001E77, "shell", 25},
    TableSign{0x001E7A, "shell", 250},
    TableSign{0x001E75, "shell", 5},
    TableSign{0x001E78, "shell", 50},
    TableSign{0x001E66, "six_bones", 1},
    TableSign{0x001E68, "six_bones", 10},
    TableSign{0x001E6B, "six_bones", 100},
    TableSign{0x001E69, "six_bones", 25},
    TableSign{0x001E6C, "six_bones", 250},
    TableSign{0x001E67, "six_bones", 5},
    TableSign{0x001E6A, "six_bones", 50},
    TableSign{0x002113, "sweetroll", 10},
}};

// The guest rooms (CasinoQuarters): number, corridor door ref (an activator: the DLL lets in the renter), bed position, for rent?
struct Room { int number; std::uint32_t door; float bedX, bedY; bool forRent; std::uint32_t cell; int tier; std::uint32_t doorIn; };   // 0.1.25: tier 1 Bronze, 2 Silver, 3 Gold
inline constexpr std::array<Room, 1> kRooms = {{
    Room{1, 0x001926, 38.0f, 15.0f, true, 0x001928, 1, 0x001927}
}};

// Spots (0.1.16): kind "dance" = a free dance spot on the Pleasure Floor. marker = the idle marker ref, quest = its spot quest
struct Spot { std::string_view cell; std::uint32_t cellId; std::string_view kind; std::uint32_t marker, quest; float x, y; };
inline constexpr std::array<Spot, 72> kSpots = {{
    Spot{"CasinoPleasureFloor", 0x000815, "dance", 0x001FB9, 0x001FC3, 1580.0f, 560.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "dance", 0x001FBA, 0x001FC5, 1990.0f, 600.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "dance", 0x001FBB, 0x001FC7, 1980.0f, 1010.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "dance", 0x001FBC, 0x001FC9, 1560.0f, 990.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "barstand", 0x00291E, 0x0028FE, 1596.0f, 2430.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "barstand", 0x00291F, 0x002900, 1788.0f, 2430.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "barstand", 0x002920, 0x002902, 1980.0f, 2430.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "barstand", 0x002921, 0x002904, 2200.0f, 2380.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "chat", 0x002922, 0x002906, 1250.0f, 2450.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "chat", 0x002923, 0x002908, 1330.0f, 2450.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "chat", 0x002924, 0x00290A, 1700.0f, 1390.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "chat", 0x002925, 0x00290C, 1790.0f, 1390.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x002926, 0x00290E, 300.0f, 2300.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x002927, 0x002910, 700.0f, 2300.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x002928, 0x002912, 700.0f, 1800.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x002929, 0x002914, 1100.0f, 1800.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x00292A, 0x002916, 300.0f, 1250.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "cardwatch", 0x00292B, 0x002918, 700.0f, 1250.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "wheelwatch", 0x00292C, 0x00291A, 2140.0f, 1530.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "wheelwatch", 0x00292D, 0x00291C, 2140.0f, 1440.0f},
    Spot{"CasinoHall", 0x000801, "roulettewatch", 0x002BD0, 0x002BAF, 700.0f, 1560.0f},
    Spot{"CasinoHall", 0x000801, "roulettewatch", 0x002BD1, 0x002BB1, 1090.0f, 1560.0f},
    Spot{"CasinoHall", 0x000801, "roulettewatch", 0x002BD2, 0x002BB3, 760.0f, 1440.0f},
    Spot{"CasinoHall", 0x000801, "roulettewatch", 0x002BD3, 0x002BB5, 1030.0f, 1440.0f},
    Spot{"CasinoHall", 0x000801, "chat", 0x002BD4, 0x002BB7, 1250.0f, 1250.0f},
    Spot{"CasinoHall", 0x000801, "chat", 0x002BD5, 0x002BB9, 1340.0f, 1250.0f},
    Spot{"CasinoHall", 0x000801, "chat", 0x002BD6, 0x002BBB, 470.0f, 1250.0f},
    Spot{"CasinoHall", 0x000801, "chat", 0x002BD7, 0x002BBD, 560.0f, 1250.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x002216, 0x00220A, 250.0f, 1605.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x002217, 0x00220C, 520.0f, 1605.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x002218, 0x00220E, 800.0f, 1605.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x002219, 0x002210, 1530.0f, 1605.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x00221A, 0x002212, 1790.0f, 1605.0f},
    Spot{"CasinoFightClub", 0x000813, "watch", 0x00221B, 0x002214, 2060.0f, 1605.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BD9, 0x002BBF, 520.0f, 806.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDA, 0x002BC1, 700.0f, 806.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDB, 0x002BC3, 1090.0f, 806.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDC, 0x002BC5, 1270.0f, 806.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDD, 0x002BC7, 300.0f, 1400.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDE, 0x002BC9, 1490.0f, 1400.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BDF, 0x002BCB, 520.0f, 2010.0f},
    Spot{"CasinoArena", 0x001159, "watch", 0x002BE0, 0x002BCD, 1270.0f, 2010.0f},
    Spot{"CasinoShootingHall", 0x000814, "range", 0x002684, 0x00267E, 190.0f, 440.0f},
    Spot{"CasinoShootingHall", 0x000814, "range", 0x002685, 0x002680, 290.0f, 440.0f},
    Spot{"CasinoHall", 0x000801, "slot", 0x0028E0, 0x0028CC, 110.0f, 257.0f},
    Spot{"CasinoHall", 0x000801, "slot", 0x0028E1, 0x0028CE, 330.0f, 257.0f},
    Spot{"CasinoHall", 0x000801, "slot", 0x0028E2, 0x0028D0, 1353.0f, 257.0f},
    Spot{"CasinoHall", 0x000801, "slot", 0x0028E3, 0x0028D2, 1573.0f, 257.0f},
    Spot{"CasinoFightClub", 0x000813, "slot", 0x0028E6, 0x0028D4, 170.0f, 257.0f},
    Spot{"CasinoFightClub", 0x000813, "slot", 0x0028E7, 0x0028D6, 1720.0f, 257.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "slot", 0x0028E8, 0x0028D8, 170.0f, 257.0f},
    Spot{"CasinoPleasureFloor", 0x000815, "slot", 0x0028E9, 0x0028DA, 500.0f, 257.0f},
    Spot{"CasinoLounge", 0x00080C, "slot", 0x0028E4, 0x0028DC, 1242.0f, 560.0f},
    Spot{"CasinoLounge", 0x00080C, "slot", 0x0028E5, 0x0028DE, 1242.0f, 780.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x003454, 0x003450, 1250.0f, 1554.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033AA, 0x003387, 1408.0f, 1554.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x003455, 0x003452, 1566.0f, 1554.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033AC, 0x00338B, 1100.0f, 2798.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033AD, 0x00338D, 1716.0f, 2798.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033AE, 0x00338F, 786.0f, 1900.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033AF, 0x003391, 786.0f, 2450.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033B0, 0x003393, 2030.0f, 1900.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033B1, 0x003395, 2030.0f, 2200.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033B2, 0x003397, 2030.0f, 2500.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033B3, 0x003399, 730.0f, 2150.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "watch", 0x0033B4, 0x00339B, 730.0f, 2600.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "wheelwatch", 0x0033B5, 0x00339D, 1218.0f, 2867.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "wheelwatch", 0x0033B6, 0x00339F, 1598.0f, 2867.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "chat", 0x0033B7, 0x0033A1, 860.0f, 760.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "chat", 0x0033B8, 0x0033A3, 940.0f, 760.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "chat", 0x0033B9, 0x0033A5, 1960.0f, 760.0f},
    Spot{"CasinoBloodmoonPit", 0x002F94, "chat", 0x0033BA, 0x0033A7, 2040.0f, 760.0f}
}};
}  // namespace casino::layout
