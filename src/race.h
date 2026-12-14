#pragma once
// The Golden Septim: the Bloodmoon Pit's mudcrab race (1.06, his pick: idea 4). Four crabs of the Pit (plugin
// REF_CRAB1-4, switched off between races) race down their lanes from the south start marks to the north finish marks.
// The Pitmaster's card (pit.html, "Mudcrab Race" tab) shows the four with their form tonight and what each pays; you back
// one (or just watch). The race: a 3-2-1, the gong, then each crab runs in short bursts - a dash, a steady run, or it
// stops to wave its claws at the crowd. The first one over the line wins; the others finish too. A small board at the
// top of the screen (crabhud.html) shows the lanes while they run. Odds: the same race simulated 2000 times for each
// card, the house keeps CrabEdge (7%).
// ini: CrabEnable, CrabEdge, CrabSpeed, CrabClearSeconds
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::pit::race
{
	void        SetupViews();                       // the race board (HUD)
	bool        OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	void        Tick();
	void        Reset();
	bool        Busy();                             // a race is on
	std::string CardJson();                         // for the Pitmaster's page: {"crabs":[{"n","form","pays"}],"busy"}
	std::string Start(int a_crab, int a_stake);     // a_crab -1: just watch. "" = started, else the reason (for the page)
	void        NewCard();                          // after a race / on a new visit
}
