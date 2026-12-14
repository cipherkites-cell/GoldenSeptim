// The Golden Septim: the moneylender (0.1.30; 0.1.33: the hall's Cashier lends, the HUD says "the house"). See loan.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "loan.h"
#include "members.h"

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
	float IniSetting(const char* a_key, float a_default);
	std::string IniText(const char* a_key, const char* a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);   // main.cpp (1.02: the gamepad on a page)
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
}

namespace casino::loan
{
	namespace
	{
		namespace L = casino::layout;
		namespace ML = MAGELIGHT_API;

		constexpr int kLevels = 4;
		constexpr int kMax[kLevels] = { 5000, 5000, 5000, 5000 };   // 1.06 (his wish: one membership, "make it 5000 max"; was 500 / 1000 / 5000 / 20000 by level; ini LoanMax1-4)

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		float Today()   // game days since the start (with the fraction)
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

		// ---------------------------------------------------------------- the loan
		struct Loan
		{
			std::int32_t principal = 0;   // what you borrowed (0 = no loan)
			double       owed = 0;        // what you owe now
			float        takenDay = 0;    // Today() when you borrowed
			std::int32_t weeks = 0;       // weeks of interest already added
			float        toldDay = -1;    // the last game day the HUD reminded you
			float        thugDay = 0;     // 0.1.30e: the thugs come again from this day on (0 = when the rules say)
			std::int32_t thugWaves = 0;   // groups sent so far (each one bigger)
		} g_loan;

		// ---------------------------------------------------------------- 0.1.30e: his thugs (his idea: vanilla hired thugs)
		// When the loan is LoanThugDays overdue and you owe at least LoanThugAmount, the vanilla hired thugs (WIThug,
		// levelled to you) find you in the wilds - outside cities and towns, never indoors - every LoanThugEvery days.
		// Kill them: LoanThugDelay days of peace, and the next group is one man bigger. Pay the moneylender: they stop.
		constexpr RE::FormID kThug = 0x035B5E;   // Skyrim.esm WIThug
		std::vector<RE::ActorHandle> g_thugs;
		bool InWilds()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* cell = p ? p->GetParentCell() : nullptr;
			if (!cell || cell->IsInteriorCell() || p->IsInCombat()) return false;
			for (auto* loc = p->GetCurrentLocation(); loc; loc = loc->parentLoc)
				if (loc->HasKeywordString("LocTypeCity") || loc->HasKeywordString("LocTypeTown") || loc->HasKeywordString("LocTypeDwelling")) return false;
			return true;
		}

		float WeekRate() { return std::clamp(casino::IniSetting("LoanWeekRate", 0.20f), 0.0f, 5.0f); }
		float OverRate() { return std::clamp(casino::IniSetting("LoanOverdueRate", 0.30f), 0.0f, 5.0f); }
		int   DueDays() { return (std::max)(1, int(casino::IniSetting("LoanDueDays", 14.0f))); }
		int   MaxOf(int a_level)
		{
			if (a_level < 1) return 0;
			const int i = (std::min)(a_level, kLevels) - 1;
			return int(casino::IniSetting(("LoanMax" + std::to_string(i + 1)).c_str(), float(kMax[i])));
		}
		bool  HasLoan() { return g_loan.principal > 0; }
		int   OwedNow() { return HasLoan() ? int(std::ceil(g_loan.owed - 0.001)) : 0; }
		float DaysIn() { return HasLoan() ? (std::max)(0.0f, Today() - g_loan.takenDay) : 0.0f; }
		bool  IsOverdue() { return HasLoan() && DaysIn() >= float(DueDays()); }
		// each full week since you borrowed adds its interest: the weeks before the day at LoanWeekRate, after it at LoanOverdueRate
		void Grow()
		{
			if (!HasLoan()) return;
			const int dueWeeks = (DueDays() + 6) / 7;
			while (DaysIn() >= 7.0f * float(g_loan.weeks + 1) && g_loan.weeks < 520) {
				++g_loan.weeks;
				const float r = g_loan.weeks <= dueWeeks ? WeekRate() : OverRate();
				g_loan.owed *= 1.0 + r;
				logger::info("loan: week {}: +{:.0f}% - you owe {} now", g_loan.weeks, r * 100.0f, OwedNow());
			}
		}
		std::string Name() { return casino::IniText("LenderName", "Cashier"); }

