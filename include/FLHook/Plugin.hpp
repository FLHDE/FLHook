#pragma once

// What a plugin tells FLHook about itself, and how plugins call each other

#include <FLHook/CoreGlobals.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/FLCore.hpp>
#include <FLHook/Features/Commands.hpp>
#include <FLHook/Hooks/HookedCall.hpp>
#include <FLHook/Serialization/Serializer.hpp>
#include <FLHook/Serialization/SettingInfo.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <functional>
#include <list>
#include <map>
#include <string>
#include <vector>

//! The version of the headers in this folder. It gets into each plugin when that is compiled, and FLHook does not load a plugin that does not fit.
struct PluginVersion
{
	int major = 0; // Raise this if all plugins have to be compiled again
	int minor = 0; // Raise this if there is something new that a plugin can use
};
// If you change this, also change CHANGELOG.md, vcpkg.json and the title in AdminConsole.cpp
constexpr PluginVersion CurrentVersion = {0, 1};

#ifndef FLHOOK
extern "C" EXPORT inline void ExportPluginVersion(PluginVersion* version)
{
	*version = CurrentVersion;
}
#endif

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
	DLL void name(const char* name);
	DLL void shortName(const char* shortName);
	//! One or two sentences for the admins of the server, about what the plugin does. The window shows them, and the guide in docs is made from them.
	DLL void description(const char* description);
	//! With false, the plugin can only be loaded when the server starts, and stays until it stops.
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

	std::string name_, shortName_, description_;
	bool mayUnload_ = true, resetCode_ = true;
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
