// The Golden Septim: the Shooting Hall (0.1.25). See range.h.
//
// How an arrow is scored: every arrow you shoot during a contest is followed frame by frame (its reference moves).
//   - the two fixed targets (vanilla ArcheryTarget01, leaning back): when the arrow stops (stuck), its point is turned
//     into the target's frame - sideways and height from the face's centre (games/archery.h Score)
//   - the moving target (his model, no collision: arrows fly through it): where the arrow crosses the plane of its face,
//     against where the target IS at that moment (the DLL slides its model); a hit arrow is taken away
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "range.h"
#include "members.h"
#include "spots.h"
#include "extras.h"
#include "games/archery.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	void  PlacePlayer(float a_x, float a_y, float a_z, float a_heading);   // 0.1.31 (main.cpp)
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);   // main.cpp (1.02: the gamepad on a page)
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
	RE::TESObjectREFR* MovingTargetRef();
	bool PutRef(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, const RE::NiPoint3& a_ang, bool& a_keyed);   // main.cpp (0.1.27b)
}

namespace casino::range
{
	namespace
	{
		namespace L = casino::layout;
		namespace ML = MAGELIGHT_API;
		constexpr float kPi = 3.14159265f;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		casino::Rng g_rng;
		float RandF(float a, float b) { return a + (b - a) * float(g_rng.unit()); }
		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }
		bool InHall()
		{
			auto* p = Player();
			auto* cell = p ? p->GetParentCell() : nullptr;
			const char* id = cell ? cell->GetFormEditorID() : nullptr;
			return id && std::string_view(id) == "CasinoShootingHall";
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

		// ---------------------------------------------------------------- the contests
		enum class Kind { None, Archery, Moving, Throw };
		const char* KindKey(Kind k) { return k == Kind::Archery ? "archery" : k == Kind::Moving ? "moving" : k == Kind::Throw ? "throw" : ""; }
		const char* KindName(Kind k) { return k == Kind::Archery ? "Archery" : k == Kind::Moving ? "Moving Target" : k == Kind::Throw ? "Knife Throwing" : ""; }
		int EntryOf(Kind k)
		{
			if (k == Kind::Archery) return int(casino::IniSetting("RangeArcheryEntry", 25.0f));
			if (k == Kind::Moving) return int(casino::IniSetting("RangeMovingEntry", 50.0f));
			return int(casino::IniSetting("RangeThrowEntry", 25.0f));
		}
		// the house's marksmen (made-up names, no lore people): skill 0..100
		constexpr int         kRivals = 8;
		constexpr const char* kRivalName[kRivals] = { "Hilde Longshot", "Varo Quickeye", "Tsaren the Patient", "Ulfar Steady-Hand",
			"Mira Fletcher", "Oskar Two-Feathers", "Lucan Vell", "Sela Brightwind" };
		constexpr int kRivalSkill[kRivals] = { 85, 60, 70, 50, 75, 40, 55, 65 };

		constexpr RE::FormID kLongBow = 0x0003B562, kIronArrow = 0x0001397D, kUnarmed = 0x000001F4;
		constexpr RE::FormID kIronDagger = 0x0001397E;   // 0.1.27: lent for the knife contest (in your hand while you throw)
		constexpr int        kShots = 5;

		struct Contest
		{
			Kind                          kind = Kind::None;
			int                           entry = 0;
			std::vector<int>              mine;          // your scores so far (one per arrow / knife)
			int                           fired = 0;     // arrows released / knives thrown
			std::vector<int>              rivals;        // kRivalName indices (their skill)
			std::vector<std::string>      names;         // 0.1.30e: a guest at the shooting line shoots under his own name
			std::vector<std::vector<int>> rivalShots;
			bool                          lent = false;  // the bow and the arrows were lent
			RE::FormID                    prevRight = 0; // your right-hand weapon before (put back after)
			double                        finishAt = 0;  // the last score is in: the result a moment later
			double                        nextThrowAt = 0;
			double                        throwT0 = 0;   // 0.1.27b: the marker's sweep started here (Now())
			double                        throwAsked = 0;
			RE::NiPoint2                  lastHit{ -1.0f, -1.0f };   // 0.1.38: the last knife on the page's target (0..1, -1 = none)   // 0.1.38: your attack asked the page where its marker is (the page's answer throws)
		};
		Contest     g_c;
		std::string g_last;        // the last result (the Range Master's page)
		double      g_hudHideAt = 0;

		struct Arrow
		{
			RE::ObjectRefHandle h;
			RE::NiPoint3        last{};
			double              seen = 0, movedAt = 0;
		};
		std::vector<Arrow>      g_arrows;
		std::vector<RE::FormID> g_known;   // your arrows already seen (each counts once; those there before the contest too)
		int                     g_base = 0;    // how many of g_known were there before the contest
		int                     g_skip = 0;    // shots from behind the line: their arrows are seen but not scored
		struct Stuck { RE::ObjectRefHandle h; RE::NiPoint3 at{}, ang{}; bool keyed = false, settled = false; };
		std::vector<Stuck>      g_daggers;

		bool Active() { return g_c.kind != Kind::None; }
		std::string RivalName(std::size_t a_i)   // 0.1.30e
		{
			if (a_i < g_c.names.size() && !g_c.names[a_i].empty()) return g_c.names[a_i];
			return a_i < g_c.rivals.size() ? std::string(kRivalName[g_c.rivals[a_i]]) : std::string("A marksman");
		}
		bool BowContest() { return g_c.kind == Kind::Archery || g_c.kind == Kind::Moving; }
		bool LentWeapon() { return Active() && g_c.lent; }   // 0.1.27: a bow or the knife: the no-weapons rule lets it be drawn

		// ---------------------------------------------------------------- the pages (Magelight UI)
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_page = 0, g_hud = 0, g_throw = 0;
		bool                     g_pageReady = false, g_hudReady = false, g_throwReady = false;
		bool                     g_pageOpen = false, g_hudShown = false, g_throwShown = false, g_throwReleasing = false;
		std::string              g_hudJson, g_throwJson;

		std::string PagePath(const wchar_t* a_file)
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / a_file).u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
		ML::ViewId MakeView(const char* a_name, const wchar_t* a_file, ML::Layer a_layer, bool a_clickThrough)
		{
			const std::string page = PagePath(a_file);
			ML::ViewDesc      vd{};
			vd.size = sizeof(vd);
			vd.name = a_name;
			vd.htmlPath = page.c_str();
			vd.fullscreen = true;
			vd.clickThrough = a_clickThrough;
			vd.startVisible = false;
			vd.layer = a_layer;
			ML::ViewId id = 0;
			if (casino::CreateView(casino::UiMod(), &vd, &id) != ML::Result::Ok || !id) {
				logger::error("range: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
				return 0;
			}
			logger::info("Magelight UI: range page {}", page);
			return id;
		}
		void Invoke(ML::ViewId a_view, const char* a_fn, const std::string& a_json)
		{
			if (g_ui && a_view) g_ui->InvokeJS(a_view, std::format("window.{0} && window.{0}({1})", a_fn, a_json).c_str());
		}

		std::string PageJson()
		{
			std::string list;
			for (const Kind k : { Kind::Archery, Kind::Moving, Kind::Throw })
				list += std::format(R"({}{{"k":"{}","n":"{}","entry":{},"ok":{},"best":{}}})", list.empty() ? "" : ",", KindKey(k), KindName(k), EntryOf(k),
					casino::members::CanPlay(EntryOf(k), false) ? "true" : "false", casino::members::Stat(std::format("best_range_{}", KindKey(k)).c_str()));   // 0.1.42
			const int pot = EntryOf(Kind::Archery) * (1 + int(casino::IniSetting("RangeRivals", 2.0f)));
			return std::format(R"({{"gold":{},"busy":{},"member":{},"max":{},"rivals":{},"cut":{},"list":[{}],"last":"{}","pot":{}}})",
				casino::Gold(), Active() ? "true" : "false", casino::members::Level() > 0 ? "true" : "false", casino::members::MaxBet(),
				int(casino::IniSetting("RangeRivals", 2.0f)), int(casino::IniSetting("RangeHouseCut", 0.1f) * 100.0f + 0.5f), list, Esc(g_last), pot);
		}
		void ClosePage()
		{
			if (!g_ui || !g_page || !g_pageOpen) return;
			g_pageOpen = false;
			if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_ui->ShowView(g_page, false);
		}

		std::string HudJson(const std::string& a_msg, bool a_final)
		{
			auto list = [](const std::vector<int>& a_s) {
				std::string o;
				for (const int v : a_s) o += std::format("{}{}", o.empty() ? "" : ",", v);
				return o;
			};
			std::string rivals;
			for (std::size_t i = 0; i < g_c.rivals.size(); ++i)
				rivals += std::format(R"({}{{"n":"{}","s":[{}]}})", i ? "," : "", Esc(RivalName(i)), a_final && i < g_c.rivalShots.size() ? list(g_c.rivalShots[i]) : "");
			return std::format(R"({{"title":"{}","shots":{},"mine":[{}],"rivals":[{}],"msg":"{}","final":{}}})", KindName(g_c.kind), kShots, list(g_c.mine), rivals,
				Esc(a_msg), a_final ? "true" : "false");
		}
		void Hud(const std::string& a_msg, bool a_final = false)
		{
			g_hudJson = HudJson(a_msg, a_final);
			if (!g_ui || !g_hud) return;
			if (g_hudReady) Invoke(g_hud, "gsRange", g_hudJson);
			if (!g_hudShown) { g_ui->ShowView(g_hud, true); g_hudShown = true; }
			g_hudHideAt = 0;
		}
		void HudHide()
		{
			if (g_ui && g_hud && g_hudShown) g_ui->ShowView(g_hud, false);
			g_hudShown = false;
		}

		void ThrowPanel(bool a_show, const std::string& a_json = {})
		{
			if (!g_ui || !g_throw) return;
			// 0.1.27b (his test: drawing the dagger closed the cursor panel - E and clicks did nothing): the bar is a HUD
			// now (no cursor); you throw with your attack (left click) - ActionSink, kWeaponSwing
			if (!a_show) {
				if (!g_throwShown) return;
				g_throwShown = false;
				g_ui->ShowView(g_throw, false);
				return;
			}
			g_throwJson = a_json;
			if (g_throwReady) Invoke(g_throw, "gsThrow", a_json);
			if (!g_throwShown) { g_ui->ShowView(g_throw, true); g_throwShown = true; }
		}

		// ---------------------------------------------------------------- the lent bow
		void LendBow()
		{
			auto* p = Player();
			auto* bow = RE::TESForm::LookupByID<RE::TESBoundObject>(kLongBow);
			auto* arrows = RE::TESForm::LookupByID<RE::TESBoundObject>(kIronArrow);
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!p || !bow || !arrows || !eq) { logger::warn("range: no Long Bow / Iron Arrows - bring your own"); return; }
			auto* held = p->GetEquippedObject(false);
			g_c.prevRight = held && held->IsWeapon() && held->GetFormID() != kUnarmed ? held->GetFormID() : 0;
			p->AddObjectToContainer(bow, nullptr, 1, nullptr);
			p->AddObjectToContainer(arrows, nullptr, kShots, nullptr);
			eq->EquipObject(p, bow, nullptr, 1, nullptr, true, false, true, false);
			eq->EquipObject(p, arrows, nullptr, kShots, nullptr, true, false, true, false);
			g_c.lent = true;
		}
		// 0.1.27 (his test: "no dagger in hand, no target"): the knife contest lends an iron dagger, drawn in your right
		// hand, and puts you on the throwing mark facing the board (RangeThrowX/Y: 320 in front of it)
		const L::Poi* NearestPoi(std::string_view a_kind, float a_x);   // (below)
		void LendDagger()
		{
			auto* p = Player();
			auto* dagger = RE::TESForm::LookupByID<RE::TESBoundObject>(kIronDagger);
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!p) return;
			const auto* board = NearestPoi("target_throwing", 640.0f);
			const float bx = board ? board->x : 640.0f, by = board ? board->y : 1131.0f;
			// 0.1.33 (his test: "very easy and very close - throw from outside"): from the shooting line behind the counter
			// (RangeThrowY, default the line's 455), the board is further down the range now (plugin 0.1.33)
			(void)by;
			(void)bx;   // 0.1.43: the mark as it was tested (640, 455)
			p->SetPosition({ casino::IniSetting("RangeThrowX", 640.0f), casino::IniSetting("RangeThrowY", 455.0f), 0.0f }, true);
			p->SetHeading(0.0f);   // north: the board
			if (!dagger || !eq) return;
			auto* held = p->GetEquippedObject(false);
			g_c.prevRight = held && held->IsWeapon() && held->GetFormID() != kUnarmed ? held->GetFormID() : 0;
			p->AddObjectToContainer(dagger, nullptr, 1, nullptr);
			eq->EquipObject(p, dagger, nullptr, 1, nullptr, true, false, true, false);
			g_c.lent = true;
			p->DrawWeaponMagicHands(true);
		}
		void TakeBowBack()
		{
			if (!g_c.lent) return;
			g_c.lent = false;
			auto* p = Player();
			if (p && g_c.kind == Kind::Throw) {   // 0.1.27: the knife, not the bow
				if (auto* dagger = RE::TESForm::LookupByID<RE::TESBoundObject>(kIronDagger)) {
					p->DrawWeaponMagicHands(false);
					p->RemoveItem(dagger, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
				}
				if (g_c.prevRight)
					if (auto* old = RE::TESForm::LookupByID(g_c.prevRight); old && old->IsBoundObject())
						if (auto* eq = RE::ActorEquipManager::GetSingleton()) {
							auto*      obj = static_cast<RE::TESBoundObject*>(old);
							const auto inv = p->GetInventoryCounts();
							if (const auto it = inv.find(obj); it != inv.end() && it->second > 0) eq->EquipObject(p, obj, nullptr, 1, nullptr, true, false, true, false);
						}
				return;
			}
			auto* bow = RE::TESForm::LookupByID<RE::TESBoundObject>(kLongBow);
			auto* arrows = RE::TESForm::LookupByID<RE::TESBoundObject>(kIronArrow);
			if (!p) return;
			if (bow) p->RemoveItem(bow, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			if (arrows) {   // the arrows not shot (never more than were lent: your own iron arrows stay yours)
				const int left = (std::max)(0, kShots - g_c.fired);
				const auto inv = p->GetInventoryCounts();
				const auto it = inv.find(arrows);
				const int have = it != inv.end() ? it->second : 0;
				if ((std::min)(left, have) > 0) p->RemoveItem(arrows, (std::min)(left, have), RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			}
			if (g_c.prevRight)
				if (auto* old = RE::TESForm::LookupByID(g_c.prevRight); old && old->IsBoundObject())
					if (auto* eq = RE::ActorEquipManager::GetSingleton()) {
						auto*      obj = static_cast<RE::TESBoundObject*>(old);
						const auto inv = p->GetInventoryCounts();
						if (const auto it = inv.find(obj); it != inv.end() && it->second > 0) eq->EquipObject(p, obj, nullptr, 1, nullptr, true, false, true, false);
					}
		}

		// ---------------------------------------------------------------- the result
		int RivalShot(int a_rival)
		{
			int skill = kRivalSkill[a_rival];
			if (g_c.kind == Kind::Moving) skill -= 25;    // a moving target is harder for them too
			if (g_c.kind == Kind::Throw) {
				// 0.1.39 (his test: "you get 9-10, the NPCs do badly"): the knives of a rival - the same throw as yours: he stops
				// the line a little off (RangeRivalAim at skill 0, less with skill), the same RangeThrowHard and wobble
				const double u1 = (std::max)(1e-9, g_rng.unit()), u2 = g_rng.unit();
				const double g = std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307 * u2);
				const float  sd = (std::max)(0.01f, casino::IniSetting("RangeRivalAim", 0.07f) - 0.0005f * float(std::clamp(skill, 0, 100)));
				const float  hard = std::clamp(casino::IniSetting("RangeThrowHard", 3.0f), 0.5f, 5.0f);
				const float  dx = float(g) * sd * 2.0f * hard;
				const float  wob = std::clamp(casino::IniSetting("RangeThrowWobble", 0.25f), 0.0f, 1.0f) * (1.0f - float(std::clamp(skill, 0, 100)) / 140.0f);
				const float  dy = float(g_rng.unit() * 2.0 - 1.0) * wob;
				return casino::archery::ScoreFromOffset(std::sqrt(dx * dx + dy * dy));
			}
			return casino::archery::NpcArrow(std::clamp(skill, 5, 100), g_rng);
		}
		void Finish()
		{
			g_c.rivalShots.clear();
			int best = -1, mine = 0;
			for (const int v : g_c.mine) mine += v;
			std::vector<int> totals;
			for (const int r : g_c.rivals) {
				std::vector<int> s;
				int              t = 0;
				for (int k = 0; k < kShots; ++k) { s.push_back(RivalShot(r)); t += s.back(); }
				g_c.rivalShots.push_back(s);
				totals.push_back(t);
				best = (std::max)(best, t);
			}
			const int   players = 1 + int(g_c.rivals.size());
			const int   pot = int(std::lround(g_c.entry * players * (1.0 - std::clamp(casino::IniSetting("RangeHouseCut", 0.1f), 0.0f, 0.9f))));
			std::string msg;
			if (mine > best) {
				casino::AddGold(pot);
				casino::members::AddWon(pot, "the Shooting Hall");   // 0.1.30e
				casino::members::Note("contest_wins");   // 0.1.35: the ledger
				msg = std::format("You win with {} points! The pot: {} gold.", mine, pot);
				casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, L::kBase_VOICE_RANGE_WIN, 1.0f);   // 0.1.37
				casino::extras::WonContest("Shooting Hall contest");   // 0.1.36b: a cup, the Gazette
			} else if (mine == best) {
				int tied = 1;
				for (const int t : totals) if (t == best) ++tied;
				const int share = pot / tied;
				casino::AddGold(share);
				casino::members::AddWon(share, "the Shooting Hall");
				msg = std::format("A tie at {} points: your share is {} gold.", mine, share);
			} else {
				std::size_t who = 0;
				for (std::size_t i = 0; i < totals.size(); ++i) if (totals[i] == best) { who = i; break; }
				msg = std::format("{} wins with {} points. You: {}.", RivalName(who), best, mine);
				casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, L::kBase_VOICE_RANGE_LOSE, 1.0f);   // 0.1.37
			}
			{   // 0.1.42 (his pick): your personal best in this contest (saved)
				const std::string key = std::format("best_range_{}", KindKey(g_c.kind));
				if (mine > 0 && casino::members::Best(key.c_str(), mine)) {
					msg += " A new personal best!";
					casino::extras::BigCall("New record!", std::format("{} - {} points", KindName(g_c.kind), mine));
				} else msg += std::format(" Your best: {}.", casino::members::Stat(key.c_str()));
			}
			Hud(msg, true);
			casino::ShowHud(msg);
			logger::info("range: {} over - you {} points, best rival {}", KindName(g_c.kind), mine, best);
			g_last = std::format("{}: {}", KindName(g_c.kind), msg);
			TakeBowBack();
			ThrowPanel(false);
			g_c = Contest{};
			g_arrows.clear();
			g_hudHideAt = Now() + casino::IniSetting("RangeHudSeconds", 10.0f);
		}
		void AddScore(int a_score, const RE::NiPoint3& a_at)
		{
			if (int(g_c.mine.size()) >= kShots) return;
			g_c.mine.push_back(a_score);
			if (a_score >= 10) casino::PlaySoundAt(a_at, L::kBase_SND_TARGET_BULLSEYE);
			else if (a_score > 0) casino::PlaySoundAt(a_at, L::kBase_SND_TARGET_HIT);
			const std::string line = a_score >= 10 ? "Bullseye! 10" : a_score > 0 ? std::format("{} points", a_score) : std::string("Miss");
			Hud(std::format("{} ({} of {})", line, g_c.mine.size(), kShots));
			// 0.1.37: the Range Master calls your shots (not every one); the last: "Time is up!"
			if (int(g_c.mine.size()) >= kShots) casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, L::kBase_VOICE_RANGE_TIME, 1.5f);
			else casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, a_score >= 10 ? L::kBase_VOICE_RANGE_BULLSEYE : a_score > 0 ? L::kBase_VOICE_RANGE_HIT : L::kBase_VOICE_RANGE_MISS, 0.0f, a_score >= 10 ? 1.0f : 0.4f);
			if (int(g_c.mine.size()) >= kShots) g_c.finishAt = Now() + 1.5;
		}

		// ---------------------------------------------------------------- arrows
		const L::Poi* NearestPoi(std::string_view a_kind, float a_x)
		{
			const L::Poi* best = nullptr;
			for (const auto& p : L::kPoi)
				if (p.kind == a_kind && (!best || std::fabs(p.x - a_x) < std::fabs(best->x - a_x))) best = &p;
			return best;
		}
		// 0.1.33b (his test: "one big target far away; you aim once and then shoot the same spot - an easy win"): ONE
		// archery target (GS_ArcheryTarget, x2) the DLL moves to a new spot after every arrow (and at the start), within
		// RangeArchX0..X1 / RangeArchY0..Y1; the arrows in it go when it moves
		RE::ObjectRefHandle              g_arch;
		bool                             g_archKeyed = false;
		double                           g_archMoveAt = 0;
		std::vector<RE::ObjectRefHandle> g_archArrows;
		RE::TESObjectREFR* ArchTarget()
		{
			if (auto r = g_arch.get(); r && r->GetParentCell() && r->GetParentCell() == (Player() ? Player()->GetParentCell() : nullptr)) return r.get();
			g_arch = {};
			g_archKeyed = false;
			auto* p = Player();
			auto* cell = p ? p->GetParentCell() : nullptr;
			const RE::FormID want = Full(L::kBase_ARCHTARGET);
			if (!cell || !want) return nullptr;
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				if (a_ref && a_ref->GetBaseObject() && a_ref->GetBaseObject()->GetFormID() == want) { g_arch = a_ref->GetHandle(); return RE::BSContainer::ForEachResult::kStop; }
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return g_arch.get().get();
		}
		void MoveArchTarget()
		{
			auto* t = ArchTarget();
			if (!t) return;
			for (auto& h : g_archArrows) if (auto r = h.get()) r->Disable();
			g_archArrows.clear();
			const RE::NiPoint3 to{ RandF(casino::IniSetting("RangeArchX0", 120.0f), casino::IniSetting("RangeArchX1", 330.0f)),
				RandF(casino::IniSetting("RangeArchY0", 2250.0f), casino::IniSetting("RangeArchY1", 2750.0f)), t->GetPosition().z };
			casino::PutRef(t, to, t->data.angle, g_archKeyed);
		}
		int ScoreFixed(const RE::NiPoint3& a_at)
		{
			RE::NiPoint3 c{};
			if (auto* tg = ArchTarget()) c = tg->GetPosition();
			else if (const auto* poi = NearestPoi("target_archery", a_at.x)) c = { poi->x, poi->y, 0.0f };
			else return 0;
			if (std::fabs(a_at.y - c.y) > casino::IniSetting("RangeTargetDepth", 100.0f)) return 0;
			casino::archery::Target t{ c.x, c.y, c.z, kPi, casino::IniSetting("RangeFaceRadius", 90.0f), casino::IniSetting("RangeCentreHeight", 130.0f) };   // (0.1.33b: x2)
			return casino::archery::Score(t, a_at.x, a_at.y, a_at.z);
		}
		// the moving target: the face's plane (y), its middle now (x from the model, z) and radius (his model: 30)
		bool MovingFace(float& a_x, float& a_y, float& a_z)
		{
			auto* t = casino::MovingTargetRef();
			if (!t) return false;
			auto* root = t->Get3D();
			const auto p = t->GetPosition();
			a_x = root ? root->world.translate.x : p.x;
			a_y = p.y - casino::IniSetting("RangeMovingFaceY", 15.0f);
			a_z = p.z + casino::IniSetting("RangeMovingCentre", 60.0f);
			return true;
		}
		void TrackArrows()
		{
			auto* p = Player();
			auto* cell = p ? p->GetParentCell() : nullptr;
			if (!cell) return;
			const double now = Now();
			// new arrows of yours (as many as you released)
			if (int(g_known.size()) - g_base < g_c.fired)
				cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
					if (!a_ref || a_ref->GetFormType() != RE::FormType::ProjectileArrow) return RE::BSContainer::ForEachResult::kContinue;
					if (std::find(g_known.begin(), g_known.end(), a_ref->GetFormID()) != g_known.end()) return RE::BSContainer::ForEachResult::kContinue;
					auto* proj = static_cast<RE::Projectile*>(a_ref);
					if (proj->GetProjectileRuntimeData().shooter.get().get() != p) return RE::BSContainer::ForEachResult::kContinue;
					g_known.push_back(a_ref->GetFormID());
					if (g_skip > 0) --g_skip;   // (the arrow of a shot from behind the line)
					else g_arrows.push_back({ a_ref->GetHandle(), a_ref->GetPosition(), now, now });
					return int(g_known.size()) - g_base < g_c.fired ? RE::BSContainer::ForEachResult::kContinue : RE::BSContainer::ForEachResult::kStop;
				});
			for (std::size_t i = 0; i < g_arrows.size();) {
				auto& a = g_arrows[i];
				auto  ref = a.h.get();
				bool  done = false;
				if (!ref) { AddScore(0, a.last); done = true; }
				else {
					const auto pos = ref->GetPosition();
					if (g_c.kind == Kind::Moving) {
						float fx = 0, fy = 0, fz = 0;
						if (MovingFace(fx, fy, fz) && a.last.y < fy && pos.y >= fy) {   // it crossed the face's plane
							const float t = (fy - a.last.y) / (std::max)(0.001f, pos.y - a.last.y);
							const float hx = a.last.x + (pos.x - a.last.x) * t, hz = a.last.z + (pos.z - a.last.z) * t;
							const float off = std::hypot(hx - fx, hz - fz), r = casino::IniSetting("RangeMovingRadius", 30.0f);
							const int   score = off > r ? 0 : (std::max)(1, 10 - int(off / (r / 10.0f)));
							if (score > 0) ref->Disable();   // (the target "takes" it - his model has no collision to stop it)
							AddScore(score, { fx, fy, fz });
							done = true;
						}
					} else {
						const float moved = std::hypot(pos.x - a.last.x, pos.y - a.last.y, pos.z - a.last.z);
						if (moved > 0.5f) a.movedAt = now;
						else if (now - a.seen > 0.15 && now - a.movedAt > 0.1) {   // it stopped: stuck somewhere
							AddScore(ScoreFixed(pos), pos);
							g_archArrows.push_back(ref->GetHandle());   // 0.1.33b: the target moves a moment later, the arrow goes with it
							g_archMoveAt = now + casino::IniSetting("RangeArchMoveSeconds", 1.2f);
							done = true;
						}
					}
					a.last = pos;
				}
				if (!done && now - a.seen > casino::IniSetting("RangeArrowSeconds", 4.0f)) { AddScore(0, a.last); done = true; }
				if (done) g_arrows.erase(g_arrows.begin() + std::ptrdiff_t(i));
				else ++i;
			}
		}

		// ---------------------------------------------------------------- knives
		void ClearDaggers()
		{
			for (auto& d : g_daggers)
				if (auto r = d.h.get()) { r->Disable(); r->SetDelete(true); }
			g_daggers.clear();
		}
		void FreezeDaggers()
		{
			for (auto& d : g_daggers) {
				if (d.settled) continue;
				auto r = d.h.get();
				if (!r) { d.settled = true; continue; }
				d.settled = casino::PutRef(r.get(), d.at, d.ang, d.keyed);   // (keyframed: the dagger mesh is a dynamic body)
			}
		}
		// 0.1.27b: the marker sweeps 0..1..0 (one way in 1.6 s at speed 1), timed here; the page draws the same sweep
		float ThrowPeriod() { return 1.6f / (std::max)(0.2f, casino::IniSetting("RangeThrowSpeed", 1.6f)); }   // 0.1.39: faster (was 1)
		float MarkerPos()
		{
			const double per = ThrowPeriod(), x = std::fmod(Now() - g_c.throwT0, 2.0 * per) / per;
			return float(x <= 1.0 ? x : 2.0 - x);
		}
		void ThrowJson(const std::string& a_last)
		{
			std::string s;
			for (const int v : g_c.mine) s += std::format("{}{}", s.empty() ? "" : ",", v);
			const bool armed = int(g_c.mine.size()) < kShots && Now() >= g_c.nextThrowAt;
			if (armed && g_throwJson.find("\"armed\":true") == std::string::npos)   // a new knife: the sweep starts somewhere else
				g_c.throwT0 = Now() - RandF(0.0f, 2.0f * ThrowPeriod());
			ThrowPanel(true, std::format(R"({{"n":{},"of":{},"scores":[{}],"last":"{}","speed":{:.2f},"armed":{},"off":{:.0f},"hit":[{:.4f},{:.4f}]}})", (std::min)(kShots, int(g_c.mine.size()) + 1), kShots, s,
				Esc(a_last), casino::IniSetting("RangeThrowSpeed", 1.6f), armed ? "true" : "false", (Now() - g_c.throwT0) * 1000.0, g_c.lastHit.x, g_c.lastHit.y));
			g_c.lastHit = { -1.0f, -1.0f };
		}
		void Throw(float a_marker)
		{
			g_c.throwAsked = 0;
			if (g_c.kind != Kind::Throw || int(g_c.mine.size()) >= kShots || Now() < g_c.nextThrowAt) return;
			auto* p = Player();
			const int   skill = p && p->AsActorValueOwner() ? int(p->AsActorValueOwner()->GetActorValue(RE::ActorValue::kOneHanded)) : 20;
			// 0.1.38 (his note: a miss gave 10, the middle 7): the knife lands ON the sight line where you stopped it - across
			// by the marker (RangeThrowHard widens it: 1.4 = the edge of the sweep is 1.4 radii out), up / down by a small
			// wobble that shrinks with One-handed (RangeThrowWobble 0.14 at skill 0). The page draws the hole at that spot.
			const float hard = std::clamp(casino::IniSetting("RangeThrowHard", 3.0f), 0.5f, 5.0f);   // 0.1.39: harder (was 1.4)
			const float dx = (std::clamp(a_marker, 0.0f, 1.0f) - 0.5f) * 2.0f * hard;
			const float wob = std::clamp(casino::IniSetting("RangeThrowWobble", 0.25f), 0.0f, 1.0f) * (1.0f - float(std::clamp(skill, 0, 100)) / 140.0f);
			const float dy = float(g_rng.unit() * 2.0 - 1.0) * wob;
			const float off = std::sqrt(dx * dx + dy * dy);
			const int   score = casino::archery::ScoreFromOffset(off);
			g_c.lastHit = { 0.5f + dx * 0.5f, 0.5f - dy * 0.5f };
			++g_c.fired;
			const auto* board = NearestPoi("target_throwing", 640.0f);
			const float R = board ? board->w * 0.5f : 40.0f;
			RE::NiPoint3 face = board ? RE::NiPoint3{ board->x, board->y, board->z } : RE::NiPoint3{ 640.0f, 1131.0f, 71.0f };
			if (off <= 1.0f && p) {   // a dagger sticks where it landed (blade along +y into the board, the tip 5 deep)
				const float a = std::atan2(dy, dx), r = off * R;   // 0.1.38: where the page shows it
				const RE::NiPoint3 at{ face.x + r * std::cos(a), face.y - casino::IniSetting("RangeKnifeBack", 16.8f), face.z + r * std::sin(a) };
				if (auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(Full(L::kBase_STUCKDAGGER))) {
					if (auto ref = p->PlaceObjectAtMe(base, false)) {
						const RE::NiPoint3 ang{ RandF(-0.15f, 0.15f) + casino::IniSetting("RangeKnifeRotX", 0.0f) * kPi / 180.0f,
							casino::IniSetting("RangeKnifeRotY", 0.0f) * kPi / 180.0f, RandF(-0.12f, 0.12f) + casino::IniSetting("RangeKnifeRotZ", 0.0f) * kPi / 180.0f };
						ref->data.location = at;   // 0.1.27b: FreezeDaggers puts it (as the dice are put)
						ref->data.angle = ang;
						g_daggers.push_back({ ref->GetHandle(), at, ang, false, false });
					}
				}
			}
			AddScore(score, face);
			g_c.nextThrowAt = Now() + 0.9;
			const std::string line = score >= 10 ? "Bullseye!" : score > 0 ? std::format("{} points", score) : std::string("Missed the board");
			ThrowJson(line);   // 0.1.38: the last knife's hole is shown too (the panel goes when the contest ends)
		}

		// ---------------------------------------------------------------- start
		void Start(Kind a_kind)
		{
			ClosePage();
			if (Active()) { casino::ShowHud("A contest is on already."); return; }
			if (!InHall()) return;
			const int entry = EntryOf(a_kind);
			if (!casino::members::CanPlay(entry, true)) return;
			if (!casino::TakeGold(entry)) { casino::ShowHud(std::format("The entry is {} gold.", entry)); return; }
			casino::members::AddWagered(entry);   // 0.1.30
			ClearDaggers();
			g_c = Contest{};
			g_c.kind = a_kind;
			g_c.entry = entry;
			std::vector<int> pool;
			for (int i = 0; i < kRivals; ++i) pool.push_back(i);
			std::shuffle(pool.begin(), pool.end(), g_rng.engine());
			// 0.1.30e (his wish: NPCs nearby join): the guests standing at the shooting line shoot too (under their names,
			// with a house marksman's skill); made-up marksmen only fill up to RangeRivals
			const auto line = casino::spots::AtSpots("range");
			const int  real = (std::min)(int(line.size()), 3);
			pool.resize(std::clamp((std::max)(int(casino::IniSetting("RangeRivals", 2.0f)), real), 1, 3));
			g_c.rivals = pool;
			for (int i = 0; i < real; ++i) g_c.names.push_back(line[i]->GetDisplayFullName());
			g_arrows.clear();
			g_known.clear();
			g_skip = 0;
			if (auto* cell = Player() ? Player()->GetParentCell() : nullptr)   // the arrows already in the hall are not yours to count
				cell->ForEachReference([](RE::TESObjectREFR* a_ref) {
					if (a_ref && a_ref->GetFormType() == RE::FormType::ProjectileArrow) g_known.push_back(a_ref->GetFormID());
					return RE::BSContainer::ForEachResult::kContinue;
				});
			g_base = int(g_known.size());
			std::string names;
			for (std::size_t r = 0; r < g_c.rivals.size(); ++r) names += (names.empty() ? "" : ", ") + RivalName(r);
			logger::info("range: {} contest, entry {}, rivals {}", KindName(a_kind), entry, names);
			if (a_kind == Kind::Throw) {
				LendDagger();
				Hud(std::format("Five knives against {}. Stop the marker in the middle.", names));
				casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, L::kBase_VOICE_RANGE_START_KNIVES);   // 0.1.37
				ThrowJson("");
			} else {
				// 0.1.31 (his wish): you are put on the shooting line, facing the targets (RangeShootX/Y)
				const auto* mark = NearestPoi("shooting_line", 416.0f);
				(void)mark;   // 0.1.43: the line as it was tested (416, 455) - the ini no longer sets it
				casino::PlacePlayer(casino::IniSetting("RangeShootX", 416.0f), casino::IniSetting("RangeShootY", 455.0f), 0.0f, 0.0f);
				LendBow();
				if (a_kind == Kind::Archery) MoveArchTarget();   // 0.1.33b: it starts somewhere new
				Hud(std::format("Five arrows against {}. Shoot from the line{}.", names, a_kind == Kind::Moving ? " at the moving target"
					: " at the big round target at the far end - it moves after every arrow"));
				casino::ShowHud("The Range Master lends you a bow and five arrows for the contest.");
				casino::voice::StaffBase(L::kBase_NPC_RANGEMASTER, a_kind == Kind::Moving ? L::kBase_VOICE_RANGE_START_MOVING : L::kBase_VOICE_RANGE_START_BOW);   // 0.1.37
			}
		}

		void OnMessage(const std::string& a_msg)
		{
			if (a_msg == "close") { ClosePage(); return; }
			if (a_msg.rfind("play;", 0) == 0) {
				const std::string k = a_msg.substr(5);
				Start(k == "archery" ? Kind::Archery : k == "moving" ? Kind::Moving : Kind::Throw);
			}
		}
		// 0.1.38 (his note: the score did not match the marker): the page's marker is what you see - your attack asks the page
		// where it is now and its answer throws; no answer in 0.35 s (the page not ready) = the game's own clock
		void AskThrow()
		{
			if (g_c.throwAsked > 0) return;
			if (g_ui && g_throw && g_throwReady && g_throwShown) {
				g_c.throwAsked = Now();
				g_ui->InvokeJS(g_throw, "window.gsThrowStop && window.gsThrowStop()");
			} else Throw(MarkerPos());
		}
		void OnThrowMessage(const std::string& a_msg)
		{
			if (a_msg.rfind("stop;", 0) == 0) { if (g_c.throwAsked > 0) Throw(std::strtof(a_msg.c_str() + 5, nullptr)); }
			else if (a_msg == "close" && g_c.kind == Kind::Throw) {
				ThrowPanel(false);
				while (int(g_c.mine.size()) < kShots) g_c.mine.push_back(0);
				casino::ShowHud("You walked away: the knives left count as misses.");
				Finish();
			}
		}

		// ---------------------------------------------------------------- the bow release (SKSE action events)
		class ActionSink final : public RE::BSTEventSink<SKSE::ActionEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ActionEvent* a_event, RE::BSTEventSource<SKSE::ActionEvent>*) override
			{
				if (!a_event || !a_event->actor || a_event->actor != Player()) return RE::BSEventNotifyControl::kContinue;
				if (a_event->type.get() == SKSE::ActionEvent::Type::kWeaponSwing) {   // 0.1.27b: the knife contest - your swing throws
					if (auto* tasks = SKSE::GetTaskInterface())
						tasks->AddTask([]() {
							if (g_c.kind == Kind::Throw && int(g_c.mine.size()) < kShots && Now() >= g_c.nextThrowAt) AskThrow();
						});
					return RE::BSEventNotifyControl::kContinue;
				}
				if (a_event->type.get() != SKSE::ActionEvent::Type::kBowRelease) return RE::BSEventNotifyControl::kContinue;
				const float y = a_event->actor->GetPosition().y;
				if (auto* tasks = SKSE::GetTaskInterface())
					tasks->AddTask([y]() {
						if (!BowContest() || g_c.fired >= kShots) return;
						++g_c.fired;
						if (y > casino::IniSetting("RangeLineY", 640.0f)) {   // not from the line: it does not count
							++g_skip;                                           // (its arrow is not scored)
							casino::ShowHud("Shoot from the line - that one does not count.");
							AddScore(0, Player()->GetPosition());
						}
					});
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	// -------------------------------------------------------------------- main.cpp
	bool ThrowContest() { return g_c.kind == Kind::Throw && int(g_c.mine.size()) < kShots; }
	void ThrowKey()   // 0.1.32 (his wish: E shoots as well)
	{
		if (g_c.kind == Kind::Throw && int(g_c.mine.size()) < kShots && Now() >= g_c.nextThrowAt) AskThrow();
	}
	void Init()
	{
		static ActionSink sink;
		if (auto* src = SKSE::GetActionEventSource()) src->AddEventSink(&sink);
		else logger::warn("range: no action events - arrows cannot be counted");
	}
	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		g_page = MakeView("range", L"range.html", ML::Layer::Popup, false);
		casino::PadPage(g_page, true);   // 1.02: the gamepad (a cursor)
		g_hud = MakeView("rangehud", L"rangehud.html", ML::Layer::Hud, true);
		g_throw = MakeView("throw", L"throw.html", ML::Layer::Hud, true);   // 0.1.27b: a HUD - clicks go to the game (your attack throws)
		if (g_page)
			g_ui->RegisterJSListenerEx(g_page, "gsRangeMsg", [](ML::ViewId, const char* a_arg, void*) {
				const std::string msg = a_arg ? a_arg : "";
				casino::RunGame([msg]() { OnMessage(msg); });
			}, nullptr);
		casino::ClickSounds(g_page);   // 0.1.38: the button click sound
		if (g_throw)
			g_ui->RegisterJSListenerEx(g_throw, "gsThrowMsg", [](ML::ViewId, const char* a_arg, void*) {
				const std::string msg = a_arg ? a_arg : "";
				casino::RunGame([msg]() { OnThrowMessage(msg); });
			}, nullptr);
		casino::ClickSounds(g_throw);   // 0.1.38: the button click sound
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui) return false;
		const auto v = a_event->view;
		if (v != g_page && v != g_hud && v != g_throw) return false;
		if (a_event->type == ML::Event::ViewDomReady) {
			if (v == g_page) g_pageReady = true;
			if (v == g_hud) { g_hudReady = true; if (!g_hudJson.empty()) Invoke(g_hud, "gsRange", g_hudJson); }
			if (v == g_throw) { g_throwReady = true; if (!g_throwJson.empty()) Invoke(g_throw, "gsThrow", g_throwJson); }
		} else if (a_event->type == ML::Event::UIModeExited && v == g_throw) {
			const bool byHim = g_throwShown && !g_throwReleasing;   // Escape: he walked away from the board
			g_throwReleasing = false;
			if (byHim) {
				g_throwShown = false;
				g_ui->ShowView(g_throw, false);
				casino::RunGame([]() { OnThrowMessage("close"); });
			}
		} else if (a_event->type == ML::Event::UIModeExited && v == g_page) {
			g_pageOpen = false;
			g_ui->ShowView(g_page, false);
		} else if (a_event->type == ML::Event::ViewLoadFailed) {
			logger::error("range page did not load: {}", a_event->detail ? a_event->detail : "");
			if (v == g_page) g_page = 0;
			if (v == g_hud) g_hud = 0;
			if (v == g_throw) g_throw = 0;
		} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
			logger::warn("range page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}

	// 1.05 (his test and a player's: "the archery NPCs are inside the shooting area"): the range past the counter (y > 560)
	// is for arrows and knives only. Every 3 s while you are in the hall, a guest found out there (not your follower) is put
	// back on the shooters' side and goes on to his place from there. RangeKeepClear=0 in the ini: off.
	static void RangeClear()
	{
		static double next = 0;
		const double  now = Now();
		if (now < next) return;
		next = now + 3.0;
		if (casino::IniSetting("RangeKeepClear", 1.0f) < 0.5f || !InHall()) return;
		auto* p = Player();
		auto* cell = p ? p->GetParentCell() : nullptr;
		if (!cell) return;
		const float edge = casino::IniSetting("RangeClearY", 560.0f);
		std::vector<RE::Actor*> out;
		cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
			auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
			if (a && a != p && !a->IsDead() && !a->IsDisabled() && !a->IsPlayerTeammate() && a->GetPosition().y > edge) out.push_back(a);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		int k = 0;
		for (auto* a : out) {
			const RE::NiPoint3 to{ 220.0f + 90.0f * float(k++ % 6), 330.0f, p->GetPosition().z };
			logger::info("range: {} stood out on the range ({:.0f}, {:.0f}) - back behind the counter", a->GetDisplayFullName(), a->GetPosition().x, a->GetPosition().y);
			a->SetPosition(to, true);
			a->EvaluatePackage(true, false);
		}
	}

	void Tick()
	{
		const double now = Now();
		RangeClear();
		FreezeDaggers();
		if (!g_daggers.empty() && !InHall()) ClearDaggers();
		if (g_hudHideAt > 0 && now >= g_hudHideAt) { g_hudHideAt = 0; HudHide(); }
		if (!Active()) return;
		if (!InHall()) {   // you left in the middle: the contest ends, what is not shot counts nothing
			while (int(g_c.mine.size()) < kShots) g_c.mine.push_back(0);
			casino::ShowHud("You left the Shooting Hall: the contest is over.");
			Finish();
			return;
		}
		if (BowContest()) TrackArrows();
		if (g_archMoveAt > 0 && Now() >= g_archMoveAt) { g_archMoveAt = 0; MoveArchTarget(); }   // 0.1.33b
		if (g_c.throwAsked > 0 && now - g_c.throwAsked > 0.35) Throw(MarkerPos());   // 0.1.38: the page did not answer
		if (g_c.kind == Kind::Throw && g_throwShown && g_throwReady && int(g_c.mine.size()) < kShots && now >= g_c.nextThrowAt && g_throwJson.find("\"armed\":false") != std::string::npos)
			ThrowJson("");   // the next knife is ready
		if (g_c.finishAt > 0 && now >= g_c.finishAt) Finish();
	}

	bool IsMaster(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return false;
		if (auto* base = a_ref->GetBaseObject(); base && base->GetFormID() == Full(L::kBase_NPC_RANGEMASTER)) return true;
		if (a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
		const char* nm = a_ref->GetDisplayFullName();   // (a runtime copy of a templated NPC keeps the name)
		return nm && _stricmp(nm, "Range Master") == 0;
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!IsMaster(a_ref)) return false;
		OpenPage();
		return true;
	}
	void OpenPage()   // 0.1.31: also after her answer in the dialogue (talk.cpp)
	{
		if (!casino::members::CanPlay(1, true)) return;
		if (!g_ui || !g_page || !g_pageReady) {   // no page: an archery contest at once
			Start(Kind::Archery);
			return;
		}
		if (Active()) { casino::ShowHud(std::format("Your {} contest is on: {} of {} done.", KindName(g_c.kind), g_c.mine.size(), kShots)); return; }
		Invoke(g_page, "gsRangePage", PageJson());
		g_ui->ShowView(g_page, true);
		if (g_ui->RequestUIMode(g_page, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_page, false); return; }
		g_pageOpen = true;
	}
	bool  BowAllowed() { return LentWeapon(); }   // 0.1.27: the lent knife too
	bool  InContest() { return Active(); }       // 0.1.31: you stay in your place
	void  Leave()                                // 0.1.31: the leave key - you give up, the entry stays with the house
	{
		if (!Active()) return;
		logger::info("range: you left the {} contest", KindName(g_c.kind));
		g_last = std::format("{}: you left the contest.", KindName(g_c.kind));
		Hud("You leave the contest. The entry stays with the house.", true);
		casino::ShowHud("You leave the contest. The entry stays with the house.");
		TakeBowBack();
		ThrowPanel(false);
		g_c = Contest{};
		g_arrows.clear();
		g_hudHideAt = Now() + casino::IniSetting("RangeHudSeconds", 10.0f);
	}
	float TargetSpeed(float a_normal) { return g_c.kind == Kind::Moving ? casino::IniSetting("RangeMovingSpeed", 0.6f) : a_normal; }
	void  Reset()
	{
		g_c = Contest{};
		g_arrows.clear();
		g_known.clear();
		g_daggers.clear();   // (placed temporary references are gone after a load)
		g_hudHideAt = 0;
		HudHide();
		ThrowPanel(false);
		ClosePage();
	}
}
