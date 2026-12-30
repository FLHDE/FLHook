#pragma once
#include <FLHook.hpp>

/** @brief What a plugin says about itself. */
struct PluginDescription
{
	std::string name;
	std::string shortName;
	std::string description;
};

/** @brief A plugin that is loaded. */
struct PluginData : PluginDescription
{
	HMODULE dll = nullptr;
	std::wstring dllName;
	bool mayUnload = false;
	ReturnCode* returnCode = nullptr;
	bool resetCode = true;
	bool paused = false;
	const std::vector<Command>* commands = nullptr;
	const std::vector<Command>* adminCommands = nullptr;
	std::vector<Timer>* timers = nullptr;
	std::shared_ptr<PluginInfo> info = nullptr;
};

/** @brief A function of a plugin that FLHook calls. */
struct PluginHookData
{
	HookedCall targetFunction;
	PluginHook::FunctionType* hookFunction;
	HookStep step;
	int priority;
	std::shared_ptr<PluginData> plugin;
};

/**
 * @brief Finds where the plugins for a step of a function are in the list.
 * @param target The function.
 * @param step Before or after it.
 * @return The position.
 */
constexpr size_t GetHookIndex(HookedCall target, HookStep step)
{
	return static_cast<size_t>(target) * magic_enum::enum_count<HookStep>() + static_cast<size_t>(step);
}

/** @brief Loads plugins, and calls their functions. */
class PluginManager : public Singleton<PluginManager>
{
	std::array<std::vector<PluginHookData>, GetHookIndex(HookedCall::Count, HookStep::Before)> pluginHooks_;
	std::vector<std::shared_ptr<PluginData>> plugins_;
	uint version_ = 0;

	/**
	 * @brief Forgets all plugins.
	 * @param free Whether their DLLs are unloaded too.
	 */
	void ClearData(bool free);

  public:
	PluginManager();
	~PluginManager();

	/** @brief Loads all plugins in the folder that are not loaded yet. */
	void LoadAll(bool, CCmds*);

	/** @brief Unloads all plugins. */
	void UnloadAll();

	/**
	 * @brief Loads a plugin.
	 * @param fileName The name of the DLL, with or without ".dll".
	 */
	void Load(const std::wstring& fileName, CCmds*, bool);

	/**
	 * @brief Adds the hooks of a plugin, except those that can't work. Those with a higher priority are called first, all others in the order in which they
	 * were added.
	 * @param plugin The plugin.
	 * @param adminInterface Who gets to know how it went.
	 */
	void AddHooks(const std::shared_ptr<PluginData>& plugin, CCmds* adminInterface);

	/**
	 * @brief Unloads a plugin.
	 * @param shortName The short name of the plugin.
	 * @return The name of its DLL. It is an error if the plugin has to stay loaded.
	 */
	cpp::result<std::wstring, Error> Unload(const std::string& shortName);

	/**
	 * @brief Lets a plugin read its settings again. If it has no hook for that, it is unloaded and loaded again.
	 * @param shortName The short name of the plugin.
	 * @param adminInterface Who gets to know how it went.
	 * @return An error if it did not work.
	 */
	cpp::result<void, Error> Reload(const std::string& shortName, CCmds* adminInterface);

	/**
	 * @brief Checks whether a plugin is loaded when the server starts.
	 * @param fileName The name of the DLL, with or without ".dll".
	 * @return True if that is the case.
	 */
	static bool IsLoadedOnStart(const std::wstring& fileName);

	/**
	 * @brief Decides whether a plugin is loaded when the server starts, and saves the settings.
	 * @param fileName The name of the DLL, with or without ".dll".
	 * @param isLoaded Whether it is loaded.
	 */
	static void SetLoadedOnStart(const std::wstring& fileName, bool isLoaded);

	/**
	 * @brief Reads what a plugin says about itself, without running anything in it.
	 * @param file The DLL.
	 * @return The description. The texts are empty if this is no plugin, or one for an older version of FLHook.
	 */
	static PluginDescription ReadDescription(const std::filesystem::path& file);

	/**
	 * @brief Finds a plugin.
	 * @param fileName The name of the DLL, with or without ".dll".
	 * @return The plugin, or null if it is not loaded.
	 */
	std::shared_ptr<const PluginData> Find(const std::wstring& fileName) const;

