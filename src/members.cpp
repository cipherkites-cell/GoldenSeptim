// The Golden Septim: membership and the house rules (0.1.25). See members.h.
#include "pch.h"

#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "members.h"
#include "gauntlet.h"   // 1.06: weapons allowed in the Gauntlet
#include "holdem.h"
#include "contests.h"
#include "fights.h"
#include "loan.h"
#include "range.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <format>
#include <map>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	bool  UiModeHeld();   // 1.06
	std::string IniText(const char* a_key, const char* a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	bool MemberPage(const std::string& a_json, bool a_show);
	bool MemberPageReady();
	void RentRoomNow();
	int  RoomPrice();
	void PlayUiSound(std::uint32_t a_formId, const char* a_name, float a_volume);   // 0.1.42
	void RunGame(std::function<void()> a_task);
}

namespace casino::members
{
	namespace
	{
		namespace L = casino::layout;

		constexpr int kLevels = 4;
		// 0.1.31 (his table plan): the table limit - Bronze plays the 10 and 25 tables, Silver every table (50, the slots to
		// 100), Gold and up the VIP salon too. The wheels and the fight bets have their own caps (WheelMax / FightMax).
		// 1.04 (his numbers after a player review: "the bets are too low, the membership grind too long"): the tables are
		// 20-200 (500 in the VIP) - Bronze 50, Silver 100, Gold 200, Platinum 5000 (the VIP's Hold'em); a level is yours
		// for free at its points, or bought early at the reception (Bronze: the entry fee)
		constexpr int kMaxBet[kLevels] = { 50, 100, 200, 5000 };
		constexpr int kPrice[kLevels] = { 100, 1000, 5000, 20000 };
		[[maybe_unused]] constexpr const char* kName[kLevels] = { "Bronze", "Silver", "Gold", "Platinum" };   // placeholders
		constexpr int kPoints[kLevels] = { 0, 500, 2500, 10000 };   // 1.04: the level comes by itself at these points (1 per 10 gold bet)

		int  g_level = 0;
		std::int64_t g_wagered = 0;   // 0.1.30: all gold you put on games (saved)
		std::int64_t g_won = 0;       // 0.1.30e: all gold the games paid you (saved)
		// 0.1.35: the Player's Ledger (saved, record v4)
		std::map<std::string, std::int64_t> g_stats;
		std::int64_t                        g_bestWin = 0;
		std::string                         g_bestWhat;
		bool                                g_ledger = false;   // the page shows the ledger (not the levels)
		bool g_pageOpen = false;
		std::string g_msg;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		bool On() { return casino::IniSetting("MembersOnly", 1.0f) > 0.5f; }
		int  LimitOf(int a_level)   // 1..4
		{
			const int i = std::clamp(a_level, 1, kLevels) - 1;
			return int(casino::IniSetting(("MemberMaxBet" + std::to_string(i + 1)).c_str(), float(kMaxBet[i])));
		}
		int PriceOf(int a_level)
		{
			const int i = std::clamp(a_level, 1, kLevels) - 1;
			return int(casino::IniSetting(("MemberPrice" + std::to_string(i + 1)).c_str(), float(kPrice[i])));
		}
		[[maybe_unused]] int PointsOf(int a_level)   // 0.1.30 (1.06: no levels by points any more)
		{
			const int i = std::clamp(a_level, 1, kLevels) - 1;
			return int(casino::IniSetting(("MemberPoints" + std::to_string(i + 1)).c_str(), float(kPoints[i])));
		}
		int GoldPerPoint() { return (std::max)(1, int(casino::IniSetting("MemberGoldPerPoint", 10.0f))); }
		int CapOf(const char* a_key, int a_level, const int (&a_def)[kLevels])   // 0.1.31: MemberWheelMax<n> / MemberFightMax<n>
		{
			const int i = std::clamp(a_level, 1, kLevels) - 1;
			return int(casino::IniSetting((std::string(a_key) + std::to_string(i + 1)).c_str(), float(a_def[i])));
		}
		constexpr int kWheelMax[kLevels] = { 100, 250, 500, 1000 }, kFightMax[kLevels] = { 1000, 1000, 1000, 1000 };   // 1.06 (his numbers): every fight and Pit bet up to 1000 (was 100-5000 by level)   // 1.04 (were 50-250 / 50-2000)
		int VipLevel() { return std::clamp(int(casino::IniSetting("MemberVipLevel", 3.0f)), 1, kLevels); }
		// what a level gives you (the clerk's page)
		std::string PerksOf(int a_level)
		{
			const int l = std::clamp(a_level, 1, kLevels);
			// 1.07b (his test: "we have only 1 membership - no need for the long lines about the limits"): one short line
			if (l >= kLevels) return "every table, the VIP salon and a guest room";
			// 1.04: the tables are 20 (one blackjack), 50, 100, 200 and the VIP's 500
			std::string tables = l == 1 ? "tables up to 50, Hold'em 10/20 and 25/50" : l == 2 ? "tables up to 100, Hold'em 50/100" :
			                     l == 3 ? "tables up to 200, Hold'em 100/200 and the VIP salon" : "every table, the VIP salon's 500 tables and its 250/500 Hold'em";
			return std::format("{}; wheels up to {}; fight bets up to {}; your guest room included", tables, CapOf("MemberWheelMax", l, kWheelMax),
				CapOf("MemberFightMax", l, kFightMax));
		}
		int PointsNow() { return int((std::min<std::int64_t>)(g_wagered / GoldPerPoint(), 2000000000)); }
		std::int64_t TitleAt() { return (std::max<std::int64_t>)(1, std::int64_t(casino::IniSetting("MemberTitleWon", 1000000.0f))); }
		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}

