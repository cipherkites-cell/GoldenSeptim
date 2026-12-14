// The Golden Septim: Dibella's Spring (0.1.35b). See spring.h.
#include "pch.h"
#include "layout_gen.h"
#include "voice.h"   // 0.1.37: the recorded voices
#include "spring.h"
#include "members.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <random>
#include <string>
#include <vector>

namespace casino
{
	float IniSetting(const char* a_key, float a_default);   // main.cpp
	void  ShowHud(const std::string& a_text);
	bool  TakeGold(int a_amount);
	void  AddGold(int a_amount);
	void  PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
}

namespace casino::spring
{
	namespace
	{
		namespace L = casino::layout;
		constexpr RE::FormID kBlessing = 0x0FB995;                    // AltarDibellaSpell (her shrine's blessing)
		constexpr RE::FormID kWellRested = 0x0FB984, kRested = 0x0FB981;
		constexpr RE::FormID kFadeOut = 0x0F756D, kFadeHold = 0x0F756E, kFadeBack = 0x0F756F;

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
			return b && b->GetFormID() == Full(a_local);
		}
		float GameHours()
		{
			auto* cal = RE::Calendar::GetSingleton();
			return cal ? cal->GetHoursPassed() : 0.0f;
		}
		int GameDay() { return int(GameHours() / 24.0f); }
		std::mt19937 g_rng{ std::random_device{}() };
		RE::TESImageSpaceModifier* Imod(RE::FormID a_id) { return RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(a_id); }

		// saved
		int   g_blessDay = -1;      // the game day of the last bath blessing
		float g_restUntil = 0;      // game hours: Well Rested from the massage until then (0 = none of ours)
		// not saved
		double g_bathSince = 0, g_lastTick = 0;
		int    g_massageStep = 0;
		double g_massageAt = 0;

