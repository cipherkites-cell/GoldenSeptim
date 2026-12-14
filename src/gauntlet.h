#pragma once
// The Golden Septim: the Gauntlet (1.06, the Bloodmoon Pit; his pick: idea 6 + 13). You pay an entry at the Pitmaster
// ("The Gauntlet" tab), he lets you into the Beast Pit and the undead come in waves (the game's levelled draugr and
// skeletons: they match your level). Your own weapons, armour and magic. His rule: you are essential like in the Fight
// Club - at GauntletEndHealth (10%) you go down, the run ends and you lose what you had won so far. After each wave: a
// rest (the Pitmaster's healer gives back some health) and a choice - fight on for more, or take your winnings. The
// prize grows each wave (ini GauntletPay1-5, tenths of the entry); wave 5 cleared = the Champion's purse.
// ini: GauntletEnable, GauntletEndHealth, GauntletRestHeal, GauntletDownSeconds, GauntletPay1..5, GauntletWaveSize
#include <cstdint>
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::pit::gauntlet
{
	constexpr std::uint32_t kSaveRecord = 'GSGT';   // 1.07: the Pit's lent gear of a run that was on when you saved
	void        Save(SKSE::SerializationInterface* a_intfc);
	void        ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
	bool        TakeOverPlayerFlag(bool& a_wasEssential);   // 1.07: the same, the other way (a bout starts right after a run)
	void        SetupViews();
	bool        OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	void        Tick();
	void        Reset();
	bool        Busy();                     // a run is on (you are in the pit)
	std::string CardJson();                 // for the Pitmaster's page
	std::string Start(int a_entry, int a_kit);   // 1.06: + the weapon picked (0..5)         // "" = started, "-" = refused with its own message, else the reason
	int         CleanLeftovers();           // pit.cpp, a safe moment in the Pit: the undead of a run you left take away
}

namespace casino::pit { bool GauntletOn(); }   // members.cpp: weapons and magic are allowed in a run
