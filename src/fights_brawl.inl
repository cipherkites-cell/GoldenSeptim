// The Golden Septim - Fight Club, the Arena Brawl. Part of fights.cpp (0.1.35: split out to keep that file readable):
// fights.cpp includes this file at this point, inside casino::fights' unnamed namespace - it is not compiled alone.
#pragma once
		// ---------------------------------------------------------------- the Arena Brawl (0.1.26; 0.1.30f daily, Arena)
		// 0.1.30f (his wish): the Arena Bookie runs it every day but the tournament days, as often as you like. Four
		// fighters (fist men first, sword men fill up - fists for all), last one standing. You may take one of the four
		// places (BrawlFee): then you bet only on yourself, and the last one standing gets BrawlPrize.
		casino::Rng g_brRng;
		bool BrawlToday()
		{
			if (casino::IniSetting("BrawlEnable", 1.0f) < 0.5f) return false;
			if (g_t.on && g_t.match < kTMatches) return false;   // a tournament is set up: the Arena is its
			if (casino::IniSetting("BrawlAnyDay", 0.0f) > 0.5f) return true;
			return TodayStyle() < 0;
		}
		int  BrawlLeft() { int n = 0; for (int i = 0; i < 4; ++i) if (!g_br.down[i]) ++n; return n; }
		int  YouInBrawl() { if (!g_br.offered && g_br.phase == Phase::None) return -1; for (int i = 0; i < 4; ++i) if (g_br.e[i] == kYou) return i; return -1; }
		RE::Actor* BrawlBody(int a_i) { return g_br.e[a_i] == kYou ? PlayerActor() : Body(g_br.e[a_i]); }
		void SetBrawlOdds()
		{
			std::array<double, 4> r{};
			for (int i = 0; i < 4; ++i) r[i] = RatingOf(g_br.e[i]);
			const auto p = casino::party::BrawlChances(r, g_brRng);
			for (int i = 0; i < 4; ++i) g_br.odds[i] = casino::party::BrawlOdds(p[i]);
		}
		bool BrawlSetup()
		{
			std::vector<int> pool, other;
			for (int i = 0; i < kCount; ++i) {
				if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over && (i == g_bout.a || i == g_bout.b)) continue;
				if (Eligible(i, false)) pool.push_back(i);
				else if (Eligible(i, true)) other.push_back(i);
			}
			std::shuffle(pool.begin(), pool.end(), g_brRng.engine());
			std::shuffle(other.begin(), other.end(), g_brRng.engine());
			for (const int x : other) pool.push_back(x);
			if (pool.size() < 4) return false;
			Brawl b;
			b.offered = true;
			for (int i = 0; i < 4; ++i) b.e[i] = pool[i];
			g_br = b;
			SetBrawlOdds();
			logger::info("fights: brawl card {}, {}, {}, {}", NameOf(b.e[0]), NameOf(b.e[1]), NameOf(b.e[2]), NameOf(b.e[3]));
			return true;
		}
		int BrawlFee() { return (std::max)(0, int(casino::IniSetting("BrawlFee", 50.0f))); }
		int BrawlPrize() { return (std::max)(0, int(casino::IniSetting("BrawlPrize", 300.0f))); }
		std::string BrawlJson()
		{
			if (!g_br.offered && !BrawlRunning() && g_br.phase != Phase::Over) {
				if (!BrawlToday() || !BrawlSetup())
					return std::format(R"({{"state":"closed","note":"{}"}})", BrawlToday() ? "Not four free fighters for the brawl now." :
						casino::IniSetting("BrawlEnable", 1.0f) < 0.5f ? "No brawls here." : "No brawl today: the tournament has the Arena.");
			}
			std::string n, o, bet, dn;
			for (int i = 0; i < 4; ++i) {
				n += std::format(R"({}"{}")", i ? "," : "", Esc(NameOf(g_br.e[i])));
				o += std::format("{}{:.2f}", i ? "," : "", g_br.odds[i]);
				bet += std::format("{}{}", i ? "," : "", g_br.stake[i]);
				dn += std::format("{}{}", i ? "," : "", g_br.down[i] ? "true" : "false");
			}
			const char* state = BrawlRunning() ? "on" : g_br.phase == Phase::Over ? "over" : "offer";
			const int   me = YouInBrawl();
			const bool  canJoin = me < 0 && g_br.offered && !BrawlRunning() && g_br.phase != Phase::Over;
			return std::format(R"({{"state":"{}","n":[{}],"o":[{}],"bet":[{}],"down":[{}],"you":{},"join":{},"fee":{},"prize":{},"note":"{}"}})",
				state, n, o, bet, dn, me, canJoin ? "true" : "false", BrawlFee(), BrawlPrize(),
				BrawlRunning() ? "The brawl is on." : g_br.phase == Phase::Over ? "The brawl is over. Talk to me again for the next one." :
				me >= 0 ? std::format("You are one of the four. Last one standing gets {} gold - you may bet on yourself.", BrawlPrize()) :
				std::format("Four fighters, one ring, last one standing. Bet on ONE of them, or take a place yourself ({} gold).", BrawlFee()));
		}
		void BrawlBet(int a_i, int a_amount)
		{
			if (!g_br.offered || BrawlRunning() || g_br.phase == Phase::Over) { g_msg = "No brawl on the card."; Refresh(); return; }
			if (a_i < 0 || a_i > 3) return;
			if (const int me = YouInBrawl(); me >= 0 && a_i != me) { g_msg = "You fight in this one: you may bet on yourself only."; Refresh(); return; }
			for (int i = 0; i < 4; ++i)
				if (i != a_i && g_br.stake[i] > 0) { g_msg = std::format("Your money is on {}. One man per brawl.", NameOf(g_br.e[i])); Refresh(); return; }
			const bool self = YouInBrawl() >= 0;   // 0.1.31: on yourself: the self cap
			const int room = MaxBetNow(self) - g_br.stake[a_i];
			const int amount = (std::min)(a_amount, room);
			if (amount <= 0) { g_msg = std::format("The bookie takes {} gold a brawl at most.", MaxBetNow(self)); Refresh(); return; }
			if (!casino::TakeGold(amount)) { g_msg = "Not enough gold."; Refresh(); return; }
			g_br.stake[a_i] += amount;
			g_msg = std::format("{} gold on {} in the brawl.", g_br.stake[a_i], NameOf(g_br.e[a_i]));
			Refresh();
		}
		// you take a place: the weakest of the four steps back
		void BrawlJoin()
		{
			if (!g_br.offered || BrawlRunning() || g_br.phase == Phase::Over) { g_msg = "No brawl on the card."; Refresh(); return; }
			if (YouInBrawl() >= 0) { g_msg = "You are in already."; Refresh(); return; }
			if (!casino::members::CanPlay(BrawlFee(), true)) return;
			if (!casino::TakeGold(BrawlFee())) { g_msg = std::format("A place in the brawl costs {} gold.", BrawlFee()); Refresh(); return; }
			int back = 0;   // bets on the old four go back
			for (auto& st : g_br.stake) { back += st; st = 0; }
			if (back > 0) casino::AddGold(back);
			int weakest = 0;
			for (int i = 1; i < 4; ++i) if (RatingOf(g_br.e[i]) < RatingOf(g_br.e[weakest])) weakest = i;
			g_br.e[weakest] = kYou;
			SetBrawlOdds();
			g_msg = std::format("You are in the brawl{}. Good luck!", back > 0 ? std::format(" (your {} gold of bets back)", back) : std::string());
			logger::info("fights: you joined the brawl (fee {})", BrawlFee());
			Refresh();
		}
		std::uint32_t BrawlMark(int a_i)   // the four marks in the Arena: west, east, south, north (all face the middle)
		{
			const std::uint32_t mark[4] = { L::kBase_ARENAMARK_A, L::kBase_ARENAMARK_B, L::kBase_ARENAMARK_C, L::kBase_ARENAMARK_D };
			return mark[a_i];
		}
		void BrawlPlace()
		{
			for (int i = 0; i < 4; ++i)
				if (auto* a = g_br.act[i]; a && !g_br.down[i])
					if (auto* m = Form<RE::TESObjectREFR>(BrawlMark(i))) a->MoveTo(m);
		}
		// you in the brawl: fists only, no magic (the bout's rule, for one side)
		void BrawlHandsRule()
		{
			const int me = YouInBrawl();
			if (me < 0 || g_br.down[me] || !g_br.act[me]) return;
			Bout tmp;
			tmp.a = kYou;
			tmp.b = 0;
			tmp.act[0] = g_br.act[me];
			HandsRule(tmp);   // (+ 0.1.36c: the ring kit)
		}
		void BrawlStart()
		{
			if (BrawlRunning()) { g_msg = "The brawl is on already."; Refresh(); return; }
			if (!g_br.offered) { g_msg = "No brawl on the card."; Refresh(); return; }
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { g_msg = "A fight is on - the brawl comes after it."; Refresh(); return; }
			if (g_bout.phase == Phase::Over) SendHome(g_bout);
			const Ring ring = RingAt(kArena);
			if (!ring.found || !Form<RE::TESObjectREFR>(L::kBase_ARENAMARK_D)) { g_msg = "The Arena brawl needs the 0.1.30f plugin."; Refresh(); return; }
			for (int i = 0; i < 4; ++i) {
				g_br.act[i] = BrawlBody(i);
				if (!g_br.act[i] || (g_br.e[i] >= 0 && Seated(g_br.e[i])) || (g_br.e[i] == kYou && SeatedActor(g_br.act[i]))) {
					g_msg = std::format("{} not ready (sitting?). Try again in a moment.", g_br.e[i] == kYou ? std::string("You are") : NameOf(g_br.e[i]) + " is");
					Refresh();
					return;
				}
			}
			for (int i = 0; i < 4; ++i) {
				auto* a = g_br.act[i];
				if (g_br.e[i] >= 0) ApplyTier(g_br.e[i]);
				g_br.wasEss[i] = IsEssential(a);
				g_br.maxHp[i] = MaxHealthOf(a);
				if (g_br.e[i] != kYou) SetEssential(a, true);   // nobody dies in the ring
				else {
					EmptyHands(a, true);   // fists only (your weapon comes back after)
					if (casino::IniSetting("FightPlayerEssential", 1.0f) > 0.5f) {
						if (!g_playerFlagPending) {
							bool was = false;   // 1.07: right after a Gauntlet run its flag is taken over
							g_playerWasEssential = casino::pit::gauntlet::TakeOverPlayerFlag(was) ? was : g_br.wasEss[i];
						}
						SetEssential(a, true);
						g_playerFlagPending = true;
					}
				}
				g_br.down[i] = g_br.home[i] = false;
			}
			// 0.1.36c (his question): you fight without armour, with no more health than the strongest of the other three
			{
				float strongest = 0.0f;
				for (int i = 0; i < 4; ++i)
					if (g_br.e[i] != kYou && g_br.e[i] != kFollower) strongest = (std::max)(strongest, g_br.maxHp[i]);
				for (int i = 0; i < 4; ++i)
					if (g_br.e[i] == kYou || g_br.e[i] == kFollower) {
						KitUp(g_br.act[i], strongest, g_br.e[i] == kYou);
						g_br.maxHp[i] = MaxHealthOf(g_br.act[i]);
					} else if (HouseKitOn() && g_br.act[i]) KitUp(g_br.act[i], 0.0f, false);   // 1.07: the house leathers for all four
				for (int i = 0; i < 4; ++i) g_br.capHp[i] = g_br.act[i] ? HealthOf(g_br.act[i]) : 0.0f;   // (no potion before the bell)
			}
			g_br.left = 4;
			g_br.winner = g_br.lastOut = -1;
			BrawlPlace();
			g_br.phase = Phase::Walk;
			g_br.at = Now();
			g_brDone = GameDay();
			ClosePage();
			int on = 0;
			for (const int st : g_br.stake) on += st;
			casino::members::AddWagered(on);   // 0.1.30: membership points
			Announce(std::format("The Arena Brawl! {}, {}, {} and {}{}.", NameOf(g_br.e[0]), NameOf(g_br.e[1]), NameOf(g_br.e[2]), NameOf(g_br.e[3]),
				on > 0 ? std::format(" - {} gold of yours on it", on) : std::string()));
			Call(kArena, L::kBase_VOICE_BOOKIE_BRAWL_START);   // 0.1.37
			casino::PlaySoundAt(ring.center, L::kBase_SND_GATE_CLOSE);
		}
		// a man (still) standing picks a man to hit: the nearest of the others still up (you choose your own)
		void BrawlTarget(int a_i, bool a_force)
		{
			auto* me = g_br.act[a_i];
			if (!me || g_br.down[a_i] || g_br.e[a_i] == kYou) return;
			auto  cur = me->GetActorRuntimeData().currentCombatTarget.get();
			bool  ok = false;
			for (int j = 0; j < 4; ++j) if (j != a_i && !g_br.down[j] && g_br.act[j] == cur.get()) ok = true;
			if (ok && !a_force && me->IsInCombat()) return;
			int   best = -1;
			float bd = 1e9f;
			const auto p = me->GetPosition();
			for (int j = 0; j < 4; ++j) {
				if (j == a_i || g_br.down[j] || !g_br.act[j]) continue;
				const auto q = g_br.act[j]->GetPosition();
				const float d = std::hypot(p.x - q.x, p.y - q.y) * float(0.75 + 0.5 * g_brRng.unit());   // (not always the nearest)
				if (d < bd) { bd = d; best = j; }
			}
			if (best < 0) return;
			if (me->IsInCombat()) me->StopCombat();
			me->StartCombat(g_br.act[best]);
		}
		// 1.06 (his test: "last one standing fight mostly npcs ignore player until it's 1vs1" - the log: nobody touched you
		// for half a minute while the other two fought on): while you are up, at least one of the others is always on you
		// (two of three now and then), and every BrawlShuffleSeconds (9) the one on you may change
		void BrawlOnYou(int a_me)
		{
			if (a_me < 0 || g_br.down[a_me] || !g_br.act[a_me] || casino::IniSetting("BrawlOnYou", 1.0f) < 0.5f) return;
			static double shuffleAt = 0;
			static int    want = 1;
			auto*         you = g_br.act[a_me];
			std::vector<int> up, onYou;
			for (int j = 0; j < 4; ++j) {
				if (j == a_me || g_br.down[j] || !g_br.act[j]) continue;
				up.push_back(j);
				if (g_br.act[j]->GetActorRuntimeData().currentCombatTarget.get().get() == you) onYou.push_back(j);
			}
			if (up.size() < 2) return;   // (one against you: he is on you anyway)
			const double now = Now();
			if (now >= shuffleAt) {
				shuffleAt = now + std::clamp(double(casino::IniSetting("BrawlShuffleSeconds", 9.0f)), 3.0, 60.0);
				want = up.size() >= 3 && g_brRng.unit() < 0.4 ? 2 : 1;
				if (int(onYou.size()) >= want && !onYou.empty() && g_brRng.unit() < 0.5) {   // the one on you turns to someone else...
					const int j = onYou[std::size_t(g_brRng.unit() * double(onYou.size())) % onYou.size()];
					BrawlTarget(j, true);
					if (g_br.act[j]->GetActorRuntimeData().currentCombatTarget.get().get() == you) {
						for (int k : up) if (k != j) { g_br.act[j]->StopCombat(); g_br.act[j]->StartCombat(g_br.act[k]); break; }
					}
					std::erase(onYou, j);
				}
			}
			// ...and the nearest of the others not on you takes his place
			while (int(onYou.size()) < want) {
				int   best = -1;
				float bd = 1e9f;
				const auto yp = you->GetPosition();
				for (int j : up) {
					if (std::find(onYou.begin(), onYou.end(), j) != onYou.end()) continue;
					const auto q = g_br.act[j]->GetPosition();
					const float d = std::hypot(yp.x - q.x, yp.y - q.y);
					if (d < bd) { bd = d; best = j; }
				}
				if (best < 0) break;
				if (g_br.act[best]->IsInCombat()) g_br.act[best]->StopCombat();
				g_br.act[best]->StartCombat(you);
				onYou.push_back(best);
				logger::info("fights: brawl - {} goes for you", NameOf(g_br.e[best]));
			}
		}
		void BrawlOut(int a_i, const char* a_why)
		{
			g_br.down[a_i] = true;
			g_br.downAt[a_i] = Now();
			g_br.lastOut = a_i;
			if (auto* a = g_br.act[a_i]; a && g_br.e[a_i] != kYou) a->StopCombat();
			KnockDown(g_br.act[a_i], g_br.e[a_i] == kYou);   // 0.1.42: he goes down
			--g_br.left;
			Announce(g_br.e[a_i] == kYou ? std::format("You are out{}! {} left.", a_why, g_br.left) : std::format("{} is out{}! {} left.", NameOf(g_br.e[a_i]), a_why, g_br.left));
			if (g_br.left > 1) Call(kArena, L::kBase_VOICE_BOOKIE_BRAWL_OUT, 2.0f);   // 0.1.37 (the last one: "Last one standing")
			for (int j = 0; j < 4; ++j) if (!g_br.down[j]) BrawlTarget(j, true);   // the ones who were on him look for another
		}
		void BrawlLeaveRing(int a_i)   // a beaten man is healed and walks back to his place in the crowd (you: out by the bookie)
		{
			auto* a = g_br.act[a_i];
			g_br.home[a_i] = true;
			if (!a) return;
			KitDown(a);   // 0.1.36c: own health back, armour back on once up
			KitOut(a);    // 1.07b: (he is moved out of the ring right below)
			if (g_br.e[a_i] == kYou) {
				PlayerAfterBout(a);
				GiveBackRightHand(a);
				if (auto* exit = Form<RE::TESObjectREFR>(ExitOf(kArena))) a->MoveTo(exit);
				return;
			}
			a->StopCombat();
			HealUp(a, g_br.maxHp[a_i]);
			SetEssential(a, g_br.wasEss[a_i]);
			if (g_br.e[a_i] >= 0)
				if (auto* home = Form<RE::TESObjectREFR>(L::kFighterHomes[g_br.e[a_i]])) a->MoveTo(home);
			a->EvaluatePackage(true, false);
		}
		bool PlayerDown(RE::Actor* a_act)
		{
			auto* st = a_act ? a_act->AsActorState() : nullptr;
			return st && st->IsBleedingOut();
		}
		void BrawlSendHome()
		{
			for (int i = 0; i < 4; ++i) if (!g_br.home[i]) BrawlLeaveRing(i);
			g_br = Brawl{};
		}
		void BrawlEnd(int a_w)
		{
			g_br.winner = a_w;
			const int wi = g_br.e[a_w];
			for (int i = 0; i < 4; ++i) {
				if (i == a_w) continue;
				auto* fw = RecOf(wi);
				auto* fl = RecOf(g_br.e[i]);
				if (!fw || !fl) continue;
				if (i == g_br.lastOut) Record(*fw, *fl);   // the rating moves against the last man he beat
				else { ++fl->losses; Streak(*fl, false); }   // (0.1.42: the form)
			}
			if (auto* a = g_br.act[a_w]; a && wi != kYou) a->StopCombat();
			int paid = 0, on = 0;
			for (const int st : g_br.stake) on += st;
			if (g_br.stake[a_w] > 0) { paid = int(std::lround(g_br.stake[a_w] * g_br.odds[a_w])); casino::AddGold(paid); casino::members::AddWon(paid, "a brawl bet"); }
			casino::PlaySoundAt(g_br.act[a_w] ? g_br.act[a_w]->GetPosition() : RE::NiPoint3{}, L::kBase_SND_FIGHT_GONG);
			Announce(std::format("{} the Arena Brawl!{}", wi == kYou ? std::string("You win") : NameOf(wi) + " wins",
				paid > 0 ? std::format(" Your bet paid {} gold.", paid) : on > 0 ? std::string(" Your bet lost.") : std::string()));
			if (wi == kYou) { PayYou(BrawlPrize(), "The brawl's purse"); casino::members::Note("brawl_wins"); }   // 0.1.35: the ledger
			casino::extras::BigCall("Last one standing", wi == kYou ? std::string("You!") : NameOf(wi));   // 0.1.36b
			Call(kArena, L::kBase_VOICE_BOOKIE_BRAWL_END, 1.0f);   // 0.1.37
			if (g_br.act[a_w]) casino::voice::SayAfter(g_br.act[a_w], L::kBase_VOICE_FIGHTER_WIN, 2.6, 0.8f);
			casino::extras::News(wi == kYou ? std::string("You won the Arena Brawl.") : std::format("{} won the Arena Brawl.", NameOf(wi)));
			if (auto* w = g_br.act[a_w]) casino::crowd::Cheer(w->GetPosition(), 2);   // 0.1.35: the last one standing
			g_br.phase = Phase::Over;
			g_br.at = Now();
			g_br.offered = false;
			g_br.stake = {};
		}
		void TickBrawl()
		{
			auto&        b = g_br;
			const double now = Now();
			const Ring   ring = RingAt(kArena);
			const int    me = YouInBrawl();
			if (b.phase == Phase::Walk || b.phase == Phase::Count || b.phase == Phase::Ring) BrawlHandsRule();
			// 0.1.36c: no health potions on the marks either
			if ((b.phase == Phase::Walk || b.phase == Phase::Count) && casino::IniSetting("FightNoRegen", 1.0f) > 0.5f)
				for (int i = 0; i < 4; ++i) {
					auto* a = b.act[i];
					if (!a) continue;
					const float hp = HealthOf(a);
					if (hp > b.capHp[i] + 0.01f) { if (auto* av = a->AsActorValueOwner()) av->DamageActorValue(RE::ActorValue::kHealth, hp - b.capHp[i]); }
					else b.capHp[i] = hp;
				}
			switch (b.phase) {
			case Phase::None:
				break;
			case Phase::Over:
				for (int i = 0; i < 4; ++i)
					if (b.down[i] && !b.home[i] && (i != me || !PlayerDown(b.act[i]) || now - b.downAt[i] > 20.0)) BrawlLeaveRing(i);
				if (now - b.at > casino::IniSetting("FightOutSeconds", 5.0f) && (me < 0 || !PlayerDown(b.act[me]) || now - b.at > 25.0)) BrawlSendHome();
				break;
			case Phase::Walk:
				if (now - b.at > casino::IniSetting("FightWalkSeconds", 2.0f)) {
					BrawlPlace();
					b.phase = Phase::Count;
					b.at = now;
					casino::PlaySoundAt(ring.center, L::kBase_SND_FIGHT_GONG);
					Announce("Three... two... one... BRAWL!");
					casino::extras::BigCall("Brawl!");   // 0.1.36b
				}
				break;
			case Phase::Count:
				if (now - b.at > casino::IniSetting("FightCountSeconds", 2.5f)) {
					BrawlPlace();
					// they pair off first (west v east, south v north), then everyone hits whoever is nearest (you: whoever you like)
					for (const auto [x, y] : { std::pair{ 0, 1 }, std::pair{ 2, 3 } }) {
						if (!b.act[x] || !b.act[y]) continue;
						if (b.e[x] != kYou) b.act[x]->StartCombat(b.act[y]);
						if (b.e[y] != kYou) b.act[y]->StartCombat(b.act[x]);
					}
					casino::crowd::Cheer(ring.center, 2, true);   // 0.1.36b: the crowd goes up when the brawl starts
					b.phase = Phase::Ring;
					b.at = b.logAt = now;
					for (int i = 0; i < 4; ++i) b.capHp[i] = b.act[i] ? HealthOf(b.act[i]) : 0.0f;   // 0.1.36b
				}
				break;
			case Phase::Ring: {
				const float threshold = casino::IniSetting("FightEndHealth", 0.1f);
				const float playerEnd = casino::IniSetting("FightPlayerEndHealth", 0.1f);
				for (int i = 0; i < 4; ++i) {
					auto* a = b.act[i];
					if (b.down[i]) {   // a beaten man leaves the ring after a moment (you: once you are up)
						if (!b.home[i] && now - b.downAt[i] > casino::IniSetting("BrawlOutSeconds", 3.0f) && (i != me || !PlayerDown(a) || now - b.downAt[i] > 20.0))
							BrawlLeaveRing(i);
						continue;
					}
					if (!a || a->IsDead()) { BrawlOut(i, ""); continue; }
					if (PlayerDown(a)) { BrawlOut(i, ""); continue; }
					// 0.1.36b (his test): no health regeneration in the brawl
					if (const float hp = HealthOf(a); hp > b.capHp[i] + 0.01f && casino::IniSetting("FightNoRegen", 1.0f) > 0.5f) {
						if (auto* av = a->AsActorValueOwner()) av->DamageActorValue(RE::ActorValue::kHealth, hp - b.capHp[i]);
					} else b.capHp[i] = hp;
					if (HealthOf(a) <= (i == me ? playerEnd : threshold) * b.maxHp[i]) { BrawlOut(i, ""); continue; }
					const auto p = a->GetPosition();
					if (ring.found && std::hypot(p.x - ring.center.x, p.y - ring.center.y) > 900.0f) BrawlOut(i, " (out of the ring)");
				}
				if (b.left <= 1) {
					for (int i = 0; i < 4; ++i) if (!b.down[i]) { BrawlEnd(i); return; }
					BrawlEnd(b.lastOut >= 0 ? b.lastOut : 0);   // (all down at once: the last man to fall)
					return;
				}
				// 0.1.41 (his test: a fighter against you did not attack): a man who picked you swings if you have not been
				// hurt for FightIdleAttackSeconds (FoeSwing, fights.cpp)
				if (me >= 0 && b.act[me] && casino::IniSetting("FightForceAttack", 1.0f) > 0.5f) {
					static double hurtAt = 0, swingAt[4]{};
					static float  lastHp = -1.0f;
					const float   php = HealthOf(b.act[me]);
					if (hurtAt == 0 || now - b.at < 0.3 || (lastHp >= 0.0f && php < lastHp - 0.5f)) hurtAt = now;
					lastHp = php;
					for (int i = 0; i < 4 && now - hurtAt >= casino::IniSetting("FightIdleAttackSeconds", 3.0f); ++i) {
						auto* a = b.act[i];
						if (i == me || b.down[i] || !a || now < swingAt[i]) continue;
						if (a->GetActorRuntimeData().currentCombatTarget.get().get() != b.act[me]) continue;
						swingAt[i] = now + (FoeSwing(a, b.act[me], false) ? 1.3 + RandUnit() * 1.2 : 0.4);
					}
				}
				if (now - b.logAt > 2.0) {   // keep everyone fighting someone still up
					b.logAt = now;
					for (int i = 0; i < 4; ++i) BrawlTarget(i, false);
					BrawlOnYou(me);   // 1.06
					logger::info("fights: brawl t={:.0f} up {} hp {:.0f}/{:.0f}/{:.0f}/{:.0f}", now - b.at, b.left, HealthOf(b.act[0]),
						HealthOf(b.act[1]), HealthOf(b.act[2]), HealthOf(b.act[3]));
				}
				if (now - b.at > casino::IniSetting("BrawlMaxSeconds", 240.0f)) {   // time: the most health left wins
					int best = -1;
					float bf = -1.0f;
					for (int i = 0; i < 4; ++i)
						if (!b.down[i]) { const float f = HealthOf(b.act[i]) / (std::max)(1.0f, b.maxHp[i]); if (f > bf) { bf = f; best = i; } }
					Announce("Time! The one with the most health left takes it.");
					for (int i = 0; i < 4; ++i)
						if (!b.down[i] && i != best) { b.down[i] = true; b.downAt[i] = now; b.lastOut = i; if (b.act[i] && b.e[i] != kYou) b.act[i]->StopCombat(); }
					BrawlEnd(best < 0 ? 0 : best);
				}
				break;
			}
			}
		}

