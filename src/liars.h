#pragma once
// The Golden Septim: Liar's Dice (0.1.12). Sit at the Liar's Dice table: you and the guests there (or the croupier when
// you are alone) each get five dice under a cup. Bid on how many dice of a face are on the whole table, or call
// "Liar!". The last one with dice takes the pot. Keys while you sit; the panel shows the bids.

namespace casino::liars
{
	void Begin(int a_table, int a_seat);   // you sat down
	void End();                            // you stood up (a match not finished is lost)
	bool Active();
	void Tick();
	void OnKey(std::uint32_t a_scanCode);
	void OnPickMsg(const std::string& a_msg);   // 0.1.33: the clickable panel
	void PickClosed();
	void Reset();
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc);
	void AfterLoad();
	constexpr std::uint32_t kSaveRecord = 'LIAR';
}
