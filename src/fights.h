#pragma once
// Fight Club (floor 2) and the Arena: house fighters, no-death fights, the bookie's bets, tournaments.
// Rules (Elo, odds, bracket, prizes) live in games/fights.h; this file is the Skyrim side.
#include <cstdint>
#include <string>

namespace casino::fights
{
	constexpr std::uint32_t kSaveRecord = 'FIGT';

	void Init();     // after the data is loaded (kDataLoaded): the roster is ready
	void Tick();     // from the player's update
	void Reset();    // new game / before a load: no fight runs, fighters are themselves again
	void AfterLoad();   // after a load: clear runtime state the save does not carry

	bool OnActivate(RE::TESObjectREFR* a_ref);   // the bookie, the champions' plaque, the fighters
	bool OnMessage(const std::string& a_msg);    // from the fight page (fight.html)
	bool PanelOpen();                            // the page is open: the bookie's keys belong to it

	// main.cpp: the page (Magelight UI). Show = false hides it.
	bool PageShow(const std::string& a_json);
	bool PageReady();

	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);   // 0.1.21c: record version 2 = 16 fighters
	void ResetRoster();   // 0.1.21c: before a load / new game: every fighter to his tier's start rating

	// for the console / his test notes: the roster and the records as HUD lines
	void ShowRecords();

	// 0.1.20: a self test that needs no key presses (ini FightSelfTest=1): it logs the roster, the ring, the bookie and
	// then opens the odds board, so a failed page shows up in GoldenSeptim.log instead of "nothing happened".
	void SelfTest();

	// 0.1.20b: standing by the bookie, the B key opens his board too (an NPC with a Talk menu can swallow the activation)
	bool WantsKey();
	bool OpenFromKey();

	// 0.1.25: you are fighting in a bout now (the casino's "no weapons" rule leaves your own bout alone)
	bool PlayerInBout();
	bool ActorInBout(RE::Actor* a_act);   // 1.07b: in a bout or the brawl now
	// 1.06 (he died in the Gauntlet): the player's essential flag on his own record too (the runtime flag alone did not hold);
	// on = remember the record's old flag, off = put it back
	void PlayerBaseEssential(bool a_on);
	// 1.07 (bug hunt): your flag is still held after a bout (the safe seconds) and the Gauntlet starts - it takes the
	// flag over: true + your real flag from before the bout; the bout will not put it back later (that would make you
	// killable inside the run, or keep you unkillable for good)
	bool TakeOverPlayerFlag(bool& a_wasEssential);
	bool PlayerWaitsForBell();   // 0.1.36b: in the ring before the bell (walk-in, taunts, countdown, rest): no moving, no hitting
	int  BookieRingOf(RE::TESObjectREFR* a_ref);   // 0 = not a bookie, 1 fists, 2 sword, 3 the Arena
	void OpenBoard(int a_ring, bool a_you);       // 0.1.31: after the bookie's answer (talk.cpp); a_you: "I want to fight"
}
