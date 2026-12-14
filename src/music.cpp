// The Golden Septim: the Music Hall (0.1.16). See music.h.
// The band (vanilla idle markers PlayLute/Flute/DrumMarker, plugin 0.1.14) only mimes: the tunes are played here, from
// the musician whose instrument it is: vanilla's bard instrumentals (Skyrim.esm SNDR, not looping). The end of a tune is
// the sound's own end (BSSoundHandle::IsPlaying, native), or TuneMaxSeconds. Then applause (idles + claps), a pause, the
// next tune. The dancers' idle marker (GS_DanceMarker) plays one dance now and then; here they (and the dancing guests,
// spots.cpp) get a new dance every DanceSeconds while a tune plays.

#include "pch.h"

#include "layout_gen.h"
#include "music.h"
#include "spots.h"

#include <chrono>
#include <cmath>
#include <map>
#include <random>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
	void  ShowHud(const std::string& a_text);
}

namespace casino::music
{
	namespace
	{
		namespace L = casino::layout;

		double Now()
		{
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		std::mt19937 g_rng{ std::random_device{}() };
		int          RandInt(int a_lo, int a_hi) { return std::uniform_int_distribution<int>(a_lo, a_hi)(g_rng); }
		double       RandReal(double a_lo, double a_hi) { return std::uniform_real_distribution<double>(a_lo, a_hi)(g_rng); }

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

		// ---- Skyrim.esm forms
		enum Instr { kLute = 0, kFlute = 1, kDrum = 2 };
		struct Tune { RE::FormID sound; Instr instr; const char* name; };
		constexpr std::array<Tune, 13> kTunes = { {
			{ 0x10E440, kLute, "Lute 1" }, { 0x10E441, kLute, "Lute 2" }, { 0x10E442, kLute, "Lute 3" }, { 0x10E443, kLute, "Lute 4" },
			{ 0x0DB85A, kFlute, "Flute: Sarba" }, { 0x0960FC, kFlute, "Flute: Psalm" }, { 0x10AA0F, kFlute, "Flute: Book of Life" },
			{ 0x10AA10, kFlute, "Flute: Ascents" }, { 0x10AA11, kFlute, "Flute: Trip" }, { 0x10AA12, kFlute, "Flute: Springhouse" },
			{ 0x0D872A, kDrum, "Drum 1" }, { 0x0D872B, kDrum, "Drum 2" }, { 0x0D872C, kDrum, "Drum 3" } } };   // MUSBard*SD
		constexpr std::array<RE::FormID, 3> kDances = { 0x0F7C8A, 0x0F7C8B, 0x103653 };             // IdleCiceroDance1/2/3
		constexpr std::array<RE::FormID, 4> kApplaud = { 0x0D8730, 0x0D8731, 0x0D8732, 0x0D8733 };   // IdleApplaud2..5
		constexpr std::array<RE::FormID, 3> kInstrStart = { 0x096F8D, 0x096F8C, 0x096F8B };         // IdleLute/Flute/DrumStart
		constexpr RE::FormID                kClap = 0x0F86FF;                                       // NPCHumanClap (SNDR)

		constexpr std::array<std::uint32_t, 3> kBand = { L::kBase_ENT_LUTIST, L::kBase_ENT_FLUTIST, L::kBase_ENT_DRUMMER };
		// 0.1.25 (his wish): ten dancers (seven more women round the floor)
		constexpr std::array<std::uint32_t, 10> kDancers = { L::kBase_ENT_DANCER1, L::kBase_ENT_DANCER2, L::kBase_ENT_DANCER3,
			L::kBase_ENT_DANCER4, L::kBase_ENT_DANCER5, L::kBase_ENT_DANCER6, L::kBase_ENT_DANCER7, L::kBase_ENT_DANCER8,
			L::kBase_ENT_DANCER9, L::kBase_ENT_DANCER10 };

		float Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		bool  SoundsOn() { return Ini("Sounds", 1.0f) >= 0.5f; }

		// ---- state
		enum class Phase { Off, Pause, Playing, Applause };
		Phase                g_phase = Phase::Off;
		double               g_until = 0;          // Pause / Applause: until then; Playing: the latest end
		double               g_tuneStart = 0;
		RE::BSSoundHandle    g_tune;
		bool                 g_hadSound = false;   // the tune's sound started (else it ends by time)
		int                  g_lastTune = -1;
		std::vector<int>     g_order;              // the tunes still to come (shuffled)
		double               g_nextWork = 0, g_nextBandCheck = 0;
		std::map<RE::FormID, double> g_nextDance;  // actor -> next dance
		bool                 g_hold = false;      // 0.1.38: the dance contest runs - the music must not stop
		struct Clap { double at; RE::NiPoint3 pos; };
		std::vector<Clap>    g_claps;
		int                  g_idleFails = 0, g_idleOks = 0;

		bool InF3()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* cell = player ? player->GetParentCell() : nullptr;
			return cell && cell->GetFormID() == Full(L::kBase_CELL_F3);
		}
		RE::Actor* BandActor(int a_instr) { return Form<RE::Actor>(kBand[a_instr]); }
		std::vector<RE::Actor*> Dancers()
		{
			std::vector<RE::Actor*> out;
			for (auto id : kDancers)
				if (auto* a = Form<RE::Actor>(id); a && a->Is3DLoaded() && !a->IsDead()) out.push_back(a);
			for (auto* a : casino::spots::AtSpots("dance")) out.push_back(a);
			return out;
		}

