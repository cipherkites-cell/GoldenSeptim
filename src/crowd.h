#pragma once
// The Golden Septim: the crowd (0.1.35, his wish: "the hall reacts to wins; make the guests talk or do something").
// - Cheer(): the people near a big moment (a slot jackpot, a big Hold'em pot, a knockout in the ring) clap and cheer:
//   applause / cheer idles and claps spread over a few seconds.
// - Tick(): now and then a guest who stands around (not seated, not walking) "talks": a talking gesture, a laugh, a nod;
//   a guest close by answers with a nod or a laugh.
// ini: Crowd (1 on / 0 off), CheerRadius, CheerPeople, CheerClaps, CheerVolume, ChatterSeconds, ChatterRadius

namespace casino::crowd
{
	void Cheer(const RE::NiPoint3& a_at, int a_size, bool a_force = false);   // a_size 1 = a good win, 2 = a big one (more people, longer);
	                                                                          // a_force: even right after another cheer (0.1.36b)
	void Laugh(const RE::NiPoint3& a_at, int a_people);   // 1.06: the guests near a_at laugh at something (a drinker under the table)
	void Taunt(RE::Actor* a_fighter, RE::Actor* a_foe);  // 0.1.36b: a fighter before the bell - points at his foe, raises his fist / laughs
	void Tick();                                        // every frame (works a few times a second)
	void Reset();                                       // a new game / a load
}
