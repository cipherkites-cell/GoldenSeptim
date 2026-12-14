#pragma once
// The Golden Septim: Dice Poker and Six Bones on the real tables (0.1.11). Real dice roll in the tray, round buttons on
// the table; a small Magelight panel shows the score. Rules and opponent AI ported from his SkyDice 2.1 (rules.js).

namespace casino::dice
{
	// a_kind: "dice_poker" / "six_bones"; the table at (a_x, a_y), top at a_top; a_bet: the table's stake
	// 0.1.17: started when you sit at the table (a_from = your chair); keys play, standing up ends it
	bool Start(std::string_view a_kind, float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY, float a_dealerX, float a_dealerY, int a_table);   // a_dealer: the croupier (0.1.19: the house's tray); a_table: kTables (0.1.34: its guests play Dice Poker too)
	void OnKey(std::uint32_t a_scanCode);
	void OnBar(const std::string& a_msg);   // 0.1.34: a click / key on the action bar (bar.html): "press:<id>", "amt:<n>"
	void OnPickMsg(const std::string& a_msg);   // 0.1.22: the clickable panel (dicepick.html)
	void PickClosed();                         // 0.1.22: Escape closed it
	void End();
	bool Active();
	void Tick();
	bool OnActivate(RE::TESObjectREFR* a_ref);   // our dice and buttons
	void Reset();
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc);
	void AfterLoad();
	constexpr std::uint32_t kSaveRecord = 'DICE';
}