		// 0.1.30e: the thugs - a group comes when the rules say, and we watch it until they are dead or gone
		void SendThugs()
		{
			auto* p = RE::PlayerCharacter::GetSingleton();
			auto* base = RE::TESForm::LookupByID<RE::TESNPC>(kThug);
			if (!p || !base) return;
			const int n = std::clamp(int(casino::IniSetting("LoanThugCount", 2.0f)) + g_loan.thugWaves, 1, 5);
			const auto at = p->GetPosition();
			const float yaw = p->data.angle.z, dist = casino::IniSetting("LoanThugDistance", 1500.0f);
			g_thugs.clear();
			for (int i = 0; i < n; ++i) {
				auto ref = p->PlaceObjectAtMe(base, false);
				auto* a = ref ? ref->As<RE::Actor>() : nullptr;
				if (!a) continue;
				// behind you, spread out a little; they run in
				const float ang = yaw + 3.14159265f + (float(i) - float(n - 1) / 2.0f) * 0.35f;
				a->SetPosition({ at.x + std::sin(ang) * dist, at.y + std::cos(ang) * dist, at.z + 50.0f }, true);
				a->StartCombat(p);
				g_thugs.push_back(a->GetHandle());
			}
			++g_loan.thugWaves;
			g_loan.thugDay = Today() + (std::max)(0.5f, casino::IniSetting("LoanThugEvery", 2.0f));
			casino::ShowHud(std::format("The house's men have found you. You owe the casino {} gold.", OwedNow()));
			logger::info("loan: {} thugs sent (wave {}, you owe {})", g_thugs.size(), g_loan.thugWaves, OwedNow());
		}
		void TickThugs()
		{
			if (!g_thugs.empty()) {   // a group is out: all dead = peace for a while
				bool alive = false, any = false;
				for (auto& h : g_thugs)
					if (auto a = h.get(); a) { any = true; if (!a->IsDead()) alive = true; }
				if (alive) return;
				g_thugs.clear();
				if (any && HasLoan()) {
					g_loan.thugDay = Today() + (std::max)(1.0f, casino::IniSetting("LoanThugDelay", 7.0f));
					casino::ShowHud("The house will hear about this. It will send more men next time.");
					logger::info("loan: the thugs are dead - next group from day {:.1f}", g_loan.thugDay);
				}
				return;
			}
			if (!HasLoan() || casino::IniSetting("LoanThugs", 1.0f) < 0.5f) return;
			if (DaysIn() < float(DueDays()) + casino::IniSetting("LoanThugDays", 3.0f)) return;
			if (OwedNow() < int(casino::IniSetting("LoanThugAmount", 500.0f))) return;
			if (Today() < g_loan.thugDay || !InWilds()) return;
			SendThugs();
		}

		// ---------------------------------------------------------------- his page (Magelight UI)
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_page = 0;
		bool                     g_pageReady = false, g_pageOpen = false;
		std::string              g_msg;

