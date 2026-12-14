#pragma once
// The Golden Septim: the staff talk first (0.1.31, his wish 2026-12-07 - "dialogue first, which opens these panels").
// The clerk, the three bookies, the Pleasure Floor's bartender, the Range Master and the moneylender have Skyrim
// dialogue (the plugin's GS_Talk quest, tools/talk_lines.json): you talk (E), pick a topic, they answer - and after
// some answers the page opens (membership, the fight board, the contests, the range, the loan). The DLL hears the
// answers (TESTopicInfoEvent), keeps the dialogue's globals (your membership, your loan, the entry price) and starts the
// quest (also in a game saved before it). TalkFirst=0 in the ini: their pages open at once, as before 0.1.31.
namespace casino::talk
{
	void Init();   // kDataLoaded: the answer listener
	void Tick();   // from the player update: the quest, the globals, the page once the talk is over
	bool TalksFirst(RE::TESObjectREFR* a_ref);   // one of the speakers (and TalkFirst=1): the activation is the game's
}
