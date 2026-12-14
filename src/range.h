#pragma once
// The Golden Septim: the Shooting Hall (0.1.25) - contests at the Range Master, and the moving target.
//   Archery        - 5 arrows at the two fixed targets (a lent bow + 5 arrows: no weapons of your own in the casino)
//   Moving target  - 5 arrows at the target sliding along its rail (faster during the contest)
//   Knife throwing - a timing bar: stop the marker in the middle; a real dagger sticks in the board where it lands
// Each contest has one fixed entry fee (his rule: you pick a game, not a bet); 1-3 named rivals shoot too, the best
// total takes the pot (all the entries, less the house's cut). Rules: games/archery.h.
#include <cstdint>
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::range
{
	void Init();                                   // kDataLoaded: the bow-release listener
	void SetupViews();                             // after Magelight is ready: range.html, rangehud.html, throw.html
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);   // main.cpp forwards every Magelight event
	void Tick();                                   // every frame: arrows in flight, the throwing board, the HUD
	bool IsMaster(RE::TESObjectREFR* a_ref);       // the Range Master (members.cpp's guard)
	bool OnActivate(RE::TESObjectREFR* a_ref);     // the Range Master: his page
	void OpenPage();                               // 0.1.31: her page (after the dialogue)
	bool InContest();                              // 0.1.31: a contest runs (you stay on the line)
	void Leave();                                  // 0.1.31: the leave key: you give up (the entry is lost)
	bool ThrowContest();                           // 0.1.32: the knife contest runs (E throws, as your attack does)
	void ThrowKey();                               // 0.1.32: E pressed - throw now (main.cpp's key listener)
	bool BowAllowed();                             // a bow contest runs: the casino's no-weapons rule lets the bow be
	float TargetSpeed(float a_normal);             // the moving target's speed now (faster in its contest)
	void Reset();                                  // new game / before a load: no contest
}
