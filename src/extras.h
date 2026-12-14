#pragma once
// The Golden Septim: the extras (0.1.36b, his art v6 - "Go on"):
// - the announcer: every casino message (main.cpp Hud) is a themed banner at the top of the screen (toast.html) -
//   gold in the casino, iron in the Fight Club / Arena, rose on the Pleasure Floor / in the spring; the big war banner
//   (+ the knockout splash) for the fight calls. Without the page: the game's own message, as before.
// - the Grand Jackpot: every slot pull feeds one pot (JackpotShare of the bet); a rare pull takes it all; the board in
//   the hall says how much it holds.
// - trophies in your room: a cup for each contest you win (3 on the shelf), a plaque for each tournament you win (3 on
//   the wall), the Champion's Belt on its stand once you win a tournament.
// - the weekly Gazette: a stand at the entrance; its page tells the week's news (winners, fights, the jackpot, gossip).
#include <cstdint>
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::extras
{
	constexpr std::uint32_t kSaveRecord = 'GSXT';
	void SetupViews();                                    // from SetupMagelight
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	void Tick();                                          // from the player update
	bool OnActivate(RE::TESObjectREFR* a_ref);            // the jackpot board, the Gazette stand
	void Save(SKSE::SerializationInterface* a_intfc);
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
	void Reset();

	bool Toast(const std::string& a_text);                // the announcer (false: not shown - use the game's message)
	void BigCall(const std::string& a_title, const std::string& a_sub = {}, bool a_ko = false);   // the war banner
	int  JackpotPull(int a_bet, bool a_guest, const std::string& a_who = {});   // every slot pull: feeds the pot; > 0 = won it
	int  Jackpot();
	void WonContest(const std::string& a_what);           // a cup (and the news)
	void WonTournament(const std::string& a_what);        // a plaque + the belt (and the news)
	void News(const std::string& a_text);                 // a line for the Gazette
	void ShowGazette(const std::vector<std::string>& a_events = {});   // 0.1.38: the events board opens the Gazette (its Events box)
}
