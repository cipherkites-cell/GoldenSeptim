// The Golden Septim: the staff talk first (0.1.31). See talk.h.
#include "pch.h"

#include "layout_gen.h"
#include "talk.h"
#include "contests.h"
#include "fights.h"
#include "loan.h"
#include "members.h"
#include "range.h"
#include "pit.h"   // 1.07: the Pit's hosts talk first
#include "spring.h"   // 1.07: the masseuse talks first

#include <algorithm>
#include <chrono>
#include <functional>
#include <mutex>

namespace casino   // main.cpp
{
	void  ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
}

namespace casino::talk
{
	namespace
	{
		namespace L = casino::layout;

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
		template <class T>
		T* Form(std::uint32_t a_local)
		{
			const auto id = Full(a_local);
			return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
		}
		bool On() { return casino::IniSetting("TalkFirst", 1.0f) > 0.5f; }

		// what to do after an answer, once the dialogue is closed (a page cannot open over the dialogue menu)
		std::mutex            g_lock;
		std::function<void()> g_pending;
		double                g_pendingAt = 0;
		// 0.1.40 (his find: "the subtitles stay on while you play, and talking to them again waits long - you cannot leave"):
		// the page opened while the NPC still said the answer - the page pauses the game, so the line (and its subtitle, and
		// the NPC's "I am talking") froze under it. Now the page waits for the line's end (TalkPageWait at most); then the
		// line is stopped and the subtitles go before the page opens.
		RE::ObjectRefHandle   g_speaker;
		RE::FormID            g_answerInfo = 0;
		bool                  g_answerDone = false;
		RE::ObjectRefHandle   g_nextSpeaker;   // (the answer being handled now: OnAnswer -> Later)
		RE::FormID            g_nextInfo = 0;

		void Later(std::function<void()> a_do)
		{
			std::lock_guard lk(g_lock);
			g_pending = std::move(a_do);
			g_pendingAt = Now();
			g_speaker = g_nextSpeaker;
			g_answerInfo = g_nextInfo;
			g_answerDone = false;
		}
		void Hush(RE::ObjectRefHandle a_who)   // 0.1.40: the line stops, the subtitles go
		{
			if (auto r = a_who.get())
				if (auto* act = r->As<RE::Actor>()) act->StopCurrentDialogue();
			if (auto* sm = RE::SubtitleManager::GetSingleton()) sm->KillSubtitles();
		}
		// the answer the player just heard -> what the DLL does
		void OnAnswer(RE::FormID a_local)
		{
			if (a_local == L::kBase_TALK_DO_JOIN) {   // the clerk takes the entry at once (the talk goes on)
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() { casino::members::JoinFromTalk(); });
				return;
			}
			// 0.1.33 (his test: "first you ask what this place is, and only once"): the clerk has told you - her "What is
			// this place?" goes, "I'll pay" comes (GS_TalkIntro; a global, so the save keeps it)
			if (a_local == L::kBase_TALK_DO_INTRO || a_local == L::kBase_TALK_DO_INTRO_M) {
				if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([]() {
					if (auto* g = Form<RE::TESGlobal>(L::kBase_TALK_GLOB_INTRO)) g->value = 1.0f;
				});
				return;
			}
			if (a_local == L::kBase_TALK_DO_MEMBER) Later([]() { casino::members::OpenPage(); });
			else if (a_local == L::kBase_TALK_DO_FIST) Later([]() { casino::fights::OpenBoard(1, false); });
			else if (a_local == L::kBase_TALK_DO_FIST_ME) Later([]() { casino::fights::OpenBoard(1, true); });
			else if (a_local == L::kBase_TALK_DO_SWORD) Later([]() { casino::fights::OpenBoard(2, false); });
			else if (a_local == L::kBase_TALK_DO_SWORD_ME) Later([]() { casino::fights::OpenBoard(2, true); });
			else if (a_local == L::kBase_TALK_DO_ARENA) Later([]() { casino::fights::OpenBoard(3, false); });
			else if (a_local == L::kBase_TALK_DO_BAR_CONTESTS) Later([]() { casino::contests::OpenMenu(); });
			else if (a_local == L::kBase_TALK_DO_RANGE) Later([]() { casino::range::OpenPage(); });
			else if (a_local == L::kBase_TALK_DO_LOAN || a_local == L::kBase_TALK_DO_LOAN_DEBT) Later([]() { casino::loan::OpenPage(); });
			// 1.07 (his wish: dialogue for the hosts that opened their page at once)
			else if (a_local == L::kBase_TALK_DO_PIT_FIGHT) Later([]() { casino::pit::OpenCard("fight"); });
			else if (a_local == L::kBase_TALK_DO_PIT_RACE) Later([]() { casino::pit::OpenCard("race"); });
			else if (a_local == L::kBase_TALK_DO_PIT_GAUNT) Later([]() { casino::pit::OpenCard("gaunt"); });
			else if (a_local == L::kBase_TALK_DO_DANCE) Later([]() { casino::contests::OpenDance(); });
			else if (a_local == L::kBase_TALK_DO_MASSAGE) Later([]() { casino::spring::StartMassage(); });
		}

