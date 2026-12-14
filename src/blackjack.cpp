// The Golden Septim: blackjack at the casino tables (0.1.11).
//
// Ported from his SkyJack (Twenty-One at an innkeeper's counter): the cards, the deck, the coins and the wooden
// buttons are the same models (meshes\SkyJack), copied into CasinoTowerTest.esp as GS_BJ_* activators. Differences:
// - it starts from a blackjack table's sign ("Blackjack - 50 gold"), not from dialogue;
// - the bet is the table's own (no LESS / MORE): DEAL or QUIT before each round;
// - no innkeeper host, no voices: short HUD lines; the casino's own sounds (his sound pack).
// Rules as SkyJack: the dealer stands on 17, twenty-one with two cards pays 3:2, double on the first two cards.
// 0.1.17: played from the chair with keys (Enter deal, 1 hit, 2 stand, 3 double); the guests who sit at the table play
// their own hands (their purse pays; simple casino play), the dealer plays after everyone.
//
// Everything on the table is a real object (an activator: nobody can take it), placed here, moved once per frame on
// the game thread (from the casino's Tick), deleted after the game and after a load.

#include "pch.h"
#include "lang.h"   // 0.1.43

#include "blackjack.h"
#include "house.h"   // 0.1.36c: key names as he set them
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "decks.h"
#include "seats.h"

#include <chrono>
#include <cmath>
#include <format>
#include <memory>
#include <random>

namespace casino
{
	// from main.cpp
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	void ShowHud(const std::string& a_text);
	void DicePanel(const std::string& a_json);   // 0.1.17: the score panel (dicepanel.html), also for blackjack
	void DicePanelHide();
}

namespace casino::bj
{
	namespace
	{
		namespace L = casino::layout;

		enum Button : int { kHit, kStand, kDouble, kLess, kMore, kDeal, kQuit, kButtons };   // (Less/More are not used here)
		constexpr const char* kButtonLog[kButtons]{ "Hit", "Stand", "Double", "Less", "More", "Deal", "Quit" };

		constexpr float kPi = 3.14159265f;
		constexpr float kCardHalfThick = 0.03f;   // the card turns around its middle (model size; times the table scale)
		constexpr float kCardHalfWidth = 2.5f;    // lifted this much while it stands on its edge
		constexpr float kDeckHeight = 1.1f;
		constexpr float kButtonModelScale = 1.5f; // the button models are made for this table scale
		constexpr float kScale = 1.5f;            // the table scale (SkyJack's default)
		// the plan of the table (SkyJack's): x = to the player's right, y = away from the player, z = above the top
		// 0.1.32 (his test: "blackjack needs the cards close to the player"; the round table is 60 in radius, the plan here is
		// times g.S = 1.5): your cards and coins lie in front of you (30 from the middle), the buttons at your edge, the
		// dealer's cards 18 beyond the middle; the cards are 40% bigger (kCardScale)
		constexpr float kDealerY = 12.0f, kPlayerY = -20.0f, kButtonY = -29.0f, kXOff = 4.5f;
		constexpr float kCardScale = 1.4f;
		constexpr float kCardX0 = -13.0f + kXOff, kCardStep = 5.5f, kDeckX = -21.0f + kXOff, kCoinX = -19.5f + kXOff;
		// 0.1.38 (his note: the cards lie on each other, the guests' cards on the wrong side): a card is about 6.45 x 9 in the
		// plan (its model 4.6 wide, times kCardScale) - a row steps a card's size along the row and a small gap; a row runs
		// across the one it belongs to (you, the croupier, each guest), so when the croupier stands at the side her row runs
		// along the cards' long side
		constexpr float kCardW = 6.45f, kCardH = 9.0f, kCardGap = 0.7f, kRowMax = 30.0f;
		float RowStep(float a_rx, float a_ry, int a_count)
		{
			const float step = std::fabs(a_rx) * (kCardW + kCardGap) + std::fabs(a_ry) * (kCardH + kCardGap);
			return a_count > 1 && step * float(a_count - 1) > kRowMax ? kRowMax / float(a_count - 1) : step;
		}
		constexpr float kCoinStep = 0.3f, kCoinLift = 0.01f;
		constexpr float kDealTime = 0.45f;
		constexpr float kBlackjackPays = 1.5f;
		constexpr int   kReshuffleBelow = 15;
		constexpr int   kCoinsPerBet = 5;          // a bet is always five coins (the gold per coin follows the table)
		constexpr float kWalkAway = 400.0f;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		double       Smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
		std::mt19937 g_rng{ std::random_device{}() };

		std::string g_lastHud;   // 0.1.17: the panel's status line
		void Hud(const std::string& a_text) { g_lastHud = a_text; ShowHud(a_text); }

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

		// ------------------------------------------------------------------ cards