		std::string PagePath(const wchar_t* a_file)
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / a_file).u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
		std::string PageJson()
		{
			Grow();
			const int level = casino::members::Level();
			const float left = HasLoan() ? float(DueDays()) - DaysIn() : 0.0f;
			return std::format(R"({{"name":"{}","gold":{},"level":{},"levelName":"{}","max":{},"loan":{},"owed":{},"principal":{},"daysLeft":{},"overdue":{},"rate":{},"over":{},"due":{},"msg":"{}"}})",
				Esc(Name()), casino::Gold(), level, Esc(level ? casino::members::LevelName(level) : std::string("none")), MaxOf(level),
				HasLoan() ? "true" : "false", OwedNow(), g_loan.principal, int(std::floor(left)), IsOverdue() ? "true" : "false",
				int(WeekRate() * 100.0f + 0.5f), int(OverRate() * 100.0f + 0.5f), DueDays(), Esc(g_msg));
		}
		void Refresh()
		{
			if (g_ui && g_page && g_pageOpen) g_ui->InvokeJS(g_page, ("window.gsLoan && window.gsLoan(" + PageJson() + ")").c_str());
		}
		void ClosePage()
		{
			if (!g_ui || !g_page || !g_pageOpen) return;
			g_pageOpen = false;
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_ui->ShowView(g_page, false);
		}

		void Borrow(int a_amount)
		{
			Grow();
			const int level = casino::members::Level();
			if (level < 1) { g_msg = "I lend to members of the house only."; return; }
			if (HasLoan()) { g_msg = IsOverdue() ? std::format("You owe me {} gold, and it is late. Not one coin more.", OwedNow()) : std::format("One loan at a time. You owe me {} gold.", OwedNow()); return; }
			const int amount = std::clamp(a_amount, 0, MaxOf(level));
			if (amount <= 0) return;
			casino::AddGold(amount);
			g_loan = Loan{};
			g_loan.principal = amount;
			// 0.1.43 (his rule): the first week's interest is added at once (LoanUpFront, the week's rate), then every week
			g_loan.owed = double(amount) * (1.0 + double(std::clamp(casino::IniSetting("LoanUpFront", WeekRate()), 0.0f, 5.0f)));
			g_loan.takenDay = Today();
			g_msg = std::format("{} gold, counted. You owe me {} now, and {}% more every week; I want it back within {} days.", amount, OwedNow(), int(WeekRate() * 100.0f + 0.5f), DueDays());
			casino::ShowHud(std::format("You borrowed {} gold from the house.", amount));
			casino::voice::Staff(L::kBase_REF_LENDER, L::kBase_VOICE_CASHIER_LOAN, 1.0f);   // 0.1.37
			logger::info("loan: you borrowed {} (day {:.1f})", amount, g_loan.takenDay);
			// 0.1.42 (his test: "when you get a loan, close it - the page staying made me go back by mistake")
			if (casino::IniSetting("LoanCloseAfter", 1.0f) > 0.5f) ClosePage();
		}
		void Repay(int a_amount)
		{
			Grow();
			if (!HasLoan()) { g_msg = "You owe me nothing. Yet."; return; }
			const int amount = (std::min)({ a_amount, OwedNow(), casino::Gold() });
			if (amount <= 0) { g_msg = "Come back when you have the gold."; return; }
			if (!casino::TakeGold(amount)) return;
			g_loan.owed -= amount;
			if (g_loan.owed < 0.5) {
				g_loan = Loan{};
				g_msg = "Paid in full. A pleasure doing business.";
				casino::ShowHud("Your debt to the house is paid.");
				casino::voice::Staff(L::kBase_REF_LENDER, L::kBase_VOICE_CASHIER_PAID, 1.0f);   // 0.1.37
				logger::info("loan: paid in full");
				return;
			}
			g_msg = std::format("{} gold paid. You still owe me {}.", amount, OwedNow());
			logger::info("loan: you paid {} - {} left", amount, OwedNow());
		}

		void OnMessage(const std::string& a_msg)
		{
			if (a_msg == "close") { ClosePage(); return; }
			if (a_msg.rfind("borrow;", 0) == 0) { Borrow(std::atoi(a_msg.c_str() + 7)); if (!g_pageOpen) return; }   // (0.1.42: closed after a loan)
			else if (a_msg.rfind("repay;", 0) == 0) Repay(std::atoi(a_msg.c_str() + 6));
			else if (a_msg == "repayall") Repay(OwedNow());
			Refresh();
		}
	}

	// -------------------------------------------------------------------- main.cpp / members.cpp
	bool IsLender(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return false;
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (auto* base = a_ref->GetBaseObject(); base && dh && base->GetFormID() == casino::FastFormID(L::kBase_NPC_LENDER, L::kPlugin)) return true;
		if (a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
		const char* nm = a_ref->GetDisplayFullName();   // (a runtime copy of a templated NPC keeps the name)
		return nm && *nm && _stricmp(nm, Name().c_str()) == 0;
	}
	void OpenPage()
	{
		Grow();
		if (!g_ui || !g_page || !g_pageReady) {   // no page: say where you stand
			if (HasLoan()) casino::ShowHud(std::format("You owe the house {} gold{}.", OwedNow(), IsOverdue() ? " - overdue" : ""));
			else casino::ShowHud(std::format("The cashier lends members up to {} gold (the page needs Magelight UI).", MaxOf(casino::members::Level())));
			return;
		}
		g_msg.clear();
		g_ui->InvokeJS(g_page, ("window.gsLoan && window.gsLoan(" + PageJson() + ")").c_str());
		g_ui->ShowView(g_page, true);
		if (g_ui->RequestUIMode(g_page, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_page, false); return; }
		g_pageOpen = true;
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!IsLender(a_ref)) return false;
		OpenPage();
		return true;
	}
	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		const std::string page = PagePath(L"loan.html");
		ML::ViewDesc      vd{};
		vd.size = sizeof(vd);
		vd.name = "loan";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(casino::UiMod(), &vd, &g_page) != ML::Result::Ok || !g_page) {
			logger::error("loan: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_page = 0;
			return;
		}
		casino::PadPage(g_page, true);   // 1.02: the gamepad (a cursor)
		g_ui->RegisterJSListenerEx(g_page, "gsLoanMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			casino::RunGame([msg]() { OnMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_page);   // 0.1.38: the button click sound
		logger::info("Magelight UI: loan page {}", page);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui || !g_page || a_event->view != g_page) return false;
		if (a_event->type == ML::Event::ViewDomReady) g_pageReady = true;
		else if (a_event->type == ML::Event::UIModeExited) { g_pageOpen = false; g_ui->ShowView(g_page, false); }
		else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("loan page did not load: {}", a_event->detail ? a_event->detail : ""); g_page = 0; }
		else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("loan page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}

	// every few seconds: the interest, and a word on the HUD (once a game day) when the day is near or past
	void Tick()
	{
		static double next = 0;
		const double  now = Now();
		if (now < next) return;
		next = now + 5.0;
		Grow();
		TickThugs();   // 0.1.30e
		if (!HasLoan()) return;
		const float today = std::floor(Today());
		if (today == g_loan.toldDay) return;
		const float left = float(DueDays()) - DaysIn();
		if (IsOverdue()) {
			g_loan.toldDay = today;
			casino::ShowHud(std::format("Your debt to the house is overdue: {} gold, {}% more every week.", OwedNow(), int(OverRate() * 100.0f + 0.5f)));
			casino::voice::Staff(L::kBase_REF_LENDER, L::kBase_VOICE_CASHIER_DUE);   // 0.1.37 (if you are by her desk)
		} else if (left <= 2.0f) {
			g_loan.toldDay = today;
			casino::ShowHud(std::format("The house wants its {} gold within {} day{}.", OwedNow(), (std::max)(1, int(std::ceil(left))), left > 1.0f ? "s" : ""));
		}
	}
	int  Owed() { Grow(); return OwedNow(); }
	bool Overdue() { return IsOverdue(); }

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!HasLoan() || !a_intfc->OpenRecord(kSaveRecord, 2)) return;
		a_intfc->WriteRecordData(g_loan.principal);
		a_intfc->WriteRecordData(g_loan.owed);
		a_intfc->WriteRecordData(g_loan.takenDay);
		a_intfc->WriteRecordData(g_loan.weeks);
		a_intfc->WriteRecordData(g_loan.toldDay);
		a_intfc->WriteRecordData(g_loan.thugDay);     // v2 (0.1.30e)
		a_intfc->WriteRecordData(g_loan.thugWaves);
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
	{
		g_loan = Loan{};
		a_intfc->ReadRecordData(g_loan.principal);
		a_intfc->ReadRecordData(g_loan.owed);
		a_intfc->ReadRecordData(g_loan.takenDay);
		a_intfc->ReadRecordData(g_loan.weeks);
		a_intfc->ReadRecordData(g_loan.toldDay);
		if (a_version >= 2) {
			a_intfc->ReadRecordData(g_loan.thugDay);
			a_intfc->ReadRecordData(g_loan.thugWaves);
		}
		if (g_loan.principal <= 0 || g_loan.owed < 0.5) g_loan = Loan{};
		logger::info("loan: read - you owe {} (borrowed {}, day {:.1f})", OwedNow(), g_loan.principal, g_loan.takenDay);
	}
	void Reset()
	{
		g_loan = Loan{};
		g_thugs.clear();
		g_msg.clear();
		ClosePage();
	}
}
