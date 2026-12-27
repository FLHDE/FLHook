#include "ConnectionMonitor.h"

namespace Plugins::ConnectionMonitor
{
	constexpr int KickTimer = 10;
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Forgets what was measured for a player.
	 * @param client The player.
	 */
	void ClearConData(ClientId client)
	{
		global->connections[client] = {};
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		ClearConData(client);
	}

	/**
	 * @brief Bans a player for an hour if a value is too high.
	 * @param client The player.
	 * @param limit The highest value that is allowed, or 0 for no limit.
	 * @param value The value.
	 * @param reason The reason.
	 */
	static void KickIfAbove(ClientId client, uint limit, uint value, const std::string& reason)
	{
		if (!limit || value <= limit)
			return;

		ClearConData(client); // otherwise they are banned again and again until they have left
		AddKickLog(client, reason);
		TempBanManager::i()->AddTempBan(client, 60, stows(reason));
	}

	/** @brief Kicks players with a bad connection, but only if the server is busy. Is called regularly. */
	void TimerCheckKick()
	{
		// Nobody is kicked without a ban, because they would come back at once
		if (FLHookConfig::i()->general.tempBansEnabled && CoreGlobals::c()->serverLoadInMs >= global->config.minimumServerLoad)
		{
			for (const ClientId client : Hk::Client::GetClients())
			{
				const auto& config = global->config;
				const auto& con = global->connections[client];
				KickIfAbove(client, config.maximumLoss, con.averageLoss, "High loss");
				KickIfAbove(client, config.maximumPing, con.averagePing, "High ping");
				KickIfAbove(client, config.maximumFluctuation, con.pingFluctuation, "High ping fluctuation");
				KickIfAbove(client, config.maximumLag, con.lags, "High lag");
			}
		}

		// The server can give out IDs above the number of players that can join. With one of these, a player can't select a character.
		for (uint client = Players.GetMaxPlayerCount() + 1; client <= MaxClientId; client++)
		{
			if (Players[client].iOnlineId)
			{
				if (CAccount* acc = Players.FindAccountFromClientID(client))
				{
					acc->ForceLogout();
					Players.logout(client);
				}
			}
		}
	}

	/** @brief Measures the ping of all players. Is called regularly. */
	void TimerUpdatePingData()
	{
		for (const ClientId client : Hk::Client::GetClients())
		{
			const auto connectionInfo = Hk::Admin::GetConnectionStats(client);
			if (ClientInfo[client].tmF1TimeDisconnect || connectionInfo.has_error())
				continue;

			auto& con = global->connections[client];

			if (con.pingList.size() >= global->config.pingTime)
			{
				unsigned int lastPing = 0;
				con.averagePing = 0;
				con.pingFluctuation = 0;
				for (const auto& ping : con.pingList)
				{
					con.averagePing += ping;
					if (lastPing != 0)
					{
						con.pingFluctuation += std::max(ping, lastPing) - std::min(ping, lastPing);
					}
					lastPing = ping;
				}

				con.pingFluctuation /= con.pingList.size();
				con.averagePing /= con.pingList.size();
			}

			while (con.pingList.size() >= global->config.pingTime)
				con.pingList.pop_back();

			con.pingList.push_front(connectionInfo->dwRoundTripLatencyMS);
		}
	}