		int  Rank(int a_card) { return a_card % 13; }   // 0 ace, 1..9 = 2..10, 10 jack, 11 queen, 12 king
		int  Points(int a_card) { const int r = Rank(a_card); return r == 0 ? 1 : (std::min)(r + 1, 10); }
		struct HandValue
		{
			int  total = 0;
			bool soft = false;   // an ace counts 11
		};
		HandValue Value(const std::vector<int>& a_cards)
		{
			HandValue v;
			bool      ace = false;
			for (int c : a_cards) { v.total += Points(c); ace |= Rank(c) == 0; }
			if (ace && v.total + 10 <= 21) { v.total += 10; v.soft = true; }
			return v;
		}
		std::string Shown(const std::vector<int>& a_cards)   // "17" or "7/17" for a soft hand
		{
			const auto v = Value(a_cards);
			return v.soft && v.total < 21 ? std::format("{}/{}", v.total - 10, v.total) : std::to_string(v.total);
		}
		bool Natural(const std::vector<int>& a_cards) { return a_cards.size() == 2 && Value(a_cards).total == 21; }
		std::string CardName(int a_card)
		{
			static const char* r[]{ "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };
			static const char* s[]{ "Swords", "Shields", "Dragons", "Septims" };
			return std::format("{} of {}", r[Rank(a_card)], s[a_card / 13]);
		}

		// ------------------------------------------------------------------ things on the table

		struct Item
		{
			RE::ObjectRefHandle ref;
			bool                card = false;
			bool                keyframed = false;
			bool                hidden = false;    // under the table (buttons not in use)
			bool                vanish = false;    // deleted when it arrives
			RE::NiPoint3        from, to;
			float               flipFrom = 0, flipTo = 0;   // 0 = face up, pi = face down
			float               arc = 0;
			float               scale = 1.0f;      // the model's shapes are made this much bigger (cards, deck, buttons)
			double              start = 0, time = 0;
			double              born = 0;   // 0.1.36: when it was placed (a model that never shows: not waited for)
			bool                warned = false;
			float               yaw = 0;    // 0.1.39: turned on the table from your way (a guest's cards face their chair)
			bool Moving(double a_now) const { return a_now < start + time; }
		};

		enum class Phase { kNone, kBetting, kShuffle, kDeal, kPlayer, kGuests, kDealer, kSettle, kCollect, kQuit };   // kGuests: 0.1.17

		// 0.1.17: a guest at the table plays a hand of their own (their purse pays the table's bet; seats.cpp)
		struct GuestHand
		{
			int                 seat = -1, guest = -1;
			std::string         name;
			RE::NiPoint2        dir;            // towards their chair, in the table's plan (x right, y away)
			std::vector<int>    cards;
			std::vector<Item*>  items;
			bool                done = false;
			std::string         result;
		};

		struct Game
		{
			Phase               phase = Phase::kNone;
			double              phaseStart = 0, next = 0;
			RE::NiPoint2        centre, right, away;
			float               top = 0, facing = 0, S = kScale;
			int                 stake = 0, bet = 0;      // stake: the table's; bet: taken this round (doubled)
			int                 goldPerCoin = 1;
			bool                betTaken = false;        // the gold of this round is on the table
			int                 net = 0;                 // this game, for the log
			std::vector<int>    shoe;
			std::vector<int>    player, dealer;
			std::vector<Item*>  playerItems, dealerItems;
			std::vector<Item*>  coins;
			std::vector<std::pair<int, bool>> dealQueue;    // (who: -1 dealer, 0 you, k a guest's hand k-1; face down)
			int                 table = -1;              // 0.1.17: kTables index
			int                 deckId = 0;              // 0.1.30e: the table's deck (decks.h)
			std::vector<GuestHand> guests;
			RE::NiPoint2        dealerDir{ 0.0f, 1.0f };   // 0.1.34c: towards the croupier (table plan): her cards and the deck lie there
			int                 guestTurn = 0;
			bool                playerBust = false, playerNatural = false;
			bool                dealerSkip = false;      // nobody to beat: the dealer turns the hole card and stops
			std::array<Item*, kButtons> buttons{};
			Item*               deck = nullptr;
			bool                holeHidden = false;
			bool                doubled = false;
			int                 waitCard = 0;            // player cards still sliding before the next decision
			std::string         result;
			std::vector<std::unique_ptr<Item>> items;
			int                 shown = 0;               // 0.1.17: the moves you have now (bit per button; the keys use them)
			std::string         panel;                   // the panel as last sent
		} g;

		std::vector<RE::FormID> g_leftovers;   // our objects in a save made during a game (deleted after the load)

		// ---- sounds: his sound pack (SNDR records in the plugin), at the table
		enum class Sfx { kDeal, kShuffle, kFlip, kCoins, kCoinsBack, kWin, kButton };
		void Play(Sfx a_s)
		{
			std::uint32_t id = 0;
			switch (a_s) {
			case Sfx::kDeal:
			case Sfx::kFlip: id = L::kBase_SND_CARD_DEAL; break;
			case Sfx::kShuffle: id = L::kBase_SND_CARDS_SHUFFLE; break;
			case Sfx::kCoins:
			case Sfx::kCoinsBack: id = L::kBase_SND_CHIPS_BET; break;
			case Sfx::kWin: id = L::kBase_SND_CHIPS_WIN; break;
			case Sfx::kButton: id = L::kBase_SND_UI_BET_CLICK; break;
			}
			PlaySoundAt({ g.centre.x, g.centre.y, g.top + 10.0f }, id);
		}

		// ------------------------------------------------------------------ placing

		RE::TESObjectREFR* Ref(const RE::ObjectRefHandle& h) { return h.get().get(); }

		RE::NiPoint3 World(const RE::NiPoint3& a_p)
		{
			return { g.centre.x + g.right.x * a_p.x + g.away.x * a_p.y, g.centre.y + g.right.y * a_p.x + g.away.y * a_p.y, g.top + a_p.z };
		}

		// The object faces the player (angle z = the direction from the player to the table). A card's shapes are
		// turned around its long axis by a_flip (0 face up, pi face down).
		void Put(Item& a_it, const RE::NiPoint3& a_local, float a_flip, float a_lift)
		{
			auto* ref = Ref(a_it.ref);
			if (!ref) return;
			const RE::NiPoint3 pos = World({ a_local.x, a_local.y, a_local.z + a_lift });
			ref->data.location = pos;
			ref->data.angle = { 0.0f, 0.0f, g.facing + a_it.yaw };
			auto* root = ref->Get3D();
			if (!root) return;
			if (!a_it.keyframed) {
				a_it.keyframed = true;
				ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
			}
			ref->Update3DPosition(true);
			bool update = false;
			const auto& w = root->world.translate;
			if (std::fabs(w.x - pos.x) + std::fabs(w.y - pos.y) + std::fabs(w.z - pos.z) > 0.5f) {   // the 3D did not follow: set it here
				const float c = std::cos(g.facing + a_it.yaw), s = std::sin(g.facing + a_it.yaw);
				root->local.translate = pos;
				auto& m = root->local.rotate.entry;
				m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
				m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
				m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
				update = true;
			}
			if (a_it.card || a_it.scale != 1.0f) {
				if (auto* node = root->AsNode()) {
					const float c = a_it.card ? std::cos(a_flip) : 1.0f, s = a_it.card ? std::sin(a_flip) : 0.0f, h = kCardHalfThick * a_it.scale;
					for (auto& child : node->GetChildren()) {
						if (!child) continue;
						auto& m = child->local.rotate.entry;   // turned around y (the card's long axis), around its middle
						m[0][0] = c;  m[0][1] = 0; m[0][2] = s;
						m[1][0] = 0;  m[1][1] = 1; m[1][2] = 0;
						m[2][0] = -s; m[2][1] = 0; m[2][2] = c;
						child->local.translate = { -s * h, 0.0f, h - c * h };
						child->local.scale = a_it.scale;
					}
					update = true;
				}
			}
			if (update) {
				RE::NiUpdateData ud{};
				root->Update(ud);
			}
		}

		Item* Spawn(std::uint32_t a_local, bool a_card, const RE::NiPoint3& a_at, float a_flip, float a_scale = 1.0f)
		{
			auto* base = Own<RE::TESObjectACTI>(a_local);
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!base || !player) {
				logger::warn("blackjack: no base object {:06X} ({})", a_local, a_card ? "card" : "prop");
				return nullptr;
			}
			auto ref = player->PlaceObjectAtMe(base, false);
			if (!ref) ref = player->PlaceObjectAtMe(base, true);   // 0.1.20: a second try, as a persistent reference
			if (!ref) {
				logger::warn("blackjack: could not place {:06X} ({})", a_local, a_card ? "card" : "prop");
				return nullptr;
			}
			ref->data.location = World(a_at);
			ref->data.angle = { 0.0f, 0.0f, g.facing };
			auto it = std::make_unique<Item>();
			it->ref = ref->GetHandle();
			it->card = a_card;
			it->scale = a_scale;
			it->from = it->to = a_at;
			it->flipFrom = it->flipTo = a_flip;
			g.items.push_back(std::move(it));
			return g.items.back().get();
		}