		bool PlayIdle(RE::Actor* a_actor, RE::FormID a_idle)
		{
			auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(a_idle);
			auto* proc = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
			if (!idle || !proc || !a_actor->Is3DLoaded()) return false;
			const bool ok = proc->PlayIdle(a_actor, idle, nullptr);
			if (ok) ++g_idleOks;
			else if (++g_idleFails <= 5 || g_idleFails % 50 == 0)
				logger::info("music: PlayIdle {:X} on {} refused ({} refused, {} played so far)", a_idle, a_actor->GetDisplayFullName(), g_idleFails, g_idleOks);
			return ok;
		}

		RE::BSSoundHandle PlaySound(RE::FormID a_sndr, const RE::NiPoint3& a_at, float a_volume)
		{
			RE::BSSoundHandle handle;
			if (!SoundsOn()) return handle;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return handle;
			audio->GetSoundHandle(handle, form);
			if (!handle.IsValid()) return handle;
			handle.SetPosition(a_at);
			handle.SetVolume(std::clamp(a_volume * Ini("SoundVolume", 1.0f), 0.0f, 1.0f));
			handle.Play();
			return handle;
		}

		RE::NiPoint3 BandPos(int a_instr)
		{
			if (auto* a = BandActor(a_instr); a && a->Is3DLoaded()) {
				auto p = a->GetPosition();
				p.z += 100.0f;
				return p;
			}
			for (const auto& p : L::kPoi)
				if (p.kind == "band") return { p.x, p.y + (a_instr - 1) * 167.0f, 100.0f };
			return {};
		}

		int NextTune()
		{
			if (g_order.empty()) {
				for (int i = 0; i < int(kTunes.size()); ++i) g_order.push_back(i);
				std::shuffle(g_order.begin(), g_order.end(), g_rng);
				if (g_order.back() == g_lastTune) std::swap(g_order.front(), g_order.back());   // (popped from the back: never twice in a row)
			}
			const int t = g_order.back();
			g_order.pop_back();
			return g_lastTune = t;
		}

		void StartTune()
		{
			const int   t = NextTune();
			const auto& tune = kTunes[t];
			g_tune = PlaySound(tune.sound, BandPos(tune.instr), Ini("MusicVolume", 1.0f));
			g_tuneStart = Now();
			g_hadSound = g_tune.IsValid();
			double maxSecs = Ini("TuneMaxSeconds", 240.0f);
			std::uint64_t dur = 0;
			if (g_tune.IsValid()) {
				dur = g_tune.GetDuration();   // (milliseconds, it seems: only used when it looks sane)
				if (dur >= 10000 && dur <= 600000) maxSecs = (std::min)(maxSecs, dur / 1000.0 + 2.0);
			} else maxSecs = (std::min)(maxSecs, double(Ini("TuneSecondsNoSound", 90.0f)));   // sounds off: the band still "plays"
			g_until = g_tuneStart + maxSecs;
			g_phase = Phase::Playing;
			g_nextDance.clear();   // everyone starts dancing at once
			logger::info("music: tune {} ({}), sound {}, duration {}, max {:.0f} s", t, tune.name, g_tune.IsValid() ? "ok" : "none", dur, maxSecs);
		}

		void StopTune()
		{
			if (g_tune.IsValid()) g_tune.FadeOutAndRelease(800);
			g_tune = {};
		}

