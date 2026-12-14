#pragma once
// The Golden Septim: membership (0.1.25, his rule 2026-12-07) and the casino's house rules.
//   - you buy a membership from the Casino Clerk at the reception; without one the door to the hall stays shut and no
//     game takes your money
//   - each level has a bet limit (Bronze 100, then 300, 500, 1000 - names and prices are placeholders in the ini):
//     a table, slot machine or wheel with a bigger bet is closed to you, fight bets stop at the limit
//   - no weapons and no magic in the casino: a drawn weapon or spell is put away (your own bout: fights.cpp)
// The guard: the Activate key is looked at BEFORE the game uses it (seats.cpp's input hook) when you look at the hall
// door, the clerk, a bookie or a game chair - so a shut door never opens and a table never seats you.
#include <cstdint>
#include <string>
#include <string_view>

namespace casino::members
{
	constexpr std::uint32_t kSaveRecord = 'MEMB';

	int         Level();               // 0 = none, 1..4
	// 0.1.30 (his rule: "earned by playing, then bought"): every gold you put on a game counts; 1 point per
	// MemberGoldPerPoint (10) gold. 1.04: a level comes by itself at its points (500 / 2,500 / 10,000), or the clerk
	// sells it early (1,000 / 5,000 / 20,000 gold).
	void        AddWagered(int a_gold);
	// 0.1.30e: all gold the games paid you; at MemberTitleWon (1 000 000) you get the title (MemberTitleName)
	void        AddWon(int a_gold, const char* a_what = nullptr);   // 0.1.35: a_what = the game (the ledger's biggest win)
	// 0.1.35 (his wish: the Player's Ledger at the reception): counters for the ledger ("slot_pulls", "jackpots", ...)
	void        Note(const char* a_key, std::int64_t a_add = 1);
	std::int64_t Stat(const char* a_key);
	bool        Best(const char* a_key, std::int64_t a_value);   // 0.1.42: keeps the highest (saved); true = a new record
	void        OpenLedger();         // the ledger on the clerk's desk: your record at the Golden Septim
	bool        HasTitle();
	std::string TitleName();
	int         Points();
	int         MaxBet();              // your table limit (0 = not a member; a big number when MembersOnly=0)
	int         WheelMax();            // 0.1.31: your cap on a wheel spin (roulette, Kynareth's Wheel): 50 / 100 / 250 / 250
	int         FightMax();            // 0.1.31: your cap on a fight bet: 50 / 500 / 1000 / 2000
	bool        CanPlayVip(bool a_tell);   // 0.1.31: the VIP salon's games (Gold and up)
	std::string LevelName(int a_level);
	// may you play for this bet? a_tell: say why not on the HUD
	bool CanPlay(int a_bet, bool a_tell, int a_shown = -1);   // a_shown: the amount the message names (default a_bet)
	// 0.1.25: a table: Hold'em asks a tenth of its buy-in (Bronze plays the Poker Room, the VIP's 5000 needs Gold)
	int  TableNeed(std::string_view a_kind, int a_bet);
	bool CanPlayTable(std::string_view a_kind, int a_bet, bool a_tell);

	void Init();                                   // kDataLoaded: the crosshair listener
	void Tick();                                   // from the player update: the no-weapons rule
	bool OnActivate(RE::TESObjectREFR* a_ref);     // the clerk: his page
	bool OnMessage(const std::string& a_msg);      // from member.html
	void OpenPage();
	// 0.1.31 (the dialogue, talk.cpp): the clerk; the first membership bought by talking to her; its price
	bool IsClerkRef(RE::TESObjectREFR* a_ref);
	void JoinFromTalk();
	int  JoinPrice();

	// the input hook (seats.cpp): is the crosshair on something we guard, and take this Activate press?
	bool GuardWants();
	bool GuardTake(bool a_down);

	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);   // v2 (0.1.30): + gold wagered
	void Reset();   // new game / before a load
}
