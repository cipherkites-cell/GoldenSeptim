// The Golden Septim: tables that look played at (0.1.36). See props.h.
#include "pch.h"
#include "layout_gen.h"
#include "decks.h"
#include "props.h"
#include "seats.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <random>
#include <vector>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
}

namespace casino::props
{
	namespace
	{
		namespace L = casino::layout;
		constexpr float kPi = 3.14159265f;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		std::mt19937 g_rng{ std::random_device{}() };
		int          RandInt(int a_lo, int a_hi) { return std::uniform_int_distribution<int>(a_lo, a_hi)(g_rng); }
		float        RandF(float a_lo, float a_hi) { return std::uniform_real_distribution<float>(a_lo, a_hi)(g_rng); }
		float        Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }

		RE::TESBoundObject* Base(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			auto* f = dh && a_local ? casino::FastForm(a_local, L::kPlugin) : nullptr;
			return f && f->IsBoundObject() ? static_cast<RE::TESBoundObject*>(f) : nullptr;
		}
		RE::FormID FullId(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}

		enum class Kind { None, Cards, Holdem, Dice };
		Kind KindOf(std::string_view a_kind)
		{
			if (a_kind == "blackjack") return Kind::Cards;
			if (a_kind.starts_with("holdem")) return Kind::Holdem;
			if (a_kind == "dice_poker" || a_kind == "six_bones") return Kind::Dice;
			return Kind::None;
		}

		// one thing on a table: its model size (the children's scale, as the games do it) and the turn of a die
		struct Prop
		{
			RE::ObjectRefHandle ref;
			std::uint32_t       base = 0;   // 1.04: (local id) a coin or a die is used again at the next hand
			float               scale = 1.0f;
			int                 face = 0;   // a die: the face up (1-6); 0 = not a die
			bool                done = false;
		};
		struct TableProps
		{
			std::vector<Prop> props;
			int               guests = -1;    // how many guests sat there when it was laid
			double            redealAt = 0;
			std::vector<Prop> pool;           // 1.04: last hand's coins and dice, moved to the new hand instead of new ones
		};
		std::map<int, TableProps> g_tables;
		// 1.04 (the hitch report: lighter table props, the same rhythm): new things are not placed all at once - a queue,
		// PropsPerFrame (4) a frame; coins and dice of the last hand are moved, not placed again
		struct Pending
		{
			int           table = 0;
			std::uint32_t base = 0;
			RE::NiPoint3  at;
			float         yaw = 0, scale = 1;
			int           face = 0;
		};
		std::vector<Pending> g_queue;
		int                  g_layTable = -1;   // the table Lay() works on (Put queues for it)
		RE::TESObjectCELL*        g_cell = nullptr;
		double                    g_next = 0;

		std::array<std::array<float, 3>, 3> AxisAngle(float x, float y, float z, float t)
		{
			const float c = std::cos(t), s = std::sin(t), C = 1 - c;
			return { { { c + x * x * C, x * y * C - z * s, x * z * C + y * s }, { y * x * C + z * s, c + y * y * C, y * z * C - x * s },
				{ z * x * C - y * s, z * y * C + x * s, c + z * z * C } } };
		}
		std::array<std::array<float, 3>, 3> FaceUp(int f)   // as dice.cpp (1 = +Z, 6 = -Z, 2 = +Y, 5 = -Y, 3 = +X, 4 = -X)
		{
			switch (f) {
			case 6: return AxisAngle(1, 0, 0, kPi);
			case 2: return AxisAngle(1, 0, 0, kPi / 2);
			case 5: return AxisAngle(1, 0, 0, -kPi / 2);
			case 3: return AxisAngle(0, 1, 0, -kPi / 2);
			case 4: return AxisAngle(0, 1, 0, kPi / 2);
			default: return AxisAngle(0, 0, 1, 0);
			}
		}

