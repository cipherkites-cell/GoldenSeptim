// The Golden Septim: translations (0.1.43). See lang.h. The matching rules are the ones of his Cloud District Hold'em
// page (holdem/index.html: splitHoles / lmatch / lfill) and lang.js, so the DLL and the pages agree.

#include "pch.h"

#include "lang.h"

#include <fstream>
#include <mutex>
#include <set>
#include <unordered_map>

namespace casino::lang
{
	namespace
	{
		struct Pattern
		{
			std::vector<std::string> parts;   // the text around the holes (parts.size() - 1 holes)
			std::string              to;
			std::size_t              lit = 0;  // letters outside the holes (longer = more exact: tried first)
		};

		std::mutex                                   g_mx;
		std::vector<std::pair<std::string, std::string>> g_pairs;   // as in the file (for the pages)
		std::unordered_map<std::string, std::string> g_exact;
		std::vector<Pattern>                         g_pats;
		std::unordered_map<std::string, std::string> g_memo;
		bool                                         g_on = false;

		bool                  g_logMissing = false;
		std::filesystem::path g_missingFile;
		std::set<std::string> g_missingSeen;

		std::string Trim(std::string s)
		{
			while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
			std::size_t a = 0;
			while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
			return s.substr(a);
		}

		std::vector<std::string> SplitHoles(std::string_view s)
		{
			std::vector<std::string> parts(1);
			for (std::size_t i = 0; i < s.size(); ++i) {
				if (s[i] == '{' && (i + 1 >= s.size() || s[i + 1] != '{')) {
					const auto c = s.find('}', i);
					if (c == std::string_view::npos) { parts.back() += s.substr(i); break; }
					parts.emplace_back();
					i = c;
					continue;
				}
				parts.back() += s[i];
			}
			return parts;
		}

		bool HasLetter(std::string_view s)
		{
			for (const unsigned char c : s)
				if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
			return false;
		}

		// the holes' pieces, or false (each hole at least one character, as lmatch)
		bool Match(std::string_view s, const Pattern& p, std::vector<std::string>& a_caps)
		{
			const auto& P = p.parts;
			const auto& last = P.back();
			if (s.size() < p.lit || !s.starts_with(P[0]) || s.size() < last.size() || !s.ends_with(last)) return false;
			a_caps.clear();
			std::size_t       pos = P[0].size();
			const std::size_t end = s.size() - last.size();
			for (std::size_t k = 1; k + 1 < P.size(); ++k) {
				if (pos + 1 > end) return false;
				const std::size_t at = P[k].empty() ? pos + 1 : s.find(P[k], pos + 1);
				if (at == std::string_view::npos || at + P[k].size() > end) return false;
				a_caps.emplace_back(s.substr(pos, at - pos));
				pos = at + P[k].size();
			}
			if (pos + 1 > end) return false;
			a_caps.emplace_back(s.substr(pos, end - pos));
			return true;
		}

		// {} = the next piece, {1}..{99} = that piece
		std::string Fill(std::string_view a_to, const std::vector<std::string>& a_caps)
		{
			std::string out;
			std::size_t next = 0;
			for (std::size_t i = 0; i < a_to.size(); ++i) {
				if (a_to[i] == '{') {
					std::size_t j = i + 1;
					int         n = 0, digits = 0;
					while (j < a_to.size() && digits < 2 && a_to[j] >= '0' && a_to[j] <= '9') { n = n * 10 + (a_to[j] - '0'); ++j; ++digits; }
					if (j < a_to.size() && a_to[j] == '}') {
						const std::size_t k = digits ? std::size_t(n > 0 ? n - 1 : 0) : next++;
						if (k < a_caps.size()) out += a_caps[k];
						i = j;
						continue;
					}
				}
				out += a_to[i];
			}
			return out;
		}

		std::string TrIn(const std::string& s, int a_depth, bool& a_found)
		{
			a_found = false;
			if (s.empty() || a_depth > 3) return s;
			if (const auto it = g_exact.find(s); it != g_exact.end()) { a_found = true; return it->second; }
			std::vector<std::string> caps;
			for (const auto& p : g_pats)
				if (Match(s, p, caps)) {
					for (auto& c : caps) { bool f = false; c = TrIn(c, a_depth + 1, f); }
					a_found = true;
					return Fill(p.to, caps);
				}
			// "Fold" in a file that has "fold" (and the other way round is left alone)
			const char f = s[0];
			if (f >= 'A' && f <= 'Z' && a_depth < 3) {
				std::string low = s;
				low[0] = char(f - 'A' + 'a');
				bool        fl = false;
				std::string r = TrIn(low, a_depth + 1, fl);
				if (fl && !r.empty()) {
					if (r[0] >= 'a' && r[0] <= 'z') r[0] = char(r[0] - 'a' + 'A');
					a_found = true;
					return r;
				}
			}
			return s;
		}

