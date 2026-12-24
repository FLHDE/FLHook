#pragma once
#include <FLHook.hpp>

struct PluginData
{
	std::string name;
	std::string shortName;
	HMODULE dll = nullptr;
	std::wstring dllName;
	bool mayUnload = false;
	ReturnCode* returnCode = nullptr;
	bool resetCode = true;
	bool paused = false;
	const std::vector<Command>* commands = nullptr;
	const std::vector<Command>* adminCommands = nullptr;
	std::vector<Timer>* timers = nullptr;
	std::shared_ptr<PluginInfo> pInfo = nullptr;
};

struct PluginHookData
{
	HookedCall targetFunction;
	PluginHook::FunctionType* hookFunction;
	HookStep step;
	int priority;
	std::shared_ptr<PluginData> plugin;
};

inline bool operator<(const PluginHookData& lhs, const PluginHookData& rhs)
{
	return lhs.priority > rhs.priority;
}

constexpr size_t GetHookIndex(HookedCall target, HookStep step)
{
	return static_cast<size_t>(target) * magic_enum::enum_count<HookStep>() + static_cast<size_t>(step);
}

class PluginManager : public Singleton<PluginManager>
{
	std::array<std::vector<PluginHookData>, GetHookIndex(HookedCall::Count, HookStep::Before)> pluginHooks_;
	std::vector<std::shared_ptr<PluginData>> plugins_;
	uint version_ = 0;

	void clearData(bool free);
	void addHooks(const std::shared_ptr<PluginData>& plugin, CCmds* adminInterface);

  public:
	PluginManager();
	~PluginManager();

	void loadAll(bool, CCmds*);
	void unloadAll();

	void load(const std::wstring& fileName, CCmds*, bool);
	cpp::result<std::wstring, Error> unload(const std::string& shortName);

	//! Whether the settings say that the plugin is loaded when the server starts. The name is that of the file, with or without ".dll".
	static bool isLoadedOnStart(const std::wstring& fileName);
	static void setLoadedOnStart(const std::wstring& fileName, bool isLoaded);
	//! Returns nothing if the plugin is not loaded.
	std::shared_ptr<const PluginData> find(const std::wstring& fileName) const;

	//! Is another one each time a plugin was loaded or unloaded.
	uint GetVersion() const { return version_; }

	auto begin() { return plugins_.begin(); }
	auto end() { return plugins_.end(); }
	auto begin() const { return plugins_.begin(); }
	auto end() const { return plugins_.end(); }

	template<typename ReturnType, typename... Args>
	ReturnType callPlugins(HookedCall target, HookStep step, bool& skipFunctionCall, Args&&... args) const
	{
		using PluginCallType = ReturnType(Args...);
		constexpr bool ReturnTypeIsVoid = std::is_same_v<ReturnType, void>;
		using NoVoidReturnType = std::conditional_t<ReturnTypeIsVoid, int, ReturnType>;

		NoVoidReturnType ret {};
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
						ret = reinterpret_cast<PluginCallType*>(hook.hookFunction)(args...);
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
			return ret;
	}
};

template<typename ReturnType = void, typename... Args>
auto CallPluginsBefore(HookedCall target, Args&&... args)
{
	bool skip = false;
	if constexpr (std::is_same_v<ReturnType, void>)
	{
		PluginManager::i()->callPlugins<void>(target, HookStep::Before, skip, std::forward<Args>(args)...);
		return skip;
	}
	else
	{
		ReturnType ret = PluginManager::i()->callPlugins<ReturnType>(target, HookStep::Before, skip, std::forward<Args>(args)...);
		return std::make_tuple(ret, skip);
	}
}

template<typename... Args>
void CallPluginsAfter(HookedCall target, Args&&... args)
{
	bool dontCare = false;
	PluginManager::i()->callPlugins<void>(target, HookStep::After, dontCare, std::forward<Args>(args)...);
}

template<typename... Args>
bool CallPluginsOther(HookedCall target, HookStep step, Args&&... args)
{
	bool skip = false;
	PluginManager::i()->callPlugins<void>(target, step, skip, std::forward<Args>(args)...);
	return skip;
}
