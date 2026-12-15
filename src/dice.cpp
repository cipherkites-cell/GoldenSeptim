// The Golden Septim: Dice Poker and Six Bones on the real tables (0.1.11).
//
// Activate a dice table's sign ("Six Bones - 10 gold"): the bet is taken, your dice (and the house's) appear in the
// tray, round buttons in front of you. Everything is played on the table:
// - ROLL throws your dice: the DLL picks each face first (fair), then the die tumbles into place with that face up
//   (keyframed, no physics: no die leaves the table).
// - Activate a die to pick it (it lifts): Six Bones = the scoring dice you keep; Dice Poker = the dice to throw again.
// - Six Bones: THROW AGAIN (keep the picked dice, throw the rest) or BANK (keep them and bank the turn). First to 3000.
// - Dice Poker: every round both throw five dice, then each may throw some again once (THROW); best hand takes the
//   round, first to three rounds wins. NEXT starts the next round.
// - QUIT leaves (a match not finished is lost). The house plays its own dice on the far side of the tray.
// 0.1.17: you play from the chair with keys (the buttons stay hidden): Enter = roll / throw / next / play again,
// 1-6 = pick your die counted from the left, B = bank (Six Bones). Standing up leaves.
// A small Magelight panel (Data\Magelight\GoldenSeptim\dicepanel.html) shows the score, the turn and the hands.
//
// Rules and the opponent's play are ported from his SkyDice 2.1 (rules.js: bonesScorer, bonesPolicy, bonesChoose,
// pokerHand, pokerCompare, pokerChoose), with the house rules off and no special dice (his call, 2026-12-05).
//
// The die model (meshes\GoldenSeptim\Dice\Die.nif): origin = centre, 1 = +Z, 6 = -Z, 2 = +Y, 5 = -Y, 3 = +X, 4 = -X.
// The die's shapes are turned (like SkyJack's cards) so the rolled face is on top. GoldenSeptim.ini [General]
// DieFlip=1 swaps 2/5 and 3/4 if a die ever shows the wrong side up.

#include "pch.h"
#include "lang.h"   // 0.1.43

#include "dice.h"
#include "house.h"   // 0.1.36c: key names as he set them
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "seats.h"

#include <chrono>
#include <climits>
#include <cmath>
#include <deque>
#include <format>
#include <memory>
#include <optional>
#include <random>

namespace casino
{
	// from main.cpp
	void  ShowHud(const std::string& a_text);
	void  PlayDiceSound(const std::string& a_request);   // "name:volume", Sound\FX\GoldenSeptim\Dice\<name>.wav
	void  DicePanel(const std::string& a_json);          // shows / updates the panel
	void  DicePanelHide();
	float IniSetting(const char* a_key, float a_default);
	void  DicePick(const std::string& a_json, bool a_show);   // 0.1.22: the clickable panel (dicepick.html), on your move
}

namespace casino::dice
{
	namespace
	{
		namespace L = casino::layout;

		constexpr float kPi = 3.14159265f;
		constexpr int   kNeg = INT_MIN / 4;   // "-Infinity": a die that can't score
		// 0.1.19 (his wish: the dice were too big and too far): each player throws into a small tray in front of them
		// (DiceTray.nif at half size, spawned here), the house in front of the croupier; the dice are 0.65 of the model
		// 0.1.24 (his wish: "even smaller, and they must not overlap"): 0.5 = a die 2 units wide (was 2.6)
		constexpr float kDieScale = 0.5f;
		constexpr float kYaw = 0.35f;         // a die lands turned at most this much (radians): with it, a die needs 2.6 units
		constexpr float kHalf = 2.0f * kDieScale;   // the die's half size
		constexpr float kTrayScale = 0.5f;
		constexpr float kTrayFloor = 0.3f;    // the small tray's floor above the table top
		constexpr float kAreaDist = 30.0f;    // a player's tray: this far from the table's middle, towards them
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
		float        RandF(float a_lo, float a_hi) { return a_lo + (a_hi - a_lo) * Rand01(); }

		void Hud(const std::string& a_text) { ShowHud(a_text); }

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

		// ================================================================== the rules (SkyDice 2.1, rules.js)

		using Counts = std::array<int, 7>;   // index 1..6
		Counts CountsOf(const std::vector<int>& a_values)
		{
			Counts c{};
			for (int v : a_values) ++c[v];
			return c;
		}
		int Key(const Counts& c)
		{
			int k = 0;
			for (int f = 1; f <= 6; ++f) k = k * 7 + c[f];
			return k;
		}

		// ---- Six Bones: the best score using ALL dice in c; kNeg if some die can't score
		std::unordered_map<int, int> g_memo;
		int BestAll(const Counts& c)
		{
			const int key = Key(c);
			if (auto it = g_memo.find(key); it != g_memo.end()) return it->second;
			int total = 0;
			for (int f = 1; f <= 6; ++f) total += c[f];
			if (total == 0) { g_memo[key] = 0; return 0; }
			int  best = kNeg;
			auto tryTake = [&](const Counts& a_take, int a_pts) {
				Counts n = c;
				for (int f = 1; f <= 6; ++f) { n[f] -= a_take[f]; if (n[f] < 0) return; }
				const int r = BestAll(n);
				if (r > kNeg) best = (std::max)(best, a_pts + r);
			};
			auto all = [&](int a_from, int a_to) { for (int f = a_from; f <= a_to; ++f) if (c[f] < 1) return false; return true; };
			if (all(1, 6)) tryTake({ 0, 1, 1, 1, 1, 1, 1 }, 1500);
			if (all(1, 5)) tryTake({ 0, 1, 1, 1, 1, 1, 0 }, 500);
			if (all(2, 6)) tryTake({ 0, 0, 1, 1, 1, 1, 1 }, 750);
			for (int f = 1; f <= 6; ++f)
				for (int k = 3; k <= c[f]; ++k) {
					const int base = f == 1 ? 1000 : f * 100;
					Counts    take{};
					take[f] = k;
					tryTake(take, base * (1 << (k - 3)));
				}
			if (c[1] >= 1) tryTake({ 0, 1, 0, 0, 0, 0, 0 }, 100);
			if (c[5] >= 1) tryTake({ 0, 0, 0, 0, 0, 1, 0 }, 50);
			g_memo[key] = best;
			return best;
		}
		int ScoreOf(const std::vector<int>& a_values) { return a_values.empty() ? kNeg : BestAll(CountsOf(a_values)); }
		// the best points that can be kept from a throw (any part of it); kNeg = bust
		int BestKeep(const std::vector<int>& a_values)
		{
			const Counts c = CountsOf(a_values);
			Counts       sub{};
			int          best = kNeg;
			std::function<void(int)> walk = [&](int f) {
				if (f > 6) {
					int s = 0;
					for (int g = 1; g <= 6; ++g) s += sub[g];
					if (s) best = (std::max)(best, BestAll(sub));
					return;
				}
				for (int k = 0; k <= c[f]; ++k) { sub[f] = k; walk(f + 1); }
				sub[f] = 0;
			};
			walk(1);
			return best;
		}
		bool CanScore(const std::vector<int>& a_values) { return BestKeep(a_values) > kNeg; }

		// ---- Six Bones: the best play for a whole turn (bonesPolicy, "open" rules: any turn may bank)
		constexpr int kCap = 6000, kSteps = kCap / 50 + 1;
		struct Policy
		{
			std::array<std::array<double, kSteps>, 7> V{}, ROLL{};
			bool ready = false;
			double Val(int t, int n) const { return t >= kCap ? double(t) : V[n][t / 50]; }
			double Roll(int t, int n) const { return t >= kCap ? 0.0 : ROLL[n][std::clamp((t + 25) / 50, 0, kSteps - 1)]; }
		} g_policy;
		void BuildPolicy()
		{
			if (g_policy.ready) return;
			const int fact[7]{ 1, 1, 2, 6, 24, 120, 720 };
			struct Keep { int used, pts; };
			struct Throw { double p; std::vector<Keep> keeps; };
			std::array<std::vector<Throw>, 7> throws;
			for (int n = 1; n <= 6; ++n) {
				Counts c{};
				std::function<void(int, int)> walk = [&](int f, int left) {
					if (f == 6) {
						c[6] = left;
						double ways = fact[n];
						for (int i = 1; i <= 6; ++i) ways /= fact[c[i]];
						std::array<int, 7> best;
						best.fill(kNeg);
						Counts sub{};
						std::function<void(int)> w2 = [&](int g) {
							if (g > 6) {
								int used = 0;
								for (int i = 1; i <= 6; ++i) used += sub[i];
								if (!used) return;
								const int pts = BestAll(sub);
								if (pts > kNeg && pts > best[used]) best[used] = pts;
								return;
							}
							for (int k = 0; k <= c[g]; ++k) { sub[g] = k; w2(g + 1); }
							sub[g] = 0;
						};
						w2(1);
						Throw t{ ways / std::pow(6.0, n), {} };
						for (int u = 1; u <= 6; ++u) if (best[u] > kNeg) t.keeps.push_back({ u, best[u] });
						throws[n].push_back(std::move(t));
						return;
					}
					for (int k = 0; k <= left; ++k) { c[f] = k; walk(f + 1, left - k); }
				};
				walk(1, n);
			}
			for (int i = kSteps - 1; i >= 0; --i) {
				const int t = i * 50;
				for (int n = 1; n <= 6; ++n) {
					double e = 0;
					for (const auto& th : throws[n]) {
						double best = 0;   // no keep = bust
						for (const auto& k : th.keeps) {
							const int left = n - k.used ? n - k.used : 6;
							best = (std::max)(best, g_policy.Val(t + k.pts, left));
						}
						e += th.p * best;
					}
					g_policy.ROLL[n][i] = e;
					g_policy.V[n][i] = (std::max)(double(t), e);
				}
			}
			g_policy.ready = true;
		}

