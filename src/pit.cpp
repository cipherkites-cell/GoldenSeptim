// The Golden Septim: the Bloodmoon Pit (1.06) - the Beast Pit. See pit.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "pit.h"
#include "members.h"
#include "crowd.h"
#include "extras.h"
#include "dwheel.h"   // 1.06: the Daedric Wheel's page
#include "gauntlet.h"   // 1.06: the Gauntlet
#include "race.h"   // 1.06: the mudcrab race (the Pitmaster's second tab)

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <random>
#include <string>
#include <vector>
#undef GetObject   // (windows.h: GetObject -> GetObjectW, which hid Variable::GetObject)

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);
	void RunGame(std::function<void()> a_task);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);   // (a sound of the plugin)
}

namespace casino::pit
{
	namespace
	{
		namespace L = casino::layout;
		namespace ML = MAGELIGHT_API;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		std::mt19937 g_rng{ std::random_device{}() };
		double       RandUnit() { return std::uniform_real_distribution<double>(0.0, 1.0)(g_rng); }
		std::string  Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}
		template <class T>
		T* Form(std::uint32_t a_local)
		{
			const auto id = a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
			return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
		}

		// ---------------------------------------------------------------- the beasts (Skyrim.esm creatures, fixed level)
		// power: a rough fighting worth of one beast (health x damage, wolf = 2). Tune with the log's results.
		struct Beast { const char* one; const char* many; RE::FormID base; float power; };
		// 1.06: the plugin's copies (NPC_BEAST_0..12, no animal factions: they fight only each other); base = the original
		constexpr std::array<std::uint32_t, 13> kBeastLocal = { L::kBase_NPC_BEAST_0, L::kBase_NPC_BEAST_1, L::kBase_NPC_BEAST_2, L::kBase_NPC_BEAST_3,
			L::kBase_NPC_BEAST_4, L::kBase_NPC_BEAST_5, L::kBase_NPC_BEAST_6, L::kBase_NPC_BEAST_7, L::kBase_NPC_BEAST_8, L::kBase_NPC_BEAST_9,
			L::kBase_NPC_BEAST_10, L::kBase_NPC_BEAST_11, L::kBase_NPC_BEAST_12 };
		constexpr std::array kBeasts = {
			Beast{ "Skeever", "Skeevers", 0x023AB7, 0.8f },          // 0
			Beast{ "Fox", "Foxes", 0x0829B3, 1.0f },                // 1
			Beast{ "Wolf", "Wolves", 0x023ABE, 2.0f },               // 2
			Beast{ "Ice Wolf", "Ice Wolves", 0x023ABF, 3.2f },       // 3
			Beast{ "Horker", "Horkers", 0x023AB1, 3.5f },            // 4
			Beast{ "Spriggan", "Spriggans", 0x023AB9, 5.5f },        // 5
			Beast{ "Black Bear", "Black Bears", 0x023A8A, 6.0f },    // 6
			Beast{ "Sabre Cat", "Sabre Cats", 0x023AB5, 6.5f },      // 7
			Beast{ "Cave Bear", "Cave Bears", 0x023A8B, 9.0f },      // 8
			Beast{ "Snow Sabre Cat", "Snow Sabre Cats", 0x023AB6, 9.5f },   // 9
			Beast{ "Troll", "Trolls", 0x023ABA, 10.0f },             // 10
			Beast{ "Snow Bear", "Snow Bears", 0x023A8C, 11.0f },     // 11
			Beast{ "Frost Troll", "Frost Trolls", 0x023ABB, 14.0f }, // 12
		};
		RE::FormID BeastId(const Beast& a_b)   // 1.06: ours (the copy), or the original if the plugin has none
		{
			for (std::size_t i = 0; i < kBeasts.size(); ++i)
				if (kBeasts[i].base == a_b.base) {
					const auto id = casino::FastFormID(kBeastLocal[i], L::kPlugin);
					return id ? id : a_b.base;
				}
			return a_b.base;
		}
		enum : int { kSkeever, kFox, kWolf, kIceWolf, kHorker, kSpriggan, kBear, kSabre, kCaveBear, kSnowSabre, kTroll, kSnowBear, kFrostTroll };
		struct Side { int beast = 0, count = 1; };
		struct Bout { Side a, b; const char* note; };
		// the fights the Pitmaster can put on the card (his wish: groups against one big beast, close fights, long shots)
		const std::vector<Bout>& Bouts()
		{
			static const std::vector<Bout> v = {
				{ { kWolf, 3 }, { kCaveBear, 1 }, "the pack against the bear" },
				{ { kWolf, 2 }, { kBear, 1 }, nullptr },
				{ { kSkeever, 6 }, { kSabre, 1 }, "a swarm" },
				{ { kTroll, 1 }, { kCaveBear, 1 }, "heavyweights" },
				{ { kIceWolf, 2 }, { kSabre, 1 }, nullptr },
				{ { kFrostTroll, 1 }, { kBear, 2 }, nullptr },   // 1.07: back on the card (the plugin gives it the troll's package list - it patrolled)
				{ { kWolf, 2 }, { kWolf, 2 }, "pack against pack" },
				{ { kSnowSabre, 1 }, { kTroll, 1 }, nullptr },
				{ { kFox, 4 }, { kWolf, 2 }, nullptr },
				{ { kHorker, 1 }, { kWolf, 2 }, nullptr },
				{ { kSpriggan, 1 }, { kWolf, 3 }, nullptr },
				{ { kCaveBear, 1 }, { kSabre, 2 }, nullptr },
				{ { kTroll, 1 }, { kWolf, 5 }, "a long night for the troll" },
				{ { kSnowBear, 1 }, { kSnowSabre, 1 }, "kings of the snow" },
				{ { kSabre, 1 }, { kBear, 1 }, nullptr },
				{ { kSkeever, 4 }, { kFox, 3 }, "vermin night" },
			};
			return v;
		}
		std::string SideName(const Side& a_s)
		{
			const auto& b = kBeasts[a_s.beast];
			return a_s.count == 1 ? std::string(b.one) : std::format("{} {}", a_s.count, b.many);
		}
		float Strength(const Side& a_s) { return kBeasts[a_s.beast].power * std::pow(float(a_s.count), casino::IniSetting("PitGroupPower", 1.4f)); }

