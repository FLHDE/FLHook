#include "Hooks/Interface.hpp"
#include "Data/Bases.hpp"
#include "Features/AddressBans.hpp"
#include "Features/Heartbeat.hpp"
#include "Features/ShutdownTimer.hpp"
#include "Features/StartupCache.hpp"
#include "Features/Timers.hpp"
#include "Helpers/Game.hpp"
#include "Helpers/Player/Player.hpp"

namespace IServerImplHook
{
	/** @brief Prepares FLHook before the server starts. */
	static void BeforeStartup()
	{
		InitFLHookBeforeStartup();

		StartupCache::Init();
	}

	/**
	 * @brief Prepares what needs a running server.
	 * @param startupInfo The settings of the server.
	 */
	static void AfterStartup(const SStartupInfo& startupInfo)
	{
		// Before the plugins are called, because some create ships and stations then
		TRY_HOOK
		{
			FindGameFunctions();
		}
		CATCH_HOOK({})

		// How many players can join. FLHook has made room for more than that.
		WriteProcMem(SRV_ADDR(0xB0264), &startupInfo.iMaxPlayers, sizeof(startupInfo.iMaxPlayers));

		LoadBaseMarket();

		MailManager::Get()->CleanUpOldMail();

		StartupCache::Done();

		Console::ConInfo("FLHook Ready");

		CoreGlobals::Get()->flhookReady = true;
	}

	/** @brief Called when the server starts. */
	bool __stdcall Startup(SStartupInfo const& startupInfo)
	{
		BeforeStartup();
		auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IServerImpl__Startup, startupInfo);
		if (!skip)
			CALL_SERVER(result = Server.Startup(startupInfo));
		AfterStartup(startupInfo);
		CallPluginsAfter(HookedCall::IServerImpl__Startup, startupInfo);
		return result;
	}

	Timer timers[] = {
	    {ProcessPendingCommands, 50},
	    {TimerCheckKick, 1000},
	    {TimerNPCAndF1Check, 50},
	    {TimerSaveCharacters, 1000},
	    {AddressBans::CheckHostNames, 0},
	    {TimerTempBanCheck, 15000},
	    {ShutdownTimer::Check, 500},
	    {Heartbeat::Send, 10000},
	};

	/** @brief Calls the timers of FLHook and the plugins, and runs what waits in the console and on the admin socket. */
	static void BeforeUpdate()
	{
		static bool firstTime = true;
		if (firstTime)
		{
			InitFLHookBeforeFirstUpdate();
			firstTime = false;
		}

		const auto currentTime = Hk::Time::GetUnixMiliseconds();
		for (auto& timer : timers)
		{
			// The intervals of these are in milliseconds, whatever the name says. Those of plugins are in seconds.
			if ((currentTime - timer.lastTime) >= timer.intervalInSeconds)
			{
				timer.lastTime = currentTime;
				timer.function();
			}
		}

		for (const auto& plugin : PluginManager::GetRef())
		{
			if (!plugin->timers)
				continue;

			for (auto& timer : *plugin->timers)
			{
				if ((currentTime - timer.lastTime) < (timer.intervalInSeconds * 1000))
					continue;

				timer.lastTime = currentTime;
				TRY_HOOK
				{
					timer.function();
				}
				CATCH_HOOK({ AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in a timer of plugin '{}'", plugin->name)); })
			}
		}

		auto globals = CoreGlobals::Get();
		char* data = nullptr;
		memcpy(&data, flServerData + 0x40, 4);
		memcpy(&globals->serverLoadInMs, data + 0x204, 4);
		memcpy(&globals->playerCount, data + 0x208, 4);
	}

	/** @brief Called again and again while the server runs. */
	int __stdcall Update()
	{
		auto [result, skip] = CallPluginsBefore<int>(HookedCall::IServerImpl__Update);
		BeforeUpdate();
		if (!skip)
		{
			CALL_SERVER(result = Server.Update());
			Hk::Player::EndLandings();
		}
		CallPluginsAfter(HookedCall::IServerImpl__Update);
		return result;
	}

	/** @brief Removes FLHook after the server has stopped. */
	static void AfterShutdown()
	{
		FLHookShutdown();
	}

	/** @brief Called when the server stops. */
	void __stdcall Shutdown()
	{
		AddLog(LogType::Normal, LogLevel::Debug, "Shutdown()");
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Shutdown))
			CALL_SERVER(Server.Shutdown());
		AfterShutdown();
	}
} // namespace IServerImplHook
