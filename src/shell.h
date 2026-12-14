#pragma once
// The Golden Septim: the shell game ("Find the Septim") at the casino tables (0.1.11). Ported from his SkyShell (the
// cups, the coin, the swaps), but started from a table sign, with that table's fixed bet, and no innkeeper/host.

namespace casino::shell
{
	// 0.1.17: started when you sit at a shell table (a_from = your chair); keys play, standing up ends it
	bool Start(float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY);
	void OnKey(std::uint32_t a_scanCode);
	void OnPickMsg(const std::string& a_msg);     // 0.1.43: the clickable cups (dicepick.html, shell mode)
	void PickClosed();                            // 0.1.43: Escape took the cursor: keys until you sit down again
	void End();
	bool Active();
	void Tick();                                  // every frame, on the game thread
	bool OnActivate(RE::TESObjectREFR* a_ref);    // true when it was one of our cups
	void Reset();
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc);
	void AfterLoad();
	constexpr std::uint32_t kSaveRecord = 'SHEL';
}
