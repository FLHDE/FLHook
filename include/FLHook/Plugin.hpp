#pragma once

// What a plugin tells FLHook about itself, and how plugins call each other

#include <FLHook/CoreGlobals.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Features/Commands.hpp>
#include <FLHook/Hooks/HookedCall.hpp>
#include <FLHook/Serialization/Serializer.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <functional>
#include <list>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

enum class PluginMajorVersion
{
	UNDEFINED = -1,
	// We started doing this from 4 onwards
	VERSION_04 = 4,
};

// Define most ahead of time
enum class PluginMinorVersion
{
	UNDEFINED = -1,
	VERSION_00 = 0,
	VERSION_01,
	VERSION_02,
	VERSION_03,
	VERSION_04,
	VERSION_05,
	VERSION_06,
	VERSION_07,
	VERSION_08,
	VERSION_09,
};

enum class ReturnCode
{
	Default = 0,
	SkipPlugins = 1,
	SkipFunctionCall = 2,
	SkipAll = SkipPlugins | SkipFunctionCall,
};

inline ReturnCode operator&(ReturnCode a, ReturnCode b)
{
	return ReturnCode(static_cast<uint>(a) & static_cast<uint>(b));
}

struct Timer
{
	std::function<void()> func;
	mstime intervalInSeconds;
	mstime lastTime = 0;
};

constexpr PluginMajorVersion CurrentMajorVersion = PluginMajorVersion::VERSION_04;
constexpr PluginMinorVersion CurrentMinorVersion = PluginMinorVersion::VERSION_00;

const std::wstring VersionInformation = std::to_wstring(static_cast<int>(CurrentMajorVersion)) + L"." + std::to_wstring(static_cast<int>(CurrentMinorVersion));

class PluginHook
{
  public:
	using FunctionType = void();

  private:
	HookedCall targetFunction_;
	FunctionType* hookFunction_;
	HookStep step_;
	int priority_;

  public:
	template<typename Func>
	PluginHook(HookedCall targetFunction, Func* hookFunction, HookStep step = HookStep::Before, int priority = 0)
	    : targetFunction_(targetFunction), hookFunction_(reinterpret_cast<FunctionType*>(hookFunction)), step_(step), priority_(priority)
	{
		switch (step)
		{
			case HookStep::Before:
				if (targetFunction == HookedCall::FLHook__LoadSettings)
					throw std::invalid_argument("Load settings can only be called HookStep::After.");
				break;
			case HookStep::After:
				break;
			default:;
		}
	}

	friend class PluginManager;
};

#define PluginCall(name, ...) (*(name))(__VA_ARGS__)

// Inherit from this to define a IPC (Inter-Plugin Communication) class.
class DLL PluginCommunicator
{
  public:
	using EventSubscription = void (*)(int id, void* dataPack);
	void Dispatch(int id, void* dataPack) const;
	void AddListener(const std::string& listener, EventSubscription event);

	std::string plugin;
	explicit PluginCommunicator(std::string plugin) : plugin(std::move(plugin)) {}

	static void ExportPluginCommunicator(PluginCommunicator* communicator);
	static PluginCommunicator* ImportPluginCommunicator(const std::string& plugin, PluginCommunicator::EventSubscription subscription = nullptr);

  private:
	std::map<std::string, EventSubscription> listeners;
};

struct PluginInfo
{
	DLL void versionMajor(PluginMajorVersion version);
	DLL void versionMinor(PluginMinorVersion version);
	DLL void name(const char* name);
	DLL void shortName(const char* shortName);
	DLL void mayUnload(bool unload);
	DLL void autoResetCode(bool reset);
	DLL void returnCode(ReturnCode* returnCode);
	DLL void addHook(const PluginHook& hook);
	DLL void commands(const std::vector<Command>*);
	DLL void adminCommands(const std::vector<Command>*);
	DLL void timers(const std::vector<Timer>*);
	DLL void settings(const std::string& file, SettingInfo info);

	//! Lets the admins of the server change the settings in the window. T is the class that is read from the file.
	template<typename T>
	void settings()
	{
		settings(T().File(), Serializer::Describe<T>());
	}

#ifdef FLHOOK
	template<typename... Args>
	void addHook(Args&&... args)
	{
		addHook(PluginHook(std::forward<Args>(args)...));
	}

	PluginMajorVersion versionMajor_ = PluginMajorVersion::UNDEFINED;
	PluginMinorVersion versionMinor_ = PluginMinorVersion::UNDEFINED;
	std::string name_, shortName_;
	bool mayUnload_ = false, resetCode_ = true;
	ReturnCode* returnCode_ = nullptr;
	std::list<PluginHook> hooks_;
	const std::vector<Command>* commands_ = nullptr;
	const std::vector<Command>* adminCommands_ = nullptr;
	std::vector<Timer>* timers_ = nullptr;
	std::string settingsFile_;
	SettingInfo settings_;
#else
	template<typename... Args>
	void emplaceHook(Args&&... args)
	{
		PluginHook ph(std::forward<Args>(args)...);
		addHook(ph);
	}
#endif
};

#define DefaultDllMain(x)                                                                                                \
	BOOL WINAPI DllMain([[maybe_unused]] HINSTANCE dll, [[maybe_unused]] DWORD reason, [[maybe_unused]] LPVOID reserved) \
	{                                                                                                                    \
		if (CoreGlobals::c()->flhookReady && reason == DLL_PROCESS_ATTACH)                                               \
		{                                                                                                                \
			x;                                                                                                           \
		}                                                                                                                \
		return true;                                                                                                     \
	}
#define DefaultDllMainSettings(loadSettings) DefaultDllMain(loadSettings())
