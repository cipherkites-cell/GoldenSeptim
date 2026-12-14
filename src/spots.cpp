// The Golden Septim: guests sent to idle-marker spots (0.1.16). See spots.h.
// Like the seats (seats.cpp): a spot quest runs = enabled and not stopping (this CommonLib's IsRunning() does not look at
// the enabled flag); it is started only for someone, 1 s after a stop; the guest goes into alias 0 once it runs.

#include "pch.h"

#include "layout_gen.h"
#include "seats.h"
#include "spots.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <random>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
}

namespace casino::spots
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

		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		template <class T>
		T* Form(std::uint32_t a_local)
		{
			const auto id = Full(a_local);
			return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
		}
		bool Residents() { return casino::IniSetting("ResidentGuests", 1.0f) > 0.5f; }   // 1.05 (seats.cpp)
		RE::Actor* GuestActor(int a_guest) { return a_guest >= 0 && a_guest < int(L::kGuests.size()) ? Form<RE::Actor>(L::kGuests[a_guest]) : nullptr; }
		std::string Name(RE::Actor* a) { return a ? std::string(a->GetDisplayFullName()) : std::string("nobody"); }
		bool InCell(int a_spot, RE::TESObjectCELL* a_cell) { return a_cell && Full(L::kSpots[a_spot].cellId) == a_cell->GetFormID(); }
		float Dist2D(RE::TESObjectREFR* a, RE::TESObjectREFR* b)
		{
			const auto p = a->GetPosition(), q = b->GetPosition();
			return std::hypot(p.x - q.x, p.y - q.y);
		}

		struct State
		{
			int    guest = -1;          // kGuests index, -1 = free
			bool   applied = false;     // in the quest's aliases
			double wishedAt = 0, appliedAt = 0, restartAt = 0;
			int    nudges = 0;
			bool   walk = false;        // 0.1.36b: he walks here from another spot of this cell (no pop-in)
		};
		std::array<State, L::kSpots.size()> g_spot{};
		RE::FormID                          g_lastCell = 0;
		bool                                g_clean = true;
		double                              g_nextWork = 0, g_nextChurn = 0;

		bool QuestRuns(const RE::TESQuest* a_q) { return a_q && a_q->IsEnabled() && !a_q->IsStopping(); }
		void StopQuest(int a_spot)
		{
			if (auto* q = Form<RE::TESQuest>(L::kSpots[a_spot].quest); q && q->IsEnabled()) q->Stop();
			g_spot[a_spot].restartAt = Now() + 1.0;
		}
		bool EnsureRunning(int a_spot)
		{
			auto* q = Form<RE::TESQuest>(L::kSpots[a_spot].quest);
			if (!q) return false;
			if (QuestRuns(q)) return true;
			if (Now() < g_spot[a_spot].restartAt || q->IsStopping()) return false;
			q->Start();
			g_spot[a_spot].restartAt = Now() + 2.0;
			return QuestRuns(q);
		}

		bool GuestOnSpot(int a_guest)
		{
			for (auto& s : g_spot) if (s.guest == a_guest) return true;
			return false;
		}
		// a guest who is free: not at a table, not on a spot already
		int PickGuest(int a_not = -1)   // a_not: the guest who just left (not sent straight back)
		{
			std::vector<int> free;
			for (int g = 0; g < int(L::kGuests.size()); ++g)
				if (g != a_not && !GuestOnSpot(g) && !casino::seats::GuestSeated(g) && GuestActor(g)) free.push_back(g);
			return free.empty() ? -1 : free[RandInt(0, int(free.size()) - 1)];
		}

		void Assign(int a_spot, int a_guest)
		{
			auto& s = g_spot[a_spot];
			s = { a_guest, false, Now(), 0, s.restartAt, 0 };
			casino::seats::ReserveGuest(a_guest, true);
			logger::info("spots: {} -> {} spot {} ({:.0f}, {:.0f})", Name(GuestActor(a_guest)), L::kSpots[a_spot].kind, a_spot, L::kSpots[a_spot].x, L::kSpots[a_spot].y);
		}
		void Free(int a_spot, bool a_home = true)
		{
			auto& s = g_spot[a_spot];
			if (s.guest < 0) return;
			const int g = s.guest;
			s.guest = -1;
			s.applied = false;
			StopQuest(a_spot);
			casino::seats::ReserveGuest(g, false);
			if (auto* a = GuestActor(g)) {
				if (a_home) casino::seats::SendGuestHome(g);   // 0.1.32: his place in the main hall (from another room)
				a->EvaluatePackage(true, false);
			}
		}

		void CleanAll()   // after a load: no spot quest runs for us
		{
			for (int i = 0; i < int(L::kSpots.size()); ++i)
				if (auto* q = Form<RE::TESQuest>(L::kSpots[i].quest); q && q->IsEnabled()) StopQuest(i);
		}

		// how many guests a kind of spot wants in the cell (0.1.30: "watch" = by the fight rings, standing and watching)
		void Range(std::string_view a_kind, int& a_lo, int& a_hi)
		{
			a_lo = a_hi = 0;
			if (a_kind == "dance") { a_lo = int(casino::IniSetting("DanceGuestsMin", 3.0f)); a_hi = int(casino::IniSetting("DanceGuestsMax", 4.0f)); }
			else if (a_kind == "watch") { a_lo = int(casino::IniSetting("WatchGuestsMin", 4.0f)); a_hi = int(casino::IniSetting("WatchGuestsMax", 6.0f)); }
			else if (a_kind == "range") { a_lo = int(casino::IniSetting("RangeGuestsMin", 1.0f)); a_hi = int(casino::IniSetting("RangeGuestsMax", 2.0f)); }   // 0.1.30e
			else if (a_kind == "slot") { a_lo = int(casino::IniSetting("SlotGuestsMin", 1.0f)); a_hi = int(casino::IniSetting("SlotGuestsMax", 3.0f)); }   // 0.1.36
			// 0.1.36b (his wish: a busier Pleasure Floor): at the bar, talking pairs, watching the card games, by the wheel
			else if (a_kind == "barstand") { a_lo = int(casino::IniSetting("BarStandGuestsMin", 2.0f)); a_hi = int(casino::IniSetting("BarStandGuestsMax", 4.0f)); }
			else if (a_kind == "chat") { a_lo = int(casino::IniSetting("ChatGuestsMin", 2.0f)); a_hi = int(casino::IniSetting("ChatGuestsMax", 4.0f)); }
			else if (a_kind == "cardwatch") { a_lo = int(casino::IniSetting("CardWatchGuestsMin", 2.0f)); a_hi = int(casino::IniSetting("CardWatchGuestsMax", 4.0f)); }
			else if (a_kind == "roulettewatch") { a_lo = int(casino::IniSetting("RouletteWatchGuestsMin", 2.0f)); a_hi = int(casino::IniSetting("RouletteWatchGuestsMax", 4.0f)); }   // 0.1.39: the Main Hall
			else if (a_kind == "wheelwatch") { a_lo = int(casino::IniSetting("WheelWatchGuestsMin", 0.0f)); a_hi = int(casino::IniSetting("WheelWatchGuestsMax", 2.0f)); }
			a_lo = (std::max)(0, a_lo);
			a_hi = (std::max)(a_lo, a_hi);
		}
		int Wanted(std::string_view a_kind)
		{
			int lo = 0, hi = 0;
			Range(a_kind, lo, hi);
			return hi > 0 ? RandInt(lo, hi) : 0;
		}
		void FillCell(RE::TESObjectCELL* a_cell)
		{
			std::map<std::string_view, std::vector<int>> byKind;
			for (int i = 0; i < int(L::kSpots.size()); ++i)
				if (InCell(i, a_cell) && g_spot[i].guest < 0) byKind[L::kSpots[i].kind].push_back(i);
			for (auto& [kind, free] : byKind) {
				std::shuffle(free.begin(), free.end(), g_rng);
				const int want = (std::min)(Wanted(kind), int(free.size()));
				for (int n = 0; n < want; ++n) {
					const int g = PickGuest();
					if (g < 0) break;
					Assign(free[n], g);
				}
			}
		}

		// the guest to the marker once the quest runs (popped in next to it when far, as the seats do); nudged when stuck
		void Apply()
		{
			const double now = Now();
			for (int i = 0; i < int(L::kSpots.size()); ++i) {
				auto& s = g_spot[i];
				if (s.guest < 0) continue;
				auto* a = GuestActor(s.guest);
				auto* marker = Form<RE::TESObjectREFR>(L::kSpots[i].marker);
				auto* q = Form<RE::TESQuest>(L::kSpots[i].quest);
				if (!a || !marker || !q) continue;
				if (!s.applied) {
					if (!EnsureRunning(i)) {
						if (now - s.wishedAt > 20.0 && s.nudges == 0) {
							s.nudges = 1;
							logger::warn("spots: {} waits 20 s for spot quest GS_Spot{:06X} to run", Name(a), L::kSpots[i].quest);
						}
						continue;
					}
					q->ForceRefIntoAlias(1, marker);
					// 0.1.36b: a guest already in this cell walks over (he moves from the bar to the dance floor); one from
					// another cell is popped in next to it, as before
					casino::seats::Wake(a);   // 0.1.39: kept out of sight - back for the spot
					// 1.05: the calm crowd - in the same room he is popped over only while it loads or where you cannot see it
					const bool calm = casino::seats::CalmCrowd();
					const bool pop = !calm || casino::seats::CalmJustArrived() || casino::seats::CalmUnseen(a, marker->GetPosition());
					if (a->GetParentCell() != marker->GetParentCell() || (!s.walk && Dist2D(a, marker) > 400.0f && pop)) a->MoveTo(marker);
					q->ForceRefIntoAlias(0, a);
					a->EvaluatePackage(true, false);
					s.applied = true;
					s.appliedAt = now;
					continue;
				}
				if (!QuestRuns(q)) { s.applied = false; continue; }   // something stopped it: again
				if (Dist2D(a, marker) < 120.0f) { s.appliedAt = now; continue; }
				if (now - s.appliedAt > 15.0) {
					s.appliedAt = now;
					if (++s.nudges <= 3) logger::info("spots: nudge {} ({:.0f} from spot {})", Name(a), Dist2D(a, marker), i);
					// 1.05: the calm crowd - after three tries he gives the spot up (kept out of sight when you do not look)
					if (casino::seats::CalmCrowd() && s.nudges > 3) {
						const bool hide = casino::seats::CalmUnseen(a, a->GetPosition());
						logger::info("spots: {} could not reach spot {} - gives it up{}", Name(a), i, hide ? " and is kept out of sight" : "");
						Free(i, false);
						if (hide) casino::seats::CalmHide(a);
						continue;
					}
					if (s.walk && s.nudges >= 3 && Dist2D(a, marker) > 400.0f && (!casino::seats::CalmCrowd() || casino::seats::CalmUnseen(a, marker->GetPosition())))
						a->MoveTo(marker);   // 0.1.36b: a walk that never arrives
					q->ForceRefIntoAlias(1, marker);
					q->ForceRefIntoAlias(0, a);
					a->EvaluatePackage(true, false);
				}
			}
		}

		// now and then a dancer (watcher) leaves and another guest comes (the count stays in that kind's Min..Max).
		// 0.1.30: one kind per turn (the cell's kinds in turn: the Pleasure Floor dances, the Fight Club watches)
		void Churn(RE::TESObjectCELL* a_cell)
		{
			std::vector<std::string_view> kinds;
			for (int i = 0; i < int(L::kSpots.size()); ++i)
				if (InCell(i, a_cell) && std::find(kinds.begin(), kinds.end(), L::kSpots[i].kind) == kinds.end()) kinds.push_back(L::kSpots[i].kind);
			if (kinds.empty()) return;
			const std::string_view kind = kinds[RandInt(0, int(kinds.size()) - 1)];
			std::vector<int> taken, free;
			for (int i = 0; i < int(L::kSpots.size()); ++i)
				if (InCell(i, a_cell) && L::kSpots[i].kind == kind) (g_spot[i].guest >= 0 ? taken : free).push_back(i);
			if (taken.empty() && free.empty()) return;
			int lo = 0, hi = 0;
			Range(kind, lo, hi);
			int count = int(taken.size()), left = -1;
			if (count > 0 && (count > lo || RandInt(0, 1))) {
				const int i = taken[RandInt(0, count - 1)];
				left = g_spot[i].guest;
				// 0.1.36b (his wish: guests move between the bar, the dance floor and the card corner): now and then he
				// walks to a free spot of another kind in this cell instead of going home
				std::vector<int> other;
				if (RandInt(0, 99) < int(casino::IniSetting("SpotMoveChance", 60.0f)))
					for (int j = 0; j < int(L::kSpots.size()); ++j) {
						if (!InCell(j, a_cell) || g_spot[j].guest >= 0 || L::kSpots[j].kind == kind) continue;
						int jl = 0, jh = 0, have = 0;
						Range(L::kSpots[j].kind, jl, jh);
						for (int m = 0; m < int(L::kSpots.size()); ++m) have += InCell(m, a_cell) && L::kSpots[m].kind == L::kSpots[j].kind && g_spot[m].guest >= 0;
						if (have < jh) other.push_back(j);
					}
				if (!other.empty()) {
					const int j = other[RandInt(0, int(other.size()) - 1)];
					logger::info("spots: {} walks from spot {} ({}) to spot {} ({})", Name(GuestActor(left)), i, kind, j, L::kSpots[j].kind);
					Free(i, false);
					Assign(j, left);
					g_spot[j].walk = true;
				} else {
					logger::info("spots: {} leaves spot {}", Name(GuestActor(g_spot[i].guest)), i);
					Free(i);
				}
				free.push_back(i);
				--count;
			}
			if (count < hi && !free.empty()) {
				const int g = PickGuest(left);
				if (g >= 0) Assign(free[RandInt(0, int(free.size()) - 1)], g);
			}
		}

		void Work()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell || !casino::seats::Ready()) return;   // (after a load: the seats send every guest home first)
			if (g_clean) { g_clean = false; CleanAll(); return; }
			if (Residents()) return;   // 1.05: the spots have their own residents (their packages) - nobody is sent to one
			if (cell->GetFormID() != g_lastCell) {
				g_lastCell = cell->GetFormID();
				for (int i = 0; i < int(L::kSpots.size()); ++i)
					if (g_spot[i].guest >= 0 && !InCell(i, cell)) Free(i);
				FillCell(cell);
				g_nextChurn = Now() + RandInt(90, 180);
			}
			Apply();
			if (Now() >= g_nextChurn && (!casino::seats::CalmCrowd() || casino::IniSetting("GuestChurn", 0.0f) > 0.5f)) {   // 1.05: not in the calm crowd
				g_nextChurn = Now() + RandInt(int(casino::IniSetting("SpotChurnMin", 45.0f)), (std::max)(int(casino::IniSetting("SpotChurnMin", 45.0f)), int(casino::IniSetting("SpotChurnMax", 100.0f))));   // 0.1.36b: was 90-180 s
				Churn(cell);
			}
		}
	}

	void Tick()
	{
		if (Now() < g_nextWork) return;
		g_nextWork = Now() + 0.5;
		Work();
	}

	void Reset()
	{
		for (auto& s : g_spot) s = {};
		g_lastCell = 0;
		g_clean = true;
	}

	std::vector<RE::Actor*> AtSpots(std::string_view a_kind)
	{
		std::vector<RE::Actor*> out;
		if (Residents()) {   // 1.05: the residents of the spots of that kind in your room, standing at theirs now
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* cell = pc ? pc->GetParentCell() : nullptr;
			for (int g = 0; g < int(L::kResidents.size()) && g < int(L::kGuests.size()); ++g) {
				const auto& r = L::kResidents[g];
				if (r.role != 1 || r.spot < 0 || r.spot >= int(L::kSpots.size()) || L::kSpots[r.spot].kind != a_kind) continue;
				auto* a = GuestActor(g);
				auto* marker = Form<RE::TESObjectREFR>(L::kSpots[r.spot].marker);
				if (a && marker && cell && a->GetParentCell() == cell && a->Is3DLoaded() && !a->IsDisabled() && !a->IsDead() &&
					Dist2D(a, marker) < 200.0f)
					out.push_back(a);
			}
			return out;
		}
		for (int i = 0; i < int(L::kSpots.size()); ++i) {
			const auto& s = g_spot[i];
			if (s.guest < 0 || !s.applied || L::kSpots[i].kind != a_kind) continue;
			auto* a = GuestActor(s.guest);
			auto* marker = Form<RE::TESObjectREFR>(L::kSpots[i].marker);
			if (a && marker && a->Is3DLoaded() && a->GetParentCell() == marker->GetParentCell() && Dist2D(a, marker) < 120.0f) out.push_back(a);
		}
		return out;
	}
}
