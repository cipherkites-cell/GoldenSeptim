// The Golden Septim: the extras (0.1.36b). See extras.h.
#include "pch.h"
#include "lang.h"   // 0.1.43
#include "layout_gen.h"
#include "extras.h"
#include "MagelightUI_API.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <filesystem>
#include <format>
#include <regex>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
	void  AddGold(int a_amount);
	void  PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);   // main.cpp (1.02: the gamepad on a page)
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
	bool FightHudVisible();   // main.cpp
}
namespace casino::crowd { void Cheer(const RE::NiPoint3& a_at, int a_size, bool a_force); }

namespace casino::extras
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
		float Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		bool IsBase(RE::TESObjectREFR* a_ref, std::uint32_t a_local)
		{
			auto* b = a_ref ? a_ref->GetBaseObject() : nullptr;
			return b && a_local && b->GetFormID() == Full(a_local);
		}
		RE::TESObjectREFR* Ref(std::uint32_t a_local) { return a_local ? RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(a_local)) : nullptr; }
		float Today()
		{
			auto* cal = RE::Calendar::GetSingleton();
			return cal ? cal->GetDaysPassed() : 0.0f;
		}
		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}
		std::mt19937 g_rng{ std::random_device{}() };

		// ---------------------------------------------------------------- saved
		struct NewsItem { float day = 0; std::string text; };
		int                  g_jackpot = -1;   // -1 = not started (JackpotSeed)
		int                  g_cups = 0, g_plaques = 0;
		bool                 g_belt = false;
		std::deque<NewsItem> g_news;           // the newest last (NewsKeep)
		bool                 g_applyTrophies = true;

		// ---------------------------------------------------------------- the pages
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_toast = 0, g_gazette = 0;
		bool                     g_toastReady = false, g_gazetteReady = false, g_gazetteOpen = false;
		std::vector<std::string> g_toastPending;   // (sent once the page is ready)
		std::vector<std::string> g_events;         // 0.1.38: this week's events (from main.cpp) for the Gazette's Events box

		std::string PagePath(const wchar_t* a_file)
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / a_file).u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
		// the look of the place you are in: arena (Fight Club, Arena), rose (Pleasure Floor, spring), gold (the rest)
		const char* Theme()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* cell = p ? p->GetParentCell() : nullptr;
			if (!cell) return "gold";
			const auto id = cell->GetFormID();
			if (id == Full(L::kBase_CELL_F2) || id == Full(L::kBase_CELL_AR)) return "arena";
			if (id == Full(L::kBase_CELL_F3) || id == Full(L::kBase_CELL_SPRING)) return "rose";
			return "gold";
		}
		bool InCasino()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* cell = p ? p->GetParentCell() : nullptr;
			if (!cell || !cell->IsInteriorCell()) return false;
			const char* ed = cell->GetFormEditorID();
			// (our cells: the Casino* editor ids; without an editor id - e.g. no po3 Tweaks - the announcer shows anywhere)
			return !ed || !*ed || std::string_view(ed).starts_with("Casino");
		}
		void Send(ML::ViewId a_view, const std::string& a_js)
		{
			if (g_ui && a_view) g_ui->InvokeJS(a_view, a_js.c_str());
		}

		// ---------------------------------------------------------------- trophies
		void ApplyTrophies()
		{
			const std::uint32_t cups[3] = { L::kBase_REF_TROPHY_CUP1, L::kBase_REF_TROPHY_CUP2, L::kBase_REF_TROPHY_CUP3 };
			const std::uint32_t plaques[3] = { L::kBase_REF_TROPHY_PLAQUE1, L::kBase_REF_TROPHY_PLAQUE2, L::kBase_REF_TROPHY_PLAQUE3 };
			const auto set = [](std::uint32_t a_local, bool a_on) {
				if (!a_local) return;   // 0.1.38: not placed (the trophy room is off for now)
				auto* r = Ref(a_local);
				if (!r) return;
				if (a_on && r->IsDisabled()) r->Enable(false);
				else if (!a_on && !r->IsDisabled()) r->Disable();
			};
			for (int i = 0; i < 3; ++i) set(cups[i], g_cups > i);
			for (int i = 0; i < 3; ++i) set(plaques[i], g_plaques > i);
			set(L::kBase_REF_CHAMP_BELT, g_belt);
			g_applyTrophies = false;
		}

		// ---------------------------------------------------------------- the Gazette
		const char* kMonths[12] = { "Morning Star", "Sun's Dawn", "First Seed", "Rain's Hand", "Second Seed", "Midyear",
			"Sun's Height", "Last Seed", "Hearthfire", "Frostfall", "Sun's Dusk", "Evening Star" };
		std::string Ordinal(int a_n)
		{
			const int t = a_n % 100;
			const char* s = (t >= 11 && t <= 13) ? "th" : a_n % 10 == 1 ? "st" : a_n % 10 == 2 ? "nd" : a_n % 10 == 3 ? "rd" : "th";
			return std::to_string(a_n) + s;
		}
		std::string DateText()
		{
			auto* cal = RE::Calendar::GetSingleton();
			if (!cal) return {};
			const int m = std::clamp(int(cal->GetMonth()), 0, 11);
			return std::format("{} of {}, 4E {}", Ordinal((std::max)(1, int(cal->GetDay()))), kMonths[m], cal->GetYear());
		}
		// (house gossip: printed, nobody says it - it changes every week)
		const char* kGossip[] = {
			"A guest swears the third reel of the Dwemer slots hums when a jackpot is near. The staff only smile.",
			"The Masseuse at Dibella's Spring is booked until dawn most nights. Ask early.",
			"Someone has been practising the mead slide after closing. The bar top bears the marks.",
			"The band is learning a new tune. Rumour says it is a love song for a certain croupier.",
			"A merchant from Cyrodiil lost his cart at the dice tables and won it back at Six Bones. He left on foot anyway.",
			"The Range Master says the moving target is not rigged. The moving target says nothing.",
			"Three sweetrolls were found under a chair on the Pleasure Floor. The sweetroll champion denies everything.",
			"A bard claims to have written a song about the shell game. It is very long and the ending is not happy.",
			"The Fight Club's fighters train at dawn. The guests in the rooms above have noticed.",
			"The cashier has started keeping a second ledger. It lists who tips the croupiers.",
			"A traveller asked for a room with a view. He was given the one next to the bar.",
			"Dibella's statue was polished this week. Some say the goddess smiled at the polisher.",
			"The bookie's odds on the old champion have never been longer. The old champion has never been angrier.",
			"A guest lost his boots at Liar's Dice. He was wearing two pairs, so nobody worried.",
			"The lute player at the spring takes requests, but only for the same four tunes.",
			"The staff are asked to stop betting on which guest falls asleep at the tables first.",
		};
		std::string GazetteJson()
		{
			const float today = Today();
			const int   week = int(today / 7.0f) + 1;
			std::string news;
			int         n = 0;
			for (auto it = g_news.rbegin(); it != g_news.rend() && n < int(Ini("GazetteLines", 12.0f)); ++it) {
				if (today - it->day > 7.5f) break;
				news += std::format(R"({}"{}")", n ? "," : "", Esc(it->text));
				++n;
			}
			std::string gossip;
			const int   ng = int(std::size(kGossip));
			for (int k = 0; k < 3; ++k) gossip += std::format(R"({}"{}")", k ? "," : "", Esc(kGossip[(week * 5 + k * 7) % ng]));
			std::string events;
			for (std::size_t k = 0; k < g_events.size(); ++k) events += std::format(R"({}"{}")", k ? "," : "", Esc(g_events[k]));
			return std::format(R"({{"week":{},"date":"{}","jackpot":{},"cups":{},"plaques":{},"belt":{},"news":[{}],"gossip":[{}],"events":[{}]}})",
				week, Esc(DateText()), Ini("Jackpot", 0.0f) > 0.5f ? Jackpot() : -1, g_cups, g_plaques, g_belt ? "true" : "false", news, gossip, events);
		}
		void OpenGazette()
		{
			if (!g_ui || !g_gazette || !g_gazetteReady) {
				casino::extras::Toast("The Gazette could not be opened.");   // 0.1.43 (no Grand Jackpot)
				return;
			}
			Send(g_gazette, "window.gsGazette && window.gsGazette(" + GazetteJson() + ")");
			g_ui->ShowView(g_gazette, true);
			if (g_ui->RequestUIMode(g_gazette, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_gazette, false); return; }
			g_gazetteOpen = true;
		}
		void CloseGazette()
		{
			if (!g_ui || !g_gazette || !g_gazetteOpen) return;
			g_gazetteOpen = false;
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_ui->ShowView(g_gazette, false);
		}
	}

	// ==================================================================== the announcer
	// 0.1.38 (his note: 4-10 banners at once, NPC records, small things): only the big things get a banner. Key hints,
	// "wait" notes, bets laid, the dealer's shuffle, NPCs coming and going - the game panels show those - only go to the log.
	// AnnouncerAll=1 shows everything again.
	bool Quiet(const std::string& a_text)
	{
		static const std::regex kQuiet(
			R"(^(Wait (for|until) |Keys: |Dice: |Hold'em: your cards|Liar's Dice: |Closer to 21|Where is the septim|The keys play again|)"
			R"(The dealer shuffles|Twenty-One!$|Bust: \d+\.$|To leave the table|The table is waiting|The blinds go up|The final table|)"
			R"(The Golden Septim - Fight Club|Champion of the Pit \(|No (fist|sword) champion|Only the practice sword|Fists only in the ring|)"
			R"(No armour in the ring|A cup for your room|Another plaque for your room|The Champion's Belt waits)|)"
			R"(( gold bet\.$| gold on the table\.$| gold in the pot\.$| is out of gold and leaves| is out\.$| plays? too: a pot)|)"
			// 1.01 (his wish: no banner for every round - the game's own panel shows these lines)
			R"(^(Twenty-One (for both|for the house)|Bust: \d+\. You lost|Dealer (busts|has)|\d+ against \d+\.|Both \d+\.|Twenty-One! You won).* You have \d+ gold\.$|)"
			R"(^Double: \d+ more gold|^\d+ in a row! (You win|Take)|^Not this one\. You lost|)"
			R"(^You win the pot: \d+ gold!|wins the pot of \d+ gold\. You lost|^You won \d+ gold! You have|^The house wins\. You lost|^You are out of dice\. You lost|)"
			R"(^You win \d+ chips)",   // (Kynareth's Wheel keeps its banner: its symbols are small on the wheel)
			std::regex::optimize);
		return std::regex_search(a_text, kQuiet);
	}
	namespace
	{
		std::deque<std::string> g_held;   // banners that came while a page was open (shown when it closes)
		bool PageOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->GameIsPaused();
		}
	}
	bool Toast(const std::string& a_text)
	{
		if (!g_ui || !g_toast || Ini("Announcer", 1.0f) < 0.5f || !InCasino()) return false;
		if (Ini("AnnouncerAll", 0.0f) < 0.5f && Quiet(a_text)) { logger::info("HUD (quiet): {}", a_text); return true; }
		if (Ini("GameNotifications", 1.0f) >= 0.5f) {   // 1.06 (his wish): the game's own top-left line, not the banner in the middle
			RE::SendHUDMessage::ShowHUDMessage(casino::lang::Tr(a_text).c_str());
			logger::info("HUD: {}", a_text);
			return true;
		}
		if (PageOpen() && !casino::FightHudVisible()) {   // a page is open: the banner waits (2 at most)
			if (std::find(g_held.begin(), g_held.end(), a_text) == g_held.end()) g_held.push_back(a_text);
			while (g_held.size() > 2) g_held.pop_front();
			return true;
		}
		const std::string js = std::format(R"(window.gsToast && window.gsToast({{"t":"{}","th":"{}","s":{:.2f},"low":{}}}))", Esc(a_text), Theme(),
			std::clamp(Ini("AnnouncerSeconds", 3.5f), 1.5f, 15.0f), casino::FightHudVisible() ? "true" : "false");   // (low: under the fight bar)
		if (!g_toastReady) { if (g_toastPending.size() < 2) g_toastPending.push_back(js); }
		else Send(g_toast, js);
		g_ui->ShowView(g_toast, true);
		return true;
	}
	void ShowGazette(const std::vector<std::string>& a_events) { if (!a_events.empty()) g_events = a_events; OpenGazette(); }
	void FlushHeld()
	{
		if (g_held.empty() || PageOpen()) return;
		auto held = std::move(g_held); g_held.clear();
		for (const auto& t : held) Toast(t);
	}
	void BigCall(const std::string& a_title, const std::string& a_sub, bool a_ko)
	{
		if (!g_ui || !g_toast || !g_toastReady || Ini("Announcer", 1.0f) < 0.5f || Ini("AnnouncerBig", 1.0f) < 0.5f) return;
		Send(g_toast, std::format(R"(window.gsBig && window.gsBig({{"t":"{}","s":"{}","ko":{},"th":"{}"}}))", Esc(a_title), Esc(a_sub),
			a_ko ? "true" : "false", Theme()));
		g_ui->ShowView(g_toast, true);
	}

	// ==================================================================== the Grand Jackpot
	int Jackpot()
	{
		if (g_jackpot < 0) g_jackpot = int(Ini("JackpotSeed", 1000.0f));
		return g_jackpot;
	}
	int JackpotPull(int a_bet, bool a_guest, const std::string& a_who)
	{
		if (Ini("Jackpot", 0.0f) < 0.5f || a_bet <= 0) return 0;   // 0.1.43 (his rule): off - the reels' x1000 is the jackpot
		Jackpot();
		g_jackpot += (std::max)(1, int(std::lround(a_bet * std::clamp(Ini("JackpotShare", 0.05f), 0.0f, 0.5f))));
		// the chance grows with the bet: JackpotOddsPerGold = "1 in N per gold" (a 10 gold pull: 1 in N / 10)
		const double odds = (std::max)(50.0, double(Ini("JackpotOddsPerGold", 25000.0f)) / a_bet) * (a_guest ? 3.0 : 1.0);
		if (std::uniform_real_distribution<double>(0.0, 1.0)(g_rng) * odds >= 1.0) return 0;
		const int won = g_jackpot;
		g_jackpot = int(Ini("JackpotSeed", 1000.0f));
		if (!a_guest) {
			casino::AddGold(won);
			BigCall("Grand Jackpot", std::format("{} gold!", won));
			News(std::format("You took the Grand Jackpot: {} gold!", won));
		} else News(std::format("{} took the Grand Jackpot: {} gold.", a_who.empty() ? std::string("A guest") : a_who, won));
		if (auto* p = RE::PlayerCharacter::GetSingleton()) casino::crowd::Cheer(p->GetPosition(), 2, true);
		logger::info("extras: the Grand Jackpot ({} gold) to {}", won, a_guest ? a_who : std::string("you"));
		return won;
	}

	// ==================================================================== trophies, news
	void WonContest(const std::string& a_what)
	{
		++g_cups;
		g_applyTrophies = true;
		News(std::format("You won the {}.", a_what));
		if (g_cups <= 3 && Ini("Trophies", 0.0f) > 0.5f) Toast(std::format("A cup for your room: the {}.", a_what));
	}
	void WonTournament(const std::string& a_what)
	{
		++g_plaques;
		const bool first = !g_belt;
		g_belt = true;
		g_applyTrophies = true;
		News(std::format("You won the {} and the title Champion of the Pit.", a_what));
		if (Ini("Trophies", 0.0f) > 0.5f) Toast(first ? "The Champion's Belt waits for you in your room." : "Another plaque for your room.");
	}
	void News(const std::string& a_text)
	{
		g_news.push_back({ Today(), a_text });
		while (g_news.size() > std::size_t(std::clamp(Ini("NewsKeep", 60.0f), 10.0f, 300.0f))) g_news.pop_front();
	}

	// ==================================================================== setup, events, tick
	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		{   // the announcer: full screen, takes no input, over the HUD
			const std::string page = PagePath(L"toast.html");
			ML::ViewDesc      vd{};
			vd.size = sizeof(vd);
			vd.name = "toast";
			vd.htmlPath = page.c_str();
			vd.fullscreen = true;
			vd.clickThrough = true;
			vd.startVisible = false;
			vd.layer = ML::Layer::Hud;
			if (casino::CreateView(casino::UiMod(), &vd, &g_toast) != ML::Result::Ok || !g_toast) {
				logger::error("extras: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
				g_toast = 0;
			} else logger::info("Magelight UI: the announcer {}", page);
		}
		{   // the Gazette
			const std::string page = PagePath(L"gazette.html");
			ML::ViewDesc      vd{};
			vd.size = sizeof(vd);
			vd.name = "gazette";
			vd.htmlPath = page.c_str();
			vd.fullscreen = true;
			vd.clickThrough = false;
			vd.startVisible = false;
			vd.layer = ML::Layer::Popup;
			if (casino::CreateView(casino::UiMod(), &vd, &g_gazette) != ML::Result::Ok || !g_gazette) {
				logger::error("extras: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
				g_gazette = 0;
				return;
			}
			casino::PadPage(g_gazette, true);   // 1.02: the gamepad (a cursor)
			g_ui->RegisterJSListenerEx(g_gazette, "gsGazetteMsg", [](ML::ViewId, const char* a_arg, void*) {
				const std::string msg = a_arg ? a_arg : "";
				casino::RunGame([msg]() { if (msg == "close") CloseGazette(); });
			}, nullptr);
			casino::ClickSounds(g_gazette);   // 0.1.38: the button click sound
			logger::info("Magelight UI: the Gazette {}", page);
		}
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui) return false;
		if (g_toast && a_event->view == g_toast) {
			if (a_event->type == ML::Event::ViewDomReady) {
				g_toastReady = true;
				for (const auto& js : g_toastPending) Send(g_toast, js);
				g_toastPending.clear();
			} else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("the announcer did not load: {}", a_event->detail ? a_event->detail : "");
				g_toast = 0;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("announcer page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		if (g_gazette && a_event->view == g_gazette) {
			if (a_event->type == ML::Event::ViewDomReady) g_gazetteReady = true;
			else if (a_event->type == ML::Event::UIModeExited) { g_gazetteOpen = false; g_ui->ShowView(g_gazette, false); }
			else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("the Gazette did not load: {}", a_event->detail ? a_event->detail : ""); g_gazette = 0; }
			else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("Gazette page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		return false;
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (IsBase(a_ref, L::kBase_JACKPOT_BOARD)) {
			if (!Toast(std::format("The Grand Jackpot: {} gold. Every slot pull feeds it - one lucky pull takes it all.", Jackpot())))
				RE::SendHUDMessage::ShowHUDMessage(casino::lang::Tr(std::format("The Grand Jackpot: {} gold.", Jackpot())).c_str());   // 0.1.43
			return true;
		}
		if (IsBase(a_ref, L::kBase_GAZETTE_STAND)) { OpenGazette(); return true; }
		return false;
	}
	void Tick()
	{
		static double next = 0;
		const double  now = Now();
		if (!g_held.empty()) FlushHeld();   // 0.1.38: banners held while a page was open
		if (now < next) return;
		next = now + 2.0;
		if (g_applyTrophies && Ini("Trophies", 0.0f) > 0.5f) ApplyTrophies();
	}

	// ==================================================================== save
	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kSaveRecord, 1)) return;
		const std::int32_t jp = g_jackpot, cups = g_cups, plaques = g_plaques;
		const std::uint8_t belt = g_belt ? 1 : 0;
		a_intfc->WriteRecordData(jp);
		a_intfc->WriteRecordData(cups);
		a_intfc->WriteRecordData(plaques);
		a_intfc->WriteRecordData(belt);
		const std::uint32_t n = std::uint32_t(g_news.size());
		a_intfc->WriteRecordData(n);
		for (const auto& it : g_news) {
			a_intfc->WriteRecordData(it.day);
			const std::uint16_t len = std::uint16_t((std::min)(it.text.size(), std::size_t(400)));
			a_intfc->WriteRecordData(len);
			a_intfc->WriteRecordData(it.text.data(), len);
		}
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t)
	{
		std::int32_t jp = -1, cups = 0, plaques = 0;
		std::uint8_t belt = 0;
		a_intfc->ReadRecordData(jp);
		a_intfc->ReadRecordData(cups);
		a_intfc->ReadRecordData(plaques);
		a_intfc->ReadRecordData(belt);
		g_jackpot = jp;
		g_cups = (std::max)(0, cups);
		g_plaques = (std::max)(0, plaques);
		g_belt = belt != 0;
		g_news.clear();
		std::uint32_t n = 0;
		a_intfc->ReadRecordData(n);
		for (std::uint32_t i = 0; i < n && i < 1000; ++i) {
			NewsItem it;
			std::uint16_t len = 0;
			a_intfc->ReadRecordData(it.day);
			a_intfc->ReadRecordData(len);
			it.text.resize(len);
			if (len) a_intfc->ReadRecordData(it.text.data(), len);
			g_news.push_back(std::move(it));
		}
		g_applyTrophies = true;
	}
	void Reset()
	{
		g_jackpot = -1;
		g_cups = g_plaques = 0;
		g_belt = false;
		g_news.clear();
		g_applyTrophies = true;
		CloseGazette();
	}
}
