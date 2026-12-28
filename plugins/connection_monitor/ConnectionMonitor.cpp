#include "ConnectionMonitor.hpp"

namespace Plugins::ConnectionMonitor
{
	constexpr int KICK_DELAY = 10;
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
		TempBanManager::Get()->AddTempBan(client, 60, ToWide(reason));
	}

	/** @brief Kicks players with a bad connection, but only if the server is busy. Is called regularly. */
	void TimerCheckKick()
	{
		// Nobody is kicked without a ban, because they would come back at once
		if (FLHookConfig::Get()->general.tempBansEnabled && CoreGlobals::GetConst()->serverLoadInMs >= global->config.minimumServerLoad)
		{
			for (const ClientId client : Hk::Client::GetClients())
			{
				const auto& config = global->config;
				const auto& connection = global->connections[client];
				KickIfAbove(client, config.maximumLoss, connection.averageLoss, "High loss");
				KickIfAbove(client, config.maximumPing, connection.averagePing, "High ping");
				KickIfAbove(client, config.maximumFluctuation, connection.pingFluctuation, "High ping fluctuation");
				KickIfAbove(client, config.maximumLag, connection.lags, "High lag");
			}
		}

		// The server can give out IDs above the number of players that can join. With one of these, a player can't select a character.
		for (uint client = Players.GetMaxPlayerCount() + 1; client <= MAX_CLIENT_ID; client++)
		{
			if (Players[client].iOnlineId)
			{
				if (CAccount* account = Players.FindAccountFromClientID(client))
				{
					account->ForceLogout();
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
			if (ClientInfo[client].f1DisconnectTime || connectionInfo.has_error())
				continue;

			auto& connection = global->connections[client];

			if (connection.pingList.size() >= global->config.pingTime)
			{
				unsigned int lastPing = 0;
				connection.averagePing = 0;
				connection.pingFluctuation = 0;
				for (const auto& ping : connection.pingList)
				{
					connection.averagePing += ping;
					if (lastPing != 0)
					{
						connection.pingFluctuation += std::max(ping, lastPing) - std::min(ping, lastPing);
					}
					lastPing = ping;
				}

				connection.pingFluctuation /= connection.pingList.size();
				connection.averagePing /= connection.pingList.size();
			}

			while (connection.pingList.size() >= global->config.pingTime)
				connection.pingList.pop_back();

			connection.pingList.push_front(connectionInfo->dwRoundTripLatencyMS);
		}
	}

	/** @brief Measures the loss of all players. Is called regularly. */
	void TimerUpdateLossData()
	{
		float lossPercentage = 0;
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (ClientInfo[client].f1DisconnectTime)
				continue;

			const auto connectionInfo = Hk::Admin::GetConnectionStats(client);
			if (connectionInfo.has_error())
				continue;
			const auto& info = connectionInfo.value();

			auto& connection = global->connections[client];

			if (connection.losses.size() >= (global->config.lossTime / LOSS_INTERVAL))
			{
				connection.averageLoss = 0;
				for (const auto& loss : connection.losses)
					connection.averageLoss += loss;

				connection.averageLoss /= connection.losses.size();
			}

			while (connection.losses.size() >= (global->config.lossTime / LOSS_INTERVAL))
				connection.losses.pop_back();

			const uint newDrops = (info.dwPacketsRetried + info.dwPacketsDropped) - connection.lastPacketsDropped;

			if (const uint newSent = (info.dwPacketsSentGuaranteed + info.dwPacketsSentNonGuaranteed) - connection.lastPacketsSent; newSent > 0)
				lossPercentage = static_cast<float>(newDrops) / static_cast<float>(newSent) * 100.0f;
			else
				lossPercentage = 0.0;

			lossPercentage = std::min<float>(lossPercentage, 100);

			connection.losses.push_front(connection.lastLoss);
			connection.lastLoss = static_cast<uint>(lossPercentage);

			connection.lastPacketsSent = info.dwPacketsSentGuaranteed + info.dwPacketsSentNonGuaranteed;
			connection.lastPacketsDropped = info.dwPacketsRetried + info.dwPacketsDropped;
		}
	}

	/**
	 * @brief A player who undocks has not sent a position for a while, which is no lag.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		global->connections[client].lastObjectUpdate = 0;
	}

	/**
	 * @brief Finds out from the positions that a client sends whether it lags.
	 * @param updateInfo The position and the speed of the ship.
	 * @param client The player.
	 */
	void SPObjUpdate(struct SSPObjUpdateInfo const& updateInfo, ClientId& client)
	{
		if (Hk::Client::GetInspect(client).has_error())
			return;

		const mstime timeNow = Hk::Time::GetUnixMiliseconds();
		const auto timestamp = static_cast<mstime>(updateInfo.dTimestamp * 1000);

		auto& connection = global->connections[client];

		if (global->config.lagUpdates && connection.lastObjectUpdate && (Hk::Client::GetEngineState(client) != EngineState::Tradelane) &&
		    (updateInfo.cState != 7))
		{
			const auto timeDifference = static_cast<uint>(timeNow - connection.lastObjectUpdate);
			const auto timestampDifference = static_cast<uint>(timestamp - connection.lastObjectTimestamp);
			const int difference =
			    std::max(std::abs(static_cast<int>(timeDifference - timestampDifference)) - static_cast<int>(CoreGlobals::GetConst()->serverLoadInMs), 0);
			const uint percentage =
			    timestampDifference ? static_cast<uint>(static_cast<float>(difference) / static_cast<float>(timestampDifference) * 100.0f) : 0;

			if (connection.updateIntervals.size() >= global->config.lagUpdates)
			{
				uint lags = 0;
				for (const auto& interval : connection.updateIntervals)
				{
					if (interval > global->config.lagThreshold)
						lags++;
				}

				connection.lags = (lags * 100) / global->config.lagUpdates;
				while (connection.updateIntervals.size() >= global->config.lagUpdates)
					connection.updateIntervals.pop_front();
			}

			connection.updateIntervals.push_back(percentage);
		}

		connection.lastObjectUpdate = timeNow;
		connection.lastObjectTimestamp = timestamp;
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
		const auto& connection = global->connections[target.value_or(client)];
		const auto& config = global->config;
		const bool hasPing = connection.pingList.size() >= config.pingTime;
		const bool hasLoss = connection.losses.size() >= config.lossTime / LOSS_INTERVAL;
		const bool hasLag = connection.updateIntervals.size() >= config.lagUpdates;
		PrintUserCmdText(client,
		    std::format(L"{} {} {} {}",
		        DescribeValue(target.has_value() ? L"Ping (target)" : L"Ping", connection.averagePing, config.maximumPing, L"ms", hasPing),
		        DescribeValue(L"Fluct", connection.pingFluctuation, config.maximumFluctuation, L"ms", hasPing),
		        DescribeValue(L"Loss", connection.averageLoss, config.maximumLoss, L"%", hasLoss),
		        DescribeValue(L"Lag", connection.lags, config.maximumLag, L"%", hasLag)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/ping", L"", UserCmdPing, L"Shows the ping, the loss and the lag of the player that you have targeted, or your own."),
	};

	/**
	 * @brief Tells another plugin about the connection of a player.
	 * @param data The player, and what receives the values.
	 */
	void ReceiveConnectionData(ConnectionData& data)
	{
		data.averageLoss = global->connections[data.client].averageLoss;
		data.averagePing = global->connections[data.client].averagePing;
		data.lags = global->connections[data.client].lags;
		data.pingFluctuation = global->connections[data.client].pingFluctuation;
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

			CDPClientProxy* directPlayClient = clientProxyArray[client - 1];
			if (!directPlayClient)
				continue;

			auto& connection = global->connections[client];

			auto saturation = static_cast<int>(directPlayClient->GetLinkSaturation() * 100);
			int sendQueue = directPlayClient->GetSendQSize();
			const auto name = ToNarrow(Hk::Client::GetCharacterNameByID(client).value_or(L""));
			admin->Print(std::format("charname={} clientid={} loss={} lag={} pingfluct={} saturation={} txqueue={}\n",
			                 name,
			                 client,
			                 connection.averageLoss,
			                 connection.lags,
			                 connection.pingFluctuation,
			                 saturation,
			                 sendQueue),
			    std::format("{} ({}): {}% loss, {}% lag, {} ms ping fluctuation, {}% saturation, {} packets waiting",
			        name,
			        client,
			        connection.averageLoss,
			        connection.lags,
			        connection.pingFluctuation,
			        saturation,
			        sendQueue));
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
			admin->Answer(Hk::Player::KickReason(player, reason.value_or(Text {})), std::format("Kicked {}.", ToNarrow(player)));
			return;
		}

		account.value()->ForceLogout();
		admin->Print("OK", std::format("Kicked {}.", ToNarrow(player)));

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

	/** @brief Lets other plugins use the functions of this one. */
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
	    {TimerUpdateLossData, LOSS_INTERVAL, 0},
	};

} // namespace Plugins::ConnectionMonitor

using namespace Plugins::ConnectionMonitor;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName(ConnectionMonitorCommunicator::pluginName);
	info->SetShortName("connection_monitor");
	info->SetDescription("Measures the ping, the lost packets and the lag of all players. Can kick those with a bad connection.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetAdminCommands(&adminCommands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(FLHook__TimerCheckKick, &TimerCheckKick);
	info->AddHook(IServerImpl__SPObjUpdate, &SPObjUpdate);
	info->AddHook(IServerImpl__PlayerLaunch, &PlayerLaunch);

	global->communicator = std::make_unique<ConnectionMonitorCommunicator>(ConnectionMonitorCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator.get());
}