		struct Style { float risk, slip; bool sharp; };
		Style StyleFor(int a_bet) { return a_bet >= 50 ? Style{ 1.0f, 0.0f, true } : Style{ 1.0f, 0.2f, false }; }   // khajiit / regular

		struct BonesChoice { std::vector<int> keep; int pts = 0; bool bank = false; bool ok = false; };
		// which scoring dice the house keeps, and whether it banks (bonesChoose)
		BonesChoice BonesChoose(const std::vector<int>& a_values, int a_turnPts, int a_me, int a_you, int a_target, const Style& a_st)
		{
			BuildPolicy();
			double    r = a_st.risk;
			const int oppNeeds = a_target - a_you;
			const bool chase = oppNeeds <= 400;          // you will probably win next turn: keep throwing until the target
			if (!chase) {
				if (a_me - a_you > 1000) r *= 0.92;      // well ahead: a little more careful
				else if (a_you - a_me > 1000) r *= 1.1;  // well behind: a little bolder
			}
			const int n = int(a_values.size());
			struct Cand { std::vector<int> idx; int pts, left, t; double value, bankV, roll; bool wins; };
			std::optional<Cand> best;
			for (int mask = 1; mask < (1 << n); ++mask) {
				std::vector<int> idx, vals;
				for (int i = 0; i < n; ++i) if (mask & (1 << i)) { idx.push_back(i); vals.push_back(a_values[i]); }
				const int pts = ScoreOf(vals);
				if (pts <= kNeg) continue;
				const int    left = n - int(idx.size()) ? n - int(idx.size()) : 6;
				const int    t = a_turnPts + pts;
				const double bankV = t;
				const bool   wins = a_me + t >= a_target;
				const double roll = g_policy.Roll(t, left) * r;
				const double value = wins ? 1e18 : chase ? roll + 1e-6 * bankV : (std::max)(bankV, roll);
				if (!best || value > best->value || (value == best->value && idx.size() < best->idx.size()))
					best = Cand{ idx, pts, left, t, value, bankV, roll, wins };
			}
			BonesChoice out;
			if (!best) return out;
			out.ok = true;
			out.keep = best->idx;
			out.pts = best->pts;
			out.bank = best->wins || (!chase && best->bankV >= best->roll);
			if (a_st.sharp && best->left == 6 && !best->wins) out.bank = false;   // never banks on hot dice
			return out;
		}

		// ---- Dice Poker
		constexpr const char* kHandNames[]{ "Nothing", "A pair", "Two pairs", "Three of a kind", "Low straight", "High straight", "Full house",
			"Four of a kind", "Five of a kind" };
		struct Hand { int rank = -1; std::vector<int> key; int face = 0, face2 = 0; };
		Hand PokerHand(const std::vector<int>& a_values)
		{
			Counts c = CountsOf(a_values);
			std::vector<std::pair<int, int>> groups;   // (count, face)
			for (int f = 6; f >= 1; --f) if (c[f]) groups.push_back({ c[f], f });
			std::stable_sort(groups.begin(), groups.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second > b.second; });
			Hand h;
			for (auto& g : groups) h.key.push_back(g.second);
			std::vector<int> s = a_values;
			std::sort(s.begin(), s.end());
			const bool high = s == std::vector<int>{ 2, 3, 4, 5, 6 }, low = s == std::vector<int>{ 1, 2, 3, 4, 5 };
			const int  g0 = groups[0].first, g1 = groups.size() > 1 ? groups[1].first : 0;
			if (g0 == 5) h.rank = 8;
			else if (g0 == 4) h.rank = 7;
			else if (g0 == 3 && g1 == 2) h.rank = 6;
			else if (high) h.rank = 5;
			else if (low) h.rank = 4;
			else if (g0 == 3) h.rank = 3;
			else if (g0 == 2 && g1 == 2) h.rank = 2;
			else if (g0 == 2) h.rank = 1;
			else h.rank = 0;
			h.face = groups[0].second;
			h.face2 = groups.size() > 1 ? groups[1].second : 0;
			return h;
		}
		int PokerCompare(const Hand& a, const Hand& b)   // > 0 when a beats b
		{
			if (a.rank != b.rank) return a.rank - b.rank;
			for (std::size_t i = 0; i < (std::max)(a.key.size(), b.key.size()); ++i) {
				const int d = (i < a.key.size() ? a.key[i] : 0) - (i < b.key.size() ? b.key[i] : 0);
				if (d) return d;
			}
			return 0;
		}
		std::string HandText(const Hand& h)
		{
			if (h.rank < 0) return "-";
			switch (h.rank) {
			case 1: case 3: case 7: case 8: return std::format("{} ({}s)", kHandNames[h.rank], h.face);
			case 2: case 6: return std::format("{} ({}s and {}s)", kHandNames[h.rank], h.face, h.face2);
			case 0: return std::format("Nothing (high {})", h.face);
			default: return kHandNames[h.rank];
			}
		}
		int Popcount(int m) { int n = 0; while (m) { n += m & 1; m >>= 1; } return n; }
		// which dice to throw again (bit mask): pokerChoose with plain dice
		int PokerChoose(const std::vector<int>& a_values, const Hand& a_against, bool a_finalOpp, float a_slip)
		{
			struct Scored { int mask; double score; };
			std::vector<Scored> scored;
			for (int mask = 0; mask < 32; ++mask) {
				std::vector<int> pos;
				for (int i = 0; i < 5; ++i) if (mask & (1 << i)) pos.push_back(i);
				const int    k = int(pos.size());
				int          total = 1;
				for (int i = 0; i < k; ++i) total *= 6;
				const double p = 1.0 / total;
				double       win = 0, avg = 0;
				std::vector<int> v = a_values;
				for (int o = 0; o < total; ++o) {
					int x = o;
					for (int i = 0; i < k; ++i) { v[pos[i]] = 1 + x % 6; x /= 6; }
					const Hand h = PokerHand(v);
					const int  cmp = PokerCompare(h, a_against);
					win += p * (cmp > 0 ? 1.0 : cmp == 0 ? 0.5 : 0.0);
					avg += p * h.rank;
				}
				const double raw = a_finalOpp ? win + 0.001 * avg / 8 : win * 0.7 + (avg / 8) * 0.3;
				scored.push_back({ mask, std::round(raw * 1e9) / 1e9 });
			}
			std::stable_sort(scored.begin(), scored.end(), [](const Scored& a, const Scored& b) {
				return a.score != b.score ? a.score > b.score : Popcount(a.mask) < Popcount(b.mask);
			});
			if (a_slip > 0 && Rand01() < a_slip) return scored[(std::min)(int(scored.size()) - 1, 1 + RandInt(0, 1))].mask;   // a careless choice
			return scored[0].mask;
		}

		// ================================================================== things on the table

		// x = to the player's right, y = away from the player, z = above the table top
		struct Item
		{
			RE::ObjectRefHandle ref;
			bool                die = false;
			bool                keyframed = false;
			bool                hidden = false;
			RE::NiPoint3        from, to;
			float               arc = 0;
			double              start = 0, time = 0;
			// a die: its face up and its turn on the table; while it tumbles, it spins around 'axis' (turns: whole turns)
			int                 face = 1;
			float               yawFrom = 0, yawTo = 0;
			RE::NiPoint3        axis{ 1, 0, 0 };
			float               turns = 0;
			float               scale = 1.0f;   // 0.1.19: the model's size (dice, the small trays)
			bool Moving(double a_now) const { return a_now < start + time; }
		};

		struct Die
		{
			Item* item = nullptr;
			int   value = 1;
			bool  aside = false;   // Six Bones: kept this turn
			bool  sel = false;     // picked by the player (or the house)
			bool  rolled = false;
			int   cell = -1;       // 0.1.24: its spot in the tray's 3 x 2 grid (a thrown die only lands on a free spot)
		};

		enum Button : int { kRoll, kAgain, kBank, kThrow, kNext, kQuit, kButtons };
		// 0.1.34 (his wish: Dice Poker with the other guests too): the sides - 0 = you, 1 = the house, 2 / 3 = the guests on
		// the table's other two chairs. Alone you play the house (as before); with guests at the table, all play against
		// each other (no house): everyone pays the table's bet and the winner of the match takes the pot.
		constexpr int kSides = 4;

		enum class Phase { kNone, kBusy, kPlayerRoll, kPlayerPick, kRoundOver, kOver };

		struct Game
		{
			bool                poker = false;
			int                 bet = 0;
			bool                paid = false;        // the bet is on the table (a match runs)
			Style               style{};
			Phase               phase = Phase::kNone;
			RE::NiPoint2        centre, right, away;
			float               top = 0, facing = 0, trayDepth = 14.0f;
			std::array<RE::NiPoint2, kSides> area{};      // 0.1.19: each side's tray (table plan: x right, y away from you)
			std::array<std::vector<Die>, kSides> sets;    // 0 = the player, 1 = the house, 2 / 3 = guests (0.1.34)
			std::array<Item*, kSides> trays{};
			int                 table = -1;                // 0.1.34: kTables index
			std::array<int, kSides> seat{ -1, -1, -1, -1 };   //   the chair of a guest side
			std::array<int, kSides> guest{ -1, -1, -1, -1 };  //   who plays it this match (seats.cpp guest index)
			std::array<std::string, kSides> names;
			std::vector<int>    order;                     //   the sides that play this match (you first)
			bool                multi = false;             //   guests play: everyone against everyone, the pot to the winner
			int                 pot = 0;
			std::array<Item*, kButtons> buttons{};
			int                 turn = 0;
			std::string         status;
			// Six Bones
			std::array<int, 2>  score{};
			int                 target = 3000, turnPts = 0;
			bool                hot = false;
			// Dice Poker
			std::array<int, kSides>  wins{};
			std::array<Hand, kSides> hands{};
			int                 round = 1, need = 3, starter = 0, stage = 0;
			std::vector<std::unique_ptr<Item>> items;
			// the next step (one at a time): after a_time, or when nothing moves any more
			std::function<void()> next;
			double              nextAt = 0;
			bool                nextAfterMoves = false;
			double              landAt = 0;
			int                 shown = 0;           // 0.1.17: the moves you have now (bit per button; the keys use them)
		} g;

