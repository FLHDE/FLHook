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

/** @brief The version of the headers in this folder. It gets into each plugin when that is compiled, and FLHook does not load a plugin that does not fit. */
struct PluginVersion
{
	int major = 0; // Raise this if all plugins have to be compiled again
	int minor = 0; // Raise this if there is something new that a plugin can use
};
// This is not the version of FLHook, which is in CHANGELOG.md
constexpr PluginVersion CURRENT_VERSION = {1, 0};

#ifndef FLHOOK
/**
 * @brief Tells FLHook for which version the plugin was made.
 * @param version Receives the version.
 */
extern "C" EXPORT inline void ExportPluginVersion(PluginVersion* version)
{
	*version = CURRENT_VERSION;
}
#endif

/** @brief What happens after a plugin has handled something. */
enum class ReturnCode
{
	Default = 0,
	SkipPlugins = 1,
	SkipFunctionCall = 2,
	SkipAll = SkipPlugins | SkipFunctionCall,
};

/**
 * @brief Combines two codes.
 * @param a The first code.
 * @param b The second code.
 * @return The bits that are set in both.
 */
inline ReturnCode operator&(ReturnCode a, ReturnCode b)
{
	return ReturnCode(static_cast<uint>(a) & static_cast<uint>(b));
}

/** @brief A function that is called regularly. */
struct Timer
{
	std::function<void()> function;
	mstime intervalInSeconds;
	mstime lastTime = 0;
};

/** @brief A function of a plugin that FLHook calls. */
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
	/**
	 * @brief Lets FLHook call a function of the plugin.
	 * @param targetFunction The function of the game or of FLHook that it is about.
	 * @param hookFunction The function of the plugin.
	 * @param step Whether it is called before or after the other function.
	 * @param priority Plugins with a higher number are called first.
	 */
	template<typename Func>
	PluginHook(HookedCall targetFunction, Func* hookFunction, HookStep step = HookStep::Before, int priority = 0)
	    : targetFunction_(targetFunction), hookFunction_(reinterpret_cast<FunctionType*>(hookFunction)), step_(step), priority_(priority)
	{
	}

	friend class PluginManager;
};

/**
 * @brief Declares a function that other plugins can call, in a class that inherits from PluginCommunicator.
 * @param name The name of the function. Its arguments follow.
 */
#define PluginCall(name, ...) (*(name))(__VA_ARGS__)

/** @brief Lets plugins call each other. A plugin that offers functions inherits from this. */
class DLL PluginCommunicator
{
  public:
	using EventSubscription = void (*)(int id, void* data);

	/**
	 * @brief Tells all listeners that something has happened.
	 * @param id The number of the event.
	 * @param data What the event is about.
	 */
	void Dispatch(int id, void* data) const;

	/**
	 * @brief Adds a function that is called for each event.
	 * @param listener The name of the plugin that listens.
	 * @param event The function.
	 */
	void AddListener(const std::string& listener, EventSubscription event);

	std::string plugin;
	explicit PluginCommunicator(std::string plugin) : plugin(std::move(plugin)) {}

	/**
	 * @brief Offers functions to other plugins.
	 * @param communicator The object with the functions.
	 */
	static void ExportPluginCommunicator(PluginCommunicator* communicator);

	/**
	 * @brief Finds the functions that another plugin offers.
	 * @param plugin The name of the other plugin.
	 * @param subscription A function that is called for its events, or null.
	 * @return The object with the functions, or null if the other plugin is not loaded.
	 */
	static PluginCommunicator* ImportPluginCommunicator(const std::string& plugin, PluginCommunicator::EventSubscription subscription = nullptr);

  private:
	std::map<std::string, EventSubscription> listeners;
};

/** @brief What a plugin tells FLHook about itself. */
struct PluginInfo
{
	/**
	 * @brief Decides whether the plugin can be loaded and unloaded while the server is running.
	 * @param unload With false, it can only be loaded when the server starts, and stays until it stops.
	 */
	DLL void SetMayUnload(bool unload);

