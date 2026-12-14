#pragma once
// The Golden Septim: the recorded voices (0.1.37). Every line is a dialogue line of the talk quest (the plugin): a moment
// has a topic of its own (layout_gen.h: kBase_VOICE_<ROLE>_<MOMENT>), and the speaker SAYS it (ObjectReference.Say), so
// the game plays the voice file with its lip file and subtitle and picks one of the moment's lines at random - only a
// line recorded with the speaker's own voice type (the plugin's conditions).
// Greetings and walk-by remarks are the plugin's Hello topic: the game plays them by itself.
// GoldenSeptim.ini: Voices=0 turns them off, VoiceRange (units) = how far from you someone still speaks, VoiceGap (s).

#include <cstdint>

namespace casino::voice
{
	// a_who says the moment a_topic (plugin-local id). a_gap: seconds since this person's last line (0 = the ini's
	// VoiceGap). a_chance 0..1: say it only sometimes. True when it was sent.
	bool Say(RE::Actor* a_who, std::uint32_t a_topic, float a_gap = 0.0f, float a_chance = 1.0f);
	// the croupier of a table (kTables index)
	bool Croupier(int a_table, std::uint32_t a_topic, float a_gap = 0.0f, float a_chance = 1.0f);
	// a staff member by the reference key's local id (kBase_REF_...)
	bool Staff(std::uint32_t a_ref, std::uint32_t a_topic, float a_gap = 0.0f, float a_chance = 1.0f);
	// the croupier nearest to you in your cell (roulette, the wheel, the slots: no seat of yours)
	RE::Actor* NearestCroupier(float a_within = 1500.0f);
	RE::Actor* HostOr(std::uint32_t a_ref, float a_within = 1500.0f);   // 0.1.38: a game's own host (its ref), else the nearest croupier
	// a guest (kGuests) within a_within of a point, picked at random (the crowd at a ring); nullptr = none
	// the loaded actor whose base NPC is a_base (plugin-local: kBase_NPC_...): staff with no reference key
	RE::Actor* ByBase(std::uint32_t a_base);
	bool       StaffBase(std::uint32_t a_base, std::uint32_t a_topic, float a_gap = 0.0f, float a_chance = 1.0f);
	RE::Actor* GuestNear(const RE::NiPoint3& a_at, float a_within = 900.0f);
	// the same as Say, a_seconds later (a second line after the first: a result after the call)
	void SayAfter(RE::Actor* a_who, std::uint32_t a_topic, double a_seconds, float a_chance = 1.0f);
	bool       Chance(float a_p);
	// 1.04: did the DLL make a_who say a line in the last a_seconds (his line may still be playing)?
	bool       SpokeWithin(RE::Actor* a_who, double a_seconds);
	void       Init();                                  // kDataLoaded: the barter menu sink (a bartender thanks you)
	void       OnActivate(RE::TESObjectREFR* a_ref);    // the way out: the clerk says goodbye
	void       Tick();                                  // a fight outside the rings: the guard
}