	/**
	 * @brief A number that is another one each time a plugin was loaded or unloaded.
	 * @return The number.
	 */
	uint GetVersion() const { return version_; }

	// These four are for loops over all plugins

	/** @brief The first plugin. */
	auto begin() { return plugins_.begin(); }
	/** @brief The end of the list. */
	auto end() { return plugins_.end(); }
	/** @brief The first plugin. */
	auto begin() const { return plugins_.begin(); }
	/** @brief The end of the list. */
	auto end() const { return plugins_.end(); }

	/**
	 * @brief Calls all plugins that have a function for this.
	 * @param target The function of the game or of FLHook that it is about.
	 * @param step Before or after it.
	 * @param skipFunctionCall Receives whether a plugin wants to replace the function.
	 * @param args The arguments of the function.
	 * @return What the last plugin has returned that was called.
	 */
	template<typename ReturnType, typename... Args>
	ReturnType CallPlugins(HookedCall target, HookStep step, bool& skipFunctionCall, Args&&... args) const
	{
		using PluginCallType = ReturnType(Args & ...); // plugins get references to all arguments, also to temporary ones
		constexpr bool ReturnTypeIsVoid = std::is_same_v<ReturnType, void>;
		using NoVoidReturnType = std::conditional_t<ReturnTypeIsVoid, int, ReturnType>;

		NoVoidReturnType result {};
		TRY_HOOK
		{
			for (const auto& hook : pluginHooks_[GetHookIndex(target, step)])
			{
				const auto& plugin = hook.plugin;
				if (plugin->paused)
					continue;

				if (plugin->resetCode)
					*plugin->returnCode = ReturnCode::Default;

				TRY_HOOK
				{
					if constexpr (ReturnTypeIsVoid)
						reinterpret_cast<PluginCallType*>(hook.hookFunction)(args...); // not forwarded, the next plugin needs them too
					else
						result = reinterpret_cast<PluginCallType*>(hook.hookFunction)(args...);
				}
				CATCH_HOOK({ AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in plugin '{}' in {}", plugin->name, __FUNCTION__)); });

				auto code = *plugin->returnCode;

				if ((code & ReturnCode::SkipFunctionCall) != ReturnCode::Default)
					skipFunctionCall = true;

				if ((code & ReturnCode::SkipPlugins) != ReturnCode::Default)
					break;
			}
		}
		CATCH_HOOK({ AddLog(LogType::Normal, LogLevel::Err, std::format("Exception {}", __FUNCTION__)); });

		if constexpr (!ReturnTypeIsVoid)
			return result;
	}
};

/**
 * @brief Calls the plugins before a function.
 * @param target The function.
 * @param args The arguments of the function.
 * @return Whether the function must not be called, because a plugin replaces it. If it returns something, there is also the value from the plugin.
 */
template<typename ReturnType = void, typename... Args>
auto CallPluginsBefore(HookedCall target, Args&&... args)
{
	bool skip = false;
	if constexpr (std::is_same_v<ReturnType, void>)
	{
		PluginManager::Get()->CallPlugins<void>(target, HookStep::Before, skip, std::forward<Args>(args)...);
		return skip;
	}
	else
	{
		ReturnType result = PluginManager::Get()->CallPlugins<ReturnType>(target, HookStep::Before, skip, std::forward<Args>(args)...);
		return std::make_tuple(result, skip);
	}
}

/**
 * @brief Calls the plugins after a function.
 * @param target The function.
 * @param args The arguments of the function.
 */
template<typename... Args>
void CallPluginsAfter(HookedCall target, Args&&... args)
{
	bool dontCare = false;
	PluginManager::Get()->CallPlugins<void>(target, HookStep::After, dontCare, std::forward<Args>(args)...);
}

/**
 * @brief Calls the plugins at one of the steps in the middle of a function.
 * @param target The function.
 * @param step The step.
 * @param args The arguments of the function.
 * @return True if the rest of the function must not be called.
 */
template<typename... Args>
bool CallPluginsOther(HookedCall target, HookStep step, Args&&... args)
{
	bool skip = false;
	PluginManager::Get()->CallPlugins<void>(target, step, skip, std::forward<Args>(args)...);
	return skip;
}
