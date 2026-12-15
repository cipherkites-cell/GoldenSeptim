// The Golden Septim - casino SKSE plugin, first part (0.1.0).
// What it does now:
//   * Dwemer slot machines (36: Lounge, hall, floors 2 and 3, VIP), each with a fixed bet of 1/5/10/50/100 gold (its base):
//     activate = pull. The lever goes down, the 3 reels spin and stop one after another on the result from
//     games/slots.h, the win is paid.
//   * Wheel of the Divines (hall roulette): activate the wheel or the bet table = the bet page (Magelight UI) opens:
//     pick a stake and bets, Spin. The rotor spins, the ball runs the other way and drops into the pocket from
//     games/roulette.h. Without Magelight UI: an even-money bet on red at the ini stake.
//   * Kynareth's Wheel (floor 3): activate = the bet page (pick a symbol). The wheel spins and stops on the segment
//     from games/party_games.h. Without Magelight UI: a bet on Septim.
//   * Guest Book (reception desk): rent a guest room (1-6) for the night. Its door is unlocked until 10:00 the next
//     morning, then locked again (once you are out of the quarters).
//   * Events Board (reception): the week's events as HUD lines.
//   * Moving Target (Shooting Hall): slides along its rail while you are in the hall.
// Same build setup as SkyDice / Cloud District Hold'em: xmake + CommonLibSSE-NG, Magelight UI 1.9.0+ (optional).
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "blackjack.h"
#include "shell.h"
#include "lang.h"   // 0.1.43: translations
#include "dice.h"
#include "liars.h"
#include "seats.h"
#include "spots.h"
#include "music.h"
#include "crowd.h"
#include "props.h"
#include "spring.h"
#include "extras.h"
#include "house.h"   // 0.1.36c: the House Rules book, the House Signals (keys)
#include "holdem.h"
#include "fights.h"
#include "members.h"
#include "pit.h"   // 1.06: the Bloodmoon Pit
#include "gauntlet.h"   // 1.07: its save record
#include "range.h"
#include "drink.h"
#include "contests.h"
#include "loan.h"
#include "talk.h"
#include "games/party_games.h"
#include "games/roulette.h"
#include "games/slots.h"

#include <chrono>
#include <thread>   // 0.1.43: the VR tick timer
#include <regex>    // 1.02: the bar's key labels (gamepad)
#include <set>   // 0.1.42
#include <deque>   // 0.1.42
#include <cmath>
#include <filesystem>
#include <cstring>
#include <format>
#include <fstream>
#include <map>
#include <memory>

namespace casino { void BarMsg(const std::string& a_msg); void BarTick(); }   // 0.1.34: the action bar (below)
namespace casino { void TableMoveTick(); }   // 0.1.39b: moving at a table asks first (below)
// 1.02 (a player: "is this controller compatible?"): the gamepad - which device was used last (the hints name its buttons,
// the action bar and the dice panel take no cursor while the pad is in use), and Magelight's gamepad layer on our pages
namespace casino { bool PadInUse(); void NotePad(bool a_pad); void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor); }
namespace casino { MAGELIGHT_API::Result CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out); void UiScaleTick(double a_now); void VrLogTick(); }   // 1.06: 4K (1.07: VR log)
namespace casino::dwheel { bool Open(); }   // 1.06: the Daedric Wheel's page (dwheel.cpp)
namespace casino { RE::ObjectRefHandle SpawnAt(std::uint32_t a_local, const RE::NiPoint3& a_pos, float a_yaw); void DeleteRef(RE::ObjectRefHandle& a_h); }   // 0.1.36: the roulette chips

namespace
{
	namespace ML = MAGELIGHT_API;
	namespace L = casino::layout;
	namespace RL = casino::roulette;   // (no 'using namespace': CommonLib brings DirectX::SimpleMath::Color)
	namespace PG = casino::party;

	constexpr const char*   kVersion = "1.07b";
	constexpr std::uint32_t kMinMagelight = ML::PackVersion(1, 9, 0);
	constexpr float         kPi = 3.14159265358979f;

	casino::Rng g_rng;

	double Now()
	{
		using namespace std::chrono;
		return duration<double>(steady_clock::now().time_since_epoch()).count();
	}
	float GameHours()
	{
		auto* cal = RE::Calendar::GetSingleton();
		return cal ? cal->GetHoursPassed() : 0.0f;
	}
	float HourOfDay()
	{
		auto* cal = RE::Calendar::GetSingleton();
		return cal ? cal->GetHour() : 12.0f;
	}

	// ------------------------------------------------------------------ GoldenSeptim.ini ([Settings] Key=Value)
	std::map<std::string, std::string> g_set;
	std::filesystem::path IniPath() { return std::filesystem::current_path() / L"Data" / L"SKSE" / L"Plugins" / L"GoldenSeptim.ini"; }
	void LoadIni()
	{
		g_set.clear();
		std::ifstream f(IniPath());
		if (!f) { logger::warn("GoldenSeptim.ini not found: defaults used"); return; }
		std::string line;
		while (std::getline(f, line)) {
			if (!line.empty() && line.back() == '\r') line.pop_back();
			if (line.empty() || line[0] == ';' || line[0] == '[') continue;
			const auto eq = line.find('=');
			if (eq != std::string::npos) g_set[line.substr(0, eq)] = line.substr(eq + 1);
		}
	}
	float Setting(const char* a_key, float a_default)
	{
		const auto it = g_set.find(a_key);
		return it != g_set.end() && !it->second.empty() ? std::strtof(it->second.c_str(), nullptr) : a_default;
	}
	// 0.1.20c: a setting that is text (the bookie's name, which the game clones from a levelled base)
	std::string SettingText(const char* a_key, const char* a_default)
	{
		const auto it = g_set.find(a_key);
		return it != g_set.end() && !it->second.empty() ? it->second : std::string(a_default);
	}

