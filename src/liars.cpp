// The Golden Septim: Liar's Dice (0.1.12).
//
// Sit at the Liar's Dice table (floor 3). Players: you and the guests who sit there (each pays the table's bet into the
// pot), or you and the croupier when no guest is there. Everyone has five dice under a cup (his LiarsDiceCup).
// A round: all shake, your cup stays lifted (you see your dice), the others' stay down. In turn (clockwise) each player
// raises the bid ("four 3s" = at least four dice show 3, on the whole table; ones are not wild) or calls "Liar!".
// Then every cup lifts: a wrong bid costs the bidder a die, a right one costs the caller a die. Out of dice = out.
// The last player with dice takes the pot (the house keeps 10% when guests play; nothing when it is you and the croupier).
//
// Keys while it is your turn: Up / Down = how many, Left / Right or 1-6 = which face, Enter = bid, L = "Liar!".
// After a match: Enter plays again. Standing up leaves (a match not finished is lost).
// AI: casino::liars::NpcTurn (games/liars_dice.h).

#include "pch.h"

#include "games/liars_dice.h"
#include "games/rng.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "liars.h"
#include "house.h"   // 0.1.36c: key names as he set them
#include "seats.h"

#include <chrono>
#include <cmath>
#include <format>
#include <memory>

namespace casino
{
	void  ShowHud(const std::string& a_text);
	void  PlayDiceSound(const std::string& a_request);
	void  DicePanel(const std::string& a_json);
	void  DicePanelHide();
	void  DicePick(const std::string& a_json, bool a_show);   // 0.1.33: the clickable panel (dicepick.html), as the dice tables
	float IniSetting(const char* a_key, float a_default);
}

namespace casino::liars
{
	namespace
	{
		namespace L = casino::layout;

		constexpr float kPi = 3.14159265f;
		constexpr float kDieScale = 0.5f;    // the dice are smaller here: five fit under a cup (0.1.24: 0.5, was 0.6)
		constexpr float kCupScale = 1.3f;    // his cup is 10 wide and 10 high: 13 x 13 here (0.1.13: 1.6 looked like a bucket)
		constexpr float kArea = 40.0f;       // a player's cup: this far from the table's centre, towards their chair
		constexpr float kLift = 17.0f;       // a lifted cup
		constexpr float kAside = 15.0f;      // 0.1.13: your cup beside your dice while you peek

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		double Smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
		casino::Rng g_rng;
		float RandF(float a, float b) { return a + (b - a) * float(g_rng.unit()); }

		void Hud(const std::string& a_text) { ShowHud(a_text); }
		RE::TESBoundObject* GoldForm() { return RE::TESForm::LookupByID<RE::TESBoundObject>(0xF); }
		int PlayerGold()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* g = GoldForm();
			return p && g ? p->GetItemCount(g) : 0;
		}
		void GiveGold(int a_amount)
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* g = GoldForm();
			if (!p || !g || !a_amount) return;
			if (a_amount > 0) p->AddObjectToContainer(g, nullptr, a_amount, nullptr);
			else if (const int take = (std::min)(-a_amount, PlayerGold()); take > 0) p->RemoveItem(g, take, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
		}
		template <class T>
		T* Own(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh ? casino::FastForm<T>(a_local, L::kPlugin) : nullptr;
		}
		RE::TESObjectREFR* Ref(const RE::ObjectRefHandle& h) { return h.get().get(); }

		// ---- objects (world coordinates)
		using M3 = std::array<std::array<float, 3>, 3>;
		M3 AxisAngle(const RE::NiPoint3& a, float t)
		{
			const float c = std::cos(t), s = std::sin(t), C = 1 - c;
			return { { { c + a.x * a.x * C, a.x * a.y * C - a.z * s, a.x * a.z * C + a.y * s },
				{ a.y * a.x * C + a.z * s, c + a.y * a.y * C, a.y * a.z * C - a.x * s },
				{ a.z * a.x * C - a.y * s, a.z * a.y * C + a.x * s, c + a.z * a.z * C } } };
		}
		M3 Mul(const M3& a, const M3& b)
		{
			M3 r{};
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
			return r;
		}
		M3 FaceUp(int f)   // as dice.cpp (1 = +Z, 6 = -Z, 2 = +Y, 5 = -Y, 3 = +X, 4 = -X; ini DieFlip swaps 2/5 and 3/4)
		{
			static const bool flip = IniSetting("DieFlip", 0.0f) > 0.5f;
			if (flip) { if (f == 2) f = 5; else if (f == 5) f = 2; else if (f == 3) f = 4; else if (f == 4) f = 3; }
			switch (f) {
			case 6: return AxisAngle({ 1, 0, 0 }, kPi);
			case 2: return AxisAngle({ 1, 0, 0 }, kPi / 2);
			case 5: return AxisAngle({ 1, 0, 0 }, -kPi / 2);
			case 3: return AxisAngle({ 0, 1, 0 }, -kPi / 2);
			case 4: return AxisAngle({ 0, 1, 0 }, kPi / 2);
			default: return AxisAngle({ 0, 0, 1 }, 0);
			}
		}

