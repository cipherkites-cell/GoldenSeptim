#pragma once
// The Golden Septim: guests sent to idle-marker spots (0.1.16). Now: 2-4 guests dance on the free dance spots of the
// Pleasure Floor while you are there. Later (the bigger crowd): watch / drink spots, the same way.
// Each spot has a spot quest in the plugin (alias 0 = the guest with a UseIdleMarker package, alias 1 = the marker),
// started and filled like the seat quests (seats.cpp).

namespace casino::spots
{
	void Tick();    // every frame (works twice a second)
	void Reset();   // a new game / a load

	// guests who stand at their spot of this kind now (in the cell you are in)
	std::vector<RE::Actor*> AtSpots(std::string_view a_kind);
}
