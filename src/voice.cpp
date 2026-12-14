// The Golden Septim: see voice.h (0.1.37).
#include "pch.h"

#include "layout_gen.h"
#include "voice.h"
#include "seats.h"   // 0.1.39: who is a guest (the ambient greetings)
#include "members.h"   // 0.1.42: the clerk's welcome by your level
#include <format>

#include <chrono>
#include <cmath>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <vector>

#undef GetObject   // (windows.h: GetObject -> GetObjectW, which hid Variable::GetObject)

namespace casino   // main.cpp
{
	float IniSetting(const char* a_key, float a_default);
	void  ShowHud(const std::string& a_text);   // 0.1.42
}

namespace casino::voice
{
	namespace
	{
		namespace L = casino::layout;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		template <class T>
		T* Form(std::uint32_t a_local)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			const auto id = dh && a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
			return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
		}

		std::mutex                             g_lock;
		std::unordered_map<RE::FormID, double> g_last;      // who spoke when
		double                                 g_anyLast = 0;   // anyone (two lines never start in the same moment)
		std::mt19937                           g_rng{ std::random_device{}() };

		// ObjectReference.Say(akTopicToSay, akActorToSpeakAs = None, abSpeakInPlayersHead = false), through the script VM.
		// The actor is packed as a script value first: that binds a script object to him if he has none (as any Papyrus
		// call that is handed an actor does), so the call finds him.
		void Dispatch(RE::Actor* a_who, RE::TESTopic* a_topic)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm || !a_who || !a_topic) return;
			RE::BSScript::Variable self;
			RE::BSScript::PackValue(std::addressof(self), a_who);
			auto obj = self.GetObject();
			if (!obj) { logger::warn("voice: no script object for {:08X}", a_who->GetFormID()); return; }
			// (the VM copies the arguments when the call is queued; the small argument object is left to it)
			auto* args = RE::MakeFunctionArguments(std::move(a_topic), static_cast<RE::Actor*>(nullptr), false);
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
			if (!vm->DispatchMethodCall1(obj, "Say", args, result)) logger::warn("voice: Say did not start for {:08X}", a_who->GetFormID());
		}
	}

	bool Chance(float a_p)
	{
		if (a_p >= 1.0f) return true;
		if (a_p <= 0.0f) return false;
		std::lock_guard lk(g_lock);
		return std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng) < a_p;
	}

	// 0.1.43 (his test: "none of our recorded lines play", the log showed every request): a topic of a quest that does not run
	// says nothing. The talk quest is start-game-enabled (the SEQ starts it in an old save) - here it is checked once, the
	// answer goes to the log, and it is started when it does not run.
	bool TalkQuestRuns(RE::TESTopic* a_topic)
	{
		if (!a_topic) return false;
		auto* q = a_topic->ownerQuest;
		if (!q) {
			// 1.00 (his test log: the clerk's greeting - a Misc/Hello topic - spoke; every other line - our "Topic" topics,
			// which have no dialogue branch - came with no owner quest and stayed silent). The game does not keep QNAM for a
			// branchless topic, so the talk quest is given back here, once per topic.
			q = Form<RE::TESQuest>(L::kBase_TALK_QUEST);
			if (!q) { logger::warn("voice: the talk quest is not loaded"); return false; }
			a_topic->ownerQuest = q;
			static int s_fixed = 0;
			if (++s_fixed <= 3) logger::info("voice: topic {:08X} had no quest - now {:08X}", a_topic->GetFormID(), q->GetFormID());
		}
		static bool s_told = false;
		const bool  runs = q->IsEnabled() && !q->IsStopping();
		if (!s_told) {
			s_told = true;
			logger::info("voice: talk quest {:08X} ({}): enabled={} stopping={}; the topic has {} line(s)", q->GetFormID(), q->GetFormEditorID(), q->IsEnabled(), q->IsStopping(), a_topic->numTopicInfos);
		}
		if (runs) return true;
		static double s_next = 0;
		const double  now = Now();
		if (now < s_next) return false;
		s_next = now + 5.0;
		const bool started = q->Start();
		logger::warn("voice: the talk quest {:08X} was not running - Start() gave {}, now enabled={}", q->GetFormID(), started, q->IsEnabled());
		return q->IsEnabled() && !q->IsStopping();
	}

	bool SpokeWithin(RE::Actor* a_who, double a_seconds)
	{
		if (!a_who) return false;
		std::lock_guard lk(g_lock);
		const auto it = g_last.find(a_who->GetFormID());
		return it != g_last.end() && Now() - it->second < a_seconds;
	}

	bool Say(RE::Actor* a_who, std::uint32_t a_topic, float a_gap, float a_chance)
	{
		if (!a_who || !a_topic || casino::IniSetting("Voices", 1.0f) < 0.5f) return false;
		if (a_who->IsPlayerRef() || a_who->IsDead() || !a_who->Is3DLoaded()) return false;
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || a_who->GetParentCell() != player->GetParentCell()) return false;
		if (a_who->GetPosition().GetDistance(player->GetPosition()) > casino::IniSetting("VoiceRange", 2200.0f)) return false;
		if (!Chance(a_chance)) return false;
		const double now = Now();
		const double gap = a_gap > 0.0f ? a_gap : casino::IniSetting("VoiceGap", 4.0f);
		{
			std::lock_guard lk(g_lock);
			auto& last = g_last[a_who->GetFormID()];
			if (now - last < gap || now - g_anyLast < 0.8) return false;
			last = now;
			g_anyLast = now;
		}
		auto* topic = Form<RE::TESTopic>(a_topic);
		if (!topic) {
			logger::warn("voice: topic {:06X} not in the plugin (update GoldenSeptim.esp)", a_topic);
			return false;
		}
		if (!TalkQuestRuns(topic)) return false;   // 0.1.43
		if (casino::IniSetting("LogVoices", 0.0f) > 0.5f) logger::info("voice: {} says topic {:06X}", a_who->GetDisplayFullName(), a_topic);
		const auto who = a_who->GetHandle();
		if (auto* tasks = SKSE::GetTaskInterface()) {
			tasks->AddTask([who, topic]() {
				if (auto a = who.get()) Dispatch(a.get(), topic);
			});
		}
		return true;
	}

	bool Croupier(int a_table, std::uint32_t a_topic, float a_gap, float a_chance)
	{
		if (a_table < 0 || a_table >= int(L::kTables.size())) return false;
		return Say(Form<RE::Actor>(L::kTables[a_table].croupier), a_topic, a_gap, a_chance);
	}

	bool Staff(std::uint32_t a_ref, std::uint32_t a_topic, float a_gap, float a_chance)
	{
		return Say(Form<RE::Actor>(a_ref), a_topic, a_gap, a_chance);
	}

	RE::Actor* ByBase(std::uint32_t a_base)
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		auto* pl = RE::ProcessLists::GetSingleton();
		const auto id = dh && a_base ? casino::FastFormID(a_base, L::kPlugin) : 0;
		if (!id || !pl) return nullptr;
		for (auto& h : pl->highActorHandles) {
			auto a = h.get();
			if (!a) continue;
			auto* base = a->GetActorBase();
			if (base && base->GetFormID() == id) return a.get();
		}
		return nullptr;
	}
	bool StaffBase(std::uint32_t a_base, std::uint32_t a_topic, float a_gap, float a_chance) { return Say(ByBase(a_base), a_topic, a_gap, a_chance); }

	RE::Actor* GuestNear(const RE::NiPoint3& a_at, float a_within)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return nullptr;
		std::vector<RE::Actor*> found;   // (not "near": a windows.h macro)
		for (const auto id : L::kGuests) {
			auto* a = Form<RE::Actor>(id);
			if (!a || a->IsDead() || !a->Is3DLoaded() || a->GetParentCell() != player->GetParentCell()) continue;
			if (a->GetPosition().GetDistance(a_at) <= a_within) found.push_back(a);
		}
		if (found.empty()) return nullptr;
		std::lock_guard lk(g_lock);
		return found[std::uniform_int_distribution<std::size_t>(0, found.size() - 1)(g_rng)];
	}

	void SayAfter(RE::Actor* a_who, std::uint32_t a_topic, double a_seconds, float a_chance)
	{
		if (!a_who || !Chance(a_chance)) return;
		const auto who = a_who->GetHandle();
		std::thread([who, a_topic, a_seconds]() {
			std::this_thread::sleep_for(std::chrono::milliseconds(int(a_seconds * 1000.0)));
			if (auto* tasks = SKSE::GetTaskInterface())
				tasks->AddTask([who, a_topic]() {
					if (auto a = who.get()) Say(a.get(), a_topic, 1.0f);
				});
		}).detach();
	}

	// ---- a bartender thanks you when you bought something (the barter menu closes with less gold than it opened)
	namespace
	{
		class BarterSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (!a_event || !(a_event->menuName == RE::BarterMenu::MENU_NAME)) return RE::BSEventNotifyControl::kContinue;
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (!player) return RE::BSEventNotifyControl::kContinue;
				if (a_event->opening) {
					gold = Gold(player);
					seller = {};
					if (auto* mtm = RE::MenuTopicManager::GetSingleton()) seller = mtm->speaker;
				} else if (Gold(player) < gold) {
					auto ref = seller.get();
					auto* a = ref ? ref->As<RE::Actor>() : nullptr;
					if (a && IsBartender(a)) SayAfter(a, L::kBase_VOICE_BAR_BOUGHT, 0.6);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		private:
			static std::int32_t Gold(RE::PlayerCharacter* a_player)
			{
				auto* g = RE::TESForm::LookupByID<RE::TESBoundObject>(0x0000000F);   // gold
				return g ? a_player->GetItemCount(g) : 0;
			}
			static bool IsBartender(RE::Actor* a_who)
			{
				for (const auto ref : { L::kBase_REF_BARKEEP, L::kBase_REF_BARKEEP_POKER, L::kBase_REF_BARKEEP_LOUNGE, L::kBase_REF_BARKEEP_VIP, L::kBase_REF_BARKEEP_PIT })   // 1.06: + the Pit's
					if (auto* b = Form<RE::Actor>(ref); b == a_who) return true;
				return false;
			}
			std::int32_t        gold = 0;
			RE::ObjectRefHandle seller;
		};
	}

	void Init()
	{
		static BarterSink sink;
		if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
	}

	void OnActivate(RE::TESObjectREFR* a_ref)
	{
		auto* exit = Form<RE::TESObjectREFR>(L::kBase_DOOR_EXIT);
		if (a_ref && exit && a_ref == exit) Staff(L::kBase_REF_CLERK, L::kBase_VOICE_CLERK_BYE, 20.0f);
	}

	// 0.1.39 (his test: "4-5 NPCs around you and zero sound - some vanilla voices, relevant ones"): now and then a guest near
	// you says one of the game's own greetings (DialogueGenericHello: each voice has its "Need something?", "Hm?" ...;
	// lines for other places and quests do not fit their conditions here). AmbientVoices=0: off; AmbientEveryMin..Max
	// seconds between two; AmbientRange: how near the guest is.
	void Ambient(RE::PlayerCharacter* a_player, double a_now)
	{
		static double next = 0;
		if (!a_player || casino::IniSetting("AmbientVoices", 1.0f) < 0.5f || casino::IniSetting("Voices", 1.0f) < 0.5f) return;
		if (next == 0) next = a_now + 20.0;
		if (a_now < next) return;
		const float lo = casino::IniSetting("AmbientEveryMin", 25.0f), hi = casino::IniSetting("AmbientEveryMax", 50.0f);
		{
			std::lock_guard lk(g_lock);
			next = a_now + lo + (std::max)(0.0f, hi - lo) * std::uniform_real_distribution<float>(0.0f, 1.0f)(g_rng);
		}
		auto* ui = RE::UI::GetSingleton();
		if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || a_player->IsInCombat()) return;
		auto* cell = a_player->GetParentCell();
		const char* ed = cell ? cell->GetFormEditorID() : nullptr;
		if (!cell || !cell->IsInteriorCell() || (ed && *ed && !std::string_view(ed).starts_with("Casino"))) return;
		auto* topic = RE::TESForm::LookupByID<RE::TESTopic>(0x000142B5);   // DialogueGenericHello (Skyrim.esm)
		if (!topic) return;
		const float range = casino::IniSetting("AmbientRange", 700.0f);
		std::vector<RE::Actor*> nearby;
		cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
			auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
			if (a && !a->IsDisabled() && !a->IsDead() && a->Is3DLoaded() && !a->IsInCombat() && casino::seats::GuestIndex(a) >= 0 &&
				a->GetPosition().GetDistance(a_player->GetPosition()) < range)
				nearby.push_back(a);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		if (nearby.empty()) return;
		RE::Actor* who = nullptr;
		{
			std::lock_guard lk(g_lock);
			who = nearby[std::uniform_int_distribution<std::size_t>(0, nearby.size() - 1)(g_rng)];
			auto& last = g_last[who->GetFormID()];
			if (a_now - last < 60.0 || a_now - g_anyLast < 3.0) return;
			last = a_now;
			g_anyLast = a_now;
		}
		if (casino::IniSetting("LogVoices", 0.0f) > 0.5f) logger::info("voice: {} greets (vanilla)", who->GetDisplayFullName());
		const auto h = who->GetHandle();
		if (auto* tasks = SKSE::GetTaskInterface())
			tasks->AddTask([h, topic]() { if (auto a = h.get()) Dispatch(a.get(), topic); });
	}
	// 0.1.42 (his pick): you come into the reception - the clerk welcomes you back by your membership level (her recorded
	// member greetings, the Hello topic; the HUD names your level). Once in ClerkWelcomeMinutes (3). ClerkWelcome=0: off.
	void ClerkWelcome(RE::PlayerCharacter* a_player, double a_now)
	{
		static RE::TESObjectCELL* lastCell = nullptr;
		static double             lastAt = -1e9;
		auto* cell = a_player ? a_player->GetParentCell() : nullptr;
		if (cell == lastCell) return;
		lastCell = cell;
		const char* ed = cell ? cell->GetFormEditorID() : nullptr;
		if (!ed || std::string_view(ed) != "CasinoReception" || casino::IniSetting("ClerkWelcome", 1.0f) < 0.5f) return;
		const int level = casino::members::Level();
		if (level <= 0 || a_now - lastAt < 60.0 * casino::IniSetting("ClerkWelcomeMinutes", 3.0f)) return;
		lastAt = a_now;
		auto* clerk = Form<RE::Actor>(L::kBase_REF_CLERK);
		if (!clerk) return;
		SayAfter(clerk, L::kBase_VOICE_HELLO, 1.5);
		casino::ShowHud("Welcome back, member.");   // 1.06 (one membership)
		logger::info("voice: the clerk welcomes you back ({})", casino::members::LevelName(level));
	}
	void Tick()
	{
		static double next = 0;
		const double  now = Now();
		if (now < next) return;
		next = now + 1.0;
		auto* player = RE::PlayerCharacter::GetSingleton();
		ClerkWelcome(player, now);   // 0.1.42
		if (player && player->IsInCombat()) Staff(L::kBase_REF_GUARD, L::kBase_VOICE_GUARD_BRAWL, 15.0f);
		Ambient(player, now);   // 0.1.39
	}

	// 0.1.38 (his note: the wheel has voices but no one of its own): the roulette's croupier and Kynareth's Wheel's host say
	// their wheel's lines; the nearest table croupier only when the host is not there
	RE::Actor* HostOr(std::uint32_t a_ref, float a_within)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (a_ref && player)
			if (auto* a = Form<RE::Actor>(a_ref); a && a->Is3DLoaded() && !a->IsDead() && a->GetParentCell() == player->GetParentCell()) return a;
		return NearestCroupier(a_within);
	}
	RE::Actor* NearestCroupier(float a_within)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return nullptr;
		RE::Actor* best = nullptr;
		float      bestD = a_within;
		for (const auto& t : L::kTables) {
			if (!t.croupier) continue;
			auto* a = Form<RE::Actor>(t.croupier);
			if (!a || a->GetParentCell() != player->GetParentCell()) continue;
			const float d = a->GetPosition().GetDistance(player->GetPosition());
			if (d < bestD) { bestD = d; best = a; }
		}
		return best;
	}
}