		// ---------------------------------------------------------------- the crosshair: what you look at
		enum Kind : int { kNone, kHallDoor, kClerk, kBookie, kChair, kRangeMaster, kBartender, kLender, kDanceHost, kVipDoor };   // 0.1.43: + the VIP Salon's door   // 0.1.36b: + the Dance Master   // 0.1.27: + the Pleasure Floor's bartender; 0.1.30: + the moneylender
		std::atomic<int>           g_kind{ kNone };
		std::atomic<int>           g_bet{ 0 };
		std::atomic<int>           g_shown{ 0 };   // (the table's own bet / buy-in, for the message)
		std::atomic<bool>          g_short{ false };   // 1.07b: you have less gold than the table's bet / buy-in (read on the main thread)
		std::atomic<std::uint32_t> g_ref{ 0 };

		bool IsClerk(RE::TESObjectREFR* a_ref)
		{
			if (auto* base = a_ref->GetBaseObject(); base && base->GetFormID() == Full(L::kBase_NPC_CLERK)) return true;
			if (a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
			const char* nm = a_ref->GetDisplayFullName();   // (a runtime copy of a templated NPC keeps the name)
			return nm && *nm && _stricmp(nm, casino::IniText("ClerkName", "Casino Clerk").c_str()) == 0;
		}
		int ChairBet(RE::TESObjectREFR* a_ref, int& a_shown)   // 0.1.25: what the chair's table asks of your membership
		{
			const auto id = a_ref->GetFormID();
			for (const auto& t : L::kTables)
				for (int s = 0; s < t.seatCount; ++s)
					if (t.bet > 0 && Full(t.seats[s].chair) == id) {
						a_shown = t.bet;
						// 0.1.31: on the Grand Tournament's day the Poker Room's tables all play it - its rule (HoldemTourneyLevel)
						if (casino::poker::GrandTourneyAt(int(&t - L::kTables.data())))
							return LimitOf(std::clamp(int(casino::IniSetting("HoldemTourneyLevel", 2.0f)), 1, kLevels));
						return TableNeed(t.kind, t.bet);
					}
			return 0;
		}
		void Classify(RE::TESObjectREFR* a_ref)
		{
			int kind = kNone, bet = 0, shown = 0;
			if (a_ref) {
				if (a_ref->GetFormID() == Full(L::kBase_DOOR_RECEPTION_HALL)) kind = kHallDoor;
				else if (a_ref->GetFormID() == Full(L::kBase_DOOR_VIP)) kind = kVipDoor;   // 0.1.43
				else if (IsClerk(a_ref)) kind = kClerk;
				else if (casino::fights::BookieRingOf(a_ref)) kind = kBookie;
				else if (casino::range::IsMaster(a_ref)) kind = kRangeMaster;
				else if (casino::contests::IsHost(a_ref)) kind = kBartender;
				else if (casino::loan::IsLender(a_ref)) kind = kLender;
				else if (casino::contests::IsDanceHost(a_ref)) kind = kDanceHost;   // 0.1.36b
				else if ((bet = ChairBet(a_ref, shown)) > 0) kind = kChair;
			}
			g_bet = bet;
			g_shown = shown;
			// 1.07b (his test: "you can still sit at the poker table without enough gold - then the camera locks and it
			// takes many clicks to leave"): a table you cannot pay for is not sat at (TableGoldCheck=0: as before)
			g_short = kind == kChair && shown > 0 && casino::IniSetting("TableGoldCheck", 1.0f) >= 0.5f && casino::Gold() < shown;
			g_ref = a_ref ? a_ref->GetFormID() : 0;
			g_kind = kind;
		}
		class CrosshairSink final : public RE::BSTEventSink<SKSE::CrosshairRefEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const SKSE::CrosshairRefEvent* a_event, RE::BSTEventSource<SKSE::CrosshairRefEvent>*) override
			{
				Classify(a_event ? a_event->crosshairRef.get() : nullptr);
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		// ---------------------------------------------------------------- the casino's cells (the no-weapons rule)
		bool InCasino()
		{
			static RE::FormID lastCell = 0;
			static bool       lastIn = false;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell = player ? player->GetParentCell() : nullptr;
			if (!cell) return false;
			if (cell->GetFormID() == lastCell) return lastIn;
			lastCell = cell->GetFormID();
			auto* file = cell->GetFile(0);   // the plugin that made the cell (CasinoNavmesh.esp only overrides them)
			lastIn = file && _stricmp(std::string(file->GetFilename()).c_str(), std::string(L::kPlugin).c_str()) == 0;
			return lastIn;
		}

