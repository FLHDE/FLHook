#include "Hooks/Interface.hpp"
#include "Features/Mail.hpp"

namespace IServerImplHook
{
	// The maximum number of players we can support is MaxClientId
	// Add one to the maximum number to allow renames
	const int g_MaxPlayers = MaxClientId + 1;

	static void Startup__Inner(const SStartupInfo& si)
	{
		FLHookInit_Pre();

		// Startup the server with this number of players.
		char* address = (reinterpret_cast<char*>(hModServer) + ADDR_SRV_PLAYERDBMAXPLAYERSPATCH);
		char nop[] = {'\x90'};
		char movECX[] = {'\xB9'};
		WriteProcMem(address, movECX, sizeof(movECX));
		WriteProcMem(address + 1, &g_MaxPlayers, sizeof(g_MaxPlayers));
		WriteProcMem(address + 5, nop, sizeof(nop));

		StartupCache::Init();
	}

	static void Startup__InnerAfter(const SStartupInfo& si)
	{
		// Patch to set maximum number of players to connect. This is normally
		// less than MaxClientId
		char* address = (reinterpret_cast<char*>(hModServer) + ADDR_SRV_PLAYERDBMAXPLAYERS);
		WriteProcMem(address, reinterpret_cast<const void*>(&si.iMaxPlayers), sizeof(g_MaxPlayers));

		// read base market data from ini
		LoadBaseMarket();

		// Clean up any mail to chars that no longer exist
		MailManager::i()->CleanUpOldMail();

		StartupCache::Done();

		Console::ConInfo("FLHook Ready");

		CoreGlobals::i()->flhookReady = true;
	}

	bool __stdcall Startup(SStartupInfo const& si)
	{
		Startup__Inner(si);
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IServerImpl__Startup, si);
		if (!skip)
			CALL_SERVER(retVal = Server.Startup(si));
		Startup__InnerAfter(si);
		CallPluginsAfter(HookedCall::IServerImpl__Startup, si);
		return retVal;
	}

	Timer g_Timers[] = {
	    {ProcessPendingCommands, 50},
	    {TimerCheckKick, 1000},
	    {TimerNPCAndF1Check, 50},
	    {TimerCheckResolveResults, 0},
	    {TimerTempBanCheck, 15000},
	};

	static void Update__Inner()
	{
		static bool firstTime = true;
		if (firstTime)
		{
			FLHookInit();
			firstTime = false;
		}

		const auto currentTime = Hk::Time::GetUnixMiliseconds();
		for (auto& timer : g_Timers)
		{
			// This one isn't actually in seconds, but the plugins should be
			if ((currentTime - timer.lastTime) >= timer.intervalInSeconds)
			{
				timer.lastTime = currentTime;
				timer.func();
			}
		}

		for (std::shared_ptr<PluginData> plugin : PluginManager::ir())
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
					timer.func();
				}
				CATCH_HOOK({ AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in a timer of plugin '{}'", plugin->name)); })
			}
		}

		auto globals = CoreGlobals::i();
		char* data;
		memcpy(&data, g_FLServerDataPtr + 0x40, 4);
		memcpy(&globals->serverLoadInMs, data + 0x204, 4);
		memcpy(&globals->playerCount, data + 0x208, 4);
	}

	int __stdcall Update()
	{
		auto [retVal, skip] = CallPluginsBefore<int>(HookedCall::IServerImpl__Update);
		Update__Inner();
		if (!skip)
			CALL_SERVER(retVal = Server.Update());
		CallPluginsAfter(HookedCall::IServerImpl__Update);
		return retVal;
	}

	static void Shutdown__InnerAfter()
	{
		FLHookShutdown();
	}

	void __stdcall Shutdown()
	{
		AddLog(LogType::Normal, LogLevel::Debug, "Shutdown()");
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Shutdown))
			CALL_SERVER(Server.Shutdown());
		Shutdown__InnerAfter();
	}
} // namespace IServerImplHook
