#pragma once
// The Golden Septim: which card deck a table plays with (0.1.30e, his wish: the Hold'em standalone's card sets at the
// tables). 0 = the classic SkyJack cards, 1 Heroes & Legends, 2 The Civil War, 3 Dawnguard, 4 Dibella's Favour,
// 5 The Guilds, 6 Standard (real suits) - his Cloud District Hold'em art (meshes\CloudHoldem\Cards\...).
// Each Hold'em / blackjack table has its own deck: the tables of a kind take the decks in turn (ini TableDeck<n> with
// n = the table's number in the layout overrides it; CardDecks=0 = the classic cards everywhere).
#include "layout_gen.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
}

namespace casino::decks
{
	inline constexpr int         kDecks = 7;
	inline constexpr const char* kName[kDecks] = { "Classic", "Heroes & Legends", "The Civil War", "Dawnguard", "Dibella's Favour", "The Guilds", "Standard" };

	inline int ForTable(int a_table)
	{
		namespace L = casino::layout;
		if (a_table < 0 || a_table >= int(L::kTables.size()) || casino::IniSetting("CardDecks", 1.0f) < 0.5f) return 0;
		const float own = casino::IniSetting(("TableDeck" + std::to_string(a_table)).c_str(), -1.0f);
		if (own >= 0.0f) return int(own) % kDecks;
		const std::string_view kind = L::kTables[a_table].kind;
		const bool holdem = kind.starts_with("holdem");
		int k = 0;   // this table's number among the tables of its kind
		for (int i = 0; i < a_table; ++i)
			if (holdem ? L::kTables[i].kind.starts_with("holdem") : L::kTables[i].kind == kind) ++k;
		return holdem ? 1 + k % 6 : k % kDecks;   // Hold'em: the themed decks; blackjack: classic first, then the themes
	}
	inline std::uint32_t Card(int a_deck, int a_index)   // a_index: suit * 13 + rank (ace first), as kBjCards
	{
		namespace L = casino::layout;
		const int i = a_index < 0 ? 0 : a_index > 51 ? 51 : a_index;
		return a_deck >= 1 && a_deck <= 6 ? L::kThemeCards[std::size_t(a_deck - 1)][std::size_t(i)] : L::kBjCards[std::size_t(i)];
	}
	inline std::uint32_t Pack(int a_deck)
	{
		namespace L = casino::layout;
		return a_deck >= 1 && a_deck <= 6 ? L::kThemePacks[std::size_t(a_deck - 1)] : L::kBase_BJ_DECK;
	}
}
