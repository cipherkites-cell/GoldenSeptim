// The Golden Septim: the drinking contest (0.1.25). See drink.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "drink.h"
#include "contests.h"
#include "members.h"
#include "seats.h"
#include "extras.h"
#include "games/rng.h"
#include "crowd.h"   // 1.06: the guests laugh at a drinker under the table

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
	bool PutRef(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, const RE::NiPoint3& a_ang, bool& a_keyed);   // main.cpp (0.1.27b)
	bool SeatPlayer(std::string_view a_kind, float a_x, float a_y);   // main.cpp (0.1.31)
	float IniSetting(const char* a_key, float a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);   // main.cpp (1.02: the gamepad on a page)
	MAGELIGHT_API::ModId                UiMod();
	MAGELIGHT_API::Result               CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);   // 1.06: 4K (main.cpp)
	void RunGame(std::function<void()> a_task);
	std::uint32_t BlackoutRoom(int& a_number);   // your room for tonight (rented, or given free): its inner door (local id)
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);   // 0.1.42 (main.cpp)
}

namespace casino::drink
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
		casino::Rng g_rng;
		float Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		RE::FormID Full(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
		}
		RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }
		std::string Esc(std::string_view a_text)
		{
			std::string out;
			for (const char ch : a_text) {
				if (ch == '"' || ch == '\\') out += '\\';
				if (ch != '\n' && ch != '\r') out += ch;
			}
			return out;
		}
		void Sound(RE::FormID a_sndr, const RE::NiPoint3& a_at)
		{
			if (Ini("Sounds", 1.0f) < 0.5f) return;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle h;
			audio->GetSoundHandle(h, form);
			if (!h.IsValid()) return;
			h.SetPosition(a_at);
			h.Play();
		}
		constexpr RE::FormID kSndPlayerDrink = 0x0B6435, kSndNpcDrink = 0x09CB61;   // ITMPotionUse, NPCHumanDrink
		// the screen: a blur that grows with the drink (CGDragonBlurImod - vanilla has no "drunk" one; ini DrinkImod), and
		// the blackout: FadeToBlackImod -> FadeToBlackHoldImod -> FadeToBlackBackImod (as the vanilla scripts do it)
		constexpr RE::FormID kFadeOut = 0x0F756D, kFadeHold = 0x0F756E, kFadeBack = 0x0F756F;
		RE::TESImageSpaceModifier* Imod(RE::FormID a_id) { return RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(a_id); }
		RE::FormID BlurId() { return RE::FormID(Ini("DrinkImod", float(0x101DAC))); }

		// ---------------------------------------------------------------- the contest
		constexpr int         kNames = 8;
		constexpr const char* kName[kNames] = { "Brunhild Ale-Belly", "Torsten the Barrel", "Gerda Mead-Hall", "Sven Bottomless",
			"Old Hakon", "Mirri Two-Mugs", "Big Ulla", "Fenrik Iron-Gut" };
		constexpr float kTolerance[kNames] = { 0.06f, 0.08f, 0.04f, 0.07f, 0.02f, 0.0f, 0.05f, 0.09f };   // + to the chance to stay in

		// 0.1.30e: a rival may be a real guest sitting at the drinking table (his name, his mug at his chair)
		struct Rival { int name = 0; bool in = true; int outRound = 0; std::string real; int slot = -1; RE::ActorHandle actor; int drinks = 0; };   // 1.06: + drinks (the page's cards)
		std::string RName(const Rival& r) { return r.real.empty() ? std::string(kName[r.name]) : r.real; }
		enum class Step { None, YourDrink, Rivals, Next, Blackout1, Blackout2, Blackout3 };
		struct Contest
		{
			bool               on = false;
			int                entry = 0, pot = 0, round = 0, drunk = 0;
			int                mugs = 0;            // 1.06 (his test): mugs you drank (drunk counts how drunk you are - a hardy Nord's mug may not)
			std::vector<Rival> rivals;
			Step               step = Step::None;
			double             at = 0;              // when the next step happens
			std::string        last;                // the last line on the panel
			RE::ObjectRefHandle mine;               // your mug this round
			std::vector<RE::ObjectRefHandle> theirs; // the rivals' mugs (same order as rivals; empty handle = out)
			int                room = 0;            // blackout: the room you wake up in
			std::uint32_t      roomDoor = 0;
			std::size_t        nextRival = 0;       // 0.1.43: the rivals drink one after another
			int                leftNow = 0;         //   still in after their drink this round
			std::string        outNow;              //   under the table this round
		};
		Contest g_c;
		// 1.06 (his pick, idea 7): the new page animates what just happened - one event at a time, with a counter so it
		// never plays one twice: gulp, spill, round:N, rd:I (rival I drank), ro:I (rival I is out), win:POT, hic
		std::string g_ev;
		int         g_evN = 0;
		double  g_soberFrom = 0, g_soberUntil = 0;   // the blur fades out between these
		float   g_blur = 0, g_blurFrom = 0;           // now / when the fading began

		struct Mug { RE::ObjectRefHandle h; RE::NiPoint3 at{}, ang{}; bool keyed = false, settled = false; };
		std::vector<Mug> g_mugs;

		// ---------------------------------------------------------------- the panel (Magelight UI)
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_view = 0;
		bool                     g_ready = false, g_shown = false, g_releasing = false;
		int                      g_retries = 0;   // 0.1.27b: the cursor was busy: Show(true) again at g_retryAt
		double                   g_retryAt = 0;
		bool                     g_tidy = true;      // 0.1.27c: after a load: the table's mugs hidden
		bool                     g_swaying = false;  // 0.1.27c: the vanilla drunk sway is on
		double                   g_swayAt = 0;       // ... starts then (after the drink)
		std::string              g_json;

		void Show(bool a_show)
		{
			if (!g_ui || !g_view) return;
			if (!a_show) {
				if (!g_shown) return;
				g_shown = false;
				if (g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) { g_releasing = true; g_ui->ReleaseUIMode(casino::UiMod()); }
				g_ui->ShowView(g_view, false);
				return;
			}
			if (g_shown) return;
			g_ui->ShowView(g_view, true);
			if (g_ui->RequestUIMode(g_view, ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {   // a cursor, no pause
				g_ui->ShowView(g_view, false);
				// 0.1.27b (his test: the bartender's menu -> "Drinking Contest" showed nothing): another panel was still
				// letting the cursor go - try again in a moment (a few times)
				if (++g_retries <= 8) g_retryAt = Now() + 0.25;
				else { g_retries = 0; logger::warn("drink: the panel could not take the cursor"); }
				return;
			}
			g_retries = 0;
			g_retryAt = 0;
			g_shown = true;
		}
		// 0.1.27 (his choice): drinking is a timing game. The mug wobbles along a bar; press while it is in the steady
		// (green) middle to drink it down. The drunker you are, the narrower the green and the faster the wobble.
		// 1.06 (his test: "I can just wait till they get drunk and win"): every round has a time limit (DrinkRoundSeconds,
		// 7, shorter the drunker you are; 0 = none). When it runs out, the page says "late": you gulp it down in a rush
		float RoundLimit()
		{
			const float base = Ini("DrinkRoundSeconds", 7.0f);
			if (base <= 0.0f) return 0.0f;
			return std::clamp(base - Ini("DrinkRoundShrink", 0.4f) * float(g_c.drunk), Ini("DrinkRoundMin", 3.5f), base);
		}
		float Zone() { return std::clamp(Ini("DrinkZone", 0.36f) - Ini("DrinkZoneShrink", 0.03f) * float(g_c.drunk), Ini("DrinkZoneMin", 0.10f), 0.6f); }
		float Wobble() { return Ini("DrinkWobble", 0.8f) * (1.0f + Ini("DrinkWobbleGrow", 0.18f) * float(g_c.drunk)); }
		void Update()
		{
			std::string rivals;
			for (std::size_t i = 0; i < g_c.rivals.size(); ++i)
				rivals += std::format(R"({}{{"n":"{}","in":{},"out":{},"d":{}}})", i ? "," : "", Esc(RName(g_c.rivals[i])), g_c.rivals[i].in ? "true" : "false", g_c.rivals[i].outRound,
					g_c.rivals[i].drinks);
			g_json = std::format(R"({{"mugs":{},"limit":{:.1f},"ev":"{}","evn":{},"on":{},"entry":{},"pot":{},"round":{},"drunk":{},"max":{},"armed":{},"zone":{:.3f},"wob":{:.2f},"rivals":[{}],"last":"{}","gold":{},"ok":{},"best":{},"count":{}}})",
				g_c.mugs, RoundLimit(), Esc(g_ev), g_evN, g_c.on ? "true" : "false", int(Ini("DrinkEntry", 25.0f)), g_c.pot, g_c.round, g_c.drunk, int(Ini("DrinkPassOut", 8.0f)),
				g_c.on && g_c.step == Step::YourDrink ? "true" : "false", Zone(), Wobble(), rivals, Esc(g_c.last), casino::Gold(),
				casino::members::CanPlay(int(Ini("DrinkEntry", 25.0f)), false) ? "true" : "false",
				casino::members::Stat("best_drink"), g_c.on && g_c.round == 1 && g_c.drunk == 0 && g_c.step == Step::Next ? int(std::ceil((std::max)(0.0, g_c.at - Now()))) : 0);   // 0.1.42
			if (g_ui && g_view && g_ready) g_ui->InvokeJS(g_view, ("window.gsDrink && window.gsDrink(" + g_json + ")").c_str());
		}
		void Ev(std::string a_ev) { g_ev = std::move(a_ev); ++g_evN; }   // 1.06 (sent with the next Update)
		void Say(const std::string& a_line)
		{
			g_c.last = a_line;
			casino::ShowHud(a_line);
			Update();
		}

		// ---------------------------------------------------------------- mugs
		RE::NiPoint3 Slot(int a_i)   // 0..5: south row x 1690/1820/1950, then the north row
		{
			const auto* p = [] { for (const auto& q : L::kPoi) if (q.kind == "drink_mugs") return &q; return static_cast<const L::Poi*>(nullptr); }();
			const float cx = p ? p->x : 1820.0f, cy = p ? p->y : 2080.0f, z = p ? p->z : 64.2f;
			return { cx + (a_i % 3 - 1) * 130.0f, cy + (a_i < 3 ? -35.0f : 35.0f), z };
		}
		RE::ObjectRefHandle PlaceMug(const RE::NiPoint3& a_at)
		{
			auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(Full(L::kBase_TANKARD));
			auto* p = Player();
			if (!base || !p) return {};
			auto ref = p->PlaceObjectAtMe(base, false);
			if (!ref) return {};
			const RE::NiPoint3 ang{ 0.0f, 0.0f, float(g_rng.unit()) * 6.283f };
			ref->data.location = a_at;   // (FreezeMugs puts it exactly once its 3D is there)
			ref->data.angle = ang;
			g_mugs.push_back({ ref->GetHandle(), a_at, ang, false, false });
			return ref->GetHandle();
		}
		// 0.1.27c (his test: no mugs appeared): the six mugs are part of the long table (plugin CMUG0-5, disabled) - a
		// round enables them, a drink disables them. Nothing is placed during play any more.
		constexpr std::uint32_t kMugs[6] = { L::kBase_CMUG0, L::kBase_CMUG1, L::kBase_CMUG2, L::kBase_CMUG3, L::kBase_CMUG4, L::kBase_CMUG5 };
		RE::ObjectRefHandle MugAt(int a_slot)
		{
			auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(kMugs[std::clamp(a_slot, 0, 5)]));
			if (!r) return {};
			r->Enable(false);
			return r->GetHandle();
		}
		void RemoveMug(RE::ObjectRefHandle& a_h)
		{
			if (auto r = a_h.get()) r->Disable();
			a_h = {};
		}
		void ClearMugs()
		{
			for (const auto id : kMugs)
				if (auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(id)); r && !r->IsDisabled()) r->Disable();
			g_mugs.clear();
			g_c.mine = {};
			g_c.theirs.clear();
		}
		void FreezeMugs()
		{
			for (auto& m : g_mugs) {
				if (m.settled) continue;
				auto r = m.h.get();
				if (!r) { m.settled = true; continue; }
				m.settled = casino::PutRef(r.get(), m.at, m.ang, m.keyed);   // 0.1.27b: as the dice are put
			}
		}
		int NearestSlot(float a_x, float a_y)   // 0.1.30e
		{
			int   best = 1;
			float bd = 1e9f;
			for (int i = 0; i < 6; ++i) {
				const auto s = Slot(i);
				const float d = std::hypot(s.x - a_x, s.y - a_y);
				if (d < bd) { bd = d; best = i; }
			}
			return best;
		}
		int YourSlot()   // the free slot nearest to you (0.1.30e: not one a seated rival has)
		{
			auto* p = Player();
			if (!p) return 1;
			const auto pp = p->GetPosition();
			int   best = 1;
			float bd = 1e9f;
			for (int i = 0; i < 6; ++i) {
				bool taken = false;
				for (auto& r : g_c.rivals) taken |= r.slot == i;
				if (taken) continue;
				const auto s = Slot(i);
				const float d = std::hypot(s.x - pp.x, s.y - pp.y);
				if (d < bd) { bd = d; best = i; }
			}
			return best;
		}
		void Pour()
		{
			ClearMugs();
			const int you = YourSlot();
			g_c.mine = MugAt(you);
			bool used[6]{};   // 0.1.30e: seated rivals keep their own slot, the others take the free ones
			used[std::clamp(you, 0, 5)] = true;
			for (auto& r : g_c.rivals) if (r.slot >= 0 && r.slot < 6) used[r.slot] = true;
			for (auto& r : g_c.rivals) {
				if (r.slot < 0) { int k = 0; while (k < 5 && used[k]) ++k; r.slot = k; used[k] = true; }
				g_c.theirs.push_back(r.in ? MugAt(r.slot) : RE::ObjectRefHandle{});
			}
			g_c.step = Step::YourDrink;
			Ev(std::format("round:{}", g_c.round));   // 1.06: the round banner
			Say(std::format("Round {}: the mugs are full. Drink!", g_c.round));
			if (g_c.round <= 1) if (auto* p = Player()) casino::PlaySoundAt(p->GetPosition(), L::kBase_SND_FIGHT_GONG);   // 0.1.42: the start
			casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_DRINK_START, 0.0f, g_c.round <= 1 ? 1.0f : 0.3f);   // 0.1.37
		}

		// ---------------------------------------------------------------- the screen
		// 0.1.27c (his wish): vanilla animations - IdleDrinkPotion for each drink, the vanilla drunk sway (IdleDrunkStart /
		// IdleDrunkStop) from DrinkSwayAt drinks on until you are sober again
		constexpr RE::FormID kIdleDrink = 0x0D33B0, kIdleDrunkStart = 0x0CEFD0, kIdleDrunkStop = 0x0CEFD1;
		constexpr RE::FormID kIdleChairDrink = 0x065D07;   // 0.1.32: ChairDrinkingStart (seated)
		bool Seated(RE::Actor* a_actor) { return a_actor && a_actor->GetOccupiedFurniture().get().get(); }
		void ActorIdle(RE::Actor* a_actor, RE::FormID a_idle)
		{
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(a_idle);
			auto* proc = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
			if (idle && proc && a_actor->Is3DLoaded() && !proc->PlayIdle(a_actor, idle, nullptr)) logger::info("drink: idle {:X} refused", a_idle);
		}
		// 0.1.32 (his test: the camera was wrong after the contest): the standing idles (potion drink, drunk sway) are not
		// played while you sit - in a chair you drink with the seated drinking animation, the sway waits until you stand
		void PlayerIdle(RE::FormID a_idle)
		{
			auto* p = Player();
			if (Seated(p)) {
				if (a_idle == kIdleDrink) ActorIdle(p, kIdleChairDrink);
				return;
			}
			ActorIdle(p, a_idle);
		}
		void SwayStop()
		{
			g_swayAt = 0;
			if (!g_swaying) return;
			g_swaying = false;
			PlayerIdle(kIdleDrunkStop);
		}
		void SetBlur(float a_strength)
		{
			auto* imod = Imod(BlurId());
			if (!imod) return;
			a_strength = std::clamp(a_strength, 0.0f, 1.0f);
			if (std::fabs(a_strength - g_blur) < 0.01f) return;
			RE::ImageSpaceModifierInstanceForm::Stop(imod);
			if (a_strength > 0.01f) RE::ImageSpaceModifierInstanceForm::Trigger(imod, a_strength, nullptr);
			g_blur = a_strength;
		}
		void StartSobering(double a_seconds)
		{
			g_soberFrom = Now();
			g_soberUntil = g_soberFrom + a_seconds;
			g_blurFrom = g_blur;
		}

		// ---------------------------------------------------------------- the end
		// 0.1.42 (his pick): your personal best - the most mugs you drank down in one contest (saved)
		void BestMugs()
		{
			if (g_c.drunk > 0 && casino::members::Best("best_drink", g_c.drunk))
				casino::extras::BigCall("New record!", std::format("Drinking Contest - {} mugs", g_c.drunk));
		}
		double g_endedAt = 0;   // 1.04: when the last contest ended (no new one in the next seconds)
		void Finish()
		{
			g_endedAt = Now();   // 1.04
			BestMugs();
			ClearMugs();
			g_c.on = false;
			g_c.step = Step::None;
			Update();
		}
		void Win()
		{
			casino::AddGold(g_c.pot);
			casino::members::AddWon(g_c.pot, "the drinking contest");   // 0.1.30e
			casino::members::Note("contest_wins");   // 0.1.35: the ledger
			Ev(std::format("win:{}", g_c.pot));   // 1.06: LAST ONE STANDING
			Say(std::format("Everyone else is under the table! You win the pot: {} gold.", g_c.pot));
			casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_WIN, 1.0f);   // 0.1.37
			casino::extras::WonContest("Drinking Contest");   // 0.1.36b: a cup, the Gazette
			logger::info("drink: you won (round {}, drunk {}), pot {}", g_c.round, g_c.drunk, g_c.pot);
			StartSobering(Ini("DrinkSoberSeconds", 15.0f));
			Finish();
		}
		void GiveUp()
		{
			if (!g_c.on || g_c.step >= Step::Blackout1) return;
			Say("You push the mug away and leave the table. The others drink on.");
			StartSobering(Ini("DrinkSoberSeconds", 15.0f));
			Finish();
			Show(false);
		}
		// your time moves on by a_hours (the date too: day, month and year roll over)
		void AdvanceHours(float a_hours)
		{
			auto* cal = RE::Calendar::GetSingleton();
			if (!cal || !cal->gameHour || !cal->gameDaysPassed) return;
			static constexpr int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
			cal->gameDaysPassed->value += a_hours / 24.0f;
			float h = cal->gameHour->value + a_hours;
			while (h >= 24.0f) {
				h -= 24.0f;
				if (cal->gameDay && cal->gameMonth) {
					cal->gameDay->value += 1.0f;
					const int m = std::clamp(int(cal->gameMonth->value), 0, 11);
					if (cal->gameDay->value > float(kDays[m])) {
						cal->gameDay->value = 1.0f;
						cal->gameMonth->value = float((m + 1) % 12);
						if (m == 11 && cal->gameYear) cal->gameYear->value += 1.0f;
					}
				}
			}
			cal->gameHour->value = h;
		}
		void BlackoutStart()
		{
			BestMugs();   // 0.1.42
			g_c.step = Step::Blackout1;
			g_c.at = Now() + 2.5;
			Show(false);
			if (auto* f = Imod(kFadeOut)) RE::ImageSpaceModifierInstanceForm::Trigger(f, 1.0f, nullptr);
			casino::ShowHud("The room spins... everything goes dark.");
			logger::info("drink: you passed out in round {} (drunk {})", g_c.round, g_c.drunk);
		}
		void BlackoutStep()
		{
			if (Now() < g_c.at) return;
			if (g_c.step == Step::Blackout1) {   // black: hold it, move you to your room, let the hours pass
				if (auto* h = Imod(kFadeHold)) RE::ImageSpaceModifierInstanceForm::Trigger(h, 1.0f, nullptr);
				if (auto* f = Imod(kFadeOut)) RE::ImageSpaceModifierInstanceForm::Stop(f);
				SetBlur(0.0f);
				g_soberUntil = 0;
				ClearMugs();
				std::string last;   // the pot goes to the last rival standing (the best of them)
				for (auto& r : g_c.rivals) if (r.in) { last = RName(r); break; }
				g_c.roomDoor = casino::BlackoutRoom(g_c.room);
				const float hours = float(g_rng.range(int(Ini("DrinkBlackoutHoursMin", 5.0f)), int(Ini("DrinkBlackoutHoursMax", 8.0f))));
				AdvanceHours(hours);
				if (auto* door = g_c.roomDoor ? RE::TESForm::LookupByID<RE::TESObjectREFR>(Full(g_c.roomDoor)) : nullptr) Player()->MoveTo(door);
				else logger::warn("drink: no room to wake up in - you wake up where you fell");
				if (auto* av = Player()->AsActorValueOwner()) {   // no hangover effect (his rule): stamina back
					const float st = av->GetActorValue(RE::ActorValue::kStamina), mx = Player()->GetActorValueMax(RE::ActorValue::kStamina);
					if (st < mx) av->RestoreActorValue(RE::ActorValue::kStamina, mx - st);
				}
				g_c.last = std::format("You passed out in round {}. {} took the pot.", g_c.round, last.empty() ? std::string("The house") : last);
				g_c.step = Step::Blackout2;
				g_c.at = Now() + 2.0;
				logger::info("drink: {} hours later, room {}", hours, g_c.room);
			} else if (g_c.step == Step::Blackout2) {   // in the room (the load is done): stand by the door, inside
				auto* p = Player();
				auto* cell = p ? p->GetParentCell() : nullptr;
				const bool inRoom = cell && g_c.room > 0 && [&] { for (const auto& r : L::kRooms) if (r.number == g_c.room) return cell->GetFormID() == Full(r.cell); return false; }();
				if (inRoom) p->SetPosition({ Ini("DrinkWakeX", 220.0f), Ini("DrinkWakeY", 150.0f), 0.0f }, true);   // (Actor::SetPosition: update the controller)
				g_c.step = Step::Blackout3;
				g_c.at = Now() + 1.5;
			} else if (g_c.step == Step::Blackout3) {   // eyes open
				if (auto* h = Imod(kFadeHold)) RE::ImageSpaceModifierInstanceForm::Stop(h);
				if (auto* b = Imod(kFadeBack)) RE::ImageSpaceModifierInstanceForm::Trigger(b, 1.0f, nullptr);
				SwayStop();   // 0.1.27c: you wake up sober
				casino::ShowHud(g_c.room ? std::format("You wake up in Guest Room {}. Hours have passed...", g_c.room) : std::string("You wake up. Hours have passed..."));
				casino::ShowHud(g_c.last);
				g_c.drunk = 0;
				Finish();
			}
		}

		// ---------------------------------------------------------------- 1.06 effects (his pick, idea 10)
		// a rival who drops out falls off his chair (a small push: the ragdoll) and the guests standing near laugh at him
		void RivalFalls(const Rival& a_r)
		{
			const auto   table = Slot(1);
			RE::NiPoint3 at = table;
			if (auto act = a_r.actor.get(); act && act->Is3DLoaded() && !act->IsDead() && Ini("DrinkRivalFall", 1.0f) > 0.5f) {
				at = act->GetPosition();
				if (auto* proc = act->GetActorRuntimeData().currentProcess) {
					const auto  p = act->GetPosition();   // pushed away from the table
					const float dx = p.x - table.x, dy = p.y - table.y, len = (std::max)(1.0f, std::hypot(dx, dy));
					proc->KnockExplosion(act.get(), { p.x - dx / len * 60.0f, p.y - dy / len * 60.0f, p.z + 40.0f }, Ini("DrinkFallPush", 1.5f));
					logger::info("drink: {} falls off the chair", act->GetDisplayFullName());
				}
			}
			casino::crowd::Laugh(at, int(Ini("DrinkLaughPeople", 5.0f)));
		}
		// drunk vision in waves: every DrinkWaveEvery seconds (once you have had DrinkWaveFrom mugs) the room swims - the
		// dream image space of Vaermina's quest (DrinkWaveImod, 0 = none) for a moment
		constexpr RE::FormID kDreamImod = 0x0201D3;   // DA16DreamState
		double     g_waveAt = 0, g_waveEnd = 0, g_hicAt = 0, g_staggerAt = 0;
		bool       g_waveOn = false;
		RE::FormID WaveId() { return RE::FormID(Ini("DrinkWaveImod", float(kDreamImod))); }
		void       WaveStop()
		{
			if (!g_waveOn) return;
			g_waveOn = false;
			if (auto* w = WaveId() ? Imod(WaveId()) : nullptr) RE::ImageSpaceModifierInstanceForm::Stop(w);
		}
		float DrunkNow() { return std::clamp(g_blur / (std::max)(0.05f, Ini("DrinkBlurMax", 1.0f)), 0.0f, 1.0f); }   // 0..1 (the blur follows the mugs)
		bool  FreeToMove(RE::PlayerCharacter* a_p)
		{
			auto* ui = RE::UI::GetSingleton();
			return a_p && a_p->Is3DLoaded() && !a_p->IsInCombat() && !Seated(a_p) && !(ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)));
		}
		void DrunkEffects(double a_now)
		{
			auto*       p = Player();
			const float d = DrunkNow();
			if (d <= 0.01f || g_c.step >= Step::Blackout1) { WaveStop(); g_waveAt = g_hicAt = g_staggerAt = 0; return; }
			const float max = (std::max)(1.0f, Ini("DrinkPassOut", 8.0f));
			// the waves
			if (g_waveOn && a_now >= g_waveEnd) WaveStop();
			if (!g_waveOn && d * max >= Ini("DrinkWaveFrom", 3.0f) && WaveId()) {
				if (g_waveAt == 0) g_waveAt = a_now + 3.0;
				else if (a_now >= g_waveAt) {
					if (auto* w = Imod(WaveId())) {
						RE::ImageSpaceModifierInstanceForm::Trigger(w, std::clamp(Ini("DrinkWaveStrength", 0.45f) * d, 0.05f, 1.0f), nullptr);
						g_waveOn = true;
						g_waveEnd = a_now + Ini("DrinkWaveSeconds", 2.5f);
					}
					const double every = (std::max)(3.0f, Ini("DrinkWaveEvery", 9.0f)) * (1.4 - 0.6 * d);   // more often the drunker you are
					g_waveAt = a_now + every * (0.75 + 0.5 * g_rng.unit());
				}
			}
			// hiccups (from DrinkHiccupFrom mugs): a jolt of the camera, "hic!" on the page
			if (p && d * max >= Ini("DrinkHiccupFrom", 4.0f) && Ini("DrinkHiccups", 1.0f) > 0.5f) {
				if (g_hicAt == 0) g_hicAt = a_now + 4.0 + 6.0 * g_rng.unit();
				else if (a_now >= g_hicAt) {
					RE::ShakeCamera(Ini("DrinkHiccupShake", 0.25f), p->GetPosition(), 0.25f);
					Ev("hic");
					Update();
					g_hicAt = a_now + 6.0 + 9.0 * g_rng.unit();
				}
			}
			// a stagger now and then once you stand up very drunk (from DrinkStaggerFrom mugs; never seated, in combat or a menu)
			if (p && d * max >= Ini("DrinkStaggerFrom", 5.0f) && Ini("DrinkStagger", 1.0f) > 0.5f && !g_c.on) {
				if (g_staggerAt == 0) g_staggerAt = a_now + 5.0 + 8.0 * g_rng.unit();
				else if (a_now >= g_staggerAt) {
					if (FreeToMove(p)) {
						p->SetGraphVariableFloat("staggerMagnitude", Ini("DrinkStaggerStrength", 0.2f));
						p->NotifyAnimationGraph("staggerStart");
					}
					g_staggerAt = a_now + 10.0 + 14.0 * g_rng.unit();
				}
			}
		}

		// ---------------------------------------------------------------- a round
		void YouDrink(float a_pos = 0.5f)
		{
			if (!g_c.on || g_c.step != Step::YourDrink) return;
			auto* p = Player();
			const bool steady = std::fabs(a_pos - 0.5f) <= Zone() * 0.5f;
			if (!steady) {   // 0.1.27: spilled - some went down (you are drunker), but the mug is not empty: again
				const int max = int(Ini("DrinkPassOut", 8.0f));
				++g_c.drunk;
				SetBlur(float(g_c.drunk) / float(max) * Ini("DrinkBlurMax", 1.0f));
				if (auto* av = p ? p->AsActorValueOwner() : nullptr) av->DamageActorValue(RE::ActorValue::kStamina, Ini("DrinkStamina", 12.0f));
				if (p) Sound(kSndPlayerDrink, p->GetPosition());
				PlayerIdle(kIdleDrink);
				if (!g_swaying && g_c.drunk >= int(Ini("DrinkSwayAt", 3.0f))) g_swayAt = Now() + 2.5;
				logger::info("drink: spilled (pos {:.2f}, zone {:.2f}) - drunk {}", a_pos, Zone(), g_c.drunk);
				if (g_c.drunk >= max) { BlackoutStart(); return; }
				Ev("spill");   // 1.06: the mug spills, the screen shakes
				if (p) RE::ShakeCamera(Ini("DrinkSpillShake", 0.35f), p->GetPosition(), 0.35f);
				Say(std::format("You spill it down your shirt! (drunk {} of {}) The mug is still half full - again.", g_c.drunk, max));
				return;
			}
			RemoveMug(g_c.mine);
			++g_c.mugs;   // 1.06
			if (p) Sound(kSndPlayerDrink, p->GetPosition());
			PlayerIdle(kIdleDrink);   // 0.1.27c
			// Nords and Orcs hold their mead better (his design): sometimes a round does not count
			const auto*      race = p ? p->GetRace() : nullptr;
			const RE::FormID rid = race ? race->GetFormID() : 0;   // NordRace, OrcRace and their vampire races
			const bool       hardy = rid == 0x013746 || rid == 0x013747 || rid == 0x088794 || rid == 0x0A82B9;
			if (!(hardy && g_rng.chance(Ini("DrinkHardyChance", 0.25f)))) ++g_c.drunk;
			const int max = int(Ini("DrinkPassOut", 8.0f));
			SetBlur(float(g_c.drunk) / float(max) * Ini("DrinkBlurMax", 1.0f));
			if (auto* av = p ? p->AsActorValueOwner() : nullptr) av->DamageActorValue(RE::ActorValue::kStamina, Ini("DrinkStamina", 12.0f) * g_c.drunk);
			if (g_c.drunk >= max) { BlackoutStart(); return; }
			if (!g_swaying && g_c.drunk >= int(Ini("DrinkSwayAt", 3.0f))) g_swayAt = Now() + 2.5;   // after the drink
			g_c.step = Step::Rivals;
			g_c.nextRival = 0;   // 0.1.43: the rivals' turn, one after another
			g_c.leftNow = 0;
			g_c.outNow.clear();
			g_c.at = Now() + 0.5;   // 1.06 (his test: "marker has cooldown"): the rivals drink right after you (was 1.2)
			Ev("gulp");   // 1.06
			Say(g_c.drunk >= max - 2 ? std::string("The table is moving. One more might be too many...") : std::format("Down it goes. (drunk {} of {})", g_c.drunk, max));
			if (g_c.drunk >= max - 2) casino::voice::Staff(L::kBase_REF_BARMAID, L::kBase_VOICE_BARMAID_DRINK_WOBBLE, 0.0f, 0.7f);   // 0.1.37
		}
		// 1.06: the round's time ran out - you gulp the mug down in a rush: it counts, but it goes to your head twice
		void TooSlow()
		{
			if (!g_c.on || g_c.step != Step::YourDrink) return;
			const int max = int(Ini("DrinkPassOut", 8.0f));
			if (g_c.drunk + 1 < max) ++g_c.drunk;   // (the second step comes with the mug itself, below)
			logger::info("drink: too slow - gulped in a rush (drunk {})", g_c.drunk);
			YouDrink(0.5f);
			if (g_c.on && g_c.step == Step::Rivals) Say(std::format("Too slow! You gulp it down in a rush. (drunk {} of {})", g_c.drunk, max));
		}
		// 0.1.43 (his test: "it gets hard for you, the NPCs drink at the same pace"): the rivals drink one after another,
		// slower as the rounds go (a hesitation that grows), and the later rounds show it - one stares at his mug, one
		// spills some. Their chance to stay in is as before (it falls every round).
		void RivalsDrink()
		{
			std::size_t i = g_c.nextRival;
			while (i < g_c.rivals.size() && !g_c.rivals[i].in) ++i;
			if (i < g_c.rivals.size()) {
				auto& r = g_c.rivals[i];
				if (i < g_c.theirs.size()) {
					if (auto m = g_c.theirs[i].get()) Sound(kSndNpcDrink, m->GetPosition());
					RemoveMug(g_c.theirs[i]);
				}
				if (auto act = r.actor.get(); act && Seated(act.get())) ActorIdle(act.get(), kIdleChairDrink);   // 0.1.32: they drink (seated animation)
				// 1.04 (his test: won three in a row): the rivals hold their drink longer - 0.97, 5 less a round (was 0.95, 8 less):
				// a rival lasts all 8 rounds about one time in five, so with three of them the house often outlasts you
				const float stay = std::clamp(Ini("DrinkStayBase", 0.97f) - Ini("DrinkStayDrop", 0.05f) * float(g_c.round - 1) + kTolerance[r.name], 0.05f, 0.99f);
				std::string line;
				++r.drinks;   // 1.06
				if (!g_rng.chance(stay)) {
					r.in = false;
					r.outRound = g_c.round;
					g_c.outNow += (g_c.outNow.empty() ? "" : ", ") + RName(r);
					line = std::format("{} slides off the bench!", RName(r));
					Ev(std::format("ro:{}", i));   // 1.06: the card falls over
					RivalFalls(r);                 // 1.06 (idea 10): he falls, the guests laugh
				} else {
					Ev(std::format("rd:{}", i));   // 1.06: his card drinks
					++g_c.leftNow;
					const double u = g_rng.unit();
					if (g_c.round >= 4 && u < 0.35) line = std::format("{} stares at the mug a long moment... and drinks it down.", RName(r));
					else if (g_c.round >= 3 && u < 0.55) line = std::format("{} spills half of it down the chin, but drinks.", RName(r));
					else if (g_c.round >= 2 && u < 0.70) line = std::format("{} wipes the mouth and bangs the mug down.", RName(r));
				}
				if (!line.empty()) g_c.last = line;   // (the panel only: no HUD line for every drink)
				Update();                             // 1.06: always (the cards count every mug)
				g_c.nextRival = i + 1;
				g_c.at = Now() + 0.3 + 0.25 * g_rng.unit();   // 1.06 (his test: the wait between your mugs): all of them drink almost at once (was 0.6-2.6 s each)
				return;
			}
			const int         left = g_c.leftNow;
			const std::string out = g_c.outNow;
			g_c.nextRival = 0;
			g_c.leftNow = 0;
			g_c.outNow.clear();
			if (left == 0) { Win(); return; }
			Say(out.empty() ? std::format("Round {}: nobody falls. {} still drinking against you.", g_c.round, left)
			                : std::format("Round {}: {} {} under the table! {} left.", g_c.round, out, out.find(',') != std::string::npos ? "are" : "is", left));
			++g_c.round;
			g_c.step = Step::Next;
			g_c.at = Now() + 1.0;   // 1.06 (was 1.5)
		}

		void Join()
		{
			if (g_c.on) return;
			// 1.04 (his test: "I won 3 times in one game"): the E / Enter that drank the last mug was taken as "join" by the
			// page a moment later - a new contest (and its entry) at once. No new contest for DrinkRejoinSeconds (2.5).
			if (Now() - g_endedAt < Ini("DrinkRejoinSeconds", 2.5f)) return;
			if (casino::contests::TableBusy()) { casino::ShowHud("The sweetroll contest has the table now."); return; }
			const int entry = int(Ini("DrinkEntry", 25.0f));
			if (!casino::members::CanPlay(entry, true)) return;
			if (!casino::TakeGold(entry)) { Say(std::format("The entry is {} gold.", entry)); return; }
			casino::members::AddWagered(entry);   // 0.1.30
			g_c = Contest{};
			g_c.on = true;
			g_c.entry = entry;
			std::vector<int> pool;
			for (int i = 0; i < kNames; ++i) pool.push_back(i);
			std::shuffle(pool.begin(), pool.end(), g_rng.engine());
			// 0.1.30e (his wish: NPCs nearby join): the guests sitting at the drinking table drink against you; made-up
			// rivals only fill up to DrinkRivals
			const auto seated = casino::seats::SeatedAt("drinking");
			const int  n = std::clamp((std::max)(int(Ini("DrinkRivals", 3.0f)), int(seated.size())), 1, 5);
			for (int i = 0; i < n; ++i) {
				Rival r{ pool[i % kNames], true, 0 };
				if (i < int(seated.size())) { r.real = seated[i].name; r.slot = NearestSlot(seated[i].x, seated[i].y); if (seated[i].actor) r.actor = seated[i].actor->GetHandle(); }
				g_c.rivals.push_back(r);
			}
			g_c.pot = int(std::lround(entry * (n + 1) * (1.0 - std::clamp(Ini("DrinkHouseCut", 0.1f), 0.0f, 0.9f))));
			g_c.round = 1;
			g_soberUntil = 0;
			logger::info("drink: you joined ({} rivals, pot {})", n, g_c.pot);
			{   // 0.1.31 (his wish): you sit at your place at the long table (the chair by your mug)
				const auto s = Slot(YourSlot());
				casino::SeatPlayer("drinking", s.x, s.y + (s.y < Slot(4).y ? -66.0f : 66.0f));
			}
			// 0.1.42 (his pick): a 3-2-1 before the first mug (the page counts it), then the gong
			g_c.step = Step::Next;
			g_c.at = Now() + 3.0;
			g_c.last = "Ready...";
			Update();
		}

		void OnMessage(const std::string& a_msg)
		{
			if (a_msg == "join") Join();
			else if (a_msg == "drink") YouDrink();
			else if (a_msg.rfind("drink;", 0) == 0) YouDrink(std::strtof(a_msg.c_str() + 6, nullptr));   // 0.1.27: where the mug was
			else if (a_msg == "late") TooSlow();   // 1.06: the round's time ran out
			else if (a_msg == "giveup") GiveUp();
			else if (a_msg == "close") { if (g_c.on) GiveUp(); else Show(false); }
		}
		std::string PagePath()
		{
			wchar_t buf[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buf, MAX_PATH);
			const auto u = (std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"drink.html").u8string();
			return std::string(reinterpret_cast<const char*>(u.data()), u.size());
		}
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		const std::string page = PagePath();
		ML::ViewDesc      vd{};
		vd.size = sizeof(vd);
		vd.name = "drink";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Panel;
		if (casino::CreateView(casino::UiMod(), &vd, &g_view) != ML::Result::Ok || !g_view) {
			logger::error("drink: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_view = 0;
			return;
		}
		casino::PadPage(g_view, false);   // 1.02: the gamepad as keys (A = Enter: drink; B = Escape)
		g_ui->RegisterJSListenerEx(g_view, "gsDrinkMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			casino::RunGame([msg]() { OnMessage(msg); });
		}, nullptr);
		casino::ClickSounds(g_view);   // 0.1.38: the button click sound
		logger::info("Magelight UI: drinking contest page {}", page);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui || a_event->view != g_view) return false;
		if (a_event->type == ML::Event::ViewDomReady) { g_ready = true; Update(); }
		else if (a_event->type == ML::Event::UIModeExited) {
			const bool byHim = g_shown && !g_releasing;   // Escape
			g_releasing = false;
			if (byHim) {
				g_shown = false;
				g_ui->ShowView(g_view, false);
				casino::RunGame([]() { if (g_c.on && g_c.step < Step::Blackout1) GiveUp(); });
			}
		} else if (a_event->type == ML::Event::ViewLoadFailed) {
			logger::error("drink page did not load: {}", a_event->detail ? a_event->detail : "");
			g_view = 0;
		} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2)
			logger::warn("drink page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}

	void Tick()
	{
		const double now = Now();
		if (g_retryAt > 0 && now >= g_retryAt) { g_retryAt = 0; Update(); Show(true); }   // 0.1.27b
		if (g_tidy && !g_c.on) { g_tidy = false; ClearMugs(); }                           // 0.1.27c
		if (g_swayAt > 0 && now >= g_swayAt && !Seated(Player())) { g_swayAt = 0; g_swaying = true; PlayerIdle(kIdleDrunkStart); }   // 0.1.32: once you stand
		FreezeMugs();
		if (g_soberUntil > 0) {   // the blur fades after a win / when you walked away
			const double k = std::clamp((g_soberUntil - now) / (std::max)(0.1, g_soberUntil - g_soberFrom), 0.0, 1.0);
			SetBlur(float(k) * g_blurFrom);
			if (now >= g_soberUntil) { SetBlur(0.0f); g_soberUntil = 0; SwayStop(); casino::ShowHud("Your head is clear again."); }
		}
		DrunkEffects(now);   // 1.06
		if (!g_c.on) return;
		if (g_c.step >= Step::Blackout1) { BlackoutStep(); return; }
		if (now < g_c.at) return;
		if (g_c.step == Step::Rivals) RivalsDrink();
		else if (g_c.step == Step::Next) Pour();
		// walked away from the table (more than DrinkLeaveDistance): you give up
		if (g_c.on && g_c.step < Step::Blackout1)
			if (auto* p = Player()) {
				const auto s = Slot(1), pp = p->GetPosition();
				if (std::hypot(s.x - pp.x, s.y - pp.y) > Ini("DrinkLeaveDistance", 700.0f) || p->GetParentCell() != nullptr && [&] {
					const char* id = p->GetParentCell()->GetFormEditorID();
					return !id || std::string_view(id) != "CasinoPleasureFloor";
				}())
					GiveUp();
			}
	}

	bool Busy() { return g_c.on; }
	void Leave() { GiveUp(); }   // 0.1.31: the leave key (as "Give up" on the page)
	void Open()   // 0.1.27: the bartender's menu opens the contest's panel
	{
		if (!g_ui || !g_view || !g_ready) { if (!g_c.on) Join(); return; }
		Update();
		Show(true);
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !a_ref->GetBaseObject() || a_ref->GetBaseObject()->GetFormID() != Full(L::kBase_TSIGN_drinking_25)) return false;
		if (!g_ui || !g_view || !g_ready) {   // no page: join at once, drink with the sign
			if (!g_c.on) Join();
			else YouDrink();
			return true;
		}
		Update();
		Show(true);
		return true;
	}

	void Reset()
	{
		g_c = Contest{};
		g_mugs.clear();   // (placed temporary references are gone after a load)
		g_tidy = true;
		g_swaying = false;
		g_swayAt = 0;
		g_soberUntil = 0;
		g_blur = 0;
		WaveStop();   // 1.06
		g_waveAt = g_hicAt = g_staggerAt = 0;
		for (const RE::FormID id : { kFadeOut, kFadeHold, kFadeBack })
			if (auto* i = Imod(id)) RE::ImageSpaceModifierInstanceForm::Stop(i);
		if (auto* i = Imod(BlurId())) RE::ImageSpaceModifierInstanceForm::Stop(i);
		Show(false);
	}
}
