// The Golden Septim: the mead slide and the sweetroll contest (0.1.25). See contests.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "contests.h"
#include "drink.h"
#include "members.h"
#include "seats.h"
#include "spots.h"
#include "crowd.h"
#include "extras.h"
#include "house.h"   // 0.1.36c: the dance steps on his keys
#include "music.h"   // 0.1.38: the band plays on through the dance contest
#include "games/party_games.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	bool PutRef(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, const RE::NiPoint3& a_ang, bool& a_keyed);   // main.cpp (0.1.27b)
	float IniSetting(const char* a_key, float a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	std::string IniText(const char* a_key, const char* a_default);
	bool SeatPlayer(std::string_view a_kind, float a_x, float a_y);   // 0.1.31 (main.cpp)
	void PlacePlayer(float a_x, float a_y, float a_z, float a_heading);   // 0.1.33 (main.cpp)
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);   // main.cpp (1.02: the gamepad on a page)
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
}

namespace casino::contests
{
	namespace
	{
		namespace L = casino::layout;
		namespace ML = MAGELIGHT_API;
		namespace PG = casino::party;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		casino::Rng g_rng;
		float Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }
		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}
		const L::Poi* FindPoi(std::string_view a_kind)
		{
			for (const auto& p : L::kPoi) if (p.kind == a_kind) return &p;
			return nullptr;
		}
		void VanillaSound(RE::FormID a_sndr, const RE::NiPoint3& a_at)
		{
			if (Ini("Sounds", 1.0f) < 0.5f) return;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle h;
			audio->GetSoundHandle(h, form);
			if (!h.IsValid()) return;
			h.SetPosition(a_at);
			h.Play();
		}
		constexpr RE::FormID kSndEat = 0x0CAF94;      // ITMFoodEat
		constexpr RE::FormID kIdleCough = 0x0D8736;   // IdleUncontrollableCough
		constexpr RE::FormID kIdleChairEat = 0x065D06;   // 0.1.32: ChairEatingStart (seated - a bite)
		bool Seated(RE::Actor* a_actor) { return a_actor && a_actor->GetOccupiedFurniture().get().get(); }
		// 0.1.34c (his test: "on the eating contest the NPCs don't use the eating animation"): ChairEatingStart's parent idle
		// (EatingRoot) asks for an eating AI procedure, so PlayIdle refuses it for our rivals (ChairDrinkingStart has no such
		// parent condition - the drinking contest works). The graph event itself plays the seated bite.
		void SeatedBite(RE::Actor* a_actor)
		{
			if (!a_actor || !a_actor->Is3DLoaded()) return;
			if (!a_actor->NotifyAnimationGraph("ChairEatingStart")) logger::info("contests: the seated bite was refused for {}", a_actor->GetDisplayFullName());
		}
		bool PlayIdle(RE::Actor* a_actor, RE::FormID a_idle)
		{
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(a_idle);
			auto* proc = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
			return idle && proc && a_actor->Is3DLoaded() && proc->PlayIdle(a_actor, idle, nullptr);
		}

		// ---------------------------------------------------------------- placed props (keyframed: their meshes are dynamic)
		struct Prop { RE::ObjectRefHandle h; RE::NiPoint3 at{}, ang{}; bool keyed = false, settled = false; };
		std::vector<Prop> g_props;
		RE::ObjectRefHandle Place(std::uint32_t a_base, const RE::NiPoint3& a_at, float a_rz)
		{
			auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(Full(a_base));
			auto* p = Player();
			if (!base || !p) return {};
			auto ref = p->PlaceObjectAtMe(base, false);
			if (!ref) return {};
			ref->data.location = a_at;   // (its 3D loads here; FreezeProps puts it exactly)
			ref->data.angle = { 0.0f, 0.0f, a_rz };
			g_props.push_back({ ref->GetHandle(), a_at, { 0.0f, 0.0f, a_rz }, false, false });
			return ref->GetHandle();
		}
		void Remove(RE::ObjectRefHandle& a_h)
		{
			if (auto r = a_h.get()) { r->Disable(); r->SetDelete(true); }
			a_h = {};
		}
		void MoveProp(RE::ObjectRefHandle a_h, const RE::NiPoint3& a_at)
		{
			for (auto& pr : g_props)
				if (pr.h == a_h) {
					pr.at = a_at;
					if (auto r = a_h.get()) pr.settled = casino::PutRef(r.get(), a_at, pr.ang, pr.keyed);
				}
		}
		void FreezeProps()
		{
			for (auto& pr : g_props) {
				if (pr.settled) continue;
				auto r = pr.h.get();
				if (!r) { pr.settled = true; continue; }
				pr.settled = casino::PutRef(r.get(), pr.at, pr.ang, pr.keyed);   // (false: no 3D yet - next frame)
			}
		}
		void HideRolls();   // (below)
		void ClearProps()
		{
			for (auto& pr : g_props) Remove(pr.h);
			g_props.clear();
			HideRolls();   // 0.1.27c: the table's own sweetrolls
		}

		// ---------------------------------------------------------------- the contest
		enum class Game { None, Slide, Eat, Dance };   // 0.1.36b: + the dance contest (his wish: a rhythm game)
		constexpr int         kNames = 8;
		constexpr const char* kName[kNames] = { "Rolf Steady-Arm", "Inga Quickwrist", "Bjorn the Belly", "Freya Honeycake",
			"Garrick Longreach", "Hulda Crumb", "Oswin Butterhand", "Asa Sweetjaw" };
		struct Who
		{
			std::string         name;
			bool                you = false;
			std::vector<int>    slides;          // the mead slide's points
			int                 skill = 50, drunk = 0;
			float               weight = 0.5f;   // the sweetroll contest: a heavier eater eats more
			int                 rolls = 0, target = 0;
			double              lastRollAt = 0, nextRollAt = 0;
			int                 slot = -1;        // 0.1.30e: -1 = not given yet (a seated guest keeps the one at his chair)
			std::vector<RE::ObjectRefHandle> plate;
			RE::ActorHandle     actor;           // 0.1.32: a seated guest (he eats with the seated eating animation)
			int                 score = 0;       // 0.1.36b: the dance contest
			float               rate = 0.5f;     // (a rival: how well he dances, 0..1 of the best score)
			double              nextMoveAt = 0;  // (a rival on the floor: his next dance move)
			int Total() const { int t = 0; for (const int v : slides) t += v; return t; }
		};
		enum class Step { None, Aim, Sliding, Pause, Countdown, Eating, Done };
		struct Contest
		{
			Game             game = Game::None;
			int              entry = 0, pot = 0;
			std::vector<Who> ps;           // ps[0] = you
			Step             step = Step::None;
			double           at = 0;       // the next step
			std::string      last;
			// the slide
			int                 round = 0, turn = 0;
			RE::ObjectRefHandle mug;
			float               dist = 0;
			double              t0 = 0, t1 = 0;
			// the sweetrolls
			double start = 0, end = 0, nextBiteAt = 0;
			int    bites = 0;
			// 0.1.36b: the dance (the page plays the steps and sends your score; the rivals dance on the floor)
			int         dmax = 0, combo = 0, cheered = 0;
			std::string judge;
			double      youMoveAt = 0;
		};
		Contest g_c;

		// 0.1.42 (his pick): your personal best in each contest (saved with the member's record)
		const char* BestKey(Game g) { return g == Game::Slide ? "best_slide" : g == Game::Eat ? "best_sweetroll" : g == Game::Dance ? "best_dance" : ""; }
		const char* GameName(Game g) { return g == Game::Slide ? "Mead Slide" : g == Game::Eat ? "Sweetroll Contest" : g == Game::Dance ? "Dance Contest" : ""; }
		int EntryOf(Game g) { return int(g == Game::Slide ? Ini("SlideEntry", 10.0f) : g == Game::Dance ? Ini("DanceEntry", 15.0f) : Ini("SweetrollEntry", 10.0f)); }
		double DanceSeconds() { return std::clamp(double(Ini("DanceContestSeconds", 40.0f)), 15.0, 120.0); }

		// ---------------------------------------------------------------- the panel (Magelight UI)
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_view = 0;
		bool                     g_ready = false, g_shown = false, g_releasing = false;
		Game                     g_offer = Game::None;   // the panel offers this game (before you join)
		bool                     g_menu = false;         // 0.1.27: the bartender's list of the three contests
		int                      g_retries = 0;          // 0.1.27b
		double                   g_retryAt = 0;
		bool                     g_openDrink = false;    // 0.1.27b: after the menu let the cursor go
		bool                     g_tidyTable = true;     // 0.1.27c: after a load / new game: the table's sweetrolls hidden

		void Show(bool a_show)
		{
			if (!g_ui || !g_view) return;
			if (!a_show) {
				if (!g_shown) return;
				g_shown = false;
				if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) { g_releasing = true; g_ui->ReleaseUIMode(casino::UiMod()); }
				g_ui->ShowView(g_view, false);
				return;
			}
			if (g_shown) return;
			// 1.02: the gamepad - a cursor for the bartender's menu (its contests are clicked), keys in the contests
			// (A = Enter: slide, eat, join; the D-pad = the dance steps)
			casino::PadPage(g_view, g_menu && g_c.game == Game::None);
			g_ui->ShowView(g_view, true);
			if (g_ui->RequestUIMode(g_view, ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {
				g_ui->ShowView(g_view, false);
				if (++g_retries <= 8) g_retryAt = Now() + 0.25;   // 0.1.27b: the cursor was busy - again in a moment
				else g_retries = 0;
				return;
			}
			g_retries = 0;
			g_retryAt = 0;
			g_shown = true;
		}
		void Update()
		{
			if (g_menu && g_c.game == Game::None) {   // 0.1.27: the bartender offers the floor's three contests
				const int de = int(Ini("DrinkEntry", 25.0f));
				const std::string json = std::format(
					R"({{"game":"menu","title":"The Bartender's Contests","on":false,"menu":[{{"k":"slide","n":"Mead Slide","e":{},"busy":false}},{{"k":"drink","n":"Drinking Contest","e":{},"busy":{}}},{{"k":"eat","n":"Sweetroll Contest","e":{},"busy":{}}}],"gold":{},"ok":true}})",
					EntryOf(Game::Slide), de, casino::drink::Busy() ? "true" : "false", EntryOf(Game::Eat), casino::drink::Busy() ? "true" : "false", casino::Gold());
				// 1.07 (his wish): the dance is the Dance Master's only (at the entrance stairs) - the bartender keeps her three
				if (g_ui && g_view && g_ready) g_ui->InvokeJS(g_view, ("window.gsParty && window.gsParty(" + json + ")").c_str());
				return;
			}
			const Game g = g_c.game != Game::None ? g_c.game : g_offer;
			std::string ps;
			for (std::size_t i = 0; i < g_c.ps.size(); ++i) {
				const auto& w = g_c.ps[i];
				std::string s;
				for (const int v : w.slides) s += std::format("{}{}", s.empty() ? "" : ",", v);
				ps += std::format(R"({}{{"n":"{}","you":{},"s":[{}],"t":{},"r":{},"d":{}}})", i ? "," : "", Esc(w.name), w.you ? "true" : "false", s, w.Total(), w.rolls, w.score);
			}
			const double now = Now();
			const bool   timed = g_c.game == Game::Eat || g_c.game == Game::Dance;
			const int    left = timed && g_c.step == Step::Eating ? int(std::ceil((std::max)(0.0, g_c.end - now))) :
			                    g_c.game == Game::Eat && g_c.step == Step::Countdown ? int(PG::kContestSeconds) :
			                    g_c.game == Game::Dance && g_c.step == Step::Countdown ? int(DanceSeconds()) : 0;
			const int    rolls = g_c.ps.empty() ? 0 : g_c.ps[0].rolls;
			const bool   armed = (g_c.game == Game::Slide && g_c.step == Step::Aim && g_c.turn == 0) ||
			                     (g_c.game == Game::Eat && g_c.step == Step::Eating && now >= g_c.nextBiteAt);
			const std::string json = std::format(
				R"({{"game":"{}","title":"{}","on":{},"entry":{},"pot":{},"armed":{},"band":{:.3f},"left":{},"rolls":{},"bites":{},"round":{},"step":"{}","ps":[{}],"last":"{}","gold":{},"ok":{},"secs":{:.0f},"keys":{},"best":{},"count":{}}})",
				g == Game::Slide ? "slide" : g == Game::Eat ? "eat" : g == Game::Dance ? "dance" : "", GameName(g), g_c.game != Game::None ? "true" : "false", EntryOf(g), g_c.pot,
				armed ? "true" : "false", PG::GreenBand(rolls), left, rolls, g_c.bites % PG::kBitesPerRoll, g_c.round + 1,
				g_c.step == Step::Countdown ? "countdown" : g_c.step == Step::Done ? "done" : "play", ps, Esc(g_c.last), casino::Gold(),
				casino::members::CanPlay(EntryOf(g), false) ? "true" : "false", DanceSeconds(), casino::house::KeysJson(),
				casino::members::Stat(BestKey(g)), g_c.step == Step::Countdown ? int(std::ceil((std::max)(0.0, g_c.at - now))) : 0);   // 0.1.42
			if (g_ui && g_view && g_ready) g_ui->InvokeJS(g_view, ("window.gsParty && window.gsParty(" + json + ")").c_str());
		}
		void Say(const std::string& a_line, bool a_hud = true)
		{
			g_c.last = a_line;
			if (a_hud) casino::ShowHud(a_line);
			Update();
		}

		void Payout()
		{
			// the best: the slide's highest total / the most rolls (a tie: the one who finished his last roll first)
			int best = 0;
			for (std::size_t i = 1; i < g_c.ps.size(); ++i) {
				const auto& a = g_c.ps[i];
				const auto& b = g_c.ps[best];
				const bool better = g_c.game == Game::Slide ? a.Total() > b.Total() :
				                    g_c.game == Game::Dance ? a.score > b.score :
				                    (a.rolls > b.rolls || (a.rolls == b.rolls && a.rolls > 0 && a.lastRollAt < b.lastRollAt));
				if (better) best = int(i);
			}
			const auto& w = g_c.ps[best];
			const std::string score = g_c.game == Game::Slide ? std::format("{} points", w.Total()) :
			                          g_c.game == Game::Dance ? std::format("{} points", w.score) : std::format("{} sweetrolls", w.rolls);
			if (w.you) {
				casino::AddGold(g_c.pot);
				casino::members::AddWon(g_c.pot, "a contest");   // 0.1.30e
				casino::members::Note("contest_wins");   // 0.1.35: the ledger
				Say(std::format("You win the {} with {}! The pot: {} gold.", GameName(g_c.game), score, g_c.pot));
				if (g_c.game == Game::Dance) casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_WIN, 1.0f); else casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_WIN, 1.0f);   // 0.1.37
				casino::extras::WonContest(GameName(g_c.game));   // 0.1.36b: a cup for your room, the Gazette
			} else {
				casino::extras::News(std::format("{} won the {} with {}.", w.name, GameName(g_c.game), score));
				const std::string mine = g_c.game == Game::Slide ? std::format("{} points", g_c.ps[0].Total()) :
				                         g_c.game == Game::Dance ? std::format("{} points", g_c.ps[0].score) : std::format("{} sweetrolls", g_c.ps[0].rolls);
				Say(std::format("{} wins with {}. You: {}.", w.name, score, mine));
				if (g_c.game == Game::Dance) casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_LOSE, 1.0f); else casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_LOSE, 1.0f);   // 0.1.37
			}
			logger::info("contests: {} over, winner {}", GameName(g_c.game), w.name);
			for (const auto& me : g_c.ps) {   // 0.1.42: your personal best
				if (!me.you) continue;
				const int v = g_c.game == Game::Slide ? me.Total() : g_c.game == Game::Dance ? me.score : me.rolls;
				if (v > 0 && casino::members::Best(BestKey(g_c.game), v))
					casino::extras::BigCall("New record!", std::format("{} - {} {}", GameName(g_c.game), v, g_c.game == Game::Eat ? "sweetrolls" : "points"));
			}
			if (g_c.game == Game::Dance)   // 0.1.36b: the floor cheers the winner
				if (auto* p = Player()) casino::crowd::Cheer(p->GetPosition(), 2, true);
			g_c.step = Step::Done;
			g_c.at = Now() + Ini("ContestCleanupSeconds", 8.0f);
			Update();
		}
		void DanceCamera(bool a_on);   // (the dance contest, below)
		void End()
		{
			if (g_c.game == Game::Dance) { DanceCamera(false); casino::music::Hold(false); }   // 0.1.36b (0.1.38: the music)
			ClearProps();
			g_c = Contest{};
			Update();
		}

		// ---------------------------------------------------------------- the mead slide
		RE::NiPoint3 SlideStart()
		{
			const auto* p = FindPoi("mead_slide");
			return p ? RE::NiPoint3{ p->x, p->y, p->z } : RE::NiPoint3{ 1500.0f, 2520.0f, 80.7f };
		}
		void StartSlide(float a_power)
		{
			g_c.dist = PG::SlideDistance(std::clamp(a_power, 0.0f, 1.1f), g_rng);
			const auto s = SlideStart();
			Remove(g_c.mug);
			g_c.mug = Place(L::kBase_TANKARD, s, 0.0f);
			g_c.t0 = Now();
			g_c.t1 = g_c.t0 + 0.6 + (std::min)(g_c.dist, 720.0f) / 520.0f;
			g_c.step = Step::Sliding;
			casino::PlaySoundAt(s, L::kBase_SND_MEAD_SLIDE);
			Update();
		}
		void SlideNext()
		{
			if (++g_c.turn >= int(g_c.ps.size())) { g_c.turn = 0; ++g_c.round; }
			if (g_c.round >= 3) { Payout(); return; }
			auto& w = g_c.ps[g_c.turn];
			if (w.you) { g_c.step = Step::Aim; Say(std::format("Round {}: your slide.", g_c.round + 1), false); casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_SLIDE_TURN, 0.0f, 0.6f); return; }
			g_c.step = Step::Pause;   // a rival steps up
			g_c.at = Now() + 0.8;
			Say(std::format("{} slides...", w.name), false);
		}
		void SlideTick()
		{
			const double now = Now();
			if (g_c.step == Step::Pause && now >= g_c.at) {
				auto& w = g_c.ps[g_c.turn];
				StartSlide(PG::NpcSlidePower(w.skill, w.drunk, g_rng));
				return;
			}
			if (g_c.step != Step::Sliding) return;
			const auto  s = SlideStart();
			const float d = g_c.dist, stop = (std::min)(d, 720.0f);
			const double k = std::clamp((now - g_c.t0) / (std::max)(0.05, g_c.t1 - g_c.t0), 0.0, 1.0);
			const float  e = float(1.0 - std::pow(1.0 - k, 3.0));   // it slows down
			RE::NiPoint3 at{ s.x + stop * e, s.y, s.z };
			const float over = stop * e - (PG::kBarEnd + 25.0f);   // past the counter's end: it drops to the floor
			if (d > PG::kBarEnd && over > 0.0f) at.z = (std::max)(2.0f, s.z - over * over / 8.0f);
			MoveProp(g_c.mug, at);
			if (k < 1.0) return;
			const int pts = PG::SlidePoints(d);
			auto&     w = g_c.ps[g_c.turn];
			w.slides.push_back(pts);
			const char* zone = pts == 5 ? "Gold!" : pts == 3 ? "Silver." : pts == 1 ? "Copper." : d > PG::kBarEnd ? "Off the end - crash!" : "Too short.";
			if (d > PG::kBarEnd) { casino::PlaySoundAt(at, L::kBase_SND_CROWD_BOO); Remove(g_c.mug); }
			// 1.04 (his test: "no need for a message about what you or an NPC scored - the panel shows it"): the panel only
			Say(std::format("{}: {} {} points.", w.you ? std::string("You") : w.name, zone, pts), false);
			if (d > PG::kBarEnd) casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_SLIDE_OFF, 0.0f, w.you ? 1.0f : 0.5f);   // 0.1.37
			else if (pts == 5) casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_SLIDE_GOOD, 0.0f, w.you ? 1.0f : 0.5f);
			g_c.step = Step::None;   // a short pause, then Tick calls SlideNext
			g_c.at = now + 1.4;
		}

		// ---------------------------------------------------------------- the sweetrolls
		RE::NiPoint3 TableSlot(int a_i)   // the sweetroll table: south row x 1690/1820/1950, then the north row
		{
			const auto* p = FindPoi("sweetroll_plates");   // 0.1.30e: its own table (was the drinking table's "drink_mugs")
			if (!p) p = FindPoi("drink_mugs");
			const float cx = p ? p->x : 1820.0f, cy = p ? p->y : 2080.0f, z = p ? p->z : 64.2f;
			return { cx + (a_i % 3 - 1) * 130.0f, cy + (a_i < 3 ? -30.0f : 30.0f), z };
		}
		// 0.1.27c (his test: no sweetrolls appeared): the plates are part of the long table (plugin CROLL<slot>_<0-2>,
		// disabled) - a plate is filled by enabling its three rolls, a bite-finished roll is disabled
		constexpr std::uint32_t kRolls[6][3] = { { L::kBase_CROLL0_0, L::kBase_CROLL0_1, L::kBase_CROLL0_2 }, { L::kBase_CROLL1_0, L::kBase_CROLL1_1, L::kBase_CROLL1_2 },
			{ L::kBase_CROLL2_0, L::kBase_CROLL2_1, L::kBase_CROLL2_2 }, { L::kBase_CROLL3_0, L::kBase_CROLL3_1, L::kBase_CROLL3_2 },
			{ L::kBase_CROLL4_0, L::kBase_CROLL4_1, L::kBase_CROLL4_2 }, { L::kBase_CROLL5_0, L::kBase_CROLL5_1, L::kBase_CROLL5_2 } };
		RE::TESObjectREFR* Roll(int a_slot, int a_k) { return RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(kRolls[std::clamp(a_slot, 0, 5)][std::clamp(a_k, 0, 2)])); }
		void HideRolls()
		{
			for (int s = 0; s < 6; ++s)
				for (int k = 0; k < 3; ++k)
					if (auto* r = Roll(s, k); r && !r->IsDisabled()) r->Disable();
		}
		void FillPlate(Who& a_w)
		{
			while (a_w.plate.size() < 3) {
				auto* r = Roll(a_w.slot, int(a_w.plate.size()));
				if (!r) break;
				r->Enable(false);
				a_w.plate.push_back(r->GetHandle());
			}
		}
		void EatOne(Who& a_w)
		{
			if (!a_w.plate.empty()) { if (auto r = a_w.plate.back().get()) r->Disable(); a_w.plate.pop_back(); }
			if (a_w.plate.empty()) FillPlate(a_w);   // the plate is empty: three more
			// 0.1.32 (his test: "the NPCs don't eat - no animation"): a seated rival takes a bite with the vanilla seated
			// eating animation (only seated: a standing idle on a sitting actor breaks the sitting)
			if (!a_w.you)
				if (auto act = a_w.actor.get(); act && Seated(act.get())) { SeatedBite(act.get()); VanillaSound(kSndEat, act->GetPosition()); }
			++a_w.rolls;
			a_w.lastRollAt = Now();
		}
		// 0.1.43 (his test: "it gets hard for you, the NPCs eat at the same pace"): a rival gets full too - each roll takes
		// him a little longer than the one before (as your green band narrows), and now and then one goes down the wrong
		// way (a cough: 2 seconds, more often later). His count over the minute stays about NpcRolls (the odds as before).
		constexpr double kEatSlow = 0.06;   // each roll eaten makes the next one this much slower
		double CoughChance(int a_rolls) { return (std::min)(0.20, 0.03 + 0.012 * double(a_rolls)); }
		double RollGap(const Who& a_w)
		{
			double sumW = 0, sumCough = 0;
			for (int k = 0; k < (std::max)(1, a_w.target); ++k) { sumW += 1.0 + kEatSlow * double(k); sumCough += CoughChance(k); }
			const double busy = (std::max)(20.0, double(PG::kContestSeconds) * 0.97 - double(PG::kCoughSeconds) * sumCough);
			return busy / sumW * (1.0 + kEatSlow * double(a_w.rolls));
		}
		void Bite(float a_pos)
		{
			if (g_c.game != Game::Eat || g_c.step != Step::Eating) return;
			const double now = Now();
			if (now < g_c.nextBiteAt) return;
			auto&       you = g_c.ps[0];
			const float band = PG::GreenBand(you.rolls);
			auto*       p = Player();
			if (std::fabs(a_pos - 0.5f) <= band * 0.5f) {
				++g_c.bites;
				if (p) VanillaSound(kSndEat, p->GetPosition());
				if (p && Seated(p) && g_c.bites % PG::kBitesPerRoll == 1) SeatedBite(p);   // 0.1.32: you eat too (seated; 0.1.34c: the graph event)
				if (g_c.bites % PG::kBitesPerRoll == 0) { EatOne(you); Say(std::format("Sweetroll {} down!", you.rolls), false); }
				else Update();
			} else {
				g_c.nextBiteAt = now + PG::kCoughSeconds;
				if (!Seated(p)) PlayIdle(p, kIdleCough);   // 0.1.32: not while you sit (a standing idle in a chair broke the camera)
				Say("*cough* *cough* - two seconds lost.", false);
				casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_ROLL_CHOKE, 0.0f, 0.6f);   // 0.1.37
			}
		}
		void EatTick()
		{
			const double now = Now();
			if (g_c.step == Step::Countdown) {
				if (now >= g_c.at) {
					g_c.step = Step::Eating;
					g_c.start = now;
					g_c.end = now + PG::kContestSeconds;
					for (std::size_t i = 1; i < g_c.ps.size(); ++i) g_c.ps[i].nextRollAt = now + RollGap(g_c.ps[i]) * (0.8 + 0.4 * g_rng.unit());   // 0.1.43
					Say("Eat!");
					if (auto* p = Player()) casino::PlaySoundAt(p->GetPosition(), L::kBase_SND_FIGHT_GONG);   // 0.1.42: the start
					casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_ROLL_START, 1.0f);   // 0.1.37
				}
				return;
			}
			if (g_c.step != Step::Eating) return;
			for (std::size_t i = 1; i < g_c.ps.size(); ++i) {   // the rivals eat at their own pace
				auto& w = g_c.ps[i];
				if (w.rolls < w.target && now >= w.nextRollAt) {
					if (g_rng.chance(CoughChance(w.rolls))) {   // 0.1.43: he chokes - two seconds lost
						w.nextRollAt = now + double(PG::kCoughSeconds);
						Say(std::format("{} chokes - *cough* *cough*!", w.name), false);
						continue;
					}
					EatOne(w);
					w.nextRollAt = now + RollGap(w) * (0.8 + 0.4 * g_rng.unit());   // 0.1.43: slower as he gets full
				}
			}
			static double lastUpdate = 0;
			if (now - lastUpdate > 0.25) { lastUpdate = now; Update(); }   // the clock on the panel
			if (now >= g_c.end) { Say("Time!"); casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_TIME, 1.0f); Payout(); }
		}

		// ---------------------------------------------------------------- 0.1.36b: the dance contest
		// (his wish: "like the eating game - the other competitors just dance, show their score, a themed rhythm page").
		// The page (party.html, game "dance") plays the steps: arrows fall to the line, you hit them in time; it sends
		// "dmax;N" (the best score possible) and "dhit;score;combo;judge" as you go. The rivals are the guests dancing on
		// the floor (dance spots) - or made-up names - and score at their own rate; they dance (Cicero's jigs) meanwhile.
		constexpr RE::FormID kDances[3] = { 0x0F7C8A, 0x0F7C8B, 0x103653 };   // IdleCiceroDance1/2/3
		bool g_danceWasFirst = false;   // 0.1.36b (his test): third person while you dance - back to first person after
		void DanceCamera(bool a_on)
		{
			auto* cam = RE::PlayerCamera::GetSingleton();
			if (!cam || Ini("DanceThirdPerson", 1.0f) < 0.5f) return;
			if (a_on) {
				g_danceWasFirst = cam->IsInFirstPerson();
				if (g_danceWasFirst) cam->ForceThirdPerson();
			} else if (g_danceWasFirst) {
				g_danceWasFirst = false;
				cam->ForceFirstPerson();
			}
		}
		bool DanceMove(RE::Actor* a_actor)   // 0.1.38: true = a new dance started
		{
			if (!a_actor || !a_actor->Is3DLoaded() || a_actor->IsDead() || Seated(a_actor)) return true;   // (nothing to chain: wait the usual time)
			return PlayIdle(a_actor, kDances[g_rng.range(0, 2)]);
		}
		double DanceChain() { return std::clamp(double(Ini("DanceChainSeconds", 2.6f)), 0.5, 10.0); }
		void JoinDance(const std::vector<int>& a_pool)
		{
			auto  floor = casino::spots::AtSpots("dance");   // the guests dancing on the floor now
			const int real = (std::min)(int(floor.size()), 3);
			const int n = std::clamp((std::max)(int(Ini("DanceRivals", 3.0f)), real), 1, 3);
			for (int i = 0; i < n; ++i) {
				Who w;
				w.name = kName[a_pool[i % kNames]];
				if (i < real && floor[i]) { w.name = floor[i]->GetDisplayFullName(); w.actor = floor[i]->GetHandle(); }
				w.rate = float(Ini("DanceRivalMin", 0.35f) + (Ini("DanceRivalMax", 0.78f) - Ini("DanceRivalMin", 0.35f)) * g_rng.unit());
				g_c.ps.push_back(w);
			}
			g_c.pot = int(std::lround(g_c.entry * (n + 1) * (1.0 - std::clamp(Ini("ContestHouseCut", 0.1f), 0.0f, 0.9f))));
			if (const auto* spot = FindPoi("dance_spot"))   // you: on the dance floor, facing the band
				casino::PlacePlayer(spot->x, spot->y, 0.0f, 1.5708f);
			DanceCamera(true);
			g_c.step = Step::Countdown;
			g_c.at = Now() + 4.0;
			Say(std::format("Dance contest: {} seconds against {}. Hit the steps when they reach the line!", int(DanceSeconds()), n));
			casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_COUNT, 1.0f);   // 0.1.37: "Three, two, one, and dance!"
			if (g_c.ps.size() > 1) casino::voice::SayAfter(g_c.ps[1].actor.get().get(), L::kBase_VOICE_GUEST_DANCE, 6.0, 0.7f);
			logger::info("contests: Dance Contest joined ({} rivals, {} from the floor, pot {})", n, real, g_c.pot);
		}
		void DanceTick()
		{
			const double now = Now();
			if (g_c.step == Step::Countdown) {
				if (now >= g_c.at) {
					g_c.step = Step::Eating;   // (the timed step, as the sweetrolls)
					g_c.start = now;
					g_c.end = now + DanceSeconds();
					casino::crowd::Cheer(Player() ? Player()->GetPosition() : RE::NiPoint3{}, 1, true);
					Say("Dance!");
					if (auto* p = Player()) casino::PlaySoundAt(p->GetPosition(), L::kBase_SND_FIGHT_GONG);   // 0.1.42: the start
					casino::music::Hold(true);   // 0.1.38 (his note: the music ended in the middle of the dance)
					casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_MUSIC, 1.0f, 0.5f);   // 0.1.37
				}
				return;
			}
			if (g_c.step != Step::Eating) return;
			const double t = std::clamp((now - g_c.start) / DanceSeconds(), 0.0, 1.0);
			const int    best = g_c.dmax > 0 ? g_c.dmax : int(DanceSeconds() * 600.0);   // (the page did not say: a guess)
			for (std::size_t i = 1; i < g_c.ps.size(); ++i) {
				auto& w = g_c.ps[i];
				// a rival's score grows with the song (a little faster later - the combo bonus), with a wobble
				const double want = best * w.rate * (0.6 * t + 0.4 * t * t) * (0.97 + 0.06 * g_rng.unit());
				w.score = (std::max)(w.score, int(want));
				// 0.1.38 (his note: the dance stops and starts again every 3-4 s): a Cicero dance is short - the next one is
				// tried every 0.3 s from DanceChain seconds after the last (a refused one = the last still runs)
				if (now >= w.nextMoveAt) w.nextMoveAt = now + (DanceMove(w.actor.get().get()) ? DanceChain() : 0.3);
			}
			if (now >= g_c.youMoveAt)   // you dance too (seen in third person)
				g_c.youMoveAt = now + (DanceMove(Player()) ? DanceChain() : 0.3);
			static double lastUpdate = 0;
			if (now - lastUpdate > 0.5) { lastUpdate = now; Update(); }
			if (now >= g_c.end + 1.2) { casino::music::Hold(false); Say("The music stops!"); casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_STOP, 1.0f); Payout(); }   // (a moment for the page's last score)
		}

		// ---------------------------------------------------------------- joining
		void Join(Game a_game)
		{
			if (g_c.game != Game::None) { casino::ShowHud("A contest is on already."); return; }
			if (a_game == Game::Eat && casino::drink::Busy()) { casino::ShowHud("The drinking contest has the table now."); return; }
			const int entry = EntryOf(a_game);
			if (!casino::members::CanPlay(entry, true)) return;
			if (!casino::TakeGold(entry)) { Say(std::format("The entry is {} gold.", entry)); if (a_game == Game::Dance) casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_ENTRY); else casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_ENTRY); return; }
			casino::members::AddWagered(entry);   // 0.1.30
			ClearProps();
			g_c = Contest{};
			g_c.game = a_game;
			g_c.entry = entry;
			std::vector<int> pool;
			for (int i = 0; i < kNames; ++i) pool.push_back(i);
			std::shuffle(pool.begin(), pool.end(), g_rng.engine());
			Who you;
			you.name = "You";
			you.you = true;
			g_c.ps.push_back(you);
			if (a_game == Game::Dance) { JoinDance(pool); return; }   // 0.1.36b
			// 0.1.30e (his wish: NPCs nearby join): the guests at the sweetroll table / at this floor's bar are the rivals;
			// made-up ones only fill up to ContestRivals
			const auto seated = casino::seats::SeatedAt(a_game == Game::Eat ? "sweetroll" : "bar");
			const int  real = (std::min)(int(seated.size()), 4);
			const int  n = std::clamp((std::max)(int(Ini("ContestRivals", 2.0f)), real), 1, 4);
			for (int i = 0; i < n; ++i) {
				Who w;
				w.name = kName[pool[i % kNames]];
				if (i < real) {
					w.name = seated[i].name;
					if (seated[i].actor) w.actor = seated[i].actor->GetHandle();   // 0.1.32
					if (a_game == Game::Eat) {   // his plate at his chair
						float bd = 1e9f;
						for (int k = 0; k < 6; ++k) {
							const auto s = TableSlot(k);
							const float d = std::hypot(s.x - seated[i].x, s.y - seated[i].y);
							if (d < bd) { bd = d; w.slot = k; }
						}
					}
				}
				w.skill = g_rng.range(25, 85);
				w.drunk = g_rng.range(0, 3);
				w.weight = float(g_rng.unit());
				g_c.ps.push_back(w);
			}
			g_c.pot = int(std::lround(entry * (n + 1) * (1.0 - std::clamp(Ini("ContestHouseCut", 0.1f), 0.0f, 0.9f))));
			if (a_game == Game::Slide) {
				{   // 0.1.33 (his test: "the slide puts you in the wrong place - stand at the slide's side so you see it"): you
					// stand at the counter's west end, just past the start line on the guests' side, looking east down the lane
					// (SlideStandX/Y: the offset from the start line; was: the bar stool at the start line, 0.1.31)
					const auto s = SlideStart();
					casino::PlacePlayer(s.x + Ini("SlideStandX", -110.0f), s.y + Ini("SlideStandY", -30.0f), 0.0f, 1.5708f);
				}
				g_c.round = 0;
				g_c.turn = 0;
				g_c.step = Step::Aim;
				Say(std::format("Mead slide: 3 slides each, {} rivals. Your slide - stop the power marker.", n));
				casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_SLIDE_TURN);   // 0.1.37
			} else {
				// your plate at the slot nearest to you, theirs on the others
				auto* p = Player();
				int   mine = 1;
				if (p) {
					float bd = 1e9f;
					for (int i = 0; i < 6; ++i) {
						bool taken = false;   // 0.1.30e: not a seated rival's place
						for (auto& w : g_c.ps) taken |= !w.you && w.slot == i;
						if (taken) continue;
						const auto s = TableSlot(i), pp = p->GetPosition();
						const float d = std::hypot(s.x - pp.x, s.y - pp.y);
						if (d < bd) { bd = d; mine = i; }
					}
				}
				{   // 0.1.31 (his wish): you sit at your plate (the chair by it)
					const auto s = TableSlot(mine), mid = TableSlot(4);
					casino::SeatPlayer("sweetroll", s.x, s.y + (s.y < mid.y ? -71.0f : 71.0f));
				}
				bool used[6]{};
				used[std::clamp(mine, 0, 5)] = true;
				for (auto& w : g_c.ps) if (!w.you && w.slot >= 0 && w.slot < 6) used[w.slot] = true;
				for (auto& w : g_c.ps) {
					if (w.you) w.slot = mine;
					else {
						if (w.slot < 0) { int k = 0; while (k < 5 && used[k]) ++k; w.slot = k; used[k] = true; }
						w.target = PG::NpcRolls(w.weight, g_rng);
					}
					FillPlate(w);
				}
				g_c.step = Step::Countdown;
				g_c.at = Now() + 3.0;
				Say(std::format("Sweetroll contest: 60 seconds against {}. Ready...", n));
			}
			logger::info("contests: {} joined ({} rivals, pot {})", GameName(a_game), n, g_c.pot);
		}
		void OnMessage(const std::string& a_msg)
		{
			if (a_msg.rfind("pick;", 0) == 0) {   // 0.1.27: from the bartender's list
				const std::string k = a_msg.substr(5);
				g_menu = false;
				if (k == "drink") { Show(false); g_openDrink = true; g_retryAt = Now() + 0.3; return; }   // 0.1.27b: once the cursor is free
				g_offer = k == "slide" ? Game::Slide : k == "dance" ? Game::Dance : Game::Eat;
				casino::PadPage(g_view, false);   // 1.02: the gamepad as keys now (A = Enter: join, slide, eat; the D-pad: the steps)
				Update();
				return;
			}
			if (a_msg == "join") Join(g_offer);
			else if (a_msg.rfind("slide;", 0) == 0) {
				if (g_c.game == Game::Slide && g_c.step == Step::Aim && g_c.turn == 0) StartSlide(std::strtof(a_msg.c_str() + 6, nullptr));
			} else if (a_msg.rfind("bite;", 0) == 0) Bite(std::strtof(a_msg.c_str() + 5, nullptr));
			else if (a_msg.rfind("dmax;", 0) == 0) { if (g_c.game == Game::Dance) g_c.dmax = std::atoi(a_msg.c_str() + 5); }   // 0.1.36b
			else if (a_msg.rfind("dhit;", 0) == 0) {   // 0.1.36b: "dhit;score;combo;judge"
				if (g_c.game != Game::Dance || g_c.ps.empty() || g_c.step != Step::Eating) return;
				const char* s = a_msg.c_str() + 5;
				char*       e = nullptr;
				const long  score = std::strtol(s, &e, 10);
				const long  combo = e && *e == ';' ? std::strtol(e + 1, &e, 10) : 0;
				g_c.ps[0].score = (std::max)(0, int(score));
				g_c.combo = int(combo);
				g_c.judge = e && *e == ';' ? std::string(e + 1) : std::string();
				// a long run of good steps: the floor cheers you (every DanceCheerCombo)
				const int every = (std::max)(5, int(Ini("DanceCheerCombo", 25.0f)));
				if (g_c.combo >= every && g_c.combo / every > g_c.cheered) {
					g_c.cheered = g_c.combo / every;
					if (auto* p = Player()) casino::crowd::Cheer(p->GetPosition(), 1, false);
					casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_STREAK, 3.0f);   // 0.1.37
				}
				if (g_c.combo == 0 && g_c.cheered > 0) casino::voice::Staff(L::kBase_ENT_DANCE_HOST, L::kBase_VOICE_DANCE_MISS, 6.0f, 0.5f);   // 0.1.37: a run broken
				if (g_c.combo == 0) g_c.cheered = 0;
			}
			else if (a_msg == "close") {
				g_menu = false;
				if (g_c.game != Game::None && g_c.step != Step::Done) {   // walking away: the entry stays in the pot
					Say("You leave the contest. The others carry on without you.");
					End();
				}
				Show(false);
			}
		}
		std::string PagePath()
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"party.html").u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		const std::string page = PagePath();
		ML::ViewDesc      vd{};
		vd.size = sizeof(vd);
		vd.name = "party";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Panel;
		if (casino::CreateView(casino::UiMod(), &vd, &g_view) != ML::Result::Ok || !g_view) {
			logger::error("contests: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_view = 0;
			return;
		}
		g_ui->RegisterJSListenerEx(g_view, "gsPartyMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			casino::RunGame([msg]() { OnMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_view);   // 0.1.38: the button click sound
		logger::info("Magelight UI: contests page {}", page);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui || a_event->view != g_view) return false;
		if (a_event->type == ML::Event::ViewDomReady) { g_ready = true; Update(); }
		else if (a_event->type == ML::Event::UIModeExited) {
			const bool byHim = g_shown && !g_releasing;   // Escape
			g_releasing = false;
			if (byHim) {
				g_shown = false;
				g_ui->ShowView(g_view, false);
				casino::RunGame([]() { OnMessage("close"); });
			}
		} else if (a_event->type == ML::Event::ViewLoadFailed) {
			logger::error("contests page did not load: {}", a_event->detail ? a_event->detail : "");
			g_view = 0;
		} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
			logger::warn("contests page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}

	// 0.1.42 (his pick): the dance floor's coloured lights (plugin DISCO0-3, off) - while the dance runs one is on at a
	// time, the next every DanceLightSeconds; all off again after. DanceLights=0: never.
	void DiscoTick()
	{
		static constexpr std::uint32_t kDisco[4] = { L::kBase_DISCO0, L::kBase_DISCO1, L::kBase_DISCO2, L::kBase_DISCO3 };
		static int    lit = -2;   // -2 = not known yet (after a load: make sure all are off)
		static double nextAt = 0;
		const bool on = g_c.game == Game::Dance && g_c.step == Step::Eating && Ini("DanceLights", 1.0f) > 0.5f;
		const double now = Now();
		auto set = [](int a_i, bool a_on) {
			if (auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(kDisco[a_i]))) {
				if (a_on && r->IsDisabled()) r->Enable(false);
				else if (!a_on && !r->IsDisabled()) r->Disable();
			}
		};
		if (!on) {
			if (lit != -1) { for (int i = 0; i < 4; ++i) set(i, false); lit = -1; }
			return;
		}
		if (lit >= 0 && now < nextAt) return;
		const int next = lit < 0 ? 0 : (lit + 1 + int(g_rng.unit() * 2.0)) % 4;   // (sometimes one is skipped)
		if (lit >= 0) set(lit, false);
		set(next, true);
		lit = next;
		nextAt = now + std::clamp(Ini("DanceLightSeconds", 0.8f), 0.2f, 5.0f);
	}

	void Tick()
	{
		DiscoTick();   // 0.1.42
		if (g_retryAt > 0 && Now() >= g_retryAt) {   // 0.1.27b: a panel waits for the cursor (or the drinking panel, after the menu)
			g_retryAt = 0;
			if (g_openDrink) { g_openDrink = false; casino::drink::Open(); }
			else { Update(); Show(true); }
		}
		FreezeProps();
		if (g_tidyTable && g_c.game == Game::None) { g_tidyTable = false; HideRolls(); }   // (a save made mid-contest kept some)
		if (g_c.game == Game::None) return;
		const double now = Now();
		if (g_c.step == Step::Done) { if (now >= g_c.at) End(); return; }
		// you left the floor: the contest ends without you
		if (auto* p = Player()) {
			auto* cell = p->GetParentCell();
			const char* id = cell ? cell->GetFormEditorID() : nullptr;
			if (!id || std::string_view(id) != "CasinoPleasureFloor") { casino::ShowHud("You left the floor: the contest goes on without you."); End(); Show(false); return; }
		}
		if (g_c.game == Game::Slide) {
			if (g_c.step == Step::None && now >= g_c.at) SlideNext();
			else SlideTick();
		} else if (g_c.game == Game::Dance) DanceTick();   // 0.1.36b
		else EatTick();
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		const auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
		if (!base) return false;
		Game g = Game::None;
		if (base->GetFormID() == Full(L::kBase_TSIGN_meadslide_10)) g = Game::Slide;
		else if (base->GetFormID() == Full(L::kBase_TSIGN_sweetroll_10)) g = Game::Eat;
		else return false;
		if (g_c.game == Game::None) g_offer = g;
		g_menu = false;
		if (!g_ui || !g_view || !g_ready) {   // no page: join at once
			if (g_c.game == Game::None) Join(g);
			return true;
		}
		Update();
		Show(true);
		return true;
	}
	bool TableBusy() { return g_c.game == Game::Eat; }
	bool PlayerInContest() { return g_c.game != Game::None && g_c.step != Step::Done; }   // 0.1.31: you stay in your place
	void Leave() { if (PlayerInContest()) OnMessage("close"); }   // 0.1.31: the leave key (as "Give up" on the page)
	// 0.1.27 (his choice): the Pleasure Floor's bartender offers the contests (members.cpp's guard sends her Activate here)
	bool IsHost(RE::TESObjectREFR* a_ref) { return a_ref && L::kBase_REF_BARMAID && a_ref->GetFormID() == Full(L::kBase_REF_BARMAID); }
	// 0.1.36b (his test: "an NPC or a sign you talk to, to start the dance contest"): the Dance Master by the dance floor
	bool IsDanceHost(RE::TESObjectREFR* a_ref) { return a_ref && L::kBase_ENT_DANCE_HOST && a_ref->GetFormID() == Full(L::kBase_ENT_DANCE_HOST); }
	void OpenDance()
	{
		if (g_c.game != Game::None) { Update(); Show(true); return; }   // a contest of yours is on: its panel
		g_menu = false;
		g_offer = Game::Dance;
		if (!g_ui || !g_view || !g_ready) { Join(Game::Dance); return; }   // no page: at once
		Update();
		Show(true);
	}
	void OpenMenu()
	{
		if (g_c.game != Game::None) { Update(); Show(true); return; }   // your contest is on: its panel
		if (casino::drink::Busy()) { casino::drink::Open(); return; }
		if (!g_ui || !g_view || !g_ready) { casino::ShowHud("The bartender runs the mead slide, the drinking contest and the sweetroll contest - the signs on the counter and the long table."); return; }
		g_menu = true;
		Update();
		Show(true);
	}
	void Reset()
	{
		g_c = Contest{};
		g_props.clear();   // (placed temporary references are gone after a load)
		g_tidyTable = true;
		Show(false);
	}
}