		// ---- 0.1.36b (his wish): the locker - in the spring you wear only your underwear; what you wore (armour, clothes,
		// weapons; not rings / amulets) goes "into the locker" and is put back on when you leave. Saved (SPRG v2).
		std::vector<RE::FormID> g_locker;   // the base objects taken off
		bool                    g_inSpring = false;
		bool InSpring(RE::PlayerCharacter* a_player)
		{
			auto* cell = a_player ? a_player->GetParentCell() : nullptr;
			return cell && cell->GetFormID() == Full(L::kBase_CELL_SPRING);
		}
		bool KeepOn(RE::TESBoundObject* a_obj)   // jewellery stays on (and anything that is not armour or a weapon)
		{
			if (auto* armo = a_obj->As<RE::TESObjectARMO>()) {
				using S = RE::BGSBipedObjectForm::BipedObjectSlot;
				const bool body = armo->HasPartOf(S::kBody) || armo->HasPartOf(S::kHead) || armo->HasPartOf(S::kHair) ||
				                  armo->HasPartOf(S::kHands) || armo->HasPartOf(S::kFeet) || armo->HasPartOf(S::kForearms) ||
				                  armo->HasPartOf(S::kCalves) || armo->HasPartOf(S::kShield) || armo->HasPartOf(S::kCirclet);
				return !body && (armo->HasPartOf(S::kAmulet) || armo->HasPartOf(S::kRing));
			}
			return !a_obj->Is(RE::FormType::Weapon) && !a_obj->Is(RE::FormType::Ammo);
		}
		void Undress(RE::PlayerCharacter* a_player)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!eq) return;
			if (a_player->AsActorState() && a_player->AsActorState()->IsWeaponDrawn()) a_player->DrawWeaponMagicHands(false);
			int n = 0;
			for (auto& [obj, data] : a_player->GetInventory()) {
				auto& entry = data.second;
				if (!obj || !entry || !entry->extraLists || KeepOn(obj)) continue;
				for (auto* xl : *entry->extraLists) {
					if (!xl || !(xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft))) continue;
					eq->UnequipObject(a_player, obj, xl, 1, nullptr, true, false, false);
					if (std::find(g_locker.begin(), g_locker.end(), obj->GetFormID()) == g_locker.end()) g_locker.push_back(obj->GetFormID());
					++n;
				}
			}
			if (n) {
				casino::ShowHud("You leave your clothes and weapons in the locker. They wait for you at the door.");
				casino::voice::StaffBase(L::kBase_NPC_SPRING_ATTENDANT, L::kBase_VOICE_SPRING_LOCKER_IN, 1.0f);   // 0.1.37
				logger::info("spring: {} things into the locker", n);
			}
		}
		void Dress(RE::PlayerCharacter* a_player)
		{
			auto* eq = RE::ActorEquipManager::GetSingleton();
			if (!eq || g_locker.empty()) return;
			auto inv = a_player->GetInventory();
			int  n = 0;
			for (const auto id : g_locker) {
				auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
				const auto it = obj ? inv.find(obj) : inv.end();
				if (it == inv.end() || it->second.first <= 0) continue;   // sold / dropped meanwhile
				RE::ExtraDataList* use = nullptr;                          // (an enchanted or improved piece: its own data)
				if (auto& entry = it->second.second; entry && entry->extraLists)
					for (auto* xl : *entry->extraLists)
						if (xl && !xl->HasType(RE::ExtraDataType::kWorn) && !xl->HasType(RE::ExtraDataType::kWornLeft)) { use = xl; break; }
				eq->EquipObject(a_player, obj, use, obj->Is(RE::FormType::Ammo) ? it->second.first : 1, nullptr, true, false, false, false);
				++n;
			}
			g_locker.clear();
			if (n) casino::ShowHud("You take your things back from the locker.");
			if (n) casino::voice::StaffBase(L::kBase_NPC_SPRING_ATTENDANT, L::kBase_VOICE_SPRING_LOCKER_OUT, 1.0f);   // 0.1.37
			logger::info("spring: {} things back from the locker", n);
		}
		void LockerTick(RE::PlayerCharacter* a_player)
		{
			const bool in = InSpring(a_player);
			if (in == g_inSpring) return;
			g_inSpring = in;
			if (in && Ini("SpringUndress", 1.0f) > 0.5f) Undress(a_player);
			else if (!in) Dress(a_player);
		}

		// ---- 0.1.36b (his wish): a lute player on the pool's edge - soft lute tunes (vanilla bard instrumentals, as the
		// Music Hall band) while you are in the spring, a pause between them. ini SpringLute (1 on), SpringLuteVolume.
		RE::BSSoundHandle g_tune;
		double            g_tuneUntil = 0, g_nextTune = 0;
		int               g_lastTune = -1;
		void LuteTick([[maybe_unused]] RE::PlayerCharacter* a_player)   // (the player is not needed here: the lutist plays where he sits)
		{
			const double now = Now();
			if (!g_inSpring || Ini("SpringLute", 1.0f) < 0.5f) {
				if (g_tune.IsValid() && g_tune.IsPlaying()) g_tune.FadeOutAndRelease(1000);
				g_tuneUntil = 0;
				return;
			}
			auto* lutist = RE::TESForm::LookupByID<RE::Actor>(Full(L::kBase_ENT_SPRING_LUTIST));
			if (!lutist || !lutist->Is3DLoaded() || lutist->IsDead()) return;
			if (g_tuneUntil > 0) {   // a tune plays: until its sound ends (or TuneMaxSeconds)
				if ((g_tune.IsValid() && g_tune.IsPlaying()) && now < g_tuneUntil) return;
				g_tuneUntil = 0;
				g_nextTune = now + std::uniform_real_distribution<double>(6.0, 14.0)(g_rng);
				return;
			}
			if (now < g_nextTune) return;
			static constexpr RE::FormID kLutes[4] = { 0x10E440, 0x10E441, 0x10E442, 0x10E443 };   // MUSBardLute01-04SD (SNDR)
			int k = std::uniform_int_distribution<int>(0, 3)(g_rng);
			if (k == g_lastTune) k = (k + 1) % 4;
			g_lastTune = k;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(kLutes[k]);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio || Ini("Sounds", 1.0f) < 0.5f) { g_nextTune = now + 30.0; return; }
			g_tune = RE::BSSoundHandle();
			audio->GetSoundHandle(g_tune, form);
			if (!g_tune.IsValid()) { g_nextTune = now + 30.0; return; }
			auto p = lutist->GetPosition();
			p.z += 100.0f;
			g_tune.SetPosition(p);
			g_tune.SetVolume(std::clamp(Ini("SpringLuteVolume", 0.6f) * Ini("SoundVolume", 1.0f), 0.0f, 1.0f));
			g_tune.Play();
			if (auto* idle = RE::TESForm::LookupByID<RE::TESIdleForm>(0x096F8D))   // IdleLuteStart (she plays again)
				if (auto* proc = lutist->GetActorRuntimeData().currentProcess) proc->PlayIdle(lutist, idle, nullptr);
			g_tuneUntil = now + Ini("TuneMaxSeconds", 240.0f);
			logger::info("spring: the lute player plays tune {}", k + 1);
		}

		const L::Poi* Pool()
		{
			for (const auto& p : L::kPoi)
				if (p.cell == "CasinoSpring" && p.kind == "pool") return &p;
			return nullptr;
		}
		bool InWater(RE::PlayerCharacter* a_player)
		{
			auto* cell = a_player->GetParentCell();
			const auto* pool = Pool();
			if (!cell || !pool || cell->GetFormID() != Full(L::kBase_CELL_SPRING)) return false;
			const auto p = a_player->GetPosition();
			return std::fabs(p.x - pool->x) < pool->w * 0.5f && std::fabs(p.y - pool->y) < pool->h * 0.5f && p.z < pool->z - 5.0f;
		}
		void Cast(RE::PlayerCharacter* a_player, RE::FormID a_spell)
		{
			auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(a_spell);
			auto* caster = a_player->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
			if (spell && caster) caster->CastSpellImmediate(spell, false, a_player, 1.0f, false, 0.0f, a_player);
		}
		void AdvanceHours(float a_hours)   // (as drink.cpp: the date rolls over too)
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
		void MassageStep(RE::PlayerCharacter* a_player)
		{
			if (!g_massageStep || Now() < g_massageAt) return;
			if (g_massageStep == 1) {        // dark: an hour passes, the muscles loosen
				if (auto* h = Imod(kFadeHold)) RE::ImageSpaceModifierInstanceForm::Trigger(h, 1.0f, nullptr);
				if (auto* f = Imod(kFadeOut)) RE::ImageSpaceModifierInstanceForm::Stop(f);
				AdvanceHours((std::max)(0.0f, Ini("SpringMassageHours", 1.0f)));
				auto* rested = RE::TESForm::LookupByID<RE::SpellItem>(kRested);
				auto* well = RE::TESForm::LookupByID<RE::SpellItem>(kWellRested);
				if (rested && a_player->HasSpell(rested)) a_player->RemoveSpell(rested);
				if (well && !a_player->HasSpell(well)) a_player->AddSpell(well);
				g_restUntil = GameHours() + (std::max)(1.0f, Ini("SpringRestHours", 8.0f));
				g_massageStep = 2;
				g_massageAt = Now() + 2.0;
			} else {                         // eyes open
				if (auto* h = Imod(kFadeHold)) RE::ImageSpaceModifierInstanceForm::Stop(h);
				if (auto* b = Imod(kFadeBack)) RE::ImageSpaceModifierInstanceForm::Trigger(b, 1.0f, nullptr);
				casino::ShowHud("An hour later you get up, light as a feather. You are Well Rested.");
				casino::voice::StaffBase(L::kBase_NPC_MASSEUSE, L::kBase_VOICE_MASSAGE_DONE, 1.0f);   // 0.1.37
				g_massageStep = 0;
			}
		}
	}

	void Tick()
	{
		const double now = Now();
		if (now - g_lastTick < 0.25) return;
		const double dt = g_lastTick > 0 ? (std::min)(now - g_lastTick, 1.0) : 0.0;
		g_lastTick = now;
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || !player->Is3DLoaded()) return;
		MassageStep(player);
		LockerTick(player);   // 0.1.36b
		LuteTick(player);     // 0.1.36b
		// the massage's Well Rested ends
		if (g_restUntil > 0 && GameHours() >= g_restUntil) {
			if (auto* well = RE::TESForm::LookupByID<RE::SpellItem>(kWellRested); well && player->HasSpell(well)) player->RemoveSpell(well);
			g_restUntil = 0;
		}
		// the bath
		if (!InWater(player)) { g_bathSince = 0; return; }
		g_bathSince += dt;
		if (g_blessDay == GameDay() || g_bathSince < Ini("SpringBathSeconds", 20.0f)) return;
		g_blessDay = GameDay();
		Cast(player, kBlessing);
		casino::ShowHud("The warm water of the spring soothes you. Dibella blesses you.");
		logger::info("spring: the bath blessing (day {})", g_blessDay);
	}

	// 1.07 (his wish: the hosts talk first): the masseuse's "I'd like a massage" answer starts it, as the mat does
	bool IsMasseuse(RE::TESObjectREFR* a_ref)   // (by her base, or her name: a templated NPC can get a runtime copy of her base)
	{
		if (!a_ref || a_ref->GetFormType() != RE::FormType::ActorCharacter) return false;
		if (IsBase(a_ref, L::kBase_NPC_MASSEUSE)) return true;
		const char* nm = a_ref->GetDisplayFullName();
		return nm && _stricmp(nm, "Masseuse") == 0;
	}
	void StartMassage()
	{
		if (g_massageStep) return;
		const int price = int(Ini("SpringMassagePrice", 50.0f));
		if (!casino::TakeGold(price)) { casino::ShowHud(std::format("A massage is {} gold.", price)); return; }
		casino::members::AddWagered(price);
		casino::ShowHud("You lie down on the mat. Warm oil, strong hands...");
		casino::voice::StaffBase(L::kBase_NPC_MASSEUSE, L::kBase_VOICE_MASSAGE_DURING, 1.0f);   // 0.1.37
		if (auto* f = Imod(kFadeOut)) RE::ImageSpaceModifierInstanceForm::Trigger(f, 1.0f, nullptr);
		g_massageStep = 1;
		g_massageAt = Now() + 2.5;
		logger::info("spring: a massage ({} gold)", price);
	}
	bool OnActivate(RE::TESObjectREFR* a_ref)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!a_ref || !player) return false;
		if (IsBase(a_ref, L::kBase_MASSAGEMAT)) {
			StartMassage();
			return true;
		}
		if (IsBase(a_ref, L::kBase_DIBELLASTATUE)) {
			const int coin = (std::max)(1, int(Ini("SpringOfferingGold", 5.0f)));
			if (!casino::TakeGold(coin)) { casino::ShowHud(std::format("You have no {} gold to offer.", coin)); return true; }
			if (const auto* pool = Pool()) casino::PlaySoundAt({ pool->x, pool->y, pool->z }, L::kBase_SND_SPRING_SPLASH);
			const int roll = std::uniform_int_distribution<int>(1, 100)(g_rng);
			const int bigChance = int(Ini("SpringOfferingBigChance", 2.0f)), smallChance = int(Ini("SpringOfferingSmallChance", 10.0f));   // ("small" is a Windows macro)
			int back = 0;
			if (roll <= bigChance) back = coin * 20;
			else if (roll <= bigChance + smallChance) back = coin * 4;
			if (back > 0) {
				casino::AddGold(back);
				casino::members::AddWon(back, "Dibella's Spring");
				casino::ShowHud(back >= coin * 20 ? std::format("Dibella smiles on you! Gold glints in the water: {} gold.", back)
				                                  : std::format("The water gives something back: {} gold.", back));
			} else casino::ShowHud(std::format("Your {} gold sinks into the warm water. Dibella listens.", coin));
			return true;
		}
		return false;
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc->OpenRecord(kSaveRecord, 2)) return;   // 0.1.36b: v2 = + the locker
		const std::int32_t day = g_blessDay;
		a_intfc->WriteRecordData(day);
		const float until = g_restUntil;
		a_intfc->WriteRecordData(until);
		const std::uint32_t n = std::uint32_t(g_locker.size());
		a_intfc->WriteRecordData(n);
		for (const auto id : g_locker) a_intfc->WriteRecordData(id);
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
	{
		std::int32_t day = -1;
		float        until = 0;
		a_intfc->ReadRecordData(day);
		a_intfc->ReadRecordData(until);
		g_blessDay = day;
		g_restUntil = until;
		g_locker.clear();
		if (a_version >= 2) {
			std::uint32_t n = 0;
			a_intfc->ReadRecordData(n);
			for (std::uint32_t i = 0; i < n && i < 512; ++i) {
				RE::FormID id = 0, now = 0;
				a_intfc->ReadRecordData(id);
				if (a_intfc->ResolveFormID(id, now)) g_locker.push_back(now);
			}
		}
		g_inSpring = !g_locker.empty();   // saved in the spring: the clothes come back once you are out of it
	}
	void Reset()
	{
		g_blessDay = -1;
		g_restUntil = 0;
		g_bathSince = 0;
		g_massageStep = 0;
		g_locker.clear();
		g_inSpring = false;
		g_tuneUntil = 0;
		g_nextTune = 0;
	}
}