		void Move(Item* a_it, const RE::NiPoint3& a_to, double a_time, float a_arc = 0, float a_flipTo = -1, double a_delay = 0)
		{
			if (!a_it) return;
			const double now = Now();
			if (a_it->Moving(now)) {   // from where it is now
				const double k = Smooth((now - a_it->start) / a_it->time);
				a_it->from = { a_it->from.x + (a_it->to.x - a_it->from.x) * float(k), a_it->from.y + (a_it->to.y - a_it->from.y) * float(k),
					a_it->from.z + (a_it->to.z - a_it->from.z) * float(k) };
			} else {
				a_it->from = a_it->to;
				a_it->flipFrom = a_it->flipTo;
			}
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
				logger::warn("blackjack: no 3D for base {:08X} after 4 s - is its model missing from Data?", b ? b->GetFormID() : 0u);
			}
			return true;
		}
		bool Busy()
		{
			const double now = Now();
			for (auto& it : g.items)
				if (Ref(it->ref) && (it->Moving(now) || (!Ref(it->ref)->Get3D() && !NoModel(*it, now)))) return true;
			return false;
		}

		void DrawAll()
		{
			const double now = Now();
			for (auto& up : g.items) {
				Item& it = *up;
				if (!Ref(it.ref)) continue;
				if (it.hidden) { Put(it, { it.to.x, it.to.y, -200.0f }, it.flipTo, 0); continue; }
				if (now < it.start) { Put(it, it.from, it.flipFrom, 0); continue; }
				const double k = it.time > 0 ? Smooth((now - it.start) / it.time) : 1.0;
				const RE::NiPoint3 p{ it.from.x + (it.to.x - it.from.x) * float(k), it.from.y + (it.to.y - it.from.y) * float(k),
					it.from.z + (it.to.z - it.from.z) * float(k) };
				const float flip = it.flipFrom + (it.flipTo - it.flipFrom) * float(k);
				const float lift = it.arc * float(std::sin(kPi * k)) + (it.card ? kCardHalfWidth * it.scale * std::fabs(std::sin(flip)) : 0.0f);
				Put(it, p, flip, lift);
				if (it.vanish && k >= 1.0) Delete(&it);
			}
			std::erase_if(g.items, [](const std::unique_ptr<Item>& a_it) { return !Ref(a_it->ref) && a_it->vanish; });
		}

		// ------------------------------------------------------------------ layout

		// 0.1.34c (his test: "the dealer and her cards are on different sides"): the dealer's side of the table plan (made for
		// a croupier straight across from you) turned to where she really stands (you may sit at the side chair)
		RE::NiPoint3 DealerSide(const RE::NiPoint3& a_p)
		{
			const auto& d = g.dealerDir;
			return { a_p.x * d.y + a_p.y * d.x, -a_p.x * d.x + a_p.y * d.y, a_p.z };
		}
		// 0.1.38: a croupier at the side of the table - her row runs toward your cards, so it lies nearer to her (18 from the
		// middle, not 12) and is at most 19.5 long (it ends before your row)
		bool  DealerAtSide() { return std::fabs(g.dealerDir.x) > std::fabs(g.dealerDir.y); }
		float DealerRowY() { return DealerAtSide() ? 18.0f : kDealerY; }
		RE::NiPoint3 DeckSpot() { return DealerSide({ (DealerAtSide() ? kDeckX - 3.0f : kDeckX) * g.S, DealerRowY() * g.S, 0.02f }); }   // (at the side: clear of her first card)
		RE::NiPoint3 CardSpot(bool a_dealer, int a_index, int a_count)
		{
			// 0.1.38: the step by the row's direction on the table (the croupier's row is turned to where she stands)
			const RE::NiPoint3 r = a_dealer ? DealerSide({ 1.0f, 0.0f, 0.0f }) : RE::NiPoint3{ 1.0f, 0.0f, 0.0f };
			float step = a_dealer ? RowStep(1.0f, 0.0f, a_count) : RowStep(r.x, r.y, a_count);   // 0.1.40: hers are turned to her - the row runs along their width
			if (a_dealer && DealerAtSide() && a_count > 1) step = (std::min)(step, 19.5f / float(a_count - 1));
			const RE::NiPoint3 p{ (kCardX0 + step * float(a_index)) * g.S, (a_dealer ? DealerRowY() : kPlayerY) * g.S, 0.02f + 0.1f * g.S * float(a_index) };
			return a_dealer ? DealerSide(p) : p;   // 0.1.34c
		}
		RE::NiPoint3 ButtonSpot(int a_b)
		{
			float x = 0;
			switch (a_b) {
			case kHit: x = -9.0f; break;     // while you play: three in a row
			case kStand: x = 0.0f; break;
			case kDouble: x = 9.0f; break;
			case kDeal: x = -4.5f; break;    // before a deal: two
			case kQuit: x = 4.5f; break;
			default: x = 0.0f; break;        // (Less / More: never shown)
			}
			return { x * g.S, kButtonY * g.S, 0.0f };
		}
		// four piles in a square left of the player's cards
		RE::NiPoint3 CoinSpot(int a_i)
		{
			const int p = a_i % 4, level = a_i / 4;
			return { kCoinX * g.S - (p % 2 ? 4.0f : 0.0f), kPlayerY * g.S + (p / 2 ? -2.0f : 2.0f), kCoinLift + kCoinStep * float(level) };
		}
		RE::NiPoint3 PlayerEdge(float a_x) { return { a_x, (kButtonY - 4.0f) * g.S, 0.3f }; }   // coins come from / go to the player
		RE::NiPoint3 HouseSide() { return DealerSide({ kCardX0 * g.S, DealerRowY() * g.S, 0.3f }); }   // the house's gold

		void UpdateButtonNames()
		{
			const std::string hand = Shown(g.player);
			const std::string names[kButtons]{ std::format("Hit ({})", hand), std::format("Stand ({})", hand),
				std::format("Double (+{} gold, you have {})", g.stake, PlayerGold()), "", "",
				std::format("Deal {} gold (you have {})", g.stake, PlayerGold()), std::format("Quit (you have {})", PlayerGold()) };
			for (int b = 0; b < kButtons; ++b)
				if (!names[b].empty())
					if (auto* base = Own<RE::TESObjectACTI>(L::kBjButtons[b])) base->SetFullName(casino::lang::Tr(names[b]).c_str());   // 0.1.43
		}

		// 0.1.17: you play from the chair with keys: the button models stay hidden, the moves are kept for the keys
		void ShowButtons(std::initializer_list<int> a_shown)
		{
			g.shown = 0;
			for (int s : a_shown) g.shown |= 1 << s;
			for (int b = 0; b < kButtons; ++b)
				if (g.buttons[b]) g.buttons[b]->hidden = true;
		}
		bool Can(int a_b) { return (g.shown >> a_b) & 1; }

		// ------------------------------------------------------------------ the round

		void SetPhase(Phase a_p, double a_wait = 0)
		{
			g.phase = a_p;
			g.phaseStart = Now();
			g.next = Now() + a_wait;
		}

		void Shuffle()
		{
			g.shoe.clear();
			for (int c = 0; c < 52; ++c) g.shoe.push_back(c);
			std::shuffle(g.shoe.begin(), g.shoe.end(), g_rng);
		}

		int Draw()
		{
			if (g.shoe.empty()) Shuffle();
			const int c = g.shoe.back();
			g.shoe.pop_back();
			return c;
		}

