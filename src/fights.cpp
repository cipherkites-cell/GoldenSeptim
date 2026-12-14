// The Golden Septim: Fight Club (floor 2) and the Arena - the bookie, house fighters, no-death fights, bets (0.1.20).
// The rules (Elo ratings, the bookie's 7% margin, the bracket, the prize pot) are in games/fights.h and are tested there;
// this file is the Skyrim side: who fights, where, what the bookie takes and what the plaque says.
//
// A fight, in order (each step is a phase of Bout):
//   Walk   - the two fighters are put at their marks in the ring (gates shut, guests kept off them)
//   Count  - the announcer counts 3 seconds, the gong sounds
//   Ring   - both attack each other; nobody can die (essential) and the fight ends at 20% health
//   Over   - health back, rating and record updated, bets paid, the winner announced; after FightOutSeconds everyone
//            is put outside the ring again (0.1.25: the rings are closed all round, no gates - his request)
//
// 0.1.25 (his request 2026-12-07):
//   - closed rings: fighters are put in at the start (MoveTo the ring marks) and out after the end (homes / exit marks)
//   - your follower can fight ("Fight: <name>" at the fist or sword bookie); you bet only on your own side
//   - tournaments in the Arena: fists on Tirdas, swords on Fredas (ini TournamentAnyDay=1: any day), 4 fighters,
//     semi-finals and a final, each match started at the Arena Bookie; you join with TournamentJoinWins wins + the fee
//   - in your own bout only fists or the practice sword, no magic (magicka drained while the bout runs)
//   - the bets are capped by your membership (members.cpp)
//
// 0.1.30f (his wishes 2026-12-07 15:46 / 16:15):
//   - the Arena Bookie organizes everything in the Arena: every day the Arena Brawl (4 fighters, last one standing - you
//     may be one of the 4: BrawlFee, the winner's purse BrawlPrize), and on the two tournament days (fists Tirdas,
//     swords Fredas) the tournament instead - now 8 fighters: quarter-finals, semi-finals, the final
//   - a fight you (or your follower) win pays a purse even without a bet: FightPurse1..4 by the beaten man's tier;
//     tournament places: TournamentPrize / Prize2 / Prize3 (each losing semi-finalist)
#include "pch.h"

#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "fights.h"
#include "members.h"
#include "crowd.h"
#include "extras.h"
#include "seats.h"
#include "gauntlet.h"   // 1.07: the essential flag handed over
#include "games/fights.h"
#include "games/party_games.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	std::string IniText(const char* a_key, const char* a_default);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	void SetAllGates(bool a_open);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	bool FightPage(const std::string& a_json, bool a_show);
	bool FightPageReady();
	void FightHud(const std::string& a_json);   // 0.1.21c: the health bars (fighthud.html)
	void FightHudHide();
}

namespace casino::fights
{
	void PlayerBaseEssential(bool a_on)   // 1.06 (fights.h)
	{
		static bool set = false, was = false;
		auto* pc  = RE::PlayerCharacter::GetSingleton();
		auto* npc = pc ? pc->GetActorBase() : nullptr;
		if (!npc) return;
		auto& f = npc->actorData.actorBaseFlags;
		if (a_on) {
			if (!set) { was = f.all(RE::ACTOR_BASE_DATA::Flag::kEssential); set = true; }
			f.set(RE::ACTOR_BASE_DATA::Flag::kEssential);
		} else if (set) {
			if (!was) f.reset(RE::ACTOR_BASE_DATA::Flag::kEssential);
			set = false;
		}
	}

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
		double       RandUnit() { return std::uniform_real_distribution<double>(0.0, 1.0)(g_rng); }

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

		// ---------------------------------------------------------------- the roster (0.1.21: their own NPCs)
		// The eight house fighters are real NPCs in the plugin (face, stats and combat skills of melee bandits; since
		// 0.1.21b UNAGGRESSIVE, no weapon of their own, essential). Their references were placed in CasinoFightClub:
		//   1-4 fists (Hrolf, Gorm, Brynjar, Kalf)  5-8 sword (Sigrid, Dagny, Torvald, Ragnvald)
		// and the two bookies stand at the rings: 0x208B by the fist ring, 0x208C by the sword ring.
		// A reference placed from a templated NPC can appear as a RUNTIME COPY (base FFxxxxxx), so every lookup falls
		// back to the display name, which the copy keeps.
		// 0.1.21c (his request): 16 fighters in 4 tiers, standing in the crowd around their ring. The order is the
		// builder's (FIGHTERS in esp_casino.py): 1-8 the first eight, 9-16 the new ones.
		constexpr int kCount = 16;
		static_assert(L::kFighters.size() == kCount && L::kFighterHomes.size() == kCount, "the plugin has another number of fighters");
		constexpr const char*   kFighterName[kCount] = { "Hrolf the Hammer", "Gorm Stonejaw", "Brynjar Ironfist", "Kalf the Quiet",
			  "Sigrid Steel", "Dagny Ironsong", "Thora One-Eye", "Ragnvald the Red",
			  "Asta Quickfist", "Ra'zhir Swiftpaw", "Jorunn Red-Knuckle", "Bolgar gro-Shak",
			  "Eira Swift", "Marcus Ferro", "Hakon Ashgrave", "Cassius Blackblade" };
		constexpr bool          kFighterSword[kCount] = { false, false, false, false, true, true, true, true,
			  false, false, false, false, true, true, true, true };
		// tier: 0 Novice, 1 Brawler, 2 Veteran, 3 Champion (two of each per ring)
		constexpr int           kFighterTier[kCount] = { 3, 2, 1, 0, 3, 1, 2, 3,  0, 1, 2, 3,  0, 0, 1, 2 };
		constexpr const char*   kTierName[4] = { "Novice", "Brawler", "Veteran", "Champion" };
		constexpr double        kTierRating[4] = { 900.0, 1000.0, 1100.0, 1200.0 };   // the start ratings (the odds follow them; 0.1.31: closer, as the tiers)
		// 0.1.31 (his wish: "favourites shouldn't always win"): the tiers are closer than before (150-500 health, x0.8-1.5
		// damage made a Champion unbeatable), and each man brings his form of the day to every bout (ApplyTier)
		constexpr float         kTierHealth[4] = { 230.0f, 270.0f, 310.0f, 360.0f };   // ini FightTierHealth1..4 can change them
		constexpr float         kTierDamage[4] = { 0.9f, 1.0f, 1.1f, 1.2f };           // ini FightTierDamage1..4
		constexpr double        kPlayerStartRating = 900.0;                            // you start between Novice and Brawler
		constexpr std::uint32_t kBookieFistAchr = 0x00208B, kBookieSwordAchr = 0x00208C;   // their references (ids_registry)
		constexpr std::uint32_t kBookieFistBase = L::kBase_NPC_BOOKIE_FIST, kBookieSwordBase = L::kBase_NPC_BOOKIE_SWORD;
		constexpr std::uint32_t kBookieArenaAchr = 0x0020D2, kBookieArenaBase = L::kBase_NPC_BOOKIE_ARENA;   // 0.1.25
		// 0.1.25: who stands on a side: >= 0 a house fighter (roster index), kYou the player, kFollower your follower
		constexpr int kYou = -1, kFollower = -2;
		constexpr int kChampYou = 100;   // the champion is you (g_champFist / g_champSword; -1 = none)
		// where a bout is fought (0.1.25): the two Fight Club rings and the Arena's square
		constexpr int kFistRing = 0, kSwordRing = 1, kArena = 2;

		std::array<Fighter, kCount> g_roster{};
		Fighter                    g_player{ "you", kPlayerStartRating, 0, 0, true, true };
		bool                       g_playerFlagPending = false;   // 0.1.21c: you were made essential for your bout
		double                     g_playerDressedAt = 0;         // 1.07: when your own armour went back on (PlayerFlagTick)
		bool                       g_playerWasEssential = false;
		int                        g_champFist = -1, g_champSword = -1;
		bool                       g_ready = false;

		RE::Actor* PlayerActor() { return RE::PlayerCharacter::GetSingleton(); }

		// an actor in the player's cell whose name is this (the runtime copies keep the name)
		RE::Actor* FindActorByName(const char* a_name)
		{
			if (!a_name || !*a_name) return nullptr;
			auto* player = PlayerActor();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell) return nullptr;
			RE::Actor* found = nullptr;
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				if (!a_ref || !a_ref->GetBaseObject() || a_ref->GetBaseObject()->GetFormType() != RE::FormType::NPC) return RE::BSContainer::ForEachResult::kContinue;
				const char* nm = a_ref->GetDisplayFullName();
				if (nm && *nm && _stricmp(nm, a_name) == 0) {
					found = a_ref->As<RE::Actor>();
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return found;
		}

		RE::Actor* Body(int a_index)
		{
			if (a_index < 0 || a_index >= kCount) return nullptr;
			if (auto* a = Form<RE::Actor>(L::kFighters[a_index])) return a;   // the placed reference (0.1.21)
			return FindActorByName(kFighterName[a_index]);                    // or his runtime copy
		}

