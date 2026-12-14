#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#define DLLEXPORT
namespace logger {
template <class... A> void info(std::format_string<A...> f, A&&... a) { std::puts(std::format(f, std::forward<A>(a)...).c_str()); }
template <class... A> void warn(std::format_string<A...> f, A&&... a) { std::puts(std::format(f, std::forward<A>(a)...).c_str()); }
}
namespace RE {
using FormID = std::uint32_t;
struct NiPoint3 { float x = 0, y = 0, z = 0; };
template <class T> struct NiPointer { T* p = nullptr; T* get() const { return p; } };
struct TESObjectREFR;
struct ObjectRefHandle { NiPointer<TESObjectREFR> get() const { return {}; } };
struct TESForm { FormID GetFormID() const { return 0; } template <class T> static T* LookupByID(FormID) { return nullptr; } };
struct TESObjectCELL : TESForm {};
struct TESObjectREFR : TESForm {
	NiPoint3 GetPosition() const { return {}; } TESObjectCELL* GetParentCell() const { return nullptr; }
	void MoveTo(TESObjectREFR*) {} void SetPosition(NiPoint3, bool) {}
};
enum class SIT_SLEEP_STATE : std::uint32_t { kNormal = 0, kWantToSit = 1, kWaitingForSitAnim = 2, kIsSitting = 3 };
struct TESFaction : TESForm {};
struct ActorState { SIT_SLEEP_STATE GetSitSleepState() const { return SIT_SLEEP_STATE::kNormal; } };
struct Actor : TESObjectREFR {
	ObjectRefHandle GetOccupiedFurniture() const { return {}; } void EvaluatePackage(bool, bool) {}
	const char* GetDisplayFullName() { return ""; } ActorState* AsActorState() { return nullptr; }
	bool IsInFaction(const TESFaction*) const { return false; } void AddToFaction(TESFaction*, std::int8_t) {} void RemoveFromFaction(TESFaction*) {}
};
struct PlayerCharacter : Actor { static PlayerCharacter* GetSingleton() { return nullptr; } };
struct TESQuest : TESForm {
	bool IsEnabled() const { return false; } bool IsStopping() const { return false; } bool IsRunning() const { return false; }
	bool Start() { return false; } void Stop() {} void ForceRefIntoAlias(std::uint32_t, TESObjectREFR*) {}
	ObjectRefHandle GetAliasedRef(std::uint32_t) const { return {}; }
};
struct TESDataHandler { static TESDataHandler* GetSingleton() { return nullptr; } FormID LookupFormID(FormID, std::string_view) { return 0; } };
struct Calendar { static Calendar* GetSingleton() { return nullptr; } float GetHoursPassed() const { return 0; } };
struct BSFixedString { BSFixedString(const char*) {} };
struct DialogueMenu { static constexpr const char* MENU_NAME = "Dialogue Menu"; };
struct Console { static constexpr const char* MENU_NAME = "Console"; };
struct UI { static UI* GetSingleton() { return nullptr; } bool GameIsPaused() { return false; } bool IsMenuOpen(BSFixedString) { return false; } };
enum class INPUT_EVENT_TYPE { kButton };
enum class INPUT_DEVICE { kKeyboard };
struct ButtonEvent { std::uint32_t GetIDCode() const { return 0; } bool IsDown() const { return false; } };
struct InputEvent { InputEvent* next = nullptr; INPUT_EVENT_TYPE GetEventType() const { return {}; } INPUT_DEVICE GetDevice() const { return {}; } ButtonEvent* AsButtonEvent() { return nullptr; } };
enum class BSEventNotifyControl { kContinue };
template <class E> struct BSTEventSource {};
template <class E> struct BSTEventSink { virtual BSEventNotifyControl ProcessEvent(const E*, BSTEventSource<E>*) = 0; };
struct BSInputDeviceManager { static BSInputDeviceManager* GetSingleton() { return nullptr; } template <class S> void AddEventSink(S*) {} };
}
namespace REL {
struct Module { static bool IsVR() { return false; } };
struct RelocationID { RelocationID(int, int) {} };
template <class T = std::uintptr_t> struct Relocation {
	Relocation() = default; Relocation(RelocationID, int) {} std::uintptr_t address() const { return 0; }
	template <class... A> auto operator()(A...) const {} Relocation& operator=(std::uintptr_t) { return *this; }
};
}
namespace SKSE {
struct TaskInterface { void AddTask(std::function<void()>) {} };
inline TaskInterface* GetTaskInterface() { return nullptr; }
struct Trampoline { void create(std::size_t) {} template <std::size_t N, class F> std::uintptr_t write_call(std::uintptr_t, F) { return 0; } };
inline Trampoline& GetTrampoline() { static Trampoline t; return t; }
struct SerializationInterface { bool OpenRecord(std::uint32_t, std::uint32_t) { return false; } template <class T> void WriteRecordData(const T&) {} template <class T> void ReadRecordData(T&) {} };
}
