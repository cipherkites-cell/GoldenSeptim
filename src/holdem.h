#pragma once
// The Golden Septim: Texas Hold'em at the Poker Room tables and the VIP tournament table (0.1.18).
// Rules and opponents: his Cloud District Hold'em (games/holdem_engine.h, games/holdem_ai.h). Played like the other
// tables: sit on a chair, keys play, a panel shows the table; real cards (SkyJack models) on the felt.

namespace casino::poker
{
	void Begin(int a_table, int a_seat);   // you sat down at a Hold'em table
	bool Active();
	bool GrandTourneyAt(int a_table);      // 0.1.31: today this Poker Room table plays the Grand Tournament (its own rule: Silver)
	void End();                            // you stood up (cash table: your chips come back as gold)
	void OnKey(std::uint32_t a_scanCode);
	void OnActivateKey();   // 0.1.22: Activate (E) while you sit: look at your cards (it does not stand you up; L leaves)
	void OnBar(const std::string& a_msg);   // 0.1.34: a click / key on the action bar (bar.html): "press:<id>", "amt:<n>"
	void Tick();
	void Reset();
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc);
	void AfterLoad();
	constexpr std::uint32_t kSaveRecord = 'HOLD';
	// 0.1.30 (Hold'em phase 2): your record over all visits - hands, hands won, biggest pot, cash net, tournaments
	constexpr std::uint32_t kRecordRecord = 'HREC';
	void SaveRecord(SKSE::SerializationInterface* a_intfc);
	void ReadRecord(SKSE::SerializationInterface* a_intfc);
	void ResetRecord();
}