	/** @brief Measures the loss of all players. Is called regularly. */
	void TimerUpdateLossData()
	{
		float lossPercentage = 0;
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (ClientInfo[client].tmF1TimeDisconnect)
				continue;

			const auto connectionInfo = Hk::Admin::GetConnectionStats(client);
			if (connectionInfo.has_error())
				continue;
			const auto& connInfo = connectionInfo.value();

			auto& con = global->connections[client];

			if (con.lossList.size() >= (global->config.lossTime / LossInterval))
			{
				con.averageLoss = 0;
				for (const auto& loss : con.lossList)
					con.averageLoss += loss;

				con.averageLoss /= con.lossList.size();
			}

			while (con.lossList.size() >= (global->config.lossTime / LossInterval))
				con.lossList.pop_back();

			const uint newDrops = (connInfo.dwPacketsRetried + connInfo.dwPacketsDropped) - con.lastPacketsDropped;

			if (const uint newSent = (connInfo.dwPacketsSentGuaranteed + connInfo.dwPacketsSentNonGuaranteed) - con.lastPacketsSent; newSent > 0)
				lossPercentage = static_cast<float>(newDrops) / static_cast<float>(newSent) * 100.0f;
			else
				lossPercentage = 0.0;

			lossPercentage = std::min<float>(lossPercentage, 100);

			con.lossList.push_front(con.lastLoss);
			con.lastLoss = static_cast<uint>(lossPercentage);

			con.lastPacketsSent = connInfo.dwPacketsSentGuaranteed + connInfo.dwPacketsSentNonGuaranteed;
			con.lastPacketsDropped = connInfo.dwPacketsRetried + connInfo.dwPacketsDropped;
		}
	}

	/**
	 * @brief A player who undocks has not sent a position for a while, which is no lag.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		global->connections[client].lastObjUpdate = 0;
	}

	/**
	 * @brief Finds out from the positions that a client sends whether it lags.
	 * @param ui The position and the speed of the ship.
	 * @param client The player.
	 */
	void SPObjUpdate(struct SSPObjUpdateInfo const& ui, ClientId& client)
	{
		if (Hk::Client::GetInspect(client).has_error())
			return;

		const mstime timeNow = Hk::Time::GetUnixMiliseconds();
		const auto timestamp = static_cast<mstime>(ui.dTimestamp * 1000);

		auto& con = global->connections[client];

		if (global->config.lagUpdates && con.lastObjUpdate && (Hk::Client::GetEngineState(client) != ES_TRADELANE) && (ui.cState != 7))
		{
			const auto timeDiff = static_cast<uint>(timeNow - con.lastObjUpdate);
			const auto timestampDiff = static_cast<uint>(timestamp - con.lastObjTimestamp);
			const int diff = std::max(std::abs(static_cast<int>(timeDiff - timestampDiff)) - static_cast<int>(CoreGlobals::c()->serverLoadInMs), 0);
			const uint perc = timestampDiff ? static_cast<uint>(static_cast<float>(diff) / static_cast<float>(timestampDiff) * 100.0f) : 0;

			if (con.objUpdateIntervalsList.size() >= global->config.lagUpdates)
			{
				uint lags = 0;
				for (const auto& iv : con.objUpdateIntervalsList)
				{
					if (iv > global->config.lagThreshold)
						lags++;
				}

				con.lags = (lags * 100) / global->config.lagUpdates;
				while (con.objUpdateIntervalsList.size() >= global->config.lagUpdates)
					con.objUpdateIntervalsList.pop_front();
			}

			con.objUpdateIntervalsList.push_back(perc);
		}

		con.lastObjUpdate = timeNow;
		con.lastObjTimestamp = timestamp;
	}

	/**
	 * @brief Describes a value, for example "Loss: 3% (Max: 10%)".
	 * @param name What was measured.
	 * @param value The value.
	 * @param limit The highest value that is allowed, or 0 for no limit.
	 * @param unit The unit.
	 * @param isMeasured False if there are not enough measurements yet.
	 * @return The text.
	 */
	static std::wstring DescribeValue(const std::wstring& name, uint value, uint limit, const std::wstring& unit, bool isMeasured)
	{
		if (!isMeasured)
			return name + L": n/a";
		return std::format(L"{}: {}{}", name, value, unit) + (limit ? std::format(L" (Max: {}{})", limit, unit) : L"");
	}

	/**
	 * @brief The command /ping: shows the connection of the target, or that of the player if there is no target.
	 * @param client The player.
	 */
	void UserCmdPing(ClientId client)
	{
		const auto target = Hk::Player::GetTargetClientID(client);
		const auto& con = global->connections[target.value_or(client)];
		const auto& config = global->config;
		const bool hasPing = con.pingList.size() >= config.pingTime;
		const bool hasLoss = con.lossList.size() >= config.lossTime / LossInterval;
		const bool hasLag = con.objUpdateIntervalsList.size() >= config.lagUpdates;
		PrintUserCmdText(client,
		    std::format(L"{} {} {} {}",
		        DescribeValue(target.has_value() ? L"Ping (target)" : L"Ping", con.averagePing, config.maximumPing, L"ms", hasPing),
		        DescribeValue(L"Fluct", con.pingFluctuation, config.maximumFluctuation, L"ms", hasPing),
		        DescribeValue(L"Loss", con.averageLoss, config.maximumLoss, L"%", hasLoss),
		        DescribeValue(L"Lag", con.lags, config.maximumLag, L"%", hasLag)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/ping", L"", UserCmdPing, L"Shows the ping, the loss and the lag of the player that you have targeted, or your own."),
	};

	/**
	 * @brief Tells another plugin about the connection of a player.
	 * @param cd The player, and what receives the values.
	 */
	void ReceiveConnectionData(ConnectionData& cd)
	{
		cd.averageLoss = global->connections[cd.client].averageLoss;
		cd.averagePing = global->connections[cd.client].averagePing;
		cd.lags = global->connections[cd.client].lags;
		cd.pingFluctuation = global->connections[cd.client].pingFluctuation;
	}

	/**
	 * @brief The admin command "getstats": shows the connections of all players.
	 * @param admin Who has typed the command.
	 */
	void AdminCmdGetStats(CCmds* admin)
	{
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (Hk::Client::IsInCharSelectMenu(client))
				continue;

			CDPClientProxy* cdpClient = clientProxyArray[client - 1];
			if (!cdpClient)
				continue;

			auto& con = global->connections[client];

			auto saturation = static_cast<int>(cdpClient->GetLinkSaturation() * 100);
			int txqueue = cdpClient->GetSendQSize();
			const auto name = wstos(Hk::Client::GetCharacterNameByID(client).value());
			admin->Print(std::format("charname={} clientid={} loss={} lag={} pingfluct={} saturation={} txqueue={}\n",
			                 name,
			                 client,
			                 con.averageLoss,
			                 con.lags,
			                 con.pingFluctuation,
			                 saturation,
			                 txqueue),
			    std::format("{} ({}): {}% loss, {}% lag, {} ms ping fluctuation, {}% saturation, {} packets waiting",
			        name,
			        client,
			        con.averageLoss,
			        con.lags,
			        con.pingFluctuation,
			        saturation,
			        txqueue));
		}
		admin->Ok();
	}

	/**
	 * @brief The admin command "kick": replaces the one of FLHook, to also log out players whose connection hangs.
	 * @param admin Who has typed the command.
	 * @param player The name of the character.
	 * @param reason The reason.
	 */
	void AdminCmdKick(CCmds* admin, const CharacterName& player, const std::optional<Text>& reason)
	{
		// Only a player who is still there can read a reason
		const auto account = Hk::Client::GetAccountByCharName(player);
		if (account.has_error() || reason)
		{
			admin->Answer(Hk::Player::KickReason(player, reason.value_or(Text {})), std::format("Kicked {}.", wstos(player)));
			return;
		}

		account.value()->ForceLogout();
		admin->Print("OK", std::format("Kicked {}.", wstos(player)));

		if (const auto client = Hk::Client::GetClientIdFromAccount(account.value()); client.has_value())
		{
			admin->Print(std::format("Forcing logout on client={}", client.value()), "The player did not answer, so the connection was closed.");
			Players.logout(client.value());
		}
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_OTHER, L"getstats", L"", AdminCmdGetStats, L"Shows the ping, the loss and the lag of all players."),
	    AdminCommand(RIGHT_KICKBAN, L"kick", L"<player> [reason]", AdminCmdKick, L"Disconnects a player from the server."),
	};

	ConnectionMonitorCommunicator::ConnectionMonitorCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->ReceiveData = ReceiveConnectionData;
	}

	/** @brief Reads the settings, and starts to measure again. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		for (const ClientId client : Hk::Client::GetClients())
			ClearConData(client);
	}

	const std::vector<Timer> timers = {
	    {TimerUpdatePingData, 1, 0},
	    {TimerUpdateLossData, LossInterval, 0},
	};

} // namespace Plugins::ConnectionMonitor

using namespace Plugins::ConnectionMonitor;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name(ConnectionMonitorCommunicator::pluginName);
	pi->shortName("connection_monitor");
	pi->description("Measures the ping, the lost packets and the lag of all players. Can kick those with a bad connection.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__TimerCheckKick, &TimerCheckKick);
	pi->emplaceHook(HookedCall::IServerImpl__SPObjUpdate, &SPObjUpdate);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);

	global->communicator = new ConnectionMonitorCommunicator(ConnectionMonitorCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
