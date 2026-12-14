#pragma once
// The Golden Septim: translations (0.1.43, his wish: "there will be many people who translate").
//
// The same design as his Cloud District Hold'em (1.0.1): SKSE\Plugins\GoldenSeptim\Lang\<Language>.txt, chosen with
// Language=<name> in GoldenSeptim.ini (empty = English). One line per text:
//     You need {} gold for this table. ==> Du brauchst {} Gold fuer diesen Tisch.
// {} is a hole: whatever the game puts there (a number, a name, a key) - the piece is translated too when the file has
// it. {1} {2} ... in the right side put the holes in another order. Lines starting with ; or # are notes.
// _template_english.txt in that folder lists every text; a translator copies it to <language>.txt and translates the
// right sides. The DLL translates what it shows (the HUD, the table buttons); the pages get the same lines
// (window.gsLang) and lang.js translates what they show. Names in GoldenSeptim.esp: xTranslator. Voices: English.

#include <filesystem>
#include <string>
#include <string_view>

namespace casino::lang
{
	int         Load(const std::filesystem::path& a_file);   // the number of translated lines (0: English)
	void        Clear();
	bool        On();                                        // a language is loaded
	std::string Tr(std::string_view a_english);              // the text in the chosen language (or as it was)
	std::string PairsJson();                                 // [[english, translated], ...] for the pages
	void        LogMissing(bool a_on, const std::filesystem::path& a_file);   // LangLogMissing=1: texts not in the file
	void        NoteMissing(std::string_view a_english);     // (a page found one: lang.js tells the DLL)
}
