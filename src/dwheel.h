#pragma once
// The Golden Septim: the Daedric Wheel's page (1.06, the Bloodmoon Pit). Activate the wheel: a dark page shows the 16
// princes (his sigils) and what each pays, you choose your stake and spin - the page closes and you watch the wheel
// (main.cpp: SpinDaedric). His rule: every field pays a multiple of the stake, nothing else.
namespace MAGELIGHT_API { struct EventData; }

namespace casino::dwheel
{
	bool Open();          // false: no page (the wheel spins at the default stake)
	void SetupViews();
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);
}
