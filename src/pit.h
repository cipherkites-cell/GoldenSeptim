#pragma once
// The Golden Septim: the Bloodmoon Pit (1.06). The Beast Pit: the Pitmaster shows a card of the next three fights - a
// side against a side, often a group against one big beast (3 wolves against a cave bear) - with the odds of each side.
// You pick a fight, back a side with a stake (or just watch), and the beasts appear in the pit (the game's own
// creatures, spawned at the pit marks) and fight until one side is dead. The dead vanish 4-5 s after they fall
// (PitDespawnSeconds), the winners 5 s after the fight. Odds: each side's strength from its beasts (power x count^1.4),
// the house keeps PitEdge (6%). No save data: a new card every visit.
// Later in this file: the Gauntlet (you against waves of undead), the mudcrab race.
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::pit
{
	bool OnActivate(RE::TESObjectREFR* a_ref);   // the Pitmaster: his card
	void SetupViews();                            // main.cpp, when the Magelight UI is there
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	void Tick();                                  // from the player update
	void Reset();                                 // a new game / before a load: no fight, no spawned beasts
	bool Busy();                                  // a beast fight is on
	// 1.07 (his wish: "the hosts open their page with no dialogue - give them some"): the Pit's three hosts talk first
	// (talk.cpp); the answer opens the card. a_mode: "fight" (the Pitmaster), "race" (the Crab Keeper), "gaunt" (the
	// Gauntlet Master)
	bool IsHost(RE::TESObjectREFR* a_ref);
	void OpenCard(const char* a_mode);
}
