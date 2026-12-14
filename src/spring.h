#pragma once
// The Golden Septim: Dibella's Spring (0.1.35b, his wish: "the pool area - almost nothing there").
// - bathe: stay in the warm water SpringBathSeconds and Dibella blesses you (her shrine's blessing, once a game day)
// - the massage mat: pay SpringMassagePrice, the screen goes dark, an hour passes, you get up Well Rested (for
//   SpringRestHours; the DLL takes it off again)
// - Dibella's statue: offer a coin (SpringOfferingGold) - now and then the goddess smiles and the water gives gold back
#include <cstdint>

namespace casino::spring
{
	constexpr std::uint32_t kSaveRecord = 'SPRG';
	void Tick();                                   // from the player update
	bool OnActivate(RE::TESObjectREFR* a_ref);     // the mat, the statue
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
	void Reset();                                  // a new game / before a load
	bool IsMasseuse(RE::TESObjectREFR* a_ref);     // 1.07: she talks first ("I'd like a massage") - talk.cpp
	void StartMassage();                           // 1.07: her answer (the same as using the mat)
}