		struct Card { Bout bout{}; float pa = 0.5f, multA = 1.9f, multB = 1.9f; };
		std::vector<Card> g_cards;
		void MakeCards()
		{
			g_cards.clear();
			std::vector<int> idx(Bouts().size());
			for (int i = 0; i < int(idx.size()); ++i) idx[i] = i;
			std::shuffle(idx.begin(), idx.end(), g_rng);
			const float edge = std::clamp(casino::IniSetting("PitEdge", 0.06f), 0.0f, 0.5f), k = casino::IniSetting("PitOddsSharpness", 1.2f);
			for (int n = 0; n < 3 && n < int(idx.size()); ++n) {
				Card c;
				c.bout = Bouts()[idx[n]];
				if (RandUnit() < 0.5) std::swap(c.bout.a, c.bout.b);   // (which side is on the left)
				const float sa = std::pow(Strength(c.bout.a), k), sb = std::pow(Strength(c.bout.b), k);
				c.pa = std::clamp(sa / (sa + sb), 0.08f, 0.92f);
				c.multA = std::clamp((1.0f - edge) / c.pa, 1.1f, 12.0f);
				c.multB = std::clamp((1.0f - edge) / (1.0f - c.pa), 1.1f, 12.0f);
				g_cards.push_back(c);
			}
		}

		// ---------------------------------------------------------------- 1.06 effects (his pick, idea 11)
		// the beasts come out of a summoning portal; the gong at the release; a big beast falling shakes the floor; the
		// last kill of a fight in slow motion for a moment (PitSlowMotion: 0 = off); the crowd roars
		constexpr RE::FormID kSummonArt = 0x03F811;     // SummonTargetFX
		constexpr RE::FormID kPortalSound = 0x04E792;   // MAGConjurePortalSD
		void SoundAt(RE::FormID a_sndr, const RE::NiPoint3& a_at)
		{
			if (casino::IniSetting("Sounds", 1.0f) < 0.5f) return;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle h;
			audio->GetSoundHandle(h, form);
			if (!h.IsValid()) return;
			h.SetPosition(a_at);
			h.SetVolume(std::clamp(casino::IniSetting("SoundVolume", 1.0f), 0.0f, 1.0f));
			h.Play();
		}
		double g_slowUntil = 0;
		void   SlowMotion(bool a_on)
		{
			auto* t = RE::BSTimer::GetSingleton();
			if (!t) return;
			if (a_on) {
				const float k = std::clamp(casino::IniSetting("PitSlowMotion", 0.35f), 0.0f, 1.0f);
				if (k <= 0.0f || k >= 1.0f) return;
				t->SetGlobalTimeMultiplier(k, true);
				g_slowUntil = Now() + std::clamp(double(casino::IniSetting("PitSlowSeconds", 1.4f)), 0.2, 5.0);
			} else if (g_slowUntil > 0) {
				g_slowUntil = 0;
				t->SetGlobalTimeMultiplier(1.0f, true);
			}
		}

		// ---------------------------------------------------------------- the fight
		enum class Phase { None, Release, Fight, Over };
		struct Fighter { RE::ActorHandle h; int side = 0; double deadAt = 0; bool gone = false; float power = 1.0f; double kickAt = 0; };   // 1.06: + kickAt (last new target)   // 1.06: + power (a big one shakes the floor)
		struct Fight
		{
			Phase   phase = Phase::None;
			Card    card{};
			int     betSide = -1, stake = 0;
			double  at = 0, checkAt = 0, overAt = 0;
			int     winner = -1;
			std::vector<Fighter> beasts;
		} g_fight;