		void StartApplause()
		{
			StopTune();
			g_phase = Phase::Applause;
			g_until = Now() + Ini("ApplauseSeconds", 4.0f);
			const auto people = Dancers();
			for (auto* a : people) PlayIdle(a, kApplaud[RandInt(0, int(kApplaud.size()) - 1)]);
			// claps from the dance floor and the Music Hall seats (a few, spread over 2.5 s)
			std::vector<RE::NiPoint3> from;
			for (auto* a : people) { auto p = a->GetPosition(); p.z += 110.0f; from.push_back(p); }
			for (const auto& p : L::kPoi)
				if (p.kind == "music_hall_seats" || p.kind == "dance_floor") from.push_back({ p.x, p.y, 110.0f });
			const int n = int(Ini("ApplauseClaps", 8.0f));
			for (int i = 0; i < n && !from.empty(); ++i)
				g_claps.push_back({ Now() + RandReal(0.0, 2.5), from[RandInt(0, int(from.size()) - 1)] });
			logger::info("music: applause ({} people)", people.size());
		}

		void DanceWork()
		{
			const double now = Now();
			for (auto* a : Dancers()) {
				auto& next = g_nextDance[a->GetFormID()];
				if (now < next) continue;
				if (a->IsMoving() || a->IsInCombat()) { next = now + 1.0; continue; }
				// 0.1.27: a new dance as soon as the last one is about over (a Cicero dance is short: 7-10 s left gaps);
				// refused (still in the last one) = try again in half a second
				if (PlayIdle(a, kDances[RandInt(0, int(kDances.size()) - 1)])) next = now + Ini("DanceSeconds", 2.6f) + RandReal(0.0, 0.5);   // 0.1.38: tried sooner (no standing still between dances)
				else next = now + 0.5;
			}
		}

		// the band runs its idle-marker packages (navmesh, 0.1.15); if a musician has none (no path...), start the
		// instrument idle by hand (it loops)
		void BandWork()
		{
			const double now = Now();
			if (now < g_nextBandCheck) return;
			g_nextBandCheck = now + 10.0;
			for (int i = 0; i < 3; ++i) {
				auto* a = BandActor(i);
				if (!a || !a->Is3DLoaded() || a->IsDead()) continue;
				a->SetActivationBlocked(true);
				if (!a->GetCurrentPackage() && !a->IsMoving()) {
					logger::info("music: {} runs no package: instrument idle by hand", a->GetDisplayFullName());
					PlayIdle(a, kInstrStart[i]);
				}
			}
			for (auto id : kDancers)
				if (auto* a = Form<RE::Actor>(id)) a->SetActivationBlocked(true);
		}

		void Work()
		{
			const double now = Now();
			if (!InF3()) {
				if (g_phase != Phase::Off) { StopTune(); g_phase = Phase::Off; g_claps.clear(); logger::info("music: you left the Pleasure Floor"); }
				return;
			}
			if (g_phase == Phase::Off) {
				g_phase = Phase::Pause;
				g_until = now + Ini("FirstTuneDelay", 3.0f);
				g_nextBandCheck = 0;
				logger::info("music: you are on the Pleasure Floor");
			}
			BandWork();
			for (std::size_t i = 0; i < g_claps.size();) {
				if (now >= g_claps[i].at) {
					PlaySound(kClap, g_claps[i].pos, Ini("ApplauseVolume", 0.8f));
					g_claps.erase(g_claps.begin() + std::ptrdiff_t(i));
				} else ++i;
			}
			switch (g_phase) {
			case Phase::Pause:
				if (now >= g_until || g_hold) StartTune();
				break;
			case Phase::Playing:
				DanceWork();
				// the end: the sound stopped by itself (looked at after 5 s: it may need a moment to start) or the time is up
				if ((g_hadSound && now - g_tuneStart > 5.0 && (!g_tune.IsValid() || !g_tune.IsPlaying())) || now >= g_until) {
					logger::info("music: tune over after {:.0f} s ({})", now - g_tuneStart, now >= g_until ? "time" : "the sound ended");
					if (g_hold) { StopTune(); StartTune(); }   // 0.1.38: the dance contest - straight into the next tune
					else StartApplause();
				}
				break;
			case Phase::Applause:
				if (g_hold) { StartTune(); break; }
				if (now >= g_until) {
					g_phase = Phase::Pause;
					g_until = now + Ini("TunePauseSeconds", 5.0f) + RandReal(0.0, 4.0);
				}
				break;
			default: break;
			}
		}
	}

