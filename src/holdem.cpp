// The Golden Septim: Texas Hold'em (0.1.18). See holdem.h.
//
// Poker Room: six cash tables, one buy-in each (the sign: 50 / 100 / 250 gold; blinds 1/2, 1/2, 2/5). Sit down: your
// buy-in becomes chips; standing up turns your chips back into gold. Guests who sit at the table buy in from their
// purse and play (his AI, a style each); a guest out of chips leaves. The croupier stands at the near end and deals.
// VIP Salon (0.1.25, his decision): a high-roller CASH table like the others - 5000 gold buy-in (sign); 0.1.31: blinds 50 / 100.
// 0.1.30f (his request): the Grand Tournament - on HoldemTourneyDay ALL six Poker Room tables play one tournament
// (HoldemTourneyBet buy-in at every table). You play your table; the other tables play in the background (a quick
// simulation, HoldemTourneySimHands hands for each of yours). As players go out, tables break up and the guests walk
// over to fill the empty chairs (your table never breaks); the last five meet at your final table.
// Keys on your turn: 1 fold, 2 check / call, 3 bet / raise (to the amount on the panel), Up / Down change the amount,
// 4 all-in. Hands follow each other by themselves; Enter buys in again (cash) or starts a new tournament.
// 0.1.22 (his request): the UI of his standalone Cloud District Hold'em - its own page (Magelight\GoldenSeptim\holdem\
// index.html: the strip with the card pictures, your best hand and the keys; the side panel with the players, the log,
// the tournament). Your two cards are dealt FACE DOWN: R stands them up toward you for a few seconds (after one look
// the strip shows them). The page shows only while you sit at the table.

#include "pch.h"

#include "games/holdem_ai.h"
#include "holdem.h"
#include "house.h"   // 0.1.36c: key names as he set them
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "crowd.h"
#include "decks.h"
#include "seats.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <format>
#include <memory>
#include <string_view>
#include <vector>

namespace casino
{
	void  ShowHud(const std::string& a_text);
	void  PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	void  PokerUi(const std::string& a_json);   // 0.1.22: his Hold'em page (main.cpp)
	void  PokerUiHide();
	float IniSetting(const char* a_key, float a_default);
}

namespace casino::poker
{
	namespace
	{
		namespace L = casino::layout;
		namespace H = ::holdem;

		constexpr float kPi = 3.14159265f;
		constexpr float kS = 1.5f;                 // the SkyJack card models at blackjack's table scale
		constexpr float kCardHalfThick = 0.03f, kCardHalfWidth = 2.5f, kCardHalfLength = 3.5f;   // the SkyJack card (5:7)
		constexpr int   kSeats = 5;
		constexpr int   kStartChips = 1500, kHandsPerLevel = 8;
		// tournament blinds (his holdem_tourney.h): 10/20, 20/40, 40/80, 75/150, 150/300, then double
		void BlindsForLevel(int a_level, int& a_sb, int& a_bb)
		{
			static const int fixedSb[5] = { 10, 20, 40, 75, 150 };
			if (a_level < 5) a_sb = fixedSb[a_level];
			else { a_sb = 150; for (int k = 4; k < a_level; ++k) a_sb *= 2; }
			a_bb = a_sb * 2;
		}

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		double Smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
		H::Rng g_rng{ std::uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()) };
		float  RandF(float a, float b) { return a + (b - a) * float(g_rng.unit()); }

		std::string              g_lastHud;
		std::vector<std::string> g_log;   // 0.1.22: the panel's last moves
		void Log(const std::string& a_text)
		{
			g_log.push_back(a_text);
			if (g_log.size() > 8) g_log.erase(g_log.begin());
		}
		void Hud(const std::string& a_text) { g_lastHud = a_text; Log(a_text); ShowHud(a_text); }
		void Say(const std::string& a_text) { g_lastHud = a_text; Log(a_text); }   // the panel only