		std::string LedgerJson();
		std::string PageJson()
		{
			std::string levels;
			// 1.06 (his wish: "no need ranks, just get membership and that unlocks all ranks"): one offer - the membership
			levels = std::format(R"({{"n":"{}","max":{},"price":{},"need":0,"perk":"{}"}})", Esc(LevelName(kLevels)), LimitOf(kLevels), PriceOf(1), Esc(PerksOf(kLevels)));
			std::string j = std::format(R"({{"level":{},"name":"{}","max":{},"gold":{},"levels":[{}],"msg":"{}","room":{},"points":{},"per":{},"won":{},"titleAt":{},"title":"{}","hasTitle":{})",
				g_level, Esc(g_level ? LevelName(g_level) : std::string("none")), g_level ? LimitOf(g_level) : 0, casino::Gold(), levels,
				Esc(g_msg), casino::RoomPrice(), PointsNow(), GoldPerPoint(), g_won, TitleAt(), Esc(TitleName()), HasTitle() ? "true" : "false");
			if (g_ledger) j += ",\"ledger\":" + LedgerJson();   // 0.1.35: the Player's Ledger
			return j + "}";
		}
		// 0.1.35: the Player's Ledger - {"ledger":{"rows":[[label, value], ...], "net":..}}
		std::string LedgerJson()
		{
			std::vector<std::pair<std::string, std::string>> rows;
			auto add = [&rows](std::string a_k, std::string a_v) { rows.push_back({ std::move(a_k), std::move(a_v) }); };
			add("Membership", g_level ? std::string("yes") : std::string("none"));   // 1.06
			add("Gold wagered", std::to_string(g_wagered));
			add("Gold won", std::to_string(g_won));
			add("Biggest win", g_bestWin > 0 ? std::format("{} gold{}", g_bestWin, g_bestWhat.empty() ? "" : " (" + g_bestWhat + ")") : std::string("-"));
			add("Slot pulls", std::format("{}  (jackpots: {})", Stat("slot_pulls"), Stat("jackpots")));
			add("Wheel spins", std::to_string(Stat("wheel_spins")));
			add("Blackjack hands", std::format("{}  (won: {})", Stat("bj_hands"), Stat("bj_wins")));
			add("Hold'em pots won", std::format("{}  (biggest: {} chips)", Stat("holdem_pots"), Stat("holdem_biggest")));
			add("Hold'em tournaments won", std::to_string(Stat("holdem_tourney_wins")));
			add("Your fights", std::format("{} won, {} lost", Stat("fight_wins"), Stat("fight_losses")));
			add("Fight tournaments won", std::to_string(Stat("fight_tourney_wins")));
			add("Arena Brawls won", std::to_string(Stat("brawl_wins")));
			add("Contests won", std::to_string(Stat("contest_wins")));
			add("Title", HasTitle() ? TitleName() : std::format("{} of {} gold won", g_won, TitleAt()));
			std::string j;
			for (auto& [k, v] : rows) j += std::format(R"({}["{}","{}"])", j.empty() ? "" : ",", Esc(k), Esc(v));
			return std::format(R"({{"rows":[{}],"net":{}}})", j, g_won - g_wagered);
		}
		void Refresh() { if (g_pageOpen) casino::MemberPage(PageJson(), false); }
		// 1.04: a new level - earned (the points) or bought (early, at the reception)
		void Promote(int a_next, bool a_earned)
		{
			g_level = a_next;
			g_msg = "You are now a member of the Golden Septim.";   // 1.07b (his test: a short line, no limits)   // 1.06: one membership
			(void)a_earned;
			// 0.1.30f: the clerk hands you the level's token (Bronze: copper, Silver: silver, Gold and Platinum: gold) -
			// a keepsake for now. MemberTokens=0: none
			if (casino::IniSetting("MemberTokens", 1.0f) > 0.5f) {
				const std::uint32_t tok = a_next == 1 ? L::kBase_TOKEN_C : a_next == 2 ? L::kBase_TOKEN_S : L::kBase_TOKEN_G;
				auto*               item = RE::TESForm::LookupByID<RE::TESBoundObject>(Full(tok));
				if (auto* player = RE::PlayerCharacter::GetSingleton(); item && player) {
					player->AddObjectToContainer(item, nullptr, 1, nullptr);
					g_msg += " Your gold token is in your pack.";
				}
			}
			casino::ShowHud(g_msg);
			// 1.06: no "new level" line any more (one membership: the joining dialogue is her line)   // 0.1.37 (the first level: her dialogue line)
			logger::info("members: you are a {} member now (limit {}, {})", LevelName(a_next), LimitOf(a_next), a_earned ? "earned" : "bought");
			Refresh();
		}
		// 1.04: every level whose points you have comes by itself (after a bet, and once after a load for older saves)
		void EarnLevels()   // 1.06: one membership - a save with any of the old levels has all of it
		{
			if (g_level > 0 && g_level < kLevels) {
				logger::info("members: the old level {} is the full membership now", g_level);
				g_level = kLevels;
			}
		}
		void Buy()
		{
			// 1.06 (his wish): one membership (MemberPrice1, 100 gold) opens everything at once
			if (g_level > 0) { EarnLevels(); g_msg = "You are a member already - everything is open to you."; return; }
			const int price = PriceOf(1);
			if (!casino::TakeGold(price)) { g_msg = std::format("A membership costs {} gold.", price); return; }
			Promote(kLevels, false);
		}
	}

