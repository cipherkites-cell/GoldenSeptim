#pragma once
// The Golden Septim: tables that look played at (0.1.36, his wish: "make it look like the NPCs are really playing -
// cards or dice on the table ... no need to really do it; when the player joins, a new game starts").
// While guests sit at a card or dice table in your cell and you do not play there, the table shows a game in progress:
// the deck, each guest's cards (or dice) and a few chips in front of them, the dealer's cards; now and then the hand is
// "dealt" again. Nothing is played. When you sit down there, it all goes and the real game starts fresh.
namespace casino::props
{
	void Tick();                   // from the player update (works once a second)
	void ClearTable(int a_table);  // you sit down there (before its game puts its own things on it)
	void Reset();                  // a load / a new game
}