		RE::TESBoundObject* GoldForm() { return RE::TESForm::LookupByID<RE::TESBoundObject>(0xF); }
		int PlayerGold()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* gold = GoldForm();
			return p && gold ? p->GetItemCount(gold) : 0;
		}
		void GiveGold(int a_amount)
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* gold = GoldForm();
			if (!p || !gold || !a_amount) return;
			if (a_amount > 0) p->AddObjectToContainer(gold, nullptr, a_amount, nullptr);
			else if (const int take = (std::min)(-a_amount, PlayerGold()); take > 0) p->RemoveItem(gold, take, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
		}
		template <class T>
		T* Own(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh ? casino::FastForm<T>(a_local, L::kPlugin) : nullptr;
		}
		RE::TESObjectREFR* Ref(const RE::ObjectRefHandle& h) { return h.get().get(); }

		// ---------------------------------------------------------------- things on the table (world coordinates)
		struct Item
		{
			RE::ObjectRefHandle ref;
			bool                card = false, keyframed = false, vanish = false;
			float               scale = 1.0f;
			RE::NiPoint3        from, to;
			float               flipFrom = 0, flipTo = 0;   // 0 face up, pi face down
			float               standFrom = 0, standTo = 0; // 0.1.22: your card stood up toward you (radians; the look, R)
			float               arc = 0;
			double              start = 0, time = 0;
			double              born = 0;   // 0.1.36: when it was placed (a model that never shows: not waited for)
			bool                warned = false;
			bool Moving(double a_now) const { return a_now < start + time; }
		};
		std::vector<std::unique_ptr<Item>> g_items;
		std::vector<RE::FormID>            g_leftovers;
		float                              g_yaw = 0;   // every object faces you

		void Put(Item& a_it, const RE::NiPoint3& a_pos, float a_flip, float a_lift, float a_stand = 0.0f)
		{
			auto* ref = Ref(a_it.ref);
			if (!ref) return;
			const RE::NiPoint3 pos{ a_pos.x, a_pos.y, a_pos.z + a_lift };
			ref->data.location = pos;
			ref->data.angle = { 0.0f, 0.0f, g_yaw };
			auto* root = ref->Get3D();
			if (!root) return;
			if (!a_it.keyframed) {
				a_it.keyframed = true;
				ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
			}
			ref->Update3DPosition(true);
			const auto& w = root->world.translate;
			if (std::fabs(w.x - pos.x) + std::fabs(w.y - pos.y) + std::fabs(w.z - pos.z) > 0.5f) {
				const float c = std::cos(g_yaw), s = std::sin(g_yaw);
				root->local.translate = pos;
				auto& m = root->local.rotate.entry;
				m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
				m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
				m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
			}
			if (auto* node = root->AsNode(); node && a_it.card && a_stand > 0.001f) {
				// 0.1.22 (from his standalone): stood up - turned around the long side (flip), then tipped up around the short
				// side: the far edge rises and the face looks at you. Turned around the middle, then lifted so the lowest
				// corner is on the table.
				const float c = std::cos(a_flip), s = std::sin(a_flip), cs = std::cos(a_stand), ss = std::sin(a_stand);
				const float u = IniSetting("HoldemPeekCardTurn", 0.0f) > 0.5f ? -1.0f : 1.0f;   // the picture upside down? 1
				const float R[3][3]{ { u * c, 0.0f, u * s }, { ss * s, cs * u, -ss * c }, { -cs * s, ss * u, cs * c } };
				const float h = kCardHalfThick * a_it.scale, W = kCardHalfWidth * a_it.scale, Lh = kCardHalfLength * a_it.scale;
				RE::NiPoint3 t{ -R[0][2] * h, -R[1][2] * h, h - R[2][2] * h };
				float        low = 1e9f;
				for (float x : { -W, W })
					for (float y : { -Lh, Lh })
						for (float z : { 0.0f, 2.0f * h }) low = (std::min)(low, R[2][0] * x + R[2][1] * y + R[2][2] * z + t.z);
				t.z += 0.05f - low - a_lift;   // (stands on the table, not on the lift)
				for (auto& child : node->GetChildren()) {
					if (!child) continue;
					auto& m = child->local.rotate.entry;
					for (int i = 0; i < 3; ++i)
						for (int k = 0; k < 3; ++k) m[i][k] = R[i][k];
					child->local.translate = t;
					child->local.scale = a_it.scale;
				}
			} else if (auto* flat = root->AsNode()) {
				const float c = a_it.card ? std::cos(a_flip) : 1.0f, s = a_it.card ? std::sin(a_flip) : 0.0f, h = kCardHalfThick * a_it.scale;
				for (auto& child : flat->GetChildren()) {
					if (!child) continue;
					auto& m = child->local.rotate.entry;   // a card turns around its long axis, around its middle
					m[0][0] = c;  m[0][1] = 0; m[0][2] = s;
					m[1][0] = 0;  m[1][1] = 1; m[1][2] = 0;
					m[2][0] = -s; m[2][1] = 0; m[2][2] = c;
					child->local.translate = a_it.card ? RE::NiPoint3{ -s * h, 0.0f, h - c * h } : RE::NiPoint3{ 0.0f, 0.0f, 0.0f };
					child->local.scale = a_it.scale;
				}
			}
			RE::NiUpdateData ud{};
			root->Update(ud);
		}
		Item* Spawn(std::uint32_t a_local, bool a_card, const RE::NiPoint3& a_at, float a_flip, float a_scale)
		{
			auto* base = Own<RE::TESObjectACTI>(a_local);
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!base || !player) return nullptr;
			auto ref = player->PlaceObjectAtMe(base, false);
			if (!ref) return nullptr;
			ref->data.location = a_at;
			ref->data.angle = { 0.0f, 0.0f, g_yaw };
			auto it = std::make_unique<Item>();
			it->ref = ref->GetHandle();
			it->card = a_card;
			it->scale = a_scale;
			it->from = it->to = a_at;
			it->flipFrom = it->flipTo = a_flip;
			g_items.push_back(std::move(it));
			return g_items.back().get();
		}
		RE::NiPoint3 Where(const Item& a_it, double a_now)
		{
			if (a_now < a_it.start) return a_it.from;
			const float k = float(a_it.time > 0 ? Smooth((a_now - a_it.start) / a_it.time) : 1.0);
			return { a_it.from.x + (a_it.to.x - a_it.from.x) * k, a_it.from.y + (a_it.to.y - a_it.from.y) * k, a_it.from.z + (a_it.to.z - a_it.from.z) * k };
		}
		void Move(Item* a_it, const RE::NiPoint3& a_to, double a_time, float a_arc = 0, float a_flipTo = -1, double a_delay = 0)
		{
			if (!a_it) return;
			const double now = Now();
			{   // 0.1.22: the stand goes on from where it is now
				const double k = a_it->time > 0 && now > a_it->start ? Smooth((now - a_it->start) / a_it->time) : (now >= a_it->start ? 1.0 : 0.0);
				a_it->standFrom = a_it->standFrom + (a_it->standTo - a_it->standFrom) * float(k);
			}
			a_it->from = Where(*a_it, now);
			if (!a_it->Moving(now)) a_it->flipFrom = a_it->flipTo;
			a_it->to = a_to;
			if (a_flipTo >= 0) a_it->flipTo = a_flipTo;
			a_it->arc = a_arc;
			a_it->start = now + a_delay;
			a_it->time = a_time;
		}
		void Delete(Item* a_it)
		{
			if (!a_it) return;
			if (auto* r = Ref(a_it->ref)) { r->Disable(); r->SetDelete(true); }
			a_it->ref = {};
		}
		// 0.1.36: a model missing from Data (his SkyJack / SkyShell mods removed by Vortex took the cards and chips with
		// them) never gets its 3D - the table waited for it for ever ("wait for your turn"). After 4 s it is not waited
		// for any more, and the log says which model is missing.
		bool NoModel(Item& a_it, double a_now)
		{
			if (a_it.born <= 0) a_it.born = a_now;
			if (a_now - a_it.born < 4.0) return false;
			if (!a_it.warned) {
				a_it.warned = true;
				auto* r = Ref(a_it.ref);
				auto* b = r ? r->GetBaseObject() : nullptr;
				logger::warn("holdem: no 3D for base {:08X} after 4 s - is its model missing from Data?", b ? b->GetFormID() : 0u);
			}
			return true;
		}
		bool Busy()
		{
			const double now = Now();
			for (auto& it : g_items)
				if (Ref(it->ref) && (it->Moving(now) || (!Ref(it->ref)->Get3D() && !NoModel(*it, now)))) return true;
			return false;
		}
		void DrawAll()
		{
			const double now = Now();
			for (auto& up : g_items) {
				Item& it = *up;
				if (!Ref(it.ref)) continue;
				const double k = now < it.start ? 0.0 : it.time > 0 ? Smooth((now - it.start) / it.time) : 1.0;
				const RE::NiPoint3 p = Where(it, now);
				const float flip = it.flipFrom + (it.flipTo - it.flipFrom) * float(k);
				const float stand = it.standFrom + (it.standTo - it.standFrom) * float(k);
				const float lift = it.arc * float(std::sin(kPi * k)) + (it.card ? kCardHalfWidth * it.scale * std::fabs(std::sin(flip)) : 0.0f);
				Put(it, p, flip, stand > 0.001f ? 0.0f : lift, stand);
				if (it.vanish && k >= 1.0) Delete(&it);
			}
			std::erase_if(g_items, [](const std::unique_ptr<Item>& a_it) { return !Ref(a_it->ref); });
		}
		void ClearItems()
		{
			for (auto& it : g_items) Delete(it.get());
			g_items.clear();
		}

		// his engine: card = rank * 4 + suit (rank 0 = two .. 12 = ace); SkyJack models: suit * 13 + rank (0 = ace .. 12 = king)
		int g_deckNow = 0;   // 0.1.30e: the deck of the table you sit at (Begin sets it; CardModel comes before the game state)
		std::uint32_t CardModel(int c)
		{
			const int r = H::RankOf(c), s = H::SuitOf(c);
			return casino::decks::Card(g_deckNow, s * 13 + (r == 12 ? 0 : r + 1));   // 0.1.30e: the table's deck
		}
		std::string CardText(int c)
		{
			static const char* r[]{ "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
			static const char* s[]{ "Swd", "Shd", "Drg", "Spt" };
			return c < 0 ? "?" : std::format("{} {}", r[H::RankOf(c)], s[H::SuitOf(c)]);
		}
		// 0.1.22: his standalone's card pictures and hand words
		std::string CardFile(int a_card)
		{
			if (a_card < 0) return "back";
			static const char* suits[]{ "swords", "shields", "dragons", "septims" };
			static const char* ranks[]{ "2", "3", "4", "5", "6", "7", "8", "9", "10", "jack", "queen", "king", "ace" };
			return std::format("{}_{}", suits[H::SuitOf(a_card)], ranks[H::RankOf(a_card)]);
		}
		const char* RankWord(int a_rank)
		{
			static const char* n[]{ "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "jack", "queen", "king", "ace" };
			return a_rank >= 0 && a_rank < 13 ? n[a_rank] : "card";
		}
		const char* RankWords(int a_rank)
		{
			static const char* n[]{ "twos", "threes", "fours", "fives", "sixes", "sevens", "eights", "nines", "tens", "jacks", "queens", "kings", "aces" };
			return a_rank >= 0 && a_rank < 13 ? n[a_rank] : "cards";
		}
		// the best hand in words, and which of the cards make it (a_used: one flag per card given)
		std::string DescribeHand(const int* a_cards, int a_n, bool* a_used)
		{
			for (int i = 0; i < a_n; ++i) a_used[i] = false;
			if (a_n < 2) return "";
			auto cap = [](std::string t) { if (!t.empty()) t[0] = char(std::toupper(static_cast<unsigned char>(t[0]))); return t; };
			const int r0 = H::RankOf(a_cards[0]), r1 = H::RankOf(a_cards[1]);
			if (a_n < 5) {
				if (r0 == r1) { a_used[0] = a_used[1] = true; return cap(std::format("a pair of {}", RankWords(r0))); }
				a_used[r0 > r1 ? 0 : 1] = true;
				return H::SuitOf(a_cards[0]) == H::SuitOf(a_cards[1]) ? cap(std::format("{} and {}, same suit", RankWord((std::max)(r0, r1)), RankWord((std::min)(r0, r1))))
				                                                      : cap(std::format("{} and {}", RankWord((std::max)(r0, r1)), RankWord((std::min)(r0, r1))));
			}
			std::uint32_t best = 0;
			int           bestPick[5]{};
			for (int a = 0; a < a_n; ++a)
				for (int b = a + 1; b < a_n; ++b)
					for (int c = b + 1; c < a_n; ++c)
						for (int d = c + 1; d < a_n; ++d)
							for (int e = d + 1; e < a_n; ++e) {
								const int five[5]{ a_cards[a], a_cards[b], a_cards[c], a_cards[d], a_cards[e] };
								if (const auto v = H::Evaluate(five, 5); v > best) { best = v; bestPick[0] = a; bestPick[1] = b; bestPick[2] = c; bestPick[3] = d; bestPick[4] = e; }
							}
			const int cat = H::CategoryOf(best);
			const int top = int(best >> 16) & 15, second = int(best >> 12) & 15;
			static const char* suitNames[]{ "sword", "shield", "dragon", "septim" };
			auto mark = [&](auto&& want) { for (int i : bestPick) if (want(a_cards[i])) a_used[i] = true; };
			switch (cat) {
			case H::kHighCard: mark([&](int c) { return H::RankOf(c) == top; }); return cap(std::format("{} high", RankWord(top)));
			case H::kPair: mark([&](int c) { return H::RankOf(c) == top; }); return cap(std::format("a pair of {}", RankWords(top)));
			case H::kTwoPair: mark([&](int c) { return H::RankOf(c) == top || H::RankOf(c) == second; }); return cap(std::format("two pair, {} and {}", RankWords(top), RankWords(second)));
			case H::kTrips: mark([&](int c) { return H::RankOf(c) == top; }); return cap(std::format("three {}", RankWords(top)));
			case H::kStraight: mark([](int) { return true; }); return cap(std::format("a straight, {} high", RankWord(top)));
			case H::kFlush: mark([](int) { return true; }); return cap(std::format("a {} flush, {} high", suitNames[H::SuitOf(a_cards[bestPick[0]])], RankWord(top)));
			case H::kFullHouse: mark([](int) { return true; }); return cap(std::format("a full house, {} over {}", RankWords(top), RankWords(second)));
			case H::kQuads: mark([&](int c) { return H::RankOf(c) == top; }); return cap(std::format("four {}", RankWords(top)));
			default: mark([](int) { return true; }); return top == 12 ? std::string("A royal flush!") : cap(std::format("a straight flush, {} high", RankWord(top)));
			}
		}
		const char* CategoryText(int a_cat)
		{
			static const char* n[]{ "high card", "a pair", "two pairs", "three of a kind", "a straight", "a flush", "a full house", "four of a kind", "a straight flush" };
			return a_cat >= 0 && a_cat <= 8 ? n[a_cat] : "a hand";
		}

		// ---------------------------------------------------------------- the game
		// 0.1.30f: the Grand Tournament - a player at one of the other Poker Room tables (played in the background)
		struct VP
		{
			int         guest = -1;
			std::string name;
			int         stack = 0;
			float       skill = 0.5f;
		};
		struct VT
		{
			int             table = -1;   // kTables index
			std::vector<VP> ps;
			int             button = 0;
		};
		struct P
		{
			int                  chair = -1;      // kTables seat index
			RE::ActorHandle      actor;
			int                  guest = -1;
			bool                 you = false;
			std::string          name;
			H::Style             style;
			std::array<Item*, 2> cards{};
			bool                 shown = false;
			int                  place = 0;       // tournament: 1 = winner
		};
		enum class Phase { kNone, kWaiting, kBusy, kYourTurn, kBroke, kTourneyOver };
		struct Game
		{
			int               table = -1;
			int               deckId = 0;          // 0.1.30e: the table's deck (decks.h)
			bool              tourney = false;
			int               buyIn = 0;
			H::Table          t{ kSeats };
			std::array<P, kSeats> ps{};
			int               me = 0;
			Phase             phase = Phase::kNone;
			std::size_t       ev = 0;              // events of this hand already shown
			std::function<void()> next;
			double            nextAt = 0, waitStart = 0, lastJoin = 0;
			int               raiseTo = 0;
			float             top = 0;
			RE::NiPoint2      c, away, right;
			RE::NiPoint3      dealer;
			Item*             deck = nullptr;
			std::vector<Item*> board, coins;
			int               net = 0;             // cash: gold won (+) / lost (-) this visit
			int               pool = 0, level = 0, handsAtLevel = 0, started = 0;   // tournament
			bool              begun = false;       // tournament: the first hand was dealt (nobody joins after that)
			bool              mtt = false;         // 0.1.30f: the Grand Tournament (all Poker Room tables)
			int               startsIn = 0;        // 0.1.43: seconds until the first hand (the panel's countdown)
			std::vector<VT>   vt;                  //   the other tables
			std::vector<std::string> news;         //   what happens at the other tables
			std::string       winner;
			bool              finalTable = false;
			std::string       panel;
			// 0.1.22: his standalone's UI
			std::array<std::string, kSeats> act{};   // each one's last move ("Check", "Raise 60")
			bool              peeking = false;     // your cards stand up toward you until peekUntil
			double            peekUntil = 0;
			int               seenHand = -1;       // you looked at your cards in this hand: the strip shows them
			struct Won { int seat; int amount; };
			std::vector<Won>  won;                 // the winners of the last hand, shown until wonUntil
			double            wonUntil = 0;
			std::array<int, 5> lastBoard{ -1, -1, -1, -1, -1 };
			int               lastBoardN = 0;      // the board of the last hand (the showdown moment shows it)
			int               hands = 0, handsWon = 0, biggest = 0;   // this visit
			bool              uiShown = false;
			double            leaveAskUntil = 0;   // 0.1.22: L once asks, L again within 4 s leaves
			double            turnAt = 0;          // 0.1.30: your turn began (the turn clock)
			bool              turnWarned = false;
		} g;

		// 0.1.30: your record over all visits (saved, record HREC)
		struct Record
		{
			std::int32_t hands = 0, won = 0, biggest = 0;
			std::int64_t net = 0;                 // cash tables, closed visits
			std::int32_t tourneys = 0, cashes = 0, titles = 0, best = 0;   // best: your best place (0 = none yet)
		} g_rec;

		void Later(double a_s, std::function<void()> a_f) { g.next = std::move(a_f); g.nextAt = Now() + a_s; }
		void Snd(std::uint32_t a_local) { PlaySoundAt({ g.c.x, g.c.y, g.top + 10.0f }, a_local); }

		// ---- 0.1.30f: the Grand Tournament's bookkeeping
		bool RoomTable(int i) { return i >= 0 && i < int(L::kTables.size()) && L::kTables[i].kind == "holdem" && L::kTables[i].cell == "CasinoPokerRoom"; }
		int  RoomNo(int a_table)   // 1..6: the table's number in the Poker Room
		{
			int n = 1;
			for (int i = 0; i < a_table && i < int(L::kTables.size()); ++i) n += RoomTable(i);
			return n;
		}
		int OurLeft()
		{
			int n = 0;
			for (auto& s : g.t.seats) n += s.person >= 0 && s.stack > 0;
			return n;
		}
		int Left()
		{
			int n = OurLeft();
			for (auto& v : g.vt) for (auto& p : v.ps) n += p.stack > 0;
			return n;
		}
		void News(const std::string& a_text)
		{
			g.news.push_back(a_text);
			if (g.news.size() > 6) g.news.erase(g.news.begin());
			logger::info("holdem: tournament: {}", a_text);
		}
		std::string Ord(int n)
		{
			const int t = n % 100, u = n % 10;
			return std::to_string(n) + ((t >= 11 && t <= 13) ? "th" : u == 1 ? "st" : u == 2 ? "nd" : u == 3 ? "rd" : "th");
		}
		// the prize of a place: up to 2 players all to the winner; up to 5: 70/30; up to 12: 50/30/20; more: 45/27/18/10
		std::vector<int> PrizeShares()
		{
			if (g.started <= 2) return { 100 };
			if (g.started <= 5) return { 70, 30 };
			if (g.started <= 12) return { 50, 30, 20 };
			return { 45, 27, 18, 10 };
		}
		// 0.1.30f: the Grand Tournament's buy-in (1000) is more than most guests carry: a guest with at least
		// HoldemTourneyGuestShare (a quarter) of it pays what he has up to the buy-in, the house adds the rest to the pool
		int GuestNeed() { return g.mtt ? (std::max)(1, int(float(g.buyIn) * std::clamp(IniSetting("HoldemTourneyGuestShare", 0.25f), 0.0f, 1.0f))) : g.buyIn; }
		bool GuestPays(int a_guest)
		{
			int& purse = seats::Purse(a_guest);
			if (purse < GuestNeed()) return false;
			purse -= (std::min)(purse, g.buyIn);
			return true;
		}
		// 0.1.43: a tournament waits for its players (the countdown; 1.00: no Start now - it waits, or starts when every seat is taken)
		bool Gathering() { return g.tourney && !g.begun && g.phase == Phase::kWaiting; }
		int PrizeFor(int a_place)
		{
			const auto sh = PrizeShares();
			if (a_place < 1 || a_place > int(sh.size())) return 0;
			if (a_place > 1) return g.pool * sh[a_place - 1] / 100;
			int rest = g.pool;
			for (std::size_t k = 1; k < sh.size(); ++k) rest -= g.pool * sh[k] / 100;
			return rest;
		}

		// ---- places on the table
		RE::NiPoint2 Dir(int i)   // from the middle towards seat i's chair (unit)
		{
			const auto& s = L::kTables[g.table].seats[g.ps[i].chair];
			const float dx = s.x - g.c.x, dy = s.y - g.c.y, len = std::sqrt(dx * dx + dy * dy);
			return { dx / len, dy / len };
		}
		RE::NiPoint3 HoleSpot(int i, int k)
		{
			const auto  d = Dir(i);
			const auto& s = L::kTables[g.table].seats[g.ps[i].chair];
			const float dist = (std::min)(std::hypot(s.x - g.c.x, s.y - g.c.y) * 0.42f, 48.0f);
			const RE::NiPoint2 side{ -d.y, d.x };
			const float o = (k == 0 ? -4.2f : 4.2f);
			return { g.c.x + d.x * dist + side.x * o, g.c.y + d.y * dist + side.y * o, g.top + 0.02f + 0.1f * k };
		}
		RE::NiPoint3 BoardSpot(int k) { const float o = (float(k) - 2.0f) * 8.2f; return { g.c.x + g.right.x * o, g.c.y + g.right.y * o, g.top + 0.02f }; }
		RE::NiPoint3 DeckSpot() { return { g.c.x + (g.dealer.x - g.c.x) * 0.45f + g.right.x * 14.0f, g.c.y + (g.dealer.y - g.c.y) * 0.45f + g.right.y * 14.0f, g.top + 0.02f }; }
		RE::NiPoint3 PotSpot(int n) { const int p = n % 3; return { g.c.x + (g.dealer.x - g.c.x) * 0.22f + g.right.x * (float(p) - 1.0f) * 3.2f, g.c.y + (g.dealer.y - g.c.y) * 0.22f + g.right.y * (float(p) - 1.0f) * 3.2f, g.top + 0.05f + 0.3f * float(n / 3) }; }

		// ---- the panel
		std::string JsonText(std::string_view a_s)
		{
			std::string out = "\"";
			for (const char ch : a_s) { if (ch == '"' || ch == '\\') out += '\\'; if (ch != '\n' && ch != '\r') out += ch; }
			return out + "\"";
		}
		// 0.1.22: the state for his Hold'em page (window.cdh.state): the same fields his standalone sends
		std::string Js(std::string_view a_s) { return JsonText(a_s); }
		bool YourCardsUp()   // your cards lie face up for all (all in, the showdown)
		{
			return g.ps[g.me].shown;
		}
		// 0.1.41 (his wish): your two cards stand up toward you, face up, the whole hand - no look key, no click
		bool CardsAlways() { return IniSetting("HoldemCardsAlwaysUp", 1.0f) > 0.5f; }
		std::string StateJson()
		{
			const auto& t = g.t;
			const bool  running = t.HandRunning();
			const double now = Now();
			const bool  winNow = !g.won.empty() && now < g.wonUntil;
			const auto& me = t.seats[g.me];
			const bool  meIn = me.person >= 0;
			std::string j = std::format("{{\"gold\":{}", PlayerGold());
			j += ",\"mode\":" + Js(g.phase == Phase::kBroke ? "broke" : "play");
			j += std::format(",\"stakes\":{{\"name\":{},\"sb\":{},\"bb\":{}}}", Js(g.tourney ? std::format("Level {}", g.level + 1) : std::format("{} gold table", g.buyIn)), t.smallBlind, t.bigBlind);
			j += std::format(",\"hand\":{},\"pot\":{},\"street\":{}", running ? "true" : "false", running ? t.Pot() : 0,
				Js(!running ? "" : t.street == H::kPreflop ? "Before the flop" : t.street == H::kFlop ? "Flop" : t.street == H::kTurn ? "Turn" : "River"));
			// the players
			j += ",\"players\":[";
			bool first = true;
			for (int i = 0; i < kSeats; ++i) {
				const auto& sk = t.seats[i];
				const auto& p = g.ps[i];
				if (sk.person < 0) continue;
				const bool  inHand = running && sk.inHand;
				const char* state = !inHand ? "out" : sk.folded ? "folded" : sk.allIn ? "allin" : "in";
				j += std::format("{}{{\"name\":{},\"you\":{},\"chips\":{},\"bet\":{},\"state\":{},\"dealer\":{},\"turn\":{},\"act\":{}", first ? "" : ",",
					Js(p.you ? "You" : p.name), p.you ? "true" : "false", sk.stack, inHand ? sk.bet : 0, Js(state),
					t.button == i ? "true" : "false", running && t.toAct == i ? "true" : "false", Js(inHand ? g.act[i] : std::string()));
				if (!p.you && p.shown && sk.hole[0] >= 0) j += ",\"cards\":[" + Js(CardFile(sk.hole[0])) + "," + Js(CardFile(sk.hole[1])) + "]";
				j += "}";
				first = false;
			}
			j += "]";
			// what to do now, and the keys for it
			std::string hint;
			std::vector<std::pair<std::string, std::string>> prompts;
			const bool turn = g.phase == Phase::kYourTurn;
			if (turn) {
				const auto L2 = t.GetLegal(g.me);
				hint = L2.canCheck ? std::string("Your turn.") : std::format("Your turn: {} to call.", L2.toCall);
				prompts.push_back({ "1", "Fold" });
				prompts.push_back({ "2", L2.canCheck ? std::string("Check") : std::format("Call {}", L2.toCall) });
				if (L2.canRaise) {
					prompts.push_back({ "3", std::format("{} {}", t.currentBet ? "Raise to" : "Bet", g.raiseTo) });
					prompts.push_back({ "Up|Down", "more / less" });
				}
				prompts.push_back({ "4", std::format("All in {}", me.stack + me.bet) });
			} else if (g.phase == Phase::kBroke) {
				hint = PlayerGold() >= g.buyIn ? "Out of chips. Buy in again, or stand up to leave." : std::format("Out of chips, and this table needs {} gold. Stand up to leave.", g.buyIn);
				if (PlayerGold() >= g.buyIn) prompts.push_back({ casino::house::Main(), std::format("Buy in ({} gold)", g.buyIn) });
				else prompts.push_back({ casino::house::Main(), "Leave the table" });   // 1.07b
			} else if (g.phase == Phase::kTourneyOver) {
				hint = "The tournament is over.";
				prompts.push_back({ casino::house::Main(), std::format("A new tournament ({} gold)", g.buyIn) });
			} else if (g.phase == Phase::kWaiting) {
				hint = g.tourney ? "Waiting for the players of the tournament..." : "Waiting for players to sit down...";
			} else if (running && meIn && me.inHand && !me.folded) {
				hint = "Wait for your turn.";
			} else {
				hint = running ? "Wait for the next hand." : "The next hand comes soon.";
			}
			if (running && meIn && me.inHand && !me.folded && !YourCardsUp() && !CardsAlways())
				prompts.push_back({ "E|R", g.peeking ? "Cards down" : "Look at the cards" });
			const bool asking = Now() < g.leaveAskUntil;
			if (asking) {
				hint = std::format("Leave the table? Press {} again.", casino::house::Name("leave"));
				prompts.insert(prompts.begin(), { "L", "Leave the table" });
			} else
				prompts.push_back({ "L", "Leave" });
			if (BarOn()) prompts.clear();   // 0.1.34: the action bar shows the moves (and their keys)
			j += ",\"hint\":" + Js(hint);
			j += std::format(",\"pad\":false,\"turn\":{},\"hot\":{}", turn ? "true" : "false", asking ? "true" : "false");
			j += ",\"prompts\":[";
			for (std::size_t i = 0; i < prompts.size(); ++i) j += std::format("{}{{\"k\":{},\"t\":{}}}", i ? "," : "", Js(prompts[i].first), Js(prompts[i].second));
			j += "]";
			// the board (the showdown moment keeps the last hand's board)
			{   // 0.1.30e: the table's deck - its own card pictures (cards/<deck>/..., his page falls back to the classic ones)
				static constexpr const char* kDir[casino::decks::kDecks] = { "classic", "heroes", "civilwar", "dawnguard", "dibella", "guilds", "standard" };
				j += ",\"deck\":" + Js(kDir[std::clamp(g.deckId, 0, casino::decks::kDecks - 1)]) + ",\"board\":[";
			}
			const int  boardN = running ? t.boardN : winNow ? g.lastBoardN : 0;
			const int* board = running ? t.board : g.lastBoard.data();
			for (int i = 0; i < boardN; ++i) j += (i ? "," : "") + Js(CardFile(board[i]));
			j += "]";
			// the others' hands turned up (all in, the showdown)
			if (winNow || (running && t.runout)) {
				std::string list;
				for (int i = 0; i < kSeats; ++i) {
					const auto& sk = t.seats[i];
					const auto& p = g.ps[i];
					if (p.you || !p.shown || sk.hole[0] < 0) continue;
					int  cards[7]{ sk.hole[0], sk.hole[1] }, n = 2;
					bool used[7]{};
					for (int k = 0; k < boardN && n < 7; ++k) cards[n++] = board[k];
					bool won = false;
					if (winNow) for (const auto& w : g.won) won = won || w.seat == i;
					list += std::format("{}{{\"n\":{},\"cards\":[{},{}],\"hand\":{},\"won\":{}}}", list.empty() ? "" : ",", Js(p.name), Js(CardFile(sk.hole[0])),
						Js(CardFile(sk.hole[1])), Js(DescribeHand(cards, n, used)), won ? "true" : "false");
				}
				if (!list.empty()) j += ",\"shown\":[" + list + "]";
			}
			if (winNow) {   // who won, with what
				const auto& w = g.won.front();
				std::string names = g.ps[w.seat].you ? "You" : g.ps[w.seat].name;
				int         total = 0;
				for (const auto& x : g.won) {
					total += x.amount;
					const std::string nm = g.ps[x.seat].you ? "You" : g.ps[x.seat].name;
					if (names.find(nm) == std::string::npos) names += " and " + nm;
				}
				j += std::format(",\"showdown\":{{\"name\":{},\"you\":{},\"amount\":{}", Js(names), g.ps[w.seat].you ? "true" : "false", total);
				const auto& sk = t.seats[w.seat];
				if ((g.ps[w.seat].shown || g.ps[w.seat].you) && sk.hole[0] >= 0 && boardN >= 3) {
					int  cards[7]{ sk.hole[0], sk.hole[1] }, n = 2;
					bool used[7]{};
					for (int k = 0; k < boardN && n < 7; ++k) cards[n++] = board[k];
					j += ",\"hand\":" + Js(DescribeHand(cards, n, used));
					j += ",\"cards\":[" + Js(CardFile(cards[0])) + "," + Js(CardFile(cards[1])) + "],\"used\":[";
					for (int k = 0; k < n; ++k) j += std::format("{}{}", k ? "," : "", used[k] ? 1 : 0);
					j += "]";
				}
				j += "}";
			}
			j += ",\"log\":[";
			for (std::size_t i = 0; i < g_log.size(); ++i) j += (i ? "," : "") + Js(g_log[i]);
			j += "],\"result\":\"\"";
			// your chips, and your cards once you have looked at them (you remember them)
			j += std::format(",\"chips\":{}", meIn ? me.stack : 0);
			j += std::format(",\"net\":{}", g.tourney ? 0 : g.net + (meIn ? me.stack : 0));
			if (running && meIn && me.inHand && !me.folded && (g.seenHand == t.handNo || YourCardsUp()) && me.hole[0] >= 0) {
				int cards[7]{ me.hole[0], me.hole[1] }, n = 2;
				for (int k = 0; k < t.boardN && n < 7; ++k) cards[n++] = t.board[k];
				bool used[7]{};
				std::string hand = DescribeHand(cards, n, used);
				if (n >= 5 && n <= 6) {   // 0.1.42 (his pick): after the flop and the turn - a draw to a flush / a straight
					int best = H::kHighCard;
					for (int a = 0; a < n; ++a) for (int b2 = a + 1; b2 < n; ++b2) for (int c = b2 + 1; c < n; ++c) for (int d2 = c + 1; d2 < n; ++d2) for (int e2 = d2 + 1; e2 < n; ++e2) {
						const int five[5]{ cards[a], cards[b2], cards[c], cards[d2], cards[e2] };
						best = (std::max)(best, H::CategoryOf(H::Evaluate(five, 5)));
					}
					int suits[4]{};
					bool rk[15]{};
					for (int k = 0; k < n; ++k) { ++suits[H::SuitOf(cards[k])]; rk[H::RankOf(cards[k]) + 2] = true; }   // (0..12 -> 2..14)
					if (rk[14]) rk[1] = true;   // (an ace is low too)
					bool flushDraw = false, straightDraw = false;
					for (int su = 0; su < 4; ++su) flushDraw |= suits[su] == 4;
					for (int lo = 1; lo + 4 <= 14; ++lo) { int c = 0; for (int r = lo; r <= lo + 4; ++r) c += rk[r] ? 1 : 0; straightDraw |= c == 4; }
					const bool fd = flushDraw && best < H::kFlush, sd = straightDraw && best < H::kStraight;
					if (fd || sd) hand += fd && sd ? " - flush and straight draw" : fd ? " - flush draw" : " - straight draw";
				}
				j += ",\"yourHand\":" + Js(hand);
				j += ",\"mine\":[" + Js(CardFile(cards[0])) + "," + Js(CardFile(cards[1])) + "],\"used\":[";
				for (int k = 0; k < n; ++k) j += std::format("{}{}", k ? "," : "", used[k] ? 1 : 0);
				j += "]";
			}
			// the tournament box (0.1.30f: the Grand Tournament - all Poker Room tables)
			if (g.tourney) {
				struct St { std::string name; bool you; int chips; int table; };
				std::vector<St> order;
				int             total = 0;
				for (int i = 0; i < kSeats; ++i) {
					if (t.seats[i].person >= 0 || g.ps[i].place > 0) ++total;
					if (t.seats[i].person >= 0 && t.seats[i].stack > 0) order.push_back({ g.ps[i].you ? "You" : g.ps[i].name, g.ps[i].you, t.seats[i].stack, RoomNo(g.table) });
				}
				for (auto& v : g.vt)
					for (auto& p : v.ps) if (p.stack > 0) order.push_back({ p.name, false, p.stack, RoomNo(v.table) });
				if (!g.begun)   // gathering: those on their way to the other tables count too
					for (int i = 0; i < int(L::kTables.size()); ++i)
						if (g.mtt && i != g.table && RoomTable(i)) total += int(seats::Assigned(i).size());
				std::sort(order.begin(), order.end(), [](const St& a, const St& b) { return a.chips > b.chips; });
				const char* stage = g.phase == Phase::kTourneyOver ? "done" : g.begun ? "playing" : "gathering";
				const int   myPlace = g.ps[g.me].place;
				std::string day = "Grand Tournament";
				if (auto* cal = RE::Calendar::GetSingleton(); cal && IniSetting("HoldemTourneyAnyDay", 0.0f) < 0.5f) {
					static constexpr const char* kDay[7] = { "Sundas", "Morndas", "Tirdas", "Middas", "Turdas", "Fredas", "Loredas" };
					day = std::string(kDay[std::clamp(int(cal->GetDayOfWeek()), 0, 6)]) + " Grand Tournament";
				}
				j += std::format(",\"tourney\":{{\"name\":{},\"stage\":{},\"total\":{},\"left\":{},\"level\":{},\"sb\":{},\"bb\":{},\"buyIn\":{},\"nextIn\":{}",
					Js(day), Js(stage), (std::max)(total, g.started), int(order.size()), g.level + 1, t.smallBlind, t.bigBlind, g.buyIn, (std::max)(1, kHandsPerLevel - g.handsAtLevel + 1));
				j += ",\"standings\":[";
				for (std::size_t k = 0; k < order.size(); ++k)
					j += std::format("{}{{\"name\":{},\"you\":{},\"chips\":{},\"table\":{}}}", k ? "," : "", Js(order[k].name), order[k].you ? "true" : "false", order[k].chips, order[k].table);
				j += "],\"prizes\":[";
				{
					const int n = int(PrizeShares().size());
					for (int k = 1; k <= n; ++k) j += std::format("{}{}", k > 1 ? "," : "", PrizeFor(k));
				}
				j += "],\"news\":[";
				for (std::size_t k = 0; k < g.news.size(); ++k) j += (k ? "," : "") + Js(g.news[k]);
				j += std::format("],\"winner\":{},\"place\":{},\"prize\":{}", Js(g.winner), myPlace, PrizeFor(myPlace));
				j += std::format(",\"startsIn\":{}", std::string_view(stage) == "gathering" ? g.startsIn : 0);   // 0.1.43: the countdown
				j += ",\"hint\":" + Js(std::string_view(stage) == "gathering" ? std::format("{} gold buy-in, {} chips each. All the Poker Room tables play; the best share the prize pool. Starts in {} s.", g.buyIn, kStartChips, g.startsIn) : std::string());
				j += "}";
			}
			// 0.1.30: the record over all your visits (this visit's cash net counts in at once)
			const std::int64_t recNet = g_rec.net + (g.tourney ? 0 : g.net + (meIn ? me.stack : 0));
			j += std::format(",\"record\":{{\"hands\":{},\"won\":{},\"biggest\":{},\"tourneys\":{},\"cashes\":{},\"titles\":{},\"best\":{},\"net\":{}}}",
				g_rec.hands, g_rec.won, g_rec.biggest, g_rec.tourneys, g_rec.cashes, g_rec.titles, g_rec.best, recNet);
			return j + "}";
		}
		void UpdatePanel()
		{
			const std::string json = StateJson();
			if (json == g.panel) return;
			g.panel = json;
			g.uiShown = true;
			PokerUi(json);
		}

		// 0.1.34 (his wish: one UI for the card games): the action bar - Fold, Check / Call, Raise (a slider: one big blind a
		// step, at the top "All in"), your two cards (a click looks at them), Look (R), Leave (L; asks once more)
		int g_barTurn = 0;   // a new number for each of your turns (the bar's raise starts at the minimum again)
		void UpdateBar()
		{
			if (!BarAvailable()) return;
			const auto& t = g.t;
			const auto& me = t.seats[g.me];
			const bool  running = t.HandRunning();
			const bool  inHand = running && me.person >= 0 && me.inHand && !me.folded && me.hole[0] >= 0;
			const bool  turn = g.phase == Phase::kYourTurn;
			std::string items, btns, hint;
			auto btn = [&btns](std::string_view a_id, const std::string& a_text, std::string_view a_key, bool a_on, const std::string& a_extra = {}) {
				btns += std::format("{}{{\"id\":{},\"t\":{},\"k\":{},\"on\":{}{}}}", btns.empty() ? "" : ",", Js(a_id), Js(a_text), Js(a_key), a_on ? "true" : "false", a_extra);
			};
			if (inHand) {   // your cards: their faces once you have looked (or they lie up for all), else their backs
				static constexpr const char* kDir[casino::decks::kDecks] = { "classic", "heroes", "civilwar", "dawnguard", "dibella", "guilds", "standard" };
				const std::string dir = kDir[std::clamp(g.deckId, 0, casino::decks::kDecks - 1)];
				const bool        show = g.peeking || g.seenHand == t.handNo || YourCardsUp();
				for (int k = 0; k < 2; ++k) {
					const std::string f = show ? CardFile(me.hole[k]) : std::string("back");
					const std::string classic = "holdem/cards/" + f + ".png";
					const std::string src = dir == "classic" || f == "back" ? classic : "holdem/cards/" + dir + "/" + f + ".png";
					items += std::format("{}{{\"kind\":\"card\",\"id\":\"look:{}\",\"nofocus\":true,\"src\":{},\"fb\":{},\"tip\":{}}}", k ? "," : "", k, Js(src), Js(classic),
						Js(show ? "Your card" : "Right mouse button: look at your cards"));
				}
			}
			if (g.phase == Phase::kBroke && !g.tourney) {
				hint = PlayerGold() >= g.buyIn ? "Out of chips." : std::format("Out of chips (this table needs {} gold).", g.buyIn);
				btn("buyin", std::format("Buy in ({} gold)", g.buyIn), casino::house::Main(), PlayerGold() >= g.buyIn);
			} else if (g.phase == Phase::kTourneyOver) {
				hint = "The tournament is over.";
				btn("newtourney", std::format("A new tournament ({} gold)", g.buyIn), casino::house::Main(), true);
			} else {
				const auto L2 = turn ? t.GetLegal(g.me) : H::Legal{};
				hint = turn ? (L2.canCheck ? std::string("Your turn.") : std::format("Your turn: {} to call.", L2.toCall))
				            : g.phase == Phase::kWaiting ? (Gathering() ? std::format("The players gather: the tournament starts in {} s.", g.startsIn) : std::string(g.tourney ? "Waiting for the players..." : "Waiting for players..."))
				            : inHand ? std::string("Wait for your turn.") : std::string("Wait for the next hand.");
				btn("fold", "Fold", "1", turn);
				btn("call", turn ? (L2.canCheck ? std::string("Check") : std::format("Call {}", L2.toCall)) : std::string("Check / Call"), "2", turn);
				if (turn && L2.canRaise)
					btn("raise", t.currentBet ? "Raise to" : "Bet", "3", true,
						std::format(",\"raise\":{{\"min\":{},\"max\":{},\"step\":{},\"val\":{},\"all\":\"All in\"}}", L2.minTo, L2.maxTo, (std::max)(1, t.bigBlind),
							std::clamp(g.raiseTo, L2.minTo, L2.maxTo)));
				else
					btn("raise", "Raise", "3", false);
			}
			// 0.1.35 (his wish): no Look / Leave buttons - look at your cards and press E or click (or R); L twice leaves
			const std::string lv = casino::house::Name("leave") + " twice: leave";   // 0.1.36c
			const std::string tip = inHand && !YourCardsUp() && !CardsAlways() ? (g.peeking ? "Right mouse button: turn your cards down.   " + lv :
			                                                                "Right mouse button (or look at your cards + E): see your cards.   " + lv)
			                                                 : lv;
			{   // 0.1.34c: look at your cards and press E / click: you look at them
				std::vector<std::pair<std::string, RE::NiPoint3>> tg;
				if (inHand && !CardsAlways()) for (int k = 0; k < 2; ++k) tg.push_back({ std::format("look:{}", k), HoleSpot(g.me, k) });
				BarTargets(std::move(tg));
			}
			const int turnNo = g_barTurn + (g.phase == Phase::kBroke ? 100000 : g.phase == Phase::kTourneyOver ? 200000 : 0);
			// 1.00: nothing is chosen before your turn (the Start now button is gone)
			Bar(std::format("{{\"game\":\"Texas Hold'em\",\"hint\":{},\"tip\":{},\"turn\":{},\"turnNo\":{},{},\"items\":[{}],\"buttons\":[{}]}}",
				    Js(hint), Js(tip), turn ? "true" : "false", turnNo, "\"nofocus\":true", items, btns),
				turn || g.phase == Phase::kBroke || g.phase == Phase::kTourneyOver, turnNo);
		}

		// 0.1.22: R - your two cards stand up toward you (his standalone), and lie down again after HoldemPeekSeconds
		void Peek()
		{
			const auto& me = g.t.seats[g.me];
			if (!g.t.HandRunning() || me.person < 0 || !me.inHand || me.folded || YourCardsUp()) return;
			if (CardsAlways() && g.peeking) return;   // 0.1.41: they stay up
			auto& cards = g.ps[g.me].cards;
			if (!cards[0] && !cards[1]) return;
			if (g.peeking) { g.peekUntil = 0; return; }   // a second R: down at once
			const float stand = std::clamp(IniSetting("HoldemPeekStand", 40.0f), 0.0f, 90.0f) * kPi / 180.0f;
			for (auto* c : cards) {
				if (!c) continue;
				if (stand > 0.0f) { Move(c, c->to, 0.45, 0.8f, 0.0f); c->standTo = stand; }
				else Move(c, c->to, 0.4, 1.5f, 0.0f);
			}
			g.peeking = true;
			g.seenHand = g.t.handNo;
			g.peekUntil = CardsAlways() ? 1e300 : Now() + std::clamp(IniSetting("HoldemPeekSeconds", 3.0f), 1.0f, 30.0f);
			Snd(L::kBase_SND_CARD_DEAL);
		}
		void CheckPeek()
		{
			if (!g.peeking || Now() < g.peekUntil) return;
			g.peeking = false;
			if (YourCardsUp()) return;
			for (auto* c : g.ps[g.me].cards)
				if (c && !c->vanish) { Move(c, c->to, 0.4, 0.5f, kPi); c->standTo = 0.0f; }
		}

		// ---- who plays
		const H::Style& StyleFor(int a_guest)
		{
			static const std::array<H::Style, 6> styles{ H::StyleCareful(), H::StyleLoose(), H::StyleBluffer(), H::StyleStation(), H::StyleShark(), H::StyleManiac() };
			return styles[std::size_t(a_guest < 0 ? 0 : a_guest) % styles.size()];
		}
		int Others()
		{
			int n = 0;
			for (int i = 0; i < kSeats; ++i) n += i != g.me && g.t.seats[i].person >= 0;
			return n;
		}
		// a guest takes engine seat i (his chair stays) with these chips
		void EnterAt(int i, int a_guest, RE::Actor* a_actor, int a_chips)
		{
			auto& p = g.ps[i];
			p.actor = a_actor ? a_actor->GetHandle() : RE::ActorHandle{};
			p.guest = a_guest;
			p.name = a_actor ? std::string(a_actor->GetDisplayFullName()) : std::string("A guest");
			p.style = StyleFor(a_guest);
			p.shown = false;
			p.place = 0;
			g.t.seats[i].person = i;
			g.t.seats[i].stack = a_chips;
		}
		// guests who sit at the table now take the empty places (tournament: only before the first hand)
		void JoinGuests()
		{
			if (g.tourney && g.begun) return;
			for (int i = 0; i < kSeats; ++i) {
				if (i == g.me || g.t.seats[i].person >= 0) continue;
				auto* a = seats::GuestAt(g.table, g.ps[i].chair);
				if (!a) continue;
				const int gi = seats::GuestIndex(a);
				if (gi < 0 || !GuestPays(gi)) continue;
				EnterAt(i, gi, a, g.tourney ? kStartChips : g.buyIn);
				if (g.tourney) g.pool += g.buyIn;
				Say(std::format("{} sits down and buys in.", g.ps[i].name));
				logger::info("holdem: {} joins (purse now {})", g.ps[i].name, seats::Purse(gi));
			}
		}
		void GuestLeaves(int i, bool a_cashOut)
		{
			auto& s = g.t.seats[i];
			auto& p = g.ps[i];
			if (s.person < 0 || p.you) return;
			if (a_cashOut && p.guest >= 0) seats::Purse(p.guest) += s.stack;
			s.person = -1;
			s.stack = 0;
			seats::SendAway(g.table, p.chair);
		}

		void ClearHand()
		{
			for (auto& p : g.ps) { for (auto*& c : p.cards) { Delete(c); c = nullptr; } p.shown = false; }
			for (auto* b : g.board) Delete(b);
			for (auto* c : g.coins) Delete(c);
			g.board.clear();
			g.coins.clear();
			std::erase_if(g_items, [](const std::unique_ptr<Item>& a_it) { return !Ref(a_it->ref); });
		}

		void Process();
		void StartHand();

		// 0.1.30f (Spec 6.3, the events board; his wish 2026-12-07: many tables): on HoldemTourneyDay every Poker Room
		// Hold'em table plays the Grand Tournament
		bool TourneyToday(int a_table)
		{
			if (IniSetting("HoldemTourney", 1.0f) < 0.5f || !RoomTable(a_table)) return false;
			if (IniSetting("HoldemTourneyAnyDay", 0.0f) > 0.5f) return true;
			auto* cal = RE::Calendar::GetSingleton();
			return cal && int(cal->GetDayOfWeek()) == int(IniSetting("HoldemTourneyDay", 6.0f));
		}

		// ---- 0.1.30f: the other tables of the Grand Tournament
		void VPrize(VP& a_p, int a_table, int a_place, bool a_leave)
		{
			const int prize = PrizeFor(a_place);
			if (prize) seats::Purse(a_p.guest) += prize;
			if (a_place == 1) g.winner = a_p.name;
			if (a_place <= 10 || prize) News(std::format("Table {}: {} {} {} place{}.", RoomNo(a_table), a_p.name, a_leave ? "is out in" : "finishes", Ord(a_place), prize ? std::format(" ({} gold)", prize) : ""));
			if (a_leave)
				for (auto [seat, gi] : seats::Assigned(a_table))
					if (gi == a_p.guest) { seats::SendAway(a_table, seat); break; }
			a_p.stack = 0;
		}
		// one hand at a table nobody watches: the blinds, a few calls, sometimes two players all in
		void SimHand(VT& v)
		{
			const int n = int(v.ps.size());
			if (n < 2) return;
			int sb = 0, bb = 0;
			BlindsForLevel(g.level, sb, bb);
			v.button = (v.button + 1) % n;
			auto pay = [](VP& p, int a_amount) { const int x = (std::min)(a_amount, p.stack); p.stack -= x; return x; };
			const double allIn = (std::min)(0.45, 0.12 + 0.03 * g.level);
			if (g_rng.unit() < allIn) {
				const int x = int(g_rng.below(std::uint32_t(n)));
				int       y = int(g_rng.below(std::uint32_t(n - 1)));
				if (y >= x) ++y;
				const int    amount = (std::min)(v.ps[x].stack, v.ps[y].stack);
				const double px = std::clamp(0.5 + double(v.ps[x].skill - v.ps[y].skill) * 0.3, 0.2, 0.8);
				const int    w = g_rng.unit() < px ? x : y, l = w == x ? y : x;
				v.ps[w].stack += amount;
				v.ps[l].stack -= amount;
				return;
			}
			const int        a = (v.button + 1) % n, b = (v.button + 2) % n;
			int              pot = pay(v.ps[a], sb) + pay(v.ps[b], bb);
			std::vector<int> in{ a };
			if (b != a) in.push_back(b);
			for (int k = int(g_rng.below(3)); k > 0; --k) {
				const int c = int(g_rng.below(std::uint32_t(n)));
				if (std::find(in.begin(), in.end(), c) == in.end()) in.push_back(c);
			}
			for (int c : in) pot += pay(v.ps[c], bb * int(1 + g_rng.below(4)));
			double sum = 0;
			for (int c : in) sum += 0.5 + v.ps[c].skill;
			double r = g_rng.unit() * sum;
			int    w = in.back();
			for (int c : in) { r -= 0.5 + v.ps[c].skill; if (r <= 0) { w = c; break; } }
			v.ps[w].stack += pot;
		}
		int FreeChairHere()   // an engine seat at your table with nobody in it
		{
			for (int i = 0; i < kSeats; ++i) if (i != g.me && g.ps[i].chair >= 0 && g.t.seats[i].person < 0) return i;
			return -1;
		}
		bool ToYourTable(const VP& a_p, int a_from)
		{
			const int i = FreeChairHere();
			if (i < 0) return false;
			seats::MoveGuest(a_p.guest, g.table, g.ps[i].chair);
			EnterAt(i, a_p.guest, seats::GuestActorOf(a_p.guest), a_p.stack);
			Say(std::format("{} comes over from table {} with {} chips.", g.ps[i].name, RoomNo(a_from), a_p.stack));
			return true;
		}
		// tables break up when the players left fit at fewer tables; the tables are kept even (within one player).
		// Your table never breaks: in the end everyone left comes to it.
		void Balance()
		{
			for (;;) {
				std::erase_if(g.vt, [](const VT& v) { return v.ps.empty(); });
				if (g.vt.empty()) break;
				const int need = (Left() + kSeats - 1) / kSeats;
				if (int(g.vt.size()) + 1 <= need) break;
				auto it = std::min_element(g.vt.begin(), g.vt.end(), [](const VT& a, const VT& b) { return a.ps.size() < b.ps.size(); });
				VT   gone = std::move(*it);
				g.vt.erase(it);
				News(std::format("Table {} breaks up.", RoomNo(gone.table)));
				for (auto& p : gone.ps) {
					// to the table with the fewest players (yours counts)
					VT* best = nullptr;
					for (auto& v : g.vt) if (int(v.ps.size()) < kSeats && (!best || v.ps.size() < best->ps.size())) best = &v;
					if ((!best || OurLeft() <= int(best->ps.size())) && ToYourTable(p, gone.table)) continue;
					if (!best) {   // (cannot happen: the tables needed have room)
						for (auto [seat, gi] : seats::Assigned(gone.table)) if (gi == p.guest) seats::SendAway(gone.table, seat);
						continue;
					}
					seats::MoveGuest(p.guest, best->table, -1);
					best->ps.push_back(p);
				}
			}
			// even out: one at a time from the biggest table to the smallest (yours or another)
			for (int guard = 0; guard < 30 && !g.vt.empty(); ++guard) {
				auto most = std::max_element(g.vt.begin(), g.vt.end(), [](const VT& a, const VT& b) { return a.ps.size() < b.ps.size(); });
				auto fewest = std::min_element(g.vt.begin(), g.vt.end(), [](const VT& a, const VT& b) { return a.ps.size() < b.ps.size(); });
				const int bigN = int(most->ps.size());
				if (OurLeft() <= int(fewest->ps.size()) && bigN - OurLeft() >= 2 && FreeChairHere() >= 0) {
					VP p = most->ps.back();
					most->ps.pop_back();
					ToYourTable(p, most->table);
					continue;
				}
				if (bigN - int(fewest->ps.size()) >= 2) {
					VP p = most->ps.back();
					most->ps.pop_back();
					seats::MoveGuest(p.guest, fewest->table, -1);
					fewest->ps.push_back(p);
					continue;
				}
				break;
			}
			if (g.vt.empty() && !g.finalTable && Left() > 1) {
				g.finalTable = true;
				Hud(std::format("The final table: {} players left.", Left()));
			}
		}
		// the guests at the other Poker Room tables pay the buy-in and play (those who cannot pay leave)
		void Enroll()
		{
			g.vt.clear();
			for (int i = 0; i < int(L::kTables.size()); ++i) {
				if (!RoomTable(i)) continue;
				if (i == g.table) {   // yours: those still walking to their chairs come in too
					for (auto [seat, gi] : seats::Assigned(i)) {
						int e = -1;
						for (int k = 0; k < kSeats; ++k) if (k != g.me && g.ps[k].chair == seat) e = k;
						if (e < 0 || g.t.seats[e].person >= 0 || !GuestPays(gi)) continue;
						g.pool += g.buyIn;
						EnterAt(e, gi, seats::GuestActorOf(gi), kStartChips);
					}
					continue;
				}
				VT v;
				v.table = i;
				for (auto [seat, gi] : seats::Assigned(i)) {
					if (!GuestPays(gi)) { seats::SendAway(i, seat); continue; }
					g.pool += g.buyIn;
					auto* a = seats::GuestActorOf(gi);
					v.ps.push_back({ gi, a ? std::string(a->GetDisplayFullName()) : std::string("A guest"), kStartChips, StyleFor(gi).skill });
				}
				if (!v.ps.empty()) g.vt.push_back(std::move(v));
			}
		}
		void LockRoom(bool a_locked)
		{
			for (int i = 0; i < int(L::kTables.size()); ++i) if (RoomTable(i)) seats::LockTable(i, a_locked);
		}

		// ---- showing what the engine did
		void Show(const H::Event& e)
		{
			auto name = [](int i) { return g.ps[i].you ? std::string("You") : g.ps[i].name; };
			const RE::NiPoint3 d = DeckSpot();
			switch (e.kind) {
			case H::evHandStart:
				Snd(L::kBase_SND_CARDS_SHUFFLE);
				g.act.fill("");
				g.won.clear();
				g.wonUntil = 0;
				g.peeking = false;
				if (g.t.seats[g.me].inHand) { ++g.hands; ++g_rec.hands; }
				break;
			case H::evDealHole: {
				auto& p = g.ps[e.seat];
				for (int k = 0; k < 2; ++k) {
					p.cards[k] = Spawn(CardModel(k ? e.b : e.a), true, { d.x, d.y, d.z + 1.5f }, kPi, kS);
					// 0.1.22: yours too come face down (his standalone): R stands them up toward you
					if (p.you && CardsAlways()) {   // 0.1.41: yours land standing, face toward you
						const float stand = std::clamp(IniSetting("HoldemPeekStand", 40.0f), 5.0f, 90.0f) * kPi / 180.0f;
						Move(p.cards[k], HoleSpot(e.seat, k), 0.45, 2.0f * kS, 0.0f, 0.15 * double(k * 5 + e.seat));
						if (p.cards[k]) p.cards[k]->standTo = stand;
					} else
						Move(p.cards[k], HoleSpot(e.seat, k), 0.45, 2.0f * kS, kPi, 0.15 * double(k * 5 + e.seat));
				}
				if (p.you && CardsAlways()) { g.peeking = true; g.seenHand = g.t.handNo; g.peekUntil = 1e300; }   // 0.1.41
				Snd(L::kBase_SND_CARD_DEAL);
				break;
			}
			case H::evBlindSmall: case H::evBlindBig: case H::evCall: case H::evBet: case H::evRaise: {
				g.act[e.seat] = e.kind == H::evBlindSmall ? std::format("Small blind {}", e.amount) : e.kind == H::evBlindBig ? std::format("Big blind {}", e.amount) :
				                e.kind == H::evCall ? std::format("Call {}", e.amount) : e.kind == H::evBet ? std::format("Bet {}{}", e.a, e.b ? " (all in)" : "") :
				                std::format("Raise {}{}", e.a, e.b ? " (all in)" : "");
				// 0.1.37: the guests say their moves (not every time), the croupier asks for the blinds
				if (!g.ps[e.seat].you) {
					if (e.kind == H::evCall) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_CALL, 0.0f, 0.35f); }
					else if ((e.kind == H::evBet || e.kind == H::evRaise) && e.b) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_ALLIN, 0.0f, 0.9f); }
					else if (e.kind == H::evBet || e.kind == H::evRaise) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_RAISE, 0.0f, 0.5f); }
				}
				if (e.kind == H::evBlindBig) casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_HE_BLINDS, 0.0f, 0.25f);
				if (e.kind == H::evCall) Say(std::format("{} {} {}.", name(e.seat), g.ps[e.seat].you ? "call" : "calls", e.amount));
				else if (e.kind == H::evBet) Say(std::format("{} {} {}{}.", name(e.seat), g.ps[e.seat].you ? "bet" : "bets", e.a, e.b ? " (all in)" : ""));
				else if (e.kind == H::evRaise) Say(std::format("{} {} to {}{}.", name(e.seat), g.ps[e.seat].you ? "raise" : "raises", e.a, e.b ? " (all in)" : ""));
				if (int(g.coins.size()) < 18) {
					auto* coin = Spawn(L::kBase_BJ_COIN, false, HoleSpot(e.seat, 0), 0, kS);
					Move(coin, PotSpot(int(g.coins.size())), 0.4, 1.0f);
					g.coins.push_back(coin);
				}
				Snd(L::kBase_SND_CHIPS_BET);
				break;
			}
			case H::evCheck: if (!g.ps[e.seat].you) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_CHECK, 0.0f, 0.3f); } g.act[e.seat] = "Check"; Say(std::format("{} {}.", name(e.seat), g.ps[e.seat].you ? "check" : "checks")); break;
			case H::evFold: {
				g.act[e.seat] = "Fold";
				if (!g.ps[e.seat].you) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_FOLD, 0.0f, 0.4f); }   // 0.1.37
				if (g.ps[e.seat].you) g.peeking = false;
				Say(std::format("{} {}.", name(e.seat), g.ps[e.seat].you ? "fold" : "folds"));
				for (auto*& c : g.ps[e.seat].cards)
					if (c) { c->vanish = true; Move(c, { d.x, d.y, d.z + 0.5f }, 0.5, 1.0f, kPi); c = nullptr; }
				break;
			}
			case H::evBoard: {
				for (int i = 0; i < kSeats; ++i)   // a new street: the moves start again (a fold or all in stays)
					if (g.act[i] != "Fold" && g.act[i].find("all in") == std::string::npos) g.act[i].clear();
				for (int k = int(g.board.size()); k < e.b; ++k) {
					auto* card = Spawn(CardModel(g.t.board[k]), true, { d.x, d.y, d.z + 1.5f }, kPi, kS);
					Move(card, BoardSpot(k), 0.5, 2.0f * kS, 0.0f, 0.25 * double(k - int(g.board.size())));
					g.board.push_back(card);
				}
				Snd(L::kBase_SND_CARD_DEAL);
				Say(e.a == 1 ? "The flop." : e.a == 2 ? "The turn." : "The river.");
				casino::voice::Croupier(g.table, e.a == 1 ? L::kBase_VOICE_CRO_FLOP : e.a == 2 ? L::kBase_VOICE_CRO_TURN : L::kBase_VOICE_CRO_RIVER, 1.5f, 0.6f);   // 0.1.37
				break;
			}
			case H::evRunout: Say("All in: the cards are turned up."); casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_HE_SHOWDOWN, 1.5f); [[fallthrough]];
			case H::evShow: {
				for (int i = 0; i < kSeats; ++i) {
					if (e.kind == H::evShow && i != e.seat) continue;
					const auto& s = g.t.seats[i];
					if (!s.inHand || s.folded) continue;
					g.ps[i].shown = true;
					for (auto* c : g.ps[i].cards) if (c) { Move(c, c->to, 0.5, 0.0f, 0.0f); c->standTo = 0.0f; }
					if (g.ps[i].you) g.peeking = false;
				}
				if (e.kind == H::evShow) Say(std::format("{} {} {}.", name(e.seat), g.ps[e.seat].you ? "have" : "has", CategoryText(e.b)));
				break;
			}
			case H::evWin: {
				const auto& p = g.ps[e.seat];
				const std::string what = std::format("{} {} {} chips{}.", name(e.seat), p.you ? "win" : "wins", e.amount, e.b ? "" : " at the showdown");
				g.won.push_back({ e.seat, e.amount });   // 0.1.22: the showdown moment on the strip
				g.wonUntil = Now() + IniSetting("HoldemShowdownSeconds", 4.5f);
				g.lastBoardN = g.t.boardN;
				for (int k = 0; k < 5; ++k) g.lastBoard[k] = g.t.board[k];
				if (p.you) {
					++g.handsWon;
					g.biggest = (std::max)(g.biggest, e.amount);
					++g_rec.won;   // 0.1.30 (a split pot counts as a win too)
					g_rec.biggest = (std::max)(g_rec.biggest, std::int32_t(e.amount));
					casino::members::Note("holdem_pots");   // 0.1.35: the ledger
					if (e.amount > casino::members::Stat("holdem_biggest")) casino::members::Note("holdem_biggest", e.amount - casino::members::Stat("holdem_biggest"));
				}
				// 0.1.35 (his wish: the hall reacts): a big pot - the people around clap
				if (const int bb = (std::max)(1, g.t.bigBlind); e.amount >= bb * int(IniSetting("CheerPotBigBlinds", 40.0f)))
					casino::crowd::Cheer(HoleSpot(e.seat, 0), e.amount >= bb * 2 * int(IniSetting("CheerPotBigBlinds", 40.0f)) ? 2 : 1);
				if (p.you) { Hud(what); Snd(L::kBase_SND_CHIPS_WIN); } else Say(what);
				// 0.1.37: the pot is pushed over; a guest who takes it says so
				if (!casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_HE_POT, 0.0f, p.you ? 0.7f : 0.3f) && !p.you) { auto a_ = g.ps[e.seat].actor.get(); casino::voice::Say(a_.get(), L::kBase_VOICE_GUEST_HE_WIN, 0.0f, 0.6f); }
				for (auto* c : g.coins) { c->vanish = true; Move(c, HoleSpot(e.seat, 1), 0.6, 1.5f, -1, 0.3); }
				g.coins.clear();
				logger::info("holdem: hand {}: {} wins {}", g.t.handNo, p.name, e.amount);
				break;
			}
			case H::evHandEnd:   // 0.1.30: membership points for the chips you put in (cash tables: chips = gold)
				if (!g.tourney && g.me >= 0 && g.t.seats[g.me].paid > 0) casino::members::AddWagered(g.t.seats[g.me].paid);
				break;
			default: break;
			}
		}

		void YourTurn()
		{
			const auto L2 = g.t.GetLegal(g.me);
			g.raiseTo = L2.minTo;
			++g_barTurn;
			g.phase = Phase::kYourTurn;
			g.turnAt = Now();   // 0.1.30: the turn clock
			g.turnWarned = false;
			Say(L2.canCheck ? "Your turn: check or bet." : std::format("Your turn: {} to call.", L2.toCall));
			logger::info("holdem: your turn (hand {}, {} to call)", g.t.handNo, L2.toCall);   // 0.1.35c
		}
		// 0.1.30 (Hold'em phase 2): the turn clock - HoldemTurnSeconds (0 = off) to act; 10 s before the end a warning,
		// then you check if you can, else you fold. The guests wait no longer than that for you.
		void TurnClock()
		{
			static double lastSeen = 0;
			const double  now = Now(), gap = now - lastSeen;
			lastSeen = now;
			if (g.phase != Phase::kYourTurn) return;
			if (gap > 1.0 && gap < 3600.0) g.turnAt += gap;   // a menu or the pause stops the clock
			const float secs = IniSetting("HoldemTurnSeconds", 45.0f);
			if (secs <= 0.0f) return;
			const double used = now - g.turnAt;
			if (!g.turnWarned && secs > 15.0f && used > secs - 10.0) {
				g.turnWarned = true;
				Hud("The table is waiting: 10 seconds.");
			}
			if (used < secs) return;
			const auto L2 = g.t.GetLegal(g.me);
			Hud(L2.canCheck ? "Time is up: you check." : "Time is up: you fold.");
			logger::info("holdem: turn clock: you {}", L2.canCheck ? "check" : "fold");
			H::Action act;
			act.type = L2.canCheck ? H::kCheck : H::kFold;
			g.phase = Phase::kBusy;
			g.t.Apply(act);
			Process();
		}

		void AfterHand();

		// 0.1.30 (Hold'em phase 2): body language. Now and then a guest who bets, raises or calls gives a little away in the
		// table's log - careless players more often. A sharp player sometimes acts the other way on purpose (a false tell).
		void Tell(int i, const H::Action& a_act)
		{
			if (IniSetting("HoldemTells", 1.0f) < 0.5f || a_act.type == H::kFold || !g.t.HandRunning()) return;
			const auto& p = g.ps[i];
			const auto& s = g.t.seats[i];
			if (p.you || s.hole[0] < 0 || s.hole[1] < 0) return;
			const float chance = IniSetting("HoldemTellChance", 0.10f) + 0.30f * (1.0f - p.style.skill);
			if (g_rng.unit() > chance) return;
			int str = 1;   // 0 weak, 1 fair, 2 strong
			if (g.t.boardN < 3) {
				const float sc = H::PreflopScore(s.hole[0], s.hole[1]);
				str = sc >= 10.0f ? 2 : sc >= 6.0f ? 1 : 0;
			} else if (H::NothingHere(s.hole, g.t)) str = 0;
			else {
				int c[7]{ s.hole[0], s.hole[1] }, n = 2;
				for (int k = 0; k < g.t.boardN && n < 7; ++k) c[n++] = g.t.board[k];
				str = H::CategoryOf(H::Evaluate(c, n)) >= H::kTwoPair ? 2 : 1;
			}
			if (str != 1 && g_rng.unit() < p.style.skill * 0.4) str = 2 - str;   // acting
			static constexpr std::array<std::string_view, 4> kStrong{ " stacks the chips a little too neatly.", " sits up straighter.",
				" can't quite hide a smile.", " goes very still." };
			static constexpr std::array<std::string_view, 4> kWeak{ " glances toward the door.", " rubs the back of the neck.",
				" looks at the pot a moment too long.", " drums on the felt." };
			static constexpr std::array<std::string_view, 3> kFair{ " checks the cards again.", " takes a slow sip.", " shrugs." };
			std::string_view line = str == 2 ? kStrong[g_rng.below(4)] : str == 0 ? kWeak[g_rng.below(4)] : kFair[g_rng.below(3)];
			Say(p.name + std::string(line));
		}

		void Process()
		{
			while (g.ev < g.t.events.size()) Show(g.t.events[g.ev++]);
			if (!g.t.HandRunning()) { g.phase = Phase::kBusy; Later(3.5, AfterHand); return; }
			if (g.t.toAct == g.me) { Later(0.2, YourTurn); g.phase = Phase::kBusy; return; }
			g.phase = Phase::kBusy;
			Later(1.0 + g_rng.unit() * 1.4, [] {
				const int i = g.t.toAct;
				if (i < 0 || i == g.me) { Process(); return; }
				const auto d = H::Decide(g.t, i, g.ps[i].style, g_rng);
				g.t.Apply(d.action);
				Process();
				Tell(i, d.action);   // 0.1.30: after the move shows in the log
			});
		}

		void StartHand()
		{
			ClearHand();
			if (g.tourney) {
				g.begun = true;
				if (++g.handsAtLevel > kHandsPerLevel) { g.handsAtLevel = 1; ++g.level; Hud(std::format("The blinds go up: level {}.", g.level + 1)); }
				BlindsForLevel(g.level, g.t.smallBlind, g.t.bigBlind);
			}
			g.ev = 0;
			if (!g.t.StartHand(g_rng)) { g.phase = Phase::kWaiting; g.waitStart = Now(); return; }
			logger::info("holdem: hand {} (button {}, blinds {}/{})", g.t.handNo, g.t.button, g.t.smallBlind, g.t.bigBlind);
			Process();
		}

		void TourneyPrize(int i, int a_place)
		{
			auto& p = g.ps[i];
			p.place = a_place;
			const int prize = PrizeFor(a_place);
			if (a_place == 1) g.winner = p.you ? "You" : p.name;
			if (p.you) {
				++g_rec.tourneys;   // 0.1.30: the record
				if (prize) ++g_rec.cashes;
				if (a_place == 1) ++g_rec.titles;
				if (g_rec.best == 0 || a_place < g_rec.best) g_rec.best = a_place;
				if (a_place == 1) casino::members::Note("holdem_tourney_wins");   // 0.1.35: the ledger
				if (prize) { GiveGold(prize); casino::members::AddWon(prize, "a Hold'em tournament"); Hud(std::format("You finish {} and win {} gold!", Ord(a_place), prize)); }
				else Hud(std::format("You are out in {} place.", Ord(a_place)));
			} else {
				if (prize && p.guest >= 0) seats::Purse(p.guest) += prize;
				Say(std::format("{} is out in {} place{}.", p.name, Ord(a_place), prize ? std::format(" and wins {} gold", prize) : ""));
			}
			logger::info("holdem: tournament: {} place {}, prize {}", p.name, a_place, prize);
		}
		// the tournament ends with players still in (you went out, or left): their places by their chips
		void PlacesByChips()
		{
			struct R { int chips; int seat; int vt; int vi; };
			std::vector<R> rest;
			for (int i = 0; i < kSeats; ++i) if (g.t.seats[i].person >= 0 && g.t.seats[i].stack > 0) rest.push_back({ g.t.seats[i].stack, i, -1, -1 });
			for (int k = 0; k < int(g.vt.size()); ++k)
				for (int j = 0; j < int(g.vt[k].ps.size()); ++j) if (g.vt[k].ps[j].stack > 0) rest.push_back({ g.vt[k].ps[j].stack, -1, k, j });
			std::sort(rest.begin(), rest.end(), [](const R& a, const R& b) { return a.chips > b.chips; });
			for (int k = 0; k < int(rest.size()); ++k) {
				if (rest[k].seat >= 0) TourneyPrize(rest[k].seat, k + 1);
				else VPrize(g.vt[rest[k].vt].ps[rest[k].vi], g.vt[rest[k].vt].table, k + 1, false);
			}
			g.vt.clear();
		}

		void AfterHand()
		{
			ClearHand();
			if (g.tourney) {
				// 0.1.30f: the other tables play their hands meanwhile
				if (g.mtt) {
					const int sims = std::clamp(int(IniSetting("HoldemTourneySimHands", 2.0f)), 1, 5);
					for (auto& v : g.vt) for (int k = 0; k < sims; ++k) SimHand(v);
				}
				// the ones out of chips this round (here and at the other tables) take the places from the bottom
				struct Out { int vt; int idx; };
				std::vector<Out> out;
				for (int i = 0; i < kSeats; ++i) if (g.t.seats[i].person >= 0 && g.t.seats[i].stack <= 0) out.push_back({ -1, i });
				for (int k = 0; k < int(g.vt.size()); ++k)
					for (int j = 0; j < int(g.vt[k].ps.size()); ++j) if (g.vt[k].ps[j].stack <= 0) out.push_back({ k, j });
				for (int k = int(out.size()) - 1; k > 0; --k) std::swap(out[k], out[g_rng.below(std::uint32_t(k + 1))]);
				int place = Left() + int(out.size());
				for (auto& o : out) {
					if (o.vt < 0) {
						TourneyPrize(o.idx, place);
						if (!g.ps[o.idx].you) GuestLeaves(o.idx, false);
						else g.t.seats[o.idx].person = -1;
					} else VPrize(g.vt[o.vt].ps[o.idx], g.vt[o.vt].table, place, true);
					--place;
				}
				for (auto& v : g.vt) std::erase_if(v.ps, [](const VP& a) { return a.stack <= 0; });
				if (g.t.seats[g.me].person < 0) {   // you are out: the others' places by their chips
					PlacesByChips();
					g.phase = Phase::kTourneyOver;
					LockRoom(false);
					return;
				}
				if (Left() <= 1) {
					TourneyPrize(g.me, 1);
					g.phase = Phase::kTourneyOver;
					LockRoom(false);
					return;
				}
				if (g.mtt) Balance();
				StartHand();
				return;
			}
			for (int i = 0; i < kSeats; ++i)
				if (i != g.me && g.t.seats[i].person >= 0 && g.t.seats[i].stack <= 0) {
					Say(std::format("{} is out of chips and leaves the table.", g.ps[i].name));
					GuestLeaves(i, false);
				}
			if (g.t.seats[g.me].stack <= 0) {
				g.t.seats[g.me].person = -1;
				g.phase = Phase::kBroke;
				Hud("You are out of chips.");
				return;
			}
			JoinGuests();
			if (Others() == 0) {
				seats::Invite(g.table, 2);
				g.phase = Phase::kWaiting;
				g.waitStart = Now();
				return;
			}
			StartHand();
		}

		bool BuyIn()
		{
			if (PlayerGold() < g.buyIn) { Hud(std::format("You need {} gold for this table.", g.buyIn)); return false; }
			GiveGold(-g.buyIn);
			if (g.tourney) casino::members::AddWagered(g.buyIn);   // 0.1.30: a tournament's buy-in counts; at cash tables, what you put in each hand
			g.t.seats[g.me].person = g.me;
			g.t.seats[g.me].stack = g.tourney ? kStartChips : g.buyIn;
			if (g.tourney) g.pool += g.buyIn;
			else g.net -= g.buyIn;
			Snd(L::kBase_SND_CHIPS_BET);
			return true;
		}

		void NewTourney()
		{
			for (int i = 0; i < kSeats; ++i) { g.t.seats[i] = H::Seat{}; g.ps[i].place = 0; }
			g.pool = g.level = g.handsAtLevel = g.started = 0;
			g.begun = g.finalTable = false;
			g.startsIn = int((std::max)(5.0f, IniSetting("HoldemTourneyGather", 60.0f)));
			g.vt.clear();
			g.news.clear();
			g.winner.clear();
			if (!BuyIn()) { g.phase = Phase::kTourneyOver; return; }
			if (g.mtt) {   // 0.1.30f: every Poker Room table fills up for it
				LockRoom(true);
				for (int i = 0; i < int(L::kTables.size()); ++i) if (RoomTable(i)) seats::FillFree(i, GuestNeed());
				Hud(std::format("The Grand Tournament: {} gold buy-in, {} chips each, all the Poker Room tables. The blinds go up every {} hands; tables break up as players go out.",
					g.buyIn, kStartChips, kHandsPerLevel));
			} else {
				Hud(std::format("Tournament: {} gold buy-in, {} chips each. The blinds go up every {} hands; the last two share the prizes.", g.buyIn, kStartChips, kHandsPerLevel));
				seats::Invite(g.table, kSeats - 1);
			}
			g.phase = Phase::kWaiting;
			g.waitStart = Now();
		}
	}

	bool Active() { return g.phase != Phase::kNone; }
	bool GrandTourneyAt(int a_table) { return TourneyToday(a_table); }

	void Begin(int a_table, int a_seat)
	{
		if (Active()) End();
		const auto& tb = L::kTables[a_table];
		auto*       chair = Own<RE::TESObjectREFR>(tb.seats[a_seat].chair);
		if (!chair || !Own<RE::TESObjectACTI>(L::kBjCards[0]) || !Own<RE::TESObjectACTI>(L::kBase_BJ_COIN)) { Hud("The cards are missing (update GoldenSeptim.esp)."); return; }
		// 0.1.30f (his rule 15:43): the Grand Tournament is for HoldemTourneyLevel (2 = Silver) members and up
		if (TourneyToday(a_table) && IniSetting("MembersOnly", 1.0f) > 0.5f) {
			const int need = std::clamp(int(IniSetting("HoldemTourneyLevel", 2.0f)), 1, 4);
			if (casino::members::Level() < need) {
				Hud("Today the Poker Room plays the Grand Tournament - for members.");   // 1.06 (one membership)
				(void)need;
				StandUp();   // 0.1.39b
				return;
			}
		}
		g = Game{};
		g_lastHud.clear();
		g_log.clear();
		g.table = a_table;
		g.deckId = casino::decks::ForTable(a_table);   // 0.1.30e
		if (!Own<RE::TESObjectACTI>(casino::decks::Card(g.deckId, 0)) || !Own<RE::TESObjectACTI>(casino::decks::Pack(g.deckId))) g.deckId = 0;
		g_deckNow = g.deckId;
		g.mtt = TourneyToday(a_table);   // 0.1.30f: the Grand Tournament (all Poker Room tables)
		g.tourney = tb.kind == "holdem_vip" || g.mtt;   // (the VIP table is kind "holdem": a 5000 cash table since 0.1.25)
		g.buyIn = g.mtt ? (std::max)(1, int(IniSetting("HoldemTourneyBet", 1000.0f))) : tb.bet;
		g.c = { tb.x, tb.y };
		const auto cp = chair->GetPosition();
		g.top = cp.z + 64.8f;   // 0.1.19: on the felt (FeltTopGreen: 64.15 .. 64.75); at 64.3 the cards lay inside it
		{
			const float dx = tb.x - tb.seats[a_seat].x, dy = tb.y - tb.seats[a_seat].y, len = std::sqrt(dx * dx + dy * dy);
			g.away = { dx / len, dy / len };
			g.right = { g.away.y, -g.away.x };
			g_yaw = std::atan2(dx, dy);
			// 0.1.34b: the buttons in front of you, 5.5 in from your edge of the table (NobleTableShort01 turned 270: 60 across
			// x, 83 along y from its middle); your cards lie up to about 50 from the middle
			const float ex = std::fabs(g.away.x) > 0.01f ? 60.0f / std::fabs(g.away.x) : 1e6f, ey = std::fabs(g.away.y) > 0.01f ? 83.0f / std::fabs(g.away.y) : 1e6f;
			BarFrame(tb.x, tb.y, g.top, g.away.x, g.away.y, (std::min)(ex, ey) - 5.5f);
		}
		g.dealer = { tb.dealerX, tb.dealerY, g.top };
		// the chairs clockwise from yours: engine seat 0 = you
		struct S { int chair; float rel; };
		std::vector<S> order;
		const float mine = std::atan2(tb.seats[a_seat].y - tb.y, tb.seats[a_seat].x - tb.x);
		for (int s = 0; s < tb.seatCount && s < kSeats; ++s) {
			float d = mine - std::atan2(tb.seats[s].y - tb.y, tb.seats[s].x - tb.x);
			while (d < 0) d += 2 * kPi;
			while (d >= 2 * kPi) d -= 2 * kPi;
			order.push_back({ s, d });
		}
		std::sort(order.begin(), order.end(), [](const S& a, const S& b) { return a.rel < b.rel; });
		for (int i = 0; i < kSeats; ++i) { g.ps[i] = P{}; g.ps[i].chair = i < int(order.size()) ? order[i].chair : -1; }
		g.me = 0;
		g.ps[0].you = true;
		g.ps[0].name = "You";
		// 0.1.31 (his plan: the tables by blinds): the buy-in is HoldemBuyInBB big blinds (1.04, his rule: 20, was 50) - 400: 10/20,
		// 1000: 25/50, 2000: 50/100, 4000: 100/200, the VIP's 10000: 250/500. The Grand Tournament keeps its 50 big blinds
		// (HoldemTourneyBB: 1000 chips, 10/20)
		const int bbs = g.mtt ? int(IniSetting("HoldemTourneyBB", 50.0f)) : int(IniSetting("HoldemBuyInBB", 20.0f));
		g.t.bigBlind = (std::max)(2, g.buyIn / (std::max)(1, bbs));
		g.t.smallBlind = (std::max)(1, g.t.bigBlind / 2);
		g.deck = Spawn(casino::decks::Pack(g.deckId), false, DeckSpot(), 0, kS);
		logger::info("holdem: {} table {} (buy-in {}), you at chair {}", g.tourney ? "tournament" : "cash", a_table, g.buyIn, a_seat);
		static bool hint = false;
		if (g.deckId > 0) Say(std::format("This table plays with the {} deck.", casino::decks::kName[g.deckId]));   // 0.1.30e
		if (!hint) { hint = true; Hud(std::format("Hold'em: your cards come face down - the right mouse button shows them. 1 fold, 2 check/call, 3 bet/raise, {}/{} or the wheel the amount, 4 all in.", casino::house::Name("up"), casino::house::Name("down"))); }
		if (g.tourney) { NewTourney(); return; }
		if (!BuyIn()) { g.phase = Phase::kBroke; return; }
		Hud(std::format("You buy in for {} gold: {} chips. Blinds {} / {}.", g.buyIn, g.buyIn, g.t.smallBlind, g.t.bigBlind));
		JoinGuests();
		if (Others() < 3) seats::Invite(a_table, 3 - Others());
		g.phase = Phase::kWaiting;
		g.waitStart = Now();
	}

	void End()
	{
		if (!Active()) return;
		auto& me = g.t.seats[g.me];
		if (!g.tourney) {
			// your chips back as gold (a bet already in the pot of a running hand is lost)
			if (me.person >= 0 && me.stack > 0) { GiveGold(me.stack); g.net += me.stack; }
			Hud(g.net > 0 ? std::format("You cash out {} gold richer.", g.net) : g.net < 0 ? std::format("You leave the table. The cards took {} gold.", -g.net) : "You leave the table even.");
			g_rec.net += g.net;   // 0.1.30: the record
			if (g.net > 0) casino::members::AddWon(g.net, "Hold'em");   // 0.1.30e: a cash table's winnings
			for (int i = 0; i < kSeats; ++i)   // the guests take their chips back to their purses (they stay seated)
				if (i != g.me && g.t.seats[i].person >= 0 && g.ps[i].guest >= 0) seats::Purse(g.ps[i].guest) += g.t.seats[i].stack + (g.t.HandRunning() ? g.t.seats[i].total : 0);
		} else if (g.begun && g.phase != Phase::kTourneyOver) {
			Hud("You left the tournament: your place is lost.");
			g.t.seats[g.me].person = -1;   // 0.1.30f: the others finish by their chips (and get the prizes)
			if (g.t.HandRunning())
				for (int i = 0; i < kSeats; ++i) if (i != g.me && g.t.seats[i].person >= 0) g.t.seats[i].stack += g.t.seats[i].total;
			PlacesByChips();
		} else if (!g.begun && g.phase == Phase::kWaiting && g.t.seats[g.me].person >= 0) {
			GiveGold(g.buyIn);   // not started yet: the buy-ins go back (the others had paid nothing yet)
			for (int i = 0; i < kSeats; ++i)
				if (i != g.me && g.t.seats[i].person >= 0 && g.ps[i].guest >= 0) seats::Purse(g.ps[i].guest) += g.buyIn;
			Hud("The tournament did not start: your buy-in comes back.");
		}
		if (g.mtt) LockRoom(false);
		logger::info("holdem: you stood up (net {})", g.net);
		ClearItems();
		g = Game{};
		g_log.clear();
		PokerUiHide();
		BarHide();   // 0.1.34
	}

	void OnKey(std::uint32_t a_code)
	{
		if (!Active()) return;
		if (g.phase == Phase::kBroke && a_code == 28 && !g.tourney) {
			if (!BuyIn()) return;
			Hud(std::format("You buy in again: {} chips.", g.buyIn));
			g.phase = Phase::kWaiting;
			g.waitStart = Now();
			return;
		}
		if (g.phase == Phase::kTourneyOver && a_code == 28) { ClearHand(); NewTourney(); return; }
		if (a_code == 19) { if (!CardsAlways()) Peek(); return; }   // 0.1.22: R - look at your cards (0.1.41: always up)
		if (a_code == 38) {   // 0.1.22: L - leave (his standalone: the first press asks, the second gets you up)
			if (Now() < g.leaveAskUntil || g.phase == Phase::kBroke) {   // 1.07b: out of chips - nothing to lose, up at once
				g.leaveAskUntil = 0;
				StandUp();   // 0.1.39b: (movement back on first - main.cpp)
				logger::info("holdem: you stand up (L)");
			} else {
				g.leaveAskUntil = Now() + 4.0;
				Hud(std::format("Leave the table? Press {} again.", casino::house::Name("leave")));
			}
			return;
		}
		if (g.phase != Phase::kYourTurn) { if (a_code >= 2 && a_code <= 5) logger::info("holdem: key {} - not your turn (phase {})", a_code, int(g.phase)); return; }
		const auto L2 = g.t.GetLegal(g.me);
		const int  step = (std::max)(1, g.t.bigBlind);
		H::Action  act;
		switch (a_code) {
		case 200: g.raiseTo = (std::min)(L2.maxTo, g.raiseTo + step); Snd(L::kBase_SND_UI_BET_CLICK); return;   // Up
		case 208: g.raiseTo = (std::max)(L2.minTo, g.raiseTo - step); Snd(L::kBase_SND_UI_BET_CLICK); return;   // Down
		case 2: act.type = H::kFold; act.forceFold = true; break;                                                    // 1 (0.1.42: a real fold, even when a check is free)
		case 3: act.type = L2.canCheck ? H::kCheck : H::kCall; break;                                                // 2
		case 4: act = L2.canRaise ? H::Action{ H::kRaise, g.raiseTo } : H::Action{ L2.canCheck ? H::kCheck : H::kCall, 0 }; break;   // 3
		case 5: act = L2.canRaise ? H::Action{ H::kRaise, L2.maxTo } : H::Action{ L2.canCheck ? H::kCheck : H::kCall, 0 }; break;    // 4: all in
		default: return;
		}
		logger::info("holdem: you {} {}", act.type == H::kFold ? "fold" : act.type == H::kRaise ? "raise to" : "check/call", act.to);   // 0.1.35c
		g.phase = Phase::kBusy;
		g.t.Apply(act);
		Process();
	}

	void OnActivateKey()
	{
		if (!Active()) return;
		const auto& me = g.t.seats[g.me];
		if (g.t.HandRunning() && me.person >= 0 && me.inHand && !me.folded && !YourCardsUp() && !CardsAlways()) { Peek(); return; }
		// 1.07b (his test: "without enough gold the camera locks and it takes many clicks to leave"): out of chips and no
		// gold for another buy-in - E gets you up (it only said "you need ... gold" again and again)
		if (g.phase == Phase::kBroke && !g.tourney && PlayerGold() < g.buyIn) { StandUp(); logger::info("holdem: you stand up (no gold for the buy-in)"); return; }
		if (g.phase == Phase::kBroke || g.phase == Phase::kTourneyOver) { OnKey(28); return; }   // 0.1.36c: E buys in, as Enter (one main key)
		Hud(std::format("To leave the table: {} (twice).", casino::house::Name("leave")));
	}

	void Tick()
	{
		if (!Active()) return;
		CheckPeek();   // 0.1.22: first, your cards lie down again when their time is up
		DrawAll();
		TurnClock();   // 0.1.30
		const double now = Now();
		if (g.phase == Phase::kWaiting && now - g.lastJoin > 1.0) {
			g.lastJoin = now;
			JoinGuests();
			int players = 0;
			for (auto& s : g.t.seats) players += s.person >= 0 && s.stack > 0;
			const bool full = players >= kSeats;
			if (g.mtt && !g.begun) {
				// 0.1.30f: the Grand Tournament - 30 s for the guests to come to the tables (sooner if all are full)
				int coming = 0, room = 0;
				for (int i = 0; i < int(L::kTables.size()); ++i) {
					if (!RoomTable(i)) continue;
					seats::FillFree(i, GuestNeed());
					if (i == g.table) continue;
					coming += int(seats::Assigned(i).size());
					room += L::kTables[i].seatCount;
				}
				// 0.1.43 (his test: "it starts as soon as I sit"): HoldemTourneyGather seconds for the guests to walk over and sit
				// down (a countdown on the panel); sooner only when every chair of every table has someone SITTING in it (not
				// only on the way) and HoldemTourneyGatherMin has passed (1.00: no Start now)
				int sitting = 0;
				for (int i = 0; i < int(L::kTables.size()); ++i) {
					if (!RoomTable(i) || i == g.table) continue;
					for (int c = 0; c < L::kTables[i].seatCount; ++c) sitting += seats::GuestAt(i, c) != nullptr;
				}
				const double gather = (std::max)(5.0, double(IniSetting("HoldemTourneyGather", 60.0f)));
				const double gatherMin = std::clamp(double(IniSetting("HoldemTourneyGatherMin", 20.0f)), 0.0, gather);
				const double waited = now - g.waitStart;
				g.startsIn = (std::max)(0, int(std::ceil(gather - waited)));
				if (players + coming < 2) {
					if (waited > gather) g.waitStart = now - gather * 0.5;   // nobody yet: keep waiting
				} else if (waited > gather || (full && sitting >= room && waited > gatherMin)) {
					g.startsIn = 0;
					Enroll();
					g.started = Left();
					if (g.started < 2) {   // the guests could not pay after all: everyone gets the buy-in back
						for (auto& v : g.vt) for (auto& p : v.ps) seats::Purse(p.guest) += g.buyIn;
						for (int i = 0; i < kSeats; ++i)
							if (i != g.me && g.t.seats[i].person >= 0 && g.ps[i].guest >= 0) { seats::Purse(g.ps[i].guest) += g.buyIn; g.t.seats[i].person = -1; }
						g.vt.clear();
						GiveGold(g.buyIn);
						g.t.seats[g.me].person = -1;
						g.phase = Phase::kTourneyOver;
						LockRoom(false);
						Hud("Not enough players for the Grand Tournament: your buy-in comes back.");
						return;
					}
					Hud(std::format("The Grand Tournament starts: {} players at {} tables, {} gold in the prize pool.", g.started, int(g.vt.size()) + 1, g.pool));
					Balance();
					StartHand();
				}
			} else if (players >= 2 && (!g.tourney || full || now - g.waitStart > double((std::max)(5.0f, IniSetting("HoldemTourneyGather", 60.0f))))) {
				// cash: as soon as someone plays with you; tournament: a full table, or after HoldemTourneyGather s
				g.startsIn = 0;
				if (g.tourney) {
					g.started = players;
					Hud(std::format("The tournament starts: {} players, {} gold in the prize pool.", players, g.pool));
				}
				StartHand();
			} else if (g.tourney && !g.mtt && !g.begun) {
				g.startsIn = (std::max)(0, int(std::ceil(double((std::max)(5.0f, IniSetting("HoldemTourneyGather", 60.0f))) - (now - g.waitStart))));
				static double s_inviteAt = 0;   // (the countdown keeps waitStart: more guests asked every 40 s)
				if (now - g.waitStart > 40.0 && players < 2 && now >= s_inviteAt) { s_inviteAt = now + 40.0; seats::Invite(g.table, kSeats - 1); }
			} else if (now - g.waitStart > 40.0 && players < 2 && !g.mtt) {
				g.waitStart = now;
				seats::Invite(g.table, g.tourney ? kSeats - 1 : 2);
			}
		}
		if (g.next && now >= g.nextAt && !Busy()) {
			auto f = std::move(g.next);
			g.next = nullptr;
			f();
		}
		UpdatePanel();
		static double s_nextBar = 0;   // 0.1.34: the action bar
		if (Now() >= s_nextBar) { s_nextBar = Now() + 0.1; UpdateBar(); }
	}

	// 0.1.34: the action bar - "press:fold|call|raise:<to>|look:<k>|look|leave|buyin|newtourney", "amt:<to>" (the slider)
	void OnBar(const std::string& a_msg)
	{
		if (!Active()) return;
		if (a_msg.rfind("amt:", 0) == 0) {
			if (g.phase != Phase::kYourTurn) return;
			const auto L2 = g.t.GetLegal(g.me);
			const int  to = std::clamp(std::atoi(a_msg.c_str() + 4), L2.minTo, L2.maxTo);
			if (to != g.raiseTo) { g.raiseTo = to; Snd(L::kBase_SND_UI_BET_CLICK); }
			return;
		}
		if (a_msg.rfind("press:", 0) != 0) return;
		const std::string id = a_msg.substr(6);
		if (id.rfind("look", 0) == 0) { if (!CardsAlways()) Peek(); return; }
		if (id == "leave") { logger::info("holdem: you stand up (the bar)"); StandUp(); return; }
		if (id == "buyin" || id == "newtourney") { OnKey(28); return; }
		if (g.phase != Phase::kYourTurn) return;
		if (id == "fold") OnKey(2);
		else if (id == "call") OnKey(3);
		else if (id.rfind("raise:", 0) == 0) {
			const auto L2 = g.t.GetLegal(g.me);
			g.raiseTo = std::clamp(std::atoi(id.c_str() + 6), L2.minTo, L2.maxTo);
			OnKey(4);
		}
	}

	void Reset()
	{
		if (g.mtt) LockRoom(false);
		g_items.clear();
		g = Game{};
		g_log.clear();
		PokerUiHide();
		BarHide();   // 0.1.34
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
	// 0.1.30: your record (a save made at the table counts this visit's hands; its cash net counts when you stand up)
	void SaveRecord(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kRecordRecord, 1)) return;
		a_intfc->WriteRecordData(g_rec.hands);
		a_intfc->WriteRecordData(g_rec.won);
		a_intfc->WriteRecordData(g_rec.biggest);
		a_intfc->WriteRecordData(g_rec.net);
		a_intfc->WriteRecordData(g_rec.tourneys);
		a_intfc->WriteRecordData(g_rec.cashes);
		a_intfc->WriteRecordData(g_rec.titles);
		a_intfc->WriteRecordData(g_rec.best);
	}
	void ReadRecord(SKSE::SerializationInterface* a_intfc)
	{
		g_rec = Record{};
		a_intfc->ReadRecordData(g_rec.hands);
		a_intfc->ReadRecordData(g_rec.won);
		a_intfc->ReadRecordData(g_rec.biggest);
		a_intfc->ReadRecordData(g_rec.net);
		a_intfc->ReadRecordData(g_rec.tourneys);
		a_intfc->ReadRecordData(g_rec.cashes);
		a_intfc->ReadRecordData(g_rec.titles);
		a_intfc->ReadRecordData(g_rec.best);
		logger::info("holdem: your record read: {} hands, {} won, net {}, {} tournaments ({} titles)", g_rec.hands, g_rec.won, g_rec.net, g_rec.tourneys, g_rec.titles);
	}
	void ResetRecord() { g_rec = Record{}; }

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
