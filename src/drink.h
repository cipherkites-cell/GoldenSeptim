#pragma once
// The Golden Septim: the drinking contest (0.1.25, floor 3, the long table - activate its sign to join).
// Rounds of mead: everyone still in gets a mug on the table; you drink (E / Space / the button), the rivals drink, the
// rivals' chance to stay in drops each round. Your drunk level grows (a blur on the screen, stamina drain).
//   - last one at the table = you: the pot is yours, the drunk effect fades in DrinkSoberSeconds
//   - you pass out (DrinkPassOut): the screen goes black, you wake up in your guest room (the one you rented, or one of your
//     membership's for free tonight) DrinkBlackoutHours later, no effect left; the last rival takes the pot (his rule)
//   - Give up / Escape: you walk away, the entry is lost, the effect fades
namespace MAGELIGHT_API { struct EventData; }

namespace casino::drink
{
	void SetupViews();                                         // after Magelight is ready: drink.html
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);   // main.cpp forwards every Magelight event
	void Tick();                                               // every frame
	bool OnActivate(RE::TESObjectREFR* a_ref);                 // the contest's sign on the long table
	bool Busy();                                               // a contest is on (the long table is taken)
	void Leave();                                              // 0.1.31: the leave key: you give up (the entry is lost)
	void Open();                                               // 0.1.27: open the panel (the bartender's menu)
	void Reset();                                              // new game / before a load
}
