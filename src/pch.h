#pragma once

#pragma warning(push)
#include <RE/Skyrim.h>
#include <REL/Relocation.h>
#include <SKSE/SKSE.h>
#pragma warning(pop)

#include <algorithm>
#include <array>
#include <unordered_map>
#include <atomic>
#include <cctype>
#include <functional>
#include <cstdlib>
#include <string>
#include <vector>
#include <mutex>
#include <string_view>
#include <functional>

using namespace std::literals;

namespace logger = SKSE::log;

#define DLLEXPORT __declspec(dllexport)

// 0.1.38 (his note: no sound on the UI buttons): every page with buttons gets the "gsClick" listener - the game's menu click
namespace casino { void ClickSounds(std::uint64_t a_view); }

// 1.04 (player report: "a brief hitch every few seconds in the hall", GuestSlots): TESDataHandler::LookupFormID(local,
// plugin) finds the plugin by NAME, one plugin after another - a guest's slot pull checked ~600 objects x 25 slot types
// that way, and with a big load order that is millions of name compares in one frame. The plugin is found once; its
// form ids are computed from its load index (an ESL-flagged copy too).
namespace casino {
	inline RE::FormID FastFormID(std::uint32_t a_local, std::string_view a_plugin)
	{
		static const RE::TESFile* file = nullptr;
		if (!a_local) return 0;
		if (!file) {
			auto* dh = RE::TESDataHandler::GetSingleton();
			file = dh ? dh->LookupModByName(a_plugin) : nullptr;
			if (!file || file->GetCompileIndex() == 0xFF) { file = nullptr; return 0; }   // (not loaded)
		}
		if (file->IsLight()) return 0xFE000000u | (std::uint32_t(file->GetSmallFileCompileIndex()) << 12) | (a_local & 0xFFFu);
		return (std::uint32_t(file->GetCompileIndex()) << 24) | (a_local & 0xFFFFFFu);
	}
	template <class T = RE::TESForm>
	inline T* FastForm(std::uint32_t a_local, std::string_view a_plugin)
	{
		const auto id = FastFormID(a_local, a_plugin);
		return id ? RE::TESForm::LookupByID<T>(id) : nullptr;
	}
}
