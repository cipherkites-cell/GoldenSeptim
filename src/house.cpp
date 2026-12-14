// The Golden Septim: the House Rules book and the House Signals board (0.1.36c). See house.h.
#include "pch.h"
#include "layout_gen.h"
#include "house.h"
#include "MagelightUI_API.h"
#include <algorithm>
#include <array>
#include <tuple>
#include <atomic>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
	const MAGELIGHT_API::MagelightApi4* UiApi();
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	bool          PadInUse();    // main.cpp (1.02: the gamepad)
	std::uint32_t PadGlyphs();
	void          PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);
}

namespace casino::house
{
	namespace
	{
		namespace L = casino::layout;
		namespace ML = MAGELIGHT_API;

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
		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}
		std::string PagePath(const wchar_t* a_file)
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / a_file).u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
		std::filesystem::path KeysPath() { return std::filesystem::current_path() / L"Data" / L"SKSE" / L"Plugins" / L"GoldenSeptim_Keys.ini"; }

		// ---------------------------------------------------------------- the keys
		// one row per key the board offers: the DirectInput code (what the game reports), the Windows key code (what a page
		// reports), the name people read
		struct KeyName { std::uint32_t dx, vk; const char* name; };
		constexpr KeyName kKeys[] = {
			{ 16, 'Q', "Q" }, { 17, 'W', "W" }, { 18, 'E', "E" }, { 19, 'R', "R" }, { 20, 'T', "T" }, { 21, 'Y', "Y" }, { 22, 'U', "U" },
			{ 23, 'I', "I" }, { 24, 'O', "O" }, { 25, 'P', "P" }, { 30, 'A', "A" }, { 31, 'S', "S" }, { 32, 'D', "D" }, { 33, 'F', "F" },
			{ 34, 'G', "G" }, { 35, 'H', "H" }, { 36, 'J', "J" }, { 37, 'K', "K" }, { 38, 'L', "L" }, { 44, 'Z', "Z" }, { 45, 'X', "X" },
			{ 46, 'C', "C" }, { 47, 'V', "V" }, { 48, 'B', "B" }, { 49, 'N', "N" }, { 50, 'M', "M" },
			{ 2, '1', "1" }, { 3, '2', "2" }, { 4, '3', "3" }, { 5, '4', "4" }, { 6, '5', "5" }, { 7, '6', "6" }, { 8, '7', "7" },
			{ 9, '8', "8" }, { 10, '9', "9" }, { 11, '0', "0" },
			{ 200, 38, "Up" }, { 208, 40, "Down" }, { 203, 37, "Left" }, { 205, 39, "Right" },
			{ 28, 13, "Enter" }, { 57, 32, "Space" }, { 14, 8, "Backspace" }, { 15, 9, "Tab" }, { 1, 27, "Esc" },
			{ 210, 45, "Insert" }, { 211, 46, "Delete" }, { 199, 36, "Home" }, { 207, 35, "End" }, { 201, 33, "Page Up" }, { 209, 34, "Page Down" },
			{ 39, 186, ";" }, { 13, 187, "=" }, { 51, 188, "," }, { 12, 189, "-" }, { 52, 190, "." }, { 53, 191, "/" }, { 41, 192, "`" },
			{ 26, 219, "[" }, { 43, 220, "\\" }, { 27, 221, "]" }, { 40, 222, "'" },
			{ 82, 96, "Num 0" }, { 79, 97, "Num 1" }, { 80, 98, "Num 2" }, { 81, 99, "Num 3" }, { 75, 100, "Num 4" }, { 76, 101, "Num 5" },
			{ 77, 102, "Num 6" }, { 71, 103, "Num 7" }, { 72, 104, "Num 8" }, { 73, 105, "Num 9" }, { 55, 106, "Num *" }, { 78, 107, "Num +" },
			{ 74, 109, "Num -" }, { 83, 110, "Num ." }, { 181, 111, "Num /" },
			{ 59, 112, "F1" }, { 60, 113, "F2" }, { 61, 114, "F3" }, { 62, 115, "F4" }, { 63, 116, "F5" }, { 64, 117, "F6" }, { 65, 118, "F7" },
			{ 66, 119, "F8" }, { 67, 120, "F9" }, { 68, 121, "F10" }, { 87, 122, "F11" }, { 88, 123, "F12" },
			{ 42, 16, "Shift" }, { 29, 17, "Ctrl" }, { 56, 18, "Alt" },
		};
		const KeyName* ByDx(std::uint32_t a_dx) { for (auto& k : kKeys) if (k.dx == a_dx) return &k; return nullptr; }
		const KeyName* ByVk(std::uint32_t a_vk) { for (auto& k : kKeys) if (k.vk == a_vk) return &k; return nullptr; }
		// keys the board will not take: the game's own (pause, menus, console, walking, jumping, sneaking, sprinting) and
		// 1-6 (they always pick dice, cups and Hold'em moves). E is the game's Activate - only the knife throw keeps it.
		bool Forbidden(std::uint32_t a_dx, const char* a_action)
		{
			switch (a_dx) {
			case 1: case 15: case 41: case 2: case 3: case 4: case 5: case 6: case 7:
			case 17: case 30: case 31: case 32: case 57: case 42: case 29: case 56: return true;
			case 18: return std::string_view(a_action) != "throw";
			default: return false;
			}
		}

		// the actions: id, what the board says, where it works, the key it starts on (the code the games know)
		struct Action { const char* id; const char* label; const char* where; std::uint8_t ctx; std::uint32_t def; };
		constexpr Action kActions[] = {
			{ "leave",   "Leave (press twice)",              "Any table, any contest",            kTable | kLiars | kContest | kDance, 38 },
			{ "confirm", "Deal, roll, bid - a second key",   "Every table (E always works too)",    kTable | kLiars, 28 },
			{ "bank",    "Bank your points, take your gold", "Six Bones, the Shell Game",          kTable, 48 },
			{ "liar",    "Call \"Liar!\"",                   "Liar's Dice",                         kLiars, 46 },   // 0.1.36c: C (L leaves, as at every table)
			{ "up",      "Up - raise more, more dice",       "Hold'em, Liar's Dice, the dance",     kTable | kLiars | kDance, 200 },
			{ "down",    "Down - raise less, fewer dice",    "Hold'em, Liar's Dice, the dance",     kTable | kLiars | kDance, 208 },
			{ "left",    "Left - the button or cup before",  "The tables, the dance",               kTable | kLiars | kDance, 203 },
			{ "right",   "Right - the button or cup after",  "The tables, the dance",               kTable | kLiars | kDance, 205 },
			{ "toggle",  "Mouse or keys at the table",       "Hold'em, Blackjack, dice",            kTable, 37 },
			{ "throw",   "Throw a knife",                    "The Shooting Hall",                   kContest, 18 },
			{ "bookie",  "The bookie's board",               "Beside a Fight Club bookie",          kOutside, 48 },
		};
		constexpr std::size_t kN = std::size(kActions);
		std::array<std::atomic<std::uint32_t>, kN> g_bind{};

		int IndexOf(std::string_view a_id)
		{
			for (std::size_t i = 0; i < kN; ++i) if (a_id == kActions[i].id) return int(i);
			return -1;
		}
		void Defaults()
		{
			for (std::size_t i = 0; i < kN; ++i) g_bind[i] = kActions[i].def;
			// (from before the board: the ini's two keys)
			g_bind[IndexOf("leave")] = std::uint32_t(casino::IniSetting("ContestLeaveKey", 38.0f));
			g_bind[IndexOf("throw")] = std::uint32_t(casino::IniSetting("RangeThrowKey", 18.0f));
		}
		void SaveKeys()
		{
			std::ofstream f(KeysPath(), std::ios::trunc);
			if (!f) { logger::warn("keys: could not write {}", KeysPath().string()); return; }
			f << "; The Golden Septim - your keys (the Key Settings board on the reception wall writes this file).\n"
			     "; DirectInput key codes. Delete the file for the house's keys.\n";
			for (std::size_t i = 0; i < kN; ++i) {
				const auto* k = ByDx(g_bind[i]);
				f << kActions[i].id << "=" << g_bind[i].load() << "   ; " << (k ? k->name : "?") << " - " << kActions[i].label << "\n";
			}
		}

		// ---------------------------------------------------------------- the pages
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_book = 0, g_board = 0;
		bool                     g_bookReady = false, g_boardReady = false, g_bookOpen = false, g_boardOpen = false;
		std::string              g_boardMsg;

		void Send(ML::ViewId a_view, const std::string& a_js)
		{
			if (g_ui && a_view) g_ui->InvokeJS(a_view, a_js.c_str());
		}
		bool Open(ML::ViewId a_view, bool a_ready, bool& a_open)
		{
			if (!g_ui || !a_view || !a_ready) return false;
			g_ui->ShowView(a_view, true);
			if (g_ui->RequestUIMode(a_view, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(a_view, false); return false; }
			a_open = true;
			return true;
		}
		void Close(ML::ViewId a_view, bool& a_open)
		{
			if (!g_ui || !a_view || !a_open) return;
			a_open = false;
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_ui->ShowView(a_view, false);
		}
		std::string BoardJson()
		{
			std::string acts;
			for (std::size_t i = 0; i < kN; ++i) {
				const auto* k = ByDx(g_bind[i]);
				acts += std::format(R"({}{{"id":"{}","label":"{}","where":"{}","key":"{}","home":{}}})", i ? "," : "", kActions[i].id,
					Esc(kActions[i].label), Esc(kActions[i].where), Esc(k ? k->name : "?"), g_bind[i] == kActions[i].def ? "true" : "false");
			}
			return std::format(R"({{"acts":[{}],"msg":"{}"}})", acts, Esc(g_boardMsg));
		}
		void RefreshBoard() { Send(g_board, "window.gsSignals && window.gsSignals(" + BoardJson() + ")"); }

		// "set;<action>;<windows key code>": the action on that key. A key another action uses where this one works too:
		// they swap (nothing is ever left without a key).
		void SetKey(const std::string& a_id, std::uint32_t a_vk)
		{
			const int i = IndexOf(a_id);
			const auto* k = ByVk(a_vk);
			if (i < 0) return;
			if (!k) { g_boardMsg = "The house does not know that key. Try another."; RefreshBoard(); return; }
			if (Forbidden(k->dx, kActions[i].id)) {
				g_boardMsg = std::format("{} is the game's own key (or a die's number). Try another.", k->name);
				RefreshBoard();
				return;
			}
			const std::uint32_t old = g_bind[i];
			for (std::size_t j = 0; j < kN; ++j)
				if (int(j) != i && g_bind[j] == k->dx && (kActions[j].ctx & kActions[i].ctx)) {
					g_bind[j] = old;
					const auto* o = ByDx(old);
					g_boardMsg = std::format("{} now: {}. \"{}\" moved to {}.", kActions[i].label, k->name, kActions[j].label, o ? o->name : "?");
				}
			g_bind[i] = k->dx;
			if (g_boardMsg.empty()) g_boardMsg = std::format("{}: {}.", kActions[i].label, k->name);
			SaveKeys();
			logger::info("keys: {} = {} ({})", kActions[i].id, k->dx, k->name);
			RefreshBoard();
		}
		void OnBoardMsg(const std::string& a_msg)
		{
			g_boardMsg.clear();
			if (a_msg == "close") { Close(g_board, g_boardOpen); return; }
			if (a_msg == "reset") {
				for (std::size_t i = 0; i < kN; ++i) g_bind[i] = kActions[i].def;
				SaveKeys();
				g_boardMsg = "The house's own keys again.";
				RefreshBoard();
				return;
			}
			if (a_msg.rfind("set;", 0) == 0) {
				const auto p = a_msg.find(';', 4);
				if (p != std::string::npos) SetKey(a_msg.substr(4, p - 4), std::uint32_t(std::atoi(a_msg.c_str() + p + 1)));
				return;
			}
			if (a_msg == "cancel") RefreshBoard();
		}
		ML::ViewId MakeView(const char* a_name, const wchar_t* a_file, const char* a_listener, void (*a_on)(const std::string&))
		{
			const std::string page = PagePath(a_file);
			ML::ViewDesc      vd{};
			vd.size = sizeof(vd);
			vd.name = a_name;
			vd.htmlPath = page.c_str();
			vd.fullscreen = true;
			vd.clickThrough = false;
			vd.startVisible = false;
			vd.layer = ML::Layer::Popup;
			ML::ViewId v = 0;
			if (casino::CreateView(casino::UiMod(), &vd, &v) != ML::Result::Ok || !v) {
				logger::error("house: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
				return 0;
			}
			g_ui->RegisterJSListenerEx(v, a_listener, [](ML::ViewId, const char* a_arg, void* a_user) {
				const std::string msg = a_arg ? a_arg : "";
				auto*             fn = reinterpret_cast<void (*)(const std::string&)>(a_user);
				casino::RunGame([msg, fn]() { fn(msg); });
			}, reinterpret_cast<void*>(a_on));
			casino::ClickSounds(v);   // 0.1.38: the button click sound
			logger::info("Magelight UI: {} {}", a_name, page);
			return v;
		}
		void OnBookMsg(const std::string& a_msg)
		{
			if (a_msg == "close") Close(g_book, g_bookOpen);
		}
	}

	void LoadKeys()
	{
		Defaults();
		std::ifstream f(KeysPath());
		if (!f) return;
		std::string line;
		while (std::getline(f, line)) {
			if (line.empty() || line[0] == ';') continue;
			const auto eq = line.find('=');
			if (eq == std::string::npos) continue;
			const int i = IndexOf(line.substr(0, eq));
			const auto dx = std::uint32_t(std::atoi(line.c_str() + eq + 1));
			if (i >= 0 && ByDx(dx) && !Forbidden(dx, kActions[i].id)) g_bind[i] = dx;
		}
		logger::info("keys: read {}", KeysPath().string());
	}
	std::uint32_t Canon(std::uint32_t a_pressed, std::uint8_t a_ctx)
	{
		for (std::size_t i = 0; i < kN; ++i)
			if ((kActions[i].ctx & a_ctx) && g_bind[i] == a_pressed) return kActions[i].def;
		for (std::size_t i = 0; i < kN; ++i)   // its own key, moved away: free for the game here
			if ((kActions[i].ctx & a_ctx) && kActions[i].def == a_pressed && g_bind[i] != a_pressed) return 0;
		return a_pressed;
	}
	std::uint32_t Bound(const char* a_action)
	{
		const int i = IndexOf(a_action);
		return i < 0 ? 0 : g_bind[i].load();
	}
	// 1.02 (the gamepad): while the pad is in use the texts name its buttons (seats.cpp PadCode: the same moves) - the
	// face buttons as the player chose in Magelight (Xbox A/B/X/Y, PlayStation Cross/Circle/Square/Triangle)
	std::string PadFace(int a_i)
	{
		static const char* xb[] = { "A", "B", "X", "Y" };
		static const char* ps[] = { "Cross", "Circle", "Square", "Triangle" };
		return casino::PadGlyphs() == 1 ? ps[a_i] : xb[a_i];
	}
	std::string PadName(std::string_view a_action)
	{
		if (a_action == "leave") return PadFace(1);
		if (a_action == "confirm") return PadFace(0);
		if (a_action == "bank" || a_action == "liar") return PadFace(2);
		if (a_action == "toggle") return PadFace(3);
		if (a_action == "up") return "D-pad Up";
		if (a_action == "down") return "D-pad Down";
		if (a_action == "left") return "D-pad Left";
		if (a_action == "right") return "D-pad Right";
		if (a_action == "throw") return casino::PadGlyphs() == 1 ? "R2" : "RT";
		return {};
	}
	std::string Name(const char* a_action)
	{
		if (casino::PadInUse())
			if (auto n = PadName(a_action); !n.empty()) return n;
		const auto* k = ByDx(Bound(a_action));
		return k ? k->name : "?";
	}
	// 0.1.36c (his wish: "E deals - the same keys for most games"): the main move at every table is the game's Activate
	// key (E unless he moved it in the game's own controls)
	std::string Main()
	{
		if (casino::PadInUse()) return PadFace(0);   // 1.02: the pad's Activate
		auto* cm = RE::ControlMap::GetSingleton();
		auto* ue = RE::UserEvents::GetSingleton();
		const auto dx = cm && ue ? cm->GetMappedKey(ue->activate, RE::INPUT_DEVICE::kKeyboard) : 18u;
		const auto* k = ByDx(dx);
		return k ? k->name : "E";
	}
	std::string KeysJson()
	{
		std::string out = std::format(R"({{"main":{{"dx":18,"vk":69,"n":"{}"}},)", Esc(Main()));
		for (std::size_t i = 0; i < kN; ++i) {
			const auto* k = ByDx(g_bind[i]);
			out += std::format(R"({}"{}":{{"dx":{},"vk":{},"n":"{}"}})", i ? "," : "", kActions[i].id, g_bind[i].load(), k ? k->vk : 0, Esc(Name(kActions[i].id)));   // 1.02: Name (the pad's button while it is in use)
		}
		return out + "}";
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		g_book = MakeView("rules", L"rules.html", "gsRulesMsg", OnBookMsg);
		g_board = MakeView("signals", L"keys.html", "gsSignalsMsg", OnBoardMsg);
		casino::PadPage(g_book, true);    // 1.02: the gamepad (a cursor: the left stick, A clicks, B closes)
		casino::PadPage(g_board, true);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui) return false;
		for (auto [view, ready, open, name] : { std::tuple{ &g_book, &g_bookReady, &g_bookOpen, "the House Rules" }, std::tuple{ &g_board, &g_boardReady, &g_boardOpen, "Key Settings" } }) {
			if (!*view || a_event->view != *view) continue;
			if (a_event->type == ML::Event::ViewDomReady) *ready = true;
			else if (a_event->type == ML::Event::UIModeExited) { *open = false; g_ui->ShowView(*view, false); }
			else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("{} did not load: {}", name, a_event->detail ? a_event->detail : ""); *view = 0; }
			else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("{} page error (line {}): {}", name, a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		return false;
	}
	// 0.1.39 (his wish: "a Rules button at the tables - the explanation only when you click it"): the book at the game's page
	bool OpenRules(const std::string& a_title)
	{
		if (!g_book || !g_bookReady) return false;
		Send(g_book, "window.gsRules && window.gsRules(" + std::format(R"({{"keys":{},"open":"{}"}})", KeysJson(), Esc(a_title)) + ")");
		return Open(g_book, g_bookReady, g_bookOpen);
	}
	bool RulesOpen() { return g_bookOpen; }
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (IsBase(a_ref, L::kBase_RULES_BOOK)) {
			if (!g_book || !g_bookReady) { RE::SendHUDMessage::ShowHUDMessage("The House Rules: the page is missing (Data\\Magelight\\GoldenSeptim\\rules.html)."); return true; }
			Send(g_book, "window.gsRules && window.gsRules(" + std::format(R"({{"keys":{}}})", KeysJson()) + ")");
			Open(g_book, g_bookReady, g_bookOpen);
			return true;
		}
		if (IsBase(a_ref, L::kBase_SIGNALS_BOARD)) {
			if (!g_board || !g_boardReady) { RE::SendHUDMessage::ShowHUDMessage("Key Settings: the page is missing (Data\\Magelight\\GoldenSeptim\\keys.html)."); return true; }
			g_boardMsg.clear();
			RefreshBoard();
			Open(g_board, g_boardReady, g_boardOpen);
			return true;
		}
		return false;
	}
}
