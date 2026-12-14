#pragma once
// The Golden Septim: the house's own books and boards (0.1.36c, his wish: "simple and informative, immersive and role
// friendly"):
// - the House Rules (the book on the clerk's desk): an open book (rules.html), one game per page with its symbol, how to
//   play it and its keys - the keys as you set them.
// - the House Signals (a board on the reception wall): click an action, press a key - every casino key in one place
//   (keys.html). Kept in Data\SKSE\Plugins\GoldenSeptim_Keys.ini (not in the save: they are yours, not the character's).
// The rest of the DLL asks Canon() what a pressed key means, and Name() what to call a key in its texts.
#include <cstdint>
#include <string>

namespace MAGELIGHT_API { struct EventData; }

namespace casino::house
{
	void SetupViews();                                    // from SetupMagelight
	bool OnUIEvent(const MAGELIGHT_API::EventData* a_event);
	bool OnActivate(RE::TESObjectREFR* a_ref);            // the rules book, the signals board
	void LoadKeys();                                      // at start and after every load (the ini too)

	// where a key is pressed: at a table (not Liar's Dice), at Liar's Dice, in a contest, in the dance contest, outside
	enum Ctx : std::uint8_t { kTable = 1, kLiars = 2, kContest = 4, kDance = 8, kOutside = 16 };
	// the pressed key (DirectInput code) -> the code the games know (their defaults: 38 = L leave, 28 = Enter, ...),
	// 0 = not one of ours here (the game keeps it). A key the player moved elsewhere answers 0 in its old place.
	std::uint32_t Canon(std::uint32_t a_pressed, std::uint8_t a_ctx);
	std::uint32_t Bound(const char* a_action);            // the key (DirectInput code) the action is on now
	std::string   Name(const char* a_action);             // its name for a text: "L", "Enter", "Up"
	std::string   Main();                                 // the main move's key (the game's Activate: "E")
	std::string   KeysJson();                             // {"leave":{"dx":38,"vk":76,"n":"L"},...} for the pages
	bool          OpenRules(const std::string& a_title);  // 0.1.39: the House Rules book, open at that game's page (its title)
	bool          RulesOpen();
}
