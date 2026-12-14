// The Golden Septim: who sits at the game tables (0.1.12, seat quests started as in his Hold'em: 0.1.13). See seats.h.

#include "pch.h"

#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "seats.h"
#include "members.h"
#include "fights.h"
#include "holdem.h"
#include "house.h"   // 0.1.36c: the keys as he set them
#include "liars.h"

#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <random>
#include <set>
#undef GetObject   // (windows.h: GetObject -> GetObjectW, which hid Variable::GetObject)

namespace casino
{
	void ShowHud(const std::string& a_text);   // main.cpp
	float IniSetting(const char* a_key, float a_default);
	void TableMoveAsk();   // main.cpp (1.07: VR - the trigger held asks to leave, as a movement key)
}

namespace casino::seats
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

		// 0.1.18: no dealer chair any more (the croupier stands at an idle marker by the plugin's package)
		bool IsGameTable(const L::Table& t) { return t.seatQuests[0] != 0; }

		// who we put on each chair: (table, seat) -> guest index (or -2 = the croupier)
		constexpr int kCroupier = -2;
		std::map<std::pair<int, int>, int> g_assigned;
		std::array<int, L::kGuests.size()> g_purse{};   // 0.1.30: as many as the plugin has (20 now)
		bool                               g_pursesSet = false;
		RE::FormID                         g_lastCell = 0;
		double                             g_nextWork = 0, g_nextChurn = 0;
		int                                g_playerTable = -1, g_playerSeat = -1;
		bool                               g_keysOn = false;   // you sit at a game: our keys are taken from the game
		bool                               g_clean = true;     // after a load: stop every seat quest, guests back home
		int                                g_purseDay = -1;
		bool                               g_topped = false;   // 1.05: purses checked against the residents' tables since the load
		// 0.1.13 (the 0.1.12 test: croupiers stood behind their chairs, their seat quests "Stopped"): in this CommonLib
		// TESQuest::IsRunning() is "!IsStopping() && !promoteTask" - it does not look at the enabled flag, so a stopped quest
		// says "running", and Stop() only clears that flag. We stopped every seat quest after a load and then never started
		// them again. Now "runs" = enabled and not stopping; a quest is started only for someone, 1 s after a stop.
		std::map<std::uint32_t, double>       g_restartAt;     // seat quest (local id) -> not started before this time
		std::map<std::uint32_t, int>          g_startTries;    // seat quest -> Start() calls that did not make it run
		std::set<std::pair<int, int>>         g_applied;       // in the quest's aliases
		std::map<std::pair<int, int>, double> g_appliedAt;     // when (or when last nudged)
		std::map<std::pair<int, int>, double> g_wishedAt;      // when the seat was given
		std::set<std::pair<int, int>>         g_sitting;       // seen sitting (for the log: who got up again)
		std::map<std::pair<int, int>, int>    g_nudges;
		std::set<int>                         g_reserved;      // 0.1.16: guests on a spot (spots.cpp): not seated
		// 1.05 (his test: "NPCs run around, teleport in front of you, the tables are empty when you come back"): the calm
		// crowd (ini CalmCrowd=1). Guests are put in their places while the room loads; after that nobody is popped next to
		// a chair or spot where you can see it, nobody leaves or swaps places on a timer (GuestChurn=1 brings that back), a
		// guest who cannot reach his chair after a few tries gives it up and is kept out of sight (when you do not look),
		// and the croupiers and bartenders are no longer pulled back to a spot the game will not let them stand on.
		std::set<RE::FormID> g_hidden;
		double               g_calmArrived = 0;   // when you came into this room
		bool Calm() { return casino::IniSetting("CalmCrowd", 1.0f) > 0.5f; }
		bool JustArrived() { return Now() - g_calmArrived < casino::IniSetting("CalmArriveSeconds", 3.0f); }
		bool InView(const RE::NiPoint3& a_at)   // within about 75 degrees ahead of you and 4000 away
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) return false;
			const auto  pp = pc->GetPosition();
			const float h = pc->GetAngleZ(), dx = a_at.x - pp.x, dy = a_at.y - pp.y, len = std::hypot(dx, dy);
			if (len < 1.0f || len > casino::IniSetting("CalmViewDistance", 4000.0f)) return len < 1.0f;
			return (std::sin(h) * dx + std::cos(h) * dy) / len > 0.26f;
		}
		bool Unseen(RE::Actor* a_who, const RE::NiPoint3& a_to) { return a_who && !InView(a_who->GetPosition()) && !InView(a_to); }
		void HideGuest(RE::Actor* a_who)
		{
			if (!a_who || a_who->IsDisabled()) return;
			a_who->Disable();
			g_hidden.insert(a_who->GetFormID());
		}
		// 1.05 (his wish: "more NPCs, locked in their rooms - who sits stays seated, the others move around"): the resident
		// guests. Each guest lives in one room (kResidents): his own chair, a spot, or wandering, kept by his own package in
		// the plugin. The DLL no longer brings anybody from another room: a table's people are the ones whose chair it is,
		// a Hold'em invitation or tournament takes the room's wanderers, and nobody is hidden. ResidentGuests=0: the old way.
		bool Residents() { return casino::IniSetting("ResidentGuests", 1.0f) > 0.5f; }
		int  Role(int a_guest) { return a_guest >= 0 && a_guest < int(L::kResidents.size()) ? L::kResidents[a_guest].role : -1; }
		int  ChairOwner(int a_table, int a_seat)   // the resident whose own chair this is (-1: nobody's)
		{
			for (int g = 0; g < int(L::kResidents.size()); ++g)
				if (L::kResidents[g].role == 0 && L::kResidents[g].table == a_table && L::kResidents[g].seat == a_seat) return g;
			return -1;
		}
		int GuestOf(RE::Actor* a_actor)
		{
			if (!a_actor) return -1;
			for (int g = 0; g < int(L::kGuests.size()); ++g) if (Full(L::kGuests[g]) == a_actor->GetFormID()) return g;
			return -1;
		}
		// the gold a resident needs to play at his own table (a Hold'em buy-in once, else three bets); the Poker Room's
		// wanderers carry enough for the tournaments, the others for an evening
		int Need(int a_guest)
		{
			if (Role(a_guest) == 0) {
				const auto& t = L::kTables[L::kResidents[a_guest].table];
				return t.kind == "holdem" || t.kind == "holdem_vip" ? t.bet : (std::max)(t.bet * 3, 150);
			}
			return 300;
		}
		int FreshPurse(int a_guest)
		{
			if (Role(a_guest) == 0) return Need(a_guest) * RandInt(2, 5) + RandInt(0, 20) * 50;
			if (Role(a_guest) == 2 && a_guest < int(L::kResidents.size())) {
				for (const auto& t : L::kTables)
					if (t.cellId == L::kResidents[a_guest].cellId && (t.kind == "holdem" || t.kind == "holdem_vip")) return RandInt(4, 16) * 500;
			}
			return RandInt(10, 80) * 50;
		}

		RE::Actor* GuestActor(int a_guest) { return a_guest >= 0 && a_guest < int(L::kGuests.size()) ? Form<RE::Actor>(L::kGuests[a_guest]) : nullptr; }
		// 0.1.32 (his test: the guests crowded the Guest Quarters; "move them to the main hall"): each guest has his own
		// place in the main hall (kGuestHomes). Sent home only from another room - in the hall he walks there himself.
		void SendHome(RE::Actor* a_actor, int a_guest)
		{
			if (!a_actor) return;
			RE::TESObjectREFR* home = nullptr;
			if (a_guest >= 0 && a_guest < int(L::kGuestHomes.size())) home = Form<RE::TESObjectREFR>(L::kGuestHomes[a_guest]);
			if (!home) home = Form<RE::TESObjectREFR>(L::kBase_GUEST_HOME);
			if (home && a_actor->GetParentCell() != home->GetParentCell()) a_actor->MoveTo(home);
		}
		RE::TESQuest* SeatQuest(int a_table, int a_seat) { return Form<RE::TESQuest>(L::kTables[a_table].seatQuests[a_seat]); }
		RE::TESObjectREFR* Chair(int a_table, int a_seat) { return Form<RE::TESObjectREFR>(L::kTables[a_table].seats[a_seat].chair); }
		std::string Name(RE::Actor* a) { return a ? std::string(a->GetDisplayFullName()) : std::string("nobody"); }
		bool InCell(int a_table, RE::TESObjectCELL* a_cell) { return a_cell && Full(L::kTables[a_table].cellId) == a_cell->GetFormID(); }

		// 0.1.25: the first four guests (Hrothgar the Lucky, Ingrid Silverpurse, Marcus Varro, Livia Aurelia) are high
		// rollers: they carry enough for the VIP table's 5000 buy-in (topped up every day, and at the first look after a load)
		constexpr int kHighRollers = 8;   // 0.1.31: 8 - the 25/50 Hold'em tables (2500 buy-in) need them too
		constexpr int kRich = 16;         // 1.04: guests 8-15 carry enough for the 50/100 and 100/200 tables (2000 / 4000 buy-in)
		void SetPurses()
		{
			if (Residents()) {   // 1.05: each by what his own table asks
				auto*       cal = RE::Calendar::GetSingleton();
				const int   day = cal ? int(cal->GetHoursPassed() / 24.0f) : 0;
				const bool  fresh = !g_pursesSet || !g_topped || day != g_purseDay;
				if (!fresh) return;
				for (int g = 0; g < int(g_purse.size()); ++g)
					if (!g_pursesSet || g_purse[g] < Need(g)) g_purse[g] = FreshPurse(g);   // (a new day, or a guest new since the save)
				g_pursesSet = g_topped = true;
				g_purseDay = day;
				return;
			}
			if (!g_pursesSet) {
				g_pursesSet = true;
				for (auto& p : g_purse) p = RandInt(10, 80) * 50;   // 500 .. 4000 (0.1.31: Hold'em 5/10 asks 500 now; 1.04: tables up to 200)
				// 1.04: the VIP's 250/500 Hold'em is a 10000 buy-in - the high rollers carry 12000 .. 30000, the rich 4000 .. 12000
				for (int g = 0; g < kHighRollers; ++g) g_purse[g] = RandInt(24, 60) * 500;
				for (int g = kHighRollers; g < kRich && g < int(g_purse.size()); ++g) g_purse[g] = RandInt(8, 24) * 500;
			}
			// every new day a broke guest has money again (their wages, a lucky night elsewhere)
			auto*     cal = RE::Calendar::GetSingleton();
			const int day = cal ? int(cal->GetHoursPassed() / 24.0f) : 0;
			if (day != g_purseDay) {
				g_purseDay = day;
				for (auto& p : g_purse) if (p < 600) p = RandInt(12, 60) * 50;   // 1.04: a 200 table asks 600 (was < 200 -> 200 .. 2000)
				for (int g = 0; g < kHighRollers; ++g) if (g_purse[g] < 10500) g_purse[g] = RandInt(24, 60) * 500;   // 0.1.25; 1.04: 10000 buy-in
				for (int g = kHighRollers; g < kRich && g < int(g_purse.size()); ++g) if (g_purse[g] < 4000) g_purse[g] = RandInt(8, 24) * 500;
			}
		}

		// 0.1.15: who plays at a table stays seated while a bard sings. Vanilla BardAudienceQuest (Skyrim.esm 0x1062A7)
		// fills its Bystander1-5 aliases with NPCs in the bard's location (our Lounge / VIP inn locations) and walks them
		// over to listen; its conditions skip BardAudienceExcludedFaction. Everyone we seat at a game table joins it,
		// and leaves it when the seat is given up (or after a load).
		constexpr RE::FormID kBardAudienceExcluded = 0x10FCB4;   // Skyrim.esm BardAudienceExcludedFaction
		RE::TESFaction*      NoAudience() { return RE::TESForm::LookupByID<RE::TESFaction>(kBardAudienceExcluded); }
		void                 KeepFromBard(RE::Actor* a_actor, bool a_keep)
		{
			auto* f = NoAudience();
			if (!a_actor || !f) return;
			if (!a_keep && Residents() && Role(GuestOf(a_actor)) == 0) return;   // 1.05: his plugin faction - he stays at his chair
			const bool in = a_actor->IsInFaction(f);
			if (a_keep && !in) a_actor->AddToFaction(f, 0);
			else if (!a_keep && in) a_actor->RemoveFromFaction(f);
		}

		bool QuestRuns(const RE::TESQuest* a_q) { return a_q && a_q->IsEnabled() && !a_q->IsStopping(); }
		void StopSeatQuest(std::uint32_t a_qid)
		{
			if (auto* q = Form<RE::TESQuest>(a_qid); q && q->IsEnabled()) q->Stop();
			g_restartAt[a_qid] = Now() + 1.0;
		}
		// the seat quest runs (true), or is started now if it may be (false: not yet)
		bool EnsureRunning(std::uint32_t a_qid)
		{
			auto* q = Form<RE::TESQuest>(a_qid);
			if (!q) return false;
			if (QuestRuns(q)) { g_startTries.erase(a_qid); return true; }
			const double now = Now();
			if (auto it = g_restartAt.find(a_qid); it != g_restartAt.end() && now < it->second) return false;
			if (q->IsStopping()) return false;
			const bool started = q->Start();
			const bool running = QuestRuns(q);
			g_restartAt[a_qid] = now + 2.0;   // (not running yet: look again in 2 s)
			if (!running) {
				const int n = ++g_startTries[a_qid];
				if (n == 1 || n % 10 == 0)
					logger::info("seats: seat quest GS_Seat{:06X}: Start() {} but not running (stopping {}, try {})", a_qid, started, q->IsStopping(), n);
			} else g_startTries.erase(a_qid);
			return running;
		}

		void CleanAll()   // after a load: nobody sits for us yet
		{
			int stopped = 0;
			for (const auto& t : L::kTables) {
				if (!IsGameTable(t)) continue;
				for (int s = 0; s < t.seatCount; ++s)
					if (auto* q = Form<RE::TESQuest>(t.seatQuests[s]); q && q->IsEnabled()) { StopSeatQuest(t.seatQuests[s]); ++stopped; }
			}
			for (int g = 0; g < int(L::kGuests.size()); ++g)
				if (auto* a = GuestActor(g)) {
					KeepFromBard(a, false);
					SendHome(a, g);   // 0.1.32: his place in the main hall. 1.05: in his own room
					if (Residents() && a->IsDisabled()) a->Enable(false);   // 1.05: nobody is kept out of sight any more
				}
			g_hidden.clear();
			for (const auto& t : L::kTables)
				if (IsGameTable(t)) KeepFromBard(Form<RE::Actor>(t.croupier), true);   // 0.1.27b FIX: they stay at their tables (was false: they went to the bards)
			logger::info("seats: after the load: {} seat quests stopped, guests home", stopped);
		}

		// really sitting on that chair (his Hold'em's SitsOn): on it, the sitting done
		bool SitsOn(RE::Actor* a_actor, RE::TESObjectREFR* a_chair)
		{
			if (!a_actor || !a_chair || a_actor->GetOccupiedFurniture().get().get() != a_chair) return false;
			if (auto* st = a_actor->AsActorState(); st && st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kIsSitting) return false;
			return true;
		}
		int SitState(RE::Actor* a_actor)
		{
			auto* st = a_actor ? a_actor->AsActorState() : nullptr;
			return st ? static_cast<int>(st->GetSitSleepState()) : -1;
		}

		// 0.1.36 (his test: "when you come back into a room most of the players stand"): next to the chair, on the floor
		// (MoveTo a chair would stand them ON it), BESIDE it (a_side 1 / -1: its right / left as it faces the table).
		// It was behind the chair, away from the table - for a chair with its back to a wall that is inside the wall,
		// and the guest stood there for good (the log: "nudge ... 50 away, sit state 0, try 10").
		void PlaceBeside(RE::Actor* a_actor, int a_table, RE::TESObjectREFR* a_chair, int a_side)
		{
			const auto& t = L::kTables[a_table];
			const auto  c = a_chair->GetPosition();
			float dx = c.x - t.x, dy = c.y - t.y;
			const float len = (std::max)(1.0f, std::sqrt(dx * dx + dy * dy));
			dx /= len; dy /= len;
			const float px = -dy * float(a_side), py = dx * float(a_side);   // across the chair
			a_actor->MoveTo(a_chair);
			a_actor->SetPosition({ c.x + px * 58.0f - dx * 8.0f, c.y + py * 58.0f - dy * 8.0f, c.z }, true);
		}
		// the quest runs: the chair and the person into its aliases (the sit package does the rest)
		bool SeatPerson(int a_table, int a_seat, RE::Actor* a_actor)
		{
			auto*       q = SeatQuest(a_table, a_seat);
			auto*       chair = Chair(a_table, a_seat);
			if (!q || !chair || !a_actor || !QuestRuns(q)) return false;
			q->ForceRefIntoAlias(1, chair);
			const auto c = chair->GetPosition();
			const auto a = a_actor->GetPosition();
			const bool tooFar = (a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y) > 300.0f * 300.0f;
			// 1.05: in the same room he is put beside the chair only while the room loads or where you cannot see it
			if (a_actor->GetParentCell() != chair->GetParentCell() || (tooFar && (!Calm() || JustArrived() || Unseen(a_actor, c))))
				PlaceBeside(a_actor, a_table, chair, 1);
			q->ForceRefIntoAlias(0, a_actor);
			KeepFromBard(a_actor, true);   // plays here: does not go to listen to a bard
			a_actor->EvaluatePackage(true, false);
			return true;
		}

		RE::Actor* WhoActor(int a_table, int a_who) { return a_who == kCroupier ? Form<RE::Actor>(L::kTables[a_table].croupier) : GuestActor(a_who); }
		void Assign(int a_table, int a_seat, int a_who)
		{
			const auto k = std::make_pair(a_table, a_seat);
			g_assigned[k] = a_who;
			g_applied.erase(k);
			g_sitting.erase(k);
			g_nudges.erase(k);
			g_wishedAt[k] = Now();
		}
		// seat everyone wished once their seat quest runs; nudge those who do not sit after a while
		void FreeSeat(int a_table, int a_seat);
		void GiveUpSeats(const std::vector<std::pair<int, int>>& a_list);
		void ApplySeats()
		{
			const double now = Now();
			std::vector<std::pair<int, int>> giveUp;   // 1.05
			for (auto& [k, who] : g_assigned) {
				const auto qid = L::kTables[k.first].seatQuests[k.second];
				auto*      a = WhoActor(k.first, who);
				auto*      chair = Chair(k.first, k.second);
				auto*      q = Form<RE::TESQuest>(qid);
				if (!a || !chair || !q) continue;
				// 1.05 (his test: "when changing room, sometimes NPCs stand on the chair and sit again"): a resident on his OWN
				// chair sits there by his own package - no seat quest, no package re-evaluation (that made him get up and sit
				// again as you came in). He is only helped into the chair when he stands right by it.
				const bool own = Residents() && who >= 0 && ChairOwner(k.first, k.second) == who;
				if (own) {
					if (g_applied.insert(k).second) { g_appliedAt[k] = now; casino::seats::Wake(a); }
					if (SitsOn(a, chair)) {
						if (g_sitting.insert(k).second) logger::info("seats: {} sits at his own chair (table {} chair {})", Name(a), k.first, k.second);
						g_appliedAt[k] = now;
						continue;
					}
					g_sitting.erase(k);
					const int st = SitState(a);
					if (st == static_cast<int>(RE::SIT_SLEEP_STATE::kWantToSit) || st == static_cast<int>(RE::SIT_SLEEP_STATE::kWaitingForSitAnim)) continue;
					if (now - g_appliedAt[k] > 8.0) {
						g_appliedAt[k] = now;
						const auto p = a->GetPosition(), c = chair->GetPosition();
						if (++g_nudges[k] <= 3) logger::info("seats: {} not on his own chair yet (table {} chair {}): {:.0f} away, sit state {}", Name(a), k.first, k.second, std::hypot(p.x - c.x, p.y - c.y), st);
						if (a->Is3DLoaded() && chair->Is3DLoaded() && !a->GetOccupiedFurniture().get() && std::hypot(p.x - c.x, p.y - c.y) < 300.0f)
							chair->ActivateRef(a, 0, nullptr, 1, false);
					}
					continue;
				}
				if (!g_applied.contains(k)) {
					casino::seats::Wake(a);   // 0.1.39: a guest kept out of sight comes back for his seat
					if (!EnsureRunning(qid)) {
						if (now - g_wishedAt[k] > 20.0 && g_nudges[k] == 0) {
							g_nudges[k] = 1;
							logger::warn("seats: {} waits 20 s for seat quest GS_Seat{:06X} (table {} chair {}) to run", Name(a), qid, k.first, k.second);
						}
						continue;
					}
					if (SeatPerson(k.first, k.second, a)) {
						g_applied.insert(k);
						g_appliedAt[k] = now;
						logger::info("seats: {} -> table {} ({}) chair {}", Name(a), k.first, L::kTables[k.first].kind, k.second);
					}
					continue;
				}
				if (!QuestRuns(q)) {   // something stopped it: seat again (EnsureRunning starts it)
					logger::info("seats: seat quest GS_Seat{:06X} stopped under {}: seating again", qid, Name(a));
					g_applied.erase(k);
					g_sitting.erase(k);
					continue;
				}
				if (SitsOn(a, chair)) {
					if (g_sitting.insert(k).second)
						logger::info("seats: {} sits at table {} chair {} ({:.0f} s)", Name(a), k.first, k.second, now - g_wishedAt[k]);
					g_appliedAt[k] = now;
					continue;
				}
				if (g_sitting.erase(k)) {
					auto* held = q->GetAliasedRef(0).get().get();
					logger::info("seats: {} got up at table {} chair {} (sit state {}, alias {})", Name(a), k.first, k.second, SitState(a),
						held == a ? "holds them" : held ? "holds someone else" : "empty");
					g_appliedAt[k] = now;
				}
				// on the way to the chair or sitting down: leave them be; else, after 12 s, into the aliases again
				const int st = SitState(a);
				if (st == static_cast<int>(RE::SIT_SLEEP_STATE::kWantToSit) || st == static_cast<int>(RE::SIT_SLEEP_STATE::kWaitingForSitAnim)) continue;
				if (now - g_appliedAt[k] > (g_nudges[k] == 0 ? 4.0 : 8.0)) {   // 0.1.36: 6 / 12 -> 4 / 8 s
					g_appliedAt[k] = now;
					const int n = ++g_nudges[k];
					if (n <= 3 || n % 10 == 0) {
						const auto p = a->GetPosition(), c = chair->GetPosition();
						logger::info("seats: nudge {} (table {} chair {}): {:.0f} away, sit state {}, try {}", Name(a), k.first, k.second,
							std::hypot(p.x - c.x, p.y - c.y), st, n);
					}
					// 1.05: the calm crowd - after three tries he gives the chair up (no endless popping beside it)
					if (Calm() && who >= 0 && n > int(casino::IniSetting("CalmSeatTries", 3.0f)) && k.first != g_playerTable) { giveUp.push_back(k); continue; }
					// 0.1.36: from the second try on, he is put beside the chair again (the other side each time): a guest who
					// does not move at all is stuck where he stands (a wall, a table leg). 1.05: not where you can see it
					if (n >= 2 && a->Is3DLoaded() && !a->GetOccupiedFurniture().get() && (!Calm() || Unseen(a, chair->GetPosition())))
						PlaceBeside(a, k.first, chair, n % 2 ? 1 : -1);
					q->ForceRefIntoAlias(1, chair);
					q->ForceRefIntoAlias(0, a);
					a->EvaluatePackage(true, false);
					// 0.1.27b (his test: guests stood by their chairs): the guest uses the chair himself, as when you
					// activate one - he sits down from where he stands (close enough: within 300)
					const auto p = a->GetPosition(), c = chair->GetPosition();
					if (a->Is3DLoaded() && chair->Is3DLoaded() && std::hypot(p.x - c.x, p.y - c.y) < 300.0f)
						chair->ActivateRef(a, 0, nullptr, 1, false);
				}
			}
			GiveUpSeats(giveUp);
		}

		void GiveUpSeats(const std::vector<std::pair<int, int>>& a_list)   // 1.05
		{
			for (const auto& k : a_list) {
				auto it = g_assigned.find(k);
				if (it == g_assigned.end()) continue;
				auto* a = GuestActor(it->second);
				const bool hide = a && !Residents() && Unseen(a, a->GetPosition());
				logger::info("seats: {} could not reach his chair (table {} chair {}) - gives it up{}", Name(a), k.first, k.second, hide ? " and is kept out of sight" : "");
				FreeSeat(k.first, k.second);
				if (hide) HideGuest(a);
			}
		}
		void FreeSeat(int a_table, int a_seat)
		{
			const auto key = std::make_pair(a_table, a_seat);
			const auto it = g_assigned.find(key);
			if (it == g_assigned.end()) return;
			const int who = it->second;
			g_assigned.erase(it);
			g_applied.erase(key);
			g_sitting.erase(key);
			g_nudges.erase(key);
			if (Residents() && who >= 0 && ChairOwner(a_table, a_seat) == who) return;   // 1.05: his own chair - he just keeps sitting there
			StopSeatQuest(L::kTables[a_table].seatQuests[a_seat]);
			KeepFromBard(WhoActor(a_table, who), false);   // free again: may listen to a bard
			if (who >= 0)
				if (auto* a = GuestActor(who)) {
					SendHome(a, who);   // 0.1.32: back to his place in the main hall (from another room)
					a->EvaluatePackage(true, false);
				}
		}

		bool GuestBusy(int a_guest)
		{
			for (auto& [k, g] : g_assigned) if (g == a_guest) return true;
			return false;
		}

		bool IsHoldem(const L::Table& t) { return t.kind == "holdem" || t.kind == "holdem_vip"; }
		std::set<int> g_locked;   // 0.1.30f: tables of a running tournament (no churn)

		// 0.1.30: the crowd by the hour (Spec 6.3, his pick 2026-12-05): 08-17 quiet (30%), 17-22 busy (70%), 22-03 full,
		// 03-08 only the VIP's Hold'em table has guests. The share is the chance that each guest a table would get comes.
		float GameHour()
		{
			auto* cal = RE::Calendar::GetSingleton();
			return cal ? cal->GetHour() : 20.0f;
		}
		float CrowdShare(const L::Table& a_t)
		{
			if (casino::IniSetting("CrowdSchedule", 0.0f) < 0.5f) return 1.0f;
			const float h = GameHour();
			if (h >= 8.0f && h < 17.0f) return casino::IniSetting("CrowdQuiet", 0.3f);
			if (h >= 17.0f && h < 22.0f) return casino::IniSetting("CrowdBusy", 0.7f);
			if (h >= 22.0f || h < 3.0f) return 1.0f;
			return a_t.cell == "CasinoVIP" ? 1.0f : 0.0f;   // 03-08: the night
		}
		bool Comes(float a_share) { return a_share >= 1.0f || std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng) < a_share; }
		// a free guest who can pay this table's bet a few times (Hold'em: the buy-in once)
		int PickGuest(int a_bet, bool a_holdem = false, std::uint32_t a_cell = 0)
		{
			std::vector<int> free;
			const int need = a_holdem ? a_bet : a_bet * 3;
			for (int g = 0; g < int(L::kGuests.size()); ++g) {
				// 1.05: only the wanderers of that room (nobody comes from another room, a seated one keeps his chair)
				if (Residents() && (Role(g) != 2 || (a_cell && L::kResidents[g].cellId != a_cell))) continue;
				if (!GuestBusy(g) && !g_reserved.contains(g) && g_purse[g] >= need && GuestActor(g)) free.push_back(g);
			}
			return free.empty() ? -1 : free[RandInt(0, int(free.size()) - 1)];
		}

		// player chairs of a table that are free (no guest, not the dealer chair, not yours)
		std::vector<int> FreeChairs(int a_table)
		{
			const auto&      t = L::kTables[a_table];
			std::vector<int> out;
			for (int s = 0; s < t.seatCount; ++s) {
				if (g_assigned.contains({ a_table, s }) || (a_table == g_playerTable && s == g_playerSeat)) continue;
				if (Residents())   // 1.05: his own chair - he sits there (his package) unless he plays somewhere else now
					if (const int o = ChairOwner(a_table, s); o >= 0 && !GuestBusy(o) && GuestActor(o) && !GuestActor(o)->IsDead()) continue;
				out.push_back(s);
			}
			return out;
		}

		bool HasPeople(int a_table)
		{
			for (auto& [k, g] : g_assigned) if (k.first == a_table) return true;
			return false;
		}

		void FillTable(int a_table)
		{
			const auto& t = L::kTables[a_table];
			if (Residents()) {   // 1.05: the table's own people (a broke one sits there too, but does not play)
				const int need = IsHoldem(t) ? t.bet : t.bet * 3;
				for (int s = 0; s < t.seatCount; ++s) {
					const int o = ChairOwner(a_table, s);
					if (o < 0 || g_assigned.contains({ a_table, s }) || GuestBusy(o) || g_reserved.contains(o) || g_purse[o] < need || !GuestActor(o)) continue;
					Assign(a_table, s, o);
				}
				return;
			}
			// guests: 0, 1 or 2 (Hold'em: 1 to 3); always one chair left for you. (The croupier stands: 0.1.18.)
			const int roll = RandInt(0, 99);
			int       want = IsHoldem(t) ? RandInt(1, 3) : roll < 25 ? 0 : roll < 65 ? 1 : 2;
			// 0.1.30e: the contest tables (their guests are the contest's rivals) and the bars (guests having a drink)
			if (t.kind == "drinking" || t.kind == "sweetroll") want = RandInt(int(casino::IniSetting("ContestGuestsMin", 2.0f)), int(casino::IniSetting("ContestGuestsMax", 4.0f)));
			else if (t.kind == "bar") want = RandInt(int(casino::IniSetting("BarGuestsMin", 1.0f)), int(casino::IniSetting("BarGuestsMax", 2.0f)));
			want = (std::min)(want, t.seatCount - 1);
			// 0.1.30: fewer by day, none at night (a Hold'em table keeps one guest whenever it is open, so you have someone to play)
			const float share = CrowdShare(t);
			int         come = 0;
			for (int n = 0; n < want; ++n) come += Comes(share) ? 1 : 0;
			if (IsHoldem(t) && share > 0.0f) come = (std::max)(come, 1);
			want = come;
			for (int n = 0; n < want; ++n) {
				auto chairs = FreeChairs(a_table);
				if (chairs.size() <= 1) break;
				const int g = PickGuest(t.bet, IsHoldem(t));
				if (g < 0) break;
				const int s = chairs[RandInt(0, int(chairs.size()) - 1)];
				Assign(a_table, s, g);
			}
		}

		int TableOfChair(RE::TESObjectREFR* a_chair, int& a_seat)
		{
			if (!a_chair) return -1;
			for (int i = 0; i < int(L::kTables.size()); ++i) {
				const auto& t = L::kTables[i];
				if (!IsGameTable(t)) continue;
				for (int s = 0; s < t.seatCount; ++s)
					if (Full(t.seats[s].chair) == a_chair->GetFormID()) { a_seat = s; return i; }
			}
			return -1;
		}

		RE::FormID g_prepFrom = 0;   // 0.1.27b: PrepareFor: the cell you were in, and when
		double     g_prepAt = 0;
		// 0.1.27b (his test: croupiers stood far from their tables): every 8 s, a croupier of this cell more than 200 from
		// his spot (his linked EmptyIdleMarker) is sent back - walking (package) first, MoveTo if he is still away 16 s later
		// 1.05 (his test and a player's: "the croupiers stand in the wrong places, NPCs run around"): a croupier's spot (and a
		// bartender's) is off the navmesh, right at the table / behind the counter. Their hold package walked them to the
		// nearest navmesh (100 .. 270 away, every time you came in), the DLL put them back, the package walked them off
		// again. Now, once one is on his spot, Actor.SetDontMove(true) (the script call) keeps him there; he can still turn,
		// talk and lean. StaffDontMove=0 in the ini: the old way.
		std::set<RE::FormID> g_pinned;
		void DontMove(RE::Actor* a_who, bool a_on, bool a_force = false)   // 1.07b: a_force - the bartenders (BarkeepDontMove)
		{
			if (!a_who || (!a_force && casino::IniSetting("StaffDontMove", 0.0f) < 0.5f)) return;
			if (a_on && g_pinned.contains(a_who->GetFormID())) return;   // (off: always sent - the flag is kept in the save)
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm) return;
			RE::BSScript::Variable self;
			RE::BSScript::PackValue(std::addressof(self), a_who);
			auto obj = self.GetObject();
			if (!obj) return;
			auto* args = RE::MakeFunctionArguments(std::move(a_on));
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
			if (!vm->DispatchMethodCall1(obj, "SetDontMove", args, result)) return;
			if (a_on) g_pinned.insert(a_who->GetFormID());
			else g_pinned.erase(a_who->GetFormID());
		}
		std::map<RE::FormID, double> g_croupAway;
		std::map<RE::FormID, int>    g_croupTries;   // 1.05: put on her lean marker this often since you came in
		// 1.07b (his test: "dealers are still locked in the lean on the table, all the same pose; one gets up for 0.5 s
		// and leans again - they should have 2-3 stances and change them at random"): each croupier has a stance - leaning
		// on the table, standing with her hands behind her back, or standing with her arms crossed - and changes it after
		// CroupierLeanMin..Max (20..60) s of leaning / CroupierStandMin..Max (15..45) s of standing. Not at the table you
		// play at. While she leans she points at the table now and then. CroupierStances=0: the 1.05 lean only.
		// (His second test: "they try to stand but go back after 1 s" - getting her up by hand lost against her sit package.
		// Now the plugin gives the croupiers a stand package ABOVE the lean, for members of GS_CroupierStand: she stands
		// = she joins the faction, she leans = she leaves it; the game's own AI does the rest.)
		struct Stance
		{
			int    kind = 0;           // 0 lean, 1 hands behind her back, 2 arms crossed
			double next = 0;           // when she changes
			double idleAt = 0;         // (standing: her stance's idle then)
			double nudgeAt = 0;        // (standing: still on the marker then - up once by hand)
			double pointAt = 0;        // (leaning: a gesture then)
		};
		std::map<RE::FormID, Stance> g_stance;
		constexpr RE::FormID kIdleHandsBehindBack = 0x0B240A, kIdleArmsCrossed = 0x0FF7F4, kIdleTableLeanPoint = 0x105298;   // Skyrim.esm
		RE::TESFaction* StandFaction() { return Form<RE::TESFaction>(L::kBase_FACT_CROUP_STAND); }
		bool StancesOn() { return casino::IniSetting("CroupierStances", 1.0f) >= 0.5f && casino::IniSetting("CroupierLean", 1.0f) > 0.5f && StandFaction(); }
		double Rnd(const char* a_lo, float a_dlo, const char* a_hi, float a_dhi)
		{
			const float lo = (std::max)(1.0f, casino::IniSetting(a_lo, a_dlo)), hi = (std::max)(lo, casino::IniSetting(a_hi, a_dhi));
			return std::uniform_real_distribution<double>(lo, hi)(g_rng);
		}
		bool PlayIdleOn(RE::Actor* a_actor, RE::FormID a_idle)
		{
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(a_idle);
			auto* proc = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
			return idle && proc && a_actor->Is3DLoaded() && proc->PlayIdle(a_actor, idle, nullptr);
		}
		void LeanOn(RE::TESObjectREFR* a_lean)   // (a save of the first 1.07b test build may have her marker switched off)
		{
			if (a_lean && a_lean->IsDisabled()) a_lean->Enable(false);
		}
		void StandUp(RE::Actor* a_a, Stance& a_st, double a_now)
		{
			auto* f = StandFaction();
			if (!f) return;
			a_st.kind = std::uniform_int_distribution<int>(1, 2)(g_rng);
			a_st.next = a_now + Rnd("CroupierStandMin", 15.0f, "CroupierStandMax", 45.0f);
			a_st.idleAt = a_now + 2.5;
			a_st.nudgeAt = a_now + 3.0;
			a_a->AddToFaction(f, 0);
			a_a->EvaluatePackage(true, false);
			logger::info("seats: croupier {} stands ({})", a_a->GetDisplayFullName(), a_st.kind == 1 ? "hands behind her back" : "arms crossed");
		}
		void LeanAgain(RE::Actor* a_a, Stance& a_st, double a_now)
		{
			if (a_st.kind != 0 && a_a->Is3DLoaded()) a_a->NotifyAnimationGraph("IdleForceDefaultState");   // (her hands down)
			a_st.kind = 0;
			a_st.next = a_now + Rnd("CroupierLeanMin", 20.0f, "CroupierLeanMax", 60.0f);
			a_st.idleAt = a_st.nudgeAt = 0;
			a_st.pointAt = a_now + Rnd("CroupierPointMin", 12.0f, "CroupierPointMax", 30.0f);
			if (auto* f = StandFaction(); f && a_a->IsInFaction(f)) { a_a->RemoveFromFaction(f); a_a->EvaluatePackage(true, false); }
		}
		// every call (not only every 3 s): her stance's idle once she is up; still on the marker: up once by hand
		void StanceTimers(double a_now)
		{
			for (auto& [id, st] : g_stance) {
				if (st.kind == 0) continue;
				auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
				if (!a || !a->Is3DLoaded()) continue;
				const bool seated = a->GetOccupiedFurniture().get().get() != nullptr;
				if (st.nudgeAt > 0 && a_now >= st.nudgeAt) {
					st.nudgeAt = 0;
					if (seated) { a->NotifyAnimationGraph("IdleFurnitureExit"); st.idleAt = a_now + 2.5; }
				}
				if (st.idleAt > 0 && a_now >= st.idleAt && !seated) {
					st.idleAt = 0;
					const RE::FormID idle = st.kind == 1 ? kIdleHandsBehindBack : kIdleArmsCrossed;
					if (!PlayIdleOn(a, idle)) a->NotifyAnimationGraph(st.kind == 1 ? "IdleHandsBehindBack" : "OffsetArmsCrossedStart");
				}
			}
		}
		void AllLean()   // a new room: whoever stood in the room you left leans again (out of the faction)
		{
			const double now = Now();
			for (auto& [id, st] : g_stance)
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && st.kind != 0) LeanAgain(a, st, now);
			g_stance.clear();
		}
		void CroupiersHome(RE::TESObjectCELL* a_cell)
		{
			static double     next = 0, enteredAt = 0;
			static RE::FormID lastCell = 0;
			const double      now = Now();
			// 0.1.43 (his question: "can we do anything about the croupiers?"): as you come into a room, a croupier who
			// stands off his spot is put back at once (behind the door, before you see him), not 6 s later in front of you
			if (a_cell->GetFormID() != lastCell) {
				lastCell = a_cell->GetFormID(); enteredAt = now; next = 0; g_croupTries.clear();
				// 1.06 (his test of 1.05: "when you enter, all are leaned - the switches come only after some time"): each
				// croupier of this room gets her own first stretch, CroupierFirstStretchMin .. Max (3 .. 40) s after you come
				// in, and CroupierStandOnEntry (2) of them, picked at random, straighten up almost at once (1.5 .. 4 s) - the
				// room looks alive from the first moment. Later stretches: CroupierStretchMin .. Max as before.
				AllLean();   // 1.07b
				std::vector<RE::FormID> here;
				for (const auto& t : L::kTables)
					if (IsGameTable(t) && Full(t.cellId) == a_cell->GetFormID())
						if (auto* c = Form<RE::Actor>(t.croupier); c && std::find(here.begin(), here.end(), c->GetFormID()) == here.end()) here.push_back(c->GetFormID());
				std::shuffle(here.begin(), here.end(), g_rng);
				const int   early = (std::max)(0, int(casino::IniSetting("CroupierStandOnEntry", 2.0f)));
				const float lo = (std::max)(0.5f, casino::IniSetting("CroupierFirstStretchMin", 3.0f)), hi = (std::max)(lo, casino::IniSetting("CroupierFirstStretchMax", 40.0f));
				std::uniform_real_distribution<double> u(0.0, 1.0);
				// 1.07b: CroupierStandShare (0.4) of them stand up almost at once (1.5 .. 4 s), each in her own stance
				const int share = int(std::lround(double(here.size()) * std::clamp(casino::IniSetting("CroupierStandShare", 0.4f), 0.0f, 1.0f)));
				for (std::size_t i = 0; i < here.size(); ++i) {
					auto& st = g_stance[here[i]];
					st.next = int(i) < (std::max)(early, share) ? now + 1.5 + 2.5 * u(g_rng) : now + lo + (hi - lo) * u(g_rng);
					st.pointAt = now + 8.0 + 20.0 * u(g_rng);
				}
			}
			StanceTimers(now);   // 1.07b
			const bool justIn = now - enteredAt < 2.5;
			if (now < next) return;
			next = now + (justIn ? 0.5 : 3.0);   // 0.1.32: checked more often (was 8 s)
			auto* pc = RE::PlayerCharacter::GetSingleton();
			static auto* leanKw = RE::TESForm::LookupByID<RE::BGSKeyword>(0x0005D5E6);   // LinkCustom01: the lean marker
			for (const auto& t : L::kTables) {
				if (!IsGameTable(t) || Full(t.cellId) != a_cell->GetFormID()) continue;
				auto* a = Form<RE::Actor>(t.croupier);
				if (!a || a->IsDead() || a->IsInCombat()) continue;
				auto* spot = a->GetLinkedRef(nullptr);
				if (!spot) continue;
				// 1.05 (a player's report: the croupiers in the wrong places): one who walked off into another room was never
				// looked at again (only the ones in this room were) - now he is put back at his table
				if (a->GetParentCell() != a_cell) {
					if (spot->GetParentCell() != a_cell) continue;
					logger::info("seats: croupier at table ({:.0f}, {:.0f}) was in another room - back to her spot", t.x, t.y);
					DontMove(a, false);
					a->MoveTo(spot);
					continue;
				}
				if (!a->Is3DLoaded()) continue;
				const auto p = a->GetPosition(), m = spot->GetPosition();
				// 1.05 (his test: "now they are locked like statues"): now and then (CroupierStretchMin .. Max seconds, 0 = never)
				// a croupier straightens up from the table for a few seconds - she stands, looks about - and leans again (her
				// package takes her back). Not at the table you play at. While she stands she is left alone.
				const int  ti = int(&t - &L::kTables[0]);
				// (review: one croupier can serve two tables - "your table" is hers if she is the croupier of the one you sit at)
				const bool mine = ti == g_playerTable || (g_playerTable >= 0 && g_playerTable < int(L::kTables.size()) &&
				                                          Form<RE::Actor>(L::kTables[g_playerTable].croupier) == a);
				auto*      leanRef = leanKw ? a->GetLinkedRef(leanKw) : nullptr;
				auto&      st = g_stance[a->GetFormID()];
				if (st.kind != 0) {   // 1.07b: standing - left alone until her time is up (or you sit at her table)
					if (now >= st.next || mine || !StancesOn()) { LeanAgain(a, st, now); g_croupTries[a->GetFormID()] = 0; }
					continue;
				}
				LeanOn(leanRef);   // (a marker left off by the first 1.07b test build)
				if (auto* f = StandFaction(); f && a->IsInFaction(f)) { a->RemoveFromFaction(f); a->EvaluatePackage(true, false); }   // (a save made while she stood)
				if (auto* on = a->GetOccupiedFurniture().get().get(); on && leanRef && on == leanRef) {
					if (st.next == 0.0) { st.next = now + Rnd("CroupierLeanMin", 20.0f, "CroupierLeanMax", 60.0f); continue; }
					if (mine || !StancesOn()) continue;
					if (now >= st.next) { StandUp(a, st, now); continue; }
					if (st.pointAt > 0 && now >= st.pointAt) {   // a gesture at the table now and then
						st.pointAt = now + Rnd("CroupierPointMin", 12.0f, "CroupierPointMax", 30.0f);
						PlayIdleOn(a, kIdleTableLeanPoint);
					}
					continue;
				}
				// 0.1.32 (his test: "croupiers are too far away"): they keep within 40 of their spot (was 200), and lean on
				// the table there (the LeanTableMarker linked with LinkCustom01; CroupierLean=0 in the ini: they just stand)
				if (std::hypot(p.x - m.x, p.y - m.y) < 40.0f) {
					g_croupAway.erase(a->GetFormID());
					DontMove(a, true);   // 1.05: he stays on his spot now
					if (leanKw && casino::IniSetting("CroupierLean", 1.0f) > 0.5f && !a->IsInCombat())
						if (auto* lean = a->GetLinkedRef(leanKw); lean && a->GetOccupiedFurniture().get().get() != lean)
							lean->ActivateRef(a, 0, nullptr, 1, false);
					continue;
				}
				if (a->GetOccupiedFurniture().get().get()) continue;   // (leaning / sitting: not away)
				KeepFromBard(a, true);
				// 1.05 (his log: the same 97 .. 156 every time, even right after she was put back): her spot is off the
				// navmesh, so the game itself puts her on the nearest navmesh beside it - pulling her back only made her
				// flicker. The calm crowd leaves her there unless she is really away (StaffFixDistance, 400).
				// 1.05 (his test: "croupiers and dealers stand a few meters from the table - lock them leaning on it"): her
				// linked ref is the lean marker now and her package sits her in it. Put on it (as the room loads, or when you
				// are not looking), she leans there (the branch above), and in furniture the game no longer moves her off.
				// At most 3 times per visit, so she never flickers.
				if (Calm()) {
					auto& tries = g_croupTries[a->GetFormID()];
					if (tries < int(casino::IniSetting("CroupierLeanTries", 3.0f)) && (justIn || Unseen(a, m))) {
						++tries;
						logger::info("seats: croupier at table ({:.0f}, {:.0f}) was {:.0f} from her place - put there to lean on the table", t.x, t.y, std::hypot(p.x - m.x, p.y - m.y));
						a->MoveTo(spot);
						next = now + 0.4;   // (the lean right after the move)
					}
					continue;
				}
				auto& since = g_croupAway[a->GetFormID()];
				// 0.1.43: while you play he is put back only when you are not looking his way (or after 20 s anyway)
				bool seen = false;
				if (pc) {
					const auto  pp = pc->GetPosition();
					const float h = pc->GetAngleZ(), dx = p.x - pp.x, dy = p.y - pp.y, len = std::hypot(dx, dy);
					seen = len > 1.0f && (std::sin(h) * dx + std::cos(h) * dy) / len > 0.34f;   // within about 70 degrees ahead
				}
				if (justIn) {
					logger::info("seats: croupier at table ({:.0f}, {:.0f}) was {:.0f} from her spot as you came in - back to it", t.x, t.y, std::hypot(p.x - m.x, p.y - m.y));
					DontMove(a, false);
					a->MoveTo(spot);
					since = 0;
					continue;
				}
				if (since == 0) { since = now; a->EvaluatePackage(true, false); continue; }
				if ((now - since > 6.0 && !seen) || now - since > 20.0) {   // 0.1.32: back sooner (was 16 s)
					logger::info("seats: croupier at table ({:.0f}, {:.0f}) was {:.0f} from her spot - back to it", t.x, t.y, std::hypot(p.x - m.x, p.y - m.y));
					DontMove(a, false);
					a->MoveTo(spot);
					since = 0;
				}
			}
		}
		// 0.1.33 (his test: bartenders outside their bars, the clerk behind the guard, the bookies lost in the crowd): the
		// staff who keep to one place. Their spots are off the navmesh (behind a counter), so their AI walked them to the
		// nearest navmesh outside; the plugin gives them a hold-position package now, and every 4 s one who is away from
		// his linked spot (more than 60) is put back on it. The clerk and the two ring bookies sit on their linked chair.
		// Not while you talk to someone (the dialogue menu) and never in combat.
		void StaffHome(RE::TESObjectCELL* a_cell)
		{
			static double next = 0;
			const double  now = Now();
			if (now < next) return;
			next = now + 4.0;
			if (casino::IniSetting("StaffKeepPlace", 1.0f) < 0.5f) return;
			if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) return;
			static constexpr std::uint32_t kStaff[] = { L::kBase_REF_BARKEEP, L::kBase_REF_BARKEEP_POKER, L::kBase_REF_BARKEEP_LOUNGE,
				L::kBase_REF_BARKEEP_VIP, L::kBase_REF_LENDER, L::kBase_REF_CLERK, L::kBase_REF_BOOKIE_FIST, L::kBase_REF_BOOKIE_SWORD,
				L::kBase_REF_BOOKIE_ARENA, L::kBase_REF_BARKEEP_PIT, L::kBase_REF_TRADER_PIT, L::kBase_REF_PITMASTER, L::kBase_REF_CRABKEEPER, L::kBase_REF_GAUNTLETMASTER, L::kBase_ENT_DANCE_HOST, L::kBase_REF_BARMAID };   // 1.06: + the Bloodmoon Pit's   // 1.07: + the Dance Master (moved to the entrance: old saves walk her there)   // 1.07b: + the Pleasure Floor's bartender
			// 1.07b (his test: "some bartenders stand outside the bar"): a bartender's place is behind the counter, off the
			// navmesh; his hold package walked him to the nearest navmesh - outside the bar - and he was let stay there (up
			// to StaffFixDistance, 400). A bartender more than BarkeepFixDistance (90) away is put back (when you do not
			// see it, or after 15 s anyway) and kept there (BarkeepDontMove 1: Actor.SetDontMove, he still turns and serves).
			static constexpr std::uint32_t kBars[] = { L::kBase_REF_BARKEEP, L::kBase_REF_BARKEEP_POKER, L::kBase_REF_BARKEEP_LOUNGE,
				L::kBase_REF_BARKEEP_VIP, L::kBase_REF_BARKEEP_PIT, L::kBase_REF_BARMAID };
			static std::map<RE::FormID, double> barAway;
			for (const auto id : kStaff) {
				auto* a = Form<RE::Actor>(id);
				if (!a) continue;
				auto* spot = a->GetLinkedRef(nullptr);
				// 1.06 (his test: "2nd dremora for beast not there"): the staff never stay dead - one found dead in the room
				// you come into gets up again on his place
				auto* ui = RE::UI::GetSingleton();   // (not const: IsMenuOpen is not a const function)
				if (a->IsDead() && spot && spot->GetParentCell() == a_cell && a->Is3DLoaded() && ui && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {   // (never while rooms change)
					logger::info("seats: {} was dead - up again on his place", a->GetDisplayFullName());
					if (a->IsDisabled()) a->Enable(false);
					a->Resurrect(false, true);
					a->MoveTo(spot);
					continue;
				}
				if (a->IsDead() || a->IsInCombat()) continue;
				if (!spot) continue;
				// 1.05 (a player's report: "the Casino Clerk is missing"): staff who had walked off into another room were
				// never brought back (only the ones in the room you are in were looked at). Now, as you come into his room,
				// one who is not in it is put back on his place (a disabled one is switched on again).
				if (a->GetParentCell() != a_cell || a->IsDisabled()) {
					if (spot->GetParentCell() != a_cell) continue;
					logger::info("seats: {} was {} - back to his place", a->GetDisplayFullName(), a->IsDisabled() ? "switched off" : "in another room");
					if (a->IsDisabled()) a->Enable(false);
					DontMove(a, false);
					a->MoveTo(spot);
					continue;
				}
				if (!a->Is3DLoaded()) continue;
				auto*      base = spot->GetBaseObject();
				const bool chair = base && base->GetFormType() == RE::FormType::Furniture;
				auto*      on = a->GetOccupiedFurniture().get().get();
				if (chair && on == spot) continue;
				if (on) continue;   // (leaning or sitting elsewhere for a moment: leave him)
				const auto  p = a->GetPosition(), m = spot->GetPosition();
				const float d = std::hypot(p.x - m.x, p.y - m.y);
				// 1.07 (the clerk missing in a new game): the distance was only along the floor - one who had dropped
				// under the floor right below her chair counted as "on her place" and was never put back. Up or down by
				// more than StaffFixHeight (150) is away too.
				const float dz = std::abs(p.z - m.z);
				const bool bar = std::find(std::begin(kBars), std::end(kBars), id) != std::end(kBars);
				const bool pinBar = bar && casino::IniSetting("BarkeepDontMove", 1.0f) >= 0.5f;
				const float limit = bar ? casino::IniSetting("BarkeepFixDistance", 90.0f) : Calm() && !chair ? casino::IniSetting("StaffFixDistance", 400.0f) : 60.0f;
				if (d > limit || dz > casino::IniSetting("StaffFixHeight", 150.0f)) {   // 1.05: see the croupiers
					if (bar) {   // (not in front of you: when you look away, or after 15 s)
						auto& since = barAway[a->GetFormID()];
						if (since == 0) since = now;
						if (!Unseen(a, m) && now - since < 15.0) continue;
						since = 0;
					}
					logger::info("seats: {} was {:.0f} from his place ({:.0f} up or down) - back to it", a->GetDisplayFullName(), d, dz);
					DontMove(a, false, pinBar);
					a->MoveTo(spot);
				} else if (!chair) { barAway.erase(a->GetFormID()); DontMove(a, true, pinBar); }   // 1.05: a bartender on his place stays there
				if (chair) spot->ActivateRef(a, 0, nullptr, 1, false);   // sit down
			}
		}
		// 0.1.39 (his test: "most NPCs still standing when you come in", "running or standing when doing nothing"): there are
		// more guests than chairs and spots; the ones with nothing to do (no seat, no spot, standing about) are kept out of
		// sight - all but IdleGuestsKeep of them (the ones nearest to you stay). As you come into a room it happens at once;
		// later only to those far from you (IdleGuestsHideFrom). A guest picked for a seat or a spot is back at once (Wake).
		void HideIdle(RE::TESObjectCELL* a_cell, bool a_arrival)
		{
			if (casino::IniSetting("IdleGuestsHide", 1.0f) < 0.5f || Residents()) return;   // 1.05: the wanderers are meant to be seen
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return;
			std::vector<std::pair<float, RE::Actor*>> idle;
			for (int g = 0; g < int(L::kGuests.size()); ++g) {
				auto* a = GuestActor(g);
				if (!a || a->IsDisabled() || a->IsDead() || a->GetParentCell() != a_cell || !a->Is3DLoaded()) continue;
				if (GuestBusy(g) || g_reserved.contains(g) || a->IsInCombat() || a->GetOccupiedFurniture().get().get()) continue;
				if (auto* st = a->AsActorState(); st && st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) continue;
				idle.push_back({ a->GetPosition().GetDistance(player->GetPosition()), a });
			}
			const int keep = (std::max)(0, int(casino::IniSetting("IdleGuestsKeep", Calm() ? 0.0f : 4.0f)));   // 1.05: the calm crowd keeps none standing about
			if (int(idle.size()) <= keep) return;
			std::sort(idle.begin(), idle.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
			const float hideFrom = casino::IniSetting("IdleGuestsHideFrom", 1400.0f);
			int n = 0;
			for (std::size_t i = std::size_t(keep); i < idle.size(); ++i) {
				if (!a_arrival && idle[i].first < hideFrom) continue;   // (not in front of you)
				if (!a_arrival && Calm() && !Unseen(idle[i].second, idle[i].second->GetPosition())) continue;   // 1.05
				idle[i].second->Disable();
				g_hidden.insert(idle[i].second->GetFormID());
				++n;
			}
			if (n) logger::info("seats: {} guests with nothing to do kept out of sight ({} stay)", n, int(idle.size()) - n);
		}
		// 0.1.36b (his wish: "guests already on their seats when you come in"): in the first seconds after you arrive, a
		// guest of this cell who is in his seat quest but not on his chair is reloaded once (Disable + Enable). A fresh 3D
		// with his sit package puts him straight into the chair, as when a cell loads - no walking over, no standing.
		// ini SeatSnapOnArrival (1 = on), SeatSnapSeconds (how long after you arrive).
		RE::FormID                    g_arrivedCell = 0;
		double                        g_arrivedAt = 0;
		std::set<std::pair<int, int>> g_snapped;
		void SnapSeats(RE::TESObjectCELL* a_cell)
		{
			if (Residents()) return;   // 1.05: they sit by their own package as the room loads - no reloading (it looked like a respawn)
			for (auto& [k, who] : g_assigned) {
				if (who < 0 || !InCell(k.first, a_cell) || g_snapped.contains(k) || !g_applied.contains(k)) continue;
				auto* a = GuestActor(who);
				auto* chair = Chair(k.first, k.second);
				if (!a || !chair || a->IsDead()) continue;
				g_snapped.insert(k);
				if (SitsOn(a, chair)) continue;   // sits already
				if (a->GetParentCell() != chair->GetParentCell()) PlaceBeside(a, k.first, chair, 1);
				a->Disable();
				a->Enable(false);
				g_appliedAt[k] = Now();
				logger::info("seats: {} not on his chair as you came in (table {} chair {}, sit state {}) - reloaded into it", Name(a),
					k.first, k.second, SitState(a));
			}
		}
		void EnterCell(RE::TESObjectCELL* a_cell, bool a_beforeLoad)
		{
			g_lastCell = a_cell->GetFormID();
			g_calmArrived = Now();   // 1.05: behind the door / while the room loads - placing people is not seen
			std::vector<std::pair<int, int>> away;
			for (auto& [k, g] : g_assigned) if (!InCell(k.first, a_cell)) away.push_back(k);
			for (auto& k : away) FreeSeat(k.first, k.second);
			int tables = 0;
			for (int i = 0; i < int(L::kTables.size()); ++i)
				if (IsGameTable(L::kTables[i]) && InCell(i, a_cell) && (Residents() || !HasPeople(i))) { FillTable(i); ++tables; }
			if (tables) logger::info("seats: {} game tables {}, {} people to seat", tables, a_beforeLoad ? "behind the door you opened" : "here", g_assigned.size());
			g_nextChurn = Now() + RandInt(60, 120);
		}

		void Work()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell) return;
			SetPurses();
			if (g_clean) { g_clean = false; CleanAll(); g_nextWork = Now() + 1.0; return; }
			// a new cell: guests leave the tables of other cells, the tables here fill up (0.1.27: usually done already
			// when you used the door - PrepareFor)
			// 0.1.27b (his test: guests stood again): after PrepareFor, the loading screen comes a moment later - while
			// you are still in the old cell, do not seat its tables again (that undid the seats behind the door)
			if (cell->GetFormID() != g_lastCell && !(cell->GetFormID() == g_prepFrom && Now() - g_prepAt < 15.0)) EnterCell(cell, false);
			if (cell->GetFormID() != g_arrivedCell) { g_arrivedCell = cell->GetFormID(); g_arrivedAt = Now(); g_calmArrived = Now(); g_snapped.clear(); }   // 0.1.36b
			if (casino::IniSetting("SeatSnapOnArrival", 1.0f) > 0.5f && Now() - g_arrivedAt < casino::IniSetting("SeatSnapSeconds", 3.0f))
				SnapSeats(cell);
			{   // 0.1.39: the guests with nothing to do - at once as you arrive (1.5 s: the seats have been handed out), then every 30 s
				static RE::FormID hidCell = 0;
				static double     nextHide = 0;
				if (cell->GetFormID() != hidCell && Now() - g_arrivedAt > 1.5) { hidCell = cell->GetFormID(); HideIdle(cell, true); nextHide = Now() + 30.0; }
				else if (Now() >= nextHide) { nextHide = Now() + 30.0; HideIdle(cell, false); }
			}
			{   // 1.05 (his test: "the musicians stop - the music plays but they do not move"): 2.5 s after you come in, each
				// player of an instrument (and the dancers) in this room starts his package again, so his marker's animation runs
				static RE::FormID kicked = 0;
				if (cell->GetFormID() != kicked && Now() - g_arrivedAt > 2.5 && casino::IniSetting("MusiciansRestart", 1.0f) > 0.5f) {
					kicked = cell->GetFormID();
					static constexpr std::uint32_t kPlayers[] = { L::kBase_ENT_BARD_LOUNGE, L::kBase_ENT_BARD_VIP, L::kBase_ENT_BARD_HALL,
						L::kBase_ENT_LUTIST, L::kBase_ENT_FLUTIST, L::kBase_ENT_DRUMMER, L::kBase_ENT_SPRING_LUTIST, L::kBase_ENT_DANCER1,
						L::kBase_ENT_DANCER2, L::kBase_ENT_DANCER3, L::kBase_ENT_DANCER4, L::kBase_ENT_DANCER5, L::kBase_ENT_DANCER6,
						L::kBase_ENT_DANCER7, L::kBase_ENT_DANCER8, L::kBase_ENT_DANCER9, L::kBase_ENT_DANCER10 };
					int n = 0;
					for (const auto id : kPlayers)
						if (auto* a = Form<RE::Actor>(id); a && !a->IsDead() && a->GetParentCell() == cell && a->Is3DLoaded()) {
							a->EvaluatePackage(true, true);
							++n;
						}
					if (n) logger::info("seats: {} musicians and dancers here start playing again", n);
				}
			}
			CroupiersHome(cell);   // 0.1.27b
			StaffHome(cell);       // 0.1.33
			// you on a chair? (a guest's chair while the guest is not on it: yours, the guest goes)
			// 1.07 (a VR log: "you sit" and 0.5 s later "you stood up", then "you sit" again - the game was lost): in VR you
			// stand up for us only after VRStandGrace (1.5) seconds off the chair. Flat: at once, as before.
			static double offSince = 0;
			auto VrStillSeated = [&]() {
				if (!REL::Module::IsVR()) return false;
				if (offSince <= 0) offSince = Now();
				if (Now() - offSince < casino::IniSetting("VRStandGrace", 1.5f)) return true;
				return false;
			};
			int   seat = -1;
			auto* on = player->GetOccupiedFurniture().get().get();
			const int table = TableOfChair(on, seat);
			const bool sitting = table >= 0;
			if (sitting) offSince = 0;   // 1.07
			if (sitting)
				if (auto it = g_assigned.find({ table, seat }); it != g_assigned.end()) {
					logger::info("seats: you took the chair of {} (table {} chair {})", Name(WhoActor(table, it->second)), table, seat);
					FreeSeat(table, seat);
				}
			// 0.1.25: sat down without the guard (no input hook, a gamepad, ...) at a table you may not play: up again
			static RE::FormID refusedChair = 0;
			if (!sitting) refusedChair = 0;
			if (sitting && on && on->GetFormID() == refusedChair) return;
			const bool tourney = sitting && casino::poker::GrandTourneyAt(table);   // 0.1.31: the Grand Tournament's own rule (holdem.cpp checks it)
			if (sitting && !tourney && table != g_playerTable && L::kTables[table].bet > 0 && !casino::members::CanPlayTable(L::kTables[table].kind, L::kTables[table].bet, true)) {   // 0.1.30e: a bar stool needs no membership
				refusedChair = on->GetFormID();
				player->NotifyAnimationGraph("IdleFurnitureExit");
				logger::info("seats: table {} is over your membership's limit - you stand up", table);
				return;
			}
			if (sitting && (table != g_playerTable || seat != g_playerSeat)) {
				if (g_playerTable >= 0) TableStood(g_playerTable);
				g_playerTable = table;
				g_playerSeat = seat;
				logger::info("seats: you sit at table {} ({}) chair {}", table, L::kTables[table].kind, seat);
				g_keysOn = TableSat(table, seat);
			} else if (!sitting && g_playerTable >= 0 && VrStillSeated()) {
				// 1.07 (VR): not on the chair for a moment - you count as seated until VRStandGrace seconds have passed
			} else if (!sitting && g_playerTable >= 0) {
				const int was = g_playerTable;
				g_playerTable = g_playerSeat = -1;
				g_keysOn = false;
				logger::info("seats: you stood up");
				TableStood(was);
			}
			ApplySeats();
			// now and then a guest leaves or comes (not at the table you play at). 1.05: not in the calm crowd (GuestChurn=1: on)
			if (Now() >= g_nextChurn && (!Calm() || casino::IniSetting("GuestChurn", 0.0f) > 0.5f)) {
				g_nextChurn = Now() + RandInt(60, 150);
				std::vector<int> here;
				for (int i = 0; i < int(L::kTables.size()); ++i)
					if (i != g_playerTable && !g_locked.contains(i) && IsGameTable(L::kTables[i]) && InCell(i, cell)) here.push_back(i);
				if (!here.empty()) {
					const int   ti = here[RandInt(0, int(here.size()) - 1)];
					const auto& t = L::kTables[ti];
					std::vector<int> guests;
					for (int s = 0; s < t.seatCount; ++s)
						if (auto it = g_assigned.find({ ti, s }); it != g_assigned.end() && it->second >= 0) guests.push_back(s);
					const float share = CrowdShare(t);   // 0.1.30: quiet hours: more leave, fewer come
					if (!guests.empty() && (RandInt(0, 1) || !Comes(share))) {
						const int s = guests[RandInt(0, int(guests.size()) - 1)];
						logger::info("seats: {} leaves table {}", Name(GuestActor(g_assigned[{ ti, s }])), ti);
						FreeSeat(ti, s);
					} else if (guests.size() < 2 && Comes(share)) {
						auto chairs = FreeChairs(ti);
						const int g = PickGuest(t.bet, IsHoldem(t), t.cellId);
						if (chairs.size() > 1 && g >= 0) {
							const int s = chairs[RandInt(0, int(chairs.size()) - 1)];
							logger::info("seats: {} comes to table {} chair {}", Name(GuestActor(g)), ti, s);
							Assign(ti, s, g);
						}
					}
				}
			}
		}

		// ---- keys: while you sit at a game, these keys are ours (the game does not get them)
		bool OurKey(std::uint32_t a_code)
		{
			switch (a_code) {
			case 2: case 3: case 4: case 5: case 6: case 7:   // 1 .. 6
			case 28:                                          // Enter
			case 200: case 208: case 203: case 205:           // arrows
			case 38: case 46: case 48: case 49:               // L, C (0.1.36c: Liar!), B, N (0.1.35b: R is gone - the right mouse button looks at your Hold'em cards)
				return true;
			default: return false;
			}
		}
		bool MenuUp()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::Console::MENU_NAME));
		}
		bool IsActivate(RE::InputEvent* a_e)   // 0.1.22: the game's Activate (E, gamepad A - whatever he bound it to)
		{
			if (a_e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) return false;
			auto* b = a_e->AsButtonEvent();
			auto* ue = RE::UserEvents::GetSingleton();
			return b && ue && b->QUserEvent() == ue->activate;
		}
		// 1.02 (a player: "is this controller compatible?"): at a table the pad plays as the keys do. A stays the game's
		// Activate (the main move, as E - below). The D-pad = the arrows (choose a button, a die or a cup; the raise; more
		// or fewer dice), LB / RB = down / up (the raise), B = leave (twice, as L), X = bank (Six Bones, the Shell Game) or
		// "Liar!", Y = look at your Hold'em cards (elsewhere: the action bar's mouse <-> keys). Start, Back, the sticks and
		// the triggers stay the game's. (XInput button codes, as BSWin32GamepadDevice::Keys)
		std::uint32_t PadCode(std::uint32_t a_id)
		{
			switch (a_id) {
			case 0x0001: case 0x0200: return 200;                     // D-pad up, RB: up
			case 0x0002: case 0x0100: return 208;                     // D-pad down, LB: down
			case 0x0004: return 203;                                   // left
			case 0x0008: return 205;                                   // right
			case 0x2000: return 38;                                    // B: leave
			case 0x4000: return casino::liars::Active() ? 46 : 48;    // X: "Liar!" / bank
			case 0x8000: return 37;                                    // Y: (Hold'em: your cards)
			default: return 0;
			}
		}
		bool PadTake(RE::ButtonEvent* a_b)
		{
			const auto id = a_b->GetIDCode();
			const std::uint32_t code = PadCode(id);
			if (!code || MenuUp()) return false;
			const bool dir = code == 200 || code == 208 || code == 203 || code == 205;
			static float s_next[4]{};   // a held D-pad button / shoulder: again and again (as a held arrow key)
			const int slot = code == 200 ? 0 : code == 208 ? 1 : code == 203 ? 2 : 3;
			bool fire = a_b->IsDown();
			if (fire && dir) s_next[slot] = 0.35f;
			else if (dir && a_b->IsHeld() && a_b->HeldDuration() >= s_next[slot]) { fire = true; s_next[slot] = a_b->HeldDuration() + 0.06f; }
			auto* tasks = SKSE::GetTaskInterface();
			if (id == 0x8000 && casino::poker::Active()) {   // Y: your cards (as the right mouse button)
				if (fire && tasks) tasks->AddTask([]() { casino::poker::OnKey(19); });
				return true;
			}
			if (casino::BarOn() && (dir || code == 37)) {
				if (fire && tasks) {
					if (code == 37) tasks->AddTask([]() { casino::BarToggle(); });
					else {
						const char* d = code == 203 ? "left" : code == 205 ? "right" : code == 200 ? "up" : "down";
						tasks->AddTask([d]() { casino::BarKey(d); });
					}
				}
				return true;
			}
			if (!OurKey(code)) return false;
			if (fire && tasks && (a_b->IsDown() || dir)) tasks->AddTask([code]() { TableKey(code); });
			return true;
		}
		// 1.07 (VR): at a game table the trigger held VRLeaveHold (1.2) seconds asks to leave (held again: you stand) - the
		// game's Activate is off there in VR (main.cpp), so this is the trigger's way up. Each VR button press at a table is
		// in the log (which button the game saw), so a VR player's log shows what reached us. VR only.
		void VrTake(RE::InputEvent* a_e)
		{
			if (!REL::Module::IsVR() || !g_keysOn || a_e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) return;
			auto* b = a_e->AsButtonEvent();
			if (!b) return;
			if (b->IsDown()) {
				static double lastLog = 0;
				const double  now = Now();
				if (now - lastLog > 0.3) {
					lastLog = now;
					logger::info("vr: at the table: button {} on device {} ({})", b->GetIDCode(), int(a_e->GetDevice()), IsActivate(a_e) ? "the game's Activate" : b->QUserEvent().c_str());
				}
			}
			static bool asked = false;
			if (!IsActivate(a_e)) return;
			if (b->IsUp()) { asked = false; return; }
			if (!asked && b->IsHeld() && b->HeldDuration() >= casino::IniSetting("VRLeaveHold", 1.2f) && !MenuUp()) {
				asked = true;
				logger::info("vr: the trigger held - asks to leave the table");
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::TableMoveAsk(); });
			}
		}
		bool Take(RE::InputEvent* a_e)
		{
			VrTake(a_e);   // 1.07: VR only (does nothing flat)
			// 0.1.25: Activate on the hall door (not a member), the clerk, a bookie, or a game chair over your limit: the
			// game never gets the press - members.cpp says why (or opens the page)
			if (!g_keysOn && IsActivate(a_e) && casino::members::GuardWants()) {
				if (MenuUp()) return false;
				auto* b = a_e->AsButtonEvent();
				return b && casino::members::GuardTake(b->IsDown());
			}
			// 1.02: the pad at a table (A, the game's Activate, goes on below as ever)
			if (g_keysOn && a_e->GetEventType() == RE::INPUT_EVENT_TYPE::kButton && a_e->GetDevice() == RE::INPUT_DEVICE::kGamepad && !IsActivate(a_e))
				if (auto* b = a_e->AsButtonEvent()) return PadTake(b);
			// 0.1.34: the action bar (Hold'em, Blackjack, Dice Poker): Activate (E) presses the chosen button (it does not
			// stand you up - Leave / L does), the arrows choose / move the raise (held: again and again), K = mouse <-> keys
			if (g_keysOn && casino::BarOn()) {
				if (IsActivate(a_e)) {
					if (MenuUp()) return false;
					if (auto* b = a_e->AsButtonEvent(); b && b->IsDown())
						if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::BarKey("use"); });
					return true;
				}
				// 0.1.34c (his wish): look at a button / die / card and click (left mouse button) - no cursor needed
				if (a_e->GetEventType() == RE::INPUT_EVENT_TYPE::kButton && a_e->GetDevice() == RE::INPUT_DEVICE::kMouse) {
					auto* b = a_e->AsButtonEvent();
					// 0.1.35b (his wish): the right mouse button looks at your Hold'em cards (and turns them down again)
					if (b && b->GetIDCode() == 1 && casino::poker::Active() && !MenuUp()) {
						if (b->IsDown())
							if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::poker::OnKey(19); });
						return true;
					}
					// 0.1.35: the mouse wheel moves the raise amount (only while a raise can be made: else it zooms as ever)
					if (b && (b->GetIDCode() == 8 || b->GetIDCode() == 9) && casino::BarWheel() && !MenuUp()) {
						if (b->IsDown())
							if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([up = b->GetIDCode() == 8]() { casino::BarKey(up ? "wheelup" : "wheeldown"); });
						return true;
					}
					if (b && b->GetIDCode() == 0 && !MenuUp()) {
						if (casino::BarMouse()) return false;   // 0.1.40: with the cursor the click is the page's (it pressed the focused button before - "every click calls")
						if (b->IsDown())
							if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::BarKey("click"); });
						return true;
					}
				}
				if (a_e->GetEventType() == RE::INPUT_EVENT_TYPE::kButton && a_e->GetDevice() == RE::INPUT_DEVICE::kKeyboard) {
					auto*      b = a_e->AsButtonEvent();
					const auto code = b ? casino::house::Canon(b->GetIDCode(), casino::house::kTable) : 0u;   // 0.1.36c: his keys
					const char* dir = code == 203 ? "left" : code == 205 ? "right" : code == 200 ? "up" : code == 208 ? "down" : nullptr;
					if (b && !MenuUp() && (dir || code == 37)) {
						static float s_next[256]{};   // held: the next repeat after this many seconds held
						bool fire = false;
						if (b->IsDown()) { fire = true; s_next[code & 0xFF] = 0.35f; }
						else if (dir && b->IsHeld() && b->HeldDuration() >= s_next[code & 0xFF]) { fire = true; s_next[code & 0xFF] = b->HeldDuration() + 0.06f; }
						if (fire)
							if (auto* tasks = SKSE::GetTaskInterface()) {
								if (code == 37) tasks->AddTask([]() { casino::BarToggle(); });
								else tasks->AddTask([dir]() { casino::BarKey(dir); });
							}
						return true;
					}
				}
			}
			// 0.1.22 (his test): at Hold'em, Activate looks at your cards and does NOT stand you up (L leaves, twice)
			if (g_keysOn && casino::poker::Active() && IsActivate(a_e)) {
				if (MenuUp()) return false;
				if (auto* b = a_e->AsButtonEvent(); b && b->IsDown())
					if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::poker::OnActivateKey(); });
				return true;
			}
			// 0.1.36c (his wish: "E deals - the same keys for most games"): at the other games Activate is the main move -
			// deal, roll, throw, bid, pick the cup, play again (as Enter). You leave with the leave key (twice), as everywhere.
			if (g_keysOn && IsActivate(a_e) && casino::TableGameOn()) {
				if (MenuUp()) return false;
				if (auto* b = a_e->AsButtonEvent(); b && b->IsDown())
					if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { TableKey(28); });
				return true;
			}
			// 0.1.20b: by the bookie the B key opens his board (an NPC with a Talk menu can eat the activation)
			const bool bookieKey = !g_keysOn && casino::fights::WantsKey();
			if ((!g_keysOn && !bookieKey) || a_e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || a_e->GetDevice() != RE::INPUT_DEVICE::kKeyboard) return false;
			auto* b = a_e->AsButtonEvent();
			if (!b || MenuUp()) return false;
			// 0.1.36c: the key as the game knows it (the House Signals board may have moved it; 0 = not ours here)
			const auto code = casino::house::Canon(b->GetIDCode(), bookieKey && !g_keysOn ? casino::house::kOutside :
			                                                       casino::liars::Active() ? casino::house::kLiars : casino::house::kTable);
			if (!code) return false;
			if (bookieKey && !g_keysOn) {
				if (code == 48 && b->IsDown()) {   // B
					if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::fights::OpenFromKey(); });
					return true;
				}
				return false;
			}
			if (!OurKey(code)) return false;
			if (b->IsDown())
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([code]() { TableKey(code); });
			return true;
		}
		bool g_hooked = false;
		struct DispatchHook
		{
			static void thunk(RE::BSTEventSource<RE::InputEvent*>* a_source, RE::InputEvent* const* a_events)
			{
				if (!a_events || !*a_events || (!g_keysOn && !casino::fights::WantsKey() && !casino::members::GuardWants())) { func(a_source, a_events); return; }
				RE::InputEvent* head = nullptr;
				RE::InputEvent* tail = nullptr;
				bool            took = false;
				for (auto e = *a_events; e; e = e->next) {
					if (Take(e)) { took = true; continue; }
					if (tail) tail->next = e;
					else head = e;
					tail = e;
				}
				if (!took) { func(a_source, a_events); return; }
				if (!head) return;
				tail->next = nullptr;
				RE::InputEvent* const kept[] = { head };
				func(a_source, kept);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
		class Sink : public RE::BSTEventSink<RE::InputEvent*>   // without the hook: a listener (the game gets the keys too)
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!g_hooked && a_events)
					for (auto e = *a_events; e; e = e->next) Take(e);
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init()
	{
		// the input dispatch hook from his Hold'em (keys taken while you play); a plain listener if the code is not there
		if (!REL::Module::IsVR()) {
			SKSE::GetTrampoline().create(1 << 6);   // (as his Hold'em: AllocTrampoline is deprecated)
			const REL::Relocation<std::uintptr_t> site{ REL::RelocationID(67315, 68617), 0x7B };
			if (*reinterpret_cast<const std::uint8_t*>(site.address()) == 0xE8) {
				DispatchHook::func = SKSE::GetTrampoline().write_call<5>(site.address(), DispatchHook::thunk);
				g_hooked = true;
				logger::info("seats: input hook placed");
			}
		}
		if (!g_hooked)
			if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
				static Sink sink;
				input->AddEventSink(&sink);
				logger::warn("seats: no input hook, using a listener (the game also gets the table keys)");
			}
	}

	void Tick()
	{
		if (Now() < g_nextWork) return;
		g_nextWork = Now() + 0.5;
		Work();
	}

	// 0.1.27 (his test: "make the NPCs already seated, as if playing, when I come through the door"): when you use a door
	// into a cell with game tables, the guests are chosen and given their seats NOW - before the loading screen. The
	// chairs are persistent (plugin 0.1.27), so the seat quests can hold them; an actor whose sit package is set while
	// his cell is not loaded is put straight into the chair when it loads. Who still stands is seated as before.
	void PrepareFor(RE::TESObjectREFR* a_door)
	{
		if (!a_door || g_clean || a_door->IsLocked()) return;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto  link = a_door->extraList.GetTeleportLinkedDoor().get();
		auto* cell = link ? link->GetParentCell() : nullptr;
		if (!player || !cell || cell == player->GetParentCell() || cell->GetFormID() == g_lastCell) return;
		bool tables = false;
		for (int i = 0; i < int(L::kTables.size()) && !tables; ++i) tables = IsGameTable(L::kTables[i]) && InCell(i, cell);
		if (!tables) return;
		SetPurses();
		g_prepFrom = player->GetParentCell() ? player->GetParentCell()->GetFormID() : 0;
		g_prepAt = Now();
		EnterCell(cell, true);
		ApplySeats();   // seat quests started and filled now (those not running yet: on the next ticks, as before)
		g_nextWork = Now() + 0.5;
	}

	void Reset()
	{
		g_assigned.clear();
		g_applied.clear();
		g_appliedAt.clear();
		g_wishedAt.clear();
		g_sitting.clear();
		g_nudges.clear();
		g_startTries.clear();
		g_reserved.clear();
		g_locked.clear();
		g_lastCell = 0;
		g_arrivedCell = 0;
		g_snapped.clear();
		g_playerTable = g_playerSeat = -1;
		g_keysOn = false;
		g_clean = true;
		g_stance.clear();   // 1.07b (a load: her marker is switched on again when you see her room)
	}

	int PlayerTable() { return g_playerTable; }
	int PlayerSeat() { return g_playerSeat; }

	RE::Actor* GuestAt(int a_table, int a_seat)
	{
		const auto it = g_assigned.find({ a_table, a_seat });
		if (it == g_assigned.end() || it->second < 0) return nullptr;
		auto* a = GuestActor(it->second);
		auto* chair = Form<RE::TESObjectREFR>(L::kTables[a_table].seats[a_seat].chair);
		if (!a || !chair || a->GetOccupiedFurniture().get().get() != chair) return nullptr;   // not sitting (yet)
		return a;
	}
	int GuestIndex(RE::Actor* a_actor)
	{
		for (int g = 0; g < int(L::kGuests.size()); ++g) if (a_actor && Full(L::kGuests[g]) == a_actor->GetFormID()) return g;
		return -1;
	}
	RE::Actor* Croupier(int a_table) { return Form<RE::Actor>(L::kTables[a_table].croupier); }
	// 0.1.30e: the guests sitting now at the tables of this kind in your cell (the contests' rivals)
	std::vector<Seated> SeatedAt(std::string_view a_kind)
	{
		std::vector<Seated> out;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		for (int i = 0; i < int(L::kTables.size()); ++i) {
			const auto& t = L::kTables[i];
			if (t.kind != a_kind || !InCell(i, cell)) continue;
			for (int s = 0; s < t.seatCount; ++s)
				if (auto* a = GuestAt(i, s)) out.push_back({ a, Name(a), t.seats[s].x, t.seats[s].y });
		}
		return out;
	}
	int&       Purse(int a_guest) { static int none = 0; return a_guest >= 0 && a_guest < int(g_purse.size()) ? g_purse[a_guest] : none; }
	void       SendAway(int a_table, int a_seat)   // (out of gold) - 0.1.37: "I am done for tonight."
	{
		casino::voice::Say(GuestAt(a_table, a_seat), L::kBase_VOICE_GUEST_LEAVE, 0.0f, 0.8f);
		FreeSeat(a_table, a_seat);
	}
	bool       GuestSeated(int a_guest) { return GuestBusy(a_guest); }
	void Wake(RE::Actor* a_guest)   // 0.1.39
	{
		if (!a_guest || !a_guest->IsDisabled()) return;
		a_guest->Enable(false);
		g_hidden.erase(a_guest->GetFormID());
	}
	// 0.1.18 (Hold'em): bring up to a_count more guests to this table: free ones first, then from other tables here
	int Invite(int a_table, int a_count)
	{
		const auto& t = L::kTables[a_table];
		int         came = 0;
		for (int n = 0; n < a_count; ++n) {
			auto chairs = FreeChairs(a_table);
			if (chairs.empty()) break;
			int g = PickGuest(t.bet, IsHoldem(t), t.cellId);
			if (g < 0 && !Residents()) {   // someone from another table of this room who can pay
				for (auto& [k, who] : g_assigned)
					if (who >= 0 && k.first != a_table && k.first != g_playerTable && L::kTables[k.first].cellId == t.cellId && g_purse[who] >= t.bet) {
						g = who;
						FreeSeat(k.first, k.second);
						break;
					}
			}
			if (g < 0) break;
			const int s = chairs[RandInt(0, int(chairs.size()) - 1)];
			logger::info("seats: {} invited to table {} chair {}", Name(GuestActor(g)), a_table, s);
			Assign(a_table, s, g);
			++came;
		}
		return came;
	}
	std::vector<std::pair<int, int>> Assigned(int a_table)
	{
		std::vector<std::pair<int, int>> out;
		for (auto& [k, who] : g_assigned) if (k.first == a_table && who >= 0) out.push_back({ k.second, who });
		return out;
	}
	int FillFree(int a_table, int a_need)
	{
		int came = 0;
		for (;;) {
			auto chairs = FreeChairs(a_table);
			if (chairs.empty()) break;
			const int g = PickGuest(a_need, true, L::kTables[a_table].cellId);
			if (g < 0) break;
			const int s = chairs[RandInt(0, int(chairs.size()) - 1)];
			logger::info("seats: {} comes to tournament table {} chair {}", Name(GuestActor(g)), a_table, s);
			Assign(a_table, s, g);
			++came;
		}
		return came;
	}
	bool MoveGuest(int a_guest, int a_table, int a_seat)
	{
		if (a_seat < 0) {
			auto chairs = FreeChairs(a_table);
			if (chairs.empty()) return false;
			a_seat = chairs[RandInt(0, int(chairs.size()) - 1)];
		} else if (g_assigned.contains({ a_table, a_seat }) || (a_table == g_playerTable && a_seat == g_playerSeat)) return false;
		for (auto it = g_assigned.begin(); it != g_assigned.end(); ++it) {
			if (it->second != a_guest) continue;
			const auto k = it->first;
			g_assigned.erase(it);
			g_applied.erase(k);
			g_sitting.erase(k);
			g_nudges.erase(k);
			StopSeatQuest(L::kTables[k.first].seatQuests[k.second]);   // (not sent home: he walks to the new chair)
			break;
		}
		logger::info("seats: {} moves to table {} chair {}", Name(GuestActor(a_guest)), a_table, a_seat);
		Assign(a_table, a_seat, a_guest);
		if (auto* a = GuestActor(a_guest)) a->EvaluatePackage(true, false);
		return true;
	}
	void       LockTable(int a_table, bool a_locked)
	{
		if (a_locked) g_locked.insert(a_table);
		else g_locked.erase(a_table);
	}
	RE::Actor* GuestActorOf(int a_guest) { return GuestActor(a_guest); }
	void       SendGuestHome(int a_guest) { SendHome(GuestActor(a_guest), a_guest); }   // 0.1.32 (spots.cpp)
	bool CalmCrowd() { return Calm(); }
	bool CalmJustArrived() { return JustArrived(); }
	bool CalmUnseen(RE::Actor* a_who, const RE::NiPoint3& a_to) { return Unseen(a_who, a_to); }
	void CalmHide(RE::Actor* a_who) { HideGuest(a_who); }
	void       ReserveGuest(int a_guest, bool a_reserved)
	{
		if (a_reserved) g_reserved.insert(a_guest);
		else g_reserved.erase(a_guest);
	}
	bool Ready() { return !g_clean; }

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!g_pursesSet || !a_intfc->OpenRecord(kSaveRecord, 2)) return;
		const std::uint32_t n = std::uint32_t(g_purse.size());   // 0.1.30: v2 = the count first (more guests now)
		a_intfc->WriteRecordData(n);
		for (int p : g_purse) a_intfc->WriteRecordData(p);
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
	{
		std::uint32_t n = 12;   // v1: the first twelve guests
		if (a_version >= 2) a_intfc->ReadRecordData(n);
		for (std::uint32_t i = 0; i < n; ++i) {
			int p = 0;
			a_intfc->ReadRecordData(p);
			if (i < g_purse.size()) g_purse[i] = p;
		}
		for (std::size_t i = n; i < g_purse.size(); ++i) g_purse[i] = RandInt(10, 60) * 50;   // guests new since that save
		g_pursesSet = true;
		g_topped = false;   // 1.05: each resident gets what his table asks at the first look
	}
}