	// ---- 0.1.43 (his wish: translations - the design of his Cloud District Hold'em): SKSE\Plugins\GoldenSeptim\Lang\
	// <Language>.txt, Language= in the ini (empty = English); LangLogMissing=1 writes every text not in the file to
	// Lang\_missing.txt (a translator plays, then translates those too)
	std::filesystem::path LangDir() { return IniPath().parent_path() / L"GoldenSeptim" / L"Lang"; }
	// (the language's name may have any letters - "Deutsch", "Русский", "日本語" - the ini is read as UTF-8)
	std::filesystem::path Utf8Path(const std::string& a_s) { return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(a_s.data()), a_s.size())); }
	std::string           g_langLoaded = "-";   // (the one loaded; "" = English; "-" = not read yet)
	std::set<ML::ViewId>  g_langViews;          // every page that has loaded (they get the lines again when they change)
	std::mutex            g_langViewsMx;        // (the page events come from other threads than the game's)
	void SendLanguage(ML::ViewId a_view);
	void LoadLanguage()
	{
		std::string name = SettingText("Language", "");
		while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
		while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(name.begin());
		if (name.size() > 4 && (name.ends_with(".txt") || name.ends_with(".TXT"))) name.resize(name.size() - 4);   // (Language=german.txt works too)
		casino::lang::LogMissing(Setting("LangLogMissing", 0.0f) > 0.5f, LangDir() / L"_missing.txt");
		const bool english = name.empty() || name == "english" || name == "English";
		if ((english ? std::string() : name) == g_langLoaded) return;
		if (english) {
			casino::lang::Clear();
			g_langLoaded.clear();
			logger::info("language: English");
		} else {
			const int n = casino::lang::Load(LangDir() / Utf8Path(name + ".txt"));
			g_langLoaded = name;
			if (n > 0) logger::info("language: {} ({} texts)", name, n);
			else logger::warn("language: {} - no file {}\\{}.txt (or nothing translated in it): English", name, LangDir().string(), name);
		}
		std::vector<ML::ViewId> views;
		{ std::lock_guard lk(g_langViewsMx); views.assign(g_langViews.begin(), g_langViews.end()); }
		for (const auto v : views) SendLanguage(v);
	}

	// ------------------------------------------------------------------ small helpers
	void Hud(const std::string& a_text)
	{
		// 0.1.43: the banner gets the English text (its "quiet" filter reads English; toast.html's lang.js translates what it shows);
		// the game's own HUD line is translated here. The log keeps the English.
		if (casino::extras::Toast(a_text)) { logger::info("HUD: {}", a_text); return; }   // 0.1.36b: the announcer (his art v6)
		RE::SendHUDMessage::ShowHUDMessage(casino::lang::Tr(a_text).c_str());
		logger::info("HUD: {}", a_text);
	}
	RE::FormID Full(std::uint32_t a_local)   // plugin-local id -> the form id in this load order (0 = plugin missing)
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		return dh ? casino::FastFormID(a_local, L::kPlugin) : 0;
	}
	RE::TESObjectREFR* RefByLocalId(std::uint32_t a_local)
	{
		const auto id = Full(a_local);
		return id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(id) : nullptr;
	}
	bool IsBase(RE::TESObjectREFR* a_ref, std::uint32_t a_local)
	{
		auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
		return base && base->GetFormID() == Full(a_local);
	}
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
	bool Pay(int a_amount, const char* a_what)
	{
		if (PlayerGold() < a_amount) { Hud(std::format("{} costs {} gold. You have {}.", a_what, a_amount, PlayerGold())); return false; }
		GiveGold(-a_amount);
		return true;
	}

	// ------------------------------------------------------------------ node transforms (the moving parts of the models)
	// The NIFs (tools/make_nif.py) keep the moving parts as named NiNodes with no rotation of their own, so a part's
	// rotation can simply be set: about X (slot reels, lever), Y (Kynareth's Wheel: its face looks along +Y) or Z
	// (the roulette rotor). Matrices as Cloud District Hold'em sets them (row i = new axis i).
	enum class Axis { X, Y, Z };
	void SetRotation(RE::NiAVObject* a_node, Axis a_axis, float a_rad)
	{
		if (!a_node) return;
		const float c = std::cos(a_rad), s = std::sin(a_rad);
		auto& m = a_node->local.rotate.entry;
		for (int i = 0; i < 3; ++i)
			for (int k = 0; k < 3; ++k) m[i][k] = i == k ? 1.0f : 0.0f;
		switch (a_axis) {
		case Axis::X: m[1][1] = c; m[1][2] = -s; m[2][1] = s; m[2][2] = c; break;
		case Axis::Y: m[0][0] = c; m[0][2] = s; m[2][0] = -s; m[2][2] = c; break;
		case Axis::Z: m[0][0] = c; m[0][1] = -s; m[1][0] = s; m[1][1] = c; break;
		}
	}
	RE::NiAVObject* Node(RE::TESObjectREFR* a_ref, const char* a_name)
	{
		auto* root = a_ref ? a_ref->Get3D() : nullptr;
		return root ? root->GetObjectByName(RE::BSFixedString(a_name)) : nullptr;
	}
	void Refresh(RE::NiAVObject* a_node)
	{
		if (!a_node) return;
		RE::NiUpdateData ud{};
		a_node->Update(ud);
	}

	// ------------------------------------------------------------------ animations (run from the player's update)
	// A step gets t from 0 to 1 over its time; done runs once at the end. A busy object takes no new game.
	struct Anim
	{
		RE::ObjectRefHandle               ref;
		double                            start = 0, length = 1;
		std::function<void(RE::TESObjectREFR*, float)> step;
		std::function<void(RE::TESObjectREFR*)>        done;
	};
	std::vector<Anim> g_anims;
	bool Busy(RE::TESObjectREFR* a_ref)
	{
		for (auto& a : g_anims) if (a.ref.get().get() == a_ref) return true;
		return false;
	}
	void Animate(RE::TESObjectREFR* a_ref, double a_seconds, std::function<void(RE::TESObjectREFR*, float)> a_step,
		std::function<void(RE::TESObjectREFR*)> a_done = nullptr)
	{
		g_anims.push_back({ a_ref->GetHandle(), Now(), a_seconds, std::move(a_step), std::move(a_done) });
	}
	float EaseOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }   // fast start, slow stop

	// ------------------------------------------------------------------ sounds (vanilla Skyrim sound descriptors)
	// A sound at a ref (3D, from the machine). Form ids are Skyrim.esm's own; nothing to install.
	namespace Sfx
	{
		constexpr RE::FormID kLeverPull = 0x3E9FF;     // OBJLeverNordic01PullSD
		constexpr RE::FormID kLeverBack = 0x3EA07;     // OBJLeverNordic01ReturnSD
		constexpr RE::FormID kReelsRun = 0x10F678;     // OBJDwemerRepositoryRotate
		constexpr RE::FormID kReelStop = 0xC1912;      // UILockpickingCylinderStop
		constexpr RE::FormID kCoins = 0x3E952;         // ITMGoldUpSD
		constexpr RE::FormID kBigWin = 0x106AD6;       // UISkillsPerkSelect2D
	}
	// His sound pack (0.1.9): SNDR records in the plugin (Data\Sound\fx\GoldenSeptim). Snd(local, vanilla fallback).
	RE::FormID Full(std::uint32_t a_local);
	RE::FormID Snd(std::uint32_t a_local, RE::FormID a_fallback = 0)
	{
		const auto id = Full(a_local);
		return id ? id : a_fallback;
	}
	RE::BSSoundHandle PlayAt(RE::TESObjectREFR* a_ref, RE::FormID a_sound, float a_up = 90.0f);
	// A sound that must not outlast the animation (0.1.7: the reels' sound ran on after the spin): stopped after a_secs.
	void PlayFor(RE::TESObjectREFR* a_ref, double a_delay, double a_secs, RE::FormID a_sound)
	{
		auto handle = std::make_shared<RE::BSSoundHandle>();
		Animate(a_ref, a_delay, nullptr, [a_sound, handle](RE::TESObjectREFR* r) { *handle = PlayAt(r, a_sound); });
		Animate(a_ref, a_delay + a_secs, nullptr, [handle](RE::TESObjectREFR*) { if (handle->IsValid()) handle->FadeOutAndRelease(150); });
	}
	RE::BSSoundHandle PlayAt(RE::TESObjectREFR* a_ref, RE::FormID a_sound, float a_up)
	{
		RE::BSSoundHandle handle;
		if (Setting("Sounds", 1.0f) < 0.5f) return handle;
		auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sound);
		auto* audio = RE::BSAudioManager::GetSingleton();
		if (!form || !audio) return handle;
		audio->GetSoundHandle(handle, form);   // (this CommonLib version: GetSoundHandle = BuildSoundDataFromDescriptor)
		if (!handle.IsValid()) return handle;
		if (a_ref) {
			auto pos = a_ref->GetPosition();
			pos.z += a_up;
			handle.SetPosition(pos);
		}
		handle.SetVolume(std::clamp(Setting("SoundVolume", 1.0f), 0.0f, 1.0f));
		handle.Play();
		return handle;
	}
	void PlayLater(RE::TESObjectREFR* a_ref, double a_delay, RE::FormID a_sound)   // (runs from the anim loop)
	{
		Animate(a_ref, a_delay, nullptr, [a_sound](RE::TESObjectREFR* r) { PlayAt(r, a_sound); });
	}

	// ------------------------------------------------------------------ slot machines
	// The model (tools/fix_slot.py): each reel shows stop 0 on the pay line at rotation 0, and stop s after a turn of
	// 18*s degrees about its X axis. ReelDir (1 / -1) is the engine's sense of that turn: it is shared with the lever
	// (pulled toward the player). If the HUD names other symbols than the pay line shows, set ReelDir=-1.
	float AxisDir() { return Setting("ReelDir", 1.0f) < 0.0f ? -1.0f : 1.0f; }
	float ReelAngle(int a_stop)
	{
		const float deg = Setting("ReelOffset", 0.0f) + AxisDir() * float(a_stop) * 18.0f;
		return deg * kPi / 180.0f;
	}
	std::map<RE::FormID, std::array<int, 3>> g_reelStops;   // where each machine's reels stand now
	// Each machine has a fixed bet (his request): the base says which (the model shows it on its sign and win table).
	int SlotBetOf(RE::TESObjectREFR* a_ref)
	{
		for (auto& b : L::kSlotBases) if (IsBase(a_ref, b.base)) return b.bet;
		return 0;
	}
	// Since 0.1.7 every floor has its own theme (his symbol sets): the same 6 symbols and payouts, other pictures/names.
	int SlotThemeOf(RE::TESObjectREFR* a_ref)
	{
		for (auto& b : L::kSlotBases) if (IsBase(a_ref, b.base)) return b.theme;
		return 0;
	}
	constexpr std::string_view kThemeNames[5][6] = {
		{ "Septim", "Dragon", "Crown", "Sweetroll", "Nirnroot", "Skull" },
		{ "Crown", "Throne", "Axe and Shield", "Mead", "Wolf", "Horn" },
		{ "Rose", "Goblet", "Mask", "Dice", "Cards", "Grapes" },
		{ "Dragon Coin", "Eagle Helm", "Gold Bars", "Sealed Scroll", "Silver Ring", "Copper" },
		{ "Sun Idol", "Moonsugar", "Spice Sack", "Skooma", "Lantern", "Desert Rose" } };
	// 0.1.14: the hidden odds of each win, "1 in N" pulls (GoldenSeptim.ini Slot<name>=N; defaults in games/slots.h)
	std::array<double, casino::slots::kOutcomes> SlotOdds()
	{
		auto odds = casino::slots::kDefaultOneIn;
		for (int i = 1; i < casino::slots::kOutcomes; ++i) {
			const std::string key = "Slot" + std::string(casino::slots::kOutcomeKeys[i]);
			odds[i] = Setting(key.c_str(), float(odds[i]));
		}
		return odds;
	}
	// a_guest (0.1.36): a guest plays it - the same pull to watch and hear, nothing paid, no message
	std::unordered_map<RE::FormID, RE::ObjectRefHandle> g_guestMachine;   // 1.04: each slot guest's machine
	std::unordered_map<RE::FormID, double>              g_playerPullAt;   // 1.04: your last pull per machine
	void PullSlot(RE::TESObjectREFR* a_ref, bool a_guest = false)
	{
		const int bet = SlotBetOf(a_ref), theme = SlotThemeOf(a_ref);
		if (bet <= 0 || Busy(a_ref)) return;
		if (!a_guest) {
			if (!Pay(bet, std::format("A pull here ({} gold)", bet).c_str())) return;
			g_playerPullAt[a_ref->GetFormID()] = Now();   // 1.04: the guests leave this machine alone for a while
			casino::members::AddWagered(bet);   // 0.1.30: membership points
			casino::members::Note("slot_pulls");   // 0.1.35: the ledger
		}
		const auto spin = casino::slots::PullWithOdds(g_rng, SlotOdds());
		auto& was = g_reelStops[a_ref->GetFormID()];
		const std::array<int, 3> from = was;
		was = spin.stop;
		const float dir = AxisDir();
		PlayAt(a_ref, Snd(L::kBase_SND_SLOT_COIN_IN, Sfx::kCoins), 110.0f);
		PlayLater(a_ref, 0.1, Snd(L::kBase_SND_SLOT_LEVER_PULL, Sfx::kLeverPull));
		PlayLater(a_ref, 0.45, Snd(L::kBase_SND_SLOT_LEVER_BACK, Sfx::kLeverBack));
		PlayFor(a_ref, 0.25, 2.35, Snd(L::kBase_SND_SLOT_REELS_LOOP, Sfx::kReelsRun));   // (a loop) until the last reel stops (2.6 s)
		// lever: down and back in 0.6 s (the knob comes toward the player)
		Animate(a_ref, 0.6, [dir](RE::TESObjectREFR* r, float t) {
			auto* lever = Node(r, "Lever");
			SetRotation(lever, Axis::X, -0.9f * dir * std::sin(t * kPi));
			Refresh(lever);
		});
		// reels: stop one after another at 1.6 / 2.1 / 2.6 s; the symbols run DOWN the window like a real machine,
		// at least 3 whole turns each
		for (int k = 0; k < 3; ++k) {
			const float a0 = ReelAngle(from[k]), a1 = ReelAngle(spin.stop[k]) - dir * float(3 + k) * 2.0f * kPi;
			const char* name = k == 0 ? "Reel1" : k == 1 ? "Reel2" : "Reel3";
			const double stopAt = 1.6 + 0.5 * k;
			Animate(a_ref, stopAt, [a0, a1, name](RE::TESObjectREFR* r, float t) {
				auto* reel = Node(r, name);
				SetRotation(reel, Axis::X, a0 + (a1 - a0) * EaseOut(t));
				Refresh(reel);
			});
			const std::uint32_t stopSnd[3] = { L::kBase_SND_SLOT_REEL_STOP_1, L::kBase_SND_SLOT_REEL_STOP_2, L::kBase_SND_SLOT_REEL_STOP_3 };
			PlayLater(a_ref, stopAt, Snd(stopSnd[k], Sfx::kReelStop));
		}
		Animate(a_ref, 2.7, nullptr, [spin, bet, theme, a_guest](RE::TESObjectREFR* r) {
			// 0.1.36b (his art v6): every pull feeds the Grand Jackpot; a rare one takes it all (extras.cpp)
			if (casino::extras::JackpotPull(bet, a_guest) > 0) {
				// 0.1.37: the house reacts - a croupier near the slots, the cashier if she is in the room
				casino::voice::Say(casino::voice::NearestCroupier(), L::kBase_VOICE_CRO_JACKPOT);
				casino::voice::Staff(L::kBase_REF_LENDER, L::kBase_VOICE_CASHIER_JACKPOT);
				casino::voice::Staff(L::kBase_REF_CLERK, L::kBase_VOICE_CLERK_JACKPOT);
				const std::uint32_t fanfare[5] = { L::kBase_SND_SLOT_JACKPOT, L::kBase_SND_JACKPOT_JARL, L::kBase_SND_JACKPOT_SANGUINE,
					L::kBase_SND_JACKPOT_EMPEROR, L::kBase_SND_JACKPOT_CARAVAN };
				PlayAt(r, Snd(fanfare[std::clamp(theme, 0, 4)], Sfx::kBigWin));
			}
			if (a_guest) {   // 0.1.36: a guest's pull - only the sound of it (and the hall's cheer for a jackpot)
				if (spin.multiplier >= 100) { casino::crowd::Cheer(r->GetPosition(), 1); PlayAt(r, Snd(L::kBase_SND_SLOT_WIN_BIG, Sfx::kBigWin)); }
				else if (spin.multiplier > 1) PlayAt(r, Snd(L::kBase_SND_SLOT_WIN_SMALL, Sfx::kCoins));
				else PlayAt(r, Snd(L::kBase_SND_SLOT_LOSE));
				return;
			}
			const auto& nm = kThemeNames[std::clamp(theme, 0, 4)];
			const std::string syms = std::format("{} - {} - {}", nm[int(spin.sym[0])], nm[int(spin.sym[1])], nm[int(spin.sym[2])]);
			const int win = bet * spin.multiplier;
			// each theme has its own jackpot fanfare (Dwemer: the general one)
			const std::uint32_t jackpot[5] = { L::kBase_SND_SLOT_JACKPOT, L::kBase_SND_JACKPOT_JARL, L::kBase_SND_JACKPOT_SANGUINE,
				L::kBase_SND_JACKPOT_EMPEROR, L::kBase_SND_JACKPOT_CARAVAN };
			if (spin.multiplier >= 100) {                                 // three of the top two symbols (x1000, x100)
				GiveGold(win);
				casino::members::AddWon(win, "a slot jackpot");   // 0.1.30e
				casino::members::Note("jackpots");                // 0.1.35: the ledger
				casino::crowd::Cheer(r->GetPosition(), 2);        // 0.1.35: the hall cheers
				casino::voice::Say(casino::voice::NearestCroupier(), L::kBase_VOICE_CRO_JACKPOT);   // 0.1.37
				PlayAt(r, Snd(jackpot[std::clamp(theme, 0, 4)], Sfx::kBigWin));
				PlayLater(r, 1.0, Snd(L::kBase_SND_SLOT_WIN_BIG, Sfx::kCoins));
				Hud(std::format("JACKPOT! {}: you win {} gold!", syms, win));
				casino::extras::News(std::format("You hit three of a kind at the slots: {} gold.", win));   // 0.1.36b: the Gazette
			} else if (spin.multiplier >= 20) {   // x50, x20
				GiveGold(win);
				casino::members::AddWon(win, "the slots");   // 0.1.30e
				casino::crowd::Cheer(r->GetPosition(), 1);   // 0.1.35
				PlayAt(r, Snd(L::kBase_SND_SLOT_WIN_BIG, Sfx::kBigWin));
				Hud(std::format("Big win! {}: you win {} gold!", syms, win));
				if (win >= 500) casino::extras::News(std::format("A big win at the slots: {} gold for you.", win));   // 0.1.36b
			} else if (spin.multiplier > 1) {
				GiveGold(win);
				casino::members::AddWon(win, "the slots");   // 0.1.30e
				PlayAt(r, Snd(L::kBase_SND_SLOT_WIN_SMALL, Sfx::kCoins));
				// 1.01 (his wish): no message for a small win - the reels and the coins say it
			} else if (spin.multiplier == 1) {
				GiveGold(win);
				casino::members::AddWon(win, "the slots");   // 0.1.30e
				PlayAt(r, Snd(L::kBase_SND_CHIPS_BET, Sfx::kCoins));
			} else {
				PlayAt(r, Snd(L::kBase_SND_SLOT_LOSE));
			}
		});
	}

	// 0.1.36 (his wish: "some NPCs will play slots"): a guest standing at a slot spot (spots.cpp, kind "slot") pulls the
	// machine in front of them every 8-20 s; nothing is paid. A machine you stand at is left to you.
	std::map<RE::FormID, double> g_guestPullAt;
	void GuestSlotsTick()
	{
		static double next = 0;
		const double  now = Now();
		if (now < next || Setting("GuestSlots", 1.0f) < 0.5f) return;
		next = now + 0.5;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (!cell) return;
		for (auto* g : casino::spots::AtSpots("slot")) {
			if (!g || g->GetParentCell() != cell) continue;
			double& at = g_guestPullAt[g->GetFormID()];
			if (at == 0) at = now + 3.0 + double(g_rng.unit()) * 8.0;
			if (now < at) continue;
			at = now + 8.0 + double(g_rng.unit()) * 12.0;
			// 1.04: the guest's machine is found once (she stays at it) - not a search of the whole room every pull
			const auto gp = g->GetPosition();
			auto& known = g_guestMachine[g->GetFormID()];
			RE::TESObjectREFR* best = known.get().get();
			if (!best || best->GetParentCell() != cell || std::hypot(best->GetPosition().x - gp.x, best->GetPosition().y - gp.y) >= 140.0f) {
				best = nullptr;
				float bestD = 140.0f;
				cell->ForEachReference([&](RE::TESObjectREFR* r) {
					if (r && SlotBetOf(r) > 0) {
						const float d = std::hypot(r->GetPosition().x - gp.x, r->GetPosition().y - gp.y);
						if (d < bestD) { bestD = d; best = r; }
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
				known = best ? best->GetHandle() : RE::ObjectRefHandle();
			}
			if (!best || Busy(best) || player->GetPosition().GetDistance(best->GetPosition()) < 110.0f) continue;
			// 1.04 (player review: "NPCs kept stealing my slots whilst I'm playing"): a machine you pulled is left alone 30 s
			if (auto it = g_playerPullAt.find(best->GetFormID()); it != g_playerPullAt.end() && now - it->second < Setting("GuestSlotWait", 30.0f)) continue;
			g->NotifyAnimationGraph("IdleForceDefaultState");
			PullSlot(best, true);
		}
	}

	// ------------------------------------------------------------------ the bet page (Magelight UI): roulette + Kynareth's Wheel
	const ML::MagelightApi4* g_ui = nullptr;
	ML::ModId                g_mod = 0;
	ML::ViewId               g_betView = 0;
	bool                     g_betReady = false;
	RE::ObjectRefHandle      g_betFor;            // the wheel the page is open for
	std::string              g_betMode;           // "roulette" / "kynareth"
	// 0.1.20: the bookie's page (fight.html): the card, the odds and the bets of the Fight Club
	ML::ViewId               g_fightView = 0;
	bool                     g_fightReady = false;
	// 0.1.25: the clerk's page (member.html): membership levels, a room for the night
	ML::ViewId               g_memberView = 0;
	bool                     g_memberReady = false;

	void RunOnGameThread(std::function<void()> a_task)
	{
		if (g_ui) {
			auto*      box = new std::function<void()>(std::move(a_task));
			const auto run = [](void* a_user) {
				std::unique_ptr<std::function<void()>> task(static_cast<std::function<void()>*>(a_user));
				(*task)();
			};
			if (g_ui->PostGameTask(run, box) == ML::Result::Ok) return;
			a_task = std::move(*box);
			delete box;
		}
		if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask(std::move(a_task));
	}

	void SpinRoulette(RE::TESObjectREFR* a_wheel, std::vector<casino::roulette::Bet> a_bets);
	void SpinKynareth(RE::TESObjectREFR* a_wheel, casino::party::WSym a_bet, int a_stake);

	void CloseBets()
	{
		if (!g_ui || !g_betView) return;
		if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) g_ui->ReleaseUIMode(g_mod);
		g_ui->ShowView(g_betView, false);
	}

	int StakeCap() { return (std::max)(1, (std::min)(int(Setting("MaxStake", 250.0f)), casino::members::WheelMax())); }   // 0.1.25; 0.1.31: the wheel cap of your level
	// "gsBet" from the page: "roulette;<chip>;<kind>:<n>=<amount>,<kind>=<amount>,..." (no "=": the chip) or
	// "kynareth;<stake>;<symbol 0-5>" or "close"
	void OnBetMessage(const std::string& a_msg)
	{
		CloseBets();
		if (a_msg == "close") return;
		auto* wheel = g_betFor.get().get();
		if (!wheel) return;
		const auto p1 = a_msg.find(';'), p2 = a_msg.find(';', p1 + 1);
		if (p1 == std::string::npos || p2 == std::string::npos) return;
		const std::string mode = a_msg.substr(0, p1), list = a_msg.substr(p2 + 1);
		const int baseStake = std::clamp(std::atoi(a_msg.substr(p1 + 1, p2 - p1 - 1).c_str()), 1, StakeCap());   // 0.1.25: capped
		if (mode == "kynareth") {
			const int sym = std::clamp(std::atoi(list.c_str()), 0, 5);
			SpinKynareth(wheel, casino::party::WSym(sym), baseStake);
			return;
		}
		std::vector<RL::Bet> bets;
		std::size_t at = 0;
		while (at < list.size()) {
			auto end = list.find(',', at);
			if (end == std::string::npos) end = list.size();
			std::string item = list.substr(at, end - at);
			at = end + 1;
			int stake = baseStake;                         // "<bet>=<amount>": each bet its own chips (bet page 0.1.2)
			if (const auto eq = item.find('='); eq != std::string::npos) {
				stake = std::clamp(std::atoi(item.c_str() + eq + 1), 1, StakeCap());
				item.resize(eq);
			}
			const auto colon = item.find(':');
			const std::string kind = item.substr(0, colon);
			const int n = colon == std::string::npos ? 0 : std::atoi(item.c_str() + colon + 1);
			if (kind == "num" && n >= 0 && n <= 36) bets.push_back(RL::MakeStraight(n, stake));
			else if (kind == "dozen" && n >= 1 && n <= 3) bets.push_back(RL::MakeDozen(n, stake));
			else if (kind == "column" && n >= 1 && n <= 3) bets.push_back(RL::MakeColumn(n, stake));
			else if (kind == "red") bets.push_back(RL::MakeOutside(RL::BetKind::Red, stake));
			else if (kind == "black") bets.push_back(RL::MakeOutside(RL::BetKind::Black, stake));
			else if (kind == "odd") bets.push_back(RL::MakeOutside(RL::BetKind::Odd, stake));
			else if (kind == "even") bets.push_back(RL::MakeOutside(RL::BetKind::Even, stake));
			else if (kind == "low") bets.push_back(RL::MakeOutside(RL::BetKind::Low, stake));
			else if (kind == "high") bets.push_back(RL::MakeOutside(RL::BetKind::High, stake));
		}
		if (!bets.empty()) SpinRoulette(wheel, std::move(bets));
	}

	std::string PagePath()
	{
		wchar_t buf[MAX_PATH]{};
		GetModuleFileNameW(nullptr, buf, MAX_PATH);
		const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"bets.html").u8string();
		return std::string(reinterpret_cast<const char*>(u.data()), u.size());
	}

	bool OnDiceEvent(const ML::EventData* a_event);   // the dice tables' page (below)
	void SetupDice();
	void SetupFight();
	void SetupFightHud();   // 0.1.21c: the fighters' health bars (a HUD, no input)
	void SetupMemberPage(); // 0.1.25: the clerk's membership page
	ML::ViewId g_fightHud = 0;
	bool       g_fightHudShown = false;
	void SetupPokerUi();    // 0.1.22: his Cloud District Hold'em page (the strip and the panel; a HUD, no input)
	void SetupPurse();      // 1.02: the purse (a septim and your gold at the left edge when it changes; a HUD, no input)
	ML::ViewId g_purse = 0;
	bool       g_purseReady = false, g_purseShown = false;
	ML::ViewId g_uiModeView = 0;   // 1.02: the view that holds the cursor now (UIModeEntered / UIModeExited), 0 = none
	ML::ViewId g_pokerUi = 0;
	bool       g_pokerUiShown = false, g_pokerUiReady = false;
	std::string g_pokerUiPending;   // the last state, sent once the page is ready
	void SetupDicePick();   // 0.1.22: the dice tables' clickable panel (your move: a cursor, the game goes on)
	ML::ViewId  g_dicePick = 0;
	bool        g_dicePickShown = false, g_dicePickReady = false, g_dicePickReleasing = false;
	double      g_dicePickAskedAt = 0;   // (the UI mode is entered a frame or two after the request)
	std::string g_dicePickJson;
	// 0.1.34 (his wish: one UI for the card games): the action bar (bar.html) for Hold'em, Blackjack and Dice Poker -
	// shown while you sit at one of them; on your turn it takes the cursor (UI mode, no pause) unless you chose the keys (K)
	void SetupBar();
	ML::ViewId  g_bar = 0;
	bool        g_barShown = false, g_barReady = false, g_barMouse = false, g_barReleasing = false;
	bool        g_barKeysOnly = false;   // K: the keys for this visit to the table
	bool        g_barMouseAsked = false; // K: the mouse (also with BarMouse=0)
	int         g_barTurnNo = -1, g_barLostTurn = -2;   // the turn the cursor was taken away (a menu): not asked again
	bool        g_barLastTurn = false;   // 0.1.39: the last Bar() call's turn (to show it again after the rules book)
	bool        g_barRetake = false;     // 0.1.39: the rules book took the cursor from the bar - give it back when it closes
	struct PreGame { int table = -1, seat = -1; } g_pre;   // 0.1.39: you sat down - nothing starts before Play
	double      g_barAskedAt = 0;
	std::string g_barJson;
	// 0.1.34b (his wish + art v4): the moves as real buttons ON THE TABLE in front of your chair (BarStyle=1). The bar page
	// then draws only the words under them, the raise amount over the slate, click areas over them (screen positions
	// from the camera, every frame) and a slim strip with the hint and your cards / dice.
	struct TBtn
	{
		std::string         id;
		std::uint32_t       base = 0;
		RE::ObjectRefHandle ref;
		bool                on = false;
		RE::NiPoint3        pos;
		float               cap = 0.0f;   // the cap's offset now (up: chosen, down: off / pressed)
	};
	struct TFrame { bool set = false; RE::NiPoint3 c; RE::NiPoint2 away, right; float row = 0.0f, yaw = 0.0f; };
	TFrame              g_tf;
	std::vector<TBtn>   g_tb;
	RE::ObjectRefHandle g_tboard;
	RE::NiPoint3        g_tboardPos;
	bool                g_barRaiseOn = false;   // 0.1.35: a raise can be made now (the mouse wheel moves the amount)
	bool                g_barDiceOn = false;    // 0.1.35b: dice to pick now (the mouse wheel walks through them)
	std::string         g_barFocus;          // the page's chosen button ("focus:<id>")
	int                 g_barAmt = 0, g_barRaiseMax = 0, g_barRaiseTurn = -1;
	std::string         g_barPressed;        // pressed a moment ago (the cap goes down)
	double              g_barPressedUntil = 0;
	std::string         g_barSpots;          // the last screen positions sent
	std::vector<std::pair<std::string, RE::NiPoint3>> g_barTargets;   // 0.1.34c: more things to look at + press (your dice, your cards)
	std::string         g_barGaze;           // what you look at now (the middle of the screen), "" = nothing
	bool                g_barStyleSent = false;

	// 0.1.43: the language lines for a page (lang.js: window.gsLang; the Hold'em page: window.cdhLang, his own)
	void SendLanguage(ML::ViewId a_view)
	{
		if (!g_ui || !a_view) return;
		const std::string j = casino::lang::PairsJson();
		const bool        log = Setting("LangLogMissing", 0.0f) > 0.5f;
		g_ui->InvokeJS(a_view, std::format("window.gsLang && window.gsLang({}, {}); window.cdhLang && window.cdhLang({});", j, log ? "true" : "false", j).c_str());
	}
	void OnUIEvent(const ML::EventData* a_event, void*)
	{
		// 1.02: which of our views holds the cursor (CursorGuardTick lets go of it when that page is closed)
		if (a_event && a_event->type == ML::Event::UIModeEntered) g_uiModeView = a_event->view;
		else if (a_event && a_event->type == ML::Event::UIModeExited && (!a_event->view || a_event->view == g_uiModeView)) g_uiModeView = 0;   // 1.04: only the holder's exit
		// 0.1.43: every page gets the language when it has loaded; lang.js reports the texts the file lacks
		if (a_event && a_event->view && (a_event->type == ML::Event::ViewDomReady || a_event->type == ML::Event::ViewReloaded)) {
			{ std::lock_guard lk(g_langViewsMx); g_langViews.insert(a_event->view); }
			SendLanguage(a_event->view);
		} else if (a_event && a_event->type == ML::Event::ViewDestroyed) {
			std::lock_guard lk(g_langViewsMx);
			g_langViews.erase(a_event->view);
		} else if (a_event && a_event->type == ML::Event::ConsoleMessage && a_event->detail && std::string_view(a_event->detail).starts_with("GSLANGMISS:")) {
			casino::lang::NoteMissing(std::string_view(a_event->detail).substr(11));
			return;
		}
		if (a_event && casino::range::OnUIEvent(a_event)) return;   // 0.1.25: the Shooting Hall's pages
		if (a_event && casino::drink::OnUIEvent(a_event)) return;   // 0.1.25: the drinking contest's panel
		if (a_event && casino::contests::OnUIEvent(a_event)) return;   // 0.1.26: the mead slide / sweetroll panel
		if (a_event && casino::loan::OnUIEvent(a_event)) return;       // 0.1.30: the moneylender's page
		if (a_event && casino::pit::OnUIEvent(a_event)) return;        // 1.06: the Pitmaster's card
		if (a_event && casino::extras::OnUIEvent(a_event)) return;     // 0.1.36b: the announcer, the Gazette
		if (a_event && casino::house::OnUIEvent(a_event)) return;      // 0.1.36c: the rules book, the keys board
		if (a_event && OnDiceEvent(a_event)) return;
		if (a_event && g_dicePick && a_event->view == g_dicePick) {   // 0.1.22: the clickable dice panel
			if (a_event->type == ML::Event::ViewDomReady) {
				g_dicePickReady = true;
				if (!g_dicePickJson.empty()) g_ui->InvokeJS(g_dicePick, ("window.gsPick && window.gsPick(" + g_dicePickJson + ")").c_str());
			} else if (a_event->type == ML::Event::UIModeEntered) {
				// 1.02 (a player: the camera did not move after leaving a table): the cursor comes a frame or two after
				// the request - if the panel was closed meanwhile, give it straight back
				if (!g_dicePickShown) {
					g_dicePickReleasing = true;
					// 1.07c: ReleaseUIMode only works for the owner - if the host has already dropped the owner (the stand-up
					// released before this queued entry ran), release would be a no-op and the mode would stay up with no owner.
					if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) g_ui->ReleaseUIMode(g_mod);
					else if (g_ui->ExitUIMode) g_ui->ExitUIMode();
					logger::info("dice: the cursor came after the panel had closed - given back");
				}
			} else if (a_event->type == ML::Event::UIModeExited) {
				const bool byHim = g_dicePickShown && !g_dicePickReleasing;   // Escape (or a menu) ended it, not us
				g_dicePickReleasing = false;
				if (byHim) {
					g_ui->ShowView(g_dicePick, false);
					g_dicePickShown = false;
					RunOnGameThread([]() { { casino::dice::PickClosed(); casino::liars::PickClosed(); casino::shell::PickClosed(); } });
					logger::info("dice: the clickable panel was closed (Escape): keys from now on");
				}
			} else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("dice panel (clickable) did not load: {}", a_event->detail ? a_event->detail : "");
				g_dicePick = 0;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("dice panel (clickable) error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_bar && a_event->view == g_bar) {   // 0.1.34: the action bar
			if (a_event->type == ML::Event::ViewDomReady) {
				g_barReady = true;
				if (!g_barJson.empty()) g_ui->InvokeJS(g_bar, ("window.gsBar && window.gsBar(" + g_barJson + ")").c_str());
				g_ui->InvokeJS(g_bar, g_barMouse ? "window.gsBarMode && window.gsBarMode('mouse')" : "window.gsBarMode && window.gsBarMode('keys')");
			} else if (a_event->type == ML::Event::UIModeEntered) {
				// 1.02 (a player: "after leaving the Hold'em table I can't move my camera"): the cursor comes a frame or two
				// after the request; if you stood up (or the turn ended) meanwhile, BarMode(false) found nothing to give back
				// and the cursor stayed with a hidden bar - the camera frozen. Give it straight back.
				if (!g_barMouse) {
					g_barReleasing = true;
					if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) g_ui->ReleaseUIMode(g_mod);   // 1.07c: as the dice panel above
					else if (g_ui->ExitUIMode) g_ui->ExitUIMode();
					logger::info("bar: the cursor came after it was given up - given back");
				}
			} else if (a_event->type == ML::Event::UIModeRefused) {
				if (g_barMouse) {   // 1.02: not entered after all - keys for this turn
					g_barMouse = false;
					g_barLostTurn = g_barTurnNo;
					g_ui->InvokeJS(g_bar, "window.gsBarMode && window.gsBarMode('keys')");
					logger::info("bar: the cursor was refused - keys for this turn");
				}
			} else if (a_event->type == ML::Event::UIModeExited) {
				const bool byHim = g_barMouse && !g_barReleasing;   // a menu (or Escape) took the cursor away, not us
				g_barReleasing = false;
				if (g_barMouse) {
					g_barMouse = false;
					g_ui->InvokeJS(g_bar, "window.gsBarMode && window.gsBarMode('keys')");
				}
				if (byHim) { g_barLostTurn = g_barTurnNo; logger::info("bar: the cursor was taken away - keys for this turn"); }
			} else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("action bar did not load: {}", a_event->detail ? a_event->detail : "");
				g_bar = 0;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("action bar error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_pokerUi && a_event->view == g_pokerUi) {   // 0.1.22: the Hold'em page
			if (a_event->type == ML::Event::ViewDomReady) {
				g_pokerUiReady = true;
				// where the panel sits and how big it is (as his standalone's ini: HoldemPanelSide 0 right / 1 left, ...)
				g_ui->InvokeJS(g_pokerUi, std::format("window.cdh && window.cdh.config && window.cdh.config({{\"left\":{},\"top\":{},\"scale\":{},\"strip\":true,\"stripBottom\":{}}})",
					Setting("HoldemPanelSide", 0.0f) > 0.5f ? "true" : "false", std::clamp(Setting("HoldemPanelTop", 12.0f), 0.0f, 80.0f),
					std::clamp(Setting("HoldemPanelScale", 1.0f), 0.6f, 1.6f), (std::max)(std::clamp(Setting("HoldemStripBottom", 5.0f), 0.0f, 80.0f), Setting("BarUi", 1.0f) > 0.5f ? std::clamp(Setting("BarHoldemStripBottom", 17.0f), 0.0f, 80.0f) : 0.0f)).c_str());   // 0.1.34: over the action bar
				if (!g_pokerUiPending.empty()) g_ui->InvokeJS(g_pokerUi, ("window.cdh && window.cdh.state(" + g_pokerUiPending + ")").c_str());
			} else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("Hold'em page did not load: {}", a_event->detail ? a_event->detail : "");
				g_pokerUi = 0;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("Hold'em page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_purse && a_event->view == g_purse) {   // 1.02: the purse
			if (a_event->type == ML::Event::ViewDomReady) g_purseReady = true;
			else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("purse page did not load: {}", a_event->detail ? a_event->detail : "");
				g_purse = 0;
				g_purseReady = false;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("purse page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_fightHud && a_event->view == g_fightHud) {   // 0.1.21c: the health bars
			if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("fight HUD did not load: {}", a_event->detail ? a_event->detail : "");
				g_fightHud = 0;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("fight HUD error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_memberView && a_event->view == g_memberView) {   // 0.1.25: the clerk's page
			if (a_event->type == ML::Event::ViewDomReady) g_memberReady = true;
			else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("member page did not load: {}", a_event->detail ? a_event->detail : "");
				g_memberView = 0;
				g_memberReady = false;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("member page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (a_event && g_fightView && a_event->view == g_fightView) {   // 0.1.20: the bookie's page
			if (a_event->type == ML::Event::ViewDomReady) g_fightReady = true;
			else if (a_event->type == ML::Event::ViewLoadFailed) {
				logger::error("fight page did not load: {}", a_event->detail ? a_event->detail : "");
				g_fightView = 0;
				g_fightReady = false;
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
				logger::warn("fight page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return;
		}
		if (!a_event || !g_betView || a_event->view != g_betView) return;
		switch (a_event->type) {
		case ML::Event::ViewDomReady: g_betReady = true; break;
		case ML::Event::UIModeExited: g_ui->ShowView(g_betView, false); break;
		case ML::Event::ViewLoadFailed:
			logger::error("bet page did not load: {}", a_event->detail ? a_event->detail : "");
			g_betView = 0;
			g_betReady = false;
			break;
		case ML::Event::ConsoleMessage:
			if (a_event->x >= 2) logger::warn("bet page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			break;
		default: break;
		}
	}

	void SetupMagelight()
	{
		g_ui = ML::RequestApi4();
		if (!g_ui) { logger::warn("Magelight UI not found: wheels use the ini bets"); return; }
		ML::ModDesc desc{};
		desc.size = sizeof(desc);
		desc.modId = "GoldenSeptim";
		desc.displayName = "The Golden Septim";
		desc.modVersion = ML::PackVersion(1, 0, 0);   // 1.00
		desc.minHostVersion = kMinMagelight;
		desc.callbackThread = ML::CallbackThread::GameThread;
		desc.onEvent = OnUIEvent;
		if (g_ui->RegisterMod(&desc, &g_mod) != ML::Result::Ok) { logger::error("Magelight UI refused the mod (needs 1.9.0+)"); g_ui = nullptr; return; }
		SetupDice();
		SetupFight();
		SetupFightHud();
		SetupPurse();      // 1.02
		SetupMemberPage();
		casino::range::SetupViews();   // 0.1.25: range.html, rangehud.html, throw.html
		casino::drink::SetupViews();   // 0.1.25: drink.html
		casino::contests::SetupViews();   // 0.1.26: party.html
		casino::loan::SetupViews();       // 0.1.30: loan.html (the moneylender)
		casino::pit::SetupViews();        // 1.06: pit.html (the Pitmaster's card)
		casino::extras::SetupViews();     // 0.1.36b: toast.html (the announcer), gazette.html
		casino::house::SetupViews();      // 0.1.36c: rules.html (the House Rules), keys.html (the House Signals)
		SetupPokerUi();
		SetupDicePick();
		SetupBar();   // 0.1.34
		const std::string page = PagePath();
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "bets";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(g_mod, &vd, &g_betView) != ML::Result::Ok || !g_betView) {
			logger::error("could not create the bet page {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_betView = 0;
			return;
		}
		casino::PadPage(g_betView, true);   // 1.02: the gamepad on this page (only while it has the cursor and a pad is in use)
		g_ui->RegisterJSListenerEx(g_betView, "gsBet", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			RunOnGameThread([msg]() { OnBetMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_betView);   // 0.1.38: the button click sound
		logger::info("Magelight UI: bet page {}", page);
	}

	std::string Js(std::string_view a_text)
	{
		std::string out = "\"";
		for (const char c : a_text) {
			if (c == '"' || c == '\\') out += '\\';
			if (c != '\n' && c != '\r') out += c;
		}
		return out + "\"";
	}

	// 0.1.42 (his pick): the bet page shows the Wheel of the Divines' last numbers (newest first), as real tables do. The
	// first look of a game session shows numbers spun before you came (drawn fair, not saved).
	std::deque<int> g_rouLast;
	std::string RouletteLastJson()
	{
		if (g_rouLast.empty()) for (int i = 0; i < 10; ++i) g_rouLast.push_back(RL::Spin(g_rng));
		std::string j = "[";
		for (std::size_t i = 0; i < g_rouLast.size(); ++i) j += (i ? "," : "") + std::to_string(g_rouLast[i]);
		return j + "]";
	}
	void RouletteRemember(int a_pocket)
	{
		if (g_rouLast.empty()) RouletteLastJson();
		g_rouLast.push_front(a_pocket);
		while (g_rouLast.size() > 10) g_rouLast.pop_back();
	}
	bool OpenBets(RE::TESObjectREFR* a_wheel, const char* a_mode)
	{
		if (!g_ui || !g_betView || !g_betReady || !g_ui->IsViewValid(g_betView)) return false;
		g_betFor = a_wheel->GetHandle();
		g_betMode = a_mode;
		if (g_betMode == "roulette") casino::voice::Say(casino::voice::HostOr(L::kBase_REF_ROULETTE_CROUPIER), L::kBase_VOICE_CRO_ROU_BETS, 0.0f, 0.6f);   // 0.1.37
		const auto js = std::format("window.gsOpen && window.gsOpen({}, {}, {}, {}, {})", Js(a_mode), PlayerGold(),
			int(Setting(g_betMode == "roulette" ? "RouletteStake" : "WheelStake", 10.0f)), StakeCap(),   // 0.1.25: your membership's limit
			g_betMode == "roulette" ? RouletteLastJson() : std::string("[]"));                            // 0.1.42: the last numbers
		g_ui->InvokeJS(g_betView, js.c_str());
		g_ui->ShowView(g_betView, true);
		if (g_ui->RequestUIMode(g_betView, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_betView, false); return false; }
		return true;
	}

	// ------------------------------------------------------------------ the dice tables (0.1.11): sounds + score panel
	// The game is played with real dice on the table (dice.cpp). Here: the dice sounds (his SkyDice wavs, copied to
	// Sound\FX\GoldenSeptim\Dice) and the score panel, a small Magelight HUD view (no cursor, no input):
	// Data\Magelight\GoldenSeptim\dicepanel.html, window.gsDice(json) / window.gsDiceHide().
	ML::ViewId  g_dicePanel = 0;
	bool        g_dicePanelShown = false;
	std::string g_diceSoundRoot;

	std::filesystem::path GameDir()
	{
		wchar_t buf[MAX_PATH]{};
		GetModuleFileNameW(nullptr, buf, MAX_PATH);
		return std::filesystem::path(buf).parent_path();
	}

	// 1.03 (a player with DSD - Dynamic String Distributor: "the casino's NPCs show the wrong names"): our NPCs are template
	// copies (TPLT + Use Traits: their faces come from the vanilla template's face files). The game shows our own names;
	// with DSD the template's (translated) name showed instead. The names are read from GoldenSeptim.esp itself (an esp
	// translated with xTranslator keeps its names) and put back on our NPCs once everything has loaded, and after every
	// load. ini NpcNames=0: off.
	std::vector<std::pair<std::uint32_t, std::string>> g_npcNames;   // local form id, FULL
	bool g_npcNamesRead = false;
	void ReadNpcNames()
	{
		g_npcNamesRead = true;
		g_npcNames.clear();
		const auto path = GameDir() / L"Data" / std::filesystem::path(std::string(L::kPlugin));
		std::ifstream f(path, std::ios::binary);
		if (!f) { logger::warn("names: could not read {}", path.string()); return; }
		const std::vector<char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
		auto u32 = [&b](std::size_t o) { std::uint32_t v = 0; std::memcpy(&v, b.data() + o, 4); return v; };
		auto u16 = [&b](std::size_t o) { std::uint16_t v = 0; std::memcpy(&v, b.data() + o, 2); return v; };
		auto tag = [&b](std::size_t o, const char* t) { return std::memcmp(b.data() + o, t, 4) == 0; };
		if (b.size() < 24 || !tag(0, "TES4")) return;
		const std::uint32_t hsz = u32(4);
		if (u32(8) & 0x80) { logger::info("names: the plugin is localized - the names are left to the game"); return; }
		std::uint32_t masters = 0;   // our own form ids: the high byte = the number of masters
		for (std::size_t i = 24; i + 6 <= 24 + hsz && i + 6 <= b.size(); i += 6 + u16(i + 4))
			if (tag(i, "MAST")) ++masters;
		for (std::size_t i = 24 + hsz; i + 24 <= b.size();) {
			if (!tag(i, "GRUP")) break;
			const std::uint32_t gsz = u32(i + 4);
			if (gsz < 24 || i + gsz > b.size()) break;
			if (tag(i + 8, "NPC_") && u32(i + 12) == 0) {
				for (std::size_t r = i + 24; r + 24 <= i + gsz;) {
					const std::uint32_t rsz = u32(r + 4), rfl = u32(r + 8), fid = u32(r + 12);
					if (tag(r, "NPC_") && !(rfl & 0x40000) && (fid >> 24) == masters) {
						for (std::size_t s = r + 24; s + 6 <= r + 24 + rsz;) {
							const std::uint16_t ssz = u16(s + 4);
							if (tag(s, "FULL") && ssz > 1) { g_npcNames.emplace_back(fid & 0xFFFFFF, std::string(b.data() + s + 6, ssz - 1)); break; }
							s += 6 + ssz;
						}
					}
					r += 24 + rsz;
				}
			}
			i += gsz;
		}
		logger::info("names: {} NPC names read from {}", g_npcNames.size(), path.filename().string());
	}
	void PutNpcNames(const char* a_when)
	{
		if (Setting("NpcNames", 1.0f) < 0.5f) return;
		if (!g_npcNamesRead) ReadNpcNames();
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) return;
		int changed = 0;
		for (const auto& [id, name] : g_npcNames) {
			auto* npc = casino::FastForm<RE::TESNPC>(id, L::kPlugin);
			if (!npc) continue;
			const char* now = npc->fullName.c_str();
			if (now && name == now) continue;
			npc->fullName = RE::BSFixedString(name.c_str());
			++changed;
		}
		if (changed) logger::info("names: {} NPC names put back ({})", changed, a_when);
	}

	bool TryPlayFile(const std::string& a_path, float a_volume)
	{
		auto* audio = RE::BSAudioManager::GetSingleton();
		if (!audio) return false;
		RE::BSResource::ID id;
		id.GenerateFromPath(a_path.c_str());
		RE::BSSoundHandle handle;
		audio->GetSoundHandleByFile(handle, id, 0x1A, 128);
		if (!handle.IsValid()) return false;
		handle.SetVolume(a_volume);
		return handle.Play();
	}
	// "name:volume": Sound\FX\GoldenSeptim\Dice\<name>.wav
	void PlayDiceFile(const std::string& a_request)
	{
		if (Setting("Sounds", 1.0f) < 0.5f) return;
		std::string name = a_request;
		float       volume = 1.0f;
		if (const auto colon = a_request.find(':'); colon != std::string::npos) {
			name = a_request.substr(0, colon);
			volume = std::clamp(float(std::atof(a_request.c_str() + colon + 1)), 0.0f, 1.0f);
		}
		if (name.empty() || name.size() > 24 || !std::all_of(name.begin(), name.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; })) return;
		volume *= std::clamp(Setting("SoundVolume", 1.0f), 0.0f, 1.0f);
		const std::string file = "GoldenSeptim\\Dice\\" + name + ".wav";
		if (!g_diceSoundRoot.empty()) { TryPlayFile(g_diceSoundRoot + file, volume); return; }
		for (const char* root : { "Sound\\FX\\", "Data\\Sound\\FX\\", "sound\\fx\\" })
			if (TryPlayFile(root + file, volume)) { g_diceSoundRoot = root; return; }
	}

	void ShowDicePanel(const std::string& a_json)
	{
		if (!g_ui || !g_dicePanel) return;
		g_ui->InvokeJS(g_dicePanel, ("window.gsDice && window.gsDice(" + a_json + ")").c_str());
		if (!g_dicePanelShown) { g_ui->ShowView(g_dicePanel, true); g_dicePanelShown = true; }
	}
	void HideDicePanel()
	{
		if (!g_ui || !g_dicePanel || !g_dicePanelShown) return;
		g_ui->ShowView(g_dicePanel, false);
		g_dicePanelShown = false;
	}

	bool OnDiceEvent(const ML::EventData* a_event)
	{
		if (!g_dicePanel || a_event->view != g_dicePanel) return false;
		if (a_event->type == ML::Event::ViewLoadFailed) {
			logger::error("dice panel did not load: {}", a_event->detail ? a_event->detail : "");
			g_dicePanel = 0;
		} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) {
			logger::warn("dice panel error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		}
		return true;
	}

	void SetupDice()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"dicepanel.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "dicepanel";
		vd.htmlPath = page.c_str();
		vd.anchor = ML::Anchor::TopRight;
		vd.x = 24;
		vd.y = 24;
		vd.w = 440;
		vd.h = int(Setting("DicePanelHeight", 1000.0f));   // 0.1.42b (his test: long text was cut at 480): the page is as tall as its text
		vd.fullscreen = false;
		vd.clickThrough = true;   // a HUD: never takes input, the game goes on
		vd.startVisible = false;
		vd.layer = ML::Layer::Hud;
		if (casino::CreateView(g_mod, &vd, &g_dicePanel) != ML::Result::Ok || !g_dicePanel) {
			logger::error("could not create the dice panel {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_dicePanel = 0;
			return;
		}
		logger::info("Magelight UI: dice panel {}", page);
	}

	// 0.1.20: the bookie's page (Fight Club): the card, the odds, the bets. Like the bet page, but it does not pause
	// the game by itself - fights.cpp asks for the UI mode when the bookie opens it.
	void SetupFight()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"fight.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "fight";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(g_mod, &vd, &g_fightView) != ML::Result::Ok || !g_fightView) {
			logger::error("could not create the fight page {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_fightView = 0;
			return;
		}
		casino::PadPage(g_fightView, true);   // 1.02: the gamepad on this page (only while it has the cursor and a pad is in use)
		g_ui->RegisterJSListenerEx(g_fightView, "gsFightMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			RunOnGameThread([msg]() { casino::fights::OnMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_fightView);   // 0.1.38: the button click sound
		logger::info("Magelight UI: fight page {}", page);
	}

	// 0.1.25: the clerk's page - like the bookie's (a popup with the mouse, the game waits)
	void SetupMemberPage()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"member.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "member";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(g_mod, &vd, &g_memberView) != ML::Result::Ok || !g_memberView) {
			logger::error("could not create the member page {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_memberView = 0;
			return;
		}
		casino::PadPage(g_memberView, true);   // 1.02: the gamepad on this page (only while it has the cursor and a pad is in use)
		g_ui->RegisterJSListenerEx(g_memberView, "gsMemberMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			RunOnGameThread([msg]() { casino::members::OnMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_memberView);   // 0.1.38: the button click sound
		logger::info("Magelight UI: member page {}", page);
	}

	// 0.1.21c: the fighters' health bars during a bout - a full-screen HUD that takes no input (the bars sit at the
	// top middle of the screen, the page places them). Data\Magelight\GoldenSeptim\fighthud.html, window.gsHud(json).
	void SetupFightHud()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"fighthud.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "fighthud";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = true;   // a HUD: never takes input, the fight goes on
		vd.startVisible = false;
		vd.layer = ML::Layer::Hud;
		if (casino::CreateView(g_mod, &vd, &g_fightHud) != ML::Result::Ok || !g_fightHud) {
			logger::error("could not create the fight HUD {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_fightHud = 0;
			return;
		}
		logger::info("Magelight UI: fight HUD {}", page);
	}

	// 1.02 (his wish: "when playing slots I have no idea how much gold I have"): the purse - a small septim and your gold at
	// the left edge, a little below the middle (nothing of the game's or ours sits there), shown for 3 s when your gold
	// changes in the casino. Data\Magelight\GoldenSeptim\purse.html, window.gsPurse({g, d, s}). ini PurseShow (1 / 0),
	// PurseSize (%, 100).
	void SetupPurse()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"purse.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "purse";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = true;   // a HUD: never takes input
		vd.startVisible = false;
		vd.layer = ML::Layer::Hud;
		if (casino::CreateView(g_mod, &vd, &g_purse) != ML::Result::Ok || !g_purse) {
			logger::error("could not create the purse {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_purse = 0;
			return;
		}
		logger::info("Magelight UI: purse {}", page);
	}

	// 0.1.22: his standalone's Hold'em page, Data\Magelight\GoldenSeptim\holdem\index.html (+ cards\*.png): full screen,
	// click-through, the page draws the strip at the bottom and the panel at the side. window.cdh.state(json).
	void SetupPokerUi()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"holdem" / L"index.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "holdem";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = true;
		vd.startVisible = false;
		vd.layer = ML::Layer::Hud;
		if (casino::CreateView(g_mod, &vd, &g_pokerUi) != ML::Result::Ok || !g_pokerUi) {
			logger::error("could not create the Hold'em page {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_pokerUi = 0;
			return;
		}
		logger::info("Magelight UI: Hold'em page {}", page);
	}

	// 0.1.22: the dice tables' clickable panel, Data\Magelight\GoldenSeptim\dicepick.html (full screen, takes clicks
	// while it holds UI mode - only on your move). window.gsPick(json); a click: gsDiceKey("key:<scancode>") / ("off").
	void SetupDicePick()
	{
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"dicepick.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "dicepick";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Panel;
		if (casino::CreateView(g_mod, &vd, &g_dicePick) != ML::Result::Ok || !g_dicePick) {
			logger::error("could not create the clickable dice panel {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_dicePick = 0;
			return;
		}
		casino::PadPage(g_dicePick, false);   // 1.02: the gamepad on this page (only while it has the cursor and a pad is in use)
		g_ui->RegisterJSListenerEx(g_dicePick, "gsDiceKey", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			RunOnGameThread([msg]() {   // 0.1.33: + Liar's Dice; 0.1.43: + the shell game's cups
				if (casino::liars::Active()) casino::liars::OnPickMsg(msg);
				else if (casino::shell::Active()) casino::shell::OnPickMsg(msg);
				else casino::dice::OnPickMsg(msg);
			});
		}, nullptr);
		casino::ClickSounds(g_dicePick);   // 0.1.38: the button click sound
		logger::info("Magelight UI: clickable dice panel {}", page);
	}

	// 0.1.34: the action bar, Data\Magelight\GoldenSeptim\bar.html (full screen, takes clicks only while it holds UI mode)
	void SetupBar()
	{
		if (Setting("BarUi", 1.0f) < 0.5f) { logger::info("bar: off (BarUi=0): the tables play with keys and their old panels"); return; }
		const auto u = (GameDir() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"bar.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "bar";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Panel;
		if (casino::CreateView(g_mod, &vd, &g_bar) != ML::Result::Ok || !g_bar) {
			logger::error("could not create the action bar {}: {}", page, g_ui->GetLastErrorMessage(g_mod));
			g_bar = 0;
			return;
		}
		casino::PadPage(g_bar, false);   // 1.02: the gamepad on this page (only while it has the cursor and a pad is in use)
		g_ui->RegisterJSListenerEx(g_bar, "gsBarMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			RunOnGameThread([msg]() { casino::BarMsg(msg); });
		}, nullptr);
		casino::ClickSounds(g_bar);   // 0.1.38: the button click sound
		logger::info("Magelight UI: action bar {}", page);
	}

	// ------------------------------------------------------------------ the roulette (Wheel of the Divines)
	// Pocket i of kWheel sits PocketDir * i * 360/37 degrees from +Y (zero at +Y, as the model). The rotor turns about Z
	// (counter-clockwise for positive angles), the ball runs the other way on the bowl and falls in at the end.
	std::map<RE::FormID, float> g_rotorAngle;
	// 0.1.36 (his wish: "make bets on roulette visible on the table too"): your chips lie on the bet table's layout, on the
	// number / dozen / column / outside box you chose, while the wheel turns; at the end the house takes the losing ones
	// and the rest go back with your winnings. Where a box lies: its middle on the layout picture (Layout_d.dds, 2048 x
	// 1024, the same boxes as the bet page) -> the felt quad of BetTable.nif (x -110..110 = u 0..1, y 50..-50 = v 0..1).
	RE::TESObjectREFR* BetTableOf(RE::TESObjectREFR* a_wheel)
	{
		auto* cell = a_wheel ? a_wheel->GetParentCell() : nullptr;
		if (!cell) return nullptr;
		RE::TESObjectREFR* best = nullptr;
		float bestD = 600.0f;
		cell->ForEachReference([&](RE::TESObjectREFR* r) {
			if (r && r->GetBaseObject() && r->GetBaseObject()->GetFormID() == Full(L::kBase_BETTABLE) && !r->IsDisabled()) {
				const float d = r->GetPosition().GetDistance(a_wheel->GetPosition());
				if (d < bestD) { bestD = d; best = r; }
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return best;
	}
	RE::NiPoint2 BetSpot(const casino::roulette::Bet& a_b)   // the box's middle on the layout picture (pixels)
	{
		// 1.04: his felt v9 (roulette_felt.png, 2048 x 1024; the grid measured from its gold lines)
		static constexpr float kRowY[3]{ 218.0f, 382.5f, 547.5f };   // top row 3, 6, .. 36; middle 2, 5, ..; bottom 1, 4, ..
		const int n0 = a_b.numbers.empty() ? 0 : a_b.numbers[0];
		switch (a_b.kind) {
		case RL::BetKind::Straight:
			if (n0 == 0) return { 150.5f, 383.0f };
			return { 210.0f + float((n0 - 1) / 3) * 136.0f + 68.0f, kRowY[n0 % 3 == 0 ? 0 : n0 % 3 == 2 ? 1 : 2] };
		case RL::BetKind::Column: return { 1900.5f, kRowY[n0 == 3 ? 0 : n0 == 2 ? 1 : 2] };
		case RL::BetKind::Dozen: return { n0 <= 12 ? 482.0f : n0 <= 24 ? 1026.0f : 1570.0f, 694.0f };
		case RL::BetKind::Low: return { 346.0f, 821.5f };
		case RL::BetKind::Even: return { 618.0f, 821.5f };
		case RL::BetKind::Red: return { 890.0f, 821.5f };
		case RL::BetKind::Black: return { 1162.0f, 821.5f };
		case RL::BetKind::Odd: return { 1434.0f, 821.5f };
		case RL::BetKind::High: return { 1706.0f, 821.5f };
		default: return { 1024.0f, 512.0f };
		}
	}
	std::vector<RE::ObjectRefHandle> PlaceBetChips(RE::TESObjectREFR* a_wheel, const std::vector<casino::roulette::Bet>& a_bets)
	{
		std::vector<RE::ObjectRefHandle> out;
		auto* table = BetTableOf(a_wheel);
		if (!table || Setting("RouletteChips", 1.0f) < 0.5f) return out;
		const auto  tp = table->GetPosition();
		const float yaw = table->data.angle.z, c = std::cos(yaw), s = std::sin(yaw);
		const float top = Setting("RouletteFeltZ", 64.1f), step = Setting("RouletteChipStep", 0.7f);
		for (const auto& b : a_bets) {
			const auto  px = BetSpot(b);
			const float lx = -110.0f + 220.0f * px.x / 2048.0f, ly = 50.0f - 100.0f * px.y / 1024.0f;
			const int   n = std::clamp((b.stake + 49) / 50, 1, 8);   // a small stack: one coin per 50 gold (1-8; 1.04: bigger bets, was per 25, 1-6)
			for (int k = 0; k < n; ++k) {
				const float jx = float(g_rng.unit()) * 0.6f - 0.3f, jy = float(g_rng.unit()) * 0.6f - 0.3f;
				const RE::NiPoint3 at{ tp.x + (lx + jx) * c + (ly + jy) * s, tp.y - (lx + jx) * s + (ly + jy) * c, tp.z + top + step * float(k) };
				if (auto h = casino::SpawnAt(L::kBase_BJ_COIN, at, float(g_rng.unit()) * 6.28f)) out.push_back(h);
			}
		}
		return out;
	}
	void SpinRoulette(RE::TESObjectREFR* a_wheel, std::vector<casino::roulette::Bet> a_bets)
	{
		int total = 0;
		for (auto& b : a_bets) total += b.stake;
		if (Busy(a_wheel) || !Pay(total, "Those bets")) return;
		casino::members::AddWagered(total);
		casino::members::Note("wheel_spins");   // 0.1.35: the ledger
		const int pocket = RL::Spin(g_rng);
		RouletteRemember(pocket);   // 0.1.42 (the page shows it from the next bet on)
		int idx = 0;
		for (int i = 0; i < 37; ++i) if (RL::kWheel[i] == pocket) idx = i;
		const float dir = Setting("PocketDir", 1.0f);
		const float pocketBeta = dir * float(idx) * 2.0f * kPi / 37.0f;     // clockwise from +Y, on the rotor
		float& rotor = g_rotorAngle[a_wheel->GetFormID()];
		// 0.1.36 (his wish: a longer spin - bet, walk to the wheel, watch it): RouletteSeconds 12 (0.1.36b, his test: 16 too long), more turns for it
		const float turns = std::clamp(float(Setting("RouletteSeconds", 12.0f)) / 2.2f, 4.0f, 12.0f);
		const float r0 = rotor, r1 = r0 + turns * 2.0f * kPi + float(g_rng.unit()) * 2.0f * kPi;   // counter-clockwise
		rotor = std::fmod(r1, 2.0f * kPi);
		// 1.01 (his test: "when it stops the ball changes number, and it doesn't spin like a real one"): the ball now runs the
		// other way round from the rotor, drops off the rim with a few pockets to go, bounces over them and then lies in its
		// pocket and turns WITH the rotor until it stops (before, it stood still while the rotor still turned under it).
		const float pocketStep = 2.0f * kPi / 37.0f;
		constexpr float kDrop = 0.62f, kLock = 0.84f;                       // off the rim / in the pocket for good
		const auto rotorAt = [=](float a_t) { return r0 + (r1 - r0) * EaseOut(a_t); };
		const auto pocketAt = [=](float a_t) { return pocketBeta - rotorAt(a_t); };   // the winning pocket's angle (clockwise from +Y)
		const float landAt = pocketAt(kDrop) - 2.5f * pocketStep * dir;    // where the ball leaves the rim: 2-3 pockets short
		const float ballStart = landAt - (turns + 2.0f) * 2.0f * kPi;      // the ball runs clockwise (the rotor counter-clockwise)
		const float rimR = Setting("RimRadius", 40.5f), pocketR = Setting("PocketRadius", 34.0f), rimZ = Setting("RimZ", 97.5f), pocketZ = Setting("PocketZ", 96.0f);   // (the model: ball at 0,34,96)
		const double secs = Setting("RouletteSeconds", 12.0f);
		auto chips = std::make_shared<std::vector<RE::ObjectRefHandle>>(PlaceBetChips(a_wheel, a_bets));   // 0.1.36
		PlayAt(a_wheel, Snd(L::kBase_SND_ROULETTE_SPIN_START), 95.0f);
		if (!casino::voice::Say(casino::voice::HostOr(L::kBase_REF_ROULETTE_CROUPIER), L::kBase_VOICE_CRO_ROU_CLOSE, 0.0f, 0.5f))   // 0.1.37
			casino::voice::Say(casino::voice::HostOr(L::kBase_REF_ROULETTE_CROUPIER), L::kBase_VOICE_CRO_ROU_SPIN);
		PlayFor(a_wheel, 0.4, secs * kDrop - 0.4, Snd(L::kBase_SND_ROULETTE_BALL_LOOP));   // the ball on the rim
		casino::voice::SayAfter(casino::voice::GuestNear(a_wheel->GetPosition(), 700.0f), L::kBase_VOICE_GUEST_WAIT, secs * 0.45, 0.5f);   // 0.1.37
		PlayLater(a_wheel, secs * kDrop, Snd(L::kBase_SND_ROULETTE_BALL_DROP));            // off the rim into the pockets
		Animate(a_wheel, secs, [=](RE::TESObjectREFR* r, float t) {
			auto* rot = Node(r, "Rotor");
			SetRotation(rot, Axis::Z, rotorAt(t));
			Refresh(rot);
			auto* ball = Node(r, "Ball");
			if (!ball) return;
			float beta, rad, z;
			if (t < kDrop) {                                                  // on the rim, slowing down (still rolling when it drops)
				const float u = t / kDrop, e = 0.8f * (1.0f - (1.0f - u) * (1.0f - u)) + 0.2f * u;
				beta = ballStart + (landAt - ballStart) * e; rad = rimR; z = rimZ;
			} else if (t < kLock) {                                           // off the rim: it bounces over the last pockets
				const float u = (t - kDrop) / (kLock - kDrop), left = 1.0f - u;
				const float rel = (landAt - pocketAt(kDrop)) * left * left + 0.6f * pocketStep * dir * std::sin(3.0f * kPi * u) * left * left;
				beta = pocketAt(t) + rel;
				const float hop = std::abs(std::sin(3.0f * kPi * u)) * left;   // small hops on the frets
				rad = rimR + (pocketR - rimR) * (std::min)(1.0f, u * 2.5f) + 1.2f * hop;
				z = rimZ + (pocketZ - rimZ) * (std::min)(1.0f, u * 2.5f) + 1.5f * hop;
			} else {                                                          // in its pocket: it turns with the rotor
				beta = pocketAt(t); rad = pocketR; z = pocketZ;
			}
			ball->local.translate = RE::NiPoint3{ rad * std::sin(beta), rad * std::cos(beta), z };
			Refresh(ball);
		}, [a_bets, pocket, chips](RE::TESObjectREFR* r) {
			PlayAt(r, Snd(L::kBase_SND_ROULETTE_BELL), 95.0f);
			Animate(r, 3.5, nullptr, [chips](RE::TESObjectREFR*) { for (auto& h : *chips) casino::DeleteRef(h); chips->clear(); });   // 0.1.36: the chips off the felt
			int back = 0;
			for (auto& b : a_bets) back += RL::Settle(b, pocket);
			const char* col = RL::ColorOf(pocket) == RL::Color::Red ? "red" : RL::ColorOf(pocket) == RL::Color::Black ? "black" : "green";
			casino::voice::Say(casino::voice::HostOr(L::kBase_REF_ROULETTE_CROUPIER), pocket == 0 ? L::kBase_VOICE_CRO_ROU_ZERO : RL::ColorOf(pocket) == RL::Color::Red ? L::kBase_VOICE_CRO_RED : L::kBase_VOICE_CRO_BLACK, 1.0f);   // 0.1.37
			if (back >= int(Setting("CheerWheelGold", 500.0f))) casino::crowd::Cheer(r->GetPosition(), 1);   // 0.1.35
			if (back > 0) { GiveGold(back); casino::members::AddWon(back, "the Wheel of the Divines"); PlayLater(r, 0.6, Snd(L::kBase_SND_CHIPS_WIN, Sfx::kCoins)); Hud(std::format("{} {} ({}). You get {} gold back!", pocket, col, RL::DivineOf(pocket), back)); }
			else Hud(std::format("{} {} ({})", pocket, col, RL::DivineOf(pocket)));   // 1.03 (his test: "no way to tell" - every spin shows its result again; just the result)
		});
	}

	// ------------------------------------------------------------------ Kynareth's Wheel
	// Segment s (0 at the top, clockwise as you face the wheel) comes to the top when the Wheel node is turned
	// s * 360/54 degrees about its Y axis (WheelDir in the ini turns the direction round); the clapper is at the bottom,
	// so the DLL turns it half a turn more (WheelPointerDeg=180; 0 = a clapper at the top, as in the first model).
	std::map<RE::FormID, float> g_wheelAngle;
	void SpinKynareth(RE::TESObjectREFR* a_wheel, casino::party::WSym a_bet, int a_stake)
	{
		if (Busy(a_wheel) || !Pay(a_stake, "That bet")) return;
		casino::members::AddWagered(a_stake);
		casino::members::Note("wheel_spins");   // 0.1.35: the ledger
		const int seg = PG::SpinWheel(g_rng);
		float&      at = g_wheelAngle[a_wheel->GetFormID()];
		const float dir = Setting("WheelDir", 1.0f);
		// the clapper (the pointer) is at the bottom of the wheel since 0.1.4 (his request: easier to watch): half a turn more
		const float pointer = Setting("WheelPointerDeg", 180.0f) * kPi / 180.0f;
		const float target = dir * float(seg) * 2.0f * kPi / 54.0f + pointer;
		float       base = at - std::fmod(at, 2.0f * kPi);
		const float a0 = at, a1 = base + 3.0f * 2.0f * kPi + target;
		at = a1;
		PlayAt(a_wheel, Snd(L::kBase_SND_KWHEEL_SPIN_START), 150.0f);
		casino::voice::Say(casino::voice::HostOr(L::kBase_REF_WHEEL_HOST), L::kBase_VOICE_CRO_WHEEL_SPIN);   // 0.1.37
		auto lastPeg = std::make_shared<long>(long(std::floor(a0 / (2.0f * kPi / 54.0f))));
		Animate(a_wheel, Setting("WheelSeconds", 6.0f), [a0, a1, lastPeg](RE::TESObjectREFR* r, float t) {
			auto* w = Node(r, "Wheel");
			const float a = a0 + (a1 - a0) * EaseOut(t);
			SetRotation(w, Axis::Y, a);
			Refresh(w);
			const long peg = long(std::floor(a / (2.0f * kPi / 54.0f)));   // the clapper passes a peg: tick
			if (peg != *lastPeg) { *lastPeg = peg; PlayAt(r, Snd(L::kBase_SND_KWHEEL_TICK), 40.0f); }
		}, [seg, a_bet, a_stake](RE::TESObjectREFR* r) {
			int        back = PG::WheelReturn(a_bet, seg, a_stake);
			const auto name = PG::kWheelNames[int(PG::kWheel[seg])];
			// (0.1.30f-0.1.42: on Middas the Kynareth segment paid double - 0.1.43, his rule: gone, the wheel stays fair)
			const bool doubled = false;
			if (back >= int(Setting("CheerWheelGold", 500.0f))) casino::crowd::Cheer(r->GetPosition(), 1);   // 0.1.35
			casino::voice::Say(casino::voice::HostOr(L::kBase_REF_WHEEL_HOST), back > 0 ? L::kBase_VOICE_CRO_WHEEL_WIN : L::kBase_VOICE_CRO_WHEEL_LOSE, 1.0f);   // 0.1.37
			if (back > 0) { GiveGold(back); casino::members::AddWon(back, "Kynareth's Wheel"); PlayAt(r, Snd(L::kBase_SND_KWHEEL_WIN, Sfx::kCoins), 150.0f); Hud(std::format("Kynareth's Wheel stops on {}. You win {} gold!{}", name, back, doubled ? " (Middas: Kynareth pays double!)" : "")); }
			else Hud(std::format("Kynareth's Wheel stops on {}. You bet on {}.", name, PG::kWheelNames[int(a_bet)]));
		});
	}

	// ------------------------------------------------------------------ 1.06: the Daedric Wheel (the Bloodmoon Pit)
	// Kynareth's Wheel model with his Daedric face: 16 equal fields, field 1 (Azura) at the top, clockwise in his art's
	// order; the pointer at the bottom. His rule: every field pays a multiple of the stake, nothing else. The pays are in
	// the ini (DWheel_<Prince>, in tenths: 15 = 1.5x); the defaults give back 15/16 of the stakes (93.75%).
	// 1.06 (his pick, idea 12): while it spins the wheel glows red (EnchRedFXShader); a win of 2x or more strikes it with
	// lightning (ShockFXShader, thunder, a jolt of the camera).
	RE::ObjectRefHandle g_dwheel;
	constexpr const char* kPrince[16] = { "Azura", "Boethiah", "Clavicus Vile", "Hermaeus Mora", "Hircine", "Malacath", "Mehrunes Dagon",
		"Mephala", "Meridia", "Molag Bal", "Namira", "Nocturnal", "Peryite", "Sanguine", "Sheogorath", "Vaermina" };
	// 1.06 (his test: "needs more winning bets and 1 symbol should have at least 10x and 20x ... there can be 120% return"):
	// the fields are no longer equally likely - each prince has a weight (DWheelW_<Prince>, out of the total): 20x Azura 1 in
	// 100, 10x Meridia 1 in 50, ... about half the spins pay something; on average 121% of the stakes comes back.
	constexpr int   kPrinceKey[16] = { 200, 20, 30, 0, 15, 10, 0, 10, 100, 0, 0, 50, 10, 20, 15, 0 };   // tenths of the stake
	constexpr float kPrinceW[16] = { 1, 6, 3, 9.8f, 7, 6, 9.8f, 6, 2, 9.8f, 9.8f, 2, 5, 6, 7, 9.8f };     // weights (percent)
	int DaedricPick()
	{
		float w[16], sum = 0;
		for (int i = 0; i < 16; ++i) {
			std::string key = std::string("DWheelW_") + kPrince[i];
			std::erase(key, ' ');
			w[i] = (std::max)(0.0f, Setting(key.c_str(), kPrinceW[i]));
			sum += w[i];
		}
		if (sum <= 0) return g_rng.range(0, 15);
		float x = float(g_rng.range(0, 999999)) / 1000000.0f * sum;
		for (int i = 0; i < 16; ++i) { if (x < w[i]) return i; x -= w[i]; }
		return 15;
	}
	int DaedricSegPay(int a_seg)   // tenths
	{
		if (a_seg < 0 || a_seg >= 16) return 0;
		std::string key = std::string("DWheel_") + kPrince[a_seg];
		std::erase(key, ' ');
		return (std::max)(0, int(std::lround(Setting(key.c_str(), float(kPrinceKey[a_seg])))));
	}
	std::map<RE::FormID, float> g_dwheelAngle;
	void SpinDaedric(RE::TESObjectREFR* a_wheel, int a_stake)
	{
		if (Busy(a_wheel) || !Pay(a_stake, "A spin")) return;
		casino::members::AddWagered(a_stake);
		casino::members::Note("wheel_spins");
		const int   seg = DaedricPick();
		float&      at = g_dwheelAngle[a_wheel->GetFormID()];
		const float dir = Setting("DWheelDir", Setting("WheelDir", 1.0f));
		const float pointer = Setting("DWheelPointerDeg", 180.0f) * kPi / 180.0f;
		const float target = dir * float(seg) * 2.0f * kPi / 16.0f + pointer;
		const float base = at - std::fmod(at, 2.0f * kPi);
		const float a0 = at, a1 = base + 4.0f * 2.0f * kPi + target;
		at = a1;
		PlayAt(a_wheel, Snd(L::kBase_SND_KWHEEL_SPIN_START), 150.0f);
		constexpr RE::FormID kGlow = 0x0D7661, kShock = 0x057C67, kThunder = 0x10F1F1;   // EnchRedFXShader, ShockFXShader, AMBWeatherThunderExtra
		const float secs = Setting("DWheelSeconds", 7.0f);
		if (auto* sh = RE::TESForm::LookupByID<RE::TESEffectShader>(kGlow); sh && Setting("DWheelGlow", 1.0f) > 0.5f) a_wheel->ApplyEffectShader(sh, secs + 1.0f);
		auto lastPeg = std::make_shared<long>(long(std::floor(a0 / (2.0f * kPi / 32.0f))));
		Animate(a_wheel, secs, [a0, a1, lastPeg](RE::TESObjectREFR* r, float t) {
			auto* w = Node(r, "Wheel");
			const float a = a0 + (a1 - a0) * EaseOut(t);
			SetRotation(w, Axis::Y, a);
			Refresh(w);
			const long peg = long(std::floor(a / (2.0f * kPi / 32.0f)));   // two pegs a field: tick
			if (peg != *lastPeg) { *lastPeg = peg; PlayAt(r, Snd(L::kBase_SND_KWHEEL_TICK), 40.0f); }
		}, [seg, a_stake](RE::TESObjectREFR* r) {
			const int tenths = DaedricSegPay(seg);
			const int back = int(std::lround(double(a_stake) * tenths / 10.0));
			const std::string mult = tenths % 10 ? std::format("{}.{}x", tenths / 10, tenths % 10) : std::format("{}x", tenths / 10);
			logger::info("dwheel: {} ({}), stake {} -> {}", kPrince[seg], mult, a_stake, back);
			if (tenths >= 20) {   // the lightning
				if (auto* sh = RE::TESForm::LookupByID<RE::TESEffectShader>(kShock)) r->ApplyEffectShader(sh, 1.2f);
				PlayAt(r, kThunder, 200.0f);
				if (auto* p = RE::PlayerCharacter::GetSingleton()) RE::ShakeCamera(Setting("DWheelShake", 0.4f), p->GetPosition(), 0.5f);
				casino::crowd::Cheer(r->GetPosition(), tenths >= 30 ? 2 : 1, true);
			}
			if (back > 0) {
				GiveGold(back);
				if (back > a_stake) casino::members::AddWon(back - a_stake, "the Daedric Wheel");
				PlayAt(r, Snd(L::kBase_SND_KWHEEL_WIN, Sfx::kCoins), 150.0f);
				if (tenths >= 30) casino::extras::BigCall(kPrince[seg], std::format("{} - {} gold", mult, back));
				Hud(std::format("The Daedric Wheel stops on {}: {}. You get {} gold.", kPrince[seg], mult, back));
			} else Hud(std::format("The Daedric Wheel stops on {}. Your {} gold is lost.", kPrince[seg], a_stake));
		});
	}

	// ------------------------------------------------------------------ guest rooms
	struct Rental { int room = 0; float until = 0; };   // room 1..6 (0 = none), until = game hours
	Rental g_rent;
	// The corridor door of the player's room (0.1.35: room 1 only) is a load door, locked in the plugin (a key lock); the DLL unlocks it.
	void SetRoomLocked(int a_room, bool a_locked)
	{
		for (auto& r : L::kRooms) {
			if (r.number != a_room) continue;
			auto* door = RefByLocalId(r.door);
			auto* lock = door ? door->GetLock() : nullptr;
			if (lock) lock->SetLocked(a_locked);
			else logger::warn("guest room {}: door or lock not found", a_room);
		}
	}
	// 0.1.25 (his wish): the room follows your membership. 0.1.27 (his test): one room per level, bigger - Bronze room 1,
	// Silver room 5, Gold and above the suite (7); the others are the guests' (layout forRent). Without memberships
	// (MembersOnly=0) everyone gets room 1. Prices: RoomPrice (Bronze) / RoomPrice2 / RoomPrice3.
	int RoomTier()
	{
		if (Setting("MembersOnly", 1.0f) < 0.5f) return 1;
		return std::clamp(casino::members::Level(), 0, 3);
	}
	int RoomPriceOf(int a_tier)
	{
		static constexpr float kDefault[4] = { 0.0f, 0.0f, 0.0f, 0.0f };   // 0.1.31 (his rule): the room is part of the membership
		const int t = std::clamp(a_tier, 1, 3);
		return int(Setting(("RoomPrice" + std::to_string(t)).c_str(), kDefault[t]));
	}
	// 0.1.36c (his rule: "the room is permanent, there is only one room"; no notice when you get it or sign the book):
	// a member's room is his for good - given (unlocked) as soon as he is a member, quietly. The Guest Book only plays
	// its pen. kRoomForever = no end.
	constexpr float kRoomForever = 1.0e9f;
	void RentRoom()
	{
		if (g_rent.room) {
			PlayAt(RE::PlayerCharacter::GetSingleton(), Snd(L::kBase_SND_GUESTBOOK_WRITE), 100.0f);
			return;
		}
		const int tier = RoomTier();
		if (tier == 0) { Hud("Rooms are for members. The clerk sells memberships."); return; }
		const int price = RoomPriceOf(tier);
		int free = 0;   // one renter (you): the first room of your tier (or the best lower one)
		for (int t = tier; t >= 1 && !free; --t)
			for (auto& r : L::kRooms) if (r.forRent && r.tier == t) { free = r.number; break; }
		if (!free || (price > 0 && !Pay(price, "A room for the night"))) return;
		g_rent = { free, kRoomForever };
		SetRoomLocked(free, false);
		PlayAt(RE::PlayerCharacter::GetSingleton(), Snd(L::kBase_SND_GUESTBOOK_WRITE), 100.0f);
		logger::info("guest room {} is the player's for good", free);
	}
	void CheckRental()
	{
		if (g_rent.room && std::none_of(L::kRooms.begin(), L::kRooms.end(), [](const auto& r) { return r.number == g_rent.room; }))
			g_rent = {};                                                           // 0.1.35: a save from before (rooms 5 / 7 are gone)
		// 0.1.36c: a member always has his room (silently, also after an old save's night ran out); an old save's
		// night-only rental becomes his for good
		if (g_rent.room && g_rent.until < kRoomForever) { g_rent.until = kRoomForever; SetRoomLocked(g_rent.room, false); }
		if (!g_rent.room && RoomTier() > 0) {
			for (auto& r : L::kRooms)
				if (r.forRent && r.tier == 1) { g_rent = { r.number, kRoomForever }; SetRoomLocked(r.number, false); logger::info("guest room {}: the member's, for good", r.number); break; }
		}
		// 1.03 (his test: "my room door was locked when I came back from the casino"; his rule: "it should be unlocked all
		// the time when you have a membership"): the game can reset the Guest Quarters while you are away, and the door
		// is back to the plugin's key lock. Every check (5 s): a member's door is opened again if it is locked.
		if (g_rent.room && g_rent.until >= kRoomForever && RoomTier() > 0) {
			for (auto& r : L::kRooms) {
				if (r.number != g_rent.room) continue;
				auto* door = RefByLocalId(r.door);
				if (door && door->IsLocked()) { SetRoomLocked(r.number, false); logger::info("guest room {}: the door was locked again (cell reset?) - opened", r.number); }
			}
		}
		if (!g_rent.room || GameHours() < g_rent.until) return;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (cell && cell->GetFormID() == Full(L::kBase_CELL_QUARTERS)) return;   // still downstairs: lock it when you leave
		for (auto& r : L::kRooms)                                                  // or still in your room (its own cell)
			if (cell && r.cell && cell->GetFormID() == Full(r.cell)) return;
		SetRoomLocked(g_rent.room, true);
		Hud(std::format("Your night in Guest Room {} is over.", g_rent.room));
		g_rent = {};
	}


	// ------------------------------------------------------------------ the events board
	void ReadEvents()
	{
		// 0.1.27: lists the 0.1.26 events too; days and entry fees come from the ini (the same keys the games use)
		static constexpr const char* kDay[7] = { "Sundas", "Morndas", "Tirdas", "Middas", "Turdas", "Fredas", "Loredas" };
		auto day = [](const char* a_key, float a_def) { return kDay[std::clamp(int(Setting(a_key, a_def)), 0, 6)]; };
		// 0.1.38 (his note: many banners at once): the board opens the Gazette (this week's news and events); the old list
		// goes to the log only
		std::vector<std::string> ev = {
			"Every night: Kynareth's Wheel, the mead slide, the drinking and the sweetroll contests.",
			"Every day: Fight Club fights, the Arena Brawl and the Shooting Hall contests.",
			std::format("{}: the Fist Tournament. {}: the Sword Tournament.", day("TournamentFistDay", 2.0f), day("TournamentSwordDay", 5.0f)) };
		if (Setting("HoldemTourney", 1.0f) > 0.5f) ev.push_back(std::format("{}: the Grand Tournament in the Poker Room.", day("HoldemTourneyDay", 6.0f)));
		casino::extras::ShowGazette(ev);
		auto Hud = [](const std::string& a_t) { logger::info("events: {}", a_t); };
		Hud("The Golden Septim - this week:");
		Hud(std::format("Every night on the Pleasure Floor: Kynareth's Wheel, the mead slide ({} gold), the drinking contest ({} gold) and the sweetroll contest ({} gold).",
			int(Setting("SlideEntry", 10.0f)), int(Setting("DrinkEntry", 25.0f)), int(Setting("SweetrollEntry", 10.0f))));
		Hud("Fights every day at the Fight Club - win your own fight and the house pays you a purse. Archery, moving target and knife throwing at the Shooting Hall - ask the Range Master.");
		Hud(std::format("The Arena (ask the Arena Bookie): the Arena Brawl every day - four fighters, last one standing, you may fight in it. {}: the Fist Tournament, {}: the Sword Tournament - eight fighters each.",
			day("TournamentFistDay", 2.0f), day("TournamentSwordDay", 5.0f)));   // 0.1.30f
		if (Setting("HoldemTourney", 1.0f) > 0.5f)
			Hud(std::format("{}: the Grand Tournament - all six Poker Room tables play one Hold'em tournament ({} gold buy-in, members).", day("HoldemTourneyDay", 6.0f), int(Setting("HoldemTourneyBet", 1000.0f))));   // 1.06
		Hud("Your membership includes a room of your own in the Guest Quarters.");
		if (Setting("CrowdSchedule", 0.0f) > 0.5f) Hud("Quiet by day, busy from 17:00, full from 22:00. From 03:00 to 08:00 only the VIP table plays.");   // 0.1.30
		Hud("Short of gold? The cashier in the Main Hall lends to members.");   // 0.1.30 (0.1.35: the cashier gives the loans since 0.1.32b)
		Hud(std::format("Members only: the clerk at the reception sells memberships ({} gold) - one membership opens every table and the VIP salon ({}).",
			casino::members::JoinPrice(), casino::members::Level() ? "you are a member" : "you are not a member yet"));   // 1.06 (his wish: no levels)
	}

	// ------------------------------------------------------------------ the moving target (Shooting Hall)
	RE::ObjectRefHandle g_target;
	float               g_targetX0 = 0;
	void MoveTarget()
	{
		// 0.1.25: it moves whenever you are in the Shooting Hall (found by its base - no need to activate it first), and
		// faster during the moving-target contest. The phase is kept, so a change of speed never makes it jump.
		static RE::FormID lastCell = 0;
		static double     phase = 0, lastAt = 0;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (cell && cell->GetFormID() != lastCell) {
			lastCell = cell->GetFormID();
			const char* id = cell->GetFormEditorID();
			if (id && std::string_view(id) == "CasinoShootingHall") {
				const auto base = Full(L::kBase_MTARGET);
				cell->ForEachReference([base](RE::TESObjectREFR* a_ref) {
					if (!a_ref || !a_ref->GetBaseObject() || a_ref->GetBaseObject()->GetFormID() != base) return RE::BSContainer::ForEachResult::kContinue;
					g_target = a_ref->GetHandle();
					g_targetX0 = a_ref->GetPosition().x;
					return RE::BSContainer::ForEachResult::kStop;
				});
			}
		}
		auto* t = g_target.get().get();
		if (!t || !t->Is3DLoaded()) return;
		auto* root = t->Get3D();
		if (!root) return;
		const double now = Now();
		const double dt = lastAt > 0 ? (std::min)(0.1, now - lastAt) : 0.0;
		lastAt = now;
		const float speed = casino::range::TargetSpeed(Setting("TargetSpeed", 0.35f));
		phase += dt * speed * 2.0 * kPi * 0.25;
		// 0.1.33b (his test: "the moving target from the middle to the left end"): it swings about TargetSwingCentre (from
		// the ref at x 400: -140 = x 260) by TargetSwingWidth (140: x 120..400); 0 / 280 = the whole rail as before
		const float off = Setting("TargetSwingCentre", -140.0f) + Setting("TargetSwingWidth", 140.0f) * float(std::sin(phase));
		root->local.translate.x = g_targetX0 + off;
		Refresh(root);
	}
	// ------------------------------------------------------------------ ring gates (0.1.10)
	// The fight rings and the arena are closed (his request): invisible walls on the fences and a portcullis in each
	// opening. A gate goes up 240 (1.5 s) or back down; for now the player opens/closes it by activating it, later the
	// fight code closes them while a fight runs. SetPosition moves the gate's collision with it.
	// All gates stand on the floor (z 0) in the plugin: open = lifted (z above half the lift). A game saved with a gate
	// up keeps it up (the save stores the moved position); the state is read from the position, so nothing to save.
	bool GateOpen(RE::TESObjectREFR* a_gate) { return a_gate && a_gate->GetPosition().z > 0.5f * Setting("GateLift", 240.0f); }
	void SetGate(RE::TESObjectREFR* a_gate, bool a_open)
	{
		if (!a_gate || Busy(a_gate) || GateOpen(a_gate) == a_open) return;
		const float from = a_gate->GetPosition().z, to = a_open ? Setting("GateLift", 240.0f) : 0.0f;
		PlayAt(a_gate, Snd(a_open ? L::kBase_SND_GATE_OPEN : L::kBase_SND_GATE_CLOSE), 120.0f);
		Animate(a_gate, Setting("GateSeconds", 1.5f), [from, to](RE::TESObjectREFR* r, float t) {
			auto p = r->GetPosition();
			p.z = from + (to - from) * t;
			r->SetPosition(p);
		});
	}

	// ------------------------------------------------------------------ activation
	RE::ObjectRefHandle g_roulette;   // the hall's wheel (its bet table opens the same page)
	// the table signs (0.1.11): "Blackjack - 50 gold" etc. Activate one to play at that table, for its bet.
	void PlayAtTable(RE::TESObjectREFR* a_sign, const L::TableSign& a_s)
	{
		const auto sp = a_sign->GetPosition();
		const L::Table* best = nullptr;
		float           bestD = 200.0f * 200.0f;
		for (const auto& t : L::kTables) {
			if (t.kind != a_s.kind) continue;
			const float dx = t.x - sp.x, dy = t.y - sp.y, d = dx * dx + dy * dy;
			if (d < bestD) { bestD = d; best = &t; }
		}
		if (!best) { Hud("This table is not ready."); return; }
		if (!casino::members::CanPlayTable(best->kind, best->bet, true)) return;   // 0.1.25
		// 0.1.17: every table game is played from a chair (keys + the panel)
		if (a_s.kind == "holdem") Hud(std::format("Texas Hold'em: {} gold buy-in. Sit down on a free chair to play.", a_s.bet));
		else if (a_s.kind == "blackjack" || a_s.kind == "shell" || a_s.kind == "dice_poker" || a_s.kind == "six_bones" || a_s.kind == "liars_dice")
			Hud(std::format("{} gold a game here. Sit down on a free chair to play.", a_s.bet));
		else Hud("This table opens soon.");
	}

	// 1.03 (his test: "some doors sometimes need two clicks to open"): DoorTick snapped shut every casino load door that was
	// not closed - also the one you had just clicked (opening), so the first click was lost. The door you activate is
	// remembered and left alone for a few seconds.
	RE::FormID g_doorActRef = 0;
	double     g_doorActAt = 0;
	void OnActivated(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return;
		if (a_ref->GetBaseObject() && a_ref->GetBaseObject()->Is(RE::FormType::Door)) { g_doorActRef = a_ref->GetFormID(); g_doorActAt = Now(); }
		// 0.1.20: every activation of the player's is logged (the fight club is hard to reach without this)
		if (Setting("LogActivations", 0.0f) > 0.5f) {
			const char* nm = a_ref->GetDisplayFullName();
			logger::info("activate: {} (base {:08X})", nm && *nm ? nm : "?", a_ref->GetBaseObject() ? a_ref->GetBaseObject()->GetFormID() : 0);
		}
		if (a_ref->GetBaseObject() && a_ref->GetBaseObject()->Is(RE::FormType::Door)) casino::seats::PrepareFor(a_ref);   // 0.1.27: seated before you arrive
		casino::voice::OnActivate(a_ref);   // 0.1.37: the clerk says goodbye at the way out
		if (casino::music::OnActivate(a_ref)) return;   // 0.1.16: the band and the dancers do not talk
		if (casino::extras::OnActivate(a_ref)) return;  // 0.1.36b: the jackpot board, the Gazette stand
		if (casino::house::OnActivate(a_ref)) return;   // 0.1.36c: the House Rules book, the House Signals board
		if (casino::spring::OnActivate(a_ref)) return;  // 0.1.35b: the massage mat, Dibella's statue
		if (casino::bj::OnActivate(a_ref)) return;      // the blackjack buttons (and cards)
		if (casino::shell::OnActivate(a_ref)) return;   // the shell game's cups
		if (casino::dice::OnActivate(a_ref)) return;    // the dice and their buttons
		if (casino::talk::TalksFirst(a_ref)) {          // 0.1.31: the staff talk first - their pages open after an answer
			// 0.1.39 (his test: "talk right after a contest and the dialogue stays empty for a while"): a line of ours he is
			// still saying (the contest's result) held the menu back - it stops when you talk to him
			// 1.04 (his test: "the cashier, the arena people: the first line is silent and the dialogue does not answer
			// clicks for a few seconds"): this runs a frame AFTER the activation, when the NPC has already begun his
			// greeting - the stop cut the greeting's sound, but the game still waited out the line. Now only a line the
			// DLL gave him (in the last TalkStopSeconds, 12) is stopped.
			if (auto* act = a_ref->As<RE::Actor>(); act && casino::voice::SpokeWithin(act, Setting("TalkStopSeconds", 12.0f))) {
				act->StopCurrentDialogue();
				logger::info("talk: {} was still saying a line of ours - stopped", act->GetDisplayFullName());
			}
			return;
		}
		if (casino::fights::OnActivate(a_ref)) return;  // 0.1.20: the bookie, the champions plaque, the fighters
		if (casino::range::OnActivate(a_ref)) return;   // 0.1.25: the Range Master (Shooting Hall contests)
		if (casino::drink::OnActivate(a_ref)) return;   // 0.1.25: the drinking contest's sign
		if (casino::contests::OnActivate(a_ref)) return;   // 0.1.26: the mead slide and sweetroll signs
		if (casino::loan::OnActivate(a_ref)) return;       // 0.1.30: the moneylender
		if (casino::pit::OnActivate(a_ref)) return;        // 1.06: the Pitmaster (the Beast Pit's card)
		for (const auto& s : L::kTableSigns)
			if (IsBase(a_ref, s.base)) { PlayAtTable(a_ref, s); return; }
		if (IsBase(a_ref, L::kBase_BETTABLE)) {   // the bet table in front of the wheel: bet on that wheel
			auto* wheel = g_roulette.get().get();
			if (!wheel) { Hud("The croupier is not ready yet. Try the wheel itself."); return; }
			a_ref = wheel;
		}
		if (const int sb = SlotBetOf(a_ref); sb > 0) {
			// 0.1.25: members only, within your limit; 0.1.31: the VIP salon's machines are for Gold and up
			const char* cellId = a_ref->GetParentCell() ? a_ref->GetParentCell()->GetFormEditorID() : nullptr;
			const bool  vip = cellId && std::string_view(cellId) == "CasinoVIP";
			if (casino::members::CanPlay(sb, true) && (!vip || casino::members::CanPlayVip(true))) PullSlot(a_ref);
		} else if ((IsBase(a_ref, L::kBase_ROULETTE) || IsBase(a_ref, L::kBase_KWHEEL) || IsBase(a_ref, L::kBase_DWHEEL)) && !casino::members::CanPlay(1, true)) {
			return;
		} else if (IsBase(a_ref, L::kBase_ROULETTE)) {
			g_roulette = a_ref->GetHandle();
			if (Busy(a_ref)) { Hud("The wheel is still turning."); return; }
			if (!OpenBets(a_ref, "roulette"))
				SpinRoulette(a_ref, { casino::roulette::MakeOutside(casino::roulette::BetKind::Red, int(Setting("RouletteStake", 10.0f))) });
		} else if (IsBase(a_ref, L::kBase_KWHEEL)) {
			if (Busy(a_ref)) return;
			if (!OpenBets(a_ref, "kynareth")) SpinKynareth(a_ref, casino::party::WSym::Septim, int(Setting("WheelStake", 10.0f)));
		} else if (IsBase(a_ref, L::kBase_DWHEEL)) {   // 1.06: the Daedric Wheel (the Bloodmoon Pit)
			if (Busy(a_ref)) { Hud("The wheel is still turning."); return; }
			g_dwheel = a_ref->GetHandle();
			if (!casino::dwheel::Open()) SpinDaedric(a_ref, int(Setting("WheelStake", 10.0f)));
		} else if (IsBase(a_ref, L::kBase_GATE)) SetGate(a_ref, !GateOpen(a_ref));
		else if (casino::members::OnActivate(a_ref)) return;   // 0.1.25: the clerk sells memberships (and rooms, on his page)
		else if (IsBase(a_ref, L::kBase_GUESTBOOK)) RentRoom();   // the book: a room for the night (0.1.10)
		else if (IsBase(a_ref, L::kBase_LEDGER)) casino::members::OpenLedger();   // 0.1.35: the Player's Ledger
		else if (IsBase(a_ref, L::kBase_EVENTS)) ReadEvents();
		else if (IsBase(a_ref, L::kBase_MTARGET)) {
			g_target = a_ref->GetHandle();
			g_targetX0 = a_ref->GetPosition().x;
		}
	}

	class ActivateSink final : public RE::BSTEventSink<RE::TESActivateEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
		{
			if (!a_event || !a_event->objectActivated || !a_event->actionRef || !a_event->actionRef->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
			RE::TESObjectREFR* ref = a_event->objectActivated.get();
			if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([ref]() { OnActivated(ref); });
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	// the moving target is found as its cell loads (no activation needed)
	class CellSink final : public RE::BSTEventSink<RE::TESCellAttachDetachEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* a_event, RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
		{
			if (!a_event || !a_event->reference || !a_event->attached) return RE::BSEventNotifyControl::kContinue;
			RE::TESObjectREFR* ref = a_event->reference.get();
			if (IsBase(ref, L::kBase_ROULETTE))
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([ref]() { g_roulette = ref->GetHandle(); });
			if (IsBase(ref, L::kBase_MTARGET))
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([ref]() {
					g_target = ref->GetHandle();
					g_targetX0 = ref->GetPosition().x;   // (the ref's own place: the root's translate is set from it)
				});
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	// ------------------------------------------------------------------ the loop
	std::atomic<bool> g_tickQueued = false;
	std::atomic<bool> g_vrTicks = false;   // 0.1.43: VR - the timer ticks only once a game is loaded
	void LockTick();   // 0.1.31 (below)
	// 0.1.32 (his test: bushes still grew at the tower door): the vanilla shrubs, rocks and the stump by the entrance are
	// initially disabled in the plugin; if a later plugin brings any back, it is disabled again after every load
	void HideEntranceShrubs()
	{
		static constexpr RE::FormID kShrubs[] = { 0xD9A36, 0xD9A37, 0xE4377, 0xE4375, 0xE4376, 0xD9A3B, 0xE4378, 0xD9A39, 0xD9A38, 0xD9A35, 0xE437B, 0xD9A3A, 0x3ABEE, 0x3ABEF };
		int n = 0;
		for (const auto id : kShrubs)
			if (auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id); r && !r->IsDisabled()) { r->Disable(); ++n; }
		if (n) logger::info("entrance: {} vanilla shrubs were enabled again by another plugin - disabled", n);
	}
	double            g_selfTestAt = 0;   // 0.1.20: FightSelfTest=1 in the ini asks the Fight Club to test itself after a load
	// 0.1.35 (his screenshots: a room door stood swung open beside its frame, for many sessions): a load door plays its open
	// animation as you go through and the game keeps it open (the save remembers it). After every cell change, for a few
	// seconds, the casino's load doors in your cell are snapped shut.
	void DoorTick(double a_now)
	{
		static RE::FormID lastCell = 0;
		static double until = 0, last = 0;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (!cell) return;
		if (cell->GetFormID() != lastCell) { lastCell = cell->GetFormID(); until = a_now + 4.0; }
		if (a_now > until || a_now - last < 0.5) return;
		last = a_now;
		auto* file = cell->GetFile(0);
		if (!file || _stricmp(std::string(file->GetFilename()).c_str(), std::string(L::kPlugin).c_str()) != 0) return;
		cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
			auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
			if (!base || base->GetFormType() != RE::FormType::Door || !a_ref->extraList.HasType(RE::ExtraDataType::kTeleport))
				return RE::BSContainer::ForEachResult::kContinue;
			const auto st = RE::BGSOpenCloseForm::GetOpenState(a_ref);
			// 1.03: only a door left standing OPEN (not one opening or closing), and never the one just clicked
			if (a_ref->GetFormID() == g_doorActRef && a_now - g_doorActAt < 5.0) return RE::BSContainer::ForEachResult::kContinue;
			if (st == RE::BGSOpenCloseForm::OPEN_STATE::kOpen) {
				RE::BGSOpenCloseForm::SetOpenState(a_ref, false, true);
				logger::info("door {:08X}: closed (it was left open)", a_ref->GetFormID());
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}
	// 1.02: the safety net for the stuck camera - the cursor (UI mode) still held by the action bar or the dice panel after
	// that page was closed (the bar gave the mouse up, the panel is hidden): let it go after half a second
	// 1.04 (a player on Nexus, with a camera mod: "after I left the table with L twice I could not turn the camera, Escape and
	// the console did nothing - only Alt+F4"): the net was for two pages only, and only when the DLL knew which of them had
	// the cursor. Now: the cursor is ours, but the page that has it is hidden (any page of ours), or no page of ours says it
	// has it - let it go (half a second; two seconds when no page is named, a request may be on its way).
	bool ViewShown(ML::ViewId a_view)
	{
		if (!g_ui || !a_view || !g_ui->GetViewInfo) return true;
		ML::ViewDesc d{};
		d.size = sizeof(d);
		if (g_ui->GetViewInfo(a_view, &d) != ML::Result::Ok) return true;   // (not known: leave it)
		return d.startVisible;   // (GetViewInfo: startVisible = shown now)
	}
	void CursorGuardTick(double a_now)
	{
		static double since = 0;
		if (!g_ui || !g_ui->GetUIModeOwner) return;
		// 1.07c: the host can keep the UI mode up after it has forgotten who owns it (owner 0). Then the guard below,
		// which needs "the owner is us", never fires, and the player is left with a dead look, dead Escape/Tab and no
		// cursor - reported after standing up from a dice table (movement fine: the UI mode suspends look and menus only).
		const bool     active = g_ui->IsUIModeActive ? g_ui->IsUIModeActive() : false;
		const ML::ModId owner = g_ui->GetUIModeOwner();
		const bool     ours  = owner == g_mod;
		const bool     named = ours && g_uiModeView != 0;
		// 1.07c: the mode is up and nobody owns it = an orphan, whoever our pages think they hold (the bar can believe the mouse
		// is its own while the host has already dropped the owner; a "nobody wants it" test would then never let go).
		const bool     orphan = (ours && (!named ||
		                                  (g_bar && g_uiModeView == g_bar && !g_barMouse) || (g_dicePick && g_uiModeView == g_dicePick && !g_dicePickShown) ||
		                                  !ViewShown(g_uiModeView))) ||
		                        (active && owner == 0);
		if (!orphan) { since = 0; return; }
		if (since == 0) { since = a_now; return; }
		if (a_now - since < (named ? 0.5 : 2.0)) return;   // 2 s: a queued entry resolves within a frame or two
		since = 0;
		if (ours) {
			if (g_bar && g_uiModeView == g_bar) g_barReleasing = true;
			else if (g_dicePick && g_uiModeView == g_dicePick) g_dicePickReleasing = true;
			g_ui->ReleaseUIMode(g_mod);
		} else if (g_ui->ExitUIMode) {
			g_ui->ExitUIMode();   // no owner to release with: drop the mode outright (posted to the game thread)
		}
		if (auto* cm = RE::ControlMap::GetSingleton()) {   // and hand the controls back, whatever the host left behind
			cm->ToggleControls(RE::ControlMap::UEFlag::kLooking, true, false);
			cm->ToggleControls(RE::ControlMap::UEFlag::kMenu, true, false);
			cm->ToggleControls(RE::ControlMap::UEFlag::kMainFour, true, false);   // Stats / Inventory / Magic / Map keys (no kStats in this USER_EVENT_FLAG)
		}
		logger::info("cursor guard: ui mode active={} owner={} named={} - let go", active, owner, named);
	}

	// 1.02: the purse (SetupPurse): your gold is looked at 10 times a second while you are in the casino; a change shows the
	// purse for 3 s (the page hides itself; the view is hidden a second later). Out of the casino, or after a load, the next
	// look only takes the amount (no purse for the gold you came in with).
	int    g_purseLast = -1;
	double g_purseLookAt = 0, g_purseHideAt = 0;
	bool PurseInCasino()
	{
		static RE::FormID lastCell = 0;
		static bool       lastIn = false;
		auto* p = RE::PlayerCharacter::GetSingleton();
		auto* cell = p ? p->GetParentCell() : nullptr;
		if (!cell) return false;
		if (cell->GetFormID() == lastCell) return lastIn;
		lastCell = cell->GetFormID();
		auto* file = cell->GetFile(0);   // the plugin that made the cell
		lastIn = file && _stricmp(std::string(file->GetFilename()).c_str(), std::string(L::kPlugin).c_str()) == 0;
		return lastIn;
	}
	void PurseReset()
	{
		g_purseLast = -1;
		g_purseHideAt = 0;
		if (g_ui && g_purse && g_purseShown) {
			g_ui->InvokeJS(g_purse, "window.gsPurseHide && window.gsPurseHide()");
			g_ui->ShowView(g_purse, false);
			g_purseShown = false;
		}
	}
	void PurseTick(double a_now)
	{
		if (!g_ui || !g_purse || a_now < g_purseLookAt) return;
		g_purseLookAt = a_now + 0.1;
		if (g_purseShown && a_now > g_purseHideAt) {
			g_ui->ShowView(g_purse, false);
			g_purseShown = false;
		}
		if (Setting("PurseShow", 1.0f) < 0.5f || !PurseInCasino()) {
			if (g_purseLast >= 0) PurseReset();
			return;
		}
		const int gold = PlayerGold();
		if (g_purseLast < 0 || !g_purseReady) { g_purseLast = gold; return; }
		if (gold == g_purseLast) return;
		const int d = gold - g_purseLast;
		g_purseLast = gold;
		const int size = int(std::clamp(Setting("PurseSize", 100.0f), 30.0f, 300.0f));
		g_ui->InvokeJS(g_purse, std::format("window.gsPurse && window.gsPurse({{\"g\":{},\"d\":{},\"s\":{}}})", gold, d, size).c_str());
		if (!g_purseShown) { g_ui->ShowView(g_purse, true); g_purseShown = true; }
		g_purseHideAt = a_now + 4.0;
	}

	// 1.04 (player report of a hitch only he saw): Profile=1 in GoldenSeptim.ini times every part of the tick and writes
	// the slow ones to GoldenSeptim.log ("slow: <part> took N ms", at most once a second per part; ProfileMs = the limit)
	bool g_profOn = false;
	void ProfNote(const char* a_what, std::chrono::steady_clock::time_point a_t0)
	{
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a_t0).count();
		if (ms < Setting("ProfileMs", 4.0f)) return;
		static std::unordered_map<std::string, double> last;
		double& l = last[a_what];
		if (Now() - l < 1.0) return;
		l = Now();
		logger::info("slow: {} took {:.1f} ms", a_what, ms);
	}
#define GS_PROF(name, call) do { if (g_profOn) { const auto t0_ = std::chrono::steady_clock::now(); call; ProfNote(name, t0_); } else { call; } } while (0)
	void Tick()
	{
		const double now = Now();
		g_profOn = Setting("Profile", 0.0f) > 0.5f;
		const auto tickStart = std::chrono::steady_clock::now();
		GS_PROF("DoorTick", DoorTick(now));
		GS_PROF("CursorGuardTick", CursorGuardTick(now));   // 1.02
		casino::UiScaleTick(now);   // 1.06: 4K
		casino::VrLogTick();        // 1.07: VR only
		GS_PROF("PurseTick", PurseTick(now));         // 1.02
		if (g_selfTestAt > 0 && now >= g_selfTestAt) {
			g_selfTestAt = 0;
			casino::fights::SelfTest();
		}
		const auto animStart = std::chrono::steady_clock::now();
		for (std::size_t i = 0; i < g_anims.size();) {
			auto& a = g_anims[i];
			auto* r = a.ref.get().get();
			const float t = float(std::clamp((now - a.start) / a.length, 0.0, 1.0));
			if (r && r->Is3DLoaded() && a.step) a.step(r, t);
			if (t >= 1.0f || !r) {
				auto done = std::move(a.done);
				g_anims.erase(g_anims.begin() + std::ptrdiff_t(i));
				if (done && r) done(r);
				continue;
			}
			++i;
		}
		if (g_profOn) ProfNote("animations", animStart);
		GS_PROF("MoveTarget", MoveTarget());
		GS_PROF("bj::Tick", casino::bj::Tick());
		GS_PROF("shell::Tick", casino::shell::Tick());
		GS_PROF("dice::Tick", casino::dice::Tick());
		GS_PROF("seats::Tick", casino::seats::Tick());
		GS_PROF("liars::Tick", casino::liars::Tick());
		GS_PROF("poker::Tick", casino::poker::Tick());   // 0.1.18: Hold'em
		GS_PROF("BarTick", casino::BarTick());       // 0.1.34b: the buttons on the table
		GS_PROF("fights::Tick", casino::fights::Tick());  // 0.1.20: Fight Club: the ring, the countdown, the health check
		GS_PROF("members::Tick", casino::members::Tick()); // 0.1.25: no weapons, no magic in the casino
		GS_PROF("voice::Tick", casino::voice::Tick());   // 0.1.37: a fight outside the rings - the guard
		GS_PROF("range::Tick", casino::range::Tick());   // 0.1.25: the Shooting Hall's contests
		GS_PROF("drink::Tick", casino::drink::Tick());   // 0.1.25: the drinking contest
		GS_PROF("contests::Tick", casino::contests::Tick());   // 0.1.26: the mead slide, the sweetroll contest
		GS_PROF("loan::Tick", casino::loan::Tick());       // 0.1.30: the moneylender's interest and reminders
		GS_PROF("pit::Tick", casino::pit::Tick());         // 1.06: the Beast Pit
		GS_PROF("talk::Tick", casino::talk::Tick());       // 0.1.31: the dialogue (its quest, its globals, the page after an answer)
		GS_PROF("LockTick", LockTick());                 // 0.1.31: you stay in your place while a contest runs
		GS_PROF("TableMoveTick", casino::TableMoveTick());    // 0.1.39b: moving at a table asks first
		GS_PROF("spots::Tick", casino::spots::Tick());   // 0.1.16: guests on the dance spots
		GS_PROF("music::Tick", casino::music::Tick());   // 0.1.16: the Music Hall band, dancers, applause
		GS_PROF("crowd::Tick", casino::crowd::Tick());   // 0.1.35: cheers after a big win, the guests' chatter
		GS_PROF("props::Tick", casino::props::Tick());   // 0.1.36: cards / dice / chips on the tables where guests sit
		GS_PROF("GuestSlotsTick", GuestSlotsTick());        // 0.1.36: guests play the slots
		GS_PROF("spring::Tick", casino::spring::Tick());  // 0.1.35b: Dibella's Spring - the bath, the massage
		GS_PROF("extras::Tick", casino::extras::Tick());  // 0.1.36b: the trophies in your room
		static double lastRent = 0;
		if (now - lastRent > 5.0) { lastRent = now; CheckRental(); }
		if (g_profOn) ProfNote("the whole tick", tickStart);
	}
	struct PlayerHook
	{
		static void thunk(RE::PlayerCharacter* a_this, float a_delta)
		{
			func(a_this, a_delta);
			if (!g_tickQueued.exchange(true)) {
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { g_tickQueued = false; Tick(); });
				else g_tickQueued = false;
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ------------------------------------------------------------------ 0.1.31: you stay in your place during a contest
	// (his wish: the Pleasure Floor's three contests and the Shooting Hall's put you at your place - your chair at the
	// long table, the bar stool at the slide, the shooting line - and you cannot walk off until it is over). The lock is
	// Game.DisablePlayerControls (movement only: you can still shoot, throw, use the page); it follows the contests (on
	// while one runs, off when none does) and a save made with it on unlocks after the load.
	std::atomic<bool> g_locked{ false };
	bool              g_lockedInSave = false;
	void CallGame(const char* a_fn, RE::BSScript::IFunctionArguments* a_args)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) { delete a_args; return; }
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> none;
		vm->DispatchStaticCall("Game", a_fn, a_args, none);
	}
	void SetLock(bool a_lock)
	{
		if (a_lock == g_locked) return;
		g_locked = a_lock;
		if (a_lock) CallGame("DisablePlayerControls", RE::MakeFunctionArguments(true, false, false, false, true, false, false, false, std::int32_t(0)));
		else CallGame("EnablePlayerControls", RE::MakeFunctionArguments(true, true, true, true, true, true, true, true, std::int32_t(0)));
		logger::info("contest lock: {}", a_lock ? "you stay in your place" : "free again");
	}
	// 0.1.31 (his wish): the leave key (ContestLeaveKey, L) frees you - press it twice (within 4 s): you give up and the
	// entry is lost. A raw-input listener (it takes nothing from the game); it only acts while a contest holds you.
	std::atomic<bool> g_leavePressed = false;
	std::atomic<bool> g_contestOn = false;     // 0.1.32: a contest of yours runs (the leave key works, locked or not)
	std::atomic<bool> g_throwPressed = false;  // 0.1.32: E in the knife contest
	double            g_leaveAskUntil = 0;
	// 0.1.39b (his wish: "when you press a movement key it should ask before leaving the table, not leave at once"): while you
	// sit at a game table your movement is off (casino::TableMoveTick); a movement key (or the left stick) asks first
	std::atomic<bool> g_tableMoveLock = false;
	std::atomic<bool> g_tableMovePressed = false;
	double            g_tableStandingAt = 0;   // 1.04: you asked to stand (no new lock while the chair lets you go)
	class LeaveKeySink final : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			if (!a_event) return RE::BSEventNotifyControl::kContinue;
			// 1.02: which device was used last - a pad button or a stick pushed far = the pad; a key, a mouse button or the
			// mouse moved = keyboard and mouse
			for (auto* e = *a_event; e; e = e->next) {
				const auto t = e->GetEventType();
				if (t == RE::INPUT_EVENT_TYPE::kButton) {
					auto* b = e->AsButtonEvent();
					if (b && b->IsDown()) casino::NotePad(e->GetDevice() == RE::INPUT_DEVICE::kGamepad);
				} else if (t == RE::INPUT_EVENT_TYPE::kThumbstick) {
					auto* ts = static_cast<RE::ThumbstickEvent*>(e);
					if (ts->xValue * ts->xValue + ts->yValue * ts->yValue > 0.5f) casino::NotePad(true);
				} else if (t == RE::INPUT_EVENT_TYPE::kMouseMove)
					casino::NotePad(false);
			}
			if (g_tableMoveLock) {   // 0.1.39b
				static bool stickOut = false;
				auto* ue = RE::UserEvents::GetSingleton();
				auto* cm = RE::ControlMap::GetSingleton();
				for (auto* e = *a_event; e; e = e->next) {
					if (e->GetEventType() == RE::INPUT_EVENT_TYPE::kThumbstick) {
						auto* t = static_cast<RE::ThumbstickEvent*>(e);
						if (t->GetIDCode() != RE::ThumbstickEvent::InputType::kLeftThumbstick) continue;
						const bool out = t->xValue * t->xValue + t->yValue * t->yValue > 0.5f;
						if (out && !stickOut) g_tableMovePressed = true;
						stickOut = out;
						continue;
					}
					if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || e->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !ue || !cm) continue;
					auto* b = e->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					const auto code = b->GetIDCode();
					for (const auto& ev : { ue->forward, ue->back, ue->strafeLeft, ue->strafeRight })
						if (code == cm->GetMappedKey(ev.c_str(), RE::INPUT_DEVICE::kKeyboard)) g_tableMovePressed = true;
				}
			}
			if (!g_contestOn) return RE::BSEventNotifyControl::kContinue;
			const auto key = casino::house::Bound("leave");        // 0.1.36c: the House Signals board (was ContestLeaveKey)
			const auto throwKey = casino::house::Bound("throw");   // 0.1.32: E (DX 18) throws the knife (0.1.36c: the board)
			for (auto* e = *a_event; e; e = e->next) {
				// 1.02: the pad's B leaves a contest too (twice) - not while one of our pages has the pad (there B closes it)
				if (e->GetEventType() == RE::INPUT_EVENT_TYPE::kButton && e->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
					auto* b = e->AsButtonEvent();
					if (b && b->IsDown() && b->GetIDCode() == 0x2000 && !(g_ui && g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod)) g_leavePressed = true;
					continue;
				}
				if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || e->GetDevice() != RE::INPUT_DEVICE::kKeyboard) continue;
				auto* b = e->AsButtonEvent();
				if (b && b->IsDown() && b->GetIDCode() == key) g_leavePressed = true;
				if (b && b->IsDown() && throwKey && b->GetIDCode() == throwKey) g_throwPressed = true;
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};
	void LeaveKeyTick()
	{
		if (g_throwPressed.exchange(false) && casino::range::ThrowContest())   // 0.1.32: E throws (as your attack does)
			if (auto* ui = RE::UI::GetSingleton(); !ui || !(ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) casino::range::ThrowKey();
		if (!g_leavePressed.exchange(false) || !g_contestOn) return;
		if (auto* ui = RE::UI::GetSingleton(); ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return;
		const double now = Now();
		if (now > g_leaveAskUntil) {
			g_leaveAskUntil = now + 4.0;
			Hud(std::format("Leave the contest? You lose your entry. Press {} again to leave.", casino::house::Name("leave")));
			return;
		}
		g_leaveAskUntil = 0;
		if (casino::drink::Busy()) casino::drink::Leave();
		else if (casino::contests::PlayerInContest()) casino::contests::Leave();
		else if (casino::range::InContest()) casino::range::Leave();
		SetLock(false);
		if (auto* p = RE::PlayerCharacter::GetSingleton(); p && p->GetOccupiedFurniture().get().get()) p->NotifyAnimationGraph("IdleFurnitureExit");   // up from the chair
	}
	// 0.1.36b (his test: before the bell you could walk about and hit your foe - with the taunts that is 4 s more): while you
	// wait in the ring for the bell (fights::PlayerWaitsForBell) your movement and fighting are off (Game.DisablePlayerControls:
	// movement + fighting; you can still look around). At most FightHoldMaxSeconds (a stuck bout never keeps you).
	// ini FightHoldBeforeBell (1 on / 0 off). A save made meanwhile frees you after the load (the LOCK record, as above).
	bool g_fightHold = false;
	void FightHoldTick()
	{
		static double since = 0;
		const double  now = Now();
		bool          want = Setting("FightHoldBeforeBell", 1.0f) > 0.5f && casino::fights::PlayerWaitsForBell();
		if (!want) since = 0;
		else if (since == 0) since = now;
		if (want && now - since > Setting("FightHoldMaxSeconds", 20.0f)) want = false;
		if (want == g_fightHold) return;
		g_fightHold = want;
		if (want) CallGame("DisablePlayerControls", RE::MakeFunctionArguments(true, true, false, false, false, false, false, false, std::int32_t(0)));
		else CallGame("EnablePlayerControls", RE::MakeFunctionArguments(true, true, true, true, true, true, true, true, std::int32_t(0)));
		logger::info("fight hold: {}", want ? "you wait for the bell (no moving, no hitting)" : "free - fight!");
	}
	void LockTick()
	{
		LeaveKeyTick();
		if (g_lockedInSave) {   // a save made during a contest: the controls come back (the contest itself was not saved)
			g_lockedInSave = false;
			g_locked = true;
			SetLock(false);
		}
		const bool running = casino::drink::Busy() || casino::contests::PlayerInContest() || casino::range::InContest();
		g_contestOn = running;   // 0.1.32
		// a contest that never ends (an arrow the game lost, ...) must not keep you stuck: free after ContestLockMaxSeconds
		static double since = 0;
		const double  now = Now();
		if (!running) since = 0;
		else if (since == 0) since = now;
		const float max = Setting("ContestLockMaxSeconds", 0.0f);   // 0 = no limit (the leave key frees you)
		const bool  over = max > 0.0f && since > 0 && now - since > max;
		SetLock(Setting("ContestLock", 0.0f) > 0.5f && running && !over);   // 0.1.32 (his test: it stopped your shots; the game puts you in place): off by default
		FightHoldTick();   // 0.1.36b
	}

	// ------------------------------------------------------------------ save / load: the rented room
	constexpr std::uint32_t kSaveID = 'GSEP', kSaveRent = 'RENT', kSaveLock = 'LOCK';
	void OnGameSaved(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kSaveRent, 1)) return;
		a_intfc->WriteRecordData(g_rent.room);
		a_intfc->WriteRecordData(g_rent.until);
		casino::bj::Save(a_intfc);
		casino::shell::Save(a_intfc);
		casino::dice::Save(a_intfc);
		casino::seats::Save(a_intfc);
		casino::liars::Save(a_intfc);
		casino::poker::Save(a_intfc);   // the blackjack objects of a game that runs now (deleted after the load)
		casino::fights::Save(a_intfc);  // 0.1.20: the fighters' ratings and records, the champions
		casino::members::Save(a_intfc); // 0.1.25: your membership
		casino::poker::SaveRecord(a_intfc);   // 0.1.30: your Hold'em record
		casino::loan::Save(a_intfc);          // 0.1.30: your debt to the moneylender
		casino::spring::Save(a_intfc);        // 0.1.35b: the bath blessing's day, the massage's rest
		casino::extras::Save(a_intfc);        // 0.1.36b: the jackpot, your trophies, the Gazette's news
		casino::pit::gauntlet::Save(a_intfc);   // 1.07: the Pit's lent gear of a run that is on
		if ((g_locked || g_fightHold) && a_intfc->OpenRecord(kSaveLock, 1)) { const std::uint8_t on = 1; a_intfc->WriteRecordData(on); }   // 0.1.31
	}
	void OnGameLoaded(SKSE::SerializationInterface* a_intfc)
	{
		g_rent = {};
		std::uint32_t type = 0, version = 0, size = 0;
		while (a_intfc->GetNextRecordInfo(type, version, size))
			if (type == kSaveRent) { a_intfc->ReadRecordData(g_rent.room); a_intfc->ReadRecordData(g_rent.until); }
			else if (type == casino::bj::kSaveRecord) casino::bj::ReadSaved(a_intfc);
			else if (type == casino::shell::kSaveRecord) casino::shell::ReadSaved(a_intfc);
			else if (type == casino::dice::kSaveRecord) casino::dice::ReadSaved(a_intfc);
			else if (type == casino::seats::kSaveRecord) casino::seats::ReadSaved(a_intfc, version);
			else if (type == casino::liars::kSaveRecord) casino::liars::ReadSaved(a_intfc);
			else if (type == casino::poker::kSaveRecord) casino::poker::ReadSaved(a_intfc);
			else if (type == casino::fights::kSaveRecord) casino::fights::ReadSaved(a_intfc, version);
			else if (type == casino::members::kSaveRecord) casino::members::ReadSaved(a_intfc, version);
			else if (type == casino::poker::kRecordRecord) casino::poker::ReadRecord(a_intfc);
			else if (type == casino::loan::kSaveRecord) casino::loan::ReadSaved(a_intfc, version);
			else if (type == casino::spring::kSaveRecord) casino::spring::ReadSaved(a_intfc, version);   // 0.1.35b
			else if (type == casino::extras::kSaveRecord) casino::extras::ReadSaved(a_intfc, version);   // 0.1.36b
			else if (type == casino::pit::gauntlet::kSaveRecord) casino::pit::gauntlet::ReadSaved(a_intfc, version);   // 1.07
			else if (type == kSaveLock) { std::uint8_t on = 0; a_intfc->ReadRecordData(on); g_lockedInSave = on != 0; }   // 0.1.31
	}
	void OnGameReverted(SKSE::SerializationInterface*)
	{
		g_rent = {};
		casino::fights::ResetRoster();   // 0.1.21c: a save without Fight Club records must not keep the last save's
		casino::members::Reset();        // 0.1.25: (a save without a membership record = no membership)
		casino::poker::ResetRecord();    // 0.1.30
		casino::loan::Reset();           // 0.1.30 (a save without a loan record = no debt)
		casino::spring::Reset();         // 0.1.35b
		casino::extras::Reset();         // 0.1.36b
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			LoadIni();
			LoadLanguage();   // 0.1.43
			casino::house::LoadKeys();   // 0.1.36c
			PutNpcNames("data loaded");   // 1.03 (DSD)
			SetupMagelight();
			casino::seats::Init();
			casino::voice::Init();   // 0.1.37: a bartender thanks you for a purchase
			casino::fights::Init();
			casino::members::Init();   // 0.1.25: the crosshair listener (the hall door, the clerk, the bookies, the tables)
			casino::range::Init();     // 0.1.25: the bow-release listener (contest arrows)
			casino::talk::Init();      // 0.1.31: the staff talk first (the answers open the pages)
			if (auto* input = RE::BSInputDeviceManager::GetSingleton()) { static LeaveKeySink leave; input->AddEventSink(&leave); }   // 0.1.31: the contests' leave key
			if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
				static ActivateSink activate;
				static CellSink     cells;
				events->AddEventSink<RE::TESActivateEvent>(&activate);
				events->AddEventSink<RE::TESCellAttachDetachEvent>(&cells);
			}
			if (!Full(L::kBase_SLOTS)) logger::error("{} is not loaded (or an old version)", L::kPlugin);
			logger::info("The Golden Septim {} ready", kVersion);
			break;
		case SKSE::MessagingInterface::kPreLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			g_vrTicks = a_msg->type == SKSE::MessagingInterface::kNewGame;   // 0.1.43 (VR): on again after the load
			PutNpcNames(a_msg->type == SKSE::MessagingInterface::kNewGame ? "new game" : "before the load");   // 1.03 (DSD)
			casino::dice::Reset();
			casino::seats::Reset();
			casino::spots::Reset();
			casino::music::Reset();
			casino::crowd::Reset();
			casino::props::Reset();
			casino::liars::Reset();
			casino::poker::Reset();
			casino::fights::Reset();
			casino::range::Reset();   // 0.1.25
			casino::drink::Reset();   // 0.1.25
			casino::contests::Reset();   // 0.1.26
			casino::pit::Reset();        // 1.06
			casino::bj::Reset();
			casino::shell::Reset();
			CloseBets();
			PurseReset();   // 1.02
			g_anims.clear();
			g_rotorAngle.clear();
			g_wheelAngle.clear();
			g_reelStops.clear();
			g_target = {};
			g_roulette = {};
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			g_vrTicks = true;   // 0.1.43 (VR)
			PutNpcNames("after the load");   // 1.03 (DSD)
			LoadIni();
			LoadLanguage();   // 0.1.43
			casino::house::LoadKeys();   // 0.1.36c
			if (Setting("FightSelfTest", 0.0f) > 0.5f) g_selfTestAt = Now() + 8.0;   // 0.1.20: a self test of the Fight Club
			logger::info("slots: return to player {:.1f}% (odds from the ini)", 100.0 * casino::slots::ReturnWithOdds(SlotOdds()));
			casino::bj::AfterLoad();
			casino::shell::AfterLoad();
			casino::dice::AfterLoad();
			casino::liars::AfterLoad();
			casino::poker::AfterLoad();
			casino::fights::AfterLoad();
			HideEntranceShrubs();   // 0.1.32
			break;
		default: break;
		}
	}
}

// for the table games in their own files (blackjack.cpp)
namespace casino
{
	bool UiModeHeld() { return ::g_uiModeView != 0; }   // 1.06 (members.cpp): a page holds the cursor now
	// 1.06: the Daedric Wheel's page (dwheel.cpp) spins the wheel you activated; "" = spinning, else why not
	std::string DaedricSpin(int a_stake)
	{
		auto w = ::g_dwheel.get();
		if (!w) return "Walk up to the wheel first.";
		if (::Busy(w.get())) return "The wheel is still turning.";
		if (a_stake <= 0 || a_stake > ::StakeCap()) return std::format("Your limit on a spin is {} gold.", ::StakeCap());
		if (::PlayerGold() < a_stake) return std::format("You have {} gold.", ::PlayerGold());
		::SpinDaedric(w.get(), a_stake);
		return {};
	}
	int  DaedricPay(int a_seg) { return ::DaedricSegPay(a_seg); }
	int  DaedricCap() { return ::StakeCap(); }
	// seats.cpp: you sat down at a game table / stood up / pressed a table key (0.1.12)
	// 0.1.39 (his test: "some games start as soon as you sit - there should be a button to start or leave", "a rules button,
	// the explanation only when clicked"): you sit down, the bar offers Play / Rules / Leave; the game starts on Play.
	// Blackjack waits for its Deal anyway (Rules and Leave are on its bar). TableAskFirst=0: as before.
	void BarMode(bool a_mouse);   // (below)
	std::string GameTitle(std::string_view a_kind)
	{
		if (a_kind == "blackjack") return "Blackjack";
		if (a_kind.starts_with("holdem")) return "Texas Hold'em";
		if (a_kind == "dice_poker") return "Dice Poker";
		if (a_kind == "six_bones") return "Six Bones";
		if (a_kind == "liars_dice") return "Liar's Dice";
		if (a_kind == "shell") return "The Shell Game";
		return std::string(a_kind);
	}
	void OpenTableRules()
	{
		const int t = g_pre.table >= 0 ? g_pre.table : casino::seats::PlayerTable();
		if (t < 0 || t >= int(L::kTables.size())) return;
		std::string title = GameTitle(L::kTables[t].kind);
		BarMode(false);
		if (casino::house::OpenRules(title)) g_barRetake = true;
		else Hud("The House Rules book is on the clerk's desk in the reception.");
	}
	void PreGameShow()
	{
		const auto& t = L::kTables[g_pre.table];
		const std::string title = GameTitle(t.kind);
		const bool vip = t.kind == "holdem_vip";
		const std::string what = vip ? std::string("The VIP tournament") : t.kind.starts_with("holdem") ? std::format("{} gold buy-in", t.bet) : std::format("{} gold a game", t.bet);
		const std::string play = vip ? std::string("Play") : t.kind.starts_with("holdem") ? std::format("Buy in ({} gold)", t.bet) : std::format("Play ({} gold)", t.bet);
		Bar(std::format(R"({{"game":{},"hint":{},"turn":true,"turnNo":{},"focus":"play","buttons":[{{"id":"play","t":{},"k":{},"on":true}},{{"id":"leave","t":"Leave","k":{},"on":true,"quiet":true}}]}})",
			Js(title), Js(std::format("{}. You have {} gold.", what, PlayerGold())), 700000 + g_pre.table, Js(play), Js(casino::house::Main()), Js(casino::house::Name("leave"))), true, 700000 + g_pre.table);
	}
	bool StartTableGame(int a_table, int a_seat);
	void PreGameMsg(const std::string& a_msg)
	{
		if (a_msg.rfind("press:", 0) != 0) return;
		const std::string id = a_msg.substr(6);
		if (id == "leave") { logger::info("table: you leave before playing"); StandUp(); return; }
		if (id != "play") return;
		const int t = g_pre.table, s = g_pre.seat;
		g_pre = {};
		BarHide();   // (the game shows its own bar or panel)
		logger::info("table {}: Play", t);
		if (!StartTableGame(t, s)) { logger::info("table {}: the game did not start", t); StandUp(); }
	}
	// 0.1.42 (his test: "the eating / drinking contest still has a start button when you sit - it breaks them"): the chairs
	// of the contest tables (drinking, sweetroll) are seats too - only the card / dice games ask Play / Leave
	bool CardDiceGame(std::string_view a_kind)
	{
		return a_kind == "liars_dice" || a_kind == "holdem" || a_kind == "holdem_vip" || a_kind == "shell" || a_kind == "dice_poker" || a_kind == "six_bones";
	}
	bool TableSat(int a_table, int a_seat)
	{
		g_pre = {};
		if (!CardDiceGame(L::kTables[a_table].kind) && L::kTables[a_table].kind != "blackjack") return StartTableGame(a_table, a_seat);   // 0.1.42: a contest chair
		casino::props::ClearTable(a_table);   // 0.1.36: the guests' make-believe game goes; the real one starts fresh
		casino::voice::Croupier(a_table, L::kBase_VOICE_CRO_SIT);   // 0.1.37
		if (Setting("TableAskFirst", 1.0f) > 0.5f && L::kTables[a_table].kind != "blackjack" && BarAvailable()) {
			g_pre = { a_table, a_seat };
			PreGameShow();
			return true;
		}
		return StartTableGame(a_table, a_seat);
	}
	bool StartTableGame(int a_table, int a_seat)
	{
		const auto& t = L::kTables[a_table];
		const auto  kind = t.kind;
		if (kind == "liars_dice") { casino::liars::Begin(a_table, a_seat); return casino::liars::Active(); }
		if (kind == "holdem" || kind == "holdem_vip") { casino::poker::Begin(a_table, a_seat); return casino::poker::Active(); }   // 0.1.18
		// 0.1.17: the other games start from the chair too (the cards / cups / dice face your chair)
		auto* chair = RefByLocalId(t.seats[a_seat].chair);
		if (!chair) return false;
		const auto  c = chair->GetPosition();
		const float top = c.z + 64.0f;   // the tables are 64 high (the signs stand at 64.2)
		casino::bj::End();
		casino::shell::End();
		casino::dice::End();
		if (kind == "blackjack") return casino::bj::Start(t.x, t.y, top, t.bet, c.x, c.y, a_table);
		if (kind == "shell") return casino::shell::Start(t.x, t.y, top, t.bet, c.x, c.y);
		if (kind == "dice_poker" || kind == "six_bones") return casino::dice::Start(kind, t.x, t.y, top, t.bet, c.x, c.y, t.dealerX, t.dealerY, a_table);
		return false;
	}
	void TableStood(int a_table)
	{
		if (g_pre.table >= 0) { g_pre = {}; BarHide(); }   // 0.1.39: you left before playing
		casino::voice::Croupier(a_table, L::kBase_VOICE_CRO_LEAVE, 0.0f, 0.7f);   // 0.1.37
		casino::poker::End();
		casino::liars::End();
		casino::bj::End();
		casino::shell::End();
		casino::dice::End();
	}
	bool TableGameOn() { return !casino::poker::Active() && (casino::liars::Active() || casino::bj::Active() || casino::shell::Active() || casino::dice::Active()); }
	void TableKey(std::uint32_t a_code)
	{
		if (g_pre.table >= 0) {   // 0.1.39: before Play - the leave key leaves, Enter / E plays
			if (a_code == 38) PreGameMsg("press:leave");
			else if (a_code == 28) PreGameMsg("press:play");
			return;
		}
		// 0.1.36c (his wish: the same keys at every game): the leave key twice stands you up at the dice, the cups and Liar's
		// Dice too (Hold'em and Blackjack ask in their own words) - E is the main move there now, not "stand up"
		if (a_code == 38 && !casino::poker::Active() && !casino::bj::Active() && TableGameOn()) {
			static double s_ask = 0;
			if (Now() < s_ask) { s_ask = 0; logger::info("table: you stand up (the leave key twice)"); StandUp(); return; }
			s_ask = Now() + 4.0;
			Hud(std::format("Leave the table? Press {} again.", casino::house::Name("leave")));
			return;
		}
		if (casino::poker::Active()) casino::poker::OnKey(a_code);
		else if (casino::liars::Active()) casino::liars::OnKey(a_code);
		else if (casino::bj::Active()) casino::bj::OnKey(a_code);
		else if (casino::shell::Active()) casino::shell::OnKey(a_code);
		else if (casino::dice::Active()) casino::dice::OnKey(a_code);
	}
	void ShowHud(const std::string& a_text) { Hud(a_text); }
	std::string IniText(const char* a_key, const char* a_default) { return SettingText(a_key, a_default); }
	// 0.1.20: the Fight Club (fights.cpp) uses the same purse, the same gates and the bookie's page
	int  Gold() { return PlayerGold(); }
	bool TakeGold(int a_amount)
	{
		if (a_amount <= 0) return true;
		if (PlayerGold() < a_amount) return false;
		GiveGold(-a_amount);
		return true;
	}
	void AddGold(int a_amount) { GiveGold(a_amount); }
	void SetAllGates(bool a_open)   // the fight rings of the cell you are in (closed while a fight runs)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (!cell) return;
		const auto gate = Full(L::kBase_GATE);
		cell->ForEachReference([gate, a_open](RE::TESObjectREFR* a_ref) {
			if (a_ref && a_ref->GetBaseObject() && a_ref->GetBaseObject()->GetFormID() == gate) SetGate(a_ref, a_open);
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}
	bool FightPage(const std::string& a_json, bool a_show)
	{
		if (!g_ui || !g_fightView || !g_fightReady) return false;
		if (!a_json.empty()) g_ui->InvokeJS(g_fightView, ("window.gsFight && window.gsFight(" + a_json + ")").c_str());
		if (a_show) {
			g_ui->ShowView(g_fightView, true);
			if (g_ui->RequestUIMode(g_fightView, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {
				g_ui->ShowView(g_fightView, false);
				return false;
			}
		} else {
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) g_ui->ReleaseUIMode(g_mod);
			g_ui->ShowView(g_fightView, false);
		}
		return true;
	}
	bool FightPageReady() { return g_ui && g_fightView && g_fightReady; }
	// 0.1.25: the clerk's page (a_show = false: hide it; an empty json just shows / hides)
	bool MemberPage(const std::string& a_json, bool a_show)
	{
		if (!g_ui || !g_memberView || !g_memberReady) return false;
		if (!a_json.empty()) g_ui->InvokeJS(g_memberView, ("window.gsMember && window.gsMember(" + a_json + ")").c_str());
		if (a_show) {
			g_ui->ShowView(g_memberView, true);
			if (g_ui->RequestUIMode(g_memberView, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {
				g_ui->ShowView(g_memberView, false);
				return false;
			}
		} else if (a_json.empty()) {
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) g_ui->ReleaseUIMode(g_mod);
			g_ui->ShowView(g_memberView, false);
		}
		return true;
	}
	bool MemberPageReady() { return g_ui && g_memberView && g_memberReady; }
	// 0.1.25: for range.cpp (it makes its own pages)
	const MAGELIGHT_API::MagelightApi4* UiApi() { return g_ui; }
	// 1.02 (a player: "is this controller compatible?"): the gamepad. Keyboard and mouse stay as they were; the pad joins
	// in only when it is used (the last pressed button or pushed stick was the pad's). ini Gamepad=0: no pad support.
	std::atomic<bool> g_padLast{ false };
	void NotePad(bool a_pad)
	{
		if (g_padLast.exchange(a_pad) != a_pad) logger::info("input: {} now", a_pad ? "the gamepad" : "keyboard and mouse");
	}
	bool PadInUse() { return g_padLast && Setting("Gamepad", 1.0f) > 0.5f; }
	std::uint32_t PadGlyphs()   // the button names the player chose in Magelight: 0 Xbox, 1 PlayStation, 2 generic
	{
		if (!g_ui || !g_bar || !g_ui->GetViewGamepadState) return 0;
		MAGELIGHT_API::GamepadState st{};
		st.size = sizeof(st);
		return g_ui->GetViewGamepadState(g_bar, &st) == MAGELIGHT_API::Result::Ok ? st.glyphs : 0;
	}
	// a page of ours plays with the pad while it has the cursor: Magelight's gamepad layer types the pad as keys (A Enter,
	// B Escape, the D-pad and the left stick the arrows); a_cursor: it starts as a cursor instead (the left stick moves it,
	// A clicks) - for the pages made for clicking. A click of the right stick switches between the two.
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor)
	{
		if (!g_ui || !a_view || g_ui->hostVersionNumber < 10600 || !g_ui->SetViewGamepad || Setting("Gamepad", 1.0f) < 0.5f) return;
		if (g_ui->QueryCapability && g_ui->QueryCapability("gamepad") != 1) return;   // VR, or the player switched the layer off
		MAGELIGHT_API::GamepadConfig c{};
		c.size = sizeof(c);
		c.enabled = true;
		c.style = MAGELIGHT_API::kGamepadStyleKeys;
		c.allowCursor = true;
		c.startInCursorMode = a_cursor;
		if (g_ui->SetViewGamepad(a_view, &c) != MAGELIGHT_API::Result::Ok) logger::warn("gamepad: page {} not opted in: {}", a_view, g_ui->GetLastErrorMessage(g_mod));
	}
	MAGELIGHT_API::ModId                UiMod() { return g_mod; }

	// 1.06 (a player's 4K screenshot: "the game panel top right is tiny"): every page of ours was laid out in CSS pixels
	// for a 1080p screen, so at 4K it was half as big. Now each view gets Magelight's device scale = screen height / 1080
	// (1.0 .. 3.0): the page lays out exactly as at 1080p and is drawn sharp at the real size (1080p: 1.0, nothing changes;
	// 1440p: 1.33; 4K: 2.0). ini UiScale: 0 = by the screen (default), or a fixed value (1 = the old size). Not in VR.
	// The screen height: the game's swapchain as Magelight sees it (GetDisplaySize); before the first frame (the views
	// are made at kDataLoaded) the game window's client height. When the swapchain is known and gives another scale (an
	// upscaler, a resize), every view is rebuilt at the new scale (the pages load lazily, so at the main menu this costs
	// nothing).
	namespace
	{
		std::vector<MAGELIGHT_API::ViewId> g_scaledViews;
		std::mutex                         g_scaledMx;
		std::map<MAGELIGHT_API::ViewId, std::string> g_viewNames;   // 1.07 (VR): which page is which, for the VR log
		// 1.07 (a VR player: "a semi-transparent circular object, like multiple overlapping circles, in front of me"): in
		// the headset each of our pages is a panel in front of you, and the pages' candle-light (a soft round glow over
		// the whole page, fx.js) and sparks were drawn there too - several pages, several glows. In VR the effects are off
		// (VRUiEffects=1 turns them on). Flat (SE / AE): nothing changes.
		bool EffectsOff()
		{
			if (Setting("UiEffects", 1.0f) < 0.5f) return true;
			return REL::Module::IsVR() && Setting("VRUiEffects", 0.0f) < 0.5f;
		}
		// 1.07 (VR): the pages a little lower and further away than the host puts them, so they are not right in front of
		// your eyes (VRPageLower metres down, VRPageDistance metres more away, VRPageSize times as wide). VR only.
		void PlaceForVR(MAGELIGHT_API::ViewId a_view, const char* a_name)
		{
			if (!REL::Module::IsVR() || !g_ui || !a_view || !g_ui->SetViewVRPlacement || !g_ui->GetViewVRPlacement) return;
			MAGELIGHT_API::VRPlacementDesc d{};
			d.size = sizeof(d);
			if (g_ui->GetViewVRPlacement(a_view, &d) != MAGELIGHT_API::Result::Ok) { d = {}; d.size = sizeof(d); d.mode = 3; }
			const float lower = Setting("VRPageLower", 0.25f), further = Setting("VRPageDistance", 0.3f), wide = Setting("VRPageSize", 1.0f);
			d.heightOffset -= lower;
			if (d.distanceMeters > 0.0f) d.distanceMeters += further;
			if (d.widthMeters > 0.0f && wide > 0.1f) d.widthMeters *= wide;
			const auto r = g_ui->SetViewVRPlacement(a_view, &d);
			logger::info("vr: page {} placed: mode {}, {:.2f} m away, {:.2f} m wide, {:.2f} m from eye height ({})", a_name ? a_name : "?", d.mode,
				d.distanceMeters, d.widthMeters, d.heightOffset, r == MAGELIGHT_API::Result::Ok ? "ok" : "refused");
		}
		float                              g_uiScale = 0.0f;   // the scale the views were made with (0 = none yet)
		int GameWindowHeight()
		{
			struct Find { DWORD pid; long area; int h; } f{ ::GetCurrentProcessId(), 0, 0 };
			::EnumWindows([](HWND a_wnd, LPARAM a_lp) -> BOOL {
				auto* fd = reinterpret_cast<Find*>(a_lp);
				DWORD pid = 0;
				::GetWindowThreadProcessId(a_wnd, &pid);
				if (pid != fd->pid || !::IsWindowVisible(a_wnd)) return TRUE;
				RECT r{};
				if (::GetClientRect(a_wnd, &r)) {
					const long area = long(r.right - r.left) * long(r.bottom - r.top);
					if (area > fd->area) { fd->area = area; fd->h = int(r.bottom - r.top); }
				}
				return TRUE;
			}, reinterpret_cast<LPARAM>(&f));
			return f.h;
		}
		float ScaleFor(int a_height)
		{
			if (REL::Module::IsVR()) return 1.0f;
			const float fixed = Setting("UiScale", 0.0f);
			if (fixed > 0.0f) return std::clamp(fixed, 1.0f, 3.0f);
			if (a_height <= 0) return 1.0f;
			return std::clamp(std::round(float(a_height) / 1080.0f * 100.0f) / 100.0f, 1.0f, 3.0f);
		}
	}
	MAGELIGHT_API::Result CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out)
	{
		if (!g_ui || !a_vd) return MAGELIGHT_API::Result::InvalidArgument;
		if (g_uiScale <= 0.0f) {
			std::int32_t w = 0, h = 0;
			if (g_ui->GetDisplaySize) g_ui->GetDisplaySize(&w, &h);
			const char* from = "the swapchain";
			if (h <= 0) { h = GameWindowHeight(); from = "the game window"; }
			g_uiScale = ScaleFor(h);
			logger::info("ui: pages drawn at scale {:.2f} (screen height {} from {}; ini UiScale {:.2f})", g_uiScale, h, from, Setting("UiScale", 0.0f));
		}
		a_vd->uiScale = g_uiScale;
		if (!a_vd->fullscreen) {   // (a view with a pixel size: its size and offset in screen pixels grow with it)
			a_vd->x = int(std::lround(a_vd->x * g_uiScale)); a_vd->y = int(std::lround(a_vd->y * g_uiScale));
			a_vd->w = int(std::lround(a_vd->w * g_uiScale)); a_vd->h = int(std::lround(a_vd->h * g_uiScale));
		}
		const auto r = g_ui->CreateViewEx(a_mod, a_vd, a_out);
		if (r == MAGELIGHT_API::Result::Ok && a_out && *a_out) {
			{
				std::lock_guard lk(g_scaledMx);
				g_scaledViews.push_back(*a_out);
				g_viewNames[*a_out] = a_vd->name ? a_vd->name : "";
			}
			if (REL::Module::IsVR()) {   // 1.07: VR only
				PlaceForVR(*a_out, a_vd->name);
				if (EffectsOff() && g_ui->InvokeJS) g_ui->InvokeJS(*a_out, "window.GS_FX=0;");
			}
		}
		return r;
	}
	void UiScaleTick(double a_now)
	{
		static double next = 0;
		static int    seenH = -1;
		if (!g_ui || !g_ui->GetDisplaySize || a_now < next) return;
		next = a_now + 2.0;
		// 1.06 (his wish: lore-friendly effects on the pages - fx.js): UiEffects=0 switches them off on every page
		// (1.07: and in VR, unless VRUiEffects=1)
		if (EffectsOff() && g_ui->InvokeJS) {
			std::vector<MAGELIGHT_API::ViewId> fxViews;
			{ std::lock_guard lk(g_scaledMx); fxViews = g_scaledViews; }
			for (auto v : fxViews) g_ui->InvokeJS(v, "window.GS_FX=0;");
		}
		std::int32_t w = 0, h = 0;
		g_ui->GetDisplaySize(&w, &h);
		if (h <= 0 || h == seenH) return;
		seenH = h;
		const float want = ScaleFor(h);
		if (g_uiScale <= 0.0f || std::fabs(want - g_uiScale) < 0.01f) return;
		const bool rebuild = g_ui->hostVersionNumber >= 3107 && g_ui->RebuildViewAtScale;
		std::vector<MAGELIGHT_API::ViewId> views;
		{ std::lock_guard lk(g_scaledMx); views = g_scaledViews; }
		logger::info("ui: the screen is {}x{} - pages {} at scale {:.2f} (were {:.2f})", w, h, rebuild ? "rebuilt" : "rescaled", want, g_uiScale);
		g_uiScale = want;
		for (const auto v : views) {
			if (rebuild) g_ui->RebuildViewAtScale(v, want);
			else if (g_ui->SetViewScale) g_ui->SetViewScale(v, want);
		}
	}
	// 1.07 (VR): the log says which of our pages holds the pointer each time it changes - a VR player's log then shows
	// where an activity waits. VR only (called from the tick).
	void VrLogTick()
	{
		if (!REL::Module::IsVR() || !g_ui || !g_ui->GetUIModeOwner) return;
		static MAGELIGHT_API::ModId lastOwner = 0;
		static bool                 lastOurs = false;
		const auto owner = g_ui->GetUIModeOwner();
		const bool ours = owner == g_mod && g_mod;
		if (owner == lastOwner && ours == lastOurs) return;
		lastOwner = owner;
		lastOurs = ours;
		auto* ui = RE::UI::GetSingleton();
		logger::info("vr: the pointer is {} (seated at table {}, menus: dialogue {}, cursor {})", ours ? "on one of our pages" : owner ? "on another mod's page" : "free (the game)",
			casino::seats::PlayerTable(), ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) ? "open" : "shut", ui && ui->IsMenuOpen(RE::CursorMenu::MENU_NAME) ? "open" : "shut");
	}
	void RunGame(std::function<void()> a_task) { RunOnGameThread(std::move(a_task)); }
	// 0.1.38 (his note: no sound when clicking the buttons): the pages call gsClick on a button press - the game's own menu
	// click (ClickSound=0: off)
#ifdef PlaySound
#	undef PlaySound   // 0.1.38: Windows' macro (PlaySoundW) hid RE::PlaySound
#endif
	// 0.1.42 (his test: "the click sound is still not in game"): Skyrim.esm has no sound named "UIMenuOK" (it is
	// UIMenuOKSD, 0x3C751) - the click never played. Now a vanilla sound by its form id (ClickSoundForm), as the game's
	// own sounds, the name only as a fallback.
	void PlayUiSound(std::uint32_t a_formId, const char* a_name, float a_volume)
	{
		auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_formId);
		auto* audio = RE::BSAudioManager::GetSingleton();
		if (form && audio) {
			RE::BSSoundHandle handle;
			audio->GetSoundHandle(handle, form);
			if (handle.IsValid()) { handle.SetVolume(std::clamp(a_volume, 0.0f, 1.0f)); handle.Play(); return; }
		}
		static std::set<std::uint32_t> warned;
		if (warned.insert(a_formId).second) logger::warn("sound: UI sound {:08X} not found - trying the name {}", a_formId, a_name ? a_name : "");
		if (a_name && *a_name) RE::PlaySound(a_name);
	}
	void ClickSounds(std::uint64_t a_view)
	{
		if (!g_ui || !a_view) return;
		g_ui->RegisterJSListenerEx(a_view, "gsClick", [](ML::ViewId, const char*, void*) {
			RunOnGameThread([]() {
				static auto last = std::chrono::steady_clock::time_point{};
				const auto  now = std::chrono::steady_clock::now();
				if (now - last < std::chrono::milliseconds(60)) return;
				last = now;
				if (Setting("ClickSound", 1.0f) > 0.5f) PlayUiSound(std::uint32_t(Setting("ClickSoundForm", float(0x3C751))), SettingText("ClickSoundId", "UIMenuOKSD").c_str(), Setting("ClickVolume", 1.0f));
			});
		}, nullptr);
	}
	RE::TESObjectREFR* MovingTargetRef() { return g_target.get().get(); }
	// 0.1.25 (the drinking contest's blackout): the room you wake up in - the one you rented, or (free, tonight) the first
	// room of your membership's tier. Returns its inner door (local id); a_number = the room (0 = none)
	std::uint32_t BlackoutRoom(int& a_number)
	{
		int room = g_rent.room;
		if (!room) {
			const int tier = (std::max)(1, RoomTier());
			for (int t = tier; t >= 1 && !room; --t)
				for (auto& r : L::kRooms) if (r.forRent && r.tier == t) { room = r.number; break; }
			if (room && RoomTier() > 0) {   // 0.1.36c: a member's room is his for good (a guest only wakes up there)
				g_rent = { room, kRoomForever };
				SetRoomLocked(room, false);
			}
		}
		a_number = room;
		for (auto& r : L::kRooms) if (r.number == room) return r.doorIn;
		return 0;
	}
	void RentRoomNow() { RentRoom(); }
	// 0.1.31: a contest puts you in your place - you sit on the chair of this kind of table (in your cell) nearest the
	// point (a guest sitting there makes room). false: no such chair here
	bool SeatPlayer(std::string_view a_kind, float a_x, float a_y)
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		auto* cell = p ? p->GetParentCell() : nullptr;
		const char* here = cell ? cell->GetFormEditorID() : nullptr;
		if (!here) return false;
		int   bt = -1, bs = -1;
		float bd = 1e9f;
		for (int i = 0; i < int(L::kTables.size()); ++i) {
			const auto& t = L::kTables[i];
			if (t.kind != a_kind || t.cell != here) continue;
			for (int s = 0; s < t.seatCount; ++s) {
				const float d = std::hypot(t.seats[s].x - a_x, t.seats[s].y - a_y);
				if (d < bd) { bd = d; bt = i; bs = s; }
			}
		}
		auto* chair = bt >= 0 ? RefByLocalId(L::kTables[bt].seats[bs].chair) : nullptr;
		if (!chair) return false;
		if (p->GetOccupiedFurniture().get().get() == chair) return true;   // (there already)
		if (casino::seats::GuestAt(bt, bs)) casino::seats::SendAway(bt, bs);
		p->MoveTo(chair);
		chair->ActivateRef(p, 0, nullptr, 1, false);   // you sit down (as when you use the chair)
		logger::info("contest: you are put on a {} chair (table {} chair {})", a_kind, bt, bs);
		return true;
	}
	// 0.1.31: ... or you are put on a spot, facing a_heading (radians: 0 north, pi/2 east)
	void PlacePlayer(float a_x, float a_y, float a_z, float a_heading)
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		if (!p) return;
		p->SetPosition({ a_x, a_y, a_z }, true);
		p->SetHeading(a_heading);
	}
	int  RoomPrice() { return RoomPriceOf((std::max)(1, RoomTier())); }
	// 0.1.21c: the health bars (FightHud=0 in the ini switches them off)
	void FightHud(const std::string& a_json)
	{
		if (!g_ui || !g_fightHud || Setting("FightHud", 1.0f) < 0.5f) return;
		g_ui->InvokeJS(g_fightHud, ("window.gsHud && window.gsHud(" + a_json + ")").c_str());
		if (!g_fightHudShown) { g_ui->ShowView(g_fightHud, true); g_fightHudShown = true; }
	}
	// 0.1.22: the clickable dice panel - shown with a cursor (UI mode, no pause) on your move, hidden otherwise
	void DicePick(const std::string& a_json, bool a_show)
	{
		if (!g_ui || !g_dicePick) return;
		if (a_show && casino::PadInUse()) a_show = false;   // 1.02: with the pad the keys' panel only (the pad's buttons are the keys)
		if (!a_show) {
			if (!g_dicePickShown) return;
			g_dicePickShown = false;
			g_dicePickJson.clear();
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) { g_dicePickReleasing = true; g_ui->ReleaseUIMode(g_mod); }
			g_ui->ShowView(g_dicePick, false);
			return;
		}
		if (g_dicePickShown && Now() - g_dicePickAskedAt > 1.5 && g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() != g_mod) {   // the cursor was taken away (Escape)
			g_dicePickShown = false;
			g_ui->ShowView(g_dicePick, false);
			{ casino::dice::PickClosed(); casino::liars::PickClosed(); casino::shell::PickClosed(); }
			return;
		}
		if (a_json != g_dicePickJson) {
			g_dicePickJson = a_json;
			if (g_dicePickReady) {
				g_ui->InvokeJS(g_dicePick, ("window.gsKeys && window.gsKeys(" + casino::house::KeysJson() + ")").c_str());   // 0.1.36c: his keys
				g_ui->InvokeJS(g_dicePick, ("window.gsPick && window.gsPick(" + a_json + ")").c_str());
			}
		}
		if (!g_dicePickShown) {
			g_ui->ShowView(g_dicePick, true);
			if (g_ui->RequestUIMode(g_dicePick, ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {
				g_ui->ShowView(g_dicePick, false);
				logger::warn("dice: the clickable panel could not take the cursor - keys only");
				{ casino::dice::PickClosed(); casino::liars::PickClosed(); casino::shell::PickClosed(); }
				return;
			}
			g_dicePickShown = true;
			g_dicePickAskedAt = Now();
		}
	}
	// ---- 0.1.34b: the buttons on the table (BarStyle=1). The games give their table once (BarFrame); Bar() keeps the 3D
	// buttons in step with the bar's buttons (one model per move, in a row at your edge of the table, facing you)
	bool TableStyle() { return g_tf.set && Setting("BarStyle", 0.0f) > 0.5f; }   // 0.1.35c: picture buttons on the screen by default
	std::uint32_t BtnBase(const std::string& a_id, const std::string& a_label, bool a_allIn)
	{
		if (a_id == "fold") return L::kBase_BTN_Fold;
		if (a_id == "call") return a_label.rfind("Check", 0) == 0 && a_label.find('/') == std::string::npos ? L::kBase_BTN_Check : L::kBase_BTN_Call;
		if (a_id == "raise") return a_allIn ? L::kBase_BTN_AllIn : L::kBase_BTN_Raise;
		if (a_id == "look") return L::kBase_BTN_Look;
		if (a_id == "leave") return L::kBase_BTN_Leave;
		if (a_id == "deal" || a_id == "buyin") return L::kBase_BTN_Deal;
		if (a_id == "hit") return L::kBase_BTN_Hit;
		if (a_id == "stand") return L::kBase_BTN_Stand;
		if (a_id == "double") return L::kBase_BTN_Double;
		if (a_id == "roll") return L::kBase_BTN_Roll;
		if (a_id == "throw") return a_label.rfind("Stand", 0) == 0 ? L::kBase_BTN_Keep : L::kBase_BTN_Throw;
		return L::kBase_BTN_Next;   // next, again, newtourney
	}
	bool IsButtonBase(RE::FormID a_full)
	{
		static const std::uint32_t kAll[]{ L::kBase_BTN_Fold, L::kBase_BTN_Check, L::kBase_BTN_Call, L::kBase_BTN_Raise, L::kBase_BTN_AllIn, L::kBase_BTN_Look,
			L::kBase_BTN_Deal, L::kBase_BTN_Hit, L::kBase_BTN_Stand, L::kBase_BTN_Double, L::kBase_BTN_Roll, L::kBase_BTN_Throw, L::kBase_BTN_Keep,
			L::kBase_BTN_Next, L::kBase_BTN_Leave, L::kBase_RAISEBOARD };
		for (const auto b : kAll) if (Full(b) == a_full) return true;
		return false;
	}
	void DeleteRef(RE::ObjectRefHandle& a_h)
	{
		if (auto* r = a_h.get().get()) { r->Disable(); r->SetDelete(true); }
		a_h = {};
	}
	// a button / the slate where it should be (the 3D is loaded a frame or two after it is placed: set again then)
	void PlaceRef(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, float a_yaw)
	{
		if (!a_ref) return;
		a_ref->data.location = a_pos;
		a_ref->data.angle = { 0.0f, 0.0f, a_yaw };
		auto* root = a_ref->Get3D();
		if (!root) return;
		const auto& w = root->world.translate;
		if (std::fabs(w.x - a_pos.x) + std::fabs(w.y - a_pos.y) + std::fabs(w.z - a_pos.z) < 0.2f) return;
		a_ref->Update3DPosition(true);
		if (std::fabs(root->world.translate.x - a_pos.x) + std::fabs(root->world.translate.y - a_pos.y) + std::fabs(root->world.translate.z - a_pos.z) > 0.2f) {
			const float c = std::cos(a_yaw), s = std::sin(a_yaw);
			root->local.translate = a_pos;
			auto& m = root->local.rotate.entry;
			m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
			m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
			m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
			Refresh(root);
		}
	}
	RE::ObjectRefHandle SpawnAt(std::uint32_t a_local, const RE::NiPoint3& a_pos, float a_yaw)
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		auto* form = dh ? casino::FastForm(a_local, L::kPlugin) : nullptr;
		auto* base = form && form->IsBoundObject() ? static_cast<RE::TESBoundObject*>(form) : nullptr;
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!base || !player) { logger::warn("bar: no button model {:06X} (update GoldenSeptim.esp)", a_local); return {}; }
		auto ref = player->PlaceObjectAtMe(base, false);
		if (!ref) return {};
		PlaceRef(ref.get(), a_pos, a_yaw);
		return ref->GetHandle();
	}
	// 0.1.34c: the games' other things to look at and press (ids as the bar's items: "die:<n>", "look:<k>")
	void BarTargets(std::vector<std::pair<std::string, RE::NiPoint3>> a_targets) { g_barTargets = std::move(a_targets); }
	void TableButtonsClear()
	{
		g_barTargets.clear();
		g_barGaze.clear();
		for (auto& b : g_tb) DeleteRef(b.ref);
		g_tb.clear();
		DeleteRef(g_tboard);
		g_tf = {};
		g_barFocus.clear();
		g_barSpots.clear();
		g_barStyleSent = false;
	}
	// buttons left on a table by a save made while you played (or a crash): gone when you sit down again
	void ClearLeftoverButtons()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		if (!cell) return;
		std::vector<RE::TESObjectREFR*> old;
		cell->ForEachReference([&old](RE::TESObjectREFR* a_ref) {
			if (a_ref && !a_ref->IsDeleted() && a_ref->GetBaseObject() && IsButtonBase(a_ref->GetBaseObject()->GetFormID())) old.push_back(a_ref);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		for (auto* r : old) { r->Disable(); r->SetDelete(true); }
		if (!old.empty()) logger::info("bar: {} old table buttons removed", old.size());
	}
	// the games: your table (centre and top), the direction from your chair to its middle, and how far from the middle
	// (towards you) the row of buttons lies
	void BarFrame(float a_x, float a_y, float a_top, float a_awayX, float a_awayY, float a_row)
	{
		TableButtonsClear();
		ClearLeftoverButtons();
		const float len = std::sqrt(a_awayX * a_awayX + a_awayY * a_awayY);
		if (len < 0.001f) return;
		g_tf.set = true;
		g_tf.c = { a_x, a_y, a_top };
		g_tf.away = { a_awayX / len, a_awayY / len };
		g_tf.right = { g_tf.away.y, -g_tf.away.x };
		g_tf.row = a_row;
		g_tf.yaw = std::atan2(g_tf.away.x, g_tf.away.y);   // the model's +Y away from you: its picture reads from your chair
	}
	// the bar's JSON (our own, from the games): each button's id, words, on, and the raise's max / start amount
	struct JBtn { std::string id, t; bool on = false; int max = 0, val = 0; bool raise = false; };
	std::string JStr(const std::string& a_s, std::size_t a_at)   // the JSON string starting at a_at (a quote)
	{
		std::string out;
		for (std::size_t i = a_at + 1; i < a_s.size(); ++i) {
			if (a_s[i] == '\\' && i + 1 < a_s.size()) { out += a_s[++i]; continue; }
			if (a_s[i] == '"') break;
			out += a_s[i];
		}
		return out;
	}
	int JInt(const std::string& a_obj, const char* a_key)
	{
		const auto k = a_obj.find(std::string("\"") + a_key + "\":");
		return k == std::string::npos ? 0 : std::atoi(a_obj.c_str() + k + std::strlen(a_key) + 3);
	}
	std::vector<JBtn> ParseButtons(const std::string& a_json)
	{
		std::vector<JBtn> out;
		const auto at = a_json.find("\"buttons\":[");
		if (at == std::string::npos) return out;
		std::size_t i = at + 11;
		while (i < a_json.size() && a_json[i] != ']') {
			if (a_json[i] != '{') { ++i; continue; }
			int depth = 0;
			bool str = false;
			std::size_t j = i;
			for (; j < a_json.size(); ++j) {
				const char ch = a_json[j];
				if (str) { if (ch == '\\') ++j; else if (ch == '"') str = false; continue; }
				if (ch == '"') str = true;
				else if (ch == '{') ++depth;
				else if (ch == '}' && --depth == 0) break;
			}
			const std::string obj = a_json.substr(i, j - i + 1);
			JBtn b;
			if (const auto k = obj.find("\"id\":"); k != std::string::npos) b.id = JStr(obj, k + 5);
			if (const auto k = obj.find("\"t\":"); k != std::string::npos) b.t = JStr(obj, k + 4);
			b.on = obj.find("\"on\":true") != std::string::npos;
			if (obj.find("\"raise\":{") != std::string::npos) { b.raise = true; b.max = JInt(obj, "max"); b.val = JInt(obj, "val"); }
			if (!b.id.empty()) out.push_back(std::move(b));
			i = j + 1;
		}
		return out;
	}
	RE::NiPoint3 SlotPos(int a_k, int a_n)
	{
		const float o = (float(a_k) - float(a_n - 1) * 0.5f) * 10.5f;   // 9 wide, 1.5 apart
		return { g_tf.c.x - g_tf.away.x * g_tf.row + g_tf.right.x * o, g_tf.c.y - g_tf.away.y * g_tf.row + g_tf.right.y * o, g_tf.c.z + 0.02f };
	}
	void BarSync()
	{
		if (!TableStyle() || g_barJson.empty()) return;
		const auto list = ParseButtons(g_barJson);
		std::vector<TBtn> next;
		bool              board = false;
		RE::NiPoint3      boardAt{};
		for (int k = 0; k < int(list.size()); ++k) {
			const auto& j = list[k];
			if (j.raise) {
				g_barRaiseMax = j.max;
				if (g_barAmt <= 0) g_barAmt = j.val;
			}
			const bool          allIn = j.raise && g_barAmt >= j.max && j.max > 0;
			const std::uint32_t base = BtnBase(j.id, j.t, allIn);
			const RE::NiPoint3  pos = SlotPos(k, int(list.size()));
			TBtn                b;
			for (auto& o : g_tb)
				if (o.id == j.id && o.base == base && o.ref.get().get()) { b = o; o.ref = {}; break; }
			if (!b.ref.get().get()) { b.id = j.id; b.base = base; b.ref = SpawnAt(base, pos, g_tf.yaw); b.cap = 0.0f; }
			b.on = j.on;
			b.pos = pos;
			next.push_back(b);
			if (j.raise && j.on) { board = true; boardAt = { pos.x + g_tf.away.x * 10.0f, pos.y + g_tf.away.y * 10.0f, pos.z }; }
		}
		for (auto& o : g_tb) DeleteRef(o.ref);   // the ones not wanted any more (or with another picture now)
		g_tb = std::move(next);
		if (board && !g_tboard.get().get()) g_tboard = SpawnAt(L::kBase_RAISEBOARD, boardAt, g_tf.yaw + 3.14159265f);   // the slate faces you
		else if (!board) DeleteRef(g_tboard);
		g_tboardPos = boardAt;
	}
	// a point on the table -> the screen (0..1, y down); false when it is behind the camera
	bool ToScreen(const RE::NiPoint3& a_p, float& a_x, float& a_y)
	{
		auto* cam = RE::Main::WorldRootCamera();
		if (!cam) return false;
		const auto&               rt = cam->GetRuntimeData();   // (CommonLibSSE-NG: worldToCam here; the port is not in it)
		const RE::NiRect<float>   port{ 0.0f, 1.0f, 1.0f, 0.0f };   // the whole screen: left, right, top, bottom -> 0..1
		float                     z = 0.0f;
		if (!RE::NiCamera::WorldPtToScreenPt3(rt.worldToCam, port, a_p, a_x, a_y, z, 1e-5f) || z < 0.0f) return false;
		a_y = 1.0f - a_y;
		return true;
	}
	// every frame: the buttons stay in place, their caps go up (chosen) / down (off, pressed), and the page gets where
	// they are on the screen (the words, the click areas)
	void BarTick()
	{
		if (!g_ui || !g_bar || !g_barReady || !g_barShown) return;
		if (g_barRetake && !casino::house::RulesOpen()) {   // 0.1.39: the rules book is closed - the bar again, with the cursor
			g_barRetake = false;
			if (!g_barJson.empty()) { const std::string j = g_barJson; g_barJson.clear(); g_barMouse = false; Bar(j, g_barLastTurn, g_barTurnNo); }
		}
		if (!TableStyle()) {
			if (g_barStyleSent) { g_ui->InvokeJS(g_bar, "window.gsBarStyle && window.gsBarStyle('bar')"); g_barStyleSent = false; }
			return;
		}
		if (!g_barStyleSent) { g_ui->InvokeJS(g_bar, "window.gsBarStyle && window.gsBarStyle('table')"); g_barStyleSent = true; g_barSpots.clear(); }
		const double now = Now();
		std::string  spots;
		for (auto& b : g_tb) {
			auto* r = b.ref.get().get();
			if (!r) continue;
			PlaceRef(r, b.pos, g_tf.yaw);
			const float want = (b.id == g_barPressed && now < g_barPressedUntil) ? -0.35f : !b.on ? -0.25f : b.id == g_barFocus ? 0.45f : 0.0f;
			if (std::fabs(want - b.cap) > 0.01f) {
				b.cap += std::clamp(want - b.cap, -0.12f, 0.12f);   // a few frames to move
				if (auto* cap = Node(r, "Cap")) { cap->local.translate.z = 1.5f + b.cap; Refresh(cap); }
			}
			float x = 0, y = 0, xr = 0, yr = 0;
			if (!ToScreen({ b.pos.x, b.pos.y, b.pos.z + 2.0f }, x, y)) continue;
			if (!ToScreen({ b.pos.x + g_tf.right.x * 4.5f, b.pos.y + g_tf.right.y * 4.5f, b.pos.z + 2.0f }, xr, yr)) continue;
			spots += std::format("{}{{\"id\":\"{}\",\"x\":{:.4f},\"y\":{:.4f},\"r\":{:.4f}}}", spots.empty() ? "" : ",", b.id, x, y, std::hypot(xr - x, (yr - y) * 9.0f / 16.0f));
		}
		// 0.1.34c (his wish: no cursor, no camera lock): what you look at - the button / die / card nearest the middle of the
		// screen, within its size - is chosen; E or a left click presses it
		{
			std::string best;
			float       bestD = 1e9f;
			auto        consider = [&best, &bestD](const std::string& a_id, float a_x, float a_y, float a_r) {
				const float dx = a_x - 0.5f, dy = (a_y - 0.5f) * 9.0f / 16.0f, d = std::sqrt(dx * dx + dy * dy);
				if (d <= (std::max)(a_r * 1.3f, 0.02f) && d < bestD) { bestD = d; best = a_id; }
			};
			for (auto& b : g_tb) {
				if (!b.on) continue;
				float x = 0, y = 0, xr = 0, yr = 0;
				if (ToScreen({ b.pos.x, b.pos.y, b.pos.z + 2.0f }, x, y) && ToScreen({ b.pos.x + g_tf.right.x * 4.5f, b.pos.y + g_tf.right.y * 4.5f, b.pos.z + 2.0f }, xr, yr))
					consider(b.id, x, y, std::hypot(xr - x, (yr - y) * 9.0f / 16.0f));
			}
			for (auto& [id, p] : g_barTargets) {
				float x = 0, y = 0, xr = 0, yr = 0;
				const float k = id.rfind("die:", 0) == 0 ? 2.5f : 1.0f;   // 0.1.35b: dice are small and far - aim wider
				if (ToScreen(p, x, y) && ToScreen({ p.x + g_tf.right.x * 2.2f, p.y + g_tf.right.y * 2.2f, p.z }, xr, yr))
					consider(id, x, y, k * std::hypot(xr - x, (yr - y) * 9.0f / 16.0f));
			}
			if (best != g_barGaze) {
				g_barGaze = best;
				g_ui->InvokeJS(g_bar, std::format("window.gsBarGaze && window.gsBarGaze('{}')", best).c_str());
			}
		}
		std::string board = "null";
		if (auto* r = g_tboard.get().get()) {
			PlaceRef(r, g_tboardPos, g_tf.yaw + 3.14159265f);
			float x = 0, y = 0;
			if (ToScreen({ g_tboardPos.x, g_tboardPos.y, g_tboardPos.z + 4.0f }, x, y)) board = std::format("{{\"x\":{:.4f},\"y\":{:.4f}}}", x, y);
		}
		const std::string json = "{\"btns\":[" + spots + "],\"board\":" + board + "}";
		if (json != g_barSpots) { g_barSpots = json; g_ui->InvokeJS(g_bar, ("window.gsBarSpots && window.gsBarSpots(" + json + ")").c_str()); }
	}

	// ---- 0.1.34: the action bar. a_turn: you can act now (the cursor comes); a_turnNo: changes with every new turn
	bool BarOn() { return g_ui && g_bar && g_barReady && g_barShown; }
	bool BarWheel() { return BarOn() && (g_barRaiseOn || g_barDiceOn); }
	bool BarAvailable() { return g_ui && g_bar && g_barReady; }
	bool BarMouse() { return BarOn() && g_barMouse; }   // 0.1.40
	void BarMode(bool a_mouse)
	{
		if (!g_ui || !g_bar) return;
		if (a_mouse && !g_barMouse) {
			if (g_ui->RequestUIMode(g_bar, ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { logger::warn("bar: could not take the cursor - keys"); g_barLostTurn = g_barTurnNo; return; }
			g_barMouse = true;
			g_barAskedAt = Now();
			g_ui->InvokeJS(g_bar, "window.gsBarMode && window.gsBarMode('mouse')");
		} else if (!a_mouse && g_barMouse) {
			g_barMouse = false;
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == g_mod) { g_barReleasing = true; g_ui->ReleaseUIMode(g_mod); }
			g_ui->InvokeJS(g_bar, "window.gsBarMode && window.gsBarMode('keys')");
		}
	}
	void Bar(const std::string& a_json_in, bool a_turn, int a_turnNo)
	{
		if (!g_ui || !g_bar) return;
		// 1.02 (the gamepad): no keyboard keys under the buttons while the pad is in use (the D-pad chooses, A presses)
		static const std::regex kKeyLabel(R"re("k":"[^"]*")re");
		const std::string a_json = casino::PadInUse() ? std::regex_replace(a_json_in, kKeyLabel, R"("k":"")") : a_json_in;
		g_barRaiseOn = a_turn && a_json.find("\"raise\":{") != std::string::npos;
		g_barDiceOn = a_turn && a_json.find("\"id\":\"die:") != std::string::npos;
		if (a_json != g_barJson) {
			g_barJson = a_json;
			if (g_barReady) {
				g_ui->InvokeJS(g_bar, ("window.gsKeys && window.gsKeys(" + casino::house::KeysJson() + ")").c_str());   // 0.1.36c: his keys
				g_ui->InvokeJS(g_bar, ("window.gsBar && window.gsBar(" + a_json + ")").c_str());
			}
		}
		if (!g_barShown) { g_ui->ShowView(g_bar, true); g_barShown = true; }
		if (a_turnNo != g_barRaiseTurn) { g_barRaiseTurn = a_turnNo; g_barAmt = 0; }   // a new turn: the raise starts at the DLL's amount
		g_barTurnNo = a_turnNo;
		g_barLastTurn = a_turn;
		BarSync();
		// the cursor: on your turn (unless K chose the keys, or a menu took it this turn); gone when the turn is over
		// 1.02: not while the pad is in use (its buttons play the bar: the D-pad chooses, A presses)
		const bool want = a_turn && !g_barKeysOnly && g_barLostTurn != a_turnNo && (Setting("BarMouse", 1.0f) > 0.5f || g_barMouseAsked) && g_barReady && !RE::UI::GetSingleton()->GameIsPaused() &&
		                  !casino::PadInUse();
		if (want != g_barMouse) {
			if (want && g_ui->IsUIModeActive && g_ui->IsUIModeActive() && (!g_ui->GetUIModeOwner || g_ui->GetUIModeOwner() != g_mod)) return;   // another page has it
			if (want && Now() - g_barAskedAt < 0.8) return;
			BarMode(want);
		}
	}
	void BarHide()
	{
		g_barRaiseOn = false;
		g_barDiceOn = false;
		TableButtonsClear();
		g_barKeysOnly = false;
		g_barMouseAsked = false;
		g_barLostTurn = -2;
		g_barJson.clear();
		if (!g_ui || !g_bar) return;
		BarMode(false);
		if (!g_barShown) return;
		g_ui->InvokeJS(g_bar, "window.gsBarHide && window.gsBarHide()");
		g_ui->ShowView(g_bar, false);
		g_barShown = false;
	}
	// keys from seats.cpp while the cursor is not ours: "left", "right", "up", "down", "use"
	void BarKey(const char* a_key)
	{
		if (!BarOn()) return;
		g_ui->InvokeJS(g_bar, std::format("window.gsBarKey && window.gsBarKey('{}')", a_key).c_str());
	}
	// K: mouse <-> keys (for this visit to the table)
	void BarToggle()
	{
		if (!BarOn()) return;
		if (g_barMouse) { g_barKeysOnly = true; g_barMouseAsked = false; BarMode(false); ShowHud(std::format("Keys: {} / {} and E (or the keys shown). {}: the mouse again.", casino::house::Name("left"), casino::house::Name("right"), casino::house::Name("toggle"))); }
		else { g_barKeysOnly = false; g_barMouseAsked = true; g_barLostTurn = -2; g_barAskedAt = 0; }   // the next Bar() call takes the cursor (on your turn)
	}
	// up from the chair (the games end when seats.cpp sees you stand)
	// 0.1.39b: movement off while you sit at a game table (not the bar stools; not during a contest, which has its own lock).
	// A movement key asks (the Leave button turns to "Sure?", a line on the HUD); a second one within TableMoveAskSeconds
	// gets you up. ini TableMoveAsk (1 on / 0: moving gets you up at once, as before)
	// 1.07 (a VR player: "I sat down and the next trigger press stood me up"): in VR there is no input hook, so the
	// trigger (the game's Activate) reached the game too and got you up from the chair. In VR, while you sit at a game
	// table, the game's Activate is off with the movement; the trigger still plays (the casino sees it: deal, roll, the
	// focused button). To leave in VR: the Leave button, the left stick twice, or hold the trigger (VRLeaveHold seconds),
	// twice. VRTableActivateOff=0: as before. Flat (SE / AE): nothing changes.
	bool VrActivateLock() { return REL::Module::IsVR() && Setting("VRTableActivateOff", 1.0f) > 0.5f; }
	std::atomic<bool> g_tableActivateOff = false;
	void TableMoveFree()
	{
		if (g_tableActivateOff.exchange(false))
			if (auto* cm = RE::ControlMap::GetSingleton()) {
				cm->ToggleControls(RE::ControlMap::UEFlag::kActivate, true, false);
				logger::info("vr: the trigger is the game's Activate again");
			}
		if (!g_tableMoveLock.exchange(false)) return;
		if (auto* cm = RE::ControlMap::GetSingleton()) cm->ToggleControls(RE::ControlMap::UEFlag::kMovement, true, false);
		logger::info("table: movement on again");
	}
	void TableMoveAsk() { if (g_tableMoveLock) g_tableMovePressed = true; }   // 1.07: VR - the trigger held asks, as a movement key
	void TableMoveTick()
	{
		static double askUntil = 0;
		auto*         p = RE::PlayerCharacter::GetSingleton();
		const int     t = casino::seats::PlayerTable();
		// 1.04 (a player with CINEMACAM: stuck controls after leaving a table): the chair takes a moment to let you go - no
		// new lock in that time (it went off, on, off and on again within 0.2 s)
		const bool    standing = Now() - g_tableStandingAt < 5.0;
		// 1.07 (VR log: the lock went off 0.02 s after it came on): in VR the chair can be "not yet" for a moment while
		// you sit down - there the seat (seats.cpp, which waits a moment before it says you stood up) is enough
		const bool    onChair = p && (p->GetOccupiedFurniture().get().get() || (REL::Module::IsVR() && t >= 0));
		const bool    want = p && t >= 0 && onChair && L::kTables[t].kind != "bar" && !g_contestOn && !g_locked &&
		                  !g_fightHold && !standing && Setting("TableMoveAsk", 1.0f) > 0.5f;
		if (!want) {
			TableMoveFree();
			g_tableMovePressed = false;
			askUntil = 0;
			// 1.04 (his test: "after L twice I stand on the chair and cannot move - only E sits me down again"): movement was
			// given back BEFORE the get-up, and the chair puts back the state it found (movement off) when it lets you go.
			// For a few seconds after you stand up: up from the chair but movement still off (and nothing of ours wants it
			// off) -> on again.
			if (p && !p->GetOccupiedFurniture().get().get() && Now() - g_tableStandingAt < 8.0 && !g_contestOn && !g_locked && !g_fightHold) {
				auto* cm = RE::ControlMap::GetSingleton();
				auto* ui = RE::UI::GetSingleton();
				if (cm && !cm->IsMovementControlsEnabled()) {
					cm->ToggleControls(RE::ControlMap::UEFlag::kMovement, true, false);
					logger::info("table: the chair left your movement off as you got up - on again");
				}
				// 1.07d (his test: the cursor guard above changed nothing): the stuck state is in the game's ControlMap, not in
				// Magelight's bookkeeping - after the get-up look and the menu keys are still off with no menu open. The same
				// net as for movement: up from the chair, the game not paused, look or menus off -> on again, whatever holds them.
				if (cm && ui && !ui->GameIsPaused() && (!cm->IsLookingControlsEnabled() || !cm->IsMenuControlsEnabled())) {
					const bool look = cm->IsLookingControlsEnabled(), menu = cm->IsMenuControlsEnabled();
					if (!look) cm->ToggleControls(RE::ControlMap::UEFlag::kLooking, true, false);
					if (!menu) cm->ToggleControls(RE::ControlMap::UEFlag::kMenu, true, false);
					logger::info("table: look {} / menu {} were off as you got up - on again (ui mode active={} owner={})",
					             look, menu, g_ui && g_ui->IsUIModeActive ? g_ui->IsUIModeActive() : false, g_ui && g_ui->GetUIModeOwner ? g_ui->GetUIModeOwner() : 0);
				}
			}
			return;
		}
		if (!g_tableMoveLock.exchange(true)) {
			if (auto* cm = RE::ControlMap::GetSingleton()) cm->ToggleControls(RE::ControlMap::UEFlag::kMovement, false, false);
			logger::info("table {}: movement off while you sit (a movement key asks first)", t);
		}
		if (VrActivateLock() && !g_tableActivateOff.exchange(true)) {   // 1.07: VR only
			if (auto* cm = RE::ControlMap::GetSingleton()) cm->ToggleControls(RE::ControlMap::UEFlag::kActivate, false, false);
			logger::info("vr: table {}: the trigger plays here and does not get you up (hold it, twice, to leave)", t);
			static bool told = false;
			if (!told) { told = true; Hud("VR: the trigger plays. To leave: the Leave button, the left stick twice, or hold the trigger twice."); }
		}
		if (!g_tableMovePressed.exchange(false)) return;
		if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::Console::MENU_NAME)) return;
		const double now = Now();
		if (now < askUntil) {
			askUntil = 0;
			logger::info("table {}: you stand up (a movement key twice)", t);
			StandUp();
			return;
		}
		askUntil = now + Setting("TableMoveAskSeconds", 4.0f);
		const bool playing = g_pre.table < 0 && (TableGameOn() || casino::poker::Active());
		Hud(playing ? std::format("Leave the table? A game is on - your bet stays with the house. Move again (or {}) to leave.", casino::house::Name("leave"))
		            : std::format("Leave the table? Move again (or {}) to leave.", casino::house::Name("leave")));
		if (BarOn()) g_ui->InvokeJS(g_bar, "window.gsBarAsk && window.gsBarAsk('leave')");
	}
	void StandUp()
	{
		TableMoveFree();   // 0.1.39b: movement back on first (the way up from the chair)
		g_tableStandingAt = Now();   // 1.04
		if (auto* p = RE::PlayerCharacter::GetSingleton(); p && p->GetOccupiedFurniture().get().get()) p->NotifyAnimationGraph("IdleFurnitureExit");
	}
	void BarMsg(const std::string& a_msg)
	{
		if (a_msg == "keys") { if (REL::Module::IsVR()) { ShowHud("VR: the buttons stay - there are no keys in VR."); return; } if (g_barMouse) BarToggle(); return; }   // 1.07: VR guard
		if (a_msg == "mouse") { if (!g_barMouse) BarToggle(); return; }
		if (a_msg.rfind("focus:", 0) == 0) { g_barFocus = a_msg.substr(6); return; }   // 0.1.34b: the table buttons
		if (a_msg.rfind("amt:", 0) == 0) { g_barAmt = std::atoi(a_msg.c_str() + 4); BarSync(); }
		if (a_msg.rfind("press:", 0) == 0) {
			logger::info("bar: {}", a_msg);   // 0.1.35c: what the page sent (his test: nothing seemed to work at Hold'em)
			std::string id = a_msg.substr(6);
			if (const auto c = id.find(':'); c != std::string::npos && id.rfind("raise", 0) == 0) id = "raise";
			g_barPressed = id;
			g_barPressedUntil = Now() + 0.22;
		}
		if (a_msg == "press:rules") return;   // 0.1.41 (his test: "remove the rules button fully"): gone from the bar
		if (g_pre.table >= 0) { PreGameMsg(a_msg); return; }         // 0.1.39: Play / Leave before a game starts
		if (casino::poker::Active()) casino::poker::OnBar(a_msg);
		else if (casino::bj::Active()) casino::bj::OnBar(a_msg);
		else if (casino::dice::Active()) casino::dice::OnBar(a_msg);
	}
	// 0.1.22: the Hold'em page (only while you sit at a Hold'em table - holdem.cpp calls it only then)
	void PokerUi(const std::string& a_json)
	{
		if (!g_ui || !g_pokerUi) return;
		g_pokerUiPending = a_json;
		if (g_pokerUiReady) g_ui->InvokeJS(g_pokerUi, ("window.cdh && window.cdh.state(" + a_json + ")").c_str());
		if (!g_pokerUiShown) { g_ui->ShowView(g_pokerUi, true); g_pokerUiShown = true; }
	}
	void PokerUiHide()
	{
		g_pokerUiPending.clear();
		if (!g_ui || !g_pokerUi || !g_pokerUiShown) return;
		g_ui->InvokeJS(g_pokerUi, "window.cdh && window.cdh.state({\"mode\":\"none\"})");
		g_ui->ShowView(g_pokerUi, false);
		g_pokerUiShown = false;
	}
	bool FightHudVisible() { return g_fightHudShown; }   // 0.1.36b: the announcer's banners go below the fight bar
	void FightHudHide()
	{
		if (!g_ui || !g_fightHud || !g_fightHudShown) return;
		g_ui->ShowView(g_fightHud, false);
		g_fightHudShown = false;
	}
	void PlayDiceSound(const std::string& a_request) { PlayDiceFile(a_request); }
	void DicePanel(const std::string& a_json) { ShowDicePanel(a_json); }
	void DicePanelHide() { HideDicePanel(); }
	float IniSetting(const char* a_key, float a_default) { return Setting(a_key, a_default); }
	// 0.1.27b (his test: no sweetrolls, the slid mug vanished): a placed prop is moved the way the dice are (dice.cpp Put,
	// proven in game) - position and angle in the reference, keyframed once, the 3D made to follow, and if it does not,
	// the root node set by hand. SetPosition alone moved the reference but not its 3D. Returns false: no 3D yet.
	bool PutRef(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, const RE::NiPoint3& a_ang, bool& a_keyed)
	{
		if (!a_ref) return false;
		a_ref->data.location = a_pos;
		a_ref->data.angle = a_ang;
		auto* root = a_ref->Get3D();
		if (!root) return false;
		if (!a_keyed) { a_keyed = true; a_ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true); }
		a_ref->Update3DPosition(true);
		const auto& w = root->world.translate;
		if (std::fabs(w.x - a_pos.x) + std::fabs(w.y - a_pos.y) + std::fabs(w.z - a_pos.z) > 0.5f) {   // the 3D did not follow
			const float c = std::cos(a_ang.z), s = std::sin(a_ang.z);
			root->local.translate = a_pos;
			auto& m = root->local.rotate.entry;
			m[0][0] = c;  m[0][1] = s; m[0][2] = 0;
			m[1][0] = -s; m[1][1] = c; m[1][2] = 0;
			m[2][0] = 0;  m[2][1] = 0; m[2][2] = 1;
			RE::NiUpdateData ud{};
			root->Update(ud);
		}
		return true;
	}
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local)
	{
		if (Setting("Sounds", 1.0f) < 0.5f) return;
		auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(Full(a_local));
		auto* audio = RE::BSAudioManager::GetSingleton();
		// 0.1.42 (his test: "sounds don't play in the games"): say in the log when one can't play (once per sound)
		static std::set<std::uint32_t> warned;
		static std::mutex               warnLock;
		std::lock_guard                 lk(warnLock);
		if (!form || !audio) { if (warned.insert(a_local).second) logger::warn("sound: {:06X} is not a sound in the plugin", a_local); return; }
		RE::BSSoundHandle handle;
		audio->GetSoundHandle(handle, form);
		if (!handle.IsValid()) { if (warned.insert(a_local).second) logger::warn("sound: {:06X} gave no sound handle (its file missing?)", a_local); return; }
		if (Setting("LogSounds", 0.0f) > 0.5f) logger::info("sound: {:06X} plays", a_local);
		handle.SetPosition(a_at);
		handle.SetVolume(std::clamp(Setting("SoundVolume", 1.0f), 0.0f, 1.0f));
		handle.Play();
	}
}

extern "C" DLLEXPORT bool SKSEPlugin_Load(const SKSE::LoadInterface* a_skse)
{
	REL::Module::reset();
	SKSE::Init(a_skse);
	spdlog::flush_on(spdlog::level::info);   // 0.1.13: the log is written at once (it was only written when the game quit)
	logger::info("The Golden Septim {} loading", kVersion);
	// 0.1.43 (his wish: the game must at least start in VR): the player's Update slot (0x7D) is an SE / AE number - in
	// Skyrim VR the table may differ, so VR gets no hook: a small timer thread asks for the casino's tick ~60 times a
	// second instead (on the game thread, never while the game is paused, only once a game is loaded)
	if (!REL::Module::IsVR()) {
		REL::Relocation<std::uintptr_t> vtPlayer{ RE::VTABLE_PlayerCharacter[0] };
		PlayerHook::func = vtPlayer.write_vfunc(0x7D, PlayerHook::thunk);
	} else {
		logger::info("Skyrim VR: no player hook - the casino ticks from a timer");
		std::thread([]() {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(16));
				if (!g_vrTicks.load() || g_tickQueued.exchange(true)) continue;
				auto* tasks = SKSE::GetTaskInterface();
				if (!tasks) { g_tickQueued = false; continue; }
				tasks->AddTask([]() {
					g_tickQueued = false;
					auto* ui = RE::UI::GetSingleton();
					auto* pc = RE::PlayerCharacter::GetSingleton();
					if (!ui || ui->GameIsPaused() || !pc || !pc->Is3DLoaded()) return;
					Tick();
				});
			}
		}).detach();
	}
	if (auto* ser = SKSE::GetSerializationInterface()) {
		ser->SetUniqueID(kSaveID);
		ser->SetSaveCallback(OnGameSaved);
		ser->SetLoadCallback(OnGameLoaded);
		ser->SetRevertCallback(OnGameReverted);
	}
	auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener("SKSE", OnMessage)) {
		logger::critical("Could not register for SKSE messages");
		return false;
	}
	return true;
}