		struct Item
		{
			RE::ObjectRefHandle ref;
			bool                die = false, keyframed = false, hidden = false;
			float               scale = 1.0f;
			RE::NiPoint3        from, to;
			float               arc = 0, yaw = 0, wobble = 0;   // wobble: a cup shaken while it moves
			double              start = 0, time = 0;
			int                 face = 1;
			RE::NiPoint3        axis{ 1, 0, 0 };
			float               turns = 0;
			bool Moving(double a_now) const { return a_now < start + time; }
		};
		std::vector<std::unique_ptr<Item>> g_items;

		void Put(Item& a_it, const RE::NiPoint3& a_pos, const M3& a_rot)
		{
			auto* ref = Ref(a_it.ref);
			if (!ref) return;
			ref->data.location = a_pos;
			ref->data.angle = { 0.0f, 0.0f, a_it.yaw };
			auto* root = ref->Get3D();
			if (!root) return;
			if (!a_it.keyframed) { a_it.keyframed = true; ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true); }
			ref->Update3DPosition(true);
			const auto& w = root->world.translate;
			if (std::fabs(w.x - a_pos.x) + std::fabs(w.y - a_pos.y) + std::fabs(w.z - a_pos.z) > 0.5f) {
				const float c = std::cos(a_it.yaw), s = std::sin(a_it.yaw);
				root->local.translate = a_pos;
				auto& m = root->local.rotate.entry;
				m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
				m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
				m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
			}
			if (auto* node = root->AsNode())
				for (auto& child : node->GetChildren()) {
					if (!child) continue;
					for (int i = 0; i < 3; ++i)
						for (int j = 0; j < 3; ++j) child->local.rotate.entry[i][j] = a_rot[i][j];
					child->local.translate = { 0.0f, 0.0f, 0.0f };
					child->local.scale = a_it.scale;
				}
			RE::NiUpdateData ud{};
			root->Update(ud);
		}

		Item* Spawn(std::uint32_t a_local, bool a_die, const RE::NiPoint3& a_at, float a_scale)
		{
			auto* base = Own<RE::TESObjectACTI>(a_local);
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!base || !player) return nullptr;
			auto ref = player->PlaceObjectAtMe(base, false);
			if (!ref) return nullptr;
			ref->data.location = a_at;
			auto it = std::make_unique<Item>();
			it->ref = ref->GetHandle();
			it->die = a_die;
			it->scale = a_scale;
			it->from = it->to = a_at;
			it->yaw = RandF(0, 2 * kPi);
			g_items.push_back(std::move(it));
			return g_items.back().get();
		}

		RE::NiPoint3 Where(const Item& a_it, double a_now)
		{
			if (a_now < a_it.start) return a_it.from;
			const float k = float(a_it.time > 0 ? Smooth((a_now - a_it.start) / a_it.time) : 1.0);
			return { a_it.from.x + (a_it.to.x - a_it.from.x) * k, a_it.from.y + (a_it.to.y - a_it.from.y) * k, a_it.from.z + (a_it.to.z - a_it.from.z) * k };
		}
		void Move(Item* a_it, const RE::NiPoint3& a_to, double a_time, float a_arc = 0, double a_delay = 0)
		{
			if (!a_it) return;
			const double now = Now();
			a_it->from = Where(*a_it, now);
			a_it->to = a_to;
			a_it->arc = a_arc;
			a_it->turns = 0;
			a_it->wobble = 0;
			a_it->start = now + a_delay;
			a_it->time = a_time;
		}
		bool Busy()
		{
			const double now = Now();
			for (auto& it : g_items)
				if (Ref(it->ref) && (it->Moving(now) || !Ref(it->ref)->Get3D())) return true;
			return false;
		}
		void DrawAll()
		{
			const double now = Now();
			for (auto& up : g_items) {
				Item& it = *up;
				if (!Ref(it.ref)) continue;
				RE::NiPoint3 p = Where(it, now);
				if (it.hidden) p.z -= 300.0f;
				const double k = now < it.start ? 0.0 : it.time > 0 ? Smooth((now - it.start) / it.time) : 1.0;
				p.z += it.arc * float(std::sin(kPi * k));
				M3 rot = it.die ? FaceUp(it.face) : AxisAngle({ 0, 0, 1 }, 0);
				if (it.die && it.turns > 0) rot = Mul(AxisAngle(it.axis, it.turns * 2 * kPi * float(1.0 - k)), rot);
				if (!it.die && it.wobble > 0 && k < 1.0) rot = AxisAngle({ 1, 0, 0 }, it.wobble * float(std::sin(now * 30.0)) * float(std::sin(kPi * k)));
				Put(it, p, rot);
			}
		}
		void ClearItems()
		{
			for (auto& it : g_items)
				if (auto* r = Ref(it->ref)) { r->Disable(); r->SetDelete(true); }
			g_items.clear();
		}

		// ---- the match
		struct Part
		{
			int                 seat = -1;
			RE::ActorHandle     actor;
			int                 guest = -1;      // -1: you or the croupier
			bool                player = false, croupier = false;
			std::string         name;
			int                 dice = 5;
			std::vector<int>    vals;
			Item*               cup = nullptr;
			std::array<Item*, 5> die{};
			RE::NiPoint2        at, right;       // the cup's spot; across it
			bool Out() const { return dice <= 0; }
		};
		enum class Phase { kNone, kBusy, kYourTurn, kOver };
		struct Game
		{
			int               table = -1;
			int               bet = 0, pot = 0;
			bool              houseCut = false;   // guests play: the house keeps 10 %
			float             top = 0;
			std::vector<Part> parts;              // clockwise
			int               turn = 0, lastBidder = -1, starter = 0;
			Bid               bid{}, choice{};
			bool              matchLive = false;  // bets paid, not decided
			Phase             phase = Phase::kNone;
			std::string       status, log;
			std::function<void()> next;
			double            nextAt = 0;
			bool              afterMoves = false;
			bool              reveal = false;     // 0.1.33: the cups are up after a call - the panel shows everyone's dice
			int               revealFace = 0, revealCount = 0;
		} g;
		std::vector<RE::FormID> g_leftovers;

		void Later(double a_s, std::function<void()> a_f) { g.next = std::move(a_f); g.nextAt = Now() + a_s; g.afterMoves = false; }
		void WhenStill(std::function<void()> a_f) { g.next = std::move(a_f); g.afterMoves = true; }
		void Snd(const std::string& a_n, float a_v = 1.0f) { PlayDiceSound(std::format("{}:{:.2f}", a_n, a_v)); }

		const char* Number(int n)
		{
			static const char* w[]{ "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve",
				"thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty" };
			return n >= 0 && n <= 20 ? w[n] : "many";
		}
		std::string BidText(const Bid& b) { return b.count <= 0 ? "-" : std::format("{} {}{}", Number(b.count), b.face, b.count == 1 ? "" : "s"); }
		int TotalDice() { int n = 0; for (auto& p : g.parts) n += p.dice; return n; }
		int StillIn() { int n = 0; for (auto& p : g.parts) n += !p.Out(); return n; }
		int Me() { for (int i = 0; i < int(g.parts.size()); ++i) if (g.parts[i].player) return i; return -1; }
		int NextActive(int a_from) { for (int k = 1; k <= int(g.parts.size()); ++k) { const int i = (a_from + k) % int(g.parts.size()); if (!g.parts[i].Out()) return i; } return a_from; }

		std::string JsonText(std::string_view a_s)
		{
			std::string out = "\"";
			for (const char c : a_s) { if (c == '"' || c == '\\') out += '\\'; if (c != '\n' && c != '\r') out += c; }
			return out + "\"";
		}
		bool g_pickOff = false;   // 0.1.33: "Use keys" on the clickable panel - keys only until you sit down again
		void UpdatePanel()
		{
			std::string players;
			for (int i = 0; i < int(g.parts.size()); ++i) {
				const auto& p = g.parts[i];
				players += std::format("{}{{\"name\":{},\"dice\":{},\"you\":{},\"turn\":{}}}", i ? "," : "", JsonText(p.name), p.dice, p.player ? "true" : "false",
					i == g.turn && g.phase != Phase::kOver ? "true" : "false");
			}
			std::string mine;
			if (const int me = Me(); me >= 0) for (int v : g.parts[me].vals) mine += (mine.empty() ? "" : ",") + std::to_string(v);
			const bool yours = g.phase == Phase::kYourTurn;
			const std::string base = std::format("{}/{}: how many   {}/{} or 1-6: face   {}: bid", casino::house::Name("up"), casino::house::Name("down"), casino::house::Name("left"), casino::house::Name("right"), casino::house::Main());   // 0.1.36c
			std::string keys = yours ? (g.bid.count ? base + "   " + casino::house::Name("liar") + ": Liar!" : base) :
			                   g.phase == Phase::kOver ? casino::house::Main() + ": play again   " + casino::house::Name("leave") + " twice: leave" : std::string();
			// 0.1.33: after a call everyone's dice (the cups are up), the bid's face marked
			std::string all;
			if (g.reveal)
				for (const auto& p : g.parts) {
					if (p.Out() && p.vals.empty()) continue;
					std::string v;
					for (int x : p.vals) v += (v.empty() ? "" : ",") + std::to_string(x);
					all += std::format("{}{{\"name\":{},\"vals\":[{}]}}", all.empty() ? "" : ",", JsonText(p.name), v);
				}
			DicePanel(std::format("{{\"game\":\"Liar's Dice\",\"bet\":{},\"pot\":{},\"players\":[{}],\"bid\":{},\"bidBy\":{},\"choice\":{},\"mine\":[{}],\"total\":{},\"status\":{},\"keys\":{},\"all\":[{}],\"face\":{},\"count\":{}}}",
				g.bet, g.pot, players, JsonText(BidText(g.bid)), JsonText(g.lastBidder >= 0 ? g.parts[g.lastBidder].name : ""), JsonText(yours ? BidText(g.choice) : ""),
				mine, TotalDice(), JsonText(g.status), JsonText(keys), all, g.reveal ? g.revealFace : 0, g.revealCount));
			// 0.1.33 (his test: "integrate the UI like the other games"): the clickable panel on your turn and after a match -
			// your dice as pictures, the bid to beat, your bid (- / + how many, a die for the face), Bid, "Liar!", Play again
			const bool over = g.phase == Phase::kOver;
			if ((yours || over) && !g_pickOff && casino::IniSetting("DiceClickUi", 1.0f) > 0.5f) {
				std::string dice;
				if (const int me = Me(); me >= 0)
					for (int v : g.parts[me].vals) dice += std::format("{}{{\"v\":{},\"n\":0}}", dice.empty() ? "" : ",", v);
				std::string acts = over ? R"({"c":28,"t":"Play again"})" :
				                          std::format(R"({{"c":28,"t":"Bid {}"}}{})", BidText(g.choice), g.bid.count > 0 ? R"(,{"c":46,"t":"Liar!"})" : "");   // (0.1.36c: Liar! is C, the code 46)
				DicePick(std::format("{{\"game\":\"Liar's Dice\",\"bet\":{},\"status\":{},\"dice\":[{}],\"acts\":[{}],\"liar\":{{\"on\":{},\"bid\":{},\"bidBy\":{},\"count\":{},\"face\":{},\"total\":{}}}}}",
					g.bet, JsonText(g.status), dice, acts, yours ? "true" : "false", JsonText(BidText(g.bid)), JsonText(g.lastBidder >= 0 ? g.parts[g.lastBidder].name : ""),
					g.choice.count, g.choice.face, TotalDice()), true);
			} else
				DicePick("", false);
		}
		void Status(const std::string& a_s) { g.status = a_s; UpdatePanel(); }

		RE::NiPoint3 DieSpot(const Part& p, int i)
		{
			// 0.1.24: 3.5 apart (+-0.25 jitter): a 2-unit die at any turn needs 2.83, so they never touch; all inside the cup
			static constexpr float off[5][2]{ { 0, 0 }, { 3.5f, 0 }, { -3.5f, 0 }, { 0, 3.5f }, { 0, -3.5f } };
			const RE::NiPoint2 fwd{ -p.right.y, p.right.x };
			return { p.at.x + p.right.x * off[i][0] + fwd.x * off[i][1], p.at.y + p.right.y * off[i][0] + fwd.y * off[i][1], g.top + 2.0f * kDieScale };
		}
		RE::NiPoint3 CupSpot(const Part& p, float a_lift) { return { p.at.x, p.at.y, g.top + a_lift }; }
		// 0.1.13: you peek with your cup set down beside your dice (lifted over them, it hid the table from you)
		RE::NiPoint3 CupAside(const Part& p) { return { p.at.x + p.right.x * kAside, p.at.y + p.right.y * kAside, g.top }; }

		void Turn();

		// everyone still in shakes; your cup stays up so you see your dice
		void NewRound()
		{
			g.reveal = false;
			g.bid = {};
			g.lastBidder = -1;
			g.phase = Phase::kBusy;
			Snd(std::format("shake5_{}", g_rng.range(1, 3)));
			for (auto& p : g.parts) {
				if (p.Out()) continue;
				p.vals.clear();
				Move(p.cup, CupSpot(p, 1.0f), 0.8, p.player ? 12.0f : 0.0f);   // (yours comes back over your dice from aside)
				p.cup->wobble = 0.12f;
				for (int i = 0; i < 5; ++i) {
					Item* d = p.die[i];
					if (!d) continue;
					if (i >= p.dice) { d->hidden = true; continue; }
					const int v = g_rng.range(1, 6);
					p.vals.push_back(v);
					d->face = v;
					RE::NiPoint3 s = DieSpot(p, i);
					s.x += RandF(-0.25f, 0.25f);   // 0.1.24: was 0.4 (two dice could touch)
					s.y += RandF(-0.25f, 0.25f);
					Move(d, s, 0.7, 0.0f, 0.1);
					d->axis = { RandF(-1, 1), RandF(-1, 1), 0.3f };
					const float len = std::sqrt(d->axis.x * d->axis.x + d->axis.y * d->axis.y + d->axis.z * d->axis.z);
					d->axis = { d->axis.x / len, d->axis.y / len, d->axis.z / len };
					d->turns = 2;
					d->yaw = RandF(0, 2 * kPi);
				}
			}
			Status(std::format("New round: {} dice on the table.", TotalDice()));
			casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_LIAR_START, 0.0f, 0.5f);   // 0.1.37
			WhenStill([] {
				Snd(std::format("land_{}", g_rng.range(1, 3)), 0.6f);
				for (auto& p : g.parts)   // yours goes aside: you peek
					if (!p.Out()) { if (p.player) Move(p.cup, CupAside(p), 0.45, 12.0f); else Move(p.cup, CupSpot(p, 0.0f), 0.35); }
				g.turn = g.starter;
				Later(0.6, Turn);
			});
		}

		void Finish(int a_winner)
		{
			g.matchLive = false;
			const int cut = g.houseCut ? g.pot / 10 : 0;
			const int win = g.pot - cut;
			auto&     w = g.parts[a_winner];
			if (w.player) { GiveGold(win); casino::members::AddWon(win, "Liar's Dice"); Snd("land_1", 0.6f); Hud(std::format("You win the pot: {} gold!", win)); }
			else if (w.guest >= 0) seats::Purse(w.guest) += win;
			// 0.1.37
			if (w.player) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_WIN, 1.5f);
			else if (w.guest >= 0) { auto a = w.actor.get(); casino::voice::Say(a.get(), L::kBase_VOICE_GUEST_WIN, 1.5f); }
			Status(w.player ? std::format("You win {} gold{}.", win, cut ? std::format(" (the house keeps {})", cut) : "") :
			                  std::format("{} wins the pot of {} gold.", w.name, g.pot));
			logger::info("liars: {} wins {} (pot {}, cut {})", w.name, win, g.pot, cut);
			g.phase = Phase::kOver;
			UpdatePanel();
		}

		// you are out: the others play it out at once (the pot goes to one of them)
		void YouAreOut()
		{
			int best = -1, bestDice = -1;
			for (int i = 0; i < int(g.parts.size()); ++i)
				if (!g.parts[i].Out() && !g.parts[i].player) {
					const int d = g.parts[i].dice + g_rng.range(0, 2);
					if (d > bestDice) { bestDice = d; best = i; }
				}
			Hud(std::format("You are out of dice. You lost {} gold.", g.bet));
			casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_LOSE, 1.5f);   // 0.1.37
			if (best >= 0) Finish(best);
		}

		void Reveal(int a_caller)
		{
			g.phase = Phase::kBusy;
			const int bidder = g.lastBidder;
			std::vector<std::vector<int>> cups;
			for (auto& p : g.parts) {
				if (p.Out()) continue;
				cups.push_back(p.vals);
				if (!p.player) Move(p.cup, CupSpot(p, kLift), 0.4, 2.0f);   // (yours already stands aside)
			}
			const int  count = CountFace(cups, g.bid.face);
			const bool right = BidWasRight(g.bid, cups);
			g.reveal = true; g.revealFace = g.bid.face; g.revealCount = count;
			const int  loser = right ? a_caller : bidder;
			const auto& c = g.parts[a_caller];
			const auto& l = g.parts[loser];
			// 0.1.37: the call out loud (yours by the croupier, a guest's by himself), the cups' answer a moment later
			if (c.player) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_LIAR_CALL);
			else if (c.guest >= 0) { auto a = c.actor.get(); casino::voice::Say(a.get(), L::kBase_VOICE_GUEST_LIAR_CALL); }
			Status(std::format("{} \"Liar!\" on {}. There are {} {}s: {} a die.", c.player ? std::string("You call") : c.name + " calls", BidText(g.bid),
				Number(count), g.bid.face, l.player ? std::string("you lose") : l.name + " loses"));
			Later(3.2, [loser, right] {
				casino::voice::Croupier(g.table, right ? L::kBase_VOICE_CRO_LIAR_TRUE : L::kBase_VOICE_CRO_LIAR_FALSE, 2.0f);   // 0.1.37
				auto& p = g.parts[loser];
				--p.dice;
				if (auto* d = p.die[p.dice]) { Move(d, { d->to.x, d->to.y, d->to.z + 4.0f }, 0.4); d->hidden = true; }
				Snd(std::format("desel_{}", g_rng.range(1, 3)), 0.8f);
				if (p.Out()) {
					Move(p.cup, { p.cup->to.x, p.cup->to.y, g.top - 300.0f }, 0.1);
					Hud(p.player ? "You have no dice left." : std::format("{} is out.", p.name));
				}
				if (g.parts[loser].player && p.Out()) { YouAreOut(); return; }
				if (StillIn() == 1) {
					for (int i = 0; i < int(g.parts.size()); ++i) if (!g.parts[i].Out()) { Finish(i); return; }
				}
				g.starter = p.Out() ? NextActive(loser) : loser;
				Later(1.0, NewRound);
			});
		}

		void MakeBid(int a_who, const Bid& a_b)
		{
			g.bid = a_b;
			g.lastBidder = a_who;
			const auto& p = g.parts[a_who];
			Snd(std::format("sel_{}", g_rng.range(1, 3)), 0.6f);
			Status(p.player ? std::format("You bid {}.", BidText(a_b)) : std::format("{}: \"{}.\"", p.name, BidText(a_b)));
			if (!p.player && p.guest >= 0) { auto a = p.actor.get(); casino::voice::Say(a.get(), L::kBase_VOICE_GUEST_LIAR_RAISE, 0.0f, 0.3f); }   // 0.1.37
			g.turn = NextActive(a_who);
			Later(p.player ? 0.6 : 1.0, Turn);
		}

		Bid MinRaise(int a_who = -1)
		{
			if (g.bid.count <= 0) {   // the first bid: one of the face you hold most of (0.1.33: the bidder's own dice)
				const int me = a_who >= 0 ? a_who : Me();
				if (me < 0) return { 1, 1 };
				std::array<int, 7> c{};
				for (int v : g.parts[me].vals) ++c[v];
				int face = 1;
				for (int f = 2; f <= 6; ++f) if (c[f] > c[face]) face = f;
				return { 1, face };
			}
			return g.bid.face < 6 ? Bid{ g.bid.count, g.bid.face + 1 } : Bid{ g.bid.count + 1, 1 };
		}

		void Turn()
		{
			if (!g.matchLive) return;
			auto& p = g.parts[g.turn];
			if (p.Out()) { g.turn = NextActive(g.turn); Turn(); return; }
			if (p.player) {
				g.choice = MinRaise();
				if (g.bid.count > 0 && g.choice.count < g.bid.count) g.choice.count = g.bid.count;
				g.phase = Phase::kYourTurn;
				Status(g.bid.count ? std::format("Your turn. The bid is {}: raise it, or call \"Liar!\".", BidText(g.bid)) : "Your turn: make the first bid.");
				return;
			}
			g.phase = Phase::kBusy;
			Status(std::format("{} thinks...", p.name));
			Later(1.4 + g_rng.unit(), [] {
				auto&     q = g.parts[g.turn];
				const int others = TotalDice() - q.dice;
				const auto d = NpcTurn(g.bid, q.vals, others, q.croupier ? 0.12 : 0.2, g_rng);
				if (d.callLiar && g.bid.count > 0) Reveal(g.turn);
				else MakeBid(g.turn, d.callLiar ? MinRaise(g.turn) : d.bid);
			});
		}

		bool StartMatch()
		{
			if (PlayerGold() < g.bet) { Hud(std::format("You need {} gold for this table.", g.bet)); g.phase = Phase::kOver; UpdatePanel(); return false; }
			// guests who can't pay leave; the croupier plays when you are alone
			for (auto& p : g.parts)
				if (p.guest >= 0 && seats::Purse(p.guest) < g.bet) {   // out of gold: they watch (their cup and dice go)
					p.dice = -1;
					if (p.cup) p.cup->hidden = true;
					for (auto* d : p.die) if (d) d->hidden = true;
				}
			std::erase_if(g.parts, [](const Part& p) { return p.dice < 0; });
			g.pot = 0;
			for (auto& p : g.parts) {
				p.dice = 5;
				if (p.player) { GiveGold(-g.bet); casino::members::AddWagered(g.bet); }   // 0.1.30: + membership points
				else if (p.guest >= 0) seats::Purse(p.guest) -= g.bet;
				g.pot += g.bet;
				if (p.cup) p.cup->hidden = false;
				for (auto* d : p.die) if (d) d->hidden = false;
			}
			g.houseCut = std::any_of(g.parts.begin(), g.parts.end(), [](const Part& p) { return p.guest >= 0; });
			g.matchLive = true;
			g.starter = Me();
			Hud(std::format("{} gold in the pot.", g.pot));
			logger::info("liars: new match, {} players, pot {}", g.parts.size(), g.pot);
			NewRound();
			return true;
		}
	}

	bool Active() { return g.phase != Phase::kNone; }

	void Begin(int a_table, int a_seat)
	{
		if (Active()) End();
		const auto& t = L::kTables[a_table];
		auto*       chair = Own<RE::TESObjectREFR>(t.seats[a_seat].chair);
		if (!Own<RE::TESObjectACTI>(L::kBase_LIARS_CUP) || !Own<RE::TESObjectACTI>(L::kBase_DICE_DIE) || !chair) { Hud("The dice cups are missing (update GoldenSeptim.esp)."); return; }
		g = Game{};
		g.table = a_table;
		g.bet = t.bet;
		g.top = chair->GetPosition().z + 64.0f;   // the tables are 64 high (the chairs stand on the floor)
		// the players, clockwise from you
		struct S { int seat; float ang; };
		std::vector<S> order;
		for (int s = 0; s < t.seatCount; ++s) {
			if (s == t.dealerSeat) continue;
			if (s != a_seat && !seats::GuestAt(a_table, s)) continue;
			order.push_back({ s, std::atan2(t.seats[s].y - t.y, t.seats[s].x - t.x) });
		}
		const float mine = std::atan2(t.seats[a_seat].y - t.y, t.seats[a_seat].x - t.x);
		std::sort(order.begin(), order.end(), [mine](const S& a, const S& b) {
			auto rel = [mine](float x) { float d = mine - x; while (d < 0) d += 2 * kPi; while (d >= 2 * kPi) d -= 2 * kPi; return d; };   // clockwise
			return rel(a.ang) < rel(b.ang);
		});
		auto addPart = [&](int s, RE::Actor* a, bool player, bool croupier) {
			Part p;
			p.seat = s;
			p.player = player;
			p.croupier = croupier;
			if (a) { p.actor = a->GetHandle(); p.guest = seats::GuestIndex(a); p.name = a->GetDisplayFullName(); }
			if (player) p.name = "You";
			// (0.1.18: the croupier stands at the dealer spot: no chair)
			const float px = s >= 0 ? t.seats[s].x : t.dealerX, py = s >= 0 ? t.seats[s].y : t.dealerY;
			const float dx = px - t.x, dy = py - t.y, len = std::sqrt(dx * dx + dy * dy);
			p.right = { dy / len, -dx / len };
			// 0.1.33 (his test: "how the dice are shown"): the seats sit on the table's iron bands - the dice lay on the band,
			// in the middle. Now a little further out and to the side of the band (LiarsDiceSide), on the wood.
			const float side = casino::IniSetting("LiarsDiceSide", 13.0f), out = casino::IniSetting("LiarsDiceOut", 44.0f);
			p.at = { t.x + dx / len * out + p.right.x * side, t.y + dy / len * out + p.right.y * side };
			p.cup = Spawn(L::kBase_LIARS_CUP, false, CupSpot(p, 0.0f), kCupScale);
			for (int i = 0; i < 5; ++i) p.die[i] = Spawn(L::kBase_DICE_DIE, true, DieSpot(p, i), 1.0f);   // 0.1.33c: the model is 2 units now
			g.parts.push_back(std::move(p));
		};
		for (auto& o : order) addPart(o.seat, o.seat == a_seat ? nullptr : seats::GuestAt(a_table, o.seat), o.seat == a_seat, false);
		if (g.parts.size() == 1) addPart(-1, seats::Croupier(a_table), false, true);   // alone: the croupier plays (standing)
		g.phase = Phase::kBusy;
		static bool hint = false;
		if (!hint) { hint = true; Hud(std::format("Liar's Dice: {}/{} how many, {}/{} which face, {} to bid, {} to call Liar.", casino::house::Name("up"), casino::house::Name("down"), casino::house::Name("left"), casino::house::Name("right"), casino::house::Main(), casino::house::Name("liar"))); }
		StartMatch();
	}

	void End()
	{
		DicePick("", false);   // 0.1.33
		g_pickOff = false;
		if (!Active()) return;
		if (g.matchLive) {
			Hud(std::format("You left the table. Your {} gold stays in the pot.", g.bet));
			int best = -1;
			for (int i = 0; i < int(g.parts.size()); ++i) if (!g.parts[i].player && !g.parts[i].Out()) best = i;
			if (best >= 0 && g.parts[best].guest >= 0) seats::Purse(g.parts[best].guest) += g.pot - g.pot / 10;
		}
		ClearItems();
		g = Game{};
		DicePanelHide();
	}

	void OnKey(std::uint32_t a_code)
	{
		if (g.phase == Phase::kOver) {
			if (a_code == 28) { g.phase = Phase::kBusy; StartMatch(); }
			return;
		}
		if (g.phase != Phase::kYourTurn) return;
		const int total = TotalDice();
		auto&     c = g.choice;
		switch (a_code) {
		case 200: c.count = (std::min)(total, c.count + 1); break;                       // Up
		case 208: c.count = (std::max)((std::max)(1, g.bid.count), c.count - 1); break;   // Down
		case 205: c.face = c.face % 6 + 1; break;                                         // Right
		case 203: c.face = (c.face + 4) % 6 + 1; break;                                   // Left
		case 2: case 3: case 4: case 5: case 6: case 7: c.face = int(a_code) - 1; break;  // 1 .. 6
		case 28:                                                                          // Enter: bid
			if (!IsRaise(c, g.bid)) { Hud(std::format("Bid more than {}: more dice, or the same number of a higher face.", BidText(g.bid))); return; }
			g.phase = Phase::kBusy;
			MakeBid(Me(), c);
			return;
		case 46:   // C: Liar! (0.1.36c: L leaves, as at every table - main.cpp)
			if (g.bid.count <= 0) { Hud("There is no bid to call yet."); return; }
			Reveal(Me());
			return;
		default: return;
		}
		Snd(std::format("sel_{}", g_rng.range(1, 3)), 0.4f);
		UpdatePanel();
	}

	// 0.1.33: a click on the clickable panel ("key:<scancode>"), or "off" (Use keys)
	void OnPickMsg(const std::string& a_msg)
	{
		if (!Active()) return;
		if (a_msg == "off") { if (REL::Module::IsVR()) { Hud("VR: the panel stays - there are no keys in VR."); return; }   // 1.07: VR only
			g_pickOff = true; DicePick("", false); Hud(std::format("The keys play again: {}/{}, {}/{} or 1-6, {}, {}.", casino::house::Name("up"), casino::house::Name("down"), casino::house::Name("left"), casino::house::Name("right"), casino::house::Main(), casino::house::Name("liar"))); return; }
		if (a_msg.rfind("key:", 0) == 0) OnKey(std::uint32_t(std::atoi(a_msg.c_str() + 4)));
	}
	void PickClosed() { g_pickOff = true; }

	void Tick()
	{
		if (!Active()) return;
		DrawAll();
		if (g.next && (g.afterMoves ? !Busy() : Now() >= g.nextAt)) {
			auto f = std::move(g.next);
			g.next = nullptr;
			f();
		}
	}

	void Reset()
	{
		g_items.clear();
		g = Game{};
		DicePanelHide();
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		std::vector<RE::FormID> refs;
		for (auto& it : g_items) if (auto* r = Ref(it->ref)) refs.push_back(r->GetFormID());
		if (refs.empty() || !a_intfc->OpenRecord(kSaveRecord, 1)) return;
		const auto n = static_cast<std::uint32_t>(refs.size());
		a_intfc->WriteRecordData(n);
		for (auto id : refs) a_intfc->WriteRecordData(id);
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t n = 0;
		a_intfc->ReadRecordData(n);
		for (std::uint32_t i = 0; i < n && i < 200; ++i) {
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
			if (!file || std::string_view(file->GetFilename()) != L::kPlugin) continue;
			ref->Disable();
			ref->SetDelete(true);
		}
		g_leftovers.clear();
	}
}
