#pragma once
// The Golden Septim: the moneylender (0.1.30, Spec 6.2). He stands on floor 2 (the Fight Club) by the bookie.
//   - members only; one loan at a time, up to your level's limit (LoanMax1-4)
//   - interest: LoanWeekRate (20%) every 7 game days; the loan is due after LoanDueDays (14)
//   - overdue: the debt grows LoanOverdueRate (30%) a week and he lends you nothing more until it is paid
//     0.1.30e: and his thugs (vanilla WIThug) find you in the wilds - LoanThugDays overdue and LoanThugAmount owed
//   - pay back any part at any time; the HUD reminds you two days before the day and when it is overdue
#include <cstdint>
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::loan
{
	constexpr std::uint32_t kSaveRecord = 'LOAN';

	bool IsLender(RE::TESObjectREFR* a_ref);
	bool OnActivate(RE::TESObjectREFR* a_ref);   // the moneylender: his page
	void OpenPage();
	void SetupViews();                            // main.cpp, when the Magelight UI is there
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	void Tick();
	int  Owed();                                  // 0 = no debt
	bool Overdue();

	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);   // v2: + the thugs' day and waves
	void Reset();   // new game / a save without a loan
}
