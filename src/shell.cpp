// The Golden Septim: the shell game ("Find the Septim") at the casino tables (0.1.11).
//
// Ported from his SkyShell: the same cups and coin (GS_SH_* activators in CasinoTowerTest.esp, his models in
// meshes\SkyShell), the same rounds, swaps and tricks. Differences:
// - it starts from a shell table's sign ("Shell Game - 25 gold"), not from dialogue;
// - the bet is the table's own; the game and the prize follow it (SkyShell's 10 / 20 / 50 games);
// - no innkeeper host, no voices: short HUD lines; the casino's own sounds.
// 0.1.17: you play from the chair: Left / Right choose a cup (it lifts a little), Enter picks it; or 1-4 pick the cup
// counted from your left. After a game Enter plays again; standing up leaves. A panel shows the round and the keys.

#include "pch.h"

#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "shell.h"
#include "house.h"   // 0.1.36c: key names as he set them

#include <chrono>
#include <cmath>
#include <format>
#include <random>

namespace casino
{
	// from main.cpp
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	void DicePanel(const std::string& a_json);   // 0.1.17: the score panel
	void DicePanelHide();
	void DicePick(const std::string& a_json, bool a_show);   // 0.1.43: the clickable panel - here the cups under the cursor
	bool ToScreen(const RE::NiPoint3& a_p, float& a_x, float& a_y);
	void TableKey(std::uint32_t a_code);
}

namespace casino::shell
{
	namespace
	{
		namespace L = casino::layout;