		std::vector<RE::FormID> g_leftovers;

		RE::TESObjectREFR* Ref(const RE::ObjectRefHandle& h) { return h.get().get(); }
		// 0.1.34: a side's name (2 / 3: the guest who plays it)
		std::string Who(int a_side) { return a_side == 0 ? std::string("You") : a_side == 1 ? std::string("The house") : g.names[a_side]; }

		void Later(double a_secs, std::function<void()> a_f)
		{
			g.next = std::move(a_f);
			g.nextAt = Now() + a_secs;
			g.nextAfterMoves = false;
		}
		void WhenStill(std::function<void()> a_f)
		{
			g.next = std::move(a_f);
			g.nextAt = 0;
			g.nextAfterMoves = true;
		}

		RE::NiPoint3 World(const RE::NiPoint3& a_p)
		{
			return { g.centre.x + g.right.x * a_p.x + g.away.x * a_p.y, g.centre.y + g.right.y * a_p.x + g.away.y * a_p.y, g.top + a_p.z };
		}

		using M3 = std::array<std::array<float, 3>, 3>;
		M3 Mul(const M3& a, const M3& b)
		{
			M3 r{};
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j)
					r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
			return r;
		}
		M3 AxisAngle(const RE::NiPoint3& a, float t)
		{
			const float c = std::cos(t), s = std::sin(t), C = 1 - c;
			return { { { c + a.x * a.x * C, a.x * a.y * C - a.z * s, a.x * a.z * C + a.y * s },
				{ a.y * a.x * C + a.z * s, c + a.y * a.y * C, a.y * a.z * C - a.x * s },
				{ a.z * a.x * C - a.y * s, a.z * a.y * C + a.x * s, c + a.z * a.z * C } } };
		}
		// the turn that brings face f on top (1 = +Z, 6 = -Z, 2 = +Y, 5 = -Y, 3 = +X, 4 = -X)
		M3 FaceUp(int f)
		{
			static const bool flip = IniSetting("DieFlip", 0.0f) > 0.5f;
			if (flip) {
				if (f == 2) f = 5; else if (f == 5) f = 2;
				else if (f == 3) f = 4; else if (f == 4) f = 3;
			}
			switch (f) {
			case 6: return AxisAngle({ 1, 0, 0 }, kPi);
			case 2: return AxisAngle({ 1, 0, 0 }, kPi / 2);
			case 5: return AxisAngle({ 1, 0, 0 }, -kPi / 2);
			case 3: return AxisAngle({ 0, 1, 0 }, -kPi / 2);
			case 4: return AxisAngle({ 0, 1, 0 }, kPi / 2);
			default: return AxisAngle({ 0, 0, 1 }, 0);
			}
		}

		void Put(Item& a_it, const RE::NiPoint3& a_local, float a_yaw, const M3* a_rot)
		{
			auto* ref = Ref(a_it.ref);
			if (!ref) return;
			const RE::NiPoint3 pos = World(a_local);
			const float        yaw = g.facing + a_yaw;
			ref->data.location = pos;
			ref->data.angle = { 0.0f, 0.0f, yaw };
			auto* root = ref->Get3D();
			if (!root) return;
			if (!a_it.keyframed) {
				a_it.keyframed = true;
				ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
			}
			ref->Update3DPosition(true);
			bool        update = false;
			const auto& w = root->world.translate;
			if (std::fabs(w.x - pos.x) + std::fabs(w.y - pos.y) + std::fabs(w.z - pos.z) > 0.5f) {   // the 3D did not follow: set it here
				const float c = std::cos(yaw), s = std::sin(yaw);
				root->local.translate = pos;
				auto& m = root->local.rotate.entry;
				m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
				m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
				m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
				update = true;
			}
			if (a_rot || a_it.scale != 1.0f)
				if (auto* node = root->AsNode()) {
					for (auto& child : node->GetChildren()) {
						if (!child) continue;
						if (a_rot) {
							auto& m = child->local.rotate.entry;
							for (int i = 0; i < 3; ++i)
								for (int j = 0; j < 3; ++j) m[i][j] = (*a_rot)[i][j];
							child->local.translate = { 0.0f, 0.0f, 0.0f };
						}
						child->local.scale = a_it.scale;
					}
					update = true;
				}
			if (update) {
				RE::NiUpdateData ud{};
				root->Update(ud);
			}
		}

		Item* Spawn(std::uint32_t a_local, bool a_die, const RE::NiPoint3& a_at)
		{
			// 0.1.21d FIX (dice could not be laid out since 0.1.19): LookupForm<TESBoundObject> can never find anything -
			// CommonLib checks form->Is(T::FORMTYPE) and TESBoundObject has none. Look the form up plainly, then ask it.
			auto* dh = RE::TESDataHandler::GetSingleton();
			auto* form = dh ? casino::FastForm(a_local, L::kPlugin) : nullptr;
			auto* base = form && form->IsBoundObject() ? static_cast<RE::TESBoundObject*>(form) : nullptr;   // (an activator, or the tray: a static)
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!base || !player) {
				logger::warn("dice: no base object {:06X} ({}), form type {}", a_local, a_die ? "die" : "prop", base ? -1 : -2);
				return nullptr;
			}
			auto ref = player->PlaceObjectAtMe(base, false);
			if (!ref) ref = player->PlaceObjectAtMe(base, true);   // 0.1.20: a second try, as a persistent reference
			if (!ref) {
				logger::warn("dice: could not place {:06X} ({}), form type {}", a_local, a_die ? "die" : "prop", int(base->GetFormType()));
				return nullptr;
			}
			ref->data.location = World(a_at);
			ref->data.angle = { 0.0f, 0.0f, g.facing };
			auto it = std::make_unique<Item>();
			it->ref = ref->GetHandle();
			it->die = a_die;
			it->scale = 1.0f;   // 0.1.33c: the die model is 2 units itself now (the 0.5 child scale was not kept: dice drawn at 4, overlapping)
			it->from = it->to = a_at;
			if (a_die) it->yawFrom = it->yawTo = RandF(-kYaw, kYaw);
			g.items.push_back(std::move(it));
			return g.items.back().get();
		}

		RE::NiPoint3 Where(const Item& a_it, double a_now)
		{
			const double k = a_it.time > 0 ? Smooth((a_now - a_it.start) / a_it.time) : 1.0;
			if (a_now < a_it.start) return a_it.from;
			return { a_it.from.x + (a_it.to.x - a_it.from.x) * float(k), a_it.from.y + (a_it.to.y - a_it.from.y) * float(k),
				a_it.from.z + (a_it.to.z - a_it.from.z) * float(k) };
		}

		void Move(Item* a_it, const RE::NiPoint3& a_to, double a_time, float a_arc = 0, double a_delay = 0)
		{
			if (!a_it) return;
			const double now = Now();
			a_it->from = Where(*a_it, now);
			a_it->yawFrom = a_it->Moving(now) ? a_it->yawFrom : a_it->yawTo;
			a_it->to = a_to;
			a_it->arc = a_arc;
			a_it->turns = 0;
			a_it->start = now + a_delay;
			a_it->time = a_time;
		}

		bool Busy()
		{
			const double now = Now();
			for (auto& it : g.items)
				if (Ref(it->ref) && (it->Moving(now) || !Ref(it->ref)->Get3D())) return true;
			return false;
		}

		void DrawAll()
		{
			const double now = Now();
			for (auto& up : g.items) {
				Item& it = *up;
				if (!Ref(it.ref)) continue;
				if (it.hidden) { Put(it, { it.to.x, it.to.y, -200.0f }, 0, nullptr); continue; }
				const double k = now < it.start ? 0.0 : it.time > 0 ? Smooth((now - it.start) / it.time) : 1.0;
				RE::NiPoint3 p = Where(it, now);
				p.z += it.arc * float(std::sin(kPi * k));
				if (it.die) {
					const float yaw = it.yawFrom + (it.yawTo - it.yawFrom) * float(k);
					const M3    rot = it.turns > 0 ? Mul(AxisAngle(it.axis, it.turns * 2 * kPi * float(1.0 - k)), FaceUp(it.face)) : FaceUp(it.face);
					Put(it, p, yaw, &rot);
				} else {
					Put(it, p, 0, nullptr);
				}
			}
		}

		// ---- the layout (0.1.19): each side has a small tray (20 x 14) kAreaDist from the middle, towards its owner;
		// the dice land in a 3 x 2 grid in it. Kept dice (Six Bones) wait in a row between the tray and the middle.
		RE::NiPoint3 Grid(int a_side, int a_i, float a_jitter)
		{
			// 0.1.24: spots 3.4 apart across, 3.6 between the rows; jitter 0.3 -> at least 2.8 between two dice, and a
			// turned die needs 2.6 at most (2 wide, kYaw): they never touch
			static constexpr float xs[3]{ -3.4f, 0.0f, 3.4f };
			const auto& a = g.area[a_side];
			return { a.x + xs[a_i % 3] + RandF(-a_jitter, a_jitter), a.y + (a_i < 3 ? -1.8f : 1.8f) + RandF(-a_jitter * 0.6f, a_jitter * 0.6f), kTrayFloor + kHalf };
		}
		RE::NiPoint3 Cell(int a_side, int a_i) { return Grid(a_side, a_i, 0.3f); }   // where a die lands
		RE::NiPoint3 Rest(int a_side, int a_i) { return Grid(a_side, a_i, 0.0f); }   // an unthrown die
		RE::NiPoint3 AsideSpot(int a_side, int a_i)   // Six Bones: kept dice, between the tray and the middle
		{
			const auto& a = g.area[a_side];
			return { a.x * 0.5f - 7.5f + 3.0f * float(a_i), a.y * 0.5f, kHalf };   // 0.1.24: 3.0 apart (was 2.2: they overlapped)
		}
		RE::NiPoint3 ButtonSpot(int a_b)
		{
			float x = 0;
			switch (a_b) {
			case kRoll: case kThrow: case kNext: x = -5.0f; break;
			case kAgain: x = -10.0f; break;
			case kBank: x = 0.0f; break;
			default: x = 10.0f; break;   // quit
			}
			return { x, -(g.trayDepth + 9.0f), 0.0f };
		}

		// ================================================================== panel, buttons, sounds

		bool g_pickOff = false;   // 0.1.22: "Use keys" - no clickable panel until you sit down again

		std::string JsonText(std::string_view a_s)
		{
			std::string out = "\"";
			for (const char c : a_s) {
				if (c == '"' || c == '\\') out += '\\';
				if (c != '\n' && c != '\r') out += c;
			}
			return out + "\"";
		}
		std::vector<int> Values(int a_side, bool a_activeOnly = false)
		{
			std::vector<int> v;
			for (auto& d : g.sets[a_side]) if (!a_activeOnly || !d.aside) v.push_back(d.value);
			return v;
		}
		std::vector<int> Picked(int a_side)
		{
			std::vector<int> v;
			for (auto& d : g.sets[a_side]) if (d.sel) v.push_back(d.value);
			return v;
		}

		bool Can(int a_b) { return (g.shown >> a_b) & 1; }
		// your dice that a number key picks now, left to right as you see them
		std::vector<Die*> Pickable()
		{
			std::vector<Die*> v;
			if (g.phase != Phase::kPlayerPick || g.turn != 0) return v;
			for (auto& d : g.sets[0]) if (!d.aside && d.rolled && d.item) v.push_back(&d);
			std::sort(v.begin(), v.end(), [](const Die* a, const Die* b) { return a->item->to.x < b->item->to.x; });
			return v;
		}
		std::string DiceJson()
		{
			std::vector<Die*> all;
			for (auto& d : g.sets[0]) if (d.item && d.rolled) all.push_back(&d);
			std::sort(all.begin(), all.end(), [](const Die* a, const Die* b) { return a->aside != b->aside ? b->aside : a->item->to.x < b->item->to.x; });
			const auto pick = Pickable();
			std::string s;
			for (auto* d : all) {
				int n = 0;
				for (int i = 0; i < int(pick.size()); ++i) if (pick[i] == d) n = i + 1;
				// 0.1.36 (his wish: the panel = the real red tray with the dice where they really lie): x / y on the table plan
				// from the tray's middle (x right, y away from you; the tray is 20 x 14), r = the die's turn (radians)
				const auto& a = g.area[0];
				s += std::format("{}{{\"n\":{},\"v\":{},\"sel\":{},\"aside\":{},\"x\":{:.2f},\"y\":{:.2f},\"r\":{:.2f}}}", s.empty() ? "" : ",", n, d->value,
					d->sel ? "true" : "false", d->aside ? "true" : "false", d->item->to.x - a.x, d->item->to.y - a.y, d->item->yawTo);
			}
			return s;
		}
		std::string KeysText()
		{
			switch (g.phase) {
			case Phase::kPlayerRoll: return Can(kRoll) ? std::format("{}: roll your dice   {} twice: leave (the bet is lost)", casino::house::Main(), casino::house::Name("leave")) : std::string();
			case Phase::kPlayerPick:
				if (g.poker) return std::format("1-5: pick dice to throw again   {}: throw them (none picked: stand)", casino::house::Main());
				return std::format("1-6: pick scoring dice   {}: keep them, throw the rest   {}: keep them and bank", casino::house::Main(), casino::house::Name("bank"));
			case Phase::kRoundOver: return casino::house::Main() + ": next round";
			case Phase::kOver: return std::format("{}: play again ({} gold)   {} twice: leave", casino::house::Main(), g.bet, casino::house::Name("leave"));
			default: return "";
			}
		}
		// 0.1.22: what you can do now, as buttons for the clickable panel (the same as the keys: scancode, label)
		std::string ActsJson()
		{
			std::vector<std::pair<int, std::string>> a;
			switch (g.phase) {
			case Phase::kPlayerRoll: if (Can(kRoll)) a.push_back({ 28, "Roll the dice" }); break;
			case Phase::kPlayerPick:
				if (g.poker) a.push_back({ 28, Picked(0).empty() ? std::string("Stand (keep all)") : std::string("Throw the picked dice") });
				else {
					if (Can(kAgain)) a.push_back({ 28, "Keep them, throw the rest" });
					if (Can(kBank)) a.push_back({ 48, "Keep them and bank" });
				}
				break;
			case Phase::kRoundOver: a.push_back({ 28, "Next round" }); break;
			case Phase::kOver: a.push_back({ 28, std::format("Play again ({} gold)", g.bet) }); break;
			default: break;
			}
			std::string s;
			for (const auto& [c, t] : a) s += std::format("{}{{\"c\":{},\"t\":{}}}", s.empty() ? "" : ",", c, JsonText(t));
			return s;
		}
		// 0.1.34 (his wish: one UI for the card games): Dice Poker plays from the action bar - Roll, your five dice (click /
		// E picks the ones to throw again), Throw / Stand, Next round, Play again, Leave (asks once more)
		int  g_barTurn = 0;
		bool g_barWasTurn = false;
		void UpdateBar()
		{
			const bool turn = g.phase == Phase::kPlayerRoll || g.phase == Phase::kPlayerPick || g.phase == Phase::kRoundOver || g.phase == Phase::kOver;
			if (turn && !g_barWasTurn) ++g_barTurn;
			g_barWasTurn = turn;
			std::vector<Die*> all;
			for (auto& d : g.sets[0]) if (d.item && d.rolled) all.push_back(&d);
			std::sort(all.begin(), all.end(), [](const Die* a, const Die* b) { return a->item->to.x < b->item->to.x; });
			const auto  pick = Pickable();
			std::string items;
			for (auto* d : all) {
				int n = 0;
				for (int i = 0; i < int(pick.size()); ++i) if (pick[i] == d) n = i + 1;
				items += std::format("{}{{\"kind\":\"die\",\"id\":\"{}\",\"v\":{},\"sel\":{},\"on\":{}}}", items.empty() ? "" : ",", n ? std::format("die:{}", n) : std::string(),
					d->value, d->sel ? "true" : "false", n ? "true" : "false");
			}
			{   // 0.1.34c: look at one of your dice and press E / click: it is picked (or put back)
				std::vector<std::pair<std::string, RE::NiPoint3>> tg;
				for (int i = 0; i < int(pick.size()); ++i) tg.push_back({ std::format("die:{}", i + 1), World(pick[i]->item->to) });
				BarTargets(std::move(tg));
			}
			std::string btns, focus;
			auto btn = [&btns](std::string_view a_id, const std::string& a_text, std::string_view a_key, bool a_on, const std::string& a_extra = {}) {
				btns += std::format("{}{{\"id\":{},\"t\":{},\"k\":{},\"on\":{}{}}}", btns.empty() ? "" : ",", JsonText(a_id), JsonText(a_text), JsonText(a_key), a_on ? "true" : "false", a_extra);
			};
			switch (g.phase) {
			case Phase::kPlayerPick: {
				const int k = int(Picked(0).size());
				btn("throw", k ? std::format("Throw {} again", k) : std::string("Stand (keep all)"), casino::house::Main(), true);
				focus = "throw";
				break;
			}
			case Phase::kRoundOver: btn("next", "Next round", casino::house::Main(), true); focus = "next"; break;
			case Phase::kOver: btn("again", std::format("Play again ({} gold)", g.bet), casino::house::Main(), true); focus = "again"; break;
			default: btn("roll", "Roll the dice", casino::house::Main(), g.phase == Phase::kPlayerRoll && Can(kRoll)); focus = "roll"; break;
			}
			const std::string lv = casino::house::Name("leave") + " twice: leave";   // 0.1.36c
			const std::string tip = g.phase == Phase::kPlayerPick ? "Mouse wheel: choose a die - click or E: throw it again (or keep it).   " + lv : lv;
			Bar(std::format("{{\"game\":\"Dice Poker\",\"hint\":{},\"tip\":{},\"turn\":{},\"turnNo\":{},\"focus\":{},\"items\":[{}],\"buttons\":[{}]}}", JsonText(g.status),
				    JsonText(tip), turn ? "true" : "false", g_barTurn, JsonText(focus), items, btns),
				turn, g_barTurn);
		}
		void UpdatePick()
		{
			// 0.1.34: the action bar instead. 0.1.35 (his test: the dice on the table are too far to pick by looking at them):
			// Dice Poker uses the Six Bones panel again (the cursor, big dice to click) unless DicePokerBar=1
			// 0.1.35b (his test: the panel works but the table's buttons and dice are gone): the bar again, easier - the mouse
			// wheel walks through your dice, a click / E picks the chosen one, or look at a die (wider aim now)
			// 0.1.35c (his idea): the panel is the table seen from above - his choice again (DicePokerBar=1: the bar)
			if (g.poker && BarAvailable() && IniSetting("DicePokerBar", 0.0f) > 0.5f) { DicePick("", false); UpdateBar(); return; }
			const bool yourMove = g.phase == Phase::kPlayerRoll || g.phase == Phase::kPlayerPick || g.phase == Phase::kRoundOver || g.phase == Phase::kOver;
			const bool want = yourMove && !g_pickOff && IniSetting("DiceClickUi", 1.0f) > 0.5f;
			if (!want) { DicePick("", false); return; }
			// 0.1.35c: the others' dice too (the house, the guests) - the panel shows the whole table from above
			std::string others;
			for (int s = 1; s < kSides; ++s) {
				std::string d;
				for (auto& x : g.sets[s])
					if (x.item && x.rolled) d += std::format("{}{{\"v\":{},\"aside\":{},\"sel\":{},\"x\":{:.2f},\"y\":{:.2f},\"r\":{:.2f}}}", d.empty() ? "" : ",", x.value,
						x.aside ? "true" : "false", x.sel ? "true" : "false", x.item->to.x - g.area[s].x, x.item->to.y - g.area[s].y, x.item->yawTo);
				if (!d.empty()) others += std::format("{}{{\"name\":{},\"dice\":[{}]}}", others.empty() ? "" : ",", JsonText(Who(s)), d);
			}
			DicePick(std::format("{{\"game\":{},\"bet\":{},\"status\":{},\"dice\":[{}],\"others\":[{}],\"acts\":[{}]}}", JsonText(g.poker ? "Dice Poker" : "Six Bones"), g.bet,
				JsonText(g.status), DiceJson(), others, ActsJson()), true);
		}
		void UpdatePanel()
		{
			std::string json;
			if (g.poker && g.multi) {   // 0.1.34: you and the guests - each one's rounds, hand and dice, the pot
				std::string pl;
				for (int q : g.order) {
					std::string vals;
					const bool rolled = !g.sets[q].empty() && g.sets[q][0].rolled;
					if (q != 0 && rolled) for (auto& d : g.sets[q]) vals += (vals.empty() ? "" : ",") + std::to_string(d.value);
					pl += std::format("{}{{\"name\":{},\"you\":{},\"wins\":{},\"hand\":{},\"turn\":{},\"vals\":[{}]}}", pl.empty() ? "" : ",", JsonText(Who(q)),
						q == 0 ? "true" : "false", g.wins[q], JsonText(rolled ? HandText(g.hands[q]) : std::string()), q == g.turn && g.phase != Phase::kOver ? "true" : "false", vals);
				}
				json = std::format("{{\"game\":\"Dice Poker\",\"bet\":{},\"round\":{},\"need\":{},\"pot\":{},\"players\":[{}],\"status\":{}}}",
					g.bet, g.round, g.need, g.pot, pl, JsonText(g.status));
			} else if (g.poker) {
				json = std::format("{{\"game\":\"Dice Poker\",\"bet\":{},\"round\":{},\"need\":{},\"you\":{},\"house\":{},\"handYou\":{},\"handHouse\":{},\"status\":{}}}",
					g.bet, g.round, g.need, g.wins[0], g.wins[1], JsonText(HandText(g.hands[0])), JsonText(HandText(g.hands[1])), JsonText(g.status));
			} else {
				const int picked = g.phase == Phase::kPlayerPick && !Picked(0).empty() ? ScoreOf(Picked(0)) : 0;
				json = std::format("{{\"game\":\"Six Bones\",\"bet\":{},\"target\":{},\"you\":{},\"house\":{},\"turn\":{},\"turnPts\":{},\"picked\":{},\"status\":{}}}",
					g.bet, g.target, g.score[0], g.score[1], g.turn, g.turnPts, picked <= kNeg ? -1 : picked, JsonText(g.status));
			}
			json.pop_back();   // 0.1.17: + your dice (numbered for the keys) + the keys you can press now
			std::string opp;   // 0.1.19: the house's dice too
			for (auto& d : g.sets[1]) if (d.item && d.rolled && !d.item->hidden) opp += (opp.empty() ? "" : ",") + std::to_string(d.value);
			json += ",\"dice\":[" + DiceJson() + "],\"opp\":[" + opp + "],\"keys\":" + JsonText(g.poker && BarOn() ? std::string() : KeysText()) + "}";
			DicePanel(json);
			UpdatePick();   // 0.1.22
		}
		void Status(const std::string& a_text)
		{
			g.status = a_text;
			UpdatePanel();
		}

		void UpdateButtonNames()
		{
			std::string names[kButtons]{ std::format("Roll ({} gold at stake)", g.bet), "Throw again", "Bank", "Throw", "Next round", "Quit" };
			if (!g.poker) {
				const int pts = ScoreOf(Picked(0));
				const int left = int(std::count_if(g.sets[0].begin(), g.sets[0].end(), [](const Die& d) { return !d.aside && !d.sel; }));
				names[kAgain] = pts > kNeg ? std::format("Keep {} and throw {} again", pts, left ? left : 6) : "Throw again (pick scoring dice first)";
				names[kBank] = pts > kNeg ? std::format("Keep {} and bank {}", pts, g.turnPts + pts) : "Bank (pick scoring dice first)";
			} else {
				const int n = int(Picked(0).size());
				names[kThrow] = n ? std::format("Throw {} {} again", n, n == 1 ? "die" : "dice") : "Stand (keep this hand)";
			}
			if (g.phase == Phase::kOver) names[kNext] = std::format("Play again ({} gold)", g.bet);
			if (g.paid && g.phase != Phase::kOver) names[kQuit] = std::format("Quit (you lose the {} gold)", g.bet);
			for (int b = 0; b < kButtons; ++b)
				if (auto* base = Own<RE::TESObjectACTI>(L::kDiceButtons[b])) base->SetFullName(casino::lang::Tr(names[b]).c_str());   // 0.1.43
		}

		// 0.1.17: the button models stay hidden (you play with keys); the moves are kept for the keys and the panel
		void ShowButtons(std::initializer_list<int> a_shown)
		{
			g.shown = 0;
			for (int s : a_shown) g.shown |= 1 << s;
			for (int b = 0; b < kButtons; ++b)
				if (g.buttons[b]) g.buttons[b]->hidden = true;
			UpdatePanel();
		}

		void Snd(const std::string& a_name, float a_vol = 1.0f) { PlayDiceSound(std::format("{}:{:.2f}", a_name, a_vol)); }

		// ================================================================== rolling

		// a_list: the dice of side a_side to throw. Faces are chosen now; the dice tumble to free cells.
		void Throw(int a_side, const std::vector<Die*>& a_list)
		{
			if (a_list.empty()) return;
			// 0.1.24: only the spots no other die of this side holds (a kept die in Dice Poker stays where it is - before,
			// a re-rolled die could land on top of it)
			std::vector<int> cells;
			for (int c = 0; c < 6; ++c) {
				bool taken = false;
				for (const auto& o : g.sets[a_side])
					if (o.cell == c && !o.aside && std::find(a_list.begin(), a_list.end(), &o) == a_list.end()) taken = true;
				if (!taken) cells.push_back(c);
			}
			if (cells.size() < a_list.size()) { cells = { 0, 1, 2, 3, 4, 5 }; logger::warn("dice: no free spots, all six used"); }
			std::shuffle(cells.begin(), cells.end(), g_rng);
			Snd(std::format("shake{}_{}", (std::min)(6, int(a_list.size())), RandInt(1, 3)));
			// 0.1.37: a word as the dice fly - the croupier at your throw, a guest at his own
			if (a_side == 0) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_DICE_ROLL, 0.0f, 0.3f);
			else if (a_side >= 2 && g.guest[a_side] >= 0) casino::voice::Say(seats::GuestActorOf(g.guest[a_side]), L::kBase_VOICE_GUEST_DICE_ROLL, 0.0f, 0.35f);
			int i = 0;
			for (Die* d : a_list) {
				d->value = RandInt(1, 6);
				d->rolled = true;
				d->sel = false;
				Item* it = d->item;
				d->cell = cells[i % cells.size()];
				Move(it, Cell(a_side, d->cell), 0.85 + 0.1 * i, 3.5f, 0.35);
				it->face = d->value;
				it->yawTo = RandF(-kYaw, kYaw);
				it->axis = { RandF(-1, 1), RandF(-1, 1), RandF(-0.3f, 0.3f) };
				const float len = std::sqrt(it->axis.x * it->axis.x + it->axis.y * it->axis.y + it->axis.z * it->axis.z);
				if (len < 0.1f) it->axis = { 1, 0, 0 };
				else it->axis = { it->axis.x / len, it->axis.y / len, it->axis.z / len };
				it->turns = float(RandInt(2, 3));
				++i;
			}
			g.landAt = Now() + 1.2;   // the landing sound
		}

		void PickLift(Die& d, int a_side)   // a picked die lifts a little
		{
			RE::NiPoint3 p = d.item->to;
			p.z = (d.aside ? kHalf : kTrayFloor + kHalf) + (d.sel ? 1.3f : 0.0f);
			Move(d.item, p, 0.15);
			(void)a_side;
		}

		void ResetSet(int a_side)   // all dice of a side back in a row, unthrown
		{
			int i = 0;
			for (auto& d : g.sets[a_side]) {
				d.aside = d.sel = d.rolled = false;
				d.cell = i;
				Move(d.item, Rest(a_side, i++), 0.4, 1.0f);
			}
		}

		// 0.1.34: a side's name, and its tray + dice shown / put away (a guest side that does not play this match)
		void ShowSide(int a_side, bool a_on)
		{
			if (g.trays[a_side]) g.trays[a_side]->hidden = !a_on;
			for (auto& d : g.sets[a_side]) if (d.item) d.item->hidden = !a_on;
		}

		// ================================================================== the match

		void Clear()
		{
			if (g.paid && g.multi)   // 0.1.34: you left a match with guests: they take their bets back (yours stays with the house)
				for (int sd : g.order) if (sd >= 2 && g.guest[sd] >= 0) seats::Purse(g.guest[sd]) += g.bet;
			for (auto& it : g.items)
				if (auto* r = Ref(it->ref)) { r->Disable(); r->SetDelete(true); }
			g = Game{};
			DicePanelHide();
			DicePick("", false);
			BarHide();   // 0.1.34
		}

		void Finish(int a_winner)
		{
			g.paid = false;
			if (a_winner == 0 && g.multi) {   // 0.1.34: the pot
				GiveGold(g.pot);
				casino::members::AddWon(g.pot, "dice");
				PlayDiceSound("land_1:0.6");
				Hud(std::format("You win the pot: {} gold! You have {}.", g.pot, PlayerGold()));
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_WIN);   // 0.1.37
				Status(std::format("You win the pot of {} gold.", g.pot));
			} else if (g.multi) {
				if (a_winner >= 2 && g.guest[a_winner] >= 0) seats::Purse(g.guest[a_winner]) += g.pot;
				if (a_winner >= 2 && g.guest[a_winner] >= 0) casino::voice::Say(seats::GuestActorOf(g.guest[a_winner]), L::kBase_VOICE_GUEST_WIN);   // 0.1.37
				Hud(std::format("{} wins the pot of {} gold. You lost {} gold.", Who(a_winner), g.pot, g.bet));
				Status(std::format("{} wins the pot.", Who(a_winner)));
			} else if (a_winner == 0) {
				GiveGold(g.bet * 2);
				casino::members::AddWon(g.bet * 2, "dice");   // 0.1.30e
				PlayDiceSound("land_1:0.6");
				Hud(std::format("You won {} gold! You have {}.", g.bet, PlayerGold()));
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_WIN);   // 0.1.37
				Status(std::format("You win {} gold. \"Well thrown. The Golden Septim pays its debts.\"", g.bet));
			} else {
				Hud(std::format("The house wins. You lost {} gold.", g.bet));
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_LOSE);   // 0.1.37
				Status("The house wins. \"It usually does.\"");
			}
			logger::info("dice: {} over, {} wins ({} gold)", g.poker ? "poker" : "bones", a_winner == 0 ? std::string("player") : Who(a_winner), g.multi ? g.pot : g.bet);
			g.phase = Phase::kOver;
			ShowButtons({ kNext, kQuit });
			// 0.1.34: now and then a guest comes to play the next match (a free chair at your Dice Poker table)
			if (g.poker && g.table >= 0 && Rand01() < IniSetting("DicePokerInvite", 0.4f)) seats::Invite(g.table, 1);
		}

		// ---- Six Bones
		void BonesPlayerRoll();
		void BonesHouseRoll();

		void BonesEndTurn()
		{
			ResetSet(g.turn);
			g.turn = 1 - g.turn;
			g.turnPts = 0;
			g.hot = false;
			g.phase = Phase::kBusy;
			ShowButtons({ kQuit });
			Status(g.turn == 0 ? "Your turn." : "The house's turn.");
			Later(1.0, [] { if (g.turn == 0) BonesPlayerRoll(); else BonesHouseRoll(); });
		}

		void BonesBank()
		{
			const int pts = g.turnPts;
			g.score[g.turn] += pts;
			g.turnPts = 0;
			if (g.score[g.turn] >= g.target) { UpdatePanel(); Later(0.8, [w = g.turn] { Finish(w); }); return; }
			g.phase = Phase::kBusy;
			ShowButtons({ kQuit });
			if (g.turn == 0) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_DICE_BANK, 0.0f, 0.6f);   // 0.1.37
			Status(g.turn == 0 ? std::format("You bank {}.", pts) : std::format("The house banks {} ({} in all).", pts, g.score[1]));
			Later(g.turn == 0 ? 1.1 : 2.2, BonesEndTurn);
		}

		// keeps the picked dice of the side whose turn it is; false when they don't score
		bool BonesKeep()
		{
			auto&            set = g.sets[g.turn];
			std::vector<int> vals;
			for (auto& d : set) if (d.sel && !d.aside && d.rolled) vals.push_back(d.value);
			const int pts = ScoreOf(vals);
			if (pts <= kNeg) return false;
			int asideCount = int(std::count_if(set.begin(), set.end(), [](const Die& d) { return d.aside; }));
			for (auto& d : set)
				if (d.sel && !d.aside) {
					d.aside = true;
					d.sel = false;
					Move(d.item, AsideSpot(g.turn, asideCount++), 0.35, 2.0f);
				}
			g.turnPts += pts;
			g.hot = std::all_of(set.begin(), set.end(), [](const Die& d) { return d.aside; });
			if (g.hot) ResetSet(g.turn);   // hot dice: all six again
			return true;
		}

		void BonesRolled()
		{
			const auto vals = Values(g.turn, true);
			if (!CanScore(vals)) {
				const int lost = g.turnPts;
				g.turnPts = 0;
				g.phase = Phase::kBusy;
				ShowButtons({ kQuit });
				if (g.turn == 0) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_DICE_NOTHING, 0.0f, 0.7f);   // 0.1.37
				if (g.turn == 0) Status(lost ? std::format("Nothing scores. You lose the {} points of this turn.", lost) : "Nothing scores.");
				else Status(lost ? std::format("Nothing scores for the house. It loses {}.", lost) : "Nothing scores for the house.");
				Later(g.turn == 0 ? 1.9 : 2.6, BonesEndTurn);
				return;
			}
			if (g.turn == 0) {
				g.phase = Phase::kPlayerPick;
				ShowButtons({ kAgain, kBank, kQuit });
				Status(std::format("Pick the dice you keep (1-6), then {} to throw the rest or {} to bank.", casino::house::Main(), casino::house::Name("bank")));
				return;
			}
			// the house picks
			Later(1.1, [] {
				std::vector<Die*> active;
				for (auto& d : g.sets[1]) if (!d.aside) active.push_back(&d);
				std::vector<int> vals;
				for (auto* d : active) vals.push_back(d->value);
				const auto c = BonesChoose(vals, g.turnPts, g.score[1], g.score[0], g.target, g.style);
				if (!c.ok) { BonesEndTurn(); return; }
				for (int i : c.keep) { active[i]->sel = true; PickLift(*active[i], 1); }
				Snd(std::format("sel_{}", RandInt(1, 3)), 0.7f);
				Status(std::format("The house keeps {} points.", c.pts));
				const bool bank = c.bank;
				Later(1.3, [bank] {
					BonesKeep();
					Status(bank ? "The house banks." : g.hot ? "Hot dice: the house throws all six again." : "The house throws again.");
					Later(1.0, [bank] { if (bank) BonesBank(); else BonesHouseRoll(); });
				});
			});
		}

		void BonesThrowActive()
		{
			std::vector<Die*> list;
			for (auto& d : g.sets[g.turn]) if (!d.aside) list.push_back(&d);
			g.phase = Phase::kBusy;
			ShowButtons({ kQuit });
			Throw(g.turn, list);
			WhenStill(BonesRolled);
		}

		void BonesPlayerRoll()
		{
			g.turn = 0;
			g.phase = Phase::kPlayerRoll;
			ShowButtons({ kRoll, kQuit });
			Status(g.turnPts ? std::format("Throw the rest ({}).", casino::house::Main()) : std::format("Your throw: {} rolls.", casino::house::Main()));
		}
		void BonesHouseRoll()
		{
			g.turn = 1;
			g.phase = Phase::kBusy;
			ShowButtons({ kQuit });
			Status("The house throws.");
			Later(0.5, BonesThrowActive);
		}

		// ---- Dice Poker. One round: stage 0/1 = the two first throws (starter first), 2/3 = the rethrows, 4 = the result.
		void PokerNext();

		void PokerThrow(int a_side, const std::vector<Die*>& a_list)
		{
			g.turn = a_side;
			g.phase = Phase::kBusy;
			ShowButtons({ kQuit });
			Throw(a_side, a_list);
			WhenStill([a_side] {
				g.hands[a_side] = PokerHand(Values(a_side));
				// 0.1.37: the croupier on your good throws; a guest grumbles at a poor one
				if (a_side == 0 && g.hands[0].rank >= 3)
					casino::voice::Croupier(g.table, g.hands[0].rank == 3 ? L::kBase_VOICE_CRO_DICE_THREE : g.hands[0].rank <= 5 ? L::kBase_VOICE_CRO_DICE_STRAIGHT : L::kBase_VOICE_CRO_DICE_GOOD);
				else if (a_side >= 2 && g.guest[a_side] >= 0 && g.hands[a_side].rank <= 0)
					casino::voice::Say(seats::GuestActorOf(g.guest[a_side]), L::kBase_VOICE_GUEST_DICE_BAD, 0.0f, 0.5f);
				Status(a_side == 0 ? "You have: " + HandText(g.hands[0]) : Who(a_side) + " has: " + HandText(g.hands[a_side]));
				++g.stage;
				Later(0.8, PokerNext);
			});
		}

		// 0.1.34: every side in g.order plays (you + the house, or you + the guests): stages 0..n-1 = the first throws (the
		// round's starter first), n..2n-1 = one rethrow each, 2n = the result
		void PokerNext()
		{
			const int n = int(g.order.size());
			auto      who = [n](int k) { return g.order[(g.starter + k) % n]; };
			if (g.stage < n) {   // everyone throws all five
				const int p = who(g.stage);
				std::vector<Die*> all;
				for (auto& d : g.sets[p]) all.push_back(&d);
				g.turn = p;
				if (p == 0) {
					g.phase = Phase::kPlayerRoll;
					ShowButtons({ kRoll, kQuit });
					Status(std::format("Round {}: your throw.", g.round));
				} else {
					Status(Who(p) + " throws.");
					Later(0.8, [all, p] { PokerThrow(p, all); });
				}
				return;
			}
			if (g.stage < 2 * n) {   // one rethrow each
				const int p = who(g.stage - n);
				g.turn = p;
				if (p == 0) {
					g.phase = Phase::kPlayerPick;
					ShowButtons({ kThrow, kQuit });
					Status(std::format("Pick the dice to throw again (1-5), then {}. Pick none to stand.", casino::house::Main()));
				} else {
					g.phase = Phase::kBusy;
					ShowButtons({ kQuit });
					Status(Who(p) + " thinks.");
					Later(1.1, [p, n] {
						const bool last = g.stage == 2 * n - 1;   // the last to throw again knows the hand to beat
						Hand       best{};
						bool       any = false;
						for (int q : g.order)
							if (q != p && (!any || PokerCompare(g.hands[q], best) > 0)) { best = g.hands[q]; any = true; }
						const int mask = PokerChoose(Values(p), best, last, g.style.slip);
						std::vector<Die*> list;
						for (int i = 0; i < 5 && i < int(g.sets[p].size()); ++i)
							if (mask & (1 << i)) { g.sets[p][i].sel = true; PickLift(g.sets[p][i], p); list.push_back(&g.sets[p][i]); }
						Status(list.empty() ? Who(p) + " stands." : std::format("{} throws {} again.", Who(p), list.size()));
						Later(1.2, [list, p] {
							if (list.empty()) { ++g.stage; Later(0.4, PokerNext); }
							else PokerThrow(p, list);
						});
					});
				}
				return;
			}
			// who takes the round (equal best hands: drawn)
			int best = g.order[0];
			for (int q : g.order) if (PokerCompare(g.hands[q], g.hands[best]) > 0) best = q;
			int equal = 0;
			for (int q : g.order) if (PokerCompare(g.hands[q], g.hands[best]) == 0) ++equal;
			if (equal > 1) Status(std::format("Round {} is drawn.", g.round));
			else {
				++g.wins[best];
				Status(best == 0 ? std::format("You take round {} with {}.", g.round, HandText(g.hands[0]))
				                 : std::format("{} takes round {} with {}.", Who(best), g.round, HandText(g.hands[best])));
			}
			int winner = -1;
			for (int q : g.order) if (g.wins[q] >= g.need) winner = q;
			if (winner >= 0) { g.phase = Phase::kBusy; ShowButtons({ kQuit }); Later(1.4, [winner] { Finish(winner); }); return; }
			g.phase = Phase::kRoundOver;
			ShowButtons({ kNext, kQuit });
		}

		void PokerRound()
		{
			for (int sd : g.order) ResetSet(sd);
			g.hands = {};
			g.stage = 0;
			WhenStill(PokerNext);
		}

		void NewMatch()
		{
			if (PlayerGold() < g.bet) { Hud(std::format("You need {} gold for this table.", g.bet)); casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_POOR); g.phase = Phase::kOver; ShowButtons({ kNext, kQuit }); return; }
			GiveGold(-g.bet);
			casino::members::AddWagered(g.bet);   // 0.1.30: membership points
			g.paid = true;
			PlayDiceSound("sel_1:0.6");
			Hud(std::format("{} gold on the table.", g.bet));
			g.score = {};
			g.wins = {};
			g.hands = {};
			g.turnPts = 0;
			g.hot = false;
			g.round = 1;
			g.starter = 0;
			// 0.1.34: Dice Poker - the guests on the table's other chairs play too (each pays the bet from their purse);
			// then the house sits out and the winner takes the pot
			g.order = { 0, 1 };
			g.multi = false;
			g.pot = 0;
			if (g.poker && g.table >= 0) {
				std::vector<int> joined;
				for (int sd = 2; sd < kSides; ++sd) {
					g.guest[sd] = -1;
					if (g.seat[sd] < 0) continue;
					auto*     a = seats::GuestAt(g.table, g.seat[sd]);
					const int gi = a ? seats::GuestIndex(a) : -1;
					if (gi < 0) continue;
					if (seats::Purse(gi) < g.bet) {
						Hud(std::format("{} is out of gold and leaves the table.", a->GetDisplayFullName()));
						seats::SendAway(g.table, g.seat[sd]);
						continue;
					}
					seats::Purse(gi) -= g.bet;
					g.guest[sd] = gi;
					g.names[sd] = a->GetDisplayFullName();
					joined.push_back(sd);
				}
				if (!joined.empty()) {
					g.multi = true;
					g.order = { 0 };
					g.order.insert(g.order.end(), joined.begin(), joined.end());
					g.pot = g.bet * int(g.order.size());
					std::string who;
					for (std::size_t k = 0; k < joined.size(); ++k) who += (k ? " and " : "") + g.names[joined[k]];
					Hud(std::format("{} play{} too: a pot of {} gold for the winner.", who, joined.size() == 1 ? "s" : "", g.pot));
				}
			}
			for (int sd = 0; sd < kSides; ++sd) ShowSide(sd, std::find(g.order.begin(), g.order.end(), sd) != g.order.end());
			for (int sd : g.order) ResetSet(sd);
			logger::info("dice: new {} match, bet {}{}", g.poker ? "poker" : "bones", g.bet, g.multi ? std::format(", {} players, pot {}", g.order.size(), g.pot) : std::string());
			if (g.poker) PokerRound();
			else WhenStill(BonesPlayerRoll);
		}

		// 0.1.20: the dice themselves are the game; a tray or a button that will not spawn must not stop it (the keys
		// play the game anyway, and the button models stay hidden since 0.1.17)
		bool HaveDice()
		{
			for (auto& set : g.sets)
				for (auto& d : set) if (!d.item || !Ref(d.item->ref)) return false;
			return true;
		}
		bool HaveAll()
		{
			if (!HaveDice()) return false;
			for (auto* b : g.buttons) if (!b || !Ref(b->ref)) return false;
			return true;
		}

		void Pressed(int a_b)
		{
			Snd(std::format("sel_{}", RandInt(1, 3)), 0.5f);
			if (a_b == kQuit) {
				if (g.paid) Hud(std::format("You leave the match. The house keeps your {} gold.", g.bet));
				Clear();
				return;
			}
			switch (g.phase) {
			case Phase::kPlayerRoll:
				if (a_b != kRoll) return;
				if (g.poker) {
					std::vector<Die*> all;
					for (auto& d : g.sets[0]) all.push_back(&d);
					PokerThrow(0, all);
				} else {
					BonesThrowActive();
				}
				break;
			case Phase::kPlayerPick:
				if (g.poker) {
					if (a_b != kThrow) return;
					std::vector<Die*> list;
					for (auto& d : g.sets[0]) if (d.sel) list.push_back(&d);
					if (list.empty()) { Status("You stand."); ++g.stage; g.phase = Phase::kBusy; ShowButtons({ kQuit }); Later(0.6, PokerNext); }
					else PokerThrow(0, list);
				} else {
					if (a_b != kAgain && a_b != kBank) return;
					if (!BonesKeep()) { Hud("Those dice don't score. Pick ones, fives, three of a kind or a straight."); return; }
					if (a_b == kBank) { BonesBank(); return; }
					g.phase = Phase::kBusy;
					ShowButtons({ kQuit });
					Status(g.hot ? "Hot dice! All six again." : std::format("{} points this turn. Throwing the rest.", g.turnPts));
					WhenStill(BonesThrowActive);
				}
				break;
			case Phase::kRoundOver:
				if (a_b != kNext) return;
				++g.round;
				g.starter = (g.starter + 1) % (std::max)(1, int(g.order.size()));   // 0.1.34: the next one starts
				g.phase = Phase::kBusy;
				ShowButtons({ kQuit });
				PokerRound();
				break;
			case Phase::kOver:
				if (a_b != kNext) return;
				g.phase = Phase::kBusy;
				ShowButtons({ kQuit });
				NewMatch();
				break;
			default:
				Hud("Wait for the dice.");
				break;
			}
		}

		void PickDie(Die& d)   // the player activated one of their dice
		{
			if (g.phase != Phase::kPlayerPick || g.turn != 0 || d.aside || !d.rolled) {
				if (g.phase == Phase::kBusy) Hud("Wait for the dice.");
				return;
			}
			d.sel = !d.sel;
			Snd(std::format("{}_{}", d.sel ? "sel" : "desel", RandInt(1, 3)), 0.7f);
			PickLift(d, 0);
			UpdateButtonNames();
			UpdatePanel();
		}
	}

	// ================================================================== the casino's side

	bool Active() { return g.phase != Phase::kNone; }

	bool Start(std::string_view a_kind, float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY, float a_dealerX, float a_dealerY, int a_table)
	{
		if (Active()) { Hud("Finish this game first."); return false; }
		if (!Own<RE::TESObjectACTI>(L::kBase_DICE_DIE) || !Own<RE::TESObjectACTI>(L::kDiceButtons[kQuit])) { Hud("The dice are missing (update GoldenSeptim.esp)."); return false; }
		if (PlayerGold() < a_bet) { Hud(std::format("You need {} gold for this table.", a_bet)); return false; }
		const RE::NiPoint2 pp{ a_fromX, a_fromY };   // 0.1.17: your chair
		g = Game{};
		g_pickOff = false;   // 0.1.22: the clickable panel is back for this visit
		g.poker = a_kind == "dice_poker";
		g.bet = a_bet;
		g.table = a_table;
		g.style = StyleFor(a_bet);
		float facing = std::atan2(a_tableX - pp.x, a_tableY - pp.y);   // from the player to the table, snapped to its sides
		facing = std::round(facing / (kPi / 2)) * (kPi / 2);
		const int side = (int(std::lround(facing / (kPi / 2))) % 4 + 4) % 4;   // 0 / 2: facing along y (north / south)
		if (facing < 0) facing += 2 * kPi;
		g.facing = facing;
		g.away = { std::sin(facing), std::cos(facing) };
		g.right = { g.away.y, -g.away.x };
		g.centre = { a_tableX, a_tableY };
		g.top = a_top;
		g.trayDepth = side % 2 == 0 ? 14.0f : 20.0f;   // the tray is 40 along x, 28 along y
		// 0.1.19: your tray in front of you, the house's in front of the croupier (wherever she stands)
		g.area[0] = { 0.0f, -kAreaDist };
		{
			const float dx = a_dealerX - a_tableX, dy = a_dealerY - a_tableY;
			const float lx = dx * g.right.x + dy * g.right.y, ly = dx * g.away.x + dy * g.away.y, len = std::sqrt(lx * lx + ly * ly);
			g.area[1] = len > 1.0f ? RE::NiPoint2{ lx / len * kAreaDist, ly / len * kAreaDist } : RE::NiPoint2{ 0.0f, kAreaDist };
		}
		// 0.1.34: Dice Poker - a tray in front of each of the table's other chairs too (a guest there may play)
		if (g.poker && a_table >= 0 && a_table < int(L::kTables.size())) {
			const auto& t = L::kTables[a_table];
			int sd = 2;
			for (int s = 0; s < t.seatCount && sd < kSides; ++s) {
				const float dx = t.seats[s].x - a_tableX, dy = t.seats[s].y - a_tableY;
				if ((t.seats[s].x - a_fromX) * (t.seats[s].x - a_fromX) + (t.seats[s].y - a_fromY) * (t.seats[s].y - a_fromY) < 40.0f * 40.0f) continue;   // your chair
				if (s == t.dealerSeat) continue;
				const float lx = dx * g.right.x + dy * g.right.y, ly = dx * g.away.x + dy * g.away.y, len = std::sqrt(lx * lx + ly * ly);
				if (len < 1.0f) continue;
				g.seat[sd] = s;
				g.area[sd] = { lx / len * kAreaDist, ly / len * kAreaDist };
				++sd;
			}
		}
		for (int s = 0; s < kSides; ++s) {
			if (s >= 2 && g.seat[s] < 0) continue;
			const auto& a = g.area[s];
			if ((g.trays[s] = Spawn(L::kBase_DICETRAY, false, { a.x, a.y, 0.1f }))) g.trays[s]->scale = kTrayScale;
		}
		const int n = g.poker ? 5 : 6;
		for (int s = 0; s < kSides; ++s) {
			if (s >= 2 && g.seat[s] < 0) continue;
			g.sets[s].resize(n);
			for (int i = 0; i < n; ++i) {
				g.sets[s][i].item = Spawn(L::kBase_DICE_DIE, true, Rest(s, i));
				g.sets[s][i].cell = i;
			}
		}
		for (int b = 0; b < kButtons; ++b) {
			g.buttons[b] = Spawn(L::kDiceButtons[b], false, ButtonSpot(b));
			if (g.buttons[b]) g.buttons[b]->hidden = true;
		}
		g.phase = Phase::kBusy;
		if (!HaveDice()) { Hud("The dice could not be laid out."); Clear(); return false; }
		if (!HaveAll()) logger::warn("dice: a tray or a button did not spawn (the keys still play the game)");
		logger::info("dice: {} table at ({:.0f}, {:.0f}), top {:.1f}, bet {}", g.poker ? "poker" : "bones", a_tableX, a_tableY, a_top, a_bet);
		static bool hintSaid = false;
		if (!hintSaid) {
			hintSaid = true;
			Hud(std::format("Dice: {} rolls, 1-6 pick your dice (counted from the left), {} banks. The panel shows the keys.", casino::house::Main(), casino::house::Name("bank")));
		}
		BarFrame(a_tableX, a_tableY, a_top, g.away.x, g.away.y, 47.0f);   // 0.1.34b: the buttons in front of you (your tray is at 23..37)
		NewMatch();
		return true;
	}

	// 0.1.17: keys while you sit at the table
	void OnKey(std::uint32_t a_code)
	{
		if (!Active()) return;
		int b = -1;
		switch (g.phase) {
		case Phase::kPlayerRoll: if (a_code == 28) b = kRoll; break;
		case Phase::kPlayerPick:
			if (a_code >= 2 && a_code <= 7) {
				const auto pick = Pickable();
				const int  i = int(a_code) - 2;
				if (i < int(pick.size())) PickDie(*pick[i]);
				return;
			}
			if (a_code == 28) b = g.poker ? kThrow : kAgain;
			else if (a_code == 48 && !g.poker) b = kBank;
			break;
		case Phase::kRoundOver: case Phase::kOver: if (a_code == 28) b = kNext; break;
		case Phase::kBusy: if (a_code == 28) Hud("Wait for the dice."); return;
		default: break;
		}
		if (b >= 0 && Can(b)) Pressed(b);
	}

	// 0.1.22: a click on the clickable panel ("key:<scancode>"), or "off" (Use keys)
	void OnPickMsg(const std::string& a_msg)
	{
		if (!Active()) return;
		if (a_msg == "off") { if (REL::Module::IsVR()) { Hud("VR: the panel stays - there are no keys in VR."); return; }   // 1.07: VR only
			g_pickOff = true; DicePick("", false); Hud(std::format("The keys play again: 1-6 pick, {}, {}.", casino::house::Main(), casino::house::Name("bank"))); return; }
		// if (a_msg.rfind("key:", 0) == 0) OnKey(std::uint32_t(std::atoi(a_msg.c_str() + 4)));
		if (a_msg == "key:38") { casino::TableKey(38); return; }   // 1.07d: the panel's Leave button - the leave key's own path (asks once more)
		if (a_msg.rfind("key:", 0) == 0) OnKey(std::uint32_t(std::atoi(a_msg.c_str() + 4)));
	}
	void PickClosed() { g_pickOff = true; }   // he pressed Escape in the panel: keys from now on (this visit)

	// 0.1.34: the action bar (Dice Poker) - "press:roll|throw|next|again|die:<n>|leave"
	void OnBar(const std::string& a_msg)
	{
		if (!Active() || a_msg.rfind("press:", 0) != 0) return;
		const std::string id = a_msg.substr(6);
		if (id == "leave") { logger::info("dice: you stand up (the bar)"); StandUp(); return; }
		if (id.rfind("die:", 0) == 0) {
			const int n = std::atoi(id.c_str() + 4);
			if (n >= 1 && n <= 6) OnKey(std::uint32_t(n + 1));   // die n = key n (scancode n + 1)
			return;
		}
		if (id == "roll" || id == "throw" || id == "next" || id == "again") OnKey(28);
	}

	void End()   // you stood up
	{
		if (!Active()) return;
		if (g.paid) Hud(std::format("You left the match. The house keeps your {} gold.", g.bet));
		Clear();
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !Active()) return false;
		for (int b = 0; b < kButtons; ++b)
			if (g.buttons[b] && Ref(g.buttons[b]->ref) == a_ref) { Pressed(b); return true; }
		for (int s = 0; s < 2; ++s)
			for (auto& d : g.sets[s])
				if (d.item && Ref(d.item->ref) == a_ref) {
					if (s == 0) PickDie(d);
					return true;
				}
		return false;
	}

	void Tick()
	{
		if (g.phase == Phase::kNone) return;
		if (!HaveAll()) { Hud("The dice are gone. The game is over."); Clear(); return; }
		{
			const auto  pp = RE::PlayerCharacter::GetSingleton()->GetPosition();
			const float dx = pp.x - g.centre.x, dy = pp.y - g.centre.y;
			if (dx * dx + dy * dy > kWalkAway * kWalkAway || std::fabs(pp.z - g.top) > 300.0f) {
				Hud(g.paid ? "You walked away. The house keeps the bet." : "You walked away from the table.");
				Clear();
				return;
			}
		}
		DrawAll();
		{   // 0.1.22: the clickable panel follows the game (hidden while the dice fly, back on your move)
			static double nextPick = 0;
			if (Now() >= nextPick) { nextPick = Now() + 0.15; UpdatePick(); }
		}
		if (g.landAt > 0 && Now() >= g.landAt) { g.landAt = 0; Snd(std::format("land_{}", RandInt(1, 3))); }
		if (g.next && (g.nextAfterMoves ? !Busy() : Now() >= g.nextAt)) {
			auto f = std::move(g.next);
			g.next = nullptr;
			f();
		}
	}

	void Reset()
	{
		g = Game{};
		DicePanelHide();
		BarHide();   // 0.1.34
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		std::vector<RE::FormID> refs;
		for (auto& it : g.items)
			if (auto* r = Ref(it->ref)) refs.push_back(r->GetFormID());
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
