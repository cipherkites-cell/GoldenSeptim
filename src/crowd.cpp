// The Golden Septim: the crowd (0.1.35). See crowd.h.
#include "pch.h"
#include "layout_gen.h"
#include "crowd.h"
#include "seats.h"   // 0.1.39: who is a guest (the staff never chat or laugh)
#include "fights.h"  // 1.07b: who is in a bout (no idles on his mark)
#include "contests.h"
#include "drink.h"
#include "range.h"
#include "spots.h"
#include <set>
#include <map>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <random>
#include <vector>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
}

namespace casino::crowd
{
	namespace
	{
		namespace L = casino::layout;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		std::mt19937 g_rng{ std::random_device{}() };
		int          RandInt(int a_lo, int a_hi) { return std::uniform_int_distribution<int>(a_lo, a_hi)(g_rng); }
		double       RandReal(double a_lo, double a_hi) { return std::uniform_real_distribution<double>(a_lo, a_hi)(g_rng); }
		float        Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		bool         On() { return Ini("Crowd", 1.0f) > 0.5f; }
		RE::FormID   Full(std::uint32_t a_local) { return a_local ? casino::FastFormID(a_local, L::kPlugin) : 0; }

		// ---- Skyrim.esm forms
		constexpr RE::FormID kApplaud[4] = { 0x0D8730, 0x0D8731, 0x0D8732, 0x0D8733 };   // IdleApplaud2..5
		constexpr RE::FormID kCheer = 0x0F7C8C;                                           // IdleCivilWarCheer
		constexpr RE::FormID kLaugh = 0x075C5F;                                           // IdleLaugh
		constexpr RE::FormID kNodYes = 0x058B45, kNodNo = 0x058B46;                       // LooseDialogueResponsePositive / Negative
		constexpr RE::FormID kPoint = 0x0FFA0C, kWipeBrow = 0x0977EC;                     // IdlePointClose, IdleWipeBrow
		constexpr RE::FormID kClap = 0x0F86FF;                                            // NPCHumanClap (SNDR)

		struct Job
		{
			double            at = 0;
			RE::ActorHandle   who;
			RE::FormID        idle = 0;        // a TESIdleForm, or 0: ...
			const char*       event = nullptr; // ... an animation graph event
		};
		struct Clap { double at; RE::NiPoint3 pos; };
		std::vector<Job>  g_jobs;
		std::vector<Clap> g_claps;
		double            g_lastCheer = 0, g_nextChat = 0, g_nextWork = 0;