		constexpr int   kMaxCups = 5;
		constexpr float kSpacing = 15.0f;   // between cup centres
		constexpr float kLift = 13.0f;      // how high a cup lifts to show
		constexpr float kPi = 3.14159265f;
		constexpr float kWalkAway = 400.0f;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		double       Smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
		std::mt19937 g_rng{ std::random_device{}() };
		int          RandInt(int a_lo, int a_hi) { return std::uniform_int_distribution<int>(a_lo, a_hi)(g_rng); }
		float        Rand01() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng); }

		std::string g_lastHud;   // 0.1.17: the panel's status line
		void Hud(const std::string& a_text) { g_lastHud = a_text; ShowHud(a_text); }
		void Say(const std::string& a_text) { g_lastHud = a_text; }   // the panel only

		RE::TESBoundObject* GoldForm() { return RE::TESForm::LookupByID<RE::TESBoundObject>(0xF); }
		int PlayerGold()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* gold = GoldForm();
			return player && gold ? player->GetItemCount(gold) : 0;
		}
		void GiveGold(int a_amount)   // negative takes it away
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* gold = GoldForm();
			if (!player || !gold || a_amount == 0) return;
			if (a_amount > 0) player->AddObjectToContainer(gold, nullptr, a_amount, nullptr);
			else {
				const int take = (std::min)(-a_amount, PlayerGold());
				if (take > 0) player->RemoveItem(gold, take, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			}
		}

		template <class T>
		T* Own(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh ? casino::FastForm<T>(a_local, L::kPlugin) : nullptr;
		}

		RE::TESObjectREFR* Ref(const RE::ObjectRefHandle& h) { return h.get().get(); }

		// ------------------------------------------------------------------ the games (SkyShell's)

		enum Trick : int { kFake = 1, kDouble = 2, kLong = 4 };
		struct RoundDef
		{
			int   cups, swaps;
			float time;    // seconds per swap
			int   tricks;
		};
		struct Step { int finds, pays; };   // 0.1.19: finds in a row -> the stake times pays (you may stop there)
		struct GameDef
		{
			int                   stake = 0, prize = 0;
			std::vector<RoundDef> rounds;
			std::vector<Step>     steps;
			int MaxCups() const { int m = 3; for (auto& r : rounds) m = (std::max)(m, r.cups); return m; }
		};

		// 0.1.19 (his rules): one ladder for every table: 3 finds in a row give the stake back (x1), 5 pay x2, 7 x4, 10 x10,
		// 15 x25. At each of these steps you may take the money or go on (a miss loses it all). Each step is harder: more
		// cups and quicker swaps (3 cups, then 4 from the 6th find, 5 from the 11th). GoldenSeptim.ini: ShellStepFinds1..5,
		// ShellStepPays1..5, ShellSpeed (1 = as here, bigger = quicker).
		GameDef MakeGame(int a_bet)
		{
			GameDef g;
			g.stake = a_bet;
			static const int defFinds[5]{ 3, 5, 7, 10, 15 }, defPays[5]{ 1, 2, 4, 10, 25 };
			for (int k = 0; k < 5; ++k) {
				const int f = int(IniSetting(std::format("ShellStepFinds{}", k + 1).c_str(), float(defFinds[k])));
				const int p = int(IniSetting(std::format("ShellStepPays{}", k + 1).c_str(), float(defPays[k])));
				if (f > (g.steps.empty() ? 0 : g.steps.back().finds)) g.steps.push_back({ f, (std::max)(1, p) });
			}
			const float speed = (std::max)(0.3f, IniSetting("ShellSpeed", 1.0f));
			static const int   cupsAt[5]{ 3, 3, 4, 4, 5 };
			static const float timeAt[5]{ 0.52f, 0.43f, 0.39f, 0.33f, 0.28f };
			static const int   tricksAt[5]{ kLong, kFake | kLong, kFake | kLong, kFake | kDouble | kLong, kFake | kDouble | kLong };
			const int total = g.steps.back().finds;
			for (int r = 0, stage = 0; r < total; ++r) {
				while (stage + 1 < int(g.steps.size()) && r >= g.steps[stage].finds) ++stage;
				const int   s = (std::min)(stage, 4);
				const int   inStage = r - (stage ? g.steps[stage - 1].finds : 0);
				const float t = (timeAt[s] - 0.012f * float(inStage)) / speed;
				g.rounds.push_back({ cupsAt[s], 8 + r, (std::max)(0.18f, t), tricksAt[s] });
			}
			g.prize = a_bet * g.steps.back().pays;
			return g;
		}
		int StepAt(const GameDef& a_d, int a_finds)   // the step reached with a_finds finds in a row (-1 = none)
		{
			for (int k = 0; k < int(a_d.steps.size()); ++k) if (a_d.steps[k].finds == a_finds) return k;
			return -1;
		}

		// ------------------------------------------------------------------ state (game thread only)

		enum class Phase { kNone, kShow, kCover, kShuffle, kPick, kReveal, kBetween, kEnd, kOver, kChoice };   // kOver (0.1.17): Enter plays again; kChoice (0.1.19): take the money or go on

		struct Swap
		{
			int   a = 0, b = 0, a2 = -1, b2 = -1;   // slots that trade cups (a second pair for a double swap)
			int   dir = 1, dir2 = 1;
			bool  fake = false;
			float time = 0.6f, pause = 0.0f;
		};

		struct Game
		{
			GameDef             def;
			RE::ObjectRefHandle cup[kMaxCups];
			RE::ObjectRefHandle coin;
			bool                keyframed[kMaxCups + 1]{};
			int                 placed = 0;        // cups in the world
			int                 cups = 3;          // cups in play this round
			RE::NiPoint2        slot[kMaxCups];
			RE::NiPoint2        centre;
			float               top = 0, facing = 0;
			std::uint32_t       cupBase = 0;
			int                 at[kMaxCups]{ 0, 1, 2, 3, 4 };   // at[cup] = slot the cup stands on
			int                 coinCup = 1;
			int                 round = 0;
			Phase               phase = Phase::kNone;
			double              phaseStart = 0;
			std::vector<Swap>   swaps;
			int                 swapIdx = 0;
			int                 picked = -1;
			bool                paid = false;      // the stake was taken (the game runs)
			bool                newBest = false;   // 0.1.42: this game beat your best run
			bool                sfxDone = false;   // the sound of this phase was played
			int                 sfxSwap = -1;      // the last swap that had its slide sound
			int                 sel = 1;           // 0.1.17: the slot you have chosen (Left / Right)
			int                 net = 0;           // this visit
			std::string         panel;
		} g;

		std::vector<RE::FormID> g_leftovers;   // our objects in a save made during a game (deleted after the load)
		// 0.1.43 (his test: "no mouse support to select a cup"): while you pick, the cursor comes (dicepick.html, shell mode);
		// each cup is a click area on the screen, an arrow stands over the one under the mouse (or chosen with the keys)
		bool        g_pickOff = false;    // "Use keys" / Escape: keys only until you sit down again
		bool        g_pickShown = false;
		std::string g_pickJson;
		double      g_pickSentAt = 0;     // (the camera moves a little all the time: the cups' places go out at most every 50 ms)
		int         g_pickSentSel = -1;

		enum class Sfx { kCoinDrop, kCupDown, kCupSlide, kCoins, kWin };
		void Play(Sfx a_s)
		{
			std::uint32_t id = 0;
			switch (a_s) {
			case Sfx::kCoinDrop: id = L::kBase_SND_SLOT_COIN_IN; break;
			case Sfx::kCupDown: id = L::kBase_SND_UI_BET_CLICK; break;
			case Sfx::kCupSlide: id = L::kBase_SND_MEAD_SLIDE; break;
			case Sfx::kCoins: id = L::kBase_SND_CHIPS_BET; break;
			case Sfx::kWin: id = L::kBase_SND_CHIPS_WIN; break;
			}
			PlaySoundAt({ g.centre.x, g.centre.y, g.top + 10.0f }, id);
		}

		bool HaveObjects()
		{
			for (int i = 0; i < g.placed; ++i)
				if (!Ref(g.cup[i])) return false;
			return Ref(g.coin) != nullptr;
		}

		bool Loaded()
		{
			if (!Ref(g.coin) || !Ref(g.coin)->Get3D()) return false;
			for (int i = 0; i < g.placed; ++i)
				if (!Ref(g.cup[i]) || !Ref(g.cup[i])->Get3D()) return false;
			return true;
		}

		void Place(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, int a_idx)
		{
			if (!a_ref) return;
			auto* root = a_ref->Get3D();
			if (!g.keyframed[a_idx] && root) {
				g.keyframed[a_idx] = true;
				a_ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
			}
			a_ref->data.location = a_pos;
			a_ref->data.angle = { 0.0f, 0.0f, 0.0f };
			if (!root) return;
			a_ref->Update3DPosition(true);
			const auto& w = root->world.translate;
			if (std::fabs(w.x - a_pos.x) + std::fabs(w.y - a_pos.y) + std::fabs(w.z - a_pos.z) > 0.5f) {
				root->local.translate = a_pos;
				root->local.rotate = RE::NiMatrix3();
				RE::NiUpdateData ud{};
				root->Update(ud);
			}
		}

		RE::NiPoint3 SlotPoint(int a_slot, float a_lift = 0) { return { g.slot[a_slot].x, g.slot[a_slot].y, g.top + a_lift }; }

		void Layout(int a_cups)
		{
			const RE::NiPoint2 right{ std::cos(g.facing), -std::sin(g.facing) };
			for (int i = 0; i < a_cups; ++i) {
				const float o = kSpacing * (float(i) - float(a_cups - 1) * 0.5f);
				g.slot[i] = { g.centre.x + right.x * o, g.centre.y + right.y * o };
			}
			g.cups = a_cups;
		}

		void Clear()
		{
			for (int i = 0; i < g.placed; ++i)
				if (auto* r = Ref(g.cup[i])) { r->Disable(); r->SetDelete(true); }
			if (auto* r = Ref(g.coin)) { r->Disable(); r->SetDelete(true); }
			g = Game{};
			DicePanelHide();
			if (g_pickShown) { g_pickShown = false; g_pickJson.clear(); DicePick("", false); }   // 0.1.43
		}

		bool PlaceCups(int a_count)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* base = Own<RE::TESObjectACTI>(g.cupBase);
			if (!player || !base) return false;
			for (int i = g.placed; i < a_count; ++i) {
				auto ref = player->PlaceObjectAtMe(base, false);
				if (!ref) return false;
				g.cup[i] = ref->GetHandle();
				ref->data.location = { g.centre.x, g.centre.y, g.top + kLift };
				ref->data.angle = { 0.0f, 0.0f, 0.0f };
				g.placed = i + 1;
			}
			return true;
		}

		// ------------------------------------------------------------------ rounds

		void SetPhase(Phase p)
		{
			g.phase = p;
			g.phaseStart = Now();
			g.sfxDone = false;
		}

		void PlanSwaps(const RoundDef& a_r)
		{
			const int  n = (std::max)(2, a_r.swaps);
			const bool allowFake = a_r.tricks & kFake, allowDouble = (a_r.tricks & kDouble) && a_r.cups >= 4, allowLong = a_r.tricks & kLong;
			g.swaps.clear();
			int lastA = -1, lastB = -1;
			for (int i = 0; i < n; ++i) {
				Swap s;
				auto pair = [&](bool a_long, int a_avoid1, int a_avoid2, int& a, int& b) {
					for (int tries = 0; tries < 50; ++tries) {
						a = RandInt(0, a_r.cups - 1);
						const int dist = a_long ? RandInt(2, (std::max)(2, a_r.cups - 1)) : 1;
						b = a + (RandInt(0, 1) ? dist : -dist);
						if (b < 0 || b >= a_r.cups) continue;
						if (a == a_avoid1 || a == a_avoid2 || b == a_avoid1 || b == a_avoid2) continue;
						if ((std::min)(a, b) == (std::min)(lastA, lastB) && (std::max)(a, b) == (std::max)(lastA, lastB) && tries < 40) continue;
						return;
					}
					a = 0; b = 1;
				};
				const bool isLong = allowLong && a_r.cups >= 3 && Rand01() < 0.25f;
				pair(isLong, -1, -1, s.a, s.b);
				if (allowDouble && Rand01() < 0.25f) {
					pair(false, s.a, s.b, s.a2, s.b2);
					if (s.a2 == s.a || s.a2 == s.b || s.b2 == s.a || s.b2 == s.b) s.a2 = s.b2 = -1;
				}
				s.fake = allowFake && s.a2 < 0 && i > 0 && i < n - 1 && Rand01() < 0.15f;
				s.dir = RandInt(0, 1) ? 1 : -1;
				s.dir2 = -s.dir;
				float t = a_r.time * (0.92f + 0.16f * Rand01());   // a little life
				if (isLong) t *= 1.2f;
				s.time = (std::max)(0.16f, t);
				lastA = s.a; lastB = s.b;
				g.swaps.push_back(s);
			}
			g.swapIdx = 0;
			g.sfxSwap = -1;
			logger::info("shell: round {}: {} cups, {} swaps, {:.2f} s", g.round + 1, a_r.cups, n, a_r.time);
		}

		void StartRound()
		{
			const RoundDef& r = g.def.rounds[g.round];
			if (r.cups > g.placed && !PlaceCups(r.cups)) { Hud("The cups are gone. The game is over."); Clear(); return; }
			Layout(r.cups);
			for (int i = 0; i < kMaxCups; ++i) g.at[i] = i;
			g.coinCup = RandInt(0, r.cups - 1);
			g.picked = -1;
			g.sel = (r.cups - 1) / 2;
			PlanSwaps(r);
			SetPhase(Phase::kShow);
			Say(std::format("Round {}: {} cups.", g.round + 1, r.cups));
		}

		void Finish(bool a_won)
		{
			const auto& d = g.def;
			logger::info("shell: game over: {} ({} rounds of {})", a_won ? "won" : "lost", g.round + (a_won ? 1 : 0), d.rounds.size());
			g.paid = false;
			if (a_won) {
				g.net += d.prize;
				GiveGold(d.prize);
				casino::members::AddWon(d.prize, "the Shell Game");   // 0.1.30e
				Play(Sfx::kWin);
				Hud(std::format("{} in a row! You win {} gold. You have {}.{}", g.round + 1, d.prize, PlayerGold(), g.newBest ? " A new best run!" : ""));   // 0.1.42
				g.newBest = false;
				casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_WIN);   // 0.1.37
			} else {
				Hud(std::format("Not this one. You lost {} gold.", d.stake));
			}
			SetPhase(Phase::kEnd);
		}

		void Draw(const RE::NiPoint3* a_p)
		{
			for (int i = 0; i < g.placed; ++i)   // cups not in play this round wait under the table
				Place(Ref(g.cup[i]), i < g.cups ? a_p[i] : RE::NiPoint3{ g.centre.x, g.centre.y, g.top - 200.0f }, i);
			const auto& c = a_p[g.coinCup];
			Place(Ref(g.coin), { c.x, c.y, g.top + 0.3f }, kMaxCups);
		}

		// where a cup on slot a_from is during a swap (rotation round the middle of the pair)
		RE::NiPoint3 Swing(int a_from, int a_other, double a_k, int a_dir, bool a_fake)
		{
			const RE::NiPoint2 A = g.slot[a_from], B = g.slot[a_other];
			const RE::NiPoint2 M{ (A.x + B.x) / 2, (A.y + B.y) / 2 };
			const float        ang = a_fake ? float(0.45 * kPi * std::sin(kPi * a_k)) * float(a_dir) : float(kPi * a_k) * float(a_dir);
			const float        dx = A.x - M.x, dy = A.y - M.y;
			const float        cs = std::cos(ang), sn = std::sin(ang);
			return { M.x + dx * cs - dy * sn, M.y + dy * cs + dx * sn, g.top };
		}
	}

	// ------------------------------------------------------------------ the casino's side

	namespace
	{
		std::string JsonText(std::string_view a_s)
		{
			std::string out = "\"";
			for (const char ch : a_s) { if (ch == '"' || ch == '\\') out += '\\'; if (ch != '\n' && ch != '\r') out += ch; }
			return out + "\"";
		}
		void UpdatePanel()
		{
			const auto& d = g.def;
			const int   found = g.phase == Phase::kChoice || g.phase == Phase::kBetween ? g.round + 1 : g.round;   // finds in a row so far
			std::string lines = std::format("{{\"k\":\"Round\",\"v\":\"{} ({} cups)\"}},{{\"k\":\"In a row\",\"v\":\"{}\"}}", g.round + 1, g.cups, found);
			if (g.phase == Phase::kChoice) lines += std::format(",{{\"k\":\"Take now\",\"v\":\"{} gold\",\"c\":\"you\"}}", d.prize);
			for (const auto& s : d.steps)   // the next step
				if (s.finds > found) { lines += std::format(",{{\"k\":\"{} in a row\",\"v\":\"{} gold\",\"c\":\"you\"}}", s.finds, d.stake * s.pays); break; }
			lines += std::format(",{{\"k\":\"This visit\",\"v\":{}}}", JsonText(g.net > 0 ? std::format("+{} gold", g.net) : std::format("{} gold", g.net)));
			// 0.1.42 (his pick): your best run at the shell tables (saved with the member's record)
			if (casino::members::Best("shell_best_run", found) && found >= 3) g.newBest = true;
			lines += std::format(",{{\"k\":\"Your best run\",\"v\":\"{} in a row\"}}", casino::members::Stat("shell_best_run"));
			static const char* names[5][5]{ { "the cup" }, { "left", "right" }, { "left", "middle", "right" }, { "far left", "left", "right", "far right" },
				{ "far left", "left", "middle", "right", "far right" } };
			if (g.phase == Phase::kPick) lines += std::format(",{{\"k\":\"Your cup\",\"v\":\"{}\",\"c\":\"you\"}}", names[std::clamp(g.cups, 1, 5) - 1][std::clamp(g.sel, 0, 4)]);
			std::string keys;
			if (g.phase == Phase::kPick) keys = std::format("Click a cup - or {} / {}: choose   {}: pick it   1-{}: a cup from the left", casino::house::Name("left"), casino::house::Name("right"), casino::house::Main(), g.cups);
			else if (g.phase == Phase::kOver) keys = PlayerGold() >= d.stake ? std::format("{}: play again ({} gold)   {} twice: leave", casino::house::Main(), d.stake, casino::house::Name("leave")) : std::string("Not enough gold.   ") + casino::house::Name("leave") + " twice: leave";
			else if (g.phase == Phase::kShow || g.phase == Phase::kCover || g.phase == Phase::kShuffle) keys = "Watch the cups...";
			else if (g.phase == Phase::kChoice) keys = std::format("{}: go on (a miss loses it)   {}: take {} gold", casino::house::Main(), casino::house::Name("bank"), d.prize);
			const std::string json = std::format("{{\"game\":\"Find the Septim\",\"bet\":{},\"lines\":[{}],\"status\":{},\"keys\":{}}}", d.stake, lines,
				JsonText(g_lastHud), JsonText(keys));
			if (json != g.panel) { g.panel = json; DicePanel(json); }
		}
		void PickSlot(int a_slot)
		{
			for (int i = 0; i < g.cups; ++i)
				if (g.at[i] == a_slot) { g.picked = i; g.sel = a_slot; SetPhase(Phase::kReveal); return; }
		}
		// 0.1.43: the cups as click areas - where each slot is on the screen (0..1, y down) and how big the cup looks
		void UpdatePick()
		{
			const bool want = g.phase == Phase::kPick && !g_pickOff && IniSetting("DiceClickUi", 1.0f) > 0.5f && IniSetting("ShellClickUi", 1.0f) > 0.5f;
			if (!want) {
				if (g_pickShown) { g_pickShown = false; g_pickJson.clear(); DicePick("", false); }
				return;
			}
			const RE::NiPoint2 right{ std::cos(g.facing), -std::sin(g.facing) };
			std::string        cups;
			for (int s = 0; s < g.cups; ++s) {
				const RE::NiPoint3 c = SlotPoint(s, 5.0f);   // the cup's middle (it is about 10 high)
				float x = 0, y = 0, xr = 0, yr = 0, xt = 0, yt = 0;
				if (!ToScreen(c, x, y) || !ToScreen({ c.x + right.x * 6.0f, c.y + right.y * 6.0f, c.z }, xr, yr) || !ToScreen({ c.x, c.y, c.z + 9.0f }, xt, yt)) continue;
				const float r = std::hypot(xr - x, (yr - y) * 9.0f / 16.0f);   // in screen widths
				cups += std::format("{}{{\"s\":{},\"x\":{:.3f},\"y\":{:.3f},\"r\":{:.4f},\"top\":{:.3f}}}", cups.empty() ? "" : ",", s, x, y, r, yt);
			}
			const std::string json = std::format("{{\"game\":\"Find the Septim\",\"bet\":{},\"shell\":{{\"sel\":{},\"cups\":[{}]}}}}", g.def.stake, g.sel, cups);
			if (json == g_pickJson && g_pickShown) return;
			if (g_pickShown && g.sel == g_pickSentSel && Now() - g_pickSentAt < 0.05) return;
			g_pickJson = json;
			g_pickShown = true;
			g_pickSentAt = Now();
			g_pickSentSel = g.sel;
			DicePick(json, true);
		}
	}

	bool Active() { return g.phase != Phase::kNone; }

	// 0.1.17: keys while you sit at the table
	void OnKey(std::uint32_t a_code)
	{
		if (!Active()) return;
		if (g.phase == Phase::kPick) {
			if (a_code == 203) g.sel = (std::max)(0, g.sel - 1);
			else if (a_code == 205) g.sel = (std::min)(g.cups - 1, g.sel + 1);
			else if (a_code == 28) PickSlot(g.sel);
			else if (a_code >= 2 && int(a_code) - 2 < g.cups) PickSlot(int(a_code) - 2);
			Play(Sfx::kCupDown);
			return;
		}
		if (g.phase == Phase::kChoice) {   // 0.1.19: go on, or take the money
			if (a_code == 28) { ++g.round; StartRound(); }
			else if (a_code == 48) {
				g.paid = false;
				g.net += g.def.prize;
				GiveGold(g.def.prize);
				casino::members::AddWon(g.def.prize, "the Shell Game");
				Play(Sfx::kWin);
				Hud(std::format("You take {} gold after {} in a row. You have {}.{}", g.def.prize, g.round + 1, PlayerGold(),
					g.newBest ? " A new best run!" : std::format(" Your best run: {}.", casino::members::Stat("shell_best_run"))));   // 0.1.42
				g.newBest = false;
				logger::info("shell: cashed out {} after {} finds", g.def.prize, g.round + 1);
				SetPhase(Phase::kEnd);
			}
			return;
		}
		if (g.phase == Phase::kOver && a_code == 28) {
			if (PlayerGold() < g.def.stake) { Hud(std::format("You need {} gold for this table.", g.def.stake)); return; }
			GiveGold(-g.def.stake);
			casino::members::AddWagered(g.def.stake);   // 0.1.30: membership points
			g.def = MakeGame(g.def.stake);   // (a fresh ladder)
			g.paid = true;
			g.net -= g.def.stake;
			g.round = 0;
			Play(Sfx::kCoins);
			Hud(std::format("{} gold paid. 3 in a row: your gold back, 5: x2, 7: x4, 10: x10, 15: x25. You may stop at each step.", g.def.stake));
			StartRound();
			return;
		}
		if (g.phase == Phase::kShow || g.phase == Phase::kCover || g.phase == Phase::kShuffle) Hud("Wait until the cups stop.");
	}

	// 0.1.43: the clickable cups - "key:<scancode>" (a click on a cup = its key 1-5; E, B, the arrows), "sel:<slot>" (the
	// mouse is over a cup: the arrow and the panel follow), "off" (Use keys)
	void OnPickMsg(const std::string& a_msg)
	{
		if (!Active()) return;
		if (a_msg == "off") {
			if (REL::Module::IsVR()) { casino::ShowHud("VR: the panel stays - there are no keys in VR."); return; }   // 1.07: VR only
			g_pickOff = true;
			UpdatePick();
			Hud(std::format("The keys play again: {} / {} and {}, or 1-{}.", casino::house::Name("left"), casino::house::Name("right"), casino::house::Main(), g.cups));
			return;
		}
		if (a_msg.rfind("sel:", 0) == 0) {
			const int s = std::atoi(a_msg.c_str() + 4);
			if (g.phase == Phase::kPick && s >= 0 && s < g.cups && s != g.sel) { g.sel = s; Play(Sfx::kCupDown); }
			return;
		}
		if (a_msg.rfind("key:", 0) == 0) {
			const auto code = std::uint32_t(std::atoi(a_msg.c_str() + 4));
			if (code == 38) TableKey(38);   // the leave key: asks first, as everywhere
			else OnKey(code);
		}
	}
	void PickClosed() { g_pickOff = true; }

	void End()   // you stood up
	{
		if (!Active()) return;
		if (g.paid) Hud(std::format("You left the table. The {} gold stays with the house.", g.def.stake));
		logger::info("shell: you stood up, {:+} gold in all", g.net);
		Clear();
	}

	bool Start(float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY)
	{
		if (Active()) { Hud("Finish this game first."); return false; }
		const GameDef def = MakeGame(a_bet);
		const std::uint32_t cupBase = a_bet >= 50 ? L::kBase_SH_CUPMETAL : L::kBase_SH_CUPWOOD;   // pewter cups at the high tables
		if (!Own<RE::TESObjectACTI>(cupBase) || !Own<RE::TESObjectACTI>(L::kBase_SH_COIN)) { Hud("The cups are missing (update GoldenSeptim.esp)."); return false; }
		if (PlayerGold() < def.stake) { Hud(std::format("You need {} gold for this table.", def.stake)); return false; }
		auto*              player = RE::PlayerCharacter::GetSingleton();
		const RE::NiPoint2 pp{ a_fromX, a_fromY };   // 0.1.17: your chair

		g = Game{};
		g_lastHud.clear();
		g_pickOff = false;   // 0.1.43: the clickable cups again for this visit
		g.def = def;
		g.cupBase = cupBase;
		float facing = std::atan2(a_tableX - pp.x, a_tableY - pp.y);   // from the player to the table, snapped to its sides
		facing = std::round(facing / (kPi / 2)) * (kPi / 2);
		g.facing = facing;
		g.centre = { a_tableX, a_tableY };
		g.top = a_top;
		Layout(def.rounds[0].cups);
		if (!PlaceCups(def.rounds[0].cups)) { Hud("The cups could not be laid out."); Clear(); return false; }
		auto coin = player->PlaceObjectAtMe(Own<RE::TESObjectACTI>(L::kBase_SH_COIN), false);
		if (!coin) { Hud("The cups could not be laid out."); Clear(); return false; }
		g.coin = coin->GetHandle();
		coin->data.location = { g.centre.x, g.centre.y, g.top + 0.3f };
		coin->data.angle = { 0.0f, 0.0f, 0.0f };

		GiveGold(-def.stake);
		casino::members::AddWagered(def.stake);
		g.paid = true;
		g.net = -def.stake;
		Play(Sfx::kCoins);
		Hud(std::format("{} gold paid. 3 in a row: your gold back, 5: x2, 7: x4, 10: x10, 15: x25. You may stop at each step.", def.stake));
		logger::info("shell: table at ({:.0f}, {:.0f}), top {:.1f}: stake {}, prize {}, {} rounds", a_tableX, a_tableY, a_top, def.stake, def.prize, def.rounds.size());
		StartRound();
		return true;
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !Active()) return false;
		if (Ref(g.coin) == a_ref) return true;
		for (int i = 0; i < g.placed; ++i) {
			if (Ref(g.cup[i]) != a_ref) continue;
			if (g.phase == Phase::kPick && i < g.cups) {
				g.picked = i;
				SetPhase(Phase::kReveal);
			} else if (g.phase == Phase::kShow || g.phase == Phase::kCover || g.phase == Phase::kShuffle) {
				Hud("Wait until the cups stop.");
			}
			return true;
		}
		return false;
	}

	void Tick()
	{
		if (g.phase == Phase::kNone) return;
		if (!HaveObjects()) { Hud("The cups are gone. The game is over."); Clear(); return; }
		UpdatePanel();
		UpdatePick();   // 0.1.43
		{
			const auto  pp = RE::PlayerCharacter::GetSingleton()->GetPosition();
			const float dx = pp.x - g.centre.x, dy = pp.y - g.centre.y;
			if (dx * dx + dy * dy > kWalkAway * kWalkAway || std::fabs(pp.z - g.top) > 300.0f) {
				Hud(g.paid ? "You walked away. The stake stays with the house." : "You walked away from the table.");
				Clear();
				return;
			}
		}
		const double t = Now() - g.phaseStart;
		RE::NiPoint3 p[kMaxCups];
		auto restAt = [&](float lift) { for (int i = 0; i < g.cups; ++i) p[i] = SlotPoint(g.at[i], lift); };

		switch (g.phase) {
		case Phase::kShow:
			restAt(kLift);
			Draw(p);
			if (!Loaded()) { g.phaseStart = Now(); break; }
			if (!g.sfxDone && t > 0.3) { g.sfxDone = true; Play(Sfx::kCoinDrop); }
			if (t > (g.round == 0 ? 2.5 : 1.6)) SetPhase(Phase::kCover);
			break;
		case Phase::kCover:
			restAt(kLift * float(1.0 - Smooth(t / 0.9)));
			Draw(p);
			if (!g.sfxDone && t > 0.85) { g.sfxDone = true; Play(Sfx::kCupDown); }
			if (t > 1.4) { SetPhase(Phase::kShuffle); casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_SHELL_SHUFFLE, 0.0f, g.round == 0 ? 1.0f : 0.35f); }   // 0.1.37
			break;
		case Phase::kShuffle:
			{
				restAt(0);
				if (g.swapIdx >= int(g.swaps.size())) {
					Draw(p);
					SetPhase(Phase::kPick);
					casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_SHELL_PICK, 0.0f, 0.5f);   // 0.1.37
					if (g.round == 0) Hud(std::format("Where is the septim? Click a cup - or {} / {} and {} (or 1-{}).", casino::house::Name("left"), casino::house::Name("right"), casino::house::Main(), g.cups));
					break;
				}
				const Swap&  s = g.swaps[g.swapIdx];
				const double k = Smooth((t - s.pause) / s.time);
				if (g.sfxSwap != g.swapIdx && t >= s.pause) {
					g.sfxSwap = g.swapIdx;
					if (g.swapIdx % 3 == 0) Play(Sfx::kCupSlide);   // (not every swap: the sound is longer than a swap)
				}
				for (int i = 0; i < g.cups; ++i) {
					const int at = g.at[i];
					if (at == s.a) p[i] = Swing(s.a, s.b, k, s.dir, s.fake);
					else if (at == s.b) p[i] = Swing(s.b, s.a, k, s.dir, s.fake);
					else if (s.a2 >= 0 && at == s.a2) p[i] = Swing(s.a2, s.b2, k, s.dir2, false);
					else if (s.a2 >= 0 && at == s.b2) p[i] = Swing(s.b2, s.a2, k, s.dir2, false);
				}
				Draw(p);
				if (t >= s.pause + s.time) {
					auto trade = [&](int a, int b) {
						for (int i = 0; i < g.cups; ++i) {
							if (g.at[i] == a) g.at[i] = b;
							else if (g.at[i] == b) g.at[i] = a;
						}
					};
					if (!s.fake) trade(s.a, s.b);
					if (s.a2 >= 0) trade(s.a2, s.b2);
					++g.swapIdx;
					g.phaseStart = Now();
				}
			}
			break;
		case Phase::kPick:
			restAt(0);   // (0.1.19: the chosen cup no longer lifts: the coin showed under it; the panel names your cup)
			Draw(p);
			break;
		case Phase::kReveal:
			{
				restAt(0);
				const double k1 = Smooth(t / 0.45), k2 = Smooth((t - 0.8) / 0.45);
				for (int i = 0; i < g.cups; ++i) p[i].z = g.top + kLift * float(i == g.picked ? k1 : k2);
				Draw(p);
				if (!g.sfxDone && t > 0.4 && g.picked == g.coinCup) { g.sfxDone = true; Play(Sfx::kCoinDrop); }
				if (t > 1.5) {
					const bool found = g.picked == g.coinCup;
					logger::info("shell: round {}: picked {}, coin under {} -> {}", g.round + 1, g.picked, g.coinCup, found ? "found" : "missed");
					if (!found) casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_SHELL_WRONG);   // 0.1.37
					else if (g.round + 1 < int(g.def.rounds.size()) && StepAt(g.def, g.round + 1) < 0) casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_SHELL_RIGHT, 0.0f, 0.6f);
					if (!found) Finish(false);
					else if (g.round + 1 >= int(g.def.rounds.size())) { g.def.prize = g.def.stake * g.def.steps.back().pays; Finish(true); }
					else if (const int k = StepAt(g.def, g.round + 1); k >= 0) {   // 0.1.19: a step: take the money or go on
					g.def.prize = g.def.stake * g.def.steps[k].pays;
					Hud(std::format("{} in a row! Take {} gold ({}), or go on for more ({}).", g.round + 1, g.def.prize, casino::house::Name("bank"), casino::house::Main()));
					casino::voice::Say(casino::voice::NearestCroupier(800.0f), L::kBase_VOICE_CRO_SHELL_GOON);   // 0.1.37
					SetPhase(Phase::kChoice);
				} else { Say(std::format("Found it! {} in a row.", g.round + 1)); SetPhase(Phase::kBetween); }
				}
			}
			break;
		case Phase::kBetween:
			restAt(kLift);
			Draw(p);
			if (t > 1.2) { ++g.round; StartRound(); }
			break;
		case Phase::kChoice:   // 0.1.19: the cups wait lifted until you choose
			restAt(kLift);
			Draw(p);
			break;
		case Phase::kEnd:
			restAt(kLift);
			Draw(p);
			if (t > 3.0) SetPhase(Phase::kOver);   // 0.1.17: you are still at the table: Enter plays again
			break;
		case Phase::kOver:
			restAt(kLift);
			Draw(p);
			break;
		default:
			break;
		}
	}

	void Reset()
	{
		g = Game{};
		DicePanelHide();
		if (g_pickShown) { g_pickShown = false; g_pickJson.clear(); DicePick("", false); }   // 0.1.43
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		std::vector<RE::FormID> refs;
		for (int i = 0; i < g.placed; ++i)
			if (auto* r = Ref(g.cup[i])) refs.push_back(r->GetFormID());
		if (auto* r = Ref(g.coin)) refs.push_back(r->GetFormID());
		if (refs.empty() || !a_intfc->OpenRecord(kSaveRecord, 1)) return;
		const auto n = static_cast<std::uint32_t>(refs.size());
		a_intfc->WriteRecordData(n);
		for (auto id : refs) a_intfc->WriteRecordData(id);
	}

	void ReadSaved(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t n = 0;
		a_intfc->ReadRecordData(n);
		for (std::uint32_t i = 0; i < n && i < 100; ++i) {
			RE::FormID r = 0, rr = 0;
			a_intfc->ReadRecordData(r);
			if (a_intfc->ResolveFormID(r, rr)) g_leftovers.push_back(rr);
		}
	}

	void AfterLoad()
	{
		for (auto id : g_leftovers) {
			auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
			auto* base = ref ? ref->GetBaseObject() : nullptr;
			auto* file = base ? base->GetFile(0) : nullptr;
			if (!file || std::string_view(file->GetFilename()) != L::kPlugin) continue;   // only our own things
			ref->Disable();
			ref->SetDelete(true);
		}
		g_leftovers.clear();
	}
}