	// 0.1.40 (his test: "the bards sing with no music - just music, no voices: there are songs in the game"): the Hall, Lounge
	// and VIP musicians are no vanilla bards any more (no songs); they sit at a PlayLute / PlayFlute marker and here, while you
	// are in their room, they play vanilla's bard instrumentals (as the band), a short pause between tunes. Each room its own:
	// the Hall and the VIP Salon the lute, the Lounge the flute. ini Minstrels (1 on), MinstrelVolume, MinstrelPauseMin/Max.
	namespace
	{
		struct Minstrel { std::uint32_t ref; Instr instr; RE::BSSoundHandle tune; double until = 0, next = 0; int last = -1; };
		std::array<Minstrel, 3> g_minstrels = { { { L::kBase_ENT_BARD_HALL, kLute }, { L::kBase_ENT_BARD_LOUNGE, kFlute }, { L::kBase_ENT_BARD_VIP, kLute } } };
		void MinstrelWork()
		{
			auto*        player = RE::PlayerCharacter::GetSingleton();
			auto*        here = player ? player->GetParentCell() : nullptr;
			const double now = Now();
			for (auto& m : g_minstrels) {
				auto*      a = m.ref ? Form<RE::Actor>(m.ref) : nullptr;
				const bool on = Ini("Minstrels", 1.0f) >= 0.5f && a && here && a->GetParentCell() == here && a->Is3DLoaded() && !a->IsDead();
				if (!on) {
					if (m.tune.IsValid() && m.tune.IsPlaying()) m.tune.FadeOutAndRelease(1000);
					m.tune = {};
					m.until = 0;
					m.next = 0;
					continue;
				}
				a->SetActivationBlocked(true);
				if (m.until > 0) {   // a tune plays: until its sound ends (or TuneMaxSeconds)
					if (m.tune.IsValid() && m.tune.IsPlaying() && now < m.until) continue;
					m.until = 0;
					m.next = now + RandReal(Ini("MinstrelPauseMin", 3.0f), Ini("MinstrelPauseMax", 8.0f));
				}
				if (m.next == 0) m.next = now + 2.0;   // (just came in: a moment, then the first tune)
				if (now < m.next) continue;
				std::vector<int> mine;
				for (int i = 0; i < int(kTunes.size()); ++i)
					if (kTunes[i].instr == m.instr && i != m.last) mine.push_back(i);
				if (mine.empty()) continue;
				const int t = mine[RandInt(0, int(mine.size()) - 1)];
				m.last = t;
				auto p = a->GetPosition();
				p.z += 100.0f;
				m.tune = PlaySound(kTunes[t].sound, p, Ini("MinstrelVolume", 0.8f));
				if (!m.tune.IsValid()) { m.next = now + 30.0; continue; }
				PlayIdle(a, kInstrStart[m.instr]);   // (the instrument idle: he plays again if he stopped)
				m.until = now + Ini("TuneMaxSeconds", 240.0f);
				logger::info("music: {} plays {}", a->GetDisplayFullName(), kTunes[t].name);
			}
		}
	}

	void Tick()
	{
		if (Now() < g_nextWork) return;
		g_nextWork = Now() + 0.25;
		Work();
		MinstrelWork();   // 0.1.40
	}

	void Reset()
	{
		for (auto& m : g_minstrels) { if (m.tune.IsValid()) m.tune.FadeOutAndRelease(300); m.tune = {}; m.until = m.next = 0; }   // 0.1.40
		StopTune();
		g_phase = Phase::Off;
		g_claps.clear();
		g_nextDance.clear();
		g_order.clear();
		g_hold = false;
	}

	void Hold(bool a_on)
	{
		if (g_hold == a_on) return;
		g_hold = a_on;
		logger::info("music: {}", a_on ? "the dance contest - the band plays on" : "the dance contest is over");
		if (a_on && g_phase != Phase::Playing && g_phase != Phase::Off) StartTune();
	}

	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) return false;
		const auto id = a_ref->GetFormID();
		for (auto b : kBand)
			if (Full(b) == id) { casino::ShowHud("The band is playing. Enjoy the music!"); return true; }
		for (const auto& m : g_minstrels)   // 0.1.40
			if (m.ref && Full(m.ref) == id) { casino::ShowHud("The musician is playing. Enjoy the music!"); return true; }
		for (auto d : kDancers)
			if (Full(d) == id) { casino::ShowHud("Dancing to the music - no time to talk now."); return true; }
		return false;
	}
}