	/**
	 * @brief Sets a function that is called before the plugin is unloaded. A plugin with threads or connections has to end them there, because it stays in
	 * memory as long as one of its threads runs. This is not called when the server shuts down.
	 * @param function The function.
	 */
	DLL void SetBeforeUnload(void (*function)());

	/**
	 * @brief Decides whether FLHook sets the return code to its default before each call.
	 * @param reset Whether it does.
	 */
	DLL void SetAutoResetCode(bool reset);

	/**
	 * @brief Tells FLHook where the plugin has its return code.
	 * @param returnCode The variable.
	 */
	DLL void SetReturnCode(ReturnCode* returnCode);

	/**
	 * @brief Lets FLHook call a function of the plugin.
	 * @param hook The function, and when it is called.
	 */
	DLL void AddHook(const PluginHook& hook);

	/**
	 * @brief Lets FLHook call a function of the plugin.
	 * @param targetFunction The function of the game or of FLHook that it is about.
	 * @param hookFunction The function of the plugin.
	 * @param step Whether it is called before or after the other function.
	 * @param priority Plugins with a higher number are called first.
	 */
	template<typename Func>
	void AddHook(HookedCall targetFunction, Func* hookFunction, HookStep step = HookStep::Before, int priority = 0)
	{
		AddHook(PluginHook(targetFunction, hookFunction, step, priority));
	}

	/** @brief Adds commands for players. */
	DLL void SetCommands(const std::vector<Command>*);

	/** @brief Adds commands for admins. */
	DLL void SetAdminCommands(const std::vector<Command>*);

	/** @brief Adds functions that are called again and again. */
	DLL void SetTimers(const std::vector<Timer>*);

	/**
	 * @brief Lets the admins of the server change the settings in the window.
	 * @param file The file with the settings.
	 * @param info The description of the settings.
	 */
	DLL void SetSettings(const std::string& file, SettingInfo info);

	/** @brief Lets the admins of the server change the settings in the window. T is the class that is read from the file. */
	template<typename T>
	void SetSettings()
	{
		SetSettings(T().File(), Serializer::Describe<T>());
	}

#ifdef FLHOOK
	bool mayUnload_ = true, resetCode_ = true;
	void (*beforeUnload_)() = nullptr;
	ReturnCode* returnCode_ = nullptr;
	std::list<PluginHook> hooks_;
	const std::vector<Command>* commands_ = nullptr;
	const std::vector<Command>* adminCommands_ = nullptr;
	std::vector<Timer>* timers_ = nullptr;
	std::string settingsFile_;
	SettingInfo settings_;
#endif
};

/**
 * @brief Describes the plugin. These texts are only data in its DLL, so FLHook can also read them if the plugin is switched off, without running it.
 * @param name The name that players and admins see, e.g. "Bank".
 * @param shortName The name for commands like .loadplugin, e.g. "bank". The DLL has the same name.
 * @param description What the plugin does, in one or two sentences. The window shows this, and the guide in docs is made from it.
 */
#define DescribePlugin(name, shortName, description)                  \
	extern "C" EXPORT const char ExportPluginName[] = name;           \
	extern "C" EXPORT const char ExportPluginShortName[] = shortName; \
	extern "C" EXPORT const char ExportPluginDescription[] = description

/**
 * @brief Writes the function that Windows calls when it loads the plugin.
 * @param ... What has to be done if the plugin is loaded while the server runs. It can be left out.
 */
#define DefaultDllMain(...)                                                                                              \
	BOOL WINAPI DllMain([[maybe_unused]] HINSTANCE dll, [[maybe_unused]] DWORD reason, [[maybe_unused]] LPVOID reserved) \
	{                                                                                                                    \
		if (CoreGlobals::GetConst()->flhookReady && reason == DLL_PROCESS_ATTACH)                                        \
		{                                                                                                                \
			__VA_ARGS__;                                                                                                 \
		}                                                                                                                \
		return true;                                                                                                     \
	}
/**
 * @brief The same for a plugin with settings, which reads them if it is loaded while the server runs.
 * @param loadSettings The function that reads them.
 */
#define DefaultDllMainSettings(loadSettings) DefaultDllMain(loadSettings())