		class TopicSink final : public RE::BSTEventSink<RE::TESTopicInfoEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* a_event, RE::BSTEventSource<RE::TESTopicInfoEvent>*) override
			{
				if (!a_event) return RE::BSEventNotifyControl::kContinue;
				if (a_event->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd) {   // 0.1.40: the answer's line is over
					std::lock_guard lk(g_lock);
					if (g_pending && a_event->topicInfoFormID == g_answerInfo) g_answerDone = true;
					return RE::BSEventNotifyControl::kContinue;
				}
				if (a_event->type != RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin) return RE::BSEventNotifyControl::kContinue;
				auto* info = RE::TESForm::LookupByID<RE::TESForm>(a_event->topicInfoFormID);
				auto* file = info ? info->GetFile(0) : nullptr;
				if (!file || std::string_view(file->GetFilename()) != L::kPlugin) return RE::BSEventNotifyControl::kContinue;
				const RE::FormID id = info->GetLocalFormID();
				logger::info("talk: answer {:06X}", id);
				g_nextSpeaker = a_event->speakerRef ? a_event->speakerRef->GetHandle() : RE::ObjectRefHandle();
				g_nextInfo = a_event->topicInfoFormID;
				OnAnswer(id);
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		bool DialogueOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
		}
		void SetGlobal(std::uint32_t a_local, float a_value)
		{
			if (auto* g = Form<RE::TESGlobal>(a_local); g && g->value != a_value) g->value = a_value;
		}
	}

	void Init()
	{
		static TopicSink sink;
		if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) events->AddEventSink<RE::TESTopicInfoEvent>(&sink);
		logger::info("talk: the answer listener is on (TalkFirst={})", On() ? 1 : 0);
	}

	void Tick()
	{
		static double next = 0, questAt = 0;
		const double  now = Now();
		// the page an answer asked for: once the dialogue menu has closed (a moment later, so the camera is back)
		{
			std::function<void()> run;
			RE::ObjectRefHandle   who;
			{
				std::lock_guard lk(g_lock);
				static double closedAt = 0;
				if (!g_pending || DialogueOpen()) closedAt = 0;
				else if (closedAt == 0) closedAt = now;
				if (g_pending && !DialogueOpen() && now - g_pendingAt > 0.3 &&
				    (g_answerDone || now - closedAt > casino::IniSetting("TalkPageWait", 2.5f))) {   // 0.1.40: the line said (or long enough)
					run = std::move(g_pending), g_pending = nullptr;
					who = g_speaker;
					g_speaker = {};
				} else if (g_pending && now - g_pendingAt > 120.0) g_pending = nullptr;   // (never closed? forget it)
			}
			if (run) { Hush(who); run(); }
		}
		if (now < next) return;
		next = now + 0.5;
		// the globals the topics ask (your membership, your loan, the clerk's price)
		const int level = casino::members::Level();   // (MembersOnly=0: everyone counts as a member - no entry to pay)
		SetGlobal(L::kBase_TALK_GLOB_MEMBER, float(casino::IniSetting("MembersOnly", 1.0f) > 0.5f ? level : (std::max)(1, level)));
		SetGlobal(L::kBase_TALK_GLOB_LOAN, casino::loan::Owed() > 0 ? 1.0f : 0.0f);
		SetGlobal(L::kBase_TALK_GLOB_JOINPRICE, float(casino::members::JoinPrice()));
		// the quest runs (the plugin starts it with a new game; a game saved before 0.1.31 needs a push)
		if (now >= questAt) {
			questAt = now + 10.0;
			// (seats.cpp: in this CommonLib IsRunning() ignores the enabled flag - "runs" = enabled and not stopping)
			if (auto* q = Form<RE::TESQuest>(L::kBase_TALK_QUEST); q && !(q->IsEnabled() && !q->IsStopping())) {
				const bool ok = q->Start();
				logger::info("talk: the dialogue quest started: {}", ok);
			}
		}
	}

	bool TalksFirst(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref || !On() || a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
		return casino::members::IsClerkRef(a_ref) || casino::fights::BookieRingOf(a_ref) != 0 || casino::range::IsMaster(a_ref) ||
		       casino::contests::IsHost(a_ref) || casino::loan::IsLender(a_ref) ||
		       casino::contests::IsDanceHost(a_ref) || casino::pit::IsHost(a_ref) || casino::spring::IsMasseuse(a_ref);   // 1.07
	}
}