		// ---------------------------------------------------------------- your followers (0.1.25)
		// Each follower who fought here has a rating and a record (saved, by form id). g_follower: the one on the card.
		std::vector<std::pair<RE::FormID, Fighter>> g_followers;
		RE::FormID                                  g_follower = 0;
		RE::Actor* FollowerActor() { return g_follower ? RE::TESForm::LookupByID<RE::Actor>(g_follower) : nullptr; }
		Fighter&   FollowerRec(RE::FormID a_id)
		{
			for (auto& [id, f] : g_followers) if (id == a_id) return f;
			Fighter f{ "follower", kPlayerStartRating, 0, 0, true, true };
			if (auto* a = RE::TESForm::LookupByID<RE::Actor>(a_id)) if (const char* nm = a->GetDisplayFullName(); nm && *nm) f.name = nm;
			g_followers.emplace_back(a_id, f);
			return g_followers.back().second;
		}
		// the followers with you now: your teammates in your cell, alive
		std::vector<RE::Actor*> FollowersHere()
		{
			std::vector<RE::Actor*> out;
			auto* player = PlayerActor();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell) return out;
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
				if (a && a != player && !a->IsDead() && a->IsPlayerTeammate() && out.size() < 4) out.push_back(a);
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return out;
		}

		// the bookie's ring: 0 = not a bookie, 1 = fists, 2 = swords (0.1.21: one bookie per ring, his request)
		int BookieRing(RE::TESObjectREFR* a_ref)
		{
			if (!a_ref) return 0;
			// 0.1.21b: the reference's own id, or his base (a runtime copy has neither: then the name below)
			const auto self = a_ref->GetFormID();
			if (self == Full(kBookieFistAchr)) return 1;
			if (self == Full(kBookieSwordAchr)) return 2;
			if (self == Full(kBookieArenaAchr)) return 3;   // 0.1.25: the Arena (tournaments)
			if (auto* base = a_ref->GetBaseObject()) {
				const auto id = base->GetFormID();
				if (id == Full(kBookieFistBase)) return 1;
				if (id == Full(kBookieSwordBase)) return 2;
				if (id == Full(kBookieArenaBase)) return 3;
			}
			const char* nm = a_ref->GetDisplayFullName();
			if (!nm || !*nm) return 0;
			if (_stricmp(nm, casino::IniText("FightBookieFist", "Fist Bookie").c_str()) == 0) return 1;
			if (_stricmp(nm, casino::IniText("FightBookieSword", "Sword Bookie").c_str()) == 0) return 2;
			if (_stricmp(nm, casino::IniText("FightBookieArena", "Arena Bookie").c_str()) == 0) return 3;
			return 0;
		}

		// the name of a side
		std::string NameOf(int a_index)
		{
			if (a_index == kFollower) {
				if (auto* a = FollowerActor()) if (const char* nm = a->GetDisplayFullName(); nm && *nm) return nm;
				return "Your follower";
			}
			if (a_index == kChampYou) return "You";
			if (a_index < 0) return "You";
			if (a_index < kCount) return g_roster[a_index].name.empty() ? std::string(kFighterName[a_index]) : g_roster[a_index].name;
			return "Fighter";
		}
		std::string Style(int a_index)
		{
			if (a_index < 0 || a_index >= kCount) return "Fists";
			return kFighterSword[a_index] ? "Sword" : "Fists";
		}
		std::string TierOf(int a_index) { return a_index < 0 || a_index >= kCount ? std::string() : std::string(kTierName[kFighterTier[a_index]]); }
		std::string StyleTier(int a_index) { const auto t = TierOf(a_index); return t.empty() ? Style(a_index) : Style(a_index) + " - " + t; }

		// ---------------------------------------------------------------- the ring
		struct Ring
		{
			RE::NiPoint3      center{};
			std::string_view  cell{};
			bool              found = false;
		};
		Ring RingAt(int a_where)   // 0.1.25: kFistRing / kSwordRing / kArena
		{
			Ring r;
			const std::string_view kind = a_where == kArena ? "arena_pit" : a_where == kSwordRing ? "ring_sword" : "ring_fist";
			for (const auto& p : L::kPoi)
				if (p.kind == kind) {
					r.center = { p.x, p.y, p.z };
					r.cell = p.cell;
					r.found = true;
					break;
				}
			return r;
		}
		Ring FindRing(bool a_sword) { return RingAt(a_sword ? kSwordRing : kFistRing); }
		// the marks inside (where a bout starts) and the way out (you / your follower) of each place
		std::uint32_t MarkOf(int a_where, int a_side)
		{
			if (a_where == kArena) return a_side == 0 ? L::kBase_ARENAMARK_A : L::kBase_ARENAMARK_B;
			return L::kFightMarks[(a_where == kSwordRing ? 2 : 0) + a_side];
		}
		std::uint32_t ExitOf(int a_where)
		{
			return a_where == kArena ? L::kBase_ARENAEXIT : a_where == kSwordRing ? L::kBase_FIGHTEXIT_SWORD : L::kBase_FIGHTEXIT_FIST;
		}
		bool InCell(RE::Actor* a_actor, std::string_view a_cell)
		{
			auto* cell = a_actor ? a_actor->GetParentCell() : nullptr;
			const char* id = cell ? cell->GetFormEditorID() : nullptr;
			return id && a_cell == id;
		}
		// the bookie and the plaque are points of interest, not forms: they are found by where they stand
		const L::Poi* FindPoi(std::string_view a_kind)
		{
			for (const auto& poi : L::kPoi)
				if (poi.kind == a_kind) return &poi;
			return nullptr;
		}
		const L::Poi* PoiNear(RE::TESObjectREFR* a_ref, std::string_view a_kind, float a_radius)
		{
			if (!a_ref) return nullptr;
			const auto p = a_ref->GetPosition();
			auto*       cell = a_ref->GetParentCell();   // 0.1.40 (his test: the records banner on the third floor): the point's own room only
			const char* cid = cell ? cell->GetFormEditorID() : nullptr;
			for (const auto& poi : L::kPoi) {
				if (poi.kind != a_kind) continue;
				if (!cid || poi.cell != cid) continue;
				const float dx = poi.x - p.x, dy = poi.y - p.y, dz = poi.z - p.z;
				if (dx * dx + dy * dy + dz * dz <= a_radius * a_radius) return &poi;
			}
			return nullptr;
		}

		// 0.1.20c: THE BOOKIE IN THE GAME IS A RUNTIME CLONE. The plugin places him from a templated base, so at load the
		// game makes its own copy and his base id is FFxxxxxx, not the plugin's id. Comparing base ids can never match -
		// the clone keeps the NAME, so that is what we compare too (BookieRing below does both).

		// ---------------------------------------------------------------- the bout
		enum class Phase { None, Walk, Count, Ring, Over };
		struct Bout
		{
			Phase      phase = Phase::None;
			int        a = -1, b = -1;   // roster index; kYou (-1) = you, kFollower (-2) = your follower
			bool       sword = false;
			bool       shield = false;      // 1.04: a sword-and-shield bout (both get a lent hide shield)
			int        where = kFistRing;   // 0.1.25: kFistRing / kSwordRing / kArena
			bool       tourney = false;     // 0.1.25: a tournament match
			bool       quiet = false;       // 0.1.39: a background bout - no HUD, no announcer, no bookie, no bets
			RE::Actor* act[2]{};
			float      maxHp[2]{};
			bool       wasEssential[2]{};
			double     at = 0;           // when this phase started
			double     logAt = 0;        // the last "still running" line in the log
			int        winner = -1;      // 0 / 1
			int        stake[2]{};       // gold you put on each side (taken when placed)
			double     odds[2]{};        // the odds when you placed it (stake included)
			float      lastHp[2]{};      // 0.1.21c: the health the bars showed last (the result shows it before the heal)
			int        fee = 0;          // 0.1.30f: the entry you paid for your (or your follower's) bout
			RE::NiPoint3 stuckAt[2]{};   // 0.1.33: where each was when he last moved / hit
			double       stuckSince[2]{};
			float        stuckHp[2]{};
			// 0.1.36 (his wish: the Fight Club as a main part of the mod): rounds with a rest between, the damage each
			// side dealt (the judges' card when nobody goes down), the big blows the crowd roars at
			int          round = 1;
			float        dealt[2]{};
			float        prevHp[2]{};
			double       roarAt = 0;
			std::string  flash;          // a short line under the bars (a big blow, the bell)
			double       flashUntil = 0;
		};
		Bout  g_bout;
		double g_nextTick = 0;

		// the card the bookie offers now (fixed until a fight runs, so the odds do not move under your bet)
		struct Card
		{
			int  a = -1, b = -1;
			bool sword = false;
			bool shield = false;      // 1.04: sword and shield
			bool playerIn = false;
			bool valid = false;
			int  where = kFistRing;   // 0.1.25
			bool tourney = false;     // 0.1.25: the card is a tournament match
		};
		Card        g_card;
		bool        g_pageOpen = false;
		int         g_pageMode = 0;   // 0.1.39: what the bookie was asked - 1 = bet on a fight, 2 = fight yourself (0 = the whole board)
		int         g_ring = 0;        // 1 = the fist bookie's board is open, 2 = the sword bookie's, 3 = the Arena's
		std::string g_msg;

		// ---------------------------------------------------------------- the tournament (0.1.25, the Arena)
		// 0.1.30f: EIGHT fighters (his wish), seeded by rating into the bracket (1v8, 4v5, 2v7, 3v6 - the best two can
		// only meet in the final). Matches 0-3 the quarter-finals, 4-5 the semi-finals, 6 the final; 7 = over.
		// Each match is started at the Arena Bookie (time to bet). A tournament belongs to its game day.
		constexpr int kTSize = 8, kTMatches = 7;
		struct Tourney
		{
			bool                         on = false;      // set up (open for sign-up or running)
			bool                         sword = false;
			int                          day = -1;        // the game day it belongs to
			std::array<int, kTSize>      e{};             // the entrants in bracket order (slot 0 v 1, 2 v 3, ...)
			int                          match = 0;       // 0..6, 7 = over
			std::array<int, kTMatches>   w{ -9, -9, -9, -9, -9, -9, -9 };   // each match's winner (-9 = not yet)
			bool                         youIn = false;
			int                          fee = 0;
			int                          champ = -9;      // the winner, once over
		};
		Tourney     g_t;
		int         g_tDone[2] = { -1, -1 };   // the game day the fist / sword tournament was last played (saved)
		// ---------------------------------------------------------------- the brawl (0.1.26; 0.1.30f: the Arena, daily)
		// Four fighters at once, last one standing wins. 0.1.30f: the Arena Bookie runs it every day but the tournament
		// days; you may bet on ONE man (odds from 10 000 simulated brawls, the house 10%) or be one of the four.
		struct Brawl
		{
			Phase                     phase = Phase::None;   // None / Walk / Count / Ring / Over
			bool                      offered = false;      // four men are on the card
			std::array<int, 4>        e{ -9, -9, -9, -9 };   // roster index, kYou (-1) = you (0.1.30f), -9 = nobody
			std::array<RE::Actor*, 4> act{};
			std::array<float, 4>      maxHp{};
			std::array<float, 4>      capHp{};   // 0.1.36b: health never goes up during the brawl (no regeneration)
			std::array<bool, 4>       wasEss{}, down{}, home{};
			std::array<double, 4>     downAt{};
			std::array<double, 4>     odds{};
			std::array<int, 4>        stake{};
			int                       left = 4, winner = -1, lastOut = -1;
			double                    at = 0, logAt = 0;
		};
		Brawl       g_br;
		int         g_brDone = -1;   // the game day the brawl was last fought (not saved: a load allows another)
		bool        BrawlRunning() { return g_br.phase == Phase::Walk || g_br.phase == Phase::Count || g_br.phase == Phase::Ring; }
		std::string BrawlJson();
		int         YouInBrawl();   // 0.1.31 (below)
		void        BrawlSendHome();
		Card        CardOfMatch(int a_match);
		void        PayYou(int a_gold, const std::string& a_what);
		void        TourneyAfterMatch(int a_winner, int a_loser);
		std::string TourneyJson();
		void        OpenArena();

		RE::Actor* SideActor(const Bout& a_bout, int a_side)
		{
			const int idx = a_side == 0 ? a_bout.a : a_bout.b;
			return idx == kFollower ? FollowerActor() : idx < 0 ? PlayerActor() : Body(idx);
		}
		RE::Actor* CardActor(const Card& a_card, int a_side)
		{
			const int idx = a_side == 0 ? a_card.a : a_card.b;
			return idx == kFollower ? FollowerActor() : idx < 0 ? PlayerActor() : Body(idx);
		}
		// 0.1.25: the record behind a side (house fighter, you, your follower)
		Fighter* RecOf(int a_index)
		{
			if (a_index == kFollower) return g_follower ? &FollowerRec(g_follower) : nullptr;
			if (a_index < 0) return &g_player;
			return a_index < kCount ? &g_roster[a_index] : nullptr;
		}
		double RatingOf(int a_index) { const auto* f = RecOf(a_index); return f ? f->rating : 1000.0; }
		// 0.1.42 (his pick): the form line on the bookie's card, as JSON text ("" = nothing to say)
		std::string StreakOf(int a_index)
		{
			const auto* f = a_index == -99 ? nullptr : RecOf(a_index);
			const int   s = f ? f->streak : 0;
			const std::string t = s >= 2 ? std::format("Won the last {}", s) : s == 1 ? std::string("Won the last fight") :
			                      s <= -2 ? std::format("Lost the last {}", -s) : s == -1 ? std::string("Lost the last fight") : std::string();
			return "\"" + t + "\"";
		}
		void   RecordOf(int a_index, int& a_wins, int& a_losses)
		{
			if (a_index == kFollower) { const auto* f = RecOf(a_index); a_wins = f ? f->wins : 0; a_losses = f ? f->losses : 0; }
			else if (a_index < 0) { a_wins = g_player.wins; a_losses = g_player.losses; }
			else if (a_index < kCount) { a_wins = g_roster[a_index].wins; a_losses = g_roster[a_index].losses; }
			else { a_wins = a_losses = 0; }
		}

		void SetEssential(RE::Actor* a_actor, bool a_on)
		{
			if (!a_actor) return;
			auto& flags = a_actor->GetActorRuntimeData().boolFlags;
			if (a_on) flags.set(true, RE::Actor::BOOL_FLAGS::kEssential);
			else flags.reset(RE::Actor::BOOL_FLAGS::kEssential);
			if (a_actor->IsPlayerRef()) PlayerBaseEssential(a_on);   // 1.06
		}
		bool IsEssential(RE::Actor* a_actor)
		{
			return a_actor && a_actor->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential);
		}
		// 0.1.21c CRASH FIX: health goes through AsActorValueOwner(). The plain a_actor->GetActorValue() used the C++ base
		// offset of this CommonLib build (0x90, made for SE + AE + VR at once), but in the game that part of the actor is
		// at 0xB0 / 0xB8 - it read a wrong pointer and crashed (the countdown crash; the guest bout crash before it).
		float HealthOf(RE::Actor* a_actor) { return a_actor ? a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f; }
		float MaxHealthOf(RE::Actor* a_actor) { return a_actor ? a_actor->GetActorValueMax(RE::ActorValue::kHealth) : 0.0f; }
		void  HealUp(RE::Actor* a_actor, float a_max)
		{
			if (!a_actor) return;
			const float hp = HealthOf(a_actor);
			if (hp < a_max) a_actor->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, a_max - hp);
		}

		// the fighters' marks: 170 units either side of the ring's middle, facing the middle
		// 0.1.21: put both men on their marks. A SetPosition on an actor is undone by his own AI (that is why the first
		// test fought in the corner) - MoveTo a mark is the only reliable way.
		void PlaceFighters(const Bout& a_bout, const Ring& a_ring)
		{
			for (int s = 0; s < 2; ++s) {   // 0.1.25: the marks of the place (fist ring, sword ring, Arena)
				auto* act = a_bout.act[s];
				if (!act) continue;
				auto* mark = Form<RE::TESObjectREFR>(MarkOf(a_bout.where, s));
				if (mark) {
					act->MoveTo(mark);
					const auto p = act->GetPosition(), m = mark->GetPosition();
					logger::info("fights: {} moved to his mark, {:.0f} away ({:.0f}, {:.0f}, {:.0f})", NameOf(s == 0 ? a_bout.a : a_bout.b),
						std::hypot(p.x - m.x, p.y - m.y), p.x, p.y, p.z);
				} else {   // no mark in this plugin version: as near the middle of the ring as we can
					const float side = s == 0 ? -1.0f : 1.0f;
					const RE::NiPoint3 at{ a_ring.center.x + side * 170.0f, a_ring.center.y, a_ring.center.z };
					act->SetPosition(at, true);
					logger::warn("fights: no ring mark, {} set to ({:.0f}, {:.0f})", NameOf(s == 0 ? a_bout.a : a_bout.b), at.x, at.y);
				}
			}
		}

		// the sword ring: both men get the same wooden sword (Hearthfire's toy sword, every SE install has it) and it is
		// taken back after the fight - a sword fight is never a fight to the death, the toy does little damage
		RE::TESBoundObject* WoodenSword()
		{
			// 0.1.21: OUR OWN practice sword (a copy of the HearthFires toy, made by the builder). The vanilla record
			// could never be found: HearthFires.esm is not a master of this plugin, so it is not loaded.
			return Form<RE::TESBoundObject>(L::kBase_PRACTICE_SWORD);
		}
		// 0.1.25 (his rule: "you can't use any weapons in the casino, only the practice sword in this fight"):
		//   you     - both hands emptied at the start (your right-hand weapon is remembered and put back after); in a sword
		//             bout you get the practice sword; no magic (HandsRule drains your magicka while the bout runs)
		//   follower- the bookie of that ring keeps his weapons for the bout (every one, with its enchantments) and gives
		//             them back after; in a sword bout he gets the practice sword
		//   fighter - no weapons of his own; the practice sword in a sword bout
		constexpr RE::FormID kUnarmed = 0x000001F4;   // the game's "fists" weapon
		RE::FormID           g_playerRightHand = 0;
		struct Held { RE::FormID id = 0; int count = 0; };
		std::vector<Held>    g_held;                  // the follower's weapons the bookie keeps
		RE::ObjectRefHandle  g_holder;                // (that bookie)

		RE::Actor* BookieOf(int a_where)
		{
			return Form<RE::Actor>(a_where == kArena ? kBookieArenaAchr : a_where == kSwordRing ? kBookieSwordAchr : kBookieFistAchr);
		}
		bool IsRealWeapon(RE::TESForm* a_obj) { return a_obj && a_obj->IsWeapon() && a_obj->GetFormID() != kUnarmed; }

		void EmptyHands(RE::Actor* a_act, bool a_remember)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!a_act || !eq) return;
			for (const bool left : { false, true }) {
				auto* obj = a_act->GetEquippedObject(left);
				if (!IsRealWeapon(obj)) continue;
				if (a_remember && !left) g_playerRightHand = obj->GetFormID();
				eq->UnequipObject(a_act, static_cast<RE::TESBoundObject*>(obj));
			}
		}
		void GiveBackRightHand(RE::Actor* a_act)
		{
			if (!a_act || !g_playerRightHand) return;
			auto* old = RE::TESForm::LookupByID(g_playerRightHand);
			auto* eq = RE::ActorEquipManager::GetSingleton();
			g_playerRightHand = 0;
			if (!old || !old->IsBoundObject() || !eq) return;
			auto* obj = static_cast<RE::TESBoundObject*>(old);
			const auto inv = a_act->GetInventoryCounts();
			if (const auto it = inv.find(obj); it != inv.end() && it->second > 0)
				eq->EquipObject(a_act, obj, nullptr, 1, nullptr, true, false, true, false);
		}
		void StoreWeapons(RE::Actor* a_act, RE::Actor* a_holder)
		{
			g_held.clear();
			g_holder = a_holder ? a_holder->GetHandle() : RE::ObjectRefHandle{};
			if (!a_act || !a_holder) { logger::warn("fights: nobody to keep the follower's weapons - he keeps them"); return; }
			EmptyHands(a_act, false);
			auto inv = a_act->GetInventory();
			for (auto& [obj, data] : inv) {
				if (!IsRealWeapon(obj) || data.first <= 0) continue;
				int left = data.first;
				if (auto* entry = data.second.get(); entry && entry->extraLists) {
					std::vector<RE::ExtraDataList*> lists;
					for (auto* xl : *entry->extraLists) if (xl) lists.push_back(xl);
					for (auto* xl : lists) {
						const int n = (std::max)(1, int(xl->GetCount()));
						a_act->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_holder);
						left -= n;
					}
				}
				if (left > 0) a_act->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_holder);
				g_held.push_back({ obj->GetFormID(), data.first });
			}
			logger::info("fights: the bookie keeps {} kinds of weapons for the follower", g_held.size());
		}
		void ReturnWeapons(RE::Actor* a_act)
		{
			auto* holder = g_holder.get().get();
			if (!a_act || !holder || g_held.empty()) { g_held.clear(); return; }
			auto inv = holder->GetInventory();
			for (const auto& h : g_held) {
				for (auto& [obj, data] : inv) {
					if (!obj || obj->GetFormID() != h.id || data.first <= 0) continue;
					int left = (std::min)(h.count, data.first);
					if (auto* entry = data.second.get(); entry && entry->extraLists) {
						std::vector<RE::ExtraDataList*> lists;
						for (auto* xl : *entry->extraLists) if (xl) lists.push_back(xl);
						for (auto* xl : lists) {
							if (left <= 0) break;
							const int n = (std::min)(left, (std::max)(1, int(xl->GetCount())));
							holder->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_act);
							left -= n;
						}
					}
					if (left > 0) holder->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_act);
				}
			}
			logger::info("fights: the follower's weapons are given back");
			g_held.clear();
			g_holder = {};
		}

		// 1.04 (his wish: "sword and shield will be good, some already have a shield"): some house fighters carried their
		// own shield into the sword ring and you could not - now a sword bout is either swords only (nobody keeps a shield)
		// or sword and shield (both get the same lent Hide Shield, taken back after). FightShieldChance (0.35): how many
		// sword bouts are sword and shield.
		bool g_shieldBout = false;   // the bout that runs now is sword and shield
		RE::TESObjectARMO* LentShield() { return RE::TESForm::LookupByID<RE::TESObjectARMO>(0x013914); }   // Skyrim.esm ArmorHideShield
		// 1.07 (his test: "can't use the shield when the fight is with shield and wooden sword"): the practice sword went
		// into "either hand" - put in again and again (every second) it could land in the left hand, where the shield is.
		// Now it always goes into the right hand (the game's RightHand equip slot).
		const RE::BGSEquipSlot* RightHand() { return RE::TESForm::LookupByID<RE::BGSEquipSlot>(0x013F42); }
		RE::TESObjectARMO* WornShield(RE::Actor* a_act, RE::ExtraDataList** a_xl = nullptr)
		{
			if (!a_act) return nullptr;
			for (auto& [obj, data] : a_act->GetInventory()) {
				auto* armo = obj ? obj->As<RE::TESObjectARMO>() : nullptr;
				auto& entry = data.second;
				if (!armo || !armo->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kShield) || !entry || !entry->extraLists) continue;
				for (auto* xl : *entry->extraLists)
					if (xl && (xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft))) { if (a_xl) *a_xl = xl; return armo; }
			}
			return nullptr;
		}
		void NoteLent(RE::Actor* a_act, RE::TESBoundObject* a_obj, bool a_lent);   // 1.07 (below, with the ring kit)
		struct Kit;                                       // 1.07b (below)
		Kit* KitOf(RE::Actor* a_act, bool a_make);
		void GiveSwords(const Bout& a_bout)
		{
			auto* sword = WoodenSword();
			if (!sword) { logger::warn("fights: no Practice Sword in the plugin - fists then"); return; }
			auto* eq = RE::ActorEquipManager::GetSingleton();
			for (int s = 0; s < 2; ++s) {
				auto* act = a_bout.act[s];
				if (!act) continue;
				act->AddObjectToContainer(sword, nullptr, 1, nullptr);
				NoteLent(act, sword, true);   // 1.07: on his kit too - a save during the bout and a load: taken back then
				if (eq) eq->EquipObject(act, sword, nullptr, 1, RightHand(), true, true);   // 1.07: the right hand, by name
				if (a_bout.shield)
					if (auto* sh = LentShield()) {
						act->AddObjectToContainer(sh, nullptr, 1, nullptr);
						NoteLent(act, sh, true);
						if (eq) eq->EquipObject(act, sh, nullptr, 1, nullptr, true, true);
					}
			}
		}
		void TakeSwords(const Bout& a_bout)
		{
			auto* sword = WoodenSword();
			if (!sword) return;
			for (int s = 0; s < 2; ++s)
				if (auto* act = a_bout.act[s]) {
					// 1.07b (his test, twice: "after the sword fight, in first person my fists stay up - I can't do anything;
					// third person is fine"): the practice sword was taken out of your hand while it was drawn - in first person
					// the game then kept the drawn pose with empty hands, and the casino's fighting lock (R is a fighting key)
					// left you no way out. Now your weapon is put away first; the sword and the shield stay noted as lent and
					// the house takes them back as you are moved out of the ring (KitTick).
					if (act->IsPlayerRef() && KitOf(act, false)) {
						act->DrawWeaponMagicHands(false);
						continue;
					}
					act->RemoveItem(sword, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
					NoteLent(act, sword, false);   // 1.07 (taken back here, not again by the kit)
					if (a_bout.shield) NoteLent(act, LentShield(), false);
					if (a_bout.shield)
						if (auto* sh = LentShield()) {
							// 1.04 (review): the lent one is the plain shield in the left hand - not a Hide Shield of his own
							// that was enchanted or improved (those carry their own data)
							RE::ExtraDataList* use = nullptr;
							auto inv = act->GetInventory();
							if (const auto it = inv.find(sh); it != inv.end() && it->second.second && it->second.second->extraLists)
								for (auto* xl : *it->second.second->extraLists)
									if (xl && (xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft)) &&
										!xl->HasType(RE::ExtraDataType::kEnchantment) && !xl->HasType(RE::ExtraDataType::kHealth)) { use = xl; break; }
							act->RemoveItem(sh, 1, RE::ITEM_REMOVE_REASON::kRemove, use, nullptr);
						}
				}
		}
		// every second while a sword bout runs: the lent shield in each left hand (sword and shield), or no shield at all
		void ShieldRule(const Bout& a_bout)
		{
			static double at = 0;
			if (!a_bout.sword || Now() - at < 1.0) return;
			at = Now();
			auto* eq = RE::ActorEquipManager::GetSingleton();
			auto* lent = LentShield();
			if (!eq) return;
			for (int s = 0; s < 2; ++s) {
				auto* act = a_bout.act[s];
				if (!act) continue;
				RE::ExtraDataList* xl = nullptr;
				auto* worn = WornShield(act, &xl);
				if (a_bout.shield) {
					if (!lent || worn == lent) continue;
					const auto inv = act->GetInventoryCounts();
					if (const auto it = inv.find(lent); it != inv.end() && it->second > 0) eq->EquipObject(act, lent, nullptr, 1, nullptr, true, true);
				} else if (worn) eq->UnequipObject(act, worn, xl, 1, nullptr, true, false, false);
			}
		}
		// ---------------------------------------------------------------- 0.1.36c: the ring kit (his question: "if the player
		// has armour he is harder to beat, and very high health from mods or potions - can we have fixed health, no more
		// than the NPC?")
		//   FightNoArmor=1    you (and your follower) fight without armour: light / heavy armour and shields come off at the
		//                     start (clothes and jewellery stay on) and go back on after the bout - put on again during the
		//                     bout, they come off again
		//   FightFairHealth   1 = your health in the ring is never more than your opponent's (his tier's health), 2 = always
		//                     the same as his (a low-level player is raised too), 0 = your own health as before. You start the
		//                     bout at full ring health. A Fortify Health potion or a mod changing it during the bout is undone
		//                     every tick (the difference is a modifier the bout keeps and takes back after - saved, so a load
		//                     in the middle of a bout gives your own health back).
		// Health potions: FightNoRegen already keeps health from coming back in a round; it now covers the rest between rounds
		// and the walk-in too (only the house's rest heal).
		struct Kit
		{
			RE::FormID              actor = 0;
			std::vector<RE::FormID> armor;            // the base objects taken off
			float                   hpDelta = 0.0f;   // the health modifier the bout added (taken back after)
			float                   dmgDelta = 0.0f;  // 1.04: the punch modifier (your Two-Handed) the bout added (taken back after)
			float                   target = 0.0f;    // the ring health (0 = no fair health)
			bool                    released = false; // the bout is over: the modifier is gone, the armour goes back on
			double                  armorAt = 0.0;    // (not saved: the last armour check)
			std::vector<RE::FormID> lent;             // 1.07: what the house lent him for the bout (its leathers, the practice
			                                          // sword, the shield) - taken back once he is up (saved: a load takes it too)
			bool                    out = false;      // 1.07b: he is out of the ring (moved out): now his own things go on
			double                  releasedAt = 0;   // 1.07b: (not saved) when the bout ended for him
		};
		std::vector<Kit> g_kits;
		Kit* KitOf(RE::Actor* a_act, bool a_make)
		{
			if (!a_act) return nullptr;
			for (auto& k : g_kits) if (k.actor == a_act->GetFormID() && !k.released) return &k;
			if (!a_make) return nullptr;
			// 1.07b (his test: fighters naked after a bout): a bout that stopped a moment ago (the bookie, a page open)
			// still had his kit waiting to be taken back - the next bout's leathers were then taken back as the old ones
			// and his own clothes put on over them. Now the waiting kit is used again: his own things stay noted.
			for (auto& k : g_kits)
				if (k.actor == a_act->GetFormID() && k.released) { k.released = false; k.armorAt = 0.0; k.out = false; return &k; }
			g_kits.push_back(Kit{ a_act->GetFormID() });
			return &g_kits.back();
		}
		// ---------------------------------------------------------------- 1.07: the house outfit (his wish, B: "fighting naked
		// against an opponent in leather doesn't feel fair" - everyone in the ring wears the same). FightHouseKit=1: at the
		// start of a bout or the brawl everyone in it - you, your follower and the house fighters - takes off his own armour
		// and gets the house's plain leathers: Leather Armor, Leather Boots, Leather Bracers (FightHouseKitHelmet=1: + the
		// Leather Helmet). No enchantments, so nobody's health changes. They are lent: taken back once he is up again, and
		// his own armour goes back on (a save made during a bout: taken back after the load too). Needs FightNoArmor=1.
		bool HouseKitOn() { return casino::IniSetting("FightHouseKit", 1.0f) >= 0.5f && casino::IniSetting("FightNoArmor", 1.0f) >= 0.5f; }
		std::vector<RE::FormID> HouseKitIds()
		{
			std::vector<RE::FormID> ids = { 0x03619E, 0x013920, 0x013921 };   // Skyrim.esm ArmorLeatherCuirass, -Boots, -Gauntlets
			if (casino::IniSetting("FightHouseKitHelmet", 0.0f) >= 0.5f) ids.push_back(0x013922);   // ArmorLeatherHelmet
			return ids;
		}
		// 1.07b (his test: naked after the bout; "the player keeps his helmet"): the house leathers push off whatever is
		// worn in their places - clothes too, not only armour - and nothing put them back. Now everything worn on the
		// body, hands, feet and head is taken off first and noted (back on after), and nobody keeps a helmet, hood or
		// circlet (FightHouseKitHelmet=1: everyone wears the same leather helmet instead).
		std::uint32_t SlotsOf(RE::TESBoundObject* a_obj)
		{
			auto* armo = a_obj ? a_obj->As<RE::TESObjectARMO>() : nullptr;
			return armo ? armo->GetSlotMask().underlying() : 0u;
		}
		std::uint32_t HouseKitSlots()
		{
			using S = RE::BGSBipedObjectForm::BipedObjectSlot;
			std::uint32_t m = std::uint32_t(S::kHead) | std::uint32_t(S::kHair) | std::uint32_t(S::kLongHair) | std::uint32_t(S::kCirclet);
			for (const auto id : HouseKitIds()) m |= SlotsOf(RE::TESForm::LookupByID<RE::TESObjectARMO>(id));
			return m;
		}
		bool PlainXl(RE::ExtraDataList* a_xl)   // not enchanted, not improved: one of the house's (or a plain one like it)
		{
			return !a_xl || (!a_xl->HasType(RE::ExtraDataType::kEnchantment) && !a_xl->HasType(RE::ExtraDataType::kHealth));
		}
		bool Lent(const Kit& a_kit, RE::TESBoundObject* a_obj)
		{
			return a_obj && std::find(a_kit.lent.begin(), a_kit.lent.end(), a_obj->GetFormID()) != a_kit.lent.end();
		}
		bool WornPlain(RE::Actor* a_act, RE::TESBoundObject* a_obj)
		{
			if (!a_act || !a_obj) return false;
			auto inv = a_act->GetInventory();
			const auto it = inv.find(a_obj);
			if (it == inv.end() || !it->second.second || !it->second.second->extraLists) return false;
			for (auto* xl : *it->second.second->extraLists)
				if (xl && (xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft)) && PlainXl(xl)) return true;
			return false;
		}
		// one plain piece taken back (never an enchanted or improved one of his own)
		void TakeOne(RE::Actor* a_act, RE::TESBoundObject* a_obj)
		{
			if (!a_act || !a_obj) return;
			auto inv = a_act->GetInventory();
			const auto it = inv.find(a_obj);
			if (it == inv.end() || it->second.first <= 0) return;   // (sold or dropped meanwhile)
			RE::ExtraDataList* use = nullptr;
			int special = 0;
			if (auto& entry = it->second.second; entry && entry->extraLists)
				for (auto* xl : *entry->extraLists) {
					if (!xl) continue;
					if (!PlainXl(xl)) special += (std::max)(1, int(xl->GetCount()));
					else if (!use || xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft)) use = xl;
				}
			if (it->second.first - special <= 0) return;   // only his own special ones are left
			a_act->RemoveItem(a_obj, 1, RE::ITEM_REMOVE_REASON::kRemove, use, nullptr);
		}
		void LendHouseKit(RE::Actor* a_act, Kit& a_kit)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!a_act || !eq || !HouseKitOn()) return;
			int n = 0;
			for (const auto id : HouseKitIds()) {
				auto* obj = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
				if (!obj) continue;
				if (!Lent(a_kit, obj)) {   // 1.07b: (a kit used again still has it)
					a_act->AddObjectToContainer(obj, nullptr, 1, nullptr);
					a_kit.lent.push_back(id);
				}
				eq->EquipObject(a_act, obj, nullptr, 1, nullptr, true, false, false, false);
				++n;
			}
			logger::info("fights: {} wears the house's leathers ({} pieces lent)", a_act->IsPlayerRef() ? std::string("you") : std::string(a_act->GetDisplayFullName()), n);
		}
		void TakeBackLent(RE::Actor* a_act, Kit& a_kit)
		{
			for (const auto id : a_kit.lent) TakeOne(a_act, RE::TESForm::LookupByID<RE::TESBoundObject>(id));
			if (!a_kit.lent.empty()) logger::info("fights: the house takes back what it lent {} ({} pieces)", a_act && a_act->IsPlayerRef() ? std::string("you") : std::string(a_act ? a_act->GetDisplayFullName() : "?"), a_kit.lent.size());
			a_kit.lent.clear();
		}
		void NoteLent(RE::Actor* a_act, RE::TESBoundObject* a_obj, bool a_lent)
		{
			Kit* k = a_obj ? KitOf(a_act, false) : nullptr;
			if (!k) return;
			if (a_lent) k->lent.push_back(a_obj->GetFormID());
			else if (const auto it = std::find(k->lent.begin(), k->lent.end(), a_obj->GetFormID()); it != k->lent.end()) k->lent.erase(it);
		}
		bool IsRingArmor(RE::TESBoundObject* a_obj)
		{
			auto* armo = a_obj ? a_obj->As<RE::TESObjectARMO>() : nullptr;
			if (armo && g_shieldBout && armo == LentShield()) return false;   // 1.04: the lent shield stays on
			return armo && (armo->IsLightArmor() || armo->IsHeavyArmor() || armo->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kShield));
		}
		int StripArmor(RE::Actor* a_act, Kit& a_kit)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!a_act || !eq || casino::IniSetting("FightNoArmor", 1.0f) < 0.5f) return 0;
			int n = 0;
			const std::uint32_t kitSlots = HouseKitOn() ? HouseKitSlots() : 0u;   // 1.07b
			for (auto& [obj, data] : a_act->GetInventory()) {
				auto& entry = data.second;
				const bool inKitSlot = kitSlots && (SlotsOf(obj) & kitSlots) && !(g_shieldBout && obj == LentShield());
				if ((!IsRingArmor(obj) && !inKitSlot) || !entry || !entry->extraLists) continue;
				for (auto* xl : *entry->extraLists) {
					if (!xl || !(xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft))) continue;
					if (Lent(a_kit, obj) && PlainXl(xl)) continue;   // 1.07: the house's leathers stay on
					eq->UnequipObject(a_act, obj, xl, 1, nullptr, true, false, false);
					if (std::find(a_kit.armor.begin(), a_kit.armor.end(), obj->GetFormID()) == a_kit.armor.end()) a_kit.armor.push_back(obj->GetFormID());
					++n;
				}
			}
			return n;
		}
		void DressBack(RE::Actor* a_act, const Kit& a_kit)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!a_act || !eq || a_kit.armor.empty()) return;
			auto inv = a_act->GetInventory();
			for (const auto id : a_kit.armor) {
				auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
				const auto it = obj ? inv.find(obj) : inv.end();
				if (it == inv.end() || it->second.first <= 0) continue;   // (sold or dropped meanwhile)
				RE::ExtraDataList* use = nullptr;                          // (an enchanted or improved piece: its own data)
				if (auto& entry = it->second.second; entry && entry->extraLists)
					for (auto* xl : *entry->extraLists)
						if (xl && !xl->HasType(RE::ExtraDataType::kWorn) && !xl->HasType(RE::ExtraDataType::kWornLeft)) { use = xl; break; }
				eq->EquipObject(a_act, obj, use, 1, nullptr, true, false, false, false);
			}
			logger::info("fights: {} armour pieces back on", a_kit.armor.size());
		}
		// the ring health: keep the max health at the target (or under it), whatever a potion or a mod does meanwhile
		void HoldFairHealth(RE::Actor* a_act, Kit& a_kit)
		{
			auto* av = a_act ? a_act->AsActorValueOwner() : nullptr;
			if (!av || a_kit.target <= 0.0f || a_kit.released) return;
			const float max = MaxHealthOf(a_act);
			const float own = max - a_kit.hpDelta;   // what his max would be without the bout's modifier
			const float want = casino::IniSetting("FightFairHealth", 1.0f) > 1.5f ? a_kit.target : (std::min)(own, a_kit.target);
			const float diff = want - max;
			if (std::abs(diff) < 0.5f) return;
			av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealth, diff);
			a_kit.hpDelta += diff;
		}
		// the start of a bout / the brawl: armour off, ring health, full health. a_target = the opponent's max health.
		void KitUp(RE::Actor* a_act, float a_target, bool a_isPlayer)
		{
			Kit* k = KitOf(a_act, true);
			if (!k) return;
			const int off = StripArmor(a_act, *k);
			LendHouseKit(a_act, *k);   // 1.07
			const float mode = casino::IniSetting("FightFairHealth", 1.0f);
			if (mode > 0.5f && a_target > 1.0f) {
				const float before = MaxHealthOf(a_act) - k->hpDelta;
				k->target = a_target;
				HoldFairHealth(a_act, *k);
				HealUp(a_act, MaxHealthOf(a_act));
				logger::info("fights: ring health {:.0f} (own {:.0f}, opponent {:.0f})", MaxHealthOf(a_act), before, a_target);
			}
			if (a_isPlayer) {
				std::string msg;
				if (HouseKitOn()) msg = off > 0 ? "Ring rules: everyone wears the house leathers. Your own gear waits on the bench." : "Ring rules: everyone wears the house leathers.";   // 1.07
				else if (off > 0) msg = "No armour in the ring - the house keeps it on the bench for you.";
				if (k->target > 0.0f) msg += std::format("{}Ring rules: your health is {:.0f} for this bout.", msg.empty() ? "" : " ", MaxHealthOf(a_act));
				if (!msg.empty()) casino::ShowHud(msg);
			}
		}
		// 1.04 (player review: "never won a fight myself"; his rule: "Skyrim has the skills - follow them"): in a fist
		// bout your punches follow your Two-Handed skill (vanilla bare hands follow no skill) - 15: x0.86 (a Novice is
		// x0.9), 50: x1.0, 100: x1.2 (a Champion) - from the same base as your opponent's (the races' bare-hand damage
		// evened out). In a sword bout One-Handed already counts by itself (Skyrim's own weapon damage), the swords are the
		// same practice swords. FightSkillPower=0: off.
		void FistPower(RE::Actor* a_act, RE::Actor* a_foe)
		{
			Kit* k = KitOf(a_act, false);
			auto* av = a_act ? a_act->AsActorValueOwner() : nullptr;
			if (!k || !av || casino::IniSetting("FightSkillPower", 1.0f) < 0.5f) return;
			const float skill = std::clamp(av->GetActorValue(RE::ActorValue::kTwoHanded), 0.0f, 100.0f);
			float want = 0.8f + skill / 250.0f;
			auto bare = [](RE::Actor* a) { auto* r = a ? a->GetRace() : nullptr; return r ? r->data.unarmedDamage : 0.0f; };
			const float mine = bare(a_act), theirs = bare(a_foe);
			if (mine > 0.5f && theirs > 0.5f) want *= std::clamp(theirs / mine, 0.5f, 2.0f);
			const float diff = want - av->GetActorValue(RE::ActorValue::kAttackDamageMult);
			av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kAttackDamageMult, diff);
			k->dmgDelta += diff;
			logger::info("fights: your punches x{:.2f} (Two-Handed {:.0f}, bare hands {:.1f} vs {:.1f})", want, skill, mine, theirs);
		}
		// during the bout (every tick): armour put on again comes off again; the ring health is held
		void KitHold(RE::Actor* a_act, bool a_isPlayer)
		{
			Kit* k = KitOf(a_act, false);
			if (!k) return;
			HoldFairHealth(a_act, *k);
			if (Now() - k->armorAt < 1.0) return;   // (once a second: an unequip is queued, it needs a moment)
			k->armorAt = Now();
			if (StripArmor(a_act, *k) > 0 && a_isPlayer) casino::ShowHud(HouseKitOn() ? "Only the house leathers in the ring." : "No armour in the ring.");
			// 1.07: a house piece he took off (or one an NPC swapped for his own) goes back on
			if (auto* eq = RE::ActorEquipManager::GetSingleton())
				for (const auto id : k->lent) {
					auto* armo = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
					if (!armo || armo->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kShield) || WornPlain(a_act, armo)) continue;
					const auto inv = a_act->GetInventoryCounts();
					if (const auto it = inv.find(armo); it != inv.end() && it->second > 0) eq->EquipObject(a_act, armo, nullptr, 1, nullptr, true, false, false, false);
				}
		}
		void KitHoldAll()   // 1.07: every kit of the bout or the brawl (the house fighters have one now too)
		{
			for (std::size_t i = 0; i < g_kits.size(); ++i) {
				if (g_kits[i].released) continue;
				auto* act = RE::TESForm::LookupByID<RE::Actor>(g_kits[i].actor);
				if (act && !act->IsDead()) KitHold(act, act->IsPlayerRef());
			}
		}
		// the end: the health modifier goes at once; the armour goes back on once he is on his feet (KitTick)
		void KitDown(RE::Actor* a_act)
		{
			Kit* k = KitOf(a_act, false);
			if (!k) return;
			if (std::abs(k->hpDelta) > 0.01f)
				if (auto* av = a_act->AsActorValueOwner()) av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealth, -k->hpDelta);
			k->hpDelta = 0.0f;
			if (std::abs(k->dmgDelta) > 0.0001f)
				if (auto* av = a_act->AsActorValueOwner()) av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kAttackDamageMult, -k->dmgDelta);
			k->dmgDelta = 0.0f;
			k->released = true;
			k->out = false;          // 1.07b: dressed once he is moved out of the ring (KitOut), not in front of the crowd
			k->releasedAt = Now();
		}
		// 1.07b (his test: "you change your outfit in the arena before you are moved back - change it as you are taken
		// out"): the swap waits until he is moved out of the ring (SendHome / the brawl's way out), at most FightDressMaxWait
		// (30) s
		void KitOut(RE::Actor* a_act)
		{
			if (!a_act) return;
			for (auto& k : g_kits) if (k.actor == a_act->GetFormID() && k.released) k.out = true;
		}
		std::map<RE::FormID, double> g_dressedAt;   // 1.07b: when his own things went back on (NakedCheck waits after it)
		void KitTick()
		{
			for (auto it = g_kits.begin(); it != g_kits.end();) {
				auto* act = RE::TESForm::LookupByID<RE::Actor>(it->actor);
				if (!it->released) { ++it; continue; }
				auto* st = act ? act->AsActorState() : nullptr;
				if (act && st && st->IsBleedingOut()) { ++it; continue; }   // (still down: dressed once he stands)
				// 1.07b (his test: house fighters naked after a bout you left): the swap was done while their room was
				// unloading and the clothes never went on - now it waits until he is in a loaded room again
				if (act && !act->IsDead() && !act->IsPlayerRef() && !act->Is3DLoaded()) { ++it; continue; }
				if (act && !it->out && Now() - it->releasedAt < casino::IniSetting("FightDressMaxWait", 30.0f)) { ++it; continue; }   // 1.07b: still in the ring
				if (act && !act->IsDead()) {
					TakeBackLent(act, *it);   // 1.07: the house's leathers (sword, shield) back first
					DressBack(act, *it);
					g_dressedAt[act->GetFormID()] = Now();   // 1.07b
					if (act->IsPlayerRef()) g_playerDressedAt = Now();   // 1.07: PlayerFlagTick waits a few seconds after this
				}
				it = g_kits.erase(it);
			}
		}
		// 1.07b: a house fighter with nothing on his body (an old save from 1.07 test builds, or anything else that
		// undressed him) - outside a bout and with no kit waiting, his own outfit goes on again. Every 5 s, loaded ones only.
		void NakedCheck()
		{
			static double at = 0;
			static std::array<double, kCount> tried{};   // (an outfit with no body piece: tried once a minute at most)
			if (Now() - at < 5.0) return;
			at = Now();
			for (int i = 0; i < kCount; ++i) {
				auto* act = Body(i);
				if (!act || act->IsDead() || !act->Is3DLoaded() || (tried[i] > 0 && Now() - tried[i] < 60.0)) continue;
				bool kit = false;
				for (const auto& k : g_kits) if (k.actor == act->GetFormID()) kit = true;
				if (kit || act->GetWornArmor(RE::BGSBipedObjectForm::BipedObjectSlot::kBody)) continue;
				if (const auto d = g_dressedAt.find(act->GetFormID()); d != g_dressedAt.end() && Now() - d->second < 15.0) continue;   // (his clothes are still going on)
				auto* npc = act->GetActorBase();
				if (!npc || !npc->defaultOutfit) continue;
				tried[i] = Now();
				act->AddWornOutfit(npc->defaultOutfit, true);
				logger::info("fights: {} had nothing on - his own outfit on again", NameOf(i));
			}
		}
		void KitAllDown()   // a load / a new game / a bout that is gone: every modifier taken back, the armour goes back on
		{
			for (auto& k : g_kits) {
				if (k.released) continue;
				auto* act = RE::TESForm::LookupByID<RE::Actor>(k.actor);
				if (act && std::abs(k.hpDelta) > 0.01f)
					if (auto* av = act->AsActorValueOwner()) av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealth, -k.hpDelta);
				k.hpDelta = 0.0f;
				if (act && std::abs(k.dmgDelta) > 0.0001f)
					if (auto* av = act->AsActorValueOwner()) av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kAttackDamageMult, -k.dmgDelta);
				k.dmgDelta = 0.0f;
				k.released = true;
				k.out = true;   // 1.07b: (no bout any more: nothing to wait for)
			}
		}

		// at the start: hands empty / weapons kept (you, your follower)
		void GearUp(const Bout& a_bout)
		{
			for (int s = 0; s < 2; ++s) {
				const int idx = s == 0 ? a_bout.a : a_bout.b;
				if (idx == kYou) EmptyHands(a_bout.act[s], true);
				else if (idx == kFollower) StoreWeapons(a_bout.act[s], BookieOf(a_bout.where));
			}
			if (a_bout.sword) GiveSwords(a_bout);
		}
		// at the end: the swords back, your weapon in your hand again, your follower's weapons back
		void GearDown(const Bout& a_bout)
		{
			if (a_bout.sword) TakeSwords(a_bout);
			g_shieldBout = false;   // 1.04
			for (int s = 0; s < 2; ++s) {
				const int idx = s == 0 ? a_bout.a : a_bout.b;
				if (idx == kYou) GiveBackRightHand(a_bout.act[s]);
				else if (idx == kFollower) ReturnWeapons(a_bout.act[s]);
				KitDown(a_bout.act[s]);   // 0.1.36c: own health back, armour back on once up (1.07: the house fighters too - no kit, nothing)
			}
		}
		// while the bout runs (every 0.2 s): you hold only the practice sword (sword bout) or nothing; you and your
		// follower have no magicka (no spells in the ring)
		void HandsRule(const Bout& a_bout)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			auto* sword = WoodenSword();
			ShieldRule(a_bout);   // 1.04
			for (int s = 0; s < 2; ++s) {
				const int idx = s == 0 ? a_bout.a : a_bout.b;
				auto*     act = a_bout.act[s];
				if (!act || idx >= 0) continue;
				KitHold(act, idx == kYou);   // 0.1.36c: no armour, the ring health
				if (casino::IniSetting("FightNoMagic", 1.0f) > 0.5f)
					if (auto* av = act->AsActorValueOwner()) {
						const float m = av->GetActorValue(RE::ActorValue::kMagicka);
						if (m > 0.5f) av->DamageActorValue(RE::ActorValue::kMagicka, m);
					}
				static double handsAt = 0;   // (the hands: once a second - an equip is queued, it needs a moment)
				if (idx != kYou || !eq || Now() - handsAt < 1.0) continue;
				handsAt = Now();
				bool told = false;
				for (const bool left : { false, true }) {
					auto* obj = act->GetEquippedObject(left);
					if (!IsRealWeapon(obj) || (a_bout.sword && !left && obj == sword)) continue;
					eq->UnequipObject(act, static_cast<RE::TESBoundObject*>(obj));
					if (!told) { casino::ShowHud(a_bout.sword ? "Only the practice sword in the ring." : "Fists only in the ring."); told = true; }
				}
				if (a_bout.sword && sword && act->GetEquippedObject(false) != sword) {
					const auto inv = act->GetInventoryCounts();
					if (const auto it = inv.find(sword); it != inv.end() && it->second > 0) eq->EquipObject(act, sword, nullptr, 1, RightHand(), true, true);
				}
				// 1.07: what is in your hands, in the log once each time it changes (his shield test)
				if (a_bout.sword) {
					static std::string last;
					auto* r = act->GetEquippedObject(false);
					auto* l = act->GetEquippedObject(true);
					RE::ExtraDataList* xl = nullptr;
					auto* shw = WornShield(act, &xl);
					const std::string now = std::format("right {}, left {}, shield {}", r ? r->GetName() : "nothing", l ? l->GetName() : "nothing", shw ? shw->GetName() : "none");
					if (now != last) { last = now; logger::info("fights: your hands: {}", now); }
				}
			}
		}

		// ---------------------------------------------------------------- 0.1.41: a house fighter against YOU
		// (his test: "in the sword fight my opponent did nothing - she just moved and did not attack back; NPC vs NPC they
		// do"). The log: she was in combat and hostile all bout long, 55-340 from you, and your health never moved. Each step
		// below writes to the log, so the next test shows which one was needed:
		//   - at the start her old combat is dropped (the background bout she was in a moment before may have left its
		//     target behind)
		//   - her aggression is FightFoeAggression (1 = aggressive) for the bout: the builder makes the fighters unaggressive
		//     (0) so they leave the crowd alone; it goes back after (never above 1: she must not go for the guests)
		//   - every second: are YOU her combat target? if not, she is put back on you
		//   - FightForceAttack=1: within reach, you have not lost health for FightIdleAttackSeconds (3) and she is not
		//     swinging already - she swings (the game's own attack, "attackStart": real hits, blocks work)
		// The same for the fists and the swords, the Arena's matches and the tournament (they all run TickBout), and for
		// the men who pick you in the Arena Brawl (FoeSwing).
		struct FoeWatch { double lastHurt = 0, swingAt = 0, checkAt = 0; float lastHp = -1.0f, aggr = -1.0f; int swings = 0, retargets = 0; };
		FoeWatch g_foe[2];
		bool FacesYou(const Bout& a_b, int a_s)
		{
			const int idx = a_s == 0 ? a_b.a : a_b.b, other = a_s == 0 ? a_b.b : a_b.a;
			return idx >= 0 && other == kYou && a_b.act[a_s];
		}
		void FoeStart(const Bout& a_b)
		{
			for (int s = 0; s < 2; ++s) {
				g_foe[s] = {};
				if (!FacesYou(a_b, s)) continue;
				auto* act = a_b.act[s];
				if (act->IsInCombat()) act->StopCombat();
				const float want = casino::IniSetting("FightFoeAggression", 1.0f);
				if (auto* av = act->AsActorValueOwner(); av && want >= 0.0f) {
					g_foe[s].aggr = av->GetActorValue(RE::ActorValue::kAggression);
					av->SetActorValue(RE::ActorValue::kAggression, std::clamp(want, 0.0f, 1.0f));
				}
				logger::info("fights: {} faces you - old combat dropped, aggression {:.0f} -> {:.0f}", act->GetDisplayFullName(), g_foe[s].aggr, std::clamp(want, 0.0f, 1.0f));
			}
		}
		void FoeBell(const Bout& a_b)   // a round starts: the clock of "she has not hit you" starts again
		{
			const double now = Now();
			for (int s = 0; s < 2; ++s) {
				g_foe[s].lastHurt = now;
				g_foe[s].lastHp = -1.0f;
				g_foe[s].swingAt = now + 1.0;
				g_foe[s].checkAt = now + 0.8;
			}
			(void)a_b;
		}
		void FoeEnd(const Bout& a_b)
		{
			for (int s = 0; s < 2; ++s) {
				auto* act = a_b.act[s];
				if (act && g_foe[s].aggr >= 0.0f)
					if (auto* av = act->AsActorValueOwner()) av->SetActorValue(RE::ActorValue::kAggression, g_foe[s].aggr);
				if (act && FacesYou(a_b, s))
					logger::info("fights: {} against you - put back on you {} times, made to swing {} times", act->GetDisplayFullName(), g_foe[s].retargets, g_foe[s].swings);
				g_foe[s] = {};
			}
		}
		// she swings at a_target if she is close, facing him and not swinging already. true = she swung.
		bool FoeSwing(RE::Actor* a_me, RE::Actor* a_target, bool a_sword)
		{
			if (!a_me || !a_target || a_me->IsDead()) return false;
			auto* st = a_me->AsActorState();
			if (!st || st->IsBleedingOut() || a_me->IsAttacking()) return false;
			const auto p = a_me->GetPosition(), q = a_target->GetPosition();
			const float d = std::hypot(q.x - p.x, q.y - p.y);
			if (d > (a_sword ? casino::IniSetting("FightSwordReach", 190.0f) : casino::IniSetting("FightFistReach", 140.0f))) return false;
			if (!st->IsWeaponDrawn()) { a_me->DrawWeaponMagicHands(true); return false; }   // (the next try swings)
			if (std::fabs(a_me->GetHeadingAngle(q, false)) > 40.0f) a_me->SetHeading(std::atan2(q.x - p.x, q.y - p.y));
			return a_me->NotifyAnimationGraph("attackStart");
		}
		void FoeTick(const Bout& a_b)
		{
			auto* player = PlayerActor();
			if (!player) return;
			const double now = Now();
			const float  php = HealthOf(player);
			for (int s = 0; s < 2; ++s) {
				if (!FacesYou(a_b, s)) continue;
				auto& w = g_foe[s];
				auto* me = a_b.act[s];
				if (w.lastHp >= 0.0f && php < w.lastHp - 0.5f) w.lastHurt = now;   // she hit you
				w.lastHp = php;
				if (now >= w.checkAt) {   // are you her target?
					w.checkAt = now + 1.0;
					auto cur = me->GetActorRuntimeData().currentCombatTarget.get();
					if (!me->IsInCombat() || cur.get() != player) {
						const char* was = cur ? cur->GetDisplayFullName() : nullptr;
						logger::info("fights: {} was after {} - back on you", me->GetDisplayFullName(), was && *was ? was : "nobody");
						if (me->IsInCombat()) me->StopCombat();
						me->StartCombat(player);
						++w.retargets;
					}
				}
				if (casino::IniSetting("FightForceAttack", 1.0f) < 0.5f || now < w.swingAt) continue;
				if (now - w.lastHurt < casino::IniSetting("FightIdleAttackSeconds", 3.0f)) continue;
				if (FoeSwing(me, player, a_b.sword)) {
					if (++w.swings <= 3) logger::info("fights: {} had not hit you for {:.0f} s - she swings", me->GetDisplayFullName(), now - w.lastHurt);
					w.swingAt = now + 1.1 + RandUnit() * 1.2;
				} else w.swingAt = now + 0.4;
			}
		}

		// ---------------------------------------------------------------- 0.1.42: the knockdown
		// (his test: "when you get knocked down you still stand and can move"): the bout ends at FightEndHealth /
		// FightPlayerEndHealth (10%) before anyone really falls, so the loser of a knockout is put down: the game's own
		// bleed-out animation for FightKnockdownSeconds (4), you without movement and fighting meanwhile (main.cpp holds
		// them, as before the bell). A man already down for real (the game's bleed-out) is left alone. FightKnockdown=0: off.
		struct KoDown { RE::ActorHandle who; double until = 0; };
		std::vector<KoDown> g_kos;
		double              g_youDownUntil = 0;
		// 1.07b (his test: stuck with the hands up as if blocking after a sword-and-shield bout): the shield goes back to the
		// house while you still hold the block - let it go, so the game does not keep you in it
		void LetGoBlock(RE::Actor* a_act)
		{
			auto* st = a_act ? a_act->AsActorState() : nullptr;
			if (!st || !(st->actorState2.wantBlocking || a_act->IsBlocking())) return;
			st->actorState2.wantBlocking = 0;
			a_act->NotifyAnimationGraph("blockStop");
			logger::info("fights: {} let go of the block", a_act->IsPlayerRef() ? std::string("you") : std::string(a_act->GetDisplayFullName()));
		}
		void KnockDown(RE::Actor* a_act, bool a_you)
		{
			if (!a_act || casino::IniSetting("FightKnockdown", 1.0f) < 0.5f) return;
			if (auto* st = a_act->AsActorState(); st && st->IsBleedingOut()) return;
			const double until = Now() + std::clamp(casino::IniSetting("FightKnockdownSeconds", 4.0f), 1.0f, 15.0f);
			a_act->NotifyAnimationGraph("BleedOutStart");
			g_kos.push_back({ a_act->GetHandle(), until });
			if (a_you) g_youDownUntil = until;
			logger::info("fights: {} goes down", a_you ? std::string("you") : std::string(a_act->GetDisplayFullName()));
		}
		void KoTick()
		{
			const double now = Now();
			for (auto it = g_kos.begin(); it != g_kos.end();) {
				if (now < it->until) { ++it; continue; }
				if (auto a = it->who.get(); a && !a->IsDead()) { a->NotifyAnimationGraph("BleedOutStop"); LetGoBlock(a.get()); }   // 1.07b
				it = g_kos.erase(it);
			}
		}

		// ---------------------------------------------------------------- the bookie's card
		// 0.1.21d: is he really sitting (furniture), not just standing at his idle marker?
		bool SeatedActor(RE::Actor* a_act)   // 0.1.25: any actor (your follower too)
		{
			auto furn = a_act ? a_act->GetOccupiedFurniture().get() : RE::NiPointer<RE::TESObjectREFR>{};
			auto* base = furn ? furn->GetBaseObject() : nullptr;
			return base && base->GetFormType() == RE::FormType::Furniture;
		}
		bool Seated(int a_index)
		{
			auto* body = Body(a_index);
			if (!body) return false;
			auto furn = body->GetOccupiedFurniture().get();
			auto* base = furn ? furn->GetBaseObject() : nullptr;
			return base && base->GetFormType() == RE::FormType::Furniture;
		}
		bool Eligible(int a_index, bool a_sword)
		{
			if (a_index < 0 || a_index >= kCount) return false;
			if (kFighterSword[a_index] != a_sword) return false;   // 0.1.21: a man fights the way he was made for
			// the two in the ring now cannot be on the next card as well
			if (g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring)
				if (a_index == g_bout.a || a_index == g_bout.b) return false;
			if (BrawlRunning())   // 0.1.26: the four in the brawl
				for (const int x : g_br.e) if (x == a_index) return false;
			// 0.1.21c: a man sitting on a bench is not put on the card (moving a seated actor is unsafe) - another is chosen.
			// 0.1.21d: only real furniture (a bench, a chair) counts - his own idle marker at his spot does not
			return Body(a_index) && !Seated(a_index);
		}
		// one of a_pool, close to a_rating: a random pick among the a_near closest (0.1.21c: fair cards)
		int NearRating(const std::vector<int>& a_pool, double a_rating, int a_near)
		{
			std::vector<int> sorted = a_pool;
			std::sort(sorted.begin(), sorted.end(), [a_rating](int x, int y) { return std::abs(g_roster[x].rating - a_rating) < std::abs(g_roster[y].rating - a_rating); });
			const int n = (std::min)(a_near, int(sorted.size()));
			return sorted[RandInt(0, n - 1)];
		}
		// two fighters for the next bout, both of the ring the bookie stands at. 0.1.21c: the second man is one of the 3
		// closest in rating to the first (so a Novice rarely meets a Champion); your own opponent is one of the 3 closest
		// to YOUR rating, so you start against Novices and work up.
		// 0.1.25: a_who = 0 two house fighters, kYou you against one, kFollower your follower against one; a_where = the
		// Fight Club ring (kFistRing / kSwordRing; the Arena's cards come from the tournament)
		Card MakeCard(int a_who, int a_where)
		{
			Card c;
			c.where = a_where == kSwordRing ? kSwordRing : kFistRing;
			c.playerIn = a_who < 0;
			c.sword = c.where == kSwordRing;   // 0.1.24: at the sword bookie your own bout is a sword bout (a practice sword is lent)
			c.shield = c.sword && RandUnit() < std::clamp(casino::IniSetting("FightShieldChance", 0.35f), 0.0f, 1.0f);   // 1.04
			std::vector<int> pool;
			for (int i = 0; i < kCount; ++i) if (Eligible(i, c.sword)) pool.push_back(i);
			if (pool.size() < (c.playerIn ? 1u : 2u)) return c;
			if (c.playerIn) {
				c.a = a_who;   // your side is always side A
				c.b = NearRating(pool, RatingOf(a_who), 3);
			} else {
				c.a = pool[RandInt(0, int(pool.size()) - 1)];
				std::vector<int> rest;
				for (const int i : pool) if (i != c.a) rest.push_back(i);
				c.b = NearRating(rest, g_roster[c.a].rating, 3);
				if (RandInt(0, 1)) std::swap(c.a, c.b);   // the stronger man is not always on the left
			}
			c.valid = true;
			return c;
		}

		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}

		// 0.1.30f (his rule: "you fight for free and win free money" - no more): your own bout (or your follower's) costs an
		// entry, FightFee1..4 by the opponent's tier; a win pays the purse, FightPurse1..4 (1.04, his wish "prize money by rank":
		// entry 50/100/200/500, the purse three times the entry - was 25-200 and twice)
		int FightFee(int a_opponent)
		{
			if (a_opponent < 0 || a_opponent >= kCount) return 0;
			static constexpr float kFee[4] = { 50.0f, 100.0f, 200.0f, 500.0f };
			const int t = kFighterTier[a_opponent];
			return (std::max)(0, int(casino::IniSetting(("FightFee" + std::to_string(t + 1)).c_str(), kFee[t])));
		}
		int FightPurse(int a_opponent)
		{
			if (a_opponent < 0 || a_opponent >= kCount) return 0;
			static constexpr float kPurse[4] = { 150.0f, 300.0f, 600.0f, 1500.0f };
			const int t = kFighterTier[a_opponent];
			return (std::max)(0, int(casino::IniSetting(("FightPurse" + std::to_string(t + 1)).c_str(), kPurse[t])));
		}
		// 0.1.25: the most you may put on one fight: the ini cap and your membership's limit
		// 0.1.31 (his plan): the fight cap of your level (Bronze 50, Silver 500, Gold 1000, Platinum 2000); on yourself or your
		// follower (a bout or the brawl you fight in) FightSelfMaxBet at most - you can't buy your own result
		int MaxBetNow(bool a_onSelf = false)
		{
			// 1.06 (his numbers: "max betting 1000 on other fights", "betting maximum to yourself to 500" - the same everywhere:
			// Fight Club, Arena, Brawl, tournaments; the Pit's shows use the same 1000)
			int cap = (std::min)(int(casino::IniSetting("FightMaxBet", 1000.0f)), casino::members::FightMax());
			if (a_onSelf) cap = (std::min)(cap, int(casino::IniSetting("FightSelfMaxBet", 500.0f)));
			return cap;
		}

		std::string PageJson()
		{
			const Card c = g_card;
			double     p0 = 0.5;
			if (c.valid) p0 = WinChance(RatingOf(c.a), RatingOf(c.b));
			const double o0 = Odds(p0), o1 = Odds(1.0 - p0);
			int          w0 = 0, l0 = 0, w1 = 0, l1 = 0;
			RecordOf(c.valid ? c.a : -1, w0, l0);
			RecordOf(c.valid ? c.b : -1, w1, l1);
			const int maxBet = MaxBetNow((c.valid && c.a < 0) || (g_ring == 3 && YouInBrawl() >= 0));
			std::string champF = "nobody yet", champS = "nobody yet";
			if (g_champFist >= 0 && (g_champFist < kCount || g_champFist == kChampYou)) champF = NameOf(g_champFist);
			if (g_champSword >= 0 && (g_champSword < kCount || g_champSword == kChampYou)) champS = NameOf(g_champSword);
			const char* busy = BrawlRunning() ? "The brawl is on. Watch it, then come back." :
			                   g_bout.phase == Phase::None || g_bout.phase == Phase::Over || g_bout.quiet ? "" : "A fight is on. Watch it, then come back.";
			// 0.1.25: your followers (buttons at the Fight Club), the side you may bet on, the tournament box (Arena)
			std::string fol;
			if (g_ring != 3)
				for (auto* f : FollowersHere()) {
					const char* nm = f->GetDisplayFullName();
					fol += std::format(R"({}"{}")", fol.empty() ? "" : ",", Esc(nm && *nm ? nm : "Follower"));
				}
			const int only = c.valid && c.a < 0 ? 0 : -1;
			// 0.1.39 (his test: "You - Fists" at the sword bookie): you and your follower fight with what the ring takes
			const auto styleOf = [&c](int a_i) {
				std::string st = a_i < 0 || a_i >= kCount ? std::string(c.sword ? "Practice sword" : "Fists") : StyleTier(a_i);
				if (c.shield) { const auto at = st.find("word"); if (at != std::string::npos) st.insert(at + 4, " and shield"); }   // 1.04
				return st; };
			return std::format(
				R"({{"mode":{},"ring":{},"only":{},"fol":[{}],"t":{},"br":{},)"
				R"("gold":{},"maxbet":{},"stakes":[10,50,100,500],"bet":[{},{}],"busy":"{}","msg":"{}",)"
				R"("a":{{"n":"{}","r":{},"w":{},"l":{},"o":{:.2f},"s":"{}","f":{}}},)"
				R"("b":{{"n":"{}","r":{},"w":{},"l":{},"o":{:.2f},"s":"{}","f":{}}},)"
				R"("champ":{{"f":"{}","s":"{}"}}}})",
				g_pageMode, g_ring, only, fol, g_ring == 3 ? TourneyJson() : std::string("null"), g_ring == 3 ? BrawlJson() : std::string("null"),
				casino::Gold(), maxBet, g_bout.stake[0], g_bout.stake[1], busy, Esc(g_msg),
				c.valid ? Esc(NameOf(c.a)) : "?", int(RatingOf(c.valid ? c.a : -1)), w0, l0, o0, styleOf(c.valid ? c.a : -1), StreakOf(c.valid ? c.a : -99),
				c.valid ? Esc(NameOf(c.b)) : "?", int(RatingOf(c.valid ? c.b : -1)), w1, l1, o1, styleOf(c.valid ? c.b : -1), StreakOf(c.valid ? c.b : -99),
				Esc(champF), Esc(champS));
		}

		// 0.1.24: bets placed on a card that is replaced (another bookie, "Fight myself") go back to you - before, they
		// stayed and were paid on the NEW pair
		void RefundOpenBets(const char* a_why)
		{
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) return;   // a running bout keeps its bets
			const int back = g_bout.stake[0] + g_bout.stake[1];
			g_bout.stake[0] = g_bout.stake[1] = 0;
			g_bout.odds[0] = g_bout.odds[1] = 0.0;
			if (back <= 0) return;
			casino::AddGold(back);
			g_msg = std::format("{}: your {} gold back.", a_why, back);
			casino::ShowHud(g_msg);
		}

		void Refresh()
		{
			if (g_pageOpen) casino::FightPage(PageJson(), true);
		}
		void OpenPage(int a_ring)   // a_ring: 1 = the fist bookie, 2 = the sword bookie (0 = keep the card as it is)
		{
			if (!casino::FightPageReady()) { casino::ShowHud("The bookie's odds board is not working (Magelight UI 1.9+)."); return; }
			if (!casino::members::CanPlay(1, true)) return;   // 0.1.25: members only
			if (a_ring == 3) { OpenArena(); return; }         // 0.1.25: the tournament bookie
			// 0.1.24: the same bookie keeps his card while you have money on it (no new pair under your bet)
			const int  where = a_ring == 2 ? kSwordRing : kFistRing;
			const bool keep = a_ring && g_card.valid && !g_card.tourney && g_card.where == where && g_bout.stake[0] + g_bout.stake[1] > 0
			               && (g_bout.phase == Phase::None || g_bout.phase == Phase::Over);
			if (!keep) g_msg.clear();
			if (a_ring && !keep) {
				RefundOpenBets("A new card");   // (its line stays on the board)
				g_card = MakeCard(0, where);
			} else if (!g_card.valid) g_card = MakeCard(0, kFistRing);
			if (!g_card.valid) {
				casino::ShowHud("The bookie has no pair for a fight now.");
				g_ring = a_ring;
				// 0.1.21d: why - every man of this ring and what keeps him off the card
				for (int i = 0; i < kCount; ++i) {
					if (kFighterSword[i] != (a_ring == 2)) continue;
					logger::info("fights: no pair - {}: {}", NameOf(i), !Body(i) ? "NOT FOUND" : Seated(i) ? "sitting" : "free");
				}
				return;
			}
			g_ring = a_ring ? a_ring : (g_card.sword ? 2 : 1);
			g_pageOpen = true;
			if (!casino::FightPage(PageJson(), true)) { g_pageOpen = false; casino::ShowHud("The bookie's odds board did not open."); return; }
			logger::info("fights: the odds board is open ({} bout)", g_card.sword ? "sword" : "fist");
			casino::ShowHud(g_card.sword ? "The sword bookie: pick a side, then 'Start the fight'."
			                            : "The fist bookie: pick a side, then 'Start the fight'.");
		}
		void ClosePage()
		{
			g_pageOpen = false;
			casino::FightPage("", false);
		}

		// ---------------------------------------------------------------- the fight
		// 0.1.38 (his note: banners about NPC fights): a banner only when it is about you (your fight, your bet, your purse);
		// the NPCs' news goes to the log (and the fight HUD, while you watch)
		void QuietHud(bool a_quiet, const std::string& a_text) { if (a_quiet) logger::info("fights (background): {}", a_text); else casino::ShowHud(a_text); }
		void Announce(const std::string& a_text)
		{
			logger::info("fights: {}", a_text);
			const bool you = a_text.find("You") != std::string::npos || a_text.find("you") != std::string::npos || a_text.find("Your") != std::string::npos;
			if (you || casino::IniSetting("AnnouncerAll", 0.0f) > 0.5f) casino::ShowHud(a_text);
		}
		// 0.1.37: the voices - each ring's bookie calls his ring (BookieOf, above), a guest by the ring shouts
		void Call(int a_where, std::uint32_t a_topic, float a_gap = 0.0f) { if (g_bout.quiet && (g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring)) return; casino::voice::Say(BookieOf(a_where), a_topic, a_gap); }
		void CrowdShout(const RE::NiPoint3& a_at, float a_chance) { casino::voice::Say(casino::voice::GuestNear(a_at), L::kBase_VOICE_GUEST_CHEER, 0.0f, a_chance); }

		// 0.1.21c: the health bars at the top of the screen. a_msg: the line under the bars (countdown, the result)
		int Rounds() { return std::clamp(int(casino::IniSetting("FightRounds", 3.0f)), 0, 9); }   // 0.1.36: 0 = one long bout (as before)
		void Hud(const Bout& a_bout, const std::string& a_msg, double a_seconds)
		{
			if (a_bout.quiet) return;   // 0.1.39: a background bout shows nothing
			// 0.1.27 (his test): the bars only while you are in the fighters' cell - walking into the Shooting Hall hid
			// nothing before. Back in the room, the next update shows them again.
			{
				auto* player = RE::PlayerCharacter::GetSingleton();
				auto* here = player ? player->GetParentCell() : nullptr;
				RE::TESObjectCELL* ring = nullptr;
				for (auto* a : a_bout.act)
					if (a && a != player && a->GetParentCell()) { ring = a->GetParentCell(); break; }
				if (!ring) ring = here;   // (your own bout: you are in it)
				if (here != ring) { casino::FightHudHide(); return; }
			}
			std::string side[2];
			for (int s = 0; s < 2; ++s) {
				const int  idx = s == 0 ? a_bout.a : a_bout.b;
				const auto hp = a_bout.lastHp[s];
				side[s] = std::format(R"({{"n":"{}","hp":{:.0f},"max":{:.0f},"you":{}}})", Esc(NameOf(idx)), (std::max)(0.0f, hp),
					(std::max)(1.0f, a_bout.maxHp[s]), idx < 0 ? "true" : "false");
			}
			std::string bet;
			if (a_bout.stake[0] > 0) bet = std::format("Your bet: {} on {}", a_bout.stake[0], NameOf(a_bout.a));
			if (a_bout.stake[1] > 0) bet += (bet.empty() ? std::string("Your bet: ") : std::string(", ")) + std::format("{} on {}", a_bout.stake[1], NameOf(a_bout.b));
			const int rounds = Rounds();
			const std::string msg = !a_msg.empty() ? a_msg : (Now() < a_bout.flashUntil ? a_bout.flash : std::string());
			casino::FightHud(std::format(R"({{"cd":true,"style":"{}","t":{},"a":{},"b":{},"msg":"{}","bet":"{}","round":{},"rounds":{},"dealt":[{:.0f},{:.0f}]}})",
				a_bout.shield ? "Sword and shield" : a_bout.sword ? "Practice swords" : "Fists", int(a_seconds), side[0], side[1], Esc(msg), Esc(bet), a_bout.round, rounds,
				a_bout.dealt[0], a_bout.dealt[1]));
		}
		void ReadHp(Bout& a_bout)
		{
			for (int s = 0; s < 2; ++s)
				if (a_bout.act[s]) a_bout.lastHp[s] = HealthOf(a_bout.act[s]);
		}

		// 0.1.21c: a fighter's tier: his health and how hard he hits (ini FightTierHealth1..4 / FightTierDamage1..4,
		// 1 = Novice ... 4 = Champion), then full health. Done at the start of each of his bouts.
		void ApplyTier(int a_index, float a_edge = -9.0f)
		{
			auto* act = Body(a_index);
			if (!act || a_index < 0 || a_index >= kCount) return;
			const int   t = kFighterTier[a_index];
			const auto  n = std::to_string(t + 1);
			// 0.1.31: the form of the day - health and damage each x (1 - FightForm .. 1 + FightForm), drawn for every bout,
			// so an underdog has a real chance (the odds follow the records, and the records follow the results)
			// 1.04: a_edge (a house bout): the form is the edge the odds gave him (+ the drawn winner, - the other)
			const float form = std::clamp(casino::IniSetting("FightForm", 0.2f), 0.0f, 0.5f);
			const bool  fated = a_edge > -1.0f;
			const float fh = fated ? 1.0f + a_edge : float(1.0 + form * (2.0 * RandUnit() - 1.0));
			const float fd = fated ? 1.0f + a_edge : float(1.0 + form * (2.0 * RandUnit() - 1.0));
			const float hp = casino::IniSetting(("FightTierHealth" + n).c_str(), kTierHealth[t]) * fh;
			const float dmg = casino::IniSetting(("FightTierDamage" + n).c_str(), kTierDamage[t]) * fd;
			auto* av = act->AsActorValueOwner();
			if (!av) return;
			av->SetBaseActorValue(RE::ActorValue::kHealth, hp);
			av->SetBaseActorValue(RE::ActorValue::kAttackDamageMult, dmg);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth), max = act->GetActorValueMax(RE::ActorValue::kHealth);
			if (cur < max) av->RestoreActorValue(RE::ActorValue::kHealth, max - cur);
			logger::info("fights: {} is a {} (health {:.0f}, damage x{:.2f})", NameOf(a_index), kTierName[t], max, dmg);
		}

		// 0.1.21c: after your own bout: back on your feet with at least FightPlayerHealTo of your health; the essential
		// flag goes back to what it was once you are up again (Tick checks it)
		void PlayerAfterBout(RE::Actor* a_player)
		{
			if (!a_player) return;
			const float max = a_player->GetActorValueMax(RE::ActorValue::kHealth);
			const float want = casino::IniSetting("FightPlayerHealTo", 0.3f) * max;
			const float cur = HealthOf(a_player);
			if (cur < want) a_player->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, want - cur);
		}
		void PlayerFlagTick()
		{
			if (!g_playerFlagPending) return;
			if (g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring) return;
			if (BrawlRunning()) return;   // 0.1.30f: you may be in the brawl
			auto* player = PlayerActor();
			if (!player) return;
			auto* st = player->AsActorState();
			if (st && st->IsBleedingOut()) return;   // still down: keep him essential until he stands
			// 1.07 (a player died after a lost bout: his armour went back on and its health enchantments changed his health):
			// still safe until your own armour is back on and FightSafeSeconds (5) after that; then the heal again - with
			// your armour on now, so FightPlayerHealTo is of your real health
			for (const auto& k : g_kits) if (k.actor == player->GetFormID()) return;   // (not dressed yet: KitTick)
			if (Now() - g_playerDressedAt < casino::IniSetting("FightSafeSeconds", 5.0f)) return;
			PlayerAfterBout(player);
			SetEssential(player, g_playerWasEssential); PlayerBaseEssential(false);
			g_playerFlagPending = false;
			logger::info("fights: you are {} again", g_playerWasEssential ? "essential (as before)" : "not essential");
		}

		bool g_ko = false;   // 0.1.36b: the bout ends on a knockout (the announcer's splash)
		bool PlayerAtRing(const Bout& a_b);   // 0.1.40 (below)
		void EndBout(int a_winner)
		{
			const bool ko = g_ko;
			g_ko = false;
			auto& b = g_bout;
			b.winner = a_winner;
			ReadHp(b);   // 0.1.21c: the bars keep the last health, the heal comes after
			FoeEnd(b);     // 0.1.41: her aggression back
			GearDown(b);   // 0.1.25: swords back, your weapon back in your hand, your follower's weapons back
			for (int s = 0; s < 2; ++s) {
				auto* act = b.act[s];
				if (!act) continue;
				const bool playerSide = (s == 0 ? b.a : b.b) == kYou;
				if (!playerSide) {   // (0.1.21c: StopCombat only on the fighter - your own combat is the game's)
					act->StopCombat();
					HealUp(act, b.maxHp[s]);
					SetEssential(act, b.wasEssential[s]);   // the way it was before the fight
				} else { PlayerAfterBout(act); LetGoBlock(act); }   // 0.1.21c: you get up (your essential flag comes back in PlayerFlagTick); 1.07b: the block let go
			}
			// 0.1.42: a knockout - the loser goes down (you: a few seconds without moving)
			if (ko && a_winner >= 0 && a_winner <= 1) KnockDown(b.act[1 - a_winner], (a_winner == 0 ? b.b : b.a) == kYou);
			// 0.1.21: -1 = no result (the dry run, or a bout called off): no rating, no champion, the stakes go back
			if (a_winner < 0) {
				const int back = b.stake[0] + b.stake[1] + b.fee;
				b.fee = 0;
				if (back > 0) casino::AddGold(back);
				b.stake[0] = b.stake[1] = 0;
				b.odds[0] = b.odds[1] = 0.0;
				Announce(back > 0 ? std::format("No fight, so your {} gold comes back.", back) : std::string("No fight: nothing decided."));
				Hud(b, "No fight", 0);
				b.phase = Phase::Over;
				b.at = Now();
				if (!b.quiet) g_card = b.tourney ? CardOfMatch(g_t.match) : MakeCard(0, b.where);   // (a tournament match can be started again)
				g_msg.clear();
				return;
			}
			// rating and record (the same Elo as the rules file uses for the NPC fights)
			const int wi = a_winner == 0 ? b.a : b.b;
			const int li = a_winner == 0 ? b.b : b.a;
			if (auto* fw = RecOf(wi), *fl = RecOf(li); fw && fl) Record(*fw, *fl);   // 0.1.25: you / follower / fighter alike
			// 0.1.25: "Champion of the Pit" comes from the tournaments now (TourneyAfterMatch), not from any bout
			// bets (the stake was taken when it was placed; a win pays stake * odds)
			int paid = 0;
			if (b.stake[a_winner] > 0) {
				paid = int(std::lround(double(b.stake[a_winner]) * b.odds[a_winner]));
				casino::AddGold(paid);
				casino::members::AddWon(paid, "a fight bet");   // 0.1.30e
			}
			const std::string name = wi == kYou ? "You" : NameOf(wi);
			const std::string loser = li == kYou ? "you" : NameOf(li);
			// 0.1.36b (his art v6): the war banner - "Knockout!" with the splash, or the judges' / time's winner; the news
			if (!b.quiet && PlayerAtRing(b)) casino::extras::BigCall(ko ? "Knockout!" : "Victory", (wi == kYou ? std::string("You win") : name + " wins") + (ko ? "!" : " on points"), ko);
			if (wi == kYou || li == kYou)
				if (!b.quiet) casino::extras::News(wi == kYou ? std::format("You beat {} in the Fight Club ({}{}).", loser, b.sword ? "wooden swords" : "fists", ko ? ", a knockout" : "")
				                                : std::format("{} beat you in the Fight Club ({}).", name, b.sword ? "wooden swords" : "fists"));
			// (0.1.39: no coin clink after a sword bout any more - his "metal sound")
			if (wi == kYou) Announce(std::format("You beat {}. Your rating is {:.0f} ({} - {}).", loser, g_player.rating, g_player.wins, g_player.losses));
			else if (const auto* fw = RecOf(wi)) Announce(std::format("{} beats {} ({}: {} - {}). Rating {:.0f}.", name, loser,
				b.sword ? "wooden swords" : "fists", fw->wins, fw->losses, fw->rating));
			if (paid > 0) Announce(std::format("Your bet paid {} gold.", paid));
			else if (b.stake[0] + b.stake[1] > 0) Announce("Your bet lost.");
			// 0.1.37: the bookie calls it, the winner crows, the loser grumbles; then the bookie to you (your bout / your bet)
			Call(b.where, ko ? L::kBase_VOICE_BOOKIE_KO : L::kBase_VOICE_BOOKIE_POINTS, 1.0f);
			if (b.act[a_winner]) casino::voice::SayAfter(b.act[a_winner], L::kBase_VOICE_FIGHTER_WIN, 2.4, 0.8f);
			if (b.act[1 - a_winner]) casino::voice::SayAfter(b.act[1 - a_winner], L::kBase_VOICE_FIGHTER_LOSE, 5.0, 0.6f);
			if (wi == kYou || li == kYou) casino::voice::SayAfter(BookieOf(b.where), wi == kYou ? L::kBase_VOICE_BOOKIE_BOUT_WON : L::kBase_VOICE_BOOKIE_BOUT_LOST, 7.0);
			else if (paid > 0) casino::voice::SayAfter(BookieOf(b.where), L::kBase_VOICE_BOOKIE_BET_WON, 7.0);
			else if (b.stake[0] + b.stake[1] > 0) casino::voice::SayAfter(BookieOf(b.where), L::kBase_VOICE_BOOKIE_BET_LOST, 7.0);
			if (b.act[a_winner]) CrowdShout(b.act[a_winner]->GetPosition(), 0.7f);
			// 0.1.30f (his wish): a won fight pays the winner's purse even without a bet - you, or you for your follower.
			// FightPurse1..4 by the beaten man's tier (a tournament pays its places instead)
			int purse = 0;
			if (!b.tourney && (wi == kYou || (wi == kFollower && casino::IniSetting("FightPurseFollower", 1.0f) > 0.5f)) && li >= 0 && li < kCount) {
				purse = FightPurse(li);
				if (purse > 0) PayYou(purse, wi == kYou ? "The winner's purse" : "Your follower's purse");
			}
			Hud(b, std::format("{} {}!{}{}", wi == kYou ? std::string("You") : name, wi == kYou ? "win" : "wins",
				paid > 0 ? std::format("  Your bet paid {} gold.", paid) : (b.stake[0] + b.stake[1] > 0 ? std::string("  Your bet lost.") : std::string()),
				purse > 0 ? std::format("  Purse: {} gold.", purse) : std::string()), 0);
			if (wi == kYou) casino::members::Note("fight_wins");     // 0.1.35: the ledger
			if (li == kYou) casino::members::Note("fight_losses");
			if (auto* w = b.act[a_winner]) casino::crowd::Cheer(w->GetPosition(), (wi == kYou || li == kYou || b.tourney) ? 2 : 1);   // 0.1.35: the knockout - the crowd
			b.stake[0] = b.stake[1] = 0;   // the next card starts clean
			b.odds[0] = b.odds[1] = 0.0;
			b.phase = Phase::Over;
			b.at = Now();
			g_msg.clear();
			if (b.tourney) TourneyAfterMatch(wi, li);   // 0.1.25: the bracket moves on (and sets the next card)
			else if (!b.quiet) g_card = MakeCard(0, b.where);   // a fresh card for the next bout, same ring (0.1.39: not after a background bout)
		}

		// the two men go back to their spots in the corner and the gates open (after a bout, or at once when the next
		// bout starts before the wait is over - 0.1.21c: else they stayed in the ring)
		void SendHome(Bout& b)
		{
			// back to the fighters' corner, gates open again. 0.1.21b: MoveTo his own home mark (the same move that
			// puts him on his ring mark; a SetPosition on an actor is undone by the game)
			const L::Poi* corner = FindPoi("fighters_corner");
			for (int s = 0; s < 2; ++s) {
				const int idx = s == 0 ? b.a : b.b;
				if (idx < 0) {   // 0.1.25: you / your follower step out by the bookie (the rings have no way out)
					auto* a = idx == kFollower ? FollowerActor() : PlayerActor();
					auto* exit = Form<RE::TESObjectREFR>(ExitOf(b.where));
					if (a && exit) {
						a->MoveTo(exit);
						KitOut(a);   // 1.07b: his own things go on now
						if (idx == kFollower) a->EvaluatePackage(true, false);
						logger::info("fights: {} out of the ring", NameOf(idx));
					} else logger::warn("fights: no exit mark for {} (an old plugin?)", NameOf(idx));
					continue;
				}
				auto* a = Body(idx);
				if (!a) continue;
				KitOut(a);   // 1.07b
				if (auto* home = Form<RE::TESObjectREFR>(L::kFighterHomes[idx])) {
					a->MoveTo(home);
					const auto p = a->GetPosition(), h = home->GetPosition();
					logger::info("fights: {} back home, {:.0f} away ({:.0f}, {:.0f})", NameOf(idx), std::hypot(p.x - h.x, p.y - h.y), p.x, p.y);
				} else if (corner) {
					a->SetPosition({ corner->x + (s == 0 ? -60.0f : 60.0f), corner->y, corner->z }, true);
					logger::warn("fights: no home mark for {}, set near the corner", NameOf(idx));
				}
				a->EvaluatePackage(true, false);
			}
			casino::FightHudHide();   // 0.1.21c
			b.phase = Phase::None;
		}

		void BeginBout(const Card* a_card = nullptr, bool a_quiet = false)
		{
			const Card gc = a_card ? *a_card : g_card;   // 0.1.39: a background bout brings its own card (the board keeps g_card)
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { QuietHud(a_quiet, "A fight is on already."); return; }
			if (BrawlRunning()) { QuietHud(a_quiet, "The brawl is on in the Arena."); return; }   // 0.1.26 (0.1.30f: the Arena)
			if (g_br.phase == Phase::Over) BrawlSendHome();
			if (g_bout.phase == Phase::Over) SendHome(g_bout);   // 0.1.21c: the last two leave the ring first
			if (!gc.valid) { QuietHud(a_quiet, "The bookie has no pair for a fight now."); return; }
			Bout b;
			b.a = gc.a;
			b.b = gc.b;
			b.sword = gc.sword;
			b.shield = gc.sword && gc.shield;   // 1.04
			g_shieldBout = b.shield;
			b.where = gc.where;
			b.tourney = gc.tourney;
			b.quiet = a_quiet;
			b.act[0] = CardActor(gc, 0);
			b.act[1] = CardActor(gc, 1);
			if (!b.act[0] || !b.act[1]) { QuietHud(a_quiet, "One of the fighters is not here any more."); return; }
			if (b.a == kFollower && SeatedActor(b.act[0])) { QuietHud(a_quiet, "Your follower is sitting down. Try again in a moment."); return; }
			const Ring ring = RingAt(b.where);
			if (!ring.found) { QuietHud(a_quiet, "The ring is not in this plugin version."); return; }
			// 0.1.20b: never start a fight with someone who is held by a chair or a dance spot (that can crash the game)
			for (int s = 0; s < 2; ++s) {
				if (const int idx = s == 0 ? b.a : b.b; idx >= 0 && Seated(idx)) {
					logger::warn("fights: {} is using furniture, the bout is not started", s == 0 ? NameOf(b.a) : NameOf(b.b));
					QuietHud(a_quiet, "One of them is sitting down. Try again in a moment.");
					return;
				}
			}
			logger::info("fights: bout {} vs {} ({}), health {:.0f} / {:.0f}", NameOf(b.a), NameOf(b.b),
				b.shield ? "sword and shield" : b.sword ? "wooden swords" : "fists", MaxHealthOf(b.act[0]), MaxHealthOf(b.act[1]));
			// 0.1.30f: your bout (or your follower's) costs its entry
			if (!b.tourney && (b.a == kYou || b.a == kFollower)) {
				b.fee = FightFee(b.b);
				if (b.fee > 0 && !casino::TakeGold(b.fee)) { QuietHud(a_quiet, std::format("The entry for this fight is {} gold.", b.fee)); b.fee = 0; return; }
				if (b.fee > 0) casino::members::AddWagered(b.fee);
			}
			// (0.1.21b: no seats::ReserveGuest any more - the fighters are not guests, and their numbers are not guest numbers)
			if (!a_quiet) casino::members::AddWagered(g_bout.stake[0] + g_bout.stake[1]);   // 0.1.30: bets count for membership when the bout starts
			if (!a_quiet) {   // (a background bout: nobody's money on it - the bets on the board's card wait)
				b.stake[0] = g_bout.stake[0];   // the bets placed for this card travel into the bout
				b.stake[1] = g_bout.stake[1];
				b.odds[0] = g_bout.odds[0];
				b.odds[1] = g_bout.odds[1];
			}
			// 1.04 (player review + his test: "the favourite loses more than the odds say"): a house bout draws its winner
			// with the board's own chance, and that man gets the better form of the day (FightFateEdge, +/-) - the fight
			// still decides, so upsets stay, about as often as the odds say. FightFateEdge=0: the old random form.
			float edge[2] = { -9.0f, -9.0f };
			if (b.a >= 0 && b.b >= 0 && casino::IniSetting("FightFateEdge", 0.2f) > 0.001f) {
				const float e = std::clamp(casino::IniSetting("FightFateEdge", 0.2f), 0.0f, 0.5f);
				const bool  aWins = RandUnit() < WinChance(RatingOf(b.a), RatingOf(b.b));
				edge[0] = aWins ? e : -e;
				edge[1] = -edge[0];
				logger::info("fights: the odds favour {} this time", NameOf(aWins ? b.a : b.b));
			}
			for (int s = 0; s < 2; ++s) {
				const int  idx = s == 0 ? b.a : b.b;
				const bool playerSide = idx == kYou;
				if (idx >= 0) ApplyTier(idx, edge[s]);            // 0.1.21c: his tier's health and damage, full health
				if (idx == kFollower) HealUp(b.act[s], MaxHealthOf(b.act[s]));   // 0.1.25: your follower starts fresh
				b.wasEssential[s] = IsEssential(b.act[s]);
				b.maxHp[s] = MaxHealthOf(b.act[s]);
				if (!playerSide) SetEssential(b.act[s], true);   // nobody dies in the ring
				else if (casino::IniSetting("FightPlayerEssential", 1.0f) > 0.5f) {
					// 0.1.21c (his wish): you are essential for your own bout too - you go down, you do not die
					if (!g_playerFlagPending) {
						bool was = false;   // 1.07: right after a Gauntlet run its flag is taken over
						g_playerWasEssential = casino::pit::gauntlet::TakeOverPlayerFlag(was) ? was : b.wasEssential[s];
					}
					SetEssential(b.act[s], true);
					g_playerFlagPending = true;
				}
			}
			// 0.1.36c (his question): your side fights without armour and with no more health than the man in front of him
			for (int s = 0; s < 2; ++s) {
				const int idx = s == 0 ? b.a : b.b, other = s == 0 ? b.b : b.a;
				if (idx != kYou && idx != kFollower) {
					if (HouseKitOn() && b.act[s]) KitUp(b.act[s], 0.0f, false);   // 1.07: the house fighter wears the house leathers too
					continue;
				}
				const bool yoursToo = other == kYou || other == kFollower;
				KitUp(b.act[s], yoursToo ? 0.0f : b.maxHp[1 - s], idx == kYou);
				if (idx == kYou && !b.sword) FistPower(b.act[s], b.act[1 - s]);   // 1.04
				b.maxHp[s] = MaxHealthOf(b.act[s]);
			}
			for (int s = 0; s < 2; ++s) b.prevHp[s] = b.act[s] ? HealthOf(b.act[s]) : 0.0f;   // (no potion before the bell)
			ReadHp(b);
			PlaceFighters(b, ring);             // (0.1.25: the rings are closed - this puts them inside)
			GearUp(b);                          // 0.1.25: hands empty, follower's weapons kept, practice swords
			FoeStart(b);                        // 0.1.41: a fighter against you really fights you
			b.phase = Phase::Walk;
			b.at = Now();
			g_bout = b;
			if (!a_quiet) ClosePage();
			Announce(gc.a == kFollower ? std::format("{} steps into the ring against {}.", NameOf(kFollower), NameOf(gc.b)) :
			         gc.a == kYou ? std::format("You step into the ring against {}.", NameOf(gc.b))
			                      : std::format("{} against {} - {} gold on it.", NameOf(gc.a), NameOf(gc.b), b.stake[0] + b.stake[1]));
			// 0.1.36: the ring announcer - both corners with their record and rank, and the rounds
			auto intro = [](int a_i) {
				const auto* r = RecOf(a_i);
				const std::string tier = TierOf(a_i);
				return std::format("{}{}{}", a_i == kYou ? std::string("you") : NameOf(a_i), r ? std::format(" ({} - {}", r->wins, r->losses) : std::string(),
					r ? (tier.empty() ? std::string(")") : std::format(", {})", tier)) : std::string());
			};
			const std::string corners = std::format("In the gold corner, {}! In the red corner, {}!", intro(b.a), intro(b.b));
			Announce(Rounds() > 0 ? corners + std::format(" {} rounds{}.", Rounds(), b.tourney ? ", tournament rules" : "") : corners);
			Call(b.where, L::kBase_VOICE_BOOKIE_IN);                                                     // 0.1.37
			casino::voice::SayAfter(g_bout.act[0], L::kBase_VOICE_FIGHTER_TAUNT, 2.2);                    // the corners taunt
			casino::voice::SayAfter(g_bout.act[1], L::kBase_VOICE_FIGHTER_TAUNT, 4.4);
			casino::crowd::Cheer(ring.center, 1);
			// 0.1.36b (his wish): they taunt each other on their marks before the bell (FightTauntSeconds longer wait, round 1)
			if (g_bout.act[0] && g_bout.act[1]) {
				casino::crowd::Taunt(g_bout.act[0], g_bout.act[1]);
				casino::crowd::Taunt(g_bout.act[1], g_bout.act[0]);
			}
			casino::PlaySoundAt(ring.center, L::kBase_SND_GATE_CLOSE);
			Hud(g_bout, corners, 0);
		}

		void TickBout()
		{
			auto&     b = g_bout;
			const double now = Now();
			const Ring   ring = RingAt(b.where);
			if (b.phase == Phase::Walk || b.phase == Phase::Count || b.phase == Phase::Ring) HandsRule(b);   // 0.1.25
			// 0.1.36c: no health potions on the marks either (the walk-in, the countdown, the rest) - only the house's rest heal
			if ((b.phase == Phase::Walk || b.phase == Phase::Count) && casino::IniSetting("FightNoRegen", 1.0f) > 0.5f)
				for (int s = 0; s < 2; ++s) {
					auto* act = b.act[s];
					if (!act) continue;
					const float hp = HealthOf(act);
					if (hp > b.prevHp[s] + 0.01f) { if (auto* av = act->AsActorValueOwner()) av->DamageActorValue(RE::ActorValue::kHealth, hp - b.prevHp[s]); }
					else b.prevHp[s] = hp;
				}
			switch (b.phase) {
			case Phase::None:
			case Phase::Over:
				// 0.1.25: everyone is put outside FightOutSeconds after the end (you: once you are up, or 20 s more at most)
				if (b.phase == Phase::Over && now - b.at > casino::IniSetting("FightOutSeconds", 5.0f)) {
					bool down = false;
					for (int s = 0; s < 2; ++s)
						if ((s == 0 ? b.a : b.b) == kYou && b.act[s])
							if (auto* st = b.act[s]->AsActorState(); st && st->IsBleedingOut()) down = true;
					if (!down || now - b.at > casino::IniSetting("FightOutSeconds", 5.0f) + 20.0f) SendHome(b);
				}
				break;
			case Phase::Walk:
				if (now - b.at > casino::IniSetting("FightWalkSeconds", 2.0f) + (b.round <= 1 ? casino::IniSetting("FightTauntSeconds", 4.0f) : 0.0f)) {
					PlaceFighters(b, ring);
					b.phase = Phase::Count;
					b.at = now;
					casino::PlaySoundAt(ring.center, L::kBase_SND_FIGHT_GONG);
					const std::string rd = Rounds() > 0 ? std::format("Round {}! ", b.round) : std::string();
					Announce(rd + "Three... two... one... fight!");
					// 0.1.37: "Round two!" (the last one: "The final round!"), then the bell
					if (Rounds() > 0)
						Call(b.where, b.round >= Rounds() ? L::kBase_VOICE_BOOKIE_ROUNDF : b.round == 1 ? L::kBase_VOICE_BOOKIE_ROUND1 : b.round == 2 ? L::kBase_VOICE_BOOKIE_ROUND2 : L::kBase_VOICE_BOOKIE_ROUND3, 1.0f);
					else Call(b.where, L::kBase_VOICE_BOOKIE_BELL, 1.0f);
					CrowdShout(ring.center, 0.6f);
					if (!b.quiet && PlayerAtRing(b)) casino::extras::BigCall(Rounds() > 0 ? std::format("Round {}", b.round) : std::string("Fight!"), Rounds() > 0 ? "Fight!" : "");   // 0.1.36b
					Hud(b, rd + "Three... two... one... FIGHT!", 0);
				}
				break;
			case Phase::Count:
				if (now - b.at > casino::IniSetting("FightCountSeconds", 2.5f)) {
					// 0.1.21: the dry run. Everything up to here is proved (the gates, the walk-in, the countdown); this
					// stops before any combat, so a test can never crash the game. The log shows where both men stand.
					if (casino::IniSetting("FightDryRun", 0.0f) > 0.5f) {
						for (int s = 0; s < 2; ++s) {
							auto* act = b.act[s];
							if (!act) continue;
							auto* mark = Form<RE::TESObjectREFR>(MarkOf(b.where, s));
							const auto p = act->GetPosition();
							const auto m = mark ? mark->GetPosition() : RE::NiPoint3{};
							logger::info("fights: DRY RUN {} at ({:.0f}, {:.0f}, {:.0f}), mark ({:.0f}, {:.0f}, {:.0f}), {:.0f} apart, hp {:.0f}",
								NameOf(s == 0 ? b.a : b.b), p.x, p.y, p.z, m.x, m.y, m.z, std::hypot(p.x - m.x, p.y - m.y), HealthOf(act));
						}
						Announce("Dry run: both men are on their marks (no fight started).");
						EndBout(-1);   // -1 = nobody won: no rating, no bet, nothing recorded
						return;
					}
					PlaceFighters(b, ring);   // 0.1.21d: once more - their idle package may have walked them a step home
					if (b.act[0] && b.act[1]) {
						const bool ok0 = b.act[0]->StartCombat(b.act[1]);
						const bool ok1 = b.act[1]->StartCombat(b.act[0]);
						logger::info("fights: StartCombat said {} / {}; in combat {} / {}; hostile {} / {}", ok0, ok1,
							b.act[0]->IsInCombat(), b.act[1]->IsInCombat(), b.act[0]->IsHostileToActor(b.act[1]), b.act[1]->IsHostileToActor(b.act[0]));
					}
					// (0.1.21b: no StartCombat on the player himself: the fighter attacks you, you hit back)
					FoeBell(b);   // 0.1.41
					// 0.1.36b (his wish: "cheers when the fight starts"): the crowd goes up at the bell - a big cheer at round 1
					casino::crowd::Cheer(ring.center, b.round <= 1 ? 2 : 1, true);
					b.phase = Phase::Ring;
					b.at = now;
					b.logAt = now;
					for (int s = 0; s < 2; ++s) b.prevHp[s] = b.act[s] ? HealthOf(b.act[s]) : 0.0f;   // 0.1.36
				}
				break;
			case Phase::Ring: {
				// a line every 2 s for the log: is the fight really running (crash forensics and "they stand still")
				if (now - b.logAt > 2.0) {
					b.logAt = now;
					// 0.1.21b: an unaggressive man may drop out of combat on his own - push him back in (never the player)
					for (int s = 0; s < 2; ++s) {
						auto* me = b.act[s];
						auto* him = b.act[1 - s];
						if (!me || !him || (s == 0 ? b.a : b.b) == kYou || me->IsInCombat()) continue;
						const bool ok = me->StartCombat(him);
						logger::info("fights: {} was out of combat, StartCombat again: {}", NameOf(s == 0 ? b.a : b.b), ok);
					}
					// 0.1.33 (his test: "she got stuck, stopped moving and attacking; it ended after 4-5 minutes"): a house
					// fighter who has not moved 40, and whose foe has not lost health, for FightStuckSeconds is pushed: out
					// of combat and straight back in; the second time he is put on his mark in the ring
					for (int s = 0; s < 2; ++s) {
						auto* me = b.act[s];
						auto* him = b.act[1 - s];
						if (!me || !him || (s == 0 ? b.a : b.b) == kYou) continue;
						const auto p = me->GetPosition(), fp = him->GetPosition();
						const float foeHp = HealthOf(him);
						const bool  closeIn = std::hypot(p.x - fp.x, p.y - fp.y) < 150.0f;   // (toe to toe, blocking: not stuck)
						if (closeIn || b.stuckSince[s] == 0 || std::hypot(p.x - b.stuckAt[s].x, p.y - b.stuckAt[s].y) > 40.0f || foeHp < b.stuckHp[s] - 0.5f) {
							b.stuckAt[s] = p; b.stuckSince[s] = now; b.stuckHp[s] = foeHp; continue;
						}
						const double still = now - b.stuckSince[s], limit = casino::IniSetting("FightStuckSeconds", 12.0f);
						if (still > limit) {
							logger::info("fights: {} stood still {:.0f} s - pushed back into the fight", NameOf(s == 0 ? b.a : b.b), still);
							if (still > 2.0 * limit) {
								const auto q = him->GetPosition();
								me->MoveTo(him);   // beside his foe (MoveTo puts him at the foe's spot: step him back 120 towards the middle)
								if (ring.found) {
									const float dx = ring.center.x - q.x, dy = ring.center.y - q.y, l = (std::max)(1.0f, std::hypot(dx, dy));
									me->SetPosition({ q.x + dx / l * 120.0f, q.y + dy / l * 120.0f, q.z }, true);
								}
								b.stuckSince[s] = now;
							}
							me->StopCombat();
							me->StartCombat(him);
							me->EvaluatePackage(true, false);
						}
					}
					const auto pa = b.act[0] ? b.act[0]->GetPosition() : RE::NiPoint3{};
					const auto pb = b.act[1] ? b.act[1]->GetPosition() : RE::NiPoint3{};
					logger::info("fights: ring t={:.0f} hp {:.0f}/{:.0f} combat {}/{} dist {:.0f} furniture {}/{}", now - b.at,
						HealthOf(b.act[0]), HealthOf(b.act[1]), b.act[0] && b.act[0]->IsInCombat(), b.act[1] && b.act[1]->IsInCombat(),
						std::hypot(pa.x - pb.x, pa.y - pb.y),
						b.act[0] && b.act[0]->GetOccupiedFurniture().get().get() ? 1 : 0,
						b.act[1] && b.act[1]->GetOccupiedFurniture().get().get() ? 1 : 0);
				}
				// 0.1.21c (his wish): they fight until one drops - everyone in the ring is essential (you too, while
				// FightPlayerEssential=1), so the bout ends when one goes down (bleed-out) or is under FightEndHealth /
				// FightPlayerEndHealth (10%).
				const float threshold = b.sword ? casino::IniSetting("FightSwordEndHealth", 0.1f) : casino::IniSetting("FightEndHealth", 0.1f);
				const float playerEnd = casino::IniSetting("FightPlayerEndHealth", 0.1f);
				ReadHp(b);
				FoeTick(b);   // 0.1.41: your opponent fights you (target, swings)
				// 0.1.42 (his test: "the sword still does high damage - reduce it for both"): every blow in a sword bout counts
				// FightSwordDamage (0.5), with fists FightFistDamage (1) - for both men (you, your follower, the fighters); the
				// rest comes back at once (before the knockout check)
				for (int s = 0; s < 2; ++s) {
					if (!b.act[s]) continue;
					const float mult = std::clamp(b.sword ? casino::IniSetting("FightSwordDamage", 0.5f) : casino::IniSetting("FightFistDamage", 1.0f), 0.05f, 1.0f);
					const float hp = HealthOf(b.act[s]), d = b.prevHp[s] - hp;
					if (d > 0.01f && mult < 0.999f && hp > 0.0f)
						if (auto* av = b.act[s]->AsActorValueOwner()) av->RestoreActorValue(RE::ActorValue::kHealth, d * (1.0f - mult));
				}
				ReadHp(b);
				{   // 0.1.41 (his wish): the clock counts DOWN - the round's time left (no rounds: the bout's); at 0 the round ends
					const double len = Rounds() > 0 ? casino::IniSetting("FightRoundSeconds", 45.0f) : casino::IniSetting("FightMaxSeconds", 150.0f);
					Hud(b, "", (std::max)(0.0, std::ceil(len - (now - b.at))));
				}
				for (int s = 0; s < 2; ++s) {
					auto* act = b.act[s];
					if (!act) { EndBout(1 - s); return; }
					if (act->IsDead()) { EndBout(1 - s); return; }
					const bool isPlayer = (s == 0 ? b.a : b.b) == kYou;
					if (auto* st = act->AsActorState(); st && st->IsBleedingOut()) { g_ko = true; EndBout(1 - s); return; }   // down
					if (HealthOf(act) <= (isPlayer ? playerEnd : threshold) * b.maxHp[s]) { g_ko = true; EndBout(1 - s); return; }   // (0.1.36b: g_ko - the big banner)
					// out of the ring: the fight stops
					const auto p = act->GetPosition();
					if (ring.found && std::hypot(p.x - ring.center.x, p.y - ring.center.y) > 900.0f) {
						Announce("Someone left the ring: the fight stops.");
						EndBout(HealthOf(b.act[0]) >= HealthOf(b.act[1]) ? 0 : 1);
						return;
					}
				}
				// 0.1.36: what each side dealt (the judges' card) and the big blows - the crowd roars, the bars say it
				for (int s = 0; s < 2; ++s) {
					float hp = HealthOf(b.act[s]), drop = b.prevHp[s] - hp;
					// 0.1.36b (his test: "I regenerate health in the fight"): no health comes back during a round
					// (the game's own regeneration, you and the fighters) - only in the rest between rounds
					if (drop < -0.01f && casino::IniSetting("FightNoRegen", 1.0f) > 0.5f) {
						if (auto* av = b.act[s]->AsActorValueOwner()) av->DamageActorValue(RE::ActorValue::kHealth, -drop);
						hp = b.prevHp[s];
						drop = 0.0f;
					}
					if (drop > 0.0f) {
						b.dealt[1 - s] += drop;
						if (drop >= casino::IniSetting("FightBigHit", 0.12f) * (std::max)(1.0f, b.maxHp[s]) && now >= b.roarAt) {
							b.roarAt = now + 5.0;
							casino::crowd::Cheer(ring.center, 1);
							static constexpr const char* kBlows[4] = { "What a blow!", "He felt that one!", "The crowd is on its feet!", "A heavy hit!" };
							b.flash = kBlows[RandInt(0, 3)];
							b.flashUntil = now + 2.0;
							// 0.1.37: the one who landed it crows, or someone by the ring shouts
							if (!casino::voice::Say(b.act[1 - s], L::kBase_VOICE_FIGHTER_HIT, 0.0f, 0.5f)) CrowdShout(ring.center, 0.6f);
						}
					}
					b.prevHp[s] = hp;
				}
				// 0.1.36: the bell - a round is over: a short rest on their marks (a little health back), then the next one;
				// after the last round the judges give it to the side that dealt more
				if (const int rounds = Rounds(); rounds > 0 && now - b.at > casino::IniSetting("FightRoundSeconds", 45.0f)) {
					if (b.round >= rounds) {
						const int w = b.dealt[0] >= b.dealt[1] ? 0 : 1;
						Announce(std::format("The final bell! The judges score it {:.0f} to {:.0f} for {}.", b.dealt[w], b.dealt[1 - w],
							(w == 0 ? b.a : b.b) == kYou ? std::string("you") : NameOf(w == 0 ? b.a : b.b)));
						EndBout(w);
						return;
					}
					casino::PlaySoundAt(ring.center, L::kBase_SND_FIGHT_GONG);
					for (int s = 0; s < 2; ++s) {
						auto* act = b.act[s];
						if (!act) continue;
						if ((s == 0 ? b.a : b.b) != kYou) act->StopCombat();   // 0.1.36b: you get the rest heal too
						HealUp(act, (std::min)(b.maxHp[s], HealthOf(act) + casino::IniSetting("FightRestHeal", 0.1f) * b.maxHp[s]));
						b.prevHp[s] = HealthOf(act);   // 0.1.36c: the rest heal is the only health that comes back
					}
					Announce(std::format("End of round {}. {} {:.0f} - {:.0f} {}.", b.round, NameOf(b.a), b.dealt[0], b.dealt[1], NameOf(b.b)));
					Call(b.where, L::kBase_VOICE_BOOKIE_ROUND_END, 1.0f);   // 0.1.37
					if (!b.quiet && PlayerAtRing(b)) casino::extras::BigCall(std::format("End of round {}", b.round), "Rest");   // 0.1.36b
					++b.round;
					b.phase = Phase::Walk;   // back to their marks; Walk -> Count -> the next round
					b.at = now - casino::IniSetting("FightWalkSeconds", 2.0f) + casino::IniSetting("FightRestSeconds", 6.0f);
					Hud(b, std::format("End of round {} - rest", b.round - 1), 0);
					break;
				}
				// a fight that never ends (two very tough fighters): the man with more health left wins
				if (Rounds() == 0 && now - b.at > casino::IniSetting("FightMaxSeconds", 150.0f)) {
					Announce("Time! The one with more health left takes it.");
					EndBout(HealthOf(b.act[0]) / (std::max)(1.0f, b.maxHp[0]) >= HealthOf(b.act[1]) / (std::max)(1.0f, b.maxHp[1]) ? 0 : 1);
				}
				break;
			}
			}
		}

		#include "fights_tourney.inl"   // the tournament (the bracket) - 0.1.35: its own file

		// ---------------------------------------------------------------- the bets
		// ---------------------------------------------------------------- 0.1.39: the rings are never empty
		// (his test: "the Arena is empty - fights every day, tournaments on their days"; "the same in the Fight Club: NPCs
		// fighting in the background, no HUD; a bet or your own fight starts at once"). While you are in the Fight Club or
		// the Arena and nothing else runs, two fighters have a background bout (a quiet one: the usual rounds and judges,
		// no HUD, no announcer, no bets) every FightBgGapMin..Max seconds. In the Arena on a tournament day the tournament
		// is laid out by itself and its matches are fought one after another (yours waits for you at the Arena Bookie).
		// Anything you ask a bookie for stops a background bout at once.
		bool BoutRunning() { return g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring; }
		// 0.1.40 (his test: "Round 2, Round 3 and the big picture still come in another room - if you leave the room, end the
		// fight"): you are in the room of the bout's ring
		bool PlayerAtRing(const Bout& a_b) { return InCell(PlayerActor(), RingAt(a_b.where).cell); }
		void LeaveTick()
		{
			static double away = 0;
			if (!BoutRunning() || PlayerAtRing(g_bout)) { away = 0; return; }
			const double now = Now();
			if (away == 0) { away = now; return; }
			if (now - away < casino::IniSetting("FightLeaveSeconds", 2.0f)) return;   // (a door's loading screen: the cell comes back)
			away = 0;
			auto& b = g_bout;
			if (b.quiet) {
				logger::info("fights: you left - the background bout {} vs {} stops", NameOf(b.a), NameOf(b.b));
				EndBout(-1);
				SendHome(b);
				return;
			}
			const int lost = b.stake[0] + b.stake[1] + b.fee;
			b.stake[0] = b.stake[1] = 0;
			b.odds[0] = b.odds[1] = 0.0;
			b.fee = 0;
			logger::info("fights: you left the room - the bout {} vs {} is called off ({} gold stays with the bookie)", NameOf(b.a), NameOf(b.b), lost);
			casino::ShowHud(lost > 0 ? std::format("You left the fight - it is called off, and your {} gold stays with the bookie.", lost)
			                         : std::string("You left the fight - it is called off."));
			EndBout(-1);
			SendHome(b);
		}
		void StopQuietBout()
		{
			if (!g_bout.quiet || !BoutRunning()) return;
			logger::info("fights: the background bout {} vs {} stops (you asked the bookie)", NameOf(g_bout.a), NameOf(g_bout.b));
			EndBout(-1);
			SendHome(g_bout);
		}
		// 1.04 (his test: "both rings had two fighters; when one bout started, the other two just stood and watched"):
		// only one bout runs at a time - a house fighter who is not in it and stands inside the fist or the sword ring
		// (a bout that ended some other way, his package walking him in) goes back to his home mark.
		void RingsClear()
		{
			static double next = 0;
			const double  now = Now();
			if (now < next || BrawlRunning()) return;
			next = now + 3.0;
			auto* p = PlayerActor();
			if (!p) return;
			for (const int where : { kFistRing, kSwordRing }) {
				const Ring r = RingAt(where);
				if (!r.found || !InCell(p, r.cell)) continue;
				for (int i = 0; i < kCount; ++i) {
					if (BoutRunning() && (i == g_bout.a || i == g_bout.b)) continue;
					if (g_bout.phase == Phase::Over && (i == g_bout.a || i == g_bout.b)) continue;   // (they leave as the next bout begins)
					auto* a = Body(i);
					if (!a || a->IsDead() || a->IsDisabled() || !InCell(a, r.cell)) continue;
					const auto q = a->GetPosition();
					if (std::abs(q.x - r.center.x) > 360.0f || std::abs(q.y - r.center.y) > 360.0f) continue;   // (the ring is 768 wide)
					if (auto* home = Form<RE::TESObjectREFR>(L::kFighterHomes[i])) {
						a->MoveTo(home);
						a->EvaluatePackage(true, false);
						logger::info("fights: {} stood in the {} ring with no bout - back home", NameOf(i), where == kSwordRing ? "sword" : "fist");
					}
				}
			}
		}
		double g_bgNext = 0;
		void BackgroundTick()
		{
			if (casino::IniSetting("FightBackground", 1.0f) < 0.5f) return;
			const double now = Now();
			if (BoutRunning()) {
				const double lo = casino::IniSetting("FightBgGapMin", 20.0f), hi = casino::IniSetting("FightBgGapMax", 45.0f);
				g_bgNext = now + lo + (std::max)(0.0, hi - lo) * RandUnit();
				return;
			}
			if (now < g_bgNext || g_pageOpen || BrawlRunning() || g_bout.stake[0] + g_bout.stake[1] > 0) return;
			auto* p = PlayerActor();
			if (!p) return;
			const bool arena = InCell(p, RingAt(kArena).cell), club = InCell(p, RingAt(kFistRing).cell);
			if (!arena && !club) return;
			g_bgNext = now + 5.0;   // (if this one does not start: try again soon)
			Card c;
			if (arena) {
				const int style = TodayStyle();
				const bool anyDay = casino::IniSetting("TournamentAnyDay", 0.0f) > 0.5f;
				if (!g_t.on && !anyDay && style >= 0 && g_tDone[style] != GameDay()) TourneySetup(style == 1);
				if (g_t.on && g_t.match < kTMatches && g_t.day == GameDay()) {
					c = CardOfMatch(g_t.match);
					if (!c.valid || c.playerIn) return;   // your match: you start it at the Arena Bookie
					logger::info("fights: tournament {} (background): {} vs {}", MatchName(g_t.match), NameOf(c.a), NameOf(c.b));
				} else {
					c = MakeCard(0, RandInt(0, 1) ? kSwordRing : kFistRing);
					c.where = kArena;
				}
			} else c = MakeCard(0, RandInt(0, 1) ? kSwordRing : kFistRing);
			if (!c.valid) return;
			logger::info("fights: a background bout: {} vs {} ({})", NameOf(c.a), NameOf(c.b), c.where == kArena ? "the Arena" : c.sword ? "the sword ring" : "the fist ring");
			BeginBout(&c, true);
		}

		void PlaceBet(int a_side, int a_amount)
		{
			if (!g_card.valid) { g_msg = "No fight on the card."; Refresh(); return; }
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { g_msg = "A fight is on - the next card is later."; Refresh(); return; }
			const int maxBet = MaxBetNow(g_card.a < 0);   // 0.1.25: your membership's limit (0.1.31: and the cap on yourself)
			const int room = maxBet - (g_bout.stake[0] + g_bout.stake[1]);
			if (room <= 0) { g_msg = std::format("The bookie takes {} gold a fight from you at most.", maxBet); Refresh(); return; }
			// 0.1.25 (his rule): in your own bout or your follower's you bet on your side only, never against it
			if (g_card.a < 0 && a_side != 0) {
				g_msg = g_card.a == kYou ? std::string("You can only bet on yourself.") : std::format("You can only bet on {}.", NameOf(kFollower));
				Refresh();
				return;
			}
			// 0.1.24 (his test): one side per fight - no money on both men
			if (g_bout.stake[1 - a_side] > 0) {
				g_msg = std::format("Your money is on {}. One side per fight.", NameOf(a_side == 0 ? g_card.b : g_card.a));
				Refresh();
				return;
			}
			const int amount = (std::min)({ a_amount, room, casino::Gold() });
			if (amount <= 0) { g_msg = "Not enough gold."; Refresh(); return; }
			if (!casino::TakeGold(amount)) { g_msg = "Not enough gold."; Refresh(); return; }
			const double p0 = WinChance(RatingOf(g_card.a), RatingOf(g_card.b));
			// the odds are fixed by the card; a second bet on the same side adds at the same odds
			const double o = Odds(a_side == 0 ? p0 : 1.0 - p0);
			if (g_bout.stake[a_side] == 0) g_bout.odds[a_side] = o;
			else g_bout.odds[a_side] = (g_bout.odds[a_side] * g_bout.stake[a_side] + o * amount) / double(g_bout.stake[a_side] + amount);
			g_bout.stake[a_side] += amount;
			g_msg = std::format("{} gold on {}.", g_bout.stake[a_side], NameOf(a_side == 0 ? g_card.a : g_card.b));
			Call(g_card.where, L::kBase_VOICE_BOOKIE_BET);   // 0.1.37
			Refresh();
		}


		#include "fights_brawl.inl"     // the Arena Brawl - 0.1.35: its own file

		// ---------------------------------------------------------------- the records (the plaque and the bookie)
		void RecordsHud()
		{
			// 0.1.38 (his note: ten banners of NPC records): one banner - the champions and your own record; the full list only in the log
			std::vector<int> order;
			for (int i = 0; i < kCount; ++i) order.push_back(i);
			std::sort(order.begin(), order.end(), [](int x, int y) { return g_roster[x].rating > g_roster[y].rating; });
			for (const int i : order)
				logger::info("fights: record {:<22} {:.0f}  {} - {}  ({})", NameOf(i), g_roster[i].rating, g_roster[i].wins, g_roster[i].losses, StyleTier(i));
			std::string champs = g_champFist >= 0 || g_champSword >= 0 ? "Champions of the Pit: " : "No champions of the Pit yet.";
			if (g_champFist >= 0) champs += NameOf(g_champFist) + " (fists)";
			if (g_champSword >= 0) champs += std::string(g_champFist >= 0 ? ", " : "") + NameOf(g_champSword) + " (sword)";
			if (g_champFist >= 0 || g_champSword >= 0) champs += ".";
			casino::ShowHud(std::format("{} Your record: {} - {}, rating {:.0f}.", champs, g_player.wins, g_player.losses, g_player.rating));
		}
	}

	bool TakeOverPlayerFlag(bool& a_wasEssential)   // 1.07 (fights.h)
	{
		if (!g_playerFlagPending) return false;
		a_wasEssential = g_playerWasEssential;
		g_playerFlagPending = false;
		logger::info("fights: your flag from the last bout is taken over (you were {} before it)", a_wasEssential ? "essential" : "not essential");
		return true;
	}

	// -------------------------------------------------------------------- what main.cpp calls
	void Init()
	{
		if (g_ready) return;
		g_ready = true;
		int found = 0;
		for (int i = 0; i < kCount; ++i) {
			auto& f = g_roster[i];
			f.rating = kTierRating[kFighterTier[i]];   // 0.1.21c: by tier
			f.wins = f.losses = 0;
			f.fist = !kFighterSword[i];
			f.sword = kFighterSword[i];
			f.name = kFighterName[i];
			if (Body(i)) ++found;
		}
		logger::info("fights: {} house fighters, {} of them found in the cell now ({} first)", kCount, found, g_roster[0].name);
	}

	// 0.1.21c: before a save is loaded (and for a new game): every fighter back to his tier's start, you to yours. The
	// save's FIGT record (if any) is read after this.
	// 0.1.42 (his wish: "give fighters stats when you enter the first time - not all 0-0"): a fighter who has never fought
	// here gets the record he brought with him, by his tier (Novice 1-4 wins / 3-6 losses ... Champion 13-20 / 2-5) and a
	// form (won / lost the last few). Your own record starts at 0 - 0.
	void SeedRecords()
	{
		static constexpr int kW[4][2]{ { 1, 4 }, { 4, 8 }, { 8, 13 }, { 13, 20 } }, kL[4][2]{ { 3, 6 }, { 3, 6 }, { 3, 7 }, { 2, 5 } };
		int seeded = 0;
		for (int i = 0; i < kCount; ++i) {
			auto& f = g_roster[i];
			if (f.wins + f.losses > 0) continue;
			const int t = std::clamp(kFighterTier[i], 0, 3);
			f.wins = RandInt(kW[t][0], kW[t][1]);
			f.losses = RandInt(kL[t][0], kL[t][1]);
			f.streak = RandInt(0, 1) ? RandInt(1, t + 2) : -RandInt(1, 3 - (t + 1) / 2);
			++seeded;
		}
		if (seeded) logger::info("fights: {} fighters got their starting record", seeded);
	}
	void ResetRoster()
	{
		for (int i = 0; i < kCount; ++i) {
			g_roster[i].rating = kTierRating[kFighterTier[i]];
			g_roster[i].wins = g_roster[i].losses = 0;
		}
		for (auto& f : g_roster) f.streak = 0;
		SeedRecords();   // 0.1.42 (a save's FIGT record, read after this, puts the saved ones back)
		g_player.rating = kPlayerStartRating;
		g_player.wins = g_player.losses = 0;
		g_player.streak = 0;
		g_champFist = g_champSword = -1;
		g_followers.clear();   // 0.1.25
		g_kits.clear();        // 1.07: a new game (or a save without a Fight Club record) has no ring kit - nothing to take back
		g_playerDressedAt = 0;
		g_follower = 0;
		g_t = Tourney{};
		g_tDone[0] = g_tDone[1] = -1;
		g_kits.clear();   // 0.1.36c (a revert: the next save's own kit comes from its record)
		g_held.clear();
	}

	// 0.1.25: you are in a bout now (members.cpp: the "no weapons" rule leaves your own bout to HandsRule)
	// 1.07b: in a bout or the brawl now (the crowd leaves him alone - no idles on his mark)
	bool ActorInBout(RE::Actor* a_act)
	{
		if (!a_act) return false;
		const bool running = g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring;
		if (running && (g_bout.act[0] == a_act || g_bout.act[1] == a_act)) return true;
		if (BrawlRunning()) for (auto* x : g_br.act) if (x == a_act) return true;
		return false;
	}
	bool PlayerInBout()
	{
		const bool running = g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring;
		return (running && (g_bout.a == kYou || g_bout.b == kYou)) || (BrawlRunning() && YouInBrawl() >= 0);   // 0.1.30f: + the brawl
	}
	// 0.1.36b (his test: "I could move or attack the NPC before the round starts"): you are in the ring and the bell has not
	// gone yet (the walk-in, the taunts, the countdown, the rest between rounds) - main.cpp holds your controls meanwhile
	bool PlayerWaitsForBell()
	{
		const auto waiting = [](Phase a_p) { return a_p == Phase::Walk || a_p == Phase::Count; };
		if (Now() < g_youDownUntil) return true;   // 0.1.42: knocked down
		return (waiting(g_bout.phase) && (g_bout.a == kYou || g_bout.b == kYou)) || (waiting(g_br.phase) && YouInBrawl() >= 0);
	}

	void Tick()
	{
		const double now = Now();
		if (now < g_nextTick) return;
		g_nextTick = now + 0.2;
		TickBout();
		KoTick();      // 0.1.42: the knocked-down get up
		LeaveTick();   // 0.1.40: you left the ring's room - the bout ends
		TickBrawl();   // 0.1.26
		BackgroundTick();   // 0.1.39
		RingsClear();       // 1.04
		PlayerFlagTick();
		// 0.1.36c: the ring kit - no bout and no brawl any more: every modifier back (a bout that ended some other way)
		if (!g_kits.empty()) {
			const bool bout = g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring;
			if (!bout && !BrawlRunning()) KitAllDown();
			else KitHoldAll();   // 1.07: the house leathers stay on everyone (fighters too)
			KitTick();
		}
		{
			const bool bout = g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring;
			if (!bout && !BrawlRunning() && casino::IniSetting("FightNakedCheck", 1.0f) >= 0.5f) NakedCheck();   // 1.07b
		}
		// 0.1.33b (his test: "can we turn off the death moves? I got one at once and lost the fight"): while a bout or the
		// brawl runs, the vanilla KillMove global (Skyrim.esm 0x100F19: every kill move asks it) is 0; back after
		// (FightNoKillMoves=0: as the game has it)
		static float savedKm = -1.0f;
		if (auto* km = RE::TESForm::LookupByID<RE::TESGlobal>(0x00100F19)) {
			const bool fighting = casino::IniSetting("FightNoKillMoves", 1.0f) > 0.5f &&
			                      (g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring || BrawlRunning());
			if (fighting && savedKm < 0.0f) { savedKm = km->value; km->value = 0.0f; logger::info("fights: kill moves off for the bout"); }
			else if (!fighting && savedKm >= 0.0f) { km->value = savedKm; savedKm = -1.0f; }
		}
	}

	void Reset()
	{
		// 0.1.41: a save made during your bout kept your opponent aggressive (FoeStart) - every house fighter unaggressive again
		for (int i = 0; i < kCount; ++i)
			if (auto* a = Body(i))
				if (auto* av = a->AsActorValueOwner(); av && av->GetActorValue(RE::ActorValue::kAggression) > 0.5f) av->SetActorValue(RE::ActorValue::kAggression, 0.0f);
		for (auto& f : g_foe) f = {};
		KitAllDown();   // 0.1.36c: (a load in the middle of a bout: the saved ring modifier is taken back, the armour goes back on)
		// 0.1.21b: a game load can leave the old actor pointers stale - look the men up again (never the player: his
		// combat and flags are the game's), and only if a bout was really running
		const bool running = g_bout.phase == Phase::Walk || g_bout.phase == Phase::Count || g_bout.phase == Phase::Ring;
		for (int s = 0; running && s < 2; ++s) {
			const int idx = s == 0 ? g_bout.a : g_bout.b;
			if (idx < 0) continue;
			if (auto* a = Body(idx)) {
				a->StopCombat();
				SetEssential(a, g_bout.wasEssential[s]);
			}
		}
		if (BrawlRunning())   // 0.1.26: the same for the brawl's four
			for (int i = 0; i < 4; ++i)
				if (auto* a = Body(g_br.e[i])) { a->StopCombat(); SetEssential(a, g_br.wasEss[i]); }
		g_br = {};
		casino::FightHudHide();   // 0.1.21c
		if (g_playerFlagPending) {   // 0.1.21c: a load in the middle of your bout - your flag goes back at once
			if (auto* player = PlayerActor()) SetEssential(player, g_playerWasEssential); PlayerBaseEssential(false);
			g_playerFlagPending = false;
		}
		g_bout = {};
		g_card = {};
		g_pageOpen = false;
		g_msg.clear();
	}
	void AfterLoad() { Reset(); }

	bool PanelOpen() { return g_pageOpen; }

	int BookieRingOf(RE::TESObjectREFR* a_ref) { return BookieRing(a_ref); }   // 0.1.25 (members.cpp's guard)
	void OpenBoard(int a_ring, bool a_you)
	{
		if (casino::IniSetting("FightEnable", 1.0f) < 0.5f) return;
		g_pageMode = a_you && a_ring != 3 ? 2 : 1;   // 0.1.39: the page shows only what you asked the bookie for
		OpenPage(a_ring);
		if (a_you && g_pageOpen && a_ring != 3) OnMessage("me");   // (the Arena: you join the brawl or the tournament on the board)
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return false;
		if (casino::IniSetting("FightEnable", 1.0f) < 0.5f) return false;   // the whole Fight Club can be switched off in the ini
		// 0.1.21: one bookie per ring (his request) - the fist bookie offers the fist ring, the sword bookie the sword ring
		if (const int ring = BookieRing(a_ref)) {
			logger::info("fights: {} bookie activated (page ready: {})", ring == 2 ? "sword" : "fist", casino::FightPageReady() ? "yes" : "NO");
			g_pageMode = 1;   // 0.1.39: the board for a bet (fighting yourself: ask the bookie)
			OpenPage(ring);
			return true;
		}
		// the champions' plaque and the arena scoreboard: a point of interest, found by its place
		if (PoiNear(a_ref, "champions_plaque", 160.0f) || PoiNear(a_ref, "scoreboard", 160.0f) || PoiNear(a_ref, "champions_corner", 120.0f)) {
			logger::info("fights: the champions' plaque read");
			RecordsHud();
			return true;
		}
		return false;
	}

	bool OnMessage(const std::string& a_msg)
	{
		if (a_msg == "close") { ClosePage(); return true; }
		StopQuietBout();   // 0.1.39: your bet / your fight / your start comes first
		if (a_msg == "start") {
			if (g_ring == 3) TourneyStartMatch();   // 0.1.25: the next tournament match
			else BeginBout();
			return true;
		}
		if (a_msg == "me") {
			if (g_ring == 3) { g_msg = "In the Arena you fight by joining the tournament or the brawl."; Refresh(); return true; }
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { g_msg = "A fight is on already."; Refresh(); return true; }
			RefundOpenBets("The fight changed");
			g_card = MakeCard(kYou, g_ring == 2 ? kSwordRing : kFistRing);   // 0.1.24: the ring of the bookie you talk to
			if (!g_card.valid) { g_msg = "Nobody here can fight you now."; Refresh(); return true; }
			g_msg = std::format("{} waits in the ring for you. Entry {} gold, the winner's purse {} gold.", NameOf(g_card.b), FightFee(g_card.b), FightPurse(g_card.b));
			Refresh();
			return true;
		}
		// 0.1.25: "fol;<n>" = your n-th follower (as the page lists them) fights; "tjoin" = you enter the tournament;
		// "tset;<0|1>" = (ini TournamentAnyDay=1) a fist / sword tournament now
		if (a_msg.rfind("fol;", 0) == 0) {
			if (g_ring == 3) return true;
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { g_msg = "A fight is on already."; Refresh(); return true; }
			const auto list = FollowersHere();
			const int  n = std::atoi(a_msg.c_str() + 4);
			if (n < 0 || n >= int(list.size())) { g_msg = "That follower is not here."; Refresh(); return true; }
			RefundOpenBets("The fight changed");
			g_follower = list[n]->GetFormID();
			FollowerRec(g_follower);
			g_card = MakeCard(kFollower, g_ring == 2 ? kSwordRing : kFistRing);
			if (!g_card.valid) { g_msg = "Nobody here can fight your follower now."; Refresh(); return true; }
			g_msg = std::format("{} against {}. Entry {} gold, the purse {} gold. You may bet on {} only.", NameOf(kFollower), NameOf(g_card.b),
				FightFee(g_card.b), FightPurse(g_card.b), NameOf(kFollower));
			Refresh();
			return true;
		}
		if (a_msg == "tjoin") { TourneyJoin(); Refresh(); return true; }
		if (a_msg == "tskip") { TourneySkip(); Refresh(); return true; }   // 1.06
		if (a_msg == "bstart") { BrawlStart(); if (g_pageOpen) Refresh(); return true; }   // 0.1.26: the brawl (0.1.30f: the Arena)
		if (a_msg == "bjoin") { BrawlJoin(); return true; }                                 // 0.1.30f: you take a place
		if (a_msg.rfind("bbet;", 0) == 0) {
			const auto p2 = a_msg.find(';', 5);
			if (p2 != std::string::npos) BrawlBet(std::atoi(a_msg.c_str() + 5), std::clamp(std::atoi(a_msg.c_str() + p2 + 1), 1, 100000));
			return true;
		}
		if (a_msg.rfind("tset;", 0) == 0) {
			if (casino::IniSetting("TournamentAnyDay", 0.0f) > 0.5f && (!g_t.on || g_t.match >= kTMatches) && !BrawlRunning() &&
				(g_bout.phase == Phase::None || g_bout.phase == Phase::Over))
				TourneySetup(a_msg.size() > 5 && a_msg[5] == '1');
			Refresh();
			return true;
		}
		if (a_msg == "records") { ClosePage(); RecordsHud(); return true; }
		const auto p1 = a_msg.find(';');
		if (p1 != std::string::npos && a_msg.substr(0, p1) == "bet") {
			const auto p2 = a_msg.find(';', p1 + 1);
			if (p2 != std::string::npos) {
				const int side = std::clamp(std::atoi(a_msg.c_str() + p1 + 1), 0, 1);
				const int amount = std::clamp(std::atoi(a_msg.c_str() + p2 + 1), 1, 100000);
				PlaceBet(side, amount);
			}
			return true;
		}
		return false;
	}

	bool PageReady() { return casino::FightPageReady(); }
	bool PageShow(const std::string& a_json)
	{
		if (!casino::FightPage(a_json, true)) return false;
		g_pageOpen = true;
		return true;
	}

	// 0.1.21c: version 2 - the number of fighters first, then each one (8 in version 1, which is read and then put
	// back to the tier start: those ratings were all made at 1000 before the tiers existed)
	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kSaveRecord, 8)) return;   // 1.07: 8 = + what the house lent each kit   // 1.06: 7 = + today's tournament bracket   // 1.04: 6 = + each kit's punch modifier   // 0.1.25: version 3 = + followers, tournament days; 0.1.36c: 4 = + the ring kit; 0.1.42: 5 = + the form
		const std::int32_t n = kCount;
		a_intfc->WriteRecordData(n);
		for (auto& f : g_roster) {
			a_intfc->WriteRecordData(f.rating);
			a_intfc->WriteRecordData(f.wins);
			a_intfc->WriteRecordData(f.losses);
		}
		a_intfc->WriteRecordData(g_player.rating);
		a_intfc->WriteRecordData(g_player.wins);
		a_intfc->WriteRecordData(g_player.losses);
		a_intfc->WriteRecordData(g_champFist);
		a_intfc->WriteRecordData(g_champSword);
		// 0.1.25 (version 3): your followers' records, the days the tournaments were last played
		const std::int32_t nf = std::int32_t(g_followers.size());
		a_intfc->WriteRecordData(nf);
		for (const auto& [id, f] : g_followers) {
			a_intfc->WriteRecordData(id);
			a_intfc->WriteRecordData(f.rating);
			a_intfc->WriteRecordData(f.wins);
			a_intfc->WriteRecordData(f.losses);
		}
		a_intfc->WriteRecordData(g_tDone[0]);
		a_intfc->WriteRecordData(g_tDone[1]);
		// 0.1.36c (version 4): the ring kit of a bout that runs now - the armour taken off, the health modifier added
		const std::uint32_t nk = std::uint32_t(g_kits.size());
		a_intfc->WriteRecordData(nk);
		for (const auto& k : g_kits) {
			a_intfc->WriteRecordData(k.actor);
			const std::uint8_t rel = k.released ? 1 : 0;
			a_intfc->WriteRecordData(rel);
			a_intfc->WriteRecordData(k.hpDelta);
			const std::uint32_t na = std::uint32_t(k.armor.size());
			a_intfc->WriteRecordData(na);
			for (const auto id : k.armor) a_intfc->WriteRecordData(id);
		}
		// 0.1.42 (version 5): the form of each fighter, then yours
		const std::int32_t ns = kCount;
		a_intfc->WriteRecordData(ns);
		for (const auto& f : g_roster) { const std::int32_t v = f.streak; a_intfc->WriteRecordData(v); }
		const std::int32_t pv = g_player.streak;
		a_intfc->WriteRecordData(pv);
		// 1.04 (version 6): each kit's punch modifier (the kits in the same order as above)
		for (const auto& k : g_kits) a_intfc->WriteRecordData(k.dmgDelta);
		// 1.06 (version 7; his wish: "bracket should be active till day finishes"): today's tournament, so a load the same
		// day keeps it (a bout that was running is not kept: its match starts again)
		const std::uint8_t ton = g_t.on ? 1 : 0, tsw = g_t.sword ? 1 : 0, tyou = g_t.youIn ? 1 : 0;
		const std::int32_t tday = g_t.day, tmatch = g_t.match, tfee = g_t.fee, tchamp = g_t.champ;
		a_intfc->WriteRecordData(ton);
		a_intfc->WriteRecordData(tsw);
		a_intfc->WriteRecordData(tyou);
		a_intfc->WriteRecordData(tday);
		a_intfc->WriteRecordData(tmatch);
		a_intfc->WriteRecordData(tfee);
		a_intfc->WriteRecordData(tchamp);
		for (const int x : g_t.e) { const std::int32_t v = x; a_intfc->WriteRecordData(v); }
		for (const int x : g_t.w) { const std::int32_t v = x; a_intfc->WriteRecordData(v); }
		// 1.07 (version 8): what the house lent each kit (the kits in the same order as above) - a load takes it back
		for (const auto& k : g_kits) {
			const std::uint32_t nl = std::uint32_t(k.lent.size());
			a_intfc->WriteRecordData(nl);
			for (const auto id : k.lent) a_intfc->WriteRecordData(id);
		}
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
	{
		std::int32_t n = 8;
		if (a_version >= 2) a_intfc->ReadRecordData(n);
		if (n < 0 || n > 64) { logger::warn("fights: the saved Fight Club record looks wrong ({} fighters) - not read", n); return; }
		// 0.1.33 (review): a save from before 0.1.25 has the old 8-fighter record (v1) - it is read past, the ratings start fresh
		if (a_version < 2) logger::warn("fights: the save has the old Fight Club record (v{}) - the house fighters' ratings start fresh", a_version);
		for (int i = 0; i < n; ++i) {
			Fighter f;
			a_intfc->ReadRecordData(f.rating);
			a_intfc->ReadRecordData(f.wins);
			a_intfc->ReadRecordData(f.losses);
			if (a_version >= 2 && i < kCount) {
				g_roster[i].rating = f.rating;
				g_roster[i].wins = f.wins;
				g_roster[i].losses = f.losses;
			}
		}
		a_intfc->ReadRecordData(g_player.rating);
		a_intfc->ReadRecordData(g_player.wins);
		a_intfc->ReadRecordData(g_player.losses);
		a_intfc->ReadRecordData(g_champFist);
		a_intfc->ReadRecordData(g_champSword);
		if (g_champFist >= kCount && g_champFist != kChampYou) g_champFist = -1;
		if (g_champSword >= kCount && g_champSword != kChampYou) g_champSword = -1;
		if (a_version >= 3) {
			std::int32_t nf = 0;
			a_intfc->ReadRecordData(nf);
			g_followers.clear();
			for (int i = 0; i < nf && i < 64; ++i) {
				RE::FormID id = 0;
				Fighter    f{ "follower", kPlayerStartRating, 0, 0, true, true };
				a_intfc->ReadRecordData(id);
				a_intfc->ReadRecordData(f.rating);
				a_intfc->ReadRecordData(f.wins);
				a_intfc->ReadRecordData(f.losses);
				RE::FormID now = 0;
				if (id && a_intfc->ResolveFormID(id, now)) g_followers.emplace_back(now, f);
			}
			a_intfc->ReadRecordData(g_tDone[0]);
			a_intfc->ReadRecordData(g_tDone[1]);
		}
		g_kits.clear();
		std::vector<int> kitPos;   // 1.04: saved kit -> its place in g_kits (-1: its actor is gone)
		if (a_version >= 4) {   // 0.1.36c: the ring kit (Reset after the load gives it all back)
			std::uint32_t nk = 0;
			a_intfc->ReadRecordData(nk);
			for (std::uint32_t i = 0; i < nk && i < 4096; ++i) {   // 1.04 (review): every saved kit is read (16 cut the record short)
				Kit k;
				std::uint8_t rel = 0;
				std::uint32_t na = 0;
				a_intfc->ReadRecordData(k.actor);
				a_intfc->ReadRecordData(rel);
				a_intfc->ReadRecordData(k.hpDelta);
				a_intfc->ReadRecordData(na);
				for (std::uint32_t j = 0; j < na && j < 64; ++j) {
					RE::FormID id = 0, now = 0;
					a_intfc->ReadRecordData(id);
					if (id && a_intfc->ResolveFormID(id, now)) k.armor.push_back(now);
				}
				k.released = rel != 0;
				RE::FormID now = 0;
				if (k.actor && a_intfc->ResolveFormID(k.actor, now)) { k.actor = now; g_kits.push_back(std::move(k)); kitPos.push_back(int(g_kits.size()) - 1); }
				else kitPos.push_back(-1);
			}
		}
		if (a_version >= 5) {   // 0.1.42: the form (wins / losses in a row) of each fighter, then yours
			std::int32_t ns = 0;
			a_intfc->ReadRecordData(ns);
			for (std::int32_t i = 0; i < ns && i < 64; ++i) {
				std::int32_t v = 0;
				a_intfc->ReadRecordData(v);
				if (i < kCount) g_roster[i].streak = v;
			}
			std::int32_t pv = 0;
			a_intfc->ReadRecordData(pv);
			g_player.streak = pv;
		}
		if (a_version >= 6)   // 1.04: each kit's punch modifier (Reset after the load takes it back)
			for (const int pos : kitPos) {
				float d = 0.0f;
				a_intfc->ReadRecordData(d);
				if (pos >= 0) g_kits[std::size_t(pos)].dmgDelta = d;
			}
		if (a_version >= 7) {   // 1.06: today's tournament
			std::uint8_t  ton = 0, tsw = 0, tyou = 0;
			std::int32_t  tday = -1, tmatch = 0, tfee = 0, tchamp = -9;
			Tourney       t;
			a_intfc->ReadRecordData(ton);
			a_intfc->ReadRecordData(tsw);
			a_intfc->ReadRecordData(tyou);
			a_intfc->ReadRecordData(tday);
			a_intfc->ReadRecordData(tmatch);
			a_intfc->ReadRecordData(tfee);
			a_intfc->ReadRecordData(tchamp);
			for (auto& x : t.e) { std::int32_t v = 0; a_intfc->ReadRecordData(v); x = v; }
			for (auto& x : t.w) { std::int32_t v = -9; a_intfc->ReadRecordData(v); x = v; }
			t.on = ton != 0; t.sword = tsw != 0; t.youIn = tyou != 0; t.day = tday; t.match = std::clamp(int(tmatch), 0, kTMatches); t.fee = tfee; t.champ = tchamp;
			if (t.on) {
				g_t = t;   // (OpenArena drops it once the day is over)
				logger::info("fights: today's {} tournament read from the save (match {} of {}{})", StyleName(g_t.sword), g_t.match + 1, kTMatches, g_t.youIn ? ", you are in" : "");
			}
		}
		if (a_version >= 8)   // 1.07: what the house lent (Reset after the load: taken back once he stands)
			for (const int pos : kitPos) {
				std::uint32_t nl = 0;
				a_intfc->ReadRecordData(nl);
				for (std::uint32_t j = 0; j < nl && j < 64; ++j) {
					RE::FormID id = 0, now = 0;
					a_intfc->ReadRecordData(id);
					if (pos >= 0 && id && a_intfc->ResolveFormID(id, now)) g_kits[std::size_t(pos)].lent.push_back(now);
				}
			}
		SeedRecords();   // 0.1.42: an older save with fighters still at 0 - 0
		logger::info("fights: Fight Club record read (version {}, {} fighters{})", a_version, n, a_version < 2 ? ", ratings back to the tier start" : "");
	}

	void ShowRecords() { RecordsHud(); }

	// -------------------------------------------------------------------- the B key by a bookie (0.1.20b)
	namespace
	{
		// the ring of the bookie standing near the player, 0 = none (cached: this is asked on every key press)
		int NearBookieRing(float a_radius = 350.0f)
		{
			static double checkedAt = 0;
			static int    cachedCell = -1;
			static int    cached = 0;
			auto* player = PlayerActor();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell) return 0;
			const int cellId = int(cell->GetFormID());
			if (checkedAt > 0 && cachedCell == cellId && Now() - checkedAt < 0.5) return cached;
			checkedAt = Now();
			cachedCell = cellId;
			cached = 0;
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				if (a_ref->GetDistance(player) >= a_radius) return RE::BSContainer::ForEachResult::kContinue;
				if (const int ring = BookieRing(a_ref)) {
					cached = ring;
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return cached;
		}
	}

	bool WantsKey()
	{
		return casino::IniSetting("FightEnable", 1.0f) > 0.5f && !g_pageOpen && g_bout.phase == Phase::None && NearBookieRing() != 0;
	}
	bool OpenFromKey()
	{
		if (casino::IniSetting("FightEnable", 1.0f) < 0.5f) return false;
		const int ring = NearBookieRing();
		if (!ring) return false;
		logger::info("fights: the bookie's key (B) was pressed at the {} ring", ring == 2 ? "sword" : "fist");
		g_pageMode = 1;   // 0.1.39
		OpenPage(ring);
		return true;
	}

	// -------------------------------------------------------------------- the self test (ini FightSelfTest=1)
	void SelfTest()
	{
		Init();
		auto* player = PlayerActor();
		auto* cell = player ? player->GetParentCell() : nullptr;
		const char* cellId = cell ? cell->GetFormEditorID() : nullptr;
		logger::info("fights: SELF TEST in cell {} (gold {})", cellId && *cellId ? cellId : "?", casino::Gold());
		int bodies = 0;
		for (int i = 0; i < kCount; ++i) {
			const bool ok = Body(i) != nullptr;
			bodies += ok ? 1 : 0;
			logger::info("fights: fighter {} {} rating {:.0f} ({} - {}) body {}", i + 1, NameOf(i), g_roster[i].rating,
				g_roster[i].wins, g_roster[i].losses, ok ? "ok" : "MISSING");
		}
		const Ring fist = FindRing(false), sword = FindRing(true);
		logger::info("fights: rings: fist {} at ({:.0f}, {:.0f}), sword {}", fist.found ? fist.cell : "NOT FOUND",
			fist.center.x, fist.center.y, sword.found ? "found" : "NOT FOUND");
		int bookies = 0;
		if (cell) {
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				const int ring = BookieRing(a_ref);
				if (!ring) return RE::BSContainer::ForEachResult::kContinue;
				++bookies;
				const auto p = a_ref->GetPosition();
				logger::info("fights: {} bookie here at ({:.0f}, {:.0f}, {:.0f})", ring == 2 ? "sword" : "fist", p.x, p.y, p.z);
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		logger::info("fights: {} bookies in this cell, {} of the {} fighter bodies found", bookies, bodies, kCount);
		g_card = MakeCard(0, kFistRing);
		logger::info("fights: the fist card would be {} vs {}", NameOf(g_card.a), NameOf(g_card.b));
		if (!casino::FightPageReady()) {
			logger::error("fights: SELF TEST FAILED - the fight page view is not ready (Magelight UI)");
			casino::ShowHud("Fight Club self test: the page view is not ready.");
			return;
		}
		g_pageOpen = true;
		const bool shown = casino::FightPage(PageJson(), true);
		logger::info("fights: SELF TEST page: {}", shown ? "asked for, it should be on screen now" : "FAILED to show");
		casino::ShowHud(shown ? "Fight Club self test: the odds board is open." : "Fight Club self test: the board did not open.");
	}
}
