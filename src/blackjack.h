#pragma once
// The Golden Septim: blackjack at the casino tables (0.1.11). Ported from his SkyJack (the round, the cards, the
// buttons, the coins), but started from a table sign, with that table's fixed bet, and no innkeeper/host.

namespace casino::bj
{
	// a game at the table at (a_x, a_y) (cell coordinates = world coordinates in an interior), top at a_top;
	// a_bet: the table's stake
	// 0.1.17: started when you sit at a blackjack table (a_from = your chair); keys play, standing up ends it
	bool Start(float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY, int a_table);   // a_table: kTables (its guests play too)
	void OnKey(std::uint32_t a_scanCode);
	void OnBar(const std::string& a_msg);   // 0.1.34: a click / key on the action bar (bar.html): "press:<id>", "amt:<n>"
	void End();
	bool Active();
	void Tick();                                  // every frame, on the game thread
	bool OnActivate(RE::TESObjectREFR* a_ref);    // true when it was one of our buttons
	void Reset();                                 // a new game / a load starts: forget the old objects
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc);   // inside the load loop, for our record
	void AfterLoad();                             // objects saved during a game are deleted
	constexpr std::uint32_t kSaveRecord = 'BJAK';
}