		// a card slides from the deck to its place, turned face up on the way (unless it stays face down)
		void DealCard(bool a_dealer, bool a_faceDown)
		{
			const int card = Draw();
			auto&     hand = a_dealer ? g.dealer : g.player;
			auto&     items = a_dealer ? g.dealerItems : g.playerItems;
			hand.push_back(card);
			Play(Sfx::kDeal);
			const RE::NiPoint3 d = DeckSpot();
			Item* it = Spawn(casino::decks::Card(g.deckId, card), true, { d.x, d.y, kDeckHeight * g.S + 0.05f }, kPi, g.S * kCardScale);
			if (a_dealer && it) it->yaw = std::atan2(-g.dealerDir.x, -g.dealerDir.y);   // 0.1.40 (his test): the croupier's cards face her, as the guests' face them
			items.push_back(it);
			// all cards of the hand move to make room when there are many
			for (int i = 0; i < int(items.size()); ++i) {
				const bool last = i + 1 == int(items.size());
				Move(items[i], CardSpot(a_dealer, i, int(items.size())), kDealTime, last ? 2.0f * g.S : 0.0f, last ? (a_faceDown ? kPi : 0.0f) : -1.0f);
			}
			logger::info("blackjack: {} gets {}{}", a_dealer ? "dealer" : "player", CardName(card), a_faceDown ? " (face down)" : "");
			if (!a_dealer) ++g.waitCard;
		}

		// 0.1.17: a guest's cards lie on their side of the table. 0.1.38 (his note: "not where the NPC sits"): in front of
		// THEIR chair - toward the middle from it, as far in as yours (20 from the middle), the row across their view
		RE::NiPoint3 GuestCardSpot(const GuestHand& a_h, int a_i, int a_count)
		{
			float ux = a_h.dir.x, uy = a_h.dir.y;
			const float len = std::sqrt(ux * ux + uy * uy);
			if (len < 0.01f) { ux = 0.0f; uy = 1.0f; } else { ux /= len; uy /= len; }
			const float tx = -uy, ty = ux;   // across, from the guest's view (as yours: x for a chair at -y)
			const float step = RowStep(1.0f, 0.0f, a_count);   // 0.1.39: the cards are turned to them - the row runs along their width
			const float o = (float(a_i) - float(a_count - 1) * 0.5f) * step, in = 24.0f;   // (a little nearer their edge than yours: clear of the croupier's row)
			return { (ux * in + tx * o) * g.S, (uy * in + ty * o) * g.S, 0.02f + 0.1f * g.S * float(a_i) };
		}
		void DealGuest(int a_k)
		{
			auto& h = g.guests[a_k];
			const int card = Draw();
			h.cards.push_back(card);
			Play(Sfx::kDeal);
			const RE::NiPoint3 d = DeckSpot();
			Item* it = Spawn(casino::decks::Card(g.deckId, card), true, { d.x, d.y, kDeckHeight * g.S + 0.05f }, kPi, g.S * kCardScale);
			if (it) {   // 0.1.39 (his test: "the NPCs' cards the wrong way"): turned so their bottom edge is toward the guest's chair
				const float len = std::sqrt(h.dir.x * h.dir.x + h.dir.y * h.dir.y);
				if (len > 0.01f) it->yaw = std::atan2(-h.dir.x / len, -h.dir.y / len);
			}
			h.items.push_back(it);
			const int n = int(h.items.size());   // 0.1.38: the hand stays centred in front of them
			for (int i = 0; i < n; ++i) {
				const bool last = i + 1 == n;
				Move(h.items[i], GuestCardSpot(h, i, n), kDealTime, last ? 2.0f * g.S : 0.0f, last ? 0.0f : -1.0f);
			}
			logger::info("blackjack: {} gets {}", h.name, CardName(card));
		}

		int CoinsFor(int a_gold) { return a_gold <= 0 ? 0 : (std::max)(1, (a_gold + g.goldPerCoin - 1) / g.goldPerCoin); }

		void AddCoins(int a_gold, const RE::NiPoint3& a_from, double a_delay)
		{
			const int n = CoinsFor(a_gold);
			if (n > 0) Play(Sfx::kCoins);
			for (int i = 0; i < n; ++i) {
				Item* c = Spawn(L::kBase_BJ_COIN, false, a_from, 0);
				if (!c) return;
				const int idx = int(g.coins.size());
				g.coins.push_back(c);
				Move(c, CoinSpot(idx), 0.35, 1.5f, -1, a_delay + 0.05 * i);
			}
		}

		// before a deal: the coins on the table show the stake (more slide in, extra ones go back)
		void SetBetCoins(int a_gold)
		{
			const int n = CoinsFor(a_gold);
			int       added = 0;
			if (n != int(g.coins.size())) Play(n > int(g.coins.size()) ? Sfx::kCoins : Sfx::kCoinsBack);
			while (int(g.coins.size()) < n) {
				const int idx = int(g.coins.size());
				Item*     c = Spawn(L::kBase_BJ_COIN, false, PlayerEdge(CoinSpot(idx).x), 0);
				if (!c) return;
				g.coins.push_back(c);
				Move(c, CoinSpot(idx), 0.35, 1.5f, -1, 0.05 * added++);
			}
			while (int(g.coins.size()) > n) {
				Item* c = g.coins.back();
				g.coins.pop_back();
				c->vanish = true;
				Move(c, PlayerEdge(c->to.x), 0.3, 1.0f);
			}
		}

		void ClearCards()   // the cards of the last round
		{
			for (auto* it : g.playerItems) Delete(it);
			for (auto* it : g.dealerItems) Delete(it);
			for (auto& h : g.guests)
				for (auto* it : h.items) Delete(it);
			g.guests.clear();
			g.playerItems.clear();
			g.dealerItems.clear();
			std::erase_if(g.items, [](const std::unique_ptr<Item>& a_it) { return !Ref(a_it->ref); });
			g.player.clear();
			g.dealer.clear();
		}

		void Clear()
		{
			for (auto& it : g.items) Delete(it.get());
			g = Game{};
			DicePanelHide();
			BarHide();   // 0.1.34
		}