	// -------------------------------------------------------------------- the levels
	int Level() { return g_level; }
	int Points() { return PointsNow(); }
	std::string TitleName() { return casino::IniText("MemberTitleName", "Legend of the Golden Septim"); }
	bool        HasTitle() { return g_won >= TitleAt(); }
	std::int64_t Stat(const char* a_key) { const auto it = g_stats.find(a_key ? a_key : ""); return it == g_stats.end() ? 0 : it->second; }
	void Note(const char* a_key, std::int64_t a_add)
	{
		if (a_key && *a_key) g_stats[a_key] += a_add;
	}
	bool Best(const char* a_key, std::int64_t a_value)
	{
		if (!a_key || !*a_key) return false;
		auto& v = g_stats[a_key];
		if (a_value <= v) return false;
		v = a_value;
		return true;
	}
	void AddWon(int a_gold, const char* a_what)
	{
		if (a_gold <= 0) return;
		// 0.1.42 (his pick): a coin sound on every win - the game's own "gold added" (ITMGoldUpSD), a big win
		// (CoinBigWin gold, 500) the coin pouch (ITMCoinPouchUp). CoinSound=0: off.
		if (casino::IniSetting("CoinSound", 1.0f) > 0.5f) {
			const bool big = a_gold >= int(casino::IniSetting("CoinBigWin", 500.0f));
			const float vol = casino::IniSetting("CoinVolume", 0.7f);
			casino::RunGame([big, vol]() { casino::PlayUiSound(big ? 0x000899AD : 0x0003E952, big ? "ITMCoinPouchUp" : "ITMGoldUpSD", vol); });
		}
		if (a_gold > g_bestWin) { g_bestWin = a_gold; g_bestWhat = a_what ? a_what : ""; }
		const bool had = HasTitle();
		g_won += a_gold;
		if (!had && HasTitle()) {
			casino::ShowHud(std::format("{} gold won at the Golden Septim. The house names you {}!", TitleAt(), TitleName()));
			logger::info("members: {} gold won - the title is yours", g_won);
		}
	}
	void AddWagered(int a_gold)
	{
		if (a_gold <= 0) return;
		const int before = PointsNow();
		g_wagered += a_gold;
		const int after = PointsNow();
		if (!On() || g_level <= 0 || g_level >= kLevels) return;
		(void)before; (void)after;
		EarnLevels();   // 1.04: the level comes by itself
	}
	int MaxBet() { return !On() ? 1000000 : g_level ? LimitOf(g_level) : 0; }
	int WheelMax() { return !On() ? 1000000 : g_level ? CapOf("MemberWheelMax", g_level, kWheelMax) : 0; }   // 0.1.31
	int FightMax() { return !On() ? 1000000 : g_level ? CapOf("MemberFightMax", g_level, kFightMax) : 0; }   // 0.1.31
	bool CanPlayVip(bool a_tell)   // 0.1.31: the VIP salon's games (its slots; its Hold'em table needs Gold by its blinds too)
	{
		if (!On() || g_level >= VipLevel()) return true;
		if (a_tell) casino::ShowHud("The VIP salon's games are for members.");   // 1.06
		return false;
	}
	std::string LevelName(int a_level)
	{
		if (a_level < 1 || a_level > kLevels) return "none";
		return casino::IniText("MemberName", "Member");   // 1.06 (his wish): one membership, no level names
	}
	int TableNeed(std::string_view a_kind, int a_bet)
	{
		// 0.1.31 (his plan): Hold'em by its blinds - 1/2 Bronze, 5/10 Silver, bigger (25/50, the VIP's 50/100) Gold;
		// 1.04: every other table by its bet (Liar's Dice too - its tables are 50 / 100 / 200 now, not half price)
		// 1.04 (his plan: "1/2 too low" - the Poker Room 10/20 .. 100/200, the VIP 250/500): a Hold'em table needs its big
		// blind within your limit, as every table its bet - Bronze 10/20 and 25/50, Silver 50/100, Gold 100/200, Platinum 250/500
		if (a_kind.starts_with("holdem")) return a_bet / (std::max)(1, int(casino::IniSetting("HoldemBuyInBB", 20.0f)));
		return a_bet;
	}
	bool CanPlayTable(std::string_view a_kind, int a_bet, bool a_tell) { return CanPlay(TableNeed(a_kind, a_bet), a_tell, a_bet); }
	bool CanPlay(int a_bet, bool a_tell, int a_shown)
	{
		if (!On()) return true;
		if (g_level == 0) {
			if (a_tell) casino::ShowHud(std::format("Members only. The clerk at the reception sells memberships ({} gold).", PriceOf(1)));   // 1.06
			return false;
		}
		if (a_bet <= LimitOf(g_level)) return true;
		if (a_tell) {
			int need = kLevels;
			for (int l = 1; l <= kLevels; ++l) if (LimitOf(l) >= a_bet) { need = l; break; }
			casino::ShowHud(std::format("This table ({} gold) is for members - the clerk at the reception sells memberships.", a_shown > 0 ? a_shown : a_bet));   // 1.06
		}
		return false;
	}