		// 0.1.43: a line built from pieces ("E: play again   L twice: leave", "Round 2  \xC2\xB7  25 gold"): the pieces and
		// the separators between them (runs of 3+ spaces, a middle dot with spaces around it) - as lang.js
		std::vector<std::pair<std::string, bool>> SplitSep(const std::string& s)
		{
			std::vector<std::pair<std::string, bool>> out;
			std::string                               cur;
			std::size_t                               i = 0;
			while (i < s.size()) {
				std::size_t j = i;
				while (j < s.size() && (s[j] == ' ' || s[j] == '\t')) ++j;
				const std::size_t sp = j - i;
				const bool dot = sp >= 1 && j + 1 < s.size() && static_cast<unsigned char>(s[j]) == 0xC2 && static_cast<unsigned char>(s[j + 1]) == 0xB7 &&
				                 j + 2 < s.size() && (s[j + 2] == ' ' || s[j + 2] == '\t');
				if (dot) {
					std::size_t k = j + 2;
					while (k < s.size() && (s[k] == ' ' || s[k] == '\t')) ++k;
					if (!cur.empty()) out.emplace_back(cur, false);
					cur.clear();
					out.emplace_back(s.substr(i, k - i), true);
					i = k;
					continue;
				}
				if (sp >= 3) {
					if (!cur.empty()) out.emplace_back(cur, false);
					cur.clear();
					out.emplace_back(s.substr(i, sp), true);
					i = j;
					continue;
				}
				if (sp > 0) { cur += s.substr(i, sp); i = j; continue; }
				cur += s[i++];
			}
			if (!cur.empty()) out.emplace_back(cur, false);
			return out;
		}

		std::string Js(std::string_view s)
		{
			std::string o = "\"";
			for (const char c : s) {
				switch (c) {
				case '"': o += "\\\""; break;
				case '\\': o += "\\\\"; break;
				case '\n': o += "\\n"; break;
				case '\r': break;
				case '\t': o += "\\t"; break;
				default:
					if (static_cast<unsigned char>(c) < 0x20) break;
					o += c;
				}
			}
			return o + "\"";
		}

		void Missing(const std::string& a_english)
		{
			if (!g_logMissing || g_missingFile.empty() || !HasLetter(a_english) || !g_missingSeen.insert(a_english).second) return;
			std::ofstream f(g_missingFile, std::ios::app | std::ios::binary);
			if (f) f << a_english << " ==> " << a_english << "\n";
		}
	}

	void Clear()
	{
		std::lock_guard lk(g_mx);
		g_pairs.clear();
		g_exact.clear();
		g_pats.clear();
		g_memo.clear();
		g_on = false;
	}

	int Load(const std::filesystem::path& a_file)
	{
		Clear();
		std::ifstream f(a_file, std::ios::binary);
		if (!f) return 0;
		std::lock_guard lk(g_mx);
		std::string line;
		bool        first = true;
		while (std::getline(f, line)) {
			if (first && line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF && static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) line.erase(0, 3);   // the UTF-8 mark
			first = false;
			const std::string t = Trim(line);
			if (t.empty() || t[0] == ';' || t[0] == '#') continue;
			const auto sep = t.find("==>");
			if (sep == std::string::npos) continue;
			std::string en = Trim(t.substr(0, sep)), to = Trim(t.substr(sep + 3));
			if (en.empty() || to.empty() || en == to) continue;   // (not translated yet: English stays)
			g_pairs.emplace_back(en, to);
			auto parts = SplitHoles(en);
			if (parts.size() == 1) { g_exact[en] = to; continue; }
			std::string lit;
			for (const auto& p : parts) lit += p;
			if (!HasLetter(lit)) continue;
			g_pats.push_back({ std::move(parts), to, lit.size() });
		}
		std::stable_sort(g_pats.begin(), g_pats.end(), [](const Pattern& a, const Pattern& b) { return a.lit > b.lit; });
		g_on = !g_pairs.empty();
		return int(g_pairs.size());
	}

	bool On() { return g_on; }

	std::string Tr(std::string_view a_english)
	{
		if (!g_on && !g_logMissing) return std::string(a_english);
		std::lock_guard lk(g_mx);
		std::string     s(a_english);
		if (const auto it = g_memo.find(s); it != g_memo.end()) return it->second;
		bool        found = false;
		std::string r;
		const auto  bits = SplitSep(s);
		if (bits.size() > 1 && !(g_on && g_exact.contains(s))) {   // the pieces first (a {} hole would swallow them)
			for (const auto& [t, sep] : bits) {
				if (sep || !HasLetter(t)) { r += t; continue; }
				bool f = false;
				r += g_on ? TrIn(t, 0, f) : t;
				if (!f) Missing(t);
			}
			found = true;
		} else {
			r = g_on ? TrIn(s, 0, found) : s;
			if (!found) Missing(s);
		}
		if (g_memo.size() > 20000) g_memo.clear();
		g_memo.emplace(s, r);
		return r;
	}

	std::string PairsJson()
	{
		std::lock_guard lk(g_mx);
		std::string     j = "[";
		for (const auto& [en, to] : g_pairs) j += (j.size() > 1 ? "," : "") + std::string("[") + Js(en) + "," + Js(to) + "]";
		return j + "]";
	}

	void LogMissing(bool a_on, const std::filesystem::path& a_file)
	{
		std::lock_guard lk(g_mx);
		g_logMissing = a_on;
		g_missingFile = a_file;
		g_memo.clear();
		if (!a_on) return;
		// what is in the file already is not written again
		std::ifstream f(a_file, std::ios::binary);
		std::string   line;
		while (f && std::getline(f, line)) {
			const auto sep = line.find("==>");
			if (sep != std::string::npos) g_missingSeen.insert(Trim(line.substr(0, sep)));
		}
	}

	void NoteMissing(std::string_view a_english)
	{
		std::lock_guard lk(g_mx);
		Missing(std::string(a_english));
	}
}
