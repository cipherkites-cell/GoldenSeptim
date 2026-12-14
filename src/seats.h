#pragma once
// The Golden Septim: who sits at the game tables (0.1.12).
// - A croupier sits at the dealer side (the north chair) of every dice / card / shell table in the cell you are in.
// - 0 to 2 guests sit at each of those tables (they come and go). They wait in the Guest Quarters corridor.
// - You sit on a free chair to play; standing up leaves. While you sit at a game, keys play it (OnKey).
// People are seated with the seat quests in the plugin (one per chair: an actor alias with a sit package + the chair),
// as in his Cloud District Hold'em.

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace casino::seats
{
	void Init();    // kDataLoaded: the key sink
	void Tick();    // every frame (works twice a second)
	void PrepareFor(RE::TESObjectREFR* a_door);   // 0.1.27: a door was used: seat the guests of the cell behind it now
	void Reset();   // a new game / a load: nobody is seated by us

	int        PlayerTable();                  // kTables index of the table you sit at (a player chair), -1 = none
	int        PlayerSeat();
	RE::Actor* GuestAt(int a_table, int a_seat);    // a guest who sits there now (nullptr = none)
	int        GuestIndex(RE::Actor* a_actor);      // 0..kGuests-1 (20 since 0.1.30), -1 = not a guest
	RE::Actor* Croupier(int a_table);
	// 0.1.30e: who sits now at the tables of a kind in your cell ("drinking", "sweetroll", "bar"): the contests' rivals
	struct Seated { RE::Actor* actor; std::string name; float x, y; };
	std::vector<Seated> SeatedAt(std::string_view a_kind);
	int&       Purse(int a_guest);                  // a guest's gold
	void       SendAway(int a_table, int a_seat);   // a guest leaves the table (out of gold)
	// 0.1.16 (spots.cpp): a guest who dances (or later watches / drinks) is not seated; a seated guest is not sent to a spot
	bool       GuestSeated(int a_guest);
	void       ReserveGuest(int a_guest, bool a_reserved);
	bool       Ready();
	void       Wake(RE::Actor* a_guest);           // 0.1.39: a guest kept out of sight comes back (sent to a seat or a spot)
	// 0.1.30f: the Poker Room tournament (many tables): who sits at a table (seat, guest - walking there counts),
	// fill its free chairs with free guests who have a_need gold (nobody taken from other tables), move a guest to
	// another table (he walks over; a_seat -1 = any free chair), and keep the churn away from the tournament tables
	std::vector<std::pair<int, int>> Assigned(int a_table);
	int        FillFree(int a_table, int a_need);
	bool       MoveGuest(int a_guest, int a_table, int a_seat);
	void       LockTable(int a_table, bool a_locked);
	RE::Actor* GuestActorOf(int a_guest);
	void SendGuestHome(int a_guest);                // 0.1.32: to his place in the main hall (from another room)
	// 1.05: the calm crowd (spots.cpp uses the same rules)
	bool CalmCrowd();
	bool CalmJustArrived();                         // the room is still loading / you just came in
	bool CalmUnseen(RE::Actor* a_who, const RE::NiPoint3& a_to);   // neither he nor where he goes is in front of you
	void CalmHide(RE::Actor* a_who);                // kept out of sight (Wake brings him back)
	int        Invite(int a_table, int a_count);   // 0.1.18: more guests to this table (Hold'em); how many come                             // the after-load clean-up is done (guests are home)

	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);   // 0.1.30: v2 = guest count + purses
	constexpr std::uint32_t kSaveRecord = 'GSTS';
}

namespace casino
{
	// main.cpp: the table you sit at / leave (it starts that table's game); a key while you sit at a game
	bool TableSat(int a_table, int a_seat);   // true: a game runs there (then the table keys are taken)
	void TableStood(int a_table);
	void TableKey(std::uint32_t a_scanCode);
	bool TableGameOn();   // 0.1.36c: a card / dice / cups game of yours runs (not Hold'em: it has its own E)
	// 0.1.34: the action bar (main.cpp) - seats.cpp sends it the arrows, Activate (E) and K while the cursor is not up
	bool BarOn();
	bool BarWheel();   // 0.1.35: the mouse wheel moves the raise amount now
	void BarKey(const char* a_key);   // "left", "right", "up", "down", "use"
	void BarToggle();                 // K: mouse <-> keys
	// for the games (holdem.cpp, blackjack.cpp, dice.cpp)
	bool BarAvailable();              // the page is loaded (BarUi=1): the game shows its bar
	bool BarMouse();                  // 0.1.40: the bar has the cursor (a left click is the page's)
	void Bar(const std::string& a_json, bool a_turn, int a_turnNo);
	void BarHide();
	void StandUp();
	// 0.1.34b: the buttons on the table - your table's middle (x, y) and top, the direction from your chair to the middle,
	// and how far from the middle (towards you) the row of buttons lies
	void BarFrame(float a_x, float a_y, float a_top, float a_awayX, float a_awayY, float a_row);
	// 0.1.34c: more things you can look at and press (E / left click): your dice ("die:<n>"), your cards ("look:<k>")
	void BarTargets(std::vector<std::pair<std::string, RE::NiPoint3>> a_targets);
}
