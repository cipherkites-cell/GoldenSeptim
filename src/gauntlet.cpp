// The Golden Septim: the Gauntlet (1.06). See gauntlet.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "layout_gen.h"
#include "gauntlet.h"
#include "fights.h"
#include "members.h"
#include "crowd.h"
#include "extras.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace casino   // main.cpp
{
	void ShowHud(const std::string& a_text);
	float IniSetting(const char* a_key, float a_default);
	int  Gold();
	bool TakeGold(int a_amount);
	void AddGold(int a_amount);
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);
	MAGELIGHT_API::ModId  UiMod();
	MAGELIGHT_API::Result CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);
	void RunGame(std::function<void()> a_task);
	void PlaySoundAt(const RE::NiPoint3& a_at, std::uint32_t a_local);
}

namespace casino::pit::gauntlet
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
		std::mt19937 g_rng{ std::random_device{}() };
		float        Ini(const char* a_key, float a_default) { return casino::IniSetting(a_key, a_default); }
		template <class T>
		T* Form(std::uint32_t a_local)
		{
			const auto id = a_local ? casino::FastFormID(a_local, L::kPlugin) : 0;
			return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
		}
		void Say(const std::string& a_text) { if (!casino::extras::Toast(a_text)) casino::ShowHud(a_text); }
		RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }
		// (health through AsActorValueOwner: see fights.cpp, the 0.1.21c crash fix)
		float Health(RE::Actor* a) { return a ? a->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f; }
		float MaxHealth(RE::Actor* a) { return a ? a->GetActorValueMax(RE::ActorValue::kHealth) : 1.0f; }
		void  HealTo(RE::Actor* a, float a_frac)
		{
			if (!a) return;
			const float want = a_frac * MaxHealth(a), cur = Health(a);
			if (cur < want) a->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, want - cur);
		}
		void SetEssential(RE::Actor* a, bool a_on)
		{
			if (!a) return;
			auto& f = a->GetActorRuntimeData().boolFlags;
			if (a_on) f.set(true, RE::Actor::BOOL_FLAGS::kEssential);
			else f.reset(RE::Actor::BOOL_FLAGS::kEssential);
			if (a->IsPlayerRef()) casino::fights::PlayerBaseEssential(a_on);   // 1.06: he died in a run (the runtime flag alone)
		}
		bool IsEssential(RE::Actor* a) { return a && a->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential); }

		// ---------------------------------------------------------------- the waves (the game's levelled undead: your level)
		// melee only (no archers or spell casters: their shots would fly over the fence into the crowd)
		constexpr RE::FormID kSkeleton = 0x0BCCC7;    // LvlSkeletonMeleeMixed
		constexpr RE::FormID kDraugr1H = 0x055953;    // LvlDraugrMelee1HMale
		constexpr RE::FormID kDraugr2H = 0x01E7AD;    // LvlDraugrMelee2HMale
		constexpr RE::FormID kDraugrAll = 0x055954;   // LvlDraugrMeleeAllMale
		constexpr RE::FormID kBerserker = 0x055956;   // LvlDraugrMelee2HBerserkerMale
		constexpr RE::FormID kDefender = 0x055957;    // LvlDraugrMelee1HDefenderMale
		struct Wave { std::vector<RE::FormID> who; const char* name; };
		const std::array<Wave, 5>& Waves()
		{
			static const std::array<Wave, 5> w = { {
				{ { kSkeleton, kSkeleton, kSkeleton }, "Bones" },
				{ { kDraugr1H, kDraugr1H, kSkeleton }, "The Restless" },
				{ { kDraugr2H, kDraugr1H, kDefender, kSkeleton }, "The Barrow Guard" },
				{ { kDraugrAll, kDraugrAll, kDraugr2H, kDefender }, "The Deathless" },
				{ { kBerserker, kBerserker, kDraugrAll, kDefender, kDraugr2H }, "The Pitmaster's Champions" },
			} };
			return w;
		}
		constexpr int kWaves = 5;
		constexpr std::array<int, 5> kPayDefault = { 6, 13, 22, 35, 60 };   // tenths of the entry after each wave
		int PayTenths(int a_wave)   // 1..5
		{
			const auto key = std::format("GauntletPay{}", a_wave);
			return (std::max)(0, int(std::lround(Ini(key.c_str(), float(kPayDefault[std::clamp(a_wave, 1, 5) - 1])))));
		}
		constexpr RE::FormID kRiseArt = 0x075271;     // ReanimateTargetFX
		constexpr RE::FormID kPortalSound = 0x04E792; // MAGConjurePortalSD
		constexpr RE::FormID kHealShader = 0x10CDC9;  // HealCircleFXS
		void SoundAt(RE::FormID a_sndr, const RE::NiPoint3& a_at)
		{
			if (Ini("Sounds", 1.0f) < 0.5f) return;
			auto* form = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(a_sndr);
			auto* audio = RE::BSAudioManager::GetSingleton();
			if (!form || !audio) return;
			RE::BSSoundHandle h;
			audio->GetSoundHandle(h, form);
			if (!h.IsValid()) return;
			h.SetPosition(a_at);
			h.SetVolume(std::clamp(Ini("SoundVolume", 1.0f), 0.0f, 1.0f));
			h.Play();
		}

		// ---------------------------------------------------------------- the run
		enum class Phase { None, Enter, Banner, Fight, Cleared, Choice, Down, Out };
		struct Run
		{
			Phase phase = Phase::None;
			int   entry = 0, wave = 0, bank = 0;     // wave: the one being fought (1..5); bank: what you take if you stop now
			double at = 0, checkAt = 0;
			bool  wasEssential = false, flagPending = false;
			std::vector<RE::ActorHandle> foes;
			std::string banner;                      // the HUD's big line (with an event counter)
			int   bannerN = 0;
		} g_run;

		RE::TESObjectREFR* Mark(std::uint32_t a_local) { return Form<RE::TESObjectREFR>(a_local); }
		RE::TESObjectCELL* PitCell() { auto* m = Mark(L::kBase_PITMARK_A); return m ? m->GetParentCell() : nullptr; }
		bool PlayerInPit() { auto* p = Player(); auto* c = PitCell(); return p && c && p->GetParentCell() == c; }
		RE::NiPoint3 Middle()
		{
			auto* a = Mark(L::kBase_PITMARK_A); auto* b = Mark(L::kBase_PITMARK_B);
			if (!a || !b) return {};
			const auto p = a->GetPosition(), q = b->GetPosition();
			return { (p.x + q.x) / 2, (p.y + q.y) / 2, p.z };
		}
		void Banner(std::string a_text) { g_run.banner = std::move(a_text); ++g_run.bannerN; }

		// ---------------------------------------------------------------- 1.06: the Pit's own gear (his wish: "premade armor
		// and weapons ... default iron armor ... choices sword and shield, 2 hand sword, hammer and axe ... no ranged, and
		// disable magic"). At the start your worn armour, your hands and your shout are noted; you get the Pit's iron armour
		// and the weapon you picked (lent: added now, taken back at the end), spells and shouts are off while you fight -
		// anything else you put in your hands goes back to the Pit's weapon. At the end your own gear goes back on.
		constexpr RE::FormID kIronHelmet = 0x012E4D, kIronCuirass = 0x012E49, kIronGauntlets = 0x012E46, kIronBoots = 0x012E4B, kIronShield = 0x012EB6;
		struct KitDef { const char* name; RE::FormID weapon; bool shield; };
		constexpr std::array<KitDef, 6> kKits = { {
			{ "Sword and shield", 0x012EB7, true },      // IronSword
			{ "Mace and shield", 0x013982, true },       // IronMace
			{ "War axe and shield", 0x013790, true },    // IronWarAxe
			{ "Greatsword", 0x01359D, false },           // IronGreatsword
			{ "Warhammer", 0x013981, false },            // IronWarhammer
			{ "Battleaxe", 0x013980, false },            // IronBattleaxe
		} };
		struct Kit
		{
			bool                                active = false;
			int                                 kind = 0;
			std::vector<RE::TESBoundObject*>    lent;        // what we added (taken back at the end)
			std::vector<RE::TESBoundObject*>    worn;        // your armour before
			RE::TESForm*                        right = nullptr;
			RE::TESForm*                        left = nullptr;
			RE::TESForm*                        power = nullptr;
			double                              checkAt = 0;
			bool                                offPending = false;   // (left the Pit: the gear goes back once you have arrived)
		} g_kit;
		double g_kitOffAt = 0;   // 1.07: when your own gear went back on (your essential flag waits FightSafeSeconds after it)
		// 1.07 (known since 1.06: "a save made during a Gauntlet run keeps the lent iron gear in your bag"): the run's gear is
		// saved; after the load the Pit takes its iron back and your own armour and weapons go on again (LoadedTick)
		struct Loaded
		{
			std::vector<RE::FormID> lent, worn;
			RE::FormID              right = 0, left = 0;
			bool                    pending = false;
		} g_loaded;
		template <class T>
		T* Vanilla(RE::FormID a_id) { return RE::TESForm::LookupByID<T>(a_id); }
		void Equip(RE::Actor* a, RE::TESBoundObject* o)
		{
			if (auto* em = RE::ActorEquipManager::GetSingleton(); em && a && o) em->EquipObject(a, o, nullptr, 1, nullptr, true, false, false, false);
		}
		void KitOn(int a_kind)
		{
			auto* p = Player();
			if (!p || g_kit.active || Ini("GauntletGear", 1.0f) < 0.5f) return;
			g_kit = {};
			g_kit.kind = std::clamp(a_kind, 0, int(kKits.size()) - 1);
			for (auto& [obj, data] : p->GetInventory())
				if (obj && obj->Is(RE::FormType::Armor) && data.second && data.second->IsWorn()) g_kit.worn.push_back(obj);
			g_kit.right = p->GetEquippedObject(false);
			g_kit.left = p->GetEquippedObject(true);
			g_kit.power = p->GetActorRuntimeData().selectedPower;
			const auto& k = kKits[g_kit.kind];
			std::vector<RE::FormID> ids = { kIronHelmet, kIronCuirass, kIronGauntlets, kIronBoots, k.weapon };
			if (k.shield) ids.push_back(kIronShield);
			for (auto id : ids)
				if (auto* o = Vanilla<RE::TESBoundObject>(id)) { p->AddObjectToContainer(o, nullptr, 1, nullptr); g_kit.lent.push_back(o); Equip(p, o); }
			p->GetActorRuntimeData().selectedPower = nullptr;   // (no shouts, no powers)
			g_kit.active = true;
			logger::info("gauntlet: the Pit's gear on - iron armour and {}", k.name);
		}
		void KitOff();
		void KitTick()   // the Pit's weapon in your hands, no spells, no shout
		{
			auto* p = Player();
			if (!g_kit.active || !p) return;
			// 1.06 (deep check: the crash after a beast fight came from changes while rooms change): the gear swap after
			// leaving the Pit waits for the next room - no loading screen, you are drawn
			if (g_kit.offPending) {
				auto* ui = RE::UI::GetSingleton();
				if (ui && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) && p->Is3DLoaded()) KitOff();
				return;
			}
			const double now = Now();
			if (now < g_kit.checkAt) return;
			g_kit.checkAt = now + 0.5;
			const auto& k = kKits[g_kit.kind];
			auto* w = Vanilla<RE::TESBoundObject>(k.weapon);
			auto* sh = Vanilla<RE::TESBoundObject>(kIronShield);
			if (w && p->GetEquippedObject(false) != w) Equip(p, w);
			if (k.shield && sh && p->GetEquippedObject(true) != sh) {
				auto* l = p->GetEquippedObject(true);
				if (!l || l->Is(RE::FormType::Spell) || l->Is(RE::FormType::Scroll) || l->Is(RE::FormType::Weapon) || l->Is(RE::FormType::Light)) Equip(p, sh);
			}
			if (!k.shield) {
				auto* l = p->GetEquippedObject(true);
				if (l && l != w && (l->Is(RE::FormType::Spell) || l->Is(RE::FormType::Scroll))) Equip(p, w);
			}
			p->GetActorRuntimeData().selectedPower = nullptr;
		}
		void KitOff()
		{
			auto* p = Player();
			if (!g_kit.active || !p) { g_kit = {}; return; }
			auto* em = RE::ActorEquipManager::GetSingleton();
			for (auto* o : g_kit.lent) {
				if (em) em->UnequipObject(p, o, nullptr, 1, nullptr, true, false, false);
				p->RemoveItem(o, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			}
			for (auto* o : g_kit.worn) Equip(p, o);
			if (g_kit.right && g_kit.right->Is(RE::FormType::Spell)) { if (em) em->EquipSpell(p, g_kit.right->As<RE::SpellItem>(), nullptr); }
			else if (auto* o = g_kit.right ? g_kit.right->As<RE::TESBoundObject>() : nullptr; o && !g_kit.right->Is(RE::FormType::Scroll)) Equip(p, o);
			if (g_kit.left && g_kit.left->Is(RE::FormType::Spell) && em) {
				if (auto* lh = Vanilla<RE::BGSEquipSlot>(0x013F43)) em->EquipSpell(p, g_kit.left->As<RE::SpellItem>(), lh);   // LeftHand
			} else if (auto* o = g_kit.left ? g_kit.left->As<RE::TESBoundObject>() : nullptr; o && o != g_kit.right && !g_kit.left->Is(RE::FormType::Scroll)) Equip(p, o);
			if (g_kit.power && em) {
				if (auto* sh = g_kit.power->As<RE::TESShout>()) em->EquipShout(p, sh);
				else if (auto* sp = g_kit.power->As<RE::SpellItem>()) em->EquipSpell(p, sp, nullptr);
			}
			logger::info("gauntlet: the Pit's gear back, yours on again ({} armour pieces)", g_kit.worn.size());
			g_kit = {};
			g_kitOffAt = Now();   // 1.07
		}
		// one plain piece of the Pit's taken back (never an enchanted or improved one of yours)
		void TakeOnePlain(RE::Actor* a_act, RE::TESBoundObject* a_obj)
		{
			if (!a_act || !a_obj) return;
			auto inv = a_act->GetInventory();
			const auto it = inv.find(a_obj);
			if (it == inv.end() || it->second.first <= 0) return;
			RE::ExtraDataList* use = nullptr;
			int special = 0;
			if (auto& entry = it->second.second; entry && entry->extraLists)
				for (auto* xl : *entry->extraLists) {
					if (!xl) continue;
					if (xl->HasType(RE::ExtraDataType::kEnchantment) || xl->HasType(RE::ExtraDataType::kHealth)) special += (std::max)(1, int(xl->GetCount()));
					else if (!use || xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft)) use = xl;
				}
			if (it->second.first - special <= 0) return;
			a_act->RemoveItem(a_obj, 1, RE::ITEM_REMOVE_REASON::kRemove, use, nullptr);
		}
		void LoadedTick()
		{
			if (!g_loaded.pending) return;
			auto* p = Player();
			auto* ui = RE::UI::GetSingleton();
			if (!p || !p->Is3DLoaded() || !ui || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) || g_kit.active) return;
			g_loaded.pending = false;
			for (const auto id : g_loaded.lent) TakeOnePlain(p, Vanilla<RE::TESBoundObject>(id));
			for (const auto id : g_loaded.worn) if (auto* o = RE::TESForm::LookupByID<RE::TESBoundObject>(id)) Equip(p, o);
			for (const auto id : { g_loaded.right, g_loaded.left })
				if (auto* f = id ? RE::TESForm::LookupByID(id) : nullptr; f && !f->Is(RE::FormType::Spell) && !f->Is(RE::FormType::Scroll))
					if (auto* o = f->As<RE::TESBoundObject>()) Equip(p, o);
			logger::info("gauntlet: the save was made during a run - the Pit's gear taken back ({} pieces), yours on again ({} armour pieces)",
				g_loaded.lent.size(), g_loaded.worn.size());
			g_loaded = {};
		}
		int Alive()
		{
			int n = 0;
			for (auto& h : g_run.foes) if (auto a = h.get(); a && !a->IsDead() && !a->IsDisabled()) ++n;
			return n;
		}
		void ClearFoes()
		{
			for (auto& h : g_run.foes)
				if (auto a = h.get(); a) {
					if (!a->IsDead()) a->StopCombat();
					a->Disable();
					a->SetDelete(true);
				}
			g_run.foes.clear();
		}
		void SpawnWave(int a_wave)
		{
			const auto& w = Waves()[std::clamp(a_wave, 1, kWaves) - 1];
			const std::uint32_t marks[3] = { L::kBase_PITMARK_D, L::kBase_PITMARK_A, L::kBase_PITMARK_B };
			const int extra = (std::max)(0, int(Ini("GauntletWaveSize", 0.0f)));   // (more of the wave's first kind)
			std::vector<RE::FormID> who = w.who;
			for (int i = 0; i < extra; ++i) who.push_back(w.who[0]);
			auto* player = Player();
			for (std::size_t i = 0; i < who.size(); ++i) {
				auto* mark = Mark(marks[i % 3]);
				auto* base = RE::TESForm::LookupByID<RE::TESBoundObject>(who[i]);
				if (!mark || !base) continue;
				auto ref = mark->PlaceObjectAtMe(base, false);
				auto* a = ref ? ref->As<RE::Actor>() : nullptr;
				if (!a) continue;
				const auto  c = mark->GetPosition();
				const float off = (float(i / 3) - 0.5f) * 110.0f;
				const float yaw = mark->GetAngleZ();
				a->SetPosition({ c.x + std::cos(yaw) * off, c.y - std::sin(yaw) * off, c.z + 10.0f }, true);
				a->SetHeading(yaw);
				if (auto* av = a->AsActorValueOwner()) av->SetActorValue(RE::ActorValue::kConfidence, 4.0f);   // they never flee
				if (auto* art = RE::TESForm::LookupByID<RE::BGSArtObject>(kRiseArt)) a->ApplyArtObject(art, 3.0f);   // they rise in a glow
				if (player) a->StartCombat(player);
				g_run.foes.push_back(a->GetHandle());
			}
			SoundAt(kPortalSound, Middle());
			logger::info("gauntlet: wave {} ({}) - {} undead", a_wave, w.name, g_run.foes.size());
		}
		std::vector<RE::ActorHandle> g_leftover;   // (left behind when you left the cell: taken away on your next visit)
		void ForgetFoes()
		{
			for (auto& h : g_run.foes) g_leftover.push_back(h);
			g_run.foes.clear();
		}
		void ToExit()
		{
			auto* p = Player();
			if (auto* m = Mark(L::kBase_PITEXIT); p && m) p->MoveTo(m);
		}
		// you are out of the pit: the flag back once you stand (PlayerFlagTick as in fights.cpp)
		// 1.06 (his test: after the Gauntlet "some npcs became aggressive and killed me"): when a run ends nobody in the Pit
		// stays angry at you - everyone who is fighting you stops, and your weapon goes back on your belt
		void CalmRoom()
		{
			auto* p = Player();
			auto* cell = PitCell();
			if (!p || !cell) return;
			int n = 0;
			cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				auto* a = a_ref ? a_ref->As<RE::Actor>() : nullptr;
				if (a && a != p && !a->IsDead() && a->IsInCombat()) {
					auto t = a->GetActorRuntimeData().currentCombatTarget.get();
					if (!t || t.get() == p) { a->StopCombat(); ++n; }
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			if (p->IsInCombat()) p->StopCombat();
			if (auto* st = p->AsActorState(); st && st->IsWeaponDrawn()) p->DrawWeaponMagicHands(false);
			if (n) logger::info("gauntlet: {} in the Pit were still fighting you - they stop", n);
		}
		void EndRun(const char* a_why)
		{
			ClearFoes();
			KitOff();   // 1.06
			CalmRoom();   // 1.06
			ToExit();
			logger::info("gauntlet: over ({}), wave {}, bank {}", a_why, g_run.wave, g_run.bank);
			g_run.flagPending = true;
			g_run.phase = Phase::Out;
			g_run.at = Now();
		}
		void TakeBank(bool a_champion)
		{
			auto& r = g_run;
			if (r.bank > 0) {
				casino::AddGold(r.bank);
				if (r.bank > r.entry) casino::members::AddWon(r.bank - r.entry, "the Gauntlet");
			}
			casino::crowd::Cheer(Middle(), a_champion ? 2 : 1, true);
			if (a_champion) casino::extras::BigCall("Champion of the Gauntlet!", std::format("{} gold", r.bank));
			Say(a_champion ? std::format("Five waves! The Pit roars for you. You take the Champion's purse: {} gold.", r.bank)
			               : std::format("You walk out of the Gauntlet with {} gold.", r.bank));
		}

		// ---------------------------------------------------------------- the pages: the HUD and the choice between waves
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_hud = 0, g_choice = 0;
		bool                     g_hudReady = false, g_hudShown = false, g_choiceReady = false, g_choiceOpen = false;
		double                   g_hudAt = 0;
		void Hud(bool a_force = false)
		{
			if (!g_ui || !g_hud || !g_hudReady) return;
			const bool on = g_run.phase != Phase::None && g_run.phase != Phase::Out;
			if (on != g_hudShown) { g_ui->ShowView(g_hud, on); g_hudShown = on; }
			if (!on) return;
			const double now = Now();
			if (!a_force && now < g_hudAt) return;
			g_hudAt = now + 0.2;
			auto* p = Player();
			const int next = g_run.wave < kWaves ? int(std::lround(double(g_run.entry) * PayTenths(g_run.wave + 1) / 10.0)) : 0;
			const std::string json = std::format(R"({{"wave":{},"waves":{},"name":"{}","left":{},"bank":{},"next":{},"hp":{:.3f},"banner":"{}","bn":{}}})",
				g_run.wave, kWaves, g_run.wave >= 1 ? Waves()[g_run.wave - 1].name : "", Alive(), g_run.bank, next,
				p ? std::clamp(Health(p) / MaxHealth(p), 0.0f, 1.0f) : 1.0f, g_run.banner, g_run.bannerN);
			g_ui->InvokeJS(g_hud, ("window.gsGaunt && window.gsGaunt(" + json + ")").c_str());
		}
		void CloseChoice()
		{
			if (!g_ui || !g_choice) return;
			const bool was = g_choiceOpen;
			g_choiceOpen = false;   // (first: the UIModeExited of this release is not taken as Escape)
			if (was && g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_ui->ShowView(g_choice, false);
		}
		void OpenChoice()
		{
			if (!g_ui || !g_choice || !g_choiceReady) return;
			const int next = int(std::lround(double(g_run.entry) * PayTenths(g_run.wave + 1) / 10.0));
			const std::string json = std::format(R"({{"wave":{},"waves":{},"bank":{},"next":{},"nextName":"{}"}})", g_run.wave, kWaves, g_run.bank, next,
				g_run.wave < kWaves ? Waves()[g_run.wave].name : "");
			g_ui->InvokeJS(g_choice, ("window.gsGChoice && window.gsGChoice(" + json + ")").c_str());
			g_ui->ShowView(g_choice, true);
			if (g_ui->RequestUIMode(g_choice, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_choice, false); return; }
			g_choiceOpen = true;
		}
		void Choose(bool a_on)
		{
			if (g_run.phase != Phase::Choice) return;
			CloseChoice();
			if (a_on) {
				++g_run.wave;
				g_run.phase = Phase::Banner;
				g_run.at = Now() + 3.0;
				Banner(std::format("Wave {}: {}", g_run.wave, Waves()[g_run.wave - 1].name));
			} else {
				TakeBank(false);
				EndRun("you took your winnings");
			}
		}
		ML::ViewId MakeView(const wchar_t* a_file, const char* a_name, bool a_hud)
		{
			wchar_t exe[MAX_PATH]{};
			::GetModuleFileNameW(nullptr, exe, MAX_PATH);
			const auto u = (std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / a_file).u8string();
			const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
			ML::ViewDesc vd{};
			vd.size = sizeof(vd);
			vd.name = a_name;
			vd.htmlPath = page.c_str();
			vd.fullscreen = true;
			vd.clickThrough = a_hud;
			vd.startVisible = false;
			vd.layer = a_hud ? ML::Layer::Hud : ML::Layer::Popup;
			ML::ViewId id = 0;
			if (casino::CreateView(casino::UiMod(), &vd, &id) != ML::Result::Ok || !id) {
				logger::error("gauntlet: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
				return 0;
			}
			logger::info("Magelight UI: {}", page);
			return id;
		}
	}

	bool Busy() { return g_run.phase != Phase::None && g_run.phase != Phase::Out; }

	int CleanLeftovers()
	{
		int n = 0;
		for (auto& h : g_leftover)
			if (auto a = h.get(); a && !a->IsDisabled()) { a->Disable(); a->SetDelete(true); ++n; }
		g_leftover.clear();
		return n;
	}

	std::string CardJson()
	{
		std::string pays, names;
		for (int w = 1; w <= kWaves; ++w) {
			pays += std::format("{}{}", w > 1 ? "," : "", PayTenths(w));
			names += std::format(R"({}"{}")", w > 1 ? "," : "", Waves()[w - 1].name);
		}
		std::string kits;
		for (std::size_t i = 0; i < kKits.size(); ++i) kits += std::format(R"({}"{}")", i ? "," : "", kKits[i].name);
		return std::format(R"({{"pays":[{}],"names":[{}],"kits":[{}],"gear":{},"busy":{}}})", pays, names, kits, Ini("GauntletGear", 1.0f) >= 0.5f ? "true" : "false",
			Busy() ? "true" : "false");
	}

	std::string Start(int a_entry, int a_kit)
	{
		if (Busy()) return "The Gauntlet is running.";
		if (Ini("GauntletEnable", 1.0f) < 0.5f) return "No Gauntlet tonight.";
		auto* p = Player();
		if (!p || !Mark(L::kBase_PITMARK_C) || !Mark(L::kBase_PITEXIT)) return "The pit is not ready (plugin out of date?).";
		if (a_entry <= 0) return "Choose your entry.";
		if (a_entry > casino::members::FightMax()) return std::format("Your limit here is {} gold.", casino::members::FightMax());
		if (!casino::members::CanPlay(a_entry, true)) return "-";
		if (!casino::TakeGold(a_entry)) return "You do not have that much gold.";
		casino::members::AddWagered(a_entry);
		bool wasEss = IsEssential(p);
		bool held = false;   // 1.07: right after a bout the bout's flag is taken over (its real value, no late put-back)
		if (casino::fights::TakeOverPlayerFlag(held)) wasEss = held;
		g_run = {};
		g_run.entry = a_entry;
		g_run.wave = 1;
		g_run.wasEssential = wasEss;
		SetEssential(p, true);   // his rule: you go down, you do not die
		HealTo(p, 1.0f);
		p->MoveTo(Mark(L::kBase_PITMARK_C));
		KitOn(a_kit);   // 1.06: the Pit's iron gear and the weapon you picked
		g_run.phase = Phase::Banner;
		g_run.at = Now() + 4.0;
		Banner(std::format("Wave 1: {}", Waves()[0].name));
		logger::info("gauntlet: you enter (entry {})", a_entry);
		casino::crowd::Cheer(Middle(), 1, true);
		Hud(true);
		return {};
	}

	void Tick()
	{
		auto&        r = g_run;
		const double now = Now();
		auto*        p = Player();
		KitTick();   // 1.06 (first: it also swaps the gear back after you left the Pit, when the run is already over)
		LoadedTick();   // 1.07
		if (r.phase == Phase::None) { Hud(); return; }
		if (r.phase == Phase::Out) {   // your essential flag back once you are on your feet
			auto* st = p ? p->AsActorState() : nullptr;
			// 1.07 (a player died after a fight when his own armour went back on): still safe until your own gear is back
			// on and FightSafeSeconds (5) after that; then healed to FightPlayerHealTo of your health with your gear on
			if (r.flagPending && p && !(st && st->IsBleedingOut()) && !g_kit.active && now - g_kitOffAt >= Ini("FightSafeSeconds", 5.0f)) {
				HealTo(p, Ini("FightPlayerHealTo", 0.3f));
				SetEssential(p, r.wasEssential); casino::fights::PlayerBaseEssential(false);
				r.flagPending = false;
			}
			if (!r.flagPending) r = {};
			Hud();
			return;
		}
		if (!p) return;
		if (!PlayerInPit()) {   // (left the cell some other way: the run is over, nothing paid; no deleting while rooms change)
			ForgetFoes();
			if (g_kit.active) g_kit.offPending = true;   // 1.06: KitTick swaps the gear back once you have arrived
			r.flagPending = true;
			r.phase = Phase::Out;
			Hud();
			return;
		}
		// down: at GauntletEndHealth, or bleeding out
		if (r.phase == Phase::Fight || r.phase == Phase::Banner || r.phase == Phase::Cleared) {
			auto*       st = p->AsActorState();
			const bool  bleeding = st && st->IsBleedingOut();
			const float end = std::clamp(Ini("GauntletEndHealth", 0.10f), 0.0f, 0.9f);
			if (bleeding || Health(p) <= end * MaxHealth(p)) {
				ClearFoes();
				if (!bleeding) p->NotifyAnimationGraph("BleedOutStart");
				r.phase = Phase::Down;
				r.at = now + std::clamp(double(Ini("GauntletDownSeconds", 4.0f)), 1.0, 15.0);
				Banner("You are down!");
				Say(r.bank > 0 ? std::format("You fall in wave {}. The {} gold you had won stays in the Pit.", r.wave, r.bank)
				               : std::format("You fall in wave {}.", r.wave));
				casino::crowd::Cheer(Middle(), 1, true);
				Hud(true);
				return;
			}
		}
		switch (r.phase) {
		case Phase::Banner:
			if (now >= r.at) {
				SpawnWave(r.wave);
				r.phase = Phase::Fight;
				if (Ini("GauntletDrawWeapon", 1.0f) >= 0.5f) p->DrawWeaponMagicHands(true);   // 1.06: weapon out when the wave comes
				r.checkAt = now + 1.0;
				casino::PlaySoundAt(Middle(), L::kBase_SND_FIGHT_GONG);
			}
			break;
		case Phase::Fight:
			if (Alive() == 0) {
				r.bank = int(std::lround(double(r.entry) * PayTenths(r.wave) / 10.0));
				r.phase = Phase::Cleared;
				r.at = now + 2.5;
				Banner(std::format("Wave {} cleared!", r.wave));
				casino::crowd::Cheer(Middle(), r.wave >= 4 ? 2 : 1, true);
				break;
			}
			if (now >= r.checkAt) {   // every undead on you (never on the crowd)
				r.checkAt = now + 1.0;
				for (auto& h : r.foes) {
					auto a = h.get();
					if (!a || a->IsDead()) continue;
					auto cur = a->GetActorRuntimeData().currentCombatTarget.get();
					if (!cur || cur.get() != p) { if (a->IsInCombat()) a->StopCombat(); a->StartCombat(p); }
				}
			}
			break;
		case Phase::Cleared:
			if (now >= r.at) {
				ClearFoes();   // the fallen are taken away
				// the rest: the Pitmaster's healer
				HealTo(p, std::clamp(Health(p) / MaxHealth(p) + Ini("GauntletRestHeal", 0.35f), 0.0f, 1.0f));
				if (auto* sh = RE::TESForm::LookupByID<RE::TESEffectShader>(kHealShader)) p->ApplyEffectShader(sh, 2.0f);
				if (r.wave >= kWaves) { TakeBank(true); EndRun("champion"); break; }
				r.phase = Phase::Choice;
				OpenChoice();
				if (!g_choiceOpen) Choose(false);   // (no page: you take the bank)
			}
			break;
		case Phase::Down:
			if (now >= r.at) {
				p->NotifyAnimationGraph("BleedOutStop");
				HealTo(p, Ini("FightPlayerHealTo", 0.3f));
				EndRun("you went down");
			}
			break;
		default: break;
		}
		Hud();
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		g_hud = MakeView(L"gauntlet.html", "gauntlet", true);
		g_choice = MakeView(L"gchoice.html", "gchoice", false);
		if (g_choice) {
			casino::PadPage(g_choice, true);
			g_ui->RegisterJSListenerEx(g_choice, "gsGChoiceMsg", [](ML::ViewId, const char* a_arg, void*) {
				const std::string msg = a_arg ? a_arg : "";
				casino::RunGame([msg]() { Choose(msg == "on"); });
			}, nullptr);
			casino::ClickSounds(g_choice);
		}
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui) return false;
		if (g_hud && a_event->view == g_hud) {
			if (a_event->type == ML::Event::ViewDomReady) g_hudReady = true;
			else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("gauntlet HUD error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		if (g_choice && a_event->view == g_choice) {
			if (a_event->type == ML::Event::ViewDomReady) g_choiceReady = true;
			else if (a_event->type == ML::Event::UIModeExited) {   // Escape: as "take the bank"
				const bool was = g_choiceOpen;
				g_choiceOpen = false;
				g_ui->ShowView(g_choice, false);
				if (was) casino::RunGame([]() { Choose(false); });
			} else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("gauntlet choice error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
			return true;
		}
		return false;
	}
	void Reset()
	{
		if (auto* p = Player(); p && g_run.phase != Phase::None) SetEssential(p, g_run.wasEssential); casino::fights::PlayerBaseEssential(false);
		g_run = {};
		g_kit = {};   // 1.06 (a load: the save has its own inventory)
		g_loaded = {};   // 1.07 (a save with a run on fills it again: ReadSaved)
		if (g_ui && g_hud && g_hudShown) { g_ui->ShowView(g_hud, false); g_hudShown = false; }
		if (g_choiceOpen) CloseChoice();
	}
}

namespace casino::pit::gauntlet
{
	bool TakeOverPlayerFlag(bool& a_wasEssential)   // 1.07 (gauntlet.h)
	{
		if (g_run.phase != Phase::Out || !g_run.flagPending) return false;
		a_wasEssential = g_run.wasEssential;
		g_run.flagPending = false;
		logger::info("gauntlet: your flag from the run is taken over by a bout");
		return true;
	}
	// 1.07: version 1 = the lent pieces, your armour before, your right and left hand before
	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!g_kit.active || !a_intfc->OpenRecord(kSaveRecord, 1)) return;
		auto ids = [](const std::vector<RE::TESBoundObject*>& a_v) { std::vector<RE::FormID> o; for (auto* x : a_v) if (x) o.push_back(x->GetFormID()); return o; };
		for (const auto& v : { ids(g_kit.lent), ids(g_kit.worn) }) {
			const std::uint32_t n = std::uint32_t(v.size());
			a_intfc->WriteRecordData(n);
			for (const auto id : v) a_intfc->WriteRecordData(id);
		}
		const RE::FormID r = g_kit.right ? g_kit.right->GetFormID() : 0, l = g_kit.left ? g_kit.left->GetFormID() : 0;
		a_intfc->WriteRecordData(r);
		a_intfc->WriteRecordData(l);
	}
	void ReadSaved(SKSE::SerializationInterface* a_intfc, std::uint32_t)
	{
		g_loaded = {};
		for (auto* v : { &g_loaded.lent, &g_loaded.worn }) {
			std::uint32_t n = 0;
			a_intfc->ReadRecordData(n);
			for (std::uint32_t i = 0; i < n && i < 64; ++i) {
				RE::FormID id = 0, now = 0;
				a_intfc->ReadRecordData(id);
				if (id && a_intfc->ResolveFormID(id, now)) v->push_back(now);
			}
		}
		RE::FormID r = 0, l = 0, now = 0;
		a_intfc->ReadRecordData(r);
		a_intfc->ReadRecordData(l);
		g_loaded.right = r && a_intfc->ResolveFormID(r, now) ? now : 0;
		g_loaded.left = l && a_intfc->ResolveFormID(l, now) ? now : 0;
		g_loaded.pending = !g_loaded.lent.empty();
		logger::info("gauntlet: the save has a run's gear ({} pieces lent) - taken back once you are in the game", g_loaded.lent.size());
	}
}

namespace casino::pit
{
	bool GauntletOn() { return gauntlet::Busy(); }
}