	// -------------------------------------------------------------------- the clerk's page
	void OpenPage()
	{
		if (!casino::MemberPageReady()) {   // no Magelight page: buy the next level at once
			if (g_level == 0) { Buy(); casino::ShowHud(g_msg); }
			else casino::ShowHud("You are a member - everything is open to you.");   // 1.07b   // 1.06
			return;
		}
		g_msg.clear();
		g_ledger = false;
		g_pageOpen = casino::MemberPage(PageJson(), true);
	}
	void OpenLedger()   // 0.1.35: the Player's Ledger on the clerk's desk
	{
		if (!casino::MemberPageReady()) {
			casino::ShowHud(std::format("Your ledger: {} gold wagered, {} gold won, biggest win {} gold.", g_wagered, g_won, g_bestWin));
			return;
		}
		g_msg.clear();
		g_ledger = true;
		g_pageOpen = casino::MemberPage(PageJson(), true);
	}
	bool IsClerkRef(RE::TESObjectREFR* a_ref) { return a_ref && IsClerk(a_ref); }
	int  JoinPrice() { return PriceOf(1); }
	void JoinFromTalk()
	{
		if (g_level > 0) return;
		Buy();   // (Bronze: no points needed; it takes the price, or says why not)
		if (!g_msg.empty() && g_level == 0) casino::ShowHud(g_msg);
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !IsClerk(a_ref)) return false;
		OpenPage();
		return true;
	}
	bool OnMessage(const std::string& a_msg)
	{
		if (a_msg == "close") { g_pageOpen = false; g_ledger = false; casino::MemberPage("", false); return true; }
		if (a_msg == "buy") { Buy(); Refresh(); return true; }
		if (a_msg == "room") { g_pageOpen = false; casino::MemberPage("", false); casino::RentRoomNow(); return true; }
		return false;
	}

	// -------------------------------------------------------------------- the guard (seats.cpp's input hook)
	bool GuardWants()
	{
		switch (g_kind.load()) {
		case kHallDoor: return On() && g_level == 0;
		case kVipDoor: return On() && g_level < VipLevel() && casino::IniSetting("VipDoorLocked", 1.0f) > 0.5f;   // 0.1.43 (his wish)
		case kClerk:
		case kBookie:
		case kRangeMaster:
		case kBartender:
		case kLender: return casino::IniSetting("TalkFirst", 1.0f) < 0.5f;   // their pages open at once - 0.1.31: unless they talk first (the dialogue)
		case kChair: return !CanPlay(g_bet.load(), false) || g_short.load();   // 1.07b: + not enough gold
		case kDanceHost: return casino::IniSetting("TalkFirst", 1.0f) < 0.5f;   // 0.1.36b: talking to her opens the dance contest (1.07: she talks first now)
		default: return false;
		}
	}
	bool GuardTake(bool a_down)
	{
		const int           kind = g_kind.load(), bet = g_bet.load(), shown = g_shown.load();
		const std::uint32_t ref = g_ref.load();
		if (a_down)
			if (auto* tasks = SKSE::GetTaskInterface())
				tasks->AddTask([kind, bet, shown, ref]() {
					auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(ref);
					switch (kind) {
					case kHallDoor:
						// 1.06 (his test: "clerk is missing in new save, so can't enter casino"): the door itself offers the
						// membership now, so nobody is locked out when the clerk is not at her desk
						casino::ShowHud(std::format("Members only past this door. A membership is {} gold.", PriceOf(1)));
						if (casino::IniSetting("DoorSellsMembership", 1.0f) >= 0.5f) {
							if (auto* c = RE::TESForm::LookupByID<RE::Actor>(Full(L::kBase_REF_CLERK))) {
								auto*       chair = c->GetLinkedRef(nullptr);
								const auto  p = c->GetPosition();
								const float away = chair ? p.GetDistance(chair->GetPosition()) : 0.0f;
								logger::info("members: the clerk is {}{}{}, {:.0f} from her chair ({:.0f}, {:.0f}, {:.0f})", c->IsDead() ? "dead" : "alive",
									c->IsDisabled() ? ", switched off" : "",
									c->GetParentCell() ? std::format(", in {}", c->GetParentCell()->GetFormEditorID()) : std::string(", in no cell"), away, p.x, p.y, p.z);
								// 1.07: she is persistent now - wherever she is, she is put back at her desk (switched on, alive)
								const bool lost = c->IsDead() || c->IsDisabled() || !chair || c->GetParentCell() != chair->GetParentCell() || away > 150.0f;
								if (lost && chair && casino::IniSetting("ClerkBringBack", 1.0f) >= 0.5f && !c->IsInCombat()) {
									if (c->IsDisabled()) c->Enable(false);
									if (c->IsDead()) c->Resurrect(false, true);
									c->MoveTo(chair);
									logger::info("members: the clerk is brought back to her desk");
								}
							} else logger::warn("members: the clerk's reference is not in the game");
							OpenPage();
						}
						break;
					case kVipDoor:   // 0.1.43 (his wish: the VIP Salon opens with Gold)
						casino::ShowHud("The VIP Salon is for members. The clerk at the reception sells memberships.");   // 1.06
						break;
					case kClerk: OpenPage(); break;
					case kBookie: if (r) casino::fights::OnActivate(r); break;
					case kRangeMaster: if (r) casino::range::OnActivate(r); break;
					case kBartender: casino::contests::OpenMenu(); break;
				case kLender: casino::loan::OpenPage(); break;   // 0.1.30
					case kDanceHost: casino::contests::OpenDance(); break;   // 0.1.36b
					case kChair:
						if (CanPlay(bet, true, shown) && shown > 0 && casino::Gold() < shown)   // 1.07b
							casino::ShowHud(std::format("You need {} gold to play at this table.", shown));
						break;
					default: break;
					}
				});
		return true;   // the press (down, held and up) never reaches the game
	}

	// -------------------------------------------------------------------- no weapons, no magic (his rule)
	void Tick()
	{
		static double next = 0, toldAt = 0;
		const double now = Now();
		if (now < next) return;
		next = now + 0.25;
		EarnLevels();   // 1.04: a save with the points but the old level (bought-only) gets its levels
		const bool rule = casino::IniSetting("CasinoNoWeapons", 1.0f) >= 0.5f && InCasino() && !casino::fights::PlayerInBout() && !casino::range::BowAllowed() && !casino::pit::GauntletOn();   // 1.06: + the Gauntlet
		// 1.06 (his test: "when you are in first person, you can still use magic or weapons anywhere"): the check below
		// only put a drawn weapon away - in first person that did not hold. Now the game's own lock is on as well: no
		// drawing, no attacks, no casting while the rule holds (off again for your bouts, the brawl, the Range, the
		// Gauntlet and outside the casino). Anything else that switches the controls on again is undone on the next check.
		{
			static bool   locked = false;
			auto*         cm = RE::ControlMap::GetSingleton();
			bool          lock = rule && casino::IniSetting("CasinoNoWeaponsLock", 1.0f) >= 0.5f;
			// 1.07b (his test: "after the sword fight, in first person my fists stay up and I can't do anything"): the lock
			// switches off the fighting keys - R (put your weapon away) is one of them. Locked with the hands still out, you
			// stayed so for good (in first person the game does not put them away for us). Now, while your weapon or fists
			// are out, the lock waits (R works): we put them away, and lock once they are down.
			if (auto* pl = RE::PlayerCharacter::GetSingleton(); lock && pl) {
				auto* ps = pl->AsActorState();
				if (ps && ps->GetWeaponState() != RE::WEAPON_STATE::kSheathed) {
					lock = false;
					pl->DrawWeaponMagicHands(false);
				}
			}
			if (cm) {
				if (lock && cm->IsFightingControlsEnabled()) {
					cm->ToggleControls(RE::ControlMap::UEFlag::kFighting, false, false);
					if (!locked) logger::info("members: fighting controls off (the casino's rule)");
					locked = true;
				} else if (!lock && locked) {
					cm->ToggleControls(RE::ControlMap::UEFlag::kFighting, true, false);
					locked = false;
					logger::info("members: fighting controls on again");
				} else if (!lock && !locked && InCasino() && !cm->IsFightingControlsEnabled() && !casino::UiModeHeld() &&
				           ((fights::PlayerInBout() && !fights::PlayerWaitsForBell()) || range::BowAllowed() || pit::GauntletOn())) {
					// 1.06 (sword on his back in the Gauntlet): a page that closed put back the controls it saw when it
					// opened - our lock - after the lock had already been let go; where you may fight, fighting comes back
					cm->ToggleControls(RE::ControlMap::UEFlag::kFighting, true, false);
					logger::info("members: fighting controls on again (a page had put the lock back)");
				}
			}
		}
		if (!rule) return;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* st = player ? player->AsActorState() : nullptr;
		if (!st) return;
		// 1.07b (his test: "stuck in the fight stance - in first person my hands are up like blocking, I can't do
		// anything"): you went down blocking with the lent shield; the shield went back to the house and the fighting
		// lock came on before the block was let go, so the game never saw the button come up. Now the block is let go and
		// a weapon half drawn (or half put away) is put away too.
		if (st->actorState2.wantBlocking || player->IsBlocking()) {
			st->actorState2.wantBlocking = 0;
			player->NotifyAnimationGraph("blockStop");
			logger::info("members: your block let go (the casino's rule)");
		}
		if (const auto ws = st->GetWeaponState(); ws == RE::WEAPON_STATE::kWantToDraw || ws == RE::WEAPON_STATE::kDrawing) {
			player->DrawWeaponMagicHands(false);
			return;
		}
		if (!st->IsWeaponDrawn()) return;
		// 0.1.37: the guard says it (a spell in a hand: the spell line), if he is in the room
		{
			auto* r = player->GetEquippedObject(false);
			auto* l = player->GetEquippedObject(true);
			const bool spell = (r && r->Is(RE::FormType::Spell)) || (l && l->Is(RE::FormType::Spell));
			casino::voice::Staff(L::kBase_REF_GUARD, spell ? L::kBase_VOICE_GUARD_SPELL : L::kBase_VOICE_GUARD_WEAPON, 8.0f);
		}
		player->DrawWeaponMagicHands(false);
		if (now - toldAt > 4.0) {
			toldAt = now;
			casino::ShowHud("No weapons and no magic in the Golden Septim.");
		}
	}

	void Init()
	{
		static CrosshairSink sink;
		if (auto* src = SKSE::GetCrosshairRefEventSource()) {
			src->AddEventSink(&sink);
			logger::info("members: crosshair listener on (members only: {})", On() ? "yes" : "no");
		} else logger::warn("members: no crosshair events - the hall door is not guarded");
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kSaveRecord, 5)) return;   // (0.1.31: the lottery is gone again; v4 was never released. v5 0.1.35: the ledger)
		const std::int32_t level = g_level;
		a_intfc->WriteRecordData(level);
		const std::int64_t wagered = g_wagered;   // v2
		a_intfc->WriteRecordData(wagered);
		const std::int64_t won = g_won;   // v3 (0.1.30e)
		a_intfc->WriteRecordData(won);
		auto writeText = [a_intfc](const std::string& a_text) {   // v5 (0.1.35): the ledger
			const auto n = static_cast<std::uint32_t>((std::min)(a_text.size(), std::size_t(200)));
			a_intfc->WriteRecordData(n);
			if (n) a_intfc->WriteRecordData(a_text.data(), n);
		};
		const std::int64_t best = g_bestWin;
		a_intfc->WriteRecordData(best);
		writeText(g_bestWhat);
		const auto count = static_cast<std::uint32_t>(g_stats.size());
		a_intfc->WriteRecordData(count);
		for (const auto& [k, v] : g_stats) { writeText(k); const std::int64_t val = v; a_intfc->WriteRecordData(val); }
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
	{
		std::int32_t level = 0;
		a_intfc->ReadRecordData(level);
		g_level = std::clamp(int(level), 0, kLevels);
		std::int64_t wagered = 0;
		if (a_version >= 2) a_intfc->ReadRecordData(wagered);
		g_wagered = (std::max<std::int64_t>)(0, wagered);
		std::int64_t won = 0;
		if (a_version >= 3) a_intfc->ReadRecordData(won);
		g_won = (std::max<std::int64_t>)(0, won);
		g_stats.clear(); g_bestWin = 0; g_bestWhat.clear();
		if (a_version >= 5) {
			auto readText = [a_intfc]() {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				std::string t(std::size_t((std::min)(n, 200u)), '\0');
				if (!t.empty()) a_intfc->ReadRecordData(t.data(), std::uint32_t(t.size()));
				return t;
			};
			a_intfc->ReadRecordData(g_bestWin);
			g_bestWhat = readText();
			std::uint32_t count = 0;
			a_intfc->ReadRecordData(count);
			for (std::uint32_t i = 0; i < count && i < 500; ++i) {
				const std::string k = readText();
				std::int64_t      v = 0;
				a_intfc->ReadRecordData(v);
				if (!k.empty()) g_stats[k] = v;
			}
		}
		logger::info("members: membership read: {}, {} gold wagered ({} points)", LevelName(g_level), g_wagered, PointsNow());
	}
	void Reset()
	{
		g_level = 0;
		g_wagered = 0;
		g_won = 0;
		g_stats.clear();
		g_bestWin = 0;
		g_bestWhat.clear();
		g_pageOpen = false;
		g_kind = kNone;
	}
}