		// before a deal: DEAL / QUIT; the table's stake as coins on the table
		void EnterBetting()
		{
			g.result.clear();
			if (PlayerGold() < g.stake) {
				Hud(std::format("You need {} gold for this table.", g.stake));
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_POOR);
				SetBetCoins(0);
				ShowButtons({ kQuit });
			} else {
				SetBetCoins(g.stake);
				ShowButtons({ kDeal, kQuit });
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BETS, 8.0f, 0.25f);   // 0.1.37
			}
			SetPhase(Phase::kBetting);
		}

		void StartRound()
		{
			ClearCards();
			if (PlayerGold() < g.stake) { Hud("You don't have enough gold."); EnterBetting(); return; }
			GiveGold(-g.stake);
			casino::members::AddWagered(g.stake);   // 0.1.30: membership points
			casino::members::Note("bj_hands");      // 0.1.35: the ledger
			g.bet = g.stake;
			g.betTaken = true;
			g.doubled = false;
			g.holeHidden = true;
			g.waitCard = 0;
			g.result.clear();
			Hud(std::format("{} gold bet.", g.stake));
			SetBetCoins(g.stake);   // (already there)
			g.playerBust = g.playerNatural = g.dealerSkip = false;
			// 0.1.17: the guests who sit here now play too (if their purse pays the bet; else they leave the table)
			if (g.table >= 0) {
				const auto& t = L::kTables[g.table];
				for (int s = 0; s < t.seatCount; ++s) {
					if (s == t.dealerSeat || s == seats::PlayerSeat()) continue;
					auto* a = seats::GuestAt(g.table, s);
					if (!a) continue;
					const int gi = seats::GuestIndex(a);
					if (gi < 0) continue;
					if (seats::Purse(gi) < g.stake) { Hud(std::format("{} is out of gold and leaves the table.", a->GetDisplayFullName())); seats::SendAway(g.table, s); continue; }
					seats::Purse(gi) -= g.stake;
					GuestHand h;
					h.seat = s;
					h.guest = gi;
					h.name = a->GetDisplayFullName();
					const float dx = t.seats[s].x - t.x, dy = t.seats[s].y - t.y;
					h.dir = { dx * g.right.x + dy * g.right.y, dx * g.away.x + dy * g.away.y };
					g.guests.push_back(std::move(h));
				}
			}
			g.dealQueue.clear();
			for (int round = 0; round < 2; ++round) {
				g.dealQueue.push_back({ 0, false });
				for (int k = 0; k < int(g.guests.size()); ++k) g.dealQueue.push_back({ k + 1, false });
				g.dealQueue.push_back({ -1, round == 1 });
			}
			ShowButtons({});
			if (int(g.shoe.size()) < kReshuffleBelow) {
				Shuffle();
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_SHUFFLE);
				Hud("The dealer shuffles the deck.");
				Play(Sfx::kShuffle);
				SetPhase(Phase::kShuffle, 1.8);
			} else {
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_DEAL, 0.0f, 0.5f);
				SetPhase(Phase::kDeal, 0.6);
			}
		}

		void RevealHole()
		{
			if (!g.holeHidden || g.dealerItems.size() < 2) return;
			g.holeHidden = false;
			Play(Sfx::kFlip);
			Move(g.dealerItems[1], CardSpot(true, 1, int(g.dealerItems.size())), 0.55, 0.0f, 0.0f);
			logger::info("blackjack: dealer turns {}: {}", CardName(g.dealer[1]), Value(g.dealer).total);
		}

		// money for the round; a_paid = what comes back to the player (bet included)
		void Settle(const std::string& a_result, int a_paid, const std::string& a_hud)
		{
			g.result = a_result;
			g.betTaken = false;
			g.net += a_paid - g.bet;
			logger::info("blackjack: player {} ({}), dealer {} ({}), bet {}, paid {} -> {}", Value(g.player).total, g.player.size(), Value(g.dealer).total,
				g.dealer.size(), g.bet, a_paid, a_result);
			if (a_paid > 0) { GiveGold(a_paid); casino::members::AddWon(a_paid, "Blackjack"); }   // 0.1.30e: the title
			if (a_paid > g.bet) casino::members::Note("bj_wins");   // 0.1.35: the ledger
			Hud(a_hud + std::format(" You have {} gold.", PlayerGold()));   // (after the gold is paid)
			if (a_paid > g.bet) {   // the winnings come from the house's side onto the player's piles
				AddCoins(a_paid - g.bet, HouseSide(), 0.4);
				Play(Sfx::kWin);
			}
			SetPhase(Phase::kSettle, 1.6);
		}
		std::string Lost(int a_n) { return std::format("You lost {} gold.", a_n); }

		// 0.1.17: the guests' hands are paid from / into their purses
		void SettleGuests()
		{
			const int  d = Value(g.dealer).total;
			const bool dn = Natural(g.dealer);
			for (auto& h : g.guests) {
				const int  p = Value(h.cards).total;
				const bool pn = Natural(h.cards);
				int        back = 0;
				if (p > 21) h.result = "bust";
				else if (pn && dn) { back = g.stake; h.result = "push"; }
				else if (pn) { back = g.stake + int(std::floor(float(g.stake) * kBlackjackPays)); h.result = "Twenty-One!"; }
				else if (dn) h.result = "lost";
				else if (d > 21 || p > d) { back = 2 * g.stake; h.result = "won"; }
				else if (p == d) { back = g.stake; h.result = "push"; }
				else h.result = "lost";
				seats::Purse(h.guest) += back;
				// 0.1.37: now and then a guest cheers or grumbles at the end of the hand
				if (h.result == "won" || h.result == "Twenty-One!") casino::voice::SayAfter(seats::GuestActorOf(h.guest), L::kBase_VOICE_GUEST_WIN, 2.0, 0.3f);
				else if (h.result == "lost") casino::voice::SayAfter(seats::GuestActorOf(h.guest), L::kBase_VOICE_GUEST_LOSE, 2.0, 0.3f);
				logger::info("blackjack: {} {} ({}), back {}", h.name, h.result, p, back);
			}
		}

		void SettleNaturals()   // the dealer has twenty-one with the first two cards: everyone is settled now
		{
			RevealHole();
			SettleGuests();
			const bool p = Natural(g.player);
			if (p) Settle("push", g.bet, std::format("Twenty-One for both. {} gold back.", g.bet));
			else Settle("dealer_bj", 0, "Twenty-One for the house. " + Lost(g.bet));
		}

		void AfterDeal()
		{
			const int up = g.dealer.empty() ? 0 : Points(g.dealer[0]);
			if ((up == 1 || up == 10) && Natural(g.dealer)) { SettleNaturals(); return; }
			if (Natural(g.player)) {   // yours waits for the end of the round (the guests still play): 3:2 then
				g.playerNatural = true;
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_21);
				Hud("Twenty-One!");
				ShowButtons({});
				g.guestTurn = 0;
				SetPhase(Phase::kGuests, 0.8);
				return;
			}
			SetPhase(Phase::kPlayer);
			casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_ACT, 0.0f, 0.4f);
			if (PlayerGold() >= g.stake) ShowButtons({ kHit, kStand, kDouble });
			else ShowButtons({ kHit, kStand });
		}

		void PlayerDone()   // stand, or 21, or after a double: the guests play, then the dealer
		{
			ShowButtons({});
			g.guestTurn = 0;
			SetPhase(Phase::kGuests, 0.5);
		}

		void PlayerBust()
		{
			ShowButtons({});
			g.playerBust = true;
			casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_BUST);
			Hud(std::format("Bust: {}.", Value(g.player).total));
			g.guestTurn = 0;
			SetPhase(Phase::kGuests, 0.8);
		}

		// after you and the guests: everyone settled (the dealer played, or everyone is bust)
		void FinalSettle()
		{
			SettleGuests();
			const int p = Value(g.player).total, d = Value(g.dealer).total;
			if (g.playerBust) Settle("bust", 0, std::format("Bust: {}. ", p) + Lost(g.bet));
			else if (g.playerNatural) {
				const int win = int(std::floor(float(g.bet) * kBlackjackPays));
				casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_WIN);
				Settle("player_bj", g.bet + win, std::format("Twenty-One! You won {} gold.", win));
			} else if (d > 21) { casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_DEALER_BUST); Settle("dealer_bust", g.bet * 2, std::format("Dealer busts with {}. You won {} gold.", d, g.bet)); }
			else if (p > d) { casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_WIN); Settle("win", g.bet * 2, std::format("{} against {}. You won {} gold.", p, d, g.bet)); }
			else if (p < d) { casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_LOSE, 0.0f, 0.6f); Settle("lose", 0, std::format("Dealer has {}. ", d) + Lost(g.bet)); }
			else { casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_PUSH); Settle("push", g.bet, std::format("Both {}. {} gold back.", d, g.bet)); }
		}
		void DealerResult() { FinalSettle(); }

		// a guest's move: simple casino play (hit up to 11 and soft 17, stand on 17, 12-16 hit only against a 7 or more)
		bool GuestHits(const GuestHand& a_h)
		{
			const auto v = Value(a_h.cards);
			if (v.total >= 21) return false;
			if (v.total <= 11) return true;
			if (v.soft) return v.total <= 17;
			if (v.total >= 17) return false;
			int up = g.dealer.empty() ? 10 : Points(g.dealer[0]);
			if (up == 1) up = 11;
			return up >= 7 || (v.total == 12 && up <= 3);
		}
		bool EveryoneOut()   // nobody left for the dealer to beat (all bust, or your Twenty-One alone)
		{
			if (!g.playerBust && !g.playerNatural) return false;
			for (auto& h : g.guests) if (Value(h.cards).total <= 21 && !Natural(h.cards)) return false;
			return true;
		}

		bool DealerDraws() { return Value(g.dealer).total < 17; }   // stands on all 17s

		void Collect()   // the coins leave the table
		{
			const bool toPlayer = g.result != "bust" && g.result != "lose" && g.result != "dealer_bj";
			if (!g.coins.empty()) Play(Sfx::kCoinsBack);
			for (int i = 0; i < int(g.coins.size()); ++i) {
				auto* c = g.coins[i];
				const auto at = c->to;
				c->vanish = true;
				Move(c, toPlayer ? PlayerEdge(at.x) : HouseSide(), 0.45, 0.5f, -1, 0.04 * i);
			}
			g.coins.clear();
			SetPhase(Phase::kCollect);
		}

		void Quit()
		{
			ShowButtons({});
			Hud(g.net > 0 ? std::format("You leave the table {} gold richer.", g.net) : g.net < 0 ? std::format("You leave the table. The house took {} gold.", -g.net) :
			                                                                         "You leave the table.");
			logger::info("blackjack: game over, {:+} gold in all", g.net);
			SetPhase(Phase::kQuit, 1.0);
		}

		bool HaveAll()
		{
			if (!g.deck || !Ref(g.deck->ref)) return false;
			for (auto* b : g.buttons)
				if (!b || !Ref(b->ref)) return false;
			return true;
		}

		void Pressed(int a_b)
		{
			const bool busy = Busy();
			logger::info("blackjack: button {} (phase {}, busy {})", kButtonLog[a_b], int(g.phase), busy);
			Play(Sfx::kButton);
			if (g.phase == Phase::kPlayer) {
				if (busy || g.waitCard > 0) { Hud("Wait for the cards."); return; }
				switch (a_b) {
				case kHit:
					g.shown &= ~(1 << kDouble);   // double only on the first two cards
					DealCard(false, false);
					break;
				case kStand:
					PlayerDone();
					break;
				case kDouble:
					if (g.player.size() != 2 || PlayerGold() < g.stake) { Hud("You don't have enough gold."); return; }
					GiveGold(-g.stake);
					casino::members::AddWagered(g.stake);
					g.bet += g.stake;
					g.doubled = true;
					Hud(std::format("Double: {} more gold. One card, no more.", g.stake));
					casino::voice::Croupier(g.table, L::kBase_VOICE_CRO_BJ_DOUBLE);
					AddCoins(g.stake, PlayerEdge(CoinSpot(int(g.coins.size())).x), 0.0);
					ShowButtons({});
					DealCard(false, false);
					break;
				default:
					break;
				}
			} else if (g.phase == Phase::kBetting) {   // coins may still be sliding: that is fine here
				switch (a_b) {
				case kDeal:
					StartRound();
					break;
				case kQuit:
					SetBetCoins(0);
					Quit();
					break;
				default:
					break;
				}
			} else if (g.phase != Phase::kQuit) {
				Hud("Wait for the cards.");
			}
		}
	}

	namespace
	{
		std::string JsonText(std::string_view a_s)
		{
			std::string out = "\"";
			for (const char ch : a_s) { if (ch == '"' || ch == '\\') out += '\\'; if (ch != '\n' && ch != '\r') out += ch; }
			return out + "\"";
		}
		std::string Cards(const std::vector<int>& a_cards, bool a_holeHidden)
		{
			static const char* r[]{ "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };
			std::string s;
			for (std::size_t i = 0; i < a_cards.size(); ++i) s += (s.empty() ? "" : " ") + std::string(a_holeHidden && i == 1 ? "?" : r[Rank(a_cards[i])]);
			return s;
		}
		// 0.1.17: the panel (sent when something changed): the hands, the bet, the keys you can press now
		// 0.1.32: the picture file of a card on the panel (holdem/cards/<suit>_<rank>.png; "back" for the hole card)
		std::string CardFiles(const std::vector<int>& a_cards, bool a_holeHidden)
		{
			static const char* r[]{ "ace", "2", "3", "4", "5", "6", "7", "8", "9", "10", "jack", "queen", "king" };
			static const char* s[]{ "swords", "shields", "dragons", "septims" };
			std::string out;
			for (std::size_t i = 0; i < a_cards.size(); ++i)
				out += std::format("{}\"{}\"", out.empty() ? "" : ",", a_holeHidden && i == 1 ? std::string("back") : std::format("{}_{}", s[(a_cards[i] / 13) % 4], r[Rank(a_cards[i])]));
			return "[" + out + "]";
		}
		// 0.1.34 (his wish: one UI for the card games): the action bar - Deal, Hit, Stand, Double, Leave (asks once more)
		int  g_barTurn = 0;
		bool g_barWasTurn = false;
		void UpdateBar()
		{
			if (!BarAvailable()) return;
			const bool betting = g.phase == Phase::kBetting;
			const bool deciding = g.phase == Phase::kPlayer && g.waitCard == 0 && !Busy();
			const bool turn = betting || deciding;
			if (turn && !g_barWasTurn) ++g_barTurn;
			g_barWasTurn = turn;
			std::string btns;
			auto btn = [&btns](std::string_view a_id, const std::string& a_text, std::string_view a_key, bool a_on, const std::string& a_extra = {}) {
				btns += std::format("{}{{\"id\":{},\"t\":{},\"k\":{},\"on\":{}{}}}", btns.empty() ? "" : ",", JsonText(a_id), JsonText(a_text), JsonText(a_key), a_on ? "true" : "false", a_extra);
			};
			std::string hint, focus;
			if (betting) {
				const bool can = Can(kDeal);
				hint = can ? std::format("{} gold a hand.", g.stake) : std::format("Not enough gold ({} a hand).", g.stake);
				btn("deal", std::format("Deal ({} gold)", g.stake), casino::house::Main(), can);
				btn("leave", "Leave", casino::house::Name("leave"), true, ",\"quiet\":true");      // 0.1.39: up from the table
				focus = "deal";
			} else {
				hint = deciding ? std::format("Your turn: you have {}.", Shown(g.player)) : g.phase == Phase::kPlayer ? std::string("The card comes...") :
				       g.phase == Phase::kGuests ? std::string("The others play.") : g.phase == Phase::kDealer ? std::string("The dealer plays.") : std::string("Wait for the cards.");
				btn("hit", "Hit", "1", deciding && Can(kHit));
				btn("stand", "Stand", "2", deciding && Can(kStand));
				btn("double", std::format("Double (+{})", g.stake), "3", deciding && Can(kDouble));
				focus = "hit";
			}
			Bar(std::format("{{\"game\":\"Blackjack\",\"hint\":{},\"turn\":{},\"turnNo\":{},\"focus\":{},\"buttons\":[{}]}}", JsonText(hint), turn ? "true" : "false",
				    g_barTurn, JsonText(focus), btns),
				turn, g_barTurn);
		}

		void UpdatePanel()
		{
			std::string dealer = Cards(g.dealer, g.holeHidden);
			if (!g.dealer.empty() && !g.holeHidden) dealer += " = " + Shown(g.dealer);
			std::string mine = Cards(g.player, false);
			if (!g.player.empty()) mine += " = " + Shown(g.player);
			std::string lines = std::format("{{\"k\":\"Dealer\",\"v\":{},\"c\":\"house\",\"cards\":{}}},{{\"k\":\"You\",\"v\":{},\"c\":\"you\",\"cards\":{}}}",
				JsonText(dealer.empty() ? "-" : dealer), CardFiles(g.dealer, g.holeHidden), JsonText(mine.empty() ? "-" : mine), CardFiles(g.player, false));
			for (auto& h : g.guests) {
				std::string v = Cards(h.cards, false);
				if (!h.cards.empty()) v += " = " + Shown(h.cards);
				if (!h.result.empty()) v += " (" + h.result + ")";
				lines += std::format(",{{\"k\":{},\"v\":{},\"cards\":{}}}", JsonText(h.name), JsonText(v), CardFiles(h.cards, false));
			}
			lines += std::format(",{{\"k\":\"This visit\",\"v\":{}}}", JsonText(g.net > 0 ? std::format("+{} gold", g.net) : std::format("{} gold", g.net)));
			std::string keys;
			if (g.phase == Phase::kPlayer && g.waitCard == 0 && !Busy()) {
				if (Can(kHit)) keys += "1: Hit (one more card)";
				if (Can(kStand)) keys += "   2: Stand";
				if (Can(kDouble)) keys += std::format("   3: Double (+{} gold, one card)", g.stake);
			} else if (g.phase == Phase::kBetting) {
				keys = Can(kDeal) ? std::format("{}: deal ({} gold)   {} twice: leave", casino::house::Main(), g.stake, casino::house::Name("leave")) : std::string("Not enough gold.   ") + casino::house::Name("leave") + " twice: leave";
			}
			if (BarOn()) keys.clear();   // 0.1.34: the action bar shows the moves
			const std::string json = std::format("{{\"game\":\"Blackjack\",\"bet\":{},\"lines\":[{}],\"status\":{},\"keys\":{}}}", g.stake, lines,
				JsonText(g_lastHud), JsonText(keys));
			if (json != g.panel) { g.panel = json; DicePanel(json); }
			UpdateBar();
		}
	}

	// ------------------------------------------------------------------ the casino's side

	bool Active() { return g.phase != Phase::kNone; }

	bool Start(float a_tableX, float a_tableY, float a_top, int a_bet, float a_fromX, float a_fromY, int a_table)
	{
		if (Active()) { Hud("Finish this game first (Quit to stop)."); return false; }
		if (!Own<RE::TESObjectACTI>(L::kBase_BJ_DECK) || !Own<RE::TESObjectACTI>(L::kBjCards[51]) || !Own<RE::TESObjectACTI>(L::kBjButtons[kQuit])) {
			Hud("The cards are missing (update GoldenSeptim.esp).");
			return false;
		}
		if (PlayerGold() < a_bet) { Hud(std::format("You need {} gold for this table.", a_bet)); return false; }
		const RE::NiPoint2 pp{ a_fromX, a_fromY };   // 0.1.17: your chair
		g = Game{};
		g_lastHud.clear();
		g.table = a_table;
		g.deckId = casino::decks::ForTable(a_table);   // 0.1.30e
		if (!Own<RE::TESObjectACTI>(casino::decks::Card(g.deckId, 0)) || !Own<RE::TESObjectACTI>(casino::decks::Pack(g.deckId))) g.deckId = 0;
		g.stake = a_bet;
		g.goldPerCoin = (std::max)(1, a_bet / kCoinsPerBet);
		// face the table from where the player stands, snapped to the table's sides (the tables are square)
		float facing = std::atan2(a_tableX - pp.x, a_tableY - pp.y);
		facing = std::round(facing / (kPi / 2)) * (kPi / 2);
		if (facing < 0) facing += 2 * kPi;
		g.facing = facing;
		g.away = { std::sin(facing), std::cos(facing) };
		g.right = { g.away.y, -g.away.x };
		g.centre = { a_tableX, a_tableY };
		g.top = a_top;
		if (a_table >= 0 && a_table < int(L::kTables.size()) && L::kTables[a_table].hasDealer) {   // 0.1.34c: where the croupier stands
			const auto& t = L::kTables[a_table];
			const float dx = t.dealerX - a_tableX, dy = t.dealerY - a_tableY;
			const float lx = dx * g.right.x + dy * g.right.y, ly = dx * g.away.x + dy * g.away.y, len = std::sqrt(lx * lx + ly * ly);
			if (len > 1.0f) g.dealerDir = { lx / len, ly / len };
		}
		g.deck = Spawn(casino::decks::Pack(g.deckId), false, DeckSpot(), 0, g.S);
		for (int b = 0; b < kButtons; ++b) {
			g.buttons[b] = Spawn(L::kBjButtons[b], false, ButtonSpot(b), 0, g.S / kButtonModelScale);
			if (g.buttons[b]) g.buttons[b]->hidden = true;
		}
		if (!g.deck || !Ref(g.deck->ref)) { Hud("The cards could not be laid out."); Clear(); return false; }
		for (auto* b : g.buttons)
			if (!b || !Ref(b->ref)) { logger::warn("blackjack: a button did not spawn (the keys still play the game)"); break; }
		Shuffle();
		logger::info("blackjack: table at ({:.0f}, {:.0f}), top {:.1f}, bet {}", a_tableX, a_tableY, a_top, a_bet);
		static bool hintSaid = false;   // once per session
		if (!hintSaid) {
			hintSaid = true;
			Hud(std::format("Closer to 21 than the dealer wins. Keys: {} deals, 1 hit, 2 stand, 3 double.", casino::house::Main()));
		}
		BarFrame(a_tableX, a_tableY, a_top, g.away.x, g.away.y, 47.0f);   // 0.1.34b: the buttons in front of you (the round table: 60 across)
		EnterBetting();
		return true;
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !Active()) return false;
		for (int b = 0; b < kButtons; ++b)
			if (g.buttons[b] && Ref(g.buttons[b]->ref) == a_ref) { Pressed(b); return true; }
		// the cards, the deck and the coins are ours too: nothing to do
		for (auto& it : g.items)
			if (Ref(it->ref) == a_ref) return true;
		return false;
	}

	// 0.1.17: keys while you sit at the table (seats.cpp takes them from the game)
	void OnKey(std::uint32_t a_code)
	{
		if (!Active()) return;
		if (a_code == 38) {   // 0.1.35 (his wish: no Leave button): L asks, L again within 4 seconds stands you up
			static double s_ask = 0;
			if (Now() < s_ask) { s_ask = 0; logger::info("blackjack: you stand up (L twice)"); StandUp(); return; }
			s_ask = Now() + 4.0;
			Hud(g.betTaken ? std::format("Leave the table? Your {} gold bet stays with the house. Press {} again to leave.", g.bet, casino::house::Name("leave")) : std::format("Leave the table? Press {} again.", casino::house::Name("leave")));
			return;
		}
		int b = -1;
		if (g.phase == Phase::kBetting && a_code == 28) b = kDeal;
		else if (g.phase == Phase::kPlayer) b = a_code == 2 ? kHit : a_code == 3 ? kStand : a_code == 4 ? kDouble : -1;
		if (b < 0) return;
		if (!Can(b)) { if (g.phase == Phase::kPlayer) Hud(b == kDouble ? "You can double only on your first two cards." : "Wait for the cards."); return; }
		Pressed(b);
	}

	// you stood up: the game ends (a bet on the table stays with the house)
	void End()
	{
		if (!Active()) return;
		if (g.betTaken) Hud(std::format("You left the table. The {} gold bet stays with the house.", g.bet));
		else Hud(g.net > 0 ? std::format("You leave the table {} gold richer.", g.net) : g.net < 0 ? std::format("You leave the table. The house took {} gold.", -g.net) :
		                                                                           "You leave the table.");
		logger::info("blackjack: you stood up, {:+} gold in all", g.net);
		Clear();
	}

	void Tick()
	{
		if (g.phase == Phase::kNone) return;
		if (!HaveAll()) { Hud("The cards are gone. The game is over."); Clear(); return; }
		UpdatePanel();
		{
			const auto  pp = RE::PlayerCharacter::GetSingleton()->GetPosition();
			const float dx = pp.x - g.centre.x, dy = pp.y - g.centre.y;
			if (dx * dx + dy * dy > kWalkAway * kWalkAway || std::fabs(pp.z - g.top) > 300.0f) {
				Hud(g.betTaken ? "You walked away. The bet stays with the house." : "You walked away from the table.");
				Clear();
				return;
			}
		}
		DrawAll();
		const double now = Now();
		if (now < g.next) return;

		switch (g.phase) {
		case Phase::kShuffle:
			SetPhase(Phase::kDeal, 0.5);
			break;
		case Phase::kDeal:
			if (!g.dealQueue.empty()) {
				const auto [who, down] = g.dealQueue.front();
				g.dealQueue.erase(g.dealQueue.begin());
				if (who > 0) DealGuest(who - 1);
				else DealCard(who < 0, down);
				g.next = now + kDealTime * 0.8;
			} else if (!Busy()) {
				g.waitCard = 0;
				AfterDeal();
			}
			break;
		case Phase::kPlayer:
			if (g.waitCard > 0 && !Busy()) {
				g.waitCard = 0;
				UpdateButtonNames();
				const int total = Value(g.player).total;
				if (total > 21) PlayerBust();
				else if (total == 21 || g.doubled) PlayerDone();
				else g.shown &= ~(1 << kDouble);   // double only on the first two cards
			}
			break;
		case Phase::kGuests:   // 0.1.17: each guest plays their hand, one move a second
			if (Busy()) break;
			if (g.guestTurn < int(g.guests.size())) {
				auto& h = g.guests[g.guestTurn];
				if (!h.done && GuestHits(h)) {
					g_lastHud = std::format("{} takes a card.", h.name);
					casino::voice::Say(seats::GuestActorOf(h.guest), L::kBase_VOICE_GUEST_BJ_HIT, 0.0f, 0.5f);
					DealGuest(g.guestTurn);
					g.next = now + kDealTime + 0.6;
					break;
				}
				if (!h.done) {
					h.done = true;
					const int v = Value(h.cards).total;
					g_lastHud = v > 21 ? std::format("{} is bust ({}).", h.name, v) : std::format("{} stands on {}.", h.name, v);
					casino::voice::Say(seats::GuestActorOf(h.guest), v > 21 ? L::kBase_VOICE_GUEST_BJ_BUST : v == 21 ? L::kBase_VOICE_GUEST_BJ_21 : L::kBase_VOICE_GUEST_BJ_STAND, 0.0f, v > 21 ? 0.8f : 0.4f);
					g.next = now + 0.9;
				}
				++g.guestTurn;
				break;
			}
			if (EveryoneOut()) { RevealHole(); SetPhase(Phase::kDealer, 0.9); g.dealerSkip = true; break; }
			SetPhase(Phase::kDealer, 0.4);
			break;
		case Phase::kDealer:
			if (Busy()) break;
			if (g.holeHidden) {
				RevealHole();
				g.next = now + 0.9;
			} else if (!g.dealerSkip && DealerDraws()) {
				DealCard(true, false);
				g.next = now + kDealTime + 0.6;
			} else {
				DealerResult();
			}
			break;
		case Phase::kSettle:
			if (!Busy()) Collect();
			break;
		case Phase::kCollect:
			if (!Busy() && now - g.phaseStart > 0.8) EnterBetting();
			break;
		case Phase::kQuit:
			if (!Busy()) Clear();
			break;
		default:
			break;
		}
	}

	void Reset()   // a load / new game: the old objects belong to the old game (not touched here)
	{
		g = Game{};
		DicePanelHide();
		BarHide();   // 0.1.34
	}

	// 0.1.34: the action bar - "press:deal|hit|stand|double|leave"
	void OnBar(const std::string& a_msg)
	{
		if (!Active() || a_msg.rfind("press:", 0) != 0) return;
		const std::string id = a_msg.substr(6);
		if (id == "leave") { logger::info("blackjack: you stand up (the bar)"); StandUp(); return; }
		if (id == "deal") OnKey(28);
		else if (id == "hit") OnKey(2);
		else if (id == "stand") OnKey(3);
		else if (id == "double") OnKey(4);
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
		for (std::uint32_t i = 0; i < n && i < 1000; ++i) {
			RE::FormID r = 0, rr = 0;
			a_intfc->ReadRecordData(r);
			if (a_intfc->ResolveFormID(r, rr)) g_leftovers.push_back(rr);
		}
	}

	void AfterLoad()
	{
		int n = 0;
		for (auto id : g_leftovers) {
			auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
			auto* base = ref ? ref->GetBaseObject() : nullptr;
			auto* file = base ? base->GetFile(0) : nullptr;
			if (!file || std::string_view(file->GetFilename()) != L::kPlugin) continue;   // only our own things
			ref->Disable();
			ref->SetDelete(true);
			++n;
		}
		if (n) logger::info("blackjack: {} objects from a game in the save deleted", n);
		g_leftovers.clear();
	}
}