		bool InCasinoCell(RE::TESObjectCELL* a_cell)
		{
			auto* file = a_cell ? a_cell->GetFile(0) : nullptr;
			return file && _stricmp(std::string(file->GetFilename()).c_str(), std::string(L::kPlugin).c_str()) == 0;
		}
		bool Free(RE::Actor* a)   // standing about: not seated / leaning, not fighting, not dead, loaded
		{
			if (!a || a->IsPlayerRef() || a->IsDead() || !a->Is3DLoaded() || a->IsInCombat()) return false;
			if (auto* st = a->AsActorState(); !st || st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) return false;
			return true;
		}
		// the people in your cell within a_radius of a_at, nearest first
		std::vector<RE::Actor*> PeopleNear(const RE::NiPoint3& a_at, float a_radius)
		{
			std::vector<std::pair<float, RE::Actor*>> found;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell || !InCasinoCell(cell)) return {};
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
				if (Free(a)) {
					const float d = a->GetPosition().GetDistance(a_at);
					if (d <= a_radius) found.push_back({ d, a });
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			std::sort(found.begin(), found.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
			std::vector<RE::Actor*> out;
			for (auto& [d, a] : found) out.push_back(a);
			return out;
		}
		bool PlayIdle(RE::Actor* a_actor, RE::FormID a_idle)
		{
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(a_idle);
			auto* proc = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
			if (!idle || !proc || !a_actor->Is3DLoaded()) return false;
			return proc->PlayIdle(a_actor, idle, nullptr);
		}
		void PlaySound(RE::FormID a_sndr, const RE::NiPoint3& a_at, float a_volume)
		{
			if (Ini("Sounds", 1.0f) < 0.5f) return;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle handle;
			audio->GetSoundHandle(handle, form);
			if (!handle.IsValid()) return;
			handle.SetPosition(a_at);
			handle.SetVolume(std::clamp(a_volume * Ini("SoundVolume", 1.0f), 0.0f, 1.0f));
			handle.Play();
		}
		void Later(double a_in, RE::Actor* a_who, RE::FormID a_idle, const char* a_event = nullptr)
		{
			if (a_who) g_jobs.push_back({ Now() + a_in, a_who->GetHandle(), a_idle, a_event });
		}
		void Face(RE::Actor* a_who, const RE::NiPoint3& a_at)
		{
			const auto p = a_who->GetPosition();
			const float dx = a_at.x - p.x, dy = a_at.y - p.y;
			if (dx * dx + dy * dy > 1.0f) a_who->SetHeading(std::atan2(dx, dy));
		}

		// a guest who stands about says something to the one nearest him (gestures only: no voices)
		void Chatter()
		{
			if (auto* ui = RE::UI::GetSingleton(); ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME))) return;
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return;
			auto people = PeopleNear(player->GetPosition(), Ini("ChatterRadius", 1800.0f));
			// 0.1.39 (his test: "dealers and barmaids laugh for no reason - they should never laugh"): only the guests chat
			std::erase_if(people, [](RE::Actor* a_a) { return casino::seats::GuestIndex(a_a) < 0; });
			if (people.size() < 2) return;
			auto* a = people[RandInt(0, int(people.size()) - 1)];
			RE::Actor* b = nullptr;   // the one he talks to: the nearest other free person, close by
			float      bd = Ini("ChatterPairDistance", 260.0f);
			for (auto* o : people)
				if (o != a) {
					const float d = o->GetPosition().GetDistance(a->GetPosition());
					if (d < bd) { bd = d; b = o; }
				}
			if (b && b->GetPosition().GetDistance(player->GetPosition()) < 120.0f) b = nullptr;   // (not right in your face)
			if (b) { Face(a, b->GetPosition()); Face(b, a->GetPosition()); }
			if (b || RandInt(0, 2) == 0) {   // talks (hands and head) for a few seconds
				if (a->NotifyAnimationGraph("IdleDialogueExpressiveStart")) Later(RandReal(3.5, 6.0), a, 0, "IdleForceDefaultState");
				else PlayIdle(a, RandInt(0, 1) ? kNodYes : kPoint);
			} else {
				const RE::FormID solo[3] = { kPoint, kWipeBrow, kNodYes };   // 0.1.39: no laughing (his wish)
				PlayIdle(a, solo[RandInt(0, 2)]);
			}
			if (b) {   // and the other answers
				const RE::FormID answer[4] = { kNodYes, kNodYes, kNodNo, kNodYes };   // 0.1.39: no laughing
				Later(RandReal(2.0, 4.5), b, answer[RandInt(0, 3)]);
			}
		}
	}

	namespace
	{
		// 1.07b (his test: "some NPCs just stand in place doing nothing"): anyone of the casino who has stood on one spot
		// for IdlerStillSeconds (6) does something now and then (every IdlerMin..Max, 12..30 s): looks around, looks far
		// off, hands behind his back, arms crossed, examines something, wipes his brow. Not the croupiers (their own
		// stances), the musicians and dancers, the fighters in a bout, your follower, animals, nor anyone you talk to.
		// ini Idlers (1 on / 0 off), IdlerRadius (2500).
		constexpr RE::FormID kLookAround = 0x0F5D98, kLookFar = 0x075C62, kHandsBehind = 0x0B240A, kArmsCrossed = 0x0FF7F4,
		                     kExamine = 0x075C3D;
		struct Still { RE::NiPoint3 at; double since = 0, next = 0; };
		std::map<RE::FormID, Still> g_still;
		bool Human(RE::Actor* a)
		{
			static auto* npcKw = RE::TESForm::LookupByID<RE::BGSKeyword>(0x013794);   // ActorTypeNPC
			auto* race = a ? a->GetRace() : nullptr;
			return race && npcKw && race->HasKeyword(npcKw);
		}
		bool Performer(RE::Actor* a)
		{
			static constexpr std::uint32_t kIds[] = { L::kBase_ENT_BARD_HALL, L::kBase_ENT_BARD_LOUNGE, L::kBase_ENT_BARD_VIP, L::kBase_ENT_LUTIST,
				L::kBase_ENT_FLUTIST, L::kBase_ENT_DRUMMER, L::kBase_ENT_SPRING_LUTIST, L::kBase_ENT_DANCER1, L::kBase_ENT_DANCER2,
				L::kBase_ENT_DANCER3, L::kBase_ENT_DANCER4, L::kBase_ENT_DANCER5, L::kBase_ENT_DANCER6, L::kBase_ENT_DANCER7,
				L::kBase_ENT_DANCER8, L::kBase_ENT_DANCER9, L::kBase_ENT_DANCER10, L::kBase_REF_DRUMMER_PIT1, L::kBase_REF_DRUMMER_PIT2 };   // (review: + the Pit's drummers)
			static std::set<RE::FormID> croupiers;   // (the same forms all game: looked up once)
			if (croupiers.empty())
				for (int t = 0; t < int(L::kTables.size()); ++t)
					if (auto* c = casino::seats::Croupier(t)) croupiers.insert(c->GetFormID());
			if (croupiers.contains(a->GetFormID())) return true;
			for (const auto id : kIds) if (Full(id) == a->GetFormID()) return true;
			return false;
		}
		void Idlers()
		{
			static double at = 0;
			const double  now = Now();
			if (now - at < 1.0 || Ini("Idlers", 1.0f) < 0.5f) return;
			at = now;
			if (auto* ui = RE::UI::GetSingleton(); ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME))) return;
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return;
			// (review: the contests play their own idles on the rivals - the dance steps, the drinking - none of ours then)
			if (casino::contests::PlayerInContest() || casino::drink::Busy() || casino::range::InContest()) return;
			// (review: the guests at the dance floor, the slot machines and the range are busy - their marker plays for them)
			std::set<RE::Actor*> busy;
			for (const char* k : { "dance", "slot", "range" }) for (auto* b : casino::spots::AtSpots(k)) busy.insert(b);
			int played = 0;
			for (auto* a : PeopleNear(player->GetPosition(), Ini("IdlerRadius", 2500.0f))) {
				if (!Human(a) || a->IsPlayerTeammate() || casino::fights::ActorInBout(a) || Performer(a) || busy.contains(a)) continue;
				auto&      s = g_still[a->GetFormID()];
				const auto p = a->GetPosition();
				if (s.since == 0 || p.GetDistance(s.at) > 8.0f) { s.at = p; s.since = now; continue; }   // (moving)
				if (now - s.since < Ini("IdlerStillSeconds", 6.0f)) continue;
				if (s.next == 0) { s.next = now + RandReal(0.0, 8.0); continue; }   // (not all at once)
				if (now < s.next || played >= 2) continue;
				s.next = now + RandReal(Ini("IdlerMin", 12.0f), (std::max)(Ini("IdlerMin", 12.0f), Ini("IdlerMax", 30.0f)));
				static constexpr RE::FormID kPick[] = { kLookAround, kLookFar, kHandsBehind, kArmsCrossed, kExamine, kWipeBrow, kHandsBehind, kLookAround };
				const RE::FormID idle = kPick[RandInt(0, int(std::size(kPick)) - 1)];
				if (!PlayIdle(a, idle)) continue;
				++played;
				if (idle == kHandsBehind || idle == kArmsCrossed) Later(RandReal(8.0, 16.0), a, 0, "IdleForceDefaultState");   // (hands down again)
			}
			if (g_still.size() > 400) g_still.clear();
		}
	}

	void Cheer(const RE::NiPoint3& a_at, int a_size, bool a_force)
	{
		if (!On()) return;
		const double now = Now();
		if (!a_force && now - g_lastCheer < 6.0) return;
		g_lastCheer = now;
		const int  size = std::clamp(a_size, 1, 2);
		auto       people = PeopleNear(a_at, Ini("CheerRadius", 1400.0f) * (size == 2 ? 1.4f : 1.0f));
		const int  want = int(Ini("CheerPeople", 8.0f)) * size;
		if (int(people.size()) > want) people.resize(std::size_t(want));
		for (auto* a : people) {
			Face(a, a_at);
			const RE::FormID idle = (size == 2 && RandInt(0, 2) == 0) ? kCheer : kApplaud[RandInt(0, 3)];
			Later(RandReal(0.0, 0.9), a, idle);
		}
		std::vector<RE::NiPoint3> from;
		for (auto* a : people) { auto p = a->GetPosition(); p.z += 110.0f; from.push_back(p); }
		if (from.empty()) from.push_back({ a_at.x, a_at.y, a_at.z + 110.0f });
		const int claps = int(Ini("CheerClaps", 6.0f)) * size;
		for (int i = 0; i < claps; ++i) g_claps.push_back({ now + RandReal(0.2, 2.8), from[RandInt(0, int(from.size()) - 1)] });
		logger::info("crowd: a cheer ({} people, size {})", people.size(), size);
	}

	// 1.06 (his pick, idea 10): a drinker slides off the bench - the guests standing near the table turn and laugh at him.
	// Only guests (never the staff: his rule from 0.1.39), only now and then (not more than one laugh every 4 s).
	void Laugh(const RE::NiPoint3& a_at, int a_people)
	{
		if (!On() || Ini("CrowdLaughs", 1.0f) < 0.5f) return;
		static double last = 0;
		const double  now = Now();
		if (now - last < 4.0) return;
		last = now;
		auto people = PeopleNear(a_at, Ini("LaughRadius", 1200.0f));
		std::erase_if(people, [](RE::Actor* a_a) { return casino::seats::GuestIndex(a_a) < 0; });
		if (int(people.size()) > a_people) people.resize(std::size_t((std::max)(0, a_people)));
		for (auto* a : people) {
			Face(a, a_at);
			Later(RandReal(0.2, 1.2), a, RandInt(0, 3) ? kLaugh : kPoint);
		}
		if (!people.empty()) logger::info("crowd: {} laugh", people.size());
	}

	// 0.1.36b (his wish: "taunt before the fight"): gestures only (no voices): he faces his foe, points at him, then
	// raises his fist (or laughs at him) - while both wait on their marks before the bell. ini FightTaunts (1 on / 0 off).
	void Taunt(RE::Actor* a_fighter, RE::Actor* a_foe)
	{
		if (!a_fighter || !a_foe || a_fighter->IsPlayerRef() || Ini("FightTaunts", 1.0f) < 0.5f) return;
		Face(a_fighter, a_foe->GetPosition());
		const double t0 = RandReal(0.3, 1.2);
		Later(t0, a_fighter, kPoint);
		Later(t0 + RandReal(1.8, 2.4), a_fighter, RandInt(0, 2) == 0 ? kLaugh : kCheer);
		logger::info("crowd: {} taunts {}", a_fighter->GetDisplayFullName(), a_foe->GetDisplayFullName());
	}

	void Tick()
	{
		const double now = Now();
		for (std::size_t i = 0; i < g_claps.size();) {
			if (now >= g_claps[i].at) {
				PlaySound(kClap, g_claps[i].pos, Ini("CheerVolume", 0.8f));
				g_claps.erase(g_claps.begin() + std::ptrdiff_t(i));
			} else ++i;
		}
		for (std::size_t i = 0; i < g_jobs.size();) {
			if (now >= g_jobs[i].at) {
				const Job j = g_jobs[i];
				g_jobs.erase(g_jobs.begin() + std::ptrdiff_t(i));
				auto a = j.who.get();
				if (a && !a->IsDead() && a->Is3DLoaded()) {
					if (j.event) { if (Free(a.get())) a->NotifyAnimationGraph(j.event); }   // 1.07b: (not on one who sat down meanwhile)
					else if (Free(a.get())) PlayIdle(a.get(), j.idle);
				}
			} else ++i;
		}
		if (now < g_nextWork) return;
		g_nextWork = now + 0.25;
		if (On()) Idlers();   // 1.07b
		if (!On() || now < g_nextChat) return;
		const float every = (std::max)(1.0f, Ini("ChatterSeconds", 5.0f));
		g_nextChat = now + RandReal(every * 0.6, every * 1.4);
		Chatter();
	}

	void Reset()
	{
		g_still.clear();   // 1.07b
		g_jobs.clear();
		g_claps.clear();
		g_lastCheer = 0;
		g_nextChat = Now() + 10.0;
	}
}
