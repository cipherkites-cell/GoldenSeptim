#pragma once
// The Golden Septim: the Music Hall (0.1.16). While you are on the Pleasure Floor the band plays vanilla bard tunes
// (lute, flute, drum) one after another; the dancers and the dancing guests dance while a tune plays, and everyone
// claps after it. Band and dancers do not talk (their activation is blocked: a short line instead).

namespace casino::music
{
	void Tick();                                // every frame (works 4 times a second)
	void Reset();                               // a new game / a load
	bool OnActivate(RE::TESObjectREFR* a_ref);  // true: a musician or dancer (handled)
	void Hold(bool a_on);                       // 0.1.38: the dance contest - tune after tune, no pause, while it runs
}
