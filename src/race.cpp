// The Golden Septim: the mudcrab race (1.06). See race.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "race.h"
#include "members.h"
#include "crowd.h"
#include "extras.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
}

namespace casino::pit::race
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
		float        Uni(float a_lo, float a_hi) { return std::uniform_real_distribution<float>(a_lo, a_hi)(g_rng); }
		float        Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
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
		void Say(const std::string& a_text) { if (!casino::extras::Toast(a_text)) casino::ShowHud(a_text); }

		constexpr int                          kCrabs = 4;
		constexpr std::array<std::uint32_t, 4> kRef = { L::kBase_REF_CRAB1, L::kBase_REF_CRAB2, L::kBase_REF_CRAB3, L::kBase_REF_CRAB4 };
		constexpr std::array<std::uint32_t, 4> kStart = { L::kBase_CRABSTART1, L::kBase_CRABSTART2, L::kBase_CRABSTART3, L::kBase_CRABSTART4 };
		constexpr std::array<std::uint32_t, 4> kFinish = { L::kBase_CRABFINISH1, L::kBase_CRABFINISH2, L::kBase_CRABFINISH3, L::kBase_CRABFINISH4 };
		constexpr std::array<const char*, 4>   kName = { "Old Pincher", "Sir Clicksalot", "Mudbelly", "Salty Sven" };   // (the plugin's names)
		constexpr std::array<float, 4>         kNature = { 1.00f, 1.02f, 0.97f, 1.01f };   // a little of each one's own nature

		// ---------------------------------------------------------------- the running (the same rules for the odds and the race)
		enum Mood : int { kRun = 0, kDash = 1, kStall = 2 };
		struct Runner { float form = 1.0f, prog = 0.0f, factor = 1.0f, seg = 0.0f; int mood = kRun; bool done = false; int place = 0; };
		void Step(Runner& a_r, float a_dt, float a_speed, std::mt19937& a_rng)
		{
			a_r.seg -= a_dt;
			if (a_r.seg <= 0.0f) {   // a new burst
				std::uniform_real_distribution<float> u(0.0f, 1.0f);
				const float x = u(a_rng);
				if (x < 0.22f) { a_r.mood = kDash; a_r.factor = 1.5f + 0.3f * u(a_rng); }
				else if (x < 0.40f) { a_r.mood = kStall; a_r.factor = 0.12f; }
				else { a_r.mood = kRun; a_r.factor = 0.85f + 0.3f * u(a_rng); }
				a_r.seg = 0.5f + 0.7f * u(a_rng);
			}
			a_r.prog += a_dt * a_speed * a_r.form * a_r.factor;
		}
		float Speed() { return std::clamp(Ini("CrabSpeed", 48.0f), 20.0f, 400.0f); }   // 1.06 (his test: "very fast"): half (was 95) - a race lasts about 25 s

		struct Card { std::array<float, 4> form{}, p{}, pays{}; };
		Card g_card;
		bool g_haveCard = false;
		float LaneLength(int a_k)
		{
			auto* s = Form<RE::TESObjectREFR>(kStart[a_k]);
			auto* f = Form<RE::TESObjectREFR>(kFinish[a_k]);
			return s && f ? s->GetPosition().GetDistance(f->GetPosition()) : 1140.0f;
		}
		void MakeCard()
		{
			for (int k = 0; k < kCrabs; ++k) g_card.form[k] = kNature[k] * Uni(0.90f, 1.10f);
			// the odds: the same race, 2000 times
			std::array<int, 4> wins{};
			std::mt19937       sim{ g_rng() };
			const float        len = LaneLength(0), dt = 0.05f;
			for (int n = 0; n < 2000; ++n) {
				std::array<Runner, 4> r{};
				for (int k = 0; k < kCrabs; ++k) r[k].form = g_card.form[k];
				int winner = -1;
				for (int t = 0; t < 4000 && winner < 0; ++t)
					for (int k = 0; k < kCrabs; ++k) {
						Step(r[k], dt, 95.0f, sim);
						if (r[k].prog >= len && winner < 0) winner = k;
					}
				if (winner >= 0) ++wins[winner];
			}
			const float edge = std::clamp(Ini("CrabEdge", 0.07f), 0.0f, 0.5f);
			for (int k = 0; k < kCrabs; ++k) {
				g_card.p[k] = std::clamp(float(wins[k]) / 2000.0f, 0.03f, 0.95f);
				g_card.pays[k] = std::clamp((1.0f - edge) / g_card.p[k], 1.2f, 20.0f);
			}
			g_haveCard = true;
			logger::info("race: card - {} x{:.2f}, {} x{:.2f}, {} x{:.2f}, {} x{:.2f}", kName[0], g_card.pays[0], kName[1], g_card.pays[1], kName[2],
				g_card.pays[2], kName[3], g_card.pays[3]);
		}

		// ---------------------------------------------------------------- the race
		enum class Phase { None, Count, Run, Over };
		struct Race
		{
			Phase                 phase = Phase::None;
			Card                  card{};
			std::array<Runner, 4> r{};
			int                   bet = -1, stake = 0, winner = -1, finished = 0;
			double                at = 0, last = 0, talkAt = 0, hudAt = 0, wonAt = 0;
			int                   leader = -1;
			std::string           line;
		} g_race;

		RE::Actor* Crab(int a_k) { return Form<RE::Actor>(kRef[a_k]); }
		RE::TESObjectCELL* PitCell()
		{
			auto* m = Form<RE::TESObjectREFR>(kStart[0]);
			return m ? m->GetParentCell() : nullptr;
		}
		bool PlayerInPit()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* c = PitCell();
			return p && c && p->GetParentCell() == c;
		}
		RE::NiPoint3 TrackMiddle()
		{
			auto* s = Form<RE::TESObjectREFR>(kStart[1]);
			auto* f = Form<RE::TESObjectREFR>(kFinish[2]);
			if (!s || !f) return {};
			const auto a = s->GetPosition(), b = f->GetPosition();
			return { (a.x + b.x) / 2, (a.y + b.y) / 2, a.z };
		}
		void PlaceCrab(int a_k, float a_frac)
		{
			auto* a = Crab(a_k);
			auto* s = Form<RE::TESObjectREFR>(kStart[a_k]);
			auto* f = Form<RE::TESObjectREFR>(kFinish[a_k]);
			if (!a || !s || !f || !a->Is3DLoaded()) return;
			const auto  p = s->GetPosition(), q = f->GetPosition();
			const float t = std::clamp(a_frac, 0.0f, 1.0f);
			a->SetPosition({ p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + 4.0f }, true);
			a->SetHeading(std::atan2(q.x - p.x, q.y - p.y));
		}
		void CrabsAway()
		{
			for (int k = 0; k < kCrabs; ++k)
				if (auto* a = Crab(k); a && !a->IsDisabled()) a->Disable();
		}

		// the race board (HUD)
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_hud = 0;
		bool                     g_hudReady = false, g_hudShown = false;
		void Hud(bool a_force = false)
		{
			if (!g_ui || !g_hud || !g_hudReady) return;
			const bool on = g_race.phase != Phase::None;
			if (on != g_hudShown) { g_ui->ShowView(g_hud, on); g_hudShown = on; }
			if (!on) return;
			const double now = Now();
			if (!a_force && now < g_race.hudAt) return;
			g_race.hudAt = now + 0.1;
			const float len = LaneLength(0);
			std::string crabs;
			for (int k = 0; k < kCrabs; ++k) {
				const auto& r = g_race.r[k];
				crabs += std::format(R"({}{{"n":"{}","p":{:.3f},"m":{},"pl":{}}})", k ? "," : "", kName[k], std::clamp(r.prog / len, 0.0f, 1.0f), r.mood, r.place);
			}
			const char* ph = g_race.phase == Phase::Count ? "count" : g_race.phase == Phase::Run ? "run" : "over";
			const int   cd = g_race.phase == Phase::Count ? int(std::ceil((std::max)(0.0, g_race.at - now))) : 0;
			const std::string json = std::format(R"({{"phase":"{}","cd":{},"bet":{},"stake":{},"crabs":[{}],"line":"{}"}})", ph, cd, g_race.bet, g_race.stake, crabs, Esc(g_race.line));
			g_ui->InvokeJS(g_hud, ("window.gsRace && window.gsRace(" + json + ")").c_str());
		}

		void Talk(const std::string& a_line, double a_now)
		{
			g_race.line = a_line;
			g_race.talkAt = a_now + 1.8;
		}
		void Pay()
		{
			auto& g = g_race;
			const int w = g.winner;
			casino::crowd::Cheer(TrackMiddle(), 2, true);
			if (g.stake > 0 && g.bet == w) {
				const int pay = int(std::lround(float(g.stake) * g.card.pays[w]));
				casino::AddGold(pay);
				casino::members::AddWon(pay - g.stake, "the mudcrab race");
				// 1.06 (his test: the result message covered the board): the result is the board's own line now (and a
				// small note in the corner) - no message over the board, no big call
				g.line = std::format("{} wins! You collect {} gold.", kName[w], pay);
				casino::ShowHud(std::format("You collect {} gold.", pay));
			} else if (g.stake > 0) g.line = std::format("{} wins. Your {} gold on {} stays with the house.", kName[w], g.stake, kName[g.bet]);
			else g.line = std::format("{} wins the race!", kName[w]);
			logger::info("race: {} wins (your bet {} on {})", kName[w], g.stake, g.bet >= 0 ? kName[g.bet] : "nobody");
		}
	}

	bool Busy() { return g_race.phase != Phase::None; }

	void NewCard() { MakeCard(); }

	std::string CardJson()
	{
		if (!g_haveCard) MakeCard();
		std::string crabs;
		for (int k = 0; k < kCrabs; ++k) {
			const float f = g_card.form[k] / kNature[k];   // tonight's form, 0.9 .. 1.1 -> 1..5 stars
			const int   stars = std::clamp(int(std::lround((f - 0.9f) / 0.2f * 4.0f)) + 1, 1, 5);
			crabs += std::format(R"({}{{"n":"{}","form":{},"pays":{:.2f}}})", k ? "," : "", kName[k], stars, g_card.pays[k]);
		}
		return std::format(R"({{"crabs":[{}],"busy":{}}})", crabs, Busy() ? "true" : "false");
	}

	std::string Start(int a_crab, int a_stake)
	{
		if (Busy()) return "A race is on.";
		if (Ini("CrabEnable", 1.0f) < 0.5f) return "No races tonight.";
		for (int k = 0; k < kCrabs; ++k)
			if (!Crab(k) || !Form<RE::TESObjectREFR>(kStart[k]) || !Form<RE::TESObjectREFR>(kFinish[k])) return "The crabs are not in their pens (plugin out of date?).";
		if (!g_haveCard) MakeCard();
		if (a_stake > 0) {
			if (a_crab < 0 || a_crab >= kCrabs) return "Pick a crab.";
			if (a_stake > casino::members::FightMax()) return std::format("Your limit here is {} gold.", casino::members::FightMax());
			if (!casino::members::CanPlay(a_stake, true)) return "-";
			if (!casino::TakeGold(a_stake)) return "You do not have that much gold.";
			casino::members::AddWagered(a_stake);
		}
		g_race = {};
		g_race.card = g_card;
		g_race.bet = a_stake > 0 ? a_crab : -1;
		g_race.stake = a_stake;
		for (int k = 0; k < kCrabs; ++k) g_race.r[k].form = g_card.form[k];
		for (int k = 0; k < kCrabs; ++k) {
			auto* a = Crab(k);
			if (a->IsDisabled()) a->Enable(false);
			if (auto* av = a->AsActorValueOwner()) av->SetActorValue(RE::ActorValue::kAggression, 0.0f);
			a->MoveTo(Form<RE::TESObjectREFR>(kStart[k]));
			a->EvaluatePackage(true, false);
		}
		g_race.phase = Phase::Count;
		g_race.at = Now() + 3.0;
		g_race.line = "The crabs are in their lanes...";
		g_haveCard = false;   // (a new card after this race)
		logger::info("race: started - your bet {} on {}", a_stake, a_crab >= 0 && a_stake > 0 ? kName[a_crab] : "nobody");
		Hud(true);
		return {};
	}

	void Tick()
	{
		auto&        g = g_race;
		const double now = Now();
		if (g.phase == Phase::None) {   // between races: the crabs stay in their pens (off) - also after a save made mid-race
			// 1.06 (the crash): only once you have been in the Pit 2.5 s with no loading screen - never while rooms change
			static double next = 0, inSince = 0;
			const bool    in = PlayerInPit();
			if (!in) inSince = 0;
			else if (inSince == 0) inSince = now;
			auto* ui = RE::UI::GetSingleton();
			if (in && now - inSince >= 2.5 && now >= next && ui && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) { next = now + 2.0; CrabsAway(); }
			Hud();
			return;
		}
		if (!PlayerInPit()) {   // you left: the race is called off, your stake comes back (the crabs are switched off later)
			if (g.phase != Phase::Over && g.stake > 0) { casino::AddGold(g.stake); casino::ShowHud("You left the Pit - your stake on the race is back."); }
			g = {};
			Hud();
			return;
		}
		const float len = LaneLength(0);
		if (g.phase == Phase::Count) {
			for (int k = 0; k < kCrabs; ++k) PlaceCrab(k, 0.0f);   // (held at the line)
			if (now >= g.at) {
				g.phase = Phase::Run;
				g.last = now;
				g.line = "GO!";
				g.talkAt = now + 1.2;
				if (auto* m = Form<RE::TESObjectREFR>(kStart[1])) casino::PlaySoundAt(m->GetPosition(), L::kBase_SND_FIGHT_GONG);
				casino::crowd::Cheer(TrackMiddle(), 1, true);
			}
			Hud();
			return;
		}
		if (g.phase == Phase::Run) {
			const float dt = float(std::clamp(now - g.last, 0.0, 0.1));
			g.last = now;
			std::array<int, 4> before{};
			for (int k = 0; k < kCrabs; ++k) before[k] = g.r[k].mood;
			for (int k = 0; k < kCrabs; ++k) {
				auto& r = g.r[k];
				if (r.done) { PlaceCrab(k, 1.0f); continue; }
				Step(r, dt, Speed(), g_rng);
				if (r.prog >= len) {
					r.prog = len;
					r.done = true;
					r.place = ++g.finished;
					if (r.place == 1) { g.winner = k; g.wonAt = now; Pay(); g.talkAt = now + 6.0; }   // 1.06: Pay() writes the result line
				}
				PlaceCrab(k, r.prog / len);
			}
			// the commentary: a new leader, a dash, a crab that stops to wave its claws
			if (g.winner < 0 && now >= g.talkAt) {
				int lead = 0;
				for (int k = 1; k < kCrabs; ++k) if (g.r[k].prog > g.r[lead].prog) lead = k;
				if (lead != g.leader && g.leader >= 0) Talk(std::format("{} takes the lead!", kName[lead]), now);
				else
					for (int k = 0; k < kCrabs; ++k) {
						if (g.r[k].mood == before[k]) continue;
						if (g.r[k].mood == kDash) { Talk(std::format("{} dashes ahead!", kName[k]), now); break; }
						if (g.r[k].mood == kStall) { Talk(std::format("{} stops to wave its claws at the crowd!", kName[k]), now); break; }
					}
				g.leader = lead;
			}
			// over when all four are home, or 8 s after the winner (the rest need not crawl home for long)
			if (g.finished >= kCrabs || (g.winner >= 0 && now - g.wonAt > 8.0)) { g.phase = Phase::Over; g.at = now; }
			else if (g.winner < 0 && now - g.at > 90.0) {   // (a stuck race: the stake back)
				if (g.stake > 0) casino::AddGold(g.stake);
				Say("The crabs lost interest. Your stake is back.");
				g.phase = Phase::Over;
				g.at = now;
			}
			Hud();
			return;
		}
		// Over: the crabs go back to their pens after a moment
		if (now - g.at >= std::clamp(double(Ini("CrabClearSeconds", 4.5f)), 0.0, 30.0)) {
			CrabsAway();
			g = {};
		}
		Hud();
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		wchar_t exe[MAX_PATH]{};
		::GetModuleFileNameW(nullptr, exe, MAX_PATH);
		const auto u = (std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"crabhud.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "crabhud";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = true;   // a HUD: never takes input
		vd.startVisible = false;
		vd.layer = ML::Layer::Hud;
		if (casino::CreateView(casino::UiMod(), &vd, &g_hud) != ML::Result::Ok || !g_hud) {
			logger::error("race: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_hud = 0;
			return;
		}
		logger::info("Magelight UI: the race board {}", page);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui || !g_hud || a_event->view != g_hud) return false;
		if (a_event->type == ML::Event::ViewDomReady) g_hudReady = true;
		else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("race board did not load: {}", a_event->detail ? a_event->detail : ""); g_hud = 0; }
		else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("race board error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}
	void Reset()
	{
		g_race = {};
		g_haveCard = false;
		if (g_ui && g_hud && g_hudShown) { g_ui->ShowView(g_hud, false); g_hudShown = false; }
	}
}