		RE::TESObjectREFR* Mark(std::uint32_t a_local) { return Form<RE::TESObjectREFR>(a_local); }
		RE::TESObjectCELL* PitCell()
		{
			auto* m = Mark(L::kBase_PITMARK_A);
			return m ? m->GetParentCell() : nullptr;
		}
		bool PlayerInPit()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* c = PitCell();
			return p && c && p->GetParentCell() == c;
		}
		RE::NiPoint3 PitMiddle()
		{
			auto* a = Mark(L::kBase_PITMARK_A); auto* b = Mark(L::kBase_PITMARK_B);
			if (!a || !b) return {};
			const auto p = a->GetPosition(), q = b->GetPosition();
			return { (p.x + q.x) / 2, (p.y + q.y) / 2, p.z };
		}
		// 1.06 (his test: the game crashed 4.5 s after a fight ended, as the beasts were taken away): the winners were
		// still in combat when they were switched off. Now every beast stops fighting when the fight ends (Calm), and the
		// taking away is two steps a moment apart: switched off (Despawn), then deleted (g_toDelete, the next tick)
		std::vector<RE::ActorHandle> g_toDelete;
		double                       g_deleteAt = 0;
		void Calm(RE::Actor* a)
		{
			if (!a || a->IsDead()) return;
			if (a->IsInCombat()) a->StopCombat();
		}
		void Despawn(Fighter& a_f)
		{
			if (a_f.gone) return;
			a_f.gone = true;
			if (auto a = a_f.h.get(); a) {
				Calm(a.get());
				a->Disable();
				g_toDelete.push_back(a_f.h);
			}
		}
		void DespawnAll() { for (auto& f : g_fight.beasts) Despawn(f); g_fight.beasts.clear(); g_deleteAt = Now() + 0.6; }
		void DeleteTick()
		{
			if (g_toDelete.empty() || Now() < g_deleteAt || !PlayerInPit()) return;   // (never while rooms change)
			if (auto* ui = RE::UI::GetSingleton(); !ui || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) return;
			for (auto& h : g_toDelete) if (auto a = h.get(); a) a->SetDelete(true);
			g_toDelete.clear();
		}
		// 1.06 (his test: "beast fights ending very fast" - 3 foxes vs 4 skeevers took 7 s): more health (PitBeastHealth,
		// default x3), so a fight lasts about half a minute to a minute. Given at the gong (the beasts are in by then)
		void Toughen(RE::Actor* a)
		{
			auto* av = a ? a->AsActorValueOwner() : nullptr;
			if (!av || a->IsDead()) return;
			// 1.07b (his test: "the trolls regenerate health too fast - almost impossible to lose"): a troll heals a share of
			// his health every second, and his health is x3 here - x3 the healing too. In the Pit the beasts heal
			// PitBeastRegen (0 = not at all, 1 = as in the wild) of it, as the Fight Club's fighters (FightNoRegen)
			const float regen = std::clamp(casino::IniSetting("PitBeastRegen", 0.0f), 0.0f, 1.0f);
			if (regen < 1.0f) {
				av->SetBaseActorValue(RE::ActorValue::kHealRate, av->GetBaseActorValue(RE::ActorValue::kHealRate) * regen);
				av->SetBaseActorValue(RE::ActorValue::kCombatHealthRegenMultiply, av->GetBaseActorValue(RE::ActorValue::kCombatHealthRegenMultiply) * regen);
			}
			const float k = std::clamp(casino::IniSetting("PitBeastHealth", 3.0f), 0.5f, 20.0f);
			const float base = av->GetBaseActorValue(RE::ActorValue::kHealth);
			if (k == 1.0f || base <= 0.0f) return;
			av->SetBaseActorValue(RE::ActorValue::kHealth, base * k);
			av->RestoreActorValue(RE::ActorValue::kHealth, 1.0e6f);   // (full)
		}
		RE::TESFaction* Team(int a_side) { return Form<RE::TESFaction>(a_side ? L::kBase_FACT_PITTEAM_B : L::kBase_FACT_PITTEAM_A); }
		bool Spawn(const Side& a_side, int a_sideNo, std::uint32_t a_mark)
		{
			auto* mark = Mark(a_mark);
			auto* base = RE::TESForm::LookupByID<RE::TESNPC>(BeastId(kBeasts[a_side.beast]));
			if (!mark || !base) { logger::warn("pit: no mark or no beast base ({:X})", kBeasts[a_side.beast].base); return false; }
			const auto  c = mark->GetPosition();
			const float yaw = mark->GetAngleZ(), fx = std::sin(yaw), fy = std::cos(yaw);   // facing (into the pit)
			for (int i = 0; i < a_side.count; ++i) {
				auto ref = mark->PlaceObjectAtMe(base, false);
				auto* a = ref ? ref->As<RE::Actor>() : nullptr;
				if (!a) continue;
				// in a small fan behind the mark: across the facing line, and a step back for each row
				const float across = (float(i % 3) - float((std::min)(a_side.count, 3) - 1) / 2.0f) * 90.0f, back = float(i / 3) * 80.0f;
				a->SetPosition({ c.x + fy * across - fx * back, c.y - fx * across - fy * back, c.z + 10.0f }, true);
				a->SetHeading(yaw);
				if (auto* av = a->AsActorValueOwner()) {
					av->SetActorValue(RE::ActorValue::kAggression, 0.0f);   // (nobody but the other side: not you, not the crowd)
					av->SetActorValue(RE::ActorValue::kConfidence, 4.0f);   // foolhardy: they do not run
				}
				if (auto* team = Team(a_sideNo)) a->AddToFaction(team, 0);   // 1.06: friends with their side, enemies of the other
				g_fight.beasts.push_back({ a->GetHandle(), a_sideNo, 0.0, false, kBeasts[a_side.beast].power });
				if (auto* art = RE::TESForm::LookupByID<RE::BGSArtObject>(kSummonArt); art && casino::IniSetting("PitPortal", 1.0f) > 0.5f)
					a->ApplyArtObject(art, 2.5f);   // 1.06: out of a summoning portal
			}
			SoundAt(kPortalSound, c);   // 1.06
			return true;
		}
		RE::Actor* Enemy(const Fighter& a_f)   // the nearest living beast of the other side
		{
			auto me = a_f.h.get();
			if (!me) return nullptr;
			RE::Actor* best = nullptr;
			float      bd = 1e9f;
			for (auto& o : g_fight.beasts) {
				if (o.side == a_f.side || o.gone) continue;
				auto a = o.h.get();
				if (!a || a->IsDead()) continue;
				const float d = a->GetPosition().GetDistance(me->GetPosition());
				if (d < bd) { bd = d; best = a.get(); }
			}
			return best;
		}
		int Alive(int a_side)
		{
			int n = 0;
			for (auto& f : g_fight.beasts)
				if (f.side == a_side && !f.gone)
					if (auto a = f.h.get(); a && !a->IsDead()) ++n;
			return n;
		}

		// ---------------------------------------------------------------- the page
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_page = 0;
		bool                     g_pageReady = false, g_pageOpen = false;
		std::string              g_msg;
		const char*              g_mode = "fight";   // 1.06: the host you spoke to (fight, race, gaunt) - his game only
		std::string PageJson()
		{
			std::string cards;
			for (const auto& c : g_cards) {
				if (!cards.empty()) cards += ",";
				cards += std::format(R"({{"a":"{}","b":"{}","pa":{:.2f},"pb":{:.2f},"note":"{}"}})", Esc(SideName(c.bout.a)), Esc(SideName(c.bout.b)),
					c.multA, c.multB, c.bout.note ? Esc(c.bout.note) : "");
			}
			return std::format(R"({{"mode":"{}","gold":{},"max":{},"busy":{},"msg":"{}","cards":[{}],"race":{},"gaunt":{}}})", g_mode, casino::Gold(), (std::max)(0, casino::members::FightMax()),
				g_fight.phase != Phase::None || race::Busy() || gauntlet::Busy() ? "true" : "false", Esc(g_msg), cards, race::CardJson(), gauntlet::CardJson());
		}
		void Refresh() { if (g_ui && g_page && g_pageOpen) g_ui->InvokeJS(g_page, ("window.gsPit && window.gsPit(" + PageJson() + ")").c_str()); }
		void ClosePage()
		{
			if (!g_ui || !g_page) return;
			if (g_pageOpen && g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_pageOpen = false;
			g_ui->ShowView(g_page, false);
		}
		void Say(const std::string& a_text) { if (!casino::extras::Toast(a_text)) casino::ShowHud(a_text); }

		void StartFight(int a_card, int a_side, int a_stake)
		{
			if (a_card < 0 || a_card >= int(g_cards.size()) || g_fight.phase != Phase::None || race::Busy() || gauntlet::Busy()) return;
			const Card c = g_cards[a_card];
			if (a_stake > 0) {
				if (a_stake > casino::members::FightMax()) { g_msg = std::format("Your limit here is {} gold.", casino::members::FightMax()); Refresh(); return; }
				if (!casino::members::CanPlay(a_stake, true)) { ClosePage(); return; }
				if (!casino::TakeGold(a_stake)) { g_msg = "You do not have that much gold."; Refresh(); return; }
				casino::members::AddWagered(a_stake);
			}
			ClosePage();
			g_fight = {};
			g_fight.card = c;
			g_fight.betSide = a_stake > 0 ? a_side : -1;
			g_fight.stake = a_stake;
			const bool okA = Spawn(c.bout.a, 0, L::kBase_PITMARK_A), okB = Spawn(c.bout.b, 1, L::kBase_PITMARK_B);
			if (!okA || !okB || g_fight.beasts.empty()) {
				DespawnAll();
				if (a_stake > 0) casino::AddGold(a_stake);
				Say("The beasts would not come out of their cages. Your gold is back.");
				g_fight = {};
				return;
			}
			g_fight.phase = Phase::Release;
			g_fight.at = Now();
			logger::info("pit: {} vs {} (odds x{:.2f} / x{:.2f}, p {:.2f}) - your bet {} on {}", SideName(c.bout.a), SideName(c.bout.b), c.multA, c.multB, c.pa,
				a_stake, a_stake > 0 ? (a_side ? SideName(c.bout.b) : SideName(c.bout.a)) : "nobody");
			Say(std::format("{} against {}! Release the beasts!", SideName(c.bout.a), SideName(c.bout.b)));
			casino::crowd::Cheer(PitMiddle(), 1, true);
		}
		void EndFight(int a_winner, const char* a_why)
		{
			auto& f = g_fight;
			f.phase = Phase::Over;
			f.overAt = Now();
			f.winner = a_winner;
			for (auto& b : f.beasts) if (auto a = b.h.get(); a && !b.gone) Calm(a.get());   // 1.06: the winners stop fighting
			const Card& c = f.card;
			logger::info("pit: over - {} ({})", a_winner < 0 ? "no winner" : a_winner ? SideName(c.bout.b) : SideName(c.bout.a), a_why);
			if (a_winner < 0) {
				if (f.stake > 0) casino::AddGold(f.stake);
				Say(f.stake > 0 ? "No winner - the Pitmaster gives your stake back." : "No winner tonight.");
				return;
			}
			const std::string who = a_winner ? SideName(c.bout.b) : SideName(c.bout.a);
			casino::crowd::Cheer(PitMiddle(), 2, true);
			if (f.stake > 0 && f.betSide == a_winner) {
				const int pay = int(std::lround(float(f.stake) * (a_winner ? c.multB : c.multA)));
				casino::AddGold(pay);
				casino::members::AddWon(pay - f.stake, "the Beast Pit");
				Say(std::format("{} win! You collect {} gold.", who, pay));
			} else if (f.stake > 0) Say(std::format("{} win. Your {} gold stays with the house.", who, f.stake));
			else Say(std::format("{} win!", who));
			MakeCards();   // the next card
		}
	}

	bool Busy() { return g_fight.phase != Phase::None || race::Busy() || gauntlet::Busy(); }   // 1.06: one show at a time in the Pit

	namespace
	{
		// a save made during a fight keeps its spawned beasts: when you come into the Pit and no fight is on, any beast of
		// ours standing there is taken away (once per visit)
		// 1.06 (his test: the game crashed when he left the Pit during a fight): nothing is switched off or deleted while
		// the game changes rooms. Leaving only forgets the beasts (g_leftover); they are taken away the next time you are
		// in the Pit, 2.5 s after you arrived, when no loading screen is up. Also the Gauntlet's undead (gauntlet.cpp).
		std::vector<RE::ActorHandle> g_leftover;
		bool Loading()
		{
			auto* ui = RE::UI::GetSingleton();
			return !ui || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
		}
		// 1.06 (his test: "2nd dremora for beast not there", "black market still don't talk"): as you come into the Pit, the
		// log says where each of its people is (seats.cpp StaffHome brings a lost one back)
		void LogHosts()
		{
			struct H { std::uint32_t ref; const char* what; };
			static constexpr H kH[] = { { L::kBase_REF_PITMASTER, "Pitmaster" }, { L::kBase_REF_CRABKEEPER, "Crab Keeper" },
				{ L::kBase_REF_GAUNTLETMASTER, "Gauntlet Master" }, { L::kBase_REF_TRADER_PIT, "Black Market trader" }, { L::kBase_REF_BARKEEP_PIT, "Pit bartender" } };
			auto* cell = PitCell();
			for (const auto& h : kH) {
				auto* a = Form<RE::Actor>(h.ref);
				if (!a) { logger::warn("pit: the {} is not in the game (plugin out of date?)", h.what); continue; }
				auto*       spot = a->GetLinkedRef(nullptr);
				const auto  p = a->GetPosition();
				const float d = spot ? std::hypot(p.x - spot->GetPosition().x, p.y - spot->GetPosition().y) : -1.0f;
				auto*       vf = a->GetVendorFaction();
				logger::info("pit: {} ({}) - {}{}{}{}, {:.0f} from his place{}", h.what, a->GetDisplayFullName(), a->GetParentCell() == cell ? "here" : "ELSEWHERE",
					a->IsDisabled() ? ", OFF" : "", a->IsDead() ? ", DEAD" : "", a->Is3DLoaded() ? "" : ", no 3D", d,
					vf ? std::format(", vendor faction {:08X}", vf->GetFormID()) : std::string());
			}
		}
		void CleanOrphans()
		{
			static RE::TESObjectCELL* last = nullptr;
			static double             due = 0;
			auto*                     p = RE::PlayerCharacter::GetSingleton();
			auto*                     cell = p ? p->GetParentCell() : nullptr;
			if (cell != last) { last = cell; due = (cell && cell == PitCell()) ? Now() + 2.5 : 0; return; }
			if (due == 0 || Now() < due || Loading() || !p->Is3DLoaded()) return;
			due = 0;
			LogHosts();   // 1.06
			int n = 0;
			for (auto& h : g_leftover)
				if (auto a = h.get(); a && !a->IsDisabled()) { Calm(a.get()); a->Disable(); a->SetDelete(true); ++n; }
			g_leftover.clear();
			n += gauntlet::CleanLeftovers();
			if (g_fight.phase == Phase::None)
				cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
					auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
					auto* base = a ? a->GetActorBase() : nullptr;
					if (base && !a->IsDisabled())
						for (const auto& b : kBeasts)
							if (base->GetFormID() == BeastId(b)) { a->Disable(); a->SetDelete(true); ++n; break; }
					return RE::BSContainer::ForEachResult::kContinue;
				});
			if (n) logger::info("pit: {} beast(s)/undead left from an old show taken away", n);
		}
	}

	// 1.06 (his test: "black market still don't talk"): if talking to the Black Market trader opens no conversation, his
	// shop opens at once (Papyrus Actor.ShowBarterMenu)
	namespace
	{
		RE::ActorHandle g_barterWho;
		double          g_barterAt = 0;
		void BarterTick()
		{
			if (g_barterAt == 0 || Now() < g_barterAt) return;
			g_barterAt = 0;
			auto a = g_barterWho.get();
			auto* ui = RE::UI::GetSingleton();
			if (!a || !ui || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::BarterMenu::MENU_NAME)) return;
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm) return;
			RE::BSScript::Variable self;
			RE::BSScript::PackValue(std::addressof(self), a.get());
			auto obj = self.GetObject();
			if (!obj) { logger::warn("pit: the trader has no script object - no shop"); return; }
			auto* args = RE::MakeFunctionArguments();
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
			const bool ok = vm->DispatchMethodCall1(obj, "ShowBarterMenu", args, result);
			logger::info("pit: no conversation with the trader - his shop opens directly ({})", ok ? "ok" : "failed");
		}
	}

	namespace
	{
		// 1.06 (his wish: "show beast hp-s during fight"): the beast board (pithud.html), one bar per beast, per side
		ML::ViewId g_hud = 0;
		bool       g_hudReady = false, g_hudShown = false;
		double     g_hudAt = 0;
		void HudTick()
		{
			if (!g_ui || !g_hud || !g_hudReady) return;
			const auto& f = g_fight;
			const bool on = f.phase != Phase::None && PlayerInPit() && casino::IniSetting("PitHealthBoard", 1.0f) >= 0.5f;
			if (on != g_hudShown) { g_ui->ShowView(g_hud, on); g_hudShown = on; if (!on) g_ui->InvokeJS(g_hud, "window.gsPitHud && window.gsPitHud({})"); }
			if (!on) return;
			const double now = Now();
			if (now < g_hudAt) return;
			g_hudAt = now + 0.2;
			std::string sides;
			for (int s = 0; s < 2; ++s) {
				std::string l;
				for (const auto& b : f.beasts) {
					if (b.side != s) continue;
					auto  a = b.h.get();
					const bool dead = !a || b.gone || a->IsDead();
					float h = 0.0f;
					if (!dead) {
						const float mx = a->GetActorValueMax(RE::ActorValue::kHealth);
						h = mx > 0 ? std::clamp(a->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) / mx, 0.0f, 1.0f) : 0.0f;
					}
					l += std::format(R"({}{{"h":{:.3f},"d":{}}})", l.empty() ? "" : ",", h, dead ? "true" : "false");
				}
				const auto& side = s == 0 ? f.card.bout.a : f.card.bout.b;
				sides += std::format(R"({}{{"n":"{}","mine":{},"l":[{}]}})", s ? "," : "", Esc(SideName(side)), f.betSide == s && f.stake > 0 ? "true" : "false", l);
			}
			g_ui->InvokeJS(g_hud, ("window.gsPitHud && window.gsPitHud({\"sides\":[" + sides + "]})").c_str());
		}
	}
	namespace
	{
		// 1.06 (his test: "whole crowd started trying to attack them, they calmed only after fight ended"): while a show is
		// on, anyone in combat outside the ring (guests, hosts, followers) is calmed; inside the ring (the beasts, the
		// Gauntlet's undead, you) nobody is touched
		void CrowdGuard()
		{
			static double next = 0;
			const double now = Now();
			if (now < next || casino::IniSetting("PitCrowdGuard", 1.0f) < 0.5f) return;
			next = now + 0.5;
			auto* pl = RE::ProcessLists::GetSingleton();
			auto* cell = PitCell();
			if (!pl || !cell) return;
			const auto mid = PitMiddle();
			const float half = casino::IniSetting("PitRingHalf", 512.0f) + 20.0f;
			for (auto& h : pl->highActorHandles) {
				auto a = h.get();
				if (!a || a->IsPlayerRef() || a->IsDead() || a->GetParentCell() != cell || !a->IsInCombat()) continue;
				const auto pos = a->GetPosition();
				if (std::fabs(pos.x - mid.x) < half && std::fabs(pos.y - mid.y) < half) continue;   // in the ring: a fighter
				a->StopCombat();
				static int told = 0;
				if (told < 20) { ++told; logger::info("pit: {} wanted to join the show - calmed", a->GetDisplayFullName()); }
			}
		}
	}

	namespace
	{
		// 1.07b (his test: "the drummers in the Pit do nothing"): their idle-marker package (the vanilla drum marker)
		// did not start the drumming. As you come into the Pit, each drummer is put on his marker and drums (the vanilla
		// IdleDrumStart, it loops), again every PitDrumReplay (60) s in case something stopped him. PitDrummers=0: off.
		// 1.07b (his test: "the drum has the animation now but no sound"): the drum idle only mimes (the band on the
		// Pleasure Floor gets its tunes from music.cpp). The Pit's drummers play the game's bard drum tunes (MUSBardDrum,
		// 3 of them, one after another with a short pause) from between the two drummers. PitDrumVolume (0.8, 0 = silent).
		RE::BSSoundHandle g_drum;
		double            g_drumNext = 0;
		void DrumSound(double a_now, const RE::NiPoint3& a_at)
		{
			const float vol = casino::IniSetting("PitDrumVolume", 0.8f);
			if (vol <= 0.0f || casino::IniSetting("Sounds", 1.0f) < 0.5f) return;
			if (g_drum.IsValid() && g_drum.IsPlaying()) { g_drumNext = 0; return; }
			if (g_drumNext == 0) { g_drumNext = a_now + 1.5 + 2.0 * double(std::rand() % 100) / 100.0; return; }   // (a short pause between tunes)
			if (a_now < g_drumNext) return;
			g_drumNext = 0;
			static constexpr RE::FormID kDrumTunes[3] = { 0x0D872A, 0x0D872B, 0x0D872C };   // Skyrim.esm MUSBardDrum 1-3 (music.cpp's)
			static int last = -1;
			int t = std::rand() % 3;
			if (t == last) t = (t + 1) % 3;
			last = t;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(kDrumTunes[t]);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle h;
			audio->GetSoundHandle(h, form);
			if (!h.IsValid()) return;
			h.SetPosition(a_at);
			h.SetVolume(std::clamp(vol * casino::IniSetting("SoundVolume", 1.0f), 0.0f, 1.0f));
			h.Play();
			g_drum = h;
		}
		void DrumStop()
		{
			if (g_drum.IsValid() && g_drum.IsPlaying()) g_drum.Stop();
			g_drum = RE::BSSoundHandle{};
			g_drumNext = 0;
		}
		void DrumTick()
		{
			static double next = 0;
			static std::array<double, 2> played{};
			const double now = Now();
			if (!PlayerInPit()) { if (played[0] > 0 || played[1] > 0) DrumStop(); played = {}; return; }
			if (now < next || casino::IniSetting("PitDrummers", 1.0f) < 0.5f) return;
			next = now + 0.5;
			static constexpr std::uint32_t kDrummers[2] = { L::kBase_REF_DRUMMER_PIT1, L::kBase_REF_DRUMMER_PIT2 };
			{   // the sound: between the drummers who drum now (in their room)
				RE::NiPoint3 at{};
				int          n = 0;
				for (int i = 0; i < 2; ++i)
					if (auto* a = Form<RE::Actor>(kDrummers[i]); a && played[i] > 0 && a->Is3DLoaded() && !a->IsDead()) {
						const auto p = a->GetPosition();
						at.x += p.x; at.y += p.y; at.z += p.z + 80.0f; ++n;
					}
				if (n > 0) { at.x /= float(n); at.y /= float(n); at.z /= float(n); DrumSound(now, at); }
				else DrumStop();
			}
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(0x096F8B);   // IdleDrumStart
			for (int i = 0; i < 2; ++i) {
				auto* a = Form<RE::Actor>(kDrummers[i]);
				if (!a || !idle || a->IsDead() || a->IsDisabled() || !a->Is3DLoaded() || a->IsInCombat() || a->IsMoving()) continue;
				if (played[i] > 0 && now - played[i] < casino::IniSetting("PitDrumReplay", 60.0f)) continue;
				if (auto* mk = a->GetLinkedRef(nullptr); mk && played[i] == 0) {
					const auto p = a->GetPosition(), m = mk->GetPosition();
					if (std::hypot(p.x - m.x, p.y - m.y) > 60.0f) { a->MoveTo(mk); continue; }   // (the drum next time round)
				}
				auto* proc = a->GetActorRuntimeData().currentProcess;
				const bool ok = proc && proc->PlayIdle(a, idle, nullptr);
				if (played[i] == 0) logger::info("pit: drummer {} {}", i + 1, ok ? "drums" : "- the drum idle was refused");
				played[i] = now;
			}
		}
	}

	void Tick()
	{
		DrumTick();     // 1.07b
		race::Tick();   // 1.06
		gauntlet::Tick();   // 1.06
		if (Busy() && PlayerInPit()) CrowdGuard();   // 1.06
		HudTick();   // 1.06: the beast board
		if (g_slowUntil > 0 && Now() >= g_slowUntil) SlowMotion(false);   // 1.06 (always back to normal time)
		CleanOrphans();
		DeleteTick();   // 1.06
		BarterTick();   // 1.06
		auto& f = g_fight;
		if (f.phase == Phase::None) return;
		const double now = Now();
		if (!PlayerInPit()) {   // you left: the fight stops, your stake comes back, the beasts are gone
			SlowMotion(false);
			if (f.phase != Phase::Over && f.stake > 0) { casino::AddGold(f.stake); casino::ShowHud("You left the Pit - your stake is back."); }
			for (auto& b : f.beasts) if (!b.gone) g_leftover.push_back(b.h);   // 1.06: forgotten now, taken away on your next visit (the crash)
			f = {};
			return;
		}
		// 1.06 (his test wish: "dead animal and winner same time, when fight ends and bets paid"): the fallen stay on the
		// sand while the fight goes on; at the end the bets are paid at once, and PitClearSeconds later every beast - the
		// fallen and the winners - is taken away together (0 = with the payment)
		for (auto& b : f.beasts) {
			if (b.gone) continue;
			if (auto a = b.h.get(); !a) b.gone = true;
			else if (a->IsDead() && b.deadAt == 0) {
				b.deadAt = now;
				// 1.06: a big beast falling shakes the floor, the crowd roars; the last of a side falls in slow motion
				if (b.power >= casino::IniSetting("PitShakePower", 9.0f)) {
					RE::ShakeCamera(casino::IniSetting("PitShake", 0.5f), a->GetPosition(), 0.6f);
					casino::crowd::Cheer(PitMiddle(), 1, true);
				}
				if (f.phase == Phase::Fight && Alive(b.side) == 0) SlowMotion(true);
			}
		}
		if (g_slowUntil > 0 && now >= g_slowUntil) SlowMotion(false);
		if (f.phase == Phase::Release) {
			if (now - f.at < casino::IniSetting("PitReleaseSeconds", 2.5f)) return;
			f.phase = Phase::Fight;
			f.at = now;
			casino::PlaySoundAt(PitMiddle(), L::kBase_SND_FIGHT_GONG);   // 1.06: the gong
			casino::crowd::Cheer(PitMiddle(), 1, true);
			for (auto& b : f.beasts) if (auto a = b.h.get(); a) Toughen(a.get());   // 1.06
			for (auto& b : f.beasts)
				if (auto a = b.h.get(); a)
					if (auto* e = Enemy(b)) { a->StartCombat(e); b.kickAt = now; }
			return;
		}
		if (f.phase == Phase::Fight) {
			const int aa = Alive(0), ab = Alive(1);
			if (aa == 0 || ab == 0) { EndFight(aa == 0 && ab == 0 ? -1 : aa ? 0 : 1, "a side is down"); return; }
			if (now - f.at > casino::IniSetting("PitFightSeconds", 150.0f)) { EndFight(-1, "too long"); return; }
			if (now < f.checkAt) return;
			f.checkAt = now + 1.0;
			// keep each beast on a beast of the other side (never on you or the crowd)
			auto* player = RE::PlayerCharacter::GetSingleton();
			for (auto& b : f.beasts) {
				if (b.gone) continue;
				auto a = b.h.get();
				if (!a || a->IsDead()) continue;
				auto  cur = a->GetActorRuntimeData().currentCombatTarget.get();
				// 1.06 (his test: the frost troll only walked about): a beast in combat with no target the game tells us
				// about was restarted every second - it walked in again and never swung. Now only a wrong target (you,
				// the crowd, a team mate, a dead one) or no combat at all gets a new one, and at most every 4 seconds
				bool ok = a->IsInCombat() && !cur;
				if (cur && cur.get() != player && !cur->IsDead())
					for (auto& o : f.beasts) if (o.side != b.side && !o.gone && o.h.get().get() == cur.get()) { ok = true; break; }
				if (!ok && now - b.kickAt >= casino::IniSetting("PitRetargetSeconds", 4.0f)) {
					if (auto* e = Enemy(b)) {
						b.kickAt = now;
						if (a->IsInCombat()) a->StopCombat();
						a->StartCombat(e);
						logger::info("pit: {} gets a new target: {}", a->GetDisplayFullName(), e->GetDisplayFullName());
					}
				}
			}
			return;
		}
		if (f.phase == Phase::Over && now - f.overAt >= std::clamp(double(casino::IniSetting("PitClearSeconds", 4.5f)), 0.0, 30.0)) {   // all leave together
			SlowMotion(false);
			DespawnAll();
			f = {};
		}
	}

	// 1.06 (his test: "different npc for gauntlet, beast arena and mudcrab race ... easily spottable"): three hosts,
	// each opens his own game only - the Pitmaster (beast fights), the Crab Keeper (the race), the Gauntlet Master
	struct Host { std::uint32_t base; const char* name; const char* mode; const char* who; };
	static const Host kHosts[] = { { L::kBase_NPC_PITMASTER, "The Pitmaster", "fight", "The Pitmaster" },
		{ L::kBase_NPC_CRABKEEPER, "Crab Keeper", "race", "The Crab Keeper" },
		{ L::kBase_NPC_GAUNTLETMASTER, "Gauntlet Master", "gaunt", "The Gauntlet Master" } };
	const Host* HostOf(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return nullptr;
		auto*       base = a_ref->GetBaseObject();
		const char* nm = a_ref->GetDisplayFullName();   // (a runtime copy of a templated NPC keeps the name)
		for (const auto& h : kHosts)
			if ((base && base->GetFormID() == casino::FastFormID(h.base, L::kPlugin)) || (nm && _stricmp(nm, h.name) == 0)) return &h;
		return nullptr;
	}
	bool OpenFor(const Host* host);
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
		if (auto* b = a_ref->GetBaseObject(); b && b->GetFormID() == casino::FastFormID(L::kBase_NPC_TRADER_PIT, L::kPlugin)) {   // 1.06
			if (auto* act = a_ref->As<RE::Actor>(); act && !act->IsDead()) { g_barterWho = act->GetHandle(); g_barterAt = Now() + 0.7; }
			return true;
		}
		const Host* host = HostOf(a_ref);
		if (!host) return false;
		if (casino::IniSetting("PitEnable", 1.0f) < 0.5f) return false;
		return OpenFor(host);
	}
	bool IsHost(RE::TESObjectREFR* a_ref) { return a_ref && a_ref->GetFormType() == RE::FormType::ActorCharacter && HostOf(a_ref) && casino::IniSetting("PitEnable", 1.0f) >= 0.5f; }
	void OpenCard(const char* a_mode)   // 1.07: after the host's answer (talk.cpp)
	{
		for (const auto& h : kHosts)
			if (a_mode && std::strcmp(h.mode, a_mode) == 0) { OpenFor(&h); return; }
	}
	bool OpenFor(const Host* host)
	{
		g_mode = host->mode;
		if (Busy()) {
			casino::ShowHud(std::format("{}: \"{}\"", host->who, race::Busy() ? "Watch the race. The next one comes after it." :
				gauntlet::Busy() ? "The Gauntlet is running." : "Watch the fight. The next card comes after it."));
			return true;
		}
		if (!g_ui || !g_page || !g_pageReady) { casino::ShowHud("The Pit's card is not working (Magelight UI 1.9+)."); return true; }
		if (!casino::members::CanPlay(1, true)) return true;
		if (g_cards.empty()) MakeCards();
		g_msg.clear();
		g_ui->InvokeJS(g_page, ("window.gsPit && window.gsPit(" + PageJson() + ")").c_str());
		g_ui->ShowView(g_page, true);
		if (g_ui->RequestUIMode(g_page, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_page, false); return true; }
		g_pageOpen = true;
		logger::info("pit: {}'s card is open", host->who);
		return true;
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		race::SetupViews();   // 1.06
		dwheel::SetupViews();   // 1.06
		gauntlet::SetupViews();   // 1.06
		wchar_t exe[MAX_PATH]{};
		::GetModuleFileNameW(nullptr, exe, MAX_PATH);
		const auto u = (std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"pit.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "pit";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(casino::UiMod(), &vd, &g_page) != ML::Result::Ok || !g_page) {
			logger::error("pit: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_page = 0;
			return;
		}
		casino::PadPage(g_page, true);
		g_ui->RegisterJSListenerEx(g_page, "gsPitMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			casino::RunGame([msg]() {
				if (msg == "close") { ClosePage(); return; }
				int c = -1, s = -1, st = 0;
				if (msg.rfind("gaunt;", 0) == 0 && sscanf_s(msg.c_str() + 6, "%d;%d", &st, &c) >= 1) {   // 1.06: the Gauntlet (entry; weapon)
					if (Busy()) { g_msg = "Wait until the show is over."; Refresh(); return; }
					ClosePage();   // (first: the run moves you into the pit)
					const std::string why = gauntlet::Start(st, (std::max)(0, c));
					if (!why.empty() && why != "-") casino::ShowHud(why);
					return;
				}
				if (msg.rfind("race;", 0) == 0 && sscanf_s(msg.c_str() + 5, "%d;%d", &c, &st) == 2) {   // 1.06: the mudcrab race
					if (g_fight.phase != Phase::None || gauntlet::Busy()) { g_msg = "Wait until the show is over."; Refresh(); return; }
					if (st <= 0 || c < 0) { g_msg = "Pick a crab and your stake."; Refresh(); return; }   // 1.06 (his wish): no race without a bet
					const std::string why = race::Start(c, st);
					if (why.empty() || why == "-") ClosePage();
					else { g_msg = why; Refresh(); }
					return;
				}
				if (msg.rfind("bet;", 0) == 0 && sscanf_s(msg.c_str() + 4, "%d;%d;%d", &c, &s, &st) == 3 && st > 0 && (s == 0 || s == 1)) StartFight(c, s, st);
				// 1.06 (his wish: "no need without bet option"): "watch;" (a fight without a bet) is gone
			});
		}, nullptr);
		casino::ClickSounds(g_page);
		logger::info("Magelight UI: the Pitmaster's card {}", page);
		{   // 1.06: the beast board (a HUD, no input)
			const auto hu = (std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"pithud.html").u8string();
			const std::string hp(reinterpret_cast<const char*>(hu.data()), hu.size());
			ML::ViewDesc hd{};
			hd.size = sizeof(hd);
			hd.name = "pithud";
			hd.htmlPath = hp.c_str();
			hd.fullscreen = true;
			hd.clickThrough = true;
			hd.startVisible = false;
			hd.layer = ML::Layer::Hud;
			if (casino::CreateView(casino::UiMod(), &hd, &g_hud) != ML::Result::Ok || !g_hud) { logger::error("pit: could not create {}", hp); g_hud = 0; }
		}
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (race::OnUIEvent(a_event)) return true;   // 1.06: the race board
		if (dwheel::OnUIEvent(a_event)) return true;   // 1.06: the Daedric Wheel's page
		if (gauntlet::OnUIEvent(a_event)) return true;   // 1.06: the Gauntlet's HUD and choice
		if (a_event && g_hud && a_event->view == g_hud) {   // 1.06: the beast board
			if (a_event->type == ML::Event::ViewDomReady) g_hudReady = true;
			else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("beast board did not load"); g_hud = 0; }
			else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("beast board error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		if (!a_event || !g_ui || !g_page || a_event->view != g_page) return false;
		if (a_event->type == ML::Event::ViewDomReady) g_pageReady = true;
		else if (a_event->type == ML::Event::UIModeExited) { g_pageOpen = false; g_ui->ShowView(g_page, false); }
		else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("pit page did not load: {}", a_event->detail ? a_event->detail : ""); g_page = 0; }
		else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("pit page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}
	void Reset()
	{
		SlowMotion(false);   // 1.06
		race::Reset();   // 1.06
		gauntlet::Reset();   // 1.06
		DespawnAll();
		g_fight = {};
		g_cards.clear();
		g_msg.clear();
		if (g_pageOpen) ClosePage();
	}
}
