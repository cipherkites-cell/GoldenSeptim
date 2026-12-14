// The Golden Septim - Fight Club, the Arena tournament (the bracket). Part of fights.cpp (0.1.35: split out to keep that file readable):
// fights.cpp includes this file at this point, inside casino::fights' unnamed namespace - it is not compiled alone.
#pragma once
		// ---------------------------------------------------------------- the tournament (0.1.25, the Arena)
		constexpr const char* kDayName[7] = { "Sundas", "Morndas", "Tirdas", "Middas", "Turdas", "Fredas", "Loredas" };
		int GameDay()
		{
			auto* cal = RE::Calendar::GetSingleton();
			return cal ? int(std::floor(cal->GetDaysPassed())) : 0;
		}
		// today's tournament: 0 fists, 1 swords, -1 none (ini TournamentFistDay / TournamentSwordDay, 0 = Sundas)
		int TodayStyle()
		{
			auto* cal = RE::Calendar::GetSingleton();
			const int dow = cal ? int(cal->GetDayOfWeek()) : -1;
			if (dow == int(casino::IniSetting("TournamentFistDay", 2.0f))) return 0;    // Tirdas
			if (dow == int(casino::IniSetting("TournamentSwordDay", 5.0f))) return 1;   // Fredas
			return -1;
		}
		const char* DayName(float a_ini) { const int d = std::clamp(int(a_ini), 0, 6); return kDayName[d]; }
		const char* StyleName(bool a_sword) { return a_sword ? "Sword" : "Fist"; }
		int JoinWins() { return int(casino::IniSetting("TournamentJoinWins", 3.0f)); }
		int JoinFee() { return int(casino::IniSetting("TournamentFee", 500.0f)); }   // 1.06 (his rule: 500 - "1000 too high"; was 200)

		Card CardOfMatch(int a_match)
		{
			Card c;
			c.where = kArena;
			c.tourney = true;
			c.sword = g_t.sword;
			if (!g_t.on || a_match < 0 || a_match >= kTMatches) return c;
			if (a_match < 4) { c.a = g_t.e[2 * a_match]; c.b = g_t.e[2 * a_match + 1]; }        // quarter-finals
			else if (a_match < 6) { c.a = g_t.w[(a_match - 4) * 2]; c.b = g_t.w[(a_match - 4) * 2 + 1]; }   // semi-finals
			else { c.a = g_t.w[4]; c.b = g_t.w[5]; }                                             // the final
			if (c.a < -2 || c.b < -2) return c;
			if (c.b == kYou) std::swap(c.a, c.b);   // your side is always side A (you bet on yourself only)
			c.playerIn = c.a == kYou;
			c.valid = true;
			return c;
		}
		std::string MatchName(int a_match)
		{
			if (a_match < 4) return std::format("Quarter-final {}", a_match + 1);
			if (a_match < 6) return std::format("Semi-final {}", a_match - 3);
			return "The final";
		}
		// the bracket from eight fighters: by rating, then the seeds into their slots
		void SeedBracket(std::vector<int> a_ids)
		{
			std::sort(a_ids.begin(), a_ids.end(), [](int x, int y) { return RatingOf(x) > RatingOf(y); });
			static constexpr int kOrder[kTSize] = { 0, 7, 3, 4, 1, 6, 2, 5 };   // games/fights.h Bracket::ByRating
			for (int i = 0; i < kTSize; ++i) g_t.e[i] = a_ids[kOrder[i]];
		}
		// eight fighters of the style (0.1.30f): all the free ones of it; if some are away or sitting, the free men of the
		// other style fill up (in a fist tournament everyone fights with fists, in a sword one everyone gets the practice sword)
		bool TourneySetup(bool a_sword)
		{
			std::vector<int> pool, other;
			for (int i = 0; i < kCount; ++i) {
				if (Eligible(i, a_sword)) pool.push_back(i);
				else if (Eligible(i, !a_sword)) other.push_back(i);
			}
			std::shuffle(other.begin(), other.end(), g_rng);
			while (int(pool.size()) < kTSize && !other.empty()) { pool.push_back(other.back()); other.pop_back(); }
			if (int(pool.size()) < kTSize) { g_msg = "Not enough fighters here today for a tournament."; return false; }
			std::shuffle(pool.begin(), pool.end(), g_rng);
			pool.resize(kTSize);
			g_t = Tourney{};
			g_t.on = true;
			g_t.sword = a_sword;
			g_t.day = GameDay();
			SeedBracket(pool);
			g_card = CardOfMatch(0);
			std::string names;
			for (const int x : g_t.e) names += (names.empty() ? "" : ", ") + NameOf(x);
			logger::info("fights: {} tournament: {}", StyleName(a_sword), names);
			return true;
		}
		bool Started() { return g_t.match > 0 || (g_bout.tourney && g_bout.phase != Phase::None && g_bout.phase != Phase::Over); }
		// you take the place of the weakest; the seeds are made again with your rating
		void TourneyJoin()
		{
			if (!g_t.on || g_t.match >= kTMatches) { g_msg = "There is no tournament to join now."; return; }
			if (g_t.youIn) { g_msg = "You are in already."; return; }
			if (Started()) { g_msg = "Too late: the tournament has started."; return; }
			if (g_player.wins < JoinWins()) { g_msg = std::format("You need {} wins in the Fight Club to enter (you have {}).", JoinWins(), g_player.wins); return; }
			if (!casino::TakeGold(JoinFee())) { g_msg = std::format("The entry costs {} gold.", JoinFee()); return; }
			RefundOpenBets("You entered");   // (bets placed on the old first match)
			g_t.fee = JoinFee();
			g_t.youIn = true;
			std::vector<int> ids(g_t.e.begin(), g_t.e.end());
			std::sort(ids.begin(), ids.end(), [](int x, int y) { return RatingOf(x) > RatingOf(y); });
			ids.back() = kYou;   // the lowest seed makes room
			SeedBracket(ids);
			g_card = CardOfMatch(0);
			g_msg = std::format("You are in the {} Tournament. Good luck!", StyleName(g_t.sword));
			logger::info("fights: you joined the tournament (fee {})", g_t.fee);
		}
		void TourneyStartMatch()
		{
			if (!g_t.on || g_t.match >= kTMatches) { g_msg = "No match to start."; Refresh(); return; }
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) { g_msg = "A fight is on already."; Refresh(); return; }
			g_card = CardOfMatch(g_t.match);
			if (!g_card.valid) { g_msg = "The bracket is not ready."; Refresh(); return; }
			logger::info("fights: tournament {} starts: {} vs {}", MatchName(g_t.match), NameOf(g_card.a), NameOf(g_card.b));
			if (g_t.match == 0) Call(kArena, L::kBase_VOICE_BOOKIE_TOURNEY_START);              // 0.1.37
			else if (g_t.match == kTMatches - 1) Call(kArena, L::kBase_VOICE_BOOKIE_TOURNEY_FINAL);
			BeginBout();
		}
		void PayYou(int a_gold, const std::string& a_what);
		// 1.06 (his test: "you have to wait all the npc-s fights for next round?"): "Go to my next match" - the matches
		// before yours (the other fighters') are decided at once by their odds and called out; then your match is next
		bool CanSkip()
		{
			if (!g_t.on || !g_t.youIn || g_t.match >= kTMatches) return false;
			if (g_bout.phase != Phase::None && g_bout.phase != Phase::Over) return false;
			const Card c = CardOfMatch(g_t.match);
			return c.valid && !c.playerIn;
		}
		void TourneySkip()
		{
			if (!CanSkip()) { g_msg = "Your match is next - start it at the bookie."; return; }
			RefundOpenBets("The other matches were decided");
			int n = 0;
			while (g_t.match < kTMatches && n < kTMatches) {
				const Card c = CardOfMatch(g_t.match);
				if (!c.valid || c.playerIn) break;
				const bool aWins = RandUnit() < WinChance(RatingOf(c.a), RatingOf(c.b));
				logger::info("fights: tournament {} decided by the odds: {} beats {}", MatchName(g_t.match), NameOf(aWins ? c.a : c.b), NameOf(aWins ? c.b : c.a));
				TourneyAfterMatch(aWins ? c.a : c.b, aWins ? c.b : c.a);
				++n;
			}
			g_card = g_t.match < kTMatches ? CardOfMatch(g_t.match) : Card{};
			g_msg = g_t.match < kTMatches ? std::format("{} matches decided. Your match is next: {}.", n, MatchName(g_t.match))
			                              : std::string("The tournament is over.");
		}
		void PayYou(int a_gold, const std::string& a_what)   // 0.1.30f: a prize or a purse for you
		{
			if (a_gold <= 0) return;
			casino::AddGold(a_gold);
			casino::members::AddWon(a_gold, "the Fight Club");
			Announce(std::format("{}: {} gold for you.", a_what, a_gold));
		}
		void TourneyAfterMatch(int a_winner, int a_loser)
		{
			if (!g_t.on || g_t.match >= kTMatches) return;
			Announce(std::format("{}: {} wins.", MatchName(g_t.match), NameOf(a_winner)));
			g_t.w[g_t.match] = a_winner;
			if (g_t.match < kTMatches - 1) {
				if (a_loser == kYou && g_t.match >= 4) PayYou(int(casino::IniSetting("TournamentPrize3", 300.0f)), "A semi-final place");
				else if (a_loser == kYou) Announce("You are out in the quarter-finals.");
				++g_t.match;
				g_card = CardOfMatch(g_t.match);
				Announce(std::format("Next: {} - {} against {}. Start it at the Arena Bookie.", MatchName(g_t.match),
					g_card.valid ? NameOf(g_card.a) : std::string("?"), g_card.valid ? NameOf(g_card.b) : std::string("?")));
				return;
			}
			// the final is over
			g_t.match = kTMatches;
			g_t.champ = a_winner;
			const int champ = a_winner == kYou ? kChampYou : a_winner;
			if (g_t.sword) g_champSword = champ;
			else g_champFist = champ;
			g_tDone[g_t.sword ? 1 : 0] = g_t.day;
			g_card = Card{};
			casino::voice::SayAfter(BookieOf(kArena), L::kBase_VOICE_BOOKIE_CHAMPION, 3.0);   // 0.1.37
			if (a_winner == kYou) {
				Announce(std::format("You are the Champion of the Pit ({})!", g_t.sword ? "sword" : "fists"));
				casino::extras::BigCall("Champion of the Pit", "You!");   // 0.1.36b (his art v6): the belt, a plaque, the news
				casino::extras::WonTournament(std::format("Grand Tournament ({})", g_t.sword ? "wooden swords" : "fists"));
				casino::members::Note("fight_tourney_wins");   // 0.1.35: the ledger
				PayYou(int(casino::IniSetting("TournamentPrize", 2500.0f)), "The champion's prize");
			} else {
				Announce(std::format("{} is the Champion of the Pit ({})!", NameOf(a_winner), g_t.sword ? "sword" : "fists"));
				casino::extras::BigCall("Champion of the Pit", NameOf(a_winner));   // 0.1.36b
				casino::extras::News(std::format("{} won the Grand Tournament ({}) - the new Champion of the Pit.", NameOf(a_winner), g_t.sword ? "wooden swords" : "fists"));
				if (a_loser == kYou) PayYou(int(casino::IniSetting("TournamentPrize2", 1000.0f)), "Second place");
			}
			logger::info("fights: {} tournament over, champion {}", StyleName(g_t.sword), NameOf(a_winner));
		}

		std::string TourneyJson()
		{
			const int  today = TodayStyle();
			const bool anyDay = casino::IniSetting("TournamentAnyDay", 0.0f) > 0.5f;
			std::string state, title, note, bracket, wins, match;
			if (g_t.on) {
				title = std::format("{} Tournament", StyleName(g_t.sword));
				state = g_t.match >= kTMatches ? "done" : Started() ? "running" : "open";
				for (int i = 0; i < kTSize; ++i) bracket += std::format(R"({}"{}")", i ? "," : "", Esc(NameOf(g_t.e[i])));
				for (int i = 0; i < kTMatches; ++i) wins += std::format(R"({}"{}")", i ? "," : "", g_t.w[i] < -2 ? std::string("?") : Esc(NameOf(g_t.w[i])));
				if (g_t.match < kTMatches) {
					const Card c = CardOfMatch(g_t.match);
					match = std::format("{}: {} v {}", MatchName(g_t.match), c.valid ? NameOf(c.a) : "?", c.valid ? NameOf(c.b) : "?");
				} else match = std::format("Champion: {}", NameOf(g_t.champ));
			} else {
				title = "Tournament Arena";
				const int  style = today;
				const bool played = style >= 0 && g_tDone[style] == GameDay();
				if (anyDay) state = "choose";
				else if (style < 0) state = "closed";
				else state = played ? "over" : "closed";
				note = std::format("Tournaments of eight: fists on {}, swords on {}. Every other day: the Arena Brawl.",
					DayName(casino::IniSetting("TournamentFistDay", 2.0f)), DayName(casino::IniSetting("TournamentSwordDay", 5.0f)));
				if (state == "over") note = "Today's tournament is over. " + note;
				else if (state == "closed" && style >= 0) note = "Not enough fighters for today's tournament. " + note;
			}
			const bool canJoin = g_t.on && !g_t.youIn && !Started() && g_t.match < kTMatches;
			std::string why;
			if (canJoin && g_player.wins < JoinWins()) why = std::format("You need {} Fight Club wins to enter (you have {}).", JoinWins(), g_player.wins);
			return std::format(
				R"({{"skip":{},"title":"{}","state":"{}","note":"{}","bracket":[{}],"w":[{}],"match":"{}","join":{},"why":"{}","youIn":{},"fee":{},"prize":{},"prize2":{},"prize3":{}}})",
				CanSkip() ? "true" : "false", Esc(title), state, Esc(note), bracket, wins, Esc(match), canJoin ? "true" : "false", Esc(why), g_t.youIn ? "true" : "false",
				JoinFee(), int(casino::IniSetting("TournamentPrize", 2500.0f)), int(casino::IniSetting("TournamentPrize2", 1000.0f)),
				int(casino::IniSetting("TournamentPrize3", 300.0f)));
		}

		// the Arena Bookie: today's tournament (set up on the first visit of the day), or the brawl, or why there is none
		void OpenArena()
		{
			g_msg.clear();
			if (g_t.on && g_t.day != GameDay() && !Started()) {   // yesterday's sign-up: the fee goes back
				if (g_t.youIn && g_t.fee > 0) { casino::AddGold(g_t.fee); casino::ShowHud(std::format("Yesterday's tournament never started: your {} gold back.", g_t.fee)); }
				g_t = Tourney{};
			}
			if (g_t.on && g_t.match >= kTMatches && g_t.day != GameDay()) g_t = Tourney{};
			if (g_t.on && g_t.day != GameDay()) {   // 1.06 (his wish: the bracket lasts the day): yesterday's unfinished one is over
				casino::ShowHud("Yesterday's tournament was never finished - the bookie closed it.");
				g_t = Tourney{};
			}
			const bool anyDay = casino::IniSetting("TournamentAnyDay", 0.0f) > 0.5f;
			const int  style = TodayStyle();
			if (!g_t.on && !anyDay && style >= 0 && g_tDone[style] != GameDay()) TourneySetup(style == 1);
			if (!g_card.tourney || !g_card.valid) g_card = g_t.on ? CardOfMatch(g_t.match) : Card{};
			g_ring = 3;
			g_pageOpen = true;
			if (!casino::FightPage(PageJson(), true)) { g_pageOpen = false; casino::ShowHud("The bookie's odds board did not open."); return; }
			logger::info("fights: the Arena board is open (tournament {})", g_t.on ? StyleName(g_t.sword) : "none");
		}

