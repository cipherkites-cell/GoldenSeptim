#pragma once
// The Golden Septim: floor 3's small contests (0.1.25) - rules in games/party_games.h.
//   Mead slide (the bar counter, its sign at the west end): 3 slides each against 2 rivals; a power marker sweeps, you
//     stop it; a real tankard slides along the counter: Copper 500-560 (1), Silver 560-600 (3), Gold 600-640 (5), past
//     640 it falls off the end. Best total takes the pot.
//   Sweetroll contest (the long table, its sign at the west end): 60 seconds; a bite = stop the marker in the green band
//     (narrower with each roll eaten), 3 bites a roll, a miss = a cough and 2 seconds lost. Most rolls wins (a tie: whoever
//     finished first). The rivals eat at their own pace - their plates empty on the table as they go.
namespace MAGELIGHT_API { struct EventData; }

namespace casino::contests
{
	void SetupViews();                                         // after Magelight is ready: party.html
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);   // main.cpp forwards every Magelight event
	void Tick();                                               // every frame
	bool OnActivate(RE::TESObjectREFR* a_ref);                 // the two signs
	bool TableBusy();                                          // the sweetroll contest has the long table
	bool PlayerInContest();                                    // 0.1.31: the slide or the sweetrolls run (you stay in place)
	void Leave();                                              // 0.1.31: the leave key: you give up (the entry is lost)
	bool IsHost(RE::TESObjectREFR* a_ref);                     // 0.1.27: the Pleasure Floor's bartender
	void OpenMenu();                                           // 0.1.27: her list of the three contests
	bool IsDanceHost(RE::TESObjectREFR* a_ref);                // 0.1.36b: the Dance Master by the dance floor
	void OpenDance();                                          // 0.1.36b: her offer (the dance contest)
	void Reset();                                              // new game / before a load
}