		void Place(TableProps& a_tp, std::uint32_t a_base, const RE::NiPoint3& a_at, float a_yaw, float a_scale, int a_face)
		{
			auto* base = Base(a_base);
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!base || !player) return;
			auto ref = player->PlaceObjectAtMe(base, false);
			if (!ref) return;
			ref->data.location = a_at;
			ref->data.angle = { 0.0f, 0.0f, a_yaw };
			ref->Update3DPosition(true);
			a_tp.props.push_back({ ref->GetHandle(), a_base, a_scale, a_face, false });
		}
		void Put(TableProps& a_tp, std::uint32_t a_base, const RE::NiPoint3& a_at, float a_yaw, float a_scale, int a_face = 0)
		{
			for (auto it = a_tp.pool.begin(); it != a_tp.pool.end(); ++it) {   // 1.04: one from the last hand
				if (it->base != a_base) continue;
				auto ref = it->ref.get();
				if (!ref) continue;
				ref->data.location = a_at;
				ref->data.angle = { 0.0f, 0.0f, a_yaw };
				ref->Update3DPosition(true);
				Prop p = *it;
				p.scale = a_scale; p.face = a_face; p.done = false;
				a_tp.pool.erase(it);
				a_tp.props.push_back(p);
				return;
			}
			if (g_layTable < 0 || Ini("PropsPerFrame", 4.0f) < 0.5f) { Place(a_tp, a_base, a_at, a_yaw, a_scale, a_face); return; }
			g_queue.push_back({ g_layTable, a_base, a_at, a_yaw, a_scale, a_face });
		}
		void DropQueue(int a_table)
		{
			std::erase_if(g_queue, [a_table](const Pending& q) { return a_table < 0 || q.table == a_table; });
		}
		void RunQueue()
		{
			const int n = (std::max)(1, int(Ini("PropsPerFrame", 4.0f)));
			int       done = 0;
			while (!g_queue.empty() && done < n) {
				const Pending q = g_queue.front();
				g_queue.erase(g_queue.begin());
				const auto it = g_tables.find(q.table);
				if (it == g_tables.end()) continue;
				Place(it->second, q.base, q.at, q.yaw, q.scale, q.face);
				++done;
			}
		}
		// once its 3D is there: the model's size and a die's face (on the root's children, as the games do)
		void Shape(Prop& a_p)
		{
			if (a_p.done) return;
			auto  ref = a_p.ref.get();
			auto* root = ref ? ref->Get3D() : nullptr;
			auto* node = root ? root->AsNode() : nullptr;
			if (!node) return;
			if (a_p.scale != 1.0f || a_p.face > 0) {
				const auto m = FaceUp(a_p.face);
				for (auto& child : node->GetChildren()) {
					if (!child) continue;
					if (a_p.face > 0)
						for (int i = 0; i < 3; ++i)
							for (int j = 0; j < 3; ++j) child->local.rotate.entry[i][j] = m[i][j];
					child->local.scale = a_p.scale;
				}
				RE::NiUpdateData ud{};
				root->Update(ud);
			}
			a_p.done = true;
		}
		void Delete(std::vector<Prop>& a_v)
		{
			for (auto& p : a_v)
				if (auto r = p.ref.get()) { r->Disable(); r->SetDelete(true); }
			a_v.clear();
		}
		void Clear(int a_table, TableProps& a_tp)
		{
			Delete(a_tp.props);
			Delete(a_tp.pool);
			DropQueue(a_table);
			a_tp.guests = -1;
		}
		// 1.04: a new hand - the coins and dice go to the pool (moved to the new hand), the cards are new
		void Recycle(int a_table, TableProps& a_tp)
		{
			DropQueue(a_table);
			Delete(a_tp.pool);
			const auto coin = L::kBase_BJ_COIN, die = L::kBase_DICE_DIE;
			for (auto& p : a_tp.props) {
				if (p.base == coin || p.base == die) a_tp.pool.push_back(p);
				else if (auto r = p.ref.get()) { r->Disable(); r->SetDelete(true); }
			}
			a_tp.props.clear();
		}
		void ClearAll()
		{
			for (auto& [t, tp] : g_tables) Clear(t, tp);
			g_tables.clear();
			g_queue.clear();
		}

		// things a load left on the tables (a save made while they lay there): every placed (FF...) card, deck, chip or
		// die in the cell is ours - no game runs when you come in
		void ClearLeftovers(RE::TESObjectCELL* a_cell)
		{
			std::vector<RE::FormID> bases{ FullId(L::kBase_BJ_COIN), FullId(L::kBase_DICE_DIE), FullId(L::kBase_BJ_DECK) };
			for (int d = 0; d < casino::decks::kDecks; ++d) {
				bases.push_back(FullId(casino::decks::Pack(d)));
				for (int i = 0; i < 52; ++i) bases.push_back(FullId(casino::decks::Card(d, i)));
			}
			std::sort(bases.begin(), bases.end());
			std::vector<RE::TESObjectREFR*> old;
			a_cell->ForEachReference([&](RE::TESObjectREFR* r) {
				if (r && (r->GetFormID() >> 24) == 0xFF && !r->IsDeleted() && r->GetBaseObject() &&
					std::binary_search(bases.begin(), bases.end(), r->GetBaseObject()->GetFormID()))
					old.push_back(r);
				return RE::BSContainer::ForEachResult::kContinue;
			});
			for (auto* r : old) { r->Disable(); r->SetDelete(true); }
			if (!old.empty()) logger::info("props: {} things left on the tables removed", old.size());
		}

		RE::TESObjectREFR* TableRef(int a_t)
		{
			const auto id = FullId(L::kTables[a_t].table);
			return id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(id) : nullptr;
		}

		// a game in progress: the deck / tray in the middle, in front of each guest (toward the middle from the chair)
		// cards or dice and a few chips; the dealer's cards at a card table
		void Lay(int a_t, TableProps& a_tp, const std::vector<int>& a_seats)
		{
			const auto& t = L::kTables[a_t];
			auto*       ref = TableRef(a_t);
			if (!ref) return;
			const Kind  k = KindOf(t.kind);
			// 0.1.38 (his note: no cards at the poker tables while you watch): the Hold'em felt is 64.15 .. 64.75 high - the cards
			// lay inside it at 64.1; on it at 64.8, as the real game (holdem.cpp)
			const float top = ref->GetPosition().z + (k == Kind::Holdem ? Ini("PropHoldemTop", 64.8f) : Ini("PropTableTop", 64.0f) + 0.1f);
			const int   deck = casino::decks::ForTable(a_t);
			const float cardS = k == Kind::Holdem ? 1.5f : 2.1f;
			// 0.1.38 (his note: the cards lie on each other): a card is about 4.6 wide (model) - side by side with a small gap
			const float cardStep = 4.6f * cardS + 0.9f;
			std::vector<int> used;
			auto card = [&]() {   // a card not out yet
				int c = 0;
				do c = RandInt(0, 51); while (std::find(used.begin(), used.end(), c) != used.end());
				used.push_back(c);
				return casino::decks::Card(deck, c);
			};
			const RE::NiPoint3 mid{ t.x, t.y, top };
			g_layTable = a_t;
			if (k != Kind::Dice) Put(a_tp, casino::decks::Pack(deck), { mid.x + 14.0f, mid.y + 10.0f, top + 0.4f }, RandF(-0.2f, 0.2f), 1.5f);
			for (int s : a_seats) {
				const auto& seat = t.seats[std::size_t(s)];
				float dx = seat.x - t.x, dy = seat.y - t.y;
				const float len = (std::max)(1.0f, std::hypot(dx, dy));   // (in brackets: the Windows max macro)
				dx /= len; dy /= len;
				const float px = -dy, py = dx;              // across, from the guest's view
				const float yaw = std::atan2(dx, dy);       // the cards face the guest
				const float in = Ini("PropDistance", 34.0f);
				const RE::NiPoint3 at{ t.x + dx * in, t.y + dy * in, top };
				if (k == Kind::Dice) {
					for (int i = 0; i < 5; ++i) {
						const float a = float(i - 2) * 3.0f + RandF(-0.4f, 0.4f), b = RandF(-1.5f, 1.5f);
						Put(a_tp, L::kBase_DICE_DIE, { at.x + px * a + dx * b, at.y + py * a + dy * b, top + 1.0f }, RandF(-kPi, kPi), 0.5f, RandInt(1, 6));
					}
				} else {
					const int n = k == Kind::Holdem ? 2 : RandInt(2, 3);
					for (int i = 0; i < n; ++i) {
						const float a = (float(i) - float(n - 1) * 0.5f) * cardStep;
						Put(a_tp, card(), { at.x + px * a, at.y + py * a, top + 0.05f * float(i) }, yaw + RandF(-0.12f, 0.12f), cardS);
					}
				}
				// the guest's chips beside the cards
				const int chips = RandInt(2, 5);
				const float side = k == Kind::Dice ? 13.0f : cardStep * 1.5f + 5.0f;   // 0.1.38: clear of the cards
				const RE::NiPoint3 cp{ at.x + px * side + dx * 6.0f, at.y + py * side + dy * 6.0f, top };
				for (int i = 0; i < chips; ++i) Put(a_tp, L::kBase_BJ_COIN, { cp.x + RandF(-0.3f, 0.3f), cp.y + RandF(-0.3f, 0.3f), top + 0.7f * float(i) }, RandF(-kPi, kPi), 1.0f);
			}
			if (k == Kind::Holdem) {   // the board: three to five cards in the middle
				const int n = RandInt(3, 5);
				for (int i = 0; i < n; ++i) Put(a_tp, card(), { mid.x + (float(i) - 2.0f) * cardStep, mid.y, top }, 0.0f, cardS);
			} else if (k == Kind::Cards && t.hasDealer) {   // the dealer's two cards, in front of the dealer
				float dx = t.dealerX - t.x, dy = t.dealerY - t.y;
				const float len = (std::max)(1.0f, std::hypot(dx, dy));   // (in brackets: the Windows max macro)
				dx /= len; dy /= len;
				for (int i = 0; i < 2; ++i) {
					const float a = (float(i) - 0.5f) * cardStep;
					Put(a_tp, card(), { t.x + dx * 30.0f - dy * a, t.y + dy * 30.0f + dx * a, top }, std::atan2(dx, dy), cardS);
				}
			}
			g_layTable = -1;
			Delete(a_tp.pool);   // (what the new hand did not need)
			a_tp.guests = int(a_seats.size());
			a_tp.redealAt = Now() + RandF(Ini("PropRedealMin", 25.0f), Ini("PropRedealMax", 50.0f));
		}
	}

	void ClearTable(int a_table)
	{
		if (auto it = g_tables.find(a_table); it != g_tables.end()) { Clear(a_table, it->second); g_tables.erase(it); }
	}

	void Reset()
	{
		g_tables.clear();   // (the load took them; leftovers are cleaned when you come into the cell)
		g_queue.clear();
		g_cell = nullptr;
		g_next = 0;
	}

	void Tick()
	{
		const double now = Now();
		RunQueue();   // 1.04
		for (auto& [t, tp] : g_tables) for (auto& p : tp.props) Shape(p);
		if (now < g_next) return;
		g_next = now + 1.0;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (cell != g_cell) {
			ClearAll();
			g_cell = cell;
			if (cell && cell->IsInteriorCell()) ClearLeftovers(cell);
			return;
		}
		if (!cell || Ini("TableProps", 1.0f) < 0.5f || !casino::seats::Ready()) { ClearAll(); return; }
		const int mine = casino::seats::PlayerTable();
		for (int i = 0; i < int(L::kTables.size()); ++i) {
			const auto& t = L::kTables[i];
			if (KindOf(t.kind) == Kind::None || FullId(t.cellId) != cell->GetFormID()) continue;
			std::vector<int> seats;
			if (i != mine)
				for (int s = 0; s < t.seatCount; ++s)
					if (casino::seats::GuestAt(i, s)) seats.push_back(s);
			auto& tp = g_tables[i];
			if (seats.empty()) { if (!tp.props.empty() || tp.guests >= 0) Clear(i, tp); continue; }
			if (tp.guests != int(seats.size()) || now >= tp.redealAt) {   // a new hand (or someone came / left)
				Recycle(i, tp);
				Lay(i, tp, seats);
			}
		}
	}
}
